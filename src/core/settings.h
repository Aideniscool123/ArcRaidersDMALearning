#pragma once
#include <array>
#include <string>
#include <vector>

#include "../sdk/game_data.h"

// ---------------------------------------------------------------------------
// User-facing settings for the UI layer.
//
// Phase 2 scope: menu appearance, misc overlay, hotkeys, web radar endpoint and
// profile persistence. Feature toggles for ESP/aimbot arrive in later phases.
// ---------------------------------------------------------------------------

struct Rgba {
    int r = 255;
    int g = 255;
    int b = 255;
    int a = 255;
};

enum class CrosshairStyle : int {
    Off = 0,
    Cross,
    Dot,
    Circle,
    CrossDot,
    Count
};

const char* ToString(CrosshairStyle style);

struct MiscSettings {
    bool showFps        = true;
    bool showResolution = true;
    bool showTime       = true;

    CrosshairStyle crosshair          = CrosshairStyle::Off;
    float          crosshairSize      = 12.0f;
    float          crosshairGap       = 5.0f;
    float          crosshairThickness = 2.0f;
    Rgba           crosshairColor{ 0, 255, 120, 255 };
};

struct HotkeySettings {
    int menu       = 0x2D; // VK_INSERT
    int aimbot     = 0x06; // VK_XBUTTON2 (mouse 5)
    int emergency  = 0x2E; // VK_DELETE
    int battleMode = 0x71; // VK_F2
    int keyDoors   = 0x75; // VK_F6
    int toggleEsp  = 0x76; // VK_F7
    int toggleRadar = 0x77; // VK_F8
    int toggleAim  = 0x78; // VK_F9
    int toggleWarn = 0x79; // VK_F10
};

// On-screen extras seen in most cheat suites.
struct WatermarkSettings {
    bool enabled      = true;
    bool showFps      = true;
    bool showEntities = true;
    bool showProfile  = true;
};

struct CompassSettings {
    bool  enabled      = true;
    bool  showBearings = true;
    float width        = 520.0f;
    float y            = 10.0f;
};

struct ColorSettings {
    Rgba background    { 12, 12, 14, 255 };
    Rgba sidebar       { 18, 18, 22, 255 };
    Rgba border        { 45, 45, 52, 255 };
    Rgba header        { 24, 24, 29, 255 };
    Rgba content       { 16, 16, 19, 255 };
    Rgba accent        { 88, 140, 255, 255 };
    Rgba textPrimary   { 235, 235, 240, 255 };
    Rgba textSecondary { 150, 150, 160, 255 };
    Rgba tabActive     { 88, 140, 255, 255 };
    Rgba tabInactive   { 120, 120, 130, 255 };

    Rgba enemy           { 255, 80, 80, 255 };
    Rgba friendly        { 80, 180, 255, 255 };
    Rgba npc             { 255, 190, 60, 255 };
    Rgba corpse          { 140, 140, 140, 255 };
    Rgba loot            { 205, 205, 215, 255 };
    Rgba container       { 150, 160, 185, 255 };
    Rgba warningCritical { 255, 60, 60, 255 };
    Rgba warningMedium   { 255, 170, 40, 255 };
    Rgba warningLow      { 230, 220, 90, 255 };

    // Status colour for "connected"/"enabled" indicators.
    Rgba ok              { 74, 200, 110, 255 };
};

struct WebRadarSettings {
    std::string ip   = "127.0.0.1";
    int         port = 8080;
    bool        centerPlayer = true;
};

// ---------------------------------------------------------------------------
// Phase 3: on-screen radar and player ESP
// ---------------------------------------------------------------------------

struct RadarSettings {
    bool enabled = true;

    // Placement: offset from the bottom-left corner of the overlay.
    float posX = 40.0f;
    float posY = 40.0f;
    float size = 280.0f;

    float zoom        = 2.5f;
    float rangeMeters = 500.0f;
    float markerSize  = 6.0f;

