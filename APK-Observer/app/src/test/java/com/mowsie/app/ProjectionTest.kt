package com.mowsie.app

import org.junit.Assert.*
import org.junit.Test

class ProjectionTest {
    private val arc="01ab".repeat(16)
    private val worm=FacetRow("Worm","Notes",arc,"","","Align","",null,"")
    private val field=worm.copy(kind="Field",name="Fair",currency="Nickels")

    @Test fun locatorOnly(){
        val code=ScanProtocol.project(worm)!!
        assertTrue(code.isLocator)
        assertEquals("Worm:Notes:$arc",code.Text)
        assertEquals(code,ScanProtocol.Recognize(code.Text))
        assertEquals(code,ScanProtocol.Recognize(" Worm:Notes:"+arc.uppercase()+"\n"))
        assertTrue(code.matches(worm))
        assertFalse(code.matches(field))
        assertFalse(code.matches(worm.copy(arc="12".repeat(32))))
        assertFalse(ScanIdentity("Mowsie","Notes",arc,"").matches(worm))
        assertEquals("01ab01ab…01ab01ab",code.ShortKey)
    }

    @Test fun locatorBoundaries(){
        assertNotNull(ScanProtocol.Recognize("Worm:🌱🌱🌱🌱:$arc"))
        for(name in listOf(""," ","🌱🌱🌱🌱x","Bad:name","line\nbreak","\u0000","\uD800"))
            assertNull(ScanProtocol.Recognize("Worm:$name:$arc"))
        for(invalid in listOf("0".repeat(64),arc.drop(1),"z"+arc.drop(1),arc+"1",arc+":private"))
            assertNull(ScanProtocol.Recognize("Worm:Notes:$invalid"))
    }

    @Test fun wormSaysWhatNotWho(){
        val t=TailRow(arc,"prefix","Sprout",null,"",null)
        assertEquals("Worm",t.type(worm))
        assertEquals("Sprout",t.preview(worm))
        assertEquals("Fair",t.copy(facet=ScanIdentity("Field","Fair",arc,""),kind="Facet").preview(worm))
        assertEquals("Mowsie",t.type(worm.copy(kind="Scribe")))
    }

    @Test fun amountsUseReceiptsNotText(){
        val t=TailRow(arc,"","memo 999",null,"Quark",4294967295L)
        assertEquals("Quark",t.type(field))
        assertEquals("+4,294,967,295 Nickels",t.preview(field))
        assertEquals("−25 Nickels",t.copy(units=-25L).preview(field))
        assertEquals("memo 999",t.copy(units=null).preview(field))
        assertEquals("memo 999",t.copy(units=0L).preview(field))
        assertEquals("AntiMatter",t.copy(kind="AntiMatter").type(field))
        assertEquals("memo 999",t.copy(kind="AntiMatter").preview(field))
    }
}
