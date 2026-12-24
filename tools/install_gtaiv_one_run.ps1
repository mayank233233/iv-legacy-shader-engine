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
$profileSource = Join-Path $packageDir 'gtaiv-1040-gma3100-one-run-acceptance.ini'
$commandlineSource = Join-Path $packageDir 'gma3100-lowest.commandline.txt'
$gameExe = Join-Path $GameDir 'GTAIV.exe'
$iniPath = Join-Path $GameDir 'IVLegacy.ini'
$mapPath = Join-Path $GameDir 'IVLegacyShaderFallbacks.ini'
$fallbackDir = Join-Path $GameDir 'IVLegacyFallbacks'
$asiTarget = Join-Path $GameDir 'IVLegacyASI.asi'
$commandlineTarget = Join-Path $GameDir 'commandline.txt'
$logPath = Join-Path $GameDir 'IVLegacy.log'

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

    $found = -1
    for ($i = $start + 1; $i -lt $end; $i++) {
        if ($list[$i] -match ('^\s*' + [regex]::Escape($Key) + '\s*=')) {
            if ($found -lt 0) {
                $found = $i
                $list[$i] = ($Key + '=' + $Value)
            } else {
                $list.RemoveAt($i)
                $i--
                $end--
            }
        }
    }
    if ($found -lt 0) { $list.Insert($end, ($Key + '=' + $Value)) }
    return ,$list.ToArray()
}

if (!(Test-Path -LiteralPath $GameDir -PathType Container)) { throw "Game directory not found: $GameDir" }
if (!(Test-Path -LiteralPath $gameExe -PathType Leaf)) { throw 'GTAIV.exe is missing.' }
if ((Get-Sha256 $gameExe) -ne $expectedGameExeSha256) {
    throw 'GTAIV.exe SHA-256 does not match the verified 1.0.4.0 executable. Nothing was changed.'
}
if (Get-Process -Name GTAIV -ErrorAction SilentlyContinue) {
    throw 'GTAIV.exe is running. Exit the game before installing the one-run package.'
}
foreach ($file in @($asiSource, $asiManifest, $profileSource, $commandlineSource, $iniPath, $mapPath)) {
    if (!(Test-Path -LiteralPath $file -PathType Leaf)) { throw "Required file is missing: $file" }
}
if (!(Test-Path -LiteralPath $fallbackDir -PathType Container)) {
    throw 'IVLegacyFallbacks folder is missing. The one-run test was not installed.'
}

$asiExpected = (Get-Content -LiteralPath $asiManifest -Raw).Trim().ToLowerInvariant()
if ($asiExpected -notmatch '^[0-9a-f]{64}$') { throw 'ASI SHA-256 manifest is malformed.' }
$asiActual = Get-Sha256 $asiSource
if ($asiActual -ne $asiExpected) { throw 'Package ASI does not match its SHA-256 manifest.' }

