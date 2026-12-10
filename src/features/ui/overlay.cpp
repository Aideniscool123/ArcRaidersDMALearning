#include "overlay.h"

#include <imgui.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>

#include <wincodec.h>

#include "crosshair_draw.h"
#include "../esp/esp.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <iterator>
#include <string>
#include <utility>
#include <vector>
// The ImGui Win32 backend deliberately leaves this declaration commented out
// so it doesn't drag <windows.h> into every translation unit; we include it
// ourselves here.
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg,
                                                             WPARAM wParam, LPARAM lParam);

namespace {

constexpr wchar_t kWindowClass[] = L"ArcRadarOverlayWindow";

// Set while the overlay exists so the window procedure can reach it.
Overlay* g_activeOverlay = nullptr;

LRESULT CALLBACK OverlayWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wParam, lParam)) return TRUE;

    switch (msg) {
        case WM_SYSCOMMAND:
            // Swallow Alt+Space so it can't open the system menu mid-raid.
            if ((wParam & 0xFFF0) == SC_KEYMENU) return 0;
            break;
        case WM_DISPLAYCHANGE:
            // Resolution or monitor layout changed: re-fit the surface.
            if (g_activeOverlay) g_activeOverlay->OnDisplayChange();
            break;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

ImU32 ToImU32(const Rgba& c) {
    return IM_COL32(c.r, c.g, c.b, c.a);
}

} // namespace

Overlay::~Overlay() {
    Shutdown();
}

bool Overlay::CreateWindowClassAndWindow() {
    HINSTANCE instance = GetModuleHandleW(nullptr);

    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.style         = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = OverlayWndProc;
    wc.hInstance     = instance;
    wc.hCursor       = LoadCursorA(nullptr, IDC_ARROW);
    wc.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    wc.lpszClassName = kWindowClass;

    if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return false;
    }

    int x = 0;
    int y = 0;
    int width = GetSystemMetrics(SM_CXSCREEN);
    int height = GetSystemMetrics(SM_CYSCREEN);

    if (config_.fullscreen) {
        x      = GetSystemMetrics(SM_XVIRTUALSCREEN);
        y      = GetSystemMetrics(SM_YVIRTUALSCREEN);
        width  = GetSystemMetrics(SM_CXVIRTUALSCREEN);
        height = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    } else {
        width  = 1280;
        height = 720;
        x      = 120;
        y      = 120;
    }

    if (width <= 0 || height <= 0) return false;

    DWORD exStyle = WS_EX_TOOLWINDOW;          // no taskbar entry
    exStyle |= WS_EX_TRANSPARENT;              // click-through while the menu is closed
    exStyle |= WS_EX_NOACTIVATE;               // never steal focus from the game
    if (config_.topmost) exStyle |= WS_EX_TOPMOST;

    hwnd_ = CreateWindowExW(exStyle, kWindowClass, L"Arc Radar Overlay",
                            WS_POPUP, x, y, width, height,
                            nullptr, nullptr, instance, nullptr);
    if (!hwnd_) return false;

    ShowWindow(hwnd_, SW_SHOW);
    UpdateWindow(hwnd_);
    return true;
}

bool Overlay::CreateDevice() {
    DXGI_SWAP_CHAIN_DESC desc{};
    desc.BufferCount        = 2;
    desc.BufferDesc.Format  = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.BufferUsage        = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.OutputWindow       = hwnd_;
    desc.SampleDesc.Count   = 1;
    desc.Windowed           = TRUE;
    desc.SwapEffect         = DXGI_SWAP_EFFECT_DISCARD;
    desc.Flags              = 0;

    const D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };

    D3D_FEATURE_LEVEL obtained = D3D_FEATURE_LEVEL_11_0;
    HRESULT hr = D3D11CreateDeviceAndSwapChain(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
        levels, static_cast<UINT>(std::size(levels)), D3D11_SDK_VERSION,
        &desc, &swapChain_, &device_, &obtained, &context_);

    if (FAILED(hr)) {
        // Software rasteriser: keeps the overlay usable over RDP / VMs.
        hr = D3D11CreateDeviceAndSwapChain(
            nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0,
            levels, static_cast<UINT>(std::size(levels)), D3D11_SDK_VERSION,
            &desc, &swapChain_, &device_, &obtained, &context_);
    }

    if (FAILED(hr) || !swapChain_ || !device_) return false;

    ID3D11Texture2D* backBuffer = nullptr;
    if (FAILED(swapChain_->GetBuffer(0, IID_PPV_ARGS(&backBuffer))) || !backBuffer) {
        return false;
    }

    hr = device_->CreateRenderTargetView(backBuffer, nullptr, &renderTarget_);
    backBuffer->Release();
    return SUCCEEDED(hr);
}

