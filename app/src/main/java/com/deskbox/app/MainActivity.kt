package com.deskbox.app

import android.content.Intent
import android.content.pm.ActivityInfo
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.os.Environment
import android.provider.Settings
import android.view.KeyEvent
import android.view.View
import android.view.WindowInsets
import android.view.WindowInsetsController
import android.view.WindowManager
import android.view.inputmethod.InputMethodManager
import androidx.activity.result.contract.ActivityResultContracts
import androidx.appcompat.app.AppCompatActivity
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.cancel
import kotlinx.coroutines.delay
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch
import org.json.JSONArray
import org.json.JSONObject

class MainActivity : AppCompatActivity() {

    private lateinit var glView: DeskBoxGLView
    private lateinit var telemetry: SystemTelemetry
    private lateinit var pkgManager: PackageManager
    private lateinit var runtimeEngine: RuntimeEngine

    private val uiScope = CoroutineScope(SupervisorJob() + Dispatchers.Main.immediate)
    private var telemetryJob: Job? = null

    private val exePicker = registerForActivityResult(ActivityResultContracts.OpenDocument()) { uri: Uri? ->
        if (uri != null) {
            runCatching {
                contentResolver.takePersistableUriPermission(uri, Intent.FLAG_GRANT_READ_URI_PERMISSION)
            }
            runtimeEngine.importExeFromUri(uri, box64Dynarec = true, dxvkEnabled = true)
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)

        telemetry = SystemTelemetry(this)
        pkgManager = PackageManager(
            context = this,
            onLog = { line -> pushLog(line) },
            onPackagesUpdated = { list -> pushPackages(list) }
        )
        runtimeEngine = RuntimeEngine(
            context = this,
            packageManager = pkgManager,
            onLog = { line -> pushLog(line) },
            onSessionChanged = { running, name ->
                glView.queueEvent { NativeBridge.nativeSetSessionState(running, name) }
                runOnUiThread {
                    requestedOrientation = if (running) {
                        ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE
                    } else {
                        ActivityInfo.SCREEN_ORIENTATION_PORTRAIT
                    }
                }
            },
            onExeListChanged = { list ->
                val json = ExeAppEntry.listToJson(list)
                glView.queueEvent { NativeBridge.nativeUpdateExeAppsJson(json) }
            }
        )

        glView = DeskBoxGLView(
            context = this,
            onGpuDetected = { gpuName ->
                telemetry.detectedGpuRenderer = gpuName
                pushLog("[GPU] Detected renderer: $gpuName")
                pushCoreStatus()
            },
            onActionEmitted = { action -> handleUiAction(action) }
        )
        setContentView(glView)
        enableImmersiveMode()

        // Boot local catalog & refresh asynchronously from GitHub
        pkgManager.loadBundledManifest()
        runtimeEngine.pushExeList()
        pushCoreStatus()
        pushLog("[DeskBox] Native C++ Dear ImGui (GLES3) initialized")
        pushLog("[DeskBox] Shared folder: /sdcard/DeskBox")
        pkgManager.refreshRemoteManifest()

        // Handle direct .exe open intent from Android File Manager
        handleIncomingExeIntent(intent)

        // Start smooth low-overhead telemetry ticker (1 Hz)
        telemetryJob = uiScope.launch(Dispatchers.Default) {
            while (isActive) {
                val snap = telemetry.sample()
                glView.queueEvent {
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
                }
                delay(1000L)
            }
        }
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        handleIncomingExeIntent(intent)
    }

    private fun handleIncomingExeIntent(intent: Intent?) {
        val uri = intent?.data ?: return
        if (intent.action == Intent.ACTION_VIEW) {
            pushLog("[Intent] Opening external .exe: $uri")
            runtimeEngine.importExeFromUri(uri, box64Dynarec = true, dxvkEnabled = true)
        }
    }

    private fun pushCoreStatus() {
        val hasProot = runtimeEngine.hasBundledBinary("libproot.so") &&
            runtimeEngine.hasBundledBinary("libtalloc.so")
        val hasBox64 = runtimeEngine.hasBundledBinary("libbox64.so")
        val hasX11 = runtimeEngine.hasBundledBinary("libXlorie.so") || runtimeEngine.hasBundledBinary("libx11bridge.so")
        val hasAudio = true // AAudio/Oboe & Pulse bridge configured at runtime
        glView.queueEvent {
            NativeBridge.nativeUpdateCoreStatus(hasProot, hasBox64, hasX11, hasAudio)
        }
    }

