#include "ui_renderer.h"
#include "theme.h"

#include "imgui.h"
#include <cstdio>

namespace deskbox::ui {

static const PackageInfo* FindInstalledDesktop(const AppState& state) {
    for (const auto& p : state.packages) {
        if (p.category == "desktop" && p.status == 4) return &p;
    }
    return nullptr;
}

static bool DrawGridTile(const char* id, const char* label, int iconKind, float tileW, float tileH, float s) {
    ImVec2 pos = ImGui::GetCursorScreenPos();
    bool pressed = ImGui::InvisibleButton(id, ImVec2(tileW, tileH));
    bool hovered = ImGui::IsItemHovered();
    bool active = ImGui::IsItemActive();

    const auto& p = theme::Current();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 maxPos(pos.x + tileW, pos.y + tileH);

    ImVec4 bg = active ? p.accentDark : (hovered ? p.bgCardAlt : p.bgCard);
    dl->AddRectFilled(pos, maxPos, ImGui::GetColorU32(bg), 14.0f * s);
    dl->AddRect(pos, maxPos, ImGui::GetColorU32(hovered ? p.accent : p.borderDim), 14.0f * s, 0, 1.1f);

    ImVec2 iconC(pos.x + tileW * 0.5f, pos.y + tileH * 0.39f);
    float r = 17.0f * s;
    switch (iconKind) {
        case 0: theme::DrawFolderIcon(dl, iconC, r); break;
        case 1: theme::DrawTerminalIcon(dl, iconC, r); break;
        case 2: theme::DrawAppsGridIcon(dl, iconC, r); break;
        case 3: theme::DrawGearIcon(dl, iconC, r, IM_COL32(203, 213, 225, 255)); break;
        case 4: theme::DrawPaletteIcon(dl, iconC, r); break;
        default: theme::DrawInfoIcon(dl, iconC, r); break;
    }

    ImVec2 ts = ImGui::CalcTextSize(label);
    dl->AddText(ImVec2(pos.x + (tileW - ts.x) * 0.5f, pos.y + tileH * 0.70f),
                ImGui::GetColorU32(p.textPrimary), label);
    return pressed;
}

void RenderHomeTab(AppState& state, float contentHeight) {
    const float s = state.uiScale;
    const auto& p = theme::Current();
    ImGui::BeginChild("##home_scroll", ImVec2(0, contentHeight), false);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 wp = ImGui::GetWindowPos();
    const float fullW = ImGui::GetContentRegionAvail().x;

    // Subtle ambient top glow matching ZX Desktop reference
    dl->AddCircleFilled(ImVec2(wp.x + ImGui::GetWindowWidth() * 0.25f, wp.y + 42.0f * s),
                        120.0f * s, ImGui::GetColorU32(ImVec4(p.accent.x, p.accent.y, p.accent.z, 0.14f)), 36);

    // 1. Top Header: Glowing Monitor Logo + "ZX Desktop" + Settings Gear
    ImVec2 headerPos = ImGui::GetCursorScreenPos();
    theme::DrawMonitorLogo(dl, ImVec2(headerPos.x + 30.0f * s, headerPos.y + 30.0f * s), 54.0f * s);

    ImGui::SetCursorPos(ImVec2(78.0f * s, headerPos.y - wp.y + 6.0f * s));
    ImGui::SetWindowFontScale(1.42f);
    ImGui::TextColored(p.accent, "ZX");
    ImGui::SameLine(0, 8.0f * s);
    ImGui::TextColored(p.textPrimary, "Desktop");
    ImGui::SetWindowFontScale(1.0f);

    ImGui::SetCursorPos(ImVec2(78.0f * s, headerPos.y - wp.y + 38.0f * s));
    ImGui::TextColored(p.textMuted, "Your Android Device, Your Desktop");

    // Top-right settings gear button
    ImVec2 gearPos(wp.x + ImGui::GetWindowWidth() - 46.0f * s, headerPos.y + 12.0f * s);
    ImGui::SetCursorScreenPos(ImVec2(gearPos.x - 10.0f * s, gearPos.y - 6.0f * s));
    if (ImGui::InvisibleButton("##top_gear", ImVec2(40.0f * s, 40.0f * s))) {
        state.activeTab = Tab::More;
        state.moreSubTab = 0;
    }
    theme::DrawGearIcon(dl, ImVec2(gearPos.x + 10.0f * s, gearPos.y + 14.0f * s), 11.5f * s,
                        ImGui::GetColorU32(p.textPrimary));

    ImGui::SetCursorScreenPos(ImVec2(headerPos.x, headerPos.y + 74.0f * s));
    ImGui::Dummy(ImVec2(0, 6.0f * s));

    // 2. Hero Card: Monitor Preview + "Real Desktop Experience On Your Phone" + Gradient "Enter Desktop" Pill
    const float heroH = 228.0f * s;
    if (theme::BeginCard("##zx_hero", heroH, true, s)) {
        ImVec2 cPos = ImGui::GetCursorScreenPos();
        float innerW = ImGui::GetContentRegionAvail().x;
        ImDrawList* cdl = ImGui::GetWindowDrawList();

        // Ambient glow inside card
        cdl->AddCircleFilled(ImVec2(cPos.x + innerW * 0.30f, cPos.y + 62.0f * s),
                             88.0f * s, ImGui::GetColorU32(ImVec4(p.accentAlt.x, p.accentAlt.y, p.accentAlt.z, 0.16f)), 32);

        // Angled glossy PC monitor preview on left
        theme::DrawHeroMonitorPreview(cdl,
                                      ImVec2(cPos.x, cPos.y + 6.0f * s),
                                      ImVec2(cPos.x + innerW * 0.48f, cPos.y + 132.0f * s), s);

        // Bold headline on right
        ImGui::SetCursorScreenPos(ImVec2(cPos.x + innerW * 0.51f, cPos.y + 18.0f * s));
        ImGui::SetWindowFontScale(1.22f);
        ImGui::PushTextWrapPos(cPos.x + innerW);
        ImGui::TextColored(p.textPrimary, "Real Desktop\nExperience");
        ImGui::SetWindowFontScale(1.0f);
        ImGui::SetCursorScreenPos(ImVec2(cPos.x + innerW * 0.51f, cPos.y + 82.0f * s));
        ImGui::TextColored(p.textMuted, "On Your Phone");
        ImGui::PopTextWrapPos();

        // Big purple glowing pill button: Enter Desktop
        const PackageInfo* desk = FindInstalledDesktop(state);
        ImGui::SetCursorScreenPos(ImVec2(cPos.x + 8.0f * s, cPos.y + 136.0f * s));
        if (theme::DrawGradientPillButton("##hero_enter_desktop", "Enter Desktop",
                                           ImVec2(innerW - 16.0f * s, 50.0f * s), s)) {
            const char* id = desk ? desk->id.c_str() : "debian12-lxqt";
            const char* cmdName = desk ? desk->desktopCmd.c_str() : "startlxqt";
            std::string cmd = std::string("LAUNCH_DESKTOP|") + id + "|" + cmdName + "|" +
                              GetResolutionLabel(state.settings.resolutionIdx) + "|" +
                              GetGpuModeLabel(state.settings.gpuModeIdx) + "|" +
                              (state.settings.audioEnabled ? "1" : "0") + "|" +
                              (state.settings.box64Dynarec ? "1" : "0");
            state.PushAction(cmd);
        }
        ImGui::SetCursorScreenPos(ImVec2(cPos.x + 12.0f * s, cPos.y + 194.0f * s));
        if (desk) {
            ImGui::TextColored(p.emerald, "[OK] Real %s Ready (Offline)", desk->name.c_str());
        } else {
            ImGui::TextColored(p.amber, "[!] Tap Enter Desktop to Download Real Debian/Ubuntu");
        }
    }
    theme::EndCard();

    ImGui::Dummy(ImVec2(0, 12.0f * s));

    // 3. Exact 3x2 Quick Action Grid
    const float gap = 10.0f * s;
    const float tileW = (fullW - gap * 2.0f) / 3.0f;
    const float tileH = 98.0f * s;

    if (DrawGridTile("##tile_files", "File Manager", 0, tileW, tileH, s)) {
        if (!state.storageGranted) state.PushAction("REQUEST_STORAGE");
        else state.PushAction("PICK_EXE");
    }
    ImGui::SameLine(0, gap);
    if (DrawGridTile("##tile_term", "Terminal", 1, tileW, tileH, s)) {
        state.activeTab = Tab::More;
        state.moreSubTab = 1;
    }
    ImGui::SameLine(0, gap);
    if (DrawGridTile("##tile_apps", "Apps", 2, tileW, tileH, s)) {
        state.activeTab = Tab::More;
        state.moreSubTab = 2;
    }

    ImGui::Dummy(ImVec2(0, 2.0f * s));
    if (DrawGridTile("##tile_settings", "Settings", 3, tileW, tileH, s)) {
        state.activeTab = Tab::More;
        state.moreSubTab = 0;
    }
    ImGui::SameLine(0, gap);
    if (DrawGridTile("##tile_theme", "Theme", 4, tileW, tileH, s)) {
        state.showThemeModal = true;
    }
    ImGui::SameLine(0, gap);
    if (DrawGridTile("##tile_about", "About", 5, tileW, tileH, s)) {
        state.showAboutModal = true;
    }

    ImGui::Dummy(ImVec2(0, 10.0f * s));

    // 4. "Powered by ZX Studio" Bottom Pill Banner
    ImVec2 banPos = ImGui::GetCursorScreenPos();
    const float banH = 58.0f * s;
    if (ImGui::InvisibleButton("##zx_studio_bar", ImVec2(fullW, banH))) {
        state.showAboutModal = true;
    }
    ImDrawList* bdl = ImGui::GetWindowDrawList();
    bdl->AddRectFilled(banPos, ImVec2(banPos.x + fullW, banPos.y + banH), ImGui::GetColorU32(p.bgCard), 14.0f * s);
    bdl->AddRect(banPos, ImVec2(banPos.x + fullW, banPos.y + banH), ImGui::GetColorU32(p.borderDim), 14.0f * s, 0, 1.0f);
    theme::DrawBoltIcon(bdl, ImVec2(banPos.x + 28.0f * s, banPos.y + banH * 0.5f), 14.0f * s);
    bdl->AddText(ImVec2(banPos.x + 54.0f * s, banPos.y + 11.0f * s), ImGui::GetColorU32(p.textPrimary), "Powered by ZX Studio");
    bdl->AddText(ImVec2(banPos.x + 54.0f * s, banPos.y + 32.0f * s), ImGui::GetColorU32(p.textMuted), "Premium | Fast | Secure");
    // Right chevron '>'
    float cx = banPos.x + fullW - 22.0f * s;
    float cy = banPos.y + banH * 0.5f;
    bdl->AddLine(ImVec2(cx - 3.5f * s, cy - 5.0f * s), ImVec2(cx + 2.5f * s, cy), ImGui::GetColorU32(p.textMuted), 2.0f * s);
    bdl->AddLine(ImVec2(cx + 2.5f * s, cy), ImVec2(cx - 3.5f * s, cy + 5.0f * s), ImGui::GetColorU32(p.textMuted), 2.0f * s);

    ImGui::EndChild();
}

} // namespace deskbox::ui