bool Overlay::InitImGui() {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr; // don't litter the game folder with imgui.ini
    io.LogFilename = nullptr;

    // A system font reads far better than the tiny built-in bitmap font; fall
    // back to the default if it isn't present.
    if (GetFileAttributesA("C:\\Windows\\Fonts\\segoeui.ttf") != INVALID_FILE_ATTRIBUTES) {
        ImFontConfig fontConfig;
        fontConfig.OversampleH = 2;
        fontConfig.OversampleV = 2;
        io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", 16.5f, &fontConfig);
    }

    ImGui::StyleColorsDark();

    if (!ImGui_ImplWin32_Init(hwnd_)) return false;
    if (!ImGui_ImplDX11_Init(device_, context_)) return false;

    imguiReady_ = true;
    return true;
}

bool Overlay::ResizeSwapChain(int width, int height) {
    if (!swapChain_ || !context_ || !device_ || width <= 0 || height <= 0) return false;

    if (renderTarget_) {
        renderTarget_->Release();
        renderTarget_ = nullptr;
    }
    context_->OMSetRenderTargets(0, nullptr, nullptr);

    if (FAILED(swapChain_->ResizeBuffers(0, static_cast<UINT>(width), static_cast<UINT>(height),
                                         DXGI_FORMAT_UNKNOWN, 0))) {
        return false;
    }

    ID3D11Texture2D* backBuffer = nullptr;
    if (FAILED(swapChain_->GetBuffer(0, IID_PPV_ARGS(&backBuffer))) || !backBuffer) {
        return false;
    }

    const HRESULT hr = device_->CreateRenderTargetView(backBuffer, nullptr, &renderTarget_);
    backBuffer->Release();
    return SUCCEEDED(hr);
}

void Overlay::OnDisplayChange() {
    if (!hwnd_ || !config_.fullscreen) return;

    const int x      = GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int y      = GetSystemMetrics(SM_YVIRTUALSCREEN);
    const int width  = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    const int height = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (width <= 0 || height <= 0) return;

    SetWindowPos(hwnd_, config_.topmost ? HWND_TOPMOST : HWND_TOP,
                 x, y, width, height, SWP_SHOWWINDOW);
    ResizeSwapChain(width, height);
}

bool Overlay::Initialize(const OverlayConfig& config, std::function<void()> onShutdownRequest) {
    config_            = config;
    onShutdownRequest_ = std::move(onShutdownRequest);

    comInitialized_ = SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED));

    settings_.profileName = "default";
    Profiles::Load(settings_);

    menu_.settings = &settings_;
    menu_.dmaReady = config_.dmaReady;
    menu_.startPage = config_.startPage;

    ImGui_ImplWin32_EnableDpiAwareness();

    if (!CreateWindowClassAndWindow()) return false;
    if (!CreateDevice()) return false;
    if (!InitImGui()) return false;

    g_activeOverlay = this;

    if (config_.startMenuOpen) {
        menuOpen_ = true;
    }

    inputModeInitialized_ = false;
    UpdateInputMode();
    return true;
}

void Overlay::RequestExit() {
    exitRequested_ = true;
    running_ = false;
}

void Overlay::SetMenuOpen(bool open) {
    menuOpen_ = open;
    if (open) {
        // The window must be focusable for text fields to receive keyboard
        // input; UpdateInputMode() drops the click-through style.
        SetForegroundWindow(hwnd_);
        SetFocus(hwnd_);
    }
}

bool Overlay::KeyPressed(int virtualKey) {
    if (virtualKey <= 0 || virtualKey > 255) return false;

    const SHORT state = GetAsyncKeyState(virtualKey);
    const bool down = (state & 0x8000) != 0;
    const bool pressed = down && !keyState_[virtualKey];
    keyState_[virtualKey] = down;
    return pressed;
}

