#include "AudioEngine.h"
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <endpointvolume.h>
#include <wrl/client.h>
#include <complex>
#include <cmath>
#include <algorithm>

using Microsoft::WRL::ComPtr;
static constexpr float PI = 3.14159265358979323846f;

AudioEngine::AudioEngine() = default;
AudioEngine::~AudioEngine() { Stop(); }

void AudioEngine::Start() {
    if (m_running.exchange(true)) return;
    m_thread = std::thread(&AudioEngine::CaptureLoop, this);
}

void AudioEngine::Stop() {
    if (!m_running.exchange(false)) return;
    {
        std::lock_guard<std::mutex> lk(m_cvMutex);
        m_captureEnabled = false;
    }
    m_cv.notify_all();
    if (m_thread.joinable()) m_thread.join();
}

void AudioEngine::SetCaptureEnabled(bool enabled) {
    bool prev = m_captureEnabled.exchange(enabled);
    if (prev != enabled) {
        m_cv.notify_all();
        if (!enabled) {
            std::lock_guard<std::mutex> lk(m_barsMutex);
            m_bars.fill(0.0f);
        }
    }
}

std::array<float, AudioEngine::BAR_COUNT> AudioEngine::GetBars() const {
    std::lock_guard<std::mutex> lk(m_barsMutex);
    return m_bars;
}

float AudioEngine::GetMasterVolume() const {
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    bool uninit = SUCCEEDED(hr);
    float level = 0.5f;
    ComPtr<IMMDeviceEnumerator> enumerator;
    ComPtr<IMMDevice> device;
    ComPtr<IAudioEndpointVolume> epVol;
    if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&enumerator))) &&
        SUCCEEDED(enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device)) &&
        SUCCEEDED(device->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(epVol.GetAddressOf())))) {
        epVol->GetMasterVolumeLevelScalar(&level);
    }
    if (uninit) CoUninitialize();
    return level;
}

float AudioEngine::AdjustMasterVolume(float delta) {
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    bool uninit = SUCCEEDED(hr);
    float level = 0.5f;
    ComPtr<IMMDeviceEnumerator> enumerator;
    ComPtr<IMMDevice> device;
    ComPtr<IAudioEndpointVolume> epVol;
    if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&enumerator))) &&
        SUCCEEDED(enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device)) &&
        SUCCEEDED(device->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(epVol.GetAddressOf())))) {
        epVol->GetMasterVolumeLevelScalar(&level);
        level = std::clamp(level + delta, 0.0f, 1.0f);
        epVol->SetMute(FALSE, nullptr);
        epVol->SetMasterVolumeLevelScalar(level, nullptr);
    }
    if (uninit) CoUninitialize();
    return level;
}

void AudioEngine::CaptureLoop() {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);

    while (m_running) {
        // Suspensión total del hilo cuando no hay música activa (0% CPU)
        {
            std::unique_lock<std::mutex> lk(m_cvMutex);
            m_cv.wait(lk, [&] { return !m_running || m_captureEnabled.load(); });
        }
        if (!m_running) break;

        ComPtr<IMMDeviceEnumerator> enumerator;
        ComPtr<IMMDevice> device;
        ComPtr<IAudioClient> client;
        ComPtr<IAudioCaptureClient> capture;
        WAVEFORMATEX* wf = nullptr;

        if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&enumerator))) ||
            FAILED(enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device)) ||
            FAILED(device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(client.GetAddressOf()))) ||
            FAILED(client->GetMixFormat(&wf))) {
            Sleep(500);
            continue;
        }

        HRESULT hr = client->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK, 200000, 0, wf, nullptr);
        int channels = wf->nChannels;
        bool isFloat = (wf->wFormatTag == WAVE_FORMAT_IEEE_FLOAT) ||
                       (wf->wFormatTag == WAVE_FORMAT_EXTENSIBLE && wf->wBitsPerSample == 32);
        CoTaskMemFree(wf);

        if (FAILED(hr) || FAILED(client->GetService(IID_PPV_ARGS(&capture))) || FAILED(client->Start())) {
            Sleep(500);
            continue;
        }

        while (m_running && m_captureEnabled) {
            UINT32 packetLen = 0;
            hr = capture->GetNextPacketSize(&packetLen);
            if (FAILED(hr)) break;

            if (packetLen == 0) {
                // Caída suave cuando hay silencio breve
                {
                    std::lock_guard<std::mutex> lk(m_barsMutex);
                    for (float& b : m_bars) b *= 0.85f;
                }
                Sleep(14);
                continue;
            }

            while (packetLen > 0 && m_running && m_captureEnabled) {
                BYTE* data = nullptr;
                UINT32 frames = 0;
                DWORD flags = 0;
                if (FAILED(capture->GetBuffer(&data, &frames, &flags, nullptr, nullptr))) break;

                if (flags & AUDCLNT_BUFFERFLAGS_SILENT) {
                    std::lock_guard<std::mutex> lk(m_barsMutex);
                    for (float& b : m_bars) b *= 0.82f;
                } else if (isFloat && data && frames > 0) {
                    ProcessSamples(reinterpret_cast<const float*>(data), frames, channels);
                }

                capture->ReleaseBuffer(frames);
                if (FAILED(capture->GetNextPacketSize(&packetLen))) break;
            }
        }
        client->Stop();
    }

    CoUninitialize();
}

