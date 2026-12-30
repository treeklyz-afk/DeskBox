#include "ui_renderer.h"
#include "theme.h"

#include "imgui.h"
#include <cstdio>

namespace deskbox::ui {

void RenderExeManagerTab(AppState& state, float contentHeight) {
    const float s = state.uiScale;
    ImGui::BeginChild("##exe_scroll", ImVec2(0, contentHeight), false);

    ImGui::SetWindowFontScale(1.22f);
    ImGui::TextColored(theme::TextPrimary(), "Windows .EXE & C++ RE Scanner");
    ImGui::SetWindowFontScale(1.0f);
    ImGui::TextColored(theme::TextMuted(), "2-Tap Install Wizard + Wine 11.23 + Box64 + Auto Binary Analyzer");

    ImGui::Dummy(ImVec2(0, 8.0f * s));

    bool hasWine = false;
    for (const auto& p : state.packages) {
        if (p.id == "wine-box64-exe" && p.status == 4) {
            hasWine = true;
            break;
        }
    }

    if (theme::BeginCard("##wine_banner", 118.0f * s, true, s)) {
        ImGui::TextColored(hasWine ? theme::Emerald() : theme::Amber(),
                           hasWine ? "Wine 11.23 + Box64 Runtime: READY" : "Wine 11.23 (96 MB On-Demand Pack)");
        ImGui::PushTextWrapPos(ImGui::GetWindowWidth() - 18.0f * s);
        ImGui::TextColored(theme::TextMuted(), "2-tap any .exe/.msi in Android Files or scan any .so/.elf/.exe below.");
        ImGui::PopTextWrapPos();
        ImGui::Dummy(ImVec2(0, 6.0f * s));
        float bw = (ImGui::GetContentRegionAvail().x - 10.0f * s) * 0.5f;
        ImGui::PushStyleColor(ImGuiCol_Button, theme::Accent());
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
        if (ImGui::Button("+ Install .EXE/.MSI", ImVec2(bw, 38.0f * s))) {
            state.PushAction("PICK_EXE");
        }
        ImGui::PopStyleColor(2);
        ImGui::SameLine();
        if (ImGui::Button("C++ RE Scan File", ImVec2(bw, 38.0f * s))) {
            state.PushAction("PICK_RE_FILE");
        }
    }
    theme::EndCard();

    if (state.reHasReport) {
        ImGui::Dummy(ImVec2(0, 8.0f * s));
        if (theme::BeginCard("##re_report_card", 184.0f * s, true, s)) {
            ImGui::TextColored(theme::Accent(), "C++ RE AUTO-DETECT REPORT");
            ImGui::SameLine(ImGui::GetWindowWidth() - 122.0f * s);
            theme::DrawBadge(state.rePacked ? "PACKED!" : "CLEAN",
                             state.rePacked ? theme::Amber() : theme::Emerald(), s * 0.72f);
            ImGui::Separator();
            ImGui::Text("Format: %s", state.reFormat.c_str());
            ImGui::Text("Arch:   %s | Entry: %s", state.reArch.c_str(), state.reEntry.c_str());
            ImGui::Text("Size:   %.1f KB | Entropy: %.2f / 8.0",
                        state.reSizeBytes / 1024.0, state.reEntropy);
            if (!state.reSections.empty()) {
                ImGui::TextWrapped("Sections: %s", state.reSections.c_str());
            }
            ImGui::TextColored(theme::Emerald(), "Compat: %s", state.reCompat.c_str());
            if (!state.reStrings.empty()) {
                ImGui::TextColored(theme::TextMuted(), "Hints: %.72s", state.reStrings.c_str());
            }
        }
        theme::EndCard();
    }

    ImGui::Dummy(ImVec2(0, 10.0f * s));
    ImGui::TextColored(theme::TextMuted(), "INSTALLED .EXE APPS (%zu)", state.exeApps.size());

    if (state.exeApps.empty()) {
        if (theme::BeginCard("##exe_empty", 104.0f * s, false, s)) {
            ImGui::Dummy(ImVec2(0, 6.0f * s));
            ImGui::TextColored(theme::TextPrimary(), "No .exe apps installed yet");
            ImGui::TextWrapped("Tap '+ Install .EXE/.MSI' above or 2-tap any .exe file in your File Manager to launch the Install Wizard!");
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
                ImGui::TextColored(theme::TextPrimary(), "%s", app.name.c_str());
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
