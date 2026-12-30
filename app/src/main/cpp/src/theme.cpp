#include "theme.h"

#include <cmath>

namespace deskbox::theme {

static const Palette kPresets[4] = {
    // 0: Pure Obsidian Dark (Default v5.0 -- bold crisp high-contrast dark texture)
    {
        ImVec4(0.016f, 0.020f, 0.031f, 1.00f), // #040508 OLED Black
        ImVec4(0.039f, 0.047f, 0.075f, 1.00f), // #0A0C13 Deep Carbon Card
        ImVec4(0.067f, 0.082f, 0.125f, 1.00f), // #111520 Elevated Surface
        ImVec4(0.024f, 0.027f, 0.043f, 0.99f), // #06070B Nav Bar
        ImVec4(0.145f, 0.184f, 0.275f, 0.90f), // #252F46 Crisp Border
        ImVec4(0.133f, 0.827f, 0.933f, 1.00f), // #22D3EE Electric Cyan
        ImVec4(0.231f, 0.510f, 0.965f, 1.00f), // #3B82F6 Electric Blue
        ImVec4(0.063f, 0.420f, 0.620f, 1.00f),
        ImVec4(0.063f, 0.725f, 0.506f, 1.00f), // #10B981 Emerald
        ImVec4(0.961f, 0.620f, 0.043f, 1.00f), // #F59E0B Amber
        ImVec4(0.937f, 0.267f, 0.267f, 1.00f), // #EF4444 Red
        ImVec4(0.980f, 0.988f, 1.000f, 1.00f), // Crisp Pure White
        ImVec4(0.560f, 0.630f, 0.745f, 1.00f)  // High-Contrast Muted
    },
    // 1: Cyber Purple
    {
        ImVec4(0.020f, 0.016f, 0.039f, 1.00f),
        ImVec4(0.051f, 0.043f, 0.094f, 1.00f),
        ImVec4(0.082f, 0.071f, 0.145f, 1.00f),
        ImVec4(0.027f, 0.024f, 0.055f, 0.99f),
        ImVec4(0.210f, 0.165f, 0.340f, 0.90f),
        ImVec4(0.659f, 0.333f, 0.969f, 1.00f),
        ImVec4(0.420f, 0.280f, 0.960f, 1.00f),
        ImVec4(0.320f, 0.140f, 0.650f, 1.00f),
        ImVec4(0.133f, 0.773f, 0.369f, 1.00f),
        ImVec4(0.961f, 0.620f, 0.043f, 1.00f),
        ImVec4(0.937f, 0.267f, 0.267f, 1.00f),
        ImVec4(0.980f, 0.984f, 1.000f, 1.00f),
        ImVec4(0.600f, 0.610f, 0.760f, 1.00f)
    },
    // 2: Emerald Matrix
    {
        ImVec4(0.014f, 0.028f, 0.024f, 1.00f),
        ImVec4(0.032f, 0.062f, 0.052f, 1.00f),
        ImVec4(0.056f, 0.100f, 0.084f, 1.00f),
        ImVec4(0.016f, 0.034f, 0.028f, 0.99f),
        ImVec4(0.115f, 0.275f, 0.210f, 0.90f),
        ImVec4(0.133f, 0.850f, 0.540f, 1.00f),
        ImVec4(0.045f, 0.640f, 0.560f, 1.00f),
        ImVec4(0.035f, 0.420f, 0.280f, 1.00f),
        ImVec4(0.133f, 0.850f, 0.540f, 1.00f),
        ImVec4(0.961f, 0.620f, 0.043f, 1.00f),
        ImVec4(0.937f, 0.267f, 0.267f, 1.00f),
        ImVec4(0.960f, 0.995f, 0.980f, 1.00f),
        ImVec4(0.540f, 0.710f, 0.640f, 1.00f)
    },
    // 3: Carbon Stealth (Monochrome High-Contrast)
    {
        ImVec4(0.020f, 0.020f, 0.022f, 1.00f),
        ImVec4(0.048f, 0.048f, 0.054f, 1.00f),
        ImVec4(0.084f, 0.084f, 0.094f, 1.00f),
        ImVec4(0.024f, 0.024f, 0.027f, 0.99f),
        ImVec4(0.200f, 0.205f, 0.225f, 0.95f),
        ImVec4(0.961f, 0.620f, 0.043f, 1.00f),
        ImVec4(0.976f, 0.451f, 0.086f, 1.00f),
        ImVec4(0.650f, 0.360f, 0.030f, 1.00f),
        ImVec4(0.133f, 0.773f, 0.369f, 1.00f),
        ImVec4(0.961f, 0.620f, 0.043f, 1.00f),
        ImVec4(0.937f, 0.267f, 0.267f, 1.00f),
        ImVec4(0.985f, 0.985f, 0.990f, 1.00f),
        ImVec4(0.620f, 0.630f, 0.660f, 1.00f)
    }
};

static int g_activePreset = 0;

const Palette& Current() {
    return kPresets[g_activePreset];
}

void SetThemePreset(int idx) {
    if (idx < 0 || idx > 3) idx = 0;
    g_activePreset = idx;
}

void ApplyDeskBoxTheme(float scale, int themeIdx) {
    SetThemePreset(themeIdx);
    const Palette& p = Current();

    ImGuiStyle& style = ImGui::GetStyle();
    style = ImGuiStyle();

    style.WindowRounding    = 12.0f * scale;
    style.ChildRounding     = 14.0f * scale;
    style.FrameRounding     = 10.0f * scale;
    style.PopupRounding     = 12.0f * scale;
    style.GrabRounding      = 8.0f * scale;
    style.TabRounding       = 8.0f * scale;
    style.ScrollbarRounding = 8.0f * scale;

    style.WindowBorderSize  = 0.0f;
    style.ChildBorderSize   = 1.4f;
    style.FrameBorderSize   = 1.0f;

    style.WindowPadding     = ImVec2(14.0f * scale, 12.0f * scale);
    style.FramePadding      = ImVec2(14.0f * scale, 10.0f * scale);
    style.ItemSpacing       = ImVec2(10.0f * scale, 10.0f * scale);
    style.ItemInnerSpacing  = ImVec2(8.0f * scale, 6.0f * scale);
    style.ScrollbarSize     = 8.0f * scale;
    style.GrabMinSize       = 18.0f * scale;

    ImVec4* c = style.Colors;
    c[ImGuiCol_WindowBg]             = p.bgDark;
    c[ImGuiCol_ChildBg]              = p.bgCard;
    c[ImGuiCol_PopupBg]              = p.bgCardAlt;
    c[ImGuiCol_Border]               = p.borderDim;
    c[ImGuiCol_Text]                 = p.textPrimary;
    c[ImGuiCol_TextDisabled]         = p.textMuted;
    c[ImGuiCol_FrameBg]              = p.bgCardAlt;
    c[ImGuiCol_FrameBgHovered]       = ImVec4(p.bgCardAlt.x + 0.05f, p.bgCardAlt.y + 0.05f, p.bgCardAlt.z + 0.07f, 1.0f);
    c[ImGuiCol_FrameBgActive]        = p.accentDark;
    c[ImGuiCol_Button]               = p.bgCardAlt;
    c[ImGuiCol_ButtonHovered]        = ImVec4(p.bgCardAlt.x + 0.06f, p.bgCardAlt.y + 0.07f, p.bgCardAlt.z + 0.10f, 1.0f);
    c[ImGuiCol_ButtonActive]         = p.accentDark;
    c[ImGuiCol_Header]               = p.bgCardAlt;
    c[ImGuiCol_HeaderHovered]        = p.accentDark;
    c[ImGuiCol_HeaderActive]         = p.accent;
    c[ImGuiCol_CheckMark]            = p.accent;
    c[ImGuiCol_SliderGrab]           = p.accent;
    c[ImGuiCol_SliderGrabActive]     = p.textPrimary;
    c[ImGuiCol_PlotHistogram]        = p.accent;
    c[ImGuiCol_Separator]            = p.borderDim;
    c[ImGuiCol_ScrollbarBg]          = ImVec4(0.01f, 0.01f, 0.02f, 0.5f);
    c[ImGuiCol_ScrollbarGrab]        = p.borderDim;
    c[ImGuiCol_ScrollbarGrabHovered] = p.accent;
}

void DrawDarkTextureBg(ImDrawList* dl, ImVec2 minPos, ImVec2 maxPos, float scale) {
    const Palette& p = Current();
    dl->AddRectFilled(minPos, maxPos, ImGui::GetColorU32(p.bgDark));
    // Crisp dark carbon micro-grid + subtle diagonal weave texture
    const float step = 28.0f * scale;
    const ImU32 gridCol = IM_COL32(255, 255, 255, 9);
    const ImU32 dotCol  = ImGui::GetColorU32(ImVec4(p.accent.x, p.accent.y, p.accent.z, 0.07f));
    for (float x = minPos.x; x < maxPos.x; x += step) {
        dl->AddLine(ImVec2(x, minPos.y), ImVec2(x, maxPos.y), gridCol, 1.0f);
    }
    for (float y = minPos.y; y < maxPos.y; y += step) {
        dl->AddLine(ImVec2(minPos.x, y), ImVec2(maxPos.x, y), gridCol, 1.0f);
    }
    for (float y = minPos.y + step * 0.5f; y < maxPos.y; y += step * 2.0f) {
        for (float x = minPos.x + step * 0.5f; x < maxPos.x; x += step * 2.0f) {
            dl->AddCircleFilled(ImVec2(x, y), 1.3f * scale, dotCol, 6);
        }
    }
    // Subtle top ambient edge accent glow
    dl->AddRectFilledMultiColor(
        minPos,
        ImVec2(maxPos.x, minPos.y + 130.0f * scale),
        ImGui::GetColorU32(ImVec4(p.accent.x, p.accent.y, p.accent.z, 0.09f)),
        ImGui::GetColorU32(ImVec4(p.accentAlt.x, p.accentAlt.y, p.accentAlt.z, 0.05f)),
        ImGui::GetColorU32(ImVec4(0.0f, 0.0f, 0.0f, 0.0f)),
        ImGui::GetColorU32(ImVec4(0.0f, 0.0f, 0.0f, 0.0f))
    );
}

void DrawBoldText(ImDrawList* dl, ImVec2 pos, ImU32 col, const char* text, float scale) {
    float off = 0.65f * scale;
    dl->AddText(pos, col, text);
    dl->AddText(ImVec2(pos.x + off, pos.y), col, text);
}

void DrawBadge(const char* text, const ImVec4& color, float scale) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 pos = ImGui::GetCursorScreenPos();
    ImVec2 txtSize = ImGui::CalcTextSize(text);
    float padX = 9.0f * scale;
    float padY = 4.0f * scale;
    ImVec2 maxPos(pos.x + txtSize.x + padX * 2.0f, pos.y + txtSize.y + padY * 2.0f);

