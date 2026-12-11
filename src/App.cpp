#include "App.h"
#include "resource.h"
#include <dwmapi.h>
#include <dbt.h>
#include <algorithm>
#include <cmath>

#ifndef WM_WTSSESSION_CHANGE
#define WM_WTSSESSION_CHANGE 0x02B1
#endif
#ifndef NOTIFY_FOR_THIS_SESSION
#define NOTIFY_FOR_THIS_SESSION 0
#endif
#ifndef WTS_SESSION_LOGON
#define WTS_SESSION_LOGON 0x5
#endif
#ifndef WTS_SESSION_UNLOCK
#define WTS_SESSION_UNLOCK 0x8
#endif

using WtsRegisterFn = BOOL(WINAPI*)(HWND, DWORD);
using WtsUnregisterFn = BOOL(WINAPI*)(HWND);

enum TrayMenuCmd {
    ID_TRAY_TOGGLE = 2001,
    ID_TRAY_STYLE_MAC,
    ID_TRAY_STYLE_IPHONE,
    ID_TRAY_SETTINGS,
    ID_TRAY_EXIT
};

static bool PointInRect(float x, float y, const D2D1_RECT_F& r) {
    return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
}

bool AuraBarApp::Initialize(HINSTANCE hInst) {
    m_hInst = hInst;
    m_cfg = AppConfig::Load();
    m_wakeMsg = RegisterWindowMessageW(L"AuraBarShowInstanceMsg");

    HICON appIcon = LoadIconW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON));
    WNDCLASSEXW wc{ sizeof(wc) };
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hIcon = appIcon;
    wc.hIconSm = appIcon;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = L"AuraBarOverlayClass";
    RegisterClassExW(&wc);

    // WS_EX_NOREDIRECTIONBITMAP: Máximo rendimiento con DirectComposition (alfa real por píxel)
    // WS_EX_LAYERED | WS_EX_TRANSPARENT: Click-through real entre procesos en Win32
    // WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE: Nunca roba foco ni sale en Alt+Tab
    DWORD exStyle = WS_EX_NOREDIRECTIONBITMAP | WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT;
    m_hwnd = CreateWindowExW(exStyle, wc.lpszClassName, L"AuraBar", WS_POPUP,
                             0, 0, 460, 165, nullptr, nullptr, hInst, this);
    if (!m_hwnd) return false;
    SetLayeredWindowAttributes(m_hwnd, 0, 255, LWA_ALPHA);

    PositionWindowOnMonitor();
    UINT pxW = static_cast<UINT>(WIN_DIP_W * m_dpi / 96.0f);
    UINT pxH = static_cast<UINT>(WIN_DIP_H * m_dpi / 96.0f);
    if (!m_renderer.Initialize(m_hwnd, pxW, pxH, m_dpi)) return false;

    // Inicializar estado base de energía antes de registrar notificaciones nativas
    SYSTEM_POWER_STATUS sps{};
    if (GetSystemPowerStatus(&sps) && (sps.BatteryFlag & 128) == 0 &&
        sps.BatteryLifePercent != 255 && sps.BatteryLifePercent <= 100) {
        int pct = static_cast<int>(sps.BatteryLifePercent);
        bool charging = (sps.ACLineStatus == 1);
        m_lastAcLineStatus = sps.ACLineStatus;
        m_hasInitializedPowerState = true;
        m_prevCharging = charging;
        m_notifiedOptimal80 = (charging && pct >= 80 && pct < 100);
        m_notifiedFull100 = (charging && pct >= 100);
        m_sysStatus.hasBattery = true;
        m_sysStatus.batteryPercent = pct;
        m_sysStatus.isCharging = charging;
    }
    m_powerAcDcNotify = RegisterPowerSettingNotification(
        m_hwnd, &GUID_ACDC_POWER_SOURCE, DEVICE_NOTIFY_WINDOW_HANDLE);
    m_powerBatteryNotify = RegisterPowerSettingNotification(
        m_hwnd, &GUID_BATTERY_PERCENTAGE_REMAINING, DEVICE_NOTIFY_WINDOW_HANDLE);

    m_prevCapsLock = (GetKeyState(VK_CAPITAL) & 1) != 0;
    m_deviceMonitor.Initialize(m_hwnd);

    m_wtsDll = GetModuleHandleW(L"wtsapi32.dll");
    if (!m_wtsDll) {
        m_wtsDll = LoadLibraryW(L"wtsapi32.dll");
        m_wtsLoadedByUs = (m_wtsDll != nullptr);
    }
    if (m_wtsDll) {
        auto regFn = reinterpret_cast<WtsRegisterFn>(GetProcAddress(m_wtsDll, "WTSRegisterSessionNotification"));
        if (regFn && regFn(m_hwnd, NOTIFY_FOR_THIS_SESSION)) {
            m_wtsRegistered = true;
        }
    }

    SYSTEMTIME st{};
    GetLocalTime(&st);
    m_lastClockMinute = st.wMinute;

    SetupTrayIcon();
    RegisterGlobalHotkey();

    m_audio.Start();
    m_media.Start();
    m_volumeLevel = m_audio.GetMasterVolume();

    m_lastFrame = std::chrono::steady_clock::now();
    m_lastSysQuery = m_lastFrame - std::chrono::seconds(10);
    m_pixelShiftTimer = m_lastFrame;

    // Timer ligero (60 ms) que mantiene el sistema reactivo cuando el bucle duerme en 0% CPU
    SetTimer(m_hwnd, TIMER_IDLE_ID, 60, nullptr);
    ShowWindow(m_hwnd, SW_SHOWNOACTIVATE);
    return true;
}

