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
        const char* names[4] = { "Obsidian Dark (Default)", "Cyber Purple", "Emerald Matrix", "Carbon Stealth" };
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
        ImGui::TextColored(p.accent, "ZX Desktop OS v5.0.0");
        ImGui::SetWindowFontScale(1.0f);
        ImGui::TextColored(p.emerald, "Ubuntu 24.04 Embedded + Bold Dark UI");
        ImGui::Separator();
        ImGui::TextWrapped("Slim Ubuntu 24.04 XFCE4 embedded inside APK\nOptional ZX Apps Pack: Browser, Blender, GIMP, VSCodium\n2-Tap .EXE Wizard + Wine 11.23 + Box64 + C++ RE\nB2/Cloudflare Worker + GitHub Actions Cloud Hub\nDevice: %s (%s)",
                           state.telemetry.deviceModel.c_str(), state.telemetry.abi.c_str());
        ImGui::Dummy(ImVec2(0, 10.0f * s));
        if (ImGui::Button("Close", ImVec2(-1.0f, 38.0f * s))) {
            state.showAboutModal = false;
        }
        ImGui::End();
        ImGui::PopStyleVar();
        ImGui::PopStyleColor(2);
    }

    if (state.showExeWizard) {
        const float mw = fw - 30.0f * s;
        const float mh = 390.0f * s;
        ImGui::SetNextWindowPos(ImVec2((fw - mw) * 0.5f, (fh - mh) * 0.42f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(mw, mh), ImGuiCond_Always);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, p.bgCard);
        ImGui::PushStyleColor(ImGuiCol_Border, p.accent);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 2.0f);
        ImGui::Begin("##exe_install_wizard", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);

        ImGui::SetWindowFontScale(1.16f);
        ImGui::TextColored(p.accent, "Windows Setup Wizard");
        ImGui::SetWindowFontScale(1.0f);
        ImGui::TextColored(p.textPrimary, "App: %s", state.wizardExeName.c_str());
        ImGui::Separator();

        if (state.reHasReport) {
            ImGui::TextColored(state.rePacked ? p.amber : p.emerald,
                               "[RE] %s | %s", state.reFormat.c_str(), state.reArch.c_str());
            ImGui::TextColored(p.textMuted, "Entry: %s | Entropy: %.2f | %s",
                               state.reEntry.c_str(), state.reEntropy,
                               state.rePacked ? "PACKED/UPX" : "Clean");
            ImGui::TextColored(p.emerald, "%s", state.reCompat.c_str());
            ImGui::Separator();
        }

        ImGui::SetNextItemWidth(-1.0f);
        ImGui::InputTextWithHint("##wiz_pref", "Wine prefix (default)", state.wizardPrefix, sizeof(state.wizardPrefix));
        ImGui::Checkbox("Box64 Dynarec (Fast ARM64 JIT)", &state.wizardBox64Dynarec);
        ImGui::Checkbox("DXVK (DirectX -> Vulkan)", &state.wizardDxvkEnabled);
        ImGui::Checkbox("Create Ubuntu Desktop Shortcut", &state.wizardCreateShortcut);

        ImGui::Dummy(ImVec2(0, 8.0f * s));
        auto emitInstall = [&](bool launchNow) {
            std::string act = std::string("WIZARD_INSTALL|") + state.wizardExeName + "|" +
                              state.wizardExePath + "|" + state.wizardPrefix + "|" +
                              (state.wizardBox64Dynarec ? "1" : "0") + "|" +
                              (state.wizardDxvkEnabled ? "1" : "0") + "|" +
                              (state.wizardCreateShortcut ? "1" : "0") + "|" +
                              (launchNow ? "1" : "0") + "|" +
                              GetGpuModeLabel(state.settings.gpuModeIdx) + "|" +
                              (state.settings.audioEnabled ? "1" : "0");
            state.PushAction(act);
            state.showExeWizard = false;
        };
        float bw = (ImGui::GetContentRegionAvail().x - 10.0f * s) * 0.5f;
        ImGui::PushStyleColor(ImGuiCol_Button, p.emerald);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.05f, 0.12f, 0.08f, 1.0f));
        if (ImGui::Button("Install & Run", ImVec2(bw, 42.0f * s))) emitInstall(true);
        ImGui::PopStyleColor(2);
        ImGui::SameLine();
        if (ImGui::Button("Install Only", ImVec2(bw, 42.0f * s))) emitInstall(false);

        ImGui::Dummy(ImVec2(0, 4.0f * s));
        if (ImGui::Button("Cancel", ImVec2(-1.0f, 34.0f * s))) {
            state.showExeWizard = false;
        }
        ImGui::End();
        ImGui::PopStyleVar();
        ImGui::PopStyleColor(2);
    }
}

} // namespace deskbox::ui
