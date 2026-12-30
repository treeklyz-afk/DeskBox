#include "app_state.h"
#include "desktop_os.h"
#include "re_analyzer.h"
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
Java_com_deskbox_app_NativeBridge_nativePinchEvent(
    JNIEnv*, jobject, jint action, jfloat dist, jfloat midX, jfloat midY) {
    auto& state = deskbox::GetAppState();
    if (!state.initialized || !state.sessionRunning) return;
    auto& vnc = deskbox::GetVncClient();
    if (!vnc.IsConnected()) return;

    if (action == 5 && dist > 10.0f) { // ACTION_POINTER_DOWN
        state.pinchActive = true;
        state.pinchStartDist = dist;
        state.pinchStartZoom = state.vncZoom;
        state.pinchLastMidX = midX;
        state.pinchLastMidY = midY;
    } else if (action == 2 && state.pinchActive && dist > 10.0f && state.pinchStartDist > 10.0f) { // ACTION_MOVE
        float scaleFactor = dist / state.pinchStartDist;
        float newZoom = state.pinchStartZoom * scaleFactor;
        if (newZoom < 1.0f) newZoom = 1.0f;
        if (newZoom > 3.0f) newZoom = 3.0f;
        state.vncZoom = newZoom;
        state.vncPanX += (midX - state.pinchLastMidX);
        state.vncPanY += (midY - state.pinchLastMidY);
        state.pinchLastMidX = midX;
        state.pinchLastMidY = midY;
        state.ClampVncPan(vnc.FrameWidth(), vnc.FrameHeight());
    } else if (action == 1 || action == 3 || action == 6) { // UP / CANCEL / POINTER_UP
        state.pinchActive = false;
        if (state.vncZoom <= 1.02f) {
            state.vncZoom = 1.0f;
            state.vncPanX = 0.0f;
            state.vncPanY = 0.0f;
        }
    }
}

