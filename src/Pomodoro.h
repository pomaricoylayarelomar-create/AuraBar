#pragma once
#include <chrono>
#include <string>
#include <cstdio>

class PomodoroTimer {
public:
    static constexpr int WORK_SECONDS  = 25 * 60;
    static constexpr int BREAK_SECONDS = 5 * 60;

    bool running = false;
    bool isBreak = false;
    int totalSeconds = WORK_SECONDS;
    int remainingSeconds = WORK_SECONDS;

    void Toggle() {
        running = !running;
        m_lastTick = std::chrono::steady_clock::now();
    }

    void ResetOrSwitch() {
        if (running) {
            running = false;
            remainingSeconds = totalSeconds;
        } else {
            isBreak = !isBreak;
            totalSeconds = isBreak ? BREAK_SECONDS : WORK_SECONDS;
            remainingSeconds = totalSeconds;
        }
    }

    void Update() {
        if (!running) return;
        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - m_lastTick).count();
        if (elapsed >= 1) {
            m_lastTick += std::chrono::seconds(elapsed);
            remainingSeconds -= static_cast<int>(elapsed);
            if (remainingSeconds <= 0) {
                isBreak = !isBreak;
                totalSeconds = isBreak ? BREAK_SECONDS : WORK_SECONDS;
                remainingSeconds = totalSeconds;
                running = false;
            }
        }
    }

    float GetProgress() const {
        if (totalSeconds <= 0) return 0.0f;
        return 1.0f - (static_cast<float>(remainingSeconds) / static_cast<float>(totalSeconds));
    }

    bool IsActiveOrStarted() const {
        return running || remainingSeconds < totalSeconds;
    }

    std::wstring FormatTime() const {
        int m = remainingSeconds / 60;
        int s = remainingSeconds % 60;
        wchar_t buf[16]{};
        swprintf_s(buf, L"%02d:%02d", m, s);
        return buf;
    }

private:
    std::chrono::steady_clock::time_point m_lastTick = std::chrono::steady_clock::now();
};
