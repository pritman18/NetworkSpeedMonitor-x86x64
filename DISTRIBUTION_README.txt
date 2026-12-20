NETSPEED MONITOR - DUAL ARCHITECTURE WINDOWS INSTALLER
======================================================

One setup file installs the correct application build:
- 32-bit Windows 10: x86 build (Python 3.10 32-bit + legacy PySide2/Qt 5.15)
- 64-bit Windows 10: x64 build (Python 3.12 64-bit + PySide6/Qt 6)
- Windows 11: x64 build (Windows 11 is not offered as a 32-bit OS)

The end user needs no Python, pip, Qt, or other separately installed runtime.

WHY TWO GUI BUILDS?
-------------------
Current PySide6/Qt 6 does not support 32-bit i386 Windows. The x86 edition
therefore uses the last PySide2/Qt 5.15 line, for which PyPI publishes a
Windows win32 wheel. PySide2 is legacy, so the x86 edition is a compatibility
build and should receive separate testing. References:
- https://wiki.qt.io/PySide
- https://pypi.org/project/PySide2/5.15.2.1/

BUILD WITH GITHUB ACTIONS (RECOMMENDED)
---------------------------------------
1. Upload the complete project folder to a GitHub repository.
2. Ensure .github/workflows/build-windows-installer.yml is committed.
3. Open Actions.
4. Run "Build Windows x86 and x64 Installer".
5. Wait for the x86 build, x64 build, and installer packaging jobs to finish.
6. Download artifact "NetSpeedMonitor-Windows-Installer-x86-x64".
7. Inside is NetSpeedMonitor_Setup.exe.

BUILD LOCALLY ON WINDOWS
------------------------
Install these on the build PC:
- Python 3.12 64-bit
- Python 3.10 32-bit
- Inno Setup 6

Then run BUILD_INSTALLER.bat.
The build PC needs both Python architectures; target users do not.

IMPORTANT
---------
- The current Qt 6 / PySide6 app is used for x64.
- x86 is built using PySide2 5.15.2.1, which is legacy and has an older
  Python compatibility ceiling (CPython 3.10).
- The shared source has a PySide6/PySide2 compatibility import path and
  Qt exec()/exec_() compatibility helper.
- This packaging configuration is prepared but has not yet been executed
  on Windows. Both architectures must be built and tested on actual machines
  before public release.
- Windows 11 is x64/ARM64 only; there is no 32-bit Windows 11 edition.
- The installer is unsigned and may trigger SmartScreen warnings.
