#pragma once
#include <windows.h>
#include <shellapi.h>
#include <chrono>

#include "Config.h"
#include "Spring.h"
#include "Pomodoro.h"
#include "SystemMonitor.h"
#include "AudioEngine.h"
#include "DeviceMonitor.h"
#include "MediaManager.h"
#include "Renderer.h"
#include "SettingsWindow.h"

class AuraBarApp {
public:
    bool Initialize(HINSTANCE hInst);
    int Run();
    void Shutdown();

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    void ApplyConfig(const AppConfig& newCfg);
    void PositionWindowOnMonitor();
    void SetupTrayIcon();
    void ShowTrayMenu();
    void RegisterGlobalHotkey();
    void UpdateLogic(float dt);
    void UpdateClickThrough(POINT cursorScreen);
    void HandleLeftClick(float dipX, float dipY);
    void HandlePowerBroadcast(WPARAM wParam, LPARAM lParam);
    void HandleDeviceChange(WPARAM wParam, LPARAM lParam);
    void TriggerEventHud(EventHudKind kind, const std::wstring& title, const std::wstring& subtitle,
                         const D2D1_COLOR_F& accent, const D2D1_COLOR_F& secondary,
                         int batteryPct, float durationSec);
    void HandleWakeOrUnlock();
    bool NeedsHighFps() const;

    static constexpr float WIN_DIP_W = 460.0f;
    static constexpr float WIN_DIP_H = 165.0f;
    static constexpr UINT WM_TRAYICON = WM_APP + 1;
    static constexpr UINT_PTR TIMER_IDLE_ID = 1;
    static constexpr int HOTKEY_ID = 42;

    HINSTANCE m_hInst = nullptr;
    HWND m_hwnd = nullptr;
    HICON m_trayIcon = nullptr;
    NOTIFYICONDATAW m_nid{};
    HPOWERNOTIFY m_powerAcDcNotify = nullptr;
    HPOWERNOTIFY m_powerBatteryNotify = nullptr;
    HMODULE m_wtsDll = nullptr;
    bool m_wtsLoadedByUs = false;
    bool m_wtsRegistered = false;
    UINT m_wakeMsg = 0;
    WORD m_lastClockMinute = 0xFFFF;
    WORD m_lastExpandedSecond = 0xFFFF;
    float m_dpi = 96.0f;
    MonitorInfo m_monitor{};

    AppConfig m_cfg;
    AudioEngine m_audio;
    DeviceMonitor m_deviceMonitor;
    MediaManager m_media;
    Renderer m_renderer;
    SettingsWindow m_settings;
    PomodoroTimer m_pomodoro;
    SystemStatus m_sysStatus{};

    // Máquina de estados y física de resorte
    bool m_manualHidden = false;
    bool m_isHoveringPill = false;
    bool m_edgeTriggered = false;
    bool m_isClickThrough = true;
    std::chrono::steady_clock::time_point m_edgeHoverStart{};
    bool m_inEdgeZone = false;
    std::chrono::steady_clock::time_point m_lastSysQuery{};
    std::chrono::steady_clock::time_point m_lastFrame{};
    std::chrono::steady_clock::time_point m_volumeHudUntil{};
    std::chrono::steady_clock::time_point m_powerHudUntil{};
    std::chrono::steady_clock::time_point m_powerHudStart{};
    std::chrono::steady_clock::time_point m_pixelShiftTimer{};

    Spring m_spWidth{ 210.0f, 260.0f, 25.0f };
    Spring m_spHeight{ 34.0f, 260.0f, 25.0f };
    Spring m_spTop{ 0.0f, 260.0f, 26.0f };
    Spring m_spOpacity{ 1.0f, 200.0f, 24.0f };
    Spring m_spExpand{ 0.0f, 240.0f, 24.0f };
    Spring m_spVolHud{ 0.0f, 220.0f, 26.0f };
    Spring m_spPowerHud{ 0.0f, 220.0f, 24.0f };
    Spring m_spEventHud{ 0.0f, 220.0f, 24.0f };

    BYTE m_lastAcLineStatus = 255;
    bool m_hasInitializedPowerState = false;
    bool m_prevCharging = false;
    bool m_notifiedOptimal80 = false;
    bool m_notifiedFull100 = false;
    bool m_lowBatteryAlerted = false;
    bool m_prevCapsLock = false;
    PowerHudMode m_powerHudMode = PowerHudMode::None;
    PowerHudMode m_displayPowerMode = PowerHudMode::None;

    EventHudState m_eventHud{};
    std::chrono::steady_clock::time_point m_eventHudStart{};
    std::chrono::steady_clock::time_point m_eventHudUntil{};

    // Micro-animaciones visuales
    std::wstring m_prevMediaTitle;
    std::wstring m_prevMediaArtist;
    std::wstring m_transitionTitle;
    std::wstring m_transitionArtist;
    uint64_t m_lastThumbVerSeen = 0;
    float m_trackTransition = 1.0f;
    bool m_prevMediaPlaying = false;
    bool m_playWaveActive = false;
    float m_playWaveProgress = 0.0f;
    bool m_cursorInside = false;
    bool m_trackingMouseLeave = false;
    bool m_isMouseDown = false;
    float m_cursorDipX = 0.0f;
    float m_cursorDipY = 0.0f;

    float m_volumeLevel = 0.5f;
    float m_marqueeOffset = 0.0f;
    float m_pixelShiftX = 0.0f;
    float m_pixelShiftY = 0.0f;
    bool m_animating = true;
};
