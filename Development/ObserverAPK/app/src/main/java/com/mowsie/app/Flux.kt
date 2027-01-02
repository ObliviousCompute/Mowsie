package com.mowsie.app

/** The ordinals are stored in the local [Glass] section. Do not reorder. */
internal enum class Flux(val covered:Int, val exposed:Int, val moving:Boolean,
                         private val transmission:Float) {
    Off(0,0,false,0f), Low(15,30,false,.36f), Normal(15,30,true,1f), High(30,60,true,1.45f);

    // Scale the light coming through, not the lettering or relief above it.
    fun glassAlpha(normal:Int)=255-((255-normal)*transmission+.5f).toInt().coerceIn(0,255)
}

/** Local display clock. Session.Lights supplies a bitset, never packets or identities.
 * Events in the same interval coalesce. Four slots cover the longest glow envelope.
 * The preview is independent of the session; closing it discards every synthetic event. */
internal class PrismClock {
    companion object {
        const val TICK=655_360_000L // Hex::Flux<5>, in ns
        const val IN=1
        const val OUT=2
        const val FIELD=4
    }
    class Pulse {
        var flags=0
        var route=0
        var age=0f
        var glint=false
        var start=0L
    }
    val pulses=Array(4){Pulse()}
    private var nextFrame=0L
    private var cursor=0
    private var next=0L
    private var pending=0
    private var sequence=0
    private var preview=false
    private var lastRoute=-1
    var level=Flux.Normal
        private set

    fun clear(){
        for(p in pulses)p.flags=0
        pending=0
        next=0L
        nextFrame=0L
        sequence=0
    }
    fun configure(value:Flux, demo:Boolean){
        if(demo!=preview || value==Flux.Off)clear()
        nextFrame=0L
        level=value
        preview=demo
    }
    fun offer(flags:Int){
        if(!preview && level!=Flux.Off)pending=pending or flags
    }
    fun running():Boolean = level!=Flux.Off &&
        (level.moving || preview || pending!=0 || pulses.any{it.flags!=0})

    /** Target the selected rate on top of vsync; never catch up by drawing
     * extra frames when the device cannot meet it. */
    fun frameDue(nanos:Long,exposed:Boolean,tabActive:Boolean=false):Boolean{
        if(level==Flux.Off || (!running() && !tabActive) || nanos+1_000_000L<nextFrame)return false
        val fps=if(exposed)level.exposed else level.covered
        val period=1_000_000_000L/fps
        nextFrame=(if(nextFrame==0L || nanos-nextFrame>=period)nanos else nextFrame)+period
        return true
    }
    fun sample(now:Long, routes:Int){
        if(level==Flux.Off)return
        if(now>=next && (preview || pending!=0)){
            // No replay of missed intervals after a pause or a dropped frame.
            val start=if(next>0L && now-next<TICK/5)next else now
            next=start+TICK
            val p=pulses[cursor]
            cursor=(cursor+1)%pulses.size
            p.flags=if(preview)IN or OUT or (if(sequence%7==2)FIELD else 0) else pending
            pending=0
            p.start=start
            var route=kotlin.random.Random.nextInt(routes)
            if(route==lastRoute)route=(route+1)%routes
            lastRoute=route
            p.route=route
            p.glint=sequence%67==18 && (p.flags and OUT)!=0
            sequence++
        }
        for(p in pulses)if(p.flags!=0){
            p.age=(now-p.start).toFloat()/TICK
            if(p.age>=3f)p.flags=0
        }
    }
}
