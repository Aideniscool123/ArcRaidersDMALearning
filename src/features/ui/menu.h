#pragma once
#include "../../core/settings.h"

// State handed to the menu each frame. The overlay owns this; the menu only
// reads/writes through the pointers.
struct MenuContext {
    Settings* settings = nullptr;

    // When non-null the overlay captures the next key press into *captureHotkey.
    int* captureHotkey = nullptr;

    // Set by the menu when the user asks to quit.
    bool requestExit = false;

    // Status shown on the home tab.
    bool dmaReady = false;
    bool makcuConnected = false;

    // >= 0 selects a page on the next frame (used by --ui-test screenshots).
    int startPage = -1;
};

// Draws the whole menu window. Must be called between ImGui::NewFrame() and
// ImGui::Render().
void DrawMenu(MenuContext& context);
