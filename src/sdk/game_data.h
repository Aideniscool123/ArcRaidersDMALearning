#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <cmath>

// ---------------------------------------------------------------------------
// Unreal Engine primitives
// ---------------------------------------------------------------------------

// UObject array layout used throughout UE4/UE5: { data pointer, count, capacity }.
// Reading `count` is always at +0x8 from the data pointer.
template <typename T>
struct TArray {
    T*      data  = nullptr;
    int32_t count = 0;
    int32_t max   = 0;
};

// Unreal world units are centimetres, so divide by 100 for metres.
constexpr float kUnrealUnitsPerMeter = 100.0f;

struct Vector2 {
    float x = 0.0f;
    float y = 0.0f;
};

struct Vector3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    Vector3 operator+(const Vector3& other) const { return { x + other.x, y + other.y, z + other.z }; }
    Vector3 operator-(const Vector3& other) const { return { x - other.x, y - other.y, z - other.z }; }
    Vector3 operator*(float scalar) const { return { x * scalar, y * scalar, z * scalar }; }

    float Length() const { return std::sqrt(x * x + y * y + z * z); }

    // Horizontal distance only - what the radar and aim FOV actually care about.
    float Length2D() const { return std::sqrt(x * x + y * y); }

    bool IsFinite() const {
        return std::isfinite(x) && std::isfinite(y) && std::isfinite(z);
    }

    bool IsZero() const {
        return x == 0.0f && y == 0.0f && z == 0.0f;
    }
};

struct FRotator {
    float pitch = 0.0f;
    float yaw   = 0.0f;
    float roll  = 0.0f;
};

struct FQuat {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float w = 1.0f;
};

// UE FTransform is 0x30 bytes: FQuat, then translation + padding, then scale.
// Arc Raiders decrypts its bone array into a layout that still has to be
// confirmed on real hardware - see Offsets::Bones.
struct FTransform {
    FQuat   rotation{};
    Vector3 translation{};
    Vector3 scale{ 1.0f, 1.0f, 1.0f };
};

// Distance between two world positions, in metres.
inline float DistanceMeters(const Vector3& a, const Vector3& b) {
    return (a - b).Length() / kUnrealUnitsPerMeter;
}

// ---------------------------------------------------------------------------
// Bones
// ---------------------------------------------------------------------------
//
// The curated set of bones the ESP and aimbot need. The game's own bone index
// for each slot lives in Offsets::Bones::Indices; a slot mapped to -1 is not
// resolved yet.
enum class BoneSlot : uint8_t {
    Head = 0,
    Neck,
    Chest,
    Pelvis,
    LeftShoulder,
    LeftElbow,
    LeftHand,
    RightShoulder,
    RightElbow,
    RightHand,
    LeftHip,
    LeftKnee,
    LeftFoot,
    RightHip,
    RightKnee,
    RightFoot,
    Count
};

constexpr size_t kBoneSlotCount = static_cast<size_t>(BoneSlot::Count);

using BonePositions = std::array<Vector3, kBoneSlotCount>;

inline const char* ToString(BoneSlot slot) {
    switch (slot) {
        case BoneSlot::Head:          return "Head";
        case BoneSlot::Neck:          return "Neck";
        case BoneSlot::Chest:         return "Chest";
        case BoneSlot::Pelvis:        return "Pelvis";
        case BoneSlot::LeftShoulder:  return "LeftShoulder";
        case BoneSlot::LeftElbow:     return "LeftElbow";
        case BoneSlot::LeftHand:      return "LeftHand";
        case BoneSlot::RightShoulder: return "RightShoulder";
        case BoneSlot::RightElbow:    return "RightElbow";
        case BoneSlot::RightHand:     return "RightHand";
        case BoneSlot::LeftHip:       return "LeftHip";
        case BoneSlot::LeftKnee:      return "LeftKnee";
        case BoneSlot::LeftFoot:      return "LeftFoot";
        case BoneSlot::RightHip:      return "RightHip";
        case BoneSlot::RightKnee:     return "RightKnee";
        case BoneSlot::RightFoot:     return "RightFoot";
        default:                      return "Unknown";
    }
}

