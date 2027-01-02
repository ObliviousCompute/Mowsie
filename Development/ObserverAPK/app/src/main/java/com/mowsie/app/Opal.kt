package com.mowsie.app

import android.graphics.*
import kotlin.math.*

/** One shared pool of soft caustics. Their velocities and aspect ratios
 * differ. Each changes hue only at its dark point, never as a hard cut.
 * Shaders stay fixed: the canvas moves, not a bitmap or the letters. */
internal class Opal {
    private val stains=intArrayOf(0x39e6d4,0x9971ff,0xeb70c7,0xffb766,0x77e9ac,0x70abff,0xe890ff).map{
        val tint=it.opacity(255)
        Paint(Paint.ANTI_ALIAS_FLAG).apply{
            shader=RadialGradient(0f,0f,1f,
                intArrayOf(tint,tint.opacity(161),tint.opacity(49),tint.opacity(0)),
                floatArrayOf(0f,.32f,.68f,1f),Shader.TileMode.CLAMP)
        }
    }
    private var seconds=0.0
    private var strength=0
    fun sample(now:Long,level:Flux){
        seconds=now*1e-9
        strength=when(level){Flux.Off->0;Flux.Low->11;Flux.Normal->18;Flux.High->25}
    }
    fun draw(c:Canvas,box:RectF,phase:Double){
        if(strength==0)return
        val w=box.width()
        val h=box.height()
        val time=seconds+phase*4.1
        for(i in 0..2){
            val t=time*(.84+i*.17)+i*7.27
            val cycle=t/8.8
            val whole=floor(cycle).toInt()
            val glow=sin(PI*(cycle-whole))
            val wash=stains[(whole+2*i)%stains.size]
            wash.alpha=(strength*glow*glow).roundToInt()
            if(wash.alpha==0)continue
            val u=sin(.38*t+phase)
            val v=cos(.27*t+phase*.47)
            val x=w*(.2+.30*i+.18*u).toFloat()
            val y=h*(.49+.33*v).toFloat()
            val n=c.save()
            c.translate(x,y)
            c.rotate((19*sin(.21*t)+9*v).toFloat())
            c.scale(w*(.42+.16*v).toFloat(),h*(.67+.22*u).toFloat())
            c.drawCircle(0f,0f,1f,wash)
            c.restoreToCount(n)
        }
    }
}
