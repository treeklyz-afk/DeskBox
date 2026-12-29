#include "app_state.h"
#include "desktop_os.h"
#include "vnc_client.h"

#include "imgui.h"
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <jni.h>
#include <string>
#include <vector>

namespace deskbox {
void EngineInit(float density);
void EngineResize(int width, int height, float density);
void EngineRenderFrame();
void EngineDestroy();
VncClient& GetVncClient();
}

static double NowSeconds() {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

static std::string JStr(JNIEnv* env, jstring s) {
    if (!s) return "";
    const char* chars = env->GetStringUTFChars(s, nullptr);
    std::string out = chars ? chars : "";
    if (chars) env->ReleaseStringUTFChars(s, chars);
    return out;
}

static std::string ExtractJsonString(const std::string& obj, const std::string& key) {
    std::string pattern = "\"" + key + "\":\"";
    size_t pos = obj.find(pattern);
    if (pos == std::string::npos) return "";
    pos += pattern.size();
    std::string out;
    while (pos < obj.size()) {
        char c = obj[pos++];
        if (c == '\\' && pos < obj.size()) {
            char next = obj[pos++];
            out.push_back(next == 'n' ? '\n' : next);
        } else if (c == '"') {
            break;
        } else {
            out.push_back(c);
        }
    }
    return out;
}

static double ExtractJsonNumber(const std::string& obj, const std::string& key, double defVal = 0.0) {
    std::string pattern = "\"" + key + "\":";
    size_t pos = obj.find(pattern);
    if (pos == std::string::npos) return defVal;
    pos += pattern.size();
    if (pos >= obj.size()) return defVal;
    char* endPtr = nullptr;
    double val = std::strtod(obj.c_str() + pos, &endPtr);
    return (endPtr == obj.c_str() + pos) ? defVal : val;
}

static bool ExtractJsonBool(const std::string& obj, const std::string& key, bool defVal = false) {
    std::string pattern = "\"" + key + "\":";
    size_t pos = obj.find(pattern);
    if (pos == std::string::npos) return defVal;
    pos += pattern.size();
    if (obj.compare(pos, 4, "true") == 0) return true;
    if (obj.compare(pos, 5, "false") == 0) return false;
    return defVal;
}

static std::vector<std::string> SplitJsonObjects(const std::string& arr) {
    std::vector<std::string> out;
    int depth = 0;
    size_t start = 0;
    bool inStr = false;
    for (size_t i = 0; i < arr.size(); ++i) {
        char c = arr[i];
        if (c == '\\' && inStr) { ++i; continue; }
        if (c == '"') { inStr = !inStr; continue; }
        if (inStr) continue;
        if (c == '{') {
            if (depth == 0) start = i;
            depth++;
        } else if (c == '}') {
            depth--;
            if (depth == 0) out.push_back(arr.substr(start, i - start + 1));
        }
    }
    return out;
}

extern "C" {

JNIEXPORT void JNICALL
Java_com_deskbox_app_NativeBridge_nativeInit(JNIEnv*, jobject, jfloat density) {
    deskbox::EngineInit(density);
}

JNIEXPORT void JNICALL
Java_com_deskbox_app_NativeBridge_nativeResize(JNIEnv*, jobject, jint w, jint h, jfloat density) {
    deskbox::EngineResize(w, h, density);
}

JNIEXPORT void JNICALL
Java_com_deskbox_app_NativeBridge_nativeRenderFrame(JNIEnv*, jobject) {
    deskbox::EngineRenderFrame();
}

JNIEXPORT void JNICALL
Java_com_deskbox_app_NativeBridge_nativeDestroy(JNIEnv*, jobject) {
    deskbox::EngineDestroy();
}

JNIEXPORT void JNICALL
Java_com_deskbox_app_NativeBridge_nativeConnectVnc(JNIEnv* env, jobject, jstring host, jint port) {
    deskbox::GetVncClient().Connect(JStr(env, host), static_cast<int>(port));
}

JNIEXPORT void JNICALL
Java_com_deskbox_app_NativeBridge_nativeDisconnectVnc(JNIEnv*, jobject) {
    deskbox::GetVncClient().Disconnect();
}

JNIEXPORT void JNICALL
Java_com_deskbox_app_NativeBridge_nativeTouchEvent(
    JNIEnv*, jobject, jint action, jfloat x, jfloat y, jint, jint pointerCount) {
    auto& state = deskbox::GetAppState();
    if (!state.initialized) return;

    ImGuiIO& io = ImGui::GetIO();
    io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
    io.AddMousePosEvent(x, y);
    if (action == 0) {
        io.AddMouseButtonEvent(0, true);
    } else if (action == 1 || action == 3) {
        io.AddMouseButtonEvent(0, false);
    }

    // Track smooth crosshair & real Xvnc pointer events when X11 layer is active
    if (state.sessionRunning && deskbox::os::GetOsState().showX11Layer && !io.WantCaptureMouse) {
        const float fw = static_cast<float>(state.width > 0 ? state.width : 1);
        const float fh = static_cast<float>(state.height > 0 ? state.height : 1);
        const double now = NowSeconds();
        auto& vnc = deskbox::GetVncClient();
        const int vw = vnc.FrameWidth();
        const int vh = vnc.FrameHeight();

        if (pointerCount > state.maxPointersInGesture) {
            state.maxPointersInGesture = pointerCount;
        }

        if (state.settings.trackpadMode) {
            if (action == 0) { // ACTION_DOWN
                state.lastTouchX = x;
                state.lastTouchY = y;
                state.touchDownX = x;
                state.touchDownY = y;
                state.touchDownTime = now;
                state.maxPointersInGesture = pointerCount;
                state.draggingActive = false;
            } else if (action == 2) { // ACTION_MOVE
                float rawDx = x - state.lastTouchX;
                float rawDy = y - state.lastTouchY;
                state.lastTouchX = x;
                state.lastTouchY = y;

                // Smooth acceleration curve: ultra-precise for tiny drags, snappy across full screen!
                float speedMag = std::sqrt(rawDx * rawDx + rawDy * rawDy);
                float accel = 1.0f + (speedMag / (24.0f * state.uiScale));
                if (accel > 2.2f) accel = 2.2f;

                float normDx = (rawDx * state.settings.mouseSensitivity * accel) / fw;
                float normDy = (rawDy * state.settings.mouseSensitivity * accel) / fh;
                state.cursorX += normDx;
                state.cursorY += normDy;
                if (state.cursorX < 0.0f) state.cursorX = 0.0f;
                if (state.cursorX > 1.0f) state.cursorX = 1.0f;
                if (state.cursorY < 0.0f) state.cursorY = 0.0f;
                if (state.cursorY > 1.0f) state.cursorY = 1.0f;

                // Rate-limit RFB SendPointer (~80Hz) for zero stutter!
                if (vnc.IsConnected() && vw > 0 && vh > 0 && (now - state.lastPointerSendTime) >= 0.012) {
                    vnc.SendPointer(static_cast<int>(state.cursorX * vw),
                                    static_cast<int>(state.cursorY * vh),
                                    state.draggingActive ? 1 : 0);
                    state.lastPointerSendTime = now;
                }
            } else if (action == 1 || action == 3) { // ACTION_UP / CANCEL
                float moved = std::sqrt((x - state.touchDownX) * (x - state.touchDownX) +
                                        (y - state.touchDownY) * (y - state.touchDownY));
                double held = now - state.touchDownTime;
                if (vnc.IsConnected() && vw > 0 && vh > 0 && action == 1) {
                    int px = static_cast<int>(state.cursorX * vw);
                    int py = static_cast<int>(state.cursorY * vh);
                    if (state.maxPointersInGesture >= 2 && held < 0.45) {
                        // Two-finger tap -> Right Click!
                        vnc.SendPointer(px, py, 4);
                        vnc.SendPointer(px, py, 0);
                    } else if (moved < 16.0f * state.uiScale && held < 0.28) {
                        // Quick crisp tap -> Left Click!
                        vnc.SendPointer(px, py, 1);
                        vnc.SendPointer(px, py, 0);
                    }
                }
                state.draggingActive = false;
                state.maxPointersInGesture = 0;
            }
        } else {
            // Direct touch mode
            state.cursorX = x / fw;
            state.cursorY = y / fh;
            if (state.cursorX < 0.0f) state.cursorX = 0.0f;
            if (state.cursorX > 1.0f) state.cursorX = 1.0f;
            if (state.cursorY < 0.0f) state.cursorY = 0.0f;
            if (state.cursorY > 1.0f) state.cursorY = 1.0f;
            if (vnc.IsConnected() && vw > 0 && vh > 0) {
                int px = static_cast<int>(state.cursorX * vw);
                int py = static_cast<int>(state.cursorY * vh);
                uint8_t mask = (action == 0 || action == 2) ? 1 : 0;
                state.draggingActive = (mask == 1);
                vnc.SendPointer(px, py, mask);
            }
        }
    }
}

JNIEXPORT void JNICALL
Java_com_deskbox_app_NativeBridge_nativeScrollEvent(JNIEnv*, jobject, jfloat dx, jfloat dy) {
    if (!deskbox::GetAppState().initialized) return;
    ImGui::GetIO().AddMouseWheelEvent(dx, dy);
}

JNIEXPORT void JNICALL
Java_com_deskbox_app_NativeBridge_nativeKeyEvent(JNIEnv*, jobject, jint keyCode, jboolean isDown) {
    auto& state = deskbox::GetAppState();
    if (!state.initialized) return;
    ImGuiIO& io = ImGui::GetIO();
    if (keyCode == 67) io.AddKeyEvent(ImGuiKey_Backspace, isDown);
    else if (keyCode == 66) io.AddKeyEvent(ImGuiKey_Enter, isDown);
    else if (keyCode == 62) io.AddKeyEvent(ImGuiKey_Space, isDown);

    auto& vnc = deskbox::GetVncClient();
    if (state.sessionRunning && vnc.IsConnected()) {
        if (keyCode == 67) vnc.SendKey(0xFF08, isDown);      // XK_BackSpace
        else if (keyCode == 66) vnc.SendKey(0xFF0D, isDown); // XK_Return
        else if (keyCode == 62) vnc.SendKey(0x0020, isDown); // XK_space
    }
}

JNIEXPORT void JNICALL
Java_com_deskbox_app_NativeBridge_nativeTextInput(JNIEnv* env, jobject, jstring text) {
    auto& state = deskbox::GetAppState();
    if (!state.initialized) return;
    std::string s = JStr(env, text);
    if (!s.empty()) {
        ImGui::GetIO().AddInputCharactersUTF8(s.c_str());
        auto& vnc = deskbox::GetVncClient();
        if (state.sessionRunning && vnc.IsConnected()) {
            vnc.SendTextUtf8(s.c_str());
        }
    }
}

JNIEXPORT void JNICALL
Java_com_deskbox_app_NativeBridge_nativeUpdateTelemetry(
    JNIEnv* env, jobject,
    jlong ramUsedMb, jlong ramTotalMb,
    jfloat storageUsedGb, jfloat storageFreeGb,
    jfloat cpuPct,
    jstring gpuRenderer, jstring recommendedGpu,
    jstring deviceModel, jstring androidVersion, jstring abi) {
    auto& state = deskbox::GetAppState();
    std::lock_guard<std::recursive_mutex> lock(state.mtx);
    state.telemetry.ramUsedMb = ramUsedMb;
    state.telemetry.ramTotalMb = ramTotalMb;
    state.telemetry.storageUsedGb = storageUsedGb;
    state.telemetry.storageFreeGb = storageFreeGb;
    state.telemetry.cpuPct = cpuPct;
    state.telemetry.gpuRenderer = JStr(env, gpuRenderer);
    state.telemetry.recommendedGpu = JStr(env, recommendedGpu);
    state.telemetry.deviceModel = JStr(env, deviceModel);
    state.telemetry.androidVersion = JStr(env, androidVersion);
    state.telemetry.abi = JStr(env, abi);
}

JNIEXPORT void JNICALL
Java_com_deskbox_app_NativeBridge_nativeUpdateCoreStatus(
    JNIEnv*, jobject, jboolean hasProot, jboolean hasBox64, jboolean hasX11, jboolean hasAudio) {
    auto& state = deskbox::GetAppState();
    std::lock_guard<std::recursive_mutex> lock(state.mtx);
    state.core.hasProot = hasProot;
    state.core.hasBox64 = hasBox64;
    state.core.hasX11 = hasX11;
    state.core.hasAudio = hasAudio;
}

JNIEXPORT void JNICALL
Java_com_deskbox_app_NativeBridge_nativeUpdateStoragePermission(JNIEnv*, jobject, jboolean granted) {
    auto& state = deskbox::GetAppState();
    std::lock_guard<std::recursive_mutex> lock(state.mtx);
    state.storageGranted = granted;
}

JNIEXPORT void JNICALL
Java_com_deskbox_app_NativeBridge_nativeUpdateSafeInsets(
    JNIEnv*, jobject, jfloat top, jfloat bottom, jfloat left, jfloat right) {
    auto& state = deskbox::GetAppState();
    std::lock_guard<std::recursive_mutex> lock(state.mtx);
    state.safeTop = top;
    state.safeBottom = bottom;
    state.safeLeft = left;
    state.safeRight = right;
}

JNIEXPORT void JNICALL
Java_com_deskbox_app_NativeBridge_nativeUpdateTrayInfo(
    JNIEnv* env, jobject, jint batteryPct, jboolean charging, jboolean wifiConnected, jstring localIp) {
    auto& os = deskbox::os::GetOsState();
    os.batteryPct = static_cast<int>(batteryPct);
    os.batteryCharging = charging;
    os.wifiConnected = wifiConnected;
    os.localIp = JStr(env, localIp);
}

JNIEXPORT void JNICALL
Java_com_deskbox_app_NativeBridge_nativeReportError(
    JNIEnv* env, jobject, jstring title, jstring detail) {
    deskbox::GetAppState().SetError(JStr(env, title), JStr(env, detail));
}

JNIEXPORT void JNICALL
Java_com_deskbox_app_NativeBridge_nativeUpdatePackagesJson(JNIEnv* env, jobject, jstring json) {
    std::string raw = JStr(env, json);
    auto objects = SplitJsonObjects(raw);
    std::vector<deskbox::PackageInfo> parsed;
    parsed.reserve(objects.size());
    for (const auto& o : objects) {
        deskbox::PackageInfo p;
        p.id = ExtractJsonString(o, "id");
        p.name = ExtractJsonString(o, "name");
        p.category = ExtractJsonString(o, "category");
        p.description = ExtractJsonString(o, "description");
        p.version = ExtractJsonString(o, "version");
        p.desktopCmd = ExtractJsonString(o, "desktop_cmd");
        p.errorMsg = ExtractJsonString(o, "error_msg");
        p.sizeMb = static_cast<int>(ExtractJsonNumber(o, "size_mb", 0));
        p.recommended = ExtractJsonBool(o, "recommended", false);
        p.status = static_cast<int>(ExtractJsonNumber(o, "status", 0));
        p.progress = static_cast<float>(ExtractJsonNumber(o, "progress", 0.0));
        p.speedMbps = static_cast<float>(ExtractJsonNumber(o, "speed_mbps", 0.0));
        p.downloadedMb = static_cast<float>(ExtractJsonNumber(o, "downloaded_mb", 0.0));
        if (!p.id.empty()) parsed.push_back(std::move(p));
    }
    auto& state = deskbox::GetAppState();
    std::lock_guard<std::recursive_mutex> lock(state.mtx);
    state.packages = std::move(parsed);

    // Auto-transition from Setup Gate straight to ZX Desktop Home UI once resources are installed!
    bool hasDesktop = false;
    bool anyBusy = false;
    for (const auto& p : state.packages) {
        if (p.category == "desktop" && p.status == 4) hasDesktop = true;
        if (p.status == 1 || p.status == 3) anyBusy = true;
    }
    if (hasDesktop && !anyBusy) {
        state.showBootSplash = false;
        if (!state.setupAutoCompleted) {
            state.setupAutoCompleted = true;
            state.activeTab = deskbox::Tab::Home;
        }
    }
}

JNIEXPORT void JNICALL
Java_com_deskbox_app_NativeBridge_nativeUpdateExeAppsJson(JNIEnv* env, jobject, jstring json) {
    std::string raw = JStr(env, json);
    auto objects = SplitJsonObjects(raw);
    std::vector<deskbox::ExeAppInfo> parsed;
    parsed.reserve(objects.size());
    for (const auto& o : objects) {
        deskbox::ExeAppInfo e;
        e.id = ExtractJsonString(o, "id");
        e.name = ExtractJsonString(o, "name");
        e.exePath = ExtractJsonString(o, "exe_path");
        e.winePrefix = ExtractJsonString(o, "wine_prefix");
        e.box64Dynarec = ExtractJsonBool(o, "box64_dynarec", true);
        e.dxvkEnabled = ExtractJsonBool(o, "dxvk_enabled", true);
        if (!e.id.empty()) parsed.push_back(std::move(e));
    }
    auto& state = deskbox::GetAppState();
    std::lock_guard<std::recursive_mutex> lock(state.mtx);
    state.exeApps = std::move(parsed);
}

JNIEXPORT void JNICALL
Java_com_deskbox_app_NativeBridge_nativeAppendLog(JNIEnv* env, jobject, jstring line) {
    deskbox::GetAppState().AppendLog(JStr(env, line));
}

JNIEXPORT void JNICALL
Java_com_deskbox_app_NativeBridge_nativeSetSessionState(
    JNIEnv* env, jobject, jboolean running, jstring sessionName) {
    auto& state = deskbox::GetAppState();
    std::lock_guard<std::recursive_mutex> lock(state.mtx);
    bool wasRunning = state.sessionRunning;
    state.sessionRunning = running;
    state.sessionName = JStr(env, sessionName);
    if (running && !wasRunning) {
        state.desktopToastTimer = 4.0f; // Trigger "Desktop Mode Activated!" toast
        state.desktopDockVisible = true;
    }
}

JNIEXPORT jstring JNICALL
Java_com_deskbox_app_NativeBridge_nativePollAction(JNIEnv* env, jobject) {
    std::string act = deskbox::GetAppState().PopAction();
    return env->NewStringUTF(act.c_str());
}

} // extern "C"
