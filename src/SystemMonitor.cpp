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
    wchar_t cls[64]{};
    GetClassNameW(hwnd, cls, 64);
    std::wstring c(cls);
    return (c == L"Progman" || c == L"WorkerW" || c == L"Shell_TrayWnd" ||
            c == L"Shell_SecondaryTrayWnd" || c == L"NotifyIconOverflowWindow");
}

SystemStatus SystemMonitor::QueryStatus(HWND ownWindow, HMONITOR targetMonitor) {
    SystemStatus st;

    // 1. Detección de Pantalla Completa (Juegos D3D / Videos)
    QUERY_USER_NOTIFICATION_STATE quns = QUNS_ACCEPTS_NOTIFICATIONS;
    if (SUCCEEDED(SHQueryUserNotificationState(&quns))) {
        if (quns == QUNS_BUSY || quns == QUNS_RUNNING_D3D_FULL_SCREEN || quns == QUNS_PRESENTATION_MODE) {
            st.isFullscreenApp = true;
        }
    }

    // 2. Detección de Ventana Maximizada o Fullscreen sin bordes en el monitor objetivo
    HWND fg = GetForegroundWindow();
    if (fg && fg != ownWindow && !IsDesktopOrShellWindow(fg) && IsWindowVisible(fg)) {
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
    if (GetSystemPowerStatus(&sps)) {
        if ((sps.BatteryFlag & 128) == 0 && sps.BatteryLifePercent <= 100) {
            st.hasBattery = true;
            st.batteryPercent = static_cast<int>(sps.BatteryLifePercent);
            st.isCharging = (sps.ACLineStatus == 1);
        }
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
