#include "Observer/Lens/Runes/Runes.hpp"
#include "Observer/Lens/Charms/Charms.hpp"
#include <array>
#include <clocale>
#include <iostream>
#include <set>
#include <stdexcept>

using namespace Mowsie;
static void check(bool ok,const char* what,int i=-1){
    if(!ok)throw std::runtime_error(std::string(what)+" at "+std::to_string(i));
}

int main(int argc,char** argv){
    check(std::setlocale(LC_CTYPE,"C.UTF-8")!=nullptr,"locale");
    check(argc==2,"expected profile");
    const bool tmux=std::string_view(argv[1])=="tmux";
    check(CellMetrics::Profile()==(tmux?CellMetrics::Terminal::Tmux:CellMetrics::Terminal::Vte),"profile");
    check(Emoji::Count==3963 && Emoji::At(0).Text=="🔮","catalogue");
    check(CellMetrics::Width("☺")==1 && Charms::Button==3,"standalone button");
    std::set<std::string_view> seen;
    std::array<int,Emoji::Count> spans{};
    for(int i=0;i<Emoji::Count;++i){
        const auto& entry=Emoji::At(i);
        const auto glyph=entry.Text;
        check(!glyph.empty() && glyph.size()<=54 && seen.insert(glyph).second,"unique",i);
        check(Emoji::Find(glyph)==&entry,"lookup",i);
        const int n=tmux?entry.Tmux:entry.Vte;
        spans[static_cast<std::size_t>(i)]=std::max(2,n+n%2);
        check(Runes::Next(glyph,0)==glyph.size() && Runes::Cells(glyph)==n,"cluster",i);
        std::string text="LZ";std::size_t at=1;
        Runes r{text,at};
        check(r.Insert(glyph,54)&&Runes::At(text,at).Glyph==glyph,"insert",i);
        check(Runes::Cells(text)==n+2 && Runes::Prefix(text,n)=="L","history clipping",i);
        r.Key("left",54);check(at==1,"left",i);r.Key("right",54);
        check(at==glyph.size()+1,"right",i);
        r.Key("backspace",54);check(text=="LZ"&&at==1,"backspace",i);
        r.Insert(glyph,54);r.Key("left",54);r.Key("delete",54);
        check(text=="LZ"&&at==1,"delete",i);
        for(auto limit:{54u,512u}){
            text.assign(limit-glyph.size(),'x');at=text.size();
            check(r.Insert(glyph,limit)&&text.size()==limit,"exact fit",i);
            const auto snapshot=text;
            check(!r.Insert(glyph,limit)&&text==snapshot&&at==limit,"atomic overflow",i);
        }
    }
    Charms picker;
    for(const auto [space,count]:{std::pair{45,22},{27,13},{109,54},{91,45}}){
        picker.Select(0);
        picker.Fit(space,spans);
        check(picker.Columns==count,"first-page density");
        int displayed=0;
        do{
            check(picker.First()==displayed,"paging gap",displayed);
            int used=0;
            for(int j=0;j<picker.Columns;++j)used+=spans[static_cast<std::size_t>(displayed++)];
            check(used<=space,"page overflow",displayed);
            picker.Turn(true);
        }while(picker.Index!=0 && displayed<Emoji::Count);
        check(displayed==Emoji::Count&&picker.Index==0,"wrap");
        picker.Move(-1);check(picker.Index==Emoji::Count-1,"back wrap");
        for(int i:Emoji::Sections){
            picker.Select(i);
            check(picker.First()<=i&&i<picker.First()+picker.Columns,"section visibility",i);
        }
    }
    std::cout<<argv[1]<<": "<<seen.size()<<" emoji, all pages and byte boundaries passed\n";
}