void AuraBarApp::PositionWindowOnMonitor() {
    m_monitor = SystemMonitor::GetMonitorByIndex(m_cfg.monitorIndex);
    UINT dpi = GetDpiForWindow(m_hwnd);
    if (dpi == 0) dpi = 96;
    m_dpi = static_cast<float>(dpi);

    int pxW = static_cast<int>(WIN_DIP_W * m_dpi / 96.0f);
    int pxH = static_cast<int>(WIN_DIP_H * m_dpi / 96.0f);
    int monW = m_monitor.bounds.right - m_monitor.bounds.left;
    int x = m_monitor.bounds.left + (monW - pxW) / 2;
    int y = m_monitor.bounds.top;

    SetWindowPos(m_hwnd, HWND_TOPMOST, x, y, pxW, pxH, SWP_NOACTIVATE);
    m_renderer.Resize(static_cast<UINT>(pxW), static_cast<UINT>(pxH), m_dpi);
}

void AuraBarApp::SetupTrayIcon() {
    m_trayIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_APP_ICON));
    if (!m_trayIcon) m_trayIcon = LoadIconW(nullptr, IDI_APPLICATION);
    m_nid.cbSize = sizeof(m_nid);
    m_nid.hWnd = m_hwnd;
    m_nid.uID = 1;
    m_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    m_nid.uCallbackMessage = WM_TRAYICON;
    m_nid.hIcon = m_trayIcon;
    wcscpy_s(m_nid.szTip, L"AuraBar - Dynamic Notch");
    Shell_NotifyIconW(NIM_ADD, &m_nid);
}

void AuraBarApp::ShowTrayMenu() {
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, ID_TRAY_TOGGLE, m_manualHidden ? L"Mostrar AuraBar" : L"Ocultar AuraBar");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING | (m_cfg.style == BarStyle::MacBookNotch ? MF_CHECKED : 0),
                ID_TRAY_STYLE_MAC, L"Estilo MacBook (Notch)");
    AppendMenuW(menu, MF_STRING | (m_cfg.style == BarStyle::IPhonePill ? MF_CHECKED : 0),
                ID_TRAY_STYLE_IPHONE, L"Estilo iPhone (Pill)");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, ID_TRAY_SETTINGS, L"Configuración y Atajo...");
    AppendMenuW(menu, MF_STRING, ID_TRAY_EXIT, L"Salir");

    POINT pt{};
    GetCursorPos(&pt);
    SetForegroundWindow(m_hwnd);
    TrackPopupMenu(menu, TPM_BOTTOMALIGN | TPM_LEFTALIGN, pt.x, pt.y, 0, m_hwnd, nullptr);
    DestroyMenu(menu);
}

void AuraBarApp::RegisterGlobalHotkey() {
    UnregisterHotKey(m_hwnd, HOTKEY_ID);
    RegisterHotKey(m_hwnd, HOTKEY_ID, m_cfg.hotkeyMods | MOD_NOREPEAT, m_cfg.hotkeyVk);
}

void AuraBarApp::ApplyConfig(const AppConfig& newCfg) {
    m_cfg = newCfg;
    RegisterGlobalHotkey();
    PositionWindowOnMonitor();
    m_animating = true;
}

