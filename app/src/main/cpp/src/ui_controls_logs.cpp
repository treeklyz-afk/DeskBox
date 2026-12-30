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

    float qW = (ImGui::GetContentRegionAvail().x - 18.0f * s) / 4.0f;
    if (ImGui::Button("Settings", ImVec2(qW, 36.0f * s))) state.moreSubTab = 0;
    ImGui::SameLine(0, 6.0f * s);
    if (ImGui::Button("Terminal", ImVec2(qW, 36.0f * s))) state.moreSubTab = 1;
    ImGui::SameLine(0, 6.0f * s);
    if (ImGui::Button(".EXE/RE", ImVec2(qW, 36.0f * s))) state.moreSubTab = 2;
    ImGui::SameLine(0, 6.0f * s);
    if (ImGui::Button("Cloud", ImVec2(qW, 36.0f * s))) state.moreSubTab = 3;

    ImGui::Dummy(ImVec2(0, 8.0f * s));

    if (state.moreSubTab == 2) {
        RenderExeManagerTab(state, contentHeight - 92.0f * s);
    } else if (state.moreSubTab == 3) {
        // Real Cloud Storage (Cloudflare Worker / Backblaze B2 / R2) + GitHub Actions Cloud Hub
        if (theme::BeginCard("##cloud_r2_b2", 224.0f * s, true, s)) {
            ImGui::TextColored(theme::Accent(), "CLOUDFLARE WORKER / B2 / R2 HUB");
            ImGui::Separator();
            ImGui::TextWrapped("Default: your MovieFlix B2 Worker (b2-video-hub.treeklyz.workers.dev). Paste any direct R2/B2 pack URL to download offline!");
            ImGui::SetNextItemWidth(-1.0f);
            ImGui::InputTextWithHint("##r2_url", "https://...workers.dev or R2/B2 file URL", state.cloudUrlInput, sizeof(state.cloudUrlInput));
            ImGui::SetNextItemWidth(-1.0f);
            ImGui::InputTextWithHint("##r2_fname", "Save filename (optional)", state.cloudFileNameInput, sizeof(state.cloudFileNameInput));
            ImGui::Dummy(ImVec2(0, 4.0f * s));
            float cw = (ImGui::GetContentRegionAvail().x - 10.0f * s) * 0.5f;
            if (ImGui::Button("Test /health", ImVec2(cw, 36.0f * s))) {
                state.PushAction(std::string("CLOUD_HEALTH|") + state.cloudUrlInput);
            }
            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Button, theme::Accent());
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.02f, 0.04f, 0.06f, 1.0f));
            if (ImGui::Button("Download File", ImVec2(cw, 36.0f * s))) {
                state.PushAction(std::string("CLOUD_DOWNLOAD|") + state.cloudUrlInput + "|" + state.cloudFileNameInput);
            }
            ImGui::PopStyleColor(2);
        }
        theme::EndCard();

        ImGui::Dummy(ImVec2(0, 8.0f * s));

        if (theme::BeginCard("##cloud_gh_actions", 268.0f * s, false, s)) {
            ImGui::TextColored(theme::Accent(), "GITHUB ACTIONS CLOUD RUNNER");
            ImGui::Separator();
            ImGui::SetNextItemWidth(-1.0f);
            ImGui::InputTextWithHint("##gh_repo", "owner/repo (e.g. treeklyz-afk/DeskBox)", state.ghRepoInput, sizeof(state.ghRepoInput));
            ImGui::SetNextItemWidth(-1.0f);
            ImGui::InputTextWithHint("##gh_wf", "workflow.yml (e.g. build-ubuntu-lite.yml)", state.ghWorkflowInput, sizeof(state.ghWorkflowInput));
            ImGui::SetNextItemWidth(-1.0f);
            ImGui::InputTextWithHint("##gh_tok", "GitHub PAT token (local device only)", state.ghTokenInput, sizeof(state.ghTokenInput), ImGuiInputTextFlags_Password);
            ImGui::TextColored(theme::TextMuted(), "Tip: Public repo runs work without token. For triggering builds, create a PAT at github.com/settings/tokens.");
            ImGui::Dummy(ImVec2(0, 4.0f * s));
            float bw = (ImGui::GetContentRegionAvail().x - 10.0f * s) * 0.5f;
            if (ImGui::Button("Check Runs", ImVec2(bw, 36.0f * s))) {
                state.PushAction(std::string("GH_FETCH_RUNS|") + state.ghRepoInput + "|" + state.ghTokenInput);
            }
            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Button, theme::Emerald());
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.03f, 0.10f, 0.06f, 1.0f));
            if (ImGui::Button("Run Cloud Build", ImVec2(bw, 36.0f * s))) {
                state.PushAction(std::string("GH_DISPATCH|") + state.ghRepoInput + "|" + state.ghWorkflowInput + "|" + state.ghTokenInput);
            }
            ImGui::PopStyleColor(2);
            ImGui::TextColored(theme::Emerald(), "%s", state.cloudStatus.c_str());
            if (!state.cloudRunsText.empty()) {
                ImGui::TextWrapped("%s", state.cloudRunsText.c_str());
            }
        }
        theme::EndCard();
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
                else if (line.find("[GPU]") != std::string::npos || line.find("[Wine]") != std::string::npos || line.find("[RE") != std::string::npos)
                    col = theme::Accent();
                else if (line.find("[Packages]") != std::string::npos || line.find("[Cloud]") != std::string::npos || line.find("Installed") != std::string::npos)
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