    ImVec4 bg(color.x, color.y, color.z, 0.16f);
    ImVec4 border(color.x, color.y, color.z, 0.78f);
    dl->AddRectFilled(pos, maxPos, ImGui::GetColorU32(bg), 6.0f * scale);
    dl->AddRect(pos, maxPos, ImGui::GetColorU32(border), 6.0f * scale, 0, 1.3f);
    DrawBoldText(dl, ImVec2(pos.x + padX, pos.y + padY), ImGui::GetColorU32(color), text, scale);

    ImGui::Dummy(ImVec2(txtSize.x + padX * 2.0f, txtSize.y + padY * 2.0f));
}

bool BeginCard(const char* id, float height, bool highlighted, float scale) {
    const Palette& p = Current();
    ImGui::PushStyleColor(ImGuiCol_ChildBg, p.bgCard);
    ImGui::PushStyleColor(ImGuiCol_Border, highlighted ? p.accent : p.borderDim);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, highlighted ? 1.8f : 1.3f);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 14.0f * scale);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f * scale, 12.0f * scale));
    return ImGui::BeginChild(id, ImVec2(0.0f, height), true, ImGuiWindowFlags_NoScrollbar);
}

void EndCard() {
    ImGui::EndChild();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(2);
}

void DrawMonitorLogo(ImDrawList* dl, ImVec2 center, float size) {
    const Palette& p = Current();
    float half = size * 0.5f;
    ImVec2 bMin(center.x - half, center.y - half);
    ImVec2 bMax(center.x + half, center.y + half);

    // Outer ambient glow + rounded squircle badge
    dl->AddRectFilled(ImVec2(bMin.x - 4, bMin.y - 4), ImVec2(bMax.x + 4, bMax.y + 4),
                      ImGui::GetColorU32(ImVec4(p.accent.x, p.accent.y, p.accent.z, 0.24f)), size * 0.30f);
    dl->AddRectFilledMultiColor(
        bMin, bMax,
        ImGui::GetColorU32(p.accent),
        ImGui::GetColorU32(p.accentAlt),
        ImGui::GetColorU32(p.accentAlt),
        ImGui::GetColorU32(p.accentDark)
    );
    // Monitor frame inside
    float mw = size * 0.62f, mh = size * 0.44f;
    ImVec2 mMin(center.x - mw * 0.5f, center.y - mh * 0.56f);
    ImVec2 mMax(center.x + mw * 0.5f, center.y + mh * 0.44f);
    dl->AddRectFilled(mMin, mMax, IM_COL32(14, 18, 38, 240), size * 0.08f);
    dl->AddRect(mMin, mMax, IM_COL32(230, 224, 255, 220), size * 0.08f, 0, size * 0.055f);
    // Stand
    dl->AddRectFilled(ImVec2(center.x - size * 0.08f, mMax.y),
                      ImVec2(center.x + size * 0.08f, mMax.y + size * 0.11f),
                      IM_COL32(220, 215, 255, 230));
    dl->AddLine(ImVec2(center.x - size * 0.18f, mMax.y + size * 0.12f),
                ImVec2(center.x + size * 0.18f, mMax.y + size * 0.12f),
                IM_COL32(230, 224, 255, 230), size * 0.05f);
    // Small prompt >_ inside monitor
    ImVec2 p1(mMin.x + mw * 0.22f, mMin.y + mh * 0.30f);
    ImVec2 p2(mMin.x + mw * 0.40f, mMin.y + mh * 0.50f);
    ImVec2 p3(mMin.x + mw * 0.22f, mMin.y + mh * 0.70f);
    dl->AddLine(p1, p2, IM_COL32(56, 189, 248, 255), size * 0.05f);
    dl->AddLine(p2, p3, IM_COL32(56, 189, 248, 255), size * 0.05f);
    dl->AddLine(ImVec2(mMin.x + mw * 0.46f, mMin.y + mh * 0.70f),
                ImVec2(mMin.x + mw * 0.68f, mMin.y + mh * 0.70f),
                IM_COL32(192, 132, 252, 255), size * 0.05f);
}

