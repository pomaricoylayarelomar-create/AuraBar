#include "SystemMonitor.h"
#include <shellapi.h>
#include <winsock2.h>
#include <ws2ipdef.h>
#include <iphlpapi.h>
#include <netioapi.h>

static BOOL CALLBACK MonitorEnumProc(HMONITOR hMon, HDC, LPRECT, LPARAM lParam) {
    auto* list = reinterpret_cast<std::vector<MonitorInfo>*>(lParam);
    MONITORINFOEXW mi{};
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(hMon, &mi)) {
        MonitorInfo info;
        info.handle = hMon;
        info.bounds = mi.rcMonitor;
        info.name = L"Monitor " + std::to_wstring(list->size() + 1) +
                    ((mi.dwFlags & MONITORINFOF_PRIMARY) ? L" (Principal)" : L"");
        list->push_back(info);
    }
    return TRUE;
}

std::vector<MonitorInfo> SystemMonitor::EnumerateMonitors() {
    std::vector<MonitorInfo> list;
    EnumDisplayMonitors(nullptr, nullptr, MonitorEnumProc, reinterpret_cast<LPARAM>(&list));
    return list;
}

MonitorInfo SystemMonitor::GetMonitorByIndex(int index) {
    auto list = EnumerateMonitors();
    if (list.empty()) {
        MonitorInfo fallback;
        fallback.bounds = { 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN) };
        fallback.name = L"Monitor 1";
        return fallback;
    }
    if (index < 0 || index >= static_cast<int>(list.size())) {
        for (const auto& m : list) {
            MONITORINFO mi{ sizeof(mi) };
            if (GetMonitorInfoW(m.handle, &mi) && (mi.dwFlags & MONITORINFOF_PRIMARY)) return m;
        }
        return list[0];
    }
    return list[index];
}

static bool IsDesktopOrShellWindow(HWND hwnd) {
    if (!hwnd) return true;
    wchar_t className[64]{};
    GetClassNameW(hwnd, className, 64);
    std::wstring c(className);
    return (c == L"Progman" || c == L"WorkerW" || c == L"Shell_TrayWnd" ||
            c == L"Shell_SecondaryTrayWnd" || c == L"NotifyIconOverflowWindow");
}

static bool IsToolOrNoActivateWindow(HWND hwnd) {
    LONG_PTR exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    return (exStyle & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE)) != 0;
}

static bool IsSecureDesktopOrLockApp(HWND hwnd) {
    HDESK hDesk = OpenInputDesktop(0, FALSE, DESKTOP_READOBJECTS);
    if (hDesk) {
        wchar_t deskName[128]{};
        DWORD needed = 0;
        bool isWinlogon = GetUserObjectInformationW(hDesk, UOI_NAME, deskName, sizeof(deskName), &needed) &&
                          _wcsicmp(deskName, L"Winlogon") == 0;
        CloseDesktop(hDesk);
        if (isWinlogon) return true;
    }

    if (!hwnd) return true;

    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid == 0) return false;

    HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!hProc) return false;

    wchar_t imgPath[MAX_PATH]{};
    DWORD len = MAX_PATH;
    bool isLockProc = false;
    if (QueryFullProcessImageNameW(hProc, 0, imgPath, &len)) {
        std::wstring path(imgPath, len);
        size_t slash = path.find_last_of(L"\\/");
        std::wstring exe = (slash != std::wstring::npos) ? path.substr(slash + 1) : path;
        isLockProc = (_wcsicmp(exe.c_str(), L"LockApp.exe") == 0 ||
                      _wcsicmp(exe.c_str(), L"LogonUI.exe") == 0 ||
                      _wcsicmp(exe.c_str(), L"winlogon.exe") == 0);
    }
    CloseHandle(hProc);
    return isLockProc;
}

SystemStatus SystemMonitor::QueryStatus(HWND ownWindow, HMONITOR targetMonitor) {
    SystemStatus st;

    HWND fg = GetForegroundWindow();
    if (!fg || fg == ownWindow || !IsWindowVisible(fg) ||
        IsDesktopOrShellWindow(fg) || IsToolOrNoActivateWindow(fg) ||
        IsSecureDesktopOrLockApp(fg)) {
        st.isFullscreenApp = false;
        st.isForegroundMaximized = false;
    } else {
        // 1. Detección de Pantalla Completa (Juegos D3D / Videos)
        QUERY_USER_NOTIFICATION_STATE quns = QUNS_ACCEPTS_NOTIFICATIONS;
        if (SUCCEEDED(SHQueryUserNotificationState(&quns))) {
            if (quns == QUNS_BUSY || quns == QUNS_RUNNING_D3D_FULL_SCREEN || quns == QUNS_PRESENTATION_MODE) {
                st.isFullscreenApp = true;
            }
        }

        // 2. Detección de Ventana Maximizada o Fullscreen sin bordes en el monitor objetivo
        HMONITOR fgMon = MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST);
        if (!targetMonitor || fgMon == targetMonitor) {
            if (IsZoomed(fg)) {
                st.isForegroundMaximized = true;
            }
            RECT rcFg{};
            MONITORINFO mi{ sizeof(mi) };
            if (GetWindowRect(fg, &rcFg) && GetMonitorInfoW(fgMon, &mi)) {
                if (rcFg.left <= mi.rcMonitor.left && rcFg.top <= mi.rcMonitor.top &&
                    rcFg.right >= mi.rcMonitor.right && rcFg.bottom >= mi.rcMonitor.bottom) {
                    LONG style = GetWindowLongW(fg, GWL_STYLE);
                    if (!(style & WS_CAPTION)) {
                        st.isFullscreenApp = true;
                    }
                }
            }
        }
    }

    // 3. Estado de Batería (Se oculta automáticamente en PC de escritorio sin batería)
    SYSTEM_POWER_STATUS sps{};
    if (GetSystemPowerStatus(&sps) && (sps.BatteryFlag & 128) == 0 &&
        sps.BatteryLifePercent != 255 && sps.BatteryLifePercent <= 100) {
        st.hasBattery = true;
        st.batteryPercent = static_cast<int>(sps.BatteryLifePercent);
        st.batteryLifeTimeSec = (sps.BatteryLifeTime != 0xFFFFFFFF && sps.BatteryLifeTime > 0)
            ? static_cast<int>(sps.BatteryLifeTime)
            : -1;
        st.isCharging = (sps.ACLineStatus == 1);
    } else {
        st.hasBattery = false;
        st.batteryLifeTimeSec = -1;
    }

    // 4. Estado de Red (Wi-Fi / Ethernet activo)
    PMIB_IF_TABLE2 table = nullptr;
    if (GetIfTable2(&table) == NO_ERROR && table) {
        for (ULONG i = 0; i < table->NumEntries; ++i) {
            const auto& row = table->Table[i];
            if (row.OperStatus == IfOperStatusUp && !row.InterfaceAndOperStatusFlags.FilterInterface) {
                if (row.Type == IF_TYPE_IEEE80211) {
                    st.isConnected = true;
                    st.isWifi = true;
                    break;
                } else if (row.Type == IF_TYPE_ETHERNET_CSMACD) {
                    st.isConnected = true;
                }
            }
        }
        FreeMibTable(table);
    }

    return st;
}
