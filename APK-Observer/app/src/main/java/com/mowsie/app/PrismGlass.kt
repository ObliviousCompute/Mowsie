package com.mowsie.app

import android.animation.ValueAnimator
import android.view.animation.LinearInterpolator
import android.content.ClipData
import android.content.ClipboardManager
import android.content.Context
import android.graphics.*
import android.os.Build
import android.view.*
import android.widget.FrameLayout
import android.widget.ImageView
import android.widget.LinearLayout
import androidx.core.view.doOnLayout
import androidx.core.content.FileProvider
import androidx.core.graphics.ColorUtils
import com.google.zxing.BarcodeFormat
import com.google.zxing.EncodeHintType
import com.google.zxing.qrcode.QRCodeWriter
import java.io.File

internal const val PRISM_RADIUS_DP=15
internal fun Context.dp(n: Int) = (n * resources.displayMetrics.density + .5f).toInt()
internal fun Int.opacity(alpha: Int) = ColorUtils.setAlphaComponent(this, alpha)

/** Only the faceted crystal moves. Neither list layout nor header is animated each frame. */
internal class PrismGlass(context: Context) : FrameLayout(context) {
    private val jewel = ImageView(context).apply {
        setImageResource(R.drawable.lightcrystal)
        scaleType = ImageView.ScaleType.FIT_CENTER
        alpha = .52f
    }
    // The crystal sits directly behind the lower pane, not the header.
    private var paneTop = 0
    fun belowHeader(top:Int){
        if(paneTop==top)return
        paneTop=top
        requestLayout()
    }
    private val sky = Paint()
    private val veil = Paint()
    // Alpha pulses and navigation must not restart the eight-second motion.
    private var driftY=0f
    private val drift=ValueAnimator.ofFloat(0f,1f).apply {
        duration=8000
        repeatCount=ValueAnimator.INFINITE
        interpolator=LinearInterpolator()
        addUpdateListener {
            val range=minOf(context.dp(12).toFloat(),jewel.height*.085f)
            driftY=range*kotlin.math.sin(it.animatedFraction*2*Math.PI).toFloat()
            invalidate()
        }
    }
    private var clear = false
    private var tint = Color.rgb(137,231,218)
    init {
        importantForAccessibility=View.IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS
        setWillNotDraw(false)
        addView(jewel, LayoutParams(-1,-1,Gravity.TOP or Gravity.CENTER_HORIZONTAL))
        frost(false)
    }
    fun color(value: Int) {
        tint = value
        if (width > 0 && height > 0) gradients(width,height)
    }
    private fun gradients(w: Int,h: Int) {
        sky.shader = LinearGradient(0f,0f,0f,h.toFloat(),
            intArrayOf(0xff050c17.toInt(),0xff0a1226.toInt(),0xff040912.toInt()),null,Shader.TileMode.CLAMP)
        veil.shader = RadialGradient(w*.5f,h*.56f,maxOf(w,h)*.46f,
            intArrayOf(0x54675cd5, tint.opacity(18), Color.TRANSPARENT), null, Shader.TileMode.CLAMP)
        invalidate()
    }
    override fun onMeasure(widthMeasureSpec:Int,heightMeasureSpec:Int) {
        val total=MeasureSpec.getSize(heightMeasureSpec)
        val available=(total-paneTop-context.dp(10)).coerceAtLeast(1)
        val params=jewel.layoutParams as LayoutParams
        params.height=(available*.68f).toInt().coerceAtLeast(1)
        params.topMargin=paneTop+(available-params.height)/2
        super.onMeasure(widthMeasureSpec,heightMeasureSpec)
    }
    override fun onSizeChanged(w: Int,h: Int,oldw: Int,oldh: Int) {
        if(w>0 && h>0)gradients(w,h)
    }
    // Translate only the artwork. The background is decorative and must not
    // continually issue bounds-change events to accessibility services.
    override fun dispatchDraw(canvas:Canvas){
        val mark=canvas.save()
        canvas.translate(0f,driftY)
        super.dispatchDraw(canvas)
        canvas.restoreToCount(mark)
    }
    override fun onDraw(c: Canvas) {
        c.drawPaint(sky)
        if(width>0 && height>0)c.drawPaint(veil)
    }
    fun active(visible:Boolean) {
        if(!visible){
            if(drift.isRunning)drift.pause()
            jewel.animate().cancel()
            return
        }
        if(drift.isPaused)drift.resume()
        else if(!drift.isStarted && (Build.VERSION.SDK_INT<26 || ValueAnimator.areAnimatorsEnabled()))drift.start()
        jewel.alpha=if(clear)1f else .63f
    }
    fun frost(uncover:Boolean) {
        clear=uncover
        if(Build.VERSION.SDK_INT>=31){
            val r=context.dp(5).toFloat()
            jewel.setRenderEffect(if(clear)null else RenderEffect.createBlurEffect(r,r,Shader.TileMode.CLAMP))
        }
        jewel.animate().alpha(if(clear)1f else .63f).setDuration(185).start()
    }
    fun pulse() {
        if(clear)return
        jewel.animate().cancel()
        jewel.alpha = 1f
        jewel.animate().alpha(if (clear) 1f else .63f).setDuration(650).start()
    }
    override fun onDetachedFromWindow() { drift.cancel();jewel.animate().cancel();super.onDetachedFromWindow() }
}

