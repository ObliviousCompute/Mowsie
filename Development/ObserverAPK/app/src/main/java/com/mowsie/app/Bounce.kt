package com.mowsie.app

import kotlin.math.abs

/** A ray travels straight through an unfolded grid. Folding alternate cells
 * back makes incidence and reflection angles agree even on very wide tabs.
 * There is deliberately no engraving geometry in this calculation. */
internal class Bounce(val start:Float,val endX:Float,val endY:Float){
    val dx=endX
    val dy=endY-start
    val contacts:FloatArray
    init {
        val crossings=mutableListOf<Float>()
        for(edge in 1..4){
            if(edge<endX)crossings.add(edge/endX)
            if(edge<endY)crossings.add((edge-start)/dy)
        }
        contacts=crossings.sorted().toFloatArray()
    }
    private fun fold(v:Float)=1f-abs(1f-v%2f)
    fun x(t:Float)=fold(dx*t)
    fun y(t:Float)=fold(start+dy*t)
    companion object {
        // Six opposite-edge exits, three adjacent and one return.
        val paths=arrayOf(
            Bounce(.22f,1f,1.76f),Bounce(.68f,1f,2.21f),
            Bounce(.46f,1f,3.48f),Bounce(.28f,1f,4.30f),
            Bounce(.69f,1f,1.49f),Bounce(.14f,1f,2.72f),
            Bounce(.52f,1.56f,1f),Bounce(.21f,1.52f,2f),
            Bounce(.35f,1.76f,3f),Bounce(.32f,2f,2.24f)
        )
        fun next(last:Int,random:kotlin.random.Random):Int {
            if(last<0)return random.nextInt(paths.size)
            val n=random.nextInt(paths.size-1)
            return if(n>=last)n+1 else n
        }
        fun delay(random:kotlin.random.Random)=
            random.nextLong(PrismClock.TICK,10*PrismClock.TICK+1)
    }
}
