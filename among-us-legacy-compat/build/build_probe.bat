@echo off
setlocal
cd /d "%~dp0.."
if not exist build\bin mkdir build\bin

where cl >nul 2>nul
if errorlevel 1 (
  echo ERROR: cl.exe not found. Open an x86 Native Tools Command Prompt for Visual Studio.
  exit /b 1
)

cl /nologo /EHsc /W4 /O2 /DWIN32_LEAN_AND_MEAN src\AmongUsCompatProbe.cpp /Fe:build\bin\AmongUsCompatProbe.exe d3d11.lib dxgi.lib
if errorlevel 1 exit /b 1

echo.
echo Built build\bin\AmongUsCompatProbe.exe
