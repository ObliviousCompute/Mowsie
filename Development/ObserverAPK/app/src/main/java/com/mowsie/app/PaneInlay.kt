package com.mowsie.app

import android.graphics.*
import androidx.core.graphics.ColorUtils
import androidx.core.graphics.PathParser

internal fun sentInk(accent:Int)=ColorUtils.blendARGB(0xffafc5dc.toInt(),accent,.34f).opacity(223)

/** One translucent silver treatment across the pane, cursor and cards.
 * Only the brush changes during a color drag, never the geometry. */
internal class PaneInlay @JvmOverloads constructor(tint:Int,
        private val pen:Paint=Paint(Paint.ANTI_ALIAS_FLAG)) {
    private var silver=0
    private var jewel=0
    init {
        pen.strokeCap=Paint.Cap.ROUND;pen.strokeJoin=Paint.Join.ROUND
        accent(tint)
    }
    fun accent(color:Int){
        // Keep the silver glint but let the chosen hue dominate the cuts.
        silver=ColorUtils.blendARGB(0xffeff5ff.toInt(),color,.72f)
        jewel=ColorUtils.blendARGB(0xffeff5ff.toInt(),color,.9f)
    }
    var opacity=255
    var filter:ColorFilter?
        get()=pen.colorFilter
        set(value){pen.colorFilter=value}

    class Cut(lines:String,fine:String,stones:String){
        val main=PathParser.createPathFromPathData(lines)
        val hair=PathParser.createPathFromPathData(fine)
        val accents=PathParser.createPathFromPathData(stones)
        val beads=Path()
        fun bead(x:Float,y:Float,r:Float)=beads.addCircle(x,y,r,Path.Direction.CW)
        fun star(x:Float,y:Float,r:Float)=with(accents){
            moveTo(x,y-r)
            quadTo(x+r*.18f,y-r*.15f,x+r,y);quadTo(x+r*.18f,y+r*.15f,x,y+r)
            quadTo(x-r*.18f,y+r*.15f,x-r,y);quadTo(x-r*.18f,y-r*.15f,x,y-r)
            close()
        }
        fun ring(x:Float,y:Float,r:Float){
            accents.addCircle(x,y,r,Path.Direction.CW)
            hair.addCircle(x,y,r*.75f,Path.Direction.CW)
            bead(x-r,y,.95f);bead(x+r,y,.95f)
            star(x,y-r,2.15f);star(x,y+r,2.15f)
        }
    }
    fun draw(canvas:Canvas,cut:Cut,scaleY:Float=1f)=
        engrave(canvas,cut.main,cut.beads,cut.hair,cut.accents,scaleY,
            opacity*2/5)

    // Outline + beads alone suffice for a tab. The pane may also carry
    // finer lines and stones. All cuts have the same relief and line weights.
    fun draw(canvas:Canvas,main:Path,beads:Path,hair:Path?=null,stones:Path?=null,scaleY:Float=1f)=
        engrave(canvas,main,beads,hair,stones,scaleY,opacity/2)

    // Dim only the engraving, never the glass, labels or tap targets.
    private fun engrave(canvas:Canvas,main:Path,beads:Path,hair:Path?,stones:Path?,scaleY:Float,alpha:Int){
        val weight=1f/kotlin.math.abs(scaleY)
        pen.style=Paint.Style.STROKE
        // Use the same fine cut as the scrollable panes, including the eye.
        pen.strokeWidth=1.05f*weight
        pen.color=0xff020a18.toInt().opacity(82*alpha/255)
        canvas.drawPath(main,pen)
        if(stones!=null)canvas.drawPath(stones,pen)
        val n=canvas.save();canvas.translate(0f,-.28f/scaleY)
        if(hair!=null){
            pen.strokeWidth=.46f*weight;pen.color=silver.opacity(104*alpha/255)
            canvas.drawPath(hair,pen)
        }
        pen.strokeWidth=.56f*weight;pen.color=silver.opacity(136*alpha/255)
        canvas.drawPath(main,pen)
        if(stones!=null){
            pen.strokeWidth=.65f*weight;pen.color=jewel.opacity(166*alpha/255)
            canvas.drawPath(stones,pen)
        }
        pen.style=Paint.Style.FILL;pen.color=silver.opacity(153*alpha/255)
        canvas.drawPath(beads,pen)
        canvas.restoreToCount(n)
    }

    companion object {
        // The old diamond is still, over the profile name.
        val crest=Cut(
            "M-3.2 0C-6.5 0 -7.5 -1.5 -11 -.6M3.2 0C6.5 0 7.5 -1.5 11 -.6",
            "M-1.6 .75Q-3.7 2.2 -7.3 .8M1.6 .75Q3.7 2.2 7.3 .8",
            "M0 -3.2Q.6 -.6 3.4 0Q.6 .6 0 3.8Q-.6 .6 -3.4 0Q-.6 -.6 0 -3.2Z"
        ).apply{
            bead(0f,0f,.68f);bead(-8.7f,1.2f,.55f);bead(8.7f,1.2f,.55f)
        }
        // A single taper. The three pearls replace the inner outline.
        val pointer=Cut(
            "M-10 2.1Q-6.4 2.2 -3.2 .88 M10 2.1Q6.4 2.2 3.2 .88",
            "",
            "M-8 2.1C-4.2 1.6 -1.6 -.8 0 -4.4C1.6 -.8 4.2 1.6 8 2.1"
        ).apply{
            bead(-2.14f,1.77f,.59f);bead(0f,.48f,.9f);bead(2.14f,1.77f,.59f)
        }

        // D. The scrolls flex with the outer tab; the ring, chain and
        // terminal bead all sit exactly x dp from the corresponding edge.
        fun pendant(x:Float)=Cut(
            "M8 43V28Q8 8 28 8H104M11 35Q11 11 33 11H52Q69 11 74 8"+
            "M8 10C10 19 17 25 27 23C35 21 34 13 28 14C24 15 25 20 28 19"+
            "M13 33C14 46 8 49 8 59",
            "M8 25C4 15 16 6 31 6H56M13 19C7 27 24 42 21 50M16 50C24 45 27 54 21 54Q20 53 21 52"+
            "M74 8Q86 13 100 7H110",
            "M8 8L14 10L16 16L10 14ZM8 9L18 18M8 33V55"
        ).apply{
            main.moveTo(12f,15f);main.cubicTo(13f,39f,x*.54f+4f,41f,x-8.2f,28f)
            main.moveTo(20f,16f);main.cubicTo(x-16f,10f,x,14f,x,20f)
            main.moveTo(x,36f);main.lineTo(x,42f)
            main.moveTo(x,20f);main.cubicTo(x+2f,9f,x+18f,18f,x+28f,8f)
            hair.moveTo(22f,34f);hair.cubicTo(24f,39f,x-12f,42f,x-7f,32f)
            hair.moveTo(x+8f,26f);hair.quadTo(x+10f,19f,x+19f,16f)
            hair.moveTo(x,20f);hair.cubicTo(x-8f,22f,x-12f,17f,x-9f,15f)
            hair.quadTo(x-6f,13f,x-6f,16f)
            accents.moveTo(x,12f);accents.lineTo(x,21f)
            ring(x,28f,8.2f);ring(12f,40f,4.7f);star(x,28f,2.7f)
            star(x,14f,3f);star(x,41.8f,3.4f);star(8f,56f,3f);star(x+35f,8f,4f)
            bead(x,47.3f,.83f);bead(x,50f,.53f);bead(x,52.5f,.35f)
            bead(8f,61f,.89f);bead(8f,64.5f,.62f);bead(8f,67f,.32f)
            bead(x-13f,42f,.87f);bead(x-17f,43.2f,.66f);bead(x-20.7f,42.6f,.48f)
            bead(x+11f,24f,.92f);bead(x+14f,21.8f,.76f);bead(x+17f,20f,.52f);bead(x+21f,18f,.34f)
            bead(x+46f,12f,.7f);bead(x+49f,12f,.46f);bead(x+52f,12f,.32f)
        }
        // Lift in artwork units (~6 physical pixels on the Pixel). Both
        // three-bead wings curve back to the original column centerline.
        const val EYE_LIFT=4f
        val eye=Cut(
            "M-3 18L0 25L3 18L0 12Z",
            "",""
        ).apply{
            val wing=PathParser.createPathFromPathData(
                "M31 0l4 -2 4 2 -4 2Z M24 11A26.4 26.4 0 0 1 0 26.4M21 9A23 23 0 0 1 0 23"+
                "M18 9Q8 13 0 29M10 15L12 20M16 12L19 15")
            hair.addPath(wing);hair.addPath(wing,Matrix().apply{setScale(-1f,1f)})
            accents.addPath(PathParser.createPathFromPathData(
                "M-14 0C-9 -1.2 -6.8 -5.75 0 -5.75S9 -1.2 14 0C9 1.2 6.8 5.75 0 5.75S-9 1.2 -14 0Z"+
                "M7 -5.65Q13 -2.65 18 -2.8M7 5.65Q13 2.65 18 2.8M-7 -5.65Q-13 -2.65 -18 -2.8"+
                "M-7 5.65Q-13 2.65 -18 2.8M-14 0H-19M14 0H19"),Matrix().apply{setScale(1.66f,1.66f)})
            main.addCircle(0f,0f,3.9f*1.66f,Path.Direction.CW)
            bead(0f,0f,1.6f*1.66f)
            fun pair(x:Float,r:Float){
                val t=(x-39f)/22f
                val y=EYE_LIFT*t*t*(3f-2f*t)
                bead(-x,y,r);bead(x,y,r)
            }
            pair(45f,1.65f);pair(53f,1.14f);pair(61f,.82f)
            bead(0f,-19f,1.85f);bead(0f,-28f,1.3f);bead(0f,-36f,.88f)
            bead(0f,36f,2.05f);bead(0f,45f,1.5f);bead(0f,53f,1f)
        }

        // A: the original diagonal orbit and its shorter upright.
        val orbit=Cut(
            "M9 38V28Q9 9 29 9H84M12 32Q12 12 34 12H46Q56 12 66 9"+
            "M12 40Q12 16 34 15C40 15 47 18 45 21C43 24 39 21 41 19Q42 18 43 19"+
            "M25 23Q28 15 35 15M9 43V34C9 27 12 23 13 19M9 31Q13 35 9 40Q5 35 9 31Z"+
            "M14 19C10 38 9 48 12 48Q16 44 13 41M12 18Q13 26 16 33C18 37 16 43 15 40"+
            "M9 46V61Q9 54 13 52Q10 52 9 46",
            "M34 13Q50 14 56 13C69 11 74 4 84 9Q76 12 71 9M84 9H99",
            "M64 9Q69 9 71 5Q73 9 78 9Q73 9 71 13Q69 9 64 9Z"
        ).apply{
            bead(71f,9f,1.06f);bead(54f,16f,.92f);bead(57.7f,15f,.71f)
            bead(61f,14f,.5f);bead(63.6f,13f,.32f)
            bead(89f,11.8f,.73f);bead(92f,11.8f,.5f);bead(94.4f,11.8f,.34f)
            bead(9f,35.5f,.83f);bead(9f,46f,.77f);bead(9f,49f,.5f)
            bead(12f,56f,.74f);bead(12f,59f,.57f);bead(12f,62f,.36f)
            val angle=Matrix().apply{setRotate(45f);postTranslate(16f,16f)}
            main.addPath(PathParser.createPathFromPathData(
                "M-10 0H23M-5 0Q-2 -1 -1 -4Q0 -1 3 0Q0 1 -1 4Q-2 1 -5 0Z"+
                "M10 -9.5V9.5M7 0Q9 -.6 10 -3Q10.8 -.5 13 0Q10.7 .8 10 3Q9 .9 7 0Z"),angle)
            hair.addPath(PathParser.createPathFromPathData(
                "M20 0C19 -6 15 -10 10 -10C4 -10 6 -14 8 -13M20 0C19 6 15 10 10 10C4 10 6 14 8 13"),angle)
            val center=23.071068f
            accents.addCircle(center,center,6.4f,Path.Direction.CW)
            hair.addCircle(center,center,4.7f,Path.Direction.CW)
            beads.addPath(Path().apply{
                addCircle(10f,-6.4f,.95f,Path.Direction.CW);addCircle(10f,6.4f,.95f,Path.Direction.CW)
                addCircle(25f,0f,1.15f,Path.Direction.CW);addCircle(28.6f,0f,.75f,Path.Direction.CW)
                addCircle(31.2f,0f,.45f,Path.Direction.CW)
            },angle)
        }
    }
}
