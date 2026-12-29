#include "desktop_os.h"
#include "theme.h"
#include "vnc_client.h"

#include "imgui.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace deskbox {
VncClient& GetVncClient();
}

namespace deskbox::os {

static DesktopOsState g_os;

DesktopOsState& GetOsState() {
    return g_os;
}

static const char* AppShortName(DesktopApp a) {
    switch (a) {
        case DesktopApp::FileManager: return "Files";
        case DesktopApp::Terminal:    return "Terminal";
        case DesktopApp::AppCenter:   return "Apps";
        case DesktopApp::TaskManager: return "Tasks";
        case DesktopApp::TextEditor:  return "Editor";
        case DesktopApp::Calculator:  return "Calc";
        case DesktopApp::Settings:    return "Settings";
        case DesktopApp::ExeWizard:   return "Wine .EXE";
        case DesktopApp::LinuxX11:    return "Linux GUI";
        case DesktopApp::SysInfo:     return "System";
    }
    return "App";
}

void InitDesktopOs(AppState& app) {
    if (g_os.initialized) return;
    g_os.windows.clear();
    struct Spec { DesktopApp a; const char* t; float x, y, w, h; };
    const Spec specs[] = {
        { DesktopApp::FileManager, "File Manager",          95,  48, 640, 380 },
        { DesktopApp::Terminal,    "Terminal (Bash/PRoot)", 135, 68, 660, 390 },
        { DesktopApp::AppCenter,   "App Center (APT/Packs)",110, 52, 650, 400 },
        { DesktopApp::TaskManager, "Task Manager",          150, 56, 620, 390 },
        { DesktopApp::TextEditor,  "Text Editor",           170, 62, 620, 380 },
        { DesktopApp::Calculator,  "Calculator",            260, 72, 310, 370 },
        { DesktopApp::Settings,    "System Settings",       125, 50, 630, 400 },
        { DesktopApp::ExeWizard,   "Windows .EXE Wizard",   140, 58, 620, 385 },
        { DesktopApp::LinuxX11,    "Linux X11/Xvnc Status", 180, 70, 560, 320 },
        { DesktopApp::SysInfo,     "System & Network Info", 190, 74, 520, 320 }
    };
    for (const auto& sp : specs) {
        DesktopWindow w;
        w.app = sp.a;
        w.title = sp.t;
        w.x = sp.x;
        w.y = sp.y;
        w.w = sp.w;
        w.h = sp.h;
        g_os.windows.push_back(w);
    }
    g_os.fmPath = app.storageGranted ? "/sdcard/DeskBox" : "/sdcard";
    g_os.fmDirty = true;
    g_os.initialized = true;
}

void OpenApp(DesktopApp app, AppState& state) {
    InitDesktopOs(state);
    if (app == DesktopApp::LinuxX11 && GetVncClient().IsConnected()) {
        g_os.showX11Layer = true;
        g_os.startMenuOpen = false;
        return;
    }
    for (auto& w : g_os.windows) {
        if (w.app == app) {
            w.open = true;
            w.minimized = false;
            w.workspace = g_os.activeWorkspace;
            w.zOrder = ++g_os.zCounter;
            g_os.focusedApp = static_cast<int>(app);
            g_os.showX11Layer = false;
            break;
        }
    }
    g_os.startMenuOpen = false;
    g_os.showContextMenu = false;
    if (app == DesktopApp::FileManager) g_os.fmDirty = true;
}

void RefreshFileManager(DesktopOsState& os) {
    os.fmEntries.clear();
    std::error_code ec;
    fs::path p(os.fmPath);
    if (!fs::exists(p, ec) || !fs::is_directory(p, ec)) {
        os.fmStatus = "Folder inaccessible (check File Access permission)";
        os.fmDirty = false;
        return;
    }
    for (const auto& ent : fs::directory_iterator(p, fs::directory_options::skip_permission_denied, ec)) {
        if (ec) { ec.clear(); continue; }
        std::string nm = ent.path().filename().string();
        if (!os.fmShowHidden && !nm.empty() && nm[0] == '.') continue;
        FileEntry fe;
        fe.name = nm;
        fe.fullPath = ent.path().string();
        fe.isDir = ent.is_directory(ec);
        if (!fe.isDir) {
            fe.sizeBytes = static_cast<long long>(ent.file_size(ec));
            if (ec) { fe.sizeBytes = 0; ec.clear(); }
        }
        os.fmEntries.push_back(std::move(fe));
    }
    std::sort(os.fmEntries.begin(), os.fmEntries.end(), [](const FileEntry& a, const FileEntry& b) {
        if (a.isDir != b.isDir) return a.isDir > b.isDir;
        return a.name < b.name;
    });
    os.fmSelected = -1;
    os.fmStatus = "OK (" + std::to_string(os.fmEntries.size()) + " items)";
    os.fmDirty = false;
}

static bool LoadTextFile(const std::string& path, DesktopOsState& os) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs.is_open()) {
        os.editorStatus = "Cannot open: " + path;
        return false;
    }
    std::ostringstream oss;
    oss << ifs.rdbuf();
    std::string data = oss.str();
    if (data.size() >= sizeof(os.editorBuf)) data.resize(sizeof(os.editorBuf) - 1);
    std::memcpy(os.editorBuf, data.data(), data.size());
    os.editorBuf[data.size()] = '\0';
    std::strncpy(os.editorPath, path.c_str(), sizeof(os.editorPath) - 1);
    os.editorPath[sizeof(os.editorPath) - 1] = '\0';
    os.editorStatus = "Loaded " + std::to_string(data.size()) + " bytes";
    return true;
}

static bool SaveTextFile(DesktopOsState& os) {
    std::ofstream ofs(os.editorPath, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) {
        os.editorStatus = "Save failed (permission denied?)";
        return false;
    }
    size_t len = std::strlen(os.editorBuf);
    ofs.write(os.editorBuf, static_cast<std::streamsize>(len));
    ofs.flush();
    os.editorStatus = "Saved " + std::to_string(len) + " bytes!";
    os.fmDirty = true;
    return true;
}

