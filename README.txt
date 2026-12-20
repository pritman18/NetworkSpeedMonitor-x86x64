NetSpeed Monitor
================

A lightweight Windows taskbar-style network speed display built with Python,
PySide6 and psutil.

Requirements
------------
- Windows 10 or Windows 11
- Python 3.10 or newer
- Internet connection for the first dependency installation

Install
-------
1. Extract the ZIP to a folder.
2. Double-click install.bat.
3. When setup finishes, double-click start.bat.

Use
---
- The live display appears near the Windows notification area.
- Right-click the green tray icon to open Settings, show/hide the display, or exit.
- Double-click the tray icon to open Settings.

Settings
--------
- Network adapter: All adapters, Wi-Fi, Ethernet, VPN, etc. (as reported by Windows)
- Units: KB/s, MB/s, KBit/s, MBit/s
- Appearance: Dark or Light
- Opacity: 30% to 100%
- Refresh interval: 500 ms to 2000 ms
- Horizontal placement offset: adjust if the display overlaps the notification area.

Notes
-----
This is a taskbar-style overlay window positioned over the Windows taskbar, not a
native extension embedded inside Explorer's taskbar. Windows updates, display
scaling, multiple monitors, or a taskbar moved to another edge may require
adjusting the placement offset. The app monitors interface byte counters; VPN
and virtual adapters may also appear in the adapter list.

To stop the app, right-click its tray icon and choose Exit.


Version 1.1 visibility improvements
-----------------------------------
- Uses native Windows extended styles for a topmost, non-activating overlay.
- Periodically restores the overlay if Windows/Qt hides it unexpectedly.
- Respects an explicit Hide action from the tray menu.
- Settings and tray actions restore the display.


Build a standalone Windows EXE
------------------------------
Run build_exe.bat on a Windows PC with Python 3.10+ installed.
PyInstaller will install automatically and create:

    dist\NetSpeedMonitor.exe

The EXE is built in windowed mode (no console window). It includes the
application's Python dependencies, so Python does not need to be installed
on the target PC.

If the release EXE does not start or you need diagnostic output, run
build_debug_exe.bat. It creates a console-enabled diagnostic EXE:

    dist\NetSpeedMonitor_Debug.exe

Important:
- Build the EXE on Windows; PyInstaller does not cross-compile Windows EXEs
  from Linux.
- The first build requires an internet connection to install PyInstaller.
- Windows Defender or SmartScreen may show an unsigned-app warning because
  this is a locally built, unsigned application.
