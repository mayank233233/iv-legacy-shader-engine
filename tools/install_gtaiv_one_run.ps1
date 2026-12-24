param(
    [string]$GameDir = 'E:\yes\yogtaiv\Grand Theft Auto IV'
)

$ErrorActionPreference = 'Stop'
$expectedGameExeSha256 = '9b97e454eb445e6467a70c1867c532e4de328d1dc35b2261ff35f669eb409873'
$expectedShaders = @(
    '067296A09097C74C',
    '256F90B33236BB2C',
    '37DC75BF4A24ACB2',
    '41E651FF2F5D948A',
    '55C45FB9808B7829',
    '5DFF8BA3BC106E6E',
    'ADBA2772BB07E492',
    'E5B061EC6BC2B3AC',
    'FAB61286135CA8B0'
)

$packageDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$asiSource = Join-Path $packageDir 'IVLegacyASI.asi'
$asiManifest = Join-Path $packageDir 'IVLegacyASI.asi.sha256'
$fallbackManifest = Join-Path $packageDir 'IVLegacyFallbacks.sha256'
$profileSource = Join-Path $packageDir 'gtaiv-1040-gma3100-one-run-acceptance.ini'
$commandlineSource = Join-Path $packageDir 'gma3100-lowest.commandline.txt'
$mapSource = Join-Path $packageDir 'IVLegacyShaderFallbacks.ini'
$mapTarget = Join-Path $GameDir 'IVLegacyShaderFallbacks.ini'
$fallbackSourceDir = Join-Path $packageDir 'IVLegacyFallbacks'
$fallbackTargetDir = Join-Path $GameDir 'IVLegacyFallbacks'
$reportSource = Join-Path $packageDir 'IVLegacyFallbackBuild.json'
$reportTarget = Join-Path $GameDir 'IVLegacyFallbackBuild.json'

$gameExe = Join-Path $GameDir 'GTAIV.exe'
$iniPath = Join-Path $GameDir 'IVLegacy.ini'
$asiTarget = Join-Path $GameDir 'IVLegacyASI.asi'
$commandlineTarget = Join-Path $GameDir 'commandline.txt'
$logPath = Join-Path $GameDir 'IVLegacy.log'
$captureDir = Join-Path $GameDir 'IVLegacyCaptures'
$constantDir = Join-Path $GameDir 'IVLegacyConstants'
$runMarker = Join-Path $GameDir 'IVLegacy-OneRun-started.txt'

function Get-Sha256([string]$Path) {
    return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()
}

function Set-GeneralIniValue([string[]]$Lines, [string]$Key, [string]$Value) {
    $list = New-Object 'System.Collections.Generic.List[string]'
    foreach ($line in $Lines) { [void]$list.Add($line) }
    $start = -1
    $end = $list.Count
    for ($i = 0; $i -lt $list.Count; $i++) {
        if ($list[$i] -match '^\s*\[General\]\s*$') { $start = $i; break }
    }
    if ($start -lt 0) {
        [void]$list.Add('[General]')
        [void]$list.Add(($Key + '=' + $Value))
        return ,$list.ToArray()
    }
    for ($i = $start + 1; $i -lt $list.Count; $i++) {
        if ($list[$i] -match '^\s*\[.+\]\s*$') { $end = $i; break }
    }
    $found = $false
    for ($i = $start + 1; $i -lt $end; $i++) {
        if ($list[$i] -match ('^\s*' + [regex]::Escape($Key) + '\s*=')) {
            if (!$found) {
                $list[$i] = ($Key + '=' + $Value)
                $found = $true
            } else {
                $list.RemoveAt($i)
                $i--
                $end--
            }
        }
    }
    if (!$found) { $list.Insert($end, ($Key + '=' + $Value)) }
    return ,$list.ToArray()
}

function Add-BackupItem([System.Collections.ArrayList]$Items, [string]$Source, [string]$Relative) {
    [void]$Items.Add(@{ Source = $Source; Relative = $Relative })
}