void Overlay::PollHotkeys() {
    // Rebinding: the next key press becomes the hotkey, Escape cancels.
    if (menu_.captureHotkey) {
        for (int vk = 1; vk < 256; ++vk) {
            if (!KeyPressed(vk)) continue;

            if (vk == VK_ESCAPE) {
                menu_.captureHotkey = nullptr;
            } else {
                *menu_.captureHotkey = vk;
                menu_.captureHotkey = nullptr;
            }
            return;
        }
        return;
    }

    if (KeyPressed(settings_.hotkeys.menu)) {
        SetMenuOpen(!menuOpen_);
    }

    // Escape hides the menu, but only when it isn't being used to cancel a
    // hotkey rebind (handled above).
    if (menuOpen_ && KeyPressed(VK_ESCAPE)) {
        SetMenuOpen(false);
    }

    if (KeyPressed(settings_.hotkeys.battleMode)) {
        settings_.battleMode = !settings_.battleMode;
    }

    if (KeyPressed(settings_.hotkeys.emergency)) {
        running_ = false;
        if (onShutdownRequest_) onShutdownRequest_();
    }

    if (settings_.hotkeys.keyDoors > 0 && KeyPressed(settings_.hotkeys.keyDoors)) {
        g_openKeyDoorsRequest = true;
    }

    // Per-feature toggles.
    if (KeyPressed(settings_.hotkeys.toggleEsp)) {
        settings_.esp.enabled = !settings_.esp.enabled;
    }
    if (KeyPressed(settings_.hotkeys.toggleRadar)) {
        settings_.radar.enabled = !settings_.radar.enabled;
    }
    if (KeyPressed(settings_.hotkeys.toggleAim)) {
        settings_.aim.enabled = !settings_.aim.enabled;
    }
    if (KeyPressed(settings_.hotkeys.toggleWarn)) {
        settings_.warnings.enabled = !settings_.warnings.enabled;
    }
}

