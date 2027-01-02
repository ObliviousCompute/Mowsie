package com.mowsie.app

import android.graphics.*
import android.graphics.drawable.Drawable
import androidx.core.graphics.ColorUtils
import kotlin.math.min

// Shared foreground wash, including the header. At high transmission it
// still separates text from the fully drawn lines passing behind the plate.
internal fun foregroundWash(w:Float,h:Float,flux:Flux):LinearGradient {
    fun ink(rgb:Int,alpha:Int)=rgb.opacity(flux.glassAlpha(alpha))
    return LinearGradient(0f,0f,w*.19f,h,intArrayOf(ink(0x1b354f,241),
        ink(0x122740,239),ink(0x0a192d,238)),null,Shader.TileMode.CLAMP)
}

// Pane-local, fixed under the stage, scrolling content and controls.
internal class ObserverEtching @JvmOverloads constructor(tint:Int,private val unit:Float,
        private val header:Boolean=false,private val showEye:Boolean=true,
        private val pupil:Float=41f*unit):Drawable(){
    private val inlay=PaneInlay(tint)
    fun accent(color:Int){inlay.accent(color);invalidateSelf()}
    private var first=Float.NaN
    private var last=Float.NaN
    private var left:PaneInlay.Cut?=null
    private var right:PaneInlay.Cut?=null
    private var scale=unit

    // Use the two real label centers. In particular, odd widths can give
    // Worms a different pixel remainder from Etching. Account for RTL too.
    fun align(a:Float,b:Float){
        val lo=minOf(a,b);val hi=maxOf(a,b)
        if(first==lo && last==hi)return
        first=lo;last=hi
        onBoundsChange(bounds)
        invalidateSelf()
    }
    override fun onBoundsChange(b:Rect){
        if(b.isEmpty)return
        scale=minOf(unit,b.width()/322f,b.height()/(if(header)106f else 146f))
        if(!header)return
        val inset=unit*4
        val fallback=inset+(b.width()-2*inset)/8f
        val a=if(first.isNaN())fallback else first
        val z=if(last.isNaN())fallback else b.width()-last
        left=PaneInlay.pendant(a/scale)
        right=if(a==z)left else PaneInlay.pendant(z/scale)
    }

    override fun draw(canvas:Canvas){
        if(bounds.width()<unit*160 || bounds.height()<unit*56 || inlay.opacity==0)return
        val sy=if(header)scale else -scale
        for(side in 0..1){
            val cut=if(!header)PaneInlay.orbit else (if(side==0)left else right)?:continue
            val n=canvas.save()
            val inset=if(header)0f else 12f*unit
            canvas.translate(if(side==0)bounds.left+inset else bounds.right-inset,
                if(header)bounds.top.toFloat() else bounds.bottom-8f*unit)
            canvas.scale(if(side==0)scale else -scale,sy)
            inlay.draw(canvas,cut,sy/unit)
            canvas.restoreToCount(n)
        }
        if(!header && (!showEye || bounds.height()<unit*96))return
        val n=canvas.save()
        val k=if(header)unit else min(.61f*unit,bounds.width()*.00145f)
        canvas.translate(bounds.exactCenterX(),bounds.top+(if(header)7f*unit else pupil-k*PaneInlay.EYE_LIFT))
        canvas.scale(k,k)
        inlay.draw(canvas,if(header)PaneInlay.crest else PaneInlay.eye,k/unit)
        canvas.restoreToCount(n)
    }
    override fun getAlpha()=inlay.opacity
    override fun setAlpha(alpha:Int){inlay.opacity=alpha;invalidateSelf()}
    override fun setColorFilter(filter:ColorFilter?){inlay.filter=filter;invalidateSelf()}
    @Deprecated("Legacy Drawable API") override fun getOpacity()=PixelFormat.TRANSLUCENT
}

/** The lettering is a separate layer. All static paths are measured in dp
 * and cut once per size; only the passing light changes with a frame. */