if (!(Test-Path -LiteralPath $GameDir -PathType Container)) { throw "Game directory not found: $GameDir" }
if (!(Test-Path -LiteralPath $gameExe -PathType Leaf)) { throw 'GTAIV.exe is missing.' }
if ((Get-Sha256 $gameExe) -ne $expectedGameExeSha256) {
    throw 'GTAIV.exe SHA-256 does not match verified retail 1.0.4.0. Nothing was changed.'
}
if (Get-Process -Name GTAIV -ErrorAction SilentlyContinue) {
    throw 'GTAIV.exe is running. Exit the game before installing the one-run package.'
}

$required = @($asiSource, $asiManifest, $fallbackManifest, $profileSource,
              $commandlineSource, $mapSource, $reportSource, $iniPath)
foreach ($file in $required) {
    if (!(Test-Path -LiteralPath $file -PathType Leaf)) { throw "Required file is missing: $file" }
}
if (!(Test-Path -LiteralPath $fallbackSourceDir -PathType Container)) {
    throw 'Package IVLegacyFallbacks directory is missing.'
}

$asiExpected = (Get-Content -LiteralPath $asiManifest -Raw).Trim().ToLowerInvariant()
if ($asiExpected -notmatch '^[0-9a-f]{64}$') { throw 'ASI SHA-256 manifest is malformed.' }
if ((Get-Sha256 $asiSource) -ne $asiExpected) { throw 'Package ASI SHA-256 verification failed.' }

