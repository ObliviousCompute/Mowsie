package com.mowsie.app

import androidx.annotation.Keep

/** Serialized on the phone's IO worker. Only the explicit recovery flow handles Crumbs. No raw seed or Scale crosses JNI. */
@Keep
internal object Relic {
    init { System.loadLibrary("mowsie") }
    external fun canonical(input: ByteArray): ByteArray
    external fun open(dir: ByteArray, name: ByteArray, stock: ByteArray, legacyAccent: ByteArray): ByteArray
    external fun flux(): Int
    external fun saveFlux(level: Int): ByteArray
    external fun lights(): Int
    external fun accent(): ByteArray
    external fun saveAccent(color: ByteArray): ByteArray
    external fun offers(): Array<ByteArray>
    external fun pinDefault(id: ByteArray): ByteArray
    external fun shell(): Array<ByteArray>
    external fun reserve(id: ByteArray, value: Boolean): ByteArray
    external fun excludeFromShell(id: ByteArray, value: Boolean): ByteArray
    external fun resizeShell(slots: Int): ByteArray
    external fun crumbs(): ByteArray
    external fun inspect(words: ByteArray): ByteArray
    external fun recover(dir: ByteArray, words: ByteArray, expected: ByteArray, stock: ByteArray): ByteArray
    external fun rows(): Array<ByteArray>
    external fun follow(input: ByteArray): ByteArray
    external fun field(name: ByteArray, currency: ByteArray, supply: Long): ByteArray
    external fun worm(name: ByteArray): ByteArray
    external fun note(id: ByteArray, text: ByteArray): ByteArray
    external fun tails(id: ByteArray): Array<ByteArray>

    external fun feed(): Array<ByteArray>
    external fun rename(name: ByteArray): ByteArray
    external fun merit(id: ByteArray, mode: ByteArray): ByteArray
    external fun pauseProjection(): ByteArray
    external fun poll(): ByteArray
    external fun purge(id: ByteArray, cusp: Int): ByteArray
    external fun sync(id: ByteArray): ByteArray
    external fun scale(id: ByteArray, to: ByteArray): ByteArray
    external fun memoLimit(id:ByteArray,to:ByteArray):Int
    external fun send(id: ByteArray, to: ByteArray, amount: Long, text: ByteArray): ByteArray

    private fun tail(arc:String,sender:String,body:String,kind:String,units:Long?=null)=
        if(kind.startsWith("Quark:"))TailRow(arc,sender,body,ScanProtocol.Recognize(kind.substringAfter(':')),"Quark",units)
        else TailRow(arc,sender,body,if(kind=="Facet")ScanProtocol.Recognize(body) else null,kind,units)

    // Session::Tails(true): resolved Arc if known, display name, body, kind.
    fun history(row:FacetRow)=tails(row.id).map{it.decodeToString()}.chunked(4).map{
        val item=tail(row.arc,it[0],it[2],it[3])
        HistoryBubble(it[1].ifEmpty{shortKey(it[0])},item)
    }

    fun snapshot(): PrismState {
        val facets = rows().map { it.decodeToString() }.chunked(10).map {
            FacetRow(it[0], it[1], it[2], it[3], it[4], it[5], it[6], it[7].toLongOrNull(), it[8], it[9])
        }
        // Session::Feed(true): Arc, sender hint, signed units, original body, kind.
        val tails = feed().map { it.decodeToString() }.chunked(5).map {
            tail(it[0],it[1],it[3],it[4],it[2].toLongOrNull())
        }.asReversed()
        val stock=offers().map{it.decodeToString()}.chunked(2).map{StockScribe(it[0],it[1])}
        return PrismState(facets,tails,stock,ShellState.read(shell().map{it.decodeToString()}))
    }
}

internal data class HistoryBubble(val name:String,val item:TailRow)
internal data class StockScribe(val arc:String,val name:String)
internal data class PrismState(val rows:List<FacetRow>, val feed:List<TailRow>,
                               val stock:List<StockScribe> = emptyList(),val shell:ShellState=ShellState()) {
    // Feed is newest first. A Scale is an invitation, not part of the conversation.
    fun wormPreview(arc:String)=feed.firstOrNull {
        it.arc==arc && it.kind!="Scale" && it.summary.isNotBlank()
    }?.summary
}
internal data class TailRow(val arc:String, val sender:String, val text:String, val facet:ScanIdentity?,
                           val kind:String, val units:Long?) {
    val summary get()=facet?.Name?:text
    fun type(source:FacetRow)=when {
        kind=="Quark" || kind=="Scale" || kind=="AntiMatter" -> kind
        else -> source.kind
    }
    fun preview(source:FacetRow):String {
        if(kind=="Scale")return "Worm invitation"
        if(kind!="Quark" || units==null || units==0L)return summary
        val sign=if(units>0)"+" else "−"
        return (sign+SaltInput.group(kotlin.math.abs(units))+" "+source.currency).trimEnd()
    }
}
internal data class FacetRow(val kind: String, val name: String, val arc: String,
                             val info: String, val share: String, val merit: String,
                             val currency: String, val held: Long?, val mass: String, val continuum:String="") {
    val needsScale get()=kind=="Worm" && info=="Locator"
    val purging get()=kind=="Field" && continuum=="pending"
    val shortArc get() = shortKey(arc)
    val person get() = kind == "Mowsie" || kind == "Scribe"
    val blocked get() = merit == "Block"
    val id get() = arc.encodeToByteArray()
}
