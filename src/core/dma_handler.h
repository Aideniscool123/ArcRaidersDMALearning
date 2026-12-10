#pragma once
#include <cstdint>
#include <vector>
#include <string>
#include "vmmdll.h"
#include "frame_data.h"
#include "../sdk/game_data.h"

class DMAHandler {
public:
    DMAHandler();
    ~DMAHandler();

    DMAHandler(const DMAHandler&) = delete;
    DMAHandler& operator=(const DMAHandler&) = delete;

    // Connects to the DMA device and resolves the game process.
    bool Initialize();
    void Shutdown();

    bool IsConnected() const { return connected; }
    uint32_t GetPID() const { return pid; }

    bool ReadMemory(uint64_t address, void* buffer, size_t size);

    bool Read(uint64_t address, void* buffer, size_t size) { return ReadMemory(address, buffer, size); }

    template <typename T>
    T Read(uint64_t address) {
        T buffer{};
        if (ReadMemory(address, &buffer, sizeof(T))) return buffer;
        return T{};
    }

    uint64_t GetBaseAddress();
    uint64_t GetBaseSize(const std::string& moduleName);

    // Resolves the local pawn via GWorld -> GameInstance -> LocalPlayers[0]
    // -> PlayerController -> AcknowledgedPawn. Returns false if any link fails.
    // outPlayerController is optional and receives the owning controller.
    bool GetLocalPlayer(uint64_t gWorld, PlayerData& out, uint64_t* outPlayerController = nullptr);

    // Reads the camera POV used for world-to-screen. Returns false until
    // APlayerCameraManager::CameraCachePrivate has been mapped.
    bool ReadCamera(uint64_t playerController, CameraData& out);

    // Reads health / max health / shield from the pawn's player state.
    // Returns false and zeroes the outputs until APlayerState offsets are set.
    bool ReadHealth(uint64_t pawn, float& health, float& maxHealth, float& shield);

    // Reads the curated BoneSlot set into `out`. Returns false until the
    // ACharacter::Mesh offset and at least one bone index are mapped.
    bool ReadBones(uint64_t pawn, BonePositions& out);

    // Walks UWorld -> PersistentLevel -> Actors[]. When localPawn is non-zero the
    // matching actor is flagged as local.
    std::vector<PlayerData> GetPlayers(uint64_t gWorld, uint64_t localPawn = 0);

    // ARC machines (Phase 4). Needs actor class-name resolution, so it returns
    // nothing until Offsets::UObject::Class and Offsets::FName::Pool are mapped.
    std::vector<NPCData> GetNpcs(uint64_t gWorld);

    // Containers and loose items (Phase 4). Same class-name dependency.
    std::vector<ContainerData> GetContainers(uint64_t gWorld);
    std::vector<LootData>      GetLoot(uint64_t gWorld);

    // Writes to the game process. Needed by the key-door feature.
    bool WriteMemory(uint64_t address, const void* buffer, size_t size);

    // "Open all locked key doors". Returns how many doors were opened; requires
    // the door class/state offsets, so it is a scaffold for now.
    int OpenAllKeyDoors(uint64_t gWorld);

private:
    bool connected;
    VMM_HANDLE hVMM;
    uint32_t pid;
    uint64_t baseAddress;

    bool GetProcessID(const std::string& processName);
    uint64_t GetModuleBase(const std::string& moduleName);
    bool ReadActorClassName(uint64_t actor, std::string& out);
};