static void DrawWallpaper(ImDrawList* bg, float fw, float fh, int wpIdx) {
    if (wpIdx == 1) { // Violet Aurora
        bg->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(fw, fh),
            IM_COL32(18, 12, 46, 255), IM_COL32(58, 22, 118, 255),
            IM_COL32(28, 16, 68, 255), IM_COL32(10, 10, 28, 255));
        bg->AddCircleFilled(ImVec2(fw * 0.72f, fh * 0.30f), fh * 0.45f, IM_COL32(168, 85, 247, 45), 48);
    } else if (wpIdx == 2) { // Cyber Teal
        bg->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(fw, fh),
            IM_COL32(8, 24, 38, 255), IM_COL32(12, 68, 92, 255),
            IM_COL32(10, 32, 48, 255), IM_COL32(6, 14, 24, 255));
        bg->AddCircleFilled(ImVec2(fw * 0.35f, fh * 0.65f), fh * 0.40f, IM_COL32(34, 211, 238, 38), 48);
    } else if (wpIdx == 3) { // Obsidian Minimal
        bg->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(fw, fh),
            IM_COL32(12, 14, 20, 255), IM_COL32(22, 26, 36, 255),
            IM_COL32(14, 16, 24, 255), IM_COL32(8, 10, 14, 255));
    } else { // Default 0: Windows-11 inspired deep #080D18 Navy Bloom
        bg->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(fw, fh),
            IM_COL32(8, 13, 24, 255), IM_COL32(16, 38, 86, 255),
            IM_COL32(12, 24, 58, 255), IM_COL32(6, 10, 22, 255));
        ImVec2 c(fw * 0.54f, fh * 0.46f);
        bg->AddCircleFilled(c, fh * 0.46f, IM_COL32(37, 99, 235, 36), 64);
        bg->AddCircleFilled(ImVec2(c.x - fh * 0.14f, c.y + fh * 0.05f), fh * 0.28f, IM_COL32(56, 189, 248, 36), 48);
        bg->AddCircleFilled(ImVec2(c.x + fh * 0.12f, c.y - fh * 0.06f), fh * 0.24f, IM_COL32(139, 92, 246, 38), 48);
    }
}

static void DrawDesktopIcon(ImDrawList* dl, int idx, const char* label, ImVec2 pos, float w, float h, float s,
                            AppState& state, DesktopApp targetApp) {
    ImGui::SetCursorScreenPos(pos);
    ImGui::PushID(idx + 500);
    bool clicked = ImGui::InvisibleButton("##desk_ico", ImVec2(w, h));
    bool hovered = ImGui::IsItemHovered();
    ImGui::PopID();

    if (clicked) {
        if (g_os.selectedIcon == idx) {
            OpenApp(targetApp, state);
        } else {
            g_os.selectedIcon = idx;
            OpenApp(targetApp, state); // Instant snappy phone-friendly single tap launch
        }
    }

    if (hovered || g_os.selectedIcon == idx) {
        dl->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + h),
                          IM_COL32(139, 92, 246, hovered ? 65 : 42), 10.0f * s);
        dl->AddRect(pos, ImVec2(pos.x + w, pos.y + h), IM_COL32(168, 85, 247, 130), 10.0f * s);
    }

    ImVec2 c(pos.x + w * 0.5f, pos.y + h * 0.38f);
    float r = 15.0f * s;
    switch (targetApp) {
        case DesktopApp::FileManager: theme::DrawFolderIcon(dl, c, r); break;
        case DesktopApp::Terminal:    theme::DrawTerminalIcon(dl, c, r); break;
        case DesktopApp::AppCenter:   theme::DrawAppsGridIcon(dl, c, r); break;
        case DesktopApp::TaskManager: theme::DrawBoltIcon(dl, c, r); break;
        case DesktopApp::TextEditor:
            dl->AddRectFilled(ImVec2(c.x - r * 0.78f, c.y - r * 0.90f), ImVec2(c.x + r * 0.78f, c.y + r * 0.90f), IM_COL32(226, 232, 240, 240), r * 0.16f);
            dl->AddLine(ImVec2(c.x - r * 0.48f, c.y - r * 0.35f), ImVec2(c.x + r * 0.48f, c.y - r * 0.35f), IM_COL32(51, 65, 85, 240), 2.0f * s);
            dl->AddLine(ImVec2(c.x - r * 0.48f, c.y), ImVec2(c.x + r * 0.48f, c.y), IM_COL32(51, 65, 85, 240), 2.0f * s);
            dl->AddLine(ImVec2(c.x - r * 0.48f, c.y + r * 0.35f), ImVec2(c.x + r * 0.25f, c.y + r * 0.35f), IM_COL32(51, 65, 85, 240), 2.0f * s);
            break;
        case DesktopApp::Calculator:
            dl->AddRectFilled(ImVec2(c.x - r * 0.76f, c.y - r * 0.90f), ImVec2(c.x + r * 0.76f, c.y + r * 0.90f), IM_COL32(30, 41, 59, 255), r * 0.22f);
            dl->AddRectFilled(ImVec2(c.x - r * 0.56f, c.y - r * 0.68f), ImVec2(c.x + r * 0.56f, c.y - r * 0.22f), IM_COL32(56, 189, 248, 240), r * 0.10f);
            dl->AddCircleFilled(ImVec2(c.x - r * 0.32f, c.y + r * 0.22f), r * 0.15f, IM_COL32(226, 232, 240, 240));
            dl->AddCircleFilled(ImVec2(c.x + r * 0.32f, c.y + r * 0.22f), r * 0.15f, IM_COL32(168, 85, 247, 255));
            dl->AddCircleFilled(ImVec2(c.x - r * 0.32f, c.y + r * 0.60f), r * 0.15f, IM_COL32(226, 232, 240, 240));
            dl->AddCircleFilled(ImVec2(c.x + r * 0.32f, c.y + r * 0.60f), r * 0.15f, IM_COL32(34, 197, 94, 255));
            break;
        case DesktopApp::Settings:    theme::DrawGearIcon(dl, c, r, IM_COL32(203, 213, 225, 255)); break;
        case DesktopApp::ExeWizard:
            dl->AddRectFilled(ImVec2(c.x - r * 0.85f, c.y - r * 0.85f), ImVec2(c.x + r * 0.85f, c.y + r * 0.85f), IM_COL32(14, 165, 233, 240), r * 0.24f);
            dl->AddText(ImVec2(c.x - 12.0f * s, c.y - 8.0f * s), IM_COL32(255, 255, 255, 255), "EXE");
            break;
        case DesktopApp::LinuxX11:    theme::DrawMonitorLogo(dl, c, r * 1.95f); break;
        default:                      theme::DrawInfoIcon(dl, c, r); break;
    }

    ImVec2 ts = ImGui::CalcTextSize(label);
    dl->AddText(ImVec2(pos.x + (w - ts.x) * 0.5f + 1.0f, pos.y + h * 0.72f + 1.0f), IM_COL32(0, 0, 0, 200), label);
    dl->AddText(ImVec2(pos.x + (w - ts.x) * 0.5f, pos.y + h * 0.72f), IM_COL32(241, 245, 249, 255), label);
}

