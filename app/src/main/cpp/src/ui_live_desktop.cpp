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
    const auto& p = theme::Current();
    ImDrawList* bg = ImGui::GetBackgroundDrawList();

    VncClient& vnc = GetVncClient();
    GLuint texId = vnc.UpdateAndGetTexture();

    if (texId != 0 && vnc.IsConnected()) {
        // Real live LXQt / XFCE4 / Wine desktop framebuffer filling entire landscape screen!
        bg->AddImage(static_cast<ImTextureID>(texId), ImVec2(0, 0), ImVec2(fw, fh));
    } else {
        // Sleek ZX Desktop blue/violet mountain-glow canvas while Xvnc boots (never black/ugly!)
        bg->AddRectFilledMultiColor(
            ImVec2(0, 0), ImVec2(fw, fh),
            IM_COL32(14, 34, 98, 255),
            IM_COL32(28, 72, 168, 255),
            IM_COL32(18, 26, 68, 255),
            IM_COL32(36, 20, 82, 255)
        );
        // Subtle mountain silhouettes + ambient glow matching reference image
        bg->AddCircleFilled(ImVec2(fw * 0.52f, fh * 0.42f), fh * 0.42f, IM_COL32(56, 189, 248, 26), 48);
        ImVec2 m1[3] = { ImVec2(-20, fh), ImVec2(fw * 0.25f, fh * 0.56f), ImVec2(fw * 0.58f, fh) };
        ImVec2 m2[3] = { ImVec2(fw * 0.35f, fh), ImVec2(fw * 0.72f, fh * 0.48f), ImVec2(fw + 20, fh) };
        bg->AddTriangleFilled(m1[0], m1[1], m1[2], IM_COL32(16, 24, 58, 175));
        bg->AddTriangleFilled(m2[0], m2[1], m2[2], IM_COL32(12, 20, 48, 205));

        const float cardW = (fw * 0.68f > 540.0f * s) ? 540.0f * s : fw * 0.68f;
        const float cardH = 238.0f * s;
        ImGui::SetNextWindowPos(ImVec2((fw - cardW) * 0.5f, (fh - cardH) * 0.48f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(cardW, cardH), ImGuiCond_Always);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.06f, 0.08f, 0.16f, 0.92f));
        ImGui::PushStyleColor(ImGuiCol_Border, p.accent);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.5f);
        ImGui::Begin("##booting_desktop", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
        ImGui::SetWindowFontScale(1.16f);
        ImGui::TextColored(p.accent, "Desktop: %s", state.sessionName.c_str());
        ImGui::SetWindowFontScale(1.0f);
        std::string st = vnc.StatusText();
        ImGui::TextColored(p.textMuted, "Display: %s", st.c_str());
        ImGui::Separator();

        ImGui::BeginChild("##boot_log_scroll", ImVec2(0, 108.0f * s), false);
        int start = (state.logs.size() > 8) ? static_cast<int>(state.logs.size() - 8) : 0;
        for (int i = start; i < static_cast<int>(state.logs.size()); ++i) {
            ImGui::TextWrapped("%s", state.logs[i].c_str());
        }
        ImGui::EndChild();

        ImGui::Dummy(ImVec2(0, 4.0f * s));
        float bw = (ImGui::GetContentRegionAvail().x - 16.0f * s) / 3.0f;
        if (ImGui::Button("Retry Boot", ImVec2(bw, 34.0f * s))) {
            std::string cmd = std::string("LAUNCH_DESKTOP|debian12-lxqt|startlxqt|") +
                              GetResolutionLabel(state.settings.resolutionIdx) + "|" +
                              GetGpuModeLabel(state.settings.gpuModeIdx) + "|" +
                              (state.settings.audioEnabled ? "1" : "0") + "|" +
                              (state.settings.box64Dynarec ? "1" : "0");
            state.PushAction(cmd);
        }
        ImGui::SameLine(0, 8.0f * s);
        if (ImGui::Button("Open Tools", ImVec2(bw, 34.0f * s))) {
            state.PushAction("STOP_SESSION");
            state.activeTab = Tab::Tools;
        }
        ImGui::SameLine(0, 8.0f * s);
        ImGui::PushStyleColor(ImGuiCol_Button, p.danger);
        if (ImGui::Button("Exit Home", ImVec2(bw, 34.0f * s))) {
            state.PushAction("STOP_SESSION");
        }
        ImGui::PopStyleColor();
        ImGui::End();
        ImGui::PopStyleVar();
        ImGui::PopStyleColor(2);
    }

    // Animated "Desktop Mode Activated!" toast at top-right (matching reference image!)
    if (state.desktopToastTimer > 0.0f) {
        const float toastW = 246.0f * s;
        const float toastH = 48.0f * s;
        const float tx = fw - toastW - 18.0f * s;
        const float ty = 14.0f * s;
        ImGui::SetNextWindowPos(ImVec2(tx, ty), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(toastW, toastH), ImGuiCond_Always);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.07f, 0.08f, 0.16f, 0.92f));
        ImGui::PushStyleColor(ImGuiCol_Border, p.emerald);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 14.0f * s);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.3f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f * s, 10.0f * s));
        ImGui::Begin("##desktop_toast", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
        ImGui::TextColored(p.emerald, "[OK]");
        ImGui::SameLine();
        ImGui::TextColored(p.textPrimary, "Desktop Mode Activated!");
        ImGui::SameLine(toastW - 32.0f * s);
        if (ImGui::SmallButton("X")) state.desktopToastTimer = 0.0f;
        ImGui::End();
        ImGui::PopStyleVar(3);
        ImGui::PopStyleColor(2);
    }

    // Top-left minimal Exit + FPS pill (always accessible cleanly)
    ImGui::SetNextWindowPos(ImVec2(12.0f * s, 10.0f * s), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(158.0f * s, 34.0f * s), ImGuiCond_Always);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.04f, 0.05f, 0.11f, 0.72f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 17.0f * s);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f * s, 5.0f * s));
    ImGui::Begin("##top_fps_pill", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
    ImGui::TextColored(p.emerald, "%.0f FPS", state.fps);
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, p.danger);
    if (ImGui::SmallButton("Exit")) state.PushAction("STOP_SESSION");
    ImGui::PopStyleColor();
    ImGui::SameLine();
    if (ImGui::SmallButton(state.desktopDockVisible ? "v" : "^")) {
        state.desktopDockVisible = !state.desktopDockVisible;
    }
    ImGui::End();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();

    // Bottom Dock matching ZX Desktop reference image: Start Menu | Task View | Keyboard | Fullscreen
    if (state.desktopDockVisible) {
        const float dockW = 468.0f * s;
        const float dockH = 48.0f * s;
        ImGui::SetNextWindowPos(ImVec2((fw - dockW) * 0.5f, fh - dockH - 10.0f * s), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(dockW, dockH), ImGuiCond_Always);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.06f, 0.07f, 0.15f, 0.86f));
        ImGui::PushStyleColor(ImGuiCol_Border, p.borderDim);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 16.0f * s);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.1f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f * s, 7.0f * s));
        ImGui::Begin("##desktop_dock", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
        const float bw = (dockW - 40.0f * s) / 4.0f;
        const float bh = dockH - 14.0f * s;

        if (ImGui::Button("Start Menu", ImVec2(bw, bh))) {
            // Send Super_L / Ctrl+Esc to open real LXQt / XFCE application menu!
            if (vnc.IsConnected()) {
                vnc.SendKey(0xFFE3, true);  // XK_Control_L
                vnc.SendKey(0xFF1B, true);  // XK_Escape
                vnc.SendKey(0xFF1B, false);
                vnc.SendKey(0xFFE3, false);
            }
        }
        ImGui::SameLine(0, 8.0f * s);
        if (ImGui::Button("Task View", ImVec2(bw, bh))) {
            // Send Alt+Tab to cycle open desktop windows!
            if (vnc.IsConnected()) {
                vnc.SendKey(0xFFE9, true);  // XK_Alt_L
                vnc.SendKey(0xFF09, true);  // XK_Tab
                vnc.SendKey(0xFF09, false);
                vnc.SendKey(0xFFE9, false);
            }
        }
        ImGui::SameLine(0, 8.0f * s);
        if (ImGui::Button("Keyboard", ImVec2(bw, bh))) {
            state.PushAction("TOGGLE_KEYBOARD");
        }
        ImGui::SameLine(0, 8.0f * s);
        if (ImGui::Button(state.settings.trackpadMode ? "Crosshair" : "Touch", ImVec2(bw, bh))) {
            state.settings.trackpadMode = !state.settings.trackpadMode;
        }
        ImGui::End();
        ImGui::PopStyleVar(3);
        ImGui::PopStyleColor(2);
    }

    // Crisp circular L / R mouse buttons on bottom-right corner
    if (state.settings.showTouchButtons) {
        const float btnSz = 52.0f * s;
        ImGui::SetNextWindowPos(ImVec2(fw - btnSz * 2.35f, fh - btnSz * 1.25f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(btnSz * 2.2f, btnSz * 1.15f), ImGuiCond_Always);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0, 0, 0, 0));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(2.0f, 2.0f));
        ImGui::Begin("##lr_buttons", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, btnSz * 0.5f);
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.08f, 0.10f, 0.20f, 0.72f));
        if (ImGui::Button("L", ImVec2(btnSz, btnSz)) && vnc.IsConnected()) {
            int px = static_cast<int>(state.cursorX * vnc.FrameWidth());
            int py = static_cast<int>(state.cursorY * vnc.FrameHeight());
            vnc.SendPointer(px, py, 1);
            vnc.SendPointer(px, py, 0);
        }
        ImGui::SameLine();
        if (ImGui::Button("R", ImVec2(btnSz, btnSz)) && vnc.IsConnected()) {
            int px = static_cast<int>(state.cursorX * vnc.FrameWidth());
            int py = static_cast<int>(state.cursorY * vnc.FrameHeight());
            vnc.SendPointer(px, py, 4);
            vnc.SendPointer(px, py, 0);
        }
        ImGui::PopStyleColor();
        ImGui::PopStyleVar();
        ImGui::End();
        ImGui::PopStyleVar(2);
        ImGui::PopStyleColor();
    }

    // Ultra-smooth interpolated Precision Crosshair / Pointer drawn on Foreground DrawList!
    if (state.settings.trackpadMode) {
        ImVec2 cp(state.renderCursorX * fw, state.renderCursorY * fh);
        theme::DrawSmoothCrosshair(ImGui::GetForegroundDrawList(), cp, s,
                                   state.settings.crosshairStyle, state.draggingActive);
    }
}

