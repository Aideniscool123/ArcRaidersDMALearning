#include "dma_handler.h"
#include "emu.h"
#include "../sdk/offsets.h"

#include <iostream>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <cctype>
#include <utility>
#include <vector>

namespace {

// Maps an actor's class name ("BP_Wasp_C", "Shredder_Character", ...) onto the
// current ARC roster. Husks are lootable remains, not live machines.
ArcBotType ClassifyArcBotName(const std::string& className) {
    struct Pattern {
        std::string needle;
        ArcBotType  type;
    };

    static const std::vector<Pattern> patterns = [] {
        std::vector<Pattern> list;
        for (int i = 1; i < static_cast<int>(ArcBotType::Count); ++i) {
            std::string needle = kArcBotNames[i];
            needle.erase(std::remove(needle.begin(), needle.end(), ' '), needle.end());

            std::string lower;
            lower.reserve(needle.size());
            for (char c : needle) {
                lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
            }
            list.push_back({ lower, static_cast<ArcBotType>(i) });
        }

        // Longest first so "ARC Frigate Cannon" wins over "ARC Frigate".
        std::sort(list.begin(), list.end(), [](const Pattern& a, const Pattern& b) {
            return a.needle.size() > b.needle.size();
        });
        return list;
    }();

    std::string haystack;
    haystack.reserve(className.size());
    for (char c : className) {
        if (c == ' ') continue;
        haystack.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }

    if (haystack.find("husk") != std::string::npos) return ArcBotType::Unknown;

    for (const auto& pattern : patterns) {
        if (haystack.find(pattern.needle) != std::string::npos) return pattern.type;
    }
    return ArcBotType::Unknown;
}

// Maps an actor class name onto one of the 85 container types.
ContainerType ClassifyContainerName(const std::string& className) {
    struct Pattern {
        std::string   needle;
        ContainerType type;
    };

    static const std::vector<Pattern> patterns = [] {
        std::vector<Pattern> list;
        for (int i = 1; i < static_cast<int>(ContainerType::Count); ++i) {
            std::string needle = kContainerNames[i];
            needle.erase(std::remove(needle.begin(), needle.end(), ' '), needle.end());

            std::string lower;
            lower.reserve(needle.size());
            for (char c : needle) {
                lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
            }
            list.push_back({ lower, static_cast<ContainerType>(i) });
        }

        // Longest first so "Computer Panel Drawer" beats "Computer".
        std::sort(list.begin(), list.end(), [](const Pattern& a, const Pattern& b) {
            return a.needle.size() > b.needle.size();
        });
        return list;
    }();

    std::string haystack;
    haystack.reserve(className.size());
    for (char c : className) {
        if (c == ' ') continue;
        haystack.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }

    for (const auto& pattern : patterns) {
        if (haystack.find(pattern.needle) != std::string::npos) return pattern.type;
    }
    return ContainerType::Unknown;
}

// Rejects obviously invalid pointers (null, kernel space, non-canonical holes).
bool IsUserPointer(uint64_t p) {
    if (!p) return false;
    if (p >= 0xFFFF800000000000ull) return false;
    return true;
}

// Guards against reading a plausible-looking but garbage float out of a wrong
// offset: health, max health and shield are all small non-negative numbers.
bool IsSaneStat(float value) {
    return std::isfinite(value) && value >= 0.0f && value <= 100000.0f;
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

bool DMAHandler::GetLocalPlayer(uint64_t gWorld, PlayerData& out, uint64_t* outPlayerController) {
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
    out.teamId = 0;
    out.health = 0.0f;
    out.isLocal = true;

    // Facing direction drives the radar rotation. The offset is inferred, so
    // reject implausible values instead of letting them spin the radar.
    const FRotator rotation = Read<FRotator>(rootComponent + Offsets::USceneComponent::RelativeRotation);
    const auto rotationSane = [](float v) {
        return std::isfinite(v) && v >= -3600.0f && v <= 3600.0f;
    };
    if (rotationSane(rotation.pitch) && rotationSane(rotation.yaw) && rotationSane(rotation.roll)) {
        out.rotation = rotation;
    }

    if (outPlayerController) {
        *outPlayerController = playerController;
    }

    // Health and bones are optional: they only populate once the pending
    // offsets in offsets.h have been dumped from a live match.
    ReadHealth(pawn, out.health, out.maxHealth, out.shield);
    out.hasBones = ReadBones(pawn, out.bones);

    return true;
}

bool DMAHandler::ReadCamera(uint64_t playerController, CameraData& out) {
    out = CameraData{};

    if (!Offsets::IsSet(Offsets::APlayerCameraManager::CameraCachePrivate)) return false;
    if (!IsUserPointer(playerController)) return false;

    const uint64_t manager =
        Read<uint64_t>(playerController + Offsets::APlayerController::PlayerCameraManager);
    if (!IsUserPointer(manager)) return false;

    const uint64_t pov = manager + Offsets::APlayerCameraManager::CameraCachePrivate +
                         Offsets::FCameraCacheEntry::POV;

    const Vector3  location = Read<Vector3>(pov + Offsets::FMinimalViewInfo::Location);
    const FRotator rotation = Read<FRotator>(pov + Offsets::FMinimalViewInfo::Rotation);
    const float    fov      = Read<float>(pov + Offsets::FMinimalViewInfo::FOV);

    if (!location.IsFinite() || location.IsZero()) return false;
    if (!std::isfinite(rotation.pitch) || !std::isfinite(rotation.yaw)) return false;
    if (!std::isfinite(fov) || fov < 1.0f || fov > 179.0f) return false;

    out.location = location;
    out.rotation = rotation;
    out.fov      = fov;
    out.valid    = true;
    return true;
}

bool DMAHandler::ReadHealth(uint64_t pawn, float& health, float& maxHealth, float& shield) {
    health = 0.0f;
    maxHealth = 0.0f;
    shield = 0.0f;

    if (!Offsets::IsSet(Offsets::APlayerState::Health)) return false;
    if (!IsUserPointer(pawn)) return false;

    const uint64_t playerState = Read<uint64_t>(pawn + Offsets::APawn::PlayerState);
    if (!IsUserPointer(playerState)) return false;

    const float rawHealth = Read<float>(playerState + Offsets::APlayerState::Health);
    if (!IsSaneStat(rawHealth)) return false;
    health = rawHealth;

    if (Offsets::IsSet(Offsets::APlayerState::MaxHealth)) {
        const float rawMax = Read<float>(playerState + Offsets::APlayerState::MaxHealth);
        if (IsSaneStat(rawMax)) maxHealth = rawMax;
    }

    if (Offsets::IsSet(Offsets::APlayerState::Shield)) {
        const float rawShield = Read<float>(playerState + Offsets::APlayerState::Shield);
        if (IsSaneStat(rawShield)) shield = rawShield;
    }

    return true;
}

bool DMAHandler::ReadBones(uint64_t pawn, BonePositions& out) {
    out = BonePositions{};

    if (!Offsets::IsSet(Offsets::ACharacter::Mesh)) return false;
    if (!Offsets::Bones::HasAnyIndex()) return false;
    if (!IsUserPointer(pawn)) return false;

    const uint64_t mesh = Read<uint64_t>(pawn + Offsets::ACharacter::Mesh);
    if (!IsUserPointer(mesh)) return false;

    // The bone base is obfuscated in Arc Raiders, so run the game's own stub.
    const uint64_t boneBase = GetDecryptedBoneBase(mesh);
    if (!IsUserPointer(boneBase)) return false;

    bool any = false;
    for (size_t slot = 0; slot < kBoneSlotCount; ++slot) {
        const int32_t boneIndex = Offsets::Bones::Indices[slot];
        if (boneIndex < 0) continue;

        const uint64_t address = boneBase
                               + static_cast<uint64_t>(boneIndex) * Offsets::Bones::Stride
                               + Offsets::Bones::TranslationOffset;
        const Vector3 position = Read<Vector3>(address);
        if (!position.IsFinite() || position.IsZero()) continue;

        out[slot] = position;
        any = true;
    }

    return any;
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

        // 7. Create a PlayerData entry. Actor classification (player vs. ARC
        //    machine vs. prop) needs class-name reads and lands in Phase 4;
        //    for now every physical actor is reported as a generic entity.
        PlayerData p;
        p.address = actor;
        p.position = pos;
        p.name = "Actor_" + std::to_string(i);
        p.isLocal = (localPawn != 0 && actor == localPawn);

        // No-op until the APlayerState offsets are mapped.
        ReadHealth(actor, p.health, p.maxHealth, p.shield);

        players.push_back(std::move(p));
    }

    return players;
}

bool DMAHandler::ReadActorClassName(uint64_t actor, std::string& out) {
    out.clear();

    if (!Offsets::IsSet(Offsets::UObject::Class)) return false;
    if (!Offsets::IsSet(Offsets::FName::Pool)) return false;
    if (!IsUserPointer(actor)) return false;

    const uint64_t uclass = Read<uint64_t>(actor + Offsets::UObject::Class);
    if (!IsUserPointer(uclass)) return false;

    // The UClass carries an FName; turning that index into text needs the name
    // pool layout, which is not mapped yet. This is the single place the
    // lookup will live once Offsets::FName::Pool is known.
    (void)uclass;
    return false;
}

std::vector<NPCData> DMAHandler::GetNpcs(uint64_t gWorld) {
    std::vector<NPCData> npcs;
    if (!connected || !gWorld) return npcs;

    // Without class names every actor is indistinguishable, so there is no
    // honest way to tell a Wasp from a crate yet.
    if (!Offsets::IsSet(Offsets::UObject::Class) || !Offsets::IsSet(Offsets::FName::Pool)) {
        return npcs;
    }

    const uint64_t persistentLevel = Read<uint64_t>(gWorld + Offsets::UWorld::PersistentLevel);
    if (!IsUserPointer(persistentLevel)) return npcs;

    const uint64_t actorsArray = Read<uint64_t>(persistentLevel + Offsets::ULevel::Actors);
    const int32_t actorCount = Read<int32_t>(persistentLevel + Offsets::ULevel::ActorsCount);
    if (!IsUserPointer(actorsArray) || actorCount <= 0 || actorCount > 10000) return npcs;

    for (int32_t i = 0; i < actorCount; ++i) {
        const uint64_t actor = Read<uint64_t>(actorsArray + (i * sizeof(uint64_t)));
        if (!IsUserPointer(actor)) continue;

        std::string className;
        if (!ReadActorClassName(actor, className)) continue;

        const ArcBotType type = ClassifyArcBotName(className);
        if (type == ArcBotType::Unknown) continue;

        const uint64_t rootComponent = Read<uint64_t>(actor + Offsets::APawn::RootComponent);
        if (!IsUserPointer(rootComponent)) continue;

        const Vector3 position =
            Read<Vector3>(rootComponent + Offsets::USceneComponent::RelativeLocation);
        if (!position.IsFinite() || position.IsZero()) continue;

        NPCData npc;
        npc.address = actor;
        npc.position = position;
        npc.type = type;
        npc.name = ToString(type);
        npc.isDead = false;

        npcs.push_back(std::move(npc));
    }

    return npcs;
}

std::vector<ContainerData> DMAHandler::GetContainers(uint64_t gWorld) {
    std::vector<ContainerData> containers;
    if (!connected || !gWorld) return containers;

    if (!Offsets::IsSet(Offsets::UObject::Class) || !Offsets::IsSet(Offsets::FName::Pool)) {
        return containers;
    }

    const uint64_t persistentLevel = Read<uint64_t>(gWorld + Offsets::UWorld::PersistentLevel);
    if (!IsUserPointer(persistentLevel)) return containers;

    const uint64_t actorsArray = Read<uint64_t>(persistentLevel + Offsets::ULevel::Actors);
    const int32_t actorCount = Read<int32_t>(persistentLevel + Offsets::ULevel::ActorsCount);
    if (!IsUserPointer(actorsArray) || actorCount <= 0 || actorCount > 10000) return containers;

    for (int32_t i = 0; i < actorCount; ++i) {
        const uint64_t actor = Read<uint64_t>(actorsArray + (i * sizeof(uint64_t)));
        if (!IsUserPointer(actor)) continue;

        std::string className;
        if (!ReadActorClassName(actor, className)) continue;

        const ContainerType type = ClassifyContainerName(className);
        if (type == ContainerType::Unknown) continue;

        const uint64_t rootComponent = Read<uint64_t>(actor + Offsets::APawn::RootComponent);
        if (!IsUserPointer(rootComponent)) continue;

        const Vector3 position =
            Read<Vector3>(rootComponent + Offsets::USceneComponent::RelativeLocation);
        if (!position.IsFinite() || position.IsZero()) continue;

        ContainerData container;
        container.address = actor;
        container.position = position;
        container.type = type;
        container.name = ToString(type);
        // Open/locked state needs the container/component offsets (pending).
        container.isOpen = false;
        container.isLocked = false;

        containers.push_back(std::move(container));
    }

    return containers;
}

std::vector<LootData> DMAHandler::GetLoot(uint64_t /*gWorld*/) {
    // Dropped items are named by their own FName rather than their class, so
    // this needs the item-name path on top of the class-name offsets.
    return {};
}

bool DMAHandler::WriteMemory(uint64_t address, const void* buffer, size_t size) {
    if (!connected || !hVMM || !pid) return false;
    if (!buffer || size == 0 || size > 0x1000) return false;

    return VMMDLL_MemWrite(hVMM, pid, address,
                           static_cast<PBYTE>(const_cast<void*>(buffer)),
                           static_cast<DWORD>(size)) != FALSE;
}

int DMAHandler::OpenAllKeyDoors(uint64_t gWorld) {
    if (!connected || !gWorld) return 0;

    // The sweep needs the door class and its locked/open state before it can
    // find a target, let alone write to it.
    if (!Offsets::IsSet(Offsets::ADoor::Locked) || !Offsets::IsSet(Offsets::ADoor::Open)) {
        return 0;
    }

    return 0;
}
