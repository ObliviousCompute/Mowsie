package com.mowsie.app

import android.animation.ValueAnimator
import android.content.ClipData
import android.content.ClipboardManager
import android.content.Context
import android.graphics.*
import android.os.Build
import android.view.*
import android.widget.FrameLayout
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

/** The backdrop is a separate view. No header, list or accessibility tree is
 * animated. Vsync drives the artwork only while a visible effect needs it. */
internal class PrismGlass(context:Context) : View(context), Choreographer.FrameCallback {
    private val sky=Paint()
    private val veil=Paint()
    private val light=PrismLight(resources)
    private val clock=PrismClock()
    private val vsync=Choreographer.getInstance()
    private var frameTime=0L
    private var requested=false
    private var foreground=false
    private var motion=true
    private var paneTop=0
    private var controls=0
    var code:PublicCode?=null
        private set
    private val location=IntArray(2)
    private val tile=Rect()
    private var shielded=true
    private var clear=false
    private var preview=false
    private var docked=false
    // Reserve the three fixed action rows even when the list replaces them.
    // The QR name + Arc need 32dp more clearance below than the title above.
    private val reserve=context.dp(6)+3*context.dp(49)+2*context.dp(9)+context.dp(11)+context.dp(32)
    private val compact=context.dp(200)
    val artHeight:Int get(){
        val room=(height-paneTop-margin).coerceAtLeast(0)
        return (room-reserve).coerceAtLeast(minOf(room,compact))
    }
    private val margin=context.dp(10)
    private var tint=Color.rgb(137,231,218)
    private var choice=Flux.Normal

    init { importantForAccessibility=IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS }

    fun belowHeader(top:Int){
        if(paneTop==top)return
        paneTop=top
        invalidate()
    }
    fun aboveControls(size:Int){
        if(controls==size)return
        controls=size
        if(docked)invalidate()
    }
    fun color(value:Int){
        tint=value
        if(width>0 && height>0)gradients(width,height)
    }
    private fun gradients(w:Int,h:Int){
        sky.shader=LinearGradient(0f,0f,0f,h.toFloat(),
            intArrayOf(0xff050c17.toInt(),0xff0a1226.toInt(),0xff040912.toInt()),null,Shader.TileMode.CLAMP)
        veil.shader=RadialGradient(w*.5f,h*.56f,maxOf(w,h)*.46f,
            intArrayOf(0x54675cd5,tint.opacity(18),Color.TRANSPARENT),null,Shader.TileMode.CLAMP)
        invalidate()
    }
    override fun onSizeChanged(w:Int,h:Int,oldw:Int,oldh:Int){
        if(w>0 && h>0)gradients(w,h)
    }
    fun project(view:PublicCode?){
        code=view
        invalidate()
    }
    fun shield(value:Boolean){
        if(shielded!=value){shielded=value;invalidate()}
    }
    // Work in the backdrop coordinates, not display coordinates. The scroll
    // offset, bars, font scale and extra action rows can differ on every QR.
    private fun projectedTile():Rect?{
        val v=code ?: return null
        if(!v.isAttachedToWindow || v.width==0 || v.height==0)return null
        getLocationInWindow(location)
        val x=location[0]
        val y=location[1]+paneTop
        v.getLocationInWindow(location)
        val l=location[0]-x
        val t=location[1]-y
        tile.set(l,t,l+v.width,t+v.height)
        return tile
    }
    override fun onDraw(c:Canvas){
        c.drawPaint(sky)
        c.drawPaint(veil)
        val mark=c.save()
        c.translate(0f,paneTop.toFloat())
        val available=height-paneTop-margin-(if(docked)controls else 0)
        c.clipRect(margin,0,width-margin,available)
        light.draw(c,clock,frameTime,width,available,clear,artHeight,projectedTile(),shielded)
        c.restoreToCount(mark)
    }
    private fun schedule(){
        val animate=foreground && isAttachedToWindow && windowVisibility==VISIBLE && clock.running()
        if(animate==requested)return
        requested=animate
        if(animate)vsync.postFrameCallback(this) else vsync.removeFrameCallback(this)
    }
    override fun doFrame(nanos:Long){
        requested=false
        if(!foreground || !isAttachedToWindow || windowVisibility!=VISIBLE || !clock.running())return
        if(clock.frameDue(nanos,clear)){
            frameTime=nanos
            clock.sample(nanos,light.routeCount)
            invalidate()
        }
        schedule()
    }
    private fun refresh(){
        // Respect system reduced motion except in the explicit graphics preview.
        clock.configure(if(motion || preview)choice else Flux.Off,preview)
        invalidate()
        schedule()
    }
    fun flux(value:Flux){
        choice=value
        refresh()
    }
    fun traffic(events:Int){
        if(events==0 || !foreground || preview)return
        clock.offer(events)
        schedule()
    }
    fun frost(uncover:Boolean,demo:Boolean,personal:Boolean){
        if(clear==uncover && preview==demo && docked==personal)return
        docked=personal
        clear=uncover
        preview=demo
        refresh()
    }
    fun active(visible:Boolean){
        foreground=visible
        if(!visible)clock.clear()
        motion=Build.VERSION.SDK_INT<26 || ValueAnimator.areAnimatorsEnabled()
        refresh()
    }
    override fun onWindowVisibilityChanged(visibility:Int){
        super.onWindowVisibilityChanged(visibility)
        if(visibility!=VISIBLE)clock.clear()
        schedule()
    }
    override fun onDetachedFromWindow(){
        active(false)
        super.onDetachedFromWindow()
    }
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
internal class FacetButton(context: Context, ink: Int, private val filled: Boolean,
                           private val actionMark:Boolean=false) : View(context) {
    var ink=ink
        set(value){field=value;invalidate()}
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

// One per open Prism. A black or white RGB value cannot carry the last hue.
internal class PrismHue(var degrees: Float = 180f)

/** A tap copies. A drag covers the full color wheel and black-to-white range. */
internal fun View.colorGesture(hue: PrismHue, initial: () -> Int, change: (Int,Boolean) -> Unit) {
    val slop=ViewConfiguration.get(context).scaledTouchSlop
    var x=0f; var y=0f; var base=0; var drag=false; var value=0
    val hsl=FloatArray(3)
    var startHue=0f; var startLight=0f
    setOnTouchListener { view, event ->
        when(event.actionMasked) {
            MotionEvent.ACTION_DOWN -> {
                view.parent?.requestDisallowInterceptTouchEvent(true)
                x=event.rawX; y=event.rawY; base=initial(); drag=false; value=base
                ColorUtils.colorToHSL(base,hsl)
                startHue=if(hsl[1]==0f)hue.degrees else hsl[0]
                startLight=hsl[2]
                view.isPressed=true
            }
            MotionEvent.ACTION_MOVE -> {
                val dx=event.rawX-x; val dy=event.rawY-y
                if(!drag && dx*dx+dy*dy > slop*slop) {
                    drag=true
                    view.performHapticFeedback(HapticFeedbackConstants.CLOCK_TICK)
                }
                if(drag) {
                    val angle=startHue+dx*360f/view.width.coerceAtLeast(1)
                    hsl[0]=((angle%360f)+360f)%360f
                    hsl[1]=1f
                    hsl[2]=(startLight-dy/view.height.coerceAtLeast(1)).coerceIn(0f,1f)
                    value=ColorUtils.HSLToColor(hsl)
                    change(value,false)
                }
            }
            MotionEvent.ACTION_UP -> {
                view.isPressed=false
                view.parent?.requestDisallowInterceptTouchEvent(false)
                if (drag) {
                    hue.degrees=hsl[0]
                    change(value,true)
                } else view.performClick()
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
        brush.color=0xa2051020.toInt()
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
