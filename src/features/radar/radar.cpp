#include "radar.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iostream>

namespace {

constexpr float kPi = 3.14159265358979323846f;

float DegToRad(float degrees) { return degrees * kPi / 180.0f; }

ImU32 ToU32(const Rgba& c, int alphaOverride = -1) {
    return IM_COL32(c.r, c.g, c.b, alphaOverride < 0 ? c.a : alphaOverride);
}

// Shortest signed difference between two angles, in degrees.
float ShortestAngleDelta(float from, float to) {
    float delta = std::fmod(to - from + 540.0f, 360.0f) - 180.0f;
    return delta;
}

ImVec2 Add(const ImVec2& a, const ImVec2& b) { return ImVec2(a.x + b.x, a.y + b.y); }
ImVec2 Scale(const ImVec2& v, float s) { return ImVec2(v.x * s, v.y * s); }

void DrawCenteredText(ImDrawList* draw, const ImVec2& center, ImU32 color, const char* text) {
    const ImVec2 size = ImGui::CalcTextSize(text);
    draw->AddText(ImVec2(center.x - size.x * 0.5f, center.y - size.y * 0.5f), color, text);
}

} // namespace

void DrawRadar(ImDrawList* draw, const ImVec2& screenSize, const FrameData& frame,
               RadarSettings& radar, const ColorSettings& colors, RadarView& view) {
    if (!radar.enabled || !frame.hasLocalPlayer) return;

    const float targetYaw = frame.localPlayer.rotation.yaw;

    if (!view.initialised) {
        view.displayedYaw = targetYaw;
        view.initialised = true;
    } else if (radar.smoothRotation) {
        const float dt = ImGui::GetIO().DeltaTime;
        const float blend = 1.0f - std::exp(-dt * 12.0f);
        view.displayedYaw += ShortestAngleDelta(view.displayedYaw, targetYaw) * blend;
    } else {
        view.displayedYaw = targetYaw;
    }

    const float headerHeight = radar.showHeader ? 24.0f : 0.0f;
    const float panelWidth   = radar.size;
    const float panelHeight  = radar.size + headerHeight;

    ImVec2 panelMin(radar.posX, screenSize.y - radar.posY - panelHeight);
    ImVec2 panelMax(panelMin.x + panelWidth, panelMin.y + panelHeight);

    // Keep the panel on screen even if the user drags it too far.
    panelMin.x = std::max(0.0f, std::min(panelMin.x, screenSize.x - panelWidth));
    panelMin.y = std::max(0.0f, std::min(panelMin.y, screenSize.y - panelHeight));
    panelMax = ImVec2(panelMin.x + panelWidth, panelMin.y + panelHeight);

    // ---- header drag -------------------------------------------------------
    if (radar.draggableHeader && radar.showHeader) {
        const ImGuiIO& io = ImGui::GetIO();
        const ImVec2 headerMin = panelMin;
        const ImVec2 headerMax(panelMax.x, panelMin.y + headerHeight);

        const bool overHeader = io.MousePos.x >= headerMin.x && io.MousePos.x <= headerMax.x &&
                                io.MousePos.y >= headerMin.y && io.MousePos.y <= headerMax.y;

        static bool dragging = false;

        if (overHeader && !io.WantCaptureMouse && ImGui::IsMouseClicked(0)) {
            dragging = true;
        }
        if (!ImGui::IsMouseDown(0)) {
            dragging = false;
        }
        if (dragging) {
            radar.posX += io.MouseDelta.x;
            radar.posY -= io.MouseDelta.y;
        }
    }

    // ---- panel -------------------------------------------------------------
    if (radar.showBackground) {
        draw->AddRectFilled(panelMin, panelMax, ToU32(radar.background), 6.0f);
    }
    if (radar.showBorder) {
        draw->AddRect(panelMin, panelMax, ToU32(radar.outline), 6.0f);
    }

    if (radar.showHeader) {
        draw->AddRectFilled(panelMin, ImVec2(panelMax.x, panelMin.y + headerHeight),
                            IM_COL32(radar.outline.r, radar.outline.g, radar.outline.b, 60),
                            6.0f, ImDrawFlags_RoundCornersTop);
        draw->AddText(ImVec2(panelMin.x + 10.0f, panelMin.y + 5.0f),
                      ToU32(radar.outline), "RADAR");

        char rangeText[32];
        std::snprintf(rangeText, sizeof(rangeText), "%.0fm",
                      radar.rangeMeters / std::max(radar.zoom, 0.01f));
        const ImVec2 rangeSize = ImGui::CalcTextSize(rangeText);
        draw->AddText(ImVec2(panelMax.x - rangeSize.x - 10.0f, panelMin.y + 5.0f),
                      ToU32(colors.textSecondary), rangeText);
    }

    const ImVec2 center(panelMin.x + panelWidth * 0.5f,
                        panelMin.y + headerHeight + radar.size * 0.5f);
    const float radius = radar.size * 0.5f - 8.0f;

    // `rangeMeters` is the detection radius; zoom decides how much of it fills
    // the widget.
    const float visibleRange = std::max(radar.rangeMeters / std::max(radar.zoom, 0.01f), 1.0f);

    // Facing wedge: the radar rotates with the player, so it always points up.
    {
        const float coneHalf = DegToRad(32.0f);
        const float coneLength = radius * 0.62f;
        const ImVec2 left(center.x - std::sin(coneHalf) * coneLength,
                          center.y - std::cos(coneHalf) * coneLength);
        const ImVec2 right(center.x + std::sin(coneHalf) * coneLength,
                           center.y - std::cos(coneHalf) * coneLength);
        draw->AddTriangleFilled(center, left, right,
                                IM_COL32(radar.outline.r, radar.outline.g, radar.outline.b, 24));
    }

    // Range rings, with the half-range labelled on the diagonal.
    draw->AddCircle(center, radius, IM_COL32(radar.outline.r, radar.outline.g, radar.outline.b, 70), 0, 1.0f);
    draw->AddCircle(center, radius * 0.5f, IM_COL32(radar.outline.r, radar.outline.g, radar.outline.b, 45), 0, 1.0f);

    {
        char ringText[16];
        std::snprintf(ringText, sizeof(ringText), "%.0fm", visibleRange * 0.5f);
        const float diagonal = radius * 0.5f * 0.7071f;
        draw->AddText(ImVec2(center.x + diagonal + 3.0f, center.y + diagonal + 2.0f),
                      ToU32(colors.textSecondary, 150), ringText);
    }

    const float yawRad = DegToRad(view.displayedYaw);
    const float cosYaw = std::cos(yawRad);
    const float sinYaw = std::sin(yawRad);

    // World-relative direction (unit, X east / Y north) to radar pixels.
    const auto dirVector = [&](float worldX, float worldY) {
        const float forward = worldX * cosYaw + worldY * sinYaw;
        const float right   = -worldX * sinYaw + worldY * cosYaw;
        return ImVec2(right, -forward);
    };

    // ---- cardinals ---------------------------------------------------------
    if (radar.showCardinals) {
        struct Cardinal {
            const char* label;
            float x;
            float y;
        };

        const Cardinal cardinals[] = {
            { "N", 0.0f, 1.0f },
            { "E", 1.0f, 0.0f },
            { "S", 0.0f, -1.0f },
            { "W", -1.0f, 0.0f },
        };

        for (const auto& cardinal : cardinals) {
            const ImVec2 direction = dirVector(cardinal.x, cardinal.y);
            const ImVec2 position = Add(center, Scale(direction, radius + 11.0f));
            DrawCenteredText(draw, position, ToU32(colors.textSecondary), cardinal.label);
        }
    }

    // ---- local player marker ----------------------------------------------
    {
        const ImVec2 tip(center.x, center.y - 8.0f);
        const ImVec2 left(center.x - 5.0f, center.y + 5.0f);
        const ImVec2 right(center.x + 5.0f, center.y + 5.0f);
        draw->AddTriangleFilled(tip, left, right, IM_COL32(255, 255, 255, 230));
    }

    // ---- entities ----------------------------------------------------------
    const float scale = radius / visibleRange;

    const auto drawBlip = [&](uint64_t address, const Vector3& worldPosition, const Rgba& color,
                              float distance, bool clamped) {
        float dx = (worldPosition.x - frame.localPlayer.position.x) / kUnrealUnitsPerMeter;
        float dy = (worldPosition.y - frame.localPlayer.position.y) / kUnrealUnitsPerMeter;

        const float distance2D = std::sqrt(dx * dx + dy * dy);
        if (distance2D > visibleRange && distance2D > 0.001f) {
            const float factor = visibleRange / distance2D;
            dx *= factor;
            dy *= factor;
        }

        const float forward = dx * cosYaw + dy * sinYaw;
        const float right   = -dx * sinYaw + dy * cosYaw;

        const ImVec2 blip(center.x + right * scale, center.y - forward * scale);

        // Short trail so movement direction is readable at a glance.
        auto& trail = view.trails[address];
        trail.push_back(blip);
        if (trail.size() > 36) trail.pop_front();

        for (size_t i = 1; i < trail.size(); ++i) {
            const int alpha = static_cast<int>(90.0f * static_cast<float>(i) /
                                               static_cast<float>(trail.size()));
            draw->AddLine(trail[i - 1], trail[i], ToU32(color, alpha), 1.0f);
        }

        const int alpha = clamped ? 140 : 255;
        draw->AddCircleFilled(blip, radar.markerSize, ToU32(color, alpha));
        draw->AddCircle(blip, radar.markerSize + 1.0f, IM_COL32(0, 0, 0, 160), 0, 1.0f);

        if (radar.showDistance) {
            char buffer[24];
            std::snprintf(buffer, sizeof(buffer), "%dm", static_cast<int>(distance));
            draw->AddText(ImVec2(blip.x + radar.markerSize + 3.0f, blip.y - 6.0f),
                          ToU32(colors.textSecondary, alpha), buffer);
        }
    };

    for (const auto& p : frame.players) {
        if (p.isLocal) continue;

        const bool teammate = frame.localPlayer.teamId != 0 &&
                              p.teamId == frame.localPlayer.teamId;
        if (teammate && !radar.drawAllies) continue;
        if (!teammate && !radar.drawEnemies) continue;

        const float distance = DistanceMeters(p.position, frame.localPlayer.position);
        const bool clamped = distance > visibleRange;

        drawBlip(p.address, p.position, teammate ? colors.friendly : colors.enemy, distance, clamped);
    }
}

void PrintRadarToConsole(const FrameData& frame) {
    std::cout << "--- RADAR UPDATE ---" << std::endl;
    std::cout << "Entities Found: " << frame.players.size() << std::endl;

    if (frame.hasLocalPlayer) {
        std::cout << "Local Player: X " << frame.localPlayer.position.x
                  << " Y " << frame.localPlayer.position.y
                  << " Z " << frame.localPlayer.position.z
                  << "  yaw " << frame.localPlayer.rotation.yaw << std::endl;
    } else {
        std::cout << "Local Player: not resolved (distances relative to world origin)" << std::endl;
    }

    for (const auto& p : frame.players) {
        const float distance = DistanceMeters(p.position, frame.localPlayer.position);
        std::cout << "  " << p.name;
        if (p.isLocal) std::cout << " [LOCAL]";
        if (p.health > 0.0f) std::cout << " HP " << p.health;
        std::cout << "  dist " << distance << "m"
                  << "  X " << p.position.x
                  << " Y " << p.position.y
                  << " Z " << p.position.z
                  << std::endl;
    }

    std::cout << "--------------------\n" << std::endl;
}
