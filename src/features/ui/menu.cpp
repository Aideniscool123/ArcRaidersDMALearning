#include "menu.h"

#include <imgui.h>

#include <algorithm>
#include <cfloat>
#include <cstring>
#include <string>
#include <vector>

#include "crosshair_draw.h"
#include "../../core/frame_data.h"

namespace {

enum class Page {
    Home = 0,
    Visuals,
    Npcs,
    Loot,
    Aimbot,
    Warnings,
    Misc,
    Colors,
    WebRadar,
    Settings,
};

const char* kPageNames[] = {
    "Home", "Visuals", "NPCs", "Loot", "Aimbot", "Warnings",
    "Misc", "Colors", "Web Radar", "Settings",
};

const char* kPageSubtitles[] = {
    "session overview", "radar & player esp", "arc machine esp", "containers & items",
    "targeting & humanization", "alerts & safety", "overlay & crosshair",
    "interface, entities & warnings", "browser radar endpoint", "profiles & hotkeys",
};

float Clamp01(float value) {
    if (value < 0.0f) return 0.0f;
    if (value > 1.0f) return 1.0f;
    return value;
}

ImVec4 ToVec4(const Rgba& c) {
    return ImVec4(c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, c.a / 255.0f);
}

ImU32 ToImU32(const Rgba& c) {
    return IM_COL32(c.r, c.g, c.b, c.a);
}

ImVec4 Scale(const Rgba& c, float factor, float alpha = -1.0f) {
    return ImVec4(Clamp01(c.r / 255.0f * factor),
                  Clamp01(c.g / 255.0f * factor),
                  Clamp01(c.b / 255.0f * factor),
                  alpha < 0.0f ? c.a / 255.0f : alpha);
}

// ImGui edits floats; settings store 0-255 ints.
bool ColorEdit(const char* label, Rgba& color) {
    float values[4] = {
        color.r / 255.0f, color.g / 255.0f, color.b / 255.0f, color.a / 255.0f,
    };

    const ImGuiColorEditFlags flags =
        ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_DisplayHex;

    if (!ImGui::ColorEdit4(label, values, flags)) return false;

    const auto toByte = [](float v) {
        const int scaled = static_cast<int>(v * 255.0f + 0.5f);
        return scaled < 0 ? 0 : (scaled > 255 ? 255 : scaled);
    };

    color.r = toByte(values[0]);
    color.g = toByte(values[1]);
    color.b = toByte(values[2]);
    color.a = toByte(values[3]);
    return true;
}

void ApplyTheme(const ColorSettings& c) {
    ImGuiStyle& style = ImGui::GetStyle();

    style.WindowRounding    = 8.0f;
    style.ChildRounding     = 6.0f;
    style.FrameRounding     = 5.0f;
    style.PopupRounding     = 5.0f;
    style.ScrollbarRounding = 5.0f;
    style.GrabRounding      = 4.0f;
    style.TabRounding       = 5.0f;
    style.WindowBorderSize  = 1.0f;
    style.ChildBorderSize   = 1.0f;
    style.FrameBorderSize   = 0.0f;
    style.WindowPadding     = ImVec2(12.0f, 12.0f);
    style.FramePadding      = ImVec2(9.0f, 5.0f);
    style.ItemSpacing       = ImVec2(10.0f, 8.0f);
    style.ItemInnerSpacing  = ImVec2(8.0f, 6.0f);
    style.ScrollbarSize     = 12.0f;
    style.GrabMinSize       = 10.0f;

    ImVec4* colors = style.Colors;
    colors[ImGuiCol_Text]                 = ToVec4(c.textPrimary);
    colors[ImGuiCol_TextDisabled]         = ToVec4(c.textSecondary);
    colors[ImGuiCol_WindowBg]             = ToVec4(c.background);
    colors[ImGuiCol_ChildBg]              = ToVec4(c.content);
    colors[ImGuiCol_PopupBg]              = ToVec4(c.sidebar);
    colors[ImGuiCol_Border]               = ToVec4(c.border);
    colors[ImGuiCol_BorderShadow]         = ImVec4(0, 0, 0, 0);
    colors[ImGuiCol_FrameBg]              = ToVec4(c.header);
    colors[ImGuiCol_FrameBgHovered]       = Scale(c.accent, 0.35f, 0.55f);
    colors[ImGuiCol_FrameBgActive]        = Scale(c.accent, 0.55f, 0.75f);
    colors[ImGuiCol_TitleBg]              = ToVec4(c.header);
    colors[ImGuiCol_TitleBgActive]        = ToVec4(c.header);
    colors[ImGuiCol_MenuBarBg]            = ToVec4(c.header);
    colors[ImGuiCol_ScrollbarBg]          = ImVec4(0, 0, 0, 0.15f);
    colors[ImGuiCol_ScrollbarGrab]        = ToVec4(c.border);
    colors[ImGuiCol_ScrollbarGrabHovered] = ToVec4(c.accent);
    colors[ImGuiCol_ScrollbarGrabActive]  = ToVec4(c.accent);
    colors[ImGuiCol_CheckMark]            = ToVec4(c.accent);
    colors[ImGuiCol_SliderGrab]           = ToVec4(c.accent);
    colors[ImGuiCol_SliderGrabActive]     = Scale(c.accent, 1.25f);
    colors[ImGuiCol_Button]               = ToVec4(c.header);
    colors[ImGuiCol_ButtonHovered]        = Scale(c.accent, 0.55f, 0.85f);
    colors[ImGuiCol_ButtonActive]         = ToVec4(c.accent);
    colors[ImGuiCol_Header]               = Scale(c.accent, 0.45f, 0.75f);
    colors[ImGuiCol_HeaderHovered]        = Scale(c.accent, 0.60f, 0.85f);
    colors[ImGuiCol_HeaderActive]         = ToVec4(c.accent);
    colors[ImGuiCol_Separator]            = ToVec4(c.border);
    colors[ImGuiCol_SeparatorHovered]     = ToVec4(c.accent);
    colors[ImGuiCol_SeparatorActive]      = ToVec4(c.accent);
    colors[ImGuiCol_Tab]                  = ToVec4(c.header);
    colors[ImGuiCol_TabHovered]           = Scale(c.accent, 0.55f, 0.85f);
    colors[ImGuiCol_TabSelected]          = ToVec4(c.tabActive);
    colors[ImGuiCol_TabDimmed]            = ToVec4(c.header);
    colors[ImGuiCol_TabDimmedSelected]    = ToVec4(c.tabInactive);
    colors[ImGuiCol_PlotHistogram]        = ToVec4(c.accent);
    colors[ImGuiCol_TextLink]             = ToVec4(c.accent);
}

// ---------------------------------------------------------------------------
// Small building blocks
// ---------------------------------------------------------------------------

void SectionHeader(const char* text) {
    ImGui::Spacing();
    ImGui::TextDisabled("%s", text);
    ImGui::Separator();
    ImGui::Spacing();
}

// Rounded, tinted label used for phases and states.
void Badge(const char* text, const Rgba& color) {
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 start = ImGui::GetCursorScreenPos();
    const ImVec2 textSize = ImGui::CalcTextSize(text);
    const float padX = 7.0f;
    const float padY = 3.0f;

    const ImVec2 min = start;
    const ImVec2 max(start.x + textSize.x + padX * 2.0f, start.y + textSize.y + padY * 2.0f);

    const Rgba tinted{ color.r, color.g, color.b, 46 };
    draw->AddRectFilled(min, max, ToImU32(tinted), 4.0f);
    draw->AddRect(min, max, IM_COL32(color.r, color.g, color.b, 110), 4.0f);
    draw->AddText(ImVec2(min.x + padX, min.y + padY),
                  IM_COL32(color.r, color.g, color.b, 255), text);

    ImGui::Dummy(ImVec2(max.x - min.x, max.y - min.y));
}

void StatusDot(const Rgba& color) {
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float lineHeight = ImGui::GetTextLineHeight();
    draw->AddCircleFilled(ImVec2(p.x + 5.0f, p.y + lineHeight * 0.5f), 3.5f, ToImU32(color));
    ImGui::Dummy(ImVec2(16.0f, lineHeight));
}

// Sidebar entry with an accent bar and optional trailing badge.
bool NavItem(const char* label, bool selected, const char* badge, const Rgba& accent,
             const Rgba& text) {
    ImGui::PushID(label);

    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 start = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x > 0.0f
                            ? ImGui::GetContentRegionAvail().x
                            : 150.0f;
    const float height = 34.0f;

    if (selected) {
        draw->AddRectFilled(start, ImVec2(start.x + width, start.y + height),
                            ImGui::GetColorU32(ImGuiCol_Header), 5.0f);
        draw->AddRectFilled(ImVec2(start.x + 4.0f, start.y + 8.0f),
                            ImVec2(start.x + 7.0f, start.y + height - 8.0f),
                            ToImU32(accent), 2.0f);
    }

    const bool clicked = ImGui::Selectable("##nav", selected, 0, ImVec2(width, height));

    const float textY = start.y + (height - ImGui::GetTextLineHeight()) * 0.5f;
    const Rgba& labelColor = selected ? accent : text;
    draw->AddText(ImVec2(start.x + 16.0f, textY), ToImU32(labelColor), label);

    if (badge) {
        const ImVec2 badgeSize = ImGui::CalcTextSize(badge);
        draw->AddText(ImVec2(start.x + width - badgeSize.x - 12.0f, textY),
                      ToImU32(text), badge);
    }

    ImGui::PopID();
    return clicked;
}

void BeginCard(const char* id) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::GetStyleColorVec4(ImGuiCol_FrameBg));
    ImGui::BeginChild(id, ImVec2(0.0f, 0.0f),
                      ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY);
}

