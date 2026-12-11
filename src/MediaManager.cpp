#include "MediaManager.h"
#include <windows.h>
#include <roapi.h>
#include <winstring.h>
#include <asyncinfo.h>
// Workaround for MinGW WIDL header collision between IReference<BYTE> and IReference<boolean>.
#define ____FIReference_1_boolean_INTERFACE_DEFINED__
#include <windows.foundation.h>
#include <windows.storage.streams.h>
#include <robuffer.h>
#include <wrl/client.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>

using Microsoft::WRL::ComPtr;
using ABI::Windows::Foundation::DateTime;
using ABI::Windows::Foundation::IAsyncOperation;
using ABI::Windows::Foundation::IAsyncOperationCompletedHandler;
using ABI::Windows::Foundation::IAsyncOperationWithProgress;
using ABI::Windows::Foundation::IAsyncOperationWithProgressCompletedHandler;
using ABI::Windows::Foundation::TimeSpan;
using ABI::Windows::Storage::Streams::IBuffer;
using ABI::Windows::Storage::Streams::IBufferFactory;
using ABI::Windows::Storage::Streams::IInputStream;
using ABI::Windows::Storage::Streams::IRandomAccessStream;
using ABI::Windows::Storage::Streams::IRandomAccessStreamReference;
using ABI::Windows::Storage::Streams::IRandomAccessStreamWithContentType;
using ABI::Windows::Storage::Streams::InputStreamOptions_None;

// Named namespace (external linkage) prevents GCC -O2/-O3 devirtualization from
// assuming external WinRT COM interfaces cannot have concrete implementations.
namespace AuraSmtcAbi {

constexpr GUID kIID_IAgileObject = {
    0x94ea2b94, 0xe9cc, 0x49e0, { 0xc0, 0xff, 0xee, 0x64, 0xca, 0x8f, 0x5b, 0x90 }
};

constexpr GUID kIID_SessionManagerStatics = {
    0x2050c4ee, 0x11a0, 0x57de, { 0xae, 0xd7, 0xc9, 0x7c, 0x70, 0x33, 0x82, 0x45 }
};

constexpr GUID kIID_AsyncOpSessionManagerHandler = {
    0x10f0074e, 0x923d, 0x5510, { 0x8f, 0x4a, 0xdd, 0xe3, 0x77, 0x54, 0xca, 0x0e }
};

constexpr GUID kIID_AsyncOpMediaPropertiesHandler = {
    0x84593a3d, 0x951a, 0x55b6, { 0x83, 0x53, 0x52, 0x05, 0xe5, 0x77, 0x79, 0x7b }
};

constexpr INT32 kPlaybackStatusPlaying = 4;

struct IGlobalSystemMediaTransportControlsSession;
struct IGlobalSystemMediaTransportControlsSessionManager;
struct IGlobalSystemMediaTransportControlsSessionMediaProperties;
struct IGlobalSystemMediaTransportControlsSessionPlaybackInfo;
struct IGlobalSystemMediaTransportControlsSessionTimelineProperties;

MIDL_INTERFACE("3eec115e-7346-5c27-8c5f-da78514a277b")
IAsyncOperationSessionManager : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE put_Completed(IUnknown* handler) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Completed(IUnknown** handler) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetResults(IGlobalSystemMediaTransportControlsSessionManager** results) = 0;
};

MIDL_INTERFACE("b185e6f3-e0d8-51cb-913f-c98d48c93c46")
IAsyncOperationMediaProperties : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE put_Completed(IUnknown* handler) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Completed(IUnknown** handler) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetResults(IGlobalSystemMediaTransportControlsSessionMediaProperties** results) = 0;
};

MIDL_INTERFACE("2050c4ee-11a0-57de-aed7-c97c70338245")
IGlobalSystemMediaTransportControlsSessionManagerStatics : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE RequestAsync(IAsyncOperationSessionManager** operation) = 0;
};