/** A visual reveal only, not an authentication gate. Both halves leave the
 * frame and are removed; the foreground consumes no space for a door rail. */
internal fun FrameLayout.partDoors() {
    val doors=LinearLayout(context).apply {
        orientation=LinearLayout.VERTICAL
        isClickable=true
        importantForAccessibility=View.IMPORTANT_FOR_ACCESSIBILITY_NO
    }
    for(i in 0..1) {
        val half=View(context).apply {setBackgroundColor(Color.BLACK)}
        doors.addView(half,LinearLayout.LayoutParams(-1,0,1f))
    }
    addView(doors,-1,-1)
    doors.doOnLayout {
        val distance=(doors.height+1)/2f
        doors.getChildAt(0).animate().translationY(-distance).setDuration(310).start()
        doors.getChildAt(1).animate().translationY(distance).setDuration(310)
            .withEndAction{removeView(doors)}.start()
    }
}

/** The single finder mark is a control, not a tiny scannable code. */
internal class FacetButton(context: Context, private val ink: Int, private val filled: Boolean,
                           private val actionMark:Boolean=false) : View(context) {
    var send=false
        set(value){field=value;invalidate()}
    var refresh=false
        set(value){field=value;invalidate()}
    var minus=false
        set(value){field=value;invalidate()}
    private val p = Paint(Paint.ANTI_ALIAS_FLAG)
    override fun onDraw(canvas: Canvas) {
        val s = context.dp(26)/10f
        canvas.save()
        canvas.translate((width-10*s)/2,(height-10*s)/2)
        canvas.scale(s,s)
        p.color=ink
        p.style=Paint.Style.STROKE
        p.strokeWidth=.83f
        canvas.drawRoundRect(.5f,.5f,9.5f,9.5f,2.3f,2.3f,p)
        if(refresh){
            p.strokeCap=Paint.Cap.ROUND
            p.strokeJoin=Paint.Join.ROUND
            p.strokeWidth=1f
            canvas.drawArc(2.55f,2.55f,7.45f,7.45f,26f,282f,false,p)
            canvas.drawPath(Path().apply {
                moveTo(6.85f,1.92f);lineTo(6.85f,3.78f);lineTo(4.98f,3.78f)
            },p)
        }else if(send){
            p.style=Paint.Style.FILL
            p.pathEffect=CornerPathEffect(.32f)
            canvas.drawPath(Path().apply {
                moveTo(2.22f,2.26f);lineTo(8.2f,5f);lineTo(2.22f,7.74f);lineTo(3.26f,5f);close()
            },p)
            p.pathEffect=null
        }else if(actionMark){
            p.style=Paint.Style.FILL
            canvas.drawRoundRect(2.15f,4.12f,7.85f,5.88f,.46f,.46f,p)
            if(!minus)canvas.drawRoundRect(4.12f,2.15f,5.88f,7.85f,.46f,.46f,p)
        }else{
            p.style=if(filled)Paint.Style.FILL else Paint.Style.STROKE
            p.strokeWidth=.64f
            val a=if(filled)2.64f else 2.94f
            canvas.drawRoundRect(a,a,10-a,10-a,.83f,.83f,p)
        }
        canvas.restore()
    }
}