void EndCard() {
    ImGui::EndChild();
    ImGui::PopStyleColor();
}

void HotkeyRow(const char* label, int& key, MenuContext& context, const Rgba& keyColor) {
    ImGui::TextUnformatted(label);
    ImGui::SameLine(200.0f);

    ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(keyColor));
    ImGui::TextUnformatted(KeyName(key));
    ImGui::PopStyleColor();

    ImGui::SameLine(330.0f);
    ImGui::PushID(label);
    if (ImGui::Button("Bind", ImVec2(64.0f, 0.0f))) {
        context.captureHotkey = &key;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Click, then press the key you want to use.");
    }
    ImGui::PopID();
}

// ---------------------------------------------------------------------------
// Pages
// ---------------------------------------------------------------------------

void DrawSessionCard(const MenuContext& context) {
    const Settings& s = *context.settings;

    BeginCard("##session");

    ImGui::TextDisabled("SESSION");
    ImGui::Spacing();

    StatusDot(context.dmaReady ? s.colors.ok : s.colors.warningMedium);
    ImGui::SameLine();
    ImGui::TextUnformatted("DMA link");
    ImGui::SameLine(200.0f);
    if (context.dmaReady) {
        ImGui::TextColored(ImVec4(0.42f, 0.86f, 0.52f, 1.0f), "connected");
    } else {
        ImGui::TextColored(ToVec4(s.colors.warningMedium), "not initialised");
    }

    StatusDot(s.colors.accent);
    ImGui::SameLine();
    ImGui::TextUnformatted("Profile");
    ImGui::SameLine(200.0f);
    ImGui::TextUnformatted(s.profileName.c_str());

    StatusDot(s.battleMode ? s.colors.warningCritical : s.colors.textSecondary);
    ImGui::SameLine();
    ImGui::TextUnformatted("Battle mode");
    ImGui::SameLine(200.0f);
    if (s.battleMode) {
        ImGui::TextColored(ToVec4(s.colors.warningCritical), "combat held");
    } else {
        ImGui::TextDisabled("off");
    }

    StatusDot(s.colors.ok);
    ImGui::SameLine();
    ImGui::TextUnformatted("Overlay");
    ImGui::SameLine(200.0f);
    ImGui::TextDisabled("fullscreen / black keyout");

    StatusDot(context.makcuConnected ? s.colors.ok : s.colors.textSecondary);
    ImGui::SameLine();
    ImGui::TextUnformatted("MAKCU");
    ImGui::SameLine(200.0f);
    if (context.makcuConnected) {
        ImGui::TextColored(ImVec4(0.42f, 0.86f, 0.52f, 1.0f), "connected");
    } else {
        ImGui::TextDisabled("not connected");
    }

    EndCard();
    ImGui::Spacing();
}

void DrawHotkeysCard(const Settings& s) {
    BeginCard("##hotkeys");

    ImGui::TextDisabled("HOTKEYS");
    ImGui::Spacing();

    const auto row = [&](const char* label, int key, const Rgba& color) {
        ImGui::TextUnformatted(label);
        ImGui::SameLine(200.0f);
        ImGui::TextColored(ToVec4(color), "%s", KeyName(key));
    };

    row("Menu", s.hotkeys.menu, s.colors.textPrimary);
    row("Aimbot", s.hotkeys.aimbot, s.colors.textPrimary);
    row("Battle mode", s.hotkeys.battleMode, s.colors.textPrimary);
    row("Key doors", s.hotkeys.keyDoors, s.colors.textPrimary);
    row("Emergency disable", s.hotkeys.emergency, s.colors.warningCritical);

    ImGui::Spacing();
    ImGui::TextDisabled("Rebind these in Settings.");
    EndCard();
    ImGui::Spacing();
}

void DrawPhaseCard(const Settings& s) {
    BeginCard("##phases");

    ImGui::TextDisabled("PHASE STATUS");
    ImGui::Spacing();

    struct PhaseRow {
        const char* name;
        const char* state;
        bool        done;
        bool        current;
    };

    const PhaseRow rows[] = {
        { "Phase 1 - SDK, offsets, local player", "complete", true,  false },
        { "Phase 2 - UI layer & Fuser overlay",   "complete", true,  false },
        { "Phase 3 - radar & player ESP",         "complete", true,  false },
        { "Phase 4 - NPC, loot & container ESP",  "complete", true,  false },
        { "Phase 5 - MAKCU aimbot & triggerbot",  "complete", true,  false },
        { "Phase 6 - warnings & safe mode",       "complete", true,  false },
    };

    for (const auto& row : rows) {
        const Rgba& dotColor = row.done ? s.colors.ok : s.colors.textSecondary;
        StatusDot(dotColor);
        ImGui::SameLine();
        if (row.current) {
            ImGui::TextColored(ToVec4(s.colors.accent), "%s", row.name);
        } else if (row.done) {
            ImGui::TextUnformatted(row.name);
        } else {
            ImGui::TextDisabled("%s", row.name);
        }
        ImGui::SameLine(400.0f);
        ImGui::TextDisabled("%s", row.state);
    }

    EndCard();
}

void DrawHomePage(MenuContext& context) {
    DrawSessionCard(context);
    DrawHotkeysCard(*context.settings);
    DrawPhaseCard(*context.settings);
}

