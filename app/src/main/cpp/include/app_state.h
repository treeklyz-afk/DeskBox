#pragma once

#include <deque>
#include <mutex>
#include <string>
#include <vector>

namespace deskbox {

enum class Tab {
    Home    = 0,
    Desktop = 1,
    Tools   = 2,
    More    = 3
};

struct PackageInfo {
    std::string id;
    std::string name;
    std::string category;
    std::string description;
    std::string version;
    std::string desktopCmd;
    std::string errorMsg;
    int sizeMb = 0;
    bool recommended = false;
    int status = 0; // 0=available,1=downloading,2=paused,3=extracting,4=installed,5=error
    float progress = 0.0f;
    float speedMbps = 0.0f;
    float downloadedMb = 0.0f;
};

struct ExeAppInfo {
    std::string id;
    std::string name;
    std::string exePath;
    std::string winePrefix;
    bool box64Dynarec = true;
    bool dxvkEnabled = true;
};

struct TelemetryInfo {
    long long ramUsedMb = 0;
    long long ramTotalMb = 8192;
    float storageUsedGb = 0.0f;
    float storageFreeGb = 32.0f;
    float cpuPct = 0.0f;
    std::string gpuRenderer = "GLES3 GPU";
    std::string recommendedGpu = "Auto (Turnip/VirGL)";
    std::string deviceModel = "Android Device";
    std::string androidVersion = "Android";
    std::string abi = "arm64-v8a";
};

struct CoreStatus {
    bool hasProot = false;
    bool hasBox64 = false;
    bool hasX11 = false;
    bool hasAudio = true;
};

struct AppSettings {
    int gpuModeIdx = 0;       // 0=Auto, 1=Turnip+Zink, 2=VirGL, 3=Software
    int resolutionIdx = 0;    // 0=1280x720, 1=1600x900, 2=1920x1080, 3=960x540
    int themeIdx = 0;         // 0=ZX Purple, 1=Cyber Cyan, 2=Emerald Matrix, 3=Royal Blue
    int crosshairStyle = 0;   // 0=Precision Crosshair, 1=PC Arrow, 2=Hybrid Dot
    bool audioEnabled = true;
    bool box64Dynarec = true;
    bool trackpadMode = false; // false=Fast Direct Touch (default), true=Smooth Trackpad/Crosshair
    bool showTouchButtons = true;
    float mouseSensitivity = 1.45f;
};

struct VncRect {
    float x0 = 0.0f;
    float y0 = 0.0f;
    float x1 = 1.0f;
    float y1 = 1.0f;
    float w() const { return (x1 - x0) > 1.0f ? (x1 - x0) : 1.0f; }
    float h() const { return (y1 - y0) > 1.0f ? (y1 - y0) : 1.0f; }
};

struct AppState {
    // Recursive mutex prevents self-deadlock when UI render functions call PushAction()
    std::recursive_mutex mtx;

    // Display & lifecycle
    int width = 1080;
    int height = 2400;
    float safeTop = 0.0f;
    float safeBottom = 0.0f;
    float safeLeft = 0.0f;
    float safeRight = 0.0f;
    float density = 2.75f;
    float uiScale = 1.0f;
    bool initialized = false;

    // Stage gate: Setup screen stays shown until desktop resources are installed (or user skips)
    bool showBootSplash = true;
    bool setupAutoCompleted = false;
    bool userDismissedSetup = false;
    int selectedBootPack = 0; // 0=zx-ubuntu-lite

    Tab activeTab = Tab::Home;

    // Sub-views & modals inside Home / More
    int moreSubTab = 0; // 0=Settings, 1=Terminal/Logs, 2=.EXE Apps
    bool showThemeModal = false;
    bool showAboutModal = false;

    // In-app error overlay (clean crash/error fallback)
    bool showErrorOverlay = false;
    std::string errorTitle;
    std::string errorDetail;

    // Session state
    bool sessionRunning = false;
    bool storageGranted = false;
    std::string sessionName;
    float fps = 60.0f;

    // Smooth crosshair / touch, zoom, pan & modifier state for real Linux X11 desktop
    float cursorX = 0.5f;        // target normalized [0..1] inside VNC framebuffer
    float cursorY = 0.5f;
    float renderCursorX = 0.5f;  // interpolated smooth visual position
    float renderCursorY = 0.5f;
    float lastTouchX = 0.0f;
    float lastTouchY = 0.0f;
    float touchDownX = 0.0f;
    float touchDownY = 0.0f;
    double touchDownTime = 0.0;
    bool draggingActive = false;
    int maxPointersInGesture = 0;
    double lastPointerSendTime = 0.0;
    float twoFingerScrollAccum = 0.0f;
    float twoFingerLastY = 0.0f;
    bool rightClickLock = false;
    bool modCtrl = false;
    bool modAlt = false;
    bool modShift = false;

    // Smooth pinch-to-zoom & pan state (shared by renderer AND exact touch mapping!)
    float vncZoom = 1.0f;        // 1.0x .. 3.0x
    float vncPanX = 0.0f;        // center offset in pixels relative to fit rect
    float vncPanY = 0.0f;
    float pinchStartDist = 0.0f;
    float pinchStartZoom = 1.0f;
    float pinchLastMidX = 0.0f;
    float pinchLastMidY = 0.0f;
    bool pinchActive = false;

    // Real staged desktop boot progress (0.0 -> 1.0)
    float bootProgress = 0.0f;
    std::string bootStage = "Starting Ubuntu 24.04...";

