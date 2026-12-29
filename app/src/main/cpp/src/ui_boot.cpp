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

static void DrawSetupPackRow(const char* label, const PackageInfo* pkg, float s) {
    const int st = pkg ? pkg->status : 0;
    const char* badge = "Pending";
    ImVec4 col = theme::TextMuted();
    if (st == 4) { badge = "Ready"; col = theme::Emerald(); }
    else if (st == 1) { badge = "Downloading"; col = theme::Accent(); }
    else if (st == 3) { badge = "Extracting"; col = theme::Amber(); }
    else if (st == 2) { badge = "Saved"; col = theme::Amber(); }
    else if (st == 5) { badge = "Retry"; col = theme::Danger(); }

    ImGui::TextColored(st == 4 ? theme::Emerald() : (st == 1 || st == 3 ? theme::Accent() : theme::TextMuted()),
                       st == 4 ? "[OK]" : (st == 1 || st == 3 ? "[>>]" : "[  ]"));
    ImGui::SameLine(44.0f * s);
    ImGui::TextColored(theme::TextPrimary(), "%s", label);
    ImGui::SameLine(ImGui::GetWindowWidth() - 102.0f * s);
    theme::DrawBadge(badge, col, s * 0.74f);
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

    ImGui::Dummy(ImVec2(0, 12.0f * s));
    ImVec2 logoCenter(winPos.x + ImGui::GetWindowWidth() * 0.5f, ImGui::GetCursorScreenPos().y + 34.0f * s);
    theme::DrawMonitorLogo(dl, logoCenter, 66.0f * s);
    ImGui::Dummy(ImVec2(0, 78.0f * s));

    // Centered Branding
    ImGui::SetWindowFontScale(1.46f);
    const char* title = "ZX Desktop";
    ImVec2 ts = ImGui::CalcTextSize(title);
    ImGui::SetCursorPosX((ImGui::GetWindowWidth() - ts.x) * 0.5f);
    ImGui::TextColored(p.textPrimary, "%s", title);
    ImGui::SetWindowFontScale(1.0f);

    const char* sub = "One-Time Resource Setup | Offline Forever";
    ImVec2 ss = ImGui::CalcTextSize(sub);
    ImGui::SetCursorPosX((ImGui::GetWindowWidth() - ss.x) * 0.5f);
    ImGui::TextColored(p.textMuted, "%s", sub);

    ImGui::Dummy(ImVec2(0, 14.0f * s));

    // Determine GPU driver for this phone automatically
    bool isAdreno = (state.telemetry.gpuRenderer.find("Adreno") != std::string::npos ||
                     state.telemetry.gpuRenderer.find("adreno") != std::string::npos);
    const char* gpuId = isAdreno ? "mesa-turnip" : "virgl-universal";
    const char* gpuLabel = isAdreno ? "Turnip Vulkan (Adreno)" : "VirGL Universal (Mali/All)";

    const PackageInfo* pUbu = FindPack(state, "ubuntu24-xfce");
    const PackageInfo* pWine = FindPack(state, "wine-box64-exe");
    const PackageInfo* pGpu = FindPack(state, gpuId);
    const PackageInfo* pDxvk = FindPack(state, "dxvk-vkd3d");

    const PackageInfo* needed[4] = { pUbu, pWine, pGpu, pDxvk };
    int readyCount = 0;
    const PackageInfo* activePkg = nullptr;
    float masterSum = 0.0f;
    for (int i = 0; i < 4; ++i) {
        if (!needed[i]) continue;
        if (needed[i]->status == 4) { readyCount++; masterSum += 1.0f; }
        else if (needed[i]->status == 1 || needed[i]->status == 3) {
            activePkg = needed[i];
            masterSum += (needed[i]->status == 1) ? (needed[i]->progress * 0.65f) : (0.65f + needed[i]->progress * 0.35f);
        }
    }
    float masterProg = masterSum / 4.0f;

    // 1. Live Master Progress Card (always super crisp & clear!)
    if (activePkg != nullptr) {
        if (theme::BeginCard("##boot_master_prog", 198.0f * s, true, s)) {
            ImGui::TextColored(p.accent, "DOWNLOADING & INSTALLING ALL RESOURCES...");
            ImGui::Separator();
            ImGui::Dummy(ImVec2(0, 4.0f * s));
            char ovMaster[64];
            std::snprintf(ovMaster, sizeof(ovMaster), "Total: %d / 4 Ready (%.0f%%)", readyCount, masterProg * 100.0f);
            ImGui::ProgressBar(masterProg, ImVec2(-1.0f, 28.0f * s), ovMaster);

            ImGui::Dummy(ImVec2(0, 6.0f * s));
            ImGui::TextColored(p.textPrimary, "%s", activePkg->name.c_str());
            char ovCur[96];
            if (activePkg->status == 1) {
                std::snprintf(ovCur, sizeof(ovCur), "%.1f / %d MB | %.1f MB/s (%.0f%%)",
                              activePkg->downloadedMb, activePkg->sizeMb,
                              activePkg->speedMbps, activePkg->progress * 100.0f);
            } else {
                std::snprintf(ovCur, sizeof(ovCur), "%s | %.0f%%",
                              activePkg->errorMsg.empty() ? "Extracting files..." : activePkg->errorMsg.c_str(),
                              activePkg->progress * 100.0f);
            }
            ImGui::ProgressBar(activePkg->progress, ImVec2(-1.0f, 28.0f * s), ovCur);
            ImGui::Dummy(ImVec2(0, 4.0f * s));
            ImGui::TextColored(p.emerald, "Stored in /sdcard/DeskBox/Packs (offline ready!).");
        }
        theme::EndCard();
        ImGui::Dummy(ImVec2(0, 12.0f * s));
    }

    // 2. 4-Pack Resource Checklist Card
    if (theme::BeginCard("##boot_checklist", 196.0f * s, activePkg == nullptr, s)) {
        ImGui::TextColored(p.accent, "REQUIRED RESOURCES (1-TIME DOWNLOAD)");
        ImGui::Separator();
        ImGui::Dummy(ImVec2(0, 4.0f * s));
        DrawSetupPackRow("Ubuntu 24.04 Dark + Firefox", pUbu, s);
        ImGui::Dummy(ImVec2(0, 3.0f * s));
        DrawSetupPackRow("Wine 11.23 + Box64 (.EXE)", pWine, s);
        ImGui::Dummy(ImVec2(0, 3.0f * s));
        DrawSetupPackRow(gpuLabel, pGpu, s);
        ImGui::Dummy(ImVec2(0, 3.0f * s));
        DrawSetupPackRow("DXVK 3.2.1 (DirectX)", pDxvk, s);
        ImGui::Dummy(ImVec2(0, 6.0f * s));
        ImGui::TextColored(p.textMuted, "Includes HD Dark XFCE4, Audio, Browser, Dev & Archives.");
    }
    theme::EndCard();

    ImGui::Dummy(ImVec2(0, 12.0f * s));

    // 3. Permissions Card (compact)
    if (!state.storageGranted) {
        if (theme::BeginCard("##boot_perm", 104.0f * s, true, s)) {
            ImGui::TextColored(p.amber, "Storage Permission Needed (for Offline Packs)");
            ImGui::Dummy(ImVec2(0, 6.0f * s));
            ImGui::PushStyleColor(ImGuiCol_Button, p.amber);
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.08f, 0.05f, 0.01f, 1.0f));
            if (ImGui::Button("GRANT FILE ACCESS PERMISSION", ImVec2(-1.0f, 38.0f * s))) {
                state.PushAction("REQUEST_STORAGE");
            }
            ImGui::PopStyleColor(2);
        }
        theme::EndCard();
        ImGui::Dummy(ImVec2(0, 12.0f * s));
    }

    // 4. Primary Action Button: Download & Install ALL in one shot!
    if (activePkg == nullptr) {
        if (theme::DrawGradientPillButton("##btn_dl_all_boot", "Download & Install All (Offline)", ImVec2(w, 52.0f * s), s)) {
            state.PushAction("DOWNLOAD_ALL|ubuntu24-xfce");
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

    ImGui::Dummy(ImVec2(0, 16.0f * s));
    ImGui::EndChild();
}

} // namespace deskbox::ui