void DrawVisualsPage(Settings& s) {
    SectionHeader("RADAR");

    ImGui::Checkbox("Enable radar", &s.radar.enabled);
    ImGui::SameLine(220.0f);
    ImGui::TextDisabled("drag the header to reposition");

    ImGui::BeginDisabled(!s.radar.enabled);

    ImGui::SetNextItemWidth(200.0f);
    ImGui::SliderFloat("Size", &s.radar.size, 120.0f, 700.0f, "%.0f px");
    ImGui::SetNextItemWidth(200.0f);
    ImGui::SliderFloat("Zoom", &s.radar.zoom, 0.25f, 5.0f, "%.2fx");
    ImGui::SetNextItemWidth(200.0f);
    ImGui::SliderFloat("Range", &s.radar.rangeMeters, 25.0f, 1000.0f, "%.0f m");
    ImGui::SetNextItemWidth(200.0f);
    ImGui::SliderFloat("Marker size", &s.radar.markerSize, 2.0f, 16.0f, "%.0f px");

    ImGui::Spacing();
    ImGui::Checkbox("Header", &s.radar.showHeader);
    ImGui::SameLine(180.0f);
    ImGui::Checkbox("Border", &s.radar.showBorder);
    ImGui::Checkbox("Background", &s.radar.showBackground);
    ImGui::SameLine(180.0f);
    ImGui::Checkbox("Cardinal lines", &s.radar.showCardinals);
    ImGui::Checkbox("Smooth rotation", &s.radar.smoothRotation);
    ImGui::SameLine(180.0f);
    ImGui::Checkbox("Distance labels", &s.radar.showDistance);
    ImGui::Checkbox("Draggable header", &s.radar.draggableHeader);

    ImGui::Spacing();
    ImGui::Checkbox("Draw enemies", &s.radar.drawEnemies);
    ImGui::SameLine(180.0f);
    ImGui::Checkbox("Draw allies", &s.radar.drawAllies);

    ImGui::Spacing();
    ColorEdit("Radar outline", s.radar.outline);
    ColorEdit("Radar background", s.radar.background);

    ImGui::EndDisabled();

    SectionHeader("PLAYER ESP");

    ImGui::Checkbox("Enable ESP", &s.esp.enabled);
    ImGui::SameLine(220.0f);
    ImGui::TextDisabled("needs camera offsets (see --dump)");

    ImGui::BeginDisabled(!s.esp.enabled);

    ImGui::SeparatorText("Boxes");
    ImGui::Checkbox("Box", &s.esp.drawBox);
    ImGui::SameLine(180.0f);
    ImGui::Checkbox("Corner box", &s.esp.cornerBox);
    ImGui::Checkbox("3D box", &s.esp.box3d);
    ImGui::SameLine(180.0f);
    ImGui::Checkbox("Fill", &s.esp.fillBox);
    ImGui::Checkbox("Gradient fill", &s.esp.gradientFill);

    ImGui::SeparatorText("Skeleton & head");
    ImGui::Checkbox("Skeleton", &s.esp.skeleton);
    ImGui::SameLine(180.0f);
    ImGui::Checkbox("Head circle", &s.esp.headCircle);
    ImGui::Checkbox("Head dot", &s.esp.headDot);

    ImGui::SeparatorText("Info");
    ImGui::Checkbox("Names", &s.esp.names);
    ImGui::SameLine(180.0f);
    ImGui::Checkbox("Distance", &s.esp.distance);
    ImGui::Checkbox("Health bar", &s.esp.healthBar);
    ImGui::SameLine(180.0f);
    ImGui::Checkbox("Gradient", &s.esp.healthGradient);
    ImGui::Checkbox("Shield bar", &s.esp.shieldBar);

    ImGui::SeparatorText("Indicators");
    ImGui::Checkbox("Snaplines", &s.esp.snaplines);
    ImGui::SameLine(180.0f);
    ImGui::SetNextItemWidth(120.0f);
    ImGui::SliderFloat("Thickness", &s.esp.snaplineThickness, 1.0f, 6.0f, "%.0f px");

    ImGui::SetNextItemWidth(140.0f);
    int origin = static_cast<int>(s.esp.snaplineOrigin);
    if (ImGui::Combo("Origin", &origin, "Bottom\0Center\0Top\0")) {
        s.esp.snaplineOrigin = static_cast<SnaplineOrigin>(origin);
    }
    ImGui::SameLine(180.0f);
    ImGui::Checkbox("Entity colour", &s.esp.snaplineUseEntityColor);

    ImGui::BeginDisabled(s.esp.snaplineUseEntityColor);
    ColorEdit("Snapline colour", s.esp.snaplineColor);
    ImGui::EndDisabled();

    ImGui::Checkbox("View line", &s.esp.viewLine);
    ImGui::SameLine(180.0f);
    ImGui::Checkbox("Line to enemy", &s.esp.lineToEnemy);
    ImGui::Checkbox("Direction indicator", &s.esp.directionIndicator);

    ImGui::SeparatorText("Filters");
    ImGui::SetNextItemWidth(200.0f);
    ImGui::SliderFloat("Max distance", &s.esp.maxDistance, 25.0f, 1000.0f, "%.0f m");
    ImGui::Checkbox("Teammates", &s.esp.drawTeammates);
    ImGui::SameLine(180.0f);
    ImGui::Checkbox("Enemies", &s.esp.drawEnemies);
    ImGui::Checkbox("Downed", &s.esp.showDowned);
    ImGui::SameLine(180.0f);
    ImGui::Checkbox("Corpses", &s.esp.showCorpses);

    ImGui::Checkbox("Distance fade", &s.esp.distanceFade);
    ImGui::SameLine(180.0f);
    ImGui::SetNextItemWidth(120.0f);
    ImGui::SliderFloat("Fade start", &s.esp.fadeStart, 0.1f, 0.9f, "%.2f");

    ImGui::BeginDisabled();
    bool visibleOnly = s.esp.visibleOnly;
    ImGui::Checkbox("Visible only", &visibleOnly);
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
        ImGui::SetTooltip("Needs an occlusion/visibility pass, which lands with the\n"
                          "NPC & loot work in phase 4.");
    }

    ImGui::EndDisabled();

    ImGui::Spacing();
    ImGui::TextDisabled("ESP only renders once the camera offsets are mapped; the radar works now.");
}

void DrawNpcsPage(Settings& s) {
    SectionHeader("ARC / NPC ESP");

    ImGui::Checkbox("Enable NPC ESP", &s.npc.enabled);
    ImGui::SameLine(220.0f);
    ImGui::TextDisabled("27 current ARC machines");

    ImGui::BeginDisabled(!s.npc.enabled);

    ImGui::SetNextItemWidth(200.0f);
    ImGui::SliderFloat("Max distance", &s.npc.maxDistance, 25.0f, 1000.0f, "%.0f m");
    ImGui::SetNextItemWidth(200.0f);
    ImGui::SliderFloat("Transparency", &s.npc.transparency, 0.0f, 1.0f, "%.2f");

    ImGui::Checkbox("Names", &s.npc.names);
    ImGui::SameLine(180.0f);
    ImGui::Checkbox("Distance", &s.npc.distance);
    ImGui::Checkbox("Diamond indicator", &s.npc.diamond);
    ImGui::SameLine(180.0f);
    ImGui::Checkbox("Destroyed bots", &s.npc.showDestroyed);

    ImGui::SeparatorText("Targets");
    if (ImGui::Button("Enable all", ImVec2(110.0f, 0.0f))) {
        s.npc.types.fill(true);
    }
    ImGui::SameLine();
    if (ImGui::Button("Disable all", ImVec2(110.0f, 0.0f))) {
        s.npc.types.fill(false);
    }

    for (int cls = static_cast<int>(ArcClass::FlyingSmall);
         cls < static_cast<int>(ArcClass::Count); ++cls) {
        ImGui::SeparatorText(ToString(static_cast<ArcClass>(cls)));

        std::vector<int> indices;
        for (int i = 1; i < static_cast<int>(ArcBotType::Count); ++i) {
            const ArcBotType type = static_cast<ArcBotType>(i);
            if (ClassOf(type) == static_cast<ArcClass>(cls)) {
                indices.push_back(i);
            }
        }

        for (size_t k = 0; k < indices.size(); ++k) {
            const int i = indices[k];
            ImGui::PushID(i);
            ImGui::Checkbox(kArcBotNames[i], &s.npc.types[static_cast<size_t>(i)]);
            ImGui::PopID();

            if (k % 2 == 0 && k + 1 < indices.size()) {
                ImGui::SameLine(190.0f);
            }
        }
    }

    ImGui::EndDisabled();

    ImGui::Spacing();
    ImGui::TextDisabled("Rendering is in place; in-game reading needs the UObject::Class and");
    ImGui::TextDisabled("FName pool offsets. Use --demo to preview the markers.");
}