JNIEXPORT void JNICALL
Java_com_deskbox_app_NativeBridge_nativeUpdateBootProgress(
    JNIEnv* env, jobject, jfloat progress, jstring stage) {
    auto& state = deskbox::GetAppState();
    std::lock_guard<std::recursive_mutex> lock(state.mtx);
    state.bootProgress = progress;
    state.bootStage = JStr(env, stage);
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

    // Ultra-responsive touch & mouse input directly to real Linux X11/Xvnc desktop
    if (state.sessionRunning && !io.WantCaptureMouse) {
        if (state.pinchActive) return;
        auto& vnc = deskbox::GetVncClient();
        if (!vnc.IsConnected()) return;
        const int vw = vnc.FrameWidth();
        const int vh = vnc.FrameHeight();
        if (vw <= 0 || vh <= 0) return;

        const deskbox::VncRect vr = state.ComputeVncRect(vw, vh);
        const double now = NowSeconds();

        if (pointerCount > state.maxPointersInGesture) {
            state.maxPointersInGesture = pointerCount;
        }

        auto clamp01 = [](float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); };

        if (state.settings.trackpadMode) {
            if (action == 0) { // ACTION_DOWN
                state.lastTouchX = x;
                state.lastTouchY = y;
                state.touchDownX = x;
                state.touchDownY = y;
                state.touchDownTime = now;
                state.maxPointersInGesture = pointerCount;
                state.draggingActive = false;
                state.twoFingerLastY = y;
                state.twoFingerScrollAccum = 0.0f;
            } else if (action == 5) { // ACTION_POINTER_DOWN (2nd finger)
                state.twoFingerLastY = y;
                state.twoFingerScrollAccum = 0.0f;
            } else if (action == 2) { // ACTION_MOVE
                if (pointerCount >= 2) {
                    float dy = y - state.twoFingerLastY;
                    state.twoFingerLastY = y;
                    state.twoFingerScrollAccum += dy;
                    const float step = 28.0f * state.uiScale;
                    int px = static_cast<int>(state.cursorX * vw);
                    int py = static_cast<int>(state.cursorY * vh);
                    while (state.twoFingerScrollAccum >= step) {
                        vnc.SendScroll(px, py, true);
                        state.twoFingerScrollAccum -= step;
                    }
                    while (state.twoFingerScrollAccum <= -step) {
                        vnc.SendScroll(px, py, false);
                        state.twoFingerScrollAccum += step;
                    }
                } else {
                    float rawDx = x - state.lastTouchX;
                    float rawDy = y - state.lastTouchY;
                    state.lastTouchX = x;
                    state.lastTouchY = y;

                    float speedMag = std::sqrt(rawDx * rawDx + rawDy * rawDy);
                    float accel = 1.0f + (speedMag / (24.0f * state.uiScale));
                    if (accel > 2.2f) accel = 2.2f;

                    state.cursorX = clamp01(state.cursorX + (rawDx * state.settings.mouseSensitivity * accel) / vr.w());
                    state.cursorY = clamp01(state.cursorY + (rawDy * state.settings.mouseSensitivity * accel) / vr.h());

                    // 100 Hz smooth pointer streaming
                    if ((now - state.lastPointerSendTime) >= 0.010) {
                        vnc.SendPointer(static_cast<int>(state.cursorX * vw),
                                        static_cast<int>(state.cursorY * vh),
                                        state.draggingActive ? 1 : 0);
                        state.lastPointerSendTime = now;
                    }
                }
            } else if (action == 1 || action == 3) { // ACTION_UP / CANCEL
                float moved = std::sqrt((x - state.touchDownX) * (x - state.touchDownX) +
                                        (y - state.touchDownY) * (y - state.touchDownY));
                double held = now - state.touchDownTime;
                if (action == 1) {
                    int px = static_cast<int>(state.cursorX * vw);
                    int py = static_cast<int>(state.cursorY * vh);
                    if (state.maxPointersInGesture >= 2 && held < 0.45 && std::abs(state.twoFingerScrollAccum) < 12.0f) {
                        vnc.SendPointer(px, py, 4);
                        vnc.SendPointer(px, py, 0);
                    } else if (moved < 16.0f * state.uiScale && held < 0.30) {
                        vnc.SendPointer(px, py, 1);
                        vnc.SendPointer(px, py, 0);
                    }
                }
                state.draggingActive = false;
                state.maxPointersInGesture = 0;
            }
        } else {
            // FAST Direct Touch Mode: pixel-exact clicks, drags, 2-finger scroll & right-click!
            float nx = clamp01((x - vr.x0) / vr.w());
            float ny = clamp01((y - vr.y0) / vr.h());
            int px = static_cast<int>(nx * vw);
            int py = static_cast<int>(ny * vh);

            if (action == 0) { // ACTION_DOWN
                state.cursorX = nx;
                state.cursorY = ny;
                state.renderCursorX = nx;
                state.renderCursorY = ny;
                state.touchDownX = x;
                state.touchDownY = y;
                state.touchDownTime = now;
                state.maxPointersInGesture = pointerCount;
                state.twoFingerLastY = y;
                state.twoFingerScrollAccum = 0.0f;
                // Only send left press cleanly on single finger; prevents accidental multi-window launches on rapid taps
                if (pointerCount == 1 && (now - state.lastPointerSendTime) >= 0.025) {
                    uint8_t btn = state.rightClickLock ? 4 : 1;
                    state.draggingActive = true;
                    vnc.SendPointer(px, py, btn);
                    state.lastPointerSendTime = now;
                }
            } else if (action == 5) { // ACTION_POINTER_DOWN (2nd finger -> release left drag, start scroll/right-click)
                vnc.SendPointer(px, py, 0);
                state.draggingActive = false;
                state.twoFingerLastY = y;
                state.twoFingerScrollAccum = 0.0f;
            } else if (action == 2) { // ACTION_MOVE
                if (pointerCount >= 2) {
                    float dy = y - state.twoFingerLastY;
                    state.twoFingerLastY = y;
                    state.twoFingerScrollAccum += dy;
                    const float step = 28.0f * state.uiScale;
                    while (state.twoFingerScrollAccum >= step) {
                        vnc.SendScroll(px, py, true);
                        state.twoFingerScrollAccum -= step;
                    }
                    while (state.twoFingerScrollAccum <= -step) {
                        vnc.SendScroll(px, py, false);
                        state.twoFingerScrollAccum += step;
                    }
                } else if (state.maxPointersInGesture < 2) {
                    state.cursorX = nx;
                    state.cursorY = ny;
                    state.renderCursorX = nx;
                    state.renderCursorY = ny;
                    if ((now - state.lastPointerSendTime) >= 0.010) {
                        uint8_t btn = state.rightClickLock ? 4 : 1;
                        vnc.SendPointer(px, py, btn);
                        state.lastPointerSendTime = now;
                    }
                }
            } else if (action == 1 || action == 3) { // ACTION_UP / CANCEL
                double held = now - state.touchDownTime;
                if (action == 1 && state.maxPointersInGesture >= 2 && held < 0.45 &&
                    std::abs(state.twoFingerScrollAccum) < 12.0f) {
                    vnc.SendPointer(px, py, 4);
                    vnc.SendPointer(px, py, 0);
                } else {
                    vnc.SendPointer(px, py, 0);
                }
                if (state.rightClickLock && action == 1) {
                    state.rightClickLock = false;
                }
                state.draggingActive = false;
                state.maxPointersInGesture = 0;
            }
        }
    }
}

