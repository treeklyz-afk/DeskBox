#include "ui_renderer.h"
#include "theme.h"

#include "imgui.h"
#include <cstdio>

namespace deskbox::ui {

static const PackageInfo* FindPkg(const AppState& state, const char* id) {
    for (const auto& p : state.packages) {
        if (p.id == id) return &p;
    }
    return nullptr;
}

static void RenderDesktopCard(AppState& state,
                              const char* cardId,
                              const char* pkgId,
                              const char* title,
                              const char* defaultCmd,
                              float s) {
    const PackageInfo* pkg = FindPkg(state, pkgId);
    const bool installed = (pkg && pkg->status == 4);
    const bool downloading = (pkg && pkg->status == 1);
    const bool extracting = (pkg && pkg->status == 3);
    const bool paused = (pkg && pkg->status == 2);
    const bool hasError = (pkg && pkg->status == 5);
    const int sizeMb = pkg ? pkg->sizeMb : 192;
    const float cardH = (downloading || extracting || hasError) ? 146.0f * s : 122.0f * s;

    ImGui::PushID(pkgId);
    if (theme::BeginCard(cardId, cardH, installed || downloading || extracting, s)) {
        ImGui::SetWindowFontScale(1.08f);
        ImGui::TextColored(theme::TextPrimary(), "%s", title);
        ImGui::SetWindowFontScale(1.0f);

        ImGui::SameLine(ImGui::GetWindowWidth() - 108.0f * s);
        if (installed) theme::DrawBadge("Ready", theme::Emerald(), s * 0.78f);
        else if (downloading) theme::DrawBadge("Loading", theme::Accent(), s * 0.74f);
        else if (extracting) theme::DrawBadge("Extract", theme::Amber(), s * 0.74f);
        else theme::DrawBadge("Setup", theme::TextMuted(), s * 0.74f);

        ImGui::Dummy(ImVec2(0, 6.0f * s));
        float btnW = ImGui::GetContentRegionAvail().x;

        if (installed) {
            if (theme::DrawGradientPillButton("##enter_btn", "Enter Desktop", ImVec2(btnW, 44.0f * s), s)) {
                std::string cmd = std::string("LAUNCH_DESKTOP|") + pkgId + "|" + defaultCmd + "|" +
                                  GetResolutionLabel(state.settings.resolutionIdx) + "|" +
                                  GetGpuModeLabel(state.settings.gpuModeIdx) + "|" +
                                  (state.settings.audioEnabled ? "1" : "0") + "|" +
                                  (state.settings.box64Dynarec ? "1" : "0");
                state.PushAction(cmd);
            }
        } else if (downloading) {
            char ov[64];
            std::snprintf(ov, sizeof(ov), "%.0f/%d MB | %.1f MB/s", pkg->downloadedMb, sizeMb, pkg->speedMbps);
            ImGui::ProgressBar(pkg->progress, ImVec2(btnW - 92.0f * s, 32.0f * s), ov);
            ImGui::SameLine();
            if (ImGui::Button("Pause", ImVec2(82.0f * s, 32.0f * s))) {
                state.PushAction(std::string("PAUSE|") + pkgId);
            }
        } else if (extracting) {
            const char* msg = pkg->errorMsg.empty() ? "Extracting files..." : pkg->errorMsg.c_str();
            ImGui::ProgressBar(pkg->progress, ImVec2(btnW, 32.0f * s), msg);
        } else {
            bool localReady = (paused && pkg && pkg->errorMsg.find("Found ") != std::string::npos);
            char dlLabel[64];
            if (localReady) {
                std::snprintf(dlLabel, sizeof(dlLabel), "Extract Local zx.tar (0 MB)");
            } else {
                std::snprintf(dlLabel, sizeof(dlLabel), "%s (%d MB)",
                              paused ? "Resume Pack" : (hasError ? "Retry Pack" : "Download zx.tar.gz"), sizeMb);
            }
            ImGui::PushStyleColor(ImGuiCol_Button, localReady ? theme::Emerald() : theme::Accent());
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
            if (ImGui::Button(dlLabel, ImVec2(btnW, 42.0f * s))) {
                state.PushAction(std::string("DOWNLOAD|") + pkgId);
            }
            ImGui::PopStyleColor(2);
            if (hasError && !pkg->errorMsg.empty()) {
                ImGui::PushTextWrapPos(ImGui::GetWindowWidth() - 16.0f * s);
                ImGui::TextColored(theme::Danger(), "%s", pkg->errorMsg.c_str());
                ImGui::PopTextWrapPos();
            } else if (localReady) {
                ImGui::PushTextWrapPos(ImGui::GetWindowWidth() - 16.0f * s);
                ImGui::TextColored(theme::Emerald(), "%s", pkg->errorMsg.c_str());
                ImGui::PopTextWrapPos();
            }
        }
    }
    theme::EndCard();
    ImGui::PopID();
}

void RenderDesktopsTab(AppState& state, float contentHeight) {
    const float s = state.uiScale;
    ImGui::BeginChild("##desktops_scroll", ImVec2(0, contentHeight), false);

    ImGui::SetWindowFontScale(1.28f);
    ImGui::TextColored(theme::TextPrimary(), "Ubuntu 24.04 Desktop");
    ImGui::SetWindowFontScale(1.0f);
    ImGui::TextColored(theme::TextMuted(), "Fast Embedded Dark XFCE4 + Optional ZX Apps Pack!");

    ImGui::Dummy(ImVec2(0, 8.0f * s));
    RenderDesktopCard(state, "##card_ubuntu", "zx-ubuntu-lite", "Ubuntu 24.04 Lite (Embedded in APK)", "startxfce4", s);
    ImGui::Dummy(ImVec2(0, 6.0f * s));
    RenderDesktopCard(state, "##card_apps", "zx-apps-pack", "ZX Apps Pack (Browser + Blender + GIMP + IDE)", "startxfce4", s);
    ImGui::Dummy(ImVec2(0, 6.0f * s));
    ImGui::PushTextWrapPos(ImGui::GetContentRegionAvail().x);
    ImGui::TextColored(theme::Emerald(), "Base Ubuntu runs 100%% OFFLINE from APK. Add ZX Apps Pack anytime for Browser, Blender 3D & VSCodium!");
    ImGui::PopTextWrapPos();

    ImGui::Dummy(ImVec2(0, 12.0f * s));
    ImGui::TextColored(theme::TextMuted(), "QUICK SETTINGS");
    float halfW = (ImGui::GetContentRegionAvail().x - 10.0f * s) * 0.5f;
    char gpuLabel[48];
    std::snprintf(gpuLabel, sizeof(gpuLabel), "GPU: %s", GetGpuModeLabel(state.settings.gpuModeIdx));
    if (ImGui::Button(gpuLabel, ImVec2(halfW, 40.0f * s))) {
        state.settings.gpuModeIdx = (state.settings.gpuModeIdx + 1) % 4;
    }
    ImGui::SameLine();
    if (ImGui::Button(state.settings.trackpadMode ? "Cursor: Crosshair" : "Cursor: Touch",
                      ImVec2(halfW, 40.0f * s))) {
        state.settings.trackpadMode = !state.settings.trackpadMode;
    }

    char resLabel[48];
    std::snprintf(resLabel, sizeof(resLabel), "Res: %s", GetResolutionLabel(state.settings.resolutionIdx));
    if (ImGui::Button(resLabel, ImVec2(halfW, 40.0f * s))) {
        state.settings.resolutionIdx = (state.settings.resolutionIdx + 1) % 4;
    }
    ImGui::SameLine();
    if (ImGui::Button(state.settings.box64Dynarec ? "Box64: ON" : "Box64: OFF",
                      ImVec2(halfW, 40.0f * s))) {
        state.settings.box64Dynarec = !state.settings.box64Dynarec;
    }

    ImGui::EndChild();
}

} // namespace deskbox::ui
