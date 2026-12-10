#pragma once
#include <string>
#include <vector>

#include <imgui.h>

#include "../../core/frame_data.h"
#include "../../core/settings.h"

struct WarningEntry {
    std::string text;
    Rgba        color;
    float       timeLeft = 0.0f;
};

struct WarningState {
    std::vector<WarningEntry> entries;

    float audioAngle    = 0.0f; // radians, 0 = straight ahead
    bool  audioValid    = false;
    float audioTimeLeft = 0.0f;

    // Edge detection so an alert fires once per event, not every frame.
    bool wasNearby   = false;
    bool wasAiming   = false;
    bool wasBehind   = false;
    bool wasMultiple = false;
    bool wasLowHealth = false;
};

void UpdateWarnings(WarningState& state, const FrameData& frame,
                    const WarningSettings& settings, float dt);

void DrawWarnings(ImDrawList* draw, const ImVec2& screen, const WarningState& state,
                  const WarningSettings& settings, const ColorSettings& colors);
