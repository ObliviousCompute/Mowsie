package com.mowsie.app

/** Bind submission to the displayed Field, recipient and amount, never to a short label. */
internal class QuarkSelection(val field:FacetRow,val recipient:FacetRow,val units:Long){
    fun unavailable(state:PrismState,routed:Boolean):String? {
        val current=state.rows.firstOrNull{it.arc==field.arc}
        val target=state.rows.firstOrNull{it.arc==recipient.arc}
        return when {
            current?.kind!="Field" || current.currency!=field.currency || current.name!=field.name ->
                "Field changed. Reopen it to send."
            target==null || !target.person || target.name!=recipient.name ->
                "Recipient changed. Choose a recipient again."
            current.purging -> "Waiting for a replacement Singularity."
            current.blocked || target.blocked -> "Blocked Facet. Nothing sent."
            units !in 1L..(current.held?:0L) -> "Check your amount and balance."
            !routed -> "No Scribe route yet. Nothing sent."
            else -> null
        }
    }

    // Serialized worker only. A second dispatch of this same selection cannot pay twice.
    private var admitted=false
    fun send(memo:ByteArray){
        check(!admitted) { "Already sent." }
        Relic.send(field.id,recipient.id,units,memo)
        admitted=true
    }
}
