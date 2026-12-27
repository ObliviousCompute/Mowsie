package com.mowsie.app

/** Public references identify an address; they are not ownership or payment proof. */
internal data class ScanIdentity(val Kind: String, val Name: String, val PublicKey: String, val Text: String) {
    val ShortKey get() = shortKey(PublicKey)
    // A Worm QR locates an existing Worm; it is never a Follow or a Scale.
    val isLocator get() = Kind=="Worm"
    fun matches(row:FacetRow) = PublicKey==row.arc && Kind==when(row.kind){
        "Self","Scribe" -> "Mowsie"
        else -> row.kind
    }
}

internal object ScanProtocol {
    // Phone-only locator for a public routing address. No private material,
    // message history or changes to Relic's public Facet wire vocabulary.
    private val locator=Regex("""Worm:([^:\x00-\x1f\x7f]{1,16}):([a-fA-F0-9]{64})""")
    private fun worm(text:String):ScanIdentity? {
        val (name,key)=locator.matchEntire(text)?.destructured ?: return null
        if(name.isBlank() || !TextBudget.fits("",0,0,name,0,name.length,TextBudget.NAME)
            || key.all{it=='0'})return null
        val arc=key.lowercase()
        return ScanIdentity("Worm",name,arc,"Worm:$name:$arc")
    }
    fun project(row:FacetRow):ScanIdentity? = if(row.kind=="Worm")
        worm("Worm:${row.name}:${row.arc}") else Recognize(row.share)?.takeIf{it.matches(row)}

    fun Recognize(Payload: String): ScanIdentity? {
        if (Payload.length > 1024) return null
        val trimmed=Payload.trim()
        if(trimmed.startsWith("Worm:"))return worm(trimmed)
        val Text = Relic.canonical(Payload.encodeToByteArray()).decodeToString()
        if (Text.isEmpty()) return null
        val (Kind, Name, Arc) = Text.split(':', limit = 3)
        return ScanIdentity(Kind, Name, Arc, Text)
    }
}
