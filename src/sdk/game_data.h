#pragma once
#include <string>
#include <cstdint>

struct Vector3 {
    float x, y, z;
};

struct PlayerData {
    uint64_t address;
    Vector3 position;
    std::string name;
    int teamId;
    float health;
    bool isLocal;
};
