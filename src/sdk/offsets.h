#pragma once
#include <cstdint>
#include <cstddef>
#include "game_data.h"

// ===========================================================================
// Offset map for Arc Raiders (PioneerGame.exe, Unreal Engine 5 build).
//
// Two sections:
//   VERIFIED - values from the original Poor Man's Radar research. These are
//              the ones the current code paths rely on. Re-check them after
//              every game patch.
//   PENDING  - the schema is final but the value has to be dumped from a live
//              match. A pending offset is kUnset (0) and every reader checks
//              IsSet() first, so the dependent feature stays inert instead of
//              reading garbage.
//
// Run `ArcRaidersRadar.exe --dump` with the DMA card attached to print the
// resolved chain and see which pending offsets are still unset.
// ===========================================================================

namespace Offsets {

    constexpr uint64_t kUnset = 0;
    constexpr bool IsSet(uint64_t value) { return value != kUnset; }

    // -----------------------------------------------------------------------
    // VERIFIED
    // -----------------------------------------------------------------------

    // Decrypt RVA ranges (for Unicorn emulation). Each stub takes its input in
    // a register and leaves the result in a register (or XMM0); see emu.cpp for
    // the exact contract.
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
        // Obtain the GameInstance with GetDecryptedGameInstance(GWorld).
    }

    namespace ULevel {
        constexpr uint64_t Actors      = 0x98;
        constexpr uint64_t ActorsCount = 0xA0;
        // ULevel::OwningWorld points back at the UWorld that owns this level.
        // This is what validates a decrypted UWorld candidate.
        constexpr uint64_t OwningWorld = 0xE8;
    }

    namespace UGameInstance {
        // TArray<ULocalPlayer*>
        constexpr uint64_t LocalPlayers = 0x140;
    }

    namespace UPlayer {
        // ULocalPlayer derives from UPlayer, which owns the PlayerController.
        constexpr uint64_t PlayerController = 0x30;
    }

    namespace APlayerController {
        constexpr uint64_t AcknowledgedPawn    = 0x2A0;
        constexpr uint64_t PlayerCameraManager = 0x2D0;
    }

    namespace APawn {
        constexpr uint64_t PlayerState   = 0x240;
        constexpr uint64_t RootComponent = 0x130;
    }

    namespace USceneComponent {
        // Relative location equals world location for a root component.
        constexpr uint64_t RelativeLocation = 0x11C; // FVector
        // Inferred: RelativeRotation directly follows the 12-byte FVector.
        constexpr uint64_t RelativeRotation = 0x128; // FRotator
    }

    // -----------------------------------------------------------------------
    // PENDING - dump from a live match before relying on these.
    // -----------------------------------------------------------------------

    namespace ACharacter {
        // ACharacter::Mesh (USkeletalMeshComponent*). Needed before any bone
        // read can happen: GetDecryptedBoneBase(mesh) takes this pointer.
        constexpr uint64_t Mesh = kUnset;
    }

    namespace APlayerState {
        // Health and shield in Arc Raiders are replicated on the player state.
        // Confirm the component/struct layout with --dump before enabling.
        constexpr uint64_t Health     = kUnset;
        constexpr uint64_t MaxHealth  = kUnset;
        constexpr uint64_t Shield     = kUnset;
        constexpr uint64_t TeamId     = kUnset;
        constexpr uint64_t PlayerName = kUnset; // FString
    }

    // Phase 4 actor classification. These two are what turn an actor into a
    // "Wasp" or a "Metal Crate"; both are still unmapped.
    namespace UObject {
        constexpr uint64_t Class = kUnset; // PENDING
    }

    namespace FName {
        // Name pool used to resolve the FName stored on a UClass.
        constexpr uint64_t Pool = kUnset; // PENDING
    }

    // Key-door interaction state. Both still need a live dump.
    namespace ADoor {
        constexpr uint64_t Locked = kUnset; // PENDING
        constexpr uint64_t Open   = kUnset; // PENDING
    }

    // The ESP needs the camera to project world positions onto the screen.
    // APlayerCameraManager::CameraCachePrivate is an inline FCameraCacheEntry.
    namespace APlayerCameraManager {
        constexpr uint64_t CameraCachePrivate = kUnset; // PENDING
    }

    // Layout inside FCameraCacheEntry / FMinimalViewInfo (UE5). These are the
    // usual values but must be confirmed together with CameraCachePrivate.
    namespace FCameraCacheEntry {
        constexpr uint64_t POV = 0x10; // FMinimalViewInfo (after float TimeStamp)
    }

    namespace FMinimalViewInfo {
        constexpr uint64_t Location = 0x00; // FVector
        constexpr uint64_t Rotation = 0x0C; // FRotator
        constexpr uint64_t FOV      = 0x18; // float
    }

    namespace Bones {
        // Layout of the buffer returned by GetDecryptedBoneBase(). The values
        // below assume a plain UE FTransform array (translation at +0x10,
        // 0x30-byte stride). Confirm them together with the indices below.
        constexpr uint64_t TranslationOffset = 0x10;
        constexpr uint64_t Stride            = 0x30;

        // BoneSlot -> the game's skeletal bone index. -1 means "not mapped".
        // Fill these from a bone dump; until then ReadBones() returns false.
        constexpr inline int32_t Indices[kBoneSlotCount] = {
            -1, // Head
            -1, // Neck
            -1, // Chest
            -1, // Pelvis
            -1, // LeftShoulder
            -1, // LeftElbow
            -1, // LeftHand
            -1, // RightShoulder
            -1, // RightElbow
            -1, // RightHand
            -1, // LeftHip
            -1, // LeftKnee
            -1, // LeftFoot
            -1, // RightHip
            -1, // RightKnee
            -1, // RightFoot
        };

        // True once at least one slot has been mapped.
        constexpr bool HasAnyIndex() {
            for (size_t i = 0; i < kBoneSlotCount; ++i) {
                if (Indices[i] >= 0) return true;
            }
            return false;
        }
    }
}
