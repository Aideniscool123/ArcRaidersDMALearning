#include "pch.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <iostream>
#include <string>
#include <thread>

// Keep std::min/std::max usable even when this file is compiled outside the
// CMake project.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "core/dma_handler.h"
#include "core/emu.h"
#include "core/frame_data.h"
#include "features/radar/radar.h"
#include "features/ui/overlay.h"
#include "sdk/offsets.h"

DMAHandler mem;
Overlay    g_overlay;
FrameStore g_frames;

std::atomic<bool> g_openKeyDoorsRequest{ false };

namespace globals {
    uint64_t target_base = 0;
}

static const char* kProcessName = "PioneerGame.exe";

// Set when the user hits Ctrl+C, the emergency hotkey, or menu -> Exit.
static std::atomic<bool> g_running{ true };
static std::atomic<bool> g_demoRunning{ false };

static BOOL WINAPI OnConsoleCtrl(DWORD ctrlType) {
    (void)ctrlType;
    g_running = false;
    return TRUE;
}

// Sleeps in small slices so Ctrl+C is handled promptly instead of after a
// full tick.
static void InterruptibleSleep(std::chrono::milliseconds total) {
    constexpr auto kSlice = std::chrono::milliseconds(50);
    for (auto slept = std::chrono::milliseconds(0); slept < total && g_running; slept += kSlice) {
        std::this_thread::sleep_for(kSlice);
    }
}

static bool InitializeSystems() {
    if (!mem.Initialize()) {
        std::cerr << "Failed to initialize DMA." << std::endl;
        return false;
    }

    globals::target_base = mem.GetBaseAddress();
    if (!globals::target_base) {
        std::cerr << "Failed to get base address for " << kProcessName << std::endl;
        return false;
    }

    if (!emu::Init()) {
        std::cerr << "Failed to initialize Unicorn emulator." << std::endl;
        return false;
    }

    return true;
}

// ---------------------------------------------------------------------------
// Synthetic scene used by --demo so the radar and ESP can be checked without
// the DMA card or the game running.
// ---------------------------------------------------------------------------