void DrawLootPage(Settings& s) {
    SectionHeader("LOOT & CONTAINERS");

    ImGui::Checkbox("Enable loot ESP", &s.loot.enabled);
    ImGui::SameLine(220.0f);
    ImGui::TextDisabled("85 container types");

    ImGui::BeginDisabled(!s.loot.enabled);

    ImGui::SetNextItemWidth(200.0f);
    ImGui::SliderFloat("Max distance", &s.loot.maxDistance, 25.0f, 1000.0f, "%.0f m");
    ImGui::SetNextItemWidth(200.0f);
    ImGui::SliderFloat("Combat radius", &s.loot.combatRadius, 5.0f, 200.0f, "%.0f m");

    ImGui::Checkbox("Names", &s.loot.names);
    ImGui::SameLine(180.0f);
    ImGui::Checkbox("Distance", &s.loot.showDistance);
    ImGui::Checkbox("Stack count", &s.loot.showCount);
    ImGui::SameLine(180.0f);
    ImGui::Checkbox("Combat mode", &s.loot.combatMode);
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Only draw loot inside the combat radius.");
    }
    ImGui::Checkbox("Containers", &s.loot.containers);
    ImGui::SameLine(180.0f);
    ImGui::Checkbox("Dropped items", &s.loot.droppedItems);
    ImGui::Checkbox("Dead bodies & husks", &s.loot.corpses);

    // ---- filters -----------------------------------------------------------
    ImGui::SeparatorText("Name filters");

    static char filterBuffer[64] = { 0 };
    static std::string lastFilter;
    if (lastFilter != s.loot.nameFilter) {
        std::strncpy(filterBuffer, s.loot.nameFilter.c_str(), sizeof(filterBuffer) - 1);
        filterBuffer[sizeof(filterBuffer) - 1] = '\0';
        lastFilter = s.loot.nameFilter;
    }

    ImGui::SetNextItemWidth(220.0f);
    ImGui::InputText("Contains", filterBuffer, sizeof(filterBuffer));
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        s.loot.nameFilter = filterBuffer;
        lastFilter = s.loot.nameFilter;
    }

    static char entryBuffer[64] = { 0 };
    ImGui::SetNextItemWidth(220.0f);
    ImGui::InputText("##newfilter", entryBuffer, sizeof(entryBuffer));
    ImGui::SameLine();
    if (ImGui::Button("+ Whitelist")) {
        if (entryBuffer[0] != '\0') {
            s.loot.whitelist.emplace_back(entryBuffer);
            entryBuffer[0] = '\0';
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("+ Blacklist")) {
        if (entryBuffer[0] != '\0') {
            s.loot.blacklist.emplace_back(entryBuffer);
            entryBuffer[0] = '\0';
        }
    }

    const auto drawEntries = [](const char* title, std::vector<std::string>& list) {
        ImGui::TextDisabled("%s (%d)", title, static_cast<int>(list.size()));

        int removeAt = -1;
        for (int i = 0; i < static_cast<int>(list.size()); ++i) {
            ImGui::PushID(title);
            ImGui::PushID(i);
            ImGui::BulletText("%s", list[static_cast<size_t>(i)].c_str());
            ImGui::SameLine();
            if (ImGui::SmallButton("remove")) removeAt = i;
            ImGui::PopID();
            ImGui::PopID();
        }

        if (removeAt >= 0) {
            list.erase(list.begin() + removeAt);
        }
    };

    drawEntries("Whitelist", s.loot.whitelist);
    drawEntries("Blacklist", s.loot.blacklist);

    if (ImGui::Button("Clear filters", ImVec2(120.0f, 0.0f))) {
        s.loot.nameFilter.clear();
        s.loot.whitelist.clear();
        s.loot.blacklist.clear();
        lastFilter.clear();
        filterBuffer[0] = '\0';
    }

    // ---- targets -----------------------------------------------------------
    ImGui::SeparatorText("Container targets");
    if (ImGui::Button("Enable all", ImVec2(110.0f, 0.0f))) {
        s.loot.types.fill(true);
    }
    ImGui::SameLine();
    if (ImGui::Button("Disable all", ImVec2(110.0f, 0.0f))) {
        s.loot.types.fill(false);
    }

    for (int cls = 0; cls < static_cast<int>(ContainerClass::Count); ++cls) {
        ImGui::SeparatorText(ToString(static_cast<ContainerClass>(cls)));

        std::vector<int> indices;
        for (int i = 1; i < static_cast<int>(ContainerType::Count); ++i) {
            if (ClassOf(static_cast<ContainerType>(i)) == static_cast<ContainerClass>(cls)) {
                indices.push_back(i);
            }
        }

        for (size_t k = 0; k < indices.size(); ++k) {
            const int i = indices[k];
            ImGui::PushID(i);
            ImGui::Checkbox(kContainerNames[i], &s.loot.types[static_cast<size_t>(i)]);
            ImGui::PopID();

            if (k % 2 == 0 && k + 1 < indices.size()) {
                ImGui::SameLine(210.0f);
            }
        }
    }

    ImGui::EndDisabled();

    ImGui::SeparatorText("Key doors");
    if (ImGui::Button("Open all locked key doors", ImVec2(240.0f, 0.0f))) {
        g_openKeyDoorsRequest = true;
    }
    ImGui::SameLine();
    ImGui::TextDisabled("%s", KeyName(s.hotkeys.keyDoors));
    ImGui::TextDisabled("Sweep is scaffolded; the door class/state offsets are still pending.");

    ImGui::Spacing();
    ImGui::TextDisabled("Containers throw away open ones. In-game reading needs the class-name offsets.");
}

