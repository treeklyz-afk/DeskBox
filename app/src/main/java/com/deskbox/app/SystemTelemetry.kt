package com.deskbox.app

import android.app.ActivityManager
import android.content.Context
import android.os.Build
import android.os.Environment
import android.os.StatFs
import java.io.RandomAccessFile
import kotlin.math.max

class SystemTelemetry(private val context: Context) {
    private var prevIdle = 0L
    private var prevTotal = 0L
    @Volatile var detectedGpuRenderer: String = "GLES3 GPU"

    fun sample(): TelemetrySnapshot {
        val am = context.getSystemService(Context.ACTIVITY_SERVICE) as ActivityManager
        val mi = ActivityManager.MemoryInfo()
        am.getMemoryInfo(mi)
        val ramTotalMb = mi.totalMem / (1024L * 1024L)
        val ramUsedMb = (mi.totalMem - mi.availMem) / (1024L * 1024L)

        val stat = StatFs(Environment.getDataDirectory().path)
        val totalBytes = stat.blockCountLong * stat.blockSizeLong
        val freeBytes = stat.availableBlocksLong * stat.blockSizeLong
        val usedGb = ((totalBytes - freeBytes).toDouble() / (1024.0 * 1024.0 * 1024.0)).toFloat()
        val freeGb = (freeBytes.toDouble() / (1024.0 * 1024.0 * 1024.0)).toFloat()

        val cpuPct = readCpuUsagePercent()
        val gpuLower = detectedGpuRenderer.lowercase()
        val gpuMode = when {
            gpuLower.contains("adreno") -> "Turnip + Zink (Adreno)"
            gpuLower.contains("mali") -> "VirGL Universal (Mali)"
            gpuLower.contains("powervr") -> "VirGL Universal (PowerVR)"
            gpuLower.contains("xclipse") -> "Turnip / VirGL Auto"
            else -> "VirGL / Software Auto"
        }

        val abi = Build.SUPPORTED_ABIS.firstOrNull() ?: "unknown"
        return TelemetrySnapshot(
            ramUsedMb = ramUsedMb,
            ramTotalMb = max(1L, ramTotalMb),
            storageUsedGb = usedGb,
            storageFreeGb = freeGb,
            cpuUsagePct = cpuPct,
            gpuRenderer = detectedGpuRenderer,
            recommendedGpuMode = gpuMode,
            deviceModel = "${Build.MANUFACTURER} ${Build.MODEL}",
            androidVersion = "Android ${Build.VERSION.RELEASE} (API ${Build.VERSION.SDK_INT})",
            abi = abi
        )
    }

    private fun readCpuUsagePercent(): Float {
        return runCatching {
            RandomAccessFile("/proc/stat", "r").use { raf ->
                val line = raf.readLine() ?: return 0f
                val parts = line.trim().split(Regex("\\s+"))
                if (parts.size < 5 || parts[0] != "cpu") return 0f
                val user = parts[1].toLong()
                val nice = parts[2].toLong()
                val system = parts[3].toLong()
                val idle = parts[4].toLong()
                val iowait = parts.getOrNull(5)?.toLongOrNull() ?: 0L
                val irq = parts.getOrNull(6)?.toLongOrNull() ?: 0L
                val softirq = parts.getOrNull(7)?.toLongOrNull() ?: 0L
                val total = user + nice + system + idle + iowait + irq + softirq
                val totalDiff = total - prevTotal
                val idleDiff = idle - prevIdle
                prevTotal = total
                prevIdle = idle
                if (totalDiff <= 0L) 0f
                else (((totalDiff - idleDiff).toFloat() / totalDiff.toFloat()) * 100f).coerceIn(0f, 100f)
            }
        }.getOrDefault(0f)
    }
}
