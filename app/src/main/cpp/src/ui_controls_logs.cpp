#include "ui_renderer.h"
#include "theme.h"

#include "imgui.h"
#include <cstdio>

namespace deskbox::ui {

void RenderControlsLogsTab(AppState& state, float contentHeight) {
    const float s = state.uiScale;
    ImGui::BeginChild("##controls_scroll", ImVec2(0, contentHeight), false);

    ImGui::SetWindowFontScale(1.25f);
    ImGui::TextColored(theme::TextPrimary(), "More & Controls");
    ImGui::SetWindowFontScale(1.0f);

    float thirdW = (ImGui::GetContentRegionAvail().x - 16.0f * s) / 3.0f;
    if (ImGui::Button("Settings", ImVec2(thirdW, 36.0f * s))) state.moreSubTab = 0;
    ImGui::SameLine(0, 8.0f * s);
    if (ImGui::Button("Terminal", ImVec2(thirdW, 36.0f * s))) state.moreSubTab = 1;
    ImGui::SameLine(0, 8.0f * s);
    if (ImGui::Button(".EXE Apps", ImVec2(thirdW, 36.0f * s))) state.moreSubTab = 2;

    ImGui::Dummy(ImVec2(0, 8.0f * s));

    if (state.moreSubTab == 2) {
        RenderExeManagerTab(state, contentHeight - 92.0f * s);
    } else if (state.moreSubTab == 0) {
        if (theme::BeginCard("##ctrl_input", 224.0f * s, false, s)) {
            ImGui::TextColored(theme::Accent(), "CROSSHAIR & TOUCH CONTROLS");
            ImGui::Separator();
            ImGui::Checkbox("Smooth Crosshair / Trackpad Mode", &state.settings.trackpadMode);
            ImGui::Checkbox("Show L / R Mouse Buttons", &state.settings.showTouchButtons);
            const char* chItems[] = { "Precision Crosshair", "PC Arrow Cursor", "Hybrid Glowing Dot" };
            ImGui::Combo("Cursor Style", &state.settings.crosshairStyle, chItems, 3);
            ImGui::SliderFloat("Cursor Speed", &state.settings.mouseSensitivity, 0.5f, 3.0f, "%.2fx");
            if (ImGui::Button(state.storageGranted ? "File Access Granted (/sdcard/DeskBox)" : "Grant File Access Permission",
                              ImVec2(-1.0f, 36.0f * s))) {
                state.PushAction("REQUEST_STORAGE");
            }
        }
        theme::EndCard();

        ImGui::Dummy(ImVec2(0, 8.0f * s));
        if (theme::BeginCard("##ctrl_display", 174.0f * s, false, s)) {
            ImGui::TextColored(theme::Accent(), "DISPLAY & PERFORMANCE");
            ImGui::Separator();
            const char* resItems[] = { "1280x720 (Balanced)", "1600x900 (Sharp)", "1920x1080 (Full HD)", "960x540 (Fast)" };
            ImGui::Combo("Resolution", &state.settings.resolutionIdx, resItems, 4);
            const char* gpuItems[] = { "Auto (Turnip/VirGL)", "Turnip + Zink (Adreno)", "VirGL (Mali/All)", "LLVMpipe (Software)" };
            ImGui::Combo("GPU Driver", &state.settings.gpuModeIdx, gpuItems, 4);
            ImGui::Checkbox("Enable Box64 Dynarec (Fast JIT)", &state.settings.box64Dynarec);
        }
        theme::EndCard();

        ImGui::Dummy(ImVec2(0, 8.0f * s));
        if (theme::BeginCard("##ctrl_hw", 148.0f * s, false, s)) {
            ImGui::TextColored(theme::Accent(), "DEVICE & STORAGE");
            ImGui::Separator();
            ImGui::Text("Device: %s", state.telemetry.deviceModel.c_str());
            ImGui::Text("OS: %s | ABI: %s", state.telemetry.androidVersion.c_str(), state.telemetry.abi.c_str());
            ImGui::Text("GPU: %s", state.telemetry.gpuRenderer.c_str());
            ImGui::TextColored(theme::Emerald(), "Free: %.1f GB | RAM: %.1f/%.1f GB",
                               state.telemetry.storageFreeGb,
                               state.telemetry.ramUsedMb / 1024.0f,
                               state.telemetry.ramTotalMb / 1024.0f);
        }
        theme::EndCard();
    } else {
        float logH = contentHeight - 148.0f * s;
        if (logH < 180.0f * s) logH = 180.0f * s;
        if (theme::BeginCard("##log_box", logH, false, s)) {
            ImGui::BeginChild("##log_inner", ImVec2(0, logH - 22.0f * s), false, ImGuiWindowFlags_HorizontalScrollbar);
            for (const auto& line : state.logs) {
                ImVec4 col = theme::TextPrimary();
                if (line.find("[Error]") != std::string::npos || line.find("Error") != std::string::npos)
                    col = theme::Danger();
                else if (line.find("[GPU]") != std::string::npos || line.find("[Wine]") != std::string::npos)
                    col = theme::Accent();
                else if (line.find("[Packages]") != std::string::npos || line.find("successfully") != std::string::npos)
                    col = theme::Emerald();
                ImGui::TextColored(col, "%s", line.c_str());
            }
            if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 20.0f) {
                ImGui::SetScrollHereY(1.0f);
            }
            ImGui::EndChild();
        }
        theme::EndCard();

        ImGui::Dummy(ImVec2(0, 6.0f * s));
        float inputW = ImGui::GetContentRegionAvail().x - 86.0f * s;
        ImGui::SetNextItemWidth(inputW);
        if (ImGui::InputText("##sh_cmd", state.shellInput, sizeof(state.shellInput),
                             ImGuiInputTextFlags_EnterReturnsTrue)) {
            if (state.shellInput[0] != '\0') {
                state.PushAction(std::string("SHELL_CMD|") + state.shellInput);
                state.shellInput[0] = '\0';
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Run", ImVec2(76.0f * s, 38.0f * s))) {
            if (state.shellInput[0] != '\0') {
                state.PushAction(std::string("SHELL_CMD|") + state.shellInput);
                state.shellInput[0] = '\0';
            }
        }
    }

    ImGui::EndChild();
}

} // namespace deskbox::ui
