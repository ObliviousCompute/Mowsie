package com.mowsie.app

/** A menu slot describes an existing operation. Opening the menu never performs one. */
internal enum class FacetAction { Reveal, Recover, Flux, Pin, Block, Scale, Sync, Shun, Purge }
internal data class FacetSlot(val action:FacetAction,val label:String=action.name,val enabled:Boolean=true)
internal fun facetMenu(row:FacetRow,own:Boolean):List<FacetSlot> = buildList {
    if(own){
        add(FacetSlot(FacetAction.Reveal))
        add(FacetSlot(FacetAction.Recover))
        add(FacetSlot(FacetAction.Flux))
        return@buildList
    }
    add(FacetSlot(FacetAction.Pin,if(row.merit=="Pin")"Unpin" else "Pin",!row.blocked))
    add(FacetSlot(FacetAction.Block,if(row.blocked)"Unblock" else "Block"))
    when(row.kind){
        "Worm" -> add(FacetSlot(FacetAction.Scale,enabled=!row.blocked && !row.needsScale))
        "Scribe" -> add(FacetSlot(FacetAction.Shun,if(row.info=="Excluded")"Allow" else "Shun",!row.blocked))
        "Field" -> {
            add(FacetSlot(FacetAction.Sync,enabled=!row.blocked && !row.purging))
            add(FacetSlot(FacetAction.Purge,if(row.purging)"Purge requested" else "Purge",
                !row.blocked && !row.purging && row.held!=null))
        }
    }
}
