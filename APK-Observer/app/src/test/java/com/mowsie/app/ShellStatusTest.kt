package com.mowsie.app

import org.junit.Assert.assertEquals
import org.junit.Test

class ShellStatusTest {
    private val shell=ShellState(5,mapOf("a" to true,"b" to false))
    private val chosen=FacetRow("Scribe","One","a","Live","","Pin","",null,"")

    @Test fun chosenRouteCanBeLiveRememberedOrOffline(){
        assertEquals("Chosen · Live",shell.status(chosen,true))
        assertEquals("Chosen · Last known",shell.status(chosen.copy(info="Ready"),true))
        assertEquals("Chosen",shell.status(chosen,false))
    }
    @Test fun changingMembershipAndExclusions(){
        val auto=chosen.copy(arc="b",merit="Align")
        assertEquals("Automatic · Live",shell.status(auto,true))
        assertEquals("Available",shell.status(auto,false))
        assertEquals("Shell blocked",shell.status(chosen.copy(info="Excluded"),true))
        assertEquals("Blocked",shell.status(chosen.copy(merit="Block"),true))
    }
}
