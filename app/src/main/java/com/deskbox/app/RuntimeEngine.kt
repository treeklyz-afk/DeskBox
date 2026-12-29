package com.deskbox.app

import android.content.Context
import android.net.Uri
import android.os.Environment
import android.os.PowerManager as AndroidPowerManager
import android.provider.OpenableColumns
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import java.io.BufferedReader
import java.io.File
import java.io.FileOutputStream
import java.io.InputStreamReader
import java.net.InetSocketAddress
import java.net.Socket
import java.util.UUID

class RuntimeEngine(
    private val context: Context,
    private val packageManager: PackageManager,
    private val onLog: (String) -> Unit,
    private val onSessionChanged: (Boolean, String) -> Unit,
    private val onVncConnect: (String, Int) -> Unit,
    private val onVncDisconnect: () -> Unit,
    private val onExeListChanged: (List<ExeAppEntry>) -> Unit
) {
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
    private val exeDbFile = File(context.filesDir, "exe_apps.json")
    private val exeApps = mutableListOf<ExeAppEntry>()
    @Volatile private var activeProcess: Process? = null
    @Volatile private var wakeLock: AndroidPowerManager.WakeLock? = null
    @Volatile var isRunning: Boolean = false
        private set
    @Volatile var activeSessionName: String = ""
        private set

    init {
        if (exeDbFile.exists()) {
            exeApps.addAll(ExeAppEntry.listFromJson(exeDbFile.readText()))
        }
    }

    fun getExeApps(): List<ExeAppEntry> = synchronized(exeApps) { exeApps.toList() }

    fun pushExeList() {
        onExeListChanged(getExeApps())
    }

    fun importExeFromUri(uri: Uri, box64Dynarec: Boolean, dxvkEnabled: Boolean) {
        scope.launch {
            runCatching {
                val fileName = queryFileName(uri) ?: "app_${System.currentTimeMillis()}.exe"
                val destDir = File(context.filesDir, "wine_prefixes/default/drive_c/DeskBoxApps").apply { mkdirs() }
                val destFile = File(destDir, fileName)
                context.contentResolver.openInputStream(uri)?.use { input ->
                    FileOutputStream(destFile).use { output -> input.copyTo(output) }
                } ?: throw IllegalStateException("Cannot read selected .exe file")

                val displayName = fileName.removeSuffix(".exe").removeSuffix(".EXE")
                val entry = ExeAppEntry(
                    id = UUID.randomUUID().toString().take(8),
                    name = displayName,
                    exePath = destFile.absolutePath,
                    winePrefix = "default",
                    box64Dynarec = box64Dynarec,
                    dxvkEnabled = dxvkEnabled
                )
                synchronized(exeApps) {
                    exeApps.add(0, entry)
                    exeDbFile.writeText(ExeAppEntry.listToJson(exeApps))
                }
                onLog("[Wine] Imported .exe: $fileName")
                pushExeList()
            }.onFailure { err ->
                onLog("[Wine Error] Failed importing .exe: ${err.message}")
            }
        }
    }

    fun removeExeApp(id: String) {
        synchronized(exeApps) {
            val target = exeApps.find { it.id == id }
            if (target != null) {
                runCatching { File(target.exePath).delete() }
                exeApps.remove(target)
                exeDbFile.writeText(ExeAppEntry.listToJson(exeApps))
                onLog("[Wine] Removed .exe: ${target.name}")
            }
        }
        pushExeList()
    }

    fun hasBundledBinary(libName: String): Boolean {
        val f = File(context.applicationInfo.nativeLibraryDir, libName)
        return f.exists() && f.canExecute()
    }

    fun launchDesktop(
        containerId: String,
        desktopCmd: String,
        resolution: String,
        gpuMode: String,
        audioEnabled: Boolean,
        box64Dynarec: Boolean
    ) {
        if (isRunning) {
            onLog("[Runtime] Already running ($activeSessionName)")
            return
        }
        val rootfsDir = packageManager.getInstallDir(containerId)
        val installed = packageManager.isInstalled(containerId) && rootfsDir?.exists() == true
        activeSessionName = if (containerId.contains("ubuntu")) "Ubuntu 24.04 • XFCE" else "Debian 12 • LXQt"
        isRunning = true
        acquireWakeLock()
        onSessionChanged(true, activeSessionName)

        onLog("========================================")
        onLog("[Boot] Entering REAL Desktop: $activeSessionName")
        onLog("[Boot] Resolution=$resolution | GPU=$gpuMode | Box64Dynarec=$box64Dynarec")

        scope.launch {
            val prootBin = File(context.applicationInfo.nativeLibraryDir, "libproot.so")
            val sharedDir = File(Environment.getExternalStorageDirectory(), "DeskBox").apply { mkdirs() }
            val winePackDir = packageManager.getInstallDir("wine-box64-exe")?.takeIf { it.exists() }
            val dxvkDir = packageManager.getInstallDir("dxvk-vkd3d")?.takeIf { it.exists() }

            if (installed && prootBin.exists()) {
                val realRes = if (resolution.contains("x")) resolution else "1280x720"
                val sessionCmd = desktopCmd.ifBlank {
                    if (containerId.contains("ubuntu")) "startxfce4" else "startlxqt"
                }

                // Start TigerVNC Xvnc on localhost:5901 (works on Snapdragon, MediaTek, Exynos, PowerVR, ALL GPUs!)
                val bootScript = buildString {
                    append("rm -f /tmp/.X1-lock /tmp/.X11-unix/X1 2>/dev/null || true; ")
                    append("mkdir -p /tmp/.X11-unix /tmp/runtime-root /run/dbus; ")
                    append("chmod 1777 /tmp /tmp/.X11-unix; chmod 700 /tmp/runtime-root; ")
                    append("export XDG_RUNTIME_DIR=/tmp/runtime-root; ")
                    append("export DISPLAY=:1; ")
                    append("if command -v Xtigervnc >/dev/null 2>&1 || command -v Xvnc >/dev/null 2>&1; then ")
                    append("VNCBIN=$(command -v Xtigervnc || command -v Xvnc); ")
                    append("echo \"[DeskBox] Starting \$VNCBIN on :1 ($realRes)...\"; ")
                    append("\$VNCBIN :1 -geometry $realRes -depth 24 -rfbport 5901 -SecurityTypes None -localhost yes -nolisten tcp & ")
                    append("sleep 1.2; ")
                    append("echo \"[DeskBox] Launching $sessionCmd...\"; ")
                    append("if [ -x /root/.xstartup ]; then exec /root/.xstartup; else exec dbus-launch --exit-with-session $sessionCmd; fi; ")
                    append("else ")
                    append("echo \"[DeskBox] Xvnc missing inside rootfs. Re-download updated Debian/Ubuntu pack from Packages tab.\"; ")
                    append("exec /bin/sh; ")
                    append("fi")
                }

                val cmd = buildProotCommand(
                    prootBin = prootBin.absolutePath,
                    rootfsDir = rootfsDir!!.absolutePath,
                    sharedDir = sharedDir.absolutePath,
                    desktopCmd = bootScript,
                    gpuMode = gpuMode,
                    audioEnabled = audioEnabled,
                    box64Dynarec = box64Dynarec,
                    wineDir = winePackDir,
                    dxvkDir = dxvkDir
                )
                onLog("[PRoot] Starting real desktop container...")
                launchVncWatcher(5901)
                runManagedProcess(cmd, buildRuntimeEnv(rootfsDir, gpuMode, box64Dynarec, false))
            } else {
                onLog("[Notice] Rootfs installed=$installed | libproot.so=${prootBin.exists()}")
                onLog("[Hint] Download Debian 12 + LXQt (or Ubuntu 24.04 + XFCE) from Packages tab to boot the real desktop.")
            }
        }
    }

    private fun launchVncWatcher(port: Int) {
        scope.launch {
            onLog("[Display] Waiting for desktop framebuffer on 127.0.0.1:$port...")
            for (i in 1..45) {
                if (!isRunning) return@launch
                val open = runCatching {
                    Socket().use { sock ->
                        sock.connect(InetSocketAddress("127.0.0.1", port), 350)
                        true
                    }
                }.getOrDefault(false)
                if (open) {
                    onLog("[Display] Connected! Streaming REAL desktop into OpenGL ES 3.0 texture.")
                    onVncConnect("127.0.0.1", port)
                    return@launch
                }
                delay(500L)
            }
            onLog("[Display] Framebuffer did not start yet — check terminal logs above.")
        }
    }

    fun launchExe(entry: ExeAppEntry, gpuMode: String, audioEnabled: Boolean) {
        if (isRunning) {
            stopSession()
        }
        activeSessionName = "Wine • ${entry.name}.exe"
        isRunning = true
        acquireWakeLock()
        onSessionChanged(true, activeSessionName)

        scope.launch {
            val prootBin = File(context.applicationInfo.nativeLibraryDir, "libproot.so")
            val winePackDir = packageManager.getInstallDir("wine-box64-exe")
            val rootfsDir = listOf("debian12-lxqt", "ubuntu24-xfce")
                .firstOrNull { packageManager.isInstalled(it) }
                ?.let { packageManager.getInstallDir(it) }
            val hasWine = packageManager.isInstalled("wine-box64-exe") && winePackDir?.exists() == true
            val sharedDir = File(Environment.getExternalStorageDirectory(), "DeskBox").apply { mkdirs() }
            val dxvkDir = packageManager.getInstallDir("dxvk-vkd3d")?.takeIf { it.exists() }

            if (hasWine && prootBin.exists() && rootfsDir != null && rootfsDir.exists()) {
                val wineEntry = findWineBinary(winePackDir!!)
                val exeLaunch = buildString {
                    append("rm -f /tmp/.X1-lock /tmp/.X11-unix/X1 2>/dev/null || true; ")
                    append("mkdir -p /tmp/.X11-unix /tmp/runtime-root; chmod 1777 /tmp /tmp/.X11-unix; ")
                    append("export DISPLAY=:1; export WINEPREFIX=/root/.wine; ")
                    append("VNCBIN=$(command -v Xtigervnc || command -v Xvnc); ")
                    append("if [ -n \"\$VNCBIN\" ]; then \$VNCBIN :1 -geometry 1280x720 -depth 24 -rfbport 5901 -SecurityTypes None -localhost yes -nolisten tcp & sleep 1; fi; ")
                    append("exec /opt/deskbox/bin/libbox64.so \"$wineEntry\" \"${entry.exePath}\" ${entry.args}")
                }
                val cmd = buildProotCommand(
                    prootBin = prootBin.absolutePath,
                    rootfsDir = rootfsDir.absolutePath,
                    sharedDir = sharedDir.absolutePath,
                    desktopCmd = exeLaunch,
                    gpuMode = gpuMode,
                    audioEnabled = audioEnabled,
                    box64Dynarec = entry.box64Dynarec,
                    wineDir = winePackDir,
                    dxvkDir = dxvkDir
                )
                onLog("[Wine] Launching ${entry.name}.exe via Box64 + Wine...")
                launchVncWatcher(5901)
                runManagedProcess(cmd, buildRuntimeEnv(rootfsDir, gpuMode, entry.box64Dynarec, entry.dxvkEnabled))
            } else {
                onLog("[Hint] Install a Linux Desktop pack + 'Wine + Box64 (.exe Support Pack)' to run .exe apps.")
            }
        }
    }

    private fun findWineBinary(winePackDir: File): String {
        for (rel in listOf("bin/wine64", "bin/wine")) {
            if (File(winePackDir, rel).exists()) return "/opt/wine/$rel"
        }
        winePackDir.listFiles()?.firstOrNull { it.isDirectory && File(it, "bin/wine64").exists() }?.let {
            return "/opt/wine/${it.name}/bin/wine64"
        }
        winePackDir.listFiles()?.firstOrNull { it.isDirectory && File(it, "bin/wine").exists() }?.let {
            return "/opt/wine/${it.name}/bin/wine"
        }
        return "/opt/wine/bin/wine64"
    }

    fun executeShellCommand(command: String) {
        scope.launch {
            onLog("$ $command")
            val prootBin = File(context.applicationInfo.nativeLibraryDir, "libproot.so")
            val box64Bin = File(context.applicationInfo.nativeLibraryDir, "libbox64.so")
            val rootfsDir = listOf("debian12-lxqt", "ubuntu24-xfce")
                .firstOrNull { packageManager.isInstalled(it) }
                ?.let { packageManager.getInstallDir(it) }
            val sharedDir = File(Environment.getExternalStorageDirectory(), "DeskBox").apply { mkdirs() }

            runCatching {
                val pb = if (prootBin.exists() && rootfsDir != null && rootfsDir.exists()) {
                    val cmd = buildProotCommand(
                        prootBin = prootBin.absolutePath,
                        rootfsDir = rootfsDir.absolutePath,
                        sharedDir = sharedDir.absolutePath,
                        desktopCmd = command,
                        gpuMode = "Auto",
                        audioEnabled = false,
                        box64Dynarec = true
                    )
                    ProcessBuilder(cmd).apply {
                        environment().putAll(buildRuntimeEnv(rootfsDir, "Auto", true, false))
                    }
                } else if (command.trim().startsWith("box64") && box64Bin.exists()) {
                    val rest = command.trim().removePrefix("box64").trim()
                    val args = if (rest.isEmpty()) listOf(box64Bin.absolutePath, "--version")
                    else listOf(box64Bin.absolutePath) + rest.split(" ").filter { it.isNotEmpty() }
                    ProcessBuilder(args).apply {
                        environment()["LD_LIBRARY_PATH"] = context.applicationInfo.nativeLibraryDir
                    }
                } else {
                    ProcessBuilder("/system/bin/sh", "-c", command)
                }
                pb.redirectErrorStream(true)
                val p = pb.start()
                BufferedReader(InputStreamReader(p.inputStream)).use { reader ->
                    while (true) {
                        val line = reader.readLine() ?: break
                        onLog(line)
                    }
                }
                p.waitFor()
            }.onFailure { err ->
                onLog("[Shell Error] ${err.message}")
            }
        }
    }

    fun stopSession() {
        onVncDisconnect()
        activeProcess?.let { proc ->
            runCatching { proc.destroy() }
            activeProcess = null
        }
        releaseWakeLock()
        if (isRunning) {
            onLog("[Runtime] Closed session: $activeSessionName")
        }
        isRunning = false
        activeSessionName = ""
        onSessionChanged(false, "")
    }

    private fun acquireWakeLock() {
        runCatching {
            if (wakeLock == null) {
                val pm = context.getSystemService(Context.POWER_SERVICE) as? AndroidPowerManager
                wakeLock = pm?.newWakeLock(AndroidPowerManager.PARTIAL_WAKE_LOCK, "DeskBox::Session")
            }
            if (wakeLock?.isHeld != true) wakeLock?.acquire(60 * 60 * 1000L)
        }
    }

    private fun releaseWakeLock() {
        runCatching { if (wakeLock?.isHeld == true) wakeLock?.release() }
    }

    private fun buildProotCommand(
        prootBin: String,
        rootfsDir: String,
        sharedDir: String,
        desktopCmd: String,
        gpuMode: String,
        audioEnabled: Boolean,
        box64Dynarec: Boolean,
        wineDir: File? = null,
        dxvkDir: File? = null
    ): List<String> {
        val nativeLibDir = context.applicationInfo.nativeLibraryDir
        val envInit = buildString {
            append("export HOME=/root; ")
            append("export PATH=/opt/deskbox/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin; ")
            append("export BOX64_DYNAREC=${if (box64Dynarec) "1" else "0"}; ")
            append("export BOX64_NOBANNER=1; ")
            if (gpuMode.contains("Turnip", ignoreCase = true)) {
                append("export MESA_LOADER_DRIVER_OVERRIDE=zink; export TU_DEBUG=noconform; ")
            } else if (gpuMode.contains("VirGL", ignoreCase = true)) {
                append("export GALLIUM_DRIVER=virpipe; export MESA_GL_VERSION_OVERRIDE=4.0; ")
            }
            if (audioEnabled) {
                append("export PULSE_SERVER=127.0.0.1; ")
            }
            append(desktopCmd)
        }
        val args = mutableListOf(
            prootBin,
            "--link2symlink",
            "-0",
            "-r", rootfsDir,
            "-b", "/dev",
            "-b", "/proc",
            "-b", "/sys",
            "-b", "$nativeLibDir:/opt/deskbox/bin",
            "-b", "$sharedDir:/root/Shared_SDCard"
        )
        if (wineDir != null && wineDir.exists()) {
            args += listOf("-b", "${wineDir.absolutePath}:/opt/wine")
        }
        if (dxvkDir != null && dxvkDir.exists()) {
            args += listOf("-b", "${dxvkDir.absolutePath}:/opt/dxvk")
        }
        args += listOf(
            "-w", "/root",
            "/usr/bin/env", "-i",
            "/bin/sh", "-c", envInit
        )
        return args
    }

    private fun buildRuntimeEnv(
        rootfsDir: File,
        gpuMode: String,
        box64Dynarec: Boolean,
        dxvkEnabled: Boolean
    ): Map<String, String> {
        val nativeLibDir = context.applicationInfo.nativeLibraryDir
        val loader = File(nativeLibDir, "libproot_loader.so")
        return buildMap {
            put("LD_LIBRARY_PATH", nativeLibDir)
            put("PROOT_TMP_DIR", File(context.cacheDir, "proot_tmp").apply { mkdirs() }.absolutePath)
            // Crucial for broad compatibility across MediaTek/Exynos/Unisoc/custom Android kernels
            put("PROOT_NO_SECCOMP", "1")
            if (loader.exists()) {
                put("PROOT_LOADER", loader.absolutePath)
            }
            put("DESKBOX_ROOTFS", rootfsDir.absolutePath)
            put("DESKBOX_GPU_MODE", gpuMode)
            put("BOX64_DYNAREC", if (box64Dynarec) "1" else "0")
            put("DXVK_HUD", if (dxvkEnabled) "fps" else "0")
        }
    }

    private fun runManagedProcess(cmd: List<String>, extraEnv: Map<String, String>) {
        runCatching {
            val pb = ProcessBuilder(cmd)
            pb.environment().putAll(extraEnv)
            pb.redirectErrorStream(true)
            val proc = pb.start()
            activeProcess = proc
            BufferedReader(InputStreamReader(proc.inputStream)).use { reader ->
                while (true) {
                    val line = reader.readLine() ?: break
                    onLog(line)
                }
            }
            val exitCode = proc.waitFor()
            onLog("[Runtime] Process exited with code $exitCode")
        }.onFailure { err ->
            onLog("[Runtime Error] ${err.message}")
        }.also {
            activeProcess = null
            releaseWakeLock()
            onVncDisconnect()
            if (isRunning) {
                isRunning = false
                activeSessionName = ""
                onSessionChanged(false, "")
            }
        }
    }

    private fun queryFileName(uri: Uri): String? {
        return runCatching {
            context.contentResolver.query(uri, null, null, null, null)?.use { cursor ->
                val idx = cursor.getColumnIndex(OpenableColumns.DISPLAY_NAME)
                if (idx >= 0 && cursor.moveToFirst()) cursor.getString(idx) else null
            }
        }.getOrNull()
    }
}
