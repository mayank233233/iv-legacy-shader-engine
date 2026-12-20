@echo off
setlocal EnableExtensions
cd /d "%~dp0\.."
if not exist build\bin\D3D9ShaderProbe.exe (
  echo ERROR: Probe executable not found. Run build\build_probe.bat first.
  exit /b 2
)

if /I "%~1"=="--pixel-only" goto :pixel_only
goto :full_probe

:pixel_only
if "%~2"=="" (
  echo ERROR: Supply one compiled PS 2.0 bytecode file.
  exit /b 2
)
if not exist "%~2" (
  echo ERROR: Pixel shader bytecode not found: "%~2"
  exit /b 2
)
build\bin\D3D9ShaderProbe.exe %*
exit /b %ERRORLEVEL%

:full_probe
for %%F in (basic_vs20.vso flat_lod_vs20.vso basic_ps20.pso unlit_ps20.pso water_ps20.pso flat_lod_ps20.pso) do (
  if not exist "build\out\%%F" (
    echo ERROR: Compiled shader missing: build\out\%%F. Run build\compile_shaders.bat first.
    exit /b 2
  )
)
start "IV Legacy Shader Engine D3D9 Probe" /wait build\bin\D3D9ShaderProbe.exe
exit /b %errorlevel%