JNIEXPORT void JNICALL
Java_com_deskbox_app_NativeBridge_nativeScrollEvent(JNIEnv*, jobject, jfloat dx, jfloat dy) {
    auto& state = deskbox::GetAppState();
    if (!state.initialized) return;
    ImGui::GetIO().AddMouseWheelEvent(dx, dy);
    auto& vnc = deskbox::GetVncClient();
    if (state.sessionRunning && vnc.IsConnected() && std::abs(dy) > 0.01f) {
        vnc.SendScroll(static_cast<int>(state.cursorX * vnc.FrameWidth()),
                       static_cast<int>(state.cursorY * vnc.FrameHeight()),
                       dy > 0.0f);
    }
}

static uint32_t AndroidKeyToX11Keysym(int keyCode) {
    switch (keyCode) {
        case 67:  return 0xFF08; // KEYCODE_DEL -> XK_BackSpace
        case 66:  return 0xFF0D; // KEYCODE_ENTER -> XK_Return
        case 62:  return 0x0020; // KEYCODE_SPACE -> XK_space
        case 61:  return 0xFF09; // KEYCODE_TAB -> XK_Tab
        case 111: return 0xFF1B; // KEYCODE_ESCAPE -> XK_Escape
        case 112: return 0xFFFF; // KEYCODE_FORWARD_DEL -> XK_Delete
        case 122: return 0xFF50; // KEYCODE_MOVE_HOME -> XK_Home
        case 123: return 0xFF57; // KEYCODE_MOVE_END -> XK_End
        case 92:  return 0xFF55; // KEYCODE_PAGE_UP -> XK_Page_Up
        case 93:  return 0xFF56; // KEYCODE_PAGE_DOWN -> XK_Page_Down
        case 19:  return 0xFF52; // KEYCODE_DPAD_UP -> XK_Up
        case 20:  return 0xFF54; // KEYCODE_DPAD_DOWN -> XK_Down
        case 21:  return 0xFF51; // KEYCODE_DPAD_LEFT -> XK_Left
        case 22:  return 0xFF53; // KEYCODE_DPAD_RIGHT -> XK_Right
        case 113: return 0xFFE3; // KEYCODE_CTRL_LEFT -> XK_Control_L
        case 114: return 0xFFE4; // KEYCODE_CTRL_RIGHT -> XK_Control_R
        case 57:  return 0xFFE9; // KEYCODE_ALT_LEFT -> XK_Alt_L
        case 58:  return 0xFFEA; // KEYCODE_ALT_RIGHT -> XK_Alt_R
        case 59:  return 0xFFE1; // KEYCODE_SHIFT_LEFT -> XK_Shift_L
        case 60:  return 0xFFE2; // KEYCODE_SHIFT_RIGHT -> XK_Shift_R
        default:
            if (keyCode >= 131 && keyCode <= 142) {
                return static_cast<uint32_t>(0xFFBE + (keyCode - 131)); // F1..F12
            }
            return 0;
    }
}

