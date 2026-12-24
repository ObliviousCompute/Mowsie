#include "Observer/Lens/Runes/Runes.hpp"
#include <clocale>
#include <iostream>
#include <stdexcept>

using namespace Mowsie;
static void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
int main(){
    check(std::setlocale(LC_CTYPE,"C.UTF-8"),"locale");
    std::string text="a b";std::size_t pos=0;
    Runes editor{text,pos};
    const Runes::Stops line(5,text);
    editor.Place(line,5);check(pos==1,"selected letter");
    editor.Place(line,6);check(pos==2&&Runes::At(text,pos).Glyph=="…","space");
    editor.Place(line,4);check(pos==0,"leading padding");
    editor.Place(line,55);check(pos==3,"trailing padding");
    editor.Place(Runes::Stops{},4);check(pos==3,"non-editor hit");
    const Runes::Stops salt(10,"1,234,567",true);
    check(salt.At(9)==0&&salt.At(10)==1&&salt.At(11)==1&&salt.At(12)==2&&
        salt.At(15)==4&&salt.At(16)==5&&salt.At(19)==7,"display separators");
    text="1234567";editor.Place(salt,11);editor.Amount("9");
    check(text=="19234567","edit grouped amount");
    for(int i=0;i<Emoji::Count;++i){
        const auto glyph=Emoji::At(i).Text;
        text="A"+std::string(glyph)+"B";
        const Runes::Stops map(7,text);
        for(int x=8;x<8+Emoji::At(i).Columns;++x){
            editor.Place(map,x);
            check(pos==1+glyph.size()&&Runes::At(text,pos).Glyph==glyph,"partial glyph");
        }
        editor.Key("backspace",512);check(text=="AB","atomic backspace");
    }
    text="Hello 👩‍🔬 there! 😀Click here 🔮 and here. End.";
    for(int width:{12,19,28,33}){
        for(std::size_t last=0;;last=Runes::Next(text,last)){
            const auto slice=Runes::Clip(text,last,width);
            const auto first=last-slice.Cursor;
            const int x=29+int(slice.Left);
            const Runes::Stops map(x,slice.Text,false,first);
            for(int j=0;j<Runes::ScreenCells(slice.Text);++j){
                editor.Place(map,x+j);
                const auto next=Runes::Clip(text,pos,width,first);
                check(next.Text==slice.Text&&next.Left==slice.Left,"jumping window");
                const auto mark=Runes::At(next.Text,next.Cursor);
                check(mark.Cell<=j&&j<mark.Cell+Runes::ScreenCells(mark.Glyph),"wrong click mapping");
            }
            if(last==text.size())break;
        }
    }
    std::cout<<"PASS: text, spaces, grouping, all emoji cells and stable clipped clicks\n";
}