void DrawAimbotPage(Settings& s, MenuContext& context) {
    SectionHeader("AIMBOT");

    ImGui::Checkbox("Enable aimbot", &s.aim.enabled);
    ImGui::SameLine(220.0f);
    ImGui::TextDisabled("hold %s", KeyName(s.hotkeys.aimbot));

    ImGui::BeginDisabled(!s.aim.enabled);

    ImGui::Checkbox("Always on", &s.aim.alwaysOn);
    ImGui::SameLine(180.0f);
    ImGui::Checkbox("Lock indicator", &s.aim.lockIndicator);
    ImGui::Checkbox("FOV circle", &s.aim.showFov);
    ImGui::SameLine(180.0f);
    ImGui::Checkbox("FOV border", &s.aim.fovBorder);
    ImGui::Checkbox("FOV background", &s.aim.fovBackground);

    ImGui::SeparatorText("Targeting");

    int targets = static_cast<int>(s.aim.targets);
    ImGui::SetNextItemWidth(200.0f);
    if (ImGui::Combo("Targets", &targets, "Players\0Bots\0Players + Bots\0")) {
        s.aim.targets = static_cast<AimTargets>(targets);
    }

    int priority = static_cast<int>(s.aim.priority);
    ImGui::SetNextItemWidth(200.0f);
    if (ImGui::Combo("Priority", &priority, "FOV\0Distance\0Health\0")) {
        s.aim.priority = static_cast<AimPriority>(priority);
    }

    int bone = static_cast<int>(s.aim.bone);
    ImGui::SetNextItemWidth(200.0f);
    if (ImGui::Combo("Bone", &bone, "Head\0Neck\0Chest\0Pelvis\0Random\0Proximal\0")) {
        s.aim.bone = static_cast<AimBone>(bone);
    }

    ImGui::SetNextItemWidth(200.0f);
    ImGui::SliderFloat("Max distance", &s.aim.maxDistance, 5.0f, 500.0f, "%.0f m");
    ImGui::SetNextItemWidth(200.0f);
    ImGui::SliderFloat("Max aim time", &s.aim.maxAimTime, 0.05f, 2.0f, "%.2f s");
    ImGui::SetNextItemWidth(200.0f);
    ImGui::SliderFloat("Switch delay", &s.aim.switchDelay, 0.0f, 1.0f, "%.2f s");
    ImGui::SetNextItemWidth(200.0f);
    ImGui::SliderFloat("FOV radius", &s.aim.fovRadius, 10.0f, 600.0f, "%.0f px");

    ImGui::SeparatorText("Humanisation");
    ImGui::SetNextItemWidth(200.0f);
    ImGui::SliderFloat("Smoothness", &s.aim.smoothness, 0.01f, 1.0f, "%.2f");
    ImGui::SetNextItemWidth(200.0f);
    ImGui::SliderFloat("Humanisation", &s.aim.humanization, 0.0f, 1.0f, "%.2f");
    ImGui::SetNextItemWidth(200.0f);
    ImGui::SliderFloat("Realism", &s.aim.realism, 0.0f, 1.0f, "%.2f");
    ImGui::SetNextItemWidth(200.0f);
    ImGui::SliderFloat("Reaction delay", &s.aim.reactionDelay, 0.0f, 0.6f, "%.2f s");
    ImGui::SetNextItemWidth(200.0f);
    ImGui::SliderFloat("Overshoot", &s.aim.overshoot, 0.0f, 0.5f, "%.2f");
    ImGui::SetNextItemWidth(200.0f);
    ImGui::SliderFloat("Deadzone", &s.aim.deadzone, 0.0f, 20.0f, "%.0f px");
    ImGui::SetNextItemWidth(200.0f);
    ImGui::SliderFloat("Mouse sensitivity", &s.aim.sensitivity, 0.01f, 2.0f, "%.2f");

    ImGui::Checkbox("Movement prediction", &s.aim.movementPrediction);
    ImGui::SetNextItemWidth(200.0f);
    ImGui::SliderFloat("Prediction time", &s.aim.predictionTime, 0.0f, 0.3f, "%.2f s");

    ImGui::SeparatorText("Silent aim");
    ImGui::BeginDisabled();
    bool silent = s.aim.silentAim;
    ImGui::Checkbox("Silent aim (MAKCU)", &silent);
    ImGui::EndDisabled();
    ImGui::TextDisabled("Needs PlayerController::ControlRotation - still a pending offset.");

    ImGui::SeparatorText("Output");
    int output = static_cast<int>(s.aim.output);
    ImGui::SetNextItemWidth(240.0f);
    if (ImGui::Combo("Mode", &output, "Simulated (log only)\0MAKCU (serial)\0")) {
        s.aim.output = static_cast<OutputMode>(output);
    }

    static char portBuffer[16] = { 0 };
    static std::string lastPort;
    if (lastPort != s.aim.port) {
        std::strncpy(portBuffer, s.aim.port.c_str(), sizeof(portBuffer) - 1);
        portBuffer[sizeof(portBuffer) - 1] = '\0';
        lastPort = s.aim.port;
    }
    ImGui::SetNextItemWidth(240.0f);
    ImGui::InputText("Port", portBuffer, sizeof(portBuffer));
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        s.aim.port = portBuffer;
        lastPort = s.aim.port;
    }

    if (context.makcuConnected) {
        ImGui::TextColored(ImVec4(0.42f, 0.86f, 0.52f, 1.0f), "device connected on %s",
                           s.aim.port.c_str());
    } else {
        ImGui::TextDisabled("device not connected (output is inert until it is)");
    }

    ImGui::SeparatorText("Anybrain safe mode");
    ImGui::Checkbox("Safe mode", &s.aim.safeMode);
    ImGui::SameLine(180.0f);
    ImGui::TextDisabled("throttles aim to human-ish rates");
    ImGui::SetNextItemWidth(200.0f);
    ImGui::SliderFloat("Update rate", &s.aim.safeModeHz, 1.0f, 30.0f, "%.0f Hz");
    ImGui::SetNextItemWidth(200.0f);
    ImGui::SliderFloat("Jitter", &s.aim.safeModeJitter, 0.0f, 0.2f, "%.3f");

    ImGui::EndDisabled();

    SectionHeader("TRIGGERBOT");

    ImGui::Checkbox("Enable triggerbot", &s.trigger.enabled);
    ImGui::BeginDisabled(!s.trigger.enabled);
    ImGui::SetNextItemWidth(200.0f);
    ImGui::SliderFloat("Reaction time", &s.trigger.reactionTime, 0.0f, 0.5f, "%.2f s");
    ImGui::SetNextItemWidth(200.0f);
    ImGui::SliderFloat("Max distance", &s.trigger.maxDistance, 5.0f, 300.0f, "%.0f m");

    ImGui::SeparatorText("Hitboxes");
    ImGui::Checkbox("Head", &s.trigger.hitHead);
    ImGui::SameLine(120.0f);
    ImGui::Checkbox("Chest", &s.trigger.hitChest);
    ImGui::SameLine(240.0f);
    ImGui::Checkbox("Pelvis", &s.trigger.hitPelvis);
    ImGui::Checkbox("Arms", &s.trigger.hitArms);
    ImGui::SameLine(120.0f);
    ImGui::Checkbox("Legs", &s.trigger.hitLegs);

    ImGui::SeparatorText("Hold keys");
    HotkeyRow("Hold key one", s.trigger.holdKeyOne, context, s.colors.accent);
    HotkeyRow("Hold key two", s.trigger.holdKeyTwo, context, s.colors.accent);
    ImGui::TextDisabled("Set a hold key to 0 (bind Escape then right-click) to disable it.");
    ImGui::EndDisabled();
}

