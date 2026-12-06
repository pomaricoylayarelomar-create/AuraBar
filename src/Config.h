#pragma once
#include <windows.h>
#include <string>

enum class BarStyle : int {
    MacBookNotch = 0,
    IPhonePill   = 1
};

struct AppConfig {
    BarStyle style = BarStyle::MacBookNotch;
    UINT hotkeyMods = MOD_CONTROL | MOD_ALT;
    UINT hotkeyVk = 'D';
    bool autoHideMaximized = true;
    bool hideWhenIdle = false;
    bool oledPixelShift = true;
    bool startWithWindows = false;
    int monitorIndex = 0;

    static std::wstring GetConfigPath();
    static AppConfig Load();
    void Save() const;
    void ApplyStartupRegistry() const;
    static std::wstring FormatHotkey(UINT mods, UINT vk);
};
