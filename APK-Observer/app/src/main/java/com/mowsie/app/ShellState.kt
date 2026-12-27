package com.mowsie.app

/** Snapshot only: seat assignment and persistence belong to the C++ Relic. */
internal data class ShellState(val capacity:Int=5, val seats:Map<String,Boolean> = emptyMap()){
    val count get()=seats.size
    fun reserved(arc:String)=seats[arc]==true
    fun status(row:FacetRow,connected:Boolean):String {
        if(row.blocked)return "Blocked"
        if(row.info=="Excluded")return "Excluded"
        val chosen=reserved(row.arc)
        val role=when {
            chosen -> "Chosen"
            row.arc in seats -> "Transient"
            row.merit=="Pin" -> "Pinned"
            else -> "Available"
        }
        return role+when {
            !connected -> ""
            row.info=="Live" -> " · Live"
            row.arc in seats && row.info=="Ready" -> " · Last known"
            else -> ""
        }
    }
    fun action(arc:String,inside:Boolean):Boolean? {
        if(inside==reserved(arc))return null
        return inside
    }
    companion object {
        fun read(rows:List<String>):ShellState {
            val seats=rows.drop(1).chunked(2).associate { it[0] to (it[1]=="reserved") }
            return ShellState(rows.first().toInt(),seats)
        }
    }
}