void DrawHeroMonitorPreview(ImDrawList* dl, ImVec2 minPos, ImVec2 maxPos, float scale) {
    const Palette& p = Current();
    float availW = maxPos.x - minPos.x;
    float availH = maxPos.y - minPos.y;
    // Maintain crisp 16:10 aspect ratio on both portrait and landscape screens!
    float targetW = availH * 1.55f;
    float w = (targetW < availW) ? targetW : availW;
    float ox = minPos.x + (availW - w) * 0.5f;
    float h = availH;

    ImVec2 glowC(ox + w * 0.5f, minPos.y + h * 0.45f);
    dl->AddCircleFilled(glowC, h * 0.56f, ImGui::GetColorU32(ImVec4(p.accent.x, p.accent.y, p.accent.z, 0.20f)), 32);

    ImVec2 sMin(ox + w * 0.04f, minPos.y + h * 0.12f);
    ImVec2 sMax(ox + w * 0.96f, minPos.y + h * 0.76f);
    dl->AddRectFilled(sMin, sMax, IM_COL32(8, 12, 28, 255), 8.0f * scale);
    dl->AddRectFilledMultiColor(
        ImVec2(sMin.x + 3.0f * scale, sMin.y + 3.0f * scale),
        ImVec2(sMax.x - 3.0f * scale, sMax.y - 3.0f * scale),
        IM_COL32(12, 34, 88, 255),
        IM_COL32(28, 108, 224, 255),
        IM_COL32(94, 42, 198, 255),
        IM_COL32(10, 22, 62, 255)
    );
    ImVec2 c((sMin.x + sMax.x) * 0.5f, (sMin.y + sMax.y) * 0.52f);
    float r = (sMax.y - sMin.y) * 0.36f;
    dl->AddCircleFilled(ImVec2(c.x - r * 0.35f, c.y + r * 0.05f), r * 0.72f, IM_COL32(56, 189, 248, 165), 24);
    dl->AddCircleFilled(ImVec2(c.x + r * 0.28f, c.y - r * 0.12f), r * 0.62f, IM_COL32(129, 140, 248, 185), 24);
    dl->AddCircleFilled(ImVec2(c.x, c.y + r * 0.22f), r * 0.52f, IM_COL32(192, 132, 252, 150), 24);
    dl->AddRectFilled(ImVec2(sMin.x + 3.0f * scale, sMax.y - 9.0f * scale),
                      ImVec2(sMax.x - 3.0f * scale, sMax.y - 3.0f * scale),
                      IM_COL32(10, 14, 28, 210));
    dl->AddRect(sMin, sMax, ImGui::GetColorU32(ImVec4(0.60f, 0.55f, 0.95f, 0.85f)), 8.0f * scale, 0, 2.0f * scale);

    float cx = (sMin.x + sMax.x) * 0.5f;
    dl->AddRectFilled(ImVec2(cx - 8.0f * scale, sMax.y),
                      ImVec2(cx + 8.0f * scale, sMax.y + 15.0f * scale),
                      IM_COL32(42, 46, 78, 255));
    dl->AddRectFilled(ImVec2(cx - 26.0f * scale, sMax.y + 13.0f * scale),
                      ImVec2(cx + 26.0f * scale, sMax.y + 19.0f * scale),
                      ImGui::GetColorU32(p.accent), 3.0f * scale);
}