static void RenderFileManagerApp(AppState& state, float s) {
    if (g_os.fmDirty) RefreshFileManager(g_os);

    if (ImGui::SmallButton("Home")) { g_os.fmPath = "/sdcard/DeskBox"; g_os.fmDirty = true; }
    ImGui::SameLine();
    if (ImGui::SmallButton("SDCard")) { g_os.fmPath = "/sdcard"; g_os.fmDirty = true; }
    ImGui::SameLine();
    if (ImGui::SmallButton("Up")) {
        fs::path p(g_os.fmPath);
        if (p.has_parent_path()) { g_os.fmPath = p.parent_path().string(); g_os.fmDirty = true; }
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Refresh")) g_os.fmDirty = true;
    ImGui::SameLine();
    if (ImGui::Checkbox("Hidden", &g_os.fmShowHidden)) g_os.fmDirty = true;

    ImGui::TextColored(theme::Accent(), "%s", g_os.fmPath.c_str());
    ImGui::SameLine(ImGui::GetContentRegionAvail().x - 140.0f * s);
    ImGui::TextColored(theme::TextMuted(), "%s", g_os.fmStatus.c_str());

    // Quick create bar
    ImGui::SetNextItemWidth(160.0f * s);
    ImGui::InputTextWithHint("##fm_new", "Folder/file name", g_os.fmNewName, sizeof(g_os.fmNewName));
    ImGui::SameLine();
    if (ImGui::SmallButton("+Folder") && g_os.fmNewName[0] != '\0') {
        std::error_code ec;
        fs::create_directories(fs::path(g_os.fmPath) / g_os.fmNewName, ec);
        g_os.fmStatus = ec ? "Create failed" : "Folder created!";
        g_os.fmNewName[0] = '\0';
        g_os.fmDirty = true;
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("+File") && g_os.fmNewName[0] != '\0') {
        std::ofstream ofs((fs::path(g_os.fmPath) / g_os.fmNewName).string());
        ofs << "";
        g_os.fmStatus = ofs ? "File created!" : "Create failed";
        g_os.fmNewName[0] = '\0';
        g_os.fmDirty = true;
    }
    if (!g_os.fmClipboardPath.empty()) {
        ImGui::SameLine();
        if (ImGui::SmallButton("Paste")) {
            std::error_code ec;
            fs::path src(g_os.fmClipboardPath);
            fs::path dst = fs::path(g_os.fmPath) / src.filename();
            if (g_os.fmClipboardCut) fs::rename(src, dst, ec);
            else fs::copy(src, dst, fs::copy_options::recursive | fs::copy_options::overwrite_existing, ec);
            g_os.fmStatus = ec ? "Paste failed" : "Pasted!";
            if (g_os.fmClipboardCut && !ec) g_os.fmClipboardPath.clear();
            g_os.fmDirty = true;
        }
    }
    ImGui::Separator();

    float listH = ImGui::GetContentRegionAvail().y - 36.0f * s;
    ImGui::BeginChild("##fm_list", ImVec2(0, listH > 60 ? listH : 60), true);
    for (int i = 0; i < static_cast<int>(g_os.fmEntries.size()); ++i) {
        const auto& e = g_os.fmEntries[i];
        char row[260];
        if (e.isDir) std::snprintf(row, sizeof(row), "[DIR]  %s", e.name.c_str());
        else std::snprintf(row, sizeof(row), "       %s  (%lld KB)", e.name.c_str(), (e.sizeBytes + 1023) / 1024);
        if (ImGui::Selectable(row, g_os.fmSelected == i)) {
            if (g_os.fmSelected == i) {
                if (e.isDir) {
                    g_os.fmPath = e.fullPath;
                    g_os.fmDirty = true;
                } else if (e.name.size() > 4 &&
                           (e.name.substr(e.name.size() - 4) == ".exe" || e.name.substr(e.name.size() - 4) == ".EXE")) {
                    OpenApp(DesktopApp::ExeWizard, state);
                } else {
                    LoadTextFile(e.fullPath, g_os);
                    OpenApp(DesktopApp::TextEditor, state);
                }
            } else {
                g_os.fmSelected = i;
            }
        }
    }
    ImGui::EndChild();

    if (g_os.fmSelected >= 0 && g_os.fmSelected < static_cast<int>(g_os.fmEntries.size())) {
        const auto& sel = g_os.fmEntries[g_os.fmSelected];
        if (ImGui::SmallButton("Open")) {
            if (sel.isDir) { g_os.fmPath = sel.fullPath; g_os.fmDirty = true; }
            else { LoadTextFile(sel.fullPath, g_os); OpenApp(DesktopApp::TextEditor, state); }
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Copy")) { g_os.fmClipboardPath = sel.fullPath; g_os.fmClipboardCut = false; g_os.fmStatus = "Copied!"; }
        ImGui::SameLine();
        if (ImGui::SmallButton("Cut")) { g_os.fmClipboardPath = sel.fullPath; g_os.fmClipboardCut = true; g_os.fmStatus = "Cut!"; }
        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Button, theme::Danger());
        if (ImGui::SmallButton("Delete")) {
            std::error_code ec;
            fs::remove_all(sel.fullPath, ec);
            g_os.fmStatus = ec ? "Delete failed" : "Deleted!";
            g_os.fmDirty = true;
        }
        ImGui::PopStyleColor();
    } else if (!state.storageGranted) {
        if (ImGui::SmallButton("Grant Storage Access")) state.PushAction("REQUEST_STORAGE");
    }
}

static void RenderTerminalApp(AppState& state, float s) {
    // Quick real Linux commands
    const char* quickCmds[] = { "ls -la", "uname -a", "pwd", "df -h", "free -m", "box64 --version" };
    for (int i = 0; i < 6; ++i) {
        if (i > 0) ImGui::SameLine();
        if (ImGui::SmallButton(quickCmds[i])) {
            state.PushAction(std::string("SHELL_CMD|") + quickCmds[i]);
        }
    }
    ImGui::Separator();

    float logH = ImGui::GetContentRegionAvail().y - 38.0f * s;
    ImGui::BeginChild("##os_term_out", ImVec2(0, logH > 60 ? logH : 60), true, ImGuiWindowFlags_HorizontalScrollbar);
    for (const auto& line : state.logs) {
        ImVec4 col = theme::TextPrimary();
        if (line.find("[Error]") != std::string::npos || line.find("exit") != std::string::npos) col = theme::Danger();
        else if (line.find("$ ") == 0) col = theme::Emerald();
        else if (line.find("[PRoot]") != std::string::npos || line.find("[Wine]") != std::string::npos) col = theme::Accent();
        ImGui::TextColored(col, "%s", line.c_str());
    }
    if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 24.0f) ImGui::SetScrollHereY(1.0f);
    ImGui::EndChild();

    float iw = ImGui::GetContentRegionAvail().x - 130.0f * s;
    ImGui::SetNextItemWidth(iw > 100 ? iw : 100);
    if (ImGui::InputTextWithHint("##os_term_in", "Enter bash / Linux command...", g_os.termInput,
                                 sizeof(g_os.termInput), ImGuiInputTextFlags_EnterReturnsTrue)) {
        if (g_os.termInput[0] != '\0') {
            g_os.termHistory.push_back(g_os.termInput);
            state.PushAction(std::string("SHELL_CMD|") + g_os.termInput);
            g_os.termInput[0] = '\0';
        }
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Run") && g_os.termInput[0] != '\0') {
        state.PushAction(std::string("SHELL_CMD|") + g_os.termInput);
        g_os.termInput[0] = '\0';
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("KB")) state.PushAction("TOGGLE_KEYBOARD");
}

