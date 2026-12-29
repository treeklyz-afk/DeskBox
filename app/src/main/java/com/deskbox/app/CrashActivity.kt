package com.deskbox.app

import android.app.Activity
import android.content.ClipData
import android.content.ClipboardManager
import android.content.Context
import android.content.Intent
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.os.Build
import android.os.Bundle
import android.view.Gravity
import android.widget.Button
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import android.widget.Toast
import java.io.File

/**
 * Dedicated crash & fatal error recovery screen (runs in isolated :crash process)
 * so DeskBox never silently closes or freezes on a black screen.
 */
class CrashActivity : Activity() {

    companion object {
        const val EXTRA_TITLE = "extra_title"
        const val EXTRA_STACK = "extra_stack"

        fun launch(context: Context, title: String, stack: String) {
            runCatching {
                val intent = Intent(context, CrashActivity::class.java).apply {
                    addFlags(Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_CLEAR_TASK)
                    putExtra(EXTRA_TITLE, title)
                    putExtra(EXTRA_STACK, stack)
                }
                context.startActivity(intent)
            }
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        val title = intent.getStringExtra(EXTRA_TITLE) ?: "DeskBox encountered an error"
        val stack = intent.getStringExtra(EXTRA_STACK) ?: "No stack trace available."
        val deviceInfo = "Device: ${Build.MANUFACTURER} ${Build.MODEL}\n" +
            "Android: ${Build.VERSION.RELEASE} (API ${Build.VERSION.SDK_INT})\n" +
            "ABI: ${Build.SUPPORTED_ABIS.joinToString()}\n" +
            "App: DeskBox v${BuildConfig.VERSION_NAME}\n\n"
        val fullReport = deviceInfo + stack

        val dp = resources.displayMetrics.density
        fun px(v: Int) = (v * dp).toInt()

        val root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setBackgroundColor(Color.parseColor("#0F141C"))
            setPadding(px(18), px(48), px(18), px(28))
        }

        val badge = TextView(this).apply {
            text = "ERROR REPORT"
            textSize = 12f
            setTypeface(null, Typeface.BOLD)
            setTextColor(Color.parseColor("#EF4444"))
            setPadding(px(10), px(4), px(10), px(4))
            background = GradientDrawable().apply {
                setColor(Color.parseColor("#2A1216"))
                cornerRadius = px(6).toFloat()
                setStroke(px(1), Color.parseColor("#EF4444"))
            }
            layoutParams = LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.WRAP_CONTENT,
                LinearLayout.LayoutParams.WRAP_CONTENT
            )
        }
        root.addView(badge)

        val heading = TextView(this).apply {
            text = title
            textSize = 20f
            setTypeface(null, Typeface.BOLD)
            setTextColor(Color.parseColor("#F1F5F9"))
            setPadding(0, px(12), 0, px(6))
        }
        root.addView(heading)

        val sub = TextView(this).apply {
            text = "Instead of freezing on a black screen, DeskBox captured the error below. Copy it or restart safely."
            textSize = 13f
            setTextColor(Color.parseColor("#94A3B8"))
            setPadding(0, 0, 0, px(14))
        }
        root.addView(sub)

        val scroll = ScrollView(this).apply {
            background = GradientDrawable().apply {
                setColor(Color.parseColor("#18202C"))
                cornerRadius = px(10).toFloat()
                setStroke(px(1), Color.parseColor("#2E3C4F"))
            }
            setPadding(px(12), px(12), px(12), px(12))
            layoutParams = LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, 0, 1f
            )
        }
        val traceText = TextView(this).apply {
            text = fullReport
            textSize = 11f
            typeface = Typeface.MONOSPACE
            setTextColor(Color.parseColor("#E2E8F0"))
            setTextIsSelectable(true)
        }
        scroll.addView(traceText)
        root.addView(scroll)

        fun styledBtn(label: String, bgHex: String, fgHex: String): Button = Button(this).apply {
            text = label
            isAllCaps = false
            textSize = 14f
            setTypeface(null, Typeface.BOLD)
            setTextColor(Color.parseColor(fgHex))
            background = GradientDrawable().apply {
                setColor(Color.parseColor(bgHex))
                cornerRadius = px(8).toFloat()
            }
            gravity = Gravity.CENTER
            layoutParams = LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, px(46)
            ).apply { topMargin = px(10) }
        }

        root.addView(styledBtn("Restart DeskBox", "#22D3EE", "#08121A").apply {
            setOnClickListener {
                startActivity(Intent(this@CrashActivity, MainActivity::class.java).apply {
                    addFlags(Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_CLEAR_TASK)
                })
                finish()
            }
        })

        root.addView(styledBtn("Copy Error Details", "#1E2837", "#E2E8F0").apply {
            setOnClickListener {
                val cm = getSystemService(Context.CLIPBOARD_SERVICE) as ClipboardManager
                cm.setPrimaryClip(ClipData.newPlainText("DeskBox Crash Report", fullReport))
                Toast.makeText(this@CrashActivity, "Error copied!", Toast.LENGTH_SHORT).show()
            }
        })

        root.addView(styledBtn("Clear Partial Downloads & Restart", "#3B1D22", "#FCA5A5").apply {
            setOnClickListener {
                runCatching { File(filesDir, "downloads").deleteRecursively() }
                startActivity(Intent(this@CrashActivity, MainActivity::class.java).apply {
                    addFlags(Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_CLEAR_TASK)
                })
                finish()
            }
        })

        setContentView(root)
    }
}
