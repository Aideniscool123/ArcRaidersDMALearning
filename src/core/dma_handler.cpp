#include "dma_handler.h"
#include "../sdk/offsets.h"
#include <iostream>
#include <cmath> // For std::isnan

DMAHandler::DMAHandler() : connected(false), hVMM(nullptr), pid(0), baseAddress(0) {}
DMAHandler::~DMAHandler() { if (hVMM) { VMMDLL_Close(hVMM); hVMM = nullptr; } }

// ... KEEP YOUR EXISTING Initialize(), ReadMemory(), GetProcessID(), GetModuleBase(), GetBaseAddress() and GetBaseSize() CODE HERE ...

// ADD THIS NEW FUNCTION AT THE BOTTOM OF THE FILE
std::vector<PlayerData> DMAHandler::GetPlayers(uint64_t gWorld) {
    std::vector<PlayerData> players;
    if (!connected || !gWorld) return players;

    // 1. Get the PersistentLevel
    uint64_t persistentLevel = Read<uint64_t>(gWorld + Offsets::UWorld::PersistentLevel);
    if (!persistentLevel) return players;

    // 2. Get the Actors array and count
    uint64_t actorsArray = Read<uint64_t>(persistentLevel + Offsets::ULevel::Actors);
    int actorCount = Read<int>(persistentLevel + Offsets::ULevel::ActorsCount);

    if (!actorsArray || actorCount <= 0 || actorCount > 10000) return players;

    // 3. Iterate through all actors
    for (int i = 0; i < actorCount; ++i) {
        uint64_t actor = Read<uint64_t>(actorsArray + (i * sizeof(uint64_t)));
        if (!actor) continue;

        // 4. Check for a RootComponent (filters out non-physical objects like lights/triggers)
        uint64_t rootComponent = Read<uint64_t>(actor + Offsets::APawn::RootComponent);
        if (!rootComponent) continue;

        // 5. Read the position
        Vector3 pos = Read<Vector3>(rootComponent + Offsets::USceneComponent::RelativeLocation);

        // 6. Validate the position to ignore garbage data
        if (pos.x == 0.0f && pos.y == 0.0f && pos.z == 0.0f) continue;
        if (std::isnan(pos.x) || std::isnan(pos.y) || std::isnan(pos.z)) continue;

        // 7. Create a PlayerData entry
        PlayerData p;
        p.address = actor;
        p.position = pos;
        p.name = "Actor_" + std::to_string(i);
        p.teamId = 0;
        p.health = 100.0f;
        p.isLocal = false;

        players.push_back(p);
    }
    return players;
}