static FrameData BuildDemoFrame(float time) {
    constexpr float kPi = 3.14159265358979323846f;

    FrameData frame;
    frame.demo = true;
    frame.hasLocalPlayer = true;

    const float yaw = 40.0f + std::sin(time * 0.6f) * 12.0f;

    frame.localPlayer.address = 0x1000;
    frame.localPlayer.name = "LocalPlayer";
    frame.localPlayer.position = { 0.0f, 0.0f, 0.0f };
    frame.localPlayer.rotation = { 0.0f, yaw, 0.0f };
    frame.localPlayer.teamId = 1;
    frame.localPlayer.isLocal = true;

    struct Spec {
        float       forwardM;
        float       rightM;
        float       health;
        int         team;
        const char* name;
        bool        bones;
    };

    // Placed relative to a fixed heading so the animated yaw sweeps them across
    // the view instead of carrying them along.
    const Spec specs[] = {
        {  40.0f,   0.0f, 100.0f, 2, "Raider-01",   true  },
        {  70.0f, -19.0f,  72.0f, 2, "Raider-02",   true  },
        { 120.0f,  39.0f,  45.0f, 1, "Squadmate",   true  },
        { 200.0f, -60.0f,  18.0f, 2, "Raider-03",   false },
        { 300.0f,  90.0f, 100.0f, 2, "Raider-04",   false },
        { -25.0f,   8.0f, 100.0f, 2, "Behind-You",  false },
    };

    const float baseYaw = 40.0f * kPi / 180.0f;
    const Vector3 baseForward{ std::cos(baseYaw), std::sin(baseYaw), 0.0f };
    const Vector3 baseRight{ -std::sin(baseYaw), std::cos(baseYaw), 0.0f };

    const auto place = [&](float forwardM, float rightM) {
        return Vector3{
            (baseForward.x * forwardM + baseRight.x * rightM) * kUnrealUnitsPerMeter,
            (baseForward.y * forwardM + baseRight.y * rightM) * kUnrealUnitsPerMeter,
            0.0f,
        };
    };

    for (const auto& spec : specs) {
        PlayerData p;
        p.address = reinterpret_cast<uint64_t>(&spec);
        p.position = {
            (baseForward.x * spec.forwardM + baseRight.x * spec.rightM) * kUnrealUnitsPerMeter,
            (baseForward.y * spec.forwardM + baseRight.y * spec.rightM) * kUnrealUnitsPerMeter,
            0.0f,
        };
        p.name = spec.name;
        p.teamId = spec.team;
        p.health = spec.health;
        p.maxHealth = 100.0f;
        // Face the local player so the "aiming at you" warning is real.
        p.rotation = { 0.0f, std::atan2(-p.position.y, -p.position.x) * 180.0f / kPi, 0.0f };

        if (spec.bones) {
            p.hasBones = true;

            const auto bone = [&](float dz, float lateral) {
                return Vector3{ p.position.x + lateral, p.position.y, p.position.z + dz };
            };

            p.bones[static_cast<size_t>(BoneSlot::Head)]          = bone(80.0f, 0.0f);
            p.bones[static_cast<size_t>(BoneSlot::Neck)]          = bone(66.0f, 0.0f);
            p.bones[static_cast<size_t>(BoneSlot::Chest)]         = bone(46.0f, 0.0f);
            p.bones[static_cast<size_t>(BoneSlot::Pelvis)]        = bone(0.0f, 0.0f);
            p.bones[static_cast<size_t>(BoneSlot::LeftShoulder)]  = bone(50.0f, -22.0f);
            p.bones[static_cast<size_t>(BoneSlot::LeftElbow)]     = bone(30.0f, -30.0f);
            p.bones[static_cast<size_t>(BoneSlot::LeftHand)]      = bone(10.0f, -32.0f);
            p.bones[static_cast<size_t>(BoneSlot::RightShoulder)] = bone(50.0f, 22.0f);
            p.bones[static_cast<size_t>(BoneSlot::RightElbow)]    = bone(30.0f, 30.0f);
            p.bones[static_cast<size_t>(BoneSlot::RightHand)]     = bone(10.0f, 32.0f);
            p.bones[static_cast<size_t>(BoneSlot::LeftHip)]       = bone(-6.0f, -12.0f);
            p.bones[static_cast<size_t>(BoneSlot::LeftKnee)]      = bone(-46.0f, -14.0f);
            p.bones[static_cast<size_t>(BoneSlot::LeftFoot)]      = bone(-86.0f, -16.0f);
            p.bones[static_cast<size_t>(BoneSlot::RightHip)]      = bone(-6.0f, 12.0f);
            p.bones[static_cast<size_t>(BoneSlot::RightKnee)]     = bone(-46.0f, 14.0f);
            p.bones[static_cast<size_t>(BoneSlot::RightFoot)]     = bone(-86.0f, 16.0f);
        }

        frame.players.push_back(std::move(p));
    }

    struct NpcSpec {
        float      forwardM;
        float      rightM;
        ArcBotType type;
        bool       destroyed;
    };

    const NpcSpec npcSpecs[] = {
        {  55.0f, -33.0f, ArcBotType::Wasp,     false },
        {  85.0f,  30.0f, ArcBotType::Shredder, false },
        {  95.0f,  -8.0f, ArcBotType::Wasp,     true  },
        { 140.0f,  42.0f, ArcBotType::Bastion,  false },
        { 230.0f, -70.0f, ArcBotType::Queen,    false },
    };

    for (const auto& spec : npcSpecs) {
        NPCData machine;
        machine.address = reinterpret_cast<uint64_t>(&spec);
        machine.type = spec.type;
        machine.name = ToString(spec.type);
        machine.position = {
            (baseForward.x * spec.forwardM + baseRight.x * spec.rightM) * kUnrealUnitsPerMeter,
            (baseForward.y * spec.forwardM + baseRight.y * spec.rightM) * kUnrealUnitsPerMeter,
            0.0f,
        };
        machine.isDead = spec.destroyed;
        frame.npcs.push_back(std::move(machine));
    }

    struct ContainerSpec {
        float         forwardM;
        float         rightM;
        ContainerType type;
        bool          locked;
    };

    const ContainerSpec containerSpecs[] = {
        { 12.0f,  -4.0f, ContainerType::WeaponCase, true  },
        { 18.0f,   6.0f, ContainerType::MetalCrate, false },
        { 30.0f, -10.0f, ContainerType::RedLocker,  true  },
        { 45.0f,  12.0f, ContainerType::MedicalBag, false },
        { 25.0f, -18.0f, ContainerType::WaspHusk,   false },
        { 60.0f,  20.0f, ContainerType::Harvester,  false },
    };

    for (const auto& spec : containerSpecs) {
        ContainerData container;
        container.address = reinterpret_cast<uint64_t>(&spec);
        container.type = spec.type;
        container.name = ToString(spec.type);
        container.position = place(spec.forwardM, spec.rightM);
        container.isLocked = spec.locked;
        frame.containers.push_back(std::move(container));
    }

    struct ItemSpec {
        float       forwardM;
        float       rightM;
        const char* name;
        int32_t     count;
    };

    const ItemSpec itemSpecs[] = {
        { 10.0f,   3.0f, "Advanced ARC Powercell", 2  },
        { 16.0f,  -7.0f, "Heavy Ammo",             30 },
        { 22.0f,   9.0f, "Duct Tape",              1  },
        { 35.0f,  -3.0f, "ARC Alloy",              5  },
    };

    for (const auto& spec : itemSpecs) {
        LootData item;
        item.address = reinterpret_cast<uint64_t>(&spec);
        item.name = spec.name;
        item.count = spec.count;
        item.position = place(spec.forwardM, spec.rightM);
        frame.loot.push_back(std::move(item));
    }

    // Eye-level camera looking along the local player's yaw.
    frame.camera.location = { 0.0f, 0.0f, 160.0f };
    frame.camera.rotation = { 0.0f, yaw, 0.0f };
    frame.camera.fov = 90.0f;
    frame.camera.valid = true;

    return frame;
}

