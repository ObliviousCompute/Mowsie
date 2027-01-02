package com.mowsie.app

/** Limits are on UTF-8 payload bytes, not Android UTF-16 offsets. */
internal object TextBudget {
    const val NAME=16
    const val QUARK=54
    const val GLUON=QUARK-1
    const val WORM=512
    const val REFERENCE=7+NAME+1+64 // Mowsie:Name:Arc

    fun left(text:CharSequence,limit:Int)=limit-text.toString().encodeToByteArray().size

    // A paste or IME replacement is accepted atomically or not at all.
    fun fits(old:CharSequence,from:Int,to:Int,src:CharSequence,start:Int,end:Int,limit:Int):Boolean {
        if(old.length-(to-from)+(end-start)>limit)return false
        val next=buildString {
            append(old,0,from)
            append(src,start,end)
            append(old,to,old.length)
        }
        return try {
            next.encodeToByteArray(throwOnInvalidSequence=true).size<=limit
        }catch(_:java.nio.charset.CharacterCodingException){false}
    }
}