void RenderBottomNav(AppState& state, float navHeight) {
    const float s = state.uiScale;
    const auto& p = theme::Current();
    const char* labels[4] = { "Home", "Desktop", "Tools", "More" };
    const float fullW = ImGui::GetContentRegionAvail().x;
    const float btnW = fullW / 4.0f;

    ImGui::PushStyleColor(ImGuiCol_ChildBg, p.bgNav);
    ImGui::BeginChild("##bottom_nav", ImVec2(0, navHeight), false, ImGuiWindowFlags_NoScrollbar);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 wp = ImGui::GetWindowPos();
    // Subtle top divider line
    dl->AddLine(wp, ImVec2(wp.x + fullW + 28.0f * s, wp.y), ImGui::GetColorU32(p.borderDim), 1.0f);

    for (int i = 0; i < 4; ++i) {
        ImVec2 bPos(wp.x + i * btnW, wp.y);
        ImGui::SetCursorScreenPos(bPos);
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("##nav_tab", ImVec2(btnW, navHeight))) {
            state.activeTab = static_cast<Tab>(i);
        }
        ImGui::PopID();

        bool active = (static_cast<int>(state.activeTab) == i);
        ImU32 col = ImGui::GetColorU32(active ? p.accent : p.textMuted);

        if (active) {
            dl->AddRectFilled(ImVec2(bPos.x + btnW * 0.28f, bPos.y + 1.0f),
                              ImVec2(bPos.x + btnW * 0.72f, bPos.y + 4.0f * s), col, 2.0f * s);
        }

        theme::DrawNavIcon(dl, i, ImVec2(bPos.x + btnW * 0.5f, bPos.y + navHeight * 0.36f), 10.5f * s, col);
        ImVec2 ts = ImGui::CalcTextSize(labels[i]);
        dl->AddText(ImVec2(bPos.x + (btnW - ts.x) * 0.5f, bPos.y + navHeight * 0.62f), col, labels[i]);
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();
}

