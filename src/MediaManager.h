#pragma once
#include <string>
#include <vector>
#include <mutex>
#include <thread>
#include <atomic>
#include <queue>
#include <cstdint>

struct MediaSnapshot {
    bool hasSession = false;
    bool isPlaying = false;
    std::wstring title;
    std::wstring artist;
    double positionSec = 0.0;
    double durationSec = 0.0;
    uint64_t thumbnailVersion = 0;
    std::vector<uint8_t> thumbnailBytes;
};

enum class MediaCommandType { PlayPause, Next, Previous, Seek };

struct MediaCommand {
    MediaCommandType type;
    double seekSeconds = 0.0;
};

class MediaManager {
public:
    MediaManager();
    ~MediaManager();

    void Start();
    void Stop();

    MediaSnapshot GetSnapshot() const;
    void EnqueueCommand(MediaCommand cmd);

private:
    void WorkerLoop();

    std::thread m_thread;
    std::atomic<bool> m_running{ false };

    mutable std::mutex m_dataMutex;
    MediaSnapshot m_snapshot;

    std::mutex m_cmdMutex;
    std::queue<MediaCommand> m_commands;
};
