@echo off
setlocal
cd /d "%~dp0"

cmake -S . -B build
if errorlevel 1 exit /b 1

cmake --build build --config Release
if errorlevel 1 exit /b 1

call :find_exe
if defined APP_EXE (
    echo Built: %APP_EXE%
) else (
    echo Build completed, but MultiWindowSandbox.exe was not found in the usual locations.
    exit /b 1
)
exit /b 0

:find_exe
set APP_EXE=
for %%P in (
    "build\MultiWindowSandbox.exe"
    "build\Release\MultiWindowSandbox.exe"
    "build\Debug\MultiWindowSandbox.exe"
    "build\bin\MultiWindowSandbox.exe"
    "build\bin\Release\MultiWindowSandbox.exe"
    "build\bin\Debug\MultiWindowSandbox.exe"
) do (
    if exist %%~P set APP_EXE=%%~P
)
exit /b 0
