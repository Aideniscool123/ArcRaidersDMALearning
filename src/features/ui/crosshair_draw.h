#pragma once
#include <imgui.h>

#include "../../core/settings.h"

// Draws the configured crosshair into any draw list. Shared by the overlay
// (real crosshair) and the Misc tab (live preview) so they can never diverge.
inline void DrawCrosshairShape(ImDrawList* draw, const ImVec2& center,
                               const MiscSettings& m, ImU32 color) {
    if (m.crosshair == CrosshairStyle::Off) return;

    const float size      = m.crosshairSize;
    const float gap       = m.crosshairGap;
    const float thickness = m.crosshairThickness;

    const bool wantCross  = m.crosshair == CrosshairStyle::Cross ||
                            m.crosshair == CrosshairStyle::CrossDot;
    const bool wantDot    = m.crosshair == CrosshairStyle::Dot ||
                            m.crosshair == CrosshairStyle::CrossDot;
    const bool wantCircle = m.crosshair == CrosshairStyle::Circle;

    if (wantCross) {
        draw->AddLine(ImVec2(center.x - gap - size, center.y),
                      ImVec2(center.x - gap, center.y), color, thickness);
        draw->AddLine(ImVec2(center.x + gap, center.y),
                      ImVec2(center.x + gap + size, center.y), color, thickness);
        draw->AddLine(ImVec2(center.x, center.y - gap - size),
                      ImVec2(center.x, center.y - gap), color, thickness);
        draw->AddLine(ImVec2(center.x, center.y + gap),
                      ImVec2(center.x, center.y + gap + size), color, thickness);
    }

    if (wantCircle) {
        draw->AddCircle(center, size, color, 0, thickness);
    }

    if (wantDot) {
        draw->AddCircleFilled(center, thickness < 1.0f ? 1.0f : thickness, color);
    }
}
