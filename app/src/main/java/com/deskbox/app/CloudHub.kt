package com.deskbox.app

import android.content.Context
import android.os.Environment
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.launch
import okhttp3.MediaType.Companion.toMediaType
import okhttp3.OkHttpClient
import okhttp3.Request
import okhttp3.RequestBody.Companion.toRequestBody
import org.json.JSONObject
import java.io.File
import java.io.FileOutputStream
import java.util.concurrent.TimeUnit

/**
 * Real Cloud Storage (Cloudflare R2 / Backblaze B2 / S3-compatible free tiers)
 * and GitHub Actions Cloud Build Runner Hub.
 *
 * No hardcoded keys or fake data: users supply their own free R2/B2 file URL
 * or GitHub Personal Access Token (stored privately on-device).
 */
class CloudHub(
    private val context: Context,
    private val onLog: (String) -> Unit,
    private val onCloudUpdated: (String, String) -> Unit
) {
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
    private val prefs = context.getSharedPreferences("deskbox_cloud", Context.MODE_PRIVATE)
    private val client = OkHttpClient.Builder()
        .connectTimeout(20, TimeUnit.SECONDS)
        .readTimeout(60, TimeUnit.SECONDS)
        .followRedirects(true)
        .build()

    fun getSavedUrl(): String = prefs.getString("r2_b2_url", "https://b2-video-hub.treeklyz.workers.dev")
        ?.ifBlank { "https://b2-video-hub.treeklyz.workers.dev" }
        ?: "https://b2-video-hub.treeklyz.workers.dev"
    fun getSavedRepo(): String = prefs.getString("gh_repo", "treeklyz-afk/DeskBox") ?: "treeklyz-afk/DeskBox"
    fun getSavedWorkflow(): String = prefs.getString("gh_workflow", "build-ubuntu-lite.yml") ?: "build-ubuntu-lite.yml"

    fun testWorkerHealth(rawUrl: String) {
        val base = rawUrl.trim().trimEnd('/')
        if (!base.startsWith("http://") && !base.startsWith("https://")) {
            onCloudUpdated("Enter a valid https:// Worker / R2 / B2 URL", "")
            return
        }
        prefs.edit().putString("r2_b2_url", base).apply()
        scope.launch {
            runCatching {
                onCloudUpdated("Pinging $base/health ...", "")
                val req = Request.Builder().url("$base/health").get().build()
                client.newCall(req).execute().use { resp ->
                    val snippet = (resp.body?.string() ?: "").replace("\n", " ").take(90)
                    if (resp.isSuccessful) {
                        val msg = "Worker Online (HTTP ${resp.code}): $snippet"
                        onLog("[Cloud] $msg")
                        onCloudUpdated(msg, "")
                    } else {
                        onCloudUpdated("Worker returned HTTP ${resp.code}: ${resp.message}", "")
                    }
                }
            }.onFailure { err ->
                onCloudUpdated("Worker Error: ${err.message}", "")
            }
        }
    }

    fun testAndDownloadFromCloud(rawUrl: String, customName: String) {
        val url = rawUrl.trim()
        if (!url.startsWith("http://") && !url.startsWith("https://")) {
            onCloudUpdated("Enter a valid https:// Cloudflare R2 / Backblaze B2 URL", "")
            return
        }
        prefs.edit().putString("r2_b2_url", url).apply()
        scope.launch {
            runCatching {
                onCloudUpdated("Connecting to Cloud Storage...", "")
                val req = Request.Builder().url(url).build()
                client.newCall(req).execute().use { resp ->
                    if (!resp.isSuccessful) {
                        onCloudUpdated("Cloud HTTP ${resp.code}: ${resp.message}", "")
                        return@use
                    }
                    val body = resp.body ?: run {
                        onCloudUpdated("Empty response from Cloud URL", "")
                        return@use
                    }
                    val guessedName = customName.trim().ifBlank {
                        url.substringBefore("?").substringAfterLast("/").ifBlank { "cloud_file.bin" }
                    }
                    val outDir = File(Environment.getExternalStorageDirectory(), "DeskBox/Cloud").apply { mkdirs() }
                    val outFile = File(outDir, guessedName)
                    val total = body.contentLength()
                    var written = 0L
                    var lastTick = System.currentTimeMillis()
                    body.byteStream().use { input ->
                        FileOutputStream(outFile).use { fos ->
                            val buf = ByteArray(128 * 1024)
                            while (true) {
                                val n = input.read(buf)
                                if (n <= 0) break
                                fos.write(buf, 0, n)
                                written += n
                                val now = System.currentTimeMillis()
                                if (now - lastTick >= 400L) {
                                    val mb = written / (1024f * 1024f)
                                    val pct = if (total > 0) " (${(written * 100 / total)}%)" else ""
                                    onCloudUpdated("Downloading $guessedName: %.1f MB$pct".format(mb), "")
                                    lastTick = now
                                }
                            }
                        }
                    }
                    val finalMb = written / (1024f * 1024f)
                    val msg = "Saved $guessedName (%.1f MB) in /sdcard/DeskBox/Cloud".format(finalMb)
                    onLog("[Cloud] $msg")
                    onCloudUpdated(msg, "")
                }
            }.onFailure { err ->
                val msg = "Cloud Error: ${err.message}"
                onLog("[Cloud] $msg")
                onCloudUpdated(msg, "")
            }
        }
    }

    fun fetchGithubRuns(repo: String, token: String) {
        val cleanRepo = repo.trim().ifBlank { "treeklyz-afk/DeskBox" }
        prefs.edit().putString("gh_repo", cleanRepo).apply()
        scope.launch {
            runCatching {
                onCloudUpdated("Checking GitHub Actions runs for $cleanRepo...", "")
                val reqBuilder = Request.Builder()
                    .url("https://api.github.com/repos/$cleanRepo/actions/runs?per_page=6")
                    .header("Accept", "application/vnd.github+json")
                val cleanTok = token.trim()
                if (cleanTok.isNotEmpty()) {
                    reqBuilder.header("Authorization", "Bearer $cleanTok")
                }
                client.newCall(reqBuilder.build()).execute().use { resp ->
                    if (!resp.isSuccessful) {
                        onCloudUpdated("GitHub API HTTP ${resp.code} (private repos need PAT token)", "")
                        return@use
                    }
                    val json = JSONObject(resp.body?.string() ?: "{}")
                    val runs = json.optJSONArray("workflow_runs")
                    val sb = StringBuilder()
                    if (runs != null && runs.length() > 0) {
                        for (i in 0 until runs.length()) {
                            val r = runs.getJSONObject(i)
                            val name = r.optString("name", "workflow").take(30)
                            val st = r.optString("conclusion").ifBlank { r.optString("status") }
                            val br = r.optString("head_branch")
                            sb.append("[$st] $name ($br)\n")
                        }
                        onCloudUpdated("Connected to $cleanRepo (${runs.length()} recent cloud runs)", sb.toString().trim())
                    } else {
                        onCloudUpdated("No workflow runs found for $cleanRepo", "")
                    }
                }
            }.onFailure { err ->
                onCloudUpdated("GitHub Error: ${err.message}", "")
            }
        }
    }

    fun dispatchGithubWorkflow(repo: String, workflowFile: String, token: String) {
        val cleanRepo = repo.trim()
        val cleanWf = workflowFile.trim()
        val cleanTok = token.trim()
        if (cleanRepo.isBlank() || cleanWf.isBlank()) {
            onCloudUpdated("Enter repo (owner/name) and workflow filename", "")
            return
        }
        if (cleanTok.isBlank()) {
            onCloudUpdated("GitHub PAT token required to trigger cloud builds (kept local)", "")
            return
        }
        prefs.edit()
            .putString("gh_repo", cleanRepo)
            .putString("gh_workflow", cleanWf)
            .apply()
        scope.launch {
            runCatching {
                onCloudUpdated("Triggering GitHub Actions: $cleanWf...", "")
                val bodyJson = JSONObject().put("ref", "main").toString()
                val req = Request.Builder()
                    .url("https://api.github.com/repos/$cleanRepo/actions/workflows/$cleanWf/dispatches")
                    .header("Accept", "application/vnd.github+json")
                    .header("Authorization", "Bearer $cleanTok")
                    .post(bodyJson.toRequestBody("application/json".toMediaType()))
                    .build()
                client.newCall(req).execute().use { resp ->
                    if (resp.code == 204 || resp.isSuccessful) {
                        onLog("[Cloud] Triggered $cleanWf on $cleanRepo!")
                        onCloudUpdated("Cloud build triggered! Refreshing runs...", "")
                        fetchGithubRuns(cleanRepo, cleanTok)
                    } else {
                        onCloudUpdated("Dispatch HTTP ${resp.code}: check token 'workflow' scope", "")
                    }
                }
            }.onFailure { err ->
                onCloudUpdated("Dispatch Error: ${err.message}", "")
            }
        }
    }
}
