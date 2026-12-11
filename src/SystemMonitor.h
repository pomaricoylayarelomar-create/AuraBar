#pragma once
#include <windows.h>
#include <vector>
#include <string>

struct MonitorInfo {
    HMONITOR handle = nullptr;
    RECT bounds{};
    std::wstring name;
};

struct SystemStatus {
    bool isFullscreenApp = false;
    bool isForegroundMaximized = false;
    bool hasBattery = false;
    int batteryPercent = 100;
    int batteryLifeTimeSec = -1;
    bool isCharging = false;
    bool isConnected = false;
    bool isWifi = false;
};

class SystemMonitor {
public:
    static std::vector<MonitorInfo> EnumerateMonitors();
    static MonitorInfo GetMonitorByIndex(int index);
    static SystemStatus QueryStatus(HWND ownWindow, HMONITOR targetMonitor);
};
