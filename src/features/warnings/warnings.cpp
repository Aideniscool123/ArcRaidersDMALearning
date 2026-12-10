#include "warnings.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {

constexpr float kPi = 3.14159265358979323846f;

ImU32 ToU32(const Rgba& c, int alphaOverride = -1) {
    return IM_COL32(c.r, c.g, c.b, alphaOverride < 0 ? c.a : alphaOverride);
}

// Angle of a world position relative to where the local player is facing.
// 0 = dead ahead, +/-180 = directly behind.
float RelativeAngle(const FrameData& frame, const Vector3& position) {
    const float dx = position.x - frame.localPlayer.position.x;
    const float dy = position.y - frame.localPlayer.position.y;
    const float world = std::atan2(dy, dx) * 180.0f / kPi;
    float relative = world - frame.localPlayer.rotation.yaw;

    while (relative > 180.0f) relative -= 360.0f;
    while (relative < -180.0f) relative += 360.0f;
    return relative;
}

void Push(WarningState& state, const char* text, const Rgba& color, float duration) {
    // Don't stack duplicates of the same alert.
    for (const auto& entry : state.entries) {
        if (entry.text == text) return;
    }
    state.entries.push_back({ text, color, duration });
}

} // namespace

void UpdateWarnings(WarningState& state, const FrameData& frame,
                    const WarningSettings& settings, float dt) {
    for (auto& entry : state.entries) {
        entry.timeLeft -= dt;
    }
    state.entries.erase(
        std::remove_if(state.entries.begin(), state.entries.end(),
                       [](const WarningEntry& e) { return e.timeLeft <= 0.0f; }),
        state.entries.end());

    state.audioTimeLeft = std::max(0.0f, state.audioTimeLeft - dt);
    if (state.audioTimeLeft <= 0.0f) state.audioValid = false;

    if (!settings.enabled || !frame.hasLocalPlayer) {
        state.entries.clear();
        state.wasNearby = state.wasAiming = state.wasBehind = false;
        state.wasMultiple = state.wasLowHealth = false;
        return;
    }

    int nearby = 0;
    bool aimingAtYou = false;
    bool behind = false;
    float nearestDistance = 1e9f;
    float nearestAngle = 0.0f;

    for (const auto& player : frame.players) {
        if (player.isLocal || player.isDead || player.isCorpse) continue;

        const float distance = DistanceMeters(player.position, frame.localPlayer.position);
        if (distance < nearestDistance) {
            nearestDistance = distance;
            nearestAngle = RelativeAngle(frame, player.position);
        }

        if (distance <= settings.nearbyRadius) {
            ++nearby;

            const float angle = RelativeAngle(frame, player.position);
            if (std::fabs(angle) > 120.0f) behind = true;

            // "Aiming at you" means the enemy's own facing points at us, not
            // merely that they are close. Yaw 0 is +X in Unreal.
            const float dx = frame.localPlayer.position.x - player.position.x;
            const float dy = frame.localPlayer.position.y - player.position.y;
            const float toUs = std::atan2(dy, dx) * 180.0f / kPi;

            float delta = toUs - player.rotation.yaw;
            while (delta > 180.0f) delta -= 360.0f;
            while (delta < -180.0f) delta += 360.0f;

            if (std::fabs(delta) < 30.0f) {
                aimingAtYou = true;
            }
        }
    }

    const Rgba& critical = settings.enabled ? Rgba{ 255, 90, 90, 255 } : Rgba{ 255, 90, 90, 255 };

    if (settings.nearbyEnemy && nearby > 0 && !state.wasNearby) {
        Push(state, "ENEMY NEARBY", critical, settings.displayDuration);
    }
    state.wasNearby = nearby > 0;

    if (settings.enemyAimingAtYou && aimingAtYou && !state.wasAiming) {
        Push(state, "ENEMY AIMING AT YOU", critical, settings.displayDuration);
    }
    state.wasAiming = aimingAtYou;

    if (settings.enemyBehindYou && behind && !state.wasBehind) {
        Push(state, "ENEMY BEHIND YOU", Rgba{ 255, 170, 40, 255 }, settings.displayDuration);
    }
    state.wasBehind = behind;

    if (settings.multipleEnemies && nearby >= settings.multipleEnemyCount && !state.wasMultiple) {
        Push(state, "MULTIPLE ENEMIES", Rgba{ 255, 140, 60, 255 }, settings.displayDuration);
    }
    state.wasMultiple = nearby >= settings.multipleEnemyCount;

    const bool lowHealth = settings.lowHealth && frame.localPlayer.health > 0.0f &&
                           frame.localPlayer.health <= settings.lowHealthThreshold;
    if (lowHealth && !state.wasLowHealth) {
        Push(state, "LOW HEALTH", Rgba{ 255, 60, 60, 255 }, settings.displayDuration);
    }
    state.wasLowHealth = lowHealth;

    if (settings.audioDirection && nearestDistance < settings.nearbyRadius) {
        state.audioValid = true;
        state.audioTimeLeft = std::max(state.audioTimeLeft, 0.35f);
        state.audioAngle = nearestAngle * kPi / 180.0f;
    }
}

