#include "aimbot.h"

#include "../esp/esp.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iostream>

namespace {

constexpr float kPi = 3.14159265358979323846f;

float DegToRad(float degrees) { return degrees * kPi / 180.0f; }

// AimBone order matches these slots for Head/Neck/Chest/Pelvis.
const BoneSlot kAimSlots[] = { BoneSlot::Head, BoneSlot::Neck, BoneSlot::Chest, BoneSlot::Pelvis };
const float    kFallbackHeight[] = { 80.0f, 62.0f, 40.0f, 0.0f };

constexpr int kAimSlotCount = 4;

} // namespace

float Aimbot::Rand01() const {
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    return static_cast<float>(rng_ & 0xFFFFFFu) / static_cast<float>(0xFFFFFF);
}

Vector3 Aimbot::ResolvePlayerAimPoint(const PlayerData& player, const AimSettings& aim,
                                      const CameraData& /*camera*/, const ImVec2& /*screen*/,
                                      int boneIndex) const {
    int slot = std::clamp(boneIndex, 0, kAimSlotCount - 1);
    if (aim.randomBone) {
        slot = static_cast<int>(Rand01() * kAimSlotCount) % kAimSlotCount;
    }

    if (player.hasBones) {
        const Vector3& bone = player.bones[static_cast<size_t>(kAimSlots[slot])];
        if (!bone.IsZero()) return bone;
    }

    return { player.position.x, player.position.y,
             player.position.z + kFallbackHeight[slot] };
}

Vector3 Aimbot::ResolveNpcAimPoint(const NPCData& machine, const AimSettings& aim,
                                   const CameraData& /*camera*/, const ImVec2& /*screen*/,
                                   int boneIndex) const {
    int slot = std::clamp(boneIndex, 0, kAimSlotCount - 1);
    if (aim.randomBone) {
        slot = static_cast<int>(Rand01() * kAimSlotCount) % kAimSlotCount;
    }

    // ARC machines sit on their base; approximate body heights.
    static const float kHeights[] = { 110.0f, 75.0f, 45.0f, 10.0f };
    return { machine.position.x, machine.position.y, machine.position.z + kHeights[slot] };
}

bool Aimbot::Better(const Candidate& a, const Candidate& b, AimPriority priority) const {
    switch (priority) {
        case AimPriority::Distance:
            return a.distance < b.distance;
        case AimPriority::Health:
            if (a.health <= 0.0f) return false;
            if (b.health <= 0.0f) return true;
            return a.health < b.health;
        default:
            return a.fov < b.fov;
    }
}

