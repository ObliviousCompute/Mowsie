#pragma once

// Shared roster geometry, border clipping, and color policy.
// Merit reveals status in the same column normally used for focus.
namespace Mowsie {
struct List {
    static constexpr int NameColumn=6;
    struct Row {
        std::string Name;
        int Group=0;
        bool Disabled=false,Merit=false,Selected=false,Transient=false,Own=false,Active=false;
        int ScribeHue=-1; // set only for Scribe names in Prism
    };
    struct Section { std::string_view Title; bool Nested=false; int Boundary=0,Action=0; bool Active=false; };
    struct Layout {
        std::vector<int> Groups,Lines,Roofs,Floors;
        int TotalLines=0;
    };

    static std::string NameCells(std::string_view value){
        std::size_t i=0,last=0;
        int cells=0;
        while(i<value.size()&&cells<16){
            const unsigned char b=static_cast<unsigned char>(value[i]);
            const std::size_t n=b<128?1:b>=240?4:b>=224?3:2;
            if(i+n>value.size())break;
            i+=n;++cells;
            if(cells<16)last=i;
        }
        if(i==value.size())return std::string(value);
        return std::string(value.substr(0,last))+"…";
    }

    static Layout Measure(const std::vector<Row>& rows,
                          const std::vector<Section>& sections) {
        Layout result;
        int previous=-1,line=0;
        if(!sections.empty()&&sections.front().Nested){
            result.Groups.resize(rows.size());result.Lines.resize(rows.size());
            for(int group=0;group<static_cast<int>(sections.size());++group){
                result.Roofs.push_back(line);
                if(sections[group].Title.empty()){result.Floors.push_back(line);continue;}
                line+=2; // title outside roof, then names
                for(std::size_t i=0;i<rows.size();++i)if(rows[i].Group==group){
                    result.Groups[i]=group;result.Lines[i]=line++;
                }
                result.Floors.push_back(line++);
            }
            result.TotalLines=line;return result;
        }
        for(const auto& item:rows){
            if(item.Group!=previous){
                if(previous!=-1)++line; // preceding rounded floor
                if(item.Group>=0&&item.Group<static_cast<int>(sections.size())&&
                   !sections[static_cast<std::size_t>(item.Group)].Title.empty())++line;
                ++line; // new rounded roof
                previous=item.Group;
            }
            result.Groups.push_back(item.Group);
            result.Lines.push_back(line++);
        }
        if(previous!=-1)++line;
        result.TotalLines=line;
        return result;
    }

    // Identical edge-triggered viewport movement for every Portal list.
    static int KeepVisible(int scroll,int first,int last,int visible,int total){
        if(first<scroll)scroll=first;
        if(last>=scroll+visible)scroll=last-visible+1;
        return std::clamp(scroll,0,std::max(0,total-visible));
    }

    // top/bottom are the available border rails (not the enclosing pane).
    // Clip the real rows, including roofs and floors, without synthetic caps.
    static void Draw(Canvas& canvas,const std::vector<Row>& rows,
                     const std::vector<Section>& sections,int top,int bottom,
                     int scroll=0,int selectionBase=100,int focus=0) {
        if(bottom<top)return;
        const auto layout=Measure(rows,sections);
        const auto roof="╭"+Canvas::Repeat("─",20)+"╮";
        const auto floor="╰"+Canvas::Repeat("─",20)+"╯";
        const auto drawRow=[&](std::size_t i,int y){
            const auto& row=rows[i];
            canvas.Target(3,y,22,y,selectionBase+static_cast<int>(i),true);
            const bool pinned=!row.Disabled&&(row.Own||!row.Transient);
            // One marker per row. Merit reveals the state underneath the dot.
            if(row.Merit&&(row.Disabled||pinned)){
                canvas.PutBold(y,NameColumn-2,row.Disabled?"x":"✓",
                    row.Selected?Palette::Focus:row.Disabled||row.Own?Palette::SecondaryInactive:Palette::Secondary);
            }else if(!row.Merit&&row.Active){
                canvas.PutBold(y,NameColumn-2,"→",row.Selected?Palette::Focus:row.Disabled?Palette::SecondaryInactive:Palette::Secondary);
            }else canvas.PutFocusDot(y,NameColumn-2,row.Selected);

            const auto name=NameCells(row.Name);
            if(row.ScribeHue>=0){
                using Mark=Canvas::ScribeMark;
                const auto mark=row.Disabled?Mark::Blocked:pinned?Mark::Pinned:Mark::Unpinned;
                canvas.PutScribe(y,NameColumn,name,row.ScribeHue,mark,row.Selected);
                return;
            }
            const int hue=row.Selected?Palette::Focus:row.Disabled?Palette::SecondaryInactive:
                row.Active&&!row.Own?Palette::Primary:Palette::Secondary;
            if(pinned)canvas.PutBold(y,NameColumn,name,hue);
            else canvas.PutSlot(y,NameColumn,name,hue);
        };
        const auto drawBox=[&](int a,int b,int ink){
            for(int y=std::max(top,a);y<=std::min(bottom,b);++y){
                if(y==a)canvas.PutSlot(y,2,roof,ink);
                else if(y==b)canvas.PutSlot(y,2,floor,ink);
                else {canvas.PutSlot(y,2,"│",ink);canvas.PutSlot(y,23,"│",ink);}
            }
        };
        if(!layout.Roofs.empty()){
            for(std::size_t g=0;g<sections.size();++g){
                const auto& section=sections[g];
                const int titleY=top+layout.Roofs[g]-scroll;
                const int a=titleY+1,b=top+layout.Floors[g]-scroll;
                const bool selected=section.Boundary&&section.Boundary==focus;
                const bool inside=selected||(focus>=selectionBase&&focus<selectionBase+static_cast<int>(rows.size())&&rows[focus-selectionBase].Group==static_cast<int>(g));
                const int ink=inside?Palette::Focus:Palette::SecondaryBorder;
                if(titleY>=top&&titleY<=bottom&&!section.Title.empty()){
                    canvas.PutBold(titleY,NameColumn,section.Title,selected?Palette::Focus:Palette::Primary);
                    if(section.Active)canvas.PutBold(titleY,NameColumn-2,"→",Palette::Secondary);
                    if(section.Boundary)canvas.Target(3,titleY,22,titleY,section.Boundary,true);
                }
                drawBox(a,b,ink);
                for(std::size_t i=0;i<rows.size();++i)if(rows[i].Group==static_cast<int>(g)){
                    const int y=top+layout.Lines[i]-scroll;if(y>=top&&y<=bottom)drawRow(i,y);
                }
            }
            return;
        }
        for(std::size_t first=0;first<rows.size();){
            std::size_t last=first;
            while(last+1<rows.size()&&rows[last+1].Group==rows[first].Group)++last;
            const int start=top+layout.Lines[first]-scroll;
            const int end=top+layout.Lines[last]-scroll;
            const int actualRoof=start-1,actualFloor=end+1;
            drawBox(actualRoof,actualFloor,Palette::SecondaryBorder);
            const int group=rows[first].Group;
            if(group>=0&&group<static_cast<int>(sections.size())&&actualRoof-1>=top&&actualRoof-1<=bottom)
                canvas.PutBold(actualRoof-1,NameColumn,sections[group].Title,Palette::Primary);
            for(std::size_t i=first;i<=last;++i){
                const int y=top+layout.Lines[i]-scroll;
                if(y>=top&&y<=bottom)drawRow(i,y);
            }
            first=last+1;
        }
    }
};
} // namespace Mowsie