bool DrawGradientPillButton(const char* id, const char* label, ImVec2 size, float scale) {
    const Palette& p = Current();
    ImVec2 pos = ImGui::GetCursorScreenPos();
    bool pressed = ImGui::InvisibleButton(id, size);
    bool hovered = ImGui::IsItemHovered();
    bool active = ImGui::IsItemActive();

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 maxPos(pos.x + size.x, pos.y + size.y);
    float rad = size.y * 0.5f;

    // Soft glowing aura
    dl->AddRectFilled(ImVec2(pos.x - 3.0f * scale, pos.y - 2.0f * scale),
                      ImVec2(maxPos.x + 3.0f * scale, maxPos.y + 4.0f * scale),
                      ImGui::GetColorU32(ImVec4(p.accent.x, p.accent.y, p.accent.z, hovered ? 0.42f : 0.28f)),
                      rad + 3.0f * scale);

    // Seamless pill gradient via vertex color interpolation (zero seam!)
    int vtxStart = dl->VtxBuffer.Size;
    dl->AddRectFilled(pos, maxPos, IM_COL32(255, 255, 255, 255), rad);
    int vtxEnd = dl->VtxBuffer.Size;
    ImVec4 c0 = active ? p.accentDark : p.accent;
    ImVec4 c1 = active ? p.accentDark : p.accentAlt;
    for (int i = vtxStart; i < vtxEnd; ++i) {
        ImDrawVert& v = dl->VtxBuffer[i];
        float t = (size.x > 1.0f) ? ((v.pos.x - pos.x) / size.x) : 0.0f;
        if (t < 0.0f) t = 0.0f;
        if (t > 1.0f) t = 1.0f;
        float r = c0.x + (c1.x - c0.x) * t;
        float g = c0.y + (c1.y - c0.y) * t;
        float b = c0.z + (c1.z - c0.z) * t;
        v.col = ImGui::ColorConvertFloat4ToU32(ImVec4(r, g, b, 1.0f));
    }
    dl->AddRect(pos, maxPos, IM_COL32(255, 255, 255, 70), rad, 0, 1.2f);

    ImVec2 ts = ImGui::CalcTextSize(label);
    ImVec2 tPos(pos.x + (size.x - ts.x) * 0.5f + 4.0f * scale, pos.y + (size.y - ts.y) * 0.5f);

    float triX = tPos.x - 16.0f * scale;
    float cy = pos.y + size.y * 0.5f;
    dl->AddTriangleFilled(
        ImVec2(triX - 5.0f * scale, cy - 6.0f * scale),
        ImVec2(triX - 5.0f * scale, cy + 6.0f * scale),
        ImVec2(triX + 5.0f * scale, cy),
        IM_COL32(255, 255, 255, 245)
    );
    DrawBoldText(dl, tPos, IM_COL32(255, 255, 255, 255), label, scale);

    float cx = maxPos.x - 22.0f * scale;
    dl->AddLine(ImVec2(cx - 3.5f * scale, cy - 5.0f * scale), ImVec2(cx + 2.5f * scale, cy), IM_COL32(255, 255, 255, 220), 2.0f * scale);
    dl->AddLine(ImVec2(cx + 2.5f * scale, cy), ImVec2(cx - 3.5f * scale, cy + 5.0f * scale), IM_COL32(255, 255, 255, 220), 2.0f * scale);

    return pressed;
}