static std::thread StartDemoThread() {
    g_demoRunning = true;

    return std::thread([] {
        const auto started = std::chrono::steady_clock::now();
        while (g_running && g_demoRunning) {
            const float elapsed =
                std::chrono::duration<float>(std::chrono::steady_clock::now() - started).count();
            g_frames.Publish(BuildDemoFrame(elapsed));
            std::this_thread::sleep_for(std::chrono::milliseconds(16));
        }
    });
}

static void StopDemoThread(std::thread& thread) {
    g_demoRunning = false;
    if (thread.joinable()) thread.join();
}

// ---------------------------------------------------------------------------
// Offsets
// ---------------------------------------------------------------------------

static int PrintPendingOffsets() {
    struct Entry {
        const char* name;
        uint64_t    value;
    };

    const Entry entries[] = {
        { "ACharacter::Mesh",               Offsets::ACharacter::Mesh },
        { "APlayerState::Health",           Offsets::APlayerState::Health },
        { "APlayerState::MaxHealth",        Offsets::APlayerState::MaxHealth },
        { "APlayerState::Shield",           Offsets::APlayerState::Shield },
        { "APlayerState::TeamId",           Offsets::APlayerState::TeamId },
        { "APlayerState::PlayerName",       Offsets::APlayerState::PlayerName },
        { "APlayerCameraManager::CameraCachePrivate",
          Offsets::APlayerCameraManager::CameraCachePrivate },
    };

    int pending = 0;
    for (const auto& entry : entries) {
        if (Offsets::IsSet(entry.value)) {
            std::cout << "  [set]     " << entry.name
                      << " = 0x" << std::hex << entry.value << std::dec << "\n";
        } else {
            std::cout << "  [PENDING] " << entry.name << "\n";
            ++pending;
        }
    }

    if (!Offsets::Bones::HasAnyIndex()) {
        std::cout << "  [PENDING] Offsets::Bones::Indices (no bone slot mapped)\n";
        ++pending;
    }

    std::cout << "  " << pending << " pending\n";
    return pending;
}

