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
    ImGui::TextColored(ready ? theme::Emerald() : theme::Amber(), ready ? "[OK]" : "[!!]");
    ImGui::SameLine(48.0f * scale);
    ImGui::TextColored(theme::TextPrimary(), "%s", label);
    ImGui::SameLine(ImGui::GetWindowWidth() - 90.0f * scale);
    theme::DrawBadge(ready ? "Ready" : "Need", ready ? theme::Emerald() : theme::Amber(), scale * 0.78f);
}

void RenderBootSplash(AppState& state) {
    const float s = state.uiScale;
    ImGui::BeginChild("##boot_scroll", ImVec2(0, 0), false);

    const float w = ImGui::GetContentRegionAvail().x;
    ImDrawList* dl = ImGui::GetWindowDrawList();

    // Soft top ambient purple glow
    ImVec2 winPos = ImGui::GetWindowPos();
    dl->AddCircleFilled(ImVec2(winPos.x + ImGui::GetWindowWidth() * 0.5f, winPos.y + 40.0f * s),
                        160.0f * s,
                        ImGui::GetColorU32(ImVec4(theme::Accent().x, theme::Accent().y, theme::Accent().z, 0.12f)), 48);

    ImGui::Dummy(ImVec2(0, 14.0f * s));
    ImVec2 logoCenter(winPos.x + ImGui::GetWindowWidth() * 0.5f, ImGui::GetCursorScreenPos().y + 38.0f * s);
    theme::DrawMonitorLogo(dl, logoCenter, 72.0f * s);
    ImGui::Dummy(ImVec2(0, 86.0f * s));

    // Title centered: ZX Desktop
    ImGui::SetWindowFontScale(1.48f);
    const char* title = "ZX Desktop";
    ImVec2 ts = ImGui::CalcTextSize(title);
    ImGui::SetCursorPosX((ImGui::GetWindowWidth() - ts.x) * 0.5f);
    ImGui::TextColored(theme::TextPrimary(), "%s", title);
    ImGui::SetWindowFontScale(1.0f);

    const char* sub = "First-Time Resource Setup | Powered by ZX Studio";
    ImVec2 ss = ImGui::CalcTextSize(sub);
    ImGui::SetCursorPosX((ImGui::GetWindowWidth() - ss.x) * 0.5f);
    ImGui::TextColored(theme::TextMuted(), "%s", sub);

    ImGui::Dummy(ImVec2(0, 14.0f * s));

    // Check if any download/extract is currently running
    const PackageInfo* activePkg = nullptr;
    int installedCount = 0;
    for (const auto& p : state.packages) {
        if (p.status == 4) installedCount++;
        if (p.status == 1 || p.status == 3) activePkg = &p;
    }

    if (activePkg != nullptr) {
        // Show clean live full-setup progress card while downloading/installing ALL resources!
        if (theme::BeginCard("##boot_progress", 184.0f * s, true, s)) {
            ImGui::TextColored(theme::Accent(), "INSTALLING ALL DESKTOP TOOLS...");
            ImGui::Separator();
            ImGui::Dummy(ImVec2(0, 6.0f * s));
            ImGui::TextColored(theme::TextPrimary(), "%s", activePkg->name.c_str());
            char ov[80];
            if (activePkg->status == 1) {
                std::snprintf(ov, sizeof(ov), "%.1f / %d MB | %.1f MB/s (%.0f%%)",
                              activePkg->downloadedMb, activePkg->sizeMb,
                              activePkg->speedMbps, activePkg->progress * 100.0f);
            } else {
                std::snprintf(ov, sizeof(ov), "%s | %.0f%%",
                              activePkg->errorMsg.empty() ? "Extracting..." : activePkg->errorMsg.c_str(),
                              activePkg->progress * 100.0f);
            }
            ImGui::ProgressBar(activePkg->progress, ImVec2(-1.0f, 34.0f * s), ov);
            ImGui::Dummy(ImVec2(0, 6.0f * s));
            ImGui::TextColored(theme::Emerald(), "Installed: %d / %zu packs", installedCount, state.packages.size());
            ImGui::TextColored(theme::TextMuted(), "Home UI will open automatically when ready.");
        }
        theme::EndCard();
        ImGui::Dummy(ImVec2(0, 12.0f * s));
    }

    // Core & Permissions checklist
    const float coreH = state.storageGranted ? 188.0f * s : 236.0f * s;
    if (theme::BeginCard("##boot_core", coreH, !state.storageGranted, s)) {
        ImGui::TextColored(theme::Accent(), "SYSTEM & PERMISSIONS");
        ImGui::Separator();
        ImGui::Dummy(ImVec2(0, 2.0f * s));
        DrawCoreRow("ImGui Engine (GLES3)", true, s);
        DrawCoreRow("PRoot Container Engine", state.core.hasProot, s);
        DrawCoreRow("Box64 x86_64 Engine", state.core.hasBox64, s);
        DrawCoreRow("Real Display (RFB/VNC)", state.core.hasX11, s);
        DrawCoreRow("File Access (DeskBox)", state.storageGranted, s);

        if (!state.storageGranted) {
            ImGui::Dummy(ImVec2(0, 4.0f * s));
            ImGui::PushStyleColor(ImGuiCol_Button, theme::Amber());
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.08f, 0.05f, 0.01f, 1.0f));
            if (ImGui::Button("GRANT FILE ACCESS PERMISSION", ImVec2(ImGui::GetContentRegionAvail().x, 38.0f * s))) {
                state.PushAction("REQUEST_STORAGE");
            }
            ImGui::PopStyleColor(2);
        }
    }
    theme::EndCard();

    ImGui::Dummy(ImVec2(0, 12.0f * s));

    // Pack selector
    int debMb = FindPackSize(state, "debian12-lxqt", 192);
    int ubuMb = FindPackSize(state, "ubuntu24-xfce", 112);

    if (theme::BeginCard("##boot_pack", 178.0f * s, true, s)) {
        ImGui::TextColored(theme::TextPrimary(), "Select Desktop OS Pack");
        ImGui::PushTextWrapPos(ImGui::GetWindowWidth() - 18.0f * s);
        ImGui::TextColored(theme::TextMuted(), "Downloads Desktop + Wine + Box64 + GPU Driver + DXVK:");
        ImGui::PopTextWrapPos();
        ImGui::Dummy(ImVec2(0, 4.0f * s));

        char debLabel[64];
        std::snprintf(debLabel, sizeof(debLabel), "Debian 12 + LXQt (%d MB) [Light]", debMb);
        if (ImGui::RadioButton(debLabel, state.selectedBootPack == 0)) state.selectedBootPack = 0;

        char ubuLabel[64];
        std::snprintf(ubuLabel, sizeof(ubuLabel), "Ubuntu 24.04 + XFCE (%d MB) [Full]", ubuMb);
        if (ImGui::RadioButton(ubuLabel, state.selectedBootPack == 1)) state.selectedBootPack = 1;
    }
    theme::EndCard();

    ImGui::Dummy(ImVec2(0, 14.0f * s));

    // Big glowing purple gradient setup button
    if (activePkg == nullptr) {
        if (theme::DrawGradientPillButton("##btn_dl_all_boot", "Install All Resources", ImVec2(w, 50.0f * s), s)) {
            const char* packId = (state.selectedBootPack == 0) ? "debian12-lxqt" : "ubuntu24-xfce";
            state.PushAction(std::string("DOWNLOAD_ALL|") + packId);
        }
        ImGui::Dummy(ImVec2(0, 8.0f * s));
    }

    if (ImGui::Button("Open Tools / Package Manager", ImVec2(w, 40.0f * s))) {
        state.userDismissedSetup = true;
        state.showBootSplash = false;
        state.activeTab = Tab::Tools;
    }
    ImGui::Dummy(ImVec2(0, 6.0f * s));
    if (ImGui::Button("Skip to Home UI", ImVec2(w, 36.0f * s))) {
        state.userDismissedSetup = true;
        state.showBootSplash = false;
        state.activeTab = Tab::Home;
    }

    ImGui::Dummy(ImVec2(0, 10.0f * s));
    ImGui::EndChild();
}

} // namespace deskbox::ui
