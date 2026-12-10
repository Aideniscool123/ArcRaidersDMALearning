#include "esp.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace {

constexpr float kPi = 3.14159265358979323846f;

// Fallback half-height when no bones are available (Unreal units, cm).
constexpr float kCharacterHalfHeight = 90.0f;

float DegToRad(float degrees) { return degrees * kPi / 180.0f; }

float Clamp01(float v) {
    if (v < 0.0f) return 0.0f;
    if (v > 1.0f) return 1.0f;
    return v;
}

ImU32 ToU32(const Rgba& c) {
    return IM_COL32(c.r, c.g, c.b, c.a);
}

ImU32 WithAlpha(const Rgba& c, int alpha) {
    return IM_COL32(c.r, c.g, c.b, alpha);
}

// Text is easier to read over a busy scene with a 1px shadow.
void AddTextShadow(ImDrawList* draw, const ImVec2& pos, ImU32 color, const char* text) {
    draw->AddText(ImVec2(pos.x + 1.0f, pos.y + 1.0f), IM_COL32(0, 0, 0, 180), text);
    draw->AddText(pos, color, text);
}

bool ClaimText(LabelBudget* labels, const ImVec2& position, const ImVec2& size) {
    if (!labels) return true;
    return labels->TryClaim(ImVec2(position.x - 1.0f, position.y - 1.0f),
                            ImVec2(position.x + size.x + 1.0f, position.y + size.y + 1.0f));
}

Vector3 ResolveHead(const PlayerData& p) {
    if (p.hasBones) {
        const Vector3& head = p.bones[static_cast<size_t>(BoneSlot::Head)];
        if (!head.IsZero()) return head;
    }
    return { p.position.x, p.position.y, p.position.z + kCharacterHalfHeight };
}

Vector3 ResolveFeet(const PlayerData& p) {
    if (p.hasBones) {
        const Vector3& left = p.bones[static_cast<size_t>(BoneSlot::LeftFoot)];
        if (!left.IsZero()) return left;

        const Vector3& right = p.bones[static_cast<size_t>(BoneSlot::RightFoot)];
        if (!right.IsZero()) return right;

        const Vector3& pelvis = p.bones[static_cast<size_t>(BoneSlot::Pelvis)];
        if (!pelvis.IsZero()) {
            return { pelvis.x, pelvis.y, pelvis.z - kCharacterHalfHeight };
        }
    }
    return { p.position.x, p.position.y, p.position.z - kCharacterHalfHeight };
}

// Health ratio 0..1, or -1 when the health is unknown.
float HealthFraction(const PlayerData& p) {
    if (p.maxHealth <= 0.0f || p.health <= 0.0f) return -1.0f;
    return Clamp01(p.health / p.maxHealth);
}

Rgba HealthColor(float fraction) {
    if (fraction > 0.6f) return { 90, 220, 120, 255 };
    if (fraction > 0.3f) return { 240, 200, 90, 255 };
    return { 235, 80, 80, 255 };
}

void DrawCornerBox(ImDrawList* draw, const ImVec2& min, const ImVec2& max, ImU32 color) {
    const float width  = max.x - min.x;
    const float height = max.y - min.y;

    const float cornerW = std::max(width * 0.28f, 3.0f);
    const float cornerH = std::max(height * 0.16f, 3.0f);

    // Top-left
    draw->AddLine(ImVec2(min.x, min.y), ImVec2(min.x + cornerW, min.y), color, 1.5f);
    draw->AddLine(ImVec2(min.x, min.y), ImVec2(min.x, min.y + cornerH), color, 1.5f);
    // Top-right
    draw->AddLine(ImVec2(max.x, min.y), ImVec2(max.x - cornerW, min.y), color, 1.5f);
    draw->AddLine(ImVec2(max.x, min.y), ImVec2(max.x, min.y + cornerH), color, 1.5f);
    // Bottom-left
    draw->AddLine(ImVec2(min.x, max.y), ImVec2(min.x + cornerW, max.y), color, 1.5f);
    draw->AddLine(ImVec2(min.x, max.y), ImVec2(min.x, max.y - cornerH), color, 1.5f);
    // Bottom-right
    draw->AddLine(ImVec2(max.x, max.y), ImVec2(max.x - cornerW, max.y), color, 1.5f);
    draw->AddLine(ImVec2(max.x, max.y), ImVec2(max.x, max.y - cornerH), color, 1.5f);
}