static void RenderTaskManagerApp(AppState& state, float s) {
    ImGui::TextColored(theme::Accent(), "SYSTEM PERFORMANCE");
    float ramFrac = (state.telemetry.ramTotalMb > 0)
        ? (static_cast<float>(state.telemetry.ramUsedMb) / state.telemetry.ramTotalMb) : 0.0f;
    char rb[64];
    std::snprintf(rb, sizeof(rb), "RAM: %.1f / %.1f GB (%.0f%%)",
                  state.telemetry.ramUsedMb / 1024.0f, state.telemetry.ramTotalMb / 1024.0f, ramFrac * 100.0f);
    ImGui::ProgressBar(ramFrac, ImVec2(-1.0f, 20.0f * s), rb);

    char cb[48];
    std::snprintf(cb, sizeof(cb), "CPU: %.0f%%  |  FPS: %.0f", state.telemetry.cpuPct, state.fps);
    ImGui::ProgressBar(state.telemetry.cpuPct / 100.0f, ImVec2(-1.0f, 20.0f * s), cb);

    float totSt = state.telemetry.storageUsedGb + state.telemetry.storageFreeGb;
    float stFrac = (totSt > 0.1f) ? (state.telemetry.storageUsedGb / totSt) : 0.0f;
    char sb[64];
    std::snprintf(sb, sizeof(sb), "Storage Free: %.1f GB / %.1f GB", state.telemetry.storageFreeGb, totSt);
    ImGui::ProgressBar(stFrac, ImVec2(-1.0f, 20.0f * s), sb);

    ImGui::Separator();
    ImGui::TextColored(theme::Accent(), "ACTIVE WINDOWS");
    for (auto& w : g_os.windows) {
        if (!w.open) continue;
        ImGui::PushID(static_cast<int>(w.app) + 800);
        ImGui::Text("%s%s", w.title.c_str(), w.minimized ? " (Minimized)" : "");
        ImGui::SameLine(ImGui::GetContentRegionAvail().x - 86.0f * s);
        ImGui::PushStyleColor(ImGuiCol_Button, theme::Danger());
        if (ImGui::SmallButton("End Task")) {
            w.open = false;
            w.minimized = false;
        }
        ImGui::PopStyleColor();
        ImGui::PopID();
    }

    ImGui::Separator();
    ImGui::TextColored(theme::TextMuted(), "Linux Display: %s", GetVncClient().StatusText().c_str());
    if (ImGui::SmallButton("Start/Retry Linux X11")) {
        std::string cmd = std::string("LAUNCH_DESKTOP|debian12-lxqt|startlxqt|") +
                          GetResolutionLabel(state.settings.resolutionIdx) + "|" +
                          GetGpuModeLabel(state.settings.gpuModeIdx) + "|" +
                          (state.settings.audioEnabled ? "1" : "0") + "|" +
                          (state.settings.box64Dynarec ? "1" : "0");
        state.PushAction(cmd);
    }
}

