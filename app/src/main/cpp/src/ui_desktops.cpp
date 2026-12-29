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
    const float cardH = (downloading || extracting || hasError) ? 148.0f * s : 122.0f * s;

    ImGui::PushID(pkgId);
    if (theme::BeginCard(cardId, cardH, installed || downloading || extracting, s)) {
        ImGui::SetWindowFontScale(1.06f);
        ImGui::TextColored(theme::TextPrimary, "%s", title);
        ImGui::SetWindowFontScale(1.0f);

        ImGui::SameLine(ImGui::GetWindowWidth() - 108.0f * s);
        if (installed) theme::DrawBadge("Ready", theme::Emerald, s * 0.78f);
        else if (downloading) theme::DrawBadge("Loading", theme::Cyan, s * 0.74f);
        else if (extracting) theme::DrawBadge("Extract", theme::Amber, s * 0.74f);
        else theme::DrawBadge("Setup", theme::TextMuted, s * 0.74f);

        ImGui::Dummy(ImVec2(0, 6.0f * s));
        float btnW = ImGui::GetContentRegionAvail().x;

        if (installed) {
            ImGui::PushStyleColor(ImGuiCol_Button, theme::Emerald);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.10f, 0.82f, 0.58f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.03f, 0.08f, 0.06f, 1.0f));
            if (ImGui::Button("ENTER DESKTOP", ImVec2(btnW, 44.0f * s))) {
                std::string cmd = std::string("LAUNCH_DESKTOP|") + pkgId + "|" + defaultCmd + "|" +
                                  GetResolutionLabel(state.settings.resolutionIdx) + "|" +
                                  GetGpuModeLabel(state.settings.gpuModeIdx) + "|" +
                                  (state.settings.audioEnabled ? "1" : "0") + "|" +
                                  (state.settings.box64Dynarec ? "1" : "0");
                state.PushAction(cmd);
            }
            ImGui::PopStyleColor(3);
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
            char dlLabel[64];
            std::snprintf(dlLabel, sizeof(dlLabel), "%s (%d MB)",
                          paused ? "Resume Pack" : (hasError ? "Retry Pack" : "Download Pack"), sizeMb);
            ImGui::PushStyleColor(ImGuiCol_Button, theme::Cyan);
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.04f, 0.08f, 0.12f, 1.0f));
            if (ImGui::Button(dlLabel, ImVec2(btnW, 42.0f * s))) {
                state.PushAction(std::string("DOWNLOAD|") + pkgId);
            }
            ImGui::PopStyleColor(2);
            if (hasError && !pkg->errorMsg.empty()) {
                ImGui::PushTextWrapPos(ImGui::GetWindowWidth() - 16.0f * s);
                ImGui::TextColored(theme::Danger, "%s", pkg->errorMsg.c_str());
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

    // Clean minimal header
    ImGui::SetWindowFontScale(1.30f);
    ImGui::TextColored(theme::TextPrimary, "DeskBox");
    ImGui::SetWindowFontScale(1.0f);

    char ramBuf[48];
    std::snprintf(ramBuf, sizeof(ramBuf), "%.1f/%.1f GB",
                  state.telemetry.ramUsedMb / 1024.0f,
                  state.telemetry.ramTotalMb / 1024.0f);
    ImGui::SameLine(ImGui::GetWindowWidth() - ImGui::CalcTextSize(ramBuf).x - 28.0f * s);
    theme::DrawBadge(ramBuf, theme::Cyan, s * 0.78f);

    ImGui::Dummy(ImVec2(0, 6.0f * s));

    // Hero ENTER DESKTOP or Download All Resources banner
    const PackageInfo* deb = FindPkg(state, "debian12-lxqt");
    const PackageInfo* ubu = FindPkg(state, "ubuntu24-xfce");
    const bool anyReady = (deb && deb->status == 4) || (ubu && ubu->status == 4);
    if (anyReady) {
        const char* primaryId = (deb && deb->status == 4) ? "debian12-lxqt" : "ubuntu24-xfce";
        const char* primaryCmd = (deb && deb->status == 4) ? "startlxqt" : "startxfce4";
        const char* primaryLabel = (deb && deb->status == 4) ? "Debian 12 | LXQt Ready" : "Ubuntu 24.04 | XFCE Ready";
        if (theme::BeginCard("##hero_enter", 96.0f * s, true, s)) {
            ImGui::TextColored(theme::Emerald, "PC READY - %s", primaryLabel);
            ImGui::Dummy(ImVec2(0, 4.0f * s));
            ImGui::PushStyleColor(ImGuiCol_Button, theme::Emerald);
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.02f, 0.08f, 0.05f, 1.0f));
            if (ImGui::Button("ENTER DESKTOP NOW", ImVec2(-1.0f, 44.0f * s))) {
                std::string cmd = std::string("LAUNCH_DESKTOP|") + primaryId + "|" + primaryCmd + "|" +
                                  GetResolutionLabel(state.settings.resolutionIdx) + "|" +
                                  GetGpuModeLabel(state.settings.gpuModeIdx) + "|" +
                                  (state.settings.audioEnabled ? "1" : "0") + "|" +
                                  (state.settings.box64Dynarec ? "1" : "0");
                state.PushAction(cmd);
            }
            ImGui::PopStyleColor(2);
        }
        theme::EndCard();
        ImGui::Dummy(ImVec2(0, 8.0f * s));
    } else {
        if (theme::BeginCard("##hero_setup", 96.0f * s, true, s)) {
            ImGui::TextColored(theme::Cyan, "FIRST-TIME RESOURCES");
            ImGui::Dummy(ImVec2(0, 4.0f * s));
            ImGui::PushStyleColor(ImGuiCol_Button, theme::Cyan);
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.04f, 0.08f, 0.12f, 1.0f));
            if (ImGui::Button("DOWNLOAD ALL DESKTOP TOOLS", ImVec2(-1.0f, 42.0f * s))) {
                state.PushAction("DOWNLOAD_ALL|debian12-lxqt");
                state.activeTab = Tab::Packages;
            }
            ImGui::PopStyleColor(2);
        }
        theme::EndCard();
        ImGui::Dummy(ImVec2(0, 8.0f * s));
    }

    // Clean File Access Permission strip
    if (!state.storageGranted) {
        if (theme::BeginCard("##perm_strip", 78.0f * s, false, s)) {
            ImGui::TextColored(theme::Amber, "File Access Required");
            ImGui::SameLine(ImGui::GetWindowWidth() - 144.0f * s);
            ImGui::PushStyleColor(ImGuiCol_Button, theme::Amber);
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.08f, 0.05f, 0.01f, 1.0f));
            if (ImGui::Button("Grant Access", ImVec2(128.0f * s, 34.0f * s))) {
                state.PushAction("REQUEST_STORAGE");
            }
            ImGui::PopStyleColor(2);
            ImGui::TextColored(theme::TextMuted, "Enables /sdcard/DeskBox & .exe picker");
        }
        theme::EndCard();
        ImGui::Dummy(ImVec2(0, 8.0f * s));
    }

    ImGui::TextColored(theme::TextMuted, "DESKTOPS");
    ImGui::Dummy(ImVec2(0, 2.0f * s));
    RenderDesktopCard(state, "##card_deb", "debian12-lxqt", "Debian 12 | LXQt", "startlxqt", s);
    ImGui::Dummy(ImVec2(0, 8.0f * s));
    RenderDesktopCard(state, "##card_ubu", "ubuntu24-xfce", "Ubuntu 24.04 | XFCE", "startxfce4", s);

    ImGui::Dummy(ImVec2(0, 10.0f * s));
    ImGui::TextColored(theme::TextMuted, "QUICK CONTROLS");
    float halfW = (ImGui::GetContentRegionAvail().x - 10.0f * s) * 0.5f;
    char gpuLabel[48];
    std::snprintf(gpuLabel, sizeof(gpuLabel), "GPU: %s", GetGpuModeLabel(state.settings.gpuModeIdx));
    if (ImGui::Button(gpuLabel, ImVec2(halfW, 40.0f * s))) {
        state.settings.gpuModeIdx = (state.settings.gpuModeIdx + 1) % 4;
    }
    ImGui::SameLine();
    if (ImGui::Button(state.settings.trackpadMode ? "Mouse: Trackpad" : "Mouse: Touch",
                      ImVec2(halfW, 40.0f * s))) {
        state.settings.trackpadMode = !state.settings.trackpadMode;
    }

    if (ImGui::Button(state.settings.box64Dynarec ? "Box64: ON" : "Box64: OFF",
                      ImVec2(halfW, 40.0f * s))) {
        state.settings.box64Dynarec = !state.settings.box64Dynarec;
    }
    ImGui::SameLine();
    char exeBtn[48];
    std::snprintf(exeBtn, sizeof(exeBtn), ".EXE Apps (%zu)", state.exeApps.size());
    if (ImGui::Button(exeBtn, ImVec2(halfW, 40.0f * s))) {
        state.activeTab = Tab::ExeApps;
    }

    ImGui::Dummy(ImVec2(0, 10.0f * s));
    if (theme::BeginCard("##card_storage", 64.0f * s, false, s)) {
        float total = state.telemetry.storageUsedGb + state.telemetry.storageFreeGb;
        float frac = (total > 0.01f) ? (state.telemetry.storageUsedGb / total) : 0.1f;
        ImGui::ProgressBar(frac, ImVec2(-1.0f, 10.0f * s), "");
        ImGui::TextColored(theme::TextMuted, "Free: %.1f GB | Files: %s",
                           state.telemetry.storageFreeGb,
                           state.storageGranted ? "Allowed" : "Locked");
    }
    theme::EndCard();

    ImGui::EndChild();
}

} // namespace deskbox::ui
