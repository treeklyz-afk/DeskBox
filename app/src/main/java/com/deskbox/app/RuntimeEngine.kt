package com.deskbox.app

import android.content.Context
import android.net.ConnectivityManager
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
    private val onBootProgress: (Float, String) -> Unit,
    private val onExeListChanged: (List<ExeAppEntry>) -> Unit
) {
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
    private val exeDbFile = File(context.filesDir, "exe_apps.json")
    private val exeApps = mutableListOf<ExeAppEntry>()
    private val audioBridge = AudioBridge(onLog)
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

                val displayName = fileName.removeSuffix(".exe").removeSuffix(".EXE").removeSuffix(".msi").removeSuffix(".MSI")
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

    /**
     * 2-Tap .EXE / .MSI Install Wizard entry point: copies selected file, runs native C++
     * ELF/PE/MSI/Entropy reverse-engineering analysis, and opens the setup wizard.
     */
    fun importAndAnalyzeForWizard(uri: Uri, onReady: (String, String, String) -> Unit) {
        scope.launch {
            runCatching {
                val fileName = queryFileName(uri) ?: "setup_${System.currentTimeMillis()}.exe"
                val stageDir = File(context.cacheDir, "exe_stage").apply { mkdirs() }
                val stageFile = File(stageDir, fileName)
                context.contentResolver.openInputStream(uri)?.use { input ->
                    FileOutputStream(stageFile).use { output -> input.copyTo(output) }
                } ?: throw IllegalStateException("Cannot read file")
                val reJson = NativeBridge.nativeAnalyzeBinary(stageFile.absolutePath)
                val displayName = fileName.removeSuffix(".exe").removeSuffix(".EXE").removeSuffix(".msi").removeSuffix(".MSI")
                onLog("[RE Scan] Analyzed $fileName -> ready in Install Wizard")
                onReady(displayName, stageFile.absolutePath, reJson)
            }.onFailure { err ->
                onLog("[Wizard Error] ${err.message}")
            }
        }
    }

    /**
     * Real C++ RE scanner for any binary (.so, .elf, .exe, .dll, .dex, .apk).
     * Reads up to 2 MB into a temp sample file so giant files scan instantaneously.
     */
    fun analyzeFileForRe(uri: Uri, onReport: (String) -> Unit) {
        scope.launch {
            runCatching {
                val fileName = queryFileName(uri) ?: "sample.bin"
                val tmpFile = File(context.cacheDir, "re_sample_$fileName")
                context.contentResolver.openInputStream(uri)?.use { input ->
                    FileOutputStream(tmpFile).use { output ->
                        val buf = ByteArray(64 * 1024)
                        var copied = 0L
                        val maxBytes = 2L * 1024L * 1024L
                        while (copied < maxBytes) {
                            val n = input.read(buf)
                            if (n <= 0) break
                            output.write(buf, 0, n)
                            copied += n
                        }
                    }
                } ?: throw IllegalStateException("Cannot read binary")
                val json = NativeBridge.nativeAnalyzeBinary(tmpFile.absolutePath)
                tmpFile.delete()
                onLog("[RE Scan] Completed analysis for $fileName")
                onReport(json)
            }.onFailure { err ->
                onLog("[RE Error] ${err.message}")
            }
        }
    }

    fun confirmInstallExe(
        name: String,
        stagedPath: String,
        prefix: String,
        box64Dynarec: Boolean,
        dxvkEnabled: Boolean,
        createShortcut: Boolean,
        launchNow: Boolean,
        gpuMode: String,
        audioEnabled: Boolean
    ) {
        scope.launch {
            runCatching {
                val cleanPrefix = prefix.trim().replace(Regex("[^a-zA-Z0-9_-]"), "").ifBlank { "default" }
                val src = File(stagedPath)
                if (!src.exists()) throw IllegalStateException("Staged file missing")
                val destDir = File(context.filesDir, "wine_prefixes/$cleanPrefix/drive_c/DeskBoxApps").apply { mkdirs() }
                val destFile = File(destDir, src.name)
                src.copyTo(destFile, overwrite = true)

                val entry = ExeAppEntry(
                    id = UUID.randomUUID().toString().take(8),
                    name = name.ifBlank { destFile.nameWithoutExtension },
                    exePath = destFile.absolutePath,
                    winePrefix = cleanPrefix,
                    box64Dynarec = box64Dynarec,
                    dxvkEnabled = dxvkEnabled
                )
                synchronized(exeApps) {
                    exeApps.add(0, entry)
                    exeDbFile.writeText(ExeAppEntry.listToJson(exeApps))
                }
                pushExeList()

                if (createShortcut) {
                    val rootfsDir = packageManager.getInstalledDesktopId()?.let { packageManager.getInstallDir(it) }
                    if (rootfsDir != null && rootfsDir.exists()) {
                        val deskDir = File(rootfsDir, "root/Desktop").apply { mkdirs() }
                        val safeName = entry.name.replace(Regex("[^a-zA-Z0-9_-]"), "_")
                        val shortcut = File(deskDir, "$safeName.desktop")
                        shortcut.writeText(
                            "[Desktop Entry]\nName=${entry.name}\nExec=/usr/local/bin/zx-run-exe \"${destFile.absolutePath}\"\nIcon=system-run\nType=Application\n"
                        )
                        shortcut.setExecutable(true, false)
                    }
                }

                // Auto-extract bundled Wine 11.23 on first .EXE install (keeps base storage tiny until needed!)
                if (!packageManager.isInstalled("wine-box64-exe") && packageManager.hasBundledAsset("wine-box64-exe")) {
                    onLog("[Wine] First .EXE setup: extracting bundled Wine 11.23 on-demand...")
                    packageManager.startDownload("wine-box64-exe")
                }

                onLog("[Wine] Installed ${entry.name} into prefix '$cleanPrefix'!")
                if (launchNow) {
                    launchExe(entry, gpuMode, audioEnabled)
                }
            }.onFailure { err ->
                onLog("[Wine Install Error] ${err.message}")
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
        // Resolve an installed desktop container cleanly if caller passed default
        val resolvedId = if (packageManager.isInstalled(containerId)) {
            containerId
        } else {
            packageManager.getInstalledDesktopId() ?: containerId
        }
        val rootfsDir = packageManager.getInstallDir(resolvedId)
        val installed = packageManager.isInstalled(resolvedId) && rootfsDir?.exists() == true

        // Stop any previous dangling process WITHOUT kicking user out of Desktop screen
        activeProcess?.let { runCatching { it.destroyForcibly() } }
        activeProcess = null
        onVncDisconnect()

        activeSessionName = "Kali NetHunter | XFCE4"
        isRunning = true
        acquireWakeLock()
        onSessionChanged(true, activeSessionName)

        onLog("========================================")
        onLog("[Boot] Entering Desktop: $activeSessionName")
        onLog("[Boot] Installed=$installed | Res=$resolution | GPU=$gpuMode | Box64=$box64Dynarec")

        scope.launch {
            onBootProgress(0.08f, "Cleaning previous display session...")
            killStaleLinuxProcesses(rootfsDir)
            waitPortClosed(5901, 1500L)

            onBootProgress(0.16f, "Checking offline Kali NetHunter files...")
            val prootBin = File(context.applicationInfo.nativeLibraryDir, "libproot.so")
            val sharedDir = File(Environment.getExternalStorageDirectory(), "DeskBox").apply { mkdirs() }
            val winePackDir = packageManager.getInstallDir("wine-box64-exe")?.takeIf { it.exists() }
            val dxvkDir = packageManager.getInstallDir("dxvk-vkd3d")?.takeIf { it.exists() }

            if (!installed || rootfsDir == null) {
                onBootProgress(0.0f, "Setup required (zx.tar.gz)")
                onLog("[Setup Needed] Kali NetHunter zx.tar.gz not extracted yet.")
                return@launch
            }
            if (!prootBin.exists()) {
                onBootProgress(0.0f, "Missing libproot.so")
                onLog("[Error] Bundled libproot.so not found in ${context.applicationInfo.nativeLibraryDir}")
                return@launch
            }

            val realRes = if (resolution.contains("x")) resolution else "1280x720"
            val sessionCmd = desktopCmd.ifBlank { "startxfce4" }

            onBootProgress(0.28f, "Configuring live DNS, Kali-Dark & glycin fix...")
            ensureLinuxNetworkFiles(rootfsDir)
            applyLinuxPolishConfigs(rootfsDir)

            if (audioEnabled) {
                audioBridge.start("127.0.0.1", 4712)
            } else {
                audioBridge.stop()
            }

            onBootProgress(0.45f, "Starting fast Xtigervnc display ($realRes)...")

            val hasKaliDark = File(rootfsDir, "usr/share/themes/Kali-Dark").exists()
            val gtkThemeEnv = if (hasKaliDark) "Kali-Dark" else "Adwaita:dark"

            val bootScript = buildString {
                append("rm -f /tmp/.X1-lock /tmp/.X11-unix/X1 /tmp/runtime-root/* 2>/dev/null || true; ")
                append("mkdir -p /tmp/.X11-unix /tmp/runtime-root /run/dbus /dev/shm /etc/profile.d; ")
                append("chmod 1777 /tmp /tmp/.X11-unix /dev/shm 2>/dev/null || true; ")
                append("chmod 700 /tmp/runtime-root 2>/dev/null || true; ")
                append("[ -s /etc/machine-id ] || dbus-uuidgen > /etc/machine-id 2>/dev/null || echo '0123456789abcdef0123456789abcdef' > /etc/machine-id; ")
                append("export XDG_RUNTIME_DIR=/tmp/runtime-root; ")
                append("export XDG_SESSION_TYPE=x11; ")
                append("export GLYCIN_DISABLE_SANDBOX=i-know-the-risks; ")
                append("export GSK_RENDERER=cairo; ")
                append("export GDK_BACKEND=x11; ")
                append("export DISABLE_AT_SPI=1; ")
                append("export NO_AT_BRIDGE=1; ")
                append("export QT_X11_NO_MITSHM=1; ")
                append("export GDK_CORE_DEVICE_EVENTS=1; ")
                append("export MOZ_DISABLE_CONTENT_SANDBOX=1; ")
                append("export MOZ_DISABLE_SOCKET_PROCESS_SANDBOX=1; ")
                append("export MOZ_DISABLE_RDD_SANDBOX=1; ")
                append("export MOZ_DISABLE_GMP_SANDBOX=1; ")
                append("export GTK_THEME=$gtkThemeEnv; ")
                append("export PULSE_SERVER=127.0.0.1; ")
                append("export LANG=C.UTF-8; ")
                append("export DISPLAY=:1; ")
                append("cat > /etc/profile.d/deskbox.sh << 'EOF'\n")
                append("export DISPLAY=:1\n")
                append("export XDG_RUNTIME_DIR=/tmp/runtime-root\n")
                append("export GLYCIN_DISABLE_SANDBOX=i-know-the-risks\n")
                append("export GSK_RENDERER=cairo\n")
                append("export GDK_BACKEND=x11\n")
                append("export DISABLE_AT_SPI=1\n")
                append("export QT_X11_NO_MITSHM=1\n")
                append("export NO_AT_BRIDGE=1\n")
                append("export MOZ_DISABLE_CONTENT_SANDBOX=1\n")
                append("export MOZ_DISABLE_SOCKET_PROCESS_SANDBOX=1\n")
                append("export MOZ_DISABLE_RDD_SANDBOX=1\n")
                append("export MOZ_DISABLE_GMP_SANDBOX=1\n")
                append("export GTK_THEME=$gtkThemeEnv\n")
                append("export PULSE_SERVER=127.0.0.1\n")
                append("export PATH=/opt/deskbox/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin\n")
                append("EOF\n")
                append("chmod +x /etc/profile.d/deskbox.sh 2>/dev/null || true; ")
                append("VNCBIN=\$(command -v Xtigervnc || command -v Xvnc || true); ")
                append("if [ -z \"\$VNCBIN\" ]; then ")
                append("  echo '[Error] Xtigervnc/Xvnc missing inside rootfs. Re-extract zx.tar.gz.'; ")
                append("  exit 127; ")
                append("fi; ")
                append("echo \"[ZX] Booting fast display \$VNCBIN :1 ($realRes)...\"; ")
                append("\$VNCBIN :1 -geometry $realRes -depth 24 -rfbport 5901 -SecurityTypes None -localhost=yes -nolisten tcp -pn -br -noreset -AlwaysShared & ")
                append("VNC_PID=\$!; ")
                append("for i in \$(seq 1 60); do ")
                append("  [ -S /tmp/.X11-unix/X1 ] && break; ")
                append("  kill -0 \$VNC_PID 2>/dev/null || break; ")
                append("  sleep 0.04; ")
                append("done; ")
                append("if [ ! -S /tmp/.X11-unix/X1 ]; then ")
                append("  echo '[ZX] Retrying Xtigervnc with minimal compatible flags...'; ")
                append("  rm -f /tmp/.X1-lock /tmp/.X11-unix/X1 2>/dev/null || true; ")
                append("  \$VNCBIN :1 -geometry $realRes -depth 24 -rfbport 5901 -SecurityTypes None -localhost=yes -nolisten tcp -noreset & ")
                append("  VNC_PID=\$!; ")
                append("  for i in \$(seq 1 60); do ")
                append("    [ -S /tmp/.X11-unix/X1 ] && break; ")
                append("    kill -0 \$VNC_PID 2>/dev/null || break; ")
                append("    sleep 0.05; ")
                append("  done; ")
                append("fi; ")
                append("if [ ! -S /tmp/.X11-unix/X1 ]; then ")
                append("  echo '[Error] Xtigervnc failed to open display :1 on port 5901.'; ")
                append("  exit 1; ")
                append("fi; ")
                append("command -v xsetroot >/dev/null 2>&1 && xsetroot -solid '#080D18' 2>/dev/null || true; ")
                append("command -v xrdb >/dev/null 2>&1 && printf 'Xft.dpi: 108\\nXft.antialias: 1\\nXft.hinting: 1\\n' | xrdb -merge 2>/dev/null || true; ")
                if (audioEnabled) {
                    append("(command -v pulseaudio >/dev/null 2>&1 && pulseaudio --start --exit-idle-time=-1 --disable-shm=true -n -F /root/.config/pulse/default.pa >/dev/null 2>&1 && echo '[Audio] PulseAudio started on 127.0.0.1:4712') & ")
                }
                append("echo \"[ZX] Launching Kali NetHunter session: $sessionCmd...\"; ")
                append("unset SESSION_MANAGER DBUS_SESSION_BUS_ADDRESS; ")
                append("if command -v dbus-run-session >/dev/null 2>&1; then ")
                append("  (dbus-run-session -- $sessionCmd || (xfwm4 & xfce4-panel & xfdesktop &)) & ")
                append("elif command -v dbus-launch >/dev/null 2>&1; then ")
                append("  (dbus-launch --exit-with-session $sessionCmd || (xfwm4 & xfce4-panel & xfdesktop &)) & ")
                append("else ")
                append("  ($sessionCmd || openbox || xterm) & ")
                append("fi; ")
                append("echo \"[ZX] Display ready (PID \$VNC_PID). Connecting...\"; ")
                append("wait \$VNC_PID")
            }

            val cmd = buildProotCommand(
                prootBin = prootBin.absolutePath,
                rootfsDir = rootfsDir.absolutePath,
                sharedDir = sharedDir.absolutePath,
                desktopCmd = bootScript,
                gpuMode = gpuMode,
                audioEnabled = audioEnabled,
                box64Dynarec = box64Dynarec,
                wineDir = winePackDir,
                dxvkDir = dxvkDir
            )
            onBootProgress(0.65f, "Booting PRoot + Kali NetHunter XFCE4...")
            onLog("[PRoot] Booting $resolvedId (offline local rootfs)...")
            // launchVncWatcher is now triggered cleanly once port 5901 was verified closed first!
            launchVncWatcher(5901)
            runManagedProcess(cmd, buildRuntimeEnv(rootfsDir, gpuMode, box64Dynarec, false))
        }
    }

    private fun applyLinuxPolishConfigs(rootfsDir: File) {
        runCatching {
            val hasKaliDark = File(rootfsDir, "usr/share/themes/Kali-Dark").exists()
            val hasFlatRemix = File(rootfsDir, "usr/share/icons/Flat-Remix-Blue-Dark/index.theme").exists()
            val hasKaliWm = File(rootfsDir, "usr/share/themes/Kali-Dark/xfwm4").exists()
            val gtkTheme = if (hasKaliDark) "Kali-Dark" else "Adwaita-dark"
            val iconTheme = if (hasFlatRemix) "Flat-Remix-Blue-Dark" else "Adwaita"
            val wmTheme = if (hasKaliWm) "Kali-Dark" else "Default"

            val gtkDir = File(rootfsDir, "root/.config/gtk-3.0").apply { mkdirs() }
            val gtkIni = "[Settings]\ngtk-theme-name=$gtkTheme\ngtk-icon-theme-name=$iconTheme\ngtk-application-prefer-dark-theme=1\ngtk-font-name=DejaVu Sans 10\n"
            val gtkFile = File(gtkDir, "settings.ini")
            if (!gtkFile.exists() || gtkFile.readText() != gtkIni) gtkFile.writeText(gtkIni)

            val xfconfDir = File(rootfsDir, "root/.config/xfce4/xfconf/xfce-perchannel-xml").apply { mkdirs() }
            val xsetXml = """<?xml version="1.0" encoding="UTF-8"?>
<channel name="xsettings" version="1.0">
  <property name="Net" type="empty">
    <property name="ThemeName" type="string" value="$gtkTheme"/>
    <property name="IconThemeName" type="string" value="$iconTheme"/>
  </property>
  <property name="Xft" type="empty">
    <property name="DPI" type="int" value="108"/>
    <property name="Antialias" type="int" value="1"/>
    <property name="Hinting" type="int" value="1"/>
    <property name="RGBA" type="string" value="rgb"/>
  </property>
</channel>
"""
            val xsetFile = File(xfconfDir, "xsettings.xml")
            if (!xsetFile.exists() || xsetFile.readText() != xsetXml) xsetFile.writeText(xsetXml)

            val xfwmXml = """<?xml version="1.0" encoding="UTF-8"?>
<channel name="xfwm4" version="1.0">
  <property name="general" type="empty">
    <property name="theme" type="string" value="$wmTheme"/>
    <property name="use_compositing" type="bool" value="false"/>
    <property name="shadow_under_popup" type="bool" value="false"/>
    <property name="shadow_under_dock" type="bool" value="false"/>
    <property name="title_font" type="string" value="DejaVu Sans Bold 9"/>
  </property>
</channel>
"""
            val xfwmFile = File(xfconfDir, "xfwm4.xml")
            if (!xfwmFile.exists() || xfwmFile.readText() != xfwmXml) xfwmFile.writeText(xfwmXml)

            // Ensure desktop wallpaper points to verified local PNG (avoids xfdesktop-ERROR on missing images)
            val wpRecord = File(rootfsDir, "etc/zx-wallpaper-path")
            val wpPath = if (wpRecord.exists()) wpRecord.readText().trim()
                         else "/usr/share/backgrounds/zx/kali-dark-default.png"
            val wpFileHost = File(rootfsDir, wpPath.removePrefix("/"))
            if (wpFileHost.exists()) {
                val deskXml = """<?xml version="1.0" encoding="UTF-8"?>
<channel name="xfce4-desktop" version="1.0">
  <property name="backdrop" type="empty">
    <property name="screen0" type="empty">
      <property name="monitorscreen" type="empty">
        <property name="workspace0" type="empty">
          <property name="color-style" type="int" value="0"/>
          <property name="image-style" type="int" value="5"/>
          <property name="last-image" type="string" value="$wpPath"/>
        </property>
      </property>
      <property name="monitorVNC-0" type="empty">
        <property name="workspace0" type="empty">
          <property name="color-style" type="int" value="0"/>
          <property name="image-style" type="int" value="5"/>
          <property name="last-image" type="string" value="$wpPath"/>
        </property>
      </property>
      <property name="monitor0" type="empty">
        <property name="workspace0" type="empty">
          <property name="color-style" type="int" value="0"/>
          <property name="image-style" type="int" value="5"/>
          <property name="last-image" type="string" value="$wpPath"/>
        </property>
      </property>
    </property>
  </property>
  <property name="desktop-icons" type="empty">
    <property name="style" type="int" value="2"/>
    <property name="icon-size" type="uint" value="44"/>
    <property name="single-click" type="bool" value="false"/>
  </property>
</channel>
"""
                val deskFile = File(xfconfDir, "xfce4-desktop.xml")
                if (!deskFile.exists() || deskFile.readText() != deskXml) deskFile.writeText(deskXml)
            }

            // Disable slow/failing background daemons for instant desktop startup
            val autoDir = File(rootfsDir, "root/.config/autostart").apply { mkdirs() }
            for (svc in listOf(
                "blueman", "xfce4-power-manager", "light-locker", "nm-applet",
                "gnome-keyring-pkcs11", "gnome-keyring-secrets", "gnome-keyring-ssh",
                "at-spi-dbus-bus", "print-applet", "pulseaudio", "xiccd"
            )) {
                val f = File(autoDir, "$svc.desktop")
                if (!f.exists()) f.writeText("[Desktop Entry]\nHidden=true\n")
            }

            val termDir = File(rootfsDir, "root/.config/xfce4/terminal").apply { mkdirs() }
            val termRc = "[Configuration]\nColorForeground=#e6edf7\nColorBackground=#080d18\nColorCursor=#38bdf8\nColorBackgroundVary=FALSE\nFontName=DejaVu Sans Mono 11\nMiscAlwaysShowTabs=FALSE\nMiscConfirmClose=FALSE\nScrollingLines=3000\n"
            val termFile = File(termDir, "terminalrc")
            if (!termFile.exists() || termFile.readText() != termRc) termFile.writeText(termRc)

            val pulseDir = File(rootfsDir, "root/.config/pulse").apply { mkdirs() }
            val pulsePa = "load-module module-null-sink sink_name=deskbox_sink sink_properties=device.description=ZX_Audio\n" +
                "set-default-sink deskbox_sink\n" +
                "load-module module-simple-protocol-tcp source=deskbox_sink.monitor rate=44100 format=s16le channels=2 record=true port=4712 listen=127.0.0.1\n" +
                "load-module module-native-protocol-tcp auth-anonymous=1 listen=127.0.0.1 port=4713\n"
            val pulseFile = File(pulseDir, "default.pa")
            if (!pulseFile.exists() || pulseFile.readText() != pulsePa) pulseFile.writeText(pulsePa)

            // CRITICAL PRoot Firefox Internet Fix: disable socket process sandbox, IPv6, HTTP/3 QUIC, and DoH TRR!
            val ffProf = File(rootfsDir, "root/.mozilla/firefox/zxdefault.default-esr").apply { mkdirs() }
            val ffUserJs = """user_pref("network.process.enabled", false);
user_pref("security.sandbox.socket.process.level", 0);
user_pref("security.sandbox.content.level", 0);
user_pref("security.sandbox.gpu.level", 0);
user_pref("network.dns.disableIPv6", true);
user_pref("network.trr.mode", 5);
user_pref("network.http.http3.enabled", false);
user_pref("network.proxy.type", 0);
user_pref("dom.ipc.processCount", 2);
user_pref("layers.acceleration.disabled", true);
user_pref("gfx.webrender.software", true);
user_pref("gfx.webrender.all", false);
user_pref("browser.tabs.warnOnClose", false);
user_pref("browser.shell.checkDefaultBrowser", false);
user_pref("browser.sessionstore.resume_from_crash", false);
user_pref("browser.startup.page", 1);
user_pref("browser.startup.homepage", "https://www.google.com");
user_pref("trailhead.firstrun.didSeeAboutWelcome", true);
user_pref("datareporting.policy.firstRunURL", "");
user_pref("datareporting.policy.dataSubmissionEnabled", false);
user_pref("browser.aboutwelcome.enabled", false);
user_pref("ui.systemUsesDarkTheme", 1);
user_pref("layout.css.prefers-color-scheme.content-override", 0);
user_pref("extensions.activeThemeID", "firefox-compact-dark@mozilla.org");
user_pref("media.cubeb.sandbox", false);
user_pref("media.autoplay.default", 0);
"""
            val ffUserFile = File(ffProf, "user.js")
            if (!ffUserFile.exists() || ffUserFile.readText() != ffUserJs) ffUserFile.writeText(ffUserJs)

            val ffRoot = File(rootfsDir, "root/.mozilla/firefox").apply { mkdirs() }
            val pIni = "[Profile0]\nName=zxdefault\nIsRelative=1\nPath=zxdefault.default-esr\nDefault=1\n\n[General]\nStartWithLastProfile=1\nVersion=2\n"
            val pIniFile = File(ffRoot, "profiles.ini")
            if (!pIniFile.exists() || pIniFile.readText() != pIni) pIniFile.writeText(pIni)

            val binDir = File(rootfsDir, "usr/local/bin").apply { mkdirs() }
            val browserScript = File(binDir, "zx-browser")
            browserScript.writeText(
                """#!/bin/sh
export DISPLAY="${'$'}{DISPLAY:-:1}"
export MOZ_DISABLE_CONTENT_SANDBOX=1
export MOZ_DISABLE_SOCKET_PROCESS_SANDBOX=1
export MOZ_DISABLE_RDD_SANDBOX=1
export MOZ_DISABLE_GMP_SANDBOX=1
export PULSE_SERVER=127.0.0.1
export XDG_RUNTIME_DIR=/tmp/runtime-root
if pgrep -f "firefox-esr" >/dev/null 2>&1; then
  command -v wmctrl >/dev/null 2>&1 && (wmctrl -x -a Navigator.firefox-esr || wmctrl -a Firefox || true)
  [ -n "${'$'}1" ] && exec firefox-esr --new-tab "${'$'}1"
  exit 0
fi
if command -v firefox-esr >/dev/null 2>&1; then exec firefox-esr "${'$'}@"
elif command -v falkon >/dev/null 2>&1; then exec falkon "${'$'}@"
elif command -v epiphany-browser >/dev/null 2>&1; then exec epiphany-browser "${'$'}@"
fi
"""
            )
            browserScript.setExecutable(true, false)
        }
    }

    private fun ensureLinuxNetworkFiles(rootfsDir: File? = null): Pair<File, File> {
        val dnsList = linkedSetOf<String>()
        runCatching {
            val cm = context.getSystemService(Context.CONNECTIVITY_SERVICE) as ConnectivityManager
            val active = cm.activeNetwork
            val props = active?.let { cm.getLinkProperties(it) }
            props?.dnsServers?.forEach { addr ->
                val host = addr.hostAddress
                // Prefer IPv4 DNS servers for instant PRoot lookup (avoid IPv6 stalls!)
                if (!host.isNullOrBlank() && !host.contains(":")) dnsList.add(host)
            }
        }
        // Reliable global fallbacks (works on Jio/Airtel/Vi/Wi-Fi/VPN)
        dnsList.addAll(listOf("8.8.8.8", "1.1.1.1", "9.9.9.9"))

        val resolv = File(context.filesDir, "etc_resolv.conf")
        runCatching {
            val text = buildString {
                append("options timeout:2 attempts:2 single-request-reopen\n")
                dnsList.forEach { append("nameserver $it\n") }
            }
            resolv.writeText(text)
        }
        val hosts = File(context.filesDir, "etc_hosts")
        runCatching {
            hosts.writeText("127.0.0.1 localhost\n::1 localhost ip6-localhost ip6-loopback\n")
        }
        if (rootfsDir != null && rootfsDir.exists()) {
            runCatching {
                File(rootfsDir, "etc/nsswitch.conf").writeText(
                    "hosts: files dns\nnetworks: files\npasswd: files\ngroup: files\nshadow: files\n"
                )
            }
        }
        return resolv to hosts
    }

    private fun launchVncWatcher(port: Int) {
        scope.launch {
            onBootProgress(0.82f, "Connecting HD desktop stream...")
            onLog("[Display] Connecting to real Linux display 127.0.0.1:$port...")
            for (i in 1..200) {
                if (!isRunning) return@launch
                val open = runCatching {
                    Socket().use { sock ->
                        sock.connect(InetSocketAddress("127.0.0.1", port), 180)
                        true
                    }
                }.getOrDefault(false)
                if (open) {
                    onBootProgress(1.0f, "Desktop Ready!")
                    onLog("[Display] Real Linux Desktop connected!")
                    onVncConnect("127.0.0.1", port)
                    return@launch
                }
                delay(150L)
            }
            onLog("[Display] Xvnc did not open port $port yet. Check logs or tap Retry Boot.")
        }
    }

    fun launchExe(entry: ExeAppEntry, gpuMode: String, audioEnabled: Boolean) {
        activeProcess?.let { runCatching { it.destroy() } }
        activeProcess = null
        onVncDisconnect()

        activeSessionName = "Wine | ${entry.name}.exe"
        isRunning = true
        acquireWakeLock()
        onSessionChanged(true, activeSessionName)

        scope.launch {
            val prootBin = File(context.applicationInfo.nativeLibraryDir, "libproot.so")
            val rootfsId = packageManager.getInstalledDesktopId()
            val rootfsDir = rootfsId?.let { packageManager.getInstallDir(it) }
            val winePackDir = packageManager.getInstallDir("wine-box64-exe")?.takeIf { it.exists() }
                ?: rootfsDir?.let { File(it, "opt/wine") }?.takeIf { it.exists() && !it.list().isNullOrEmpty() }
            val hasWine = (packageManager.isInstalled("wine-box64-exe") || winePackDir != null) && winePackDir?.exists() == true
            val sharedDir = File(Environment.getExternalStorageDirectory(), "DeskBox").apply { mkdirs() }
            val dxvkDir = packageManager.getInstallDir("dxvk-vkd3d")?.takeIf { it.exists() }
                ?: rootfsDir?.let { File(it, "opt/dxvk") }?.takeIf { it.exists() }

            if (hasWine && prootBin.exists() && rootfsDir != null && rootfsDir.exists()) {
                val wineEntry = findWineBinary(winePackDir!!)
                val exeLaunch = buildString {
                    append("rm -f /tmp/.X1-lock /tmp/.X11-unix/X1 2>/dev/null || true; ")
                    append("mkdir -p /tmp/.X11-unix /tmp/runtime-root /dev/shm; ")
                    append("chmod 1777 /tmp /tmp/.X11-unix /dev/shm 2>/dev/null || true; ")
                    append("export DISPLAY=:1; export WINEPREFIX=/root/.wine; ")
                    append("VNCBIN=\$(command -v Xtigervnc || command -v Xvnc || true); ")
                    append("if [ -n \"\$VNCBIN\" ]; then \$VNCBIN :1 -geometry 1280x720 -depth 24 -rfbport 5901 -SecurityTypes None -localhost=yes -nolisten tcp -pn & VNC_PID=\$!; sleep 1.2; fi; ")
                    append("command -v xsetroot >/dev/null 2>&1 && xsetroot -solid '#10244a' 2>/dev/null || true; ")
                    append("command -v openbox >/dev/null 2>&1 && openbox & ")
                    append("/opt/deskbox/bin/libbox64.so \"$wineEntry\" \"${entry.exePath}\" ${entry.args} & ")
                    append("[ -n \"\${VNC_PID:-}\" ] && wait \$VNC_PID || wait")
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
                onLog("[Setup Needed] Install a Desktop OS pack + Wine + Box64 pack in Tools tab to run .exe apps.")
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
            val rootfsDir = packageManager.getInstalledDesktopId()?.let { packageManager.getInstallDir(it) }
            val winePackDir = packageManager.getInstallDir("wine-box64-exe")?.takeIf { it.exists() }
            val dxvkDir = packageManager.getInstallDir("dxvk-vkd3d")?.takeIf { it.exists() }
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
                        box64Dynarec = true,
                        wineDir = winePackDir,
                        dxvkDir = dxvkDir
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
        audioBridge.stop()
        onVncDisconnect()
        activeProcess?.let { proc ->
            runCatching { proc.destroyForcibly() }
            activeProcess = null
        }
        val activeRootfs = packageManager.getInstalledDesktopId()?.let { packageManager.getInstallDir(it) }
        killStaleLinuxProcesses(activeRootfs)
        releaseWakeLock()
        if (isRunning) {
            onLog("[Runtime] Cleanly stopped session: $activeSessionName")
        }
        isRunning = false
        activeSessionName = ""
        onSessionChanged(false, "")
    }

    private fun killStaleLinuxProcesses(rootfsDir: File?) {
        runCatching {
            val killCmd = "pkill -9 -f '[X]tigervnc|[X]vnc|[x]fce4-session|[x]fdesktop|[x]fce4-panel|[x]fwm4|[x]fsettingsd|[d]bus-daemon|[p]ulseaudio|[l]ibproot.so' 2>/dev/null || true"
            ProcessBuilder("/system/bin/sh", "-c", killCmd)
                .redirectErrorStream(true)
                .start()
                .waitFor()
        }
        if (rootfsDir != null) {
            runCatching { File(rootfsDir, "tmp/.X1-lock").delete() }
            runCatching { File(rootfsDir, "tmp/.X11-unix/X1").delete() }
            runCatching { File(rootfsDir, "tmp/.X11-unix/X0").delete() }
        }
    }

    private fun waitPortClosed(port: Int, maxWaitMs: Long) {
        val deadline = System.currentTimeMillis() + maxWaitMs
        while (System.currentTimeMillis() < deadline) {
            val stillOpen = runCatching {
                Socket().use { s ->
                    s.connect(InetSocketAddress("127.0.0.1", port), 120)
                    true
                }
            }.getOrDefault(false)
            if (!stillOpen) return
            Thread.sleep(100L)
        }
    }

    private fun acquireWakeLock() {
        runCatching {
            if (wakeLock == null) {
                val pm = context.getSystemService(Context.POWER_SERVICE) as? AndroidPowerManager
                wakeLock = pm?.newWakeLock(AndroidPowerManager.PARTIAL_WAKE_LOCK, "ZXDesktop::Session")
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
        val shmDir = File(context.cacheDir, "shm").apply { mkdirs() }.absolutePath
        val (resolvFile, hostsFile) = ensureLinuxNetworkFiles()
        val envInit = buildString {
            append("export HOME=/root; ")
            append("export DISPLAY=:1; ")
            append("export LANG=C.UTF-8; ")
            append("export GLYCIN_DISABLE_SANDBOX=i-know-the-risks; ")
            append("export GSK_RENDERER=cairo; ")
            append("export GDK_BACKEND=x11; ")
            append("export DISABLE_AT_SPI=1; ")
            append("export QT_X11_NO_MITSHM=1; ")
            append("export NO_AT_BRIDGE=1; ")
            append("export MOZ_DISABLE_CONTENT_SANDBOX=1; ")
            append("export XDG_RUNTIME_DIR=/tmp/runtime-root; ")
            append("export PATH=/opt/deskbox/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin; ")
            append("export BOX64_DYNAREC=${if (box64Dynarec) "1" else "0"}; ")
            append("export BOX64_NOBANNER=1; ")
            if (gpuMode.contains("Turnip", ignoreCase = true)) {
                append("export MESA_LOADER_DRIVER_OVERRIDE=zink; export TU_DEBUG=noconform; ")
            } else if (gpuMode.contains("VirGL", ignoreCase = true)) {
                // Only enable virpipe if a live VirGL socket exists; otherwise keep stable Mesa llvmpipe (prevents Mali-G68 crashes!)
                append("if [ -S /tmp/.virgl_test ]; then export GALLIUM_DRIVER=virpipe; export MESA_GL_VERSION_OVERRIDE=4.0; fi; ")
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
            "-b", "$shmDir:/dev/shm",
            "-b", "${resolvFile.absolutePath}:/etc/resolv.conf",
            "-b", "${hostsFile.absolutePath}:/etc/hosts",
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
            onLog("[Runtime] PRoot exited (code $exitCode). Tap Retry Boot or Exit.")
        }.onFailure { err ->
            if (isRunning) {
                onLog("[Runtime Error] ${err.message}")
            }
        }.also {
            activeProcess = null
            releaseWakeLock()
            onVncDisconnect()
            // IMPORTANT: Do NOT auto-close sessionRunning back to Home UI!
            // Keep user inside the Landscape Desktop screen so they see exact logs / Retry Boot button!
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
