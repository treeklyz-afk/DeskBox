#include "ui_renderer.h"
#include "theme.h"

#include "imgui.h"

namespace deskbox::ui {

static void DrawCoreRow(const char* label, bool ready, float scale) {
    ImGui::TextColored(ready ? theme::Emerald : theme::Amber, ready ? "[OK]" : "[--]");
    ImGui::SameLine(52.0f * scale);
    ImGui::TextColored(theme::TextPrimary, "%s", label);
    ImGui::SameLine(ImGui::GetWindowWidth() - 95.0f * scale);
    theme::DrawBadge(ready ? "Ready" : "Pack", ready ? theme::Emerald : theme::Amber, scale * 0.85f);
}

void RenderBootSplash(AppState& state) {
    const float s = state.uiScale;
    const float w = ImGui::GetContentRegionAvail().x;
    ImDrawList* dl = ImGui::GetWindowDrawList();

    ImGui::Dummy(ImVec2(0, 26.0f * s));
    ImVec2 logoCenter(ImGui::GetWindowPos().x + ImGui::GetWindowWidth() * 0.5f,
                      ImGui::GetCursorScreenPos().y + 44.0f * s);
    theme::DrawCubeLogo(dl, logoCenter, 40.0f * s);
    ImGui::Dummy(ImVec2(0, 96.0f * s));

    // Title centered
    ImGui::SetWindowFontScale(1.45f);
    const char* title = "DeskBox";
    ImVec2 ts = ImGui::CalcTextSize(title);
    ImGui::SetCursorPosX((ImGui::GetWindowWidth() - ts.x) * 0.5f);
    ImGui::TextColored(theme::TextPrimary, "%s", title);
    ImGui::SetWindowFontScale(1.0f);

    const char* sub = "Native Linux Desktop  •  Box64 + Wine (.exe)";
    ImVec2 ss = ImGui::CalcTextSize(sub);
    ImGui::SetCursorPosX((ImGui::GetWindowWidth() - ss.x) * 0.5f);
    ImGui::TextColored(theme::TextMuted, "%s", sub);

    ImGui::Dummy(ImVec2(0, 22.0f * s));

    // Bundled core panel
    if (theme::BeginCard("##boot_core", 215.0f * s, false, s)) {
        ImGui::TextColored(theme::Cyan, "BUNDLED CORE STATUS");
        ImGui::Separator();
        ImGui::Dummy(ImVec2(0, 2.0f * s));
        DrawCoreRow("Native ImGui Engine (GLES3)", true, s);
        DrawCoreRow("PRoot Container Engine", state.core.hasProot, s);
        DrawCoreRow("Box64 x86_64 Translator", state.core.hasBox64, s);
        DrawCoreRow("Real Desktop Display (RFB/VNC)", state.core.hasX11, s);
        DrawCoreRow("File Access (/sdcard/DeskBox)", state.storageGranted, s);
    }
    theme::EndCard();

    ImGui::Dummy(ImVec2(0, 14.0f * s));

    // First-time online desktop selector
    if (theme::BeginCard("##boot_pack", 200.0f * s, true, s)) {
        ImGui::TextColored(theme::TextPrimary, "Choose First-Time Desktop Pack (Online)");
        ImGui::TextColored(theme::TextMuted, "Core app is offline; big desktop packs download online.");
        ImGui::Dummy(ImVec2(0, 6.0f * s));

        if (ImGui::RadioButton("Debian 12 + LXQt (Light • 280 MB)  [Recommended]",
                               state.selectedBootPack == 0)) {
            state.selectedBootPack = 0;
        }
        ImGui::Dummy(ImVec2(0, 4.0f * s));
        if (ImGui::RadioButton("Ubuntu 24.04 + XFCE (Full • 640 MB)",
                               state.selectedBootPack == 1)) {
            state.selectedBootPack = 1;
        }
        ImGui::Dummy(ImVec2(0, 6.0f * s));
        ImGui::TextColored(theme::Emerald, "+ Optional Wine + Box64 (.exe) pack inside Packages tab");
    }
    theme::EndCard();

    ImGui::Dummy(ImVec2(0, 18.0f * s));

    // Primary cyan action buttons
    ImGui::PushStyleColor(ImGuiCol_Button, theme::Cyan);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.24f, 0.88f, 0.96f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, theme::CyanDark);
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.04f, 0.08f, 0.12f, 1.0f));
    if (ImGui::Button("ENTER DESKBOX DASHBOARD", ImVec2(w, 50.0f * s))) {
        state.showBootSplash = false;
    }
    ImGui::PopStyleColor(4);

    ImGui::Dummy(ImVec2(0, 8.0f * s));
    if (ImGui::Button("Download Selected Pack Now", ImVec2(w, 44.0f * s))) {
        const char* packId = (state.selectedBootPack == 0) ? "debian12-lxqt" : "ubuntu24-xfce";
        state.PushAction(std::string("DOWNLOAD|") + packId);
        state.showBootSplash = false;
        state.activeTab = Tab::Packages;
    }

    ImGui::Dummy(ImVec2(0, 12.0f * s));
    const char* footer = "Shared Folder: /sdcard/DeskBox  •  ARM64 (GLES3)";
    ImVec2 fs = ImGui::CalcTextSize(footer);
    ImGui::SetCursorPosX((ImGui::GetWindowWidth() - fs.x) * 0.5f);
    ImGui::TextColored(theme::TextMuted, "%s", footer);
}

} // namespace deskbox::ui
