package com.mowsie.app

/** Only repeated optical reads are suppressed. Paste and the picker are
 * deliberate inputs. Several misses avoid rearming on one dropped frame. */
internal class ScanGate(private var dismissed:String?){
    private var misses=0
    fun accept(found:ScanIdentity?):Boolean{
        if(found==null){
            if(dismissed!=null && ++misses>=3)dismissed=null
            return false
        }
        misses=0
        return found.PublicKey!=dismissed
    }
}
