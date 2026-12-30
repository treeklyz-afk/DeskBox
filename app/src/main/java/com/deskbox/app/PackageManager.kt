package com.deskbox.app

import android.content.Context
import android.os.Environment
import android.os.PowerManager as AndroidPowerManager
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import okhttp3.OkHttpClient
import okhttp3.Request
import org.apache.commons.compress.archivers.tar.TarArchiveInputStream
import org.apache.commons.compress.compressors.gzip.GzipCompressorInputStream
import org.apache.commons.compress.compressors.xz.XZCompressorInputStream
import org.json.JSONArray
import org.json.JSONObject
import java.io.BufferedInputStream
import java.io.File
import java.io.FileInputStream
import java.io.FileOutputStream
import java.io.FilterInputStream
import java.security.MessageDigest
import java.util.concurrent.ConcurrentHashMap
import java.util.concurrent.TimeUnit

class PackageManager(
    private val context: Context,
    private val onLog: (String) -> Unit,
    private val onPackagesUpdated: (List<PackageItem>) -> Unit
) {
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
    private val client = OkHttpClient.Builder()
        .connectTimeout(25, TimeUnit.SECONDS)
        .readTimeout(45, TimeUnit.SECONDS)
        .writeTimeout(45, TimeUnit.SECONDS)
        .retryOnConnectionFailure(true)
        .followRedirects(true)
        .followSslRedirects(true)
        .build()

    private val packages = mutableListOf<PackageItem>()
    private val activeJobs = ConcurrentHashMap<String, Job>()
    private val lock = Any()
    private val installedDbInternal = File(context.filesDir, "installed_packs.json")

    companion object {
        const val RELEASE_MANIFEST_URL =
            "https://github.com/treeklyz-afk/DeskBox/releases/download/ubuntu-lite-v1/packages-manifest.json"
        const val FALLBACK_MANIFEST_URL =
            "https://raw.githubusercontent.com/treeklyz-afk/DeskBox/main/manifests/packages-manifest.json"
        private const val MAX_RETRIES = 3
        private val LOCAL_ZX_NAMES = listOf(
            "zx-ubuntu-lite.tar.gz", "zx.tar.gz", "zx.tar", "zx.tar.xz", "zx.tgz", "zx.txz",
            "zx-lite.tar.gz", "zx-ubuntu.tar.gz"
        )
    }

    /**
     * Phone shared storage cache (/sdcard/DeskBox/Packs) so downloaded packs survive
     * offline restarts and even app reinstalls without re-downloading!
     */
    private fun getSharedPacksDir(): File? {
        return runCatching {
            val dir = File(Environment.getExternalStorageDirectory(), "DeskBox/Packs")
            if (dir.exists() || dir.mkdirs()) {
                if (dir.canWrite()) dir else null
            } else null
        }.getOrNull()
    }

    private fun getAutoDetectDirs(): List<File> {
        val sd = runCatching { Environment.getExternalStorageDirectory() }.getOrNull()
        val list = mutableListOf<File>()
        if (sd != null) {
            list.add(File(sd, "DeskBox/Packs"))
            list.add(File(sd, "DeskBox"))
            list.add(File(sd, "Download"))
        }
        list.add(File(context.filesDir, "downloads"))
        return list
    }

    private fun getArchiveFileForRead(pkg: PackageItem): File? {
        val ext = if (pkg.archiveType.isNotBlank()) pkg.archiveType else "tar.gz"
        val shared = getSharedPacksDir()?.let { File(it, "${pkg.id}.$ext") }
        if (shared != null && shared.exists() && shared.length() > 1024L * 100L) return shared
        val internal = File(File(context.filesDir, "downloads"), "${pkg.id}.$ext")
        if (internal.exists() && internal.length() > 1024L * 100L) return internal

        // Auto-detect user-downloaded zx.tar / zx-ubuntu-lite.tar.gz / zx-apps.tar.gz
        if (pkg.id == "zx-apps-pack") {
            val minBytes = 5L * 1024L * 1024L
            for (dir in getAutoDetectDirs()) {
                if (!dir.exists() || !dir.isDirectory) continue
                for (name in listOf("zx-apps.tar.gz", "zx-apps.tar", "zx-apps.tar.xz")) {
                    val candidate = File(dir, name)
                    if (candidate.exists() && candidate.isFile && candidate.canRead() && candidate.length() >= minBytes) {
                        return candidate
                    }
                }
            }
            return null
        }

        if (pkg.category == "desktop" || pkg.id == "zx-ubuntu-lite") {
            val minBytes = 5L * 1024L * 1024L
            for (dir in getAutoDetectDirs()) {
                if (!dir.exists() || !dir.isDirectory) continue
                for (name in LOCAL_ZX_NAMES) {
                    val candidate = File(dir, name)
                    if (candidate.exists() && candidate.isFile && candidate.canRead() && candidate.length() >= minBytes) {
                        return candidate
                    }
                }
            }
        }
        return null
    }

    private fun isLocalDropInArchive(file: File): Boolean {
        val lower = file.name.lowercase()
        val parent = file.parentFile?.name?.lowercase() ?: ""
        return lower.startsWith("zx.") || parent == "download"
    }

    private fun getPartFileForWrite(pkg: PackageItem): File {
        val base = getSharedPacksDir() ?: File(context.filesDir, "downloads").apply { mkdirs() }
        return File(base, "${pkg.id}.part")
    }

    private fun getFinalArchiveTarget(pkg: PackageItem): File {
        val ext = if (pkg.archiveType.isNotBlank()) pkg.archiveType else "tar.gz"
        val base = getSharedPacksDir() ?: File(context.filesDir, "downloads").apply { mkdirs() }
        return File(base, "${pkg.id}.$ext")
    }

    private fun readPersistedInstalledIds(): MutableSet<String> {
        val set = mutableSetOf<String>()
        if (installedDbInternal.exists()) {
            runCatching {
                val arr = JSONArray(installedDbInternal.readText())
                for (i in 0 until arr.length()) set.add(arr.getString(i))
            }
        }
        return set
    }

    private fun savePersistedInstalledIds() {
        runCatching {
            val arr = JSONArray()
            synchronized(lock) {
                packages.filter { it.status == PackageItem.STATUS_INSTALLED }.forEach { arr.put(it.id) }
            }
            installedDbInternal.writeText(arr.toString())
            // Mirror record to shared phone storage so user sees installed status even offline
            getSharedPacksDir()?.let { dir ->
                runCatching { File(dir, "installed_packs.json").writeText(arr.toString()) }
            }
        }
    }

    private fun markerNameFor(id: String): String =
        if (id == "zx-apps-pack") ".zx_apps_installed" else ".deskbox_installed"

    private fun isTrulyInstalledOnDisk(
        id: String,
        installDir: File,
        persisted: Set<String>,
        expectedVersion: String = ""
    ): Boolean {
        val marker = File(installDir, markerNameFor(id))
        if (marker.exists() && installDir.exists()) {
            if (id == "zx-ubuntu-lite" && expectedVersion.isNotBlank()) {
                val installedVer = runCatching { marker.readText().trim() }.getOrDefault("")
                if (installedVer.isNotBlank() && installedVer != expectedVersion && installedVer != "verified") {
                    return false
                }
            }
            return true
        }
        if (id == "zx-apps-pack") return false
        if (persisted.contains(id) && installDir.exists()) {
            val children = installDir.list()
            if (children != null && children.isNotEmpty()) {
                runCatching { marker.writeText(expectedVersion.ifBlank { "verified" }) }
                return true
            }
        }
        return false
    }

    fun loadBundledManifest() {
        val raw = runCatching {
            context.assets.open("packages-manifest.json").bufferedReader().use { it.readText() }
        }.getOrNull() ?: return
        parseAndApplyManifest(raw, "offline")
    }

    fun refreshRemoteManifest() {
        scope.launch {
            onLog("[Packages] Checking Ubuntu 24.04 Lite manifest (offline OK if installed)...")
            val urls = listOf(RELEASE_MANIFEST_URL, FALLBACK_MANIFEST_URL)
            for (url in urls) {
                val ok = runCatching {
                    val req = Request.Builder().url(url).build()
                    client.newCall(req).execute().use { resp ->
                        if (!resp.isSuccessful) return@runCatching false
                        val body = resp.body?.string() ?: return@runCatching false
                        runCatching { File(context.filesDir, "cached_manifest.json").writeText(body) }
                        val label = if (url == RELEASE_MANIFEST_URL) "ubuntu-lite-v1" else "github"
                        parseAndApplyManifest(body, label)
                        true
                    }
                }.getOrDefault(false)
                if (ok) return@launch
            }
            // Offline fallback: use cached manifest if newer than bundled asset
            val cached = File(context.filesDir, "cached_manifest.json")
            if (cached.exists()) {
                parseAndApplyManifest(cached.readText(), "offline cache")
            } else {
                onLog("[Packages] Offline mode active (using saved local packs)")
            }
        }
    }

    /**
     * Re-scans /sdcard/DeskBox/Packs, /sdcard/DeskBox, and /sdcard/Download for
     * locally downloaded zx.tar / zx.tar.gz / zx.tar.xz whenever storage permission is ready.
     */
    fun rescanLocalArchives() {
        var changed = false
        synchronized(lock) {
            for (item in packages) {
                if (item.status == PackageItem.STATUS_INSTALLED || activeJobs.containsKey(item.id)) continue
                val found = getArchiveFileForRead(item)
                if (found != null) {
                    val mb = found.length() / (1024L * 1024L)
                    val newMsg = "Found ${found.name} (${mb} MB) - tap Extract (0 MB data)"
                    if (item.status != PackageItem.STATUS_PAUSED || item.errorMsg != newMsg) {
                        item.status = PackageItem.STATUS_PAUSED
                        item.downloadedBytes = found.length()
                        item.totalBytes = found.length()
                        item.progress = 0.99f
                        item.errorMsg = newMsg
                        changed = true
                        onLog("[Auto-Detect] Found local ${found.name} at ${found.absolutePath}")
                    }
                }
            }
        }
        if (changed) notifyUpdate()
    }

    private fun parseAndApplyManifest(rawJson: String, source: String) {
        val root = runCatching { JSONObject(rawJson) }.getOrNull() ?: return
        val arr = root.optJSONArray("packages") ?: return
        val persisted = readPersistedInstalledIds()
        val parsed = mutableListOf<PackageItem>()

        for (i in 0 until arr.length()) {
            val o = arr.getJSONObject(i)
            val id = o.optString("id")
            val subdir = o.optString("install_subdir")
            val ver = o.optString("version")
            val installDir = File(context.filesDir, subdir)
            val active = activeJobs.containsKey(id)

            // Keep live progress if a download/extraction is actively running right now
            val existing = synchronized(lock) { packages.find { it.id == id } }
            if (active && existing != null) {
                parsed.add(existing.copy())
                continue
            }

            val installed = isTrulyInstalledOnDisk(id, installDir, persisted, ver)
            val item = PackageItem(
                id = id,
                name = o.optString("name"),
                category = o.optString("category"),
                description = o.optString("description"),
                version = ver,
                sizeMb = o.optInt("size_mb", 0),
                archiveType = o.optString("archive_type", "tar.gz"),
                sha256 = o.optString("sha256", ""),
                url = o.optString("url"),
                recommended = o.optBoolean("recommended", false),
                installSubdir = subdir,
                desktopCmd = o.optString("desktop_cmd", ""),
                status = if (installed) PackageItem.STATUS_INSTALLED else PackageItem.STATUS_AVAILABLE,
                progress = if (installed) 1f else 0f
            )

            if (!installed) {
                // Auto-detect full archive already saved on phone storage!
                val cachedArchive = getArchiveFileForRead(item)
                if (cachedArchive != null) {
                    val mb = cachedArchive.length() / (1024L * 1024L)
                    item.status = PackageItem.STATUS_PAUSED
                    item.downloadedBytes = cachedArchive.length()
                    item.totalBytes = cachedArchive.length()
                    item.progress = 0.99f
                    item.errorMsg = "Found ${cachedArchive.name} (${mb} MB) - tap Extract (0 MB data)"
                    onLog("[Auto-Detect] Found local ${cachedArchive.name} (${mb} MB) at ${cachedArchive.absolutePath}")
                } else {
                    val partFile = getPartFileForWrite(item)
                    if (partFile.exists() && partFile.length() > 0L) {
                        item.status = PackageItem.STATUS_PAUSED
                        item.downloadedBytes = partFile.length()
                        val estTotal = item.sizeMb.toLong() * 1024L * 1024L
                        if (estTotal > 0L) {
                            item.progress = (partFile.length().toFloat() / estTotal).coerceIn(0f, 0.99f)
                            item.totalBytes = estTotal
                        }
                    }
                }
            }
            parsed.add(item)
        }
        synchronized(lock) {
            packages.clear()
            packages.addAll(parsed)
        }
        savePersistedInstalledIds()
        onLog("[Packages] Loaded ${parsed.size} packs ($source)")
        notifyUpdate()
    }

    fun getSnapshot(): List<PackageItem> = synchronized(lock) { packages.map { it.copy() } }

    fun isInstalled(id: String): Boolean = synchronized(lock) {
        val pkg = packages.find { it.id == id } ?: return false
        if (pkg.status == PackageItem.STATUS_INSTALLED) return true
        val dir = File(context.filesDir, pkg.installSubdir)
        File(dir, markerNameFor(id)).exists()
    }

    fun getInstalledDesktopId(): String? = synchronized(lock) {
        val installed = packages.filter {
            it.id != "zx-apps-pack" && it.category == "desktop" &&
                (it.status == PackageItem.STATUS_INSTALLED ||
                    File(context.filesDir, "${it.installSubdir}/.deskbox_installed").exists())
        }
        installed.firstOrNull { it.id == "zx-ubuntu-lite" }?.id
            ?: installed.firstOrNull()?.id
    }

    fun getInstallDir(id: String): File? = synchronized(lock) {
        val pkg = packages.find { it.id == id } ?: return null
        File(context.filesDir, pkg.installSubdir)
    }

    fun downloadAllTools(desktopId: String, isAdreno: Boolean) {
        val orderedIds = synchronized(lock) {
            if (packages.any { it.id == "zx-ubuntu-lite" }) {
                listOf("zx-ubuntu-lite")
            } else {
                listOf(desktopId)
            }
        }
        scope.launch {
            onLog("[Setup] Starting full desktop resource setup...")
            for (id in orderedIds) {
                if (isInstalled(id)) {
                    onLog("[Setup] Already installed locally: $id (skipping download)")
                    continue
                }
                startDownload(id)
                while (activeJobs.containsKey(id)) {
                    delay(300L)
                }
                if (!isInstalled(id)) {
                    val status = synchronized(lock) { packages.find { it.id == id }?.status }
                    if (status == PackageItem.STATUS_PAUSED) {
                        onLog("[Setup] Queue paused at $id")
                        return@launch
                    }
                    onLog("[Setup] Continuing after issue on $id")
                }
            }
            savePersistedInstalledIds()
            onLog("[Setup] All resources ready offline on phone storage!")
        }
    }

    private fun getBundledAssetName(id: String): String? {
        val candidate = when (id) {
            "zx-ubuntu-lite" -> "zx_ubuntu_lite.bin"
            "wine-box64-exe" -> "wine.tar.xz"
            else -> return null
        }
        return runCatching {
            val assets = context.assets.list("") ?: return null
            if (assets.contains(candidate)) candidate else null
        }.getOrNull()
    }

    fun hasBundledAsset(id: String): Boolean = getBundledAssetName(id) != null

    /**
     * Automatically starts fast zero-copy extraction of the bundled Ubuntu 24.04 Lite rootfs
     * on first app launch so users go straight into the Desktop with 0 MB downloaded!
     */
    fun autoExtractBundledDesktopIfNeeded() {
        val id = "zx-ubuntu-lite"
        if (isInstalled(id) || activeJobs.containsKey(id)) return
        if (hasBundledAsset(id)) {
            onLog("[Bundled] Found zx_ubuntu_lite.bin inside APK - extracting straight to storage (0 MB data)!")
            startDownload(id)
        }
    }

    fun startDownload(id: String) {
        val pkg = synchronized(lock) { packages.find { it.id == id }?.copy() } ?: return
        if (activeJobs.containsKey(id)) return

        val job = scope.launch {
            val installDir = File(context.filesDir, pkg.installSubdir)
            val pm = context.getSystemService(Context.POWER_SERVICE) as? AndroidPowerManager
            val wakeLock = runCatching {
                pm?.newWakeLock(AndroidPowerManager.PARTIAL_WAKE_LOCK, "ZXDesktop::Download_$id")
            }.getOrNull()
            runCatching { wakeLock?.acquire(20 * 60 * 1000L) }

            try {
                // 0. FASTEST PATH: Stream straight from bundled APK asset (zero extra disk copy, 0 MB download!)
                val bundledAsset = getBundledAssetName(id)
                if (bundledAsset != null) {
                    val estSize = runCatching {
                        context.assets.openFd(bundledAsset).length
                    }.getOrDefault(pkg.sizeMb.toLong() * 1024L * 1024L).coerceAtLeast(1L)
                    updatePkg(id) {
                        it.status = PackageItem.STATUS_EXTRACTING
                        it.progress = 0.03f
                        it.speedMbps = 0f
                        it.downloadedBytes = 0L
                        it.totalBytes = estSize
                        it.errorMsg = "Extracting bundled $bundledAsset..."
                    }
                    onLog("[Bundled] Streaming $bundledAsset (${estSize / (1024 * 1024)} MB) directly from APK...")
                    if (installDir.exists()) installDir.deleteRecursively()
                    context.assets.open(bundledAsset).use { assetStream ->
                        extractTarStreamWithProgress(assetStream, installDir, estSize) { readBytes, filesCount ->
                            val frac = (readBytes.toFloat() / estSize.toFloat()).coerceIn(0f, 0.99f)
                            updatePkg(id) {
                                it.status = PackageItem.STATUS_EXTRACTING
                                it.progress = frac
                                it.downloadedBytes = readBytes
                                it.totalBytes = estSize
                                it.errorMsg = "Installing offline ($filesCount files)"
                            }
                        }
                    }
                    File(installDir, ".deskbox_installed").writeText(pkg.version)
                    updatePkg(id) {
                        it.status = PackageItem.STATUS_INSTALLED
                        it.progress = 1f
                        it.speedMbps = 0f
                        it.errorMsg = ""
                    }
                    savePersistedInstalledIds()
                    onLog("[Bundled] Installed ${pkg.name} directly from APK! Ready offline!")
                    return@launch
                }

                // 1. Auto-detect if zx.tar / zx.tar.gz / zx.tar.xz is already stored on phone for OFFLINE install!
                var archiveFile = getArchiveFileForRead(pkg)
                val isDropIn = archiveFile != null && isLocalDropInArchive(archiveFile)
                if (archiveFile != null) {
                    onLog("[Auto-Detect] Found local ${archiveFile.name} at ${archiveFile.absolutePath} (0 MB data!)")
                } else {
                    val partFile = getPartFileForWrite(pkg)
                    var downloadedOk = false
                    var lastError: Exception? = null
                    for (attempt in 1..MAX_RETRIES) {
                        try {
                            updatePkg(id) {
                                it.status = PackageItem.STATUS_DOWNLOADING
                                it.errorMsg = ""
                            }
                            downloadWithResume(pkg, partFile, attempt)
                            downloadedOk = true
                            break
                        } catch (ce: CancellationException) {
                            throw ce
                        } catch (e: Exception) {
                            lastError = e
                            onLog("[Download] Retry $attempt/$MAX_RETRIES for ${pkg.id}: ${e.message}")
                            if (attempt < MAX_RETRIES) delay(1500L * attempt)
                        }
                    }
                    if (!downloadedOk) {
                        throw lastError ?: IllegalStateException("Download failed")
                    }
                    // Save finished archive permanently in /sdcard/DeskBox/Packs/ (so offline reinstall works!)
                    val finalTarget = getFinalArchiveTarget(pkg)
                    if (finalTarget.exists()) finalTarget.delete()
                    if (!partFile.renameTo(finalTarget)) {
                        partFile.copyTo(finalTarget, overwrite = true)
                        partFile.delete()
                    }
                    archiveFile = finalTarget
                    onLog("[Storage] Saved permanently at ${archiveFile.absolutePath}")
                }

                // 2. SHA-256 verification (skip deleting manually placed local zx.tar drop-ins!)
                if (!isDropIn && pkg.sha256.isNotBlank()) {
                    updatePkg(id) {
                        it.status = PackageItem.STATUS_EXTRACTING
                        it.progress = 0.02f
                        it.speedMbps = 0f
                        it.errorMsg = "Verifying checksum..."
                    }
                    onLog("[Verify] Checking SHA-256 for ${pkg.id}...")
                    val actual = sha256Hex(archiveFile)
                    if (!actual.equals(pkg.sha256.trim(), ignoreCase = true)) {
                        archiveFile.delete()
                        throw IllegalStateException("Checksum mismatch! Tap Retry.")
                    }
                } else if (isDropIn) {
                    onLog("[Auto-Detect] Using local ${archiveFile.name} directly (skipping online checksum).")
                }

                // 3. Extract with live MB + file count progress & hardlink support
                val archiveSize = archiveFile.length().coerceAtLeast(1L)
                updatePkg(id) {
                    it.status = PackageItem.STATUS_EXTRACTING
                    it.progress = 0.05f
                    it.speedMbps = 0f
                    it.downloadedBytes = 0L
                    it.totalBytes = archiveSize
                    it.errorMsg = "Extracting..."
                }
                onLog("[Extract] Unpacking ${pkg.id} (${archiveSize / (1024 * 1024)} MB)...")

                if (id != "zx-apps-pack" && installDir.exists()) installDir.deleteRecursively()
                installDir.mkdirs()
                extractTarArchiveWithProgress(archiveFile, installDir, pkg.archiveType, archiveSize) { readBytes, filesCount ->
                    val frac = (readBytes.toFloat() / archiveSize.toFloat()).coerceIn(0f, 0.99f)
                    updatePkg(id) {
                        it.status = PackageItem.STATUS_EXTRACTING
                        it.progress = frac
                        it.downloadedBytes = readBytes
                        it.totalBytes = archiveSize
                        it.errorMsg = "Extracting ($filesCount files)"
                    }
                }

                File(installDir, markerNameFor(id)).writeText(pkg.version)
                // Keep archiveFile saved in /sdcard/DeskBox/Packs/ for permanent offline re-install!

                updatePkg(id) {
                    it.status = PackageItem.STATUS_INSTALLED
                    it.progress = 1f
                    it.speedMbps = 0f
                    it.errorMsg = ""
                }
                savePersistedInstalledIds()
                onLog("[Packages] Installed ${pkg.name}! Stored for offline use.")
            } catch (_: CancellationException) {
                updatePkg(id) {
                    it.status = PackageItem.STATUS_PAUSED
                    it.speedMbps = 0f
                    it.errorMsg = ""
                }
                onLog("[Download] Paused ${pkg.name}")
            } catch (e: Exception) {
                updatePkg(id) {
                    it.status = PackageItem.STATUS_ERROR
                    it.speedMbps = 0f
                    it.errorMsg = (e.message ?: "Download failed").take(96)
                }
                onLog("[Error] ${pkg.name}: ${e.message}")
            } finally {
                runCatching { if (wakeLock?.isHeld == true) wakeLock.release() }
                activeJobs.remove(id)
                notifyUpdate()
            }
        }
        activeJobs[id] = job
    }

    private fun downloadWithResume(pkg: PackageItem, partFile: File, attempt: Int) {
        val existingBytes = if (partFile.exists()) partFile.length() else 0L
        val reqBuilder = Request.Builder()
            .url(pkg.url)
            .header("Accept-Encoding", "identity")
        if (existingBytes > 0L) {
            reqBuilder.header("Range", "bytes=$existingBytes-")
        }
        onLog("[Download] ${pkg.name} (attempt $attempt, resume=${existingBytes / 1024} KB)")

        client.newCall(reqBuilder.build()).execute().use { resp ->
            if (resp.code == 416 && existingBytes > 0L) {
                partFile.delete()
                throw IllegalStateException("Range reset, retrying cleanly")
            }
            if (!resp.isSuccessful && resp.code != 206) {
                throw IllegalStateException("HTTP ${resp.code}: ${resp.message}")
            }

            val body = resp.body ?: throw IllegalStateException("Empty response body")
            val append = (resp.code == 206 && existingBytes > 0L)
            val contentLen = body.contentLength()
            val totalBytes = if (contentLen > 0) {
                if (append) existingBytes + contentLen else contentLen
            } else {
                pkg.sizeMb.toLong() * 1024L * 1024L
            }

            var written = if (append) existingBytes else 0L
            var lastTick = System.currentTimeMillis()
            var bytesSinceTick = 0L

            body.byteStream().use { input ->
                FileOutputStream(partFile, append).use { out ->
                    val buf = ByteArray(128 * 1024)
                    while (true) {
                        val read = input.read(buf)
                        if (read == -1) break
                        out.write(buf, 0, read)
                        written += read
                        bytesSinceTick += read
                        val now = System.currentTimeMillis()
                        val dt = now - lastTick
                        if (dt >= 350L) {
                            val rawSpeed = (bytesSinceTick / (1024f * 1024f)) / (dt / 1000f)
                            val safeSpeed = if (rawSpeed.isFinite()) rawSpeed.coerceAtLeast(0f) else 0f
                            val rawProg = if (totalBytes > 0L) written.toFloat() / totalBytes.toFloat() else 0f
                            val safeProg = if (rawProg.isFinite()) rawProg.coerceIn(0f, 0.99f) else 0f
                            updatePkg(pkg.id) {
                                it.progress = safeProg
                                it.speedMbps = safeSpeed
                                it.downloadedBytes = written
                                it.totalBytes = totalBytes
                            }
                            lastTick = now
                            bytesSinceTick = 0L
                        }
                    }
                    out.flush()
                }
            }
            updatePkg(pkg.id) {
                it.progress = 1f
                it.downloadedBytes = written
                it.totalBytes = maxOf(totalBytes, written)
            }
        }
    }

    fun pauseDownload(id: String) {
        activeJobs[id]?.cancel()
    }

    fun uninstallPackage(id: String) {
        activeJobs[id]?.cancel()
        val pkg = synchronized(lock) { packages.find { it.id == id } } ?: return
        scope.launch {
            runCatching {
                if (id == "zx-apps-pack") {
                    File(context.filesDir, "${pkg.installSubdir}/.zx_apps_installed").delete()
                } else {
                    File(context.filesDir, pkg.installSubdir).deleteRecursively()
                }
                getArchiveFileForRead(pkg)?.let { f ->
                    if (!f.parentFile?.name.equals("Download", ignoreCase = true)) {
                        f.delete()
                    }
                }
                getPartFileForWrite(pkg).delete()
            }
            updatePkg(id) {
                it.status = PackageItem.STATUS_AVAILABLE
                it.progress = 0f
                it.downloadedBytes = 0L
                it.totalBytes = 0L
                it.errorMsg = ""
            }
            savePersistedInstalledIds()
            onLog("[Packages] Removed ${pkg.name}")
        }
    }

    private class CountingInputStream(input: java.io.InputStream) : FilterInputStream(input) {
        @Volatile var bytesRead: Long = 0L
        override fun read(): Int {
            val r = super.read()
            if (r >= 0) bytesRead++
            return r
        }
        override fun read(b: ByteArray, off: Int, len: Int): Int {
            val r = super.read(b, off, len)
            if (r > 0) bytesRead += r
            return r
        }
    }

    private fun extractTarArchiveWithProgress(
        archive: File,
        destDir: File,
        archiveType: String,
        archiveSize: Long,
        onProgress: (Long, Int) -> Unit
    ) {
        FileInputStream(archive).use { fis ->
            extractTarStreamWithProgress(fis, destDir, archiveSize, onProgress)
        }
    }

    private fun extractTarStreamWithProgress(
        rawStream: java.io.InputStream,
        destDir: File,
        archiveSize: Long,
        onProgress: (Long, Int) -> Unit
    ) {
        destDir.mkdirs()
        val canonicalDest = destDir.canonicalPath
        var filesCount = 0
        var lastTick = System.currentTimeMillis()
        val copyBuf = ByteArray(256 * 1024)

        CountingInputStream(rawStream).use { counting ->
            BufferedInputStream(counting, 512 * 1024).use { bis ->
                // Auto-detect real compression format from magic bytes (works for zx.tar, zx.tar.gz, zx.tar.xz!)
                val magic = ByteArray(6)
                bis.mark(6)
                val magicLen = bis.read(magic)
                bis.reset()
                val isGzip = magicLen >= 2 &&
                    magic[0] == 0x1F.toByte() && magic[1] == 0x8B.toByte()
                val isXz = magicLen >= 6 &&
                    magic[0] == 0xFD.toByte() && magic[1] == 0x37.toByte() &&
                    magic[2] == 0x7A.toByte() && magic[3] == 0x58.toByte() &&
                    magic[4] == 0x5A.toByte() && magic[5] == 0x00.toByte()

                val decompressed = when {
                    isGzip -> java.util.zip.GZIPInputStream(bis, 256 * 1024) // Native C libz.so — 5x-10x faster!
                    isXz -> XZCompressorInputStream(bis, false)
                    else -> bis // Uncompressed raw zx.tar!
                }
                TarArchiveInputStream(decompressed, 64 * 1024).use { tis ->
                    while (true) {
                        val entry = tis.nextEntry ?: break
                        val cleanName = entry.name.removePrefix("./").removePrefix("/")
                        if (cleanName.isBlank()) continue
                        val outFile = File(destDir, cleanName)
                        if (cleanName.contains("..") && !outFile.canonicalPath.startsWith(canonicalDest)) continue

                        when {
                            entry.isDirectory -> outFile.mkdirs()
                            entry.isSymbolicLink -> {
                                outFile.parentFile?.mkdirs()
                                runCatching {
                                    if (outFile.exists()) outFile.delete()
                                    android.system.Os.symlink(entry.linkName, outFile.absolutePath)
                                }
                            }
                            entry.isLink -> {
                                val targetClean = entry.linkName.removePrefix("./").removePrefix("/")
                                val targetFile = File(destDir, targetClean)
                                outFile.parentFile?.mkdirs()
                                runCatching {
                                    if (outFile.exists()) outFile.delete()
                                    if (targetFile.exists()) {
                                        try {
                                            android.system.Os.link(targetFile.absolutePath, outFile.absolutePath)
                                        } catch (_: Exception) {
                                            targetFile.copyTo(outFile, overwrite = true)
                                            if (targetFile.canExecute()) outFile.setExecutable(true, false)
                                        }
                                    }
                                }
                            }
                            else -> {
                                outFile.parentFile?.mkdirs()
                                if (outFile.exists()) outFile.delete()
                                FileOutputStream(outFile).use { fos ->
                                    while (true) {
                                        val n = tis.read(copyBuf)
                                        if (n <= 0) break
                                        fos.write(copyBuf, 0, n)
                                    }
                                }
                                if ((entry.mode and 0x49) != 0) {
                                    outFile.setExecutable(true, false)
                                }
                            }
                        }
                        filesCount++
                        val now = System.currentTimeMillis()
                        if (now - lastTick >= 180L) {
                            onProgress(counting.bytesRead.coerceAtMost(archiveSize), filesCount)
                            lastTick = now
                        }
                    }
                }
            }
        }
        onProgress(archiveSize, filesCount)
    }

    private fun sha256Hex(file: File): String {
        val md = MessageDigest.getInstance("SHA-256")
        FileInputStream(file).use { fis ->
            val buf = ByteArray(128 * 1024)
            while (true) {
                val n = fis.read(buf)
                if (n <= 0) break
                md.update(buf, 0, n)
            }
        }
        return md.digest().joinToString("") { "%02x".format(it) }
    }

    private fun updatePkg(id: String, mutate: (PackageItem) -> Unit) {
        synchronized(lock) {
            packages.find { it.id == id }?.let(mutate)
        }
        notifyUpdate()
    }

    private fun notifyUpdate() {
        onPackagesUpdated(getSnapshot())
    }
}
