#include "radar.h"
#include <iostream>
#include <cmath>

void Radar::Render(const std::vector<PlayerData>& players) {
    // Optional: Clear console to make it less spammy (Windows specific)
    // system("cls");

    std::cout << "--- RADAR UPDATE ---" << std::endl;
    std::cout << "Entities Found: " << players.size() << std::endl;

    for (const auto& p : players) {
        // Calculate distance from 0,0,0 (Since we don't have local player offset yet)
        // We use 3D Pythagorean theorem
        float distance = std::sqrt(
            (p.position.x * p.position.x) +
            (p.position.y * p.position.y) +
            (p.position.z * p.position.z)
        );

        std::cout << "Entity: " << p.name
                  << " | X: " << p.position.x
                  << " Y: " << p.position.y
                  << " Z: " << p.position.z
                  << " | Dist from Origin: " << distance << "m" << std::endl;
    }
    std::cout << "--------------------\n" << std::endl;
}