static void RenderTextEditorApp(float s) {
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 165.0f * s);
    ImGui::InputText("##ed_path", g_os.editorPath, sizeof(g_os.editorPath));
    ImGui::SameLine();
    if (ImGui::SmallButton("Open")) LoadTextFile(g_os.editorPath, g_os);
    ImGui::SameLine();
    if (ImGui::SmallButton("Save")) SaveTextFile(g_os);
    ImGui::SameLine();
    if (ImGui::SmallButton("New")) { g_os.editorBuf[0] = '\0'; g_os.editorStatus = "New buffer"; }

    float eh = ImGui::GetContentRegionAvail().y - 24.0f * s;
    ImGui::InputTextMultiline("##ed_body", g_os.editorBuf, sizeof(g_os.editorBuf), ImVec2(-1.0f, eh > 80 ? eh : 80));
    ImGui::TextColored(theme::Emerald(), "%s", g_os.editorStatus.c_str());
}

static void CalcPressOp(char op) {
    double cur = std::strtod(g_os.calcDisplay.c_str(), nullptr);
    if (g_os.calcOp != 0 && !g_os.calcResetNext) {
        switch (g_os.calcOp) {
            case '+': g_os.calcAcc += cur; break;
            case '-': g_os.calcAcc -= cur; break;
            case '*': g_os.calcAcc *= cur; break;
            case '/': g_os.calcAcc = (cur != 0.0) ? (g_os.calcAcc / cur) : 0.0; break;
        }
    } else {
        g_os.calcAcc = cur;
    }
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.10g", g_os.calcAcc);
    g_os.calcDisplay = buf;
    g_os.calcOp = (op == '=') ? 0 : op;
    g_os.calcExpr = (op == '=') ? "" : (g_os.calcDisplay + " " + op);
    g_os.calcResetNext = true;
}

static void RenderCalculatorApp(float s) {
    ImGui::TextColored(theme::TextMuted(), "%s", g_os.calcExpr.c_str());
    ImGui::SetWindowFontScale(1.65f);
    ImGui::TextColored(theme::Accent(), "%s", g_os.calcDisplay.c_str());
    ImGui::SetWindowFontScale(1.0f);
    ImGui::Separator();

    const char* keys[4][4] = {
        { "7", "8", "9", "/" },
        { "4", "5", "6", "*" },
        { "1", "2", "3", "-" },
        { "C", "0", "=", "+" }
    };
    float bw = (ImGui::GetContentRegionAvail().x - 18.0f * s) / 4.0f;
    float bh = 46.0f * s;
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            if (c > 0) ImGui::SameLine(0, 6.0f * s);
            const char* k = keys[r][c];
            if (ImGui::Button(k, ImVec2(bw, bh))) {
                if (k[0] == 'C') {
                    g_os.calcAcc = 0; g_os.calcOp = 0; g_os.calcDisplay = "0"; g_os.calcExpr.clear(); g_os.calcResetNext = true;
                } else if (k[0] == '+' || k[0] == '-' || k[0] == '*' || k[0] == '/' || k[0] == '=') {
                    CalcPressOp(k[0]);
                } else {
                    if (g_os.calcResetNext || g_os.calcDisplay == "0") {
                        g_os.calcDisplay = k;
                        g_os.calcResetNext = false;
                    } else if (g_os.calcDisplay.size() < 16) {
                        g_os.calcDisplay += k;
                    }
                }
            }
        }
    }
}

static void RenderAppCenterApp(AppState& state, float s) {
    ImGui::TextColored(theme::Accent(), "DEBIAN APT PACKAGE INSTALLER");
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 135.0f * s);
    ImGui::InputTextWithHint("##apt_pkg", "e.g. htop, nano, python3, neofetch", g_os.aptPkgName, sizeof(g_os.aptPkgName));
    ImGui::SameLine();
    if (ImGui::SmallButton("Install")) {
        state.PushAction(std::string("SHELL_CMD|apt-get update && apt-get install -y ") + g_os.aptPkgName);
        OpenApp(DesktopApp::Terminal, state);
    }
    ImGui::Separator();
    ImGui::TextColored(theme::Accent(), "DESKTOP & RUNTIME PACKS (SAVED OFFLINE)");
    for (size_t i = 0; i < state.packages.size(); ++i) {
        const auto& pk = state.packages[i];
        ImGui::PushID(static_cast<int>(i) + 900);
        ImGui::Text("%s (%d MB)", pk.name.c_str(), pk.sizeMb);
        ImGui::SameLine(ImGui::GetContentRegionAvail().x - 95.0f * s);
        if (pk.status == 4) {
            theme::DrawBadge("Installed", theme::Emerald(), s * 0.72f);
        } else if (pk.status == 1 || pk.status == 3) {
            char pr[24];
            std::snprintf(pr, sizeof(pr), "%.0f%%", pk.progress * 100.0f);
            theme::DrawBadge(pr, theme::Accent(), s * 0.72f);
        } else {
            if (ImGui::SmallButton("Download")) state.PushAction("DOWNLOAD|" + pk.id);
        }
        ImGui::PopID();
    }
}

