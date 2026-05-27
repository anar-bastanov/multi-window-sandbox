@echo off
setlocal
cd /d "%~dp0"

call :find_exe
if not defined APP_EXE (
    call build.bat
    if errorlevel 1 exit /b 1
    call :find_exe
)

if not defined APP_EXE (
    echo MultiWindowSandbox.exe was not found.
    echo Checked build\Release, build\Debug, build\, and build\bin variants.
    exit /b 1
)

start "" "%APP_EXE%"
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
