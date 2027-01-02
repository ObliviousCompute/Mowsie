package com.mowsie.app

import android.content.res.Resources
import android.graphics.*
import kotlin.math.*

/** An authored glass volume, with a separately rotating horizon. The same mesh,
 * five optical ports and small sprite atlas are shared by every identity.
 * All paths are constructed once, never while rendering a frame. */
internal class PrismLight(private val resources:Resources) {
    private fun texture(id:Int)=BitmapFactory.decodeResource(resources,id)
    private val glass=texture(R.drawable.prism_glass)
    private val corona=texture(R.drawable.prism_corona)
    private val frost=texture(R.drawable.prism_frost_glass)
    private val mist=texture(R.drawable.prism_frost_corona)
    private val bloom=texture(R.drawable.prism_bloom)
    private val atlas=texture(R.drawable.prism_light)
    private val paint=Paint(Paint.FILTER_BITMAP_FLAG)
    private val light=Paint(Paint.FILTER_BITMAP_FLAG).apply {
        xfermode=PorterDuffXfermode(PorterDuff.Mode.ADD)
    }
    private val src=Rect()
    private val dst=RectF()
    private var brightness=1f

    // Coordinates are in the unrotated artwork; the beam tips are clipped
    // against the actual viewport, not a particular model of phone.
    private class Point(val x:Float,val y:Float) {
        val radius=hypot(x,y)
        val angle=atan2(y,x)
        fun toward(b:Point)=atan2(b.y-y,b.x-x)
    }
    private class Ray(val a:Point,b:Point,val hue:Int,val from:Float,val to:Float,
                      val energy:Float=1f,val width:Float=1f,offset:Float=0f) {
        val angle=a.toward(b)+offset
        val degrees=Math.toDegrees(angle.toDouble()).toFloat()
        val length=hypot(b.x-a.x,b.y-a.y)
    }
    private val origin=arrayOf(Point(-329f,-666f),Point(426f,-561f),Point(444f,554f),Point(-301f,672f),Point(-424f,123f))
    private val inlet=arrayOf(Point(-163f,-279f),Point(184f,-253.3f),Point(197f,250.2f),Point(-171f,251.8f),Point(-303.7f,44f))
    private val entry=arrayOf(Point(-147f,-153f),Point(175f,-96f),Point(93f,157f),Point(-176f,94f),Point(-177f,-27f))
    private val exit=arrayOf(Point(-93f,-163f),Point(81f,-176f),Point(175f,-54f),Point(160f,109f),Point(-80f,173f))
    private val outlet=arrayOf(Point(-214f,-257f),Point(115f,-297.2f),Point(301.8f,51f),Point(143f,275.6f),Point(-125f,284.2f))
    private val end=arrayOf(Point(-380f,-632f),Point(347f,-653f),Point(461f,186f),Point(230f,695f),Point(-277f,690f))
    private val vertices=arrayOf(Point(-305f,-219f),Point(-104f,-303f),Point(25.5f,-354f),
        Point(320f,-167f),Point(289f,207f),Point(-25.5f,354f),Point(-303f,158f))
    private val inColor=intArrayOf(0,5,6,8,2)
    private val outColor=arrayOf(intArrayOf(2,1,0),intArrayOf(4,6,7),intArrayOf(8,0,1),intArrayOf(0,2,5),intArrayOf(6,4,5))
    private val arrivals=Array(5){i->Ray(inlet[i],origin[i],inColor[i],0f,.197f,1f,1.15f)}
    private val departures=Array(5){i->Array(3){j->
        Ray(outlet[i],end[i],outColor[i][j],.69f,.995f,if(j==1)1f else .84f,
            if(j==1)1.10f else .91f,(j-1)*(if(i==2).205f else .121f))
    }}
    private val entrances=Array(5){i->Ray(inlet[i],entry[i],inColor[i],.197f,.33f,.84f,.89f)}
    private val exits=Array(5){i->Ray(exit[i],outlet[i],outColor[i][1],.565f,.69f,.85f,.96f)}
    private val reflections=Array(10){i->
        val ray=if(i<5)entrances[i] else departures[i-5][1]
        vertices.map {v->Ray(ray.a,v,ray.hue,ray.from,ray.from+.24f,.22f,.79f)}
            .filter { it.length<249f }.toTypedArray()
    }
    private inner class Route(val i:Int,val o:Int) {
        // A near pass skims the rim. A change in state pulls the light closer.
        fun arc(inner:Float):Array<Ray> {
            val a=entry[i];val b=exit[o]
            val delta=b.angle-a.angle
            val sweep=atan2(sin(delta),cos(delta))
            var p=a
            return Array(14){j->
                val u=(j+1)/14f
                val t=a.angle+sweep*u
                val r=inner+((if(u<.5f)a.radius else b.radius)-inner)*(2*u-1)*(2*u-1)
                val next=if(j==13)b else Point(r*cos(t),r*sin(t))
                Ray(p,next,if(j<7)inColor[i] else outColor[o][1],.33f+.235f*j/14,.33f+.235f*u,.61f,.75f)
                    .also{p=next}
            }
        }
        val normal=arc(112f)
        val close=arc(92f)
    }
    private val routes=arrayOf(Route(0,3),Route(4,2),Route(2,0),Route(1,4),Route(3,1),
        Route(4,3),Route(0,2),Route(3,2),Route(4,1),Route(2,4),Route(1,3))
    val routeCount get()=routes.size