void DrawWarningsPage(Settings& s) {
    SectionHeader("WARNING SYSTEM");

    ImGui::Checkbox("Enable warnings", &s.warnings.enabled);
    ImGui::BeginDisabled(!s.warnings.enabled);

    ImGui::SeparatorText("Alerts");
    ImGui::Checkbox("Enemy aiming at you", &s.warnings.enemyAimingAtYou);
    ImGui::SameLine(240.0f);
    ImGui::Checkbox("Nearby enemy", &s.warnings.nearbyEnemy);
    ImGui::Checkbox("Enemy behind you", &s.warnings.enemyBehindYou);
    ImGui::SameLine(240.0f);
    ImGui::Checkbox("Multiple enemies", &s.warnings.multipleEnemies);
    ImGui::Checkbox("Low health", &s.warnings.lowHealth);
    ImGui::SameLine(240.0f);
    ImGui::Checkbox("Audio direction", &s.warnings.audioDirection);

    ImGui::BeginDisabled();
    bool lineOfSight = s.warnings.enemyLineOfSight;
    ImGui::Checkbox("Enemy line of sight", &lineOfSight);
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
        ImGui::SetTooltip("Needs an occlusion trace against world geometry.");
    }

    ImGui::SeparatorText("Thresholds");
    ImGui::SetNextItemWidth(200.0f);
    ImGui::SliderFloat("Nearby radius", &s.warnings.nearbyRadius, 5.0f, 200.0f, "%.0f m");
    ImGui::SetNextItemWidth(200.0f);
    ImGui::SliderFloat("Low health at", &s.warnings.lowHealthThreshold, 1.0f, 100.0f, "%.0f hp");
    ImGui::SetNextItemWidth(200.0f);
    ImGui::SliderInt("Multiple at", &s.warnings.multipleEnemyCount, 2, 10);

    ImGui::SeparatorText("Presentation");
    ImGui::SetNextItemWidth(200.0f);
    ImGui::SliderFloat("Display duration", &s.warnings.displayDuration, 0.5f, 10.0f, "%.1f s");
    ImGui::SetNextItemWidth(200.0f);
    ImGui::SliderFloat("Fade speed", &s.warnings.fadeSpeed, 0.1f, 6.0f, "%.1f");
    ImGui::SetNextItemWidth(200.0f);
    ImGui::SliderFloat("Interface scale", &s.warnings.interfaceScale, 0.5f, 2.0f, "%.2f");
    ImGui::Checkbox("Animated progress bar", &s.warnings.progressBar);

    ImGui::EndDisabled();

    ImGui::Spacing();
    ImGui::TextDisabled("Low-health and line-of-sight depend on offsets/occlusion that are still pending.");
}

void DrawCrosshairPreview(const Settings& s) {
    ImGui::BeginChild("##crosshair_preview", ImVec2(0.0f, 150.0f), ImGuiChildFlags_Borders);

    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 windowPos = ImGui::GetWindowPos();
    const ImVec2 windowSize = ImGui::GetWindowSize();
    const ImVec2 center(windowPos.x + windowSize.x * 0.5f,
                        windowPos.y + windowSize.y * 0.5f);

    // Faint guide so the crosshair has something to sit on.
    const ImU32 guide = IM_COL32(s.colors.border.r, s.colors.border.g, s.colors.border.b, 90);
    draw->AddLine(ImVec2(center.x - 220.0f, center.y), ImVec2(center.x + 220.0f, center.y), guide);
    draw->AddLine(ImVec2(center.x, center.y - 70.0f), ImVec2(center.x, center.y + 70.0f), guide);

    if (s.misc.crosshair == CrosshairStyle::Off) {
        const char* text = "crosshair disabled";
        const ImVec2 size = ImGui::CalcTextSize(text);
        draw->AddText(ImVec2(center.x - size.x * 0.5f, center.y + 44.0f),
                      ToImU32(s.colors.textSecondary), text);
    } else {
        DrawCrosshairShape(draw, center, s.misc, ToImU32(s.misc.crosshairColor));
    }

    ImGui::SetCursorPos(ImVec2(10.0f, 8.0f));
    ImGui::TextDisabled("PREVIEW");
    ImGui::EndChild();
}

void DrawMiscPage(Settings& s) {
    SectionHeader("CROSSHAIR");

    int style = static_cast<int>(s.misc.crosshair);
    ImGui::SetNextItemWidth(220.0f);
    if (ImGui::Combo("Style", &style, "Off\0Cross\0Dot\0Circle\0Cross + Dot\0")) {
        s.misc.crosshair = static_cast<CrosshairStyle>(style);
    }

    if (s.misc.crosshair != CrosshairStyle::Off) {
        ImGui::SetNextItemWidth(220.0f);
        ImGui::SliderFloat("Size", &s.misc.crosshairSize, 2.0f, 60.0f, "%.0f px");
        ImGui::SetNextItemWidth(220.0f);
        ImGui::SliderFloat("Gap", &s.misc.crosshairGap, 0.0f, 30.0f, "%.0f px");
        ImGui::SetNextItemWidth(220.0f);
        ImGui::SliderFloat("Thickness", &s.misc.crosshairThickness, 1.0f, 10.0f, "%.0f px");
        ColorEdit("Colour", s.misc.crosshairColor);
    }

    ImGui::Spacing();
    DrawCrosshairPreview(s);

    SectionHeader("OVERLAY INFO");
    ImGui::Checkbox("FPS counter", &s.misc.showFps);
    ImGui::Checkbox("Screen resolution", &s.misc.showResolution);
    ImGui::Checkbox("Current time", &s.misc.showTime);
    ImGui::Spacing();
    ImGui::TextDisabled("Drawn in the top-left corner of the overlay.");

    SectionHeader("OVERLAY EXTRAS");
    ImGui::Checkbox("Watermark", &s.watermark.enabled);
    ImGui::SameLine(180.0f);
    ImGui::Checkbox("FPS", &s.watermark.showFps);
    ImGui::SameLine(300.0f);
    ImGui::Checkbox("Entities", &s.watermark.showEntities);
    ImGui::Checkbox("Compass", &s.compass.enabled);
    ImGui::SameLine(180.0f);
    ImGui::Checkbox("Bearings", &s.compass.showBearings);

    ImGui::SetNextItemWidth(200.0f);
    ImGui::SliderFloat("Compass width", &s.compass.width, 200.0f, 1200.0f, "%.0f px");
    ImGui::SetNextItemWidth(200.0f);
    ImGui::SliderFloat("Compass offset", &s.compass.y, 0.0f, 200.0f, "%.0f px");

    SectionHeader("PERFORMANCE");
    static std::vector<float> fpsHistory;
    fpsHistory.push_back(ImGui::GetIO().Framerate);
    if (fpsHistory.size() > 120) {
        fpsHistory.erase(fpsHistory.begin());
    }
    ImGui::PlotLines("##fpsgraph", fpsHistory.data(), static_cast<int>(fpsHistory.size()),
                     0, nullptr, 0.0f, 240.0f, ImVec2(0.0f, 70.0f));
    ImGui::TextDisabled("Overlay render rate, last 120 frames.");
}

void ApplyThemePreset(Settings& s, int preset) {
    struct Preset {
        Rgba accent;
    };

    const Preset presets[] = {
        { { 88, 140, 255, 255 } }, // blue
        { { 168, 110, 255, 255 } }, // violet
        { { 255, 160, 60, 255 } }, // amber
        { { 255, 80, 96, 255 } },  // crimson
        { { 70, 220, 170, 255 } }, // mint
    };

    const int index = std::clamp(preset, 0, static_cast<int>(sizeof(presets) / sizeof(presets[0])) - 1);
    s.colors.accent = presets[index].accent;
    s.colors.tabActive = presets[index].accent;
}

