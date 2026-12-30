package com.deskbox.app

object NativeBridge {
    init {
        System.loadLibrary("deskbox")
    }

    // Lifecycle & rendering
    external fun nativeInit(density: Float)
    external fun nativeResize(width: Int, height: Int, density: Float)
    external fun nativeRenderFrame()
    external fun nativeDestroy()

    // Touch & keyboard events
    external fun nativeTouchEvent(action: Int, x: Float, y: Float, pointerId: Int, pointerCount: Int)
    external fun nativePinchEvent(action: Int, dist: Float, midX: Float, midY: Float)
    external fun nativeScrollEvent(dx: Float, dy: Float)
    external fun nativeKeyEvent(keyCode: Int, isDown: Boolean)
    external fun nativeTextInput(text: String)

    // Real desktop RFB/VNC framebuffer connection (127.0.0.1:5901)
    external fun nativeConnectVnc(host: String, port: Int)
    external fun nativeDisconnectVnc()

    // State sync from Kotlin -> C++ ImGui
    external fun nativeUpdateTelemetry(
        ramUsedMb: Long,
        ramTotalMb: Long,
        storageUsedGb: Float,
        storageFreeGb: Float,
        cpuPct: Float,
        gpuRenderer: String,
        recommendedGpu: String,
        deviceModel: String,
        androidVersion: String,
        abi: String
    )
    external fun nativeUpdateCoreStatus(
        hasProot: Boolean,
        hasBox64: Boolean,
        hasX11: Boolean,
        hasAudio: Boolean
    )
    external fun nativeUpdateStoragePermission(granted: Boolean)
    external fun nativeUpdateSafeInsets(top: Float, bottom: Float, left: Float, right: Float)
    external fun nativeUpdateTrayInfo(batteryPct: Int, charging: Boolean, wifiConnected: Boolean, localIp: String)
    external fun nativeUpdateBootProgress(progress: Float, stage: String)
    external fun nativeReportError(title: String, detail: String)
    external fun nativeUpdatePackagesJson(json: String)
    external fun nativeUpdateExeAppsJson(json: String)
    external fun nativeAnalyzeBinary(path: String): String
    external fun nativeUpdateReReportJson(json: String)
    external fun nativeOpenExeWizard(name: String, path: String, reJson: String)
    external fun nativeUpdateCloudState(status: String, runsText: String)
    external fun nativeAppendLog(line: String)
    external fun nativeSetSessionState(running: Boolean, sessionName: String)

    // Poll actions emitted by C++ ImGui UI buttons
    external fun nativePollAction(): String
}
