#include "Observer/Lens/Runes/Charms.hpp"
#include "Observer/Lens/Runes/Runes.hpp"
#include <clocale>
#include <iostream>
#include <set>
#include <stdexcept>

using namespace Mowsie;
static void check(bool ok,const char* problem){if(!ok)throw std::runtime_error(problem);}
int main(){
    check(std::setlocale(LC_CTYPE,"C.UTF-8")!=nullptr,"UTF-8 locale");
    static_assert(Charms::Count==128 && Charms::Library.size()==512);
    std::set<std::string_view> seen;
    for(int i=0;i<Charms::Count;++i){
        const auto glyph=Charms::Glyph(i);
        check(seen.insert(glyph).second,"duplicate");
        check(Runes::Next(glyph,0)==4 && Runes::Cells(glyph)==2,"two-cell codepoint");
        std::string text="ab";std::size_t cursor=1;
        Runes r{text,cursor};
        check(r.Insert(glyph,6)&&cursor==5&&Runes::At(text,cursor).Glyph==glyph,"insert in middle");
        r.Key("right",6);
        check(cursor==6&&Runes::At(text,cursor).Cell==3,"cursor after wide character");
        r.Key("left",6);r.Key("backspace",6);
        check(cursor==1&&text=="ab","atomic backspace");
        r.Insert(glyph,6);r.Key("left",6);r.Key("delete",6);
        check(cursor==1&&text=="ab","atomic delete");
    }
    for(const auto limit:{54u,512u}){
        std::string s(limit-4,'t');std::size_t pos=2;Runes editor{s,pos};
        check(editor.Insert("😎",limit)&&s.size()==limit,"exact byte limit");
        const auto full=s;
        check(!editor.Insert("😂",limit)&&pos==6&&s==full,"overflow must not change draft");
    }
    const std::string line="🐭abc😎😂😀⭐♥é xyz火🔮";
    for(std::size_t pos=0;;pos=Runes::Next(line,pos)){
        for(int w=4;w<=40;++w){
            const auto v=Runes::Clip(line,pos,w);
            const auto m=Runes::At(v.Text,v.Cursor);
            check(v.Cursor<=v.Text.size()&&m.Glyph==Runes::At(line,pos).Glyph,"lost cursor");
            check(int(v.Left)+Runes::Cells(v.Text)+int(v.Right)<=w,"draft overflow");
            check(int(v.Left)+m.Cell+Runes::Cells(m.Glyph)+int(v.Right)<=w,"cursor overflow");
        }
        if(pos==line.size())break;
    }
    check(Runes::Prefix("x😎y",2)=="x"&&Runes::Prefix("x😎y",3)=="x😎","edge clipping");
    check(Runes::Ellipsize("x😎yz",3)=="x…"&&Runes::Ellipsize("x😎yz",4)=="x😎…","history");
    Charms p;
    for(int w=4;w<=600;++w){
        p.Fit(w);
        check(p.Columns*Charms::Pitch<=w && p.Columns==std::min(Charms::Count,w/4),"fit");
        for(int i=0;i<Charms::Count;++i){
            check(p.First()<=i&&i<p.First()+p.Columns&&p.First()+p.Columns<=Charms::Count,"visible selection");
            p.Move(-p.Columns);p.Move(p.Columns);
            check(p.Index==i,"page round trip");
            p.Move(1);
        }
        check(!p.Index,"cycle");
    }
    std::cout<<"Charms: all 128, keyboard navigation, resize, editing, clipping and limits passed\n";
}
