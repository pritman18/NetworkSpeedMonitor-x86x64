#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <commctrl.h>
#include <commdlg.h>
#include <cstring>
#include <iphlpapi.h>
#include <netioapi.h>
#include <strsafe.h>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>

#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "advapi32.lib")

namespace {
constexpr int kAppIconId = 101;
constexpr wchar_t kClassName[] = L"NetSpeedMonitorNativeWindow";
constexpr wchar_t kAppName[] = L"NetSpeed Monitor";
constexpr UINT kTrayMessage = WM_APP + 10;
constexpr UINT_PTR kTimerId = 1;
constexpr UINT kMenuSettings = 1001;
constexpr UINT kMenuHide = 1002;
constexpr UINT kMenuExit = 1003;
constexpr int kSettingsWidth = 480;
constexpr int kSettingsHeight = 470;
constexpr int kOverlayWidth = 180;
constexpr int kOverlayHeight = 38;

struct Adapter {
    NET_IFINDEX index{};
    std::wstring name;
};

struct Settings {
    NET_IFINDEX adapterIndex{}; // 0 means all adapters
    int unit{3};                // 0 KB/s, 1 MB/s, 2 KBit/s, 3 MBit/s
    int theme{2};               // 0 dark, 1 light, 2 transparent text
    int opacity{100};
    int fontSize{10};
    COLORREF uploadColor{RGB(101, 214, 166)};
    COLORREF downloadColor{RGB(245, 247, 250)};
    int refreshMs{1000};
    bool startWithWindows{false};
    bool hidden{false};
};

struct AppState {
    HWND window{};
    HWND settingsWindow{};
    NOTIFYICONDATAW tray{};
    Settings settings;
    std::vector<Adapter> adapters;
    ULONGLONG previousIn{};
    ULONGLONG previousOut{};
    ULONGLONG previousTick{};
    std::wstring settingsPath;
    std::wstring upText{L"\x2191 0.00 MBit/s"};
    std::wstring downText{L"\x2193 0.00 MBit/s"};
    bool hasPrevious{false};
    bool running{true};
} g;

std::wstring GetSettingsPath() {
    wchar_t appData[MAX_PATH]{};
    DWORD n = GetEnvironmentVariableW(L"APPDATA", appData, MAX_PATH);
    std::wstring base = n && n < MAX_PATH ? appData : L".";
    base += L"\\NetSpeedMonitor";
    CreateDirectoryW(base.c_str(), nullptr);
    return base + L"\\settings.ini";
}

int ReadInt(const wchar_t* key, int fallback) {
    return GetPrivateProfileIntW(L"Settings", key, fallback, g.settingsPath.c_str());
}

void LoadSettings() {
    g.settingsPath = GetSettingsPath();
    g.settings.adapterIndex = static_cast<NET_IFINDEX>(ReadInt(L"AdapterIndex", 0));
    g.settings.unit = std::clamp(ReadInt(L"Unit", 3), 0, 3);
    g.settings.theme = std::clamp(ReadInt(L"Theme", 2), 0, 2);
    g.settings.opacity = std::clamp(ReadInt(L"Opacity", 100), 0, 100);
    g.settings.fontSize = std::clamp(ReadInt(L"FontSize", 10), 8, 14);
    g.settings.uploadColor = static_cast<COLORREF>(ReadInt(L"UploadColor", static_cast<int>(RGB(101,214,166))));
    g.settings.downloadColor = static_cast<COLORREF>(ReadInt(L"DownloadColor", static_cast<int>(RGB(245,247,250))));
    g.settings.refreshMs = std::clamp(ReadInt(L"RefreshMs", 1000), 500, 5000);
    g.settings.startWithWindows = ReadInt(L"Startup", 0) != 0;
    g.settings.hidden = ReadInt(L"Hidden", 0) != 0;
}

void SaveInt(const wchar_t* key, int value) {
    wchar_t buffer[32]{};
    StringCchPrintfW(buffer, 32, L"%d", value);
    WritePrivateProfileStringW(L"Settings", key, buffer, g.settingsPath.c_str());
}

void SaveSettings() {
    SaveInt(L"AdapterIndex", static_cast<int>(g.settings.adapterIndex));
    SaveInt(L"Unit", g.settings.unit);
    SaveInt(L"Theme", g.settings.theme);
    SaveInt(L"Opacity", g.settings.opacity);
    SaveInt(L"FontSize", g.settings.fontSize);
    SaveInt(L"UploadColor", static_cast<int>(g.settings.uploadColor));
    SaveInt(L"DownloadColor", static_cast<int>(g.settings.downloadColor));
    SaveInt(L"RefreshMs", g.settings.refreshMs);
    SaveInt(L"Startup", g.settings.startWithWindows ? 1 : 0);
    SaveInt(L"Hidden", g.settings.hidden ? 1 : 0);
}

void SetStartup(bool enabled) {
    HKEY key{};
    if (RegCreateKeyExW(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, nullptr, 0,
        KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS) return;

    if (enabled) {
        wchar_t exe[MAX_PATH]{};
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        std::wstring quoted = L"\"" + std::wstring(exe) + L"\"";
        RegSetValueExW(key, L"NetSpeedMonitor", 0, REG_SZ,
            reinterpret_cast<const BYTE*>(quoted.c_str()),
            static_cast<DWORD>((quoted.size() + 1) * sizeof(wchar_t)));
    } else {
        RegDeleteValueW(key, L"NetSpeedMonitor");
    }
    RegCloseKey(key);
}

void EnumerateAdapters() {
    g.adapters.clear();
    DWORD size = 0;
    GetIfTable(nullptr, &size, FALSE);
    if (!size) return;
    std::vector<BYTE> buffer(size);
    auto table = reinterpret_cast<PMIB_IFTABLE>(buffer.data());
    if (GetIfTable(table, &size, FALSE) != NO_ERROR) return;

    for (DWORD i = 0; i < table->dwNumEntries; ++i) {
        const MIB_IFROW& row = table->table[i];
        if (row.dwType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
        wchar_t label[96]{};
        int chars = MultiByteToWideChar(CP_ACP, 0,
            reinterpret_cast<const char*>(row.bDescr),
            static_cast<int>(row.dwDescrLen), nullptr, 0);
        std::wstring name;
        if (chars > 0) {
            name.resize(chars);
            MultiByteToWideChar(CP_ACP, 0,
                reinterpret_cast<const char*>(row.bDescr),
                static_cast<int>(row.dwDescrLen), name.data(), chars);
        }
        if (name.empty()) {
            StringCchPrintfW(label, 96, L"Network adapter %lu", row.dwIndex);
            name = label;
        }
        g.adapters.push_back({row.dwIndex, name});
    }
    std::sort(g.adapters.begin(), g.adapters.end(),
        [](const Adapter& a, const Adapter& b) { return a.name < b.name; });
}

void GetCounters(ULONGLONG& received, ULONGLONG& sent) {
    received = sent = 0;
    DWORD size = 0;
    GetIfTable(nullptr, &size, FALSE);
    if (!size) return;
    std::vector<BYTE> buffer(size);
    auto table = reinterpret_cast<PMIB_IFTABLE>(buffer.data());
    if (GetIfTable(table, &size, FALSE) != NO_ERROR) return;

    for (DWORD i = 0; i < table->dwNumEntries; ++i) {
        const MIB_IFROW& row = table->table[i];
        if (row.dwType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
        if (g.settings.adapterIndex && row.dwIndex != g.settings.adapterIndex) continue;
        received += row.dwInOctets;
        sent += row.dwOutOctets;
    }
}

std::wstring FormatSpeed(double bytesPerSecond) {
    wchar_t text[96]{};
    switch (g.settings.unit) {
    case 0: StringCchPrintfW(text, 96, L"%.2f KB/s", bytesPerSecond / 1000.0); break;
    case 1: StringCchPrintfW(text, 96, L"%.2f MB/s", bytesPerSecond / 1000000.0); break;
    case 2: StringCchPrintfW(text, 96, L"%.2f KBit/s", bytesPerSecond * 8.0 / 1000.0); break;
    default: StringCchPrintfW(text, 96, L"%.2f MBit/s", bytesPerSecond * 8.0 / 1000000.0); break;
    }
    return text;
}

void ApplyOverlayOpacity(int opacity) {
    if (!g.window) return;
    const int bounded = std::clamp(opacity, 0, 100);
    const BYTE alpha = static_cast<BYTE>((255 * bounded + 50) / 100);
    if (g.settings.theme != 2) SetLayeredWindowAttributes(g.window, 0, alpha, LWA_ALPHA);
    else InvalidateRect(g.window, nullptr, TRUE);
}

void DrawTransparentOverlay(HWND hwnd) {
    RECT rc{};
    GetClientRect(hwnd, &rc);
    const int width = rc.right - rc.left, height = rc.bottom - rc.top;
    if (width <= 0 || height <= 0) return;
    HDC screen = GetDC(nullptr), memory = CreateCompatibleDC(screen);
    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = width; bmi.bmiHeader.biHeight = -height;
    bmi.bmiHeader.biPlanes = 1; bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP bitmap = CreateDIBSection(screen, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!bitmap || !bits) {
        if (bitmap) DeleteObject(bitmap);
        DeleteDC(memory); ReleaseDC(nullptr, screen); return;
    }
    HGDIOBJ oldBitmap = SelectObject(memory, bitmap);
    std::memset(bits, 0, static_cast<size_t>(width) * height * 4);
    SetBkMode(memory, TRANSPARENT);
    HFONT font = CreateFontW(-g.settings.fontSize, 0, 0, 0, FW_SEMIBOLD,
        FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    HGDIOBJ oldFont = SelectObject(memory, font);
    SetTextColor(memory, g.settings.uploadColor);
    TextOutW(memory, 2, 1, g.upText.c_str(), static_cast<int>(g.upText.size()));
    SetTextColor(memory, g.settings.downloadColor);
    TextOutW(memory, 2, 18, g.downText.c_str(), static_cast<int>(g.downText.size()));
    SelectObject(memory, oldFont); DeleteObject(font);

    auto* pixels = static_cast<DWORD*>(bits);
    const BYTE globalAlpha = static_cast<BYTE>((255 * std::clamp(g.settings.opacity, 0, 100) + 50) / 100);
    const size_t count = static_cast<size_t>(width) * height;
    for (size_t i = 0; i < count; ++i) {
        BYTE blue = static_cast<BYTE>(pixels[i] & 0xFF);
        BYTE green = static_cast<BYTE>((pixels[i] >> 8) & 0xFF);
        BYTE red = static_cast<BYTE>((pixels[i] >> 16) & 0xFF);
        const int y = static_cast<int>(i / static_cast<size_t>(width));
        COLORREF lineColor = y < 18 ? g.settings.uploadColor : g.settings.downloadColor;
        BYTE peak = static_cast<BYTE>(std::max({GetRValue(lineColor), GetGValue(lineColor), GetBValue(lineColor)}));
        BYTE coverage = std::max({red, green, blue});
        if (!coverage || !peak) { pixels[i] = 0; continue; }
        coverage = static_cast<BYTE>(std::min(255u, (static_cast<unsigned>(coverage) * 255u + peak / 2u) / peak));
        BYTE alpha = static_cast<BYTE>((static_cast<unsigned>(coverage) * globalAlpha + 127) / 255);
        BYTE pb = static_cast<BYTE>((static_cast<unsigned>(blue) * globalAlpha + 127) / 255);
        BYTE pg = static_cast<BYTE>((static_cast<unsigned>(green) * globalAlpha + 127) / 255);
        BYTE pr = static_cast<BYTE>((static_cast<unsigned>(red) * globalAlpha + 127) / 255);
        pixels[i] = (static_cast<DWORD>(alpha) << 24) | (static_cast<DWORD>(pr) << 16) |
            (static_cast<DWORD>(pg) << 8) | pb;
    }
    POINT src{0,0}; SIZE size{width,height};
    BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
    UpdateLayeredWindow(hwnd, screen, nullptr, &size, memory, &src, 0, &blend, ULW_ALPHA);
    SelectObject(memory, oldBitmap); DeleteObject(bitmap); DeleteDC(memory); ReleaseDC(nullptr, screen);
}

void PositionOverlay(HWND hwnd) {
    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    RECT taskbar{};
    HWND task = FindWindowW(L"Shell_TrayWnd", nullptr);
    if (task) GetWindowRect(task, &taskbar);

    const int width = kOverlayWidth;
    const int height = kOverlayHeight;
    int x = work.right - width - 300;
    int y = work.bottom - height;

    if (task && taskbar.bottom - taskbar.top <= 100 &&
        taskbar.right - taskbar.left > taskbar.bottom - taskbar.top) {
        x = taskbar.right - width - 300;
        const int taskbarHeight = static_cast<int>(taskbar.bottom - taskbar.top);
        y = static_cast<int>(taskbar.top) + std::max(0, (taskbarHeight - height) / 2);
    } else if (task) {
        x = taskbar.left + ((taskbar.right - taskbar.left) - width) / 2;
        y = taskbar.top + 70;
    }
    SetWindowPos(hwnd, HWND_TOPMOST, std::max(static_cast<int>(work.left), x), std::max(static_cast<int>(work.top), y),
        0, 0, SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

void UpdateOverlay(HWND hwnd) {
    ULONGLONG in = 0, out = 0;
    GetCounters(in, out);
    ULONGLONG now = GetTickCount64();
    double elapsed = g.hasPrevious ? (now - g.previousTick) / 1000.0 : 0.0;
    double down = 0, up = 0;
    if (g.hasPrevious && elapsed > 0.001) {
        // MIB_IFROW exposes 32-bit octet counters; unsigned subtraction
        // naturally handles a single counter wrap between samples.
        down = static_cast<DWORD>(in - g.previousIn) / elapsed;
        up = static_cast<DWORD>(out - g.previousOut) / elapsed;
    }
    g.previousIn = in;
    g.previousOut = out;
    g.previousTick = now;
    g.hasPrevious = true;

    g.upText = L"\x2191 " + FormatSpeed(up);
    g.downText = L"\x2193 " + FormatSpeed(down);
    InvalidateRect(hwnd, nullptr, TRUE);
}

void DrawTextLine(HDC dc, const std::wstring& text, int x, int y, COLORREF color) {
    SetTextColor(dc, color);
    TextOutW(dc, x, y, text.c_str(), static_cast<int>(text.size()));
}

void ShowSettings(HWND owner);

void ShowTrayMenu(HWND hwnd) {
    POINT pt{};
    GetCursorPos(&pt);
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, kMenuSettings, L"Settings");
    AppendMenuW(menu, MF_STRING, kMenuHide, g.settings.hidden ? L"Show speed display" : L"Hide speed display");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, kMenuExit, L"Exit");
    SetForegroundWindow(hwnd);
    UINT cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON,
        pt.x, pt.y, 0, hwnd, nullptr);
    DestroyMenu(menu);
    if (cmd == kMenuSettings) ShowSettings(hwnd);
    else if (cmd == kMenuHide) {
        g.settings.hidden = !g.settings.hidden;
        SaveSettings();
        ShowWindow(hwnd, g.settings.hidden ? SW_HIDE : SW_SHOWNOACTIVATE);
    } else if (cmd == kMenuExit) {
        DestroyWindow(hwnd);
    }
}

enum ControlId {
    ID_ADAPTER = 2001, ID_UNIT, ID_THEME, ID_OPACITY, ID_OPACITY_TEXT,
    ID_REFRESH, ID_STARTUP, ID_SAVE, ID_CANCEL, ID_FONT_SIZE, ID_UPLOAD_COLOR, ID_DOWNLOAD_COLOR
};

HWND AddControl(HWND parent, const wchar_t* cls, const wchar_t* text,
    DWORD style, int x, int y, int w, int h, int id) {
    return CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style,
        x, y, w, h, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        GetModuleHandleW(nullptr), nullptr);
}

void FillCombo(HWND combo, const std::vector<std::pair<std::wstring, int>>& items, int selected) {
    for (const auto& item : items) {
        int index = static_cast<int>(SendMessageW(combo, CB_ADDSTRING, 0,
            reinterpret_cast<LPARAM>(item.first.c_str())));
        SendMessageW(combo, CB_SETITEMDATA, index, item.second);
        if (item.second == selected) SendMessageW(combo, CB_SETCURSEL, index, 0);
    }
    if (SendMessageW(combo, CB_GETCURSEL, 0, 0) == CB_ERR) SendMessageW(combo, CB_SETCURSEL, 0, 0);
}

LRESULT CALLBACK SettingsProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        HFONT font = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
        auto label = [&](const wchar_t* text, int y) {
            HWND h = AddControl(hwnd, L"STATIC", text, 0, 22, y, 160, 24, 0);
            SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        };
        label(L"Network adapter:", 24);
        HWND adapter = AddControl(hwnd, WC_COMBOBOXW, L"", CBS_DROPDOWNLIST | WS_VSCROLL,
            190, 20, 220, 220, ID_ADAPTER);
        std::vector<std::pair<std::wstring, int>> adapters{{L"All network adapters", 0}};
        for (const auto& a : g.adapters) adapters.push_back({a.name, static_cast<int>(a.index)});
        FillCombo(adapter, adapters, static_cast<int>(g.settings.adapterIndex));

        label(L"Speed unit:", 68);
        HWND unit = AddControl(hwnd, WC_COMBOBOXW, L"", CBS_DROPDOWNLIST,
            190, 64, 220, 150, ID_UNIT);
        FillCombo(unit, {{L"KB/s",0},{L"MB/s",1},{L"KBit/s",2},{L"MBit/s",3}}, g.settings.unit);

        label(L"Appearance:", 112);
        HWND theme = AddControl(hwnd, WC_COMBOBOXW, L"", CBS_DROPDOWNLIST,
            190, 108, 220, 100, ID_THEME);
        FillCombo(theme, {{L"Transparent text (recommended)",2},{L"Dark background",0},{L"Light background",1}}, g.settings.theme);

        label(L"Opacity:", 156);
        HWND opacity = AddControl(hwnd, TRACKBAR_CLASSW, L"", TBS_AUTOTICKS,
            190, 148, 170, 32, ID_OPACITY);
        SendMessageW(opacity, TBM_SETRANGE, TRUE, MAKELONG(30, 100));
        SendMessageW(opacity, TBM_SETPOS, TRUE, g.settings.opacity);
        wchar_t pct[16]{};
        StringCchPrintfW(pct, 16, L"%d%%", g.settings.opacity);
        HWND pctLabel = AddControl(hwnd, L"STATIC", pct, 0, 365, 153, 55, 24, ID_OPACITY_TEXT);
        SendMessageW(pctLabel, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);

        label(L"Font size:", 202);
        HWND fontSize = AddControl(hwnd, WC_COMBOBOXW, L"", CBS_DROPDOWNLIST, 190, 198, 220, 130, ID_FONT_SIZE);
        FillCombo(fontSize, {{L"8 px",8},{L"9 px",9},{L"10 px",10},{L"11 px",11},{L"12 px",12},{L"14 px",14}}, g.settings.fontSize);
        label(L"Upload text:", 246);
        HWND uploadColor = AddControl(hwnd, L"BUTTON", L"Choose color...", BS_PUSHBUTTON, 190, 242, 110, 28, ID_UPLOAD_COLOR);
        label(L"Download text:", 282);
        HWND downloadColor = AddControl(hwnd, L"BUTTON", L"Choose color...", BS_PUSHBUTTON, 190, 278, 110, 28, ID_DOWNLOAD_COLOR);
        label(L"Refresh interval:", 322);
        HWND refresh = AddControl(hwnd, WC_COMBOBOXW, L"", CBS_DROPDOWNLIST,
            190, 318, 220, 150, ID_REFRESH);
        FillCombo(refresh, {{L"500 ms",500},{L"750 ms",750},{L"1 second",1000},
            {L"1.5 seconds",1500},{L"2 seconds",2000},{L"5 seconds",5000}}, g.settings.refreshMs);

        HWND startup = AddControl(hwnd, L"BUTTON", L"Run when Windows starts",
            BS_AUTOCHECKBOX, 22, 360, 250, 24, ID_STARTUP);
        SendMessageW(startup, BM_SETCHECK, g.settings.startWithWindows ? BST_CHECKED : BST_UNCHECKED, 0);

        HWND save = AddControl(hwnd, L"BUTTON", L"Save",
            BS_DEFPUSHBUTTON, 270, 400, 90, 32, ID_SAVE);
        HWND cancel = AddControl(hwnd, L"BUTTON", L"Cancel",
            BS_PUSHBUTTON, 370, 400, 90, 32, ID_CANCEL);
        SendMessageW(save, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        SendMessageW(cancel, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        SendMessageW(uploadColor, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        SendMessageW(downloadColor, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        return 0;
    }
    case WM_HSCROLL: {
        HWND slider = reinterpret_cast<HWND>(lp);
        if (GetDlgCtrlID(slider) == ID_OPACITY) {
            int value = static_cast<int>(SendMessageW(slider, TBM_GETPOS, 0, 0));
            wchar_t pct[16]{};
            StringCchPrintfW(pct, 16, L"%d%%", value);
            SetWindowTextW(GetDlgItem(hwnd, ID_OPACITY_TEXT), pct);
            ApplyOverlayOpacity(value); // Preview immediately; Cancel restores the saved value.
        }
        return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == ID_UPLOAD_COLOR || LOWORD(wp) == ID_DOWNLOAD_COLOR) {
            static COLORREF customColors[16]{};
            CHOOSECOLORW choose{};
            choose.lStructSize = sizeof(choose); choose.hwndOwner = hwnd;
            choose.lpCustColors = customColors;
            choose.rgbResult = LOWORD(wp) == ID_UPLOAD_COLOR ? g.settings.uploadColor : g.settings.downloadColor;
            choose.Flags = CC_FULLOPEN | CC_RGBINIT;
            if (ChooseColorW(&choose)) {
                if (LOWORD(wp) == ID_UPLOAD_COLOR) g.settings.uploadColor = choose.rgbResult;
                else g.settings.downloadColor = choose.rgbResult;
                InvalidateRect(g.window, nullptr, TRUE);
            }
            return 0;
        }
        if (LOWORD(wp) == ID_SAVE) {
            HWND adapter = GetDlgItem(hwnd, ID_ADAPTER);
            HWND unit = GetDlgItem(hwnd, ID_UNIT);
            HWND theme = GetDlgItem(hwnd, ID_THEME);
            HWND refresh = GetDlgItem(hwnd, ID_REFRESH);
            HWND fontSize = GetDlgItem(hwnd, ID_FONT_SIZE);
            g.settings.adapterIndex = static_cast<NET_IFINDEX>(SendMessageW(adapter,
                CB_GETITEMDATA, SendMessageW(adapter, CB_GETCURSEL, 0, 0), 0));
            g.settings.unit = static_cast<int>(SendMessageW(unit,
                CB_GETITEMDATA, SendMessageW(unit, CB_GETCURSEL, 0, 0), 0));
            g.settings.theme = static_cast<int>(SendMessageW(theme,
                CB_GETITEMDATA, SendMessageW(theme, CB_GETCURSEL, 0, 0), 0));
            g.settings.refreshMs = static_cast<int>(SendMessageW(refresh,
                CB_GETITEMDATA, SendMessageW(refresh, CB_GETCURSEL, 0, 0), 0));
            g.settings.fontSize = static_cast<int>(SendMessageW(fontSize,
                CB_GETITEMDATA, SendMessageW(fontSize, CB_GETCURSEL, 0, 0), 0));
            g.settings.opacity = static_cast<int>(SendMessageW(GetDlgItem(hwnd, ID_OPACITY), TBM_GETPOS, 0, 0));
            g.settings.startWithWindows = SendMessageW(GetDlgItem(hwnd, ID_STARTUP), BM_GETCHECK, 0, 0) == BST_CHECKED;
            SaveSettings();
            SetStartup(g.settings.startWithWindows);
            LONG_PTR exStyle = GetWindowLongPtrW(g.window, GWL_EXSTYLE);
            SetWindowLongPtrW(g.window, GWL_EXSTYLE, exStyle & ~WS_EX_LAYERED);
            SetWindowLongPtrW(g.window, GWL_EXSTYLE, exStyle | WS_EX_LAYERED);
            g.hasPrevious = false;
            SetTimer(g.window, kTimerId, g.settings.refreshMs, nullptr);
            ApplyOverlayOpacity(g.settings.opacity);
            InvalidateRect(g.window, nullptr, TRUE);
            PositionOverlay(g.window);
            DestroyWindow(hwnd);
            return 0;
        }
        if (LOWORD(wp) == ID_CANCEL) {
            ApplyOverlayOpacity(g.settings.opacity);
            DestroyWindow(hwnd);
            return 0;
        }
        break;
    case WM_CLOSE:
        ApplyOverlayOpacity(g.settings.opacity);
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        ApplyOverlayOpacity(g.settings.opacity);
        g.settingsWindow = nullptr;
        if (g.window) EnableWindow(g.window, TRUE);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void ShowSettings(HWND owner) {
    if (g.settingsWindow) {
        SetForegroundWindow(g.settingsWindow);
        return;
    }
    EnumerateAdapters();
    WNDCLASSW wc{};
    wc.lpfnWndProc = SettingsProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"NetSpeedMonitorSettingsWindow";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(kAppIconId));
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    RegisterClassW(&wc);

    RECT area{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
    int x = area.left + ((area.right - area.left) - kSettingsWidth) / 2;
    int y = area.top + ((area.bottom - area.top) - kSettingsHeight) / 2;
    g.settingsWindow = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_TOPMOST,
        wc.lpszClassName, L"NetSpeed Monitor Settings",
        WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        x, y, kSettingsWidth, kSettingsHeight, owner, nullptr, wc.hInstance, nullptr);
    if (g.settingsWindow) {
        EnableWindow(owner, FALSE);
        SetForegroundWindow(g.settingsWindow);
    }
}

LRESULT CALLBACK MainProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE:
        g.window = hwnd;
        g.tray.cbSize = sizeof(g.tray);
        g.tray.hWnd = hwnd;
        g.tray.uID = 1;
        g.tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
        g.tray.uCallbackMessage = kTrayMessage;
        g.tray.hIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(kAppIconId));
        StringCchCopyW(g.tray.szTip, ARRAYSIZE(g.tray.szTip), L"NetSpeed Monitor");
        Shell_NotifyIconW(NIM_ADD, &g.tray);
        SetTimer(hwnd, kTimerId, g.settings.refreshMs, nullptr);
        ApplyOverlayOpacity(g.settings.opacity);
        PositionOverlay(hwnd);
        if (g.settings.hidden) ShowWindow(hwnd, SW_HIDE);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_TIMER:
        if (wp == kTimerId) {
            // The taskbar can reclaim the topmost slot after it is clicked; restore
            // the overlay without activating it so it remains visible above the bar.
            SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
            UpdateOverlay(hwnd);
        }
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        HDC dc = BeginPaint(hwnd, &ps);
        if (g.settings.theme == 2) {
            EndPaint(hwnd, &ps);
            DrawTransparentOverlay(hwnd);
            return 0;
        }
        RECT rc{};
        GetClientRect(hwnd, &rc);
        COLORREF bg = g.settings.theme == 1 ? RGB(245,247,250) : RGB(32,38,42);
        COLORREF fg = g.settings.theme == 1 ? RGB(32,36,42) : RGB(241,243,245);
        HBRUSH brush = CreateSolidBrush(bg);
        FillRect(dc, &rc, brush);
        DeleteObject(brush);
        SetBkMode(dc, TRANSPARENT);
        HFONT font = CreateFontW(15, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
        HFONT old = static_cast<HFONT>(SelectObject(dc, font));
        DrawTextLine(dc, g.upText, 9, 1, g.settings.theme == 1 ? RGB(20,136,91) : RGB(101,214,166));
        DrawTextLine(dc, g.downText, 9, 19, fg);
        SelectObject(dc, old);
        DeleteObject(font);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_RBUTTONUP:
    case WM_CONTEXTMENU:
        ShowTrayMenu(hwnd);
        return 0;
    case WM_LBUTTONDBLCLK:
        ShowSettings(hwnd);
        return 0;
    case kTrayMessage:
        if (lp == WM_RBUTTONUP || lp == WM_CONTEXTMENU) ShowTrayMenu(hwnd);
        else if (lp == WM_LBUTTONDBLCLK) ShowSettings(hwnd);
        return 0;
    case WM_DISPLAYCHANGE:
        PositionOverlay(hwnd);
        return 0;
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        KillTimer(hwnd, kTimerId);
        Shell_NotifyIconW(NIM_DELETE, &g.tray);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_BAR_CLASSES};
    InitCommonControlsEx(&controls);
    LoadSettings();
    EnumerateAdapters();

    WNDCLASSW wc{};
    wc.lpfnWndProc = MainProc;
    wc.hInstance = instance;
    wc.lpszClassName = kClassName;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(kAppIconId));
    wc.hbrBackground = nullptr;
    wc.style = CS_DBLCLKS;
    RegisterClassW(&wc);

    HWND hwnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST |
        WS_EX_LAYERED | WS_EX_NOACTIVATE,
        kClassName, kAppName, WS_POPUP, 0, 0, kOverlayWidth, kOverlayHeight,
        nullptr, nullptr, instance, nullptr);
    if (!hwnd) return 1;
    ShowWindow(hwnd, SW_SHOWNOACTIVATE);
    UpdateWindow(hwnd);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}
