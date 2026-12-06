#include "SettingsWindow.h"
#include "SystemMonitor.h"
#include "resource.h"
#include <commctrl.h>
#include <cmath>
#include <algorithm>

static constexpr int ID_BTN_SAVE = 1001;
static constexpr int ID_BTN_CANCEL = 1002;

static UINT ResolveEffectiveDpi(HWND hwnd) {
    HMONITOR hMon = nullptr;
    if (hwnd && IsWindow(hwnd)) {
        hMon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    } else {
        POINT pt{};
        GetCursorPos(&pt);
        hMon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    }

    // Consultar el DPI efectivo real del monitor vía shcore.dll
    using GetDpiForMonitorFn = HRESULT(WINAPI*)(HMONITOR, int, UINT*, UINT*);
    static GetDpiForMonitorFn pGetDpiForMonitor = []() -> GetDpiForMonitorFn {
        HMODULE hShcore = GetModuleHandleW(L"shcore.dll");
        if (!hShcore) hShcore = LoadLibraryW(L"shcore.dll");
        return hShcore
            ? reinterpret_cast<GetDpiForMonitorFn>(GetProcAddress(hShcore, "GetDpiForMonitor"))
            : nullptr;
    }();

    if (pGetDpiForMonitor && hMon) {
        UINT dpiX = 96, dpiY = 96;
        if (SUCCEEDED(pGetDpiForMonitor(hMon, 0 /* MDT_EFFECTIVE_DPI */, &dpiX, &dpiY)) && dpiX > 0) {
            return dpiX;
        }
    }
    if (hwnd && IsWindow(hwnd)) {
        UINT winDpi = GetDpiForWindow(hwnd);
        if (winDpi > 0) return winDpi;
    }
    HDC hdc = GetDC(nullptr);
    int sysDpi = hdc ? GetDeviceCaps(hdc, LOGPIXELSX) : 96;
    if (hdc) ReleaseDC(nullptr, hdc);
    return (sysDpi > 0) ? static_cast<UINT>(sysDpi) : 96u;
}

int SettingsWindow::Scaled(int dip) const {
    return static_cast<int>(std::lround(static_cast<float>(dip) * m_scale));
}

void SettingsWindow::Show(HINSTANCE hInst, const AppConfig& currentCfg, std::function<void(const AppConfig&)> onApply) {
    m_cfg = currentCfg;
    m_onApply = std::move(onApply);
    m_recordingHotkey = false;

    if (m_hwnd && IsWindow(m_hwnd)) {
        if (IsIconic(m_hwnd)) ShowWindow(m_hwnd, SW_RESTORE);
        CenterAndSizeWindow(m_hwnd, true);
        RecreateFonts();
        LayoutControls(m_hwnd);
        SetForegroundWindow(m_hwnd);
        return;
    }

    UINT dpi = ResolveEffectiveDpi(nullptr);
    m_scale = std::max(1.0f, static_cast<float>(dpi) / 96.0f);

    HICON appIcon = LoadIconW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON));
    HICON appIconSmall = reinterpret_cast<HICON>(LoadImageW(
        hInst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON),
        LR_DEFAULTCOLOR | LR_SHARED));

    WNDCLASSEXW wc{ sizeof(wc) };
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hIcon = appIcon;
    wc.hIconSm = appIconSmall ? appIconSmall : appIcon;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = L"AuraBarSettingsClass";
    RegisterClassExW(&wc);

    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
    DWORD exStyle = WS_EX_TOPMOST;
    RECT rc{ 0, 0, Scaled(BASE_CLIENT_W), Scaled(BASE_CLIENT_H) };
    AdjustWindowRectExForDpi(&rc, style, FALSE, exStyle, dpi);

    int winW = std::max(Scaled(BASE_CLIENT_W), static_cast<int>(rc.right - rc.left));
    int winH = std::max(Scaled(BASE_CLIENT_H), static_cast<int>(rc.bottom - rc.top));

    POINT pt{};
    GetCursorPos(&pt);
    HMONITOR hMon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{ sizeof(mi) };
    RECT workArea{ 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN) };
    if (GetMonitorInfoW(hMon, &mi)) workArea = mi.rcWork;

    int x = workArea.left + ((workArea.right - workArea.left) - winW) / 2;
    int y = workArea.top + ((workArea.bottom - workArea.top) - winH) / 2;

    m_hwnd = CreateWindowExW(
        exStyle,
        wc.lpszClassName,
        L"Configuración de AuraBar",
        style,
        x, y, winW, winH,
        nullptr, nullptr, hInst, this);
    if (!m_hwnd) return;

    if (appIcon) SendMessageW(m_hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(appIcon));
    if (appIconSmall || appIcon) {
        SendMessageW(m_hwnd, WM_SETICON, ICON_SMALL,
                     reinterpret_cast<LPARAM>(appIconSmall ? appIconSmall : appIcon));
    }

    CenterAndSizeWindow(m_hwnd, false);
    RecreateFonts();
    LayoutControls(m_hwnd);
    ShowWindow(m_hwnd, SW_SHOW);
    UpdateWindow(m_hwnd);
}

