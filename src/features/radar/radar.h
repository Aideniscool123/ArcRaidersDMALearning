#pragma once
#include <vector>
#include "../../sdk/game_data.h"

class Radar {
public:
    // players:  every entity found this tick.
    // localPos: the local player's world position, in Unreal units.
    // hasLocal: false until local-player detection succeeds, in which case
    //           distances fall back to the world origin and are labelled as such.
    void Render(const std::vector<PlayerData>& players, const Vector3& localPos, bool hasLocal);
};
