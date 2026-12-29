#include "theme.h"

#include <cmath>

namespace deskbox::theme {

void ApplyDeskBoxTheme(float scale) {
    ImGuiStyle& style = ImGui::GetStyle();
    style = ImGuiStyle(); // reset cleanly

    style.WindowRounding    = 12.0f * scale;
    style.ChildRounding     = 12.0f * scale;
    style.FrameRounding     = 9.0f * scale;
    style.PopupRounding     = 10.0f * scale;
    style.GrabRounding      = 8.0f * scale;
    style.TabRounding       = 8.0f * scale;
    style.ScrollbarRounding = 8.0f * scale;

    style.WindowBorderSize  = 0.0f;
    style.ChildBorderSize   = 1.2f;
    style.FrameBorderSize   = 0.0f;

    style.WindowPadding     = ImVec2(14.0f * scale, 12.0f * scale);
    style.FramePadding      = ImVec2(14.0f * scale, 10.0f * scale);
    style.ItemSpacing       = ImVec2(10.0f * scale, 10.0f * scale);
    style.ItemInnerSpacing  = ImVec2(8.0f * scale, 6.0f * scale);
    style.ScrollbarSize     = 10.0f * scale;
    style.GrabMinSize       = 20.0f * scale;

    ImVec4* c = style.Colors;
    c[ImGuiCol_WindowBg]             = BgDark;
    c[ImGuiCol_ChildBg]              = BgCard;
    c[ImGuiCol_PopupBg]              = BgCardAlt;
    c[ImGuiCol_Border]               = BorderDim;
    c[ImGuiCol_Text]                 = TextPrimary;
    c[ImGuiCol_TextDisabled]         = TextMuted;
    c[ImGuiCol_FrameBg]              = BgCardAlt;
    c[ImGuiCol_FrameBgHovered]       = ImVec4(0.16f, 0.22f, 0.30f, 1.0f);
    c[ImGuiCol_FrameBgActive]        = ImVec4(0.20f, 0.28f, 0.38f, 1.0f);
    c[ImGuiCol_Button]               = BgCardAlt;
    c[ImGuiCol_ButtonHovered]        = ImVec4(0.18f, 0.25f, 0.34f, 1.0f);
    c[ImGuiCol_ButtonActive]         = CyanDark;
    c[ImGuiCol_Header]               = BgCardAlt;
    c[ImGuiCol_HeaderHovered]        = ImVec4(0.16f, 0.22f, 0.30f, 1.0f);
    c[ImGuiCol_HeaderActive]         = CyanDark;
    c[ImGuiCol_CheckMark]            = Cyan;
    c[ImGuiCol_SliderGrab]           = Cyan;
    c[ImGuiCol_SliderGrabActive]     = TextPrimary;
    c[ImGuiCol_PlotHistogram]        = Cyan;
    c[ImGuiCol_Separator]            = BorderDim;
    c[ImGuiCol_ScrollbarBg]          = ImVec4(0.05f, 0.07f, 0.10f, 0.5f);
    c[ImGuiCol_ScrollbarGrab]        = ImVec4(0.24f, 0.32f, 0.42f, 0.8f);
    c[ImGuiCol_ScrollbarGrabHovered] = CyanDark;
}

void DrawBadge(const char* text, const ImVec4& color, float scale) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 pos = ImGui::GetCursorScreenPos();
    ImVec2 txtSize = ImGui::CalcTextSize(text);
    float padX = 9.0f * scale;
    float padY = 4.0f * scale;
    ImVec2 maxPos(pos.x + txtSize.x + padX * 2.0f, pos.y + txtSize.y + padY * 2.0f);

    ImVec4 bg(color.x, color.y, color.z, 0.18f);
    ImVec4 border(color.x, color.y, color.z, 0.65f);
    dl->AddRectFilled(pos, maxPos, ImGui::GetColorU32(bg), 6.0f * scale);
    dl->AddRect(pos, maxPos, ImGui::GetColorU32(border), 6.0f * scale, 0, 1.0f);
    dl->AddText(ImVec2(pos.x + padX, pos.y + padY), ImGui::GetColorU32(color), text);

    ImGui::Dummy(ImVec2(txtSize.x + padX * 2.0f, txtSize.y + padY * 2.0f));
}

bool BeginCard(const char* id, float height, bool highlighted, float scale) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, BgCard);
    ImGui::PushStyleColor(ImGuiCol_Border, highlighted ? Cyan : BorderDim);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, highlighted ? 1.8f : 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 12.0f * scale);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f * scale, 12.0f * scale));
    return ImGui::BeginChild(id, ImVec2(0.0f, height), true, ImGuiWindowFlags_NoScrollbar);
}

void EndCard() {
    ImGui::EndChild();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(2);
}

void DrawCubeLogo(ImDrawList* dl, ImVec2 center, float r) {
    const float dx = r * 0.866f;
    const float dy = r * 0.50f;
    ImVec2 top(center.x, center.y - r);
    ImVec2 rightTop(center.x + dx, center.y - dy);
    ImVec2 rightBot(center.x + dx, center.y + dy);
    ImVec2 bot(center.x, center.y + r);
    ImVec2 leftBot(center.x - dx, center.y + dy);
    ImVec2 leftTop(center.x - dx, center.y - dy);

    ImU32 fill = ImGui::GetColorU32(ImVec4(0.08f, 0.14f, 0.20f, 1.0f));
    ImU32 cyan = ImGui::GetColorU32(Cyan);
    ImU32 green = ImGui::GetColorU32(Emerald);

    ImVec2 hex[6] = { top, rightTop, rightBot, bot, leftBot, leftTop };
    dl->AddConvexPolyFilled(hex, 6, fill);
    dl->AddPolyline(hex, 6, cyan, ImDrawFlags_Closed, r * 0.085f);

    dl->AddLine(center, top, ImGui::GetColorU32(ImVec4(0.13f, 0.83f, 0.93f, 0.0f)), 1.0f);
    dl->AddLine(center, leftTop, cyan, r * 0.075f);
    dl->AddLine(center, rightTop, cyan, r * 0.075f);
    dl->AddLine(center, bot, cyan, r * 0.075f);

    // Terminal ">_" prompt on left face
    ImVec2 p1(center.x - dx * 0.62f, center.y - dy * 0.15f);
    ImVec2 p2(center.x - dx * 0.34f, center.y + dy * 0.15f);
    ImVec2 p3(center.x - dx * 0.62f, center.y + dy * 0.45f);
    dl->AddLine(p1, p2, green, r * 0.08f);
    dl->AddLine(p2, p3, green, r * 0.08f);
    dl->AddLine(ImVec2(center.x - dx * 0.28f, center.y + dy * 0.52f),
                ImVec2(center.x - dx * 0.10f, center.y + dy * 0.62f), green, r * 0.08f);
}

} // namespace deskbox::theme
