@echo off
title NetSpeed Monitor - Setup
cd /d "%~dp0"
py -m pip install --upgrade pip
py -m pip install -r requirements.txt
if errorlevel 1 (
  echo.
  echo Installation failed. Make sure Python 3.10 or newer is installed.
  pause
  exit /b 1
)
echo.
echo Setup complete. Run start.bat to launch NetSpeed Monitor.
pause
