#include "radar.h"
#include <iostream>
#include <cmath>

Radar::Radar() {}

void Radar::Render(const std::vector<PlayerData>& players) {
    // In a real application, this would render to an overlay window using ImGui or similar.
    // For this scaffold, we will just print the relative positions to the console.

    Vector3 localPos = { 0, 0, 0 };
    for (const auto& p : players) {
        if (p.isLocal) {
            localPos = p.position;
            break;
        }
    }

    std::cout << "\n--- Radar Update ---" << std::endl;
    for (const auto& p : players) {
        if (p.isLocal) continue;

        float dx = p.position.x - localPos.x;
        float dy = p.position.y - localPos.y;
        float dist = std::sqrt(dx*dx + dy*dy);

        std::cout << "Player: " << p.name << " | Dist: " << dist << "m | RelPos: (" << dx << ", " << dy << ")" << std::endl;
    }
    std::cout << "--------------------" << std::endl;
}