static int RunOffsetDump() {
    std::cout << "\n=== Arc Raiders offset dump ===" << std::endl;

    const uint64_t gWorld = GetDecryptedGWorld();
    if (!gWorld) {
        std::cout << "GWorld .......... FAILED (check Offsets::Decrypt::GWorld_*)" << std::endl;
        return 1;
    }
    std::cout << "GWorld .......... 0x" << std::hex << gWorld << std::dec << std::endl;

    const uint64_t persistentLevel = mem.Read<uint64_t>(gWorld + Offsets::UWorld::PersistentLevel);
    std::cout << "PersistentLevel . 0x" << std::hex << persistentLevel << std::dec << std::endl;

    if (persistentLevel) {
        const uint64_t actors = mem.Read<uint64_t>(persistentLevel + Offsets::ULevel::Actors);
        const int32_t actorCount =
            mem.Read<int32_t>(persistentLevel + Offsets::ULevel::ActorsCount);
        std::cout << "Actors .......... 0x" << std::hex << actors << std::dec
                  << " (" << actorCount << " entries)" << std::endl;
    }

    PlayerData localPlayer{};
    uint64_t   localController = 0;
    const bool hasLocal = mem.GetLocalPlayer(gWorld, localPlayer, &localController);
    if (hasLocal) {
        std::cout << "Local pawn ...... 0x" << std::hex << localPlayer.address << std::dec
                  << " @ X " << localPlayer.position.x
                  << " Y " << localPlayer.position.y
                  << " Z " << localPlayer.position.z << std::endl;
        std::cout << "  controller .... 0x" << std::hex << localController << std::dec << std::endl;

        CameraData camera;
        if (mem.ReadCamera(localController, camera)) {
            std::cout << "  camera ........ X " << camera.location.x
                      << " Y " << camera.location.y
                      << " Z " << camera.location.z
                      << "  yaw " << camera.rotation.yaw
                      << "  fov " << camera.fov << std::endl;
        } else {
            std::cout << "  camera ........ unavailable (CameraCachePrivate pending)" << std::endl;
        }
    } else {
        std::cout << "Local pawn ...... FAILED (GameInstance -> LocalPlayers chain)" << std::endl;
    }

    std::cout << "\nOffsets:" << std::endl;
    PrintPendingOffsets();

    return hasLocal ? 0 : 2;
}

