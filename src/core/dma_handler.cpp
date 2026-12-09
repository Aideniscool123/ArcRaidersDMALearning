#include "dma_handler.h"
#include "emu.h"
#include "../sdk/offsets.h"

#include <iostream>
#include <cstring>

namespace {

// Rejects obviously invalid pointers (null, kernel space, non-canonical holes).
bool IsUserPointer(uint64_t p) {
    if (!p) return false;
    if (p >= 0xFFFF800000000000ull) return false;
    return true;
}

} // namespace

DMAHandler::DMAHandler() : connected(false), hVMM(nullptr), pid(0), baseAddress(0) {}

DMAHandler::~DMAHandler() { Shutdown(); }

void DMAHandler::Shutdown() {
    if (hVMM) {
        VMMDLL_Close(hVMM);
        hVMM = nullptr;
    }
    connected = false;
    pid = 0;
    baseAddress = 0;
}

bool DMAHandler::Initialize() {
    std::cout << "[DMA] Initializing..." << std::endl;

    // Try the FPGA device first, then fall back to whatever the user configured.
    const char* argvFpga[] = { "", "-device", "fpga", "-v" };
    hVMM = VMMDLL_Initialize(4, argvFpga);

    if (!hVMM) {
        std::cout << "[DMA] Failed to initialize VMMDLL. Trying default..." << std::endl;
        hVMM = VMMDLL_Initialize(0, nullptr);
    }

    if (!hVMM) {
        std::cerr << "[DMA] Failed to connect to DMA device." << std::endl;
        return false;
    }

    connected = true;
    std::cout << "[DMA] VMMDLL Initialized." << std::endl;

    if (!GetProcessID("PioneerGame.exe")) {
        std::cerr << "[DMA] Failed to find process PioneerGame.exe" << std::endl;
        Shutdown();
        return false;
    }

    std::cout << "[DMA] Found Process ID: " << pid << std::endl;

    baseAddress = GetModuleBase("PioneerGame.exe");
    if (!baseAddress) {
        std::cerr << "[DMA] Failed to resolve module base for PioneerGame.exe" << std::endl;
        Shutdown();
        return false;
    }

    std::cout << "[DMA] Base Address: 0x" << std::hex << baseAddress << std::dec << std::endl;
    return true;
}

bool DMAHandler::ReadMemory(uint64_t address, void* buffer, size_t size) {
    if (!connected || !hVMM || !pid) return false;
    if (!buffer || size == 0) return false;
    // VMMDLL_MemReadEx takes a DWORD length; refuse absurd requests instead of
    // silently truncating them.
    if (size > 0x10000000ull) return false;

    return VMMDLL_MemReadEx(hVMM, pid, address, static_cast<PBYTE>(buffer),
                            static_cast<DWORD>(size), nullptr, VMMDLL_FLAG_NOCACHE) != FALSE;
}

bool DMAHandler::GetProcessID(const std::string& processName) {
    DWORD foundPid = 0;
    if (!VMMDLL_PidGetFromName(hVMM, processName.c_str(), &foundPid)) return false;
    pid = foundPid;
    return true;
}

uint64_t DMAHandler::GetModuleBase(const std::string& moduleName) {
    return VMMDLL_ProcessGetModuleBaseU(hVMM, pid, moduleName.c_str());
}

uint64_t DMAHandler::GetBaseAddress() {
    return baseAddress;
}

uint64_t DMAHandler::GetBaseSize(const std::string& moduleName) {
    if (!connected || !hVMM || !pid) return 0;

    PVMMDLL_MAP_MODULEENTRY pModuleEntry = nullptr;
    if (!VMMDLL_Map_GetModuleFromNameU(hVMM, pid, moduleName.c_str(), &pModuleEntry, 0)) {
        return 0;
    }

    uint64_t size = pModuleEntry->cbImageSize;
    VMMDLL_MemFree(pModuleEntry);
    return size;
}

