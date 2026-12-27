package com.mowsie.app

import android.view.inputmethod.EditorInfo
import org.junit.Assert.*
import org.junit.Test

class QuarkComposerTest {
    @Test fun keyboardActions(){
        assertTrue(submitsQuark(EditorInfo.IME_ACTION_SEND,null))
        assertTrue(submitsQuark(EditorInfo.IME_ACTION_DONE,null))
        for(action in listOf(EditorInfo.IME_ACTION_NEXT,EditorInfo.IME_ACTION_SEARCH,
            EditorInfo.IME_ACTION_GO,EditorInfo.IME_ACTION_NONE,EditorInfo.IME_NULL))
            assertFalse(submitsQuark(action,null))
    }

    @Test fun wormSubtitleIsConversationNotInvitation(){
        val invite=TailRow("w","s","Scale",null,"Scale",null)
        val message=invite.copy(kind="",text="Lunch?")
        fun preview(vararg rows:TailRow)=PrismState(emptyList(),rows.toList()).wormPreview("w")
        assertNull(preview())
        assertNull(preview(invite,message.copy(arc="other")))
        assertEquals("Lunch?",preview(invite,message))
        assertEquals("Scale",preview(invite.copy(kind=""),message))
        assertEquals("Lunch?",preview(message.copy(text="   "),message))
        val ref=ScanIdentity("Field","Market","x","ref")
        assertEquals("Market",preview(message.copy(kind="Facet",facet=ref),message))
    }

    @Test fun silentScribesKeepTheirRole(){
        val state=ShellState(5,mapOf("s" to true,"t" to false))
        val s=FacetRow("Scribe","Lumen","s","Ready","","Pin","",null,"")
        assertEquals("Chosen",state.status(s,true))
        assertEquals("Nomadic",state.status(s.copy(arc="t"),true))
        assertEquals("Shunned",state.status(s.copy(info="Excluded"),true))
    }
}
