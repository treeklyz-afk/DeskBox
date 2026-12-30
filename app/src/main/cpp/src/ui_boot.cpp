#include "ui_renderer.h"
#include "theme.h"

#include "imgui.h"
#include <cstdio>

namespace deskbox::ui {

static const PackageInfo* FindPack(const AppState& state, const char* id) {
    for (const auto& p : state.packages) {
        if (p.id == id) return &p;
    }
    return nullptr;
}

void RenderBootSplash(AppState& state) {
    const float s = state.uiScale;
    const auto& p = theme::Current();
    ImGui::BeginChild("##boot_scroll", ImVec2(0, 0), false);

    const float w = ImGui::GetContentRegionAvail().x;
    ImDrawList* dl = ImGui::GetWindowDrawList();

    // Soft top ambient purple glow
    ImVec2 winPos = ImGui::GetWindowPos();
    dl->AddCircleFilled(ImVec2(winPos.x + ImGui::GetWindowWidth() * 0.5f, winPos.y + 42.0f * s),
                        160.0f * s,
                        ImGui::GetColorU32(ImVec4(p.accent.x, p.accent.y, p.accent.z, 0.14f)), 48);

    ImGui::Dummy(ImVec2(0, 14.0f * s));
    ImVec2 logoCenter(winPos.x + ImGui::GetWindowWidth() * 0.5f, ImGui::GetCursorScreenPos().y + 34.0f * s);
    theme::DrawMonitorLogo(dl, logoCenter, 68.0f * s);
    ImGui::Dummy(ImVec2(0, 80.0f * s));

    // Centered Branding (bold double-pass)
    ImGui::SetWindowFontScale(1.52f);
    const char* title = "ZX Desktop OS";
    ImVec2 ts = ImGui::CalcTextSize(title);
    ImVec2 tPos(winPos.x + (ImGui::GetWindowWidth() - ts.x) * 0.5f, ImGui::GetCursorScreenPos().y);
    theme::DrawBoldText(dl, tPos, ImGui::GetColorU32(p.textPrimary), title, s);
    ImGui::Dummy(ImVec2(0, ts.y + 4.0f * s));
    ImGui::SetWindowFontScale(1.0f);

    const char* sub = "Ubuntu 24.04 Embedded | Instant Offline Boot";
    ImVec2 ss = ImGui::CalcTextSize(sub);
    ImGui::SetCursorPosX((ImGui::GetWindowWidth() - ss.x) * 0.5f);
    ImGui::TextColored(p.accent, "%s", sub);

    ImGui::Dummy(ImVec2(0, 14.0f * s));

    const PackageInfo* bundle = FindPack(state, "zx-ubuntu-lite");
    const char* dlId = "zx-ubuntu-lite";
    const bool localReady = (bundle && bundle->status == 2 && bundle->errorMsg.find("Found ") != std::string::npos);

    const PackageInfo* activePkg = nullptr;
    for (const auto& pk : state.packages) {
        if (pk.status == 1 || pk.status == 3) { activePkg = &pk; break; }
    }

    if (activePkg != nullptr) {
        if (theme::BeginCard("##boot_single_prog", 174.0f * s, true, s)) {
            ImGui::TextColored(p.accent, activePkg->status == 1 ? "DOWNLOADING PACK..." : "EXTRACTING EMBEDDED UBUNTU...");
            ImGui::Separator();
            ImGui::Dummy(ImVec2(0, 6.0f * s));
            ImGui::TextColored(p.textPrimary, "%s", activePkg->name.c_str());
            char ov[96];
            if (activePkg->status == 1) {
                std::snprintf(ov, sizeof(ov), "%.1f / %d MB | %.1f MB/s (%.0f%%)",
                              activePkg->downloadedMb, activePkg->sizeMb,
                              activePkg->speedMbps, activePkg->progress * 100.0f);
            } else {
                std::snprintf(ov, sizeof(ov), "%s | %.0f%%",
                              activePkg->errorMsg.empty() ? "Preparing desktop..." : activePkg->errorMsg.c_str(),
                              activePkg->progress * 100.0f);
            }
            ImGui::ProgressBar(activePkg->progress, ImVec2(-1.0f, 38.0f * s), ov);
            ImGui::Dummy(ImVec2(0, 6.0f * s));
            ImGui::TextColored(p.emerald, "One-time fast unpack - saved offline forever!");
        }
        theme::EndCard();
        ImGui::Dummy(ImVec2(0, 12.0f * s));
    }

    if (theme::BeginCard("##boot_allinone", 218.0f * s, activePkg == nullptr, s)) {
        ImGui::TextColored(p.accent, "UBUNTU 24.04 LITE v5.0 (EMBEDDED)");
        ImGui::Separator();
        ImGui::Dummy(ImVec2(0, 4.0f * s));
        ImGui::TextColored(p.emerald, "[OK]"); ImGui::SameLine(); ImGui::Text("Fast Dark XFCE4 + Audio + Crisp Icons");
        ImGui::TextColored(p.emerald, "[OK]"); ImGui::SameLine(); ImGui::Text("Offline Ready - 0 MB Needed To Boot");
        ImGui::TextColored(p.emerald, "[OK]"); ImGui::SameLine(); ImGui::Text("Add-On Pack: Browser, Blender, GIMP, IDE");
        ImGui::TextColored(p.emerald, "[OK]"); ImGui::SameLine(); ImGui::Text("2-Tap .EXE Wizard + Wine 11.23 + Box64");
        ImGui::TextColored(p.emerald, "[OK]"); ImGui::SameLine(); ImGui::Text("C++ RE Scanner + B2 / R2 / GitHub Cloud");
        ImGui::Dummy(ImVec2(0, 4.0f * s));
        ImGui::TextColored(p.accent, "Pure Obsidian Dark | Bold Texture UI");
    }
    theme::EndCard();

    ImGui::Dummy(ImVec2(0, 12.0f * s));

    if (!state.storageGranted) {
        if (theme::BeginCard("##boot_perm", 104.0f * s, true, s)) {
            ImGui::TextColored(p.amber, "Storage Permission Needed (Files + Packs)");
            ImGui::Dummy(ImVec2(0, 6.0f * s));
            ImGui::PushStyleColor(ImGuiCol_Button, p.amber);
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.05f, 0.03f, 0.01f, 1.0f));
            if (ImGui::Button("GRANT FILE ACCESS PERMISSION", ImVec2(-1.0f, 38.0f * s))) {
                state.PushAction("REQUEST_STORAGE");
            }
            ImGui::PopStyleColor(2);
        }
        theme::EndCard();
        ImGui::Dummy(ImVec2(0, 12.0f * s));
    }

    if (activePkg == nullptr) {
        char btnLabel[96];
        if (localReady) {
            std::snprintf(btnLabel, sizeof(btnLabel), "Extract Local Ubuntu Pack (0 MB)");
        } else {
            std::snprintf(btnLabel, sizeof(btnLabel), "Setup Embedded Ubuntu (0 MB Data)");
        }
        if (theme::DrawGradientPillButton("##btn_dl_all_boot", btnLabel, ImVec2(w, 54.0f * s), s)) {
            state.PushAction(std::string("DOWNLOAD|") + dlId);
        }
        ImGui::Dummy(ImVec2(0, 8.0f * s));
    }

    if (ImGui::Button("Open Tools & ZX Apps Pack", ImVec2(w, 40.0f * s))) {
        state.userDismissedSetup = true;
        state.showBootSplash = false;
        state.activeTab = Tab::Tools;
    }
    ImGui::Dummy(ImVec2(0, 6.0f * s));
    if (ImGui::Button("Enter Home UI", ImVec2(w, 36.0f * s))) {
        state.userDismissedSetup = true;
        state.showBootSplash = false;
        state.activeTab = Tab::Home;
    }

    ImGui::Dummy(ImVec2(0, 16.0f * s));
    ImGui::EndChild();
}

} // namespace deskbox::ui
