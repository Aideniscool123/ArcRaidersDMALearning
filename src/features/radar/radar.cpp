#include "radar.h"

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <utility>

void Radar::Render(const std::vector<PlayerData>& players, const Vector3& localPos, bool hasLocal) {
    // Until local-player detection succeeds there is no meaningful reference
    // point, so distances are measured from the world origin instead.
    const Vector3& origin = localPos;

    std::cout << "--- RADAR UPDATE ---" << std::endl;
    std::cout << "Entities Found: " << players.size() << std::endl;

    if (hasLocal) {
        std::cout << "Local Player: X " << localPos.x
                  << " Y " << localPos.y
                  << " Z " << localPos.z << std::endl;
    } else {
        std::cout << "Local Player: not resolved (distances relative to world origin)" << std::endl;
    }

    // Nearest first, so the most relevant entities are at the top of the list.
    std::vector<std::pair<float, const PlayerData*>> sorted;
    sorted.reserve(players.size());
    for (const auto& p : players) {
        sorted.emplace_back(DistanceMeters(p.position, origin), &p);
    }
    std::sort(sorted.begin(), sorted.end(),
              [](const auto& a, const auto& b) { return a.first < b.first; });

    std::cout << std::fixed << std::setprecision(1);

    for (const auto& [distance, p] : sorted) {
        std::cout << std::setw(8) << distance << " m  " << p->name;
        if (p->isLocal) std::cout << "  [LOCAL]";
        std::cout << "  | X " << p->position.x
                  << "  Y " << p->position.y
                  << "  Z " << p->position.z
                  << std::endl;
    }

    std::cout.unsetf(std::ios::fixed);
    std::cout << "--------------------\n" << std::endl;
}
