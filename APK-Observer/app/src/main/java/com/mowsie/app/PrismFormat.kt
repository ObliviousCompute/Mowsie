package com.mowsie.app

/** These labels are for display only. Navigation and JNI always use the full Arc. */
internal fun shortKey(arc:String)=arc.take(8)+"…"+arc.takeLast(8)

internal object SaltInput {
    const val MAX=4_294_967_295L

    data class Edit(val display:String,val caret:Int)

    fun group(number:Long)=String.format(java.util.Locale.US,"%,d",number)
    fun parse(value:CharSequence):Long? {
        val s=value.toString()
        val v=s.replace(",","").toLongOrNull()?:return null
        return v.takeIf{it in 1..MAX && (s==group(it) || s==it.toString())}
    }

    // Accept ungrouped digits or complete comma groups on paste. Never
    // silently turn a negative, fraction or a malformed paste into a payment.
    fun accepts(src:CharSequence):Boolean {
        if(src.length>32)return false
        if(src.all{it in '0'..'9'})return true
        return src.toString().matches(Regex("[0-9]{1,3}(,[0-9]{3})+"))
    }

    // Preserve the number of digits before the caret, not its UTF-16 index.
    // Deleting just a generated comma deletes the adjacent digit in the
    // direction of the key, so backspace cannot get stuck on a separator.
    fun format(value:String,position:Int,commaDeletion:Int=0):Edit {
        val at=position.coerceIn(0,value.length)
        var before=value.take(at).count{it in '0'..'9'}
        var digits=value.filter{it in '0'..'9'}
        val remove=if(commaDeletion<0)before-1 else before
        if(commaDeletion!=0 && remove in digits.indices){
            digits=digits.removeRange(remove,remove+1)
            if(commaDeletion<0)before--
        }
        val trimmed=digits.trimStart('0').ifEmpty{if(digits.isEmpty())"" else "0"}
        before=(before-(digits.length-trimmed.length)).coerceIn(0,trimmed.length)
        val display=trimmed.reversed().chunked(3).joinToString(",").reversed()
        var caret=0
        while(before>0 && caret<display.length)if(display[caret++]!=',')before--
        return Edit(display,caret)
    }
}
