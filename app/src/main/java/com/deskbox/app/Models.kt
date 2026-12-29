package com.deskbox.app

import org.json.JSONArray
import org.json.JSONObject

data class PackageItem(
    val id: String,
    val name: String,
    val category: String,
    val description: String,
    val version: String,
    val sizeMb: Int,
    val archiveType: String,
    val sha256: String,
    val url: String,
    val recommended: Boolean,
    val installSubdir: String,
    val desktopCmd: String,
    var status: Int = STATUS_AVAILABLE, // 0=available, 1=downloading, 2=paused, 3=extracting, 4=installed, 5=error
    var progress: Float = 0f,
    var speedMbps: Float = 0f,
    var downloadedBytes: Long = 0L,
    var totalBytes: Long = 0L,
    var errorMsg: String = ""
) {
    companion object {
        const val STATUS_AVAILABLE = 0
        const val STATUS_DOWNLOADING = 1
        const val STATUS_PAUSED = 2
        const val STATUS_EXTRACTING = 3
        const val STATUS_INSTALLED = 4
        const val STATUS_ERROR = 5
    }
}

data class ExeAppEntry(
    val id: String,
    val name: String,
    val exePath: String,
    val winePrefix: String,
    val box64Dynarec: Boolean = true,
    val dxvkEnabled: Boolean = true,
    val args: String = "",
    val addedAtMs: Long = System.currentTimeMillis()
) {
    fun toJson(): JSONObject = JSONObject().apply {
        put("id", id)
        put("name", name)
        put("exe_path", exePath)
        put("wine_prefix", winePrefix)
        put("box64_dynarec", box64Dynarec)
        put("dxvk_enabled", dxvkEnabled)
        put("args", args)
        put("added_at", addedAtMs)
    }

    companion object {
        fun fromJson(obj: JSONObject): ExeAppEntry = ExeAppEntry(
            id = obj.optString("id"),
            name = obj.optString("name"),
            exePath = obj.optString("exe_path"),
            winePrefix = obj.optString("wine_prefix", "default"),
            box64Dynarec = obj.optBoolean("box64_dynarec", true),
            dxvkEnabled = obj.optBoolean("dxvk_enabled", true),
            args = obj.optString("args", ""),
            addedAtMs = obj.optLong("added_at", 0L)
        )

        fun listToJson(list: List<ExeAppEntry>): String {
            val arr = JSONArray()
            list.forEach { arr.put(it.toJson()) }
            return arr.toString()
        }

        fun listFromJson(raw: String): MutableList<ExeAppEntry> {
            val out = mutableListOf<ExeAppEntry>()
            runCatching {
                val arr = JSONArray(raw)
                for (i in 0 until arr.length()) {
                    out.add(fromJson(arr.getJSONObject(i)))
                }
            }
            return out
        }
    }
}

data class TelemetrySnapshot(
    val ramUsedMb: Long,
    val ramTotalMb: Long,
    val storageUsedGb: Float,
    val storageFreeGb: Float,
    val cpuUsagePct: Float,
    val gpuRenderer: String,
    val recommendedGpuMode: String,
    val deviceModel: String,
    val androidVersion: String,
    val abi: String,
    val batteryPct: Int = 100,
    val batteryCharging: Boolean = false,
    val wifiConnected: Boolean = false,
    val localIp: String = "127.0.0.1"
)
