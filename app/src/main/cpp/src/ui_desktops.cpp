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
                              const char* tagRes,
                              const char* tagGpu,
                              bool highlighted,
                              float s) {
    const PackageInfo* pkg = FindPkg(state, pkgId);
    const bool installed = (pkg && pkg->status == 4);
    const bool downloading = (pkg && pkg->status == 1);
    const int sizeMb = pkg ? pkg->sizeMb : 280;

    if (theme::BeginCard(cardId, 162.0f * s, highlighted, s)) {
        ImGui::SetWindowFontScale(1.10f);
        ImGui::TextColored(theme::TextPrimary, "%s", title);
        ImGui::SetWindowFontScale(1.0f);

        ImGui::SameLine(ImGui::GetWindowWidth() - 125.0f * s);
        if (installed) {
            theme::DrawBadge("Ready", theme::Emerald, s * 0.85f);
        } else if (downloading) {
            char pct[32];
            std::snprintf(pct, sizeof(pct), "%.0f%%", pkg->progress * 100.0f);
            theme::DrawBadge(pct, theme::Cyan, s * 0.85f);
        } else {
            theme::DrawBadge("Online Pack", theme::TextMuted, s * 0.85f);
        }

        ImGui::Dummy(ImVec2(0, 2.0f * s));
        theme::DrawBadge("ARM64", theme::Cyan, s * 0.78f);
        ImGui::SameLine();
        theme::DrawBadge("Box64", theme::Emerald, s * 0.78f);
        ImGui::SameLine();
        theme::DrawBadge(tagRes, theme::TextMuted, s * 0.78f);
        ImGui::SameLine();
        theme::DrawBadge(tagGpu, theme::TextMuted, s * 0.78f);

        ImGui::Dummy(ImVec2(0, 6.0f * s));
        float btnW = ImGui::GetContentRegionAvail().x;
        if (installed) {
            ImGui::PushStyleColor(ImGuiCol_Button, theme::Cyan);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.24f, 0.88f, 0.96f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, theme::CyanDark);
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.04f, 0.08f, 0.12f, 1.0f));
            if (ImGui::Button("LAUNCH DESKTOP", ImVec2(btnW, 44.0f * s))) {
                std::string cmd = std::string("LAUNCH_DESKTOP|") + pkgId + "|" + defaultCmd + "|" +
                                  GetResolutionLabel(state.settings.resolutionIdx) + "|" +
                                  GetGpuModeLabel(state.settings.gpuModeIdx) + "|" +
                                  (state.settings.audioEnabled ? "1" : "0") + "|" +
                                  (state.settings.box64Dynarec ? "1" : "0");
                state.PushAction(cmd);
            }
            ImGui::PopStyleColor(4);
        } else {
            // Allow both downloading the pack OR previewing the desktop immediately
            float halfW = (btnW - 8.0f * s) * 0.5f;
            char dlLabel[64];
            std::snprintf(dlLabel, sizeof(dlLabel), "Download (%d MB)", sizeMb);
            if (ImGui::Button(downloading ? "Pause" : dlLabel, ImVec2(halfW, 44.0f * s))) {
                state.PushAction(std::string(downloading ? "PAUSE|" : "DOWNLOAD|") + pkgId);
                state.activeTab = Tab::Packages;
            }
            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Button, theme::BgCardAlt);
            if (ImGui::Button("Preview Live", ImVec2(halfW, 44.0f * s))) {
                std::string cmd = std::string("LAUNCH_DESKTOP|") + pkgId + "|" + defaultCmd + "|" +
                                  GetResolutionLabel(state.settings.resolutionIdx) + "|" +
                                  GetGpuModeLabel(state.settings.gpuModeIdx) + "|" +
                                  (state.settings.audioEnabled ? "1" : "0") + "|" +
                                  (state.settings.box64Dynarec ? "1" : "0");
                state.PushAction(cmd);
            }
            ImGui::PopStyleColor();
        }
    }
    theme::EndCard();
}