/** A tap copies, a drag edits hue and lightness. A drag never fires the tap. */
internal fun View.colorGesture(initial: () -> Int, change: (Int,Boolean) -> Unit) {
    val slop=ViewConfiguration.get(context).scaledTouchSlop
    var x=0f; var y=0f; var base=0; var drag=false; var value=0
    setOnTouchListener { view, event ->
        when(event.actionMasked) {
            MotionEvent.ACTION_DOWN -> {
                view.parent?.requestDisallowInterceptTouchEvent(true)
                x=event.rawX; y=event.rawY; base=initial(); drag=false; value=base
                view.isPressed=true
            }
            MotionEvent.ACTION_MOVE -> {
                val dx=event.rawX-x; val dy=event.rawY-y
                if(!drag && dx*dx+dy*dy > slop*slop) {
                    drag=true
                    view.performHapticFeedback(HapticFeedbackConstants.CLOCK_TICK)
                }
                if(drag) {
                    val h=FloatArray(3)
                    ColorUtils.colorToHSL(base,h)
                    h[0]=(h[0]+dx*420f/resources.displayMetrics.widthPixels+720f)%360f
                    h[1]=.87f
                    h[2]=(h[2]-dy/resources.displayMetrics.heightPixels).coerceIn(.57f,1f)
                    value=ColorUtils.HSLToColor(h)
                    // Even the darkest blue must read against smoked glass.
                    while(h[2]<1f && ColorUtils.calculateLuminance(value)<.35){
                        h[2]=minOf(1f,h[2]+.02f)
                        value=ColorUtils.HSLToColor(h)
                    }
                    change(value,false)
                }
            }
            MotionEvent.ACTION_UP -> {
                view.isPressed=false
                view.parent?.requestDisallowInterceptTouchEvent(false)
                if (drag) change(value,true) else view.performClick()
            }
            MotionEvent.ACTION_CANCEL -> {
                view.isPressed=false
                view.parent?.requestDisallowInterceptTouchEvent(false)
                if(drag)change(base,false)
            }
        }
        true
    }
}

/** The exported PNG always has an opaque quiet zone. The on-screen glass
 * admits only a trace of the crystal behind the code to preserve contrast. */
internal class PublicCode(context: Context, val payload: String, tint: Int) : View(context) {
    private val cells = QRCodeWriter().encode(payload, BarcodeFormat.QR_CODE,0,0,
        mapOf(EncodeHintType.CHARACTER_SET to "UTF-8",EncodeHintType.MARGIN to 4))
    private val brush=Paint()
    var color=tint
        set(value) { field=value; invalidate() }
    private fun paint(c: Canvas, side: Int) {
        val n=cells.width
        val step=side/n
        val pad=(side-n*step)/2
        brush.color=color
        for(y in 0 until n)for(x in 0 until n)if(cells[x,y]){
            val l=(pad+x*step).toFloat();val t=(pad+y*step).toFloat()
            c.drawRect(l,t,l+step,t+step,brush)
        }
    }
    override fun onDraw(c: Canvas) {
        val side=minOf(width,height)
        c.translate((width-side)/2f,(height-side)/2f)
        brush.color=0x82051020.toInt()
        val r=context.dp(PRISM_RADIUS_DP).toFloat()
        c.drawRoundRect(0f,0f,side.toFloat(),side.toFloat(),r,r,brush)
        paint(c,side)
    }
    fun copyImage() {
        val side=cells.width*16
        val bitmap=Bitmap.createBitmap(side,side,Bitmap.Config.ARGB_8888)
        try {
            bitmap.eraseColor(0xff091528.toInt()); paint(Canvas(bitmap),side)
            val dir=File(context.cacheDir,"qrcopies").apply { mkdirs() }
            val file=File(dir,"public-${System.nanoTime()}.png")
            file.outputStream().use { check(bitmap.compress(Bitmap.CompressFormat.PNG,100,it)) }
            val uri=FileProvider.getUriForFile(context,context.packageName+".qrfiles",file)
            val clip=ClipData("Public QR",arrayOf("image/png","text/plain"),
                ClipData.Item(payload,null,uri))
            context.getSystemService(ClipboardManager::class.java).setPrimaryClip(clip)
            dir.listFiles()?.filter { it.name.startsWith("public-") && it!=file }
                ?.sortedByDescending { it.lastModified() }?.drop(5)?.forEach { it.delete() }
        } finally { bitmap.recycle() }
    }
}
