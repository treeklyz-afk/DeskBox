#include "ui_renderer.h"
#include "theme.h"

#include "imgui.h"
#include <cstdio>

namespace deskbox::ui {

void RenderExeManagerTab(AppState& state, float contentHeight) {
    const float s = state.uiScale;
    ImGui::BeginChild("##exe_scroll", ImVec2(0, contentHeight), false);

    ImGui::SetWindowFontScale(1.28f);
    ImGui::TextColored(theme::TextPrimary, "Windows .EXE Launcher");
    ImGui::SetWindowFontScale(1.0f);
    ImGui::TextColored(theme::TextMuted, "Wine + Box64 Dynarec + DXVK prefix support");

    ImGui::Dummy(ImVec2(0, 8.0f * s));

    // Check if Wine pack is installed
    bool hasWine = false;
    for (const auto& p : state.packages) {
        if (p.id == "wine-box64-exe" && p.status == 4) {
            hasWine = true;
            break;
        }
    }

    if (theme::BeginCard("##wine_banner", 104.0f * s, !hasWine, s)) {
        ImGui::TextColored(hasWine ? theme::Emerald : theme::Amber,
                           hasWine ? "Wine + Box64 Runtime: INSTALLED" : "Wine + Box64 Pack Needed for Full .exe Execution");
        ImGui::TextColored(theme::TextMuted,
                           "You can import .exe files now; install Wine+Box64 from Packages to run natively.");
        ImGui::Dummy(ImVec2(0, 4.0f * s));
        float bw = (ImGui::GetContentRegionAvail().x - 10.0f * s) * 0.5f;
        ImGui::PushStyleColor(ImGuiCol_Button, theme::Cyan);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.04f, 0.08f, 0.12f, 1.0f));
        if (ImGui::Button("+ Install / Pick .EXE", ImVec2(bw, 38.0f * s))) {
            state.PushAction("PICK_EXE");
        }
        ImGui::PopStyleColor(2);
        ImGui::SameLine();
        if (ImGui::Button(hasWine ? "Manage Wine Pack" : "Get Wine Pack", ImVec2(bw, 38.0f * s))) {
            state.activeTab = Tab::Packages;
        }
    }
    theme::EndCard();

    ImGui::Dummy(ImVec2(0, 10.0f * s));
    ImGui::TextColored(theme::TextMuted, "ADDED WINDOWS APPS (%zu)", state.exeApps.size());

    if (state.exeApps.empty()) {
        if (theme::BeginCard("##exe_empty", 130.0f * s, false, s)) {
            ImGui::Dummy(ImVec2(0, 12.0f * s));
            ImGui::TextColored(theme::TextPrimary, "No .exe apps imported yet");
            ImGui::TextColored(theme::TextMuted, "Tap '+ Install / Pick .EXE' above or open any .exe file from your");
            ImGui::TextColored(theme::TextMuted, "phone's File Manager using DeskBox.");
        }
        theme::EndCard();
    } else {
        for (size_t i = 0; i < state.exeApps.size(); ++i) {
            const auto& app = state.exeApps[i];
            char cid[64];
            std::snprintf(cid, sizeof(cid), "##exe_card_%zu", i);
            ImGui::PushID(static_cast<int>(i));
            if (theme::BeginCard(cid, 118.0f * s, false, s)) {
                ImGui::SetWindowFontScale(1.08f);
                ImGui::TextColored(theme::TextPrimary, "%s.exe", app.name.c_str());
                ImGui::SetWindowFontScale(1.0f);
                ImGui::SameLine(ImGui::GetWindowWidth() - 150.0f * s);
                theme::DrawBadge(app.box64Dynarec ? "Box64" : "Interp", theme::Emerald, s * 0.78f);
                ImGui::SameLine();
                theme::DrawBadge(app.dxvkEnabled ? "DXVK" : "WineD3D", theme::Cyan, s * 0.78f);

                ImGui::TextColored(theme::TextMuted, "Prefix: %s", app.winePrefix.c_str());
                ImGui::Dummy(ImVec2(0, 6.0f * s));

                float avail = ImGui::GetContentRegionAvail().x;
                ImGui::PushStyleColor(ImGuiCol_Button, theme::Cyan);
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.04f, 0.08f, 0.12f, 1.0f));
                if (ImGui::Button("Run .EXE", ImVec2(avail - 102.0f * s, 34.0f * s))) {
                    std::string cmd = "LAUNCH_EXE|" + app.id + "|" +
                                      GetGpuModeLabel(state.settings.gpuModeIdx) + "|" +
                                      (state.settings.audioEnabled ? "1" : "0");
                    state.PushAction(cmd);
                }
                ImGui::PopStyleColor(2);
                ImGui::SameLine();
                if (ImGui::Button("Remove", ImVec2(92.0f * s, 34.0f * s))) {
                    state.PushAction("REMOVE_EXE|" + app.id);
                }
            }
            theme::EndCard();
            ImGui::PopID();
            ImGui::Dummy(ImVec2(0, 6.0f * s));
        }
    }

    ImGui::EndChild();
}

} // namespace deskbox::ui