void DrawFolderIcon(ImDrawList* dl, ImVec2 c, float r) {
    ImU32 main = IM_COL32(56, 189, 248, 255);
    ImU32 tab = IM_COL32(14, 165, 233, 255);
    dl->AddRectFilled(ImVec2(c.x - r, c.y - r * 0.72f), ImVec2(c.x - r * 0.1f, c.y - r * 0.25f), tab, r * 0.2f);
    dl->AddRectFilled(ImVec2(c.x - r, c.y - r * 0.45f), ImVec2(c.x + r, c.y + r * 0.72f), main, r * 0.22f);
}

void DrawTerminalIcon(ImDrawList* dl, ImVec2 c, float r) {
    dl->AddRectFilled(ImVec2(c.x - r, c.y - r * 0.78f), ImVec2(c.x + r, c.y + r * 0.78f), IM_COL32(30, 36, 56, 255), r * 0.24f);
    dl->AddRect(ImVec2(c.x - r, c.y - r * 0.78f), ImVec2(c.x + r, c.y + r * 0.78f), IM_COL32(180, 195, 225, 220), r * 0.24f, 0, r * 0.13f);
    dl->AddLine(ImVec2(c.x - r * 0.52f, c.y - r * 0.30f), ImVec2(c.x - r * 0.12f, c.y), IM_COL32(255, 255, 255, 245), r * 0.16f);
    dl->AddLine(ImVec2(c.x - r * 0.12f, c.y), ImVec2(c.x - r * 0.52f, c.y + r * 0.30f), IM_COL32(255, 255, 255, 245), r * 0.16f);
    dl->AddLine(ImVec2(c.x + r * 0.05f, c.y + r * 0.30f), ImVec2(c.x + r * 0.52f, c.y + r * 0.30f), IM_COL32(255, 255, 255, 245), r * 0.16f);
}