void RenderDesktopsTab(AppState& state, float contentHeight) {
    const float s = state.uiScale;
    ImGui::BeginChild("##desktops_scroll", ImVec2(0, contentHeight), false);

    // Header bar
    ImGui::SetWindowFontScale(1.30f);
    ImGui::TextColored(theme::TextPrimary, "DeskBox");
    ImGui::SetWindowFontScale(1.0f);

    char ramBuf[64];
    std::snprintf(ramBuf, sizeof(ramBuf), "RAM %.1f/%.1f GB  •  CPU %.0f%%",
                  state.telemetry.ramUsedMb / 1024.0f,
                  state.telemetry.ramTotalMb / 1024.0f,
                  state.telemetry.cpuPct);
    ImGui::SameLine(ImGui::GetWindowWidth() - ImGui::CalcTextSize(ramBuf).x - 28.0f * s);
    theme::DrawBadge(ramBuf, theme::Cyan, s * 0.80f);

    ImGui::Dummy(ImVec2(0, 6.0f * s));
    ImGui::TextColored(theme::TextMuted, "INSTALLED DESKTOPS");
    ImGui::Dummy(ImVec2(0, 2.0f * s));

    RenderDesktopCard(state, "##card_deb", "debian12-lxqt",
                      "Debian 12  •  LXQt Desktop", "startlxqt",
                      GetResolutionLabel(state.settings.resolutionIdx),
                      "Turnip/VirGL", true, s);

    ImGui::Dummy(ImVec2(0, 8.0f * s));
    RenderDesktopCard(state, "##card_ubu", "ubuntu24-xfce",
                      "Ubuntu 24.04  •  XFCE Desktop", "startxfce4",
                      "1920x1080", "Software/VirGL", false, s);

    ImGui::Dummy(ImVec2(0, 10.0f * s));

    // Quick Windows .exe highlight card
    if (theme::BeginCard("##card_exe_quick", 92.0f * s, false, s)) {
        ImGui::TextColored(theme::Cyan, "WINDOWS .EXE SUPPORT (WINE + BOX64)");
        ImGui::TextColored(theme::TextMuted, "%zu .exe app(s) added  •  Run installers & desktop tools",
                           state.exeApps.size());
        ImGui::SameLine(ImGui::GetWindowWidth() - 125.0f * s);
        if (ImGui::Button("Open .EXE", ImVec2(105.0f * s, 36.0f * s))) {
            state.activeTab = Tab::ExeApps;
        }
    }
    theme::EndCard();

    ImGui::Dummy(ImVec2(0, 10.0f * s));
    ImGui::TextColored(theme::TextMuted, "QUICK SETTINGS");

    float halfW = (ImGui::GetContentRegionAvail().x - 10.0f * s) * 0.5f;
    char gpuLabel[64];
    std::snprintf(gpuLabel, sizeof(gpuLabel), "GPU: %s", GetGpuModeLabel(state.settings.gpuModeIdx));
    if (ImGui::Button(gpuLabel, ImVec2(halfW, 42.0f * s))) {
        state.settings.gpuModeIdx = (state.settings.gpuModeIdx + 1) % 4;
    }
    ImGui::SameLine();
    if (ImGui::Button(state.settings.audioEnabled ? "Audio: ON (Oboe)" : "Audio: OFF",
                      ImVec2(halfW, 42.0f * s))) {
        state.settings.audioEnabled = !state.settings.audioEnabled;
    }

    if (ImGui::Button(state.settings.trackpadMode ? "Input: Trackpad" : "Input: Direct Touch",
                      ImVec2(halfW, 42.0f * s))) {
        state.settings.trackpadMode = !state.settings.trackpadMode;
    }
    ImGui::SameLine();
    if (ImGui::Button(state.settings.box64Dynarec ? "Box64 Dynarec: ON" : "Box64 Dynarec: OFF",
                      ImVec2(halfW, 42.0f * s))) {
        state.settings.box64Dynarec = !state.settings.box64Dynarec;
    }

    ImGui::Dummy(ImVec2(0, 10.0f * s));
    ImGui::TextColored(theme::TextMuted, "STORAGE");
    if (theme::BeginCard("##card_storage", 76.0f * s, false, s)) {
        float total = state.telemetry.storageUsedGb + state.telemetry.storageFreeGb;
        float frac = (total > 0.01f) ? (state.telemetry.storageUsedGb / total) : 0.1f;
        ImGui::ProgressBar(frac, ImVec2(-1.0f, 12.0f * s), "");
        ImGui::TextColored(theme::TextMuted, "%.1f GB used  •  %.1f GB free",
                           state.telemetry.storageUsedGb, state.telemetry.storageFreeGb);
    }
    theme::EndCard();

    ImGui::EndChild();
}

} // namespace deskbox::ui