// ---------------------------------------------------------------------------
// ARC machines
// ---------------------------------------------------------------------------
//
// Current roster (Patch 1.22 "Flashpoint" + "Frozen Trail"), grouped exactly as
// the game sorts them. The ORDER OF THIS ENUM IS SIGNIFICANT: ArcClass lookup
// below relies on these ranges, so keep new entries inside their own group.
enum class ArcBotType : uint8_t {
    Unknown = 0,

    // Flying ARC (small) - combat and reconnaissance drones
    Wasp,
    Hornet,
    Firefly,
    Snitch,
    Spotter,
    ArcReclaimer,

    // Flying ARC (large)
    Rocketeer,
    Vaporizer,
    ArcTurbine,

    // Ground ARC (small)
    Pop,
    Fireball,
    Comet,
    Surveyor,
    Tick,
    Shredder,
    Skulker,
    Turret,
    Sentinel,
    Hydra,

    // Ground ARC (large)
    Bastion,
    Bombardier,
    Leaper,
    Bully,

    // Giant ARC
    Queen,
    Matriarch,
    ArcFrigate,
    ArcFrigateCannon,

    Count
};

enum class ArcClass : uint8_t {
    Unknown = 0,
    FlyingSmall,
    FlyingLarge,
    GroundSmall,
    GroundLarge,
    Giant,
    Count
};

inline const char* ToString(ArcClass arcClass) {
    switch (arcClass) {
        case ArcClass::FlyingSmall: return "Flying (small)";
        case ArcClass::FlyingLarge: return "Flying (large)";
        case ArcClass::GroundSmall: return "Ground (small)";
        case ArcClass::GroundLarge: return "Ground (large)";
        case ArcClass::Giant:       return "Giant";
        default:                    return "Unknown";
    }
}

inline constexpr const char* kArcBotNames[] = {
    "Unknown",
    "Wasp", "Hornet", "Firefly", "Snitch", "Spotter", "ARC Reclaimer",
    "Rocketeer", "Vaporizer", "ARC Turbine",
    "Pop", "Fireball", "Comet", "Surveyor", "Tick", "Shredder", "Skulker",
    "Turret", "Sentinel", "Hydra",
    "Bastion", "Bombardier", "Leaper", "Bully",
    "Queen", "Matriarch", "ARC Frigate", "ARC Frigate Cannon",
};

static_assert(sizeof(kArcBotNames) / sizeof(kArcBotNames[0]) ==
                  static_cast<size_t>(ArcBotType::Count),
              "kArcBotNames is out of sync with ArcBotType");

inline const char* ToString(ArcBotType type) {
    const auto index = static_cast<size_t>(type);
    if (index >= static_cast<size_t>(ArcBotType::Count)) return "Unknown";
    return kArcBotNames[index];
}

inline ArcClass ClassOf(ArcBotType type) {
    if (type == ArcBotType::Unknown)           return ArcClass::Unknown;
    if (type <= ArcBotType::ArcReclaimer)      return ArcClass::FlyingSmall;
    if (type <= ArcBotType::ArcTurbine)        return ArcClass::FlyingLarge;
    if (type <= ArcBotType::Hydra)             return ArcClass::GroundSmall;
    if (type <= ArcBotType::Bully)             return ArcClass::GroundLarge;
    if (type < ArcBotType::Count)              return ArcClass::Giant;
    return ArcClass::Unknown;
}

// ---------------------------------------------------------------------------
// Containers
// ---------------------------------------------------------------------------
//
// Every container the game currently spawns, in the wiki's alphabetical order.
// This covers normal world containers plus the raider, special and ARC-remains
// (husk) types - the husks are what the "dead bot bodies" ESP toggle wants.
//
// Add new content here; ToString() and the menu toggles are driven off this
// table and the static_assert below.
enum class ContainerType : uint8_t {
    Unknown = 0,

    AmmoCase,
    Android,
    ArcAssessor,
    ArcCourier,
    ArcProbe,