void DrawColorsPage(Settings& s) {
    SectionHeader("THEME PRESETS");
    if (ImGui::Button("Blue", ImVec2(70.0f, 0.0f)))   ApplyThemePreset(s, 0);
    ImGui::SameLine();
    if (ImGui::Button("Violet", ImVec2(70.0f, 0.0f))) ApplyThemePreset(s, 1);
    ImGui::SameLine();
    if (ImGui::Button("Amber", ImVec2(70.0f, 0.0f)))  ApplyThemePreset(s, 2);
    ImGui::SameLine();
    if (ImGui::Button("Crimson", ImVec2(70.0f, 0.0f))) ApplyThemePreset(s, 3);
    ImGui::SameLine();
    if (ImGui::Button("Mint", ImVec2(70.0f, 0.0f)))   ApplyThemePreset(s, 4);

    SectionHeader("INTERFACE");
    ColorEdit("Background", s.colors.background);
    ColorEdit("Sidebar", s.colors.sidebar);
    ColorEdit("Border", s.colors.border);
    ColorEdit("Header", s.colors.header);
    ColorEdit("Content", s.colors.content);
    ColorEdit("Accent", s.colors.accent);
    ColorEdit("Primary text", s.colors.textPrimary);
    ColorEdit("Secondary text", s.colors.textSecondary);
    ColorEdit("Active tab", s.colors.tabActive);
    ColorEdit("Inactive tab", s.colors.tabInactive);

    SectionHeader("ENTITIES");
    ColorEdit("Enemies", s.colors.enemy);
    ColorEdit("Friendlies", s.colors.friendly);
    ColorEdit("NPCs", s.colors.npc);
    ColorEdit("Corpses", s.colors.corpse);
    ColorEdit("Loot", s.colors.loot);
    ColorEdit("Containers", s.colors.container);

    SectionHeader("WARNINGS");
    ColorEdit("Critical", s.colors.warningCritical);
    ColorEdit("Medium", s.colors.warningMedium);
    ColorEdit("Low", s.colors.warningLow);

    ImGui::Spacing();
    ImGui::TextDisabled("Applied live; saved with the active profile.");
    ImGui::Spacing();
    if (ImGui::Button("Reset colours to defaults", ImVec2(240.0f, 0.0f))) {
        s.colors = ColorSettings{};
    }
}

void DrawWebRadarPage(Settings& s) {
    static char ipBuffer[64] = { 0 };
    static std::string lastIp;

    if (lastIp != s.webRadar.ip) {
        std::strncpy(ipBuffer, s.webRadar.ip.c_str(), sizeof(ipBuffer) - 1);
        ipBuffer[sizeof(ipBuffer) - 1] = '\0';
        lastIp = s.webRadar.ip;
    }

    SectionHeader("WEB RADAR");
    ImGui::TextWrapped("Secondary browser radar served from the cheat PC. Set the address and "
                       "port the browser page should connect to.");

    ImGui::Spacing();
    ImGui::SetNextItemWidth(220.0f);
    ImGui::InputText("IP address", ipBuffer, sizeof(ipBuffer));
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        s.webRadar.ip = ipBuffer;
        lastIp = s.webRadar.ip;
    }

    ImGui::SetNextItemWidth(220.0f);
    ImGui::InputInt("Port", &s.webRadar.port);
    if (s.webRadar.port < 1)     s.webRadar.port = 1;
    if (s.webRadar.port > 65535) s.webRadar.port = 65535;

    ImGui::Checkbox("Centre on local player", &s.webRadar.centerPlayer);

    ImGui::Spacing();
    ImGui::TextDisabled("Endpoint:");
    ImGui::SameLine();
    ImGui::TextColored(ToVec4(s.colors.accent), "http://%s:%d/", s.webRadar.ip.c_str(),
                       s.webRadar.port);
}

void DrawSettingsPage(Settings& s, MenuContext& context) {
    static std::vector<std::string> profiles;
    static char nameBuffer[64] = { 0 };
    static std::string lastProfile;
    static bool loadedOnce = false;

    if (!loadedOnce) {
        profiles = Profiles::List();
        std::strncpy(nameBuffer, s.profileName.c_str(), sizeof(nameBuffer) - 1);
        lastProfile = s.profileName;
        loadedOnce = true;
    }

    if (lastProfile != s.profileName) {
        std::strncpy(nameBuffer, s.profileName.c_str(), sizeof(nameBuffer) - 1);
        lastProfile = s.profileName;
    }

    SectionHeader("PROFILES");
    ImGui::TextDisabled("Active:");
    ImGui::SameLine();
    ImGui::TextColored(ToVec4(s.colors.accent), "%s", s.profileName.c_str());
    ImGui::Spacing();

    ImGui::BeginChild("##profile_list", ImVec2(0.0f, 130.0f), ImGuiChildFlags_Borders);
    for (const auto& name : profiles) {
        const bool selected = (name == s.profileName);
        if (ImGui::Selectable(name.c_str(), selected, 0, ImVec2(0.0f, 24.0f))) {
            s.profileName = name;
            Profiles::Load(s);
            lastProfile = s.profileName;
            std::strncpy(nameBuffer, s.profileName.c_str(), sizeof(nameBuffer) - 1);
        }
    }
    if (profiles.empty()) {
        ImGui::TextDisabled("(no saved profiles yet)");
    }
    ImGui::EndChild();

    ImGui::SetNextItemWidth(220.0f);
    ImGui::InputText("Name", nameBuffer, sizeof(nameBuffer));
    const std::string typedName = nameBuffer;
    const bool nameValid = Profiles::IsValidName(typedName);

    ImGui::BeginDisabled(!nameValid);
    if (ImGui::Button("Save", ImVec2(80.0f, 0.0f))) {
        s.profileName = typedName;
        Profiles::Save(s);
        profiles = Profiles::List();
        lastProfile = s.profileName;
    }
    ImGui::SameLine();
    if (ImGui::Button("Save as new", ImVec2(110.0f, 0.0f))) {
        s.profileName = typedName;
        Profiles::Save(s);
        profiles = Profiles::List();
        lastProfile = s.profileName;
    }
    ImGui::SameLine();
    if (ImGui::Button("Rename", ImVec2(80.0f, 0.0f))) {
        if (Profiles::Rename(s.profileName, typedName)) {
            s.profileName = typedName;
            Profiles::Load(s);
            profiles = Profiles::List();
            lastProfile = s.profileName;
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Duplicate", ImVec2(90.0f, 0.0f))) {
        Profiles::Duplicate(s.profileName, typedName);
        profiles = Profiles::List();
    }
    ImGui::EndDisabled();

    ImGui::BeginDisabled(!nameValid || typedName == s.profileName);
    if (ImGui::Button("Delete", ImVec2(80.0f, 0.0f))) {
        Profiles::Delete(typedName);
        profiles = Profiles::List();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Refresh", ImVec2(80.0f, 0.0f))) {
        profiles = Profiles::List();
    }
    ImGui::SameLine();
    if (ImGui::Button("Reset values", ImVec2(110.0f, 0.0f))) {
        Profiles::Reset(s);
        lastProfile = s.profileName;
        std::strncpy(nameBuffer, s.profileName.c_str(), sizeof(nameBuffer) - 1);
    }

    if (!nameValid && typedName.size() > 0) {
        ImGui::TextDisabled("Letters, digits, spaces, '-' and '_' only (max 32).");
    }

    SectionHeader("HOTKEYS");
    HotkeyRow("Menu", s.hotkeys.menu, context, s.colors.accent);
    HotkeyRow("Aimbot", s.hotkeys.aimbot, context, s.colors.accent);
    HotkeyRow("Battle mode", s.hotkeys.battleMode, context, s.colors.accent);
    HotkeyRow("Emergency disable", s.hotkeys.emergency, context, s.colors.warningCritical);
    HotkeyRow("Key doors", s.hotkeys.keyDoors, context, s.colors.accent);
    HotkeyRow("Toggle ESP", s.hotkeys.toggleEsp, context, s.colors.accent);
    HotkeyRow("Toggle radar", s.hotkeys.toggleRadar, context, s.colors.accent);
    HotkeyRow("Toggle aimbot", s.hotkeys.toggleAim, context, s.colors.accent);
    HotkeyRow("Toggle warnings", s.hotkeys.toggleWarn, context, s.colors.accent);
    ImGui::Spacing();
    ImGui::TextDisabled("Emergency disable stops the program immediately - it is the panic key.");

    SectionHeader("SESSION");
    if (ImGui::Button("Save profile", ImVec2(140.0f, 0.0f))) {
        Profiles::Save(s);
        profiles = Profiles::List();
    }
    ImGui::SameLine();
    if (ImGui::Button("Exit", ImVec2(80.0f, 0.0f))) {
        context.requestExit = true;
    }

    SectionHeader("LAYOUT");
    if (ImGui::Button("Reset window position", ImVec2(200.0f, 0.0f))) {
        s.menuX = 340.0f;
        s.menuY = 50.0f;
        s.menuW = 940.0f;
        s.menuH = 650.0f;
    }
    ImGui::SameLine();
    ImGui::TextDisabled("drag the title bar to move, drag an edge to resize");
}

} // namespace

