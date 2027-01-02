package com.mowsie.app

import android.graphics.*
import kotlin.math.*

/** Veil B, Melt 50%. The two swells at each fixed position are independent.
 * Distances use half the key as a unit; time is a fraction of the 16 s loop.
 * Shared immutable gradients, no frame bitmaps or camera post-processing. */
internal class Melt(private val density:Float) {
    val paint=Paint(Paint.DITHER_FLAG)
    private val mask=Path()
    private val clip=RectF()
    private val last=RectF()
    private val feather=Paint().apply { xfermode=PorterDuffXfermode(PorterDuff.Mode.DST_IN) }
    private var fadeX:Shader?=null
    private var fadeY:Shader?=null

    // The key's dock has little headroom. Let the last few dp dissolve
    // into the parent rather than shearing off any remaining light.
    private fun fade(a:Float,b:Float,vertical:Boolean):Shader{
        val length=b-a
        val edge=min(.44f,5.5f*density/length)
        val pad=min(edge*.5f,1.5f/length)
        val stops=floatArrayOf(0f,pad,edge,1f-edge,1f-pad,1f)
        val inks=intArrayOf(0,0,Color.BLACK,Color.BLACK,0,0)
        return if(vertical)LinearGradient(0f,a,0f,b,inks,stops,Shader.TileMode.CLAMP)
        else LinearGradient(a,0f,b,0f,inks,stops,Shader.TileMode.CLAMP)
    }

