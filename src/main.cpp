#include <windows.h>
#include <commctrl.h>
#include "App.h"

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int) {
    // Evitar múltiples instancias simultáneas
    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"Global\\AuraBarSingleInstanceMutex");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        UINT wakeMsg = RegisterWindowMessageW(L"AuraBarShowInstanceMsg");
        HWND existing = FindWindowW(L"AuraBarOverlayClass", L"AuraBar");
        if (existing && wakeMsg) {
            PostMessageW(existing, wakeMsg, 0, 0);
        }
        if (mutex) CloseHandle(mutex);
        return 0;
    }

    // Nitidez nativa en monitores 1080p y 2560x1600 OLED
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    INITCOMMONCONTROLSEX icc{ sizeof(icc), ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icc);

    AuraBarApp app;
    int exitCode = 0;
    if (app.Initialize(hInstance)) {
        exitCode = app.Run();
        app.Shutdown();
    }

    CoUninitialize();
    if (mutex) CloseHandle(mutex);
    return exitCode;
}
