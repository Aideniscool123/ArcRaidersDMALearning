#include "pch.h"
#include <iostream>
#include <thread>
#include <chrono>
#include "core/dma_handler.h"
#include "core/emu.h"
#include "sdk/offsets.h"

// Global memory instance
DMAHandler mem;

namespace globals
{
    uint64_t target_base = 0;
}

static const char* kProcessName = "PioneerGame.exe";

int main()
{
    std::cout << "Arc Raiders Poor Man's Radar (DMA)" << std::endl;
    std::cout << "Credits: yurigagarin, Omdihar, bastok" << std::endl;
    std::cout << "========================================" << std::endl;

    // Initialize DMA
    if (!mem.Initialize())
    {
        std::cerr << "Failed to initialize DMA." << std::endl;
        return 1;
    }

    // Get base address
    globals::target_base = mem.GetBaseAddress();
    if (!globals::target_base)
    {
        std::cerr << "Failed to get base address for " << kProcessName << std::endl;
        return 1;
    }
    std::cout << "[Main] Base address: 0x" << std::hex << globals::target_base << std::dec << std::endl;

    // Initialize Unicorn emulator
    if (!emu::Init())
    {
        std::cerr << "Failed to initialize Unicorn emulator." << std::endl;
        return 1;
    }

    // Main loop
    while (true)
    {
        // Decrypt GWorld
        uint64_t gWorld = GetDecryptedGWorld();
        if (!gWorld)
        {
            std::cout << "[Main] Failed to get GWorld, retrying..." << std::endl;
            std::this_thread::sleep_for(std::chrono::seconds(1));
            continue;
        }

        // Decrypt GameInstance
        uint64_t gameInstance = GetDecryptedGameInstance(gWorld);
        if (!gameInstance)
        {
            std::cout << "[Main] Failed to get GameInstance" << std::endl;
        }

        std::cout << "[Main] GWorld: 0x" << std::hex << gWorld
                  << " GameInstance: 0x" << gameInstance << std::dec << std::endl;

        // TODO: Add radar rendering logic here
        // - Get LocalPlayer and LocalPawn
        // - Iterate actors to find other players
        // - Calculate relative positions
        // - Render radar overlay

        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    emu::Reset();
    return 0;
}
