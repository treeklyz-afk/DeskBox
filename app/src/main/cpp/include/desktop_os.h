#pragma once

#include "app_state.h"

#include <string>
#include <vector>

namespace deskbox::os {

enum class DesktopApp {
    FileManager = 0,
    Terminal    = 1,
    AppCenter   = 2,
    TaskManager = 3,
    TextEditor  = 4,
    Calculator  = 5,
    Settings    = 6,
    ExeWizard   = 7,
    LinuxX11    = 8,
    SysInfo     = 9
};

struct DesktopWindow {
    DesktopApp app = DesktopApp::FileManager;
    std::string title;
    bool open = false;
    bool minimized = false;
    bool maximized = false;
    bool alwaysOnTop = false;
    int workspace = 0; // 0 or 1
    float x = 80.0f;
    float y = 50.0f;
    float w = 640.0f;
    float h = 420.0f;
    int zOrder = 0;
};

struct FileEntry {
    std::string name;
    std::string fullPath;
    bool isDir = false;
    long long sizeBytes = 0;
};

struct DesktopOsState {
    bool initialized = false;
    bool startMenuOpen = false;
    bool showContextMenu = false;
    float ctxX = 0.0f;
    float ctxY = 0.0f;
    bool altTabOpen = false;
    int activeWorkspace = 0;
    int wallpaperIdx = 0; // 0=#080D18 Navy, 1=Violet Aurora, 2=Cyber Teal, 3=Obsidian
    bool showX11Layer = true; // true = show REAL Linux X11/Xvnc desktop fullscreen directly!
    int focusedApp = -1;
    int zCounter = 1;
    int selectedIcon = -1;

    char startSearch[64] = "";

    // Windows table (one clean independent state per system app)
    std::vector<DesktopWindow> windows;

    // Real File Manager state
    std::string fmPath = "/sdcard/DeskBox";
    std::vector<FileEntry> fmEntries;
    bool fmDirty = true;
    bool fmShowHidden = false;
    int fmSelected = -1;
    std::string fmClipboardPath;
    bool fmClipboardCut = false;
    char fmNewName[128] = "";
    char fmRenameBuf[128] = "";
    std::string fmStatus;

    // Real Text Editor state
    char editorPath[256] = "/sdcard/DeskBox/notes.txt";
    char editorBuf[16384] = "Welcome to ZX Desktop OS!\nEdit and save real files directly to phone storage.\n";
    std::string editorStatus;

    // Real Terminal state
    char termInput[256] = "";
    std::vector<std::string> termHistory;
    int termHistIdx = -1;

    // Real Calculator state
    double calcAcc = 0.0;
    double calcCur = 0.0;
    char calcOp = 0;
    bool calcResetNext = true;
    std::string calcDisplay = "0";
    std::string calcExpr;

    // App Center APT box
    char aptPkgName[96] = "htop";

    // Live Android System Tray telemetry
    int batteryPct = 100;
    bool batteryCharging = false;
    bool wifiConnected = true;
    std::string localIp = "127.0.0.1";
};

DesktopOsState& GetOsState();
void InitDesktopOs(AppState& app);
void OpenApp(DesktopApp app, AppState& state);
void RefreshFileManager(DesktopOsState& os);
void RenderDesktopOs(AppState& state);

} // namespace deskbox::os