    private class Pulse(val peak:Float,val life:Float,val size:Float,val heat:Float,color:Int){
        val ink=pool(color)
    }
    private class Bank(val x:Float,val y:Float,nx:Float,ny:Float,val phase:Float,
                       base:Int,val first:Pulse,val second:Pulse){
        val ink=pool(base)
        val angle=Math.toDegrees(atan2(ny,nx).toDouble()).toFloat()
    }
    companion object {
        const val PERIOD=16000L
        // Sample the reference's two overlapping Gaussian falloffs once.
        private val stops=FloatArray(17){it/16f}
        private fun pool(rgb:Int):Shader {
            val colors=IntArray(stops.size){i->
                val q=stops[i]*stops[i]*9f
                val v=.724f*exp(-q)+.276f*exp(-.332f*q)
                // Compensate for source-over compositing on dark glass;
                // lift the faint shoulders without raising the peak.
                val a=if(i==16)0 else (255f*1.9f*v/(1f+.9f*v)).roundToInt()
                (a shl 24) or rgb
            }
            return RadialGradient(0f,0f,1f,colors,stops,Shader.TileMode.CLAMP)
        }
        // Position, edge normal, phase, ambient tint, then the two
        // (peak, half-life, size, gain, pigment) samples from study B.
        private val banks=arrayOf(
            Bank(1f,0.137f,1f,0f,4.0027f,0xc51370,
                Pulse(0.0976f,0.3738f,1.1834f,0.861f,0xc1137c),Pulse(0.5939f,0.3701f,1.1006f,0.7359f,0xd3144b)),
            Bank(0.9508f,0.7772f,0.8829f,0.4696f,4.3674f,0xf52b2c,
                Pulse(0.1268f,0.3733f,1.0482f,0.6853f,0xf42a2c),Pulse(0.6623f,0.3289f,1.0095f,1.0779f,0xe01d3e)),
            Bank(0.6203f,0.998f,0.0961f,0.9953f,5.4045f,0xff4625,
                Pulse(0.7263f,0.2734f,1.0992f,0.6571f,0xf92e28),Pulse(0.2914f,0.2631f,1.0004f,0.7133f,0xe72238)),
            Bank(0.085f,1f,0f,1f,4.6126f,0xff5226,
                Pulse(0.6912f,0.31f,0.8725f,0.9048f,0xff6729),Pulse(0.1537f,0.3605f,0.819f,1.0032f,0xff3223)),
            Bank(-0.3999f,1f,0f,1f,0.1636f,0xfc2630,
                Pulse(0.5042f,0.3294f,0.9404f,0.6977f,0xff3e23),Pulse(0.099f,0.277f,1.1186f,1.0806f,0x6d15e0)),
            Bank(-0.9238f,0.8213f,-0.8185f,0.5745f,3.6703f,0xd2145c,
                Pulse(0.7197f,0.2732f,0.9438f,0.783f,0xbc137c),Pulse(0.1918f,0.2901f,0.9056f,0.7802f,0xff3723)),
            Bank(-1f,0.2229f,-1f,0f,4.8221f,0x7714d3,
                Pulse(0.811f,0.2573f,1.078f,0.8088f,0x2d1dfb),Pulse(0.3272f,0.3027f,1.021f,0.6981f,0x5c15f6)),
            Bank(-1f,-0.0867f,-1f,0f,6.2288f,0x4c17f8,
                Pulse(0.713f,0.2993f,1.1216f,0.7809f,0x211ffd),Pulse(0.246f,0.2618f,1.1436f,1.0517f,0x2c1dfb)),
            Bank(-0.9517f,-0.7755f,-0.885f,-0.4655f,2.7801f,0x112dff,
                Pulse(0.5245f,0.248f,0.8128f,1.0468f,0x0c50ff),Pulse(0.0035f,0.2433f,0.7938f,1.0702f,0x6115f0)),
            Bank(-0.6146f,-0.9986f,-0.0825f,-0.9966f,1.0188f,0x0c4fff,
                Pulse(0.1713f,0.3767f,1.0989f,0.9031f,0x0c3fff),Pulse(0.6922f,0.3476f,1.1714f,0.8351f,0x341cfb)),
            Bank(-0.0851f,-1f,0f,-1f,5.0474f,0x0d62ff,
                Pulse(0.8368f,0.2438f,1.1856f,0.962f,0x0d49ff),Pulse(0.4368f,0.3058f,1.1275f,0.7589f,0x0c3cff)),
            Bank(0.3742f,-1f,0f,-1f,4.1033f,0x1d2fff,
                Pulse(0.958f,0.3126f,1.0701f,1.0103f,0x0d5dff),Pulse(0.3684f,0.2622f,1.0874f,0.7528f,0x0f3dff)),
            Bank(0.9326f,-0.8082f,0.8395f,-0.5434f,0.8081f,0x5316ff,
                Pulse(0.2417f,0.3588f,1.1898f,0.7817f,0x2724ff),Pulse(0.7111f,0.2957f,1.1406f,0.8981f,0x4317ff)),
            Bank(1f,-0.3452f,1f,0f,4.2649f,0x8814d6,
                Pulse(0.015f,0.2441f,0.9738f,0.7017f,0x8e14cc),Pulse(0.5649f,0.2399f,0.8365f,1.0858f,0x1734ff))
        )
    }
    private fun dab(c:Canvas,shader:Shader,x:Float,y:Float,r:Float,w:Float,opacity:Float){
        val alpha=opacity.roundToInt().coerceIn(0,255)
        if(alpha==0)return
        val saved=c.save()
        c.translate(x,y)
        c.scale(r*3f,w*3f)
        paint.shader=shader
        paint.alpha=alpha
        c.drawRect(-1f,-1f,1f,1f,paint)
        c.restoreToCount(saved)
    }
    private fun swell(c:Canvas,b:Bank,p:Pulse,t:Float,r:Float,w:Float,alpha:Float){
        val dt=t-p.peak
        val v=(dt-round(dt))/p.life
        if(abs(v)>=1f)return
        val ease=cos(1.5707963f*v)
        val live=ease*ease
        dab(c,p.ink,(-.117f+.101f*live)*r,.027f*sin(b.phase+3.4f*v)*w,
            (.103f+.081f*live)*r*p.size,(.275f+.10f*live)*w*p.size,
            alpha*.176f*live*p.heat)
    }
    fun draw(c:Canvas,bounds:Rect,face:RectF,t:Float,opacity:Int,camera:Boolean,ready:Boolean){
        if(face.isEmpty || opacity==0)return
        val half=min(face.width(),face.height())*.5f
        val r=min(half,34f*density)
        val saved=c.save()
        if(camera){
            // Exclude the rounded viewfinder, even behind the translucent
            // TextureView. Only the outside of the frame is illuminated.
            if(last!=face || clip.left!=bounds.left.toFloat() || clip.top!=bounds.top.toFloat() ||
                clip.right!=bounds.right.toFloat() || clip.bottom!=bounds.bottom.toFloat()){
                last.set(face)
                clip.set(bounds)
                mask.rewind()
                mask.fillType=Path.FillType.EVEN_ODD
                mask.addRect(clip,Path.Direction.CW)
                val radius=(PRISM_RADIUS_DP*density).roundToInt().toFloat()
                mask.addRoundRect(face,radius,radius,Path.Direction.CW)
            }
            c.clipPath(mask)
        }else{
            if(clip.left!=bounds.left.toFloat() || clip.top!=bounds.top.toFloat() ||
                clip.right!=bounds.right.toFloat() || clip.bottom!=bounds.bottom.toFloat()){
                clip.set(bounds)
                fadeX=fade(clip.left,clip.right,false)
                fadeY=fade(clip.top,clip.bottom,true)
            }
            // Limit the temporary surface to the key, not the whole dock.
            c.clipRect(face.left-r,face.top-r,face.right+r,face.bottom+r)
            c.clipRect(bounds)
            c.saveLayer(clip,null)
        }
        val origin=c.save()
        c.translate(face.centerX(),face.centerY())
        // The key is B at 50%; the larger camera and QR panes use 70%.
        val power=opacity*when{camera->1.4f;ready->1.38f;else->1f}
        for(b in banks){
            val mark=c.save()
            val span:Float
            if(camera){
                // Map the banks onto the longer straight sections of the
                // viewfinder. Stretch along the glass, not away from it.
                val side=abs(b.x)>abs(b.y)
                val normal=if(side)b.x else b.y
                val along=(if(side)b.y else b.x)/normal*(half-5f*density)
                c.rotate(if(side){if(normal<0)180f else 0f}else if(normal<0)-90f else 90f)
                c.translate(half,if(side)along else -along)
                span=min(half,1.7f*(half-abs(along)+r*.33f))
            }else{
                c.translate(b.x*half,b.y*half)
                c.rotate(b.angle)
                span=half
            }
            dab(c,b.ink,0f,0f,.132f*r,.316f*span,power*.063f)
            swell(c,b,b.first,t,r,span,power)
            swell(c,b,b.second,t,r,span,power)
            c.restoreToCount(mark)
        }
        c.restoreToCount(origin)
        if(!camera){
            feather.shader=fadeY
            c.drawRect(clip,feather)
            if(face.left-clip.left<r || clip.right-face.right<r){
                feather.shader=fadeX
                c.drawRect(clip,feather)
            }
        }
        c.restoreToCount(saved)
    }
}
