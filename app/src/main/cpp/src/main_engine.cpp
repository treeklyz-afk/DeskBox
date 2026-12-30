#include "app_state.h"
#include "theme.h"
#include "ui_renderer.h"
#include "vnc_client.h"

#include "imgui.h"
#include "backends/imgui_impl_opengl3.h"

#include <GLES3/gl3.h>
#include <chrono>
#include <cmath>
#include <exception>

namespace deskbox {

static AppState g_state;
static VncClient g_vnc;
static std::chrono::steady_clock::time_point g_lastFrame;

AppState& GetAppState() {
    return g_state;
}

VncClient& GetVncClient() {
    return g_vnc;
}

const char* GetGpuModeLabel(int idx) {
    switch (idx) {
        case 1: return "Turnip+Zink";
        case 2: return "VirGL";
        case 3: return "Software";
        default: return "Auto";
    }
}

const char* GetResolutionLabel(int idx) {
    switch (idx) {
        case 1: return "1600x900";
        case 2: return "1920x1080";
        case 3: return "960x540";
        default: return "1280x720";
    }
}

const char* GetThemeLabel(int idx) {
    switch (idx) {
        case 1: return "Cyber Purple";
        case 2: return "Emerald Matrix";
        case 3: return "Carbon Stealth";
        default: return "Obsidian Dark";
    }
}

const char* GetCrosshairLabel(int idx) {
    switch (idx) {
        case 1: return "PC Arrow";
        case 2: return "Hybrid Dot";
        default: return "Crosshair";
    }
}

void EngineInit(float density) {
    g_state.density = (density > 0.5f) ? density : 2.5f;
    float baseScale = g_state.density / 2.2f;
    if (baseScale < 0.85f) baseScale = 0.85f;
    if (baseScale > 1.80f) baseScale = 1.80f;

    g_vnc.ResetGlResources();

    if (g_state.initialized) {
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplOpenGL3_Init("#version 300 es");
        ImGui_ImplOpenGL3_CreateDeviceObjects();
        g_lastFrame = std::chrono::steady_clock::now();
        return;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;

    g_state.uiScale = baseScale;
    ImFontConfig fontCfg;
    fontCfg.SizePixels = 17.5f * baseScale;
    fontCfg.OversampleH = 3;
    fontCfg.OversampleV = 2;
    fontCfg.PixelSnapH = true;
    io.Fonts->AddFontDefault(&fontCfg);

    theme::ApplyDeskBoxTheme(g_state.uiScale, g_state.settings.themeIdx);
    ImGui_ImplOpenGL3_Init("#version 300 es");

    g_lastFrame = std::chrono::steady_clock::now();
    g_state.initialized = true;
}

void EngineResize(int width, int height, float density) {
    if (width <= 0 || height <= 0) return;
    g_state.width = width;
    g_state.height = height;
    if (density > 0.5f) {
        g_state.density = density;
    }
    float refScale = (width > height)
        ? (static_cast<float>(height) / 520.0f)
        : (static_cast<float>(width) / 410.0f);
    if (refScale < 0.85f) refScale = 0.85f;
    if (refScale > 2.20f) refScale = 2.20f;
    g_state.uiScale = refScale;

    if (g_state.initialized) {
        ImGuiIO& io = ImGui::GetIO();
        io.DisplaySize = ImVec2(static_cast<float>(width), static_cast<float>(height));
        float baseScale = g_state.density / 2.2f;
        if (baseScale < 0.85f) baseScale = 0.85f;
        if (baseScale > 1.80f) baseScale = 1.80f;
        io.FontGlobalScale = g_state.uiScale / baseScale;
        theme::ApplyDeskBoxTheme(g_state.uiScale, g_state.settings.themeIdx);
    }
    glViewport(0, 0, width, height);
}

static void RenderErrorOverlay(AppState& state, float rx, float ry, float rw, float rh) {
    const float s = state.uiScale;
    ImGui::SetNextWindowPos(ImVec2(rx + 18.0f * s, ry + rh * 0.25f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(rw - 36.0f * s, 260.0f * s), ImGuiCond_Always);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.14f, 0.06f, 0.08f, 0.98f));
    ImGui::PushStyleColor(ImGuiCol_Border, theme::Danger());
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 2.0f);
    ImGui::Begin("##error_overlay", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
    ImGui::SetWindowFontScale(1.2f);
    ImGui::TextColored(theme::Danger(), "Error: %s",
                       state.errorTitle.empty() ? "Something went wrong" : state.errorTitle.c_str());
    ImGui::SetWindowFontScale(1.0f);
    ImGui::Separator();
    ImGui::BeginChild("##err_detail", ImVec2(0, 128.0f * s), false);
    ImGui::TextWrapped("%s", state.errorDetail.c_str());
    ImGui::EndChild();

    float halfW = (ImGui::GetContentRegionAvail().x - 10.0f * s) * 0.5f;
    if (ImGui::Button("View Logs", ImVec2(halfW, 40.0f * s))) {
        state.showErrorOverlay = false;
        state.showBootSplash = false;
        state.activeTab = Tab::More;
        state.moreSubTab = 1;
    }
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, theme::Accent());
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
    if (ImGui::Button("Dismiss", ImVec2(halfW, 40.0f * s))) {
        state.showErrorOverlay = false;
    }
    ImGui::PopStyleColor(2);
    ImGui::End();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);
}