void DrawSkeleton(ImDrawList* draw, const FrameData& frame, const PlayerData& p,
                  const ImVec2& screen, ImU32 color) {
    struct Link {
        BoneSlot a;
        BoneSlot b;
    };

    static const Link links[] = {
        { BoneSlot::Head, BoneSlot::Neck },
        { BoneSlot::Neck, BoneSlot::Chest },
        { BoneSlot::Chest, BoneSlot::Pelvis },
        { BoneSlot::Chest, BoneSlot::LeftShoulder },
        { BoneSlot::LeftShoulder, BoneSlot::LeftElbow },
        { BoneSlot::LeftElbow, BoneSlot::LeftHand },
        { BoneSlot::Chest, BoneSlot::RightShoulder },
        { BoneSlot::RightShoulder, BoneSlot::RightElbow },
        { BoneSlot::RightElbow, BoneSlot::RightHand },
        { BoneSlot::Pelvis, BoneSlot::LeftHip },
        { BoneSlot::LeftHip, BoneSlot::LeftKnee },
        { BoneSlot::LeftKnee, BoneSlot::LeftFoot },
        { BoneSlot::Pelvis, BoneSlot::RightHip },
        { BoneSlot::RightHip, BoneSlot::RightKnee },
        { BoneSlot::RightKnee, BoneSlot::RightFoot },
    };

    for (const auto& link : links) {
        const Vector3& a = p.bones[static_cast<size_t>(link.a)];
        const Vector3& b = p.bones[static_cast<size_t>(link.b)];
        if (a.IsZero() || b.IsZero()) continue;

        ImVec2 screenA;
        ImVec2 screenB;
        if (!WorldToScreen(a, frame.camera, screen, screenA)) continue;
        if (!WorldToScreen(b, frame.camera, screen, screenB)) continue;

        draw->AddLine(screenA, screenB, color, 1.0f);
    }
}

void DrawHealthBar(ImDrawList* draw, const PlayerData& p, const EspSettings& esp,
                   const ImVec2& boxMin, const ImVec2& boxMax, bool shield) {
    const float fraction = shield ? (p.shield > 0.0f ? 1.0f : 0.0f) : HealthFraction(p);
    if (fraction < 0.0f) return;

    const float width = std::max((boxMax.x - boxMin.x) * 0.08f, 3.0f);
    const float offset = shield ? 2.0f : 0.0f;

    const float barX = boxMin.x - width - 4.0f - (shield ? width + 3.0f : 0.0f);
    const ImVec2 barMin(barX, boxMin.y);
    const ImVec2 barMax(barX + width, boxMax.y);

    draw->AddRectFilled(barMin, barMax, IM_COL32(0, 0, 0, 140));

    const float fillHeight = (barMax.y - barMin.y) * fraction;
    const ImVec2 fillMin(barMin.x, barMax.y - fillHeight);

    if (shield) {
        draw->AddRectFilled(fillMin, ImVec2(barMax.x, barMax.y), IM_COL32(120, 190, 255, 255));
        (void)offset;
        return;
    }

    if (esp.healthGradient) {
        const ImU32 top    = IM_COL32(120, 230, 140, 255);
        const ImU32 bottom = IM_COL32(235, 80, 80, 255);
        draw->AddRectFilledMultiColor(fillMin, ImVec2(barMax.x, barMax.y), top, top, bottom, bottom);
    } else {
        draw->AddRectFilled(fillMin, ImVec2(barMax.x, barMax.y), ToU32(HealthColor(fraction)));
    }
}

} // namespace

bool LabelBudget::TryClaim(const ImVec2& min, const ImVec2& max) {
    for (const auto& rect : rects_) {
        if (min.x < rect.z && max.x > rect.x && min.y < rect.w && max.y > rect.y) {
            return false;
        }
    }
    rects_.push_back(ImVec4(min.x, min.y, max.x, max.y));
    return true;
}

