package com.mowsie.app

/** Public references identify an address; they are not ownership or payment proof. */
internal data class ScanIdentity(val Kind: String, val Name: String, val PublicKey: String, val Text: String) {
    val ShortKey get() = shortKey(PublicKey)
    // A public Worm Arc never grants access to its messages.
    val isLocator get() = Kind=="Worm"
    fun matches(row:FacetRow) = PublicKey==row.arc && Kind==when(row.kind){
        "Self","Scribe" -> "Mowsie"
        else -> row.kind
    }
}

internal object ScanProtocol {
    fun project(row:FacetRow):ScanIdentity? =
        Recognize(if(row.kind=="Worm")"Worm:"+row.name+":"+row.arc else row.share)?.takeIf{it.matches(row)}

    fun Recognize(Payload: String): ScanIdentity? {
        if (Payload.length > 1024) return null
        val bytes=try{Payload.encodeToByteArray(throwOnInvalidSequence=true)}
            catch(_:java.nio.charset.CharacterCodingException){return null}
        val Text = Relic.canonical(bytes).decodeToString()
        if (Text.isEmpty()) return null
        val first=Text.indexOf(':')
        val last=Text.lastIndexOf(':')
        if(first<=0 || last<=first)return null
        val name=Text.substring(first+1,last)
        if(name.isBlank())return null
        return ScanIdentity(Text.substring(0,first),name,Text.substring(last+1),Text)
    }
}
