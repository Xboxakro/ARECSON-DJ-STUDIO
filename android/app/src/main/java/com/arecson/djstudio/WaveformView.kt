package com.arecson.djstudio

import android.content.Context
import android.graphics.Canvas
import android.graphics.Paint
import android.util.AttributeSet
import android.view.View
import kotlin.math.max
import kotlin.math.min

class WaveformView @JvmOverloads constructor(
    context: Context, attrs: AttributeSet? = null
) : View(context, attrs) {
    private val bars = Paint(Paint.ANTI_ALIAS_FLAG)
    private val centerLine = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = 0xFF29364C.toInt()
        strokeWidth = resources.displayMetrics.density
    }
    private val playhead = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = 0xFFF8FAFC.toInt()
        strokeWidth = 2f * resources.displayMetrics.density
    }
    private var peaks = FloatArray(0)
    private var progress = 0f
    private val density = resources.displayMetrics.density

    fun setPeaks(values: FloatArray) {
        peaks = values.copyOf()
        invalidate()
    }

    fun setProgress(value: Float) {
        val next = value.coerceIn(0f, 1f)
        if (kotlin.math.abs(next - progress) > 0.002f) {
            progress = next
            invalidate()
        }
    }

    override fun onDraw(canvas: Canvas) {
        super.onDraw(canvas)
        val w = width.toFloat()
        val h = height.toFloat()
        if (w <= 0f || h <= 0f) return
        val mid = h * 0.5f
        canvas.drawLine(0f, mid, w, mid, centerLine)
        if (peaks.isEmpty()) {
            bars.color = 0xFF64748B.toInt()
            bars.strokeWidth = 1.5f * density
            for (i in 0 until 36) {
                val x = (i + 0.5f) * w / 36f
                val amp = (0.12f + ((i * 17) % 13) / 30f) * h * 0.42f
                canvas.drawLine(x, mid - amp, x, mid + amp, bars)
            }
        } else {
            val step = w / peaks.size
            bars.strokeWidth = max(1f, min(3.2f * density, step * 0.62f))
            for (i in peaks.indices) {
                val x = (i + 0.5f) * step
                val amp = peaks[i].coerceIn(0f, 1f) * h * 0.46f
                bars.color = if (i.toFloat() / peaks.size <= progress)
                    0xFF22D3EE.toInt() else 0xFF8B5CF6.toInt()
                canvas.drawLine(x, mid - amp, x, mid + amp, bars)
            }
        }
        val x = w * progress
        canvas.drawLine(x, 2f * density, x, h - 2f * density, playhead)
    }
}
