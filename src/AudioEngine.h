#pragma once
#include <windows.h>
#include <array>
#include <atomic>
#include <thread>
#include <mutex>
#include <condition_variable>

// Captura de audio WASAPI Loopback + FFT 128 puntos + Control de volumen maestro
class AudioEngine {
public:
    static constexpr int BAR_COUNT = 7;

    AudioEngine();
    ~AudioEngine();

    void Start();
    void Stop();
    void SetCaptureEnabled(bool enabled); // Suspende el hilo a 0% CPU cuando no hay música

    std::array<float, BAR_COUNT> GetBars() const;
    float AdjustMasterVolume(float delta);
    float GetMasterVolume() const;

private:
    void CaptureLoop();
    void ProcessSamples(const float* data, UINT32 frames, int channels);
    void ComputeFFT(const std::array<float, 128>& input);

    std::thread m_thread;
    std::atomic<bool> m_running{ false };
    std::atomic<bool> m_captureEnabled{ false };
    std::mutex m_cvMutex;
    std::condition_variable m_cv;

    mutable std::mutex m_barsMutex;
    std::array<float, BAR_COUNT> m_bars{};
    std::array<float, 128> m_ring{};
    int m_ringPos = 0;
};
