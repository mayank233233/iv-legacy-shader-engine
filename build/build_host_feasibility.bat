@echo off
setlocal EnableExtensions
cd /d "%~dp0\.."
where cl.exe >nul 2>nul
if errorlevel 1 (
  echo ERROR: cl.exe not found. Run from a Visual Studio x86 Native Tools Command Prompt.
  exit /b 2
)
if not exist build\bin mkdir build\bin
cl.exe /nologo /EHsc /W4 /O2 /MT /std:c++14 /DWIN32_LEAN_AND_MEAN /D_WIN32_WINNT=0x0603 /Fe:build\bin\HostFeasibility.exe src\host_feasibility\HostFeasibilityMain.cpp src\host_feasibility\HostProbe.cpp src\host_feasibility\VirtualMemoryTests.cpp src\host_feasibility\MetadataTracker.cpp src\host_feasibility\ConcurrencyTests.cpp src\host_feasibility\ReportWriter.cpp /link /MACHINE:X86 /LARGEADDRESSAWARE psapi.lib
if errorlevel 1 exit /b 1
if not exist build\bin\HostFeasibility.exe (
  echo ERROR: compiler returned success but executable was not created.
  exit /b 1
)
echo Build succeeded: build\bin\HostFeasibility.exe
