package com.mowsie.app

/** Bind submission to the displayed Field, recipient and amount, never to a short label. */
internal class QuarkSelection(val field:FacetRow,val recipient:FacetRow,val units:Long){
    fun unavailable(state:PrismState,routed:Boolean):String? {
        val current=state.rows.firstOrNull{it.arc==field.arc}
        val target=state.rows.firstOrNull{it.arc==recipient.arc}
        return when {
            current?.kind!="Field" || current.currency!=field.currency || current.name!=field.name ->
                "Reopen this Field."
            target==null || !target.person || target.name!=recipient.name ->
                "Choose a recipient again."
            current.purging -> "Field updating."
            current.blocked || target.blocked -> "Facet blocked."
            units !in 1L..(current.held?:0L) -> "Check the amount."
            !routed -> "No Scribe available."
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
