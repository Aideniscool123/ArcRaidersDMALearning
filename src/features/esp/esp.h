#pragma once
#include <vector>

#include <imgui.h>

#include "../../core/frame_data.h"
#include "../../core/settings.h"

// Tracks text rectangles already drawn this frame so overlapping labels can be
// skipped instead of piling up in dense scenes.
class LabelBudget {
public:
    void Clear() { rects_.clear(); }
    bool TryClaim(const ImVec2& min, const ImVec2& max);

private:
    std::vector<ImVec4> rects_; // x, y, maxX, maxY
};

// Projects a world position into overlay pixels. Returns false when the point
// is behind the camera or the camera is not valid.
bool WorldToScreen(const Vector3& world, const CameraData& camera,
                   const ImVec2& screenSize, ImVec2& out);

// Draws every player in the frame according to the ESP settings.
void DrawPlayerEsp(ImDrawList* draw, const ImVec2& screenSize, const FrameData& frame,
                   const EspSettings& esp, const ColorSettings& colors,
                   LabelBudget* labels = nullptr);

// Draws ARC machines: diamond markers, names, distance and destroyed state.
void DrawNpcEsp(ImDrawList* draw, const ImVec2& screenSize, const FrameData& frame,
                const NpcEspSettings& npc, const ColorSettings& colors,
                LabelBudget* labels = nullptr);

// Draws containers and loose items, honouring the name filters and combat mode.
void DrawLootEsp(ImDrawList* draw, const ImVec2& screenSize, const FrameData& frame,
                 const LootEspSettings& loot, const ColorSettings& colors,
                 LabelBudget* labels = nullptr);
