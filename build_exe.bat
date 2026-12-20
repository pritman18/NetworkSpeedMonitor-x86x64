@echo off
setlocal
title Build NetSpeed Monitor EXE
cd /d "%~dp0"

echo ==========================================
echo       NetSpeed Monitor - EXE Builder
echo ==========================================
echo.

where py >nul 2>nul
if errorlevel 1 (
    echo Python launcher was not found.
    echo Install Python 3.10 or newer from python.org and try again.
    pause
    exit /b 1
)

echo [1/3] Installing application and build dependencies...
py -m pip install --upgrade pip
if errorlevel 1 goto :error

py -m pip install -r requirements.txt pyinstaller
if errorlevel 1 goto :error

echo.
echo [2/3] Building standalone Windows application...
py -m PyInstaller --noconfirm --clean --onefile --windowed ^
  --name NetSpeedMonitor ^
  --collect-all PySide6 ^
  --collect-all shiboken6 ^
  --hidden-import psutil ^
  main.py
if errorlevel 1 goto :error

echo.
echo [3/3] Build completed.
echo Your EXE is here:
echo %CD%\dist\NetSpeedMonitor.exe
echo.
echo You can copy NetSpeedMonitor.exe to another Windows PC.
echo The target PC does not need Python installed.
echo.
pause
exit /b 0

:error
echo.
echo BUILD FAILED. Review the error messages above.
pause
exit /b 1