    bool draggableHeader = true;
    bool showHeader      = true;
    bool showBorder      = true;
    bool showBackground  = true;
    bool showCardinals   = true;
    bool smoothRotation  = true;
    bool showDistance    = true;

    bool drawEnemies = true;
    bool drawAllies  = true;

    Rgba outline    { 90, 140, 255, 200 };
    Rgba background { 8, 8, 12, 190 };
};

enum class SnaplineOrigin : int {
    Bottom = 0,
    Center,
    Top,
    Count
};

const char* ToString(SnaplineOrigin origin);

struct EspSettings {
    bool enabled = true;

    // Boxes
    bool drawBox     = true;
    bool cornerBox   = false;
    bool box3d       = false;
    bool fillBox     = false;
    bool gradientFill = false;

    // Distance fade: alpha ramps down towards max distance.
    bool  distanceFade = false;
    float fadeStart    = 0.55f;

    // Skeleton / head
    bool skeleton   = false;
    bool headCircle = false;
    bool headDot    = false;

    // Info
    bool names         = true;
    bool distance      = true;
    bool healthBar     = true;
    bool healthGradient = false;
    bool shieldBar     = false;

    // Indicators
    bool  snaplines          = false;
    float snaplineThickness  = 1.0f;
    SnaplineOrigin snaplineOrigin = SnaplineOrigin::Bottom;
    bool  snaplineUseEntityColor = true;
    Rgba  snaplineColor{ 255, 255, 255, 190 };
    bool  viewLine           = false;
    bool  lineToEnemy        = false;
    bool  directionIndicator = false;

    // Filters
    float maxDistance  = 500.0f;
    bool  visibleOnly  = false;
    bool  drawTeammates = true;
    bool  drawEnemies   = true;
    bool  showDowned    = true;
    bool  showCorpses   = true;
};

// ---------------------------------------------------------------------------
// Phase 4: ARC / NPC ESP
// ---------------------------------------------------------------------------

// One toggle per bots in the current roster (kArcBotNames).
using ArcBotTypeFilter = std::array<bool, static_cast<size_t>(ArcBotType::Count)>;

struct NpcEspSettings {
    NpcEspSettings() { types.fill(true); }

    bool  enabled       = true;
    bool  names         = true;
    bool  distance      = true;
    bool  diamond       = true;
    bool  showDestroyed = true;
    float maxDistance   = 600.0f;
    float transparency  = 0.0f; // 0 = solid, 1 = heavily faded

    ArcBotTypeFilter types;
};

// ---------------------------------------------------------------------------
// Phase 4: loot, items and containers
// ---------------------------------------------------------------------------

using ContainerTypeFilter = std::array<bool, static_cast<size_t>(ContainerType::Count)>;

struct LootEspSettings {
    LootEspSettings() { types.fill(true); }

    bool  enabled       = true;
    bool  names         = true;
    bool  showDistance  = true;
    bool  showCount     = true;
    bool  containers    = true;  // container objects
    bool  droppedItems  = true;  // loose items on the ground
    bool  corpses       = true;  // dead bodies / ARC husks
    bool  combatMode    = false; // only nearby loot while fighting
    float maxDistance   = 300.0f;
    float combatRadius  = 40.0f;

    std::string              nameFilter; // free-text substring
    std::vector<std::string> whitelist;  // when non-empty, only these
    std::vector<std::string> blacklist;

    ContainerTypeFilter types;
};

// ---------------------------------------------------------------------------
// Phase 5: aimbot, triggerbot and hardware output
// ---------------------------------------------------------------------------

enum class AimTargets : int { Players = 0, Bots, Both, Count };
enum class AimPriority : int { Fov = 0, Distance, Health, Count };
enum class AimBone : int { Head = 0, Neck, Chest, Pelvis, Random, Proximal, Count };
enum class OutputMode : int { Simulated = 0, Makcu, Count };

