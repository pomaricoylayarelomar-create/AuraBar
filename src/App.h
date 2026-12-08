#pragma once
#include <windows.h>
#include <shellapi.h>
#include <chrono>

#include "Config.h"
#include "Spring.h"
#include "Pomodoro.h"
#include "SystemMonitor.h"
#include "AudioEngine.h"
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
    WORD m_lastClockMinute = 0xFFFF;
    float m_dpi = 96.0f;
    MonitorInfo m_monitor{};

    AppConfig m_cfg;
    AudioEngine m_audio;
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

    BYTE m_lastAcLineStatus = 255;
    bool m_lowBatteryAlerted = false;
    PowerHudMode m_powerHudMode = PowerHudMode::None;
    PowerHudMode m_displayPowerMode = PowerHudMode::None;

    float m_volumeLevel = 0.5f;
    float m_marqueeOffset = 0.0f;
    float m_pixelShiftX = 0.0f;
    float m_pixelShiftY = 0.0f;
    bool m_animating = true;
};
