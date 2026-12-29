#pragma once

#include "imgui.h"

namespace deskbox::theme {

// Exact DeskBox visual palette from tour mockups
inline constexpr ImVec4 BgDark      = ImVec4(0.059f, 0.078f, 0.110f, 1.00f); // #0F141C
inline constexpr ImVec4 BgCard      = ImVec4(0.094f, 0.125f, 0.173f, 1.00f); // #18202C
inline constexpr ImVec4 BgCardAlt   = ImVec4(0.118f, 0.157f, 0.216f, 1.00f); // #1E2837
inline constexpr ImVec4 BgNav       = ImVec4(0.047f, 0.063f, 0.090f, 0.98f); // #0C1017
inline constexpr ImVec4 BorderDim   = ImVec4(0.180f, 0.235f, 0.310f, 0.85f);
inline constexpr ImVec4 Cyan        = ImVec4(0.133f, 0.827f, 0.933f, 1.00f); // #22D3EE
inline constexpr ImVec4 CyanDark    = ImVec4(0.082f, 0.560f, 0.650f, 1.00f);
inline constexpr ImVec4 Emerald     = ImVec4(0.063f, 0.725f, 0.506f, 1.00f); // #10B981
inline constexpr ImVec4 Amber       = ImVec4(0.961f, 0.620f, 0.043f, 1.00f); // #F59E0B
inline constexpr ImVec4 Danger      = ImVec4(0.937f, 0.267f, 0.267f, 1.00f); // #EF4444
inline constexpr ImVec4 TextPrimary = ImVec4(0.945f, 0.961f, 0.976f, 1.00f);
inline constexpr ImVec4 TextMuted   = ImVec4(0.580f, 0.639f, 0.722f, 1.00f);

void ApplyDeskBoxTheme(float scale);
void DrawBadge(const char* text, const ImVec4& color, float scale);
bool BeginCard(const char* id, float height, bool highlighted, float scale);
void EndCard();
void DrawCubeLogo(ImDrawList* dl, ImVec2 center, float radius);

} // namespace deskbox::theme
