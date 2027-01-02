package com.mowsie.app

import android.animation.ValueAnimator
import android.content.ClipData
import android.content.ClipboardManager
import android.content.Context
import android.content.Intent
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
    val tabs=TabLight(this){schedule()}
    private val vsync=Choreographer.getInstance()
    private var frameTime=0L
    private var requested=false
    private var foreground=false
    private var motion=true
    private var workspaceTop=0
    private val safe=Rect()
    private val paneTop get()=safe.top+workspaceTop
    fun safeArea(left:Int,top:Int,right:Int,bottom:Int){
        if(safe.left==left && safe.top==top && safe.right==right && safe.bottom==bottom)return
        safe.set(left,top,right,bottom)
        invalidate()
    }
    private var controls=0
    var code:View?=null
        private set
    private val location=IntArray(2)
    private val tile=Rect()
    private var shielded=true
    private var clear=false
    private var preview=false
    private var docked=false
    // The public QR and the camera share the same measured projection.
    private val reserve=context.dp(120)
    val allowsMotion get()=motion && foreground && choice!=Flux.Off
    private val compact=context.dp(200)
    val artHeight:Int get(){
        val room=(height-safe.bottom-paneTop-margin).coerceAtLeast(0)
        val spare=if(clear || docked)controls else reserve
        return (room-spare).coerceAtLeast(minOf(room,compact))
    }
    private val margin=context.dp(10)
    private var tint=Color.rgb(137,231,218)
    private var choice=Flux.Normal

    init { importantForAccessibility=IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS }

    fun belowHeader(top:Int){
        if(workspaceTop==top)return
        workspaceTop=top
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
    fun project(view:View?){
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
        light.draw(c,clock,frameTime,width,height,clear,artHeight,projectedTile(),shielded,paneTop,safe)
    }
    private fun schedule(){
        val visible=foreground && isAttachedToWindow && windowVisibility==VISIBLE
        tabs.configure(visible,clock.level)
        val animate=visible && (clock.running() || tabs.active)
        if(animate==requested)return
        requested=animate
        if(animate)vsync.postFrameCallback(this) else vsync.removeFrameCallback(this)
    }
    override fun doFrame(nanos:Long){
        requested=false
        if(!foreground || !isAttachedToWindow || windowVisibility!=VISIBLE || (!clock.running() && !tabs.active))return
        // The single bouncing ray follows display vsync, not the 15 Hz
        // covered Prism. TabLight budgets the slower waves independently.
        if(tabs.active)tabs.frame(nanos)
        if(clock.frameDue(nanos,clear,tabs.active) && clock.running()){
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
        if(visible)motion=if(Build.VERSION.SDK_INT>=26)ValueAnimator.areAnimatorsEnabled()
            else android.provider.Settings.Global.getFloat(context.contentResolver,
                android.provider.Settings.Global.ANIMATOR_DURATION_SCALE,1f)>0f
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
internal class FacetButton(context: Context, private var ink: Int, private val filled: Boolean,
                           private val large:Boolean=false,private val send:Boolean=false,
                           private val minus:Boolean=false) : View(context) {
    private val p = Paint(Paint.ANTI_ALIAS_FLAG)
    fun tint(color:Int){
        ink=color
        invalidate()
    }
    override fun onDraw(canvas: Canvas) {
        val s = (if(large)minOf(width,height)*.58f else context.dp(26).toFloat())/10f
        canvas.save()
        canvas.translate((width-10*s)/2,(height-10*s)/2)
        canvas.scale(s,s)
        p.color=ink
        p.style=Paint.Style.STROKE
        p.strokeWidth=.83f
        canvas.drawRoundRect(.5f,.5f,9.5f,9.5f,2.3f,2.3f,p)
        if(send){
            p.style=Paint.Style.FILL
            p.pathEffect=CornerPathEffect(.32f)
            canvas.drawPath(Path().apply {
                moveTo(2.22f,2.26f);lineTo(8.2f,5f);lineTo(2.22f,7.74f);lineTo(3.26f,5f);close()
            },p)
            p.pathEffect=null
        }else if(minus){
            p.style=Paint.Style.FILL
            canvas.drawRoundRect(2.15f,4.12f,7.85f,5.88f,.46f,.46f,p)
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

/** Delay the single copy until a second tap is ruled out. Before a hold
 * the ScrollView may intercept a swipe; after the latch even a slow drag works. */
internal fun View.colorGesture(hue:PrismHue,initial:()->Int,share:()->Unit,change:(Int,Boolean)->Unit) {
    val config=ViewConfiguration.get(context)
    val timeout=ViewConfiguration.getDoubleTapTimeout().toLong()
    var x=0f;var y=0f;var lastX=0f;var lastY=0f
    var held=false;var dragged=false;var canceled=false;var second=false;var pending=false
    var base=0;var value=0
    var startHue=0f;var startLight=0f
    val hsl=FloatArray(3)
    val copy=Runnable {
        pending=false
        if(isAttachedToWindow && isShown && hasWindowFocus())performClick()
    }
    val hold=Runnable {
        if(!canceled && isPressed && isAttachedToWindow){
            held=true
            parent?.requestDisallowInterceptTouchEvent(true)
            performHapticFeedback(HapticFeedbackConstants.LONG_PRESS)
        }
    }
    fun finish(){
        removeCallbacks(hold)
        isPressed=false
        parent?.requestDisallowInterceptTouchEvent(false)
    }
    addOnAttachStateChangeListener(object:View.OnAttachStateChangeListener{
        override fun onViewAttachedToWindow(v:View)=Unit
        override fun onViewDetachedFromWindow(v:View){removeCallbacks(copy);removeCallbacks(hold)}
    })
    setOnTouchListener { view,e->
        when(e.actionMasked){
            MotionEvent.ACTION_DOWN->{
                x=e.rawX;y=e.rawY
                val dx=x-lastX;val dy=y-lastY
                val span=config.scaledDoubleTapSlop
                second=pending && dx*dx+dy*dy<=span*span
                if(pending){
                    removeCallbacks(copy);pending=false
                    if(!second)view.performClick()
                }
                held=false;dragged=false;canceled=false;isPressed=true
                base=initial();value=base
                ColorUtils.colorToHSL(base,hsl)
                startHue=if(hsl[1]==0f)hue.degrees else hsl[0]
                startLight=hsl[2]
                postDelayed(hold,ViewConfiguration.getLongPressTimeout().toLong())
            }
            MotionEvent.ACTION_MOVE->if(!canceled){
                val dx=e.rawX-x;val dy=e.rawY-y
                if(!held && dx*dx+dy*dy>config.scaledTouchSlop*config.scaledTouchSlop){
                    canceled=true;finish()
                }else if(held && (dragged || dx*dx+dy*dy>=1f)){
                    dragged=true
                    val angle=startHue+dx*360f/width.coerceAtLeast(1)
                    hsl[0]=((angle%360f)+360f)%360f
                    hsl[1]=1f
                    hsl[2]=(startLight-dy/height.coerceAtLeast(1)).coerceIn(0f,1f)
                    value=ColorUtils.HSLToColor(hsl)
                    change(value,false)
                }
            }
            MotionEvent.ACTION_UP->{
                finish()
                if(!canceled)when {
                    dragged->{hue.degrees=hsl[0];change(value,true)}
                    held->Unit
                    second->share()
                    else->{pending=true;lastX=x;lastY=y;postDelayed(copy,timeout)}
                }
            }
            MotionEvent.ACTION_POINTER_DOWN, MotionEvent.ACTION_CANCEL->{
                if(!canceled && dragged)change(base,false)
                canceled=true;finish()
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
    private fun imageUri(): android.net.Uri {
        val side=cells.width*16
        val bitmap=Bitmap.createBitmap(side,side,Bitmap.Config.ARGB_8888)
        try {
            bitmap.eraseColor(0xff091528.toInt()); paint(Canvas(bitmap),side)
            val dir=File(context.cacheDir,"qrcopies").apply { mkdirs() }
            val file=File(dir,"public-${System.nanoTime()}.png")
            file.outputStream().use { check(bitmap.compress(Bitmap.CompressFormat.PNG,100,it)) }
            val uri=FileProvider.getUriForFile(context,context.packageName+".qrfiles",file)
            dir.listFiles()?.filter { it.name.startsWith("public-") && it!=file }
                ?.sortedByDescending { it.lastModified() }?.drop(5)?.forEach { it.delete() }
            return uri
        } finally { bitmap.recycle() }
    }
    fun copyImage() {
        val clip=ClipData("Public QR",arrayOf("image/png","text/plain"),
            ClipData.Item(payload,null,imageUri()))
        context.getSystemService(ClipboardManager::class.java).setPrimaryClip(clip)
    }
    fun shareImage() {
        val uri=imageUri()
        val send=Intent(Intent.ACTION_SEND).apply {
            type="image/png"
            putExtra(Intent.EXTRA_STREAM,uri)
            clipData=ClipData.newRawUri("Public QR",uri)
            addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
        }
        context.startActivity(Intent.createChooser(send,null))
    }
}
