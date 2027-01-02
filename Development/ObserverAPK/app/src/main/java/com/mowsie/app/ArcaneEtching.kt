package com.mowsie.app

import android.graphics.Matrix
import android.graphics.Path
import kotlin.math.min

/**
 * Two free-standing columns per card. Keep the short beaded shoulders;
 * nothing runs out to the corners. Cache the master cuts in dp and
 * fit them to a card only when its bounds change.
 */
internal object ArcaneEtching {
    private class Mark(build:Mark.()->Unit) {
        val line=Path()
        val dots=Path()
        init { build() }

        fun bead(x:Float,y:Float,r:Float)=dots.addCircle(x,y,r,Path.Direction.CW)
        fun axis(a:Float,b:Float){
            line.moveTo(0f,a);line.lineTo(0f,b)
        }
        // Four concave facets, with a hollow center rather than a solid star.
        fun star(y:Float,rx:Float,ry:Float){
            val dx=rx*.24f;val dy=ry*.24f
            line.moveTo(0f,y-ry)
            line.quadTo(dx,y-dy,rx,y);line.quadTo(dx,y+dy,0f,y+ry)
            line.quadTo(-dx,y+dy,-rx,y);line.quadTo(-dx,y-dy,0f,y-ry)
            line.close()
        }
        fun pair(draw:Path.(Float)->Unit){
            line.draw(-1f);line.draw(1f)
        }
        fun pendant(){
            star(-26f,3.5f,4f)
            star(26f,3.5f,4f)
        }
    }

    // One half-spandrel. The beading follows its concave inner edge.
    private val shoulder=Mark {
        line.moveTo(0f,0f);line.cubicTo(3f,3f,9f,1.4f,20f,1.4f)
        line.moveTo(0f,0f);line.cubicTo(3f,7f,6f,2.2f,16f,2.2f)
        line.moveTo(0f,0f);line.cubicTo(1.5f,4f,7.6f,9.2f,9.5f,6.1f)
        line.cubicTo(10.5f,4.5f,7.8f,4.3f,7.9f,5.9f)
        bead(11.3f,5.25f,1.05f);bead(14.45f,4.2f,.79f)
        bead(17.2f,3.6f,.56f);bead(19.55f,3.4f,.35f)
    }
    private val quiet=Mark {
        line.moveTo(0f,0f);line.cubicTo(2f,3.7f,7f,1.5f,18f,1.5f)
        bead(7.3f,4.5f,.91f);bead(10.7f,3.55f,.68f)
        bead(13.8f,3.1f,.5f);bead(16.1f,2.9f,.34f)
    }
    private val mowsie=Mark {
        pendant()
        axis(-22f,-6f);star(-1f,4f,5f)
        pair { s->
            moveTo(0f,-1f)
            cubicTo(3*s,-12f,16*s,-18f,19*s,-9f)
            cubicTo(21*s,-1f,10*s,0f,12*s,-7f)
            cubicTo(13*s,-9f,16*s,-8f,15*s,-6f)
            moveTo(0f,-1f);cubicTo(7*s,-11f,15*s,-15f,18*s,-10f)
        }
        bead(0f,9f,.61f);bead(0f,12.9f,.92f);bead(0f,18f,1.95f)
        axis(20f,22f)
    }
    private val scribe=Mark {
        pendant()
        pair { s->
            moveTo(0f,-13f)
            cubicTo(3*s,-28f,19*s,-26f,17*s,-14f)
            cubicTo(16*s,-7f,7*s,-8f,8*s,-14f)
            cubicTo(8.6f*s,-17f,13*s,-17f,12*s,-14f)
            moveTo(0f,-13f);cubicTo(5*s,-25f,15*s,-24f,17*s,-17f)
            bead(4.1f*s,-7.4f,.84f);bead(3.3f*s,-4f,.59f);bead(2.5f*s,-1.3f,.39f)
        }
        axis(-22f,-13f);axis(-13f,22f)
    }
    private fun orbit(double:Boolean)=Mark {
        pendant()
        axis(-22f,-19f);star(-16.5f,2.45f,2.5f)
        line.addCircle(0f,0f,14f,Path.Direction.CW)
        if(double)line.addCircle(0f,0f,11.65f,Path.Direction.CW)
        bead(-14f,0f,1.23f);bead(14f,0f,1.23f)
        star(16.5f,2.45f,2.5f);axis(19f,22f)
    }
    private val field=orbit(true)
    private val quark=orbit(false)
    private fun vault(triple:Boolean)=Mark {
        pair { s->
            moveTo(0f,-30f);cubicTo(5*s,-23f,10*s,-11f,10*s,0f)
            cubicTo(10*s,11f,5*s,23f,0f,30f)
            moveTo(0f,-30f);cubicTo(3*s,-20f,8*s,-10f,8*s,0f)
            cubicTo(8*s,10f,3*s,20f,0f,30f)
        }
        if(triple){
            star(-11f,3.1f,4.3f);star(0f,3.5f,4.6f);star(11f,3.1f,4.3f)
        }else{
            star(0f,4.25f,6.9f);bead(0f,-13f,1.16f);bead(0f,13f,1.16f)
        }
    }
    private val worm=vault(true)
    private val scale=vault(false)

    // Two copies at the top and two at the bottom. The size of the pin and
    // the distance to its rim are independent of the number of lines of text.
    private val diamond=Mark { star(4.45f,3.85f,4.45f) }
    private val ring=Mark { line.addCircle(0f,5.15f,3.75f,Path.Direction.CW) }

    fun fit(kind:String,bubble:Boolean,w:Float,h:Float,line:Path,dots:Path){
        line.rewind();dots.rewind()
        val family=GlassFamily.of(kind)
        if(family==GlassFamily.Plain || w<112f || h<32f)return
        val symbol=when{
            bubble -> if(family==GlassFamily.Particle)ring else diamond
            kind=="Scribe" -> scribe
            kind=="Field" -> field
            kind=="Quark" || kind=="AntiMatter" -> quark
            kind=="Worm" -> worm
            kind=="Scale" -> scale
            else -> mowsie
        }
        val m=Matrix()
        fun place(mark:Mark,x:Float,y:Float,sx:Float,sy:Float){
            m.setScale(sx,sy);m.postTranslate(x,y)
            line.addPath(mark.line,m);dots.addPath(mark.dots,m)
        }
        val rim=2.1f
        val half=h*.5f-rim
        val span=min(w/330f,1.08f)
        val size=if(bubble)span else min(span,half/30f)
        // The same thirds line up through the stack, including the
        // four small sockets on message bubbles of any height.
        val x=w/3f
        for(side in 0..1){
            val spine=if(side==0)x else w-x
            if(!bubble)place(symbol,spine,h*.5f,size,size)
            for(edge in 0..1){
                val y=if(edge==0)rim else h-rim
                val down=if(edge==0)1f else -1f
                val brace=if(bubble || (edge==0 && kind=="Scribe"))quiet else shoulder
                place(brace,spine,y,size,down*size)
                place(brace,spine,y,-size,down*size)
                if(bubble){
                    place(symbol,spine,y,1f,down)
                }else if(half>30f*size){
                    // Extend the suspension, not the circles, at large fonts.
                    line.moveTo(spine,y);line.lineTo(spine,h*.5f-down*30f*size)
                }
            }
        }
    }
}
