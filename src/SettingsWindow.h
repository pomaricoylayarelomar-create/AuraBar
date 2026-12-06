#pragma once
#include <windows.h>
#include <functional>
#include "Config.h"

class SettingsWindow {
public:
    void Show(HINSTANCE hInst, const AppConfig& currentCfg, std::function<void(const AppConfig&)> onApply);
    void Close();

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK HotkeyEditProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam,
                                           UINT_PTR uIdSubclass, DWORD_PTR dwRefData);
    void CreateControls(HWND hwnd);
    void RecreateFonts();
    void LayoutControls(HWND hwnd);
    void CenterAndSizeWindow(HWND hwnd, bool preservePosition);
    void ReadAndApply(HWND hwnd);
    int Scaled(int dip) const;

    static constexpr int BASE_CLIENT_W = 540;
    static constexpr int BASE_CLIENT_H = 500;

    HWND m_hwnd = nullptr;
    HWND m_grpAppearance = nullptr;
    HWND m_lblStyle = nullptr;
    HWND m_cmbStyle = nullptr;
    HWND m_lblMonitor = nullptr;
    HWND m_cmbMonitor = nullptr;

    HWND m_grpHotkey = nullptr;
    HWND m_lblHotkey = nullptr;
    HWND m_edtHotkey = nullptr;
    HWND m_lblHotkeyHint = nullptr;

    HWND m_grpBehavior = nullptr;
    HWND m_chkHideMax = nullptr;
    HWND m_chkHideIdle = nullptr;
    HWND m_chkOled = nullptr;
    HWND m_chkStartup = nullptr;

    HWND m_grpPomodoro = nullptr;
    HWND m_lblPomodoroInfo = nullptr;

    HWND m_btnSave = nullptr;
    HWND m_btnCancel = nullptr;

    HFONT m_font = nullptr;
    HFONT m_fontBold = nullptr;
    HFONT m_fontSmall = nullptr;
    float m_scale = 1.0f;

    AppConfig m_cfg;
    bool m_recordingHotkey = false;
    std::function<void(const AppConfig&)> m_onApply;
};