    private fun pushPackages(list: List<PackageItem>) {
        val arr = JSONArray()
        list.forEach { p ->
            arr.put(JSONObject().apply {
                put("id", p.id)
                put("name", p.name)
                put("category", p.category)
                put("description", p.description)
                put("version", p.version)
                put("size_mb", p.sizeMb)
                put("recommended", p.recommended)
                put("desktop_cmd", p.desktopCmd)
                put("status", p.status)
                put("progress", p.progress)
                put("speed_mbps", p.speedMbps)
                put("downloaded_mb", p.downloadedBytes / (1024f * 1024f))
                put("error_msg", p.errorMsg)
            })
        }
        val payload = arr.toString()
        glView.queueEvent { NativeBridge.nativeUpdatePackagesJson(payload) }
    }

    private fun pushLog(line: String) {
        glView.queueEvent { NativeBridge.nativeAppendLog(line) }
    }

    private fun handleUiAction(raw: String) {
        val parts = raw.split("|")
        when (parts.firstOrNull()) {
            "DOWNLOAD" -> parts.getOrNull(1)?.let { pkgManager.startDownload(it) }
            "PAUSE" -> parts.getOrNull(1)?.let { pkgManager.pauseDownload(it) }
            "UNINSTALL" -> parts.getOrNull(1)?.let { pkgManager.uninstallPackage(it) }
            "REFRESH_MANIFEST" -> pkgManager.refreshRemoteManifest()
            "LAUNCH_DESKTOP" -> {
                val id = parts.getOrNull(1) ?: "debian12-lxqt"
                val cmd = parts.getOrNull(2) ?: "startlxqt"
                val res = parts.getOrNull(3) ?: "1280x720"
                val gpu = parts.getOrNull(4) ?: "Auto"
                val audio = parts.getOrNull(5) == "1"
                val dynarec = parts.getOrNull(6) != "0"
                runtimeEngine.launchDesktop(id, cmd, res, gpu, audio, dynarec)
            }
            "STOP_SESSION" -> runtimeEngine.stopSession()
            "PICK_EXE" -> runOnUiThread {
                exePicker.launch(arrayOf("*/*"))
            }
            "LAUNCH_EXE" -> {
                val id = parts.getOrNull(1) ?: return
                val gpu = parts.getOrNull(2) ?: "Auto"
                val audio = parts.getOrNull(3) == "1"
                val entry = runtimeEngine.getExeApps().find { it.id == id } ?: return
                runtimeEngine.launchExe(entry, gpu, audio)
            }
            "REMOVE_EXE" -> parts.getOrNull(1)?.let { runtimeEngine.removeExeApp(it) }
            "SHELL_CMD" -> parts.getOrNull(1)?.let { runtimeEngine.executeShellCommand(it) }
            "TOGGLE_KEYBOARD" -> runOnUiThread {
                val imm = getSystemService(INPUT_METHOD_SERVICE) as InputMethodManager
                imm.toggleSoftInput(InputMethodManager.SHOW_FORCED, 0)
            }
            "REQUEST_STORAGE" -> runOnUiThread { requestStorageAccess() }
        }
    }

    private fun requestStorageAccess() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R && !Environment.isExternalStorageManager()) {
            runCatching {
                val intent = Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION).apply {
                    data = Uri.parse("package:$packageName")
                }
                startActivity(intent)
            }
        }
    }

    override fun onKeyDown(keyCode: Int, event: KeyEvent?): Boolean {
        if (keyCode == KeyEvent.KEYCODE_BACK && runtimeEngine.isRunning) {
            runtimeEngine.stopSession()
            return true
        }
        event?.let {
            if (it.unicodeChar != 0) {
                glView.sendText(it.unicodeChar.toChar().toString())
            } else {
                glView.sendKey(keyCode, true)
            }
        }
        return super.onKeyDown(keyCode, event)
    }

    override fun onKeyUp(keyCode: Int, event: KeyEvent?): Boolean {
        glView.sendKey(keyCode, false)
        return super.onKeyUp(keyCode, event)
    }

    @Suppress("DEPRECATION")
    private fun enableImmersiveMode() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            window.insetsController?.let {
                it.systemBarsBehavior = WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
            }
        } else {
            window.decorView.systemUiVisibility = (
                View.SYSTEM_UI_FLAG_LAYOUT_STABLE or
                    View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                )
        }
    }

    override fun onResume() {
        super.onResume()
        glView.onResume()
    }

    override fun onPause() {
        super.onPause()
        glView.onPause()
    }

    override fun onDestroy() {
        telemetryJob?.cancel()
        uiScope.cancel()
        runtimeEngine.stopSession()
        glView.queueEvent { NativeBridge.nativeDestroy() }
        super.onDestroy()
    }
}
