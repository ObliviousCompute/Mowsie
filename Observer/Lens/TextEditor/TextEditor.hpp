#pragma once
#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>

// Small text operations only. Each page retains its OWN focus and arrow map.
// Names highlight a glyph; Field/Salt/Mass highlight a colon until text exists.
namespace Mowsie::Toolbox {
inline bool EraseHighlighted(std::string& text,std::size_t& glyph) {
    if(text.empty()) return false;
    const auto at=std::min(glyph,text.size()-1);
    text.erase(at,1);
    glyph=text.empty()?0:std::min(at,text.size()-1);
    return true;
}
inline bool InsertAfterHighlighted(std::string& text,std::size_t& glyph,
                                   std::string_view characters,std::size_t maxBytes) {
    if(characters.empty()||text.size()+characters.size()>maxBytes) return false;
    const auto at=text.empty()?0:std::min(glyph+1,text.size());
    text.insert(at,characters);
    glyph=at+characters.size()-1;
    return true;
}
inline bool EraseBeforeCursor(std::string& text,std::size_t& cursor) {
    if(cursor==0||text.empty()) return false;
    const auto at=std::min(cursor-1,text.size()-1);
    text.erase(at,1);
    cursor=std::min(cursor-1,text.size());
    return true;
}
inline bool InsertAtCursor(std::string& text,std::size_t& cursor,
                          std::string_view characters,std::size_t maxBytes) {
    if(characters.empty()||text.size()+characters.size()>maxBytes) return false;
    const auto at=std::min(cursor,text.size());
    text.insert(at,characters);
    cursor=at+characters.size();
    return true;
}
struct NumberEditor {
    std::string Text;
    std::size_t Cursor=0;
    void Begin(int value){Text=std::to_string(value);Cursor=Text.size();}
    int Value(int low,int high) const {return std::clamp(Text.empty()?0:std::stoi(Text),low,high);}
    void Key(std::string_view key,int low,int high){
        if(key=="left"){if(Cursor)--Cursor;}
        else if(key=="right")Cursor=std::min(Cursor+1,Text.size());
        else if(key=="backspace")EraseBeforeCursor(Text,Cursor);
        else if(key=="delete"&&Cursor<Text.size())Text.erase(Cursor,1);
        else if(key=="clear"){Text.clear();Cursor=0;}
        else if(key=="up"||key=="down"||key=="shift-up"||key=="shift-down"){
            const int step=key.starts_with("shift")?10:1;
            Begin(std::clamp(Value(low,high)+(key.ends_with("up")?step:-step),low,high));
        }else if(key.size()==1&&key[0]>='0'&&key[0]<='9')InsertAtCursor(Text,Cursor,key,std::to_string(high).size());
    }
};
} // namespace Mowsie::Toolbox
