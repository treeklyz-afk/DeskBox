#pragma once

#include <deque>
#include <mutex>
#include <string>
#include <vector>

namespace deskbox {

enum class Tab {
    Desktops = 0,
    Packages = 1,
    ExeApps  = 2,
    Controls = 3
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
    bool audioEnabled = true;
    bool box64Dynarec = true;
    bool trackpadMode = true; // true=Trackpad, false=Direct Touch
    bool showTouchButtons = true;
    float mouseSensitivity = 1.4f;
};

struct AppState {
    std::mutex mtx;

    // Display & lifecycle
    int width = 1080;
    int height = 2400;
    float density = 2.75f;
    float uiScale = 1.0f;
    bool initialized = false;
    bool showBootSplash = true;
    float bootTimer = 0.0f;
    int selectedBootPack = 0; // 0=debian12-lxqt, 1=ubuntu24-xfce

    Tab activeTab = Tab::Desktops;

    // Session state
    bool sessionRunning = false;
    bool storageGranted = false;
    std::string sessionName;
    float fps = 60.0f;
    float cursorX = 0.5f;
    float cursorY = 0.5f;
    bool showQuickMenu = false;
    bool mouseDownPrev = false;
    float lastTouchX = 0.0f;
    float lastTouchY = 0.0f;

    // Sub-views
    int controlsSubTab = 0; // 0=Controls & Settings, 1=Live Logs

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

    void PushAction(const std::string& action) {
        std::lock_guard<std::mutex> lock(mtx);
        pendingActions.push_back(action);
    }

    std::string PopAction() {
        std::lock_guard<std::mutex> lock(mtx);
        if (pendingActions.empty()) return "";
        std::string a = pendingActions.front();
        pendingActions.pop_front();
        return a;
    }

    void AppendLog(const std::string& line) {
        std::lock_guard<std::mutex> lock(mtx);
        logs.push_back(line);
        while (logs.size() > 300) {
            logs.pop_front();
        }
    }
};

AppState& GetAppState();

const char* GetGpuModeLabel(int idx);
const char* GetResolutionLabel(int idx);

} // namespace deskbox
