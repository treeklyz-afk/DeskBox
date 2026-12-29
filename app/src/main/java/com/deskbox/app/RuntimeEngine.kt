package com.deskbox.app

import android.content.Context
import android.net.Uri
import android.os.Environment
import android.provider.OpenableColumns
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.launch
import java.io.BufferedReader
import java.io.File
import java.io.FileOutputStream
import java.io.InputStreamReader
import java.util.UUID

class RuntimeEngine(
    private val context: Context,
    private val packageManager: PackageManager,
    private val onLog: (String) -> Unit,
    private val onSessionChanged: (Boolean, String) -> Unit,
    private val onExeListChanged: (List<ExeAppEntry>) -> Unit
) {
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
    private val exeDbFile = File(context.filesDir, "exe_apps.json")
    private val exeApps = mutableListOf<ExeAppEntry>()
    @Volatile private var activeProcess: Process? = null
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
                onLog("[Wine] Imported .exe: $fileName -> ${destFile.absolutePath}")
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
                onLog("[Wine] Removed .exe entry: ${target.name}")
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
            onLog("[Runtime] Session already active ($activeSessionName)")
            return
        }
        val rootfsDir = packageManager.getInstallDir(containerId)
        val installed = packageManager.isInstalled(containerId) && rootfsDir?.exists() == true
        activeSessionName = if (containerId.contains("ubuntu")) "Ubuntu 24.04 • XFCE" else "Debian 12 • LXQt"
        isRunning = true
        onSessionChanged(true, activeSessionName)

        onLog("========================================")
        onLog("[Boot] Launching $activeSessionName")
        onLog("[Boot] Resolution=$resolution | GPU=$gpuMode | Audio=$audioEnabled | Box64Dynarec=$box64Dynarec")

        scope.launch {
            val prootBin = File(context.applicationInfo.nativeLibraryDir, "libproot.so")
            val sharedDir = File(Environment.getExternalStorageDirectory(), "DeskBox").apply { mkdirs() }

            if (installed && prootBin.exists()) {
                val cmd = buildProotCommand(
                    prootBin = prootBin.absolutePath,
                    rootfsDir = rootfsDir!!.absolutePath,
                    sharedDir = sharedDir.absolutePath,
                    desktopCmd = desktopCmd.ifBlank { "startlxqt" },
                    gpuMode = gpuMode,
                    audioEnabled = audioEnabled,
                    box64Dynarec = box64Dynarec
                )
                onLog("[PRoot] Exec: ${cmd.joinToString(" ")}")
                runManagedProcess(cmd, buildRuntimeEnv(rootfsDir, gpuMode, box64Dynarec, false))
            } else {
                // Clean diagnostic startup when user opens desktop before downloading online pack or bundling libproot.so
                onLog("[Notice] Rootfs installed=$installed | libproot.so=${prootBin.exists()}")
                onLog("[Notice] Running interactive DeskBox Live Shell & Desktop Preview mode.")
                onLog("[Hint] Download '$containerId' from Packages tab to boot full rootfs.")
                onLog("[Shared] Host bridge ready at ${sharedDir.absolutePath}")
            }
        }
    }

    fun launchExe(entry: ExeAppEntry, gpuMode: String, audioEnabled: Boolean) {
        if (isRunning) {
            onLog("[Wine] Closing previous session to launch ${entry.name}...")
            stopSession()
        }
        activeSessionName = "Wine • ${entry.name}.exe"
        isRunning = true
        onSessionChanged(true, activeSessionName)

        onLog("========================================")
        onLog("[Wine] Launching Windows app: ${entry.name}.exe")
        onLog("[Wine] Box64 Dynarec=${entry.box64Dynarec} | DXVK=${entry.dxvkEnabled} | GPU=$gpuMode | Audio=$audioEnabled")

        scope.launch {
            val prootBin = File(context.applicationInfo.nativeLibraryDir, "libproot.so")
            val winePackDir = packageManager.getInstallDir("wine-box64-exe")
            val rootfsDir = packageManager.getInstallDir("debian12-lxqt")
                ?: packageManager.getInstallDir("ubuntu24-xfce")
            val hasWine = packageManager.isInstalled("wine-box64-exe") && winePackDir?.exists() == true
            val prefixDir = File(context.filesDir, "wine_prefixes/${entry.winePrefix}").apply { mkdirs() }
            val sharedDir = File(Environment.getExternalStorageDirectory(), "DeskBox").apply { mkdirs() }

            if (hasWine && prootBin.exists() && rootfsDir != null && rootfsDir.exists()) {
                val wineEntry = findWineBinary(winePackDir!!)
                val dxvkDir = packageManager.getInstallDir("dxvk-vkd3d")?.takeIf { it.exists() }
                val wineCmd = "WINEPREFIX=/root/.wine /opt/deskbox/bin/libbox64.so \"$wineEntry\" \"${entry.exePath}\" ${entry.args}".trim()
                val cmd = buildProotCommand(
                    prootBin = prootBin.absolutePath,
                    rootfsDir = rootfsDir.absolutePath,
                    sharedDir = sharedDir.absolutePath,
                    desktopCmd = wineCmd,
                    gpuMode = gpuMode,
                    audioEnabled = audioEnabled,
                    box64Dynarec = entry.box64Dynarec,
                    wineDir = winePackDir,
                    dxvkDir = dxvkDir
                )
                onLog("[Wine] Prefix: ${prefixDir.absolutePath}")
                onLog("[Wine] Exec: $wineCmd")
                runManagedProcess(cmd, buildRuntimeEnv(rootfsDir, gpuMode, entry.box64Dynarec, entry.dxvkEnabled))
            } else {
                onLog("[Notice] Wine+Box64 pack installed=$hasWine | libproot.so=${prootBin.exists()}")
                onLog("[Notice] Entry staged at: ${entry.exePath}")
                onLog("[Hint] Install 'Wine + Box64 (.exe Support Pack)' in Packages tab for live .exe execution.")
            }
        }
    }

    private fun findWineBinary(winePackDir: File): String {
        val candidates = listOf(
            "bin/wine64",
            "bin/wine"
        )
        for (rel in candidates) {
            if (File(winePackDir, rel).exists()) return "/opt/wine/$rel"
        }
        // Kron4ek wine tarball unpacks into a versioned top folder (e.g. wine-11.23-amd64/)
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
        activeProcess?.let { proc ->
            runCatching { proc.destroy() }
            activeProcess = null
        }
        if (isRunning) {
            onLog("[Runtime] Stopped session: $activeSessionName")
        }
        isRunning = false
        activeSessionName = ""
        onSessionChanged(false, "")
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
            append("export DISPLAY=:0; ")
            append("export HOME=/root; ")
            append("export PATH=/opt/deskbox/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin; ")
            append("export BOX64_DYNAREC=${if (box64Dynarec) "1" else "0"}; ")
            append("export BOX64_NOBANNER=1; ")
            append("export BOX64_LOG=1; ")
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