bool WorldToScreen(const Vector3& world, const CameraData& camera,
                   const ImVec2& screenSize, ImVec2& out) {
    if (!camera.valid || screenSize.x <= 1.0f || screenSize.y <= 1.0f) return false;

    const float pitch = DegToRad(camera.rotation.pitch);
    const float yaw   = DegToRad(camera.rotation.yaw);

    const float cp = std::cos(pitch);
    const float sp = std::sin(pitch);
    const float cy = std::cos(yaw);
    const float sy = std::sin(yaw);

    // Unreal axes: X forward, Y right, Z up.
    const Vector3 forward{ cp * cy, cp * sy, sp };
    const Vector3 right  { -sy, cy, 0.0f };
    const Vector3 up     { -sp * cy, -sp * sy, cp };

    const Vector3 relative = world - camera.location;

    const float depth = relative.x * forward.x + relative.y * forward.y + relative.z * forward.z;
    if (depth < 1.0f) return false;

    const float tanHalf = std::tan(DegToRad(camera.fov) * 0.5f);
    if (tanHalf <= 0.0001f) return false;

    const float horizontal = relative.x * right.x + relative.y * right.y + relative.z * right.z;
    const float vertical   = relative.x * up.x + relative.y * up.y + relative.z * up.z;

    const float scale = (screenSize.x * 0.5f) / tanHalf;

    out.x = screenSize.x * 0.5f + (horizontal / depth) * scale;
    out.y = screenSize.y * 0.5f - (vertical / depth) * scale;
    return true;
}

