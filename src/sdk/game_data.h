#pragma once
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

struct Vector3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    Vector3 operator+(const Vector3& other) const { return { x + other.x, y + other.y, z + other.z }; }
    Vector3 operator-(const Vector3& other) const { return { x - other.x, y - other.y, z - other.z }; }

    float Length() const { return std::sqrt(x * x + y * y + z * z); }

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

// Distance between two world positions, in metres.
inline float DistanceMeters(const Vector3& a, const Vector3& b) {
    return (a - b).Length() / kUnrealUnitsPerMeter;
}

// ---------------------------------------------------------------------------
// Game entities
// ---------------------------------------------------------------------------

struct PlayerData {
    uint64_t    address  = 0;
    Vector3     position{};
    std::string name;
    int         teamId   = 0;
    float       health   = 0.0f;
    bool        isLocal  = false;
};
