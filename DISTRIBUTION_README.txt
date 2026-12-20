NETSPEED MONITOR - NATIVE C++ WINDOWS INSTALLER
================================================

CURRENT BUILD
-------------
The current native-cpp branch builds NetSpeed Monitor as a native Windows
C++ application using the Win32 API. This replaces the previous Python /
PySide / PyInstaller distribution.

One setup file installs the correct native executable:
- 32-bit Windows 10: native x86 build.
- 64-bit Windows 10: native x64 build.
- Windows 11: native x64 build.

The application uses Windows system APIs and does not require Python, Qt,
.NET, a browser runtime or a separately installed application runtime.

The default taskbar display uses per-pixel transparency: only the upload and
download text is drawn, with no solid background panel, border or shadow.
Users can choose custom upload/download text colors and font size, adjust
opacity, or switch back to the optional dark/light background styles.

INSTALLER EXPERIENCE
--------------------
NetSpeedMonitor_Setup.exe is an Inno Setup installer. It provides:
- License agreement page.
- Installation destination selection.
- Optional desktop shortcut.
- Optional launch-at-Windows-sign-in task.
- Start Menu shortcut.
- Optional launch after setup.
- Standard Windows uninstall support.

BUILD WITH GITHUB ACTIONS (RECOMMENDED)
---------------------------------------
1. Open the repository's Actions tab.
2. Select "Build Native Windows x86 and x64 Installer".
3. Choose Run workflow, or push a commit to the native-cpp branch.
4. Wait for all three jobs to succeed:
   - Build native x64
   - Build native x86
   - Package native installer
5. Open the successful workflow run.
6. Download the artifact:
   "NetSpeedMonitor-Native-Windows-Installer-x86-x64"
7. Extract the artifact ZIP. It contains:
   NetSpeedMonitor_Setup.exe

The workflow compiles both architectures with MSVC and packages them with
Inno Setup. The installer chooses the matching executable at installation.

BUILD LOCALLY ON WINDOWS
------------------------
Requirements:
- Windows build machine.
- Visual Studio C++ Build Tools with the Windows SDK (MSVC compiler, linker
  and resource compiler).
- Inno Setup 6.
- Python and Pillow are used only to regenerate the application icon.

Build x86 and x64 separately using the matching MSVC developer environment.
Compile native/main.cpp and native/NetSpeedMonitor.rc, placing the outputs at:
- dist/native-x86/NetSpeedMonitor.exe
- dist/native-x64/NetSpeedMonitor.exe

Then compile installer/NetSpeedMonitor-Native.iss with Inno Setup. The
installer output is:
- output/NetSpeedMonitor_Setup.exe

ARCHITECTURE AND COMPATIBILITY
------------------------------
- The x86 and x64 executables are compiled native binaries, not Python
  bundles. The installer selects x86 on 32-bit Windows and x64 on 64-bit
  Windows.
- Windows 10 is the minimum supported Windows version configured by the
  installer. Windows 11 x64 is supported.
- Windows 11 does not have a 32-bit edition.
- The installed application does not need Python, PySide, Qt, pip or MSVC.
- The installer and application are currently unsigned and may trigger a
  Windows SmartScreen warning.

TESTING BEFORE RELEASE
----------------------
A successful workflow confirms that both architectures compile and that the
installer packages successfully. It does not replace installation and
runtime testing on real 32-bit and 64-bit Windows PCs. Test the installer,
taskbar overlay, adapter selection, settings persistence, startup option,
uninstall and both architectures before publishing a public release.
