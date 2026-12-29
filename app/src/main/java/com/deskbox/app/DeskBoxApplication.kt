package com.deskbox.app

import android.app.Application
import android.os.Environment
import android.os.Process
import java.io.File
import java.io.PrintWriter
import java.io.StringWriter
import kotlin.system.exitProcess

class DeskBoxApplication : Application() {
    override fun onCreate() {
        super.onCreate()
        installCrashHandler()
        ensureInternalDirectories()
        ensureSharedDirectories()
    }

    private fun installCrashHandler() {
        val defaultHandler = Thread.getDefaultUncaughtExceptionHandler()
        Thread.setDefaultUncaughtExceptionHandler { thread, throwable ->
            val sw = StringWriter()
            throwable.printStackTrace(PrintWriter(sw))
            val msg = "Thread: ${thread.name}\n${throwable.javaClass.simpleName}: ${throwable.message}\n\n$sw"
            runCatching {
                File(filesDir, "logs/last_crash.txt").apply {
                    parentFile?.mkdirs()
                    writeText(msg)
                }
            }
            CrashActivity.launch(this, throwable.message ?: throwable.javaClass.simpleName, msg)
            runCatching { Thread.sleep(250L) }
            defaultHandler?.let {
                // Exit cleanly so :crash process stays visible
            }
            Process.killProcess(Process.myPid())
            exitProcess(2)
        }
    }

    fun ensureInternalDirectories() {
        listOf(
            "containers",
            "runtimes",
            "drivers",
            "addons",
            "downloads",
            "wine_prefixes",
            "logs"
        ).forEach { File(filesDir, it).mkdirs() }
    }

    fun ensureSharedDirectories() {
        runCatching {
            val shared = File(Environment.getExternalStorageDirectory(), "DeskBox")
            shared.mkdirs()
            File(shared, "Downloads").mkdirs()
            File(shared, "ExeApps").mkdirs()
            File(shared, "Shared").mkdirs()
            File(shared, "Packs").mkdirs()
        }
    }
}
