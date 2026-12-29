package com.deskbox.app

import android.app.Application
import android.os.Environment
import java.io.File

class DeskBoxApplication : Application() {
    override fun onCreate() {
        super.onCreate()
        ensureDirectories()
    }

    private fun ensureDirectories() {
        val internalDirs = listOf(
            "containers",
            "runtimes",
            "drivers",
            "addons",
            "downloads",
            "wine_prefixes",
            "logs"
        )
        internalDirs.forEach { File(filesDir, it).mkdirs() }

        runCatching {
            val shared = File(Environment.getExternalStorageDirectory(), "DeskBox")
            shared.mkdirs()
            File(shared, "Downloads").mkdirs()
            File(shared, "ExeApps").mkdirs()
            File(shared, "Shared").mkdirs()
        }
    }
}
