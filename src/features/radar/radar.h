#pragma once
#include <cstdint>
#include <deque>
#include <unordered_map>

#include <imgui.h>

#include "../../core/frame_data.h"
#include "../../core/settings.h"

// Per-overlay radar state (rotation smoothing + entity trails).
struct RadarView {
    float displayedYaw = 0.0f;
    bool  initialised  = false;

    std::unordered_map<uint64_t, std::deque<ImVec2>> trails;
};

// Draws the radar widget and handles header dragging. Must be called between
// ImGui::NewFrame() and ImGui::Render().
void DrawRadar(ImDrawList* draw, const ImVec2& screenSize, const FrameData& frame,
               RadarSettings& radar, const ColorSettings& colors, RadarView& view);

// Console fallback used when the overlay is not running.
void PrintRadarToConsole(const FrameData& frame);
