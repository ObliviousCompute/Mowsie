#pragma once
#include <algorithm>
#include <cstdint>
#include "ObserverC++/Lens/Canvas/Cells.hpp"
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace Mowsie {
// One insertion point, measured in bytes (the protocol's unit). Movement,
// deletion and display operate on a glyph, including emoji sequences. Pages own
// focus, validation on submit, and the meaning of arrows at their edges.
struct Runes : CellMetrics {
    Runes(std::string& text,std::size_t& cursor):Text(text),Cursor(cursor){}
    std::string& Text;
    std::size_t& Cursor;
    enum class Result { Pass, Handled, Full, Invalid };

    // At maps a glyph's trailing stop back to its screen cells. Separators in
    // numeric views are only decorations, never stops in the actual draft.
    struct Mark {int Cell;std::string_view Glyph;};
    static Mark At(std::string_view shown,std::size_t cursor,bool grouped=false){
        if(shown.empty())return {0,"…"};
        std::size_t pos=0;int cell=0;
        if(grouped){
            for(std::size_t i=0;cursor>1 && i<shown.size();++i){
                if(shown[i]!=',')--cursor;
                pos=i+1;
            }
            if(pos<shown.size()&&shown[pos]==',')++pos;
            cell=static_cast<int>(pos);
        }else{
            pos=Previous(shown,cursor);
            cell=ScreenCells(shown.substr(0,pos));
        }
        if(pos>=shown.size()||shown[pos]==' ')return {cell,"…"};
        return {cell,shown.substr(pos,Next(shown,pos)-pos)};
    }
    // Paint the glyph *following* the insertion point. Only a space or the
    // empty cell at the end gets an ellipsis; neither changes the draft.
    static Mark Caret(std::string_view shown,std::size_t cursor,bool grouped=false){
        if(cursor>=shown.size())return {ScreenCells(shown),"…"};
        return At(shown,grouped?cursor+1:Next(shown,cursor),grouped);
    }
    // Inverse of At(): a clicked cell selects the glyph immediately before
    // the insertion point. Keep offsets, never views into mutable drafts.
    struct Stops {
        int X=0;
        std::vector<std::size_t> Offsets;
        Stops()=default;
        Stops(int x,std::string_view shown,bool grouped=false,std::size_t first=0):X(x){
            Offsets.reserve(shown.size()+1);
            Offsets.push_back(first);
            for(std::size_t i=0;i<shown.size();){
                const auto next=Next(shown,i);
                const auto glyph=shown.substr(i,next-i);
                const int cells=Measure(glyph,View::Screen).Columns;
                if(!grouped||glyph!=",")first+=next-i;
                Offsets.insert(Offsets.end(),static_cast<std::size_t>(cells),first);
                i=next;
            }
        }
        explicit operator bool() const {return !Offsets.empty();}
        std::size_t At(int column) const {
            if(Offsets.empty())return 0;
            return Offsets[std::clamp(column-X+1,0,static_cast<int>(Offsets.size())-1)];
        }
    };
    void Place(const Stops& stops,int column){
        if(!stops)return;
        const auto point=std::min(Text.size(),stops.At(column));
        // Input can be batched before a repaint. Never split a changed glyph.
        Cursor=0;
        while(Cursor<point)Cursor=Next(Text,Cursor);
    }
    struct Slice {std::string_view Text;std::size_t Cursor;bool Left,Right;};
    static Slice Clip(std::string_view text,std::size_t cursor,int width,
                      std::size_t keepStart=std::string_view::npos){
        cursor=std::min(cursor,text.size());
        if(ScreenCells(text)<=width)return {text,cursor,false,false};
        if(width<3)return {{},0,false,false};
        // While clicking inside a scrolled draft, keep the visible text under
        // the mouse. Fall back to ordinary scrolling at either hidden edge.
        if(keepStart<cursor){
            const auto rest=text.substr(keepStart);
            const int room=width-int(keepStart!=0);
            const auto fit=Prefix(rest,room-int(ScreenCells(rest)>room),View::Screen);
            if(cursor-keepStart<=fit.size())
                return {fit,cursor-keepStart,keepStart!=0,fit.size()<rest.size()};
        }
        // Start with the cursor glyph. Reserve one cell per hidden side.
        auto start=Previous(text,cursor),end=Next(text,start);
        int used=ScreenCells(text.substr(start,end-start));
        if(width<used)return {{},0,false,false};
        if(width<used+2)return {text.substr(start,end-start),cursor-start,false,false};
        auto extendLeft=[&](int budget){
            while(start){
                const auto prev=Previous(text,start);
                const int extra=ScreenCells(text.substr(prev,start-prev));
                if(used+extra+int(prev!=0)>budget)break;
                used+=extra;start=prev;
            }
        };
        extendLeft(width/2);
        while(end<text.size()){
            const auto next=Next(text,end);
            const int extra=ScreenCells(text.substr(end,next-end));
            if(used+extra+int(start!=0)+int(next<text.size())>width)break;
            used+=extra;end=next;
        }
        extendLeft(width-int(end<text.size()));
        return {text.substr(start,end-start),cursor-start,start!=0,end<text.size()};
    }
    static Slice ClipCaret(std::string_view text,std::size_t cursor,int width,
                           std::size_t keepStart=std::string_view::npos){
        // Clip around the entire next glyph, or reserve the final empty cell.
        // The returned cursor remains the original byte insertion point.
        cursor=std::min(cursor,text.size());
        const auto end=Next(text,cursor);
        auto view=Clip(text,end,width-int(cursor==text.size()),keepStart);
        if(!view.Text.empty())view.Cursor-=end-cursor;
        return view;
    }
    bool Insert(std::string_view value,std::size_t limit){
        if(Text.size()>limit || value.size()>limit-Text.size())return false;
        Cursor=std::min(Cursor,Text.size());
        Text.insert(Cursor,value);Cursor+=value.size();return true;
    }
    Result Key(std::string_view key,std::size_t limit,bool digits=false){
        Cursor=std::min(Cursor,Text.size());
        if(key=="left")Cursor=Previous(Text,Cursor);
        else if(key=="right")Cursor=Next(Text,Cursor);
        else if(key=="clear"){Text.clear();Cursor=0;}
        else if(key=="backspace"){
            const auto at=Previous(Text,Cursor);
            Text.erase(at,Cursor-at);Cursor=at;
        }else if(key=="delete")Text.erase(Cursor,Next(Text,Cursor)-Cursor);
        else if(key.size()==1 && key[0]>=' ' && key[0]<127){
            if(digits){
                if(key==",")return Result::Handled;
                if(key[0]<'0'||key[0]>'9')return Result::Invalid;
            }
            if(!Insert(key,limit))return Result::Full;
        }else return Result::Pass;
        return Result::Handled;
    }
    Result Amount(std::string_view key){
        // Tentative edits must not leave an overflowing decimal in a payment.
        const auto result=Key(key,10,true);
        if(result==Result::Handled && key.size()==1 && key!="," && Text.size()==10){
            std::uint64_t value=0;
            for(char ch:Text)value=value*10+static_cast<unsigned>(ch-'0');
            if(value>std::numeric_limits<std::uint32_t>::max()){
                Text.erase(--Cursor,1);return Result::Invalid;
            }
        }
        return result;
    }
};

struct NumberEditor {
    std::string Text;
    std::size_t Cursor=0;
    void Begin(int value){Text=std::to_string(value);Cursor=Text.size();}
    int Value(int low,int high) const {return std::clamp(Text.empty()?0:std::stoi(Text),low,high);}
    void Key(std::string_view key,int low,int high){
        if(key=="up"||key=="down"||key=="shift-up"||key=="shift-down"){
            const int step=key.starts_with("shift")?10:1;
            Begin(std::clamp(Value(low,high)+(key.ends_with("up")?step:-step),low,high));
        }else Runes{Text,Cursor}.Key(key,std::to_string(high).size(),true);
    }
};
} // namespace Mowsie
