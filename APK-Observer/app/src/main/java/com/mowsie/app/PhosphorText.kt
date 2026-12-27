package com.mowsie.app

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.LinearGradient
import android.graphics.Paint
import android.graphics.Shader
import android.util.AttributeSet
import androidx.appcompat.widget.AppCompatTextView

/**
 * Static projected-phosphor lettering, tinted by the CURRENT text color.
 * No full-screen shader, running ticker, textures, or perpetual redraws.
 * Repeating shaders are shared by all views of the same color at a given DPI.
 * This class is never used for Ω graphics, crystal artwork, or QR modules.
 */
internal object PhosphorInk {
    private val Textures = mutableMapOf<Long, Shader>()

    fun Apply(Brush: Paint, Ink: Int, Density: Float) {
        val Key = ((Ink.toLong() and 0xFFFFFFFFL) shl 12) or
            ((Density * 256f).toLong() and 0xFFFL)
        val Pattern = Textures.getOrPut(Key) {
            val Period = 2.7f * Density
            // An almost imperceptible phosphor modulation INSIDE the glyph.
            // Color is not clamped, so primary, secondary and gray all work.
            val Dim = Color.argb(Color.alpha(Ink),
                (Color.red(Ink) * .89f).toInt(),
                (Color.green(Ink) * .89f).toInt(),
                (Color.blue(Ink) * .89f).toInt())
            LinearGradient(0f, 0f, 0f, Period,
                intArrayOf(Ink, Ink, Dim, Dim, Ink),
                floatArrayOf(0f, .43f, .57f, .78f, 1f), Shader.TileMode.REPEAT)
        }
        if (Brush.shader !== Pattern) Brush.shader = Pattern
        // Faint glow only, not a bloom or a fuzzy replacement for sharp text.
        Brush.setShadowLayer(1.25f * Density, 0f, 0f,
            Color.argb(34, Color.red(Ink), Color.green(Ink), Color.blue(Ink)))
    }
}

open class PhosphorTextView @JvmOverloads constructor(
    Context: Context, Attributes: AttributeSet? = null,
    Style: Int = android.R.attr.textViewStyle
) : AppCompatTextView(Context, Attributes, Style) {
    override fun onDraw(Canvas: Canvas) {
        PhosphorInk.Apply(paint, currentTextColor, resources.displayMetrics.density)
        super.onDraw(Canvas)
    }
}
