#pragma once
#include <atomic>
#include <functional>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>

#include "../../core/settings.h"
#include "../../core/makcu.h"
#include "../aimbot/aimbot.h"
#include "../esp/esp.h"
#include "../radar/radar.h"
#include "../warnings/warnings.h"
#include "menu.h"

struct OverlayConfig {
    bool fullscreen       = true;  // cover the whole virtual screen
    bool topmost          = true;  // keep above every other window
    int  autoCloseSeconds = 0;     // >0 exits automatically (used by --ui-test)
    bool dmaReady         = false; // shown on the home tab
    bool startMenuOpen    = false; // open the menu on launch (screenshots/tests)
    int  startPage        = -1;    // menu page to show first
    std::wstring screenshotPath;   // non-empty: save the first frame as a PNG
};

// Borderless Direct3D 11 window that renders the menu, the crosshair and the
// misc overlay. The background is solid black so a hardware Fuser can key it
// out and composite the result onto the gaming PC.
class Overlay {
public:
    ~Overlay();

    // Creates the window, the D3D11 device and the ImGui context.
    bool Initialize(const OverlayConfig& config, std::function<void()> onShutdownRequest);

    // Runs the render loop until RequestExit() (or the auto-close timer).
    void Run();

    void RequestExit();
    void Shutdown();

    // Re-fits the swap chain after a resolution or monitor change.
    void OnDisplayChange();

private:
    bool CreateWindowClassAndWindow();
    bool CreateDevice();
    bool InitImGui();
    bool ResizeSwapChain(int width, int height);

    void PollHotkeys();
    void UpdateInputMode();
    void RenderFrame();

    void DrawCrosshair();
    void DrawMiscInfo();
    void DrawCapturePrompt();
    void DrawAimVisuals(ImDrawList* draw, const ImVec2& screen);
    void DrawCompass(ImDrawList* draw, const ImVec2& screen, const FrameData& frame);
    void DrawWatermark(ImDrawList* draw, const ImVec2& screen, const FrameData& frame);
    void GetCrosshairCenter(float& x, float& y) const;
    bool KeyDown(int virtualKey) const;

    bool KeyPressed(int virtualKey);
    void SetMenuOpen(bool open);
    bool SaveScreenshot(const std::wstring& path);

    OverlayConfig         config_;
    std::function<void()> onShutdownRequest_;

    HWND                     hwnd_         = nullptr;
    ID3D11Device*            device_       = nullptr;
    ID3D11DeviceContext*     context_      = nullptr;
    IDXGISwapChain*          swapChain_    = nullptr;
    ID3D11RenderTargetView*  renderTarget_ = nullptr;

    bool imguiReady_   = false;
    bool menuOpen_     = false;
    bool clickThrough_ = true;
    bool inputModeInitialized_ = false;
    bool shutdownComplete_ = false;
    bool comInitialized_   = false;
    bool screenshotTaken_  = false;
    int  frameCount_       = 0;
    bool keyState_[256]{};

    Settings    settings_;
    MenuContext menu_;
    RadarView   radarView_;
    LabelBudget labelBudget_;

    MakcuClient  makcu_;
    Aimbot       aimbot_;
    WarningState warnings_;
    float        makcuRetry_ = 0.0f;

    std::atomic<bool> running_{ false };
    std::atomic<bool> exitRequested_{ false };
};
