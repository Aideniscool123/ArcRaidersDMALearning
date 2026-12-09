#pragma once
#include <vector>
#include "../../sdk/game_data.h"

class Radar {
public:
    // Now takes the list of players found by the DMA handler
    void Render(const std::vector<PlayerData>& players);
};