void Aimbot::Update(const AimContext& context, MakcuClient* mouse) {
    const FrameData& frame = *context.frame;
    const AimSettings& aim = *context.aim;
    const TriggerSettings& trigger = *context.trigger;

    hasTarget_ = false;

    if (!frame.hasLocalPlayer || !frame.camera.valid) {
        return;
    }

    const float dt = context.dt;
    switchTimer_     = std::max(0.0f, switchTimer_ - dt);
    triggerCooldown_ = std::max(0.0f, triggerCooldown_ - dt);
    safeModeTimer_  += dt;
    logTimer_       += dt;

    const ImVec2 center(context.screen.x * 0.5f, context.screen.y * 0.5f);

    // ---- target selection --------------------------------------------------
    Candidate best;
    Candidate current;
    bool foundBest = false;
    bool foundCurrent = false;

    if (aim.enabled && !context.battleMode) {
        const bool wantPlayers = aim.targets == AimTargets::Players || aim.targets == AimTargets::Both;
        const bool wantBots    = aim.targets == AimTargets::Bots || aim.targets == AimTargets::Both;

        const auto consider = [&](const Candidate& candidate) {
            if (candidate.address == lastTarget_) {
                current = candidate;
                foundCurrent = true;
            }
            if (!foundBest || Better(candidate, best, aim.priority)) {
                best = candidate;
                foundBest = true;
            }
        };

        if (wantPlayers) {
            for (const auto& player : frame.players) {
                if (player.isLocal || player.isDead || player.isCorpse) continue;

                const float distance = DistanceMeters(player.position, frame.localPlayer.position);
                if (distance > aim.maxDistance) continue;

                Vector3 world;
                if (aim.bone == AimBone::Proximal) {
                    float closest = 1e9f;
                    bool any = false;
                    for (int i = 0; i < kAimSlotCount; ++i) {
                        const Vector3 point = ResolvePlayerAimPoint(player, aim, frame.camera,
                                                                   context.screen, i);
                        ImVec2 projected;
                        if (!WorldToScreen(point, frame.camera, context.screen, projected)) continue;
                        const float d = std::hypot(projected.x - center.x, projected.y - center.y);
                        if (d < closest) {
                            closest = d;
                            world = point;
                            any = true;
                        }
                    }
                    if (!any) continue;
                } else {
                    world = ResolvePlayerAimPoint(player, aim, frame.camera, context.screen,
                                                  static_cast<int>(aim.bone));
                }

                if (aim.movementPrediction) {
                    world.x += player.velocity.x * aim.predictionTime;
                    world.y += player.velocity.y * aim.predictionTime;
                    world.z += player.velocity.z * aim.predictionTime;
                }

                ImVec2 projected;
                if (!WorldToScreen(world, frame.camera, context.screen, projected)) continue;

                const float fov = std::hypot(projected.x - center.x, projected.y - center.y);
                if (fov > aim.fovRadius) continue;

                consider({ player.address, projected, distance, player.health, fov });
            }
        }

        if (wantBots) {
            for (const auto& machine : frame.npcs) {
                if (machine.isDead) continue;

                const float distance = DistanceMeters(machine.position, frame.localPlayer.position);
                if (distance > aim.maxDistance) continue;

                const Vector3 world = ResolveNpcAimPoint(machine, aim, frame.camera,
                                                         context.screen,
                                                         static_cast<int>(aim.bone));
                ImVec2 projected;
                if (!WorldToScreen(world, frame.camera, context.screen, projected)) continue;

                const float fov = std::hypot(projected.x - center.x, projected.y - center.y);
                if (fov > aim.fovRadius) continue;

                consider({ machine.address, projected, distance, 100.0f, fov });
            }
        }
    }

    // ---- aim ---------------------------------------------------------------
    if (foundBest) {
        Candidate chosen = foundBest ? best : current;
        if (foundCurrent && switchTimer_ > 0.0f) {
            chosen = current; // hold the current target through the switch delay
        }

        if (chosen.address != lastTarget_) {
            lastTarget_    = chosen.address;
            aimTime_       = 0.0f;
            reactionTimer_ = 0.0f;
            switchTimer_   = aim.switchDelay;
        }

        hasTarget_     = true;
        targetAddress_ = chosen.address;
        targetPoint_   = chosen.screen;

        const bool wantAim = aim.enabled && !context.battleMode &&
                             (aim.alwaysOn || context.aimKeyDown);

        if (wantAim) {
            reactionTimer_ += dt;

            if (reactionTimer_ >= aim.reactionDelay) {
                aimTime_ += dt;

                if (aimTime_ > aim.maxAimTime) {
                    lastTarget_ = 0;
                    hasTarget_ = false;
                    switchTimer_ = aim.switchDelay;
                } else {
                    bool allowed = true;
                    if (aim.safeMode) {
                        const float interval = 1.0f / std::max(aim.safeModeHz, 1.0f);
                        if (safeModeTimer_ < interval) allowed = false;
                        else safeModeTimer_ = 0.0f;
                    }

                    if (allowed) {
                        float dx = chosen.screen.x - center.x;
                        float dy = chosen.screen.y - center.y;
                        const float length = std::sqrt(dx * dx + dy * dy);

                        if (length > aim.deadzone) {
                            const float noise = aim.humanization * aim.realism * 0.1f * length;
                            dx += (Rand01() - 0.5f) * 2.0f * noise;
                            dy += (Rand01() - 0.5f) * 2.0f * noise;

                            if (aim.overshoot > 0.0f && Rand01() < 0.15f * aim.overshoot) {
                                dx *= 1.0f + aim.overshoot;
                                dy *= 1.0f + aim.overshoot;
                            }

                            const float alpha = std::min(
                                1.0f, dt * 10.0f / std::max(aim.smoothness, 0.01f));
                            dx *= alpha;
                            dy *= alpha;

                            if (aim.safeMode && aim.safeModeJitter > 0.0f) {
                                dx += (Rand01() - 0.5f) * 2.0f * aim.safeModeJitter * 10.0f;
                                dy += (Rand01() - 0.5f) * 2.0f * aim.safeModeJitter * 10.0f;
                            }

                            const int moveX = static_cast<int>(std::lround(dx * aim.sensitivity));
                            const int moveY = static_cast<int>(std::lround(dy * aim.sensitivity));

                            if (moveX != 0 || moveY != 0) {
                                if (aim.output == OutputMode::Makcu && mouse && mouse->IsConnected()) {
                                    mouse->Move(moveX, moveY);
                                } else if (aim.output == OutputMode::Simulated && logTimer_ > 0.5f) {
                                    logTimer_ = 0.0f;
                                    std::cout << "[AIM] simulated move " << moveX << ","
                                              << moveY << "\n";
                                }
                            }
                        }
                    }
                }
            }
        } else {
            reactionTimer_ = 0.0f;
            aimTime_ = 0.0f;
        }
    } else {
        lastTarget_ = 0;
        aimTime_ = 0.0f;
        reactionTimer_ = 0.0f;
    }

    // ---- triggerbot --------------------------------------------------------
    if (trigger.enabled && context.triggerKeyDown && triggerCooldown_ <= 0.0f) {
        if (CrosshairOnTarget(frame, trigger, context.screen)) {
            triggerTimer_ += dt;

            if (triggerTimer_ >= trigger.reactionTime) {
                if (aim.output == OutputMode::Makcu && mouse && mouse->IsConnected()) {
                    mouse->Click(1);
                } else if (aim.output == OutputMode::Simulated && logTimer_ > 0.5f) {
                    logTimer_ = 0.0f;
                    std::cout << "[TRIGGER] simulated click\n";
                }
                triggerTimer_ = 0.0f;
                triggerCooldown_ = 0.15f;
            }
        } else {
            triggerTimer_ = 0.0f;
        }
    } else {
        triggerTimer_ = 0.0f;
    }
}

