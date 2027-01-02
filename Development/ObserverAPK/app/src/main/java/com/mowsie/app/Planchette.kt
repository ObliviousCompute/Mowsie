package com.mowsie.app

import android.graphics.*
import android.graphics.drawable.Drawable

/** The two points stay small regardless of label width. The TextView still
 * owns the full 48dp target. Nothing encloses or fills the selected word. */
internal class Planchette(tint:Int,private val unit:Float):Drawable(){
    private val inlay=PaneInlay(tint)
    fun accent(color:Int){inlay.accent(color);invalidateSelf()}
    override fun draw(c:Canvas){
        if(bounds.isEmpty || inlay.opacity==0)return
        val scale=minOf(unit,bounds.height()/48f,bounds.width()/26f)
        val n=c.save()
        c.translate(bounds.exactCenterX(),bounds.exactCenterY())
        c.scale(scale,scale)
        // Tuck the points closer than the old 16dp diamonds. Leave
        // room for a larger accessibility font when the row allows it.
        val label=callback as? android.widget.TextView
        val offset=maxOf(14f,(label?.textSize?:0f)*.5f/scale+5f).coerceAtMost(18f)
        // Two more physical pixels on dense displays; keep clear of the
        // lettering on mdpi and scale neither the bottom point nor its axis.
        val tuck=minOf(4f/scale,2.4f)
        c.translate(0f,-offset+tuck)
        inlay.draw(c,PaneInlay.pointer,scale/unit)
        c.translate(0f,offset*2-tuck);c.scale(1f,-1f)
        inlay.draw(c,PaneInlay.pointer,-scale/unit)
        c.restoreToCount(n)
    }
    override fun getAlpha()=inlay.opacity
    override fun setAlpha(alpha:Int){inlay.opacity=alpha;invalidateSelf()}
    override fun setColorFilter(filter:ColorFilter?){inlay.filter=filter;invalidateSelf()}
    @Deprecated("Legacy Drawable API") override fun getOpacity()=PixelFormat.TRANSLUCENT
}