void DrawPlayerEsp(ImDrawList* draw, const ImVec2& screenSize, const FrameData& frame,
                   const EspSettings& esp, const ColorSettings& colors, LabelBudget* labels) {
    if (!esp.enabled || !frame.camera.valid || !frame.hasLocalPlayer) return;

    const CameraData& camera = frame.camera;

    for (const auto& p : frame.players) {
        if (p.isLocal) continue;
        if (p.isDead && !esp.showCorpses) continue;
        if (p.isCorpse && !esp.showCorpses) continue;
        if (p.isDowned && !esp.showDowned) continue;

        const float distance = DistanceMeters(p.position, frame.localPlayer.position);
        if (distance > esp.maxDistance) continue;

        const bool teammate = frame.localPlayer.teamId != 0 &&
                              p.teamId == frame.localPlayer.teamId;
        if (teammate && !esp.drawTeammates) continue;
        if (!teammate && !esp.drawEnemies) continue;

        const Rgba& color = teammate ? colors.friendly : colors.enemy;

        float fade = 1.0f;
        if (esp.distanceFade && esp.maxDistance > 1.0f) {
            const float start = esp.maxDistance * esp.fadeStart;
            if (distance > start && esp.maxDistance > start) {
                fade = 1.0f - 0.85f * std::clamp((distance - start) / (esp.maxDistance - start),
                                                 0.0f, 1.0f);
            }
        }

        const ImU32 lineColor = WithAlpha(color, static_cast<int>(color.a * fade));

        ImVec2 headScreen;
        ImVec2 feetScreen;
        if (!WorldToScreen(ResolveHead(p), camera, screenSize, headScreen)) continue;
        if (!WorldToScreen(ResolveFeet(p), camera, screenSize, feetScreen)) continue;

        const float boxHeight = feetScreen.y - headScreen.y;
        if (boxHeight < 4.0f) continue;

        const float boxWidth = boxHeight * 0.45f;
        const ImVec2 boxMin(headScreen.x - boxWidth * 0.5f, headScreen.y);
        const ImVec2 boxMax(headScreen.x + boxWidth * 0.5f, feetScreen.y);

        // Cull boxes entirely outside the viewport.
        if (boxMax.x < 0.0f || boxMin.x > screenSize.x) continue;
        if (boxMax.y < 0.0f || boxMin.y > screenSize.y) continue;

        if (esp.fillBox) {
            if (esp.gradientFill) {
                draw->AddRectFilledMultiColor(boxMin, boxMax,
                                              WithAlpha(color, 8), WithAlpha(color, 8),
                                              WithAlpha(color, 60), WithAlpha(color, 60));
            } else {
                draw->AddRectFilled(boxMin, boxMax, WithAlpha(color, 45));
            }
        }

        if (esp.box3d) {
            const float yawRad = DegToRad(camera.rotation.yaw);
            const Vector3 forward{ std::cos(yawRad), std::sin(yawRad), 0.0f };
            const Vector3 right{ -std::sin(yawRad), std::cos(yawRad), 0.0f };

            const Vector3 base = ResolveFeet(p);
            const Vector3 top = ResolveHead(p);

            ImVec2 corners[8];
            bool projectedAll = true;

            for (int i = 0; i < 4 && projectedAll; ++i) {
                const float side  = (i & 1) ? 32.0f : -32.0f;
                const float depth = (i & 2) ? 24.0f : -24.0f;
                const Vector3 offset = right * side + forward * depth;

                if (!WorldToScreen(base + offset, camera, screenSize, corners[i]) ||
                    !WorldToScreen(top + offset, camera, screenSize, corners[i + 4])) {
                    projectedAll = false;
                }
            }

            if (projectedAll) {
                static const int edges[12][2] = {
                    { 0, 1 }, { 1, 3 }, { 3, 2 }, { 2, 0 },
                    { 4, 5 }, { 5, 7 }, { 7, 6 }, { 6, 4 },
                    { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 },
                };
                for (const auto& edge : edges) {
                    draw->AddLine(corners[edge[0]], corners[edge[1]], lineColor, 1.0f);
                }
            }
        }

        if (esp.drawBox && !esp.box3d) {
            if (esp.cornerBox) {
                DrawCornerBox(draw, boxMin, boxMax, lineColor);
            } else {
                draw->AddRect(boxMin, boxMax, lineColor, 0.0f, 0, 1.0f);
            }
        }

        if (esp.skeleton && p.hasBones) {
            DrawSkeleton(draw, frame, p, screenSize, lineColor);
        }

        if (esp.headCircle) {
            draw->AddCircle(headScreen, std::max(boxWidth * 0.18f, 4.0f), lineColor, 0, 1.0f);
        }
        if (esp.headDot) {
            draw->AddCircleFilled(headScreen, std::max(boxWidth * 0.06f, 2.0f), lineColor);
        }

        if (esp.healthBar) {
            DrawHealthBar(draw, p, esp, boxMin, boxMax, false);
        }
        if (esp.shieldBar) {
            DrawHealthBar(draw, p, esp, boxMin, boxMax, true);
        }

        if (esp.names || esp.distance) {
            float textY = boxMin.y - ImGui::GetTextLineHeight() - 2.0f;

            if (esp.names) {
                const ImVec2 size = ImGui::CalcTextSize(p.name.c_str());
                const ImVec2 position(boxMin.x + (boxWidth - size.x) * 0.5f, textY);
                if (ClaimText(labels, position, size)) {
                    AddTextShadow(draw, position, ToU32(colors.textPrimary), p.name.c_str());
                }
                textY -= size.y + 1.0f;

                // Held weapon, when the player state exposes it.
                if (!p.weaponName.empty()) {
                    const ImVec2 weaponSize = ImGui::CalcTextSize(p.weaponName.c_str());
                    const ImVec2 weaponPos(boxMin.x + (boxWidth - weaponSize.x) * 0.5f, textY);
                    if (ClaimText(labels, weaponPos, weaponSize)) {
                        AddTextShadow(draw, weaponPos, ToU32(colors.textSecondary),
                                      p.weaponName.c_str());
                    }
                    textY -= weaponSize.y + 1.0f;
                }
            }

            if (esp.distance) {
                char buffer[32];
                std::snprintf(buffer, sizeof(buffer), "%dm", static_cast<int>(distance));
                const ImVec2 size = ImGui::CalcTextSize(buffer);
                const ImVec2 position(boxMin.x + (boxWidth - size.x) * 0.5f, boxMax.y + 2.0f);
                if (ClaimText(labels, position, size)) {
                    AddTextShadow(draw, position, ToU32(colors.textSecondary), buffer);
                }
            }
        }

        if (esp.snaplines) {
            ImVec2 from;
            switch (esp.snaplineOrigin) {
                case SnaplineOrigin::Center:
                    from = ImVec2(screenSize.x * 0.5f, screenSize.y * 0.5f);
                    break;
                case SnaplineOrigin::Top:
                    from = ImVec2(screenSize.x * 0.5f, 0.0f);
                    break;
                default:
                    from = ImVec2(screenSize.x * 0.5f, screenSize.y);
                    break;
            }

            const ImU32 splineColor =
                esp.snaplineUseEntityColor ? lineColor : ToU32(esp.snaplineColor);
            draw->AddLine(from, ImVec2((boxMin.x + boxMax.x) * 0.5f, boxMax.y),
                          splineColor, esp.snaplineThickness);
        }

        if (esp.lineToEnemy) {
            const ImU32 color2 =
                esp.snaplineUseEntityColor ? lineColor : ToU32(esp.snaplineColor);
            draw->AddLine(ImVec2(screenSize.x * 0.5f, screenSize.y * 0.5f), headScreen,
                          color2, 1.0f);
        }

        if (esp.viewLine) {
            // Line from the head along the direction the player is facing.
            const float relativeYaw = DegToRad(p.rotation.yaw - camera.rotation.yaw);
            const float length = boxHeight * 1.6f;
            const ImVec2 from(headScreen.x, headScreen.y);
            const ImVec2 to(from.x + std::sin(relativeYaw) * length,
                            from.y - std::cos(relativeYaw) * length);
            draw->AddLine(from, to, lineColor, 1.5f);
        }

        if (esp.directionIndicator) {
            const float relativeYaw = DegToRad(p.rotation.yaw - camera.rotation.yaw);
            const float length = boxWidth * 0.7f;
            const ImVec2 from(headScreen.x, boxMin.y - 3.0f);
            const ImVec2 to(from.x + std::sin(relativeYaw) * length,
                            from.y - std::cos(relativeYaw) * length);
            draw->AddLine(from, to, lineColor, 1.5f);
        }
    }
}