void Overlay::UpdateInputMode() {
    const bool wantClickThrough = !menuOpen_;

    if (inputModeInitialized_ && wantClickThrough == clickThrough_) return;
    inputModeInitialized_ = true;
    clickThrough_ = wantClickThrough;

    LONG_PTR exStyle = GetWindowLongPtrW(hwnd_, GWL_EXSTYLE);
    if (wantClickThrough) {
        exStyle |= (WS_EX_TRANSPARENT | WS_EX_NOACTIVATE);
    } else {
        exStyle &= ~static_cast<LONG_PTR>(WS_EX_TRANSPARENT | WS_EX_NOACTIVATE);
    }
    SetWindowLongPtrW(hwnd_, GWL_EXSTYLE, exStyle);

    if (!wantClickThrough) {
        SetWindowPos(hwnd_, config_.topmost ? HWND_TOPMOST : HWND_TOP,
                     0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    }
}

void Overlay::GetCrosshairCenter(float& x, float& y) const {
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    x = display.x * 0.5f;
    y = display.y * 0.5f;

    if (!config_.fullscreen) return; // windowed test mode: centre of the window

    // The overlay spans the whole virtual screen, so centre on the primary
    // monitor rather than on the middle of the multi-monitor expanse.
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (!GetMonitorInfoW(MonitorFromWindow(hwnd_, MONITOR_DEFAULTTOPRIMARY), &info)) return;

    POINT origin{ 0, 0 };
    if (!ClientToScreen(hwnd_, &origin)) return;

    x = (info.rcMonitor.left + info.rcMonitor.right) * 0.5f - static_cast<float>(origin.x);
    y = (info.rcMonitor.top + info.rcMonitor.bottom) * 0.5f - static_cast<float>(origin.y);
}

void Overlay::DrawCrosshair() {
    const MiscSettings& m = settings_.misc;
    if (m.crosshair == CrosshairStyle::Off) return;

    ImDrawList* draw = ImGui::GetBackgroundDrawList();

    float centerX = 0.0f;
    float centerY = 0.0f;
    GetCrosshairCenter(centerX, centerY);
    const ImVec2 center(centerX, centerY);
    const ImU32 color = ToImU32(m.crosshairColor);

    DrawCrosshairShape(draw, center, m, color);
}

void Overlay::DrawMiscInfo() {
    const MiscSettings& m = settings_.misc;
    if (!m.showFps && !m.showResolution && !m.showTime) return;

    ImDrawList* draw = ImGui::GetBackgroundDrawList();
    const ImU32 color = ToImU32(settings_.colors.textPrimary);
    const ImGuiIO& io = ImGui::GetIO();

    float y = 10.0f;
    const float lineHeight = ImGui::GetTextLineHeight() + 4.0f;
    char buffer[128];

    if (m.showFps) {
        std::snprintf(buffer, sizeof(buffer), "%.0f FPS", io.Framerate);
        draw->AddText(ImVec2(12.0f, y), color, buffer);
        y += lineHeight;
    }

    if (m.showResolution) {
        std::snprintf(buffer, sizeof(buffer), "%d x %d",
                      static_cast<int>(io.DisplaySize.x), static_cast<int>(io.DisplaySize.y));
        draw->AddText(ImVec2(12.0f, y), color, buffer);
        y += lineHeight;
    }

    if (m.showTime) {
        std::time_t now = std::time(nullptr);
        std::tm local{};
        localtime_s(&local, &now);
        std::strftime(buffer, sizeof(buffer), "%H:%M:%S", &local);
        draw->AddText(ImVec2(12.0f, y), color, buffer);
    }
}

void Overlay::DrawCapturePrompt() {
    if (!menu_.captureHotkey) return;

    ImDrawList* draw = ImGui::GetForegroundDrawList();
    const ImVec2 display = ImGui::GetIO().DisplaySize;

    const char* text = "Press any key to bind  (Escape cancels)";
    const ImVec2 textSize = ImGui::CalcTextSize(text);
    const ImVec2 padding(18.0f, 10.0f);

    const ImVec2 min(display.x * 0.5f - textSize.x * 0.5f - padding.x,
                     display.y * 0.5f - textSize.y * 0.5f - padding.y);
    const ImVec2 max(display.x * 0.5f + textSize.x * 0.5f + padding.x,
                     display.y * 0.5f + textSize.y * 0.5f + padding.y);

    draw->AddRectFilled(min, max, IM_COL32(10, 10, 12, 235), 6.0f);
    draw->AddRect(min, max, ToImU32(settings_.colors.accent), 6.0f);
    draw->AddText(ImVec2(min.x + padding.x, min.y + padding.y),
                  ToImU32(settings_.colors.textPrimary), text);
}

bool Overlay::KeyDown(int virtualKey) const {
    if (virtualKey <= 0 || virtualKey > 255) return false;
    return (GetAsyncKeyState(virtualKey) & 0x8000) != 0;
}

void Overlay::DrawCompass(ImDrawList* draw, const ImVec2& screen, const FrameData& frame) {
    if (!settings_.compass.enabled || !frame.hasLocalPlayer) return;

    const float width = std::min(settings_.compass.width, screen.x - 40.0f);
    if (width < 160.0f) return;

    const float centerX = screen.x * 0.5f;
    const float left = centerX - width * 0.5f;
    const float y = settings_.compass.y + 20.0f;

    constexpr float kFovDegrees = 120.0f;
    constexpr float kHalfFov = kFovDegrees * 0.5f;

    const float yaw = frame.camera.valid ? frame.camera.rotation.yaw
                                         : frame.localPlayer.rotation.yaw;

    const auto wrap = [](float degrees) {
        while (degrees > 180.0f) degrees -= 360.0f;
        while (degrees < -180.0f) degrees += 360.0f;
        return degrees;
    };

    const auto toScreen = [&](float relative) {
        return centerX + (relative / kHalfFov) * (width * 0.5f);
    };

    draw->AddRectFilled(ImVec2(left, y - 20.0f), ImVec2(left + width, y + 12.0f),
                        IM_COL32(8, 8, 12, 150), 4.0f);
    draw->AddRect(ImVec2(left, y - 20.0f), ImVec2(left + width, y + 12.0f),
                  IM_COL32(255, 255, 255, 20), 4.0f);

    // Degree ticks every 15 degrees.
    for (int degrees = 0; degrees < 360; degrees += 15) {
        const float relative = wrap(static_cast<float>(degrees) - yaw);
        if (std::fabs(relative) > kHalfFov) continue;

        const bool major = (degrees % 45) == 0;
        const float x = toScreen(relative);
        draw->AddLine(ImVec2(x, y + 2.0f), ImVec2(x, y + (major ? 10.0f : 6.0f)),
                      IM_COL32(255, 255, 255, major ? 90 : 40), 1.0f);
    }

    struct Cardinal {
        const char* label;
        float       worldDegrees;
    };

    const Cardinal cardinals[] = {
        { "N", 90.0f }, { "E", 0.0f }, { "S", 270.0f }, { "W", 180.0f },
    };

    for (const auto& cardinal : cardinals) {
        const float relative = wrap(cardinal.worldDegrees - yaw);
        if (std::fabs(relative) > kHalfFov - 1.0f) continue;

        const float x = toScreen(relative);
        const ImVec2 size = ImGui::CalcTextSize(cardinal.label);
        draw->AddText(ImVec2(x - size.x * 0.5f, y - 18.0f),
                      ToImU32(settings_.colors.textPrimary), cardinal.label);
    }

    // Enemy bearings.
    if (settings_.compass.showBearings) {
        for (const auto& player : frame.players) {
            if (player.isLocal || player.isDead) continue;

            const float dx = player.position.x - frame.localPlayer.position.x;
            const float dy = player.position.y - frame.localPlayer.position.y;
            const float worldDegrees = std::atan2(dy, dx) * 180.0f / 3.14159265f;

            const float relative = wrap(worldDegrees - yaw);
            if (std::fabs(relative) > kHalfFov) continue;

            const float x = toScreen(relative);
            draw->AddRectFilled(ImVec2(x - 1.5f, y - 4.0f), ImVec2(x + 1.5f, y + 4.0f),
                                ToImU32(settings_.colors.enemy));
        }
    }

    // Centre caret.
    const float cx = centerX;
    draw->AddTriangleFilled(ImVec2(cx, y - 2.0f), ImVec2(cx - 4.0f, y - 9.0f),
                            ImVec2(cx + 4.0f, y - 9.0f), ToImU32(settings_.colors.accent));
}

void Overlay::DrawWatermark(ImDrawList* draw, const ImVec2& screen, const FrameData& frame) {
    if (!settings_.watermark.enabled) return;

    std::string text = "ARC RADAR";

    if (settings_.watermark.showFps) {
        text += "   " + std::to_string(static_cast<int>(ImGui::GetIO().Framerate)) + " fps";
    }
    if (settings_.watermark.showEntities) {
        const size_t count = frame.players.size() + frame.npcs.size() +
                             frame.containers.size() + frame.loot.size();
        text += "   " + std::to_string(count) + " ents";
    }
    if (settings_.watermark.showProfile && !settings_.profileName.empty()) {
        text += "   " + settings_.profileName;
    }

    const ImVec2 size = ImGui::CalcTextSize(text.c_str());
    const ImVec2 max(screen.x - 12.0f, 12.0f + size.y + 8.0f);
    const ImVec2 min(max.x - size.x - 16.0f, 12.0f);

    draw->AddRectFilled(min, max, IM_COL32(8, 8, 12, 165), 4.0f);
    draw->AddText(ImVec2(min.x + 8.0f, min.y + 4.0f),
                  ToImU32(settings_.colors.textPrimary), text.c_str());
}

void Overlay::DrawAimVisuals(ImDrawList* draw, const ImVec2& screen) {
    const AimSettings& aim = settings_.aim;
    if (!aim.enabled) return;

    const ImVec2 center(screen.x * 0.5f, screen.y * 0.5f);
    const Rgba& accent = settings_.colors.accent;

    if (aim.showFov) {
        if (aim.fovBackground) {
            draw->AddCircleFilled(center, aim.fovRadius,
                                  IM_COL32(accent.r, accent.g, accent.b, 24));
        }
        if (aim.fovBorder) {
            draw->AddCircle(center, aim.fovRadius, ToImU32(accent), 0, 1.5f);
        }
    }

    if (aim.lockIndicator && aimbot_.HasTarget()) {
        const ImVec2 point = aimbot_.TargetPoint();
        const Rgba& lockColor = settings_.colors.warningCritical;

        const float radius = 7.0f;
        draw->AddCircle(point, radius, ToImU32(lockColor), 0, 1.5f);

        const float tick = 4.0f;
        draw->AddLine(ImVec2(point.x - radius - tick, point.y),
                      ImVec2(point.x - radius, point.y), ToImU32(lockColor), 1.5f);
        draw->AddLine(ImVec2(point.x + radius, point.y),
                      ImVec2(point.x + radius + tick, point.y), ToImU32(lockColor), 1.5f);
        draw->AddLine(ImVec2(point.x, point.y - radius - tick),
                      ImVec2(point.x, point.y - radius), ToImU32(lockColor), 1.5f);
        draw->AddLine(ImVec2(point.x, point.y + radius),
                      ImVec2(point.x, point.y + radius + tick), ToImU32(lockColor), 1.5f);
    }
}

void Overlay::RenderFrame() {
    if (!imguiReady_ || !device_ || !context_ || !swapChain_ || !renderTarget_) return;
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    DrawCrosshair();
    DrawMiscInfo();

    // Game overlay: radar first, ESP on top of it.
    const ImVec2 displaySize = ImGui::GetIO().DisplaySize;
    const FrameData frame = g_frames.Snapshot();
    ImDrawList* background = ImGui::GetBackgroundDrawList();

    DrawRadar(background, displaySize, frame, settings_.radar, settings_.colors, radarView_);

    labelBudget_.Clear();

    // Reserve the radar panel so ESP labels don't draw over it.
    if (settings_.radar.enabled) {
        const float header = settings_.radar.showHeader ? 24.0f : 0.0f;
        const float panelHeight = settings_.radar.size + header;
        const ImVec2 panelMin(settings_.radar.posX,
                              displaySize.y - settings_.radar.posY - panelHeight);
        labelBudget_.TryClaim(panelMin,
                              ImVec2(panelMin.x + settings_.radar.size,
                                     panelMin.y + panelHeight));
    }

    DrawPlayerEsp(background, displaySize, frame, settings_.esp, settings_.colors, &labelBudget_);
    DrawNpcEsp(background, displaySize, frame, settings_.npc, settings_.colors, &labelBudget_);
    DrawLootEsp(background, displaySize, frame, settings_.loot, settings_.colors, &labelBudget_);

    DrawCompass(background, displaySize, frame);
    DrawWatermark(background, displaySize, frame);

    // ---- combat & warnings -------------------------------------------------
    const float dt = std::max(ImGui::GetIO().DeltaTime, 0.001f);

    if (settings_.aim.output == OutputMode::Makcu) {
        if (!makcu_.IsConnected()) {
            makcuRetry_ -= dt;
            if (makcuRetry_ <= 0.0f) {
                makcuRetry_ = 2.0f;
                makcu_.Connect(settings_.aim.port);
            }
        } else if (makcu_.Port() != settings_.aim.port) {
            makcu_.Disconnect();
        }
    } else if (makcu_.IsConnected()) {
        makcu_.Disconnect();
    }

    AimContext aimContext;
    aimContext.frame          = &frame;
    aimContext.aim            = &settings_.aim;
    aimContext.trigger        = &settings_.trigger;
    aimContext.screen         = displaySize;
    aimContext.dt             = dt;
    aimContext.aimKeyDown     = KeyDown(settings_.hotkeys.aimbot);
    aimContext.triggerKeyDown = KeyDown(settings_.trigger.holdKeyOne) &&
                                (settings_.trigger.holdKeyTwo == 0 ||
                                 KeyDown(settings_.trigger.holdKeyTwo));
    aimContext.battleMode     = settings_.battleMode;

    aimbot_.Update(aimContext, &makcu_);
    UpdateWarnings(warnings_, frame, settings_.warnings, dt);

    DrawAimVisuals(background, displaySize);
    DrawWarnings(background, displaySize, warnings_, settings_.warnings, settings_.colors);

    if (menuOpen_) {
        menu_.makcuConnected = makcu_.IsConnected();
        DrawMenu(menu_);
    }
    DrawCapturePrompt();

    if (menu_.requestExit) {
        menu_.requestExit = false;
        running_ = false;
        if (onShutdownRequest_) onShutdownRequest_();
    }

    ImGui::Render();

    const float clearColor[4] = { 0.0f, 0.0f, 0.0f, 1.0f }; // keyed out by the Fuser
    context_->OMSetRenderTargets(1, &renderTarget_, nullptr);
    context_->ClearRenderTargetView(renderTarget_, clearColor);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

    ++frameCount_;
    if (!config_.screenshotPath.empty() && !screenshotTaken_ && frameCount_ >= 30) {
        screenshotTaken_ = true;
        SaveScreenshot(config_.screenshotPath);
    }

    swapChain_->Present(1, 0); // vsync
}

// Copies the rendered back buffer into a PNG. Used by --ui-test so the overlay
// can be verified without an interactive desktop.
bool Overlay::SaveScreenshot(const std::wstring& path) {
    if (!swapChain_ || !device_ || !context_) return false;

    ID3D11Texture2D* backBuffer = nullptr;
    if (FAILED(swapChain_->GetBuffer(0, IID_PPV_ARGS(&backBuffer))) || !backBuffer) {
        return false;
    }

    D3D11_TEXTURE2D_DESC desc{};
    backBuffer->GetDesc(&desc);
    desc.Usage             = D3D11_USAGE_STAGING;
    desc.BindFlags         = 0;
    desc.CPUAccessFlags    = D3D11_CPU_ACCESS_READ;
    desc.MiscFlags         = 0;
    desc.SampleDesc.Count  = 1;
    desc.SampleDesc.Quality = 0;

    ID3D11Texture2D* staging = nullptr;
    if (FAILED(device_->CreateTexture2D(&desc, nullptr, &staging)) || !staging) {
        backBuffer->Release();
        return false;
    }

    context_->CopyResource(staging, backBuffer);
    backBuffer->Release();

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(context_->Map(staging, 0, D3D11_MAP_READ, 0, &mapped))) {
        staging->Release();
        return false;
    }

    // Take a copy so the staging texture can be released before encoding.
    const size_t rowPitch = mapped.RowPitch;
    std::vector<BYTE> pixels(rowPitch * desc.Height);
    std::memcpy(pixels.data(), mapped.pData, pixels.size());

    context_->Unmap(staging, 0);
    staging->Release();

    bool ok = false;
    IWICImagingFactory*    factory = nullptr;
    IWICStream*            stream  = nullptr;
    IWICBitmapEncoder*     encoder = nullptr;
    IWICBitmapFrameEncode* frame   = nullptr;

    if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                   IID_PPV_ARGS(&factory)))) {
        if (SUCCEEDED(factory->CreateStream(&stream)) &&
            SUCCEEDED(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE)) &&
            SUCCEEDED(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder)) &&
            SUCCEEDED(encoder->Initialize(stream, WICBitmapEncoderNoCache)) &&
            SUCCEEDED(encoder->CreateNewFrame(&frame, nullptr)) &&
            SUCCEEDED(frame->Initialize(nullptr))) {

            frame->SetSize(desc.Width, desc.Height);

            WICPixelFormatGUID format = GUID_WICPixelFormat32bppRGBA;
            frame->SetPixelFormat(&format);

            // The PNG encoder is free to pick BGRA; the D3D buffer is RGBA, so
            // swap the red/blue bytes when it does.
            if (IsEqualGUID(format, GUID_WICPixelFormat32bppBGRA)) {
                for (size_t i = 0; i + 3 < pixels.size(); i += 4) {
                    std::swap(pixels[i], pixels[i + 2]);
                }
            }

            ok = SUCCEEDED(frame->WritePixels(desc.Height,
                                              static_cast<UINT>(rowPitch),
                                              static_cast<UINT>(pixels.size()),
                                              pixels.data()));
            if (ok) ok = SUCCEEDED(frame->Commit());
            if (ok) ok = SUCCEEDED(encoder->Commit());
        }
    }

    if (frame)   frame->Release();
    if (encoder) encoder->Release();
    if (stream)  stream->Release();
    if (factory) factory->Release();

    return ok;
}