    Backpack,
    BaronHusk,
    BeigeMultiDrawers,
    BirdNest,
    BlackCrate,
    BlueCabinet,
    BlueMultiDrawers,
    BoxLocker,
    BreakerBox,
    BrokenFridge,
    BusRearTrunk,
    BusSideTrunk,

    CapsuleDeliveryTerminal,
    CarHood,
    CarToolCabinet,
    ChiffonierDrawer,
    Computer,
    ComputerPanelDrawer,
    ControlConsole,
    ControlPanel,

    DeforesterHusk,
    Dumpster,

    ElectricalCabinet,

    FallenEmperor,
    FieldDepotPneumaticDeliverySystem,
    FirstWaveCache,

    GeneratorFuseBox,
    GreenContainerDrawer,
    GreenIndustrialDrawer,
    GreenLocker,
    GrenadeTube,

    Harvester,
    HarvesterPayload,
    Heater,
    HeaterBox,
    HighVoltageBreakerBox,

    IndustrialCleaner,
    IndustrialDrawer,

    Locker,

    MechanicalCabinet,
    MedicalBag,
    MedicalDrawer,
    MetalCrate,
    MobileGenerator,

    OfficeTrashCan,
    Oscilloscope,
    OutdoorTrashCan,

    PowerDistributionBox,

    RaiderCache,
    RecordingPanel,
    RecyclingBin,
    RedLocker,
    Refrigerator,
    ResidentialCabinet,
    ResidentialCloset,
    ResidentialDeskDrawer,
    ResidentialDrawer,
    ResidentialUnderDeskDrawer,
    RocketeerHusk,

    SecurityLocker,
    SeedDrawerBox,
    SeedVault,
    ServerRack,
    SmallBreakerBox,
    SolarPanelBox,
    SteelCupboard,
    Suitcase,
    SupplyDrop,

    Terminal,
    TinyBreakerBox,
    Truck,

    WallTerminal,
    WaspHusk,
    WeaponCase,
    WhiteMedicalDrawer,
    WhiteMultiDrawers,
    WhiteOfficeDrawer,
    WickerBasket,
    WoodenDrawer,

    YellowToolCabinet,

    Count
};

inline constexpr const char* kContainerNames[] = {
    "Unknown",
    "Ammo Case", "Android", "ARC Assessor", "ARC Courier", "ARC Probe",
    "Backpack", "Baron Husk", "Beige Multi Drawers", "Bird Nest", "Black Crate",
    "Blue Cabinet", "Blue Multi Drawers", "Box Locker", "Breaker Box",
    "Broken Fridge", "Bus Rear Trunk", "Bus Side Trunk",
    "Capsule Delivery Terminal", "Car Hood", "Car Tool Cabinet",
    "Chiffonier Drawer", "Computer", "Computer Panel Drawer", "Control Console",
    "Control Panel",
    "Deforester Husk", "Dumpster",
    "Electrical Cabinet",
    "Fallen Emperor", "Field Depot Pneumatic Delivery System", "First Wave Cache",
    "Generator Fuse Box", "Green Container Drawer", "Green Industrial Drawer",
    "Green Locker", "Grenade Tube",
    "Harvester", "Harvester Payload", "Heater", "Heater Box",
    "High Voltage Breaker Box",
    "Industrial Cleaner", "Industrial Drawer",
    "Locker",
    "Mechanical Cabinet", "Medical Bag", "Medical Drawer", "Metal Crate",
    "Mobile Generator",
    "Office Trash Can", "Oscilloscope", "Outdoor Trash Can",
    "Power Distribution Box",
    "Raider Cache", "Recording Panel", "Recycling Bin", "Red Locker",
    "Refrigerator", "Residential Cabinet", "Residential Closet",
    "Residential Desk Drawer", "Residential Drawer",
    "Residential Under Desk Drawer", "Rocketeer Husk",
    "Security Locker", "Seed Drawer Box", "Seed Vault", "Server Rack",
    "Small Breaker Box", "Solar Panel Box", "Steel Cupboard", "Suitcase",
    "Supply Drop",
    "Terminal", "Tiny Breaker Box", "Truck",
    "Wall Terminal", "Wasp Husk", "Weapon Case", "White Medical Drawer",
    "White Multi Drawers", "White Office Drawer", "Wicker Basket", "Wooden Drawer",
    "Yellow Tool Cabinet",
};