bool DMAHandler::GetLocalPlayer(uint64_t gWorld, PlayerData& out) {
    if (!connected || !gWorld) return false;

    // GWorld -> GameInstance (the pointer is encrypted, so emulate the game's
    // own decrypt stub rather than reversing it by hand).
    const uint64_t gameInstance = GetDecryptedGameInstance(gWorld);
    if (!IsUserPointer(gameInstance)) return false;

    // GameInstance -> LocalPlayers (TArray<ULocalPlayer*>)
    const uint64_t localPlayers = Read<uint64_t>(gameInstance + Offsets::UGameInstance::LocalPlayers);
    const int32_t localCount = Read<int32_t>(gameInstance + Offsets::UGameInstance::LocalPlayers + 0x8);
    if (!IsUserPointer(localPlayers) || localCount <= 0 || localCount > 8) return false;

    // LocalPlayers[0] -> ULocalPlayer -> PlayerController
    const uint64_t localPlayer = Read<uint64_t>(localPlayers);
    if (!IsUserPointer(localPlayer)) return false;

    const uint64_t playerController = Read<uint64_t>(localPlayer + Offsets::UPlayer::PlayerController);
    if (!IsUserPointer(playerController)) return false;

    // PlayerController -> pawn
    const uint64_t pawn = Read<uint64_t>(playerController + Offsets::APlayerController::AcknowledgedPawn);
    if (!IsUserPointer(pawn)) return false;

    const uint64_t rootComponent = Read<uint64_t>(pawn + Offsets::APawn::RootComponent);
    if (!IsUserPointer(rootComponent)) return false;

    const Vector3 position = Read<Vector3>(rootComponent + Offsets::USceneComponent::RelativeLocation);
    if (!position.IsFinite() || position.IsZero()) return false;

    out.address = pawn;
    out.position = position;
    out.name = "LocalPlayer";
    out.teamId = 0;   // TODO: read from PlayerState once that is mapped
    out.health = 0.0f; // TODO: read from PlayerState once health is mapped
    out.isLocal = true;
    return true;
}

std::vector<PlayerData> DMAHandler::GetPlayers(uint64_t gWorld, uint64_t localPawn) {
    std::vector<PlayerData> players;
    if (!connected || !gWorld) return players;

    // 1. Get the PersistentLevel
    const uint64_t persistentLevel = Read<uint64_t>(gWorld + Offsets::UWorld::PersistentLevel);
    if (!IsUserPointer(persistentLevel)) return players;

    // 2. Get the Actors array and count
    const uint64_t actorsArray = Read<uint64_t>(persistentLevel + Offsets::ULevel::Actors);
    const int32_t actorCount = Read<int32_t>(persistentLevel + Offsets::ULevel::ActorsCount);

    if (!IsUserPointer(actorsArray) || actorCount <= 0 || actorCount > 10000) return players;

    players.reserve(static_cast<size_t>(actorCount));

    // 3. Iterate through all actors
    for (int32_t i = 0; i < actorCount; ++i) {
        const uint64_t actor = Read<uint64_t>(actorsArray + (i * sizeof(uint64_t)));
        if (!IsUserPointer(actor)) continue;

        // 4. Check for a RootComponent (filters out non-physical objects like
        //    lights and triggers). Actors that are not scene components simply
        //    fail this read.
        const uint64_t rootComponent = Read<uint64_t>(actor + Offsets::APawn::RootComponent);
        if (!IsUserPointer(rootComponent)) continue;

        // 5. Read the position
        const Vector3 pos = Read<Vector3>(rootComponent + Offsets::USceneComponent::RelativeLocation);

        // 6. Validate the position to ignore garbage data
        if (!pos.IsFinite() || pos.IsZero()) continue;

        // 7. Create a PlayerData entry
        PlayerData p;
        p.address = actor;
        p.position = pos;
        p.name = "Actor_" + std::to_string(i);
        p.teamId = 0;    // TODO: read from PlayerState
        p.health = 0.0f; // TODO: read from PlayerState
        p.isLocal = (localPawn != 0 && actor == localPawn);

        players.push_back(std::move(p));
    }

    return players;
}
