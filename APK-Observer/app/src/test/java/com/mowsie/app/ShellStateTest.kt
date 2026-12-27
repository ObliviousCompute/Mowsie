package com.mowsie.app

import org.junit.Assert.*
import org.junit.Test

class ShellStateTest {
    @Test fun reservationIsNotMembership(){
        val s=ShellState.read(listOf("5","one","reserved","two","auto"))
        assertEquals(5,s.capacity)
        assertEquals(2,s.count)
        assertTrue(s.reserved("one"))
        assertFalse(s.reserved("two"))
        assertEquals(false,s.action("one",false))
        assertEquals(true,s.action("two",true))
        assertNull(s.action("two",false))
        assertNull(s.action("one",true))
    }
    @Test fun dragFromOutside(){
        val s=ShellState.read(listOf("10"))
        assertEquals(0,s.count)
        assertEquals(true,s.action("three",true))
        assertNull(s.action("three",false))
    }
}
