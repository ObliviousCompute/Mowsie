package com.mowsie.app

import org.junit.Assert.*
import org.junit.Test

class PrismFormatTest {
    @Test fun maxAndBoundaries(){
        for(v in listOf(1L,999L,1000L,12345L,1_000_000L,1_000_000_000L,SaltInput.MAX)){
            val pretty=SaltInput.group(v)
            assertEquals(v,SaltInput.parse(pretty))
            assertEquals(v,SaltInput.parse(v.toString()))
            assertEquals(SaltInput.Edit(pretty,pretty.length),SaltInput.format(v.toString(),v.toString().length))
        }
        assertEquals("4,294,967,295",SaltInput.group(SaltInput.MAX))
        for(bad in listOf("0","","1,00","1.5","1,000.01","-1","4,294,967,296","4294967296"))
            assertNull(SaltInput.parse(bad))
    }
    @Test fun caretAndPaste(){
        assertEquals(SaltInput.Edit("1,234",5),SaltInput.format("1234",4))
        assertEquals(SaltInput.Edit("19,234",2),SaltInput.format("19,234",2))
        assertEquals(SaltInput.Edit("1,923,456",3),SaltInput.format("1923,456",2))
        assertEquals(SaltInput.Edit("234",0),SaltInput.format("1234",1,-1))
        assertEquals(SaltInput.Edit("134",1),SaltInput.format("1234",1,1))
        assertEquals(SaltInput.Edit("12",2),SaltInput.format("0012",4))
        assertEquals(SaltInput.Edit("",0),SaltInput.format("",0))
        assertTrue(SaltInput.accepts("1,234,567"))
        assertTrue(SaltInput.accepts("1234567890"))
        assertFalse(SaltInput.accepts("1,5"))
        assertFalse(SaltInput.accepts("-1"))
        assertFalse(SaltInput.accepts("1.5"))
    }
    @Test fun identifiers(){
        val arc="12345678"+"a".repeat(48)+"87654321"
        assertEquals("12345678…87654321",shortKey(arc))
        assertEquals(15,"BigBootyBitches".encodeToByteArray().size)
        assertEquals(16,"Daddy'sPimpSlaps".encodeToByteArray().size)
    }
}
