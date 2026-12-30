package com.deskbox.app

import android.Manifest
import android.content.Intent
import android.content.pm.ActivityInfo
import android.content.pm.PackageManager as AndroidPkgMgr
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.os.Environment
import android.provider.Settings
import android.view.KeyEvent
import android.view.WindowInsetsController
import android.view.WindowManager
import android.view.inputmethod.InputMethodManager
import androidx.activity.result.contract.ActivityResultContracts
import androidx.appcompat.app.AppCompatActivity
import androidx.core.content.ContextCompat
import androidx.core.view.ViewCompat
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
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
import java.io.PrintWriter
import java.io.StringWriter

class MainActivity : AppCompatActivity() {

    private lateinit var glView: DeskBoxGLView
    private lateinit var telemetry: SystemTelemetry
    private lateinit var pkgManager: PackageManager
    private lateinit var runtimeEngine: RuntimeEngine
    private lateinit var cloudHub: CloudHub

    private val uiScope = CoroutineScope(SupervisorJob() + Dispatchers.Main.immediate)
    private var telemetryJob: Job? = null
    private var imeShown = false

    private val exePicker = registerForActivityResult(ActivityResultContracts.OpenDocument()) { uri: Uri? ->
        if (uri != null) {
            runCatching {
                contentResolver.takePersistableUriPermission(uri, Intent.FLAG_GRANT_READ_URI_PERMISSION)
            }
            runtimeEngine.importAndAnalyzeForWizard(uri) { name, path, reJson ->
                glView.pendingExeWizard.set(Triple(name, path, reJson))
            }
        }
    }

    private val rePicker = registerForActivityResult(ActivityResultContracts.OpenDocument()) { uri: Uri? ->
        if (uri != null) {
            runtimeEngine.analyzeFileForRe(uri) { json ->
                glView.pendingReReportJson.set(json)
            }
        }
    }

    private val runtimePermsLauncher = registerForActivityResult(
        ActivityResultContracts.RequestMultiplePermissions()
    ) { _ ->
        ensureSharedFoldersIfAllowed()
        pushCoreStatus()
        if (hasStorageAccess()) {
            pushLog("[Storage] File access permission GRANTED (/sdcard/DeskBox)")
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        WindowCompat.setDecorFitsSystemWindows(window, false)
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)

        telemetry = SystemTelemetry(this)
        pkgManager = PackageManager(
            context = this,
            onLog = { line -> pushLog(line) },
            onPackagesUpdated = { list -> pushPackages(list) }
        )
        cloudHub = CloudHub(
            context = this,
            onLog = { line -> pushLog(line) },
            onCloudUpdated = { status, runs -> glView.pendingCloudState.set(status to runs) }
        )
        runtimeEngine = RuntimeEngine(
            context = this,
            packageManager = pkgManager,
            onLog = { line -> pushLog(line) },
            onSessionChanged = { running, name ->
                glView.pendingSession.set(running to name)
                runOnUiThread {
                    val controller = WindowCompat.getInsetsController(window, glView)
                    if (running) {
                        requestedOrientation = ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE
                        controller.systemBarsBehavior =
                            androidx.core.view.WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
                        controller.hide(WindowInsetsCompat.Type.systemBars())
                    } else {
                        requestedOrientation = ActivityInfo.SCREEN_ORIENTATION_PORTRAIT
                        controller.show(WindowInsetsCompat.Type.systemBars())
                    }
                }
            },
            onVncConnect = { host, port ->
                glView.pendingVncState.set("CONNECT|$host|$port")
            },
            onVncDisconnect = {
                glView.pendingVncState.set("DISCONNECT")
            },
            onBootProgress = { prog, stage ->
                glView.pendingBootProgress.set(prog to stage)
            },
            onExeListChanged = { list ->
                glView.pendingExeAppsJson.set(ExeAppEntry.listToJson(list))
            }
        )

        glView = DeskBoxGLView(
            context = this,
            onGpuDetected = { gpuName ->
                telemetry.detectedGpuRenderer = gpuName
                pushLog("[GPU] $gpuName")
                pushCoreStatus()
            },
            onActionEmitted = { action -> handleUiAction(action) },
            onFatalError = { err -> openCrashScreen(err) }
        )
        setContentView(glView)

        // Pass real Android status bar, notch cutout, and 3-button nav bar insets to ImGui!
        ViewCompat.setOnApplyWindowInsetsListener(glView) { _, insets ->
            val bars = insets.getInsets(
                WindowInsetsCompat.Type.systemBars() or WindowInsetsCompat.Type.displayCutout()
            )
            glView.pendingSafeInsets.set(
                floatArrayOf(
                    bars.top.toFloat(),
                    bars.bottom.toFloat(),
                    bars.left.toFloat(),
                    bars.right.toFloat()
                )
            )
            insets
        }
        enableImmersiveMode()

        pkgManager.loadBundledManifest()
        pkgManager.autoExtractBundledDesktopIfNeeded()
        runtimeEngine.pushExeList()
        pushCoreStatus()
        pushLog("[DeskBox] Ready v4.0.0 | Universal ARM64 (Lite Bundled + RE + Cloud)")
        pkgManager.refreshRemoteManifest()

        // Automatically prompt required permissions cleanly on first app open
        promptRequiredPermissionsOnce()

        handleIncomingExeIntent(intent)

        telemetryJob = uiScope.launch(Dispatchers.Default) {
            while (isActive) {
                glView.pendingTelemetry.set(telemetry.sample())
                delay(1000L)
            }
        }
    }