void RenderModals(AppState& state) {
    const float s = state.uiScale;
    const auto& p = theme::Current();
    const float fw = static_cast<float>(state.width);
    const float fh = static_cast<float>(state.height);

    if (state.showThemeModal) {
        const float mw = fw - 44.0f * s;
        const float mh = 268.0f * s;
        ImGui::SetNextWindowPos(ImVec2((fw - mw) * 0.5f, (fh - mh) * 0.45f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(mw, mh), ImGuiCond_Always);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, p.bgCard);
        ImGui::PushStyleColor(ImGuiCol_Border, p.accent);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.8f);
        ImGui::Begin("##theme_modal", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
        ImGui::SetWindowFontScale(1.18f);
        ImGui::TextColored(p.accent, "Choose Theme");
        ImGui::SetWindowFontScale(1.0f);
        ImGui::Separator();
        const char* names[4] = { "ZX Purple (Default)", "Cyber Cyan", "Emerald Matrix", "Royal Blue" };
        for (int i = 0; i < 4; ++i) {
            if (ImGui::RadioButton(names[i], state.settings.themeIdx == i)) {
                state.settings.themeIdx = i;
                theme::ApplyDeskBoxTheme(state.uiScale, i);
            }
        }
        ImGui::Dummy(ImVec2(0, 6.0f * s));
        if (ImGui::Button("Done", ImVec2(-1.0f, 38.0f * s))) {
            state.showThemeModal = false;
        }
        ImGui::End();
        ImGui::PopStyleVar();
        ImGui::PopStyleColor(2);
    }

    if (state.showAboutModal) {
        const float mw = fw - 44.0f * s;
        const float mh = 250.0f * s;
        ImGui::SetNextWindowPos(ImVec2((fw - mw) * 0.5f, (fh - mh) * 0.45f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(mw, mh), ImGuiCond_Always);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, p.bgCard);
        ImGui::PushStyleColor(ImGuiCol_Border, p.accent);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.8f);
        ImGui::Begin("##about_modal", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
        ImGui::SetWindowFontScale(1.22f);
        ImGui::TextColored(p.accent, "ZX Desktop v1.3.0");
        ImGui::SetWindowFontScale(1.0f);
        ImGui::TextColored(p.emerald, "Powered by ZX Studio");
        ImGui::Separator();
        ImGui::TextWrapped("Native C++17 + Dear ImGui (OpenGL ES 3.0)\nEngine: PRoot + Box64 v0.4.4 (Dynarec) + Wine 11.23\nDisplay: Built-in RFB/VNC + TigerVNC Xvnc\nDevice: %s (%s)",
                           state.telemetry.deviceModel.c_str(), state.telemetry.abi.c_str());
        ImGui::Dummy(ImVec2(0, 10.0f * s));
        if (ImGui::Button("Close", ImVec2(-1.0f, 38.0f * s))) {
            state.showAboutModal = false;
        }
        ImGui::End();
        ImGui::PopStyleVar();
        ImGui::PopStyleColor(2);
    }
}

} // namespace deskbox::ui
