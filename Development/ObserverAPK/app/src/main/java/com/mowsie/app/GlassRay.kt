package com.mowsie.app

import android.graphics.*
import android.view.View
import kotlin.math.*
import kotlin.random.Random

/** One decorative ray for the whole viewport. Never implies a transfer or a
 * network event. The Prism's frame callback is the only animation clock. */
internal class GlassRay {
    private val brush=Paint(Paint.ANTI_ALIAS_FLAG).apply{strokeCap=Paint.Cap.ROUND}
    private val matrix=Matrix()
    private val hues=intArrayOf(0xff808d,0xffad78,0xffe582,0x82ffab,0x70f5ff,0x8dadff,0xbd93ff,0xfa94e8)
    private val halos=Array(hues.size){i->
        RadialGradient(0f,0f,1f,hues[i].opacity(255),hues[i].opacity(0),Shader.TileMode.CLAMP)
    }
    private var index=-1
    private var hue=0
    private var mirrorX=false
    private var mirrorY=false
    private var transpose=false
    private var reverse=false
    private var x=0f
    private var y=0f
    private var width=0f
    private var height=0f
    private var level=Flux.Off
    private var age=0f
    private var start=0L
    private var duration=1L
    private val path get()=Bounce.paths[index]
    private var target:FacetGlass?=null
    val active get()=target!=null

    fun launch(tab:FacetGlass,flux:Flux,random:Random){
        stop()
        index=Bounce.next(index,random)
        hue=random.nextInt(hues.size)
        mirrorX=random.nextBoolean();mirrorY=random.nextBoolean()
        transpose=random.nextInt(4)==0
        reverse=random.nextBoolean()
        level=flux
        start=0L
        duration=(PrismClock.TICK*(if(tab.kind=="Field")1.66 else 1.10)*random.nextDouble(.9,1.1)).toLong()
        age=0f;target=tab;tab.pulse=this
    }
    fun stop(){
        val old=target ?:return
        target=null;old.pulse=null;old.invalidateSelf()
    }
    fun frame(time:Long){
        val tab=target ?:return
        if(start==0L)start=time
        age=(time-start).toFloat()/duration
        if(age>1.24f || !tab.visibleInWindow())stop() else tab.invalidateSelf()
    }
    private fun px(t:Float):Float{
        val f=if(transpose)path.y(t) else path.x(t)
        return width*(if(mirrorX)1f-f else f)
    }
    private fun py(t:Float):Float{
        val f=if(transpose)path.x(t) else path.y(t)
        return height*(if(mirrorY)1f-f else f)
    }
    private fun illuminate(cx:Float,cy:Float,r:Float,alpha:Int){
        val halo=halos[hue]
        matrix.setScale(r,r);matrix.postTranslate(cx,cy)
        halo.setLocalMatrix(matrix)
        brush.shader=halo;brush.style=Paint.Style.FILL;brush.alpha=alpha
    }
    fun draw(c:Canvas,box:RectF,field:Boolean){
        width=box.right+box.left;height=box.bottom+box.top
        val t=age.coerceIn(0f,1f)
        val tip=if(reverse)1f-t else t
        x=px(tip);y=py(tip)
        val life=((1.24f-age)/.24f).coerceIn(0f,1f)
        val size=if(field)1.45f else 1f
        val tail=if(level==Flux.Low).055f else .15f
        val speed=hypot(if(transpose)path.dy*width else path.dx*width,
                        if(transpose)path.dx*height else path.dy*height)
        val span=min(tail,65f*size/speed)
        // Walk the exact contact points as well as the head and tail: no
        // chord cutting across a corner as the trail follows a bounce.
        var u=0f
        val hits=path.contacts
        for(i in 0..hits.size){
            val v=if(i==hits.size)1f else hits[i]
            val a=max(u,if(reverse)tip else tip-span)
            val b=min(v,if(reverse)tip+span else tip)
            if(b>a){
                brush.shader=null;brush.style=Paint.Style.STROKE
                brush.color=hues[hue].opacity((life*38).toInt());brush.strokeWidth=3.4f*size
                c.drawLine(px(a),py(a),px(b),py(b),brush)
                brush.color=hues[hue].opacity((life*125).toInt());brush.strokeWidth=.70f*size
                c.drawLine(px(a),py(a),px(b),py(b),brush)
            }
            u=v
        }
        if(level>=Flux.Normal){
            illuminate(x,y,10f*size,(life*96).toInt());c.drawCircle(x,y,10f*size,brush)
        }
        brush.shader=null;brush.style=Paint.Style.FILL
        brush.color=Color.WHITE.opacity((life*218).toInt());c.drawCircle(x,y,1.3f*size,brush)
    }
    fun reflect(c:Canvas,contour:Path,cut:Path,jewel:Path){
        if(level<Flux.Normal)return
        val a=(249*((1.24f-age)/.24f).coerceIn(0f,1f)).toInt()
        illuminate(x,y,37f,a)
        brush.style=Paint.Style.STROKE;brush.strokeWidth=1.65f
        c.drawPath(contour,brush)
        if(level==Flux.High){
            illuminate(x,y,49f,(a*.61f).toInt()/2)
            brush.style=Paint.Style.STROKE;brush.strokeWidth=.66f
            c.drawPath(cut,brush)
            brush.style=Paint.Style.FILL;c.drawPath(jewel,brush)
        }
    }
}

