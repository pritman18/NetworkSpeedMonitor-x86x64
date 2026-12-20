@echo off
setlocal
title Build NetSpeed Monitor Debug EXE
cd /d "%~dp0"
py -m pip install -r requirements.txt pyinstaller
if errorlevel 1 goto :error
py -m PyInstaller --noconfirm --clean --onefile --console ^
  --name NetSpeedMonitor_Debug ^
  --collect-all PySide6 ^
  --collect-all shiboken6 ^
  --hidden-import psutil ^
  main.py
if errorlevel 1 goto :error
echo.
echo Debug EXE created at:
echo %CD%\dist\NetSpeedMonitor_Debug.exe
pause
exit /b 0
:error
echo Build failed. Review the messages above.
pause
exit /b 1
