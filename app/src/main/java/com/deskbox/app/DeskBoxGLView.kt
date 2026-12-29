package com.deskbox.app

import android.content.Context
import android.opengl.GLES30
import android.opengl.GLSurfaceView
import android.view.MotionEvent
import javax.microedition.khronos.egl.EGLConfig
import javax.microedition.khronos.opengles.GL10

class DeskBoxGLView(
    context: Context,
    private val onGpuDetected: (String) -> Unit,
    private val onActionEmitted: (String) -> Unit
) : GLSurfaceView(context) {

    private val density = resources.displayMetrics.density

    init {
        setEGLContextClientVersion(3)
        setEGLConfigChooser(8, 8, 8, 8, 16, 0)
        preserveEGLContextOnPause = true
        setRenderer(DeskBoxRenderer())
        renderMode = RENDERMODE_CONTINUOUSLY
    }

    override fun onTouchEvent(event: MotionEvent): Boolean {
        val actionMasked = event.actionMasked
        val actionIndex = event.actionIndex
        val pointerId = event.getPointerId(actionIndex)
        val x = event.getX(actionIndex)
        val y = event.getY(actionIndex)
        val count = event.pointerCount

        // Forward on GL thread for lock-free zero-jitter ImGui input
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

    private inner class DeskBoxRenderer : Renderer {
        override fun onSurfaceCreated(gl: GL10?, config: EGLConfig?) {
            val rendererName = GLES30.glGetString(GLES30.GL_RENDERER) ?: "Unknown GLES3 GPU"
            onGpuDetected(rendererName)
            NativeBridge.nativeInit(density)
        }

        override fun onSurfaceChanged(gl: GL10?, width: Int, height: Int) {
            NativeBridge.nativeResize(width, height, density)
        }

        override fun onDrawFrame(gl: GL10?) {
            NativeBridge.nativeRenderFrame()
            // Drain any UI button commands emitted from ImGui
            while (true) {
                val cmd = NativeBridge.nativePollAction()
                if (cmd.isEmpty()) break
                onActionEmitted(cmd)
            }
        }
    }
}
