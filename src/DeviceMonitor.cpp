#include "DeviceMonitor.h"
#include <wrl/client.h>
#include <algorithm>
#include <cwctype>

using Microsoft::WRL::ComPtr;

// PROPERTYKEY constantes sin depender de librerías adicionales de MinGW
static constexpr PROPERTYKEY kPkeyFriendlyName = {
    { 0xa45c254e, 0xdf1c, 0x4efd, { 0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0 } }, 14
};
static constexpr PROPERTYKEY kPkeyEnumeratorName = {
    { 0xa45c254e, 0xdf1c, 0x4efd, { 0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0 } }, 24
};
static constexpr PROPERTYKEY kPkeyDeviceInstanceId = {
    { 0x78c34fc8, 0x104a, 0x4aca, { 0x9e, 0xa4, 0x52, 0x4d, 0x52, 0x99, 0x6e, 0x57 } }, 256
};
static constexpr PROPERTYKEY kPkeyAudioFormFactor = {
    { 0x1da5d803, 0xd492, 0x4edd, { 0x8c, 0x23, 0xe0, 0xc0, 0xff, 0xee, 0x7f, 0x0e } }, 0
};

struct DevPropKeyLocal {
    GUID fmtid;
    ULONG pid;
};
static constexpr DevPropKeyLocal kDevPkeyBatteryPct = {
    { 0x104ea319, 0x6ee2, 0x4701, { 0xbd, 0x47, 0x8d, 0xdb, 0xf4, 0x25, 0xbb, 0xe5 } }, 2
};

using CmLocateDevNodeWFn = DWORD(WINAPI*)(DWORD*, const wchar_t*, ULONG);
using CmGetParentFn = DWORD(WINAPI*)(DWORD*, DWORD, ULONG);
using CmGetDevNodePropertyWFn = DWORD(WINAPI*)(DWORD, const DevPropKeyLocal*, ULONG*, BYTE*, ULONG*, ULONG);

static std::wstring ToLowerCopy(const std::wstring& s) {
    std::wstring out = s;
    for (wchar_t& ch : out) ch = static_cast<wchar_t>(std::towlower(ch));
    return out;
}

static bool ContainsInsensitive(const std::wstring& hay, const wchar_t* needle) {
    return ToLowerCopy(hay).find(ToLowerCopy(needle)) != std::wstring::npos;
}

class DeviceMonitor::RenderClient final : public IMMNotificationClient {
public:
    explicit RenderClient(DeviceMonitor* owner) : m_owner(owner) {}

    void Detach() { m_owner = nullptr; }

    ULONG STDMETHODCALLTYPE AddRef() override {
        return static_cast<ULONG>(m_ref.fetch_add(1, std::memory_order_relaxed) + 1);
    }

