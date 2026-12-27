@echo off
cd /d "%~dp0"
if not exist "build\Release\tightloop.exe" (
    echo [ERROR] build\Release\tightloop.exe not found.
    echo Please build first:
    echo   cmake -S . -B build
    echo   cmake --build build --config Release
    pause
    exit /b 1
)
"%~dp0build\Release\tightloop.exe" %*
if errorlevel 1 (
    echo.
    echo [ERROR] Game exited with an error. Please screenshot this window.
    pause
)