void DrawAppsGridIcon(ImDrawList* dl, ImVec2 c, float r) {
    float g = r * 0.16f;
    float s = r * 0.68f;
    dl->AddRectFilled(ImVec2(c.x - s - g, c.y - s - g), ImVec2(c.x - g, c.y - g), IM_COL32(251, 146, 60, 255), r * 0.18f);
    dl->AddRectFilled(ImVec2(c.x + g, c.y - s - g), ImVec2(c.x + s + g, c.y - g), IM_COL32(192, 132, 252, 255), r * 0.18f);
    dl->AddRectFilled(ImVec2(c.x - s - g, c.y + g), ImVec2(c.x - g, c.y + s + g), IM_COL32(52, 211, 153, 255), r * 0.18f);
    dl->AddRectFilled(ImVec2(c.x + g, c.y + g), ImVec2(c.x + s + g, c.y + s + g), IM_COL32(56, 189, 248, 255), r * 0.18f);
}

void DrawGearIcon(ImDrawList* dl, ImVec2 c, float r, ImU32 color) {
    for (int i = 0; i < 8; ++i) {
        float a = i * (3.14159265f * 0.25f);
        ImVec2 p1(c.x + std::cos(a) * r * 0.60f, c.y + std::sin(a) * r * 0.60f);
        ImVec2 p2(c.x + std::cos(a) * r * 0.98f, c.y + std::sin(a) * r * 0.98f);
        dl->AddLine(p1, p2, color, r * 0.34f);
    }
    dl->AddCircleFilled(c, r * 0.68f, color, 20);
    dl->AddCircleFilled(c, r * 0.28f, ImGui::GetColorU32(Current().bgCard), 16);
}