void DrawWarnings(ImDrawList* draw, const ImVec2& screen, const WarningState& state,
                  const WarningSettings& settings, const ColorSettings& colors) {
    (void)colors;

    if (!settings.enabled) return;

    const float scale = std::clamp(settings.interfaceScale, 0.5f, 2.0f);
    const float width = 320.0f * scale;
    const float height = 34.0f * scale;
    const float spacing = 8.0f * scale;

    float y = 70.0f * scale;
    const float x = screen.x * 0.5f - width * 0.5f;

    for (const auto& entry : state.entries) {
        if (entry.timeLeft <= 0.0f) continue;

        const float fade = std::clamp(entry.timeLeft * settings.fadeSpeed, 0.0f, 1.0f);
        const int alpha = static_cast<int>(255.0f * fade);

        const ImVec2 min(x, y);
        const ImVec2 max(x + width, y + height);

        draw->AddRectFilled(min, max, IM_COL32(8, 8, 12, static_cast<int>(220 * fade)), 6.0f);
        draw->AddRect(min, max, ToU32(entry.color, alpha), 6.0f);

        const ImVec2 textSize = ImGui::CalcTextSize(entry.text.c_str());
        draw->AddText(ImVec2(min.x + (width - textSize.x) * 0.5f,
                             min.y + (height - textSize.y) * 0.5f - (settings.progressBar ? 3.0f * scale : 0.0f)),
                      ToU32(entry.color, alpha), entry.text.c_str());

        if (settings.progressBar) {
            const float fraction = std::clamp(entry.timeLeft / std::max(settings.displayDuration, 0.01f),
                                              0.0f, 1.0f);
            const float barY = max.y - 5.0f * scale;
            draw->AddRectFilled(ImVec2(min.x + 6.0f * scale, barY),
                                ImVec2(max.x - 6.0f * scale, barY + 2.5f * scale),
                                IM_COL32(255, 255, 255, static_cast<int>(40 * fade)), 1.0f);
            draw->AddRectFilled(ImVec2(min.x + 6.0f * scale, barY),
                                ImVec2(min.x + 6.0f * scale + (width - 12.0f * scale) * fraction,
                                       barY + 2.5f * scale),
                                ToU32(entry.color, alpha), 1.0f);
        }

        y += height + spacing;
    }

    // Audio direction indicator: small arrow around the crosshair.
    if (settings.audioDirection && state.audioValid && state.audioTimeLeft > 0.0f) {
        const float fade = std::clamp(state.audioTimeLeft / 0.35f, 0.0f, 1.0f);
        const int alpha = static_cast<int>(200.0f * fade);

        const ImVec2 center(screen.x * 0.5f, screen.y * 0.5f);
        const float radius = 90.0f * scale;
        const float angle = state.audioAngle - kPi * 0.5f;

        const ImVec2 tip(center.x + std::cos(angle) * radius,
                         center.y + std::sin(angle) * radius);
        const ImVec2 left(center.x + std::cos(angle + 0.35f) * (radius - 14.0f * scale),
                          center.y + std::sin(angle + 0.35f) * (radius - 14.0f * scale));
        const ImVec2 right(center.x + std::cos(angle - 0.35f) * (radius - 14.0f * scale),
                           center.y + std::sin(angle - 0.35f) * (radius - 14.0f * scale));

        draw->AddTriangleFilled(tip, left, right, IM_COL32(255, 90, 90, alpha));
    }
}
