#include "Observer/Lens/Runes/Runes.hpp"
#include <clocale>
#include <iostream>
#include <stdexcept>

using namespace Mowsie;
static void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
int main(){
    check(std::setlocale(LC_CTYPE,"C.UTF-8"),"locale");
    std::string text="Hello World";std::size_t pos=5;
    Runes r{text,pos};
    auto expect=[&](int cell,std::string_view glyph){
        const auto m=Runes::Caret(text,pos);
        check(m.Cell==cell&&m.Glyph==glyph,"insertion mark");
    };
    expect(5,"…");r.Key("right",54);expect(6,"W");
    check(text=="Hello World","space retained");
    r.Key("clear",54);expect(0,"…");
    check(r.Insert("🔮",54),"emoji");expect(2,"…");
    r.Key("H",54);expect(3,"…");r.Key("left",54);expect(2,"H");
    r.Key("left",54);expect(0,"🔮");check(text=="🔮H","no marker bytes");
    for(std::size_t i=0;i<=7;++i){
        const auto mark=Runes::Caret("1,234,567",i,true);
        check(mark.Cell==int(i)+int(i>=1)+int(i>=4),"comma not a stop");
        check(mark.Glyph==(i==7?"…":std::string_view("1234567").substr(i,1)),"digit");
    }
    text="Hello 👩‍🔬 World 🔮 café 0123456789 😎";
    for(int width=5;width<=36;++width){
        for(pos=0;;pos=Runes::Next(text,pos)){
            const auto view=Runes::ClipCaret(text,pos,width);
            const auto mark=Runes::Caret(view.Text,view.Cursor);
            const int room=width-int(view.Left)-int(view.Right);
            check(view.Cursor<=view.Text.size()&&mark.Glyph==Runes::Caret(text,pos).Glyph,"visible caret");
            check(mark.Cell+Runes::ScreenCells(mark.Glyph)<=room&&Runes::ScreenCells(view.Text)<=room,"edge");
            const auto first=pos-view.Cursor;
            const Runes::Stops hits(1,view.Text,false,first);
            for(int cell=1;cell<=Runes::ScreenCells(view.Text);++cell){
                const auto click=hits.At(cell);
                const auto next=Runes::ClipCaret(text,click,width,first);
                check(Runes::Caret(next.Text,next.Cursor).Glyph==Runes::Caret(text,click).Glyph,"mouse");
            }
            if(pos==text.size())break;
        }
    }
    std::cout<<"PASS insertion caret, UTF-8, grouped Salt and clipped clicks\n";
}