void DrawPaletteIcon(ImDrawList* dl, ImVec2 c, float r) {
    dl->AddCircleFilled(c, r * 0.92f, IM_COL32(192, 132, 252, 255), 24);
    dl->AddCircleFilled(ImVec2(c.x - r * 0.35f, c.y - r * 0.22f), r * 0.17f, IM_COL32(251, 191, 36, 255), 12);
    dl->AddCircleFilled(ImVec2(c.x + r * 0.25f, c.y - r * 0.32f), r * 0.17f, IM_COL32(56, 189, 248, 255), 12);
    dl->AddCircleFilled(ImVec2(c.x + r * 0.36f, c.y + r * 0.18f), r * 0.17f, IM_COL32(52, 211, 153, 255), 12);
    dl->AddCircleFilled(ImVec2(c.x - r * 0.18f, c.y + r * 0.36f), r * 0.22f, ImGui::GetColorU32(Current().bgCard), 12);
}

void DrawInfoIcon(ImDrawList* dl, ImVec2 c, float r) {
    dl->AddCircleFilled(c, r * 0.92f, IM_COL32(56, 189, 248, 255), 24);
    dl->AddCircleFilled(ImVec2(c.x, c.y - r * 0.38f), r * 0.13f, IM_COL32(255, 255, 255, 255), 10);
    dl->AddLine(ImVec2(c.x, c.y - r * 0.08f), ImVec2(c.x, c.y + r * 0.45f), IM_COL32(255, 255, 255, 255), r * 0.22f);
}

void DrawBoltIcon(ImDrawList* dl, ImVec2 c, float r) {
    ImVec2 pts[6] = {
        ImVec2(c.x + r * 0.15f, c.y - r * 0.95f),
        ImVec2(c.x - r * 0.65f, c.y + r * 0.08f),
        ImVec2(c.x - r * 0.02f, c.y + r * 0.08f),
        ImVec2(c.x - r * 0.18f, c.y + r * 0.95f),
        ImVec2(c.x + r * 0.68f, c.y - r * 0.12f),
        ImVec2(c.x + r * 0.05f, c.y - r * 0.12f)
    };
    dl->AddConcavePolyFilled(pts, 6, ImGui::GetColorU32(Current().emerald));
}

void DrawNavIcon(ImDrawList* dl, int tabIdx, ImVec2 c, float r, ImU32 color) {
    if (tabIdx == 0) { // Home
        ImVec2 roof[3] = { ImVec2(c.x, c.y - r), ImVec2(c.x - r, c.y - r * 0.05f), ImVec2(c.x + r, c.y - r * 0.05f) };
        dl->AddTriangleFilled(roof[0], roof[1], roof[2], color);
        dl->AddRectFilled(ImVec2(c.x - r * 0.65f, c.y - r * 0.10f), ImVec2(c.x + r * 0.65f, c.y + r * 0.85f), color, r * 0.15f);
    } else if (tabIdx == 1) { // Desktop
        dl->AddRect(ImVec2(c.x - r, c.y - r * 0.72f), ImVec2(c.x + r, c.y + r * 0.45f), color, r * 0.2f, 0, r * 0.18f);
        dl->AddLine(ImVec2(c.x, c.y + r * 0.45f), ImVec2(c.x, c.y + r * 0.82f), color, r * 0.20f);
        dl->AddLine(ImVec2(c.x - r * 0.50f, c.y + r * 0.82f), ImVec2(c.x + r * 0.50f, c.y + r * 0.82f), color, r * 0.18f);
    } else if (tabIdx == 2) { // Tools (wrench cross)
        dl->AddLine(ImVec2(c.x - r * 0.78f, c.y - r * 0.78f), ImVec2(c.x + r * 0.78f, c.y + r * 0.78f), color, r * 0.24f);
        dl->AddLine(ImVec2(c.x + r * 0.78f, c.y - r * 0.78f), ImVec2(c.x - r * 0.78f, c.y + r * 0.78f), color, r * 0.24f);
    } else { // More (3 dots)
        dl->AddCircleFilled(ImVec2(c.x - r * 0.62f, c.y), r * 0.22f, color, 12);
        dl->AddCircleFilled(ImVec2(c.x, c.y), r * 0.22f, color, 12);
        dl->AddCircleFilled(ImVec2(c.x + r * 0.62f, c.y), r * 0.22f, color, 12);
    }
}