    private var leftEdge=0f
    private var rightEdge=0f
    private var top=0f
    private var bottom=0f
    private var rotation=0f
    private fun edge(ray:Ray):Float {
        val px=ray.a.radius*cos(ray.a.angle+rotation)
        val py=ray.a.radius*sin(ray.a.angle+rotation)
        val x=cos(ray.angle+rotation);val y=sin(ray.angle+rotation)
        val dx=if(abs(x)<.0001f)Float.MAX_VALUE else ((if(x>0)rightEdge else leftEdge)-px)/x
        val dy=if(abs(y)<.0001f)Float.MAX_VALUE else ((if(y>0)bottom else top)-py)/y
        // Carry the bright tip a sprite half-width beyond the actual screen.
        return min(dx,dy)+32f
    }
    private fun smooth(value:Float):Float {
        val t=value.coerceIn(0f,1f)
        return t*t*(3-2*t)
    }
    private fun intensity(value:Float){light.alpha=(255f*brightness*value.coerceIn(0f,1f)).roundToInt()}
    private fun beam(c:Canvas,r:Ray,age:Float,length:Float=r.length,inbound:Boolean=false){
        // Sweep a window over a pre-lit strip, rather than recomputing a blur.
        val x0=.87f-age+r.from
        val x1=.87f-age+r.to
        if(x0>=1f || x1<=0f || length<=0f)return
        val left=max(0f,x0);val right=min(1f,x1)
        val k=length/(r.to-r.from)
        val start=if(inbound)-length else 0f
        val h=28f*r.width
        val y=r.hue*56
        src.set((left*384).toInt(),y,ceil(right*384).toInt(),y+56)
        dst.set(start+(left-x0)*k-.28f,-h,start+(right-x0)*k+.28f,h)
        intensity(r.energy)
        val save=c.save()
        c.translate(r.a.x,r.a.y)
        c.rotate(if(inbound)r.degrees+180f else r.degrees)
        c.drawBitmap(atlas,src,dst,light)
        c.restoreToCount(save)
    }
    private fun contact(c:Canvas,p:Point,hue:Int,t:Float,r:Float,gain:Float=1f){
        if(t<-.105f || t>.63f)return
        val z=(t-.068f)/.116f
        intensity(smooth((t+.105f)/.132f)*smooth((.63f-t)/.58f)*(.6f+.76f*exp(-z*z))*gain)
        val x=384+hue%3*112;val y=hue/3*112
        src.set(x,y,x+112,y+112)
        dst.set(p.x-r,p.y-r,p.x+r,p.y+r)
        c.drawBitmap(atlas,src,dst,light)
    }
    private fun refract(c:Canvas,p:PrismClock.Pulse){
        val t=p.age
        if(t>=1.87f)return
        val path=routes[p.route]
        val i=path.i;val o=path.o
        val incoming=p.flags and PrismClock.IN!=0
        val outgoing=p.flags and PrismClock.OUT!=0
        if(incoming){
            val ray=arrivals[i]
            beam(c,ray,t,edge(ray),true)
            beam(c,entrances[i],t)
            for(r in reflections[i])beam(c,r,t)
            contact(c,inlet[i],ray.hue,t-.198f,72f)
            contact(c,entry[i],ray.hue,t-.331f,32f,.62f)
        }
        val arc=if(p.flags and PrismClock.FIELD!=0)path.close else path.normal
        for(j in arc.indices)if(if(j<7)incoming else outgoing)beam(c,arc[j],t)
        if(outgoing){
            beam(c,exits[o],t)
            for(r in departures[o])beam(c,r,t,edge(r))
            for(r in reflections[o+5])beam(c,r,t)
            contact(c,exit[o],exits[o].hue,t-.57f,32f,.65f)
            contact(c,outlet[o],exits[o].hue,t-.691f,85f)
            if(p.glint && t in .32f..1.1f){
                val z=t-.62f
                intensity(.51f*exp(-z*z/.0289f)+.91f*exp(-z*z/.0036f))
                src.set(384,336,688,560)
                dst.set(-27f,-177f,343f,87f)
                c.drawBitmap(atlas,src,dst,light)
            }
        }
    }