    // Live real Linux desktop overlay state
    float desktopToastTimer = 0.0f;
    bool desktopDockVisible = true;
    bool controlBarExpanded = false;
    bool showLogDrawer = false;
    bool desktopFullscreen = false;

    void ClampVncPan(int vncW, int vncH) {
        if (vncZoom < 1.0f) vncZoom = 1.0f;
        if (vncZoom > 3.0f) vncZoom = 3.0f;
        float left = safeLeft;
        float right = static_cast<float>(width) - safeRight;
        float availW = (right - left) > 1.0f ? (right - left) : static_cast<float>(width);
        float availH = static_cast<float>(height > 0 ? height : 1);
        float baseW = availW;
        float baseH = availH;
        if (vncW > 0 && vncH > 0) {
            float va = static_cast<float>(vncW) / static_cast<float>(vncH);
            float sa = availW / availH;
            if (sa > va) baseW = availH * va;
            else baseH = availW / va;
        }
        float maxPanX = (baseW * vncZoom - availW) * 0.5f;
        float maxPanY = (baseH * vncZoom - availH) * 0.5f;
        if (maxPanX < 0.0f) maxPanX = 0.0f;
        if (maxPanY < 0.0f) maxPanY = 0.0f;
        if (vncPanX < -maxPanX) vncPanX = -maxPanX;
        if (vncPanX > maxPanX) vncPanX = maxPanX;
        if (vncPanY < -maxPanY) vncPanY = -maxPanY;
        if (vncPanY > maxPanY) vncPanY = maxPanY;
    }

    VncRect ComputeVncRect(int vncW, int vncH) const {
        VncRect r;
        float left = safeLeft;
        float top = 0.0f;
        float right = static_cast<float>(width) - safeRight;
        float bottom = static_cast<float>(height);
        float availW = (right - left) > 1.0f ? (right - left) : static_cast<float>(width);
        float availH = (bottom - top) > 1.0f ? (bottom - top) : static_cast<float>(height);
        float drawW = availW;
        float drawH = availH;
        if (vncW > 0 && vncH > 0) {
            float vncAspect = static_cast<float>(vncW) / static_cast<float>(vncH);
            float scrAspect = availW / availH;
            if (scrAspect > vncAspect) drawW = availH * vncAspect;
            else drawH = availW / vncAspect;
        }
        float z = (vncZoom < 1.0f) ? 1.0f : (vncZoom > 3.0f ? 3.0f : vncZoom);
        drawW *= z;
        drawH *= z;
        float cx = left + availW * 0.5f + vncPanX;
        float cy = top + availH * 0.5f + vncPanY;
        r.x0 = cx - drawW * 0.5f;
        r.y0 = cy - drawH * 0.5f;
        r.x1 = cx + drawW * 0.5f;
        r.y1 = cy + drawH * 0.5f;
        return r;
    }

    // Data synced from Kotlin
    TelemetryInfo telemetry;
    CoreStatus core;
    AppSettings settings;
    std::vector<PackageInfo> packages;
    std::vector<ExeAppInfo> exeApps;
    std::deque<std::string> logs;

    // Outgoing actions queue polled by Kotlin GL renderer
    std::deque<std::string> pendingActions;

    // Live terminal input buffer
    char shellInput[256] = "";

    // Real C++ RE Analyzer & 2-Tap .EXE Install Wizard state
    bool showExeWizard = false;
    std::string wizardExePath;
    std::string wizardExeName;
    char wizardPrefix[48] = "default";
    bool wizardBox64Dynarec = true;
    bool wizardDxvkEnabled = true;
    bool wizardCreateShortcut = true;

    std::string reFormat;
    std::string reArch;
    std::string reEntry;
    std::string reSections;
    std::string reCompat;
    std::string reStrings;
    double reEntropy = 0.0;
    long long reSizeBytes = 0;
    bool rePacked = false;
    bool reDotNet = false;
    bool reHasReport = false;

    // Real Cloud Storage (Cloudflare Worker / Backblaze B2 / R2) & GitHub Actions Cloud Hub
    char cloudUrlInput[256] = "https://b2-video-hub.treeklyz.workers.dev";
    char cloudFileNameInput[96] = "";
    char ghRepoInput[128] = "treeklyz-afk/DeskBox";
    char ghTokenInput[160] = "";
    char ghWorkflowInput[96] = "build-ubuntu-lite.yml";
    std::string cloudStatus = "Connected default: b2-video-hub.treeklyz.workers.dev (test health or paste pack URL)";
    std::string cloudRunsText;

    void PushAction(const std::string& action) {
        std::lock_guard<std::recursive_mutex> lock(mtx);
        pendingActions.push_back(action);
    }

    std::string PopAction() {
        std::lock_guard<std::recursive_mutex> lock(mtx);
        if (pendingActions.empty()) return "";
        std::string a = pendingActions.front();
        pendingActions.pop_front();
        return a;
    }

    void AppendLog(const std::string& line) {
        std::lock_guard<std::recursive_mutex> lock(mtx);
        logs.push_back(line);
        while (logs.size() > 300) {
            logs.pop_front();
        }
    }

    void SetError(const std::string& title, const std::string& detail) {
        std::lock_guard<std::recursive_mutex> lock(mtx);
        errorTitle = title;
        errorDetail = detail;
        showErrorOverlay = true;
    }
};

AppState& GetAppState();

const char* GetGpuModeLabel(int idx);
const char* GetResolutionLabel(int idx);
const char* GetThemeLabel(int idx);
const char* GetCrosshairLabel(int idx);

} // namespace deskbox