void SettingsWindow::Close() {
    if (m_hwnd && IsWindow(m_hwnd)) DestroyWindow(m_hwnd);
    m_hwnd = nullptr;
}

void SettingsWindow::RecreateFonts() {
    if (m_font) { DeleteObject(m_font); m_font = nullptr; }
    if (m_fontBold) { DeleteObject(m_fontBold); m_fontBold = nullptr; }
    if (m_fontSmall) { DeleteObject(m_fontSmall); m_fontSmall = nullptr; }

    int mainH = -std::max(12, Scaled(16));
    int smallH = -std::max(10, Scaled(13));

    m_font = CreateFontW(mainH, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                         OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    m_fontBold = CreateFontW(mainH, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                             OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    m_fontSmall = CreateFontW(smallH, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                              OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");

    auto applyMain = [&](HWND c) { if (c) SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(m_font), TRUE); };
    auto applyBold = [&](HWND c) { if (c) SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(m_fontBold), TRUE); };
    auto applySmall = [&](HWND c) { if (c) SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(m_fontSmall), TRUE); };

    applyBold(m_grpAppearance);
    applyMain(m_lblStyle);
    applyMain(m_cmbStyle);
    applyMain(m_lblMonitor);
    applyMain(m_cmbMonitor);

    applyBold(m_grpHotkey);
    applyMain(m_lblHotkey);
    applyMain(m_edtHotkey);
    applySmall(m_lblHotkeyHint);

    applyBold(m_grpBehavior);
    applyMain(m_chkHideMax);
    applyMain(m_chkHideIdle);
    applyMain(m_chkOled);
    applyMain(m_chkStartup);

    applyBold(m_grpPomodoro);
    applySmall(m_lblPomodoroInfo);

    applyBold(m_btnSave);
    applyMain(m_btnCancel);
}

void SettingsWindow::CenterAndSizeWindow(HWND hwnd, bool preservePosition) {
    UINT dpi = ResolveEffectiveDpi(hwnd);
    m_scale = std::max(1.0f, static_cast<float>(dpi) / 96.0f);

    DWORD style = static_cast<DWORD>(GetWindowLongPtrW(hwnd, GWL_STYLE));
    DWORD exStyle = static_cast<DWORD>(GetWindowLongPtrW(hwnd, GWL_EXSTYLE));

    RECT rc{ 0, 0, Scaled(BASE_CLIENT_W), Scaled(BASE_CLIENT_H) };
    AdjustWindowRectExForDpi(&rc, style, FALSE, exStyle, dpi);

    int winW = std::max(Scaled(BASE_CLIENT_W), static_cast<int>(rc.right - rc.left));
    int winH = std::max(Scaled(BASE_CLIENT_H), static_cast<int>(rc.bottom - rc.top));

    if (preservePosition) {
        RECT cur{};
        GetWindowRect(hwnd, &cur);
        SetWindowPos(hwnd, nullptr, cur.left, cur.top, winW, winH, SWP_NOZORDER | SWP_NOACTIVATE);
    } else {
        HMONITOR hMon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi{ sizeof(mi) };
        RECT workArea{ 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN) };
        if (GetMonitorInfoW(hMon, &mi)) {
            workArea = mi.rcWork;
        }
        int x = workArea.left + ((workArea.right - workArea.left) - winW) / 2;
        int y = workArea.top + ((workArea.bottom - workArea.top) - winH) / 2;
        SetWindowPos(hwnd, HWND_TOPMOST, x, y, winW, winH, SWP_NOACTIVATE);
    }
}