MIDL_INTERFACE("cace8eac-e86e-504a-ab31-5ff8ff1bce49")
IGlobalSystemMediaTransportControlsSessionManager : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE GetCurrentSession(IGlobalSystemMediaTransportControlsSession** result) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetSessions(IInspectable** result) = 0;
    virtual HRESULT STDMETHODCALLTYPE add_CurrentSessionChanged(IUnknown* handler, EventRegistrationToken* token) = 0;
    virtual HRESULT STDMETHODCALLTYPE remove_CurrentSessionChanged(EventRegistrationToken token) = 0;
    virtual HRESULT STDMETHODCALLTYPE add_SessionsChanged(IUnknown* handler, EventRegistrationToken* token) = 0;
    virtual HRESULT STDMETHODCALLTYPE remove_SessionsChanged(EventRegistrationToken token) = 0;
};

MIDL_INTERFACE("7148c835-9b14-5ae2-ab85-dc9b1c14e1a8")
IGlobalSystemMediaTransportControlsSession : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_SourceAppUserModelId(HSTRING* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE TryGetMediaPropertiesAsync(IAsyncOperationMediaProperties** operation) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetTimelineProperties(IGlobalSystemMediaTransportControlsSessionTimelineProperties** result) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPlaybackInfo(IGlobalSystemMediaTransportControlsSessionPlaybackInfo** result) = 0;
    virtual HRESULT STDMETHODCALLTYPE TryPlayAsync(IAsyncOperation<boolean>** operation) = 0;
    virtual HRESULT STDMETHODCALLTYPE TryPauseAsync(IAsyncOperation<boolean>** operation) = 0;
    virtual HRESULT STDMETHODCALLTYPE TryStopAsync(IAsyncOperation<boolean>** operation) = 0;
    virtual HRESULT STDMETHODCALLTYPE TryRecordAsync(IAsyncOperation<boolean>** operation) = 0;
    virtual HRESULT STDMETHODCALLTYPE TryFastForwardAsync(IAsyncOperation<boolean>** operation) = 0;
    virtual HRESULT STDMETHODCALLTYPE TryRewindAsync(IAsyncOperation<boolean>** operation) = 0;
    virtual HRESULT STDMETHODCALLTYPE TrySkipNextAsync(IAsyncOperation<boolean>** operation) = 0;
    virtual HRESULT STDMETHODCALLTYPE TrySkipPreviousAsync(IAsyncOperation<boolean>** operation) = 0;
    virtual HRESULT STDMETHODCALLTYPE TryChangeChannelUpAsync(IAsyncOperation<boolean>** operation) = 0;
    virtual HRESULT STDMETHODCALLTYPE TryChangeChannelDownAsync(IAsyncOperation<boolean>** operation) = 0;
    virtual HRESULT STDMETHODCALLTYPE TryTogglePlayPauseAsync(IAsyncOperation<boolean>** operation) = 0;
    virtual HRESULT STDMETHODCALLTYPE TryChangeAutoRepeatModeAsync(int requestedAutoRepeatMode, IAsyncOperation<boolean>** operation) = 0;
    virtual HRESULT STDMETHODCALLTYPE TryChangePlaybackRateAsync(double requestedPlaybackRate, IAsyncOperation<boolean>** operation) = 0;
    virtual HRESULT STDMETHODCALLTYPE TryChangeShuffleActiveAsync(boolean requestedShuffleState, IAsyncOperation<boolean>** operation) = 0;
    virtual HRESULT STDMETHODCALLTYPE TryChangePlaybackPositionAsync(INT64 requestedPlaybackPosition, IAsyncOperation<boolean>** operation) = 0;
};

