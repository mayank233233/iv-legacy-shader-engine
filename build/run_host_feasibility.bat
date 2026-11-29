@echo off
setlocal EnableExtensions
cd /d "%~dp0\.."
if not exist build\bin\HostFeasibility.exe (
  echo ERROR: HostFeasibility.exe not found. Run build\build_host_feasibility.bat first.
  exit /b 2
)
build\bin\HostFeasibility.exe --probe %*
exit /b %ERRORLEVEL%