    private fun promptRequiredPermissionsOnce() {
        val prefs = getSharedPreferences("deskbox_prefs", MODE_PRIVATE)
        if (prefs.getBoolean("asked_initial_perms", false)) return
        prefs.edit().putBoolean("asked_initial_perms", true).apply()

        val permsToAsk = mutableListOf<String>()
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU &&
            ContextCompat.checkSelfPermission(this, Manifest.permission.POST_NOTIFICATIONS) != AndroidPkgMgr.PERMISSION_GRANTED
        ) {
            permsToAsk.add(Manifest.permission.POST_NOTIFICATIONS)
        }
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.R && !hasStorageAccess()) {
            permsToAsk.add(Manifest.permission.READ_EXTERNAL_STORAGE)
            permsToAsk.add(Manifest.permission.WRITE_EXTERNAL_STORAGE)
        }
        if (permsToAsk.isNotEmpty()) {
            runCatching { runtimePermsLauncher.launch(permsToAsk.toTypedArray()) }
        }
        // On Android 11+, open All Files Access setting smoothly on first launch if not granted
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R && !hasStorageAccess()) {
            uiScope.launch {
                delay(650L)
                requestStorageAccess()
            }
        }
    }

    private fun openCrashScreen(err: Throwable) {
        val sw = StringWriter()
        err.printStackTrace(PrintWriter(sw))
        val msg = "${err.javaClass.simpleName}: ${err.message}\n\n$sw"
        CrashActivity.launch(this, err.message ?: "DeskBox Render Error", msg)
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        handleIncomingExeIntent(intent)
    }

    private fun handleIncomingExeIntent(intent: Intent?) {
        val uri = intent?.data ?: return
        if (intent.action == Intent.ACTION_VIEW) {
            pushLog("[2-Tap] Opening Windows installer: $uri")
            runtimeEngine.importAndAnalyzeForWizard(uri) { name, path, reJson ->
                glView.pendingExeWizard.set(Triple(name, path, reJson))
            }
        }
    }

    private fun hasStorageAccess(): Boolean {
        return if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            Environment.isExternalStorageManager()
        } else {
            ContextCompat.checkSelfPermission(
                this,
                Manifest.permission.WRITE_EXTERNAL_STORAGE
            ) == AndroidPkgMgr.PERMISSION_GRANTED
        }
    }

    private fun ensureSharedFoldersIfAllowed() {
        if (hasStorageAccess()) {
            (application as? DeskBoxApplication)?.ensureSharedDirectories()
        }
    }

    private fun pushCoreStatus() {
        val hasProot = runtimeEngine.hasBundledBinary("libproot.so")
        val hasBox64 = runtimeEngine.hasBundledBinary("libbox64.so")
        val hasX11 = true
        val hasAudio = true
        val storageOk = hasStorageAccess()
        glView.pendingCoreStatus.set(
            intArrayOf(
                if (hasProot) 1 else 0,
                if (hasBox64) 1 else 0,
                if (hasX11) 1 else 0,
                if (hasAudio) 1 else 0,
                if (storageOk) 1 else 0
            )
        )
    }

    private fun pushPackages(list: List<PackageItem>) {
        val arr = JSONArray()
        list.forEach { p ->
            val safeProgress = if (p.progress.isFinite()) p.progress.coerceIn(0f, 1f) else 0f
            val safeSpeed = if (p.speedMbps.isFinite()) p.speedMbps.coerceAtLeast(0f) else 0f
            val safeDlMb = (p.downloadedBytes / (1024f * 1024f)).let { if (it.isFinite()) it else 0f }
            val safeErr = p.errorMsg.replace("\"", "'").replace("\n", " ").take(96)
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
                put("progress", safeProgress.toDouble())
                put("speed_mbps", safeSpeed.toDouble())
                put("downloaded_mb", safeDlMb.toDouble())
                put("error_msg", safeErr)
            })
        }
        glView.pendingPackagesJson.set(arr.toString())
    }

    private fun pushLog(line: String) {
        glView.pendingLogs.add(line)
        while (glView.pendingLogs.size > 150) {
            glView.pendingLogs.poll()
        }
    }

    private fun handleUiAction(raw: String) {
        val parts = raw.split("|")
        when (parts.firstOrNull()) {
            "DOWNLOAD" -> parts.getOrNull(1)?.let { pkgManager.startDownload(it) }
            "DOWNLOAD_ALL" -> {
                val desktopId = parts.getOrNull(1) ?: "zx-ubuntu-lite"
                val isAdreno = telemetry.detectedGpuRenderer.lowercase().contains("adreno")
                pkgManager.downloadAllTools(desktopId, isAdreno)
            }
            "PAUSE" -> parts.getOrNull(1)?.let { pkgManager.pauseDownload(it) }
            "UNINSTALL" -> parts.getOrNull(1)?.let { pkgManager.uninstallPackage(it) }
            "REFRESH_MANIFEST" -> pkgManager.refreshRemoteManifest()
            "LAUNCH_DESKTOP" -> {
                val id = parts.getOrNull(1) ?: "zx-ubuntu-lite"
                val cmd = parts.getOrNull(2) ?: "startxfce4"
                val res = parts.getOrNull(3) ?: "1280x720"
                val gpu = parts.getOrNull(4) ?: "Auto"
                val audio = parts.getOrNull(5) == "1"
                val dynarec = parts.getOrNull(6) != "0"
                runtimeEngine.launchDesktop(id, cmd, res, gpu, audio, dynarec)
            }
            "STOP_SESSION" -> runtimeEngine.stopSession()
            "PICK_EXE" -> runOnUiThread {
                runCatching { exePicker.launch(arrayOf("*/*")) }
            }
            "PICK_RE_FILE" -> runOnUiThread {
                runCatching { rePicker.launch(arrayOf("*/*")) }
            }
            "WIZARD_INSTALL" -> {
                val name = parts.getOrNull(1) ?: "App"
                val stagedPath = parts.getOrNull(2) ?: return
                val prefix = parts.getOrNull(3) ?: "default"
                val dynarec = parts.getOrNull(4) != "0"
                val dxvk = parts.getOrNull(5) != "0"
                val shortcut = parts.getOrNull(6) != "0"
                val launchNow = parts.getOrNull(7) == "1"
                val gpu = parts.getOrNull(8) ?: "Auto"
                val audio = parts.getOrNull(9) == "1"
                runtimeEngine.confirmInstallExe(name, stagedPath, prefix, dynarec, dxvk, shortcut, launchNow, gpu, audio)
            }
            "CLOUD_HEALTH" -> {
                val url = parts.getOrNull(1) ?: cloudHub.getSavedUrl()
                cloudHub.testWorkerHealth(url)
            }
            "CLOUD_DOWNLOAD" -> {
                val url = parts.getOrNull(1) ?: ""
                val fname = parts.getOrNull(2) ?: ""
                cloudHub.testAndDownloadFromCloud(url, fname)
            }
            "GH_FETCH_RUNS" -> {
                val repo = parts.getOrNull(1) ?: "treeklyz-afk/DeskBox"
                val token = parts.getOrNull(2) ?: ""
                cloudHub.fetchGithubRuns(repo, token)
            }
            "GH_DISPATCH" -> {
                val repo = parts.getOrNull(1) ?: "treeklyz-afk/DeskBox"
                val wf = parts.getOrNull(2) ?: "build-ubuntu-lite.yml"
                val token = parts.getOrNull(3) ?: ""
                cloudHub.dispatchGithubWorkflow(repo, wf, token)
            }
            "LAUNCH_EXE" -> {
                val id = parts.getOrNull(1) ?: return
                val gpu = parts.getOrNull(2) ?: "Auto"
                val audio = parts.getOrNull(3) == "1"
                val entry = runtimeEngine.getExeApps().find { it.id == id } ?: return
                runtimeEngine.launchExe(entry, gpu, audio)
            }
            "REMOVE_EXE" -> parts.getOrNull(1)?.let { runtimeEngine.removeExeApp(it) }
            "SHELL_CMD" -> {
                val cmd = raw.substringAfter("SHELL_CMD|", "")
                if (cmd.isNotEmpty()) runtimeEngine.executeShellCommand(cmd)
            }
            "SHOW_KEYBOARD" -> runOnUiThread {
                glView.requestFocus()
                val imm = getSystemService(INPUT_METHOD_SERVICE) as InputMethodManager
                imm.showSoftInput(glView, InputMethodManager.SHOW_IMPLICIT)
                imeShown = true
            }
            "TOGGLE_KEYBOARD" -> runOnUiThread {
                glView.requestFocus()
                val imm = getSystemService(INPUT_METHOD_SERVICE) as InputMethodManager
                if (imeShown) {
                    imm.hideSoftInputFromWindow(glView.windowToken, 0)
                    imeShown = false
                } else {
                    imm.showSoftInput(glView, InputMethodManager.SHOW_IMPLICIT)
                    imeShown = true
                }
            }
            "REQUEST_STORAGE" -> runOnUiThread { requestStorageAccess() }
        }
    }

    private fun requestStorageAccess() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            if (!Environment.isExternalStorageManager()) {
                runCatching {
                    val intent = Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION).apply {
                        data = Uri.parse("package:$packageName")
                    }
                    startActivity(intent)
                }.onFailure {
                    runCatching {
                        startActivity(Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION))
                    }
                }
            } else {
                ensureSharedFoldersIfAllowed()
                pushCoreStatus()
                pushLog("[Storage] All-files access already granted!")
            }
        } else {
            runtimePermsLauncher.launch(
                arrayOf(
                    Manifest.permission.READ_EXTERNAL_STORAGE,
                    Manifest.permission.WRITE_EXTERNAL_STORAGE
                )
            )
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

    private fun enableImmersiveMode() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            window.insetsController?.let {
                it.systemBarsBehavior = WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
            }
        }
    }

    override fun onResume() {
        super.onResume()
        glView.onResume()
        ensureSharedFoldersIfAllowed()
        pkgManager.rescanLocalArchives()
        pushCoreStatus()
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
