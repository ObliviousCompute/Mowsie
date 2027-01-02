package com.mowsie.app

/** Pixel coordinates within the workspace, after its two sills. Every
 * square key uses the public QR as its ruler, even on a page without one. */
internal data class FacetPlacement(val top:Int,val side:Int,val foot:Int){
    companion object {
        fun fit(width:Int,height:Int,key:Int,slot:Int,gap:Int,density:Float):FacetPlacement {
            fun dp(n:Int)=(n*density+.5f).toInt()
            val head=dp(54) // 48dp heading and 6dp before the code
            val horizon=(height-key-dp(6))/2
            val limit=height-key-gap-2*slot-dp(16)
            // Prefer the center of the Prism. If the whole stack won't
            // fit, move the projection up before shrinking below 240dp.
            val preferred=maxOf(dp(240),2*(limit-horizon))
            val side=minOf(width.coerceAtLeast(0),dp(278),preferred,
                (limit-head).coerceAtLeast(dp(176)))
            val top=(horizon-side/2).coerceIn(head,maxOf(head,limit-side))
            // On tiny windows the key stays reachable; scroll the QR and
            // both captions together instead of making the QR illegible.
            val foot=(height-key-gap-2*slot-top-side).coerceAtLeast(0)
            return FacetPlacement(top,side,foot)
        }
    }
}
