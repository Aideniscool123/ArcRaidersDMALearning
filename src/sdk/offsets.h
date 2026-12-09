#pragma once
#include <cstdint>

namespace Offsets {
    // These offsets are from the original Poor Man's Radar source.
    // You need to update these when the game patches.

    // Decrypt RVA ranges (for Unicorn emulation).
    // Each stub takes its input in a register and leaves the result in a
    // register (or XMM0); see emu.cpp for the exact contract.
    namespace Decrypt {
        // GWorld: RVA 0x4F80DFC .. 0x4F80EF4, result in one of the regs
        constexpr uint64_t GWorld_Start = 0x4F80DFC;
        constexpr uint64_t GWorld_End   = 0x4F80EF4;

        // GameInstance: RVA 0x2A5891F .. 0x2A58953, RCX = GWorld, result in XMM0
        constexpr uint64_t GameInstance_Start = 0x2A5891F;
        constexpr uint64_t GameInstance_End   = 0x2A58953;

        // CameraManager: RVA 0x2A66AE9 .. 0x2A66BF9, RAX = PlayerController, result in RAX
        constexpr uint64_t CameraManager_Start = 0x2A66AE9;
        constexpr uint64_t CameraManager_End   = 0x2A66BF9;

        // BoneBase: RVA 0x3076D50 .. 0x3076E64, RCX = Mesh, result in RAX
        constexpr uint64_t BoneBase_Start = 0x3076D50;
        constexpr uint64_t BoneBase_End   = 0x3076E64;
    }

    namespace UWorld {
        constexpr uint64_t PersistentLevel = 0xE8;
        // NOTE: UWorld::OwningGameInstance is a different member and NOT 0xE8.
        // Obtain the GameInstance with GetDecryptedGameInstance(GWorld) in emu.cpp.
    }

    namespace ULevel {
        constexpr uint64_t Actors       = 0x98;
        constexpr uint64_t ActorsCount  = 0xA0;
        // ULevel::OwningWorld points back at the UWorld that owns this level.
        // This is what validates a decrypted UWorld candidate.
        constexpr uint64_t OwningWorld  = 0xE8;
    }

    namespace UGameInstance {
        // TArray<ULocalPlayer*>
        constexpr uint64_t LocalPlayers = 0x140;
    }

    namespace UPlayer {
        constexpr uint64_t PlayerController = 0x30;
    }

    namespace APlayerController {
        constexpr uint64_t AcknowledgedPawn     = 0x2A0;
        constexpr uint64_t PlayerCameraManager  = 0x2D0;
    }

    namespace APawn {
        constexpr uint64_t PlayerState    = 0x240;
        constexpr uint64_t RootComponent  = 0x130;
    }

    namespace USceneComponent {
        // Relative location is equivalent to world location for a root component.
        constexpr uint64_t RelativeLocation = 0x11C; // FVector
    }
}