    ULONG STDMETHODCALLTYPE Release() override {
        LONG next = m_ref.fetch_sub(1, std::memory_order_acq_rel) - 1;
        if (next == 0) delete this;
        return static_cast<ULONG>(next);
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (riid == __uuidof(IUnknown) || riid == __uuidof(IMMNotificationClient)) {
            *ppv = static_cast<IMMNotificationClient*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }

    HRESULT STDMETHODCALLTYPE OnDeviceStateChanged(LPCWSTR pwstrDeviceId, DWORD dwNewState) override {
        if (m_owner && pwstrDeviceId) {
            m_owner->EnqueueRawNotification(false, eRender, eConsole, pwstrDeviceId, dwNewState);
        }
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE OnDeviceAdded(LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDeviceRemoved(LPCWSTR) override { return S_OK; }

    HRESULT STDMETHODCALLTYPE OnDefaultDeviceChanged(EDataFlow flow, ERole role, LPCWSTR pwstrDefaultDeviceId) override {
        if (m_owner && pwstrDefaultDeviceId) {
            m_owner->EnqueueRawNotification(true, flow, role, pwstrDefaultDeviceId, DEVICE_STATE_ACTIVE);
        }
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE OnPropertyValueChanged(LPCWSTR, const PROPERTYKEY) override { return S_OK; }

private:
    ~RenderClient() = default;
    std::atomic<LONG> m_ref{ 1 };
    DeviceMonitor* m_owner = nullptr;
};

class DeviceMonitor::MicCallback final : public IAudioEndpointVolumeCallback {
public:
    explicit MicCallback(DeviceMonitor* owner) : m_owner(owner) {}

    void Detach() { m_owner = nullptr; }

    ULONG STDMETHODCALLTYPE AddRef() override {
        return static_cast<ULONG>(m_ref.fetch_add(1, std::memory_order_relaxed) + 1);
    }

    ULONG STDMETHODCALLTYPE Release() override {
        LONG next = m_ref.fetch_sub(1, std::memory_order_acq_rel) - 1;
        if (next == 0) delete this;
        return static_cast<ULONG>(next);
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (riid == __uuidof(IUnknown) || riid == __uuidof(IAudioEndpointVolumeCallback)) {
            *ppv = static_cast<IAudioEndpointVolumeCallback*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }

    HRESULT STDMETHODCALLTYPE OnNotify(PAUDIO_VOLUME_NOTIFICATION_DATA pNotify) override {
        if (m_owner && pNotify) {
            m_owner->EnqueueMicMute(pNotify->bMuted != FALSE);
        }
        return S_OK;
    }

private:
    ~MicCallback() = default;
    std::atomic<LONG> m_ref{ 1 };
    DeviceMonitor* m_owner = nullptr;
};

DeviceMonitor::~DeviceMonitor() {
    Shutdown();
}

bool DeviceMonitor::Initialize(HWND hwnd) {
    m_hwnd = hwnd;
    m_startTime = std::chrono::steady_clock::now();

    // Carga dinámica opcional de cfgmgr32.dll para batería Bluetooth sin bloquear
    m_cfgMgrDll = LoadLibraryW(L"cfgmgr32.dll");

    HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                  IID_PPV_ARGS(&m_enumerator));
    if (SUCCEEDED(hr) && m_enumerator) {
        m_renderClient = new RenderClient(this);
        if (FAILED(m_enumerator->RegisterEndpointNotificationCallback(m_renderClient))) {
            m_renderClient->Detach();
            m_renderClient->Release();
            m_renderClient = nullptr;
        }

        // Pre-cachear endpoint predeterminado actual sin disparar HUD inicial
        ComPtr<IMMDevice> defDev;
        if (SUCCEEDED(m_enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &defDev)) && defDev) {
            LPWSTR devId = nullptr;
            if (SUCCEEDED(defDev->GetId(&devId)) && devId) {
                bool isHeadset = false;
                AudioDeviceKind kind = AudioDeviceKind::Other;
                std::wstring name;
                int batt = -1;
                if (InspectEndpoint(devId, isHeadset, kind, name, batt)) {
                    m_endpointCache[devId] = { isHeadset, kind, name };
                    if (isHeadset) m_activeHeadsetId = devId;
                }
                CoTaskMemFree(devId);
            }
        }
    }

    // Micrófono opcional (si no hay micrófono, falla silenciosamente)
    RebindCaptureMicrophone();
    return true;
}

void DeviceMonitor::Shutdown() {
    if (m_micVol && m_micCallback) {
        m_micCallback->Detach();
        m_micVol->UnregisterControlChangeNotify(m_micCallback);
    }
    if (m_micCallback) {
        m_micCallback->Detach();
        m_micCallback->Release();
        m_micCallback = nullptr;
    }
    if (m_micVol) {
        m_micVol->Release();
        m_micVol = nullptr;
    }
    if (m_micDevice) {
        m_micDevice->Release();
        m_micDevice = nullptr;
    }

    if (m_enumerator && m_renderClient) {
        m_renderClient->Detach();
        m_enumerator->UnregisterEndpointNotificationCallback(m_renderClient);
    }
    if (m_renderClient) {
        m_renderClient->Detach();
        m_renderClient->Release();
        m_renderClient = nullptr;
    }
    if (m_enumerator) {
        m_enumerator->Release();
        m_enumerator = nullptr;
    }
    if (m_cfgMgrDll) {
        FreeLibrary(m_cfgMgrDll);
        m_cfgMgrDll = nullptr;
    }
    m_hwnd = nullptr;
}

void DeviceMonitor::RebindCaptureMicrophone() {
    if (m_micVol && m_micCallback) {
        m_micCallback->Detach();
        m_micVol->UnregisterControlChangeNotify(m_micCallback);
    }
    if (m_micCallback) {
        m_micCallback->Detach();
        m_micCallback->Release();
        m_micCallback = nullptr;
    }
    if (m_micVol) {
        m_micVol->Release();
        m_micVol = nullptr;
    }
    if (m_micDevice) {
        m_micDevice->Release();
        m_micDevice = nullptr;
    }

    if (!m_enumerator) return;
    if (FAILED(m_enumerator->GetDefaultAudioEndpoint(eCapture, eConsole, &m_micDevice)) || !m_micDevice) {
        return;
    }
    if (FAILED(m_micDevice->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr,
                                     reinterpret_cast<void**>(&m_micVol))) || !m_micVol) {
        m_micDevice->Release();
        m_micDevice = nullptr;
        return;
    }

    BOOL muted = FALSE;
    if (SUCCEEDED(m_micVol->GetMute(&muted))) {
        m_prevMicMuted = (muted != FALSE);
        m_hasMicInitial = true;
    }

    m_micCallback = new MicCallback(this);
    if (FAILED(m_micVol->RegisterControlChangeNotify(m_micCallback))) {
        m_micCallback->Detach();
        m_micCallback->Release();
        m_micCallback = nullptr;
    }
}

void DeviceMonitor::EnqueueRawNotification(bool isDefaultChange, EDataFlow flow, ERole role,
                                           const std::wstring& deviceId, DWORD newState) {
    if (!m_hwnd) return;
    if (std::chrono::steady_clock::now() - m_startTime < std::chrono::milliseconds(2000)) {
        return;
    }
    {
        std::lock_guard<std::mutex> lk(m_rawMutex);
        m_rawQueue.push_back({ isDefaultChange, flow, role, deviceId, newState });
    }
    PostMessageW(m_hwnd, WM_APP_AUDIO_EVENT, 0, 0);
}

void DeviceMonitor::EnqueueMicMute(bool muted) {
    if (!m_hwnd) return;
    if (std::chrono::steady_clock::now() - m_startTime < std::chrono::milliseconds(2000)) {
        return;
    }
    {
        std::lock_guard<std::mutex> lk(m_micMutex);
        m_pendingMicMuted = muted;
        m_hasPendingMic = true;
    }
    PostMessageW(m_hwnd, WM_APP_MIC_EVENT, muted ? 1 : 0, 0);
}

bool DeviceMonitor::ConsumeMicMuteEvent(bool& outMuted) {
    bool muted = false;
    {
        std::lock_guard<std::mutex> lk(m_micMutex);
        if (!m_hasPendingMic) return false;
        m_hasPendingMic = false;
        muted = m_pendingMicMuted;
    }
    if (m_hasMicInitial && muted == m_prevMicMuted) return false;
    m_hasMicInitial = true;
    m_prevMicMuted = muted;
    outMuted = muted;
    return true;
}

int DeviceMonitor::QueryBluetoothBatteryPercent(const std::wstring& deviceInstanceId) {
    if (!m_cfgMgrDll || deviceInstanceId.empty()) return -1;
    auto pLocate = reinterpret_cast<CmLocateDevNodeWFn>(GetProcAddress(m_cfgMgrDll, "CM_Locate_DevNodeW"));
    auto pParent = reinterpret_cast<CmGetParentFn>(GetProcAddress(m_cfgMgrDll, "CM_Get_Parent"));
    auto pGetProp = reinterpret_cast<CmGetDevNodePropertyWFn>(GetProcAddress(m_cfgMgrDll, "CM_Get_DevNode_PropertyW"));
    if (!pLocate || !pParent || !pGetProp) return -1;

    DWORD devInst = 0;
    if (pLocate(&devInst, deviceInstanceId.c_str(), 0) != 0) return -1;

    for (int hop = 0; hop < 3 && devInst != 0; ++hop) {
        ULONG propType = 0;
        BYTE buf[8]{};
        ULONG bufSize = sizeof(buf);
        if (pGetProp(devInst, &kDevPkeyBatteryPct, &propType, buf, &bufSize, 0) == 0 && bufSize >= 1) {
            int val = -1;
            if (bufSize == 1) val = static_cast<int>(buf[0]);
            else if (bufSize >= 4) val = static_cast<int>(*reinterpret_cast<const ULONG*>(buf));
            if (val >= 0 && val <= 100) return val;
        }
        DWORD parent = 0;
        if (pParent(&parent, devInst, 0) != 0) break;
        devInst = parent;
    }
    return -1;
}

bool DeviceMonitor::InspectEndpoint(const std::wstring& deviceId, bool& outIsAudioHeadset,
                                    AudioDeviceKind& outKind, std::wstring& outName, int& outBattery) {
    outIsAudioHeadset = false;
    outKind = AudioDeviceKind::Other;
    outName.clear();
    outBattery = -1;

    if (!m_enumerator || deviceId.empty()) return false;
    ComPtr<IMMDevice> dev;
    if (FAILED(m_enumerator->GetDevice(deviceId.c_str(), &dev)) || !dev) return false;

    ComPtr<IPropertyStore> store;
    if (FAILED(dev->OpenPropertyStore(STGM_READ, &store)) || !store) return false;

    auto readPropStr = [&](const PROPERTYKEY& pk) -> std::wstring {
        PROPVARIANT pv{};
        PropVariantInit(&pv);
        std::wstring res;
        if (SUCCEEDED(store->GetValue(pk, &pv)) && pv.vt == VT_LPWSTR && pv.pwszVal) {
            res = pv.pwszVal;
        }
        PropVariantClear(&pv);
        return res;
    };

    outName = readPropStr(kPkeyFriendlyName);
    std::wstring enumName = readPropStr(kPkeyEnumeratorName);
    std::wstring instId = readPropStr(kPkeyDeviceInstanceId);

    ULONG formFactor = 0;
    {
        PROPVARIANT pv{};
        PropVariantInit(&pv);
        if (SUCCEEDED(store->GetValue(kPkeyAudioFormFactor, &pv)) && pv.vt == VT_UI4) {
            formFactor = pv.ulVal;
        }
        PropVariantClear(&pv);
    }

    bool isBt = ContainsInsensitive(enumName, L"bthenum") ||
                ContainsInsensitive(enumName, L"bth") ||
                ContainsInsensitive(instId, L"bthenum") ||
                ContainsInsensitive(instId, L"bth") ||
                ContainsInsensitive(outName, L"bluetooth") ||
                ContainsInsensitive(outName, L"hands-free") ||
                ContainsInsensitive(outName, L"stereo");

    // EndpointFormFactor: Headphones = 3, Headset = 5
    bool looksHeadphone = (formFactor == 3 || formFactor == 5) ||
                          ContainsInsensitive(outName, L"headphone") ||
                          ContainsInsensitive(outName, L"headset") ||
                          ContainsInsensitive(outName, L"aud\u00EDfono") ||
                          ContainsInsensitive(outName, L"auricular") ||
                          ContainsInsensitive(outName, L"earbud") ||
                          ContainsInsensitive(outName, L"airpods");

    if (isBt) {
        outIsAudioHeadset = true;
        outKind = AudioDeviceKind::Bluetooth;
        outBattery = QueryBluetoothBatteryPercent(instId);
    } else if (looksHeadphone) {
        outIsAudioHeadset = true;
        outKind = AudioDeviceKind::WiredAudio;
    }
    return true;
}

std::vector<AudioDeviceEvent> DeviceMonitor::DrainAudioEvents() {
    std::vector<RawAudioMsg> raw;
    {
        std::lock_guard<std::mutex> lk(m_rawMutex);
        raw.swap(m_rawQueue);
    }

    std::vector<AudioDeviceEvent> events;
    auto now = std::chrono::steady_clock::now();

    for (const auto& msg : raw) {
        if (msg.isDefaultChange) {
            if (msg.flow == eCapture && msg.role == eConsole) {
                RebindCaptureMicrophone();
                continue;
            }
            if (msg.flow != eRender || msg.role != eConsole) continue;

            bool isHeadset = false;
            AudioDeviceKind kind = AudioDeviceKind::Other;
            std::wstring name;
            int batt = -1;
            if (!InspectEndpoint(msg.deviceId, isHeadset, kind, name, batt)) continue;

            m_endpointCache[msg.deviceId] = { isHeadset, kind, name };

            if (isHeadset) {
                if (m_activeHeadsetId != msg.deviceId) {
                    m_activeHeadsetId = msg.deviceId;
                    events.push_back({ true, kind, name, batt });
                }
            } else if (!m_activeHeadsetId.empty()) {
                // Cambió de audífonos a altavoces (desconexión si no se notificó aún)
                bool recentlySent = (m_lastDisconnectId == m_activeHeadsetId &&
                                     (now - m_lastDisconnectTime) < std::chrono::milliseconds(600));
                if (!recentlySent) {
                    auto it = m_endpointCache.find(m_activeHeadsetId);
                    if (it != m_endpointCache.end() && it->second.isAudioHeadset) {
                        m_lastDisconnectId = m_activeHeadsetId;
                        m_lastDisconnectTime = now;
                        events.push_back({ false, it->second.kind, it->second.name, -1 });
                    }
                }
                m_activeHeadsetId.clear();
            }
        } else {
            // OnDeviceStateChanged
            bool unplugged = (msg.newState & (DEVICE_STATE_UNPLUGGED | DEVICE_STATE_NOTPRESENT | DEVICE_STATE_DISABLED)) != 0;
            if (unplugged) {
                auto it = m_endpointCache.find(msg.deviceId);
                if (it != m_endpointCache.end() && it->second.isAudioHeadset) {
                    bool recentlySent = (m_lastDisconnectId == msg.deviceId &&
                                         (now - m_lastDisconnectTime) < std::chrono::milliseconds(600));
                    if (!recentlySent) {
                        m_lastDisconnectId = msg.deviceId;
                        m_lastDisconnectTime = now;
                        events.push_back({ false, it->second.kind, it->second.name, -1 });
                    }
                    if (m_activeHeadsetId == msg.deviceId) m_activeHeadsetId.clear();
                }
            }
        }
    }

    return events;
}
