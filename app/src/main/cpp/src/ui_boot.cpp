#include "ui_renderer.h"
#include "theme.h"

#include "imgui.h"
#include <cstdio>

namespace deskbox::ui {

static int FindPackSize(const AppState& state, const char* id, int fallback) {
    for (const auto& p : state.packages) {
        if (p.id == id && p.sizeMb > 0) return p.sizeMb;
    }
    return fallback;
}

static void DrawCoreRow(const char* label, bool ready, float scale) {
    ImGui::TextColored(ready ? theme::Emerald : theme::Amber, ready ? "[OK]" : "[!!]");
    ImGui::SameLine(48.0f * scale);
    ImGui::TextColored(theme::TextPrimary, "%s", label);
    ImGui::SameLine(ImGui::GetWindowWidth() - 92.0f * scale);
    theme::DrawBadge(ready ? "Ready" : "Need", ready ? theme::Emerald : theme::Amber, scale * 0.80f);
}

void RenderBootSplash(AppState& state) {
    const float s = state.uiScale;
    ImGui::BeginChild("##boot_scroll", ImVec2(0, 0), false);

    const float w = ImGui::GetContentRegionAvail().x;
    ImDrawList* dl = ImGui::GetWindowDrawList();

    ImGui::Dummy(ImVec2(0, 12.0f * s));
    ImVec2 logoCenter(ImGui::GetWindowPos().x + ImGui::GetWindowWidth() * 0.5f,
                      ImGui::GetCursorScreenPos().y + 38.0f * s);
    theme::DrawCubeLogo(dl, logoCenter, 34.0f * s);
    ImGui::Dummy(ImVec2(0, 82.0f * s));

    // Title centered (pure ASCII — zero '?' glyphs!)
    ImGui::SetWindowFontScale(1.42f);
    const char* title = "DeskBox";
    ImVec2 ts = ImGui::CalcTextSize(title);
    ImGui::SetCursorPosX((ImGui::GetWindowWidth() - ts.x) * 0.5f);
    ImGui::TextColored(theme::TextPrimary, "%s", title);
    ImGui::SetWindowFontScale(1.0f);

    const char* sub = "Linux Desktop | Box64 + Wine (.exe)";
    ImVec2 ss = ImGui::CalcTextSize(sub);
    ImGui::SetCursorPosX((ImGui::GetWindowWidth() - ss.x) * 0.5f);
    ImGui::TextColored(theme::TextMuted, "%s", sub);

    ImGui::Dummy(ImVec2(0, 14.0f * s));

    // Bundled core + permissions checklist
    const float coreH = state.storageGranted ? 196.0f * s : 244.0f * s;
    if (theme::BeginCard("##boot_core", coreH, !state.storageGranted, s)) {
        ImGui::TextColored(theme::Cyan, "CORE & PERMISSIONS");
        ImGui::Separator();
        ImGui::Dummy(ImVec2(0, 2.0f * s));
        DrawCoreRow("ImGui Engine (GLES3)", true, s);
        DrawCoreRow("PRoot Container Engine", state.core.hasProot, s);
        DrawCoreRow("Box64 x86_64 Engine", state.core.hasBox64, s);
        DrawCoreRow("Real Display (RFB/VNC)", state.core.hasX11, s);
        DrawCoreRow("File Access (DeskBox)", state.storageGranted, s);

        if (!state.storageGranted) {
            ImGui::Dummy(ImVec2(0, 4.0f * s));
            ImGui::PushStyleColor(ImGuiCol_Button, theme::Amber);
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.08f, 0.05f, 0.01f, 1.0f));
            if (ImGui::Button("GRANT FILE ACCESS PERMISSION", ImVec2(ImGui::GetContentRegionAvail().x, 38.0f * s))) {
                state.PushAction("REQUEST_STORAGE");
            }
            ImGui::PopStyleColor(2);
        }
    }
    theme::EndCard();

    ImGui::Dummy(ImVec2(0, 12.0f * s));

    // First-time online desktop resource selector with exact real sizes & clean wrapping
    int debMb = FindPackSize(state, "debian12-lxqt", 192);
    int ubuMb = FindPackSize(state, "ubuntu24-xfce", 112);

    if (theme::BeginCard("##boot_pack", 196.0f * s, true, s)) {
        ImGui::TextColored(theme::TextPrimary, "Desktop Resources Setup");
        ImGui::PushTextWrapPos(ImGui::GetWindowWidth() - 18.0f * s);
        ImGui::TextColored(theme::TextMuted, "Core is offline. Choose a desktop pack to store inside DeskBox:");
        ImGui::PopTextWrapPos();
        ImGui::Dummy(ImVec2(0, 6.0f * s));

        char debLabel[64];
        std::snprintf(debLabel, sizeof(debLabel), "Debian 12 + LXQt (%d MB) [Light]", debMb);
        if (ImGui::RadioButton(debLabel, state.selectedBootPack == 0)) {
            state.selectedBootPack = 0;
        }
        ImGui::Dummy(ImVec2(0, 4.0f * s));

        char ubuLabel[64];
        std::snprintf(ubuLabel, sizeof(ubuLabel), "Ubuntu 24.04 + XFCE (%d MB) [Full]", ubuMb);
        if (ImGui::RadioButton(ubuLabel, state.selectedBootPack == 1)) {
            state.selectedBootPack = 1;
        }
        ImGui::Dummy(ImVec2(0, 4.0f * s));
        ImGui::PushTextWrapPos(ImGui::GetWindowWidth() - 18.0f * s);
        ImGui::TextColored(theme::Emerald, "+ Wine, Box64, GPU driver & DXVK included in Download All.");
        ImGui::PopTextWrapPos();
    }
    theme::EndCard();

    ImGui::Dummy(ImVec2(0, 14.0f * s));

    // Primary button: Download ALL desktop tools cleanly into DeskBox
    ImGui::PushStyleColor(ImGuiCol_Button, theme::Cyan);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.24f, 0.88f, 0.96f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, theme::CyanDark);
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.04f, 0.08f, 0.12f, 1.0f));
    if (ImGui::Button("DOWNLOAD ALL TOOLS & SETUP", ImVec2(w, 48.0f * s))) {
        const char* packId = (state.selectedBootPack == 0) ? "debian12-lxqt" : "ubuntu24-xfce";
        state.PushAction(std::string("DOWNLOAD_ALL|") + packId);
        state.showBootSplash = false;
        state.activeTab = Tab::Packages;
    }
    ImGui::PopStyleColor(4);

    ImGui::Dummy(ImVec2(0, 8.0f * s));
    if (ImGui::Button("Open Dashboard", ImVec2(w, 42.0f * s))) {
        state.showBootSplash = false;
    }

    ImGui::Dummy(ImVec2(0, 10.0f * s));
    const char* footer = "Folder: /sdcard/DeskBox | ARM64 (GLES3)";
    ImVec2 fs = ImGui::CalcTextSize(footer);
    ImGui::SetCursorPosX((ImGui::GetWindowWidth() - fs.x) * 0.5f);
    ImGui::TextColored(theme::TextMuted, "%s", footer);
    ImGui::Dummy(ImVec2(0, 10.0f * s));

    ImGui::EndChild();
}

} // namespace deskbox::ui