static_assert(sizeof(kContainerNames) / sizeof(kContainerNames[0]) ==
                  static_cast<size_t>(ContainerType::Count),
              "kContainerNames is out of sync with ContainerType");

inline const char* ToString(ContainerType type) {
    const auto index = static_cast<size_t>(type);
    if (index >= static_cast<size_t>(ContainerType::Count)) return "Unknown";
    return kContainerNames[index];
}

// Broad bucket used to group the 85 types into manageable menu sections.
enum class ContainerClass : uint8_t {
    Normal = 0,
    ArcRemains,
    Raider,
    Vehicle,
    Count
};

inline const char* ToString(ContainerClass containerClass) {
    switch (containerClass) {
        case ContainerClass::ArcRemains: return "ARC remains";
        case ContainerClass::Raider:     return "Raider & special";
        case ContainerClass::Vehicle:    return "Vehicle";
        case ContainerClass::Normal:     return "World containers";
        default:                         return "World containers";
    }
}

inline ContainerClass ClassOf(ContainerType type) {
    switch (type) {
        case ContainerType::ArcAssessor:
        case ContainerType::ArcCourier:
        case ContainerType::ArcProbe:
        case ContainerType::BaronHusk:
        case ContainerType::DeforesterHusk:
        case ContainerType::Harvester:
        case ContainerType::HarvesterPayload:
        case ContainerType::RocketeerHusk:
        case ContainerType::WaspHusk:
        case ContainerType::FallenEmperor:
            return ContainerClass::ArcRemains;

        case ContainerType::AmmoCase:
        case ContainerType::Backpack:
        case ContainerType::FirstWaveCache:
        case ContainerType::GrenadeTube:
        case ContainerType::MedicalBag:
        case ContainerType::RaiderCache:
        case ContainerType::WeaponCase:
        case ContainerType::SupplyDrop:
            return ContainerClass::Raider;

        case ContainerType::Truck:
        case ContainerType::BusRearTrunk:
        case ContainerType::BusSideTrunk:
        case ContainerType::CarHood:
        case ContainerType::CarToolCabinet:
            return ContainerClass::Vehicle;

        default:
            return ContainerClass::Normal;
    }
}

// ---------------------------------------------------------------------------
// Game entities
// ---------------------------------------------------------------------------

// Fields every tracked actor shares.
struct EntitySnapshot {
    uint64_t address        = 0;
    Vector3  position{};
    float    distanceMeters = 0.0f;
    bool     isVisible      = false;
};

// A human raider: the local player, a teammate, or an enemy.
struct PlayerData : EntitySnapshot {
    std::string  name;
    std::string  weaponName;
    FRotator     rotation{};
    Vector3      velocity{};
    int          teamId     = 0;
    int          squadIndex = 0;
    float        health     = 0.0f;
    float        maxHealth  = 0.0f;
    float        shield     = 0.0f;
    bool         isLocal    = false;
    bool         isDowned   = false;
    bool         isDead     = false;
    bool         isCorpse   = false;
    bool         hasBones   = false;
    BonePositions bones{};
};

// An ARC machine. `isDead` covers the "Destroyed NPC ESP / dead bot bodies"
// toggle; the lootable husks themselves are ContainerType entries.
struct NPCData : EntitySnapshot {
    ArcBotType  type   = ArcBotType::Unknown;
    std::string name;
    float       health = 0.0f;
    bool        isDead = false;
};

// A loose item on the ground (dropped loot, salvage, a plant, a prop).
struct LootData : EntitySnapshot {
    std::string name;
    int32_t     count = 0;
};

// A container, vehicle or ARC husk. Kept separate from LootData because it
// carries open/locked state (used by the key-door feature).
struct ContainerData : EntitySnapshot {
    ContainerType type     = ContainerType::Unknown;
    std::string   name;
    bool          isOpen   = false;
    bool          isLocked = false;
};