int main(int argc, char** argv) {
    bool dumpMode = false;
    bool uiTestMode = false;
    bool demoMode = false;
    bool noMenu = false;
    int  uiTestSeconds = 6;
    int  uiTestPage = -1;

    for (int i = 1; i < argc; ++i) {
        const std::string argument = argv[i];

        if (argument == "--dump") {
            dumpMode = true;
        } else if (argument == "--demo") {
            demoMode = true;
        } else if (argument == "--no-menu") {
            noMenu = true;
        } else if (argument == "--ui-test") {
            uiTestMode = true;
            if (i + 1 < argc) {
                try {
                    uiTestSeconds = std::stoi(argv[i + 1]);
                } catch (...) {
                }
            }
            if (i + 2 < argc) {
                try {
                    uiTestPage = std::stoi(argv[i + 2]);
                } catch (...) {
                }
            }
        }
    }

    std::cout << "Arc Raiders Poor Man's Radar (DMA)" << std::endl;
    std::cout << "Credits: yurigagarin, Omdihar, bastok" << std::endl;
    std::cout << "========================================" << std::endl;

    SetConsoleCtrlHandler(OnConsoleCtrl, TRUE);

    // Pure UI check: windowed, no DMA, closes itself.
    if (uiTestMode) {
        std::cout << "[UI] Test mode: windowed overlay for " << uiTestSeconds << "s\n";

        std::thread demoThread;
        if (demoMode) {
            g_frames.Publish(BuildDemoFrame(0.0f));
            demoThread = StartDemoThread();
        }

        OverlayConfig config;
        config.fullscreen       = false;
        config.topmost          = false;
        config.autoCloseSeconds = uiTestSeconds;
        config.startMenuOpen    = !noMenu;
        config.startPage        = uiTestPage;
        config.screenshotPath   = uiTestPage >= 0
                                      ? L"ui_test_" + std::to_wstring(uiTestPage) + L".png"
                                      : std::wstring(L"ui_test.png");

        std::thread uiThread([&] {
            if (g_overlay.Initialize(config, [] {})) {
                g_overlay.Run();
            } else {
                std::cerr << "[UI] Overlay failed to initialise." << std::endl;
            }
        });
        uiThread.join();

        StopDemoThread(demoThread);
        return 0;
    }

    // Live demo: full overlay with synthetic entities, no DMA required.
    if (demoMode) {
        std::cout << "[DEMO] Synthetic scene, no DMA. Press Insert for the menu.\n";

        std::thread demoThread = StartDemoThread();

        OverlayConfig config;
        config.fullscreen    = true;
        config.topmost       = true;
        config.startMenuOpen = true;
        config.dmaReady      = false;

        std::thread uiThread([&] {
            if (g_overlay.Initialize(config, [] { g_running = false; })) {
                g_overlay.Run();
            }
        });

        while (g_running) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }

        g_overlay.RequestExit();
        if (uiThread.joinable()) uiThread.join();
        StopDemoThread(demoThread);
        return 0;
    }

    if (!InitializeSystems()) {
        return 1;
    }

    if (dumpMode) {
        const int result = RunOffsetDump();
        emu::Reset();
        mem.Shutdown();
        return result;
    }

    OverlayConfig overlayConfig;
    overlayConfig.fullscreen    = true;
    overlayConfig.topmost       = true;
    overlayConfig.dmaReady      = true;
    overlayConfig.startMenuOpen = true;

    std::thread uiThread([&] {
        if (g_overlay.Initialize(overlayConfig, [] { g_running = false; })) {
            g_overlay.Run();
        } else {
            std::cerr << "[UI] Overlay failed to initialise; running headless." << std::endl;
        }
    });

    uint64_t tick = 0;

    while (g_running) {
        const uint64_t gWorld = GetDecryptedGWorld();
        if (!gWorld) {
            InterruptibleSleep(std::chrono::seconds(1));
            continue;
        }

        FrameData frame;

        PlayerData localPlayer{};
        uint64_t   localController = 0;
        frame.hasLocalPlayer = mem.GetLocalPlayer(gWorld, localPlayer, &localController);
        frame.localPlayer = localPlayer;
        frame.localPlayerController = localController;

        if (frame.hasLocalPlayer) {
            frame.players = mem.GetPlayers(gWorld, localPlayer.address);
            frame.npcs = mem.GetNpcs(gWorld);
            frame.containers = mem.GetContainers(gWorld);
            frame.loot = mem.GetLoot(gWorld);
            mem.ReadCamera(localController, frame.camera); // stays invalid until mapped
        }

        frame.tick = ++tick;
        g_frames.Publish(frame);

        if (g_openKeyDoorsRequest.exchange(false)) {
            const int opened = mem.OpenAllKeyDoors(gWorld);
            std::cout << "[KEYDOORS] sweep requested - " << opened
                      << " opened (door offsets pending)\n";
        }

        PrintRadarToConsole(frame);

        InterruptibleSleep(std::chrono::milliseconds(500));
    }

    std::cout << "Shutting down..." << std::endl;
    g_overlay.RequestExit();
    if (uiThread.joinable()) uiThread.join();

    emu::Reset();
    mem.Shutdown();
    return 0;
}