void SettingsWindow::LayoutControls(HWND hwnd) {
    UINT dpi = ResolveEffectiveDpi(hwnd);
    m_scale = std::max(1.0f, static_cast<float>(dpi) / 96.0f);

    auto move = [&](HWND c, int x, int y, int w, int h) {
        if (c) MoveWindow(c, Scaled(x), Scaled(y), Scaled(w), Scaled(h), TRUE);
    };

    // Sección 1: Estilo visual y monitor
    move(m_grpAppearance, 20, 14, 500, 106);
    move(m_lblStyle,      36, 44, 162, 24);
    move(m_cmbStyle,     206, 40, 296, 140);
    move(m_lblMonitor,    36, 80, 162, 24);
    move(m_cmbMonitor,   206, 76, 296, 160);

    // Sección 2: Atajo global
    move(m_grpHotkey,    20, 132, 500, 92);
    move(m_lblHotkey,    36, 162, 162, 24);
    move(m_edtHotkey,   206, 157, 296, 28);
    move(m_lblHotkeyHint,36, 193, 466, 20);

    // Sección 3: Comportamiento y ocultamiento
    move(m_grpBehavior,  20, 236, 500, 144);
    move(m_chkHideMax,   36, 262, 468, 24);
    move(m_chkHideIdle,  36, 290, 468, 24);
    move(m_chkOled,      36, 318, 468, 24);
    move(m_chkStartup,   36, 346, 468, 24);

    // Sección 4: Pomodoro
    move(m_grpPomodoro,    20, 392, 500, 56);
    move(m_lblPomodoroInfo,36, 415, 468, 22);

    // Botones inferiores alineados a la derecha
    move(m_btnSave,   264, 458, 146, 32);
    move(m_btnCancel, 420, 458, 100, 32);

    InvalidateRect(hwnd, nullptr, TRUE);
}

void SettingsWindow::CreateControls(HWND hwnd) {
    UINT dpi = ResolveEffectiveDpi(hwnd);
    m_scale = std::max(1.0f, static_cast<float>(dpi) / 96.0f);

    HINSTANCE hInst = GetModuleHandleW(nullptr);

    // 1. Estilo visual
    m_grpAppearance = CreateWindowW(L"BUTTON", L"Estilo visual", WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
                                    0, 0, 0, 0, hwnd, nullptr, hInst, nullptr);
    m_lblStyle = CreateWindowW(L"STATIC", L"Estilo de barra:", WS_CHILD | WS_VISIBLE,
                               0, 0, 0, 0, hwnd, nullptr, hInst, nullptr);
    m_cmbStyle = CreateWindowW(L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST,
                               0, 0, 0, 0, hwnd, nullptr, hInst, nullptr);
    SendMessageW(m_cmbStyle, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"MacBook Notch (Anclado)"));
    SendMessageW(m_cmbStyle, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"iPhone Dynamic Island"));
    SendMessageW(m_cmbStyle, CB_SETCURSEL, static_cast<WPARAM>(m_cfg.style), 0);

    m_lblMonitor = CreateWindowW(L"STATIC", L"Monitor:", WS_CHILD | WS_VISIBLE,
                                 0, 0, 0, 0, hwnd, nullptr, hInst, nullptr);
    m_cmbMonitor = CreateWindowW(L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST,
                                 0, 0, 0, 0, hwnd, nullptr, hInst, nullptr);
    auto monitors = SystemMonitor::EnumerateMonitors();
    for (const auto& m : monitors) {
        SendMessageW(m_cmbMonitor, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(m.name.c_str()));
    }
    SendMessageW(m_cmbMonitor, CB_SETCURSEL,
                 (m_cfg.monitorIndex >= 0 && m_cfg.monitorIndex < static_cast<int>(monitors.size())) ? m_cfg.monitorIndex : 0, 0);

    // 2. Atajo global
    m_grpHotkey = CreateWindowW(L"BUTTON", L"Atajo global", WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
                                0, 0, 0, 0, hwnd, nullptr, hInst, nullptr);
    m_lblHotkey = CreateWindowW(L"STATIC", L"Ocultar / mostrar:", WS_CHILD | WS_VISIBLE,
                                0, 0, 0, 0, hwnd, nullptr, hInst, nullptr);
    m_edtHotkey = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT",
                                  AppConfig::FormatHotkey(m_cfg.hotkeyMods, m_cfg.hotkeyVk).c_str(),
                                  WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_READONLY | ES_CENTER,
                                  0, 0, 0, 0, hwnd, nullptr, hInst, nullptr);
    SetWindowSubclass(m_edtHotkey, HotkeyEditProc, 1, reinterpret_cast<DWORD_PTR>(this));
    m_lblHotkeyHint = CreateWindowW(L"STATIC", L"Haz clic en el recuadro y presiona tu combinación de teclas.",
                                    WS_CHILD | WS_VISIBLE, 0, 0, 0, 0, hwnd, nullptr, hInst, nullptr);

    // 3. Comportamiento y ocultamiento
    m_grpBehavior = CreateWindowW(L"BUTTON", L"Comportamiento y ocultamiento", WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
                                  0, 0, 0, 0, hwnd, nullptr, hInst, nullptr);
    m_chkHideMax = CreateWindowW(L"BUTTON", L"Ocultar al maximizar ventanas (abrir en borde superior)",
                                 WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
                                 0, 0, 0, 0, hwnd, nullptr, hInst, nullptr);
    SendMessageW(m_chkHideMax, BM_SETCHECK, m_cfg.autoHideMaximized ? BST_CHECKED : BST_UNCHECKED, 0);

    m_chkHideIdle = CreateWindowW(L"BUTTON", L"Ocultar totalmente cuando no hay música",
                                  WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
                                  0, 0, 0, 0, hwnd, nullptr, hInst, nullptr);
    SendMessageW(m_chkHideIdle, BM_SETCHECK, m_cfg.hideWhenIdle ? BST_CHECKED : BST_UNCHECKED, 0);

    m_chkOled = CreateWindowW(L"BUTTON", L"Protección OLED (Pixel-Shift sutil)",
                              WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
                              0, 0, 0, 0, hwnd, nullptr, hInst, nullptr);
    SendMessageW(m_chkOled, BM_SETCHECK, m_cfg.oledPixelShift ? BST_CHECKED : BST_UNCHECKED, 0);

    m_chkStartup = CreateWindowW(L"BUTTON", L"Iniciar automáticamente con Windows",
                                 WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
                                 0, 0, 0, 0, hwnd, nullptr, hInst, nullptr);
    SendMessageW(m_chkStartup, BM_SETCHECK, m_cfg.startWithWindows ? BST_CHECKED : BST_UNCHECKED, 0);

    // 4. Pomodoro
    m_grpPomodoro = CreateWindowW(L"BUTTON", L"Pomodoro", WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
                                  0, 0, 0, 0, hwnd, nullptr, hInst, nullptr);
    m_lblPomodoroInfo = CreateWindowW(L"STATIC",
                                      L"Temporizador integrado: 25 min enfoque / 5 min descanso (en isla expandida).",
                                      WS_CHILD | WS_VISIBLE, 0, 0, 0, 0, hwnd, nullptr, hInst, nullptr);

    // Botones
    m_btnSave = CreateWindowW(L"BUTTON", L"Guardar y Aplicar",
                              WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                              0, 0, 0, 0, hwnd, reinterpret_cast<HMENU>(ID_BTN_SAVE), hInst, nullptr);
    m_btnCancel = CreateWindowW(L"BUTTON", L"Cancelar",
                                WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                                0, 0, 0, 0, hwnd, reinterpret_cast<HMENU>(ID_BTN_CANCEL), hInst, nullptr);

    RecreateFonts();
    LayoutControls(hwnd);
}

