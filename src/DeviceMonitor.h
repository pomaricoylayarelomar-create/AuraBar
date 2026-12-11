#pragma once
#include <windows.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <atomic>
#include <chrono>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

enum class AudioDeviceKind : int {
    Other = 0,
    Bluetooth,
    WiredAudio
};

struct AudioDeviceEvent {
    bool isConnected = true;
    AudioDeviceKind kind = AudioDeviceKind::Other;
    std::wstring friendlyName;
    int batteryPercent = -1;
};

// Monitoreo COM/WASAPI thread-safe de audio (audífonos BT/cable y micrófono)
class DeviceMonitor {
public:
    static constexpr UINT WM_APP_AUDIO_EVENT = WM_APP + 20;
    static constexpr UINT WM_APP_MIC_EVENT   = WM_APP + 21;

    DeviceMonitor() = default;
    ~DeviceMonitor();

    bool Initialize(HWND hwnd);
    void Shutdown();

    // Llamados únicamente desde el hilo principal UI al recibir PostMessageW
    std::vector<AudioDeviceEvent> DrainAudioEvents();
    bool ConsumeMicMuteEvent(bool& outMuted);
    void RebindCaptureMicrophone();

private:
    class RenderClient;
    class MicCallback;

    void EnqueueRawNotification(bool isDefaultChange, EDataFlow flow, ERole role,
                                const std::wstring& deviceId, DWORD newState);
    void EnqueueMicMute(bool muted);
    bool InspectEndpoint(const std::wstring& deviceId, bool& outIsAudioHeadset,
                         AudioDeviceKind& outKind, std::wstring& outName, int& outBattery);
    int QueryBluetoothBatteryPercent(const std::wstring& deviceId);

    HWND m_hwnd = nullptr;
    std::chrono::steady_clock::time_point m_startTime{};
    IMMDeviceEnumerator* m_enumerator = nullptr;
    RenderClient* m_renderClient = nullptr;

    IMMDevice* m_micDevice = nullptr;
    IAudioEndpointVolume* m_micVol = nullptr;
    MicCallback* m_micCallback = nullptr;
    bool m_hasMicInitial = false;
    bool m_prevMicMuted = false;

    HMODULE m_cfgMgrDll = nullptr;

    struct RawAudioMsg {
        bool isDefaultChange = false;
        EDataFlow flow = eRender;
        ERole role = eConsole;
        std::wstring deviceId;
        DWORD newState = 0;
    };

    struct CachedEndpoint {
        bool isAudioHeadset = false;
        AudioDeviceKind kind = AudioDeviceKind::Other;
        std::wstring name;
    };

    std::mutex m_rawMutex;
    std::vector<RawAudioMsg> m_rawQueue;

    std::mutex m_micMutex;
    bool m_hasPendingMic = false;
    bool m_pendingMicMuted = false;

    std::unordered_map<std::wstring, CachedEndpoint> m_endpointCache;
    std::wstring m_activeHeadsetId;
    std::chrono::steady_clock::time_point m_lastDisconnectTime{};
    std::wstring m_lastDisconnectId;
};
