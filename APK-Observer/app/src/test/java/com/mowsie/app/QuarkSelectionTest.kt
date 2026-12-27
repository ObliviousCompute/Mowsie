package com.mowsie.app

import org.junit.Assert.*
import org.junit.Test

class QuarkSelectionTest {
    private val field=FacetRow("Field","Farm","aa".repeat(32),"","","Pin","Bedbugs",500L,"")
    private val to=FacetRow("Mowsie","Pat","bb".repeat(32),"","","Align","",null,"")
    private val order=QuarkSelection(field,to,25)
    private fun state(vararg facets:FacetRow)=PrismState(facets.toList(),emptyList())

    @Test fun noRouteDoesNotConsumeTheDraft(){
        val current=state(field,to)
        assertNotNull(order.unavailable(current,false))
        assertNull(order.unavailable(current,true))
        assertNull(order.unavailable(state(field,to.copy(kind="Scribe")),true))
        assertEquals(25L,order.units)
    }

    @Test fun rechecksLatestBalanceAndAmount(){
        val current=state(field,to)
        assertNull(order.unavailable(state(field.copy(held=25),to),true))
        assertNotNull(order.unavailable(state(field.copy(held=24),to),true))
        assertNotNull(order.unavailable(state(field.copy(held=null),to),true))
        for(n in listOf(-1L,0L,501L)) assertNotNull(QuarkSelection(field,to,n).unavailable(current,true))
    }

    @Test fun neverSubstitutesALookalike(){
        val other=to.copy(arc="bb".repeat(4)+"cc".repeat(24)+"bb".repeat(4))
        assertEquals(to.shortArc,other.shortArc)
        assertNotEquals(to.arc,other.arc)
        assertNotNull(order.unavailable(state(field,other),true))
        assertNull(order.unavailable(state(field,other,to),true))
        assertNotNull(order.unavailable(state(field,to.copy(name="New")),true))
        assertNotNull(order.unavailable(state(field.copy(currency="Other"),to),true))
    }

    @Test fun absentBlockedAndWrongKindCannotSend(){
        for(s in listOf(state(field),state(to),state(field.copy(merit="Block"),to),
            state(field,to.copy(merit="Block")),state(field.copy(kind="Worm"),to),
            state(field,to.copy(kind="Self")))) assertNotNull(order.unavailable(s,true))
    }
}
