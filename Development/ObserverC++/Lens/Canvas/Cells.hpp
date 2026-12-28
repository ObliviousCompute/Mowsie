#pragma once
#include "ObserverC++/Lens/Charms/Emoji.hpp"
#include <algorithm>
#include <cstdlib>
#include <cwchar>
#include <string>
#include <string_view>

namespace Mowsie {
// Shared by draft, history and palette. Never use display widths as byte counts.
struct CellMetrics {
    static bool Continuation(char c){return (static_cast<unsigned char>(c)&0xc0)==0x80;}
    static std::size_t Scalar(std::string_view s,std::size_t p){
        if(p>=s.size())return s.size();
        while(++p<s.size() && Continuation(s[p])){}
        return p;
    }
    static bool Regional(std::string_view s){return s>="🇦" && s<="🇿";}
    // Walk the supported emoji clusters, including paired regional indicators,
    // modifiers, variation selectors, keycaps, subdivision tags and ZWJ links.
    static std::size_t Next(std::string_view s,std::size_t p){
        auto end=Scalar(s,p);
        if(end>=s.size() || static_cast<unsigned char>(s[end])<128)return end;
        if(Regional(s.substr(p,end-p))){
            const auto next=Scalar(s,end);
            if(Regional(s.substr(end,next-end)))return next;
        }
        while(end<s.size() && end-p<35){
            const auto next=Scalar(s,end);
            const auto q=s.substr(end,next-end);
            if(q=="\ufe0f" || q=="\ufe0e" || q=="\u20e3" || (q>="🏻"&&q<="🏿") ||
               (q>="\U000e0020"&&q<="\U000e007f"))end=next;
            else if(q=="\u200d" && next<s.size() && static_cast<unsigned char>(s[next])>=128)
                end=Scalar(s,next);
            else break;
        }
        return end;
    }
    static std::size_t Previous(std::string_view s,std::size_t p){
        p=std::min(p,s.size());
        if(!p||static_cast<unsigned char>(s[p-1])<128)return p?p-1:0;
        // Forward segmentation also handles the parity of flag pairs.
        std::size_t at=0;
        for(;;){
            const auto next=Next(s,at);
            if(next>=p)return at;
            at=next;
        }
    }
    enum class Terminal { Standard,Vte,Tmux };
    static Terminal Profile(){
        static const Terminal profile=[]{
            const auto* name=std::getenv("TERM");
            if(std::getenv("TMUX") || (name&&std::string_view(name).starts_with("tmux")))return Terminal::Tmux;
            if(std::getenv("VTE_VERSION"))return Terminal::Vte;
            return Terminal::Standard;
        }();
        return profile;
    }
    // wcwidth handles scalars, but not an emoji sequence. VTE can expand
    // joined art while tmux can coalesce it. The underlying UTF-8 never changes.
    static int Width(std::string_view glyph){
        if(glyph.empty())return 0;
        if(glyph.size()==1)return 1;
        if(const auto* entry=Emoji::Find(glyph)){
            if(Profile()==Terminal::Tmux)return entry->Tmux;
            if(Profile()==Terminal::Vte)return entry->Vte;
            return 2;
        }
        std::mbstate_t state{};
        wchar_t ch{};
        if(std::mbrtowc(&ch,glyph.data(),glyph.size(),&state)>glyph.size())return 1;
        const int width=::wcwidth(ch);
        return width<0?1:width;
    }
    // A terminal behind tmux can paint more columns than tmux counted.
    // Clip in source glyphs, measuring and drawing the same safe preview.
    // Even long labels (flags etc.) are always one indivisible edit.
    struct Drawing {std::string_view Text;int Columns;};
    enum class View { Raw, Screen };
    static Drawing Measure(std::string_view glyph,View view){
        if(view==View::Screen){
            if(const auto* entry=Emoji::Find(glyph))return {entry->Display(),entry->Columns};
        }
        return {glyph,Width(glyph)};
    }
    static int Cells(std::string_view text,View view=View::Raw){
        int used=0;
        for(std::size_t i=0;i<text.size();){
            const auto end=Next(text,i);
            used+=Measure(text.substr(i,end-i),view).Columns;
            i=end;
        }
        return used;
    }
    static int ScreenCells(std::string_view text){return Cells(text,View::Screen);}
    // Returns the original byte slice. When emitting, write the display form
    // directly instead of segmenting its (possibly composite) label again.
    static std::string_view Prefix(std::string_view text,int room,View view=View::Raw,
                                   std::string* output=nullptr){
        std::size_t i=0;
        while(i<text.size()){
            const auto b=static_cast<unsigned char>(text[i]);
            const std::size_t n=b<128?1:b>=240?4:b>=224?3:2;
            if(i+n>text.size()||Continuation(text[i]))break;
            if(n>1&&Scalar(text,i)!=i+n)break;
            const auto end=Next(text,i);
            const auto drawing=Measure(text.substr(i,end-i),view);
            room-=drawing.Columns;
            if(room<0)break;
            if(output)output->append(drawing.Text);
            i=end;
        }
        return text.substr(0,i);
    }
    static std::string Ellipsize(std::string_view text,int room){
        if(room<=0)return {};
        const auto fit=Prefix(text,room,View::Screen);
        if(fit.size()==text.size())return std::string(fit);
        return std::string(Prefix(fit,room-1,View::Screen))+"…";
    }
};
} // namespace Mowsie