void AudioEngine::ProcessSamples(const float* data, UINT32 frames, int channels) {
    if (channels <= 0) return;
    for (UINT32 i = 0; i < frames; ++i) {
        float mono = 0.0f;
        for (int c = 0; c < channels; ++c) mono += data[i * channels + c];
        mono /= static_cast<float>(channels);
        m_ring[m_ringPos] = mono;
        m_ringPos = (m_ringPos + 1) & 127;
    }
    ComputeFFT(m_ring);
}

void AudioEngine::ComputeFFT(const std::array<float, 128>& input) {
    constexpr int N = 128;
    std::array<std::complex<float>, N> buf;

    // Ventana de Hann + reordenamiento bit-reversal
    for (int i = 0; i < N; ++i) {
        int rev = 0;
        for (int b = 0; b < 7; ++b) if (i & (1 << b)) rev |= (1 << (6 - b));
        float hann = 0.5f * (1.0f - std::cos(2.0f * PI * i / (N - 1)));
        buf[rev] = std::complex<float>(input[(m_ringPos + i) & 127] * hann, 0.0f);
    }

    // FFT Cooley-Tukey Radix-2 in-place
    for (int len = 2; len <= N; len <<= 1) {
        float ang = -2.0f * PI / len;
        std::complex<float> wlen(std::cos(ang), std::sin(ang));
        for (int i = 0; i < N; i += len) {
            std::complex<float> w(1.0f, 0.0f);
            for (int j = 0; j < len / 2; ++j) {
                auto u = buf[i + j];
                auto v = buf[i + j + len / 2] * w;
                buf[i + j] = u + v;
                buf[i + j + len / 2] = u - v;
                w *= wlen;
            }
        }
    }

    // Agrupar 64 bins en 7 bandas musicales con ataque rápido y caída diferenciada por frecuencia
    static constexpr int ranges[BAR_COUNT + 1] = { 1, 2, 4, 7, 12, 20, 34, 56 };
    static constexpr float decay[BAR_COUNT] = { 0.86f, 0.84f, 0.82f, 0.79f, 0.76f, 0.72f, 0.68f };
    std::lock_guard<std::mutex> lk(m_barsMutex);
    for (int b = 0; b < BAR_COUNT; ++b) {
        float sum = 0.0f;
        int count = ranges[b + 1] - ranges[b];
        for (int k = ranges[b]; k < ranges[b + 1]; ++k) {
            sum += std::abs(buf[k]);
        }
        float mag = std::clamp((sum / std::max(1, count)) * 0.24f, 0.0f, 1.0f);
        m_bars[b] = (mag > m_bars[b])
            ? (m_bars[b] * 0.40f + mag * 0.60f)
            : (m_bars[b] * decay[b] + mag * (1.0f - decay[b]));
    }
}
