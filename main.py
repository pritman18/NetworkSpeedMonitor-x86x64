import sys
import ctypes
from ctypes import wintypes

import psutil

# Use modern Qt 6 for 64-bit builds. The 32-bit Windows edition uses the
# final legacy Qt 5/PySide2 line because current PySide6 does not ship i386
# Windows wheels.
try:
    from PySide6.QtCore import Qt, QTimer, QSettings, QPoint, QEvent
    from PySide6.QtGui import QAction, QColor, QFont, QIcon, QPainter, QPen, QPixmap
    from PySide6.QtWidgets import (
        QApplication, QWidget, QLabel, QHBoxLayout, QVBoxLayout, QSystemTrayIcon,
        QMenu, QDialog, QFormLayout, QComboBox, QSlider, QCheckBox, QPushButton,
        QDialogButtonBox, QGroupBox, QSpinBox, QMessageBox
    )
    QT_BINDING = "PySide6"
except ImportError:
    from PySide2.QtCore import Qt, QTimer, QSettings, QPoint, QEvent
    from PySide2.QtGui import QColor, QFont, QIcon, QPainter, QPen, QPixmap
    from PySide2.QtWidgets import (
        QAction, QApplication, QWidget, QLabel, QHBoxLayout, QVBoxLayout,
        QSystemTrayIcon, QMenu, QDialog, QFormLayout, QComboBox, QSlider,
        QCheckBox, QPushButton, QDialogButtonBox, QGroupBox, QSpinBox,
        QMessageBox
    )
    QT_BINDING = "PySide2"


def qt_exec(widget, *args):
    """Call exec() on Qt 6 or exec_() on Qt 5/PySide2."""
    method = getattr(widget, "exec", None)
    if method is None:
        method = getattr(widget, "exec_")
    return method(*args)


APP_NAME = "NetSpeed Monitor"
ORG_NAME = "NetSpeedMonitor"


def make_tray_icon():
    pix = QPixmap(64, 64)
    pix.fill(Qt.transparent)
    painter = QPainter(pix)
    painter.setRenderHint(QPainter.Antialiasing)
    painter.setPen(QPen(QColor("#65d6a6"), 5, Qt.SolidLine, Qt.RoundCap))
    painter.drawLine(13, 23, 28, 11)
    painter.drawLine(28, 11, 43, 23)
    painter.drawLine(21, 39, 36, 27)
    painter.drawLine(36, 27, 51, 39)
    painter.end()
    return QIcon(pix)


def windows_taskbar_rect():
    """Return the Windows taskbar rectangle, or None on other platforms."""
    if sys.platform != "win32":
        return None
    try:
        hwnd = ctypes.windll.user32.FindWindowW("Shell_TrayWnd", None)
        if not hwnd:
            return None
        rect = wintypes.RECT()
        if ctypes.windll.user32.GetWindowRect(hwnd, ctypes.byref(rect)):
            return (rect.left, rect.top, rect.right, rect.bottom)
    except Exception:
        pass
    return None


def apply_native_overlay_styles(hwnd):
    """Apply native Windows styles for a persistent, non-activating overlay."""
    if sys.platform != "win32" or not hwnd:
        return
    try:
        user32 = ctypes.windll.user32
        GWL_EXSTYLE = -20
        WS_EX_TOOLWINDOW = 0x00000080
        WS_EX_LAYERED = 0x00080000
        WS_EX_NOACTIVATE = 0x08000000
        HWND_TOPMOST = -1
        SWP_NOSIZE = 0x0001
        SWP_NOMOVE = 0x0002
        SWP_NOACTIVATE = 0x0010
        SWP_SHOWWINDOW = 0x0040
        SWP_FRAMECHANGED = 0x0020

        get_long = getattr(user32, "GetWindowLongPtrW", user32.GetWindowLongW)
        set_long = getattr(user32, "SetWindowLongPtrW", user32.SetWindowLongW)
        get_long.restype = ctypes.c_ssize_t
        get_long.argtypes = [wintypes.HWND, ctypes.c_int]
        set_long.restype = ctypes.c_ssize_t
        set_long.argtypes = [wintypes.HWND, ctypes.c_int, ctypes.c_ssize_t]

        ex_style = get_long(hwnd, GWL_EXSTYLE)
        ex_style |= WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_NOACTIVATE
        set_long(hwnd, GWL_EXSTYLE, ex_style)

        user32.SetWindowPos(
            wintypes.HWND(hwnd), wintypes.HWND(HWND_TOPMOST),
            0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE |
            SWP_SHOWWINDOW | SWP_FRAMECHANGED
        )
    except Exception:
        pass


