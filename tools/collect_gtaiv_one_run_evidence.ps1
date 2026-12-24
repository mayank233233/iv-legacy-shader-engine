param(
    [string]$GameDir = 'E:\yes\yogtaiv\Grand Theft Auto IV'
)

$ErrorActionPreference = 'Stop'
if (Get-Process -Name GTAIV -ErrorAction SilentlyContinue) {
    throw 'GTAIV.exe is still running. Close the game before collecting evidence.'
}
if (!(Test-Path -LiteralPath (Join-Path $GameDir 'IVLegacy.log') -PathType Leaf)) {
    throw 'IVLegacy.log was not found. The one-run installer should have created a clean log before launch.'
}

$downloads = Join-Path $env:USERPROFILE 'Downloads'
if (!(Test-Path -LiteralPath $downloads)) { New-Item -ItemType Directory -Path $downloads | Out-Null }
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$outDir = Join-Path $downloads ('GTAIV_OneRun_Evidence_' + $stamp)
New-Item -ItemType Directory -Path $outDir | Out-Null

$markerPath = Join-Path $GameDir 'IVLegacy-OneRun-started.txt'
if (!(Test-Path -LiteralPath $markerPath -PathType Leaf)) {
    throw 'One-run timestamp marker is missing; refusing to mix old crash dumps with this run.'
}
$runStarted = [DateTime]::Parse((Get-Content -LiteralPath $markerPath -Raw).Trim())

$copyFiles = @(
    'IVLegacy-OneRun-started.txt',
    'IVLegacy.log',
    'IVLegacy.ini',
    'commandline.txt',
    'IVLegacyShaderFallbacks.ini',
    'IVLegacyFallbackBuild.json'
)
foreach ($name in $copyFiles) {
    $source = Join-Path $GameDir $name
    if (Test-Path -LiteralPath $source -PathType Leaf) {
        Copy-Item -LiteralPath $source -Destination $outDir -Force
    }
}
foreach ($directoryName in @('IVLegacyCaptures','IVLegacyFallbacks')) {
    $source = Join-Path $GameDir $directoryName
    if (Test-Path -LiteralPath $source -PathType Container) {
        Copy-Item -LiteralPath $source -Destination $outDir -Recurse -Force
    }
}

$logPath = Join-Path $GameDir 'IVLegacy.log'
$patterns = @(
    'IV LEGACY SHADER ENGINE instrumentation build starting',
    'TARGET_VERSION_GATE',
    'D3D9_ADAPTER',
    'D3D9_CREATE_DEVICE_REQUEST',
    'D3D9_CREATE_DEVICE_RESULT',
    'D3D9_API_FIRST_FAILURE',
    'D3D9_API_FAILURE',
    'STARTUP_WINDOWED_DEVICE_CAPTURED',
    'DEVICE_RESET_REQUEST',
    'DEVICE_RESET_STARTUP_BYPASS',
    'DEVICE_RESET_RESULT',
    'DEVICE_RESET_EXCEPTION',
    'D3D9_AVAILABLE_TEXTURE_MEMORY',
    'TEXTURE_CREATE_FAILED',
    'BUFFER_CREATE_FAILED',
    'SHADER_FALLBACK',
    'CREATE_VERTEX_SHADER',
    'CREATE_PIXEL_SHADER',
    'DEVICE_PRESENT_CALL',
    'D3D9_SCENE_CALL',
    'D3D9_DRAW_CALL',
    'D3D9_API_FAILURE'
)
$selected = Select-String -LiteralPath $logPath -Pattern $patterns
$summaryPath = Join-Path $outDir 'one_run_log_summary.txt'
$selected | ForEach-Object { $_.Line } | Set-Content -LiteralPath $summaryPath -Encoding ASCII

$systemPath = Join-Path $outDir 'system_and_hashes.txt'
@(
    'Captured: ' + (Get-Date -Format 'yyyy-MM-dd HH:mm:ss zzz'),
    'Computer: ' + $env:COMPUTERNAME,
    'OS:',
    (Get-WmiObject Win32_OperatingSystem | Select-Object Caption,Version,OSArchitecture,TotalVisibleMemorySize,FreePhysicalMemory | Format-List | Out-String),
    'CPU:',
    (Get-WmiObject Win32_Processor | Select-Object Name,NumberOfCores,NumberOfLogicalProcessors | Format-List | Out-String),
    'Video:',
    (Get-WmiObject Win32_VideoController | Select-Object Name,DriverVersion,AdapterRAM,VideoModeDescription | Format-List | Out-String)
) | Set-Content -LiteralPath $systemPath -Encoding UTF8

$dumpDir = Join-Path $env:LOCALAPPDATA 'CrashDumps'
if (Test-Path -LiteralPath $dumpDir -PathType Container) {
    $dump = Get-ChildItem -LiteralPath $dumpDir -Filter 'GTAIV.exe*.dmp' -File -ErrorAction SilentlyContinue |
        Where-Object { $_.LastWriteTime -ge $runStarted } |
        Sort-Object LastWriteTime -Descending | Select-Object -First 1
    if ($dump) {
        if ($dump.Length -le 500MB) {
            Copy-Item -LiteralPath $dump.FullName -Destination (Join-Path $outDir $dump.Name) -Force
        } else {
            @(
                'Latest crash dump was not copied because it exceeds the 500 MiB evidence-archive limit.',
                'Path: ' + $dump.FullName,
                'Size bytes: ' + $dump.Length,
                'Last write: ' + $dump.LastWriteTime
            ) | Set-Content -LiteralPath (Join-Path $outDir 'crash_dump_not_included.txt') -Encoding ASCII
        }
    }
}

Add-Type -AssemblyName System.IO.Compression.FileSystem
$zipPath = $outDir + '.zip'
if (Test-Path -LiteralPath $zipPath) { Remove-Item -LiteralPath $zipPath -Force }
[IO.Compression.ZipFile]::CreateFromDirectory(
    $outDir,
    $zipPath,
    [IO.Compression.CompressionLevel]::Optimal,
    $false
)
Write-Host ('Evidence folder: ' + $outDir)
Write-Host ('Evidence ZIP: ' + $zipPath)
Write-Host 'The ZIP contains a filtered log, full log, configuration, shader captures, fallback bytecode and system information.'