internal class TabLight(private val host:View,private val wake:()->Unit):Runnable{
    private val ray=GlassRay()
    private val candidates=ArrayList<FacetGlass>()
    private val waves=ArrayList<FacetGlass>()
    private val opal=Opal()
    private var enabled=false
    private var level=Flux.Off
    private var scheduled=false
    private var nextWave=0L
    private val lighting get()=enabled && level!=Flux.Off
    val active get()=ray.active || (lighting && waves.isNotEmpty())

    fun clear(){
        host.removeCallbacks(this);scheduled=false
        ray.stop();candidates.clear()
        for(tab in waves)tab.wave=null
        waves.clear();nextWave=0L
    }
    fun add(tab:FacetGlass){
        when(tab.family){
            GlassFamily.Wave -> {
                tab.phase=(waves.size*2.399963)%31.0
                waves.add(tab)
                if(lighting && waves.size==1)wake()
            }
            GlassFamily.Particle -> {candidates.add(tab);schedule()}
            else -> Unit
        }
    }
    fun configure(on:Boolean,value:Flux){
        if(on==enabled && value==level)return
        enabled=on;level=value;nextWave=0L
        host.removeCallbacks(this);scheduled=false;ray.stop()
        if(!lighting)for(tab in waves){
            if(tab.wave!=null){tab.wave=null;tab.invalidateSelf()}
        }
        schedule()
    }
    private fun schedule(){
        if(!scheduled && lighting && candidates.isNotEmpty()){
            scheduled=true
            host.postDelayed(this,(Bounce.delay(Random.Default)+999_999)/1_000_000)
        }
    }
    override fun run(){
        scheduled=false
        if(!lighting || candidates.isEmpty())return
        if(!ray.active && host.isShown){
            // Reservoir selection: no intermediate list and no offscreen pulses.
            var selected:FacetGlass?=null
            var count=0
            for(tab in candidates)if(tab.visibleInWindow() && Random.nextInt(++count)==0)selected=tab
            if(selected!=null){ray.launch(selected,level,Random.Default);wake()}
        }
        schedule()
    }
    fun frame(now:Long){
        ray.frame(now)
        if(!lighting || waves.isEmpty() || now<nextWave)return
        // About 5/7.5/15 Hz, independent of the number of messages. Vsync is
        // shared with Prism; hidden cards never request a redraw.
        nextWave=now+when(level){Flux.Low->190_000_000L;Flux.High->62_000_000L;else->125_000_000L}
        opal.sample(now,level)
        for(tab in waves)if(tab.visibleInWindow()){
            tab.wave=opal;tab.invalidateSelf()
        }
    }
}
