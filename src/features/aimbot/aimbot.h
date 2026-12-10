#pragma once
#include <cstdint>

#include <imgui.h>

#include "../../core/frame_data.h"
#include "../../core/makcu.h"
#include "../../core/settings.h"

struct AimContext {
    const FrameData*       frame   = nullptr;
    const AimSettings*     aim     = nullptr;
    const TriggerSettings* trigger = nullptr;
    ImVec2 screen{};
    float  dt = 0.0f;
    bool   aimKeyDown = false;
    bool   triggerKeyDown = false;
    bool   battleMode = false;
};

// Target selection, smoothing/humanisation and the triggerbot. Mouse output
// goes through a MakcuClient; in Simulated mode it only logs.
class Aimbot {
public:
    void Update(const AimContext& context, MakcuClient* mouse);

    bool     HasTarget() const { return hasTarget_; }
    ImVec2   TargetPoint() const { return targetPoint_; }
    uint64_t TargetAddress() const { return targetAddress_; }

private:
    struct Candidate {
        uint64_t address  = 0;
        ImVec2   screen{};
        float    distance = 0.0f;
        float    health   = 0.0f;
        float    fov      = 0.0f;
    };

    Vector3 ResolvePlayerAimPoint(const PlayerData& player, const AimSettings& aim,
                                  const CameraData& camera, const ImVec2& screen,
                                  int boneIndex) const;
    Vector3 ResolveNpcAimPoint(const NPCData& machine, const AimSettings& aim,
                               const CameraData& camera, const ImVec2& screen,
                               int boneIndex) const;

    bool Better(const Candidate& a, const Candidate& b, AimPriority priority) const;
    bool CrosshairOnTarget(const FrameData& frame, const TriggerSettings& trigger,
                           const ImVec2& screen) const;

    float Rand01() const;

    bool     hasTarget_    = false;
    ImVec2   targetPoint_{};
    uint64_t targetAddress_ = 0;
    uint64_t lastTarget_    = 0;
    float    aimTime_       = 0.0f;
    float    switchTimer_   = 0.0f;
    float    reactionTimer_ = 0.0f;
    float    triggerTimer_  = 0.0f;
    float    triggerCooldown_ = 0.0f;
    float    safeModeTimer_ = 0.0f;
    float    logTimer_      = 0.0f;
    int      randomBone_    = 0;
    mutable uint32_t rng_   = 0x9E3779B9u;
};
