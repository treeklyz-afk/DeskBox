#include "ui_renderer.h"
#include "theme.h"

#include "imgui.h"
#include <cstdio>

namespace deskbox::ui {

void RenderLiveDesktop(AppState& state) {
    const float s = state.uiScale;
    const float fw = static_cast<float>(state.width);
    const float fh = static_cast<float>(state.height);
    ImDrawList* dl = ImGui::GetBackgroundDrawList();

    // Sleek dark Linux desktop wallpaper gradient
    dl->AddRectFilledMultiColor(
        ImVec2(0, 0), ImVec2(fw, fh),
        IM_COL32(14, 24, 42, 255),
        IM_COL32(22, 42, 70, 255),
        IM_COL32(10, 18, 30, 255),
        IM_COL32(16, 30, 52, 255)
    );

    // Subtle accent wave circle
    dl->AddCircleFilled(ImVec2(fw * 0.72f, fh * 0.35f), fh * 0.45f, IM_COL32(34, 211, 238, 16), 64);

    // Live Terminal window on left
    const float pad = 28.0f * s;
    const float topOffset = 68.0f * s;
    const float taskbarH = 44.0f * s;
    const float halfW = (fw - pad * 3.0f) * 0.52f;
    const float winH = fh - topOffset - taskbarH - pad * 1.5f;

    ImGui::SetNextWindowPos(ImVec2(pad, topOffset), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(halfW, winH), ImGuiCond_Always);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.06f, 0.08f, 0.11f, 0.94f));
    ImGui::Begin("Terminal — user@deskbox", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize);
    ImGui::TextColored(theme::Emerald, "user@deskbox:~$ uname -a");
    ImGui::Text("Linux localhost aarch64 GNU/Linux (%s)", state.telemetry.abi.c_str());
    ImGui::TextColored(theme::Emerald, "user@deskbox:~$ box64 --version");
    ImGui::Text("Box64 Dynarec=%s | Session=%s",
                state.settings.box64Dynarec ? "ON" : "OFF",
                state.sessionName.c_str());
    ImGui::TextColored(theme::Emerald, "user@deskbox:~$ glxinfo | grep Renderer");
    ImGui::TextColored(theme::Cyan, "%s", state.telemetry.recommendedGpu.c_str());
    ImGui::Separator();

    // Stream last logs right inside the desktop terminal!
    ImGui::BeginChild("##term_logs", ImVec2(0, winH - 165.0f * s), false);
    int start = (state.logs.size() > 14) ? static_cast<int>(state.logs.size() - 14) : 0;
    for (int i = start; i < static_cast<int>(state.logs.size()); ++i) {
        ImGui::TextWrapped("%s", state.logs[i].c_str());
    }
    ImGui::EndChild();

    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 68.0f * s);
    if (ImGui::InputText("##live_sh", state.shellInput, sizeof(state.shellInput),
                         ImGuiInputTextFlags_EnterReturnsTrue)) {
        if (state.shellInput[0] != '\0') {
            state.PushAction(std::string("SHELL_CMD|") + state.shellInput);
            state.shellInput[0] = '\0';
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Run", ImVec2(60.0f * s, 0))) {
        if (state.shellInput[0] != '\0') {
            state.PushAction(std::string("SHELL_CMD|") + state.shellInput);
            state.shellInput[0] = '\0';
        }
    }
    ImGui::End();
    ImGui::PopStyleColor();

    // File Manager window on right
    const float fmX = pad * 2.0f + halfW;
    const float fmW = fw - fmX - pad;
    ImGui::SetNextWindowPos(ImVec2(fmX, topOffset), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(fmW, winH), ImGuiCond_Always);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.09f, 0.12f, 0.17f, 0.94f));
    ImGui::Begin("File Manager — /root", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize);
    ImGui::TextColored(theme::Cyan, "Shared: /sdcard/DeskBox");
    ImGui::Separator();
    ImGui::BulletText("Desktop/");
    ImGui::BulletText("Documents/");
    ImGui::BulletText("Downloads/");
    ImGui::BulletText("Shared_SDCard/");
    ImGui::BulletText("Wine_C_Drive/DeskBoxApps/");
    ImGui::Dummy(ImVec2(0, 8.0f * s));
    if (ImGui::Button("Import .EXE App", ImVec2(-1.0f, 36.0f * s))) {
        state.PushAction("PICK_EXE");
    }
    ImGui::End();
    ImGui::PopStyleColor();

    // Bottom Linux Taskbar
    ImGui::SetNextWindowPos(ImVec2(0, fh - taskbarH), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(fw, taskbarH), ImGuiCond_Always);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.04f, 0.06f, 0.09f, 0.96f));
    ImGui::Begin("##taskbar", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
    theme::DrawBadge("Menu", theme::Cyan, s * 0.85f);
    ImGui::SameLine();
    ImGui::TextColored(theme::TextPrimary, " %s", state.sessionName.c_str());
    ImGui::SameLine(fw - 180.0f * s);
    ImGui::TextColored(theme::TextMuted, "GPU: %s", GetGpuModeLabel(state.settings.gpuModeIdx));
    ImGui::End();
    ImGui::PopStyleColor();

    // Translucent floating Dear ImGui Quick Pill Bar at top center
    const float pillW = 460.0f * s;
    const float pillH = 44.0f * s;
    ImGui::SetNextWindowPos(ImVec2((fw - pillW) * 0.5f, 12.0f * s), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(pillW, pillH), ImGuiCond_Always);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.05f, 0.07f, 0.11f, 0.85f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 22.0f * s);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f * s, 6.0f * s));
    ImGui::Begin("##quick_pill", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
    char stats[48];
    std::snprintf(stats, sizeof(stats), "%.0f FPS | %.0f%% CPU", state.fps, state.telemetry.cpuPct);
    ImGui::TextColored(theme::Emerald, "%s", stats);
    ImGui::SameLine();
    if (ImGui::SmallButton("KB")) state.PushAction("TOGGLE_KEYBOARD");
    ImGui::SameLine();
    if (ImGui::SmallButton(state.settings.trackpadMode ? "Trackpad" : "Touch")) {
        state.settings.trackpadMode = !state.settings.trackpadMode;
    }
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, theme::Danger);
    if (ImGui::SmallButton("Exit")) state.PushAction("STOP_SESSION");
    ImGui::PopStyleColor();
    ImGui::End();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();

    // Subtle circular L / R mouse buttons in bottom-right corner
    if (state.settings.showTouchButtons) {
        const float r = 28.0f * s;
        ImVec2 lCenter(fw - r * 3.6f, fh - taskbarH - r * 1.4f);
        ImVec2 rCenter(fw - r * 1.4f, fh - taskbarH - r * 1.4f);
        ImDrawList* fg = ImGui::GetForegroundDrawList();
        fg->AddCircleFilled(lCenter, r, IM_COL32(24, 32, 44, 150));
        fg->AddCircle(lCenter, r, IM_COL32(200, 220, 240, 140), 32, 2.0f);
        fg->AddText(ImVec2(lCenter.x - 5.0f * s, lCenter.y - 8.0f * s), IM_COL32(240, 246, 252, 220), "L");

        fg->AddCircleFilled(rCenter, r, IM_COL32(24, 32, 44, 150));
        fg->AddCircle(rCenter, r, IM_COL32(200, 220, 240, 140), 32, 2.0f);
        fg->AddText(ImVec2(rCenter.x - 5.0f * s, rCenter.y - 8.0f * s), IM_COL32(240, 246, 252, 220), "R");
    }
}

void RenderBottomNav(AppState& state, float navHeight) {
    const float s = state.uiScale;
    const char* labels[4] = { "Desktops", "Packages", ".EXE Apps", "Controls" };
    const float btnW = (ImGui::GetContentRegionAvail().x - 18.0f * s) / 4.0f;

    ImGui::PushStyleColor(ImGuiCol_ChildBg, theme::BgNav);
    ImGui::BeginChild("##bottom_nav", ImVec2(0, navHeight), false, ImGuiWindowFlags_NoScrollbar);
    ImGui::Dummy(ImVec2(0, 4.0f * s));
    for (int i = 0; i < 4; ++i) {
        bool active = (static_cast<int>(state.activeTab) == i);
        if (i > 0) ImGui::SameLine(0, 6.0f * s);
        ImGui::PushStyleColor(ImGuiCol_Button, active ? ImVec4(0.10f, 0.24f, 0.30f, 1.0f) : ImVec4(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_Text, active ? theme::Cyan : theme::TextMuted);
        if (ImGui::Button(labels[i], ImVec2(btnW, navHeight - 16.0f * s))) {
            state.activeTab = static_cast<Tab>(i);
        }
        ImGui::PopStyleColor(2);
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();
}

} // namespace deskbox::ui
