package com.mowsie.app

import android.graphics.Bitmap
import android.graphics.Canvas
import android.view.MotionEvent
import android.view.View
import android.widget.FrameLayout
import android.widget.ImageView
import android.widget.ScrollView
import androidx.core.view.ViewCompat

/** The lift stays above the scrolling Shell, but below the fixed title and
 * controls. No other window, clipboard or system drag target sees a Facet. */
internal class ShellDrag(private val layer:FrameLayout,private val scroll:ScrollView,
                         private val shell:View,private val rail:View,
                         private val available:()->Boolean,private val move:(String,Boolean)->Unit){
    private var source:View?=null
    private var lift:ImageView?=null
    private val point=IntArray(2)
    private val origin=IntArray(2)
    private val unit=layer.resources.displayMetrics.density
    private var x=0f
    private var y=0f
    private var dx=0f
    private var dy=0f
    val active get()=source!=null

    private fun destination():Boolean? {
        if(x<0 || x>=layer.width || y<0 || y>=rail.top)return null
        shell.getLocationOnScreen(point)
        val left=point[0]-origin[0]
        val top=point[1]-origin[1]
        // A near miss along the sides must not release a seat.
        if(x<left || x>=left+shell.width)return null
        return y>=top && y<top+shell.height
    }
    private val follow=object:Runnable {
        override fun run(){
            if(!active)return
            if(!layer.isAttachedToWindow || !available()){cancel();return}
            val edge=44*unit
            val speed=when {
                y<edge -> y-edge
                y>rail.top-edge -> y-rail.top+edge
                else -> 0f
            }
            if(speed!=0f)scroll.scrollBy(0,(speed.coerceIn(-edge,edge)/5).toInt())
            shell.isActivated=destination()==true
            layer.postOnAnimation(this)
        }
    }
    fun cancel(){
        layer.removeCallbacks(follow)
        source?.parent?.requestDisallowInterceptTouchEvent(false)
        source?.alpha=1f
        source=null
        lift?.let{layer.removeView(it);it.setImageDrawable(null)}
        lift=null
        shell.isActivated=false
    }
    fun bind(body:View,card:View,arc:String,action:String,chosen:Boolean){
        ViewCompat.addAccessibilityAction(body,action){_,_->
            if(!available())false else {move(arc,!chosen);true}
        }
        body.setOnLongClickListener {
            if(active || !available() || !body.isAttachedToWindow || !body.isPressed || card.width<=0 || card.height<=0)return@setOnLongClickListener false
            val holder=body.parent ?:return@setOnLongClickListener false
            layer.getLocationOnScreen(origin)
            card.getLocationOnScreen(point)
            holder.requestDisallowInterceptTouchEvent(true)
            val picture=Bitmap.createBitmap(card.width,card.height,Bitmap.Config.ARGB_8888)
            card.draw(Canvas(picture))
            source=card
            lift=ImageView(layer.context).also {
                it.importantForAccessibility=View.IMPORTANT_FOR_ACCESSIBILITY_NO
                it.setImageBitmap(picture)
                layer.addView(it,1,FrameLayout.LayoutParams(card.width,card.height))
                it.x=(point[0]-origin[0]).toFloat()
                it.y=(point[1]-origin[1]).toFloat()
                dx=x-it.x;dy=y-it.y
                it.scaleX=1.025f;it.scaleY=1.025f
            }
            card.alpha=.24f
            layer.postOnAnimation(follow)
            true
        }
        body.setOnTouchListener { _,e->
            if(e.actionMasked==MotionEvent.ACTION_DOWN)layer.getLocationOnScreen(origin)
            x=e.rawX-origin[0];y=e.rawY-origin[1]
            if(source!==card)return@setOnTouchListener false
            when(e.actionMasked){
                MotionEvent.ACTION_MOVE -> lift?.let{it.x=x-dx;it.y=y-dy}
                MotionEvent.ACTION_UP -> {
                    val inside=destination()
                    cancel()
                    if(inside!=null && available())move(arc,inside)
                }
                MotionEvent.ACTION_CANCEL,MotionEvent.ACTION_POINTER_DOWN -> cancel()
            }
            // Allow View to finish its own long-click and pressed state.
            false
        }
    }
}
