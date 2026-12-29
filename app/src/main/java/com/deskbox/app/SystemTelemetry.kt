package com.deskbox.app

import android.app.ActivityManager
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.net.ConnectivityManager
import android.net.NetworkCapabilities
import android.os.BatteryManager
import android.os.Build
import android.os.Environment
import android.os.StatFs
import java.io.RandomAccessFile
import java.net.Inet4Address
import java.net.NetworkInterface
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

        val (batPct, batCharging) = readBattery()
        val wifiOn = isWifiConnected()
        val ip = readLocalIp()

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
            abi = abi,
            batteryPct = batPct,
            batteryCharging = batCharging,
            wifiConnected = wifiOn,
            localIp = ip
        )
    }

    private fun readBattery(): Pair<Int, Boolean> {
        return runCatching {
            val intent = context.registerReceiver(null, IntentFilter(Intent.ACTION_BATTERY_CHANGED))
            val level = intent?.getIntExtra(BatteryManager.EXTRA_LEVEL, -1) ?: -1
            val scale = intent?.getIntExtra(BatteryManager.EXTRA_SCALE, 100) ?: 100
            val status = intent?.getIntExtra(BatteryManager.EXTRA_STATUS, -1) ?: -1
            val pct = if (level >= 0 && scale > 0) ((level * 100f) / scale).toInt().coerceIn(0, 100) else 100
            val charging = status == BatteryManager.BATTERY_STATUS_CHARGING ||
                status == BatteryManager.BATTERY_STATUS_FULL
            pct to charging
        }.getOrDefault(100 to false)
    }

    private fun isWifiConnected(): Boolean {
        return runCatching {
            val cm = context.getSystemService(Context.CONNECTIVITY_SERVICE) as ConnectivityManager
            val net = cm.activeNetwork ?: return false
            val caps = cm.getNetworkCapabilities(net) ?: return false
            caps.hasTransport(NetworkCapabilities.TRANSPORT_WIFI) ||
                caps.hasTransport(NetworkCapabilities.TRANSPORT_ETHERNET)
        }.getOrDefault(false)
    }

    private fun readLocalIp(): String {
        return runCatching {
            val ifaces = NetworkInterface.getNetworkInterfaces() ?: return "127.0.0.1"
            for (iface in ifaces) {
                if (!iface.isUp || iface.isLoopback) continue
                for (addr in iface.inetAddresses) {
                    if (addr is Inet4Address && !addr.isLoopbackAddress) {
                        return addr.hostAddress ?: "127.0.0.1"
                    }
                }
            }
            "127.0.0.1"
        }.getOrDefault("127.0.0.1")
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
