package com.deskbox.app

import android.content.Context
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

    companion object {
        const val RELEASE_MANIFEST_URL =
            "https://github.com/treeklyz-afk/DeskBox/releases/download/packs-v1/packages-manifest.json"
        const val FALLBACK_MANIFEST_URL =
            "https://raw.githubusercontent.com/treeklyz-afk/DeskBox/main/manifests/packages-manifest.json"
        private const val MAX_RETRIES = 3
    }

    fun loadBundledManifest() {
        val raw = runCatching {
            context.assets.open("packages-manifest.json").bufferedReader().use { it.readText() }
        }.getOrNull() ?: return
        parseAndApplyManifest(raw, "bundled")
    }

    fun refreshRemoteManifest() {
        scope.launch {
            onLog("[Packages] Checking latest packs manifest...")
            val urls = listOf(RELEASE_MANIFEST_URL, FALLBACK_MANIFEST_URL)
            for (url in urls) {
                val ok = runCatching {
                    val req = Request.Builder().url(url).build()
                    client.newCall(req).execute().use { resp ->
                        if (!resp.isSuccessful) return@runCatching false
                        val body = resp.body?.string() ?: return@runCatching false
                        val label = if (url == RELEASE_MANIFEST_URL) "packs-v1" else "github"
                        parseAndApplyManifest(body, label)
                        true
                    }
                }.getOrDefault(false)
                if (ok) return@launch
            }
            onLog("[Packages] Using bundled catalog (offline/unreachable)")
        }
    }

    private fun parseAndApplyManifest(rawJson: String, source: String) {
        val root = runCatching { JSONObject(rawJson) }.getOrNull() ?: return
        val arr = root.optJSONArray("packages") ?: return
        val parsed = mutableListOf<PackageItem>()
        for (i in 0 until arr.length()) {
            val o = arr.getJSONObject(i)
            val id = o.optString("id")
            val subdir = o.optString("install_subdir")
            val installDir = File(context.filesDir, subdir)
            val marker = File(installDir, ".deskbox_installed")
            val active = activeJobs.containsKey(id)

            // Keep live progress if a download/extraction is actively running right now
            val existing = synchronized(lock) { packages.find { it.id == id } }
            if (active && existing != null) {
                parsed.add(existing.copy())
                continue
            }

            val item = PackageItem(
                id = id,
                name = o.optString("name"),
                category = o.optString("category"),
                description = o.optString("description"),
                version = o.optString("version"),
                sizeMb = o.optInt("size_mb", 0),
                archiveType = o.optString("archive_type", "tar.xz"),
                sha256 = o.optString("sha256", ""),
                url = o.optString("url"),
                recommended = o.optBoolean("recommended", false),
                installSubdir = subdir,
                desktopCmd = o.optString("desktop_cmd", ""),
                status = if (marker.exists()) PackageItem.STATUS_INSTALLED else PackageItem.STATUS_AVAILABLE,
                progress = if (marker.exists()) 1f else 0f
            )
            val partFile = File(File(context.filesDir, "downloads"), "${item.id}.part")
            if (!marker.exists() && partFile.exists() && partFile.length() > 0L) {
                item.status = PackageItem.STATUS_PAUSED
                item.downloadedBytes = partFile.length()
                val estTotal = item.sizeMb.toLong() * 1024L * 1024L
                if (estTotal > 0L) {
                    item.progress = (partFile.length().toFloat() / estTotal).coerceIn(0f, 0.99f)
                    item.totalBytes = estTotal
                }
            }
            parsed.add(item)
        }
        synchronized(lock) {
            packages.clear()
            packages.addAll(parsed)
        }
        onLog("[Packages] Loaded ${parsed.size} packs ($source)")
        notifyUpdate()
    }

    fun getSnapshot(): List<PackageItem> = synchronized(lock) { packages.map { it.copy() } }

    fun isInstalled(id: String): Boolean = synchronized(lock) {
        packages.find { it.id == id }?.status == PackageItem.STATUS_INSTALLED
    }

    fun getInstallDir(id: String): File? = synchronized(lock) {
        val pkg = packages.find { it.id == id } ?: return null
        File(context.filesDir, pkg.installSubdir)
    }

    /**
     * One-tap download & install queue for ALL desktop tools:
     * selected Linux Desktop + Wine + Box64 (.exe) + VirGL/Turnip + DXVK.
     */
    fun downloadAllTools(desktopId: String, isAdreno: Boolean) {
        val gpuPack = if (isAdreno) "mesa-turnip" else "virgl-universal"
        val orderedIds = listOf(desktopId, "wine-box64-exe", gpuPack, "dxvk-vkd3d")
        scope.launch {
            onLog("[Setup] Starting full desktop resource download queue...")
            for (id in orderedIds) {
                if (isInstalled(id)) {
                    onLog("[Setup] Already installed: $id")
                    continue
                }
                startDownload(id)
                // Wait cleanly until current pack finishes (installed, paused, or error)
                while (activeJobs.containsKey(id)) {
                    delay(400L)
                }
                if (!isInstalled(id)) {
                    val status = synchronized(lock) { packages.find { it.id == id }?.status }
                    if (status == PackageItem.STATUS_PAUSED) {
                        onLog("[Setup] Queue paused by user at $id")
                        return@launch
                    }
                    onLog("[Setup] Continuing queue after issue on $id...")
                }
            }
            onLog("[Setup] All desktop resources download queue complete!")
        }
    }

    fun startDownload(id: String) {
        val pkg = synchronized(lock) { packages.find { it.id == id }?.copy() } ?: return
        if (activeJobs.containsKey(id)) return

        val job = scope.launch {
            val downloadsDir = File(context.filesDir, "downloads").apply { mkdirs() }
            val partFile = File(downloadsDir, "${pkg.id}.part")
            val installDir = File(context.filesDir, pkg.installSubdir)

            // Hold partial wake lock so phone CPU doesn't sleep mid-download/extraction
            val pm = context.getSystemService(Context.POWER_SERVICE) as? AndroidPowerManager
            val wakeLock = runCatching {
                pm?.newWakeLock(AndroidPowerManager.PARTIAL_WAKE_LOCK, "DeskBox::Download_$id")
            }.getOrNull()
            runCatching { wakeLock?.acquire(20 * 60 * 1000L) }

            try {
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
                        if (attempt < MAX_RETRIES) {
                            delay(1500L * attempt)
                        }
                    }
                }

                if (!downloadedOk) {
                    throw lastError ?: IllegalStateException("Download failed after retries")
                }

                // SHA-256 verification
                if (pkg.sha256.isNotBlank()) {
                    updatePkg(id) {
                        it.status = PackageItem.STATUS_EXTRACTING
                        it.progress = 0.02f
                        it.speedMbps = 0f
                        it.errorMsg = "Verifying SHA-256..."
                    }
                    onLog("[Verify] Checking SHA-256 for ${pkg.id}...")
                    val actual = sha256Hex(partFile)
                    if (!actual.equals(pkg.sha256.trim(), ignoreCase = true)) {
                        partFile.delete()
                        throw IllegalStateException("Checksum mismatch! Tap Retry to download again.")
                    }
                }

                // Live progress extraction (with hardlinks + symlinks + executable bits)
                val archiveSize = partFile.length().coerceAtLeast(1L)
                updatePkg(id) {
                    it.status = PackageItem.STATUS_EXTRACTING
                    it.progress = 0.05f
                    it.speedMbps = 0f
                    it.downloadedBytes = 0L
                    it.totalBytes = archiveSize
                    it.errorMsg = "Extracting..."
                }
                onLog("[Extract] Unpacking ${pkg.id} (${archiveSize / (1024 * 1024)} MB)...")

                // Clear old partial extraction cleanly
                if (installDir.exists()) {
                    installDir.deleteRecursively()
                }
                extractTarArchiveWithProgress(partFile, installDir, pkg.archiveType, archiveSize) { readBytes, filesCount ->
                    val frac = (readBytes.toFloat() / archiveSize.toFloat()).coerceIn(0f, 0.99f)
                    updatePkg(id) {
                        it.status = PackageItem.STATUS_EXTRACTING
                        it.progress = frac
                        it.downloadedBytes = readBytes
                        it.totalBytes = archiveSize
                        it.errorMsg = "Extracting ($filesCount files)"
                    }
                }

                File(installDir, ".deskbox_installed").writeText(pkg.version)
                partFile.delete()

                updatePkg(id) {
                    it.status = PackageItem.STATUS_INSTALLED
                    it.progress = 1f
                    it.speedMbps = 0f
                    it.errorMsg = ""
                }
                onLog("[Packages] Installed ${pkg.name} successfully!")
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
            // HTTP 416 = partial file already complete or stale offset -> reset cleanly once
            if (resp.code == 416 && existingBytes > 0L) {
                onLog("[Download] Range mismatch (416), resetting partial file for ${pkg.id}")
                partFile.delete()
                throw IllegalStateException("Range reset, retrying from start")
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
                File(context.filesDir, pkg.installSubdir).deleteRecursively()
                File(File(context.filesDir, "downloads"), "${pkg.id}.part").delete()
            }
            updatePkg(id) {
                it.status = PackageItem.STATUS_AVAILABLE
                it.progress = 0f
                it.downloadedBytes = 0L
                it.totalBytes = 0L
                it.errorMsg = ""
            }
            onLog("[Packages] Removed ${pkg.name}")
        }
    }

    private class CountingInputStream(input: FileInputStream) : FilterInputStream(input) {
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
        destDir.mkdirs()
        val canonicalDest = destDir.canonicalPath
        var filesCount = 0
        var lastTick = System.currentTimeMillis()
        val copyBuf = ByteArray(128 * 1024)

        CountingInputStream(FileInputStream(archive)).use { counting ->
            BufferedInputStream(counting, 256 * 1024).use { bis ->
                val decompressed = when (archiveType.lowercase()) {
                    "tar.gz", "tgz" -> GzipCompressorInputStream(bis)
                    "tar.xz", "txz" -> XZCompressorInputStream(bis, false)
                    else -> bis
                }
                TarArchiveInputStream(decompressed).use { tis ->
                    while (true) {
                        val entry = tis.nextEntry ?: break
                        val cleanName = entry.name.removePrefix("./").removePrefix("/")
                        if (cleanName.isBlank()) continue
                        val outFile = File(destDir, cleanName)
                        if (!outFile.canonicalPath.startsWith(canonicalDest)) {
                            continue // prevent path traversal
                        }
                        when {
                            entry.isDirectory -> {
                                outFile.mkdirs()
                            }
                            entry.isSymbolicLink -> {
                                outFile.parentFile?.mkdirs()
                                runCatching {
                                    if (outFile.exists()) outFile.delete()
                                    android.system.Os.symlink(entry.linkName, outFile.absolutePath)
                                }
                            }
                            entry.isLink -> {
                                // Crucial for docker-exported Debian/Ubuntu rootfs (busybox/perl/git hardlinks!)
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
                        if (now - lastTick >= 250L) {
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
