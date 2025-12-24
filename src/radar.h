#pragma once
#include <vector>
#include "game_data.h"

class Radar {
public:
    Radar();
    void Render(const std::vector<PlayerData>& players);
};
