#include "ui_renderer.h"
#include "theme.h"
#include "vnc_client.h"

#include "imgui.h"
#include <cstdio>

namespace deskbox {
VncClient& GetVncClient();
}

namespace deskbox::ui {

void RenderLiveDesktop(AppState& state) {
    const float s = state.uiScale;
    const float fw = static_cast<float>(state.width);
    const float fh = static_cast<float>(state.height);
    ImDrawList* bg = ImGui::GetBackgroundDrawList();

    VncClient& vnc = GetVncClient();
    GLuint texId = vnc.UpdateAndGetTexture();

    if (texId != 0 && vnc.IsConnected()) {
        // Draw REAL live LXQt / XFCE4 / Wine desktop framebuffer filling screen cleanly!
        bg->AddImage(static_cast<ImTextureID>(texId),
                     ImVec2(0, 0), ImVec2(fw, fh));

        // Draw crisp virtual trackpad cursor when in Trackpad mode
        if (state.settings.trackpadMode) {
            ImVec2 cp(state.cursorX * fw, state.cursorY * fh);
            ImDrawList* fg = ImGui::GetForegroundDrawList();
            fg->AddCircleFilled(cp, 5.0f * s, IM_COL32(34, 211, 238, 220));
            fg->AddCircle(cp, 7.0f * s, IM_COL32(0, 0, 0, 200), 16, 1.8f);
        }
    } else {
        // Clean dark startup loader while Xvnc + Desktop Session boots (~1-3 seconds)
        bg->AddRectFilledMultiColor(
            ImVec2(0, 0), ImVec2(fw, fh),
            IM_COL32(12, 18, 28, 255),
            IM_COL32(18, 30, 48, 255),
            IM_COL32(10, 16, 24, 255),
            IM_COL32(14, 24, 38, 255)
        );

        const float cardW = (fw * 0.72f > 540.0f * s) ? 540.0f * s : fw * 0.72f;
        const float cardH = 210.0f * s;
        ImGui::SetNextWindowPos(ImVec2((fw - cardW) * 0.5f, (fh - cardH) * 0.5f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(cardW, cardH), ImGuiCond_Always);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, theme::BgCard);
        ImGui::Begin("##booting_desktop", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
        ImGui::SetWindowFontScale(1.15f);
        ImGui::TextColored(theme::Cyan, "Starting %s...", state.sessionName.c_str());
        ImGui::SetWindowFontScale(1.0f);
        std::string st = vnc.StatusText();
        ImGui::TextColored(theme::TextMuted, "Display Status: %s", st.c_str());
        ImGui::Separator();

        int start = (state.logs.size() > 5) ? static_cast<int>(state.logs.size() - 5) : 0;
        for (int i = start; i < static_cast<int>(state.logs.size()); ++i) {
            ImGui::TextWrapped("%s", state.logs[i].c_str());
        }
        ImGui::End();
        ImGui::PopStyleColor();
    }

    // Minimal translucent floating Quick Pill Bar at top center
    const float pillW = 420.0f * s;
    const float pillH = 42.0f * s;
    ImGui::SetNextWindowPos(ImVec2((fw - pillW) * 0.5f, 8.0f * s), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(pillW, pillH), ImGuiCond_Always);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.04f, 0.06f, 0.10f, 0.78f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 21.0f * s);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f * s, 6.0f * s));
    ImGui::Begin("##quick_pill", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
    char stats[32];
    std::snprintf(stats, sizeof(stats), "%.0f FPS", state.fps);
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

    // Interactive circular L / R mouse buttons (work directly with real Xvnc!)
    if (state.settings.showTouchButtons && vnc.IsConnected()) {
        const float btnSz = 56.0f * s;
        ImGui::SetNextWindowPos(ImVec2(fw - btnSz * 2.35f, fh - btnSz * 1.35f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(btnSz * 2.2f, btnSz * 1.15f), ImGuiCond_Always);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0, 0, 0, 0));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::Begin("##lr_buttons", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, btnSz * 0.5f);
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.08f, 0.12f, 0.18f, 0.62f));
        if (ImGui::Button("L", ImVec2(btnSz, btnSz))) {
            int px = static_cast<int>(state.cursorX * vnc.FrameWidth());
            int py = static_cast<int>(state.cursorY * vnc.FrameHeight());
            vnc.SendPointer(px, py, 1);
            vnc.SendPointer(px, py, 0);
        }
        ImGui::SameLine();
        if (ImGui::Button("R", ImVec2(btnSz, btnSz))) {
            int px = static_cast<int>(state.cursorX * vnc.FrameWidth());
            int py = static_cast<int>(state.cursorY * vnc.FrameHeight());
            vnc.SendPointer(px, py, 4); // Right button mask = 4 in RFB
            vnc.SendPointer(px, py, 0);
        }
        ImGui::PopStyleColor();
        ImGui::PopStyleVar();
        ImGui::End();
        ImGui::PopStyleVar();
        ImGui::PopStyleColor();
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