JNIEXPORT void JNICALL
Java_com_deskbox_app_NativeBridge_nativeKeyEvent(JNIEnv*, jobject, jint keyCode, jboolean isDown) {
    auto& state = deskbox::GetAppState();
    if (!state.initialized) return;
    ImGuiIO& io = ImGui::GetIO();
    if (keyCode == 67) io.AddKeyEvent(ImGuiKey_Backspace, isDown);
    else if (keyCode == 66) io.AddKeyEvent(ImGuiKey_Enter, isDown);
    else if (keyCode == 62) io.AddKeyEvent(ImGuiKey_Space, isDown);
    else if (keyCode == 61) io.AddKeyEvent(ImGuiKey_Tab, isDown);
    else if (keyCode == 111) io.AddKeyEvent(ImGuiKey_Escape, isDown);

    auto& vnc = deskbox::GetVncClient();
    if (state.sessionRunning && vnc.IsConnected()) {
        uint32_t sym = AndroidKeyToX11Keysym(static_cast<int>(keyCode));
        if (sym != 0) vnc.SendKey(sym, isDown);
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
Java_com_deskbox_app_NativeBridge_nativeAnalyzeBinary(JNIEnv* env, jobject, jstring path) {
    std::string report = deskbox::re::AnalyzeBinaryFileJson(JStr(env, path));
    return env->NewStringUTF(report.c_str());
}

JNIEXPORT void JNICALL
Java_com_deskbox_app_NativeBridge_nativeUpdateReReportJson(JNIEnv* env, jobject, jstring json) {
    std::string o = JStr(env, json);
    auto& state = deskbox::GetAppState();
    std::lock_guard<std::recursive_mutex> lock(state.mtx);
    state.reHasReport = ExtractJsonBool(o, "ok", false);
    state.reFormat = ExtractJsonString(o, "format");
    state.reArch = ExtractJsonString(o, "arch");
    state.reEntry = ExtractJsonString(o, "entry");
    state.reSections = ExtractJsonString(o, "sections");
    state.reCompat = ExtractJsonString(o, "compat");
    state.reStrings = ExtractJsonString(o, "strings");
    state.reEntropy = ExtractJsonNumber(o, "entropy", 0.0);
    state.reSizeBytes = static_cast<long long>(ExtractJsonNumber(o, "size_bytes", 0.0));
    state.rePacked = ExtractJsonBool(o, "packed", false);
    state.reDotNet = ExtractJsonBool(o, "dotnet", false);
}

JNIEXPORT void JNICALL
Java_com_deskbox_app_NativeBridge_nativeOpenExeWizard(
    JNIEnv* env, jobject, jstring name, jstring path, jstring reJson) {
    auto& state = deskbox::GetAppState();
    std::lock_guard<std::recursive_mutex> lock(state.mtx);
    state.wizardExeName = JStr(env, name);
    state.wizardExePath = JStr(env, path);
    std::string o = JStr(env, reJson);
    state.reHasReport = ExtractJsonBool(o, "ok", false);
    state.reFormat = ExtractJsonString(o, "format");
    state.reArch = ExtractJsonString(o, "arch");
    state.reEntry = ExtractJsonString(o, "entry");
    state.reSections = ExtractJsonString(o, "sections");
    state.reCompat = ExtractJsonString(o, "compat");
    state.reStrings = ExtractJsonString(o, "strings");
    state.reEntropy = ExtractJsonNumber(o, "entropy", 0.0);
    state.reSizeBytes = static_cast<long long>(ExtractJsonNumber(o, "size_bytes", 0.0));
    state.rePacked = ExtractJsonBool(o, "packed", false);
    state.reDotNet = ExtractJsonBool(o, "dotnet", false);
    state.showExeWizard = true;
}

JNIEXPORT void JNICALL
Java_com_deskbox_app_NativeBridge_nativeUpdateCloudState(
    JNIEnv* env, jobject, jstring status, jstring runsText) {
    auto& state = deskbox::GetAppState();
    std::lock_guard<std::recursive_mutex> lock(state.mtx);
    std::string st = JStr(env, status);
    std::string rt = JStr(env, runsText);
    if (!st.empty()) state.cloudStatus = st;
    if (!rt.empty()) state.cloudRunsText = rt;
}

JNIEXPORT jstring JNICALL
Java_com_deskbox_app_NativeBridge_nativePollAction(JNIEnv* env, jobject) {
    std::string act = deskbox::GetAppState().PopAction();
    return env->NewStringUTF(act.c_str());
}

} // extern "C"
