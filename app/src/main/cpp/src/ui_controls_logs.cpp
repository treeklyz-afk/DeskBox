#include "ui_renderer.h"
#include "theme.h"

#include "imgui.h"
#include <cstdio>

namespace deskbox::ui {

void RenderControlsLogsTab(AppState& state, float contentHeight) {
    const float s = state.uiScale;
    ImGui::BeginChild("##controls_scroll", ImVec2(0, contentHeight), false);

    ImGui::SetWindowFontScale(1.28f);
    ImGui::TextColored(theme::TextPrimary, "Controls & Logs");
    ImGui::SetWindowFontScale(1.0f);

    float halfW = (ImGui::GetContentRegionAvail().x - 10.0f * s) * 0.5f;
    if (ImGui::Button("Settings & Controls", ImVec2(halfW, 38.0f * s))) state.controlsSubTab = 0;
    ImGui::SameLine();
    if (ImGui::Button("Live Console Logs", ImVec2(halfW, 38.0f * s))) state.controlsSubTab = 1;

    ImGui::Dummy(ImVec2(0, 8.0f * s));

    if (state.controlsSubTab == 0) {
        if (theme::BeginCard("##ctrl_input", 185.0f * s, false, s)) {
            ImGui::TextColored(theme::Cyan, "TOUCH & MOUSE CONTROLS");
            ImGui::Separator();
            ImGui::Checkbox("Trackpad Mode (smooth laptop cursor)", &state.settings.trackpadMode);
            ImGui::Checkbox("Show floating L / R mouse buttons", &state.settings.showTouchButtons);
            ImGui::SliderFloat("Mouse Speed", &state.settings.mouseSensitivity, 0.5f, 3.0f, "%.1fx");
            if (ImGui::Button("Grant All-Files Storage Access (/sdcard/DeskBox)", ImVec2(-1.0f, 36.0f * s))) {
                state.PushAction("REQUEST_STORAGE");
            }
        }
        theme::EndCard();

        ImGui::Dummy(ImVec2(0, 8.0f * s));
        if (theme::BeginCard("##ctrl_display", 170.0f * s, false, s)) {
            ImGui::TextColored(theme::Cyan, "DISPLAY & GPU ACCELERATION");
            ImGui::Separator();
            const char* resItems[] = { "1280x720 (Balanced)", "1600x900 (Sharp)", "1920x1080 (Full HD)", "960x540 (Fast)" };
            ImGui::Combo("Resolution", &state.settings.resolutionIdx, resItems, 4);
            const char* gpuItems[] = { "Auto (Turnip/VirGL)", "Turnip + Zink (Adreno)", "VirGL (Mali/All)", "LLVMpipe (Software)" };
            ImGui::Combo("GPU Driver", &state.settings.gpuModeIdx, gpuItems, 4);
            ImGui::Checkbox("Enable Box64 Dynarec (Fast x86_64 JIT)", &state.settings.box64Dynarec);
        }
        theme::EndCard();

        ImGui::Dummy(ImVec2(0, 8.0f * s));
        if (theme::BeginCard("##ctrl_hw", 160.0f * s, false, s)) {
            ImGui::TextColored(theme::Cyan, "DEVICE HARDWARE");
            ImGui::Separator();
            ImGui::Text("Device: %s", state.telemetry.deviceModel.c_str());
            ImGui::Text("OS: %s  •  ABI: %s", state.telemetry.androidVersion.c_str(), state.telemetry.abi.c_str());
            ImGui::Text("GPU: %s", state.telemetry.gpuRenderer.c_str());
            ImGui::TextColored(theme::Emerald, "Recommended: %s", state.telemetry.recommendedGpu.c_str());
        }
        theme::EndCard();
    } else {
        float logH = contentHeight - 140.0f * s;
        if (logH < 180.0f * s) logH = 180.0f * s;
        if (theme::BeginCard("##log_box", logH, false, s)) {
            ImGui::BeginChild("##log_inner", ImVec2(0, logH - 24.0f * s), false, ImGuiWindowFlags_HorizontalScrollbar);
            for (const auto& line : state.logs) {
                ImVec4 col = theme::TextPrimary;
                if (line.find("[Error]") != std::string::npos || line.find("Error") != std::string::npos)
                    col = theme::Danger;
                else if (line.find("[GPU]") != std::string::npos || line.find("[Wine]") != std::string::npos)
                    col = theme::Cyan;
                else if (line.find("[Packages]") != std::string::npos || line.find("successfully") != std::string::npos)
                    col = theme::Emerald;
                ImGui::TextColored(col, "%s", line.c_str());
            }
            if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 20.0f) {
                ImGui::SetScrollHereY(1.0f);
            }
            ImGui::EndChild();
        }
        theme::EndCard();

        ImGui::Dummy(ImVec2(0, 6.0f * s));
        float inputW = ImGui::GetContentRegionAvail().x - 88.0f * s;
        ImGui::SetNextItemWidth(inputW);
        if (ImGui::InputText("##sh_cmd", state.shellInput, sizeof(state.shellInput),
                             ImGuiInputTextFlags_EnterReturnsTrue)) {
            if (state.shellInput[0] != '\0') {
                state.PushAction(std::string("SHELL_CMD|") + state.shellInput);
                state.shellInput[0] = '\0';
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Run", ImVec2(78.0f * s, 38.0f * s))) {
            if (state.shellInput[0] != '\0') {
                state.PushAction(std::string("SHELL_CMD|") + state.shellInput);
                state.shellInput[0] = '\0';
            }
        }
    }

    ImGui::EndChild();
}

} // namespace deskbox::ui
