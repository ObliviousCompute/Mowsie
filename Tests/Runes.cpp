#include "Observer/Lens/Runes/Runes.hpp"
#include <stdexcept>
#include <iostream>

using Mowsie::Runes;
static void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
int main(){
    std::string text;std::size_t cursor=0;
    Runes editor{text,cursor};
    auto mark=[&]{return Runes::At(text,cursor);};
    check(mark().Glyph=="…" && text.empty(),"blank");
    for(char ch:std::string("A B"))editor.Key(std::string_view(&ch,1),16);
    check(cursor==3 && mark().Cell==2 && mark().Glyph=="B","typed glyph");
    editor.Key("left",16);
    check(mark().Cell==1 && mark().Glyph=="…" && text=="A B","space is display only");
    editor.Key("left",16);
    check(mark().Glyph=="A","letter");
    editor.Key("delete",16);check(text=="AB","forward delete");
    check(editor.Insert("é",4) && text=="AéB" && mark().Glyph=="é","accented glyph");
    check(editor.Key("!",4)==Runes::Result::Full && text=="AéB","byte limit");
    editor.Key("left",16);editor.Key("right",16);editor.Key("backspace",16);
    check(text=="AB" && cursor==1,"UTF-8 backspace");
    editor.Key("clear",16);check(text.empty()&&cursor==0,"clear");
    check(Runes::At("1,234,567",2,true).Cell==2 && Runes::At("1,234,567",5,true).Cell==6,"grouping");
    check(editor.Amount("x")==Runes::Result::Invalid&&text.empty(),"numbers only");
    editor.Insert("429496729",10);
    check(editor.Amount("6")==Runes::Result::Invalid&&cursor==9&&text=="429496729","overflow");
    check(editor.Amount("5")==Runes::Result::Handled&&text=="4294967295","32-bit maximum");
    const std::string longLine="héllo moon café and tea";
    for(std::size_t pos=0;;pos=Runes::Next(longLine,pos)){
        for(int width=4;width<=30;++width){
            const auto v=Runes::Clip(longLine,pos,width);
            check(v.Cursor<=v.Text.size() && Runes::At(v.Text,v.Cursor).Glyph==Runes::At(longLine,pos).Glyph,"clipped cursor");
            check(int(std::count_if(v.Text.begin(),v.Text.end(),[](char c){return !Runes::Continuation(c);}))+
                  int(v.Left)+int(v.Right)<=width,"viewport overflow");
        }
        if(pos==longLine.size())break;
    }
    std::cout<<"Runes: editing, glyphs, numeric limits and clipping passed\n";
}
