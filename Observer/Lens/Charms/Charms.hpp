#pragma once
#include <algorithm>
#include <string_view>
#include <span>
#include <vector>

namespace Mowsie {
// A quick shelf of familiar four-byte emoji also heads the full catalogue.
struct Charms {
    static constexpr std::string_view Library=
        "🔮😀😃😄😁😆😅😂🤣🥲🙂🙃😉😊😇😌"
        "🥰😍🤩😘😗😚😙😋😛😜🤪😝🤑🤗🤭🤫"
        "🤔🫡🤐🤨😐😑😶😏😒🙄😬🤥😔😪🤤😴"
        "😷🤒🤕🤢🤮🤧🥵🥶🥴😵🤯🤠🥳🥸😎🤓"
        "🧐😕😟🙁😮😯😲😳🥺😦😧😨😰😥😢😭"
        "😱😖😣😞😓😩😫🥱😤😡😠🤬😈👿💀💩"
        "🤡👻👽👾🤖😺😹😻🙈🙉🙊🐭🐁🐈🐕🐸"
        "🦉👍👎👋👏🙌🙏💪👀💡🔥💥💙💯🎉🚀";
    static constexpr int Count=static_cast<int>(Library.size()/4);
    static constexpr std::string_view Glyph(int i){
        return Library.substr(static_cast<std::size_t>(i)*4,4);
    }
    // Negative hits are private to the picker, never navigation or Send IDs.
    enum Hit { Toggle=-1, Pick=-2 };
    static constexpr std::string_view Icon="😊";
    static constexpr int Button=3; // height: top, picture, bottom
    static constexpr int PictureCells=2;
    static constexpr int ButtonWidth=PictureCells+2; // separate side borders
    static constexpr int Pitch=4; // relaxed spacing for the standalone quick shelf
    bool Open=false;
    int Index=0,Columns=1;
    // Fixed-width pictures fill the available row even on the last page.
    void FitPictures(int room,int count){
        Source=nullptr;Room=-1;
        Total=count;
        Columns=std::clamp(room/PictureCells,1,Total);
        Index=std::min(Index,Total-1);
    }
    // The standalone shelf and variable-span catalogue share this layout.
    void Fit(int width,std::span<const int> spans={}){
        if(width==Room && spans.data()==Source)return;
        Room=width;Source=spans.data();
        Total=spans.empty()?Count:static_cast<int>(spans.size());
        // A fixed-pitch shelf keeps a full viewport even at its tail.
        if(spans.empty()){
            Columns=std::clamp(width/Pitch,1,Count);
            Index=std::min(Index,Count-1);
            return;
        }
        Pages={0};int used=0;
        for(int i=0;i<Total;++i){
            const int n=spans[static_cast<std::size_t>(i)];
            if(used && used+n>width){Pages.push_back(i);used=0;}
            used+=n;
        }
        Pages.push_back(Total);
        Select(std::min(Index,Total-1));
    }
    int First() const {
        return Source?Pages[Page]:std::min(Index-Index%Columns,Total-Columns);
    }
    void Select(int index){
        Index=std::clamp(index,0,Total-1);
        if(!Source)return;
        Page=static_cast<std::size_t>(std::upper_bound(Pages.begin(),Pages.end(),Index)-Pages.begin()-1);
        Columns=Pages[Page+1]-First();Preferred=Index-First();
    }
    void Move(int by){Select((Index+Total+by)%Total);}
    void Turn(bool forward){
        if(!Source){Move(forward?Columns:-Columns);return;}
        // A short page must not erase the user's preferred slot.
        const int slot=Preferred;
        const auto n=Pages.size()-1;
        const auto next=(Page+(forward?1:n-1))%n;
        Select(std::min(Pages[next]+slot,Pages[next+1]-1));
        Preferred=slot;
    }
private:
    int Total=Count,Room=-1,Preferred=0;
    const int* Source=nullptr;
    std::size_t Page=0;
    std::vector<int> Pages{0,Count};
};
// The workspace and Runes own independent cursors. Store picture indices,
// not screen positions: resizing must keep the same picture and draft.
struct CharmGrid {
    bool Open=false,Focused=false;
    int Index=0,Columns=1,Rows=1,Left=0,Top=0;

    void Focus(bool grid){Focused=grid;Armed=false;}
    void Fit(int left,int top,int right,int bottom,int count){
        Left=left;Top=top;
        Columns=std::max(1,(right-left+1)/Charms::PictureCells);
        Rows=std::max(1,bottom-top+1);
        Count=count;
        Index=std::clamp(Index,0,std::max(0,Count-1));
        Reveal();
    }
    int First() const {return Offset*Columns;}
    int End() const {return std::min(Count,First()+Rows*Columns);}
    bool Contains(int x,int y) const {
        return x>=Left&&x<Left+Columns*Charms::PictureCells&&y>=Top&&y<Top+Rows;
    }
    void Select(int i){
        Index=std::clamp(i,0,std::max(0,Count-1));
        Armed=false;
        Reveal();
    }
    void Move(int by){
        if(Count)Select((Index+Count+by)%Count);
    }
    void Vertical(int by){
        const int row=std::clamp(Index/Columns+by,0,LastRow());
        Select(row*Columns+Index%Columns);
    }
    void Scroll(bool down){
        const int step=std::min(3,Rows);
        const int next=std::clamp(Offset+(down?step:-step),0,MaxOffset());
        if(next==Offset)return;
        Offset=next;
        // Keep the current picture if visible; otherwise follow the nearer edge.
        const int row=std::clamp(Index/Columns,Offset,Offset+Rows-1);
        Select(row*Columns+Index%Columns);
    }
    // Clicking either half selects. Only a later click on that same picture
    // inserts; the initial highlight, a wheel turn or a resize is not a click.
    bool Click(int x,int y){
        if(!Contains(x,y))return false;
        const int i=First()+(y-Top)*Columns+(x-Left)/Charms::PictureCells;
        if(i>=End()){Armed=false;return false;}
        const bool insert=Focused&&Armed&&Index==i;
        Focused=true;Index=i;Armed=true;
        return insert;
    }
private:
    bool Armed=false;
    int Count=0,Offset=0;
    int LastRow() const {return std::max(0,Count-1)/Columns;}
    int MaxOffset() const {return std::max(0,LastRow()+1-Rows);}
    void Reveal(){
        const int row=Index/Columns;
        Offset=std::clamp(Offset,std::max(0,row+1-Rows),std::min(row,MaxOffset()));
    }
};
} // namespace Mowsie
