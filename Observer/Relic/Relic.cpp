#include "Observer/Interface/Interface.hpp"
#include <numeric>

namespace Mowsie {



    std::vector<Interface::ShellEntry> Interface::ShellRows() const {
        std::vector<ShellEntry> rows;
        for(const auto& key:Geometry.Scribes()){
            if(Custody.OwnsKey(key))continue;
            if(!Geometry.Blocked(key))rows.push_back({key});
        }
        std::stable_sort(rows.begin(),rows.end(),[&](const auto& a,const auto& b){
            const bool sx=Geometry.Selected(a.Signed),sy=Geometry.Selected(b.Signed);
            if(sx!=sy)return sx>sy;
            {
                const auto rate=[&](const auto& key){const auto it=ScribeRank.find(key);return it==ScribeRank.end()?0ul:it->second;};
                if(rate(a.Signed)!=rate(b.Signed))return rate(a.Signed)>rate(b.Signed);
            }
            return a.Signed<b.Signed;
        });
        const bool shellInside=Tab==0&&!TraceOpen&&InPage&&Selection>=100;
        if(!shellInside){FrozenShell.clear();return rows;}
        if(FrozenShell.empty()){
            for(const auto& row:rows)FrozenShell.push_back(row.Signed);
        }else{
            FrozenShell.erase(std::remove_if(FrozenShell.begin(),FrozenShell.end(),[&](const auto& key){
                return std::none_of(rows.begin(),rows.end(),[&](const auto& row){return row.Signed==key;});
            }),FrozenShell.end());
            for(const auto& row:rows)
                if(std::find(FrozenShell.begin(),FrozenShell.end(),row.Signed)==FrozenShell.end())
                    FrozenShell.push_back(row.Signed);
        }
        std::vector<ShellEntry> frozen;
        for(const auto& key:FrozenShell)frozen.push_back({key});
        return frozen;
    }


    void Interface::FocusShellRow(int index,int visible) {
        const int row=std::clamp(index,0,std::max(0,static_cast<int>(ShellRows().size())-1));
        Selection=100+row;
        if(row<ShellScroll)ShellScroll=row;
        if(row>=ShellScroll+visible)ShellScroll=row-visible+1;
    }


    void Interface::SelectShellEntry() {
        auto rows=ShellRows();
        const int index=Selection-100;
        if(index<0||index>=static_cast<int>(rows.size()))return;
        const auto chosen=rows[static_cast<std::size_t>(index)];
        {
            const auto key=chosen.Signed;
            const auto* it=Geometry.NameFor(key);
            if(!it)return;
            try{
                const auto state=Geometry.State(key);
                SetFacetInterest(key,state==Relic::Mode::Retained?Relic::Mode::Transient:Relic::Mode::Retained,*it);
                NextHeartbeat=Clock::time_point::min();
                ShellFlashSelection=Selection;ShellFlashUntil=Clock::now()+150ms;
            }catch(const std::exception& e){Note(e.what());}
            return;
        }
    }

    void Interface::ToggleScribe() {
        Settings.Scribe=!Settings.Scribe;
        Geometry.SetScribe(Settings.Scribe);

        NextHeartbeat=Clock::time_point::min();
        RefreshHeartbeat(true);
        Save(Settings);
        ShellFlashSelection=24;ShellFlashUntil=Clock::now()+150ms;
    }

    void Interface::StartNameEdit() {
        NameEditing=true; StageName=Settings.MowsieName;
        NameCursor=StageName.empty()?0:StageName.size()-1;
    }
    void Interface::CommitNameEdit() {
        if(!Core::ValidPublicName(StageName)||StageName.find(':')!=std::string::npos){Note("Use 1–16 bytes without colons");return;}
        const auto key=*Custody.PublicArc();
        Custody.RenameIdentity(key,StageName);Geometry.SetName(key,StageName);
        Settings.MowsieName=StageName;Recite();Save(Settings);
        NameEditing=false;Selection=210;RefreshHeartbeat(true);
    }