LRESULT CALLBACK SettingsWindow::HotkeyEditProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam,
                                                UINT_PTR uIdSubclass, DWORD_PTR dwRefData) {
    auto* self = reinterpret_cast<SettingsWindow*>(dwRefData);
    if (msg == WM_LBUTTONDOWN || msg == WM_SETFOCUS) {
        self->m_recordingHotkey = true;
        SetWindowTextW(hwnd, L"Presiona combinación...");
    } else if (msg == WM_KILLFOCUS) {
        self->m_recordingHotkey = false;
        SetWindowTextW(hwnd, AppConfig::FormatHotkey(self->m_cfg.hotkeyMods, self->m_cfg.hotkeyVk).c_str());
    } else if ((msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN) && self->m_recordingHotkey) {
        UINT vk = static_cast<UINT>(wParam);
        if (vk != VK_CONTROL && vk != VK_SHIFT && vk != VK_MENU && vk != VK_LWIN && vk != VK_RWIN) {
            UINT mods = 0;
            if (GetKeyState(VK_CONTROL) & 0x8000) mods |= MOD_CONTROL;
            if (GetKeyState(VK_MENU) & 0x8000)    mods |= MOD_ALT;
            if (GetKeyState(VK_SHIFT) & 0x8000)   mods |= MOD_SHIFT;
            if ((GetKeyState(VK_LWIN) & 0x8000) || (GetKeyState(VK_RWIN) & 0x8000)) mods |= MOD_WIN;

            if (mods != 0 || (vk >= VK_F1 && vk <= VK_F12)) {
                self->m_cfg.hotkeyMods = mods;
                self->m_cfg.hotkeyVk = vk;
                self->m_recordingHotkey = false;
                SetWindowTextW(hwnd, AppConfig::FormatHotkey(mods, vk).c_str());
            }
        }
        return 0;
    } else if (msg == WM_NCDESTROY) {
        RemoveWindowSubclass(hwnd, HotkeyEditProc, uIdSubclass);
    }
    return DefSubclassProc(hwnd, msg, wParam, lParam);
}