void Overlay::Run() {
    // RequestExit() may already have been called while the device was being
    // created, so honour it instead of entering the loop.
    running_ = !exitRequested_;
    const auto started = std::chrono::steady_clock::now();

    while (running_) {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            if (msg.message == WM_QUIT) running_ = false;
        }
        if (!running_) break;

        PollHotkeys();

        if (config_.autoCloseSeconds > 0) {
            const auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
                std::chrono::steady_clock::now() - started).count();
            if (elapsed >= config_.autoCloseSeconds) {
                running_ = false;
                break;
            }
        }

        UpdateInputMode();
        RenderFrame();
    }

    Shutdown();
}

void Overlay::Shutdown() {
    if (shutdownComplete_) return;
    shutdownComplete_ = true;

    if (imguiReady_) {
        ImGui_ImplDX11_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        imguiReady_ = false;
    }

    if (renderTarget_) { renderTarget_->Release(); renderTarget_ = nullptr; }
    if (swapChain_)    { swapChain_->Release();    swapChain_ = nullptr; }
    if (context_)      { context_->Release();      context_ = nullptr; }
    if (device_)       { device_->Release();       device_ = nullptr; }

    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }

    if (g_activeOverlay == this) {
        g_activeOverlay = nullptr;
    }

    if (!settings_.profileName.empty()) {
        Profiles::Save(settings_);
    }

    if (comInitialized_) {
        CoUninitialize();
        comInitialized_ = false;
    }
}
