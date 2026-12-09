#include "pch.h"

#include <atomic>
#include <chrono>
#include <iostream>
#include <thread>

// Keep std::min/std::max usable even when this file is compiled outside the
// CMake project.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "core/dma_handler.h"
#include "core/emu.h"
#include "features/radar/radar.h"
#include "sdk/offsets.h"

DMAHandler mem;

namespace globals {
    uint64_t target_base = 0;
}

static const char* kProcessName = "PioneerGame.exe";

// Set when the user hits Ctrl+C so the main loop can shut down cleanly.
static std::atomic<bool> g_running{ true };

static BOOL WINAPI OnConsoleCtrl(DWORD ctrlType) {
    (void)ctrlType;
    g_running = false;
    return TRUE;
}

// Sleeps in small slices so Ctrl+C is handled promptly instead of after a
// full tick.
static void InterruptibleSleep(std::chrono::milliseconds total) {
    constexpr auto kSlice = std::chrono::milliseconds(50);
    for (auto slept = std::chrono::milliseconds(0); slept < total && g_running; slept += kSlice) {
        std::this_thread::sleep_for(kSlice);
    }
}

int main() {
    std::cout << "Arc Raiders Poor Man's Radar (DMA)" << std::endl;
    std::cout << "Credits: yurigagarin, Omdihar, bastok" << std::endl;
    std::cout << "========================================" << std::endl;

    SetConsoleCtrlHandler(OnConsoleCtrl, TRUE);

    if (!mem.Initialize()) {
        std::cerr << "Failed to initialize DMA." << std::endl;
        return 1;
    }

    globals::target_base = mem.GetBaseAddress();
    if (!globals::target_base) {
        std::cerr << "Failed to get base address for " << kProcessName << std::endl;
        return 1;
    }

    if (!emu::Init()) {
        std::cerr << "Failed to initialize Unicorn emulator." << std::endl;
        return 1;
    }

    Radar radar;

    while (g_running) {
        // Decrypt GWorld; the pointer is obfuscated, so the game's own stub is
        // emulated for every tick in case the world was recreated.
        const uint64_t gWorld = GetDecryptedGWorld();
        if (!gWorld) {
            InterruptibleSleep(std::chrono::seconds(1));
            continue;
        }

        // Resolve the local pawn first so distances are relative to the player
        // instead of the world origin, and so the actor walk can flag it.
        PlayerData localPlayer{};
        const bool hasLocalPlayer = mem.GetLocalPlayer(gWorld, localPlayer);

        std::vector<PlayerData> players =
            mem.GetPlayers(gWorld, hasLocalPlayer ? localPlayer.address : 0);

        radar.Render(players, localPlayer.position, hasLocalPlayer);

        // Sleep to prevent flooding the DMA device with requests.
        InterruptibleSleep(std::chrono::milliseconds(500));
    }

    std::cout << "Shutting down..." << std::endl;
    emu::Reset();
    mem.Shutdown();
    return 0;
}