void DrawSmoothCrosshair(ImDrawList* dl, ImVec2 pos, float scale, int styleIdx, bool pressed) {
    const Palette& p = Current();
    ImU32 glowCol = ImGui::GetColorU32(ImVec4(p.accent.x, p.accent.y, p.accent.z, pressed ? 0.65f : 0.35f));
    ImU32 darkCol = IM_COL32(0, 0, 0, 220);
    ImU32 mainCol = pressed ? IM_COL32(34, 197, 94, 255) : IM_COL32(255, 255, 255, 250);

    if (styleIdx == 1) { // Classic PC Arrow Cursor
        ImVec2 arrow[7] = {
            pos,
            ImVec2(pos.x, pos.y + 18.0f * scale),
            ImVec2(pos.x + 5.0f * scale, pos.y + 13.5f * scale),
            ImVec2(pos.x + 8.5f * scale, pos.y + 20.5f * scale),
            ImVec2(pos.x + 11.5f * scale, pos.y + 19.0f * scale),
            ImVec2(pos.x + 8.0f * scale, pos.y + 12.2f * scale),
            ImVec2(pos.x + 13.5f * scale, pos.y + 12.0f * scale)
        };
        dl->AddConvexPolyFilled(arrow, 7, mainCol);
        dl->AddPolyline(arrow, 7, darkCol, ImDrawFlags_Closed, 1.5f * scale);
        return;
    }

    if (styleIdx == 2) { // Hybrid Glowing Dot
        dl->AddCircleFilled(pos, 10.0f * scale, glowCol, 20);
        dl->AddCircle(pos, 7.0f * scale, darkCol, 20, 2.2f * scale);
        dl->AddCircle(pos, 6.0f * scale, mainCol, 20, 1.5f * scale);
        dl->AddCircleFilled(pos, 2.6f * scale, ImGui::GetColorU32(p.accent), 12);
        return;
    }

    // Default 0: Precision Smooth Crosshair (requested by user!)
    float gap = (pressed ? 3.0f : 5.0f) * scale;
    float arm = 12.0f * scale;
    // Soft glow ring
    dl->AddCircle(pos, gap + arm * 0.45f, glowCol, 24, 2.2f * scale);
    // Dark outline for contrast over both light and dark desktop windows
    dl->AddLine(ImVec2(pos.x - gap - arm, pos.y), ImVec2(pos.x - gap, pos.y), darkCol, 3.8f * scale);
    dl->AddLine(ImVec2(pos.x + gap, pos.y), ImVec2(pos.x + gap + arm, pos.y), darkCol, 3.8f * scale);
    dl->AddLine(ImVec2(pos.x, pos.y - gap - arm), ImVec2(pos.x, pos.y - gap), darkCol, 3.8f * scale);
    dl->AddLine(ImVec2(pos.x, pos.y + gap), ImVec2(pos.x, pos.y + gap + arm), darkCol, 3.8f * scale);
    // Crisp white inner crosshair
    dl->AddLine(ImVec2(pos.x - gap - arm, pos.y), ImVec2(pos.x - gap, pos.y), mainCol, 1.9f * scale);
    dl->AddLine(ImVec2(pos.x + gap, pos.y), ImVec2(pos.x + gap + arm, pos.y), mainCol, 1.9f * scale);
    dl->AddLine(ImVec2(pos.x, pos.y - gap - arm), ImVec2(pos.x, pos.y - gap), mainCol, 1.9f * scale);
    dl->AddLine(ImVec2(pos.x, pos.y + gap), ImVec2(pos.x, pos.y + gap + arm), mainCol, 1.9f * scale);
    // Center precision dot
    dl->AddCircleFilled(pos, 2.2f * scale, ImGui::GetColorU32(pressed ? p.emerald : p.accent), 12);
}

} // namespace deskbox::theme
