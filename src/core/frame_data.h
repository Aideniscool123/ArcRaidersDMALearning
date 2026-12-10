#pragma once
#include <atomic>
#include <mutex>
#include <vector>

#include "../sdk/game_data.h"

// Raised by the key-door hotkey / menu button, consumed by the DMA thread.
extern std::atomic<bool> g_openKeyDoorsRequest;

// Camera as read from the game (or synthesised for the demo mode).
struct CameraData {
    Vector3  location{};
    FRotator rotation{};
    float    fov   = 90.0f;
    bool     valid = false;
};

// One snapshot of everything the renderer needs. The DMA thread publishes it;
// the overlay thread takes a copy each frame.
struct FrameData {
    bool        hasLocalPlayer = false;
    PlayerData  localPlayer;
    uint64_t    localPlayerController = 0;

    std::vector<PlayerData>    players;
    std::vector<NPCData>       npcs;
    std::vector<ContainerData> containers;
    std::vector<LootData>      loot;
    CameraData  camera;

    uint64_t    tick = 0;
    bool        demo = false;
};

class FrameStore {
public:
    void Publish(FrameData frame) {
        std::lock_guard<std::mutex> lock(mutex_);
        data_ = std::move(frame);
    }

    FrameData Snapshot() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return data_;
    }

private:
    mutable std::mutex mutex_;
    FrameData          data_;
};

extern FrameStore g_frames;
