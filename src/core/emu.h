#pragma once
#include <cstdint>
#include <unicorn/unicorn.h>

// Decrypt functions using Unicorn emulator
uint64_t GetDecryptedGWorld();
uint64_t GetDecryptedGameInstance(uint64_t GWorld);
uint64_t GetDecryptedCameraManager(uint64_t PlayerController);
uint64_t GetDecryptedBoneBase(uint64_t mesh);

namespace emu
{
    // Virtual stack region inside Unicorn (never touches the real process).
    inline constexpr uint64_t STACK_BASE = 0x0000000080000000ull;
    inline constexpr uint64_t STACK_SIZE = 0x00200000ull; // 2 MB

    extern uc_engine* uc;

    bool Init();
    void Reset();
}
