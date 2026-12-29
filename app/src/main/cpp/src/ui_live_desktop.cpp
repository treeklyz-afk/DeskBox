#include "ui_renderer.h"
#include "desktop_os.h"
#include "theme.h"

#include "imgui.h"
#include <cstdio>

namespace deskbox::ui {

void RenderLiveDesktop(AppState& state) {
    // Delegate directly to our full working ZX Desktop OS shell (Window Manager + Start Menu + Taskbar + Real Apps + X11 Layer!)
    os::RenderDesktopOs(state);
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
        const float mh = 256.0f * s;
        ImGui::SetNextWindowPos(ImVec2((fw - mw) * 0.5f, (fh - mh) * 0.45f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(mw, mh), ImGuiCond_Always);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, p.bgCard);
        ImGui::PushStyleColor(ImGuiCol_Border, p.accent);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.8f);
        ImGui::Begin("##about_modal", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
        ImGui::SetWindowFontScale(1.22f);
        ImGui::TextColored(p.accent, "ZX Desktop OS v2.0.0");
        ImGui::SetWindowFontScale(1.0f);
        ImGui::TextColored(p.emerald, "Powered by ZX Studio");
        ImGui::Separator();
        ImGui::TextWrapped("Native C++20/17 + Dear ImGui (OpenGL ES 3.0)\nEngine: Pure-NDK 16KB PRoot + Box64 v0.4.4 + Wine 11.23\nApps: File Manager, Terminal, Task Manager, Editor, Calculator, App Center, Wine Wizard, Settings\nDevice: %s (%s)",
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