MIDL_INTERFACE("68856cf6-adb4-54b2-ac16-05837907acb6")
IGlobalSystemMediaTransportControlsSessionMediaProperties : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_Title(HSTRING* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Subtitle(HSTRING* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_AlbumArtist(HSTRING* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Artist(HSTRING* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_AlbumTitle(HSTRING* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_TrackNumber(INT32* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Genres(IInspectable** value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_AlbumTrackCount(INT32* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_PlaybackType(IInspectable** value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Thumbnail(IRandomAccessStreamReference** value) = 0;
};

MIDL_INTERFACE("94b4b6cf-e8ba-51ad-87a7-c10ade106127")
IGlobalSystemMediaTransportControlsSessionPlaybackInfo : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_Controls(IInspectable** value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_PlaybackStatus(INT32* value) = 0;
};

MIDL_INTERFACE("ede34136-6f25-588d-8ecf-ea5b6735aaa5")
IGlobalSystemMediaTransportControlsSessionTimelineProperties : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_StartTime(TimeSpan* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_EndTime(TimeSpan* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_MinSeekTime(TimeSpan* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_MaxSeekTime(TimeSpan* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Position(TimeSpan* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_LastUpdatedTime(DateTime* value) = 0;
};

// Generic agile WinRT completion handler compatible with IAsyncOperationCompletedHandler<T>
// and IAsyncOperationWithProgressCompletedHandler<T, P>.
class AsyncCompletionHandler final : public IUnknown {
public:
    AsyncCompletionHandler(const GUID& handlerIid, HANDLE evt)
        : m_iid(handlerIid), m_event(evt) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, kIID_IAgileObject) || IsEqualIID(riid, m_iid)) {
            *ppv = this;
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override {
        return ++m_refCount;
    }

    ULONG STDMETHODCALLTYPE Release() override {
        ULONG c = --m_refCount;
        if (c == 0) delete this;
        return c;
    }

    virtual HRESULT STDMETHODCALLTYPE Invoke(IInspectable*, AsyncStatus) {
        if (m_event) SetEvent(m_event);
        return S_OK;
    }

private:
    ~AsyncCompletionHandler() {
        if (m_event) CloseHandle(m_event);
    }
    std::atomic<ULONG> m_refCount{ 1 };
    GUID m_iid;
    HANDLE m_event = nullptr;
};

template <typename TOp, typename THandlerArg, typename TResult>
HRESULT AwaitWinRtAsync(TOp* op, const GUID& handlerIid, TResult* outResult) {
    if (!op) return E_POINTER;

    ComPtr<IAsyncInfo> info;
    AsyncStatus status = AsyncStatus::Started;
    if (SUCCEEDED(op->QueryInterface(__uuidof(IAsyncInfo), reinterpret_cast<void**>(info.GetAddressOf())))) {
        if (SUCCEEDED(info->get_Status(&status)) && status != AsyncStatus::Started) {
            if (status == AsyncStatus::Completed) return op->GetResults(outResult);
            HRESULT err = E_FAIL;
            info->get_ErrorCode(&err);
            return FAILED(err) ? err : E_FAIL;
        }
    }

    HANDLE waitEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!waitEvent) return E_OUTOFMEMORY;

    HANDLE handlerEvent = nullptr;
    if (!DuplicateHandle(GetCurrentProcess(), waitEvent, GetCurrentProcess(), &handlerEvent,
                         0, FALSE, DUPLICATE_SAME_ACCESS)) {
        CloseHandle(waitEvent);
        return HRESULT_FROM_WIN32(GetLastError());
    }

    auto* handler = new AsyncCompletionHandler(handlerIid, handlerEvent);
    HRESULT hr = op->put_Completed(reinterpret_cast<THandlerArg*>(handler));
    if (SUCCEEDED(hr)) {
        DWORD waitRes = WaitForSingleObject(waitEvent, 3000);
        if (waitRes != WAIT_OBJECT_0) {
            hr = E_ABORT;
        } else if (info && SUCCEEDED(info->get_Status(&status)) && status != AsyncStatus::Completed) {
            HRESULT err = E_FAIL;
            info->get_ErrorCode(&err);
            hr = FAILED(err) ? err : E_FAIL;
        } else {
            hr = op->GetResults(outResult);
        }
    }
    handler->Release();
    CloseHandle(waitEvent);
    return hr;
}

std::wstring ConsumeHString(HSTRING hs) {
    if (!hs) return {};
    UINT32 len = 0;
    const wchar_t* raw = WindowsGetStringRawBuffer(hs, &len);
    std::wstring res(raw ? raw : L"", len);
    WindowsDeleteString(hs);
    return res;
}

class HStringRef {
public:
    explicit HStringRef(const wchar_t* s) {
        UINT32 len = static_cast<UINT32>(wcslen(s));
        WindowsCreateStringReference(s, len, &m_hdr, &m_hs);
    }
    HSTRING Get() const { return m_hs; }
private:
    HSTRING_HEADER m_hdr{};
    HSTRING m_hs = nullptr;
};

} // namespace AuraSmtcAbi

using namespace AuraSmtcAbi;

MediaManager::MediaManager() = default;
MediaManager::~MediaManager() { Stop(); }

void MediaManager::Start() {
    if (m_running.exchange(true)) return;
    m_thread = std::thread(&MediaManager::WorkerLoop, this);
}

void MediaManager::Stop() {
    if (!m_running.exchange(false)) return;
    if (m_thread.joinable()) m_thread.join();
}

MediaSnapshot MediaManager::GetSnapshot() const {
    std::lock_guard<std::mutex> lk(m_dataMutex);
    return m_snapshot;
}

void MediaManager::EnqueueCommand(MediaCommand cmd) {
    std::lock_guard<std::mutex> lk(m_cmdMutex);
    m_commands.push(cmd);
}

void MediaManager::WorkerLoop() {
    HRESULT roHr = RoInitialize(RO_INIT_MULTITHREADED);
    if (FAILED(roHr)) return;

    ComPtr<IGlobalSystemMediaTransportControlsSessionManagerStatics> statics;
    HStringRef mgrClass(L"Windows.Media.Control.GlobalSystemMediaTransportControlsSessionManager");
    HRESULT hr = RoGetActivationFactory(
        mgrClass.Get(),
        kIID_SessionManagerStatics,
        reinterpret_cast<void**>(statics.GetAddressOf()));

    ComPtr<IGlobalSystemMediaTransportControlsSessionManager> manager;
    if (SUCCEEDED(hr) && statics) {
        ComPtr<IAsyncOperationSessionManager> reqOp;
        if (SUCCEEDED(statics->RequestAsync(&reqOp)) && reqOp) {
            AwaitWinRtAsync<IAsyncOperationSessionManager, IUnknown>(
                reqOp.Get(), kIID_AsyncOpSessionManagerHandler, manager.GetAddressOf());
        }
    }

    if (!manager) {
        RoUninitialize();
        return;
    }

    ComPtr<IBufferFactory> bufferFactory;
    HStringRef bufClass(L"Windows.Storage.Streams.Buffer");
    RoGetActivationFactory(bufClass.Get(), __uuidof(IBufferFactory),
                           reinterpret_cast<void**>(bufferFactory.GetAddressOf()));

    std::wstring lastTrackKey;
    std::chrono::steady_clock::time_point lastTrackChangeTime{};
    std::vector<uint8_t> lastThumbBytes;
    uint64_t thumbVer = 0;

    while (m_running) {
        ComPtr<IGlobalSystemMediaTransportControlsSession> session;
        manager->GetCurrentSession(&session);

        // Procesar comandos pendientes del usuario
        {
            std::queue<MediaCommand> localCmds;
            {
                std::lock_guard<std::mutex> lk(m_cmdMutex);
                std::swap(localCmds, m_commands);
            }
            while (!localCmds.empty() && session) {
                auto cmd = localCmds.front();
                localCmds.pop();

                ComPtr<IAsyncOperation<boolean>> boolOp;
                if (cmd.type == MediaCommandType::PlayPause) {
                    session->TryTogglePlayPauseAsync(&boolOp);
                } else if (cmd.type == MediaCommandType::Next) {
                    session->TrySkipNextAsync(&boolOp);
                } else if (cmd.type == MediaCommandType::Previous) {
                    session->TrySkipPreviousAsync(&boolOp);
                } else if (cmd.type == MediaCommandType::Seek) {
                    INT64 ticks = static_cast<INT64>(cmd.seekSeconds * 10000000.0);
                    session->TryChangePlaybackPositionAsync(ticks, &boolOp);
                }
                if (boolOp) {
                    boolean ok = FALSE;
                    AwaitWinRtAsync<IAsyncOperation<boolean>, IAsyncOperationCompletedHandler<boolean>>(
                        boolOp.Get(), __uuidof(IAsyncOperationCompletedHandler<boolean>), &ok);
                }
            }
        }

        if (!session) {
            std::lock_guard<std::mutex> lk(m_dataMutex);
            m_snapshot.hasSession = false;
            m_snapshot.isPlaying = false;
            m_snapshot.title.clear();
            m_snapshot.artist.clear();
            if (!lastTrackKey.empty() || !m_snapshot.thumbnailBytes.empty()) {
                ++thumbVer;
                m_snapshot.thumbnailVersion = thumbVer;
                m_snapshot.thumbnailBytes.clear();
            }
            lastTrackKey.clear();
            lastThumbBytes.clear();
        } else {
            bool playing = false;
            ComPtr<IGlobalSystemMediaTransportControlsSessionPlaybackInfo> playback;
            if (SUCCEEDED(session->GetPlaybackInfo(&playback)) && playback) {
                INT32 status = 0;
                if (SUCCEEDED(playback->get_PlaybackStatus(&status))) {
                    playing = (status == kPlaybackStatusPlaying);
                }
            }

            double dur = 0.0;
            double pos = 0.0;
            ComPtr<IGlobalSystemMediaTransportControlsSessionTimelineProperties> timeline;
            if (SUCCEEDED(session->GetTimelineProperties(&timeline)) && timeline) {
                TimeSpan startTs{}, endTs{}, posTs{};
                DateTime lastUpDt{};
                timeline->get_StartTime(&startTs);
                timeline->get_EndTime(&endTs);
                timeline->get_Position(&posTs);
                timeline->get_LastUpdatedTime(&lastUpDt);

                dur = std::max(0.0, static_cast<double>(endTs.Duration - startTs.Duration) / 10000000.0);
                pos = std::max(0.0, static_cast<double>(posTs.Duration - startTs.Duration) / 10000000.0);
                if (playing && lastUpDt.UniversalTime > 0) {
                    FILETIME ft{};
                    GetSystemTimeAsFileTime(&ft);
                    ULARGE_INTEGER uli{};
                    uli.LowPart = ft.dwLowDateTime;
                    uli.HighPart = ft.dwHighDateTime;
                    INT64 nowTicks = static_cast<INT64>(uli.QuadPart);
                    double delta = static_cast<double>(nowTicks - lastUpDt.UniversalTime) / 10000000.0;
                    if (delta > 0.0 && delta < 30.0) pos = std::min(dur, pos + delta);
                }
            }

            std::wstring title;
            std::wstring artist;
            ComPtr<IGlobalSystemMediaTransportControlsSessionMediaProperties> props;
            ComPtr<IAsyncOperationMediaProperties> propsOp;
            if (SUCCEEDED(session->TryGetMediaPropertiesAsync(&propsOp)) && propsOp) {
                HRESULT propHr = AwaitWinRtAsync<IAsyncOperationMediaProperties, IUnknown>(
                    propsOp.Get(), kIID_AsyncOpMediaPropertiesHandler, props.GetAddressOf());
                if (SUCCEEDED(propHr) && props) {
                    HSTRING hsTitle = nullptr;
                    HSTRING hsArtist = nullptr;
                    if (SUCCEEDED(props->get_Title(&hsTitle))) title = ConsumeHString(hsTitle);
                    if (SUCCEEDED(props->get_Artist(&hsArtist))) artist = ConsumeHString(hsArtist);
                }
            }

            std::wstring trackKey = title + L"|" + artist;
            std::vector<uint8_t> newThumb;
            bool thumbUpdated = false;
            auto now = std::chrono::steady_clock::now();
            bool trackChanged = (trackKey != lastTrackKey);
            if (trackChanged) {
                lastTrackKey = trackKey;
                lastTrackChangeTime = now;
            }
            bool withinGraceWindow = (now - lastTrackChangeTime) <= std::chrono::milliseconds(3000);

            if (trackChanged || withinGraceWindow) {
                ComPtr<IRandomAccessStreamReference> thumbRef;
                if (props && bufferFactory && SUCCEEDED(props->get_Thumbnail(&thumbRef)) && thumbRef) {
                    ComPtr<IAsyncOperation<IRandomAccessStreamWithContentType*>> openOp;
                    if (SUCCEEDED(thumbRef->OpenReadAsync(&openOp)) && openOp) {
                        ComPtr<IRandomAccessStreamWithContentType> stream;
                        HRESULT openHr = AwaitWinRtAsync<
                            IAsyncOperation<IRandomAccessStreamWithContentType*>,
                            IAsyncOperationCompletedHandler<IRandomAccessStreamWithContentType*>>(
                            openOp.Get(),
                            __uuidof(IAsyncOperationCompletedHandler<IRandomAccessStreamWithContentType*>),
                            stream.GetAddressOf());
                        if (SUCCEEDED(openHr) && stream) {
                            ComPtr<IRandomAccessStream> ras;
                            if (SUCCEEDED(stream.As(&ras)) && ras) {
                                UINT64 streamSize = 0;
                                ras->get_Size(&streamSize);
                                UINT32 size = static_cast<UINT32>(std::min<UINT64>(streamSize, 4 * 1024 * 1024));
                                ComPtr<IInputStream> input;
                                if (size > 0 && SUCCEEDED(ras->GetInputStreamAt(0, &input)) && input) {
                                    ComPtr<IBuffer> buf;
                                    if (SUCCEEDED(bufferFactory->Create(size, &buf)) && buf) {
                                        newThumb.reserve(size);
                                        while (newThumb.size() < size) {
                                            UINT32 remaining = size - static_cast<UINT32>(newThumb.size());
                                            ComPtr<IAsyncOperationWithProgress<IBuffer*, UINT32>> readOp;
                                            if (FAILED(input->ReadAsync(buf.Get(), remaining, InputStreamOptions_None, &readOp)) || !readOp)
                                                break;
                                            using ReadCompletedHandler = IAsyncOperationWithProgressCompletedHandler<IBuffer*, UINT32>;
                                            ComPtr<IBuffer> readBuf;
                                            HRESULT readHr = AwaitWinRtAsync<
                                                IAsyncOperationWithProgress<IBuffer*, UINT32>,
                                                ReadCompletedHandler>(
                                                readOp.Get(),
                                                __uuidof(ReadCompletedHandler),
                                                readBuf.GetAddressOf());
                                            if (FAILED(readHr) || !readBuf)
                                                break;

                                            UINT32 chunkLen = 0;
                                            readBuf->get_Length(&chunkLen);
                                            if (chunkLen == 0) break;

                                            ComPtr<Windows::Storage::Streams::IBufferByteAccess> byteAccess;
                                            BYTE* rawPtr = nullptr;
                                            if (FAILED(readBuf.As(&byteAccess)) || FAILED(byteAccess->Buffer(&rawPtr)) || !rawPtr)
                                                break;

                                            size_t oldSize = newThumb.size();
                                            newThumb.resize(oldSize + chunkLen);
                                            std::memcpy(newThumb.data() + oldSize, rawPtr, chunkLen);
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                if (!newThumb.empty() && newThumb != lastThumbBytes) {
                    lastThumbBytes = newThumb;
                    thumbUpdated = true;
                    ++thumbVer;
                }
            }

            {
                std::lock_guard<std::mutex> lk(m_dataMutex);
                m_snapshot.hasSession = !title.empty() || playing;
                m_snapshot.isPlaying = playing;
                m_snapshot.title = title;
                m_snapshot.artist = artist;
                m_snapshot.positionSec = pos;
                m_snapshot.durationSec = dur;
                if (thumbUpdated) {
                    m_snapshot.thumbnailVersion = thumbVer;
                    m_snapshot.thumbnailBytes = std::move(newThumb);
                }
            }
        }

        // Intervalo ligero (250 ms) para mantener consumo casi nulo
        for (int i = 0; i < 5 && m_running; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            std::lock_guard<std::mutex> lk(m_cmdMutex);
            if (!m_commands.empty()) break; // Despierta al instante ante comandos del usuario
        }
    }

    RoUninitialize();
}