static void RenderExeWizardApp(AppState& state, float s) {
    bool hasWine = false;
    for (const auto& p : state.packages) if (p.id == "wine-box64-exe" && p.status == 4) hasWine = true;
    ImGui::TextColored(hasWine ? theme::Emerald() : theme::Amber(),
                       hasWine ? "Wine 11.23 + Box64 v0.4.4 Ready" : "Install Wine + Box64 Pack first for live .exe launch");
    ImGui::Separator();
    if (ImGui::Button("1. Select .EXE / .MSI File", ImVec2(-1.0f, 34.0f * s))) {
        state.PushAction("PICK_EXE");
    }
    ImGui::Checkbox("Enable Box64 Dynarec (Fast x86_64 JIT)", &state.settings.box64Dynarec);
    if (!hasWine) {
        if (ImGui::SmallButton("Download Wine + Box64 Pack")) {
            state.PushAction("DOWNLOAD|wine-box64-exe");
            OpenApp(DesktopApp::AppCenter, state);
        }
    }
    ImGui::Separator();
    for (size_t i = 0; i < state.exeApps.size(); ++i) {
        const auto& ex = state.exeApps[i];
        ImGui::PushID(static_cast<int>(i) + 1200);
        ImGui::Text("%s.exe", ex.name.c_str());
        ImGui::SameLine(ImGui::GetContentRegionAvail().x - 125.0f * s);
        if (ImGui::SmallButton("Launch")) {
            state.PushAction("LAUNCH_EXE|" + ex.id + "|" + GetGpuModeLabel(state.settings.gpuModeIdx) + "|" +
                             (state.settings.audioEnabled ? "1" : "0"));
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Del")) state.PushAction("REMOVE_EXE|" + ex.id);
        ImGui::PopID();
    }
}

static void RenderSettingsApp(AppState& state, float s) {
    const char* wps[] = { "Deep Navy (#080D18)", "Violet Aurora", "Cyber Teal", "Obsidian" };
    ImGui::Combo("Wallpaper", &g_os.wallpaperIdx, wps, 4);
    const char* ths[] = { "ZX Purple", "Cyber Cyan", "Emerald Matrix", "Royal Blue" };
    if (ImGui::Combo("Accent Theme", &state.settings.themeIdx, ths, 4)) {
        theme::ApplyDeskBoxTheme(state.uiScale, state.settings.themeIdx);
    }
    const char* chs[] = { "Precision Crosshair", "PC Arrow", "Hybrid Dot" };
    ImGui::Combo("Cursor Style", &state.settings.crosshairStyle, chs, 3);
    ImGui::SliderFloat("Cursor Speed", &state.settings.mouseSensitivity, 0.5f, 3.0f, "%.2fx");
    ImGui::Checkbox("Smooth Crosshair / Trackpad", &state.settings.trackpadMode);
    ImGui::Checkbox("Show L / R Click Buttons", &state.settings.showTouchButtons);
    const char* gpus[] = { "Auto (Turnip/VirGL)", "Turnip+Zink (Adreno)", "VirGL (Mali/All)", "Software" };
    ImGui::Combo("GPU Mode", &state.settings.gpuModeIdx, gpus, 4);
    const char* ress[] = { "1280x720", "1600x900", "1920x1080", "960x540" };
    ImGui::Combo("X11 Resolution", &state.settings.resolutionIdx, ress, 4);
    if (ImGui::Button(state.storageGranted ? "Storage Access: GRANTED" : "Grant Storage Access", ImVec2(-1.0f, 32.0f * s))) {
        state.PushAction("REQUEST_STORAGE");
    }
}

static void RenderLinuxX11StatusApp(AppState& state, float s) {
    VncClient& vnc = GetVncClient();
    ImGui::TextColored(vnc.IsConnected() ? theme::Emerald() : theme::Amber(),
                       "Display Server: %s", vnc.StatusText().c_str());
    ImGui::Separator();
    ImGui::TextWrapped("PRoot runs Debian 12 + LXQt / Ubuntu 24.04 + XFCE4 + Xtigervnc on localhost:5901.");
    ImGui::Dummy(ImVec2(0, 6.0f * s));
    if (vnc.IsConnected()) {
        if (ImGui::Button("Switch to Fullscreen Linux X11 GUI", ImVec2(-1.0f, 38.0f * s))) {
            g_os.showX11Layer = true;
        }
    } else {
        if (ImGui::Button("Boot / Retry Linux X11 Desktop", ImVec2(-1.0f, 38.0f * s))) {
            state.PushAction(std::string("LAUNCH_DESKTOP|debian12-lxqt|startlxqt|") +
                             GetResolutionLabel(state.settings.resolutionIdx) + "|" +
                             GetGpuModeLabel(state.settings.gpuModeIdx) + "|" +
                             (state.settings.audioEnabled ? "1" : "0") + "|" +
                             (state.settings.box64Dynarec ? "1" : "0"));
        }
    }
    ImGui::Dummy(ImVec2(0, 4.0f * s));
    ImGui::BeginChild("##x11_logs", ImVec2(0, 120.0f * s), true);
    int start = (state.logs.size() > 8) ? static_cast<int>(state.logs.size() - 8) : 0;
    for (int i = start; i < static_cast<int>(state.logs.size()); ++i) {
        ImGui::TextWrapped("%s", state.logs[i].c_str());
    }
    ImGui::EndChild();
}

static void RenderSysInfoApp(AppState& state) {
    ImGui::TextColored(theme::Accent(), "ZX Desktop OS v2.0.0");
    ImGui::TextColored(theme::Emerald(), "Powered by ZX Studio");
    ImGui::Separator();
    ImGui::Text("Device: %s", state.telemetry.deviceModel.c_str());
    ImGui::Text("OS: %s", state.telemetry.androidVersion.c_str());
    ImGui::Text("ABI: %s", state.telemetry.abi.c_str());
    ImGui::Text("GPU: %s", state.telemetry.gpuRenderer.c_str());
    ImGui::Text("RAM: %.1f / %.1f GB", state.telemetry.ramUsedMb / 1024.0f, state.telemetry.ramTotalMb / 1024.0f);
    ImGui::Text("Storage Free: %.1f GB", state.telemetry.storageFreeGb);
    ImGui::Text("Box64: %s | PRoot: %s", state.core.hasBox64 ? "Bundled (v0.4.4)" : "Missing",
                state.core.hasProot ? "Bundled (NDK 16KB)" : "Missing");
    ImGui::Text("Network: %s (%s)", g_os.wifiConnected ? "WiFi Connected" : "Offline / Cellular", g_os.localIp.c_str());
    ImGui::Text("Battery: %d%%%s", g_os.batteryPct, g_os.batteryCharging ? " (Charging)" : "");
}

void RenderDesktopOs(AppState& state) {
    InitDesktopOs(state);
    const float s = state.uiScale;
    const float fw = static_cast<float>(state.width);
    const float fh = static_cast<float>(state.height);
    const float taskbarH = 44.0f * s;
    const auto& p = theme::Current();
    ImDrawList* bg = ImGui::GetBackgroundDrawList();

    VncClient& vnc = GetVncClient();
    GLuint vncTex = vnc.UpdateAndGetTexture();

    // 1. Background: Real Linux X11 framebuffer OR rich Windows-11-inspired ZX Desktop OS canvas
    if (g_os.showX11Layer && vncTex != 0 && vnc.IsConnected()) {
        bg->AddImage(static_cast<ImTextureID>(vncTex), ImVec2(0, 0), ImVec2(fw, fh - taskbarH));
    } else {
        DrawWallpaper(bg, fw, fh, g_os.wallpaperIdx);

        // Desktop icons grid (2 clean vertical columns on left side)
        const DesktopApp icons[] = {
            DesktopApp::FileManager, DesktopApp::Terminal, DesktopApp::AppCenter, DesktopApp::TaskManager,
            DesktopApp::TextEditor,  DesktopApp::Calculator, DesktopApp::ExeWizard, DesktopApp::Settings,
            DesktopApp::LinuxX11,    DesktopApp::SysInfo
        };
        const char* names[] = {
            "Files", "Terminal", "Apps", "Tasks",
            "Editor", "Calc", "Wine .EXE", "Settings",
            "Linux GUI", "System"
        };
        const float iw = 82.0f * s;
        const float ih = 74.0f * s;
        const float padX = 14.0f * s;
        const float padY = 14.0f * s;
        int maxRows = static_cast<int>((fh - taskbarH - padY * 2) / (ih + 6.0f * s));
        if (maxRows < 3) maxRows = 3;

        ImGui::SetNextWindowPos(ImVec2(0, 0), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(fw, fh - taskbarH), ImGuiCond_Always);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0, 0, 0, 0));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::Begin("##desktop_icons_canvas", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoScrollbar);
        ImDrawList* idl = ImGui::GetWindowDrawList();
        for (int i = 0; i < 10; ++i) {
            int col = i / maxRows;
            int row = i % maxRows;
            ImVec2 ip(padX + col * (iw + 8.0f * s), padY + row * (ih + 6.0f * s));
            DrawDesktopIcon(idl, i, names[i], ip, iw, ih, s, state, icons[i]);
        }
        ImGui::End();
        ImGui::PopStyleVar();
        ImGui::PopStyleColor();

        // 2. Render independent draggable/resizable/minimizable/maximizable windows sorted by zOrder
        std::vector<DesktopWindow*> order;
        for (auto& w : g_os.windows) {
            if (w.open && !w.minimized && w.workspace == g_os.activeWorkspace) order.push_back(&w);
        }
        std::sort(order.begin(), order.end(), [](const DesktopWindow* a, const DesktopWindow* b) {
            return a->zOrder < b->zOrder;
        });

        for (DesktopWindow* w : order) {
            ImGuiWindowFlags flags = ImGuiWindowFlags_NoCollapse;
            if (w->maximized) {
                ImGui::SetNextWindowPos(ImVec2(0, 0), ImGuiCond_Always);
                ImGui::SetNextWindowSize(ImVec2(fw, fh - taskbarH), ImGuiCond_Always);
                flags |= ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize;
            } else {
                ImGui::SetNextWindowPos(ImVec2(w->x * s, w->y * s), ImGuiCond_FirstUseEver);
                ImGui::SetNextWindowSize(ImVec2(w->w * s, w->h * s), ImGuiCond_FirstUseEver);
            }
            char winTitle[128];
            std::snprintf(winTitle, sizeof(winTitle), "%s###zxw_%d", w->title.c_str(), static_cast<int>(w->app));
            ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.06f, 0.08f, 0.14f, 0.96f));
            ImGui::PushStyleColor(ImGuiCol_TitleBgActive, ImVec4(p.accentDark.x, p.accentDark.y, p.accentDark.z, 0.95f));
            ImGui::PushStyleColor(ImGuiCol_Border, (g_os.focusedApp == static_cast<int>(w->app)) ? p.accent : p.borderDim);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.3f);
            bool keepOpen = w->open;
            if (ImGui::Begin(winTitle, &keepOpen, flags)) {
                if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)) {
                    g_os.focusedApp = static_cast<int>(w->app);
                }
                // Compact window action controls: Minimize | Maximize/Restore | Snap L/R
                if (ImGui::SmallButton("_")) w->minimized = true;
                ImGui::SameLine();
                if (ImGui::SmallButton(w->maximized ? "[]" : "[+]")) w->maximized = !w->maximized;
                ImGui::SameLine();
                if (ImGui::SmallButton("<|")) {
                    w->maximized = false;
                    ImGui::SetWindowPos(ImVec2(0, 0));
                    ImGui::SetWindowSize(ImVec2(fw * 0.5f, fh - taskbarH));
                }
                ImGui::SameLine();
                if (ImGui::SmallButton("|>")) {
                    w->maximized = false;
                    ImGui::SetWindowPos(ImVec2(fw * 0.5f, 0));
                    ImGui::SetWindowSize(ImVec2(fw * 0.5f, fh - taskbarH));
                }
                ImGui::Separator();

                switch (w->app) {
                    case DesktopApp::FileManager: RenderFileManagerApp(state, s); break;
                    case DesktopApp::Terminal:    RenderTerminalApp(state, s); break;
                    case DesktopApp::TaskManager: RenderTaskManagerApp(state, s); break;
                    case DesktopApp::TextEditor:  RenderTextEditorApp(s); break;
                    case DesktopApp::Calculator:  RenderCalculatorApp(s); break;
                    case DesktopApp::AppCenter:   RenderAppCenterApp(state, s); break;
                    case DesktopApp::ExeWizard:   RenderExeWizardApp(state, s); break;
                    case DesktopApp::Settings:    RenderSettingsApp(state, s); break;
                    case DesktopApp::LinuxX11:    RenderLinuxX11StatusApp(state, s); break;
                    case DesktopApp::SysInfo:     RenderSysInfoApp(state); break;
                }
            }
            ImGui::End();
            ImGui::PopStyleVar();
            ImGui::PopStyleColor(3);
            w->open = keepOpen;
        }
    }

    // 3. Start Menu Popup
    if (g_os.startMenuOpen) {
        const float smW = 360.0f * s;
        const float smH = 330.0f * s;
        ImGui::SetNextWindowPos(ImVec2(8.0f * s, fh - taskbarH - smH - 6.0f * s), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(smW, smH), ImGuiCond_Always);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.06f, 0.08f, 0.16f, 0.96f));
        ImGui::PushStyleColor(ImGuiCol_Border, p.accent);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.4f);
        ImGui::Begin("##zx_start_menu", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
        ImGui::SetWindowFontScale(1.12f);
        ImGui::TextColored(p.accent, "ZX Desktop OS");
        ImGui::SetWindowFontScale(1.0f);
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::InputTextWithHint("##sm_search", "Search apps...", g_os.startSearch, sizeof(g_os.startSearch));
        ImGui::Separator();

        float bw = (smW - 36.0f * s) / 2.0f;
        const DesktopApp allApps[] = {
            DesktopApp::FileManager, DesktopApp::Terminal, DesktopApp::AppCenter, DesktopApp::TaskManager,
            DesktopApp::TextEditor,  DesktopApp::Calculator, DesktopApp::ExeWizard, DesktopApp::Settings,
            DesktopApp::LinuxX11,    DesktopApp::SysInfo
        };
        int shown = 0;
        for (auto a : allApps) {
            const char* nm = AppShortName(a);
            if (g_os.startSearch[0] != '\0' && std::strstr(nm, g_os.startSearch) == nullptr) continue;
            if (shown % 2 == 1) ImGui::SameLine();
            if (ImGui::Button(nm, ImVec2(bw, 32.0f * s))) {
                OpenApp(a, state);
            }
            shown++;
        }
        ImGui::Separator();
        ImGui::PushStyleColor(ImGuiCol_Button, p.danger);
        if (ImGui::Button("Exit to Home UI", ImVec2(-1.0f, 32.0f * s))) {
            g_os.startMenuOpen = false;
            state.PushAction("STOP_SESSION");
        }
        ImGui::PopStyleColor();
        ImGui::End();
        ImGui::PopStyleVar();
        ImGui::PopStyleColor(2);
    }

    // 4. Desktop Mode Activated! Toast
    if (state.desktopToastTimer > 0.0f) {
        const float tw = 248.0f * s;
        ImGui::SetNextWindowPos(ImVec2(fw - tw - 12.0f * s, 10.0f * s), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(tw, 42.0f * s), ImGuiCond_Always);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.06f, 0.08f, 0.16f, 0.92f));
        ImGui::PushStyleColor(ImGuiCol_Border, p.emerald);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.3f);
        ImGui::Begin("##toast_ok", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
        ImGui::TextColored(p.emerald, "[OK]");
        ImGui::SameLine();
        ImGui::Text("Desktop Mode Activated!");
        ImGui::SameLine(tw - 28.0f * s);
        if (ImGui::SmallButton("X")) state.desktopToastTimer = 0.0f;
        ImGui::End();
        ImGui::PopStyleVar();
        ImGui::PopStyleColor(2);
    }

    // 5. Real Windows-11-inspired Taskbar
    ImGui::SetNextWindowPos(ImVec2(0, fh - taskbarH), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(fw, taskbarH), ImGuiCond_Always);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.04f, 0.06f, 0.12f, 0.96f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f * s, 7.0f * s));
    ImGui::Begin("##zx_taskbar", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);

    ImGui::PushStyleColor(ImGuiCol_Button, g_os.startMenuOpen ? p.accent : p.accentDark);
    if (ImGui::Button("Start", ImVec2(62.0f * s, 30.0f * s))) {
        g_os.startMenuOpen = !g_os.startMenuOpen;
    }
    ImGui::PopStyleColor();

    // Workspace toggle
    ImGui::SameLine(0, 6.0f * s);
    if (ImGui::SmallButton(g_os.activeWorkspace == 0 ? "W1" : "W2")) {
        g_os.activeWorkspace = (g_os.activeWorkspace + 1) % 2;
    }

    // Switch seamlessly between Native ZX Desktop OS and live X11/Xvnc GUI
    ImGui::SameLine(0, 6.0f * s);
    if (ImGui::SmallButton(g_os.showX11Layer ? "ZX OS" : "X11")) {
        g_os.showX11Layer = !g_os.showX11Layer;
    }

    // Running app taskbar pills
    for (auto& w : g_os.windows) {
        if (!w.open) continue;
        ImGui::SameLine(0, 5.0f * s);
        bool isAct = (!w.minimized && g_os.focusedApp == static_cast<int>(w.app));
        ImGui::PushStyleColor(ImGuiCol_Button, isAct ? p.accentDark : p.bgCardAlt);
        if (ImGui::SmallButton(AppShortName(w.app))) {
            if (w.minimized) { w.minimized = false; w.zOrder = ++g_os.zCounter; g_os.focusedApp = static_cast<int>(w.app); }
            else if (isAct) w.minimized = true;
            else { w.zOrder = ++g_os.zCounter; g_os.focusedApp = static_cast<int>(w.app); }
            g_os.showX11Layer = false;
        }
        ImGui::PopStyleColor();
    }

    // System tray right: Net | Bat | Clock
    time_t nowT = std::time(nullptr);
    struct tm* lt = std::localtime(&nowT);
    char tray[80];
    std::snprintf(tray, sizeof(tray), "%s | Bat %d%%%s | %02d:%02d",
                  g_os.wifiConnected ? "WiFi" : "Net",
                  g_os.batteryPct,
                  g_os.batteryCharging ? "+" : "",
                  lt ? lt->tm_hour : 0, lt ? lt->tm_min : 0);
    float trayW = ImGui::CalcTextSize(tray).x + 62.0f * s;
    ImGui::SameLine(fw - trayW);
    ImGui::TextColored(p.textMuted, "%s", tray);
    ImGui::SameLine(0, 6.0f * s);
    if (ImGui::SmallButton("KB")) state.PushAction("TOGGLE_KEYBOARD");
    ImGui::End();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();

    // 6. Smooth Precision Crosshair / Cursor on top of everything when enabled in X11 or Trackpad mode
    if (state.settings.trackpadMode && g_os.showX11Layer) {
        ImVec2 cp(state.renderCursorX * fw, state.renderCursorY * fh);
        theme::DrawSmoothCrosshair(ImGui::GetForegroundDrawList(), cp, s,
                                   state.settings.crosshairStyle, state.draggingActive);
    }
}

} // namespace deskbox::os