internal class FacetGlass @JvmOverloads constructor(val kind:String,private val detail:Boolean,tint:Int,
            private val unit:Float,private val bubble:Boolean=false,private val own:Boolean=false,
            private val flux:Flux=Flux.Normal):Drawable(){
    val family=GlassFamily.of(kind)
    private val ink=ColorUtils.blendARGB(0xffc5d3fc.toInt(),tint,.50f)
    private val plate=Paint(Paint.ANTI_ALIAS_FLAG)
    private val pen=Paint(Paint.ANTI_ALIAS_FLAG)
    private val inlay=PaneInlay(tint,pen)
    private val frame=RectF()
    private val contour=Path()
    private val cut=Path()
    private val jewel=Path()
    private val viewport=Rect()
    fun visibleInWindow():Boolean{
        val v=callback as? android.view.View ?:return false
        return v.isShown && v.isAttachedToWindow && v.getLocalVisibleRect(viewport)
    }
    var pulse:GlassRay?=null
    var wave:Opal?=null
    var phase=0.0
    override fun onBoundsChange(b:Rect){
        val w=b.width()/unit;val h=b.height()/unit
        if(w<2f || h<2f)return
        frame.set(.45f,.45f,w-.45f,h-.45f)
        // Pinned surfaces belong to the same plane as the header.
        val pinned=detail
        val start=when{
            detail -> 0xf0254260.toInt()
            bubble && own -> 0xdd182f4a.toInt()
            else -> 0xd41d3654.toInt()
        }
        val end=when{
            detail -> 0xed101d35.toInt()
            bubble && !own -> 0xc512263f.toInt()
            else -> 0xb8091931.toInt()
        }
        fun glass(color:Int)=color.opacity(flux.glassAlpha(Color.alpha(color)))
        plate.shader=if(pinned)foregroundWash(w,h,flux)
            else LinearGradient(0f,0f,w*.18f,h,glass(start),glass(end),Shader.TileMode.CLAMP)
        contour.rewind();contour.addRoundRect(frame,14.5f,14.5f,Path.Direction.CW)
        ArcaneEtching.fit(kind,bubble,w,h,cut,jewel)
    }
    override fun draw(c:Canvas){
        val n=c.save()
        c.translate(bounds.left.toFloat(),bounds.top.toFloat());c.scale(unit,unit)
        val opacity=inlay.opacity
        plate.alpha=opacity
        c.drawPath(contour,plate)
        val ray=pulse
        val light=wave
        if(ray!=null || light!=null){
            val clip=c.save();c.clipPath(contour)
            light?.draw(c,frame,phase)
            ray?.draw(c,frame,kind=="Field")
            c.restoreToCount(clip)
        }
        pen.style=Paint.Style.STROKE
        pen.color=ink.opacity(51*opacity/255);pen.strokeWidth=.75f
        c.drawPath(contour,pen)
        // Engrave after the wash, before the local glint and lettering.
        if(!cut.isEmpty)inlay.draw(c,cut,jewel)
        ray?.reflect(c,contour,cut,jewel)
        c.restoreToCount(n)
    }
    override fun getAlpha()=inlay.opacity
    override fun setAlpha(alpha:Int){inlay.opacity=alpha;invalidateSelf()}
    override fun setColorFilter(filter:ColorFilter?){plate.colorFilter=filter;pen.colorFilter=filter}
    @Deprecated("Legacy Drawable API") override fun getOpacity()=PixelFormat.TRANSLUCENT
}

/** Mirror a short beaded lance on each side of the actual label. The text
 * owns all its space, even when the system font is scaled up. */
internal class ScribeWings(tint:Int,private val unit:Float):Drawable(){
    private val inlay=PaneInlay(tint)
    private companion object {
        val wing=PaneInlay.Cut(
            "M2 0 L11 -4 L18 0 L11 4 Z M18 0 H46 M24 0 Q31 -7 38 0",
            "M24 0 Q31 7 38 0 M49 0 H58",
            "M5 0 L11 -2 L15 0 L11 2 Z"
        ).apply{
            ring(31f,0f,3.1f)
            star(46f,0f,2.8f)
            bead(11f,0f,1.1f);bead(20.5f,0f,.9f);bead(54f,0f,1.35f);bead(61f,0f,.85f)
        }
    }
    override fun draw(c:Canvas){
        val label=callback as? android.widget.TextView ?:return
        val half=label.paint.measureText(label.text,0,label.text.length)*.5f
        drawSides(c,half)
    }
    internal fun drawSides(c:Canvas,half:Float){
        val gap=half+unit*9
        val k=minOf(unit,(bounds.width()*.5f-gap-10*unit)/63f)
        if(k<unit*.55f)return
        for(side in 0..1){
            val direction=if(side==0)-1f else 1f
            val mark=c.save()
            c.translate(bounds.exactCenterX()+direction*gap,bounds.exactCenterY())
            c.scale(direction*k,k)
            inlay.draw(c,wing,k/unit)
            c.restoreToCount(mark)
        }
    }
    override fun getAlpha()=inlay.opacity
    override fun setAlpha(alpha:Int){inlay.opacity=alpha;invalidateSelf()}
    override fun setColorFilter(filter:ColorFilter?){inlay.filter=filter;invalidateSelf()}
    @Deprecated("Legacy Drawable API") override fun getOpacity()=PixelFormat.TRANSLUCENT
}