void DrawMenu(MenuContext& context) {
    Settings& s = *context.settings;

    ApplyTheme(s.colors);

    static Page page = Page::Home;

    if (context.startPage >= 0 && context.startPage <= static_cast<int>(Page::Settings)) {
        page = static_cast<Page>(context.startPage);
        context.startPage = -1;
    }

    const ImGuiViewport* viewport = ImGui::GetMainViewport();

    // Restore the window geometry, clamped so the whole window stays on screen.
    ImVec2 position(s.menuX, s.menuY);
    const ImVec2 workMin = viewport->WorkPos;
    const ImVec2 workMax(viewport->WorkPos.x + viewport->WorkSize.x,
                         viewport->WorkPos.y + viewport->WorkSize.y);

    const float minX = workMin.x + 8.0f;
    const float minY = workMin.y + 8.0f;
    const float maxX = std::max(minX, workMax.x - s.menuW - 8.0f);
    const float maxY = std::max(minY, workMax.y - s.menuH - 8.0f);

    position.x = std::clamp(position.x, minX, maxX);
    position.y = std::clamp(position.y, minY, maxY);

    ImGui::SetNextWindowPos(position, ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(s.menuW, s.menuH), ImGuiCond_Always);
    ImGui::SetNextWindowSizeConstraints(ImVec2(720.0f, 460.0f), ImVec2(FLT_MAX, FLT_MAX));
    ImGui::SetNextWindowBgAlpha(0.99f);

    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings;
    ImGui::Begin("ARC RADAR##main", nullptr, flags);

    // Remember wherever the user drags/resizes it to.
    const ImVec2 actualPos = ImGui::GetWindowPos();
    const ImVec2 actualSize = ImGui::GetWindowSize();
    s.menuX = actualPos.x;
    s.menuY = actualPos.y;
    s.menuW = actualSize.x;
    s.menuH = actualSize.y;

    // ---- sidebar -----------------------------------------------------------
    ImGui::BeginChild("##sidebar", ImVec2(200.0f, 0.0f), ImGuiChildFlags_Borders);

    ImGui::Spacing();
    ImGui::TextColored(ToVec4(s.colors.accent), "ARC RADAR");
    ImGui::TextDisabled("v0.2  |  UI layer");
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    struct NavEntry {
        const char* label;
        const char* badge;
    };

    const NavEntry entries[] = {
        { "Home", nullptr },
        { "Visuals", nullptr },
        { "NPCs", nullptr },
        { "Loot", nullptr },
        { "Aimbot", "P5" },
        { "Warnings", "P6" },
        { "Misc", nullptr },
        { "Colors", nullptr },
        { "Web Radar", nullptr },
        { "Settings", nullptr },
    };

    for (int i = 0; i < static_cast<int>(Page::Settings) + 1; ++i) {
        const Page candidate = static_cast<Page>(i);
        if (NavItem(entries[i].label, page == candidate, entries[i].badge,
                    s.colors.accent, s.colors.textPrimary)) {
            page = candidate;
        }
    }

    // Pin the footer of the sidebar to the bottom.
    const float bottom = ImGui::GetWindowHeight() - ImGui::GetTextLineHeightWithSpacing() * 4.5f;
    if (ImGui::GetCursorPosY() < bottom) {
        ImGui::SetCursorPosY(bottom);
    }

    ImGui::Separator();
    ImGui::Spacing();
    ImGui::Checkbox("Battle mode", &s.battleMode);
    if (s.battleMode) {
        ImGui::TextColored(ToVec4(s.colors.warningCritical), "combat held");
    }
    ImGui::TextDisabled("%s to toggle", KeyName(s.hotkeys.menu));

    ImGui::EndChild();

    ImGui::SameLine();

    // ---- content -----------------------------------------------------------
    ImGui::BeginChild("##content", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None);

    ImGui::TextColored(ToVec4(s.colors.tabActive), "%s", kPageNames[static_cast<int>(page)]);
    ImGui::SameLine();
    ImGui::TextDisabled("|  %s", kPageSubtitles[static_cast<int>(page)]);

    if (s.battleMode) {
        ImGui::SameLine();
        Badge("BATTLE MODE", s.colors.warningCritical);
    }
    if (s.aim.enabled && s.aim.safeMode) {
        ImGui::SameLine();
        Badge("SAFE MODE", s.colors.warningLow);
    }
    if (s.aim.enabled && s.aim.output == OutputMode::Makcu && !context.makcuConnected) {
        ImGui::SameLine();
        Badge("NO DEVICE", s.colors.warningMedium);
    }

    const char* profileText = s.profileName.c_str();
    const float profileWidth = ImGui::CalcTextSize(profileText).x;
    ImGui::SameLine(ImGui::GetContentRegionMax().x - profileWidth);
    ImGui::TextDisabled("%s", profileText);

    ImGui::Separator();

    ImGui::BeginChild("##page", ImVec2(0.0f, -30.0f), ImGuiChildFlags_None);

    // Jump back to the top when the page changes so long lists don't leave the
    // user scrolled halfway down a new tab.
    static Page lastDrawnPage = Page::Home;
    if (lastDrawnPage != page) {
        ImGui::SetScrollY(0.0f);
        lastDrawnPage = page;
    }

    ImGui::Spacing();

    switch (page) {
        case Page::Home:     DrawHomePage(context); break;
        case Page::Visuals:  DrawVisualsPage(s); break;
        case Page::Npcs:     DrawNpcsPage(s); break;
        case Page::Loot:     DrawLootPage(s); break;
        case Page::Aimbot:   DrawAimbotPage(s, context); break;
        case Page::Warnings: DrawWarningsPage(s); break;
        case Page::Misc:     DrawMiscPage(s); break;
        case Page::Colors:   DrawColorsPage(s); break;
        case Page::WebRadar: DrawWebRadarPage(s); break;
        case Page::Settings: DrawSettingsPage(s, context); break;
    }
    ImGui::EndChild();

    // ---- footer ------------------------------------------------------------
    ImGui::Separator();
    ImGui::TextDisabled("%s", KeyName(s.hotkeys.menu));
    ImGui::SameLine();
    ImGui::TextDisabled("toggle");
    ImGui::SameLine();
    ImGui::TextDisabled("  |  ");
    ImGui::SameLine();
    ImGui::TextDisabled("%s", KeyName(s.hotkeys.battleMode));
    ImGui::SameLine();
    ImGui::TextDisabled("battle");
    ImGui::SameLine();
    ImGui::TextDisabled("  |  ");
    ImGui::SameLine();
    ImGui::TextColored(ToVec4(s.colors.warningCritical), "%s", KeyName(s.hotkeys.emergency));
    ImGui::SameLine();
    ImGui::TextDisabled("panic");

    ImGui::SameLine(ImGui::GetContentRegionMax().x - 120.0f);
    ImGui::TextDisabled("profiles/ folder");

    ImGui::EndChild();
    ImGui::End();
}
