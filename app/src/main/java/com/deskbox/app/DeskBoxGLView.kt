package com.deskbox.app

import android.content.Context
import android.opengl.GLES30
import android.opengl.GLSurfaceView
import android.text.InputType
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.inputmethod.BaseInputConnection
import android.view.inputmethod.EditorInfo
import android.view.inputmethod.InputConnection
import java.util.concurrent.ConcurrentLinkedQueue
import java.util.concurrent.atomic.AtomicBoolean
import java.util.concurrent.atomic.AtomicReference
import javax.microedition.khronos.egl.EGL10
import javax.microedition.khronos.egl.EGLConfig
import javax.microedition.khronos.egl.EGLDisplay
import javax.microedition.khronos.opengles.GL10

class DeskBoxGLView(
    context: Context,
    private val onGpuDetected: (String) -> Unit,
    private val onActionEmitted: (String) -> Unit,
    private val onFatalError: (Throwable) -> Unit
) : GLSurfaceView(context) {

    private val density = resources.displayMetrics.density

    // Lock-free snapshot refs (prevents queueEvent flood & blank-screen freezes on MediaTek/Snapdragon!)
    val pendingPackagesJson = AtomicReference<String?>(null)
    val pendingExeAppsJson = AtomicReference<String?>(null)
    val pendingTelemetry = AtomicReference<TelemetrySnapshot?>(null)
    val pendingCoreStatus = AtomicReference<IntArray?>(null) // [proot, box64, x11, audio, storageGranted]
    val pendingSafeInsets = AtomicReference<FloatArray?>(null) // [top, bottom, left, right]
    val pendingError = AtomicReference<Pair<String, String>?>(null)
    val pendingSession = AtomicReference<Pair<Boolean, String>?>(null)
    val pendingVncState = AtomicReference<String?>(null) // "CONNECT|host|port" or "DISCONNECT"
    val pendingBootProgress = AtomicReference<Pair<Float, String>?>(null)
    val pendingReReportJson = AtomicReference<String?>(null)
    val pendingExeWizard = AtomicReference<Triple<String, String, String>?>(null)
    val pendingCloudState = AtomicReference<Pair<String, String>?>(null)
    val pendingLogs = ConcurrentLinkedQueue<String>()
    private val resetContextFlag = AtomicBoolean(false)

    init {
        isFocusable = true
        isFocusableInTouchMode = true
        setEGLContextClientVersion(3)
        setEGLConfigChooser(UniversalEGLConfigChooser())
        // Rebuilding GL objects cleanly on surface recreate eliminates blank/black screens on resume!
        preserveEGLContextOnPause = false
        setRenderer(DeskBoxRenderer())
        renderMode = RENDERMODE_CONTINUOUSLY
    }

    override fun onCheckIsTextEditor(): Boolean = true

    override fun onCreateInputConnection(outAttrs: EditorInfo): InputConnection {
        outAttrs.inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS
        outAttrs.imeOptions = EditorInfo.IME_FLAG_NO_EXTRACT_UI or EditorInfo.IME_ACTION_DONE
        return object : BaseInputConnection(this, false) {
            override fun commitText(text: CharSequence?, newCursorPosition: Int): Boolean {
                val str = text?.toString()
                if (!str.isNullOrEmpty()) {
                    sendText(str)
                }
                return true
            }

            override fun deleteSurroundingText(beforeLength: Int, afterLength: Int): Boolean {
                repeat(beforeLength.coerceAtLeast(1)) {
                    sendKey(KeyEvent.KEYCODE_DEL, true)
                    sendKey(KeyEvent.KEYCODE_DEL, false)
                }
                return true
            }

            override fun performEditorAction(actionCode: Int): Boolean {
                sendKey(KeyEvent.KEYCODE_ENTER, true)
                sendKey(KeyEvent.KEYCODE_ENTER, false)
                return true
            }

            override fun sendKeyEvent(event: KeyEvent): Boolean {
                when (event.action) {
                    KeyEvent.ACTION_DOWN -> {
                        if (event.unicodeChar != 0 && event.keyCode != KeyEvent.KEYCODE_ENTER &&
                            event.keyCode != KeyEvent.KEYCODE_DEL && event.keyCode != KeyEvent.KEYCODE_TAB
                        ) {
                            sendText(event.unicodeChar.toChar().toString())
                        } else {
                            sendKey(event.keyCode, true)
                        }
                    }
                    KeyEvent.ACTION_UP -> sendKey(event.keyCode, false)
                }
                return true
            }
        }
    }

    override fun onTouchEvent(event: MotionEvent): Boolean {
        val actionMasked = event.actionMasked
        val actionIndex = event.actionIndex
        val pointerId = event.getPointerId(actionIndex)
        val count = event.pointerCount

        if (count >= 2 && (actionMasked == MotionEvent.ACTION_POINTER_DOWN ||
                actionMasked == MotionEvent.ACTION_MOVE ||
                actionMasked == MotionEvent.ACTION_POINTER_UP)
        ) {
            val dx = event.getX(1) - event.getX(0)
            val dy = event.getY(1) - event.getY(0)
            val dist = kotlin.math.hypot(dx.toDouble(), dy.toDouble()).toFloat()
            val midX = (event.getX(0) + event.getX(1)) * 0.5f
            val midY = (event.getY(0) + event.getY(1)) * 0.5f
            queueEvent {
                NativeBridge.nativePinchEvent(actionMasked, dist, midX, midY)
            }
        } else if (actionMasked == MotionEvent.ACTION_UP || actionMasked == MotionEvent.ACTION_CANCEL) {
            queueEvent {
                NativeBridge.nativePinchEvent(actionMasked, 0f, 0f, 0f)
            }
        }

        val idx = if (actionMasked == MotionEvent.ACTION_MOVE || actionMasked == MotionEvent.ACTION_POINTER_DOWN) 0 else actionIndex
        val x = event.getX(idx)
        val y = event.getY(idx)

        queueEvent {
            NativeBridge.nativeTouchEvent(actionMasked, x, y, pointerId, count)
        }
        return true
    }

    fun sendKey(keyCode: Int, isDown: Boolean) {
        queueEvent { NativeBridge.nativeKeyEvent(keyCode, isDown) }
    }

    fun sendText(text: String) {
        queueEvent { NativeBridge.nativeTextInput(text) }
    }

    fun markSurfaceNeedsReset() {
        resetContextFlag.set(true)
    }

    private fun drainPendingStateOnGlThread() {
        pendingSafeInsets.getAndSet(null)?.let { ins ->
            NativeBridge.nativeUpdateSafeInsets(ins[0], ins[1], ins[2], ins[3])
        }
        pendingBootProgress.getAndSet(null)?.let { (prog, stage) ->
            NativeBridge.nativeUpdateBootProgress(prog, stage)
        }
        pendingError.getAndSet(null)?.let { (title, detail) ->
            NativeBridge.nativeReportError(title, detail)
        }
        pendingCoreStatus.getAndSet(null)?.let { st ->
            NativeBridge.nativeUpdateCoreStatus(st[0] == 1, st[1] == 1, st[2] == 1, st[3] == 1)
            NativeBridge.nativeUpdateStoragePermission(st[4] == 1)
        }
        pendingTelemetry.getAndSet(null)?.let { snap ->
            NativeBridge.nativeUpdateTelemetry(
                snap.ramUsedMb,
                snap.ramTotalMb,
                snap.storageUsedGb,
                snap.storageFreeGb,
                snap.cpuUsagePct,
                snap.gpuRenderer,
                snap.recommendedGpuMode,
                snap.deviceModel,
                snap.androidVersion,
                snap.abi
            )
            NativeBridge.nativeUpdateTrayInfo(
                snap.batteryPct,
                snap.batteryCharging,
                snap.wifiConnected,
                snap.localIp
            )
        }
        pendingPackagesJson.getAndSet(null)?.let { json ->
            NativeBridge.nativeUpdatePackagesJson(json)
        }
        pendingExeAppsJson.getAndSet(null)?.let { json ->
            NativeBridge.nativeUpdateExeAppsJson(json)
        }
        pendingReReportJson.getAndSet(null)?.let { json ->
            NativeBridge.nativeUpdateReReportJson(json)
        }
        pendingExeWizard.getAndSet(null)?.let { (name, path, reJson) ->
            NativeBridge.nativeOpenExeWizard(name, path, reJson)
        }
        pendingCloudState.getAndSet(null)?.let { (status, runs) ->
            NativeBridge.nativeUpdateCloudState(status, runs)
        }
        pendingSession.getAndSet(null)?.let { (running, name) ->
            NativeBridge.nativeSetSessionState(running, name)
        }
        pendingVncState.getAndSet(null)?.let { cmd ->
            if (cmd == "DISCONNECT") {
                NativeBridge.nativeDisconnectVnc()
            } else if (cmd.startsWith("CONNECT|")) {
                val parts = cmd.split("|")
                val host = parts.getOrNull(1) ?: "127.0.0.1"
                val port = parts.getOrNull(2)?.toIntOrNull() ?: 5901
                NativeBridge.nativeConnectVnc(host, port)
            }
        }
        var drained = 0
        while (drained < 40) {
            val log = pendingLogs.poll() ?: break
            NativeBridge.nativeAppendLog(log)
            drained++
        }
    }

    private inner class DeskBoxRenderer : Renderer {
        override fun onSurfaceCreated(gl: GL10?, config: EGLConfig?) {
            runCatching {
                val rendererName = GLES30.glGetString(GLES30.GL_RENDERER) ?: "GLES3 GPU"
                onGpuDetected(rendererName)
                NativeBridge.nativeInit(density)
            }.onFailure { onFatalError(it) }
        }

        override fun onSurfaceChanged(gl: GL10?, width: Int, height: Int) {
            runCatching {
                NativeBridge.nativeResize(width, height, density)
            }.onFailure { onFatalError(it) }
        }

        override fun onDrawFrame(gl: GL10?) {
            try {
                drainPendingStateOnGlThread()
                NativeBridge.nativeRenderFrame()
                var count = 0
                while (count < 8) {
                    val cmd = NativeBridge.nativePollAction()
                    if (cmd.isEmpty()) break
                    onActionEmitted(cmd)
                    count++
                }
            } catch (t: Throwable) {
                onFatalError(t)
            }
        }
    }

    /**
     * Universal EGL config chooser compatible with Snapdragon (Adreno), MediaTek (Mali/PowerVR),
     * Exynos (Xclipse/Mali), and Unisoc GPUs without failing on depth/alpha mismatches.
     */
    private class UniversalEGLConfigChooser : EGLConfigChooser {
        override fun chooseConfig(egl: EGL10, display: EGLDisplay): EGLConfig {
            val attempts = listOf(
                intArrayOf(
                    EGL10.EGL_RENDERABLE_TYPE, 0x0040, // EGL_OPENGL_ES3_BIT
                    EGL10.EGL_RED_SIZE, 8,
                    EGL10.EGL_GREEN_SIZE, 8,
                    EGL10.EGL_BLUE_SIZE, 8,
                    EGL10.EGL_ALPHA_SIZE, 0,
                    EGL10.EGL_DEPTH_SIZE, 0,
                    EGL10.EGL_STENCIL_SIZE, 0,
                    EGL10.EGL_NONE
                ),
                intArrayOf(
                    EGL10.EGL_RENDERABLE_TYPE, 0x0040,
                    EGL10.EGL_RED_SIZE, 8,
                    EGL10.EGL_GREEN_SIZE, 8,
                    EGL10.EGL_BLUE_SIZE, 8,
                    EGL10.EGL_ALPHA_SIZE, 8,
                    EGL10.EGL_DEPTH_SIZE, 0,
                    EGL10.EGL_NONE
                ),
                intArrayOf(
                    EGL10.EGL_RENDERABLE_TYPE, 0x0040,
                    EGL10.EGL_RED_SIZE, 5,
                    EGL10.EGL_GREEN_SIZE, 6,
                    EGL10.EGL_BLUE_SIZE, 5,
                    EGL10.EGL_NONE
                ),
                intArrayOf(EGL10.EGL_NONE)
            )
            val configs = arrayOfNulls<EGLConfig>(1)
            val numConfig = IntArray(1)
            for (attribs in attempts) {
                if (egl.eglChooseConfig(display, attribs, configs, 1, numConfig) &&
                    numConfig[0] > 0 && configs[0] != null
                ) {
                    return configs[0]!!
                }
            }
            throw IllegalStateException("No compatible OpenGL ES 3.0 EGLConfig found")
        }
    }
}