class SettingsDialog(QDialog):
    def __init__(self, settings, parent=None):
        super().__init__(parent)
        self.settings = settings
        self.setWindowTitle("NetSpeed Monitor Settings")
        self.setWindowFlag(Qt.WindowStaysOnTopHint, True)
        self.setMinimumWidth(390)

        form = QFormLayout(self)

        self.adapter = QComboBox()
        self.adapter.addItem("All network adapters", "__all__")
        names = sorted(psutil.net_io_counters(pernic=True).keys())
        for name in names:
            self.adapter.addItem(name, name)
        current_adapter = settings.value("adapter", "__all__")
        idx = self.adapter.findData(current_adapter)
        self.adapter.setCurrentIndex(max(0, idx))
        form.addRow("Network to monitor:", self.adapter)

        self.unit = QComboBox()
        for label, value in [
            ("KB/s (kilobytes)", "KB"),
            ("MB/s (megabytes)", "MB"),
            ("KBit/s (kilobits)", "KBit"),
            ("MBit/s (megabits)", "MBit"),
        ]:
            self.unit.addItem(label, value)
        current_unit = settings.value("unit", "MBit")
        idx = self.unit.findData(current_unit)
        self.unit.setCurrentIndex(max(0, idx))
        form.addRow("Speed unit:", self.unit)

        self.theme = QComboBox()
        self.theme.addItem("Dark", "dark")
        self.theme.addItem("Light", "light")
        current_theme = settings.value("theme", "dark")
        self.theme.setCurrentIndex(max(0, self.theme.findData(current_theme)))
        form.addRow("Appearance:", self.theme)

        self.opacity = QSlider(Qt.Horizontal)
        self.opacity.setRange(30, 100)
        self.opacity.setValue(int(settings.value("opacity", 92)))
        self.opacity_label = QLabel(f"{self.opacity.value()}%")
        opacity_row = QHBoxLayout()
        opacity_row.addWidget(self.opacity, 1)
        opacity_row.addWidget(self.opacity_label)
        opacity_widget = QWidget()
        opacity_widget.setLayout(opacity_row)
        self.opacity.valueChanged.connect(lambda v: self.opacity_label.setText(f"{v}%"))
        form.addRow("Overlay opacity:", opacity_widget)

        self.refresh = QComboBox()
        for ms in (500, 750, 1000, 1500, 2000):
            self.refresh.addItem(f"{ms} ms", ms)
        current_refresh = int(settings.value("refresh_ms", 1000))
        idx = self.refresh.findData(current_refresh)
        self.refresh.setCurrentIndex(max(0, idx))
        form.addRow("Refresh interval:", self.refresh)

        self.startup_hint = QLabel(
            "The display sits just left of the Windows notification area. "
            "You can move it by changing the horizontal offset below."
        )
        self.startup_hint.setWordWrap(True)
        self.startup_hint.setStyleSheet("color: palette(mid);")
        form.addRow(self.startup_hint)

        self.offset = QSpinBox()
        self.offset.setRange(180, 650)
        self.offset.setSuffix(" px")
        self.offset.setValue(int(settings.value("right_offset", 330)))
        form.addRow("Distance from right edge:", self.offset)

        buttons = QDialogButtonBox(QDialogButtonBox.Save | QDialogButtonBox.Cancel)
        buttons.accepted.connect(self.accept)
        buttons.rejected.connect(self.reject)
        form.addRow(buttons)

    def save(self):
        self.settings.setValue("adapter", self.adapter.currentData())
        self.settings.setValue("unit", self.unit.currentData())
        self.settings.setValue("theme", self.theme.currentData())
        self.settings.setValue("opacity", self.opacity.value())
        self.settings.setValue("refresh_ms", self.refresh.currentData())
        self.settings.setValue("right_offset", self.offset.value())


