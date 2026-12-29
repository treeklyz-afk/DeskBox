package com.deskbox.app

import android.content.Context
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.SupervisorJob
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
        .connectTimeout(20, TimeUnit.SECONDS)
        .readTimeout(60, TimeUnit.SECONDS)
        .followRedirects(true)
        .build()

    private val packages = mutableListOf<PackageItem>()
    private val activeJobs = ConcurrentHashMap<String, Job>()
    private val lock = Any()

    companion object {
        const val RELEASE_MANIFEST_URL =
            "https://github.com/treeklyz-afk/DeskBox/releases/download/packs-v1/packages-manifest.json"
        const val FALLBACK_MANIFEST_URL =
            "https://raw.githubusercontent.com/treeklyz-afk/DeskBox/main/manifests/packages-manifest.json"
    }

    fun loadBundledManifest() {
        val raw = runCatching {
            context.assets.open("packages-manifest.json").bufferedReader().use { it.readText() }
        }.getOrNull() ?: return
        parseAndApplyManifest(raw, "bundled")
    }

    fun refreshRemoteManifest() {
        scope.launch {
            onLog("[Packages] Refreshing live manifest from GitHub Releases...")
            val urls = listOf(RELEASE_MANIFEST_URL, FALLBACK_MANIFEST_URL)
            for (url in urls) {
                val ok = runCatching {
                    val req = Request.Builder().url(url).build()
                    client.newCall(req).execute().use { resp ->
                        if (!resp.isSuccessful) return@runCatching false
                        val body = resp.body?.string() ?: return@runCatching false
                        val label = if (url == RELEASE_MANIFEST_URL) "release packs-v1" else "github main"
                        parseAndApplyManifest(body, label)
                        true
                    }
                }.getOrDefault(false)
                if (ok) return@launch
            }
            onLog("[Packages] Offline or release manifest unavailable (keeping local catalog)")
        }
    }

    private fun parseAndApplyManifest(rawJson: String, source: String) {
        val root = runCatching { JSONObject(rawJson) }.getOrNull() ?: return
        val arr = root.optJSONArray("packages") ?: return
        val parsed = mutableListOf<PackageItem>()
        for (i in 0 until arr.length()) {
            val o = arr.getJSONObject(i)
            val subdir = o.optString("install_subdir")
            val installDir = File(context.filesDir, subdir)
            val marker = File(installDir, ".deskbox_installed")
            val item = PackageItem(
                id = o.optString("id"),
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
                if (estTotal > 0L) item.progress = (partFile.length().toFloat() / estTotal).coerceIn(0f, 0.99f)
            }
            parsed.add(item)
        }
        synchronized(lock) {
            packages.clear()
            packages.addAll(parsed)
        }
        onLog("[Packages] Loaded ${parsed.size} packages ($source manifest)")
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

    fun startDownload(id: String) {
        val pkg = synchronized(lock) { packages.find { it.id == id } } ?: return
        if (activeJobs.containsKey(id)) return

        val job = scope.launch {
            val downloadsDir = File(context.filesDir, "downloads").apply { mkdirs() }
            val partFile = File(downloadsDir, "${pkg.id}.part")
            val installDir = File(context.filesDir, pkg.installSubdir)

            try {
                updatePkg(id) {
                    it.status = PackageItem.STATUS_DOWNLOADING
                    it.errorMsg = ""
                }
                val existingBytes = if (partFile.exists()) partFile.length() else 0L
                val reqBuilder = Request.Builder().url(pkg.url)
                if (existingBytes > 0L) {
                    reqBuilder.header("Range", "bytes=$existingBytes-")
                }
                onLog("[Download] Starting ${pkg.name} (resume=${existingBytes / 1024} KB)")

                client.newCall(reqBuilder.build()).execute().use { resp ->
                    if (resp.code == 404) {
                        throw IllegalStateException("Pack not uploaded to GitHub Releases yet (HTTP 404)")
                    }
                    if (!resp.isSuccessful && resp.code != 206) {
                        throw IllegalStateException("HTTP ${resp.code}: ${resp.message}")
                    }
                    val body = resp.body ?: throw IllegalStateException("Empty response body")
                    val append = resp.code == 206 && existingBytes > 0L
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
                            val buf = ByteArray(64 * 1024)
                            while (true) {
                                val read = input.read(buf)
                                if (read == -1) break
                                out.write(buf, 0, read)
                                written += read
                                bytesSinceTick += read
                                val now = System.currentTimeMillis()
                                val dt = now - lastTick
                                if (dt >= 250L) {
                                    val speed = (bytesSinceTick / (1024f * 1024f)) / (dt / 1000f)
                                    val prog = if (totalBytes > 0) (written.toFloat() / totalBytes).coerceIn(0f, 1f) else 0f
                                    updatePkg(id) {
                                        it.progress = prog
                                        it.speedMbps = speed
                                        it.downloadedBytes = written
                                        it.totalBytes = totalBytes
                                    }
                                    lastTick = now
                                    bytesSinceTick = 0L
                                }
                            }
                        }
                    }
                }

                // Optional SHA-256 verification when manifest includes checksum
                if (pkg.sha256.isNotBlank()) {
                    onLog("[Verify] Checking SHA-256 for ${pkg.id}...")
                    val actual = sha256Hex(partFile)
                    if (!actual.equals(pkg.sha256.trim(), ignoreCase = true)) {
                        partFile.delete()
                        throw IllegalStateException("SHA-256 mismatch! File deleted safely.")
                    }
                }

                // Extract archive into target directory
                updatePkg(id) {
                    it.status = PackageItem.STATUS_EXTRACTING
                    it.progress = 0.99f
                    it.speedMbps = 0f
                }
                onLog("[Extract] Unpacking ${pkg.id} (${pkg.archiveType}) -> ${pkg.installSubdir}")
                extractTarArchive(partFile, installDir, pkg.archiveType)
                File(installDir, ".deskbox_installed").writeText(pkg.version)
                partFile.delete()

                updatePkg(id) {
                    it.status = PackageItem.STATUS_INSTALLED
                    it.progress = 1f
                    it.speedMbps = 0f
                }
                onLog("[Packages] Installed ${pkg.name} successfully!")
            } catch (_: CancellationException) {
                updatePkg(id) {
                    it.status = PackageItem.STATUS_PAUSED
                    it.speedMbps = 0f
                }
                onLog("[Download] Paused ${pkg.name}")
            } catch (e: Exception) {
                updatePkg(id) {
                    it.status = PackageItem.STATUS_ERROR
                    it.speedMbps = 0f
                    it.errorMsg = e.message ?: "Download failed"
                }
                onLog("[Error] ${pkg.name}: ${e.message}")
            } finally {
                activeJobs.remove(id)
                notifyUpdate()
            }
        }
        activeJobs[id] = job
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
                it.errorMsg = ""
            }
            onLog("[Packages] Removed ${pkg.name}")
        }
    }

    private fun extractTarArchive(archive: File, destDir: File, archiveType: String) {
        destDir.mkdirs()
        val canonicalDest = destDir.canonicalPath
        BufferedInputStream(FileInputStream(archive), 64 * 1024).use { bis ->
            val decompressed = when (archiveType.lowercase()) {
                "tar.gz", "tgz" -> GzipCompressorInputStream(bis)
                "tar.xz", "txz" -> XZCompressorInputStream(bis)
                else -> bis
            }
            TarArchiveInputStream(decompressed).use { tis ->
                while (true) {
                    val entry = tis.nextEntry ?: break
                    val outFile = File(destDir, entry.name)
                    if (!outFile.canonicalPath.startsWith(canonicalDest)) {
                        continue // prevent zip-slip path traversal
                    }
                    when {
                        entry.isDirectory -> outFile.mkdirs()
                        entry.isSymbolicLink -> {
                            outFile.parentFile?.mkdirs()
                            runCatching {
                                if (outFile.exists()) outFile.delete()
                                android.system.Os.symlink(entry.linkName, outFile.absolutePath)
                            }
                        }
                        else -> {
                            outFile.parentFile?.mkdirs()
                            FileOutputStream(outFile).use { fos ->
                                tis.copyTo(fos)
                            }
                            if ((entry.mode and 0x49) != 0) {
                                outFile.setExecutable(true, false)
                            }
                        }
                    }
                }
            }
        }
    }

    private fun sha256Hex(file: File): String {
        val md = MessageDigest.getInstance("SHA-256")
        FileInputStream(file).use { fis ->
            val buf = ByteArray(64 * 1024)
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
