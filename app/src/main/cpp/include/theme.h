#pragma once

#include "imgui.h"

namespace deskbox::theme {

// Dynamic accent palette (switchable from Home -> Theme!)
struct Palette {
    ImVec4 bgDark;
    ImVec4 bgCard;
    ImVec4 bgCardAlt;
    ImVec4 bgNav;
    ImVec4 borderDim;
    ImVec4 accent;      // Primary purple / cyan / emerald / blue
    ImVec4 accentAlt;   // Secondary gradient endpoint
    ImVec4 accentDark;
    ImVec4 emerald;
    ImVec4 amber;
    ImVec4 danger;
    ImVec4 textPrimary;
    ImVec4 textMuted;
};

const Palette& Current();
void SetThemePreset(int idx);

// Convenience live color references
inline ImVec4 BgDark()      { return Current().bgDark; }
inline ImVec4 BgCard()      { return Current().bgCard; }
inline ImVec4 BgCardAlt()   { return Current().bgCardAlt; }
inline ImVec4 BgNav()       { return Current().bgNav; }
inline ImVec4 BorderDim()   { return Current().borderDim; }
inline ImVec4 Accent()      { return Current().accent; }
inline ImVec4 AccentAlt()   { return Current().accentAlt; }
inline ImVec4 AccentDark()  { return Current().accentDark; }
inline ImVec4 Emerald()     { return Current().emerald; }
inline ImVec4 Amber()       { return Current().amber; }
inline ImVec4 Danger()      { return Current().danger; }
inline ImVec4 TextPrimary() { return Current().textPrimary; }
inline ImVec4 TextMuted()   { return Current().textMuted; }

void ApplyDeskBoxTheme(float scale, int themeIdx);
void DrawDarkTextureBg(ImDrawList* dl, ImVec2 minPos, ImVec2 maxPos, float scale);
void DrawBoldText(ImDrawList* dl, ImVec2 pos, ImU32 col, const char* text, float scale);
void DrawBadge(const char* text, const ImVec4& color, float scale);
bool BeginCard(const char* id, float height, bool highlighted, float scale);
void EndCard();

// Crisp custom vector graphics (zero missing font glyphs / zero '?' ever!)
void DrawMonitorLogo(ImDrawList* dl, ImVec2 center, float size);
void DrawHeroMonitorPreview(ImDrawList* dl, ImVec2 minPos, ImVec2 maxPos, float scale);
bool DrawGradientPillButton(const char* id, const char* label, ImVec2 size, float scale);

void DrawFolderIcon(ImDrawList* dl, ImVec2 c, float r);
void DrawTerminalIcon(ImDrawList* dl, ImVec2 c, float r);
void DrawAppsGridIcon(ImDrawList* dl, ImVec2 c, float r);
void DrawGearIcon(ImDrawList* dl, ImVec2 c, float r, ImU32 color);
void DrawPaletteIcon(ImDrawList* dl, ImVec2 c, float r);
void DrawInfoIcon(ImDrawList* dl, ImVec2 c, float r);
void DrawBoltIcon(ImDrawList* dl, ImVec2 c, float r);
void DrawNavIcon(ImDrawList* dl, int tabIdx, ImVec2 c, float r, ImU32 color);
void DrawSmoothCrosshair(ImDrawList* dl, ImVec2 pos, float scale, int styleIdx, bool pressed);

} // namespace deskbox::theme