const char* ToString(AimTargets targets);
const char* ToString(AimPriority priority);
const char* ToString(AimBone bone);
const char* ToString(OutputMode mode);

struct AimSettings {
    bool enabled = false;
    bool alwaysOn = false;
    bool lockIndicator = true;
    bool showFov = true;
    bool fovBorder = true;
    bool fovBackground = false;

    AimTargets  targets  = AimTargets::Players;
    AimPriority priority = AimPriority::Fov;
    AimBone     bone     = AimBone::Head;
    bool        randomBone = false;

    float maxDistance   = 300.0f;
    float maxAimTime    = 1.0f;
    float switchDelay   = 0.15f;
    float fovRadius     = 120.0f;

    // Humanisation
    float smoothness    = 0.35f;
    float humanization  = 0.25f;
    float realism       = 0.5f;
    float reactionDelay = 0.12f;
    float overshoot     = 0.10f;
    bool  movementPrediction = true;
    float predictionTime = 0.08f;
    float deadzone      = 2.0f;
    float sensitivity   = 0.35f; // mouse counts per screen pixel

    bool silentAim = false;

    // Hardware output
    OutputMode  output = OutputMode::Simulated;
    std::string port   = "COM3";

    // Anybrain safe mode
    bool  safeMode      = false;
    float safeModeHz    = 8.0f;
    float safeModeJitter = 0.03f;
};

struct TriggerSettings {
    bool  enabled = false;
    float reactionTime = 0.05f;
    int   holdKeyOne = 0x01; // VK_LBUTTON
    int   holdKeyTwo = 0x00; // none
    float maxDistance = 120.0f;

    bool hitHead  = true;
    bool hitChest = true;
    bool hitPelvis = false;
    bool hitArms  = false;
    bool hitLegs  = false;
};

// ---------------------------------------------------------------------------
// Phase 6: warnings and safety
// ---------------------------------------------------------------------------

struct WarningSettings {
    bool enabled = true;

    bool enemyAimingAtYou = true;
    bool nearbyEnemy      = true;
    bool enemyLineOfSight = false;
    bool enemyBehindYou   = true;
    bool multipleEnemies  = true;
    bool lowHealth        = true;
    bool audioDirection   = true;

    float nearbyRadius       = 40.0f;
    float lowHealthThreshold = 35.0f;
    int   multipleEnemyCount = 3;

    float displayDuration = 3.0f;
    float fadeSpeed       = 1.8f;
    bool  progressBar     = true;
    float interfaceScale  = 1.0f;
};

struct Settings {
    MiscSettings     misc;
    HotkeySettings   hotkeys;
    ColorSettings    colors;
    WebRadarSettings webRadar;
    RadarSettings    radar;
    EspSettings      esp;
    NpcEspSettings   npc;
    LootEspSettings  loot;
    AimSettings      aim;
    TriggerSettings  trigger;
    WarningSettings  warnings;
    WatermarkSettings watermark;
    CompassSettings  compass;

    // Menu geometry, remembered between runs.
    float menuX = 340.0f;
    float menuY = 50.0f;
    float menuW = 940.0f;
    float menuH = 650.0f;

    bool        battleMode  = false;
    std::string profileName = "default";
};

// ---------------------------------------------------------------------------
// Profile persistence (profiles/<name>.ini next to the executable)
// ---------------------------------------------------------------------------
namespace Profiles {

// Names of every profile on disk, sorted.
std::vector<std::string> List();

// Save/load the profile named by settings.profileName.
bool Save(const Settings& settings);
bool Load(Settings& settings);

bool Delete(const std::string& name);
bool Rename(const std::string& from, const std::string& to);
bool Duplicate(const std::string& from, const std::string& to);

// Restore every field to its built-in default.
void Reset(Settings& settings);

// True if the name is usable as a file name (no separators, sane length).
bool IsValidName(const std::string& name);

} // namespace Profiles

// Human-readable name for a virtual-key code, for the hotkey rows.
const char* KeyName(int virtualKey);
