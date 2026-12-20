@echo off
setlocal
title Build NetSpeed Monitor x86 and x64 Installer
cd /d "%~dp0"

echo ===================================================
echo       NetSpeed Monitor - Dual Architecture Build
echo ===================================================
echo.
echo Requires on this BUILD PC:
echo - Python 3.12 64-bit
echo - Python 3.10 32-bit
echo - Inno Setup 6
echo End users do not need Python.
echo.

set "ISCC=%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe"
if not exist "%ISCC%" set "ISCC=%ProgramFiles%\Inno Setup 6\ISCC.exe"
if not exist "%ISCC%" (
  echo Install Inno Setup 6 from https://jrsoftware.org/isinfo.php
  pause
  exit /b 1
)

echo [1/5] Building 64-bit edition with PySide6...
py -3.12-64 -m pip install --upgrade pip
if errorlevel 1 goto :error
py -3.12-64 -m pip install -r requirements.txt pyinstaller
if errorlevel 1 goto :error
py -3.12-64 -m PyInstaller --noconfirm --clean --onefile --windowed ^
  --name NetSpeedMonitor --distpath dist\x64 --workpath build\x64 --specpath build\x64 ^
  --collect-all PySide6 --collect-all shiboken6 --hidden-import psutil main.py
if errorlevel 1 goto :error

echo.
echo [2/5] Building 32-bit edition with PySide2...
py -3.10-32 -m pip install --upgrade pip
if errorlevel 1 goto :error
py -3.10-32 -m pip install -r requirements_x86.txt
if errorlevel 1 goto :error
py -3.10-32 -m PyInstaller --noconfirm --clean --onefile --windowed ^
  --name NetSpeedMonitor --distpath dist\x86 --workpath build\x86 --specpath build\x86 ^
  --hidden-import psutil main.py
if errorlevel 1 goto :error

echo.
echo [3/5] Checking both EXE payloads...
if not exist dist\x64\NetSpeedMonitor.exe goto :error
if not exist dist\x86\NetSpeedMonitor.exe goto :error

echo.
echo [4/5] Creating universal x86/x64 installer...
if not exist output mkdir output
"%ISCC%" installer\NetSpeedMonitor.iss
if errorlevel 1 goto :error

echo.
echo [5/5] Build completed.
echo Installer:
echo %CD%\output\NetSpeedMonitor_Setup.exe
echo.
echo The installer selects x86 on 32-bit Windows and x64 on 64-bit Windows.
pause
exit /b 0

:error
echo.
echo BUILD FAILED. Check the error above and verify both Python versions.
pause
exit /b 1
