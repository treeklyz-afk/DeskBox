#include "app_state.h"
#include "vnc_client.h"

#include "imgui.h"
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
    JNIEnv*, jobject, jint action, jfloat x, jfloat y, jint, jint) {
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

    // Forward real pointer input to Xvnc when desktop is live (skip overlay pill & corner buttons)
    auto& vnc = deskbox::GetVncClient();
    if (state.sessionRunning && vnc.IsConnected() && !io.WantCaptureMouse) {
        const float fw = static_cast<float>(state.width > 0 ? state.width : 1);
        const float fh = static_cast<float>(state.height > 0 ? state.height : 1);
        const int vw = vnc.FrameWidth();
        const int vh = vnc.FrameHeight();
        if (vw > 0 && vh > 0) {
            if (state.settings.trackpadMode) {
                if (action == 0) {
                    state.lastTouchX = x;
                    state.lastTouchY = y;
                    state.mouseDownPrev = false;
                } else if (action == 2) {
                    float dx = (x - state.lastTouchX) * state.settings.mouseSensitivity / fw;
                    float dy = (y - state.lastTouchY) * state.settings.mouseSensitivity / fh;
                    state.lastTouchX = x;
                    state.lastTouchY = y;
                    state.cursorX += dx;
                    state.cursorY += dy;
                    if (state.cursorX < 0.0f) state.cursorX = 0.0f;
                    if (state.cursorX > 1.0f) state.cursorX = 1.0f;
                    if (state.cursorY < 0.0f) state.cursorY = 0.0f;
                    if (state.cursorY > 1.0f) state.cursorY = 1.0f;
                    vnc.SendPointer(static_cast<int>(state.cursorX * vw),
                                    static_cast<int>(state.cursorY * vh), 0);
                } else if (action == 1) {
                    // Quick tap sends left-click
                    int px = static_cast<int>(state.cursorX * vw);
                    int py = static_cast<int>(state.cursorY * vh);
                    vnc.SendPointer(px, py, 1);
                    vnc.SendPointer(px, py, 0);
                }
            } else {
                // Direct touch mapping
                state.cursorX = (x / fw);
                state.cursorY = (y / fh);
                int px = static_cast<int>(state.cursorX * vw);
                int py = static_cast<int>(state.cursorY * vh);
                uint8_t mask = (action == 0 || action == 2) ? 1 : 0;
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
    // Android KeyEvent codes: DEL=67, ENTER=66, SPACE=62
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

    // Auto-skip splash once a desktop pack is installed so user lands cleanly on Dashboard
    for (const auto& p : state.packages) {
        if (p.category == "desktop" && p.status == 4) {
            state.showBootSplash = false;
            break;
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
    state.sessionRunning = running;
    state.sessionName = JStr(env, sessionName);
}

JNIEXPORT jstring JNICALL
Java_com_deskbox_app_NativeBridge_nativePollAction(JNIEnv* env, jobject) {
    std::string act = deskbox::GetAppState().PopAction();
    return env->NewStringUTF(act.c_str());
}

} // extern "C"
