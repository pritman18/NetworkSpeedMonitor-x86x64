@echo off
cd /d "%~dp0"
py -u main.py
if errorlevel 1 (
  echo.
  echo NetSpeed Monitor encountered an error.
  pause
)
