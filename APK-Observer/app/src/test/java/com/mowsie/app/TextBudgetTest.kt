package com.mowsie.app

import org.junit.Assert.*
import org.junit.Test

class TextBudgetTest {
    @Test fun utf8Budgets(){
        assertEquals(0,TextBudget.left("🔮🔮🔮🔮",TextBudget.NAME))
        assertEquals(1,TextBudget.left("a".repeat(13)+"Ω",TextBudget.NAME))
        assertEquals(47,TextBudget.left("Hi 🔮",TextBudget.QUARK))
        assertEquals(505,TextBudget.left("Hi 🔮",TextBudget.WORM))
        assertEquals(0,TextBudget.left("Mowsie:"+"🔮".repeat(4)+":"+"a".repeat(64),TextBudget.REFERENCE))
    }
    @Test fun replacements(){
        for(n in listOf(TextBudget.NAME,TextBudget.QUARK,TextBudget.WORM)){
            val full="x".repeat(n-4)+"🔮"
            assertFalse(TextBudget.fits(full,0,0,"x",0,1,n))
            assertTrue(TextBudget.fits(full,0,2,"aΩb",1,2,n))
            assertFalse(TextBudget.fits(full,0,1,"aΩb",1,2,n))
            assertTrue(TextBudget.fits(full,n-4,n-2,"",0,0,n))
            assertFalse(TextBudget.fits(full,n-4,n-3,"",0,0,n))
            assertFalse(TextBudget.fits("",0,0,"🔮",0,1,n))
        }
    }
}
