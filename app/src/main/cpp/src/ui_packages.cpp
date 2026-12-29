#include "ui_renderer.h"
#include "theme.h"

#include "imgui.h"
#include <cstdio>

namespace deskbox::ui {

void RenderPackagesTab(AppState& state, float contentHeight) {
    const float s = state.uiScale;
    ImGui::BeginChild("##packages_scroll", ImVec2(0, contentHeight), false);

    ImGui::SetWindowFontScale(1.25f);
    ImGui::TextColored(theme::TextPrimary, "Packages");
    ImGui::SetWindowFontScale(1.0f);
    ImGui::SameLine(ImGui::GetWindowWidth() - 210.0f * s);
    ImGui::PushStyleColor(ImGuiCol_Button, theme::Cyan);
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.04f, 0.08f, 0.12f, 1.0f));
    if (ImGui::Button("Download All", ImVec2(106.0f * s, 32.0f * s))) {
        state.PushAction("DOWNLOAD_ALL|debian12-lxqt");
    }
    ImGui::PopStyleColor(2);
    ImGui::SameLine();
    if (ImGui::Button("Refresh", ImVec2(86.0f * s, 32.0f * s))) {
        state.PushAction("REFRESH_MANIFEST");
    }

    // Core built-in health badges
    ImGui::Dummy(ImVec2(0, 4.0f * s));
    theme::DrawBadge(state.core.hasBox64 ? "Box64 OK" : "Box64 --",
                     state.core.hasBox64 ? theme::Emerald : theme::Amber, s * 0.76f);
    ImGui::SameLine();
    theme::DrawBadge(state.core.hasProot ? "PRoot OK" : "PRoot --",
                     state.core.hasProot ? theme::Emerald : theme::Amber, s * 0.76f);
    ImGui::SameLine();
    theme::DrawBadge(state.storageGranted ? "Files OK" : "Files Lock",
                     state.storageGranted ? theme::Emerald : theme::Amber, s * 0.76f);

    ImGui::Dummy(ImVec2(0, 8.0f * s));

    for (size_t i = 0; i < state.packages.size(); ++i) {
        const auto& pkg = state.packages[i];
        char cid[64];
        std::snprintf(cid, sizeof(cid), "##pkg_card_%zu", i);
        bool isActive = (pkg.status == 1 || pkg.status == 3);
        float cardH = (isActive || pkg.status == 5) ? 140.0f * s : 116.0f * s;

        ImGui::PushID(static_cast<int>(i));
        if (theme::BeginCard(cid, cardH, pkg.recommended || isActive || pkg.status == 4, s)) {
            ImGui::PushTextWrapPos(ImGui::GetWindowWidth() - 96.0f * s);
            ImGui::TextColored(theme::TextPrimary, "%s", pkg.name.c_str());
            ImGui::PopTextWrapPos();
            ImGui::SameLine(ImGui::GetWindowWidth() - 90.0f * s);
            char sz[32];
            std::snprintf(sz, sizeof(sz), "%d MB", pkg.sizeMb);
            theme::DrawBadge(sz, theme::TextMuted, s * 0.76f);

            ImGui::PushTextWrapPos(ImGui::GetWindowWidth() - 18.0f * s);
            ImGui::TextColored(theme::TextMuted, "%s", pkg.description.c_str());
            ImGui::PopTextWrapPos();

            ImGui::Dummy(ImVec2(0, 4.0f * s));

            if (pkg.status == 1) { // Downloading
                char ov[64];
                std::snprintf(ov, sizeof(ov), "%.1f/%d MB | %.1f MB/s (%.0f%%)",
                              pkg.downloadedMb, pkg.sizeMb, pkg.speedMbps, pkg.progress * 100.0f);
                ImGui::ProgressBar(pkg.progress,
                                   ImVec2(ImGui::GetContentRegionAvail().x - 94.0f * s, 30.0f * s), ov);
                ImGui::SameLine();
                if (ImGui::Button("Pause", ImVec2(84.0f * s, 30.0f * s))) {
                    state.PushAction("PAUSE|" + pkg.id);
                }
            } else if (pkg.status == 3) { // Extracting
                char ov[80];
                if (!pkg.errorMsg.empty()) {
                    std::snprintf(ov, sizeof(ov), "%s | %.0f%%", pkg.errorMsg.c_str(), pkg.progress * 100.0f);
                } else {
                    std::snprintf(ov, sizeof(ov), "Extracting... %.0f%%", pkg.progress * 100.0f);
                }
                ImGui::ProgressBar(pkg.progress, ImVec2(-1.0f, 30.0f * s), ov);
            } else if (pkg.status == 4) { // Installed
                if (pkg.category == "desktop") {
                    ImGui::PushStyleColor(ImGuiCol_Button, theme::Emerald);
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.02f, 0.08f, 0.05f, 1.0f));
                    if (ImGui::Button("Enter Desktop", ImVec2(ImGui::GetContentRegionAvail().x - 96.0f * s, 32.0f * s))) {
                        std::string cmd = "LAUNCH_DESKTOP|" + pkg.id + "|" + pkg.desktopCmd + "|" +
                                          GetResolutionLabel(state.settings.resolutionIdx) + "|" +
                                          GetGpuModeLabel(state.settings.gpuModeIdx) + "|" +
                                          (state.settings.audioEnabled ? "1" : "0") + "|" +
                                          (state.settings.box64Dynarec ? "1" : "0");
                        state.PushAction(cmd);
                    }
                    ImGui::PopStyleColor(2);
                } else {
                    theme::DrawBadge("Installed", theme::Emerald, s * 0.82f);
                }
                ImGui::SameLine(ImGui::GetWindowWidth() - 96.0f * s);
                if (ImGui::Button("Remove", ImVec2(80.0f * s, 32.0f * s))) {
                    state.PushAction("UNINSTALL|" + pkg.id);
                }
            } else {
                if (pkg.recommended) {
                    theme::DrawBadge("Core Pack", theme::Emerald, s * 0.74f);
                } else if (pkg.category == "windows") {
                    theme::DrawBadge(".EXE", theme::Amber, s * 0.74f);
                } else if (pkg.category == "gpu") {
                    theme::DrawBadge("GPU", theme::Cyan, s * 0.74f);
                } else {
                    theme::DrawBadge("Optional", theme::TextMuted, s * 0.74f);
                }
                ImGui::SameLine(ImGui::GetWindowWidth() - 120.0f * s);
                ImGui::PushStyleColor(ImGuiCol_Button, theme::Cyan);
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.04f, 0.08f, 0.12f, 1.0f));
                const char* btnTxt = (pkg.status == 2) ? "Resume" : (pkg.status == 5 ? "Retry" : "Download");
                if (ImGui::Button(btnTxt, ImVec2(104.0f * s, 32.0f * s))) {
                    state.PushAction("DOWNLOAD|" + pkg.id);
                }
                ImGui::PopStyleColor(2);
            }

            if (pkg.status == 5 && !pkg.errorMsg.empty()) {
                ImGui::PushTextWrapPos(ImGui::GetWindowWidth() - 16.0f * s);
                ImGui::TextColored(theme::Danger, "%s", pkg.errorMsg.c_str());
                ImGui::PopTextWrapPos();
            }
        }
        theme::EndCard();
        ImGui::PopID();
        ImGui::Dummy(ImVec2(0, 6.0f * s));
    }

    ImGui::EndChild();
}

} // namespace deskbox::ui