    /** No offscreen layer, ray tracing, or runtime blur. The sky, header and
     * controls are separate from this canvas and never move with the glass. */
    fun draw(c:Canvas,clock:PrismClock,now:Long,w:Int,h:Int,clear:Boolean,artHeight:Int,
             code:Rect?,shielded:Boolean,paneTop:Int,safe:Rect){
        val areaWidth=w-safe.left-safe.right
        if(areaWidth<=0 || h<=0 || artHeight<=0)return
        val moving=clock.level.moving
        val tick=(now%(PrismClock.TICK*200)).toDouble()/PrismClock.TICK
        val tilt=if(moving)(-16*cos(PI*tick/100)).toFloat() else 0f
        val turn=if(moving)(3.6*tick).toFloat() else 0f
        // Fit the crystal to the same safe workspace as the controls. Only
        // the beam lengths use all four physical edges, even on a scrolled QR.
        val cy=paneTop+(code?.exactCenterY() ?: (artHeight*.5f))
        val cx=code?.exactCenterX() ?: (safe.left+areaWidth*.5f)
        val scale=min(areaWidth/1080f,artHeight/1150f)
        val k=858f/625f
        rotation=tilt*(PI/180).toFloat()
        leftEdge=-cx/(scale*k)
        rightEdge=(w-cx)/(scale*k)
        top=-cy/(scale*k)
        bottom=(h-cy)/(scale*k)
        brightness=when{shielded->.24f;code!=null->.56f;clear->.86f;else->.59f}
        paint.alpha=when{shielded->90;code!=null->164;clear->218;else->175}
        val mark=c.save()
        c.clipRect(0,0,w,h)
        c.translate(cx,cy)
        c.scale(scale,scale)
        c.rotate(tilt)
        dst.set(-528f,-528f,528f,528f)
        c.drawBitmap(if(shielded)frost else glass,null,dst,paint)
        val ring=c.save()
        c.rotate(turn-tilt)
        dst.set(-220f,-220f,220f,220f)
        c.drawBitmap(if(shielded)mist else corona,null,dst,paint)
        var traffic=0f;var state=0f
        for(p in clock.pulses)if(p.flags!=0){
            if(p.flags and PrismClock.IN!=0){
                val t=p.age-.199f
                traffic=max(traffic,smooth(t/.186f)*smooth((1.975f-t)/1.769f))
            }
            if(p.flags and PrismClock.FIELD!=0){
                val t=p.age-.425f
                state=max(state,smooth(t/.229f)*smooth((2.43f-t)/2.08f))
            }
        }
        // Refresh the strongest envelope. Bursts cannot accumulate white frames.
        val glow=.85f*(.31f*traffic+.91f*state)
        if(glow>.003f){
            intensity(glow)
            val r=220f+7f*state
            dst.set(-r,-r,r,r)
            c.drawBitmap(bloom,null,dst,light)
        }
        c.restoreToCount(ring)
        c.scale(k,k)
        for(p in clock.pulses)if(p.flags!=0)refract(c,p)
        c.restoreToCount(mark)
    }
}
