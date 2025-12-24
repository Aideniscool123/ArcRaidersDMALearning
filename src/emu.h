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
    extern uc_engine* uc;
    extern const uint64_t STACK_BASE;
    extern const uint64_t STACK_SIZE;
    
    bool Init();
    void Reset();
}