class SpeedOverlay(QWidget):
    def __init__(self, settings):
        super().__init__()
        self.settings = settings
        self.previous = None

        self.setWindowFlags(
            Qt.Tool | Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint
            | Qt.WindowDoesNotAcceptFocus
        )
        self.setAttribute(Qt.WA_ShowWithoutActivating, True)
        self.setAttribute(Qt.WA_TranslucentBackground, True)
        self.setContextMenuPolicy(Qt.NoContextMenu)

        self.up_label = QLabel("↑ 0.00 MBit/s")
        self.down_label = QLabel("↓ 0.00 MBit/s")
        for label in (self.up_label, self.down_label):
            label.setAlignment(Qt.AlignLeft | Qt.AlignVCenter)
            label.setFont(QFont("Segoe UI", 9, QFont.DemiBold))
            # Child labels must not swallow mouse events. Route pointer events
            # through the overlay so right-click works over either speed line.
            label.setAttribute(Qt.WA_TransparentForMouseEvents, True)
            label.installEventFilter(self)

        layout = QVBoxLayout(self)
        layout.setContentsMargins(9, 2, 7, 2)
        layout.setSpacing(0)
        layout.addWidget(self.up_label)
        layout.addWidget(self.down_label)

        self.timer = QTimer(self)
        self.timer.timeout.connect(self.update_speed)
        self.apply_settings()
        self.timer.start(int(self.settings.value("refresh_ms", 1000)))
        self.update_speed()
        self._user_hidden = False
        self.show()
        self.position_overlay()
        self.apply_native_styles()

        # Restore unexpected OS/Qt hiding, but respect an explicit Hide action.
        self.visibility_timer = QTimer(self)
        self.visibility_timer.timeout.connect(self.ensure_overlay_visible)
        self.visibility_timer.start(1200)

    def apply_native_styles(self):
        if sys.platform == "win32":
            apply_native_overlay_styles(int(self.winId()))

    def ensure_overlay_visible(self):
        if self._user_hidden:
            return
        if not self.isVisible():
            self.show()
            self.position_overlay()
        self.apply_native_styles()

    def set_user_hidden(self, hidden):
        self._user_hidden = bool(hidden)
        if self._user_hidden:
            self.hide()
        else:
            self.show()
            self.position_overlay()
            self.apply_native_styles()

    def apply_settings(self):
        opacity = int(self.settings.value("opacity", 92)) / 100.0
        self.setWindowOpacity(opacity)
        if self.settings.value("theme", "dark") == "light":
            bg, fg, up = "rgba(245,247,250,230)", "#20242a", "#14885b"
        else:
            bg, fg, up = "rgba(24,27,32,230)", "#f1f3f5", "#65d6a6"
        self.setStyleSheet(f"""
            QWidget {{
                background-color: {bg};
                color: {fg};
                border-radius: 3px;
            }}
            QLabel {{ background: transparent; color: {fg}; }}
            QLabel:first-child {{ color: {up}; }}
        """)
        self.adjustSize()
        self.position_overlay()
        if hasattr(self, "_user_hidden") and not self._user_hidden:
            self.show()
            self.apply_native_styles()

    def position_overlay(self):
        screen = QApplication.primaryScreen()
        if not screen:
            return
        geom = screen.availableGeometry()
        taskbar = windows_taskbar_rect()
        offset = int(self.settings.value("right_offset", 330))
        x = geom.right() - self.width() - offset
        y = geom.bottom() - self.height() + 1
        if taskbar:
            left, top, right, bottom = taskbar
            # Standard horizontal taskbar at the bottom.
            if bottom - top <= 100 and right - left > bottom - top:
                x = right - self.width() - offset + 1
                y = top + max(0, ((bottom - top) - self.height()) // 2)
            else:
                # For a vertical taskbar, place the widget near its upper end.
                x = left + max(0, ((right - left) - self.width()) // 2)
                y = top + 70
        self.move(max(geom.left(), x), max(geom.top(), y))

    def format_speed(self, bytes_per_second, unit):
        if unit == "KB":
            return f"{bytes_per_second / 1000:.2f} KB/s"
        if unit == "MB":
            return f"{bytes_per_second / 1_000_000:.2f} MB/s"
        bits = bytes_per_second * 8
        if unit == "KBit":
            return f"{bits / 1000:.2f} KBit/s"
        return f"{bits / 1_000_000:.2f} MBit/s"

    def update_speed(self):
        try:
            adapter = self.settings.value("adapter", "__all__")
            counters = psutil.net_io_counters(pernic=True)
            if adapter == "__all__":
                received = sum(c.bytes_recv for c in counters.values())
                sent = sum(c.bytes_sent for c in counters.values())
            elif adapter in counters:
                received = counters[adapter].bytes_recv
                sent = counters[adapter].bytes_sent
            else:
                received = sent = 0

            now = (received, sent)
            if self.previous is None:
                down = up = 0.0
            else:
                elapsed = max(0.001, self.timer.interval() / 1000.0)
                down = max(0, received - self.previous[0]) / elapsed
                up = max(0, sent - self.previous[1]) / elapsed
            self.previous = now

            unit = self.settings.value("unit", "MBit")
            self.up_label.setText("↑ " + self.format_speed(up, unit))
            self.down_label.setText("↓ " + self.format_speed(down, unit))
            self.adjustSize()
            self.position_overlay()
        except Exception:
            self.up_label.setText("↑ --")
            self.down_label.setText("↓ --")

    def restart_timer(self):
        self.previous = None
        self.timer.start(int(self.settings.value("refresh_ms", 1000)))
        self.apply_settings()
        self.update_speed()
        if not self._user_hidden:
            self.show()
            self.apply_native_styles()

    def open_settings_from_overlay(self):
        owner = getattr(self, "owner", None)
        if owner is None:
            return

        # Guard against repeated right-clicks while the modal dialog is active.
        if getattr(owner, "_settings_open", False):
            return

        owner.open_settings()
        # Keep the taskbar-style overlay visible after Settings closes.
        self.setVisible(True)
        self.raise_()
        self.position_overlay()

    def eventFilter(self, watched, event):
        if event.type() == QEvent.MouseButtonPress and event.button() == Qt.RightButton:
            self.open_settings_from_overlay()
            return True
        return super().eventFilter(watched, event)

    def mousePressEvent(self, event):
        if event.button() == Qt.RightButton:
            self.open_settings_from_overlay()
            event.accept()
            return
        super().mousePressEvent(event)

    def contextMenuEvent(self, event):
        # We handle right-click ourselves; never allow a native context menu.
        event.accept()


class MonitorApp:
    def __init__(self):
        self.settings = QSettings(ORG_NAME, APP_NAME)
        self.overlay = SpeedOverlay(self.settings)
        self.overlay.owner = self
        self.tray = QSystemTrayIcon(make_tray_icon())
        self.tray.setToolTip("NetSpeed Monitor\\nRight-click the speed display or tray icon for Settings")

        menu = QMenu()
        settings_action = QAction("Settings", menu)
        settings_action.triggered.connect(self.open_settings)
        show_action = QAction("Show / hide speed display", menu)
        show_action.triggered.connect(self.toggle_overlay)
        quit_action = QAction("Exit", menu)
        quit_action.triggered.connect(QApplication.quit)
        menu.addAction(settings_action)
        menu.addAction(show_action)
        menu.addSeparator()
        menu.addAction(quit_action)
        self.tray.setContextMenu(menu)
        self.tray.activated.connect(self.on_tray_activated)
        self.tray.show()
        self.tray.showMessage(APP_NAME, "Right-click the speed display to open Settings. Right-click the tray icon for all options.", QSystemTrayIcon.Information, 3500)

    def open_settings(self):
        if getattr(self, "_settings_open", False):
            return
        self._settings_open = True
        try:
            dialog = SettingsDialog(self.settings)
            if qt_exec(dialog) == QDialog.Accepted:
                dialog.save()
                self.overlay.restart_timer()
        finally:
            self._settings_open = False
            self.overlay.set_user_hidden(False)
            self.overlay.raise_()
            self.overlay.position_overlay()
            self.overlay.apply_native_styles()

    def toggle_overlay(self):
        self.overlay.set_user_hidden(not self.overlay.isVisible() or self.overlay._user_hidden)

    def on_tray_activated(self, reason):
        if reason == QSystemTrayIcon.DoubleClick:
            self.open_settings()


def main():
    app = QApplication(sys.argv)
    app.setApplicationName(APP_NAME)
    app.setOrganizationName(ORG_NAME)
    app.setQuitOnLastWindowClosed(False)

    # Keep the controller alive for the entire Qt event loop.
    # Without this reference, Python may garbage-collect the tray icon
    # and overlay immediately after construction.
    monitor = MonitorApp()
    app.aboutToQuit.connect(lambda: None)  # Keep shutdown path explicit.
    sys.exit(qt_exec(app))


if __name__ == "__main__":
    main()