void AuraBarApp::UpdateClickThrough(POINT cursorScreen) {
    RECT wr{};
    GetWindowRect(m_hwnd, &wr);
    float dipX = (cursorScreen.x - wr.left) * 96.0f / m_dpi;
    float dipY = (cursorScreen.y - wr.top) * 96.0f / m_dpi;

    bool ctrlHeld = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
    bool leftBtnDown = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
    bool rightBtnDown = (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
    // Evitar interceptar el cursor si el usuario ya está arrastrando otra ventana
    bool externalDrag = (leftBtnDown || rightBtnDown) && m_isClickThrough;

    bool visible = IsWindowVisible(m_hwnd) && (m_spOpacity.value > 0.15f);
    bool overPill = visible && !externalDrag && PointInRect(dipX, dipY, m_renderer.GetHitTargets().pillBounds);

    m_isHoveringPill = overPill && !ctrlHeld;
    if (!leftBtnDown) m_isMouseDown = false;
    if (!m_isHoveringPill && m_cursorInside) {
        m_cursorInside = false;
        m_trackingMouseLeave = false;
        m_isMouseDown = false;
    }

    // Click-Through dinámico: fuera de la píldora, con Ctrl o arrastrando ventanas, los clics pasan directo
    bool wantTransparent = !overPill || ctrlHeld;
    if (wantTransparent != m_isClickThrough) {
        m_isClickThrough = wantTransparent;
        LONG_PTR ex = GetWindowLongPtrW(m_hwnd, GWL_EXSTYLE);
        if (wantTransparent) ex |= WS_EX_TRANSPARENT;
        else ex &= ~WS_EX_TRANSPARENT;
        SetWindowLongPtrW(m_hwnd, GWL_EXSTYLE, ex);
        // Notificar a DWM de inmediato para actualizar el área click-through
        SetWindowPos(m_hwnd, nullptr, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    }
}

void AuraBarApp::UpdateLogic(float dt) {
    auto now = std::chrono::steady_clock::now();
    m_pomodoro.Update();

    // Consultar estado de sistema (pantalla completa, maximizadas, batería, red) cada 400 ms
    if (std::chrono::duration_cast<std::chrono::milliseconds>(now - m_lastSysQuery).count() >= 400) {
        m_sysStatus = SystemMonitor::QueryStatus(m_hwnd, m_monitor.handle);
        m_lastSysQuery = now;
    }

    // Protección OLED Pixel-Shift (desplaza 1 px cada 3 minutos)
    if (m_cfg.oledPixelShift) {
        if (std::chrono::duration_cast<std::chrono::seconds>(now - m_pixelShiftTimer).count() >= 180) {
            m_pixelShiftTimer = now;
            static int phase = 0;
            phase = (phase + 1) % 4;
            m_pixelShiftX = (phase == 1) ? 1.0f : (phase == 3 ? -1.0f : 0.0f);
            m_pixelShiftY = (phase == 2) ? 1.0f : 0.0f;
        }
    } else {
        m_pixelShiftX = m_pixelShiftY = 0.0f;
    }

    // Activación magnética anti-accidentes: solo el 20% central del borde superior durante 180 ms
    POINT pt{};
    GetCursorPos(&pt);
    UpdateClickThrough(pt);

    bool leftBtnDown = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
    int monW = m_monitor.bounds.right - m_monitor.bounds.left;
    int centerStart = m_monitor.bounds.left + static_cast<int>(monW * 0.40f);
    int centerEnd   = m_monitor.bounds.left + static_cast<int>(monW * 0.60f);
    // No desplegar por borde superior si el usuario está arrastrando una ventana con el ratón
    bool atTopCenter = !leftBtnDown &&
                       (pt.y <= m_monitor.bounds.top + 2 && pt.y >= m_monitor.bounds.top - 2 &&
                        pt.x >= centerStart && pt.x <= centerEnd);

    if (atTopCenter) {
        if (!m_inEdgeZone) {
            m_inEdgeZone = true;
            m_edgeHoverStart = now;
        } else if (std::chrono::duration_cast<std::chrono::milliseconds>(now - m_edgeHoverStart).count() >= 180) {
            m_edgeTriggered = true;
        }
    } else {
        m_inEdgeZone = false;
        if (!m_isHoveringPill) m_edgeTriggered = false;
    }

    MediaSnapshot media = m_media.GetSnapshot();
    if (media.thumbnailVersion != m_lastThumbVerSeen) {
        m_lastThumbVerSeen = media.thumbnailVersion;
        m_animating = true;
        InvalidateRect(m_hwnd, nullptr, FALSE);
    }
    bool volHudActive = (now < m_volumeHudUntil);
    bool powerHudActive = (m_powerHudMode != PowerHudMode::None && now < m_powerHudUntil);
    if (!powerHudActive && m_powerHudMode != PowerHudMode::None) {
        m_powerHudMode = PowerHudMode::None;
    }
    bool eventHudActive = (m_eventHud.active && now < m_eventHudUntil);
    if (!eventHudActive && m_eventHud.active && m_spEventHud.value <= 0.01f) {
        m_eventHud.active = false;
        m_eventHud.kind = EventHudKind::None;
    }

    // Detectar cambio de canción y transición Play/Pause para micro-animaciones
    if (media.isPlaying) {
        if (!m_prevMediaPlaying) {
            m_playWaveActive = true;
            m_playWaveProgress = 0.0f;
            m_animating = true;
        }
        if ((!m_prevMediaTitle.empty() || !m_prevMediaArtist.empty()) &&
            (media.title != m_prevMediaTitle || media.artist != m_prevMediaArtist)) {
            m_transitionTitle = m_prevMediaTitle;
            m_transitionArtist = m_prevMediaArtist;
            m_trackTransition = 0.0f;
            m_spWidth.velocity = std::clamp(m_spWidth.velocity + 140.0f, -220.0f, 220.0f);
            m_animating = true;
        }
        m_prevMediaTitle = media.title;
        m_prevMediaArtist = media.artist;
    }
    m_prevMediaPlaying = media.isPlaying;

    if (m_trackTransition < 1.0f) {
        m_trackTransition = std::min(1.0f, m_trackTransition + dt / 0.35f);
    }
    if (m_playWaveActive) {
        m_playWaveProgress += dt / 0.55f;
        if (m_playWaveProgress >= 1.0f) {
            m_playWaveProgress = 0.0f;
            m_playWaveActive = false;
        }
    }

    // Determinar visibilidad y expansión
    bool hideForFullscreen = m_sysStatus.isFullscreenApp;
    bool hideForMax = m_cfg.autoHideMaximized && m_sysStatus.isForegroundMaximized &&
                      !m_edgeTriggered && !m_isHoveringPill && !volHudActive && !powerHudActive && !eventHudActive;
    // Ocultar también cuando la reproducción está pausada (!media.isPlaying)
    bool hideForIdle = m_cfg.hideWhenIdle && !media.isPlaying && !m_pomodoro.IsActiveOrStarted() &&
                       !m_edgeTriggered && !m_isHoveringPill && !volHudActive && !powerHudActive && !eventHudActive;
    bool shouldHide = m_manualHidden || hideForFullscreen || hideForMax || hideForIdle;
    bool shouldExpand = !shouldHide && (m_isHoveringPill || m_edgeTriggered);

    // Suspender captura WASAPI cuando está oculto o pausado (0% CPU)
    m_audio.SetCaptureEnabled(!shouldHide && media.isPlaying);

    // Objetivos de física de resorte
    if (shouldHide) {
        m_spOpacity.target = 0.0f;
        m_spHeight.target = 6.0f;
        m_spWidth.target = 140.0f;
        m_spExpand.target = 0.0f;
        m_spTop.target = 0.0f;
    } else if (shouldExpand) {
        m_spOpacity.target = 1.0f;
        m_spWidth.target = media.isPlaying ? 396.0f : 420.0f;
        m_spHeight.target = 132.0f;
        m_spExpand.target = 1.0f;
        m_spTop.target = (m_cfg.style == BarStyle::MacBookNotch) ? 0.0f : 10.0f;
    } else if (eventHudActive) {
        m_spOpacity.target = 1.0f;
        if (media.isPlaying) {
            m_spWidth.target = 348.0f;
            m_spHeight.target = 40.0f;
        } else if (m_eventHud.kind == EventHudKind::CapsLockOn || m_eventHud.kind == EventHudKind::CapsLockOff ||
                   m_eventHud.kind == EventHudKind::MicMuted || m_eventHud.kind == EventHudKind::MicActive) {
            m_spWidth.target = 232.0f;
            m_spHeight.target = 36.0f;
        } else {
            m_spWidth.target = 288.0f;
            m_spHeight.target = 42.0f;
        }
        m_spExpand.target = 0.0f;
        m_spTop.target = (m_cfg.style == BarStyle::MacBookNotch) ? 0.0f : 10.0f;
    } else if (powerHudActive) {
        m_spOpacity.target = 1.0f;
        if (m_powerHudMode == PowerHudMode::Charging) {
            m_spWidth.target = media.hasSession ? 344.0f : 268.0f;
            m_spHeight.target = media.hasSession ? 40.0f : 44.0f;
        } else {
            m_spWidth.target = media.hasSession ? 336.0f : 244.0f;
            m_spHeight.target = 38.0f;
        }
        m_spExpand.target = 0.0f;
        m_spTop.target = (m_cfg.style == BarStyle::MacBookNotch) ? 0.0f : 10.0f;
    } else {
        m_spOpacity.target = 1.0f;
        if (media.isPlaying) {
            m_spWidth.target = 250.0f;
        } else if (m_pomodoro.IsActiveOrStarted()) {
            m_spWidth.target = 168.0f;
        } else {
            m_spWidth.target = m_sysStatus.hasBattery ? 254.0f : 194.0f;
        }
        m_spHeight.target = (m_cfg.style == BarStyle::MacBookNotch) ? 32.0f : 34.0f;
        m_spExpand.target = 0.0f;
        m_spTop.target = (m_cfg.style == BarStyle::MacBookNotch) ? 0.0f : 10.0f;
    }
    m_spVolHud.target = volHudActive ? 1.0f : 0.0f;
    m_spPowerHud.target = powerHudActive ? 1.0f : 0.0f;
    m_spEventHud.target = eventHudActive ? 1.0f : 0.0f;

    bool moving = false;
    moving |= m_spWidth.Update(dt);
    moving |= m_spHeight.Update(dt);
    moving |= m_spTop.Update(dt);
    moving |= m_spOpacity.Update(dt);
    moving |= m_spExpand.Update(dt);
    moving |= m_spVolHud.Update(dt);
    moving |= m_spPowerHud.Update(dt);
    moving |= m_spEventHud.Update(dt);
    m_animating = moving || (m_trackTransition < 1.0f) || m_playWaveActive;

    if (m_spPowerHud.value <= 0.01f && !powerHudActive) {
        m_displayPowerMode = PowerHudMode::None;
    }

    bool wantWindowVisible = !(shouldHide && m_spOpacity.value <= 0.01f);
    bool isWindowVisible = IsWindowVisible(m_hwnd) != FALSE;
    if (wantWindowVisible != isWindowVisible) {
        ShowWindow(m_hwnd, wantWindowVisible ? SW_SHOWNOACTIVATE : SW_HIDE);
    }

    // Marquee suave para títulos largos en modo compacto
    if (!shouldHide && !shouldExpand && media.hasSession && media.title.size() > 16) {
        m_marqueeOffset += 22.0f * dt;
        float maxScroll = static_cast<float>(media.title.size()) * 6.5f;
        if (m_marqueeOffset > maxScroll) m_marqueeOffset = -20.0f;
    } else {
        m_marqueeOffset = 0.0f;
    }

    // Construir estado y renderizar
    RenderState rs;
    rs.style = m_cfg.style;
    rs.dt = dt;
    rs.width = m_spWidth.value;
    rs.height = m_spHeight.value;
    rs.topOffset = m_spTop.value;
    rs.opacity = m_spOpacity.value;
    rs.expandProgress = m_spExpand.value;
    rs.marqueeOffset = std::max(0.0f, m_marqueeOffset);
    rs.pixelShiftX = m_pixelShiftX;
    rs.pixelShiftY = m_pixelShiftY;
    rs.volumeHudAlpha = m_spVolHud.value;
    rs.volumeLevel = m_volumeLevel;
    rs.powerMode = m_displayPowerMode;
    rs.powerHudAlpha = m_spPowerHud.value;
    rs.powerPulseTime = (m_displayPowerMode != PowerHudMode::None)
        ? std::chrono::duration<float>(now - m_powerHudStart).count()
        : 0.0f;
    rs.eventHud = m_eventHud;
    if (m_eventHud.active) {
        rs.eventHud.elapsedSec = std::chrono::duration<float>(now - m_eventHudStart).count();
    }
    rs.eventHudAlpha = m_spEventHud.value;
    rs.prevTitle = m_transitionTitle;
    rs.prevArtist = m_transitionArtist;
    rs.trackTransition = m_trackTransition;
    rs.playWaveActive = m_playWaveActive;
    rs.playWaveProgress = m_playWaveProgress;
    rs.cursorInside = m_cursorInside;
    rs.cursorDipX = m_cursorDipX;
    rs.cursorDipY = m_cursorDipY;
    rs.cursorDip = m_cursorInside ? D2D1::Point2F(m_cursorDipX, m_cursorDipY) : D2D1::Point2F(-1000.0f, -1000.0f);
    rs.isMouseDown = m_isMouseDown && m_cursorInside;
    rs.media = std::move(media);
    rs.sys = m_sysStatus;
    rs.bars = m_audio.GetBars();
    rs.pomodoro = m_pomodoro;

    m_renderer.Render(rs);
}

bool AuraBarApp::NeedsHighFps() const {
    auto now = std::chrono::steady_clock::now();
    if (m_animating) return true;
    if (m_renderer.IsAnimating()) return true;
    if (now < m_volumeHudUntil) return true;
    if (now < m_powerHudUntil) return true;
    if (m_eventHud.active && now < m_eventHudUntil) return true;
    if (m_trackTransition < 1.0f || m_playWaveActive) return true;
    if (m_spOpacity.value > 0.05f && m_media.GetSnapshot().isPlaying) return true;
    return false;
}

void AuraBarApp::TriggerEventHud(EventHudKind kind, const std::wstring& title, const std::wstring& subtitle,
                                 const D2D1_COLOR_F& accent, const D2D1_COLOR_F& secondary,
                                 int batteryPct, float durationSec) {
    auto now = std::chrono::steady_clock::now();
    m_powerHudMode = PowerHudMode::None;
    m_eventHud.active = true;
    m_eventHud.kind = kind;
    m_eventHud.title = title;
    m_eventHud.subtitle = subtitle;
    m_eventHud.accentColor = accent;
    m_eventHud.secondaryColor = secondary;
    m_eventHud.batteryPercent = batteryPct;
    m_eventHud.durationSec = durationSec;
    m_eventHud.elapsedSec = 0.0f;
    m_eventHudStart = now;
    m_eventHudUntil = now + std::chrono::milliseconds(static_cast<int>(durationSec * 1000.0f));
    m_animating = true;
}

void AuraBarApp::HandlePowerBroadcast(WPARAM wParam, LPARAM lParam) {
    if (wParam == PBT_POWERSETTINGCHANGE) {
        if (!lParam) return;
        const auto* pbs = reinterpret_cast<const POWERBROADCAST_SETTING*>(lParam);
        if (!IsEqualGUID(pbs->PowerSetting, GUID_ACDC_POWER_SOURCE) &&
            !IsEqualGUID(pbs->PowerSetting, GUID_BATTERY_PERCENTAGE_REMAINING)) {
            return;
        }
    } else if (wParam != PBT_APMPOWERSTATUSCHANGE) {
        return;
    }

    SYSTEM_POWER_STATUS sps{};
    if (!GetSystemPowerStatus(&sps)) return;

    // Ignorar silenciosamente equipos sin batería física (PC de escritorio)
    if ((sps.BatteryFlag & 128) != 0 || sps.BatteryLifePercent == 255 || sps.BatteryLifePercent > 100) {
        return;
    }

    int pct = static_cast<int>(sps.BatteryLifePercent);
    bool nowCharging = (sps.ACLineStatus == 1);
    m_sysStatus.hasBattery = true;
    m_sysStatus.batteryPercent = pct;
    m_sysStatus.isCharging = nowCharging;

    if (!m_hasInitializedPowerState) {
        m_hasInitializedPowerState = true;
        m_prevCharging = nowCharging;
        m_lastAcLineStatus = sps.ACLineStatus;
        m_notifiedOptimal80 = (nowCharging && pct >= 80 && pct < 100);
        m_notifiedFull100 = (nowCharging && pct >= 100);
        return;
    }

    D2D1_COLOR_F emerald = D2D1::ColorF(0.204f, 0.827f, 0.600f, 1.0f); // #34D399
    D2D1_COLOR_F cyan    = D2D1::ColorF(0.220f, 0.741f, 0.973f, 1.0f); // #38BDF8
    D2D1_COLOR_F amber   = D2D1::ColorF(0.984f, 0.749f, 0.141f, 1.0f); // #FBBF24
    D2D1_COLOR_F lowOrg  = D2D1::ColorF(0.961f, 0.620f, 0.043f, 1.0f); // #F59E0B

    if (!m_prevCharging && nowCharging) {
        m_lowBatteryAlerted = false;
        TriggerEventHud(EventHudKind::PowerCharging,
                        L"Cargando \u2022 " + std::to_wstring(pct) + L" %",
                        L"", emerald, emerald, pct, 2.0f);
    } else if (m_prevCharging && !nowCharging) {
        m_notifiedOptimal80 = false;
        m_notifiedFull100 = false;
        TriggerEventHud(EventHudKind::PowerUnplugged,
                        L"En bater\u00EDa \u2022 " + std::to_wstring(pct) + L" %",
                        L"", amber, D2D1::ColorF(0.796f, 0.835f, 0.882f, 1.0f), pct, 2.2f);
    } else if (nowCharging) {
        m_lowBatteryAlerted = false;
        if (pct >= 100 && !m_notifiedFull100) {
            m_notifiedFull100 = true;
            m_notifiedOptimal80 = true;
            TriggerEventHud(EventHudKind::PowerFull100,
                            L"Carga completa \u2022 100 %",
                            L"", cyan, emerald, 100, 2.6f);
        } else if (pct >= 80 && pct < 100 && !m_notifiedOptimal80) {
            m_notifiedOptimal80 = true;
            TriggerEventHud(EventHudKind::PowerOptimal80,
                            L"Carga \u00F3ptima \u2022 80 %",
                            L"", cyan, emerald, pct, 2.6f);
        }
    } else {
        if (pct <= 20) {
            if (!m_lowBatteryAlerted) {
                m_lowBatteryAlerted = true;
                TriggerEventHud(EventHudKind::PowerLowBattery,
                                L"Bater\u00EDa baja \u2022 " + std::to_wstring(pct) + L" %",
                                L"", lowOrg, lowOrg, pct, 2.5f);
            }
        } else {
            m_lowBatteryAlerted = false;
        }
    }

    m_prevCharging = nowCharging;
    m_lastAcLineStatus = sps.ACLineStatus;
}

void AuraBarApp::HandleDeviceChange(WPARAM wParam, LPARAM lParam) {
    if ((wParam != DBT_DEVICEARRIVAL && wParam != DBT_DEVICEREMOVECOMPLETE) || lParam == 0) {
        return;
    }
    const auto* hdr = reinterpret_cast<const DEV_BROADCAST_HDR*>(lParam);
    if (hdr->dbch_devicetype != DBT_DEVTYP_VOLUME) return;

    const auto* vol = reinterpret_cast<const DEV_BROADCAST_VOLUME*>(lParam);
    DWORD mask = vol->dbcv_unitmask;
    wchar_t driveLetter = L'?';
    for (int i = 0; i < 26; ++i) {
        if (mask & (1u << i)) {
            driveLetter = static_cast<wchar_t>(L'A' + i);
            break;
        }
    }
    if (driveLetter == L'?') return;

    std::wstring unit = std::wstring(L"Unidad ") + driveLetter + L":";
    if (wParam == DBT_DEVICEARRIVAL) {
        TriggerEventHud(EventHudKind::UsbConnected, L"USB conectado", unit,
                        D2D1::ColorF(0.220f, 0.741f, 0.973f, 1.0f),
                        D2D1::ColorF(0.220f, 0.741f, 0.973f, 1.0f), -1, 2.2f);
    } else {
        TriggerEventHud(EventHudKind::UsbRemoved, L"USB expulsado", unit,
                        D2D1::ColorF(0.984f, 0.749f, 0.141f, 1.0f),
                        D2D1::ColorF(0.984f, 0.749f, 0.141f, 1.0f), -1, 2.2f);
    }
}

void AuraBarApp::HandleWakeOrUnlock() {
    m_monitor = SystemMonitor::GetMonitorByIndex(m_cfg.monitorIndex);
    PositionWindowOnMonitor();
    SetTimer(m_hwnd, TIMER_IDLE_ID, 60, nullptr);
    auto now = std::chrono::steady_clock::now();
    m_lastFrame = now;
    m_lastSysQuery = now - std::chrono::seconds(10);
    m_animating = true;
    UpdateLogic(0.016f);
}

void AuraBarApp::HandleLeftClick(float dipX, float dipY) {
    if (m_spExpand.value < 0.6f) return;
    const auto& hits = m_renderer.GetHitTargets();

    if (PointInRect(dipX, dipY, hits.prevBtn)) {
        m_media.EnqueueCommand({ MediaCommandType::Previous });
    } else if (PointInRect(dipX, dipY, hits.playBtn)) {
        m_media.EnqueueCommand({ MediaCommandType::PlayPause });
    } else if (PointInRect(dipX, dipY, hits.nextBtn)) {
        m_media.EnqueueCommand({ MediaCommandType::Next });
    } else if (PointInRect(dipX, dipY, hits.progressBar)) {
        auto snap = m_media.GetSnapshot();
        if (snap.durationSec > 0.1) {
            float ratio = std::clamp((dipX - hits.progressBar.left) / (hits.progressBar.right - hits.progressBar.left), 0.0f, 1.0f);
            m_media.EnqueueCommand({ MediaCommandType::Seek, ratio * snap.durationSec });
        }
    } else if (PointInRect(dipX, dipY, hits.pomoToggleBtn)) {
        m_pomodoro.Toggle();
        m_animating = true;
    } else if (PointInRect(dipX, dipY, hits.pomoResetBtn)) {
        m_pomodoro.ResetOrSwitch();
        m_animating = true;
    }
}

int AuraBarApp::Run() {
    MSG msg{};
    while (true) {
        if (NeedsHighFps()) {
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                if (msg.message == WM_QUIT) return static_cast<int>(msg.wParam);
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
            auto now = std::chrono::steady_clock::now();
            float dt = std::chrono::duration<float>(now - m_lastFrame).count();
            m_lastFrame = now;
            UpdateLogic(dt);
            DwmFlush(); // Sincronización exacta con la tasa de refresco (120 / 165 Hz)
        } else {
            // Modo reposo 0% CPU: bloquea en cola de mensajes hasta un evento o tick de 60 ms
            BOOL res = GetMessageW(&msg, nullptr, 0, 0);
            if (res <= 0) return static_cast<int>(msg.wParam);
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
}

void AuraBarApp::Shutdown() {
    m_settings.Close();
    if (m_powerAcDcNotify) {
        UnregisterPowerSettingNotification(m_powerAcDcNotify);
        m_powerAcDcNotify = nullptr;
    }
    if (m_wtsRegistered && m_wtsDll) {
        auto unregFn = reinterpret_cast<WtsUnregisterFn>(GetProcAddress(m_wtsDll, "WTSUnRegisterSessionNotification"));
        if (unregFn) unregFn(m_hwnd);
        m_wtsRegistered = false;
    }
    if (m_wtsLoadedByUs && m_wtsDll) {
        FreeLibrary(m_wtsDll);
        m_wtsDll = nullptr;
        m_wtsLoadedByUs = false;
    }
    if (m_powerBatteryNotify) {
        UnregisterPowerSettingNotification(m_powerBatteryNotify);
        m_powerBatteryNotify = nullptr;
    }
    UnregisterHotKey(m_hwnd, HOTKEY_ID);
    Shell_NotifyIconW(NIM_DELETE, &m_nid);
    m_deviceMonitor.Shutdown();
    m_audio.Stop();
    m_media.Stop();
}

LRESULT CALLBACK AuraBarApp::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* self = reinterpret_cast<AuraBarApp*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = reinterpret_cast<AuraBarApp*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        return TRUE;
    }
    if (!self) return DefWindowProcW(hwnd, msg, wParam, lParam);

    switch (msg) {
    case WM_TIMER:
        if (wParam == TIMER_IDLE_ID) {
            bool capsOn = (GetKeyState(VK_CAPITAL) & 1) != 0;
            if (capsOn != self->m_prevCapsLock) {
                self->m_prevCapsLock = capsOn;
                if (capsOn) {
                    self->TriggerEventHud(EventHudKind::CapsLockOn, L"May\u00FAs ACTIVADO", L"",
                                          D2D1::ColorF(0.220f, 0.741f, 0.973f, 1.0f),
                                          D2D1::ColorF(0.220f, 0.741f, 0.973f, 1.0f), -1, 0.9f);
                } else {
                    self->TriggerEventHud(EventHudKind::CapsLockOff, L"May\u00FAs desactivado", L"",
                                          D2D1::ColorF(0.580f, 0.639f, 0.722f, 1.0f),
                                          D2D1::ColorF(0.580f, 0.639f, 0.722f, 1.0f), -1, 0.9f);
                }
            }
            if (!self->NeedsHighFps()) {
                SYSTEMTIME st{};
                GetLocalTime(&st);
                if (st.wMinute != self->m_lastClockMinute) {
                    self->m_lastClockMinute = st.wMinute;
                }
                if (self->m_spExpand.value > 0.15f && st.wSecond != self->m_lastExpandedSecond) {
                    self->m_lastExpandedSecond = st.wSecond;
                }
                auto now = std::chrono::steady_clock::now();
                float dt = std::chrono::duration<float>(now - self->m_lastFrame).count();
                self->m_lastFrame = now;
                self->UpdateLogic(std::min(dt, 0.033f));
            }
        }
        return 0;

    case WM_MOUSEMOVE: {
        self->m_cursorDipX = static_cast<short>(LOWORD(lParam)) * 96.0f / self->m_dpi;
        self->m_cursorDipY = static_cast<short>(HIWORD(lParam)) * 96.0f / self->m_dpi;
        self->m_cursorInside = true;
        if (!self->m_trackingMouseLeave) {
            TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, hwnd, 0 };
            if (TrackMouseEvent(&tme)) self->m_trackingMouseLeave = true;
        }
        if (!self->NeedsHighFps()) {
            self->UpdateLogic(0.0f);
        }
        return 0;
    }

    case WM_MOUSELEAVE:
        self->m_cursorInside = false;
        self->m_trackingMouseLeave = false;
        self->m_isMouseDown = false;
        self->m_isHoveringPill = false;
        self->m_edgeTriggered = false;
        self->m_animating = true;
        return 0;

    case WM_DEVICECHANGE:
        self->HandleDeviceChange(wParam, lParam);
        return TRUE;

    case DeviceMonitor::WM_APP_AUDIO_EVENT: {
        auto events = self->m_deviceMonitor.DrainAudioEvents();
        for (const auto& ev : events) {
            std::wstring devName = ev.friendlyName.empty() ? L"Audio" : ev.friendlyName;
            if (ev.kind == AudioDeviceKind::Bluetooth) {
                if (ev.isConnected) {
                    self->TriggerEventHud(EventHudKind::BluetoothConnected, devName, L"Conectado",
                                          D2D1::ColorF(0.220f, 0.741f, 0.973f, 1.0f),
                                          D2D1::ColorF(0.204f, 0.827f, 0.600f, 1.0f),
                                          ev.batteryPercent, 2.5f);
                } else {
                    self->TriggerEventHud(EventHudKind::BluetoothDisconnected, devName, L"Desconectado",
                                          D2D1::ColorF(0.984f, 0.749f, 0.141f, 1.0f),
                                          D2D1::ColorF(0.580f, 0.639f, 0.722f, 1.0f),
                                          -1, 2.5f);
                }
            } else {
                if (ev.isConnected) {
                    self->TriggerEventHud(EventHudKind::WiredAudioConnected, devName, L"Conectado",
                                          D2D1::ColorF(0.204f, 0.827f, 0.600f, 1.0f),
                                          D2D1::ColorF(0.204f, 0.827f, 0.600f, 1.0f),
                                          -1, 2.5f);
                } else {
                    self->TriggerEventHud(EventHudKind::WiredAudioDisconnected, devName, L"Desconectado",
                                          D2D1::ColorF(0.984f, 0.749f, 0.141f, 1.0f),
                                          D2D1::ColorF(0.580f, 0.639f, 0.722f, 1.0f),
                                          -1, 2.5f);
                }
            }
        }
        return 0;
    }

    case DeviceMonitor::WM_APP_MIC_EVENT: {
        bool muted = false;
        if (self->m_deviceMonitor.ConsumeMicMuteEvent(muted)) {
            if (muted) {
                self->TriggerEventHud(EventHudKind::MicMuted, L"Micr\u00F3fono silenciado", L"",
                                      D2D1::ColorF(0.973f, 0.443f, 0.443f, 1.0f),
                                      D2D1::ColorF(0.973f, 0.443f, 0.443f, 1.0f), -1, 1.1f);
            } else {
                self->TriggerEventHud(EventHudKind::MicActive, L"Micr\u00F3fono activo", L"",
                                      D2D1::ColorF(0.204f, 0.827f, 0.600f, 1.0f),
                                      D2D1::ColorF(0.204f, 0.827f, 0.600f, 1.0f), -1, 1.1f);
            }
        }
        return 0;
    }

    case WM_HOTKEY:
        if (wParam == HOTKEY_ID) {
            self->m_manualHidden = !self->m_manualHidden;
            self->m_animating = true;
        }
        return 0;

    case WM_NCHITTEST: {
        int screenX = static_cast<int>(static_cast<short>(LOWORD(lParam)));
        int screenY = static_cast<int>(static_cast<short>(HIWORD(lParam)));
        RECT wr{};
        GetWindowRect(hwnd, &wr);
        float dipX = (screenX - wr.left) * 96.0f / self->m_dpi;
        float dipY = (screenY - wr.top) * 96.0f / self->m_dpi;

        bool ctrlHeld = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
        bool leftDown = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
        bool visible = self->m_spOpacity.value > 0.15f;

        // Dejar pasar clics fuera de la píldora, al mantener Ctrl o al arrastrar otra ventana
        if (!visible || ctrlHeld || (leftDown && self->m_isClickThrough) ||
            !PointInRect(dipX, dipY, self->m_renderer.GetHitTargets().pillBounds)) {
            return HTTRANSPARENT;
        }
        return HTCLIENT;
    }

    case WM_LBUTTONDOWN:
        self->m_cursorDipX = static_cast<short>(LOWORD(lParam)) * 96.0f / self->m_dpi;
        self->m_cursorDipY = static_cast<short>(HIWORD(lParam)) * 96.0f / self->m_dpi;
        self->m_cursorInside = true;
        self->m_isMouseDown = true;
        if (!self->NeedsHighFps()) {
            self->UpdateLogic(0.0f);
        }
        return 0;

    case WM_LBUTTONUP: {
        self->m_isMouseDown = false;
        float dipX = static_cast<short>(LOWORD(lParam)) * 96.0f / self->m_dpi;
        float dipY = static_cast<short>(HIWORD(lParam)) * 96.0f / self->m_dpi;
        self->HandleLeftClick(dipX, dipY);
        if (!self->NeedsHighFps()) {
            self->UpdateLogic(0.0f);
        }
        return 0;
    }

    case WM_RBUTTONUP:
        // Clic derecho rápido sobre el Notch: Play/Pause sin robar foco
        self->m_media.EnqueueCommand({ MediaCommandType::PlayPause });
        return 0;

    case WM_MOUSEWHEEL: {
        short delta = GET_WHEEL_DELTA_WPARAM(wParam);
        float step = (delta > 0) ? 0.05f : -0.05f;
        self->m_volumeLevel = self->m_audio.AdjustMasterVolume(step);
        self->m_volumeHudUntil = std::chrono::steady_clock::now() + std::chrono::milliseconds(1500);
        self->m_animating = true;
        return 0;
    }

    case WM_TRAYICON:
        if (lParam == WM_RBUTTONUP || lParam == WM_CONTEXTMENU) {
            self->ShowTrayMenu();
        } else if (lParam == WM_LBUTTONDBLCLK) {
            self->m_settings.Show(self->m_hInst, self->m_cfg, [self](const AppConfig& c) { self->ApplyConfig(c); });
        }
        return 0;

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case ID_TRAY_TOGGLE:
            self->m_manualHidden = !self->m_manualHidden;
            self->m_animating = true;
            break;
        case ID_TRAY_STYLE_MAC:
            self->m_cfg.style = BarStyle::MacBookNotch;
            self->m_cfg.Save();
            self->m_animating = true;
            break;
        case ID_TRAY_STYLE_IPHONE:
            self->m_cfg.style = BarStyle::IPhonePill;
            self->m_cfg.Save();
            self->m_animating = true;
            break;
        case ID_TRAY_SETTINGS:
            self->m_settings.Show(self->m_hInst, self->m_cfg, [self](const AppConfig& c) { self->ApplyConfig(c); });
            break;
        case ID_TRAY_EXIT:
            PostQuitMessage(0);
            break;
        }
        return 0;

    case WM_POWERBROADCAST:
        if (wParam == PBT_APMSUSPEND) {
            self->m_lastFrame = std::chrono::steady_clock::now();
        } else if (wParam == PBT_APMRESUMEAUTOMATIC || wParam == PBT_APMRESUMESUSPEND) {
            self->HandleWakeOrUnlock();
        } else if (wParam == PBT_APMPOWERSTATUSCHANGE || wParam == PBT_POWERSETTINGCHANGE) {
            self->HandlePowerBroadcast(wParam, lParam);
        }
        return TRUE;

    case WM_WTSSESSION_CHANGE:
        if (wParam == WTS_SESSION_UNLOCK || wParam == WTS_SESSION_LOGON) {
            self->HandleWakeOrUnlock();
        }
        return 0;

    case WM_DPICHANGED:
    case WM_DISPLAYCHANGE:
        self->PositionWindowOnMonitor();
        self->m_animating = true;
        return 0;

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    if (self->m_wakeMsg != 0 && msg == self->m_wakeMsg) {
        self->m_manualHidden = false;
        self->m_animating = true;
        ShowWindow(hwnd, SW_SHOWNOACTIVATE);
        self->UpdateLogic(0.016f);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}