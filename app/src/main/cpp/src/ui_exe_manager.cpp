#include "ui_renderer.h"
#include "theme.h"

#include "imgui.h"
#include <cstdio>

namespace deskbox::ui {

void RenderExeManagerTab(AppState& state, float contentHeight) {
    const float s = state.uiScale;
    ImGui::BeginChild("##exe_scroll", ImVec2(0, contentHeight), false);

    ImGui::SetWindowFontScale(1.25f);
    ImGui::TextColored(theme::TextPrimary(), "Windows .EXE Apps");
    ImGui::SetWindowFontScale(1.0f);
    ImGui::TextColored(theme::TextMuted(), "Wine 11.23 + Box64 v0.4.4 + DXVK prefix launcher");

    ImGui::Dummy(ImVec2(0, 8.0f * s));

    bool hasWine = false;
    for (const auto& p : state.packages) {
        if (p.id == "wine-box64-exe" && p.status == 4) {
            hasWine = true;
            break;
        }
    }

    if (theme::BeginCard("##wine_banner", 104.0f * s, !hasWine, s)) {
        ImGui::TextColored(hasWine ? theme::Emerald() : theme::Amber(),
                           hasWine ? "Wine + Box64 Runtime: READY" : "Wine + Box64 Pack Recommended");
        ImGui::PushTextWrapPos(ImGui::GetWindowWidth() - 18.0f * s);
        ImGui::TextColored(theme::TextMuted(), "Pick any .exe from phone storage to run in desktop mode.");
        ImGui::PopTextWrapPos();
        ImGui::Dummy(ImVec2(0, 4.0f * s));
        float bw = (ImGui::GetContentRegionAvail().x - 10.0f * s) * 0.5f;
        ImGui::PushStyleColor(ImGuiCol_Button, theme::Accent());
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
        if (ImGui::Button("+ Pick .EXE File", ImVec2(bw, 36.0f * s))) {
            state.PushAction("PICK_EXE");
        }
        ImGui::PopStyleColor(2);
        ImGui::SameLine();
        if (ImGui::Button(hasWine ? "Manage Tools" : "Get Wine Pack", ImVec2(bw, 36.0f * s))) {
            state.activeTab = Tab::Tools;
        }
    }
    theme::EndCard();

    ImGui::Dummy(ImVec2(0, 10.0f * s));
    ImGui::TextColored(theme::TextMuted(), "IMPORTED .EXE APPS (%zu)", state.exeApps.size());

    if (state.exeApps.empty()) {
        if (theme::BeginCard("##exe_empty", 112.0f * s, false, s)) {
            ImGui::Dummy(ImVec2(0, 8.0f * s));
            ImGui::TextColored(theme::TextPrimary(), "No .exe apps added yet");
            ImGui::TextWrapped("Tap '+ Pick .EXE File' above or open any .exe file from your File Manager using ZX Desktop.");
        }
        theme::EndCard();
    } else {
        for (size_t i = 0; i < state.exeApps.size(); ++i) {
            const auto& app = state.exeApps[i];
            char cid[64];
            std::snprintf(cid, sizeof(cid), "##exe_card_%zu", i);
            ImGui::PushID(static_cast<int>(i));
            if (theme::BeginCard(cid, 114.0f * s, false, s)) {
                ImGui::SetWindowFontScale(1.06f);
                ImGui::TextColored(theme::TextPrimary(), "%s.exe", app.name.c_str());
                ImGui::SetWindowFontScale(1.0f);
                ImGui::SameLine(ImGui::GetWindowWidth() - 148.0f * s);
                theme::DrawBadge(app.box64Dynarec ? "Box64" : "Interp", theme::Emerald(), s * 0.76f);
                ImGui::SameLine();
                theme::DrawBadge(app.dxvkEnabled ? "DXVK" : "WineD3D", theme::Accent(), s * 0.76f);

                ImGui::TextColored(theme::TextMuted(), "Prefix: %s", app.winePrefix.c_str());
                ImGui::Dummy(ImVec2(0, 4.0f * s));

                float avail = ImGui::GetContentRegionAvail().x;
                ImGui::PushStyleColor(ImGuiCol_Button, theme::Accent());
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
                if (ImGui::Button("Run .EXE", ImVec2(avail - 98.0f * s, 32.0f * s))) {
                    std::string cmd = "LAUNCH_EXE|" + app.id + "|" +
                                      GetGpuModeLabel(state.settings.gpuModeIdx) + "|" +
                                      (state.settings.audioEnabled ? "1" : "0");
                    state.PushAction(cmd);
                }
                ImGui::PopStyleColor(2);
                ImGui::SameLine();
                if (ImGui::Button("Remove", ImVec2(88.0f * s, 32.0f * s))) {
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