void SettingsWindow::ReadAndApply(HWND hwnd) {
    int styleIdx = static_cast<int>(SendMessageW(m_cmbStyle, CB_GETCURSEL, 0, 0));
    m_cfg.style = (styleIdx == 1) ? BarStyle::IPhonePill : BarStyle::MacBookNotch;
    m_cfg.monitorIndex = static_cast<int>(SendMessageW(m_cmbMonitor, CB_GETCURSEL, 0, 0));
    m_cfg.autoHideMaximized = (SendMessageW(m_chkHideMax, BM_GETCHECK, 0, 0) == BST_CHECKED);
    m_cfg.hideWhenIdle = (SendMessageW(m_chkHideIdle, BM_GETCHECK, 0, 0) == BST_CHECKED);
    m_cfg.oledPixelShift = (SendMessageW(m_chkOled, BM_GETCHECK, 0, 0) == BST_CHECKED);
    m_cfg.startWithWindows = (SendMessageW(m_chkStartup, BM_GETCHECK, 0, 0) == BST_CHECKED);

    m_cfg.Save();
    m_cfg.ApplyStartupRegistry();
    if (m_onApply) m_onApply(m_cfg);
    DestroyWindow(hwnd);
}

LRESULT CALLBACK SettingsWindow::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* self = reinterpret_cast<SettingsWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = reinterpret_cast<SettingsWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        return TRUE;
    }
    if (!self) return DefWindowProcW(hwnd, msg, wParam, lParam);

    switch (msg) {
    case WM_CREATE:
        self->CreateControls(hwnd);
        return 0;

    case WM_DPICHANGED: {
        UINT dpi = ResolveEffectiveDpi(hwnd);
        if (dpi == 0) dpi = HIWORD(wParam);
        if (dpi == 0) dpi = 96;
        self->m_scale = std::max(1.0f, static_cast<float>(dpi) / 96.0f);
        self->RecreateFonts();

        const auto* suggested = reinterpret_cast<const RECT*>(lParam);
        DWORD style = static_cast<DWORD>(GetWindowLongPtrW(hwnd, GWL_STYLE));
        DWORD exStyle = static_cast<DWORD>(GetWindowLongPtrW(hwnd, GWL_EXSTYLE));
        RECT rc{ 0, 0, self->Scaled(BASE_CLIENT_W), self->Scaled(BASE_CLIENT_H) };
        AdjustWindowRectExForDpi(&rc, style, FALSE, exStyle, dpi);
        int winW = std::max(self->Scaled(BASE_CLIENT_W), static_cast<int>(rc.right - rc.left));
        int winH = std::max(self->Scaled(BASE_CLIENT_H), static_cast<int>(rc.bottom - rc.top));
        int x = suggested ? suggested->left : 0;
        int y = suggested ? suggested->top : 0;
        SetWindowPos(hwnd, nullptr, x, y, winW, winH,
                     (suggested ? 0 : SWP_NOMOVE) | SWP_NOZORDER | SWP_NOACTIVATE);
        self->LayoutControls(hwnd);
        return 0;
    }

    case WM_CTLCOLORSTATIC: {
        HDC hdc = reinterpret_cast<HDC>(wParam);
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, GetSysColor(COLOR_WINDOWTEXT));
        return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_WINDOW));
    }

    case WM_COMMAND:
        if (LOWORD(wParam) == ID_BTN_SAVE) { self->ReadAndApply(hwnd); return 0; }
        if (LOWORD(wParam) == ID_BTN_CANCEL) { DestroyWindow(hwnd); return 0; }
        break;

    case WM_DESTROY:
        if (self->m_font) { DeleteObject(self->m_font); self->m_font = nullptr; }
        if (self->m_fontBold) { DeleteObject(self->m_fontBold); self->m_fontBold = nullptr; }
        if (self->m_fontSmall) { DeleteObject(self->m_fontSmall); self->m_fontSmall = nullptr; }
        self->m_hwnd = nullptr;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}