void EngineRenderFrame() {
    if (!g_state.initialized || g_state.width <= 0 || g_state.height <= 0) return;

    auto now = std::chrono::steady_clock::now();
    float dt = std::chrono::duration<float>(now - g_lastFrame).count();
    g_lastFrame = now;
    if (dt <= 0.0001f || dt > 0.2f) dt = 1.0f / 60.0f;

    ImGuiIO& io = ImGui::GetIO();
    io.DeltaTime = dt;
    io.DisplaySize = ImVec2(static_cast<float>(g_state.width), static_cast<float>(g_state.height));
    g_state.fps = io.Framerate;

    // Silky-smooth exponential crosshair interpolation (~60-120Hz crisp feel!)
    const float smoothFactor = 1.0f - std::exp(-28.0f * dt);
    g_state.renderCursorX += (g_state.cursorX - g_state.renderCursorX) * smoothFactor;
    g_state.renderCursorY += (g_state.cursorY - g_state.renderCursorY) * smoothFactor;

    if (g_state.desktopToastTimer > 0.0f) {
        g_state.desktopToastTimer -= dt;
        if (g_state.desktopToastTimer < 0.0f) g_state.desktopToastTimer = 0.0f;
    }

    const auto& pal = theme::Current();
    glViewport(0, 0, g_state.width, g_state.height);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(pal.bgDark.x, pal.bgDark.y, pal.bgDark.z, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    ImGui_ImplOpenGL3_NewFrame();
    ImGui::NewFrame();

    try {
        std::lock_guard<std::recursive_mutex> lock(g_state.mtx);

        const float rx = g_state.safeLeft;
        const float ry = g_state.safeTop;
        const float rw = static_cast<float>(g_state.width) - g_state.safeLeft - g_state.safeRight;
        const float rh = static_cast<float>(g_state.height) - g_state.safeTop - g_state.safeBottom;

        if (g_state.sessionRunning) {
            ui::RenderLiveDesktop(g_state);
        } else {
            ImGui::SetNextWindowPos(ImVec2(rx, ry), ImGuiCond_Always);
            ImGui::SetNextWindowSize(ImVec2(rw > 100 ? rw : static_cast<float>(g_state.width),
                                            rh > 100 ? rh : static_cast<float>(g_state.height)), ImGuiCond_Always);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
            ImGui::Begin("##deskbox_root", nullptr,
                         ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                         ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollbar |
                         ImGuiWindowFlags_NoScrollWithMouse);

            theme::DrawDarkTextureBg(
                ImGui::GetWindowDrawList(),
                ImGui::GetWindowPos(),
                ImVec2(ImGui::GetWindowPos().x + ImGui::GetWindowWidth(),
                       ImGui::GetWindowPos().y + ImGui::GetWindowHeight()),
                g_state.uiScale
            );

            if (g_state.showBootSplash) {
                ui::RenderBootSplash(g_state);
            } else {
                const float navH = 66.0f * g_state.uiScale;
                const float contentH = ImGui::GetContentRegionAvail().y - navH - 4.0f * g_state.uiScale;

                switch (g_state.activeTab) {
                    case Tab::Home:    ui::RenderHomeTab(g_state, contentH); break;
                    case Tab::Desktop: ui::RenderDesktopsTab(g_state, contentH); break;
                    case Tab::Tools:   ui::RenderPackagesTab(g_state, contentH); break;
                    case Tab::More:    ui::RenderControlsLogsTab(g_state, contentH); break;
                }
                ui::RenderBottomNav(g_state, navH);
            }

            ImGui::End();
            ImGui::PopStyleVar();

            ui::RenderModals(g_state);
        }

        if (g_state.showErrorOverlay) {
            RenderErrorOverlay(g_state, rx, ry, rw, rh);
        }
    } catch (const std::exception& e) {
        g_state.errorTitle = "Native Render Error";
        g_state.errorDetail = e.what();
        g_state.showErrorOverlay = true;
    } catch (...) {
        g_state.errorTitle = "Unknown Native Error";
        g_state.errorDetail = "Unexpected C++ error caught safely.";
        g_state.showErrorOverlay = true;
    }

    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

void EngineDestroy() {
    g_vnc.Disconnect();
    g_vnc.ResetGlResources();
    if (!g_state.initialized) return;
    ImGui_ImplOpenGL3_Shutdown();
    ImGui::DestroyContext();
    g_state.initialized = false;
}

} // namespace deskbox
