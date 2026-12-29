#include "app_state.h"
#include "theme.h"
#include "ui_renderer.h"
#include "vnc_client.h"

#include "imgui.h"
#include "backends/imgui_impl_opengl3.h"

#include <GLES3/gl3.h>
#include <chrono>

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

void EngineInit(float density) {
    g_state.density = (density > 0.5f) ? density : 2.5f;
    float baseScale = g_state.density / 2.2f;
    if (baseScale < 0.85f) baseScale = 0.85f;
    if (baseScale > 1.80f) baseScale = 1.80f;

    // Reset VNC GL texture because EGL context may have been recreated after pause/rotate/dialog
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
    fontCfg.SizePixels = 16.0f * baseScale;
    io.Fonts->AddFontDefault(&fontCfg);

    theme::ApplyDeskBoxTheme(g_state.uiScale);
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
        ? (static_cast<float>(height) / 560.0f)
        : (static_cast<float>(width) / 410.0f);
    if (refScale < 0.85f) refScale = 0.85f;
    if (refScale > 2.40f) refScale = 2.40f;
    g_state.uiScale = refScale;

    if (g_state.initialized) {
        ImGuiIO& io = ImGui::GetIO();
        io.DisplaySize = ImVec2(static_cast<float>(width), static_cast<float>(height));
        float baseScale = g_state.density / 2.2f;
        if (baseScale < 0.85f) baseScale = 0.85f;
        if (baseScale > 1.80f) baseScale = 1.80f;
        io.FontGlobalScale = g_state.uiScale / baseScale;
        theme::ApplyDeskBoxTheme(g_state.uiScale);
    }
    glViewport(0, 0, width, height);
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

    // Ensure clean GL state before rendering ImGui (prevents blank screen on MediaTek/Mali!)
    glViewport(0, 0, g_state.width, g_state.height);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(theme::BgDark.x, theme::BgDark.y, theme::BgDark.z, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    ImGui_ImplOpenGL3_NewFrame();
    ImGui::NewFrame();

    {
        std::lock_guard<std::mutex> lock(g_state.mtx);

        if (g_state.sessionRunning) {
            ui::RenderLiveDesktop(g_state);
        } else {
            ImGui::SetNextWindowPos(ImVec2(0, 0), ImGuiCond_Always);
            ImGui::SetNextWindowSize(ImVec2(static_cast<float>(g_state.width),
                                            static_cast<float>(g_state.height)), ImGuiCond_Always);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
            ImGui::Begin("##deskbox_root", nullptr,
                         ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                         ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollbar |
                         ImGuiWindowFlags_NoScrollWithMouse);

            if (g_state.showBootSplash) {
                ui::RenderBootSplash(g_state);
            } else {
                const float navH = 68.0f * g_state.uiScale;
                const float contentH = ImGui::GetContentRegionAvail().y - navH - 4.0f * g_state.uiScale;

                switch (g_state.activeTab) {
                    case Tab::Desktops: ui::RenderDesktopsTab(g_state, contentH); break;
                    case Tab::Packages: ui::RenderPackagesTab(g_state, contentH); break;
                    case Tab::ExeApps:  ui::RenderExeManagerTab(g_state, contentH); break;
                    case Tab::Controls: ui::RenderControlsLogsTab(g_state, contentH); break;
                }
                ui::RenderBottomNav(g_state, navH);
            }

            ImGui::End();
            ImGui::PopStyleVar();
        }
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