    void Interface::RenderRelic(Canvas& c,int centerColumn) {
        using T=Canvas::Tone;

        const bool heartbeatFocused=InPage&&Selection==24;
        const bool heartbeatFlash=ShellFlashSelection==24&&Clock::now()<ShellFlashUntil;
        c.Panel(4,6,"",heartbeatFocused||heartbeatFlash);
        const auto ownName=ClipCells(Settings.MowsieName,16);
        const auto load=PercentText(ScribeLoad);
        const int half=std::min(centerColumn-20,c.Width-16-centerColumn);
        std::string arc=Custody.PublicArc()?Core::Hex(*Custody.PublicArc()):std::string{};
        int arcX=Canvas::CenterX(c.Width,static_cast<int>(arc.size()));
        if(static_cast<int>(arc.size())>2*half){
            arc=arc.substr(0,half)+"…"+arc.substr(arc.size()-half);
            arcX=centerColumn-half;
        }
        c.PutBold(5,3,ownName,heartbeatFlash?Palette::Focus:Palette::Primary);
        c.PutSlot(5,arcX,arc,heartbeatFlash?Palette::Focus:Palette::SecondaryInactive);
        c.PutBold(5,c.Width-14,Settings.Scribe?"Scribe":"Mowsie",heartbeatFlash?Palette::Focus:Settings.Scribe?Palette::Primary:Palette::Secondary);
        c.PutBold(5,c.Width-1-static_cast<int>(load.size()),load,heartbeatFlash?Palette::Focus:Settings.Scribe?Palette::Secondary:Palette::SecondaryInactive);
        c.Target(1,4,c.Width,6,24,true);
        const int shellTop=7;
        const int graphRows=std::max(4,2*((c.Height-8)/8));
        const int resourceTop=c.Height-graphRows-1;
        const int shellBottom=resourceTop-1;
        const bool shellInside=InPage&&Selection>=100;
        const auto shellRail=shellInside?T::Primary:T::HeaderBorder;
        c.Panel(shellTop,shellBottom,"",shellInside);
        const int centerNameX=Canvas::CenterX(c.Width,16);
        c.TopNotch(shellTop,"  Shell  ",InPage&&Selection==25,shellRail,25);
        const auto shellRows=ShellRows();
        if(!shellInside)for(const auto& entry:shellRows)FrozenShell.push_back(entry.Signed);
        const int capacity=std::max(1,shellBottom-shellTop-4);
        const auto drawTraffic=[&](int y,Meter meter){
            c.EdgeFlowMeter(y,2,centerNameX-3,meter.Rx,true);
            c.EdgeFlowMeter(y,centerNameX+17,c.Width-centerNameX-17,meter.Tx,false);
        };
        const auto focusVisible=[&](int id){return InPage&&Selection==id&&
            (ShellFlashSelection!=id||Clock::now()>=ShellFlashUntil);};
        c.PutBold(shellTop+2,Canvas::CenterX(c.Width,7),"Origins",
            Settings.Scribe?Palette::Primary:Palette::SecondaryInactive);
        drawTraffic(shellTop+2,OriginMeter);
        cachedShellCapacity=capacity;
        const int rowCount=static_cast<int>(shellRows.size());
        ShellScroll=std::clamp(ShellScroll,0,std::max(0,rowCount-capacity));
        // Both directions use the same measured aggregate link scale.
        for(int index=0;index<capacity&&ShellScroll+index<rowCount;++index){
            if(ShellScroll+index>=static_cast<int>(shellRows.size())){
                c.Put(shellTop+3+index,centerColumn,"·",T::Dim);continue;
            }
            const auto& entry=shellRows[static_cast<std::size_t>(ShellScroll+index)];
            const bool focused=focusVisible(100+ShellScroll+index);
            std::string name;
            {
                if(const auto* label=Geometry.NameFor(entry.Signed))name=*label;
            }
            const int y=shellTop+3+index;
            const auto shown=ClipCells(name,16);
            const int cells=static_cast<int>(std::count_if(shown.begin(),shown.end(),
                [](unsigned char ch){return (ch&0xc0)!=0x80;}));
            const int nameX=Canvas::CenterX(c.Width,cells);
            c.Target(centerNameX,y,centerNameX+15,y,100+ShellScroll+index,true);
            c.PutSlot(y,nameX,shown,focused?Palette::Focus:Geometry.Selected(entry.Signed)?Palette::Primary:Palette::Secondary);
            const auto meter=ScribeMeters.find(entry.Signed);
            drawTraffic(y,meter==ScribeMeters.end()?Meter{}:meter->second);
        }
        // Passive corner readouts share the inverted Title rail.
        const int titleX=centerColumn-5;
        c.Notch(shellBottom,titleX,"  Title  ",InPage&&Selection==28?T::Primary:T::Secondary,true,true,shellRail);
        c.Put(shellBottom-1,titleX,"╭─────────╮",shellRail);
        c.Target(titleX,shellBottom-1,titleX+10,shellBottom,28,true);
        constexpr int corner=13;
        c.Put(shellBottom-1,1,"╰"+Canvas::Repeat("─",corner-1)+"╮",shellRail);
        c.Put(shellBottom-1,c.Width-corner,"╭"+Canvas::Repeat("─",corner-1)+"╯",shellRail);
        c.Put(shellBottom,1,std::string(corner,' '),shellRail);
        c.Put(shellBottom,c.Width-corner+1,std::string(corner,' '),shellRail);
        c.Put(shellBottom,corner+1,"╰",shellRail);
        c.Put(shellBottom,c.Width-corner,"╯",shellRail);
        const auto cornerLabel=[&](int x,std::size_t count,std::string_view word){
            const auto number=std::to_string(count);
            const auto text=std::string(3-number.size(),' ')+number+" "+std::string(word);
            const int left=x+(corner-static_cast<int>(text.size()))/2;
            c.PutSlot(shellBottom,left,text,Palette::SecondaryInactive);
            c.PutBold(shellBottom,left+4,word,Palette::SecondaryInactive);
        };
        cornerLabel(1,Settings.Origins,"Origins");
        cornerLabel(c.Width-corner+1,Settings.Shards,"Shards");

        // One genuine CPU history reflected across both axes.
        c.Panel(resourceTop,c.Height,"",false);
        const auto cpuText="CPU "+PercentText(CpuLoad);
        const int cpuX=Canvas::CenterX(c.Width,14);
        c.Notch(c.Height,cpuX," "+cpuText+" ",T::PanelBorder,true,false);
        c.PutBold(c.Height,cpuX+2,"CPU",T::PanelBorder);
        const auto& theme=c.ThemeConfig.Colors;
        const auto cool=ThemeRgb(theme,Palette::Fade2),hot=ThemeRgb(theme,Palette::Fade1);
        const int columns=c.Width-2,mid=columns;
        const auto halfAt=[&](int dot){
            const auto age=static_cast<std::size_t>(dot<mid?mid-1-dot:dot-mid);
            if(age>=CpuTrace.size())return 0;
            return static_cast<int>(std::ceil(std::clamp(CpuTrace[age],0.0,100.0)*2*graphRows/100.0));
        };
        for(int r=0;r<graphRows;++r){
            const double amplitude=(std::abs(2*r+1-graphRows)-1)/static_cast<double>(graphRows-2);
            const auto color=MixRgb(cool,hot,amplitude);
            std::string cells;
            cells.reserve(static_cast<std::size_t>(std::max(0,columns))*3);
            for(int col=0;col<columns;++col){
                const auto glyph=Canvas::MirroredBraille(r,halfAt(2*col),halfAt(2*col+1),graphRows);
                cells+=glyph=="⠀"?" ":glyph;
            }
            c.GraphRow(resourceTop+1+r,cells,color);
        }
    }

    void Interface::NavigateRelicVertical(bool down) {
        const int count=static_cast<int>(ShellRows().size());
        if(Selection==24){if(down)Selection=25;else{InPage=false;Selection=0;}}
        else if(Selection==25){Selection=down?28:24;}
        else if(Selection>=100){const int row=Selection-100+(down?1:-1);if(row<0)Selection=25;else if(row<count)FocusShellRow(row,cachedShellCapacity);}
        else if(Selection==28){if(!down)Selection=25;}
    }

} // namespace Mowsie
