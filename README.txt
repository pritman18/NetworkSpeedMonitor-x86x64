NetSpeed Monitor
================

A lightweight, native Windows network-speed monitor. The application is
written in C++ using the Win32 API and Windows network-interface counters.
It displays live upload and download speeds in a compact overlay positioned
over the Windows taskbar.

CURRENT EDITION
---------------
This branch builds the native C++ edition. It replaces the earlier Python,
PySide and PyInstaller packaging approach.

- Native Win32 C++ application; no Python, Qt, .NET or separate runtime.
- Builds for both 32-bit (x86) and 64-bit (x64) Windows.
- Designed for Windows 10 and Windows 11.
- A single installer selects the correct executable for the Windows
  architecture.

INSTALL
-------
1. Download NetSpeedMonitor_Setup.exe from the successful GitHub Actions
   workflow artifact or the project's Releases page (when published).
2. Run the installer.
3. Review and accept the license agreement.
4. Choose the installation destination.
5. Optionally select a desktop shortcut and/or launch at Windows sign-in.
6. Complete setup. You can launch NetSpeed Monitor from the Start menu.
   The installer can also launch it at the end of setup.

The installer installs the x86 executable on 32-bit Windows and the x64
executable on 64-bit Windows. Windows 11 is supported in its 64-bit edition.
No development tools or runtimes are required on the target PC.

USE
---
- The live upload/download display appears over the Windows taskbar.
- Right-click the tray icon to open Settings, hide/show the speed display,
  or exit the application.
- Double-click the tray icon to open Settings.

SETTINGS
--------
- Network adapter: All network adapters or an individual detected adapter.
- Speed units: KB/s, MB/s, KBit/s or MBit/s.
- Appearance: Transparent text (default), Dark background or Light background.
- Separate upload and download text colors, selected with the Windows color picker.
- Adjustable text size (8–14 px).
- Text/background opacity: 0% to 100%, with live preview.
- Refresh interval: 500 ms to 5 seconds.
- Run when Windows starts.

Settings are stored per Windows user under:
    %APPDATA%\NetSpeedMonitor\settings.ini

NOTES
-----
The speed display is a native topmost overlay positioned over the Windows
taskbar; it is not injected into or embedded inside Explorer. Taskbar
position, display scaling, multiple monitors and Windows updates can affect
placement. Network speeds depend on the interface counters reported by
Windows. Virtual and VPN adapters may appear in the adapter list.

The installer is currently unsigned, so Windows SmartScreen may show a
warning. Only install builds from a repository or release you trust.

BUILD FROM SOURCE
-----------------
The recommended build is the GitHub Actions workflow:
    .github/workflows/build-native-windows.yml

Push to the native-cpp branch or manually run the workflow from the Actions
tab. It compiles native x86 and x64 executables with MSVC, then packages
them into:
    NetSpeedMonitor_Setup.exe

The build uses Visual Studio C++ tools and Inno Setup. Python is used only
by the CI workflow to generate the multi-resolution application icon; it is
not part of the installed application.

To stop the application, right-click its tray icon and choose Exit.
To remove it, use Windows Settings > Apps > Installed apps (or Apps &
features on some Windows 10 versions) and uninstall NetSpeed Monitor.
