package dev.bunnyloader

import android.app.Activity
import android.os.Process
import android.system.Os
import android.view.SurfaceView

class Arm32Sodium(activity: Activity) {
    private val enabled = supported && activity.intent.getBooleanExtra(ENABLED, false)
    private val fast = activity.intent.getBooleanExtra(FAST, false)

    init {
        if (enabled && activity.intent.getBooleanExtra(BREAK, false)) {
            Os.setenv("BL_ARM32_FPS_BREAK", "1", true)
        } else if (supported) {
            Os.unsetenv("BL_ARM32_FPS_BREAK")
        }
    }

    private val touchTransform = android.graphics.Matrix()

    fun wrap(activity: Activity, game: android.view.View): android.view.View {
        if (!enabled) return game
        return object : android.widget.FrameLayout(activity) {
            override fun dispatchTouchEvent(event: android.view.MotionEvent): Boolean {
                if (touchTransform.isIdentity) return super.dispatchTouchEvent(event)
                val scaled = android.view.MotionEvent.obtain(event)
                return try {
                    scaled.transform(touchTransform)
                    super.dispatchTouchEvent(scaled)
                } finally {
                    scaled.recycle()
                }
            }
        }.apply { addView(game, android.view.ViewGroup.LayoutParams.MATCH_PARENT, android.view.ViewGroup.LayoutParams.MATCH_PARENT) }
    }

    fun attach(surface: SurfaceView) {
        if (!enabled) return
        var width = 0
        var height = 0
        fun resize() {
            val w = surface.width
            val h = surface.height
            if (w < 2 || h < 2) return
            val scale = minOf(1f, maxOf(if (fast) 0.5f else 0.75f, 480f / minOf(w, h)))
            val x = (w * scale).toInt() and -2
            val y = (h * scale).toInt() and -2
            touchTransform.setScale(x.toFloat() / w, y.toFloat() / h)
            if (x == width && y == height) return
            width = x
            height = y
            surface.holder.setFixedSize(x, y)
        }
        surface.addOnLayoutChangeListener { _, _, _, _, _, _, _, _, _ -> resize() }
        resize()
    }

    companion object {
        val supported = !Process.is64Bit() && android.os.Build.SUPPORTED_32_BIT_ABIS.contains("armeabi-v7a")
        const val UID = "2ff5d2dd-4af1-4cf4-b33c-d38f4eedd216"
        const val ENABLED = "sodium"
        const val FAST = "sodiumFast"
        const val BREAK = "sodiumBreak"
    }
}