bool Aimbot::CrosshairOnTarget(const FrameData& frame, const TriggerSettings& trigger,
                               const ImVec2& screen) const {
    const ImVec2 center(screen.x * 0.5f, screen.y * 0.5f);

    const auto inside = [&](const Vector3& headWorld, const Vector3& feetWorld) {
        ImVec2 head;
        ImVec2 feet;
        if (!WorldToScreen(headWorld, frame.camera, screen, head)) return false;
        if (!WorldToScreen(feetWorld, frame.camera, screen, feet)) return false;

        const float height = feet.y - head.y;
        if (height < 4.0f) return false;

        const float width = height * 0.45f;
        const ImVec2 min(head.x - width * 0.5f, head.y);
        const ImVec2 max(head.x + width * 0.5f, feet.y);

        if (center.x < min.x || center.x > max.x) return false;
        if (center.y < min.y || center.y > max.y) return false;

        const float relative = (center.y - min.y) / (max.y - min.y);

        if (trigger.hitHead && relative <= 0.20f) return true;
        if (trigger.hitChest && relative > 0.20f && relative <= 0.50f) return true;
        if (trigger.hitPelvis && relative > 0.50f && relative <= 0.65f) return true;
        if (trigger.hitArms && relative > 0.20f && relative <= 0.55f) return true;
        if (trigger.hitLegs && relative > 0.65f) return true;

        return false;
    };

    for (const auto& player : frame.players) {
        if (player.isLocal || player.isDead || player.isCorpse) continue;

        const float distance = DistanceMeters(player.position, frame.localPlayer.position);
        if (distance > trigger.maxDistance) continue;

        Vector3 head = { player.position.x, player.position.y, player.position.z + 80.0f };
        Vector3 feet = { player.position.x, player.position.y, player.position.z - 86.0f };

        if (player.hasBones) {
            const Vector3& boneHead = player.bones[static_cast<size_t>(BoneSlot::Head)];
            const Vector3& boneFoot = player.bones[static_cast<size_t>(BoneSlot::LeftFoot)];
            if (!boneHead.IsZero()) head = boneHead;
            if (!boneFoot.IsZero()) feet = boneFoot;
        }

        if (inside(head, feet)) return true;
    }

    for (const auto& machine : frame.npcs) {
        if (machine.isDead) continue;

        const float distance = DistanceMeters(machine.position, frame.localPlayer.position);
        if (distance > trigger.maxDistance) continue;

        const Vector3 head = { machine.position.x, machine.position.y, machine.position.z + 110.0f };
        const Vector3 feet = { machine.position.x, machine.position.y, machine.position.z - 40.0f };

        if (inside(head, feet)) return true;
    }

    return false;
}