# Refuse to consume the user's only target-PC run if one of the nine required
# hash-matched PS2 shader files is absent, unsafe, truncated or not PS2.0 bytecode.
$inShaderSection = $false
$mapping = @{}
foreach ($line in Get-Content -LiteralPath $mapPath) {
    if ($line -match '^\s*\[(.+?)\]\s*$') {
        $inShaderSection = ($Matches[1] -ieq 'ShaderFallbacks')
        continue
    }
    if ($inShaderSection -and $line -match '^\s*([0-9A-Fa-f]{16})\s*=\s*(.*?)\s*$') {
        $mapping[$Matches[1].ToUpperInvariant()] = $Matches[2].Trim()
    }
}
foreach ($hash in $expectedShaders) {
    if (!$mapping.ContainsKey($hash)) { throw "Fallback map is missing source shader $hash. Nothing was changed." }
    $relative = $mapping[$hash].Replace('/', '\')
    if ([IO.Path]::IsPathRooted($relative) -or $relative -match '(^|\\)\.\.(\\|$)') {
        throw "Unsafe fallback path for $hash : $relative"
    }
    $full = Join-Path $GameDir $relative
    if (!(Test-Path -LiteralPath $full -PathType Leaf)) { throw "Fallback bytecode is missing: $full" }
    $bytes = [IO.File]::ReadAllBytes($full)
    if ($bytes.Length -lt 8 -or ($bytes.Length % 4) -ne 0) { throw "Malformed fallback bytecode size: $full" }
    if ([BitConverter]::ToUInt32($bytes, 0) -ne 0xFFFF0200) { throw "Fallback is not PS 2.0 bytecode: $full" }
    if ([BitConverter]::ToUInt32($bytes, $bytes.Length - 4) -ne 0x0000FFFF) { throw "Fallback has no END token: $full" }
}
if ($mapping.Count -ne 9) {
    throw "Expected exactly nine approved pixel-shader mappings; found $($mapping.Count). Refusing an ambiguous test profile."
}

$timestamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$backupRoot = Join-Path $GameDir ('IVLegacy-OneRun-Backup-' + $timestamp)
New-Item -ItemType Directory -Path $backupRoot | Out-Null
$backupItems = @(
    @{ Source = $asiTarget; Name = 'IVLegacyASI.asi' },
    @{ Source = $iniPath; Name = 'IVLegacy.ini' },
    @{ Source = $commandlineTarget; Name = 'commandline.txt' },
    @{ Source = $logPath; Name = 'IVLegacy.log' }
)
foreach ($item in $backupItems) {
    if (Test-Path -LiteralPath $item.Source -PathType Leaf) {
        Copy-Item -LiteralPath $item.Source -Destination (Join-Path $backupRoot $item.Name) -Force
    }
}

$changed = New-Object 'System.Collections.Generic.List[string]'
try {
    Copy-Item -LiteralPath $asiSource -Destination $asiTarget -Force
    [void]$changed.Add($asiTarget)
    if ((Get-Sha256 $asiTarget) -ne $asiExpected) { throw 'Installed ASI hash verification failed.' }

    $profile = Get-Content -LiteralPath $profileSource
    $iniLines = Get-Content -LiteralPath $iniPath
    $keys = @(
        'StrictGTAIV1040','EnableD3D9Telemetry','EnableSM2CompatibilityMode',
        'EnablePS30CapabilityProbe','EnableShaderFallbacks',
        'EnableSoftwareVertexProcessingRetry','ForceWindowedCreateDevice',
        'ForceWindowedCreateDeviceWidth','ForceWindowedCreateDeviceHeight',
        'PreserveWindowedDeviceOnStartupReset','CaptureShaderBytecode',
        'CaptureMaxFiles','CaptureDrawTelemetry','CaptureDrawMaxCalls',
        'CaptureMaterialStateMaxRecords','BypassSpecularEnableOnce',
        'CaptureShaderConstants','EnableFrameProfiler',
        'EnableRedundantStateCache','EnableBindingCache','EnableShaderConstantCache',
        'StateCacheReportFrames','FrameProfilerWindowFrames'
    )
    $profileValues = @{}
    foreach ($line in $profile) {
        if ($line -match '^\s*([A-Za-z0-9_]+)\s*=\s*(.*?)\s*$') {
            $profileValues[$Matches[1]] = $Matches[2]
        }
    }
    foreach ($key in $keys) {
        if (!$profileValues.ContainsKey($key)) { throw "Acceptance profile is missing key: $key" }
        $iniLines = Set-GeneralIniValue $iniLines $key $profileValues[$key]
    }
    [IO.File]::WriteAllLines($iniPath, $iniLines, [Text.Encoding]::ASCII)
    [void]$changed.Add($iniPath)

    Copy-Item -LiteralPath $commandlineSource -Destination $commandlineTarget -Force
    [void]$changed.Add($commandlineTarget)

    if (Test-Path -LiteralPath $logPath -PathType Leaf) {
        [IO.File]::WriteAllText($logPath, '', [Text.Encoding]::ASCII)
    }
} catch {
    foreach ($path in $changed) {
        $name = Split-Path -Leaf $path
        $saved = Join-Path $backupRoot $name
        if (Test-Path -LiteralPath $saved -PathType Leaf) {
            Copy-Item -LiteralPath $saved -Destination $path -Force
        } elseif (Test-Path -LiteralPath $path -PathType Leaf) {
            Remove-Item -LiteralPath $path -Force
        }
    }
    throw
}

Write-Host ''
Write-Host 'ONE-RUN ACCEPTANCE PACKAGE INSTALLED'
Write-Host ('Game executable SHA-256: ' + $expectedGameExeSha256)
Write-Host ('ASI SHA-256: ' + $asiExpected)
Write-Host ('Pixel-shader fallbacks preflighted: ' + $mapping.Count)
Write-Host ('Backups: ' + $backupRoot)
Write-Host 'Configuration: 800x600 windowed CreateDevice; SM2 compatibility + hash-matched PS2 fallbacks; bounded draw telemetry.'
Write-Host 'commandline.txt set to the low baseline supplied in this package.'
Write-Host 'No game assets, executable, shader map or PSO files were modified.'
Write-Host 'Do not add -availablevidmem, -nomemrestrict or -norestrictions to the shortcut.'