$manifestHashes = @{}
foreach ($line in Get-Content -LiteralPath $fallbackManifest) {
    if ($line -match '^\s*([0-9a-fA-F]{64})\s+\*?(.+?)\s*$') {
        $manifestHashes[$Matches[2].Replace('/', '\')] = $Matches[1].ToLowerInvariant()
    }
}
if ($manifestHashes.Count -ne 9) {
    throw "Fallback SHA-256 manifest must contain exactly nine files; found $($manifestHashes.Count)."
}

$inShaderSection = $false
$mapping = @{}
foreach ($line in Get-Content -LiteralPath $mapSource) {
    if ($line -match '^\s*\[(.+?)\]\s*$') {
        $inShaderSection = ($Matches[1] -ieq 'ShaderFallbacks')
        continue
    }
    if ($inShaderSection -and $line -match '^\s*([0-9A-Fa-f]{16})\s*=\s*(.*?)\s*$') {
        $mapping[$Matches[1].ToUpperInvariant()] = $Matches[2].Trim()
    }
}
if ($mapping.Count -ne 9) { throw "Expected exactly nine pixel shader mappings; found $($mapping.Count)." }

$packagePso = @{}
foreach ($hash in $expectedShaders) {
    if (!$mapping.ContainsKey($hash)) { throw "Fallback map is missing $hash." }
    $relative = $mapping[$hash].Replace('/', '\')
    $expectedRelative = "IVLegacyFallbacks\PS2_$hash.pso"
    if ($relative -ine $expectedRelative) { throw "Unexpected fallback path for $hash : $relative" }
    if (!$manifestHashes.ContainsKey($relative)) { throw "Fallback SHA-256 manifest lacks $relative" }
    $sourcePso = Join-Path $packageDir $relative
    if (!(Test-Path -LiteralPath $sourcePso -PathType Leaf)) { throw "Package fallback missing: $sourcePso" }
    $bytes = [IO.File]::ReadAllBytes($sourcePso)
    if ($bytes.Length -lt 8 -or ($bytes.Length % 4) -ne 0) { throw "Malformed PS2 bytecode size: $sourcePso" }
    if ([BitConverter]::ToString($bytes, 0, 4) -ine '00-02-FF-FF') { throw "Fallback is not PS2.0 bytecode: $sourcePso" }
    if ([BitConverter]::ToString($bytes, $bytes.Length - 4, 4) -ine 'FF-FF-00-00') { throw "Fallback has no END token: $sourcePso" }
    if ((Get-Sha256 $sourcePso) -ne $manifestHashes[$relative]) { throw "Fallback SHA-256 failed: $sourcePso" }
    $packagePso[$hash] = $sourcePso
}
if ($manifestHashes.Count -ne 9) { throw 'Manifest contains unexpected PSO paths.' }

$profileValues = @{}
foreach ($line in Get-Content -LiteralPath $profileSource) {
    if ($line -match '^\s*([A-Za-z0-9_]+)\s*=\s*(.*?)\s*$') {
        $profileValues[$Matches[1]] = $Matches[2]
    }
}
$keys = @(
    'StrictGTAIV1040','EnableD3D9Telemetry','EnableSM2CompatibilityMode',
    'EnablePS30CapabilityProbe','EnableShaderFallbacks',
    'EnableSoftwareVertexProcessingRetry','ForceWindowedCreateDevice',
    'ForceWindowedCreateDeviceWidth','ForceWindowedCreateDeviceHeight',
    'PreserveWindowedDeviceOnStartupReset','CaptureShaderBytecode',
    'CaptureMaxFiles','CaptureDrawTelemetry','CaptureDrawMaxCalls',
    'CaptureMaterialStateMaxRecords','BypassSpecularEnableOnce',
    'CaptureShaderConstants','CaptureShaderConstantMaxRecords','EnableFrameProfiler',
    'EnableRedundantStateCache','EnableBindingCache','EnableShaderConstantCache',
    'StateCacheReportFrames','FrameProfilerWindowFrames'
)
foreach ($key in $keys) {
    if (!$profileValues.ContainsKey($key)) { throw "Acceptance profile is missing $key." }
}

$timestamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$backupRoot = Join-Path $GameDir ('IVLegacy-OneRun-Backup-' + $timestamp)
New-Item -ItemType Directory -Path $backupRoot | Out-Null
$backupItems = New-Object System.Collections.ArrayList
Add-BackupItem $backupItems $asiTarget 'IVLegacyASI.asi'
Add-BackupItem $backupItems $iniPath 'IVLegacy.ini'
Add-BackupItem $backupItems $commandlineTarget 'commandline.txt'
Add-BackupItem $backupItems $logPath 'IVLegacy.log'
Add-BackupItem $backupItems $mapTarget 'IVLegacyShaderFallbacks.ini'
Add-BackupItem $backupItems $reportTarget 'IVLegacyFallbackBuild.json'
Add-BackupItem $backupItems $runMarker 'IVLegacy-OneRun-started.txt'
foreach ($hash in $expectedShaders) {
    Add-BackupItem $backupItems (Join-Path $fallbackTargetDir "PS2_$hash.pso") "IVLegacyFallbacks\PS2_$hash.pso"
}
if (Test-Path -LiteralPath $captureDir -PathType Container) {
    Copy-Item -LiteralPath $captureDir -Destination (Join-Path $backupRoot 'IVLegacyCaptures') -Recurse -Force
}
if (Test-Path -LiteralPath $constantDir -PathType Container) {
    Copy-Item -LiteralPath $constantDir -Destination (Join-Path $backupRoot 'IVLegacyConstants') -Recurse -Force
}
foreach ($item in $backupItems) {
    if (Test-Path -LiteralPath $item.Source -PathType Leaf) {
        $destination = Join-Path $backupRoot $item.Relative
        $parent = Split-Path -Parent $destination
        if (!(Test-Path -LiteralPath $parent -PathType Container)) {
            New-Item -ItemType Directory -Path $parent -Force | Out-Null
        }
        Copy-Item -LiteralPath $item.Source -Destination $destination -Force
    }
}

$changed = New-Object 'System.Collections.ArrayList'
try {
    foreach ($path in @($asiTarget, $mapTarget, $reportTarget, $iniPath, $commandlineTarget, $logPath, $runMarker)) {
        [void]$changed.Add($path)
    }
    foreach ($hash in $expectedShaders) {
        [void]$changed.Add((Join-Path $fallbackTargetDir "PS2_$hash.pso"))
    }

    Copy-Item -LiteralPath $asiSource -Destination $asiTarget -Force
    if ((Get-Sha256 $asiTarget) -ne $asiExpected) { throw 'Installed ASI SHA-256 verification failed.' }

    if (!(Test-Path -LiteralPath $fallbackTargetDir -PathType Container)) {
        New-Item -ItemType Directory -Path $fallbackTargetDir -Force | Out-Null
    }
    Copy-Item -LiteralPath $mapSource -Destination $mapTarget -Force
    foreach ($hash in $expectedShaders) {
        $destination = Join-Path $fallbackTargetDir "PS2_$hash.pso"
        Copy-Item -LiteralPath $packagePso[$hash] -Destination $destination -Force
        if ((Get-Sha256 $destination) -ne $manifestHashes["IVLegacyFallbacks\PS2_$hash.pso"]) {
            throw "Installed PS2 shader SHA-256 verification failed: $hash"
        }
    }
    Copy-Item -LiteralPath $reportSource -Destination $reportTarget -Force

    $iniLines = Get-Content -LiteralPath $iniPath
    foreach ($key in $keys) {
        $iniLines = Set-GeneralIniValue $iniLines $key $profileValues[$key]
    }
    [IO.File]::WriteAllLines($iniPath, $iniLines, [Text.Encoding]::ASCII)
    Copy-Item -LiteralPath $commandlineSource -Destination $commandlineTarget -Force
    if (Test-Path -LiteralPath $captureDir -PathType Container) {
        Remove-Item -LiteralPath $captureDir -Recurse -Force
    }
    New-Item -ItemType Directory -Path $captureDir -Force | Out-Null
    if (Test-Path -LiteralPath $constantDir -PathType Container) {
        Remove-Item -LiteralPath $constantDir -Recurse -Force
    }
    # The ASI creates IVLegacyConstants after loading. Leave it absent here so
    # every sidecar in the next run belongs to this one-run timestamp.
    [IO.File]::WriteAllText($runMarker, (Get-Date -Format 'o'), [Text.Encoding]::ASCII)
    [IO.File]::WriteAllText($logPath, '', [Text.Encoding]::ASCII)
} catch {
    foreach ($path in $changed) {
        $relative = $path.Substring($GameDir.TrimEnd('\').Length).TrimStart('\')
        $saved = Join-Path $backupRoot $relative
        if (Test-Path -LiteralPath $saved -PathType Leaf) {
            $parent = Split-Path -Parent $path
            if (!(Test-Path -LiteralPath $parent -PathType Container)) {
                New-Item -ItemType Directory -Path $parent -Force | Out-Null
            }
            Copy-Item -LiteralPath $saved -Destination $path -Force
        } elseif (Test-Path -LiteralPath $path -PathType Leaf) {
            Remove-Item -LiteralPath $path -Force
        }
    }
    if (Test-Path -LiteralPath $captureDir -PathType Container) {
        Remove-Item -LiteralPath $captureDir -Recurse -Force
    }
    $savedCaptures = Join-Path $backupRoot 'IVLegacyCaptures'
    if (Test-Path -LiteralPath $savedCaptures -PathType Container) {
        Copy-Item -LiteralPath $savedCaptures -Destination $captureDir -Recurse -Force
    }
    if (Test-Path -LiteralPath $constantDir -PathType Container) {
        Remove-Item -LiteralPath $constantDir -Recurse -Force
    }
    $savedConstants = Join-Path $backupRoot 'IVLegacyConstants'
    if (Test-Path -LiteralPath $savedConstants -PathType Container) {
        Copy-Item -LiteralPath $savedConstants -Destination $constantDir -Recurse -Force
    }
    throw
}

Write-Host ''
Write-Host 'ONE-RUN ACCEPTANCE PACKAGE INSTALLED AND HASH-VERIFIED'
Write-Host ('Game executable SHA-256: ' + $expectedGameExeSha256)
Write-Host ('ASI SHA-256: ' + $asiExpected)
Write-Host ('PS2 pixel-shader fallbacks installed: ' + $expectedShaders.Count)
Write-Host ('Backup folder: ' + $backupRoot)
Write-Host '800x600 windowed startup; CI #787 Reset preservation; hash-matched PS2 fallbacks installed.'
Write-Host 'Bounded shader-constant capture enabled (up to 2,048 VS and 2,048 PS setter-call records).'
Write-Host 'commandline.txt set to low baseline; no fake VRAM/memory flags are used.'
Write-Host 'GTAIV.exe and original game assets were not modified.'
