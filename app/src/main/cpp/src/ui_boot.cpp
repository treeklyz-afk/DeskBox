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

    // Centered Branding
    ImGui::SetWindowFontScale(1.48f);
    const char* title = "ZX Desktop";
    ImVec2 ts = ImGui::CalcTextSize(title);
    ImGui::SetCursorPosX((ImGui::GetWindowWidth() - ts.x) * 0.5f);
    ImGui::TextColored(p.textPrimary, "%s", title);
    ImGui::SetWindowFontScale(1.0f);

    const char* sub = "1-File All-In-One Setup | Offline Forever";
    ImVec2 ss = ImGui::CalcTextSize(sub);
    ImGui::SetCursorPosX((ImGui::GetWindowWidth() - ss.x) * 0.5f);
    ImGui::TextColored(p.textMuted, "%s", sub);

    ImGui::Dummy(ImVec2(0, 16.0f * s));

    const PackageInfo* bundle = FindPack(state, "zx-kali-nethunter");
    const char* dlId = "zx-kali-nethunter";
    const int sizeMb = bundle ? bundle->sizeMb : 680;
    const bool localReady = (bundle && bundle->status == 2 && bundle->errorMsg.find("Found ") != std::string::npos);

    const PackageInfo* activePkg = nullptr;
    for (const auto& pk : state.packages) {
        if (pk.status == 1 || pk.status == 3) { activePkg = &pk; break; }
    }

    if (activePkg != nullptr) {
        if (theme::BeginCard("##boot_single_prog", 174.0f * s, true, s)) {
            ImGui::TextColored(p.accent, activePkg->status == 1 ? "DOWNLOADING KALI zx.tar.gz..." : "FAST EXTRACTING zx.tar...");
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
                              activePkg->errorMsg.empty() ? "Extracting files..." : activePkg->errorMsg.c_str(),
                              activePkg->progress * 100.0f);
            }
            ImGui::ProgressBar(activePkg->progress, ImVec2(-1.0f, 36.0f * s), ov);
            ImGui::Dummy(ImVec2(0, 6.0f * s));
            ImGui::TextColored(p.emerald, "Saved permanently in /sdcard/DeskBox/Packs (offline ready!).");
        }
        theme::EndCard();
        ImGui::Dummy(ImVec2(0, 12.0f * s));
    }

    // What's inside the single Kali NetHunter zx.tar.gz bundle
    if (theme::BeginCard("##boot_allinone", 214.0f * s, activePkg == nullptr, s)) {
        ImGui::TextColored(p.accent, "KALI NETHUNTER v3.1 (zx.tar.gz)");
        ImGui::Separator();
        ImGui::Dummy(ImVec2(0, 4.0f * s));
        ImGui::TextColored(p.emerald, "[OK]"); ImGui::SameLine(); ImGui::Text("Kali Dark XFCE4 + Icons + Wallpaper (Fixed!)");
        ImGui::TextColored(p.emerald, "[OK]"); ImGui::SameLine(); ImGui::Text("Fast Boot + Zero Zombie Xvnc + Live Audio");
        ImGui::TextColored(p.emerald, "[OK]"); ImGui::SameLine(); ImGui::Text("Firefox ESR (Fixed Net + Dark Mode)");
        ImGui::TextColored(p.emerald, "[OK]"); ImGui::SameLine(); ImGui::Text("Winlator Stack: Wine 11.23 + Box64 + DXVK");
        ImGui::TextColored(p.emerald, "[OK]"); ImGui::SameLine(); ImGui::Text("RE/Kali: radare2, gdb, binwalk, nmap, tshark");
        ImGui::Dummy(ImVec2(0, 4.0f * s));
        if (localReady) {
            ImGui::TextColored(p.emerald, "AUTO-DETECTED: %s", bundle->errorMsg.c_str());
        } else {
            ImGui::TextColored(p.textMuted, "1-File zx.tar.gz (~%d MB). Or copy zx.tar to Download!", sizeMb);
        }
    }
    theme::EndCard();

    ImGui::Dummy(ImVec2(0, 12.0f * s));

    if (!state.storageGranted) {
        if (theme::BeginCard("##boot_perm", 104.0f * s, true, s)) {
            ImGui::TextColored(p.amber, "Storage Permission Needed (Auto-Detect zx.tar)");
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

    if (activePkg == nullptr) {
        char btnLabel[96];
        if (localReady) {
            std::snprintf(btnLabel, sizeof(btnLabel), "Extract Local zx.tar (0 MB Data)");
        } else {
            std::snprintf(btnLabel, sizeof(btnLabel), "Download & Extract zx.tar.gz (%d MB)", sizeMb);
        }
        if (theme::DrawGradientPillButton("##btn_dl_all_boot", btnLabel, ImVec2(w, 52.0f * s), s)) {
            state.PushAction(std::string("DOWNLOAD|") + dlId);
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
