#include "ObserverC++/Interface/Interface.hpp"

namespace Mowsie {
bool Interface::CanCharm() const {
    return Tab==2 && (PortalCollection==1||PortalCollection==2) &&
        !PortalWormNaming && !PortalComposeObject && CanCompose();
}

void Interface::InsertMessageGlyph(std::string_view glyph){
    if(!InPage||Selection!=205||!CanCharm()||!PortalActionReady(205))return;
    const bool field=PortalEconomicComposer();
    auto& text=field?PortalMemo:PortalText;
    auto& cursor=field?PortalMemoCursor:PortalTextCursor;
    const auto limit=field?Core::InlineTextBytes:512u;
    if(!Runes{text,cursor}.Insert(glyph,limit)){
        ClipboardFeedback("Limit: "+std::to_string(limit)+" bytes");
        return;
    }
    PortalMouseStart=std::string_view::npos;
    ClipboardNotice.clear();PortalTyping=true;
    // Enter and a second click share this success path. Up can return to
    // the same picture; a full draft leaves the picker in control.
    if(Picker.Open)Picker.Focus(false);
}

void Interface::CharmHit(int hit,int x,int y){
    if(hit==Charms::Toggle){
        if(Picker.Open){
            Picker.Open=false;
            if(Selection==Charms::Toggle)FocusComposer(205);
            return;
        }
        if(!CanCharm())return;
        FocusComposer(205);
        Picker.Open=PortalActionReady(205);
        Picker.Focus(true);
        return;
    }
    if(!Picker.Open||hit!=Charms::Pick)return; // stale cell from the previous frame
    const bool insert=Picker.Click(x,y);
    if(Picker.Focused&&Selection!=205)FocusComposer(205);
    if(insert)InsertMessageGlyph(Emoji::Choice(Picker.Index).Text);
}

void Interface::DrawCharms(Canvas& c,int left,int top,int right,int bottom){
    Picker.Fit(left,top,right,bottom,Emoji::PictureCount());
    // One hit region and one run of two-cell pictures per line. Both the hit
    // test and paint use the same viewport, including a short final row.
    c.Target(left,top,right,bottom,Charms::Pick);
    std::string line;
    int y=top;
    for(int first=Picker.First();first<Picker.End();first+=Picker.Columns,++y){
        line.clear();
        const int end=std::min(Picker.End(),first+Picker.Columns);
        for(int i=first;i<end;++i)line+=Emoji::Choice(i).Text;
        c.PutCharm(y,left,line,false);
        if(Picker.Index>=first&&Picker.Index<end){
            const int x=left+(Picker.Index-first)*Charms::PictureCells;
            c.PutCharm(y,x,Emoji::Choice(Picker.Index).Text,true);
        }
    }
}
} // namespace Mowsie
