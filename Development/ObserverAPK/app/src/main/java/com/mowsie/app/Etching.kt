package com.mowsie.app

/** Local presentation only. A label is never a type discriminator on the wire. */
internal enum class GlassFamily {
    Identity, Wave, Particle, Plain;
    companion object {
        fun of(kind:String)=when(kind){
            "Scribe","Mowsie","Self" -> Identity
            "Worm","Scale" -> Wave
            "Field","Quark","AntiMatter" -> Particle
            else -> Plain
        }
    }
}

internal fun ScanIdentity.label(known:FacetRow?) =
    if(known?.kind=="Scribe" && matches(known)) "Scribe" else Kind

internal data class Etching @JvmOverloads constructor(
    val name:String,val kind:String,val line:String?=null,val memo:String?=null
)

/** A Quark carrying a reference is still a transfer. Never hide it behind the
 * attachment or parse a transfer amount from untrusted prose. */
internal fun TailRow.etching(source:FacetRow,known:FacetRow?=null):Etching {
    if(kind=="Facet" && facet!=null)return Etching(facet.Name,facet.label(known))
    val label=type(source)
    val line=when(label){
        "Quark" -> if(units==null && facet!=null)text else preview(source)
        "Worm" -> summary
        else -> null
    }
    return Etching(source.name,label,line?.takeIf{it.isNotBlank()})
}

/** One layout for the list and its pinned title. A balance is not a
 * movement, so it has no sign. No quantity is invented for a public Arc. */
internal fun FacetRow.pane(wormPreview:String?=null):Etching {
    val line=when(kind){
        "Field" -> held?.let{(SaltInput.group(it)+" "+currency).trimEnd()}
        "Worm" -> wormPreview
        else -> null
    }
    return Etching(name,kind,line)
}

/** Keep the typed Tail for navigation and history. On its collapsed face a
 * transfer is a Field. The memo is optional, never a source for its amount. */
internal fun TailRow.pane(source:FacetRow,known:FacetRow?=null):Etching {
    if(kind!="Quark" || source.kind!="Field")return etching(source,known)
    val lines=messageLines(source)
    val amount=if(units!=null && units!=0L)preview(source) else lines.amount
    // Don't show a raw reference, or repeat an unrecognized native amount.
    val memo=lines.body.takeIf{facet==null && lines.amount!=null && it.isNotBlank()}
        ?.replace('\n',' ')?.replace('\r',' ')
    return Etching(source.name,"Field",amount,memo)
}

internal data class MessageLines(val amount:String?,val body:String)

/** Session::Render supplies grouped quantity, a space, the complete currency
 * and optionally " · " plus a memo. Never split on a dot in the currency,
 * interpret a Worm message as money or use these strings for accounting. */
internal fun TailRow.messageLines(source:FacetRow):MessageLines {
    if(kind=="Quark" && source.kind=="Field" && source.currency.isNotEmpty()){
        val space=text.indexOf(' ')
        if(space>0 && text.startsWith(source.currency,space+1)){
            val end=space+1+source.currency.length
            if(text.length==end)return MessageLines(text,"")
            if(text.startsWith(" · ",end))return MessageLines(text.take(end),text.drop(end+3))
        }
    }
    // Preserve any unexpected native rendering verbatim.
    return MessageLines(null,text)
}
