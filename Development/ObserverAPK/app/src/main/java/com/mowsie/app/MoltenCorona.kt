package com.mowsie.app

import android.graphics.*
import android.graphics.drawable.Drawable
import android.os.SystemClock
import kotlin.math.*

/** Soft, overlapping pigment behind the key. Only the brief lens,
 * etch and Scale effects use the original sweep strokes. */
internal class MoltenCorona(val mode:Mode,private val unit:Float,
                           private val animate:()->Boolean):Drawable(){
    enum class Mode { Idle, Ready, Camera, Open, Etch, Scale }
    private val melt=if(mode==Mode.Idle || mode==Mode.Ready || mode==Mode.Camera)Melt(unit) else null
    // Coordinates relative to the scrolling content, not the screen.
    val aperture=RectF()
    private val brush=Paint(Paint.ANTI_ALIAS_FLAG).apply{style=Paint.Style.STROKE}
    private val rotation=Matrix()
    private val rim=RectF()
    private val colors=intArrayOf(0xffff7626.toInt(),0xffffba68.toInt(),0xffff5027.toInt(),
        0xffff218b.toInt(),0xff651aff.toInt(),0xff155bff.toInt(),0xff68caff.toInt(),
        0xff3127fa.toInt(),0xff9019ff.toInt(),0xffff2979.toInt(),0xffff7626.toInt())
    private val stops=floatArrayOf(0f,.044f,.12f,.18f,.27f,.39f,.448f,.56f,.75f,.87f,1f)
    private val sweep=SweepGradient(0f,0f,colors,stops)
    private var born=-1L
    private var opacity=255
    var centerY:Float?=null
    var keySide=0f
    val duration=when(mode){
        Mode.Idle,Mode.Ready,Mode.Camera -> Melt.PERIOD
        Mode.Scale -> 2300L
        Mode.Open -> 410L
        Mode.Etch -> 450L
    }
    var running=false
        private set
    override fun draw(canvas:Canvas){
        val now=SystemClock.uptimeMillis()
        if(born<0L)born=now
        val key=melt!=null
        running=animate() && (key || now-born<duration)
        if(key || running)paintAt(canvas,if(running)now-born else 0L)
        if(running){
            if(key)(callback as? android.view.View)?.postInvalidateOnAnimation()
            else invalidateSelf()
        }
    }
    fun paintAt(canvas:Canvas,ms:Long){
        if(bounds.isEmpty || (melt==null && ms>=duration))return
        val w=bounds.width().toFloat()
        val h=bounds.height().toFloat()
        val t=(ms%duration).toFloat()/duration
        val cy=centerY?:h*.5f
        val half=min(w,h)*.5f
        if(melt!=null){
            if(mode!=Mode.Camera){
                val r=if(keySide>0)keySide*.5f else half
                val x=bounds.exactCenterX()
                val y=bounds.top+cy
                aperture.set(x-r,y-r,x+r,y+r)
            }
            melt.draw(canvas,bounds,aperture,t,opacity,mode==Mode.Camera,mode==Mode.Ready)
            return
        }
        val saved=canvas.save()
        canvas.translate(bounds.exactCenterX(),bounds.top+cy)
        val angle=if(mode==Mode.Scale)-64f+420f*t else -30f+95f*t
        rotation.setRotate(angle)
        sweep.setLocalMatrix(rotation)
        brush.shader=sweep
        val edge=mode==Mode.Scale
        val radius=when(mode){
            Mode.Scale -> 14f*unit
            Mode.Open -> (.12f+.91f*t*t*(3f-2f*t))*half
            else -> (.1f+.99f*t*(2f-t))*half
        }
        val intensity=when(mode){
            Mode.Scale -> min(1f,t*12f)*(1f-t*t)
            Mode.Open -> .54f*sin(PI.toFloat()*t).pow(2)
            else -> min(1f,.20f+t*7f)*(1f-t).pow(1.25f)
        }
        if(edge)rim.set(-w*.5f+2*unit,-h*.5f+2*unit,w*.5f-2*unit,h*.5f-2*unit)
        val spread=when(mode){
            Mode.Scale->unit*8
            else->half*(.62f-.24f*t)
        }
        // Soft spectrum, narrow incandescent filament, two unequal hot arcs.
        for(i in 0..6){
            val q=1f-i/6f
            brush.strokeWidth=spread*q*q+unit*(if(edge)1.05f else 1.45f)
            brush.alpha=(opacity*intensity*(if(i==6).92f else .07f+.041f*i)).roundToInt()
            if(edge)canvas.drawRoundRect(rim,radius,radius,brush)
            else canvas.drawCircle(0f,0f,radius,brush)
        }
        if(!edge){
            brush.shader=null
            brush.strokeWidth=unit
            brush.color=Color.WHITE
            brush.alpha=(opacity*intensity*.82f).roundToInt()
            rim.set(-radius,-radius,radius,radius)
            canvas.drawArc(rim,angle+9,11f,false,brush)
            canvas.drawArc(rim,angle+156,6f,false,brush)
        }
        canvas.restoreToCount(saved)
    }
    override fun setAlpha(alpha:Int){opacity=alpha;invalidateSelf()}
    override fun getAlpha()=opacity
    override fun setColorFilter(filter:ColorFilter?){brush.colorFilter=filter;melt?.paint?.colorFilter=filter;invalidateSelf()}
    @Deprecated("Legacy Drawable API") override fun getOpacity()=PixelFormat.TRANSLUCENT
}
