#include "pch.h"
#include <iostream>
#include <thread>
#include <chrono>
#include "core/dma_handler.h"
#include "core/emu.h"
#include "sdk/offsets.h"
#include "features/radar/radar.h"

DMAHandler mem;

namespace globals {
    uint64_t target_base = 0;
}

static const char* kProcessName = "PioneerGame.exe";

int main() {
    std::cout << "Arc Raiders Poor Man's Radar (DMA)" << std::endl;
    std::cout << "Credits: yurigagarin, Omdihar, bastok" << std::endl;
    std::cout << "========================================" << std::endl;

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

    while (true) {
        // Decrypt GWorld
        uint64_t gWorld = GetDecryptedGWorld();
        if (!gWorld) {
            std::this_thread::sleep_for(std::chrono::seconds(1));
            continue;
        }

        // 1. Fetch real players from memory
        std::vector<PlayerData> players = mem.GetPlayers(gWorld);

        // 2. Draw/Print the radar
        radar.Render(players);

        // Sleep to prevent crashing the DMA device from too many requests
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }

    emu::Reset();
    return 0;
}