void DrawNpcEsp(ImDrawList* draw, const ImVec2& screenSize, const FrameData& frame,
                const NpcEspSettings& npc, const ColorSettings& colors, LabelBudget* labels) {
    if (!npc.enabled || !frame.camera.valid || !frame.hasLocalPlayer) return;

    const CameraData& camera = frame.camera;

    for (const auto& machine : frame.npcs) {
        if (machine.type == ArcBotType::Unknown) continue;

        const auto typeIndex = static_cast<size_t>(machine.type);
        if (typeIndex >= npc.types.size() || !npc.types[typeIndex]) continue;
        if (machine.isDead && !npc.showDestroyed) continue;

        const float distance = DistanceMeters(machine.position, frame.localPlayer.position);
        if (distance > npc.maxDistance) continue;

        // ARC machines sit at their base; give them a nominal body height.
        const Vector3 head{ machine.position.x, machine.position.y, machine.position.z + 110.0f };
        const Vector3 feet{ machine.position.x, machine.position.y, machine.position.z - 40.0f };

        ImVec2 headScreen;
        ImVec2 feetScreen;
        if (!WorldToScreen(head, camera, screenSize, headScreen)) continue;
        if (!WorldToScreen(feet, camera, screenSize, feetScreen)) continue;
        if (headScreen.y < -200.0f || headScreen.y > screenSize.y + 200.0f) continue;

        const float bodyHeight = std::max(feetScreen.y - headScreen.y, 12.0f);
        const float half = std::max(bodyHeight * 0.18f, 5.0f);

        const ImVec2 center(headScreen.x, headScreen.y + half);
        const Rgba& baseColor = machine.isDead ? colors.corpse : colors.npc;

        const int alpha = static_cast<int>(255.0f * (1.0f - npc.transparency * 0.8f));
        const ImU32 u32 = IM_COL32(baseColor.r, baseColor.g, baseColor.b, alpha);

        if (npc.diamond) {
            const ImVec2 points[4] = {
                ImVec2(center.x, center.y - half),
                ImVec2(center.x + half, center.y),
                ImVec2(center.x, center.y + half),
                ImVec2(center.x - half, center.y),
            };
            draw->AddPolyline(points, 4, u32, ImDrawFlags_Closed, 1.5f);
            draw->AddCircleFilled(center, 1.5f, u32);
        }

        if (npc.names) {
            const char* label = machine.name.empty() ? ToString(machine.type)
                                                     : machine.name.c_str();
            const ImVec2 size = ImGui::CalcTextSize(label);
            const ImVec2 position(center.x - size.x * 0.5f,
                                  center.y - half - size.y - 2.0f);
            if (ClaimText(labels, position, size)) {
                AddTextShadow(draw, position, u32, label);
            }
        }

        if (npc.distance) {
            char buffer[32];
            std::snprintf(buffer, sizeof(buffer), "%dm", static_cast<int>(distance));
            const ImVec2 size = ImGui::CalcTextSize(buffer);
            const ImVec2 position(center.x - size.x * 0.5f, center.y + half + 2.0f);
            if (ClaimText(labels, position, size)) {
                AddTextShadow(draw, position, ToU32(colors.textSecondary), buffer);
            }
        }
    }
}

namespace {

std::string ToLower(std::string text) {
    for (char& c : text) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return text;
}

bool MatchesAny(const std::string& haystack, const std::vector<std::string>& needles) {
    for (const auto& needle : needles) {
        if (needle.empty()) continue;
        if (haystack.find(ToLower(needle)) != std::string::npos) return true;
    }
    return false;
}

} // namespace

void DrawLootEsp(ImDrawList* draw, const ImVec2& screenSize, const FrameData& frame,
                 const LootEspSettings& loot, const ColorSettings& colors, LabelBudget* labels) {
    if (!loot.enabled || !frame.camera.valid || !frame.hasLocalPlayer) return;

    const CameraData& camera = frame.camera;
    const float maxDistance = loot.combatMode
                                  ? std::min(loot.maxDistance, loot.combatRadius)
                                  : loot.maxDistance;

    const auto allowed = [&](const std::string& name) {
        const std::string haystack = ToLower(name);

        if (!loot.nameFilter.empty() &&
            haystack.find(ToLower(loot.nameFilter)) == std::string::npos) {
            return false;
        }
        if (!loot.whitelist.empty() && !MatchesAny(haystack, loot.whitelist)) {
            return false;
        }
        if (MatchesAny(haystack, loot.blacklist)) {
            return false;
        }
        return true;
    };

    const auto drawLabel = [&](const ImVec2& marker, const std::string& text, int32_t count,
                               float distance, const Rgba& color) {
        std::string label = text;
        if (loot.showCount && count > 1) {
            label += " x" + std::to_string(count);
        }

        float y = marker.y - 12.0f;

        if (loot.names && !label.empty()) {
            const ImVec2 size = ImGui::CalcTextSize(label.c_str());
            const ImVec2 position(marker.x - size.x * 0.5f, y);
            if (ClaimText(labels, position, size)) {
                AddTextShadow(draw, position, ToU32(color), label.c_str());
            }
            y += size.y + 1.0f;
        }

        if (loot.showDistance) {
            char buffer[32];
            std::snprintf(buffer, sizeof(buffer), "%dm", static_cast<int>(distance));
            const ImVec2 size = ImGui::CalcTextSize(buffer);
            const ImVec2 position(marker.x - size.x * 0.5f, marker.y + 7.0f);
            if (ClaimText(labels, position, size)) {
                AddTextShadow(draw, position, ToU32(colors.textSecondary), buffer);
            }
        }
    };

    // ---- containers --------------------------------------------------------
    if (loot.containers) {
        for (const auto& container : frame.containers) {
            const auto index = static_cast<size_t>(container.type);
            if (index >= loot.types.size() || !loot.types[index]) continue;
            if (container.isOpen) continue; // already looted
            if (!loot.corpses && ClassOf(container.type) == ContainerClass::ArcRemains) continue;

            const float distance = DistanceMeters(container.position, frame.localPlayer.position);
            if (distance > maxDistance) continue;

            const std::string label = container.name.empty() ? ToString(container.type)
                                                             : container.name;
            if (!allowed(label)) continue;

            const Vector3 marker{ container.position.x, container.position.y,
                                  container.position.z + 20.0f };

            ImVec2 screenPos;
            if (!WorldToScreen(marker, camera, screenSize, screenPos)) continue;
            if (screenPos.x < -100.0f || screenPos.x > screenSize.x + 100.0f) continue;
            if (screenPos.y < -100.0f || screenPos.y > screenSize.y + 100.0f) continue;

            const Rgba& color = container.isLocked ? colors.warningMedium : colors.container;
            const float half = 4.0f;

            draw->AddRect(ImVec2(screenPos.x - half, screenPos.y - half),
                          ImVec2(screenPos.x + half, screenPos.y + half),
                          ToU32(color), 0.0f, 0, 1.5f);
            draw->AddCircleFilled(screenPos, 1.0f, ToU32(color));

            drawLabel(screenPos, label, 0, distance, color);
        }
    }

    // ---- loose items -------------------------------------------------------
    if (loot.droppedItems) {
        for (const auto& item : frame.loot) {
            if (item.name.empty()) continue;

            const float distance = DistanceMeters(item.position, frame.localPlayer.position);
            if (distance > maxDistance) continue;
            if (!allowed(item.name)) continue;

            ImVec2 screenPos;
            if (!WorldToScreen(item.position, camera, screenSize, screenPos)) continue;
            if (screenPos.x < -100.0f || screenPos.x > screenSize.x + 100.0f) continue;

            draw->AddCircleFilled(screenPos, 3.0f, ToU32(colors.loot));
            draw->AddCircle(screenPos, 4.5f, ToU32(colors.loot), 0, 1.0f);

            drawLabel(screenPos, item.name, item.count, distance, colors.loot);
        }
    }
}
