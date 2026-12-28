#include "ObserverC++/Interface/Interface.hpp"
#include "ObserverC++/Relic/ShellView.hpp"
#include <set>

namespace Mowsie {

    const std::vector<Core::Key>& Interface::ShellRows() {
        std::set<Core::Key> available;
        for(const auto& key:Geometry.Scribes())
            if(!Custody.OwnsKey(key) && !Geometry.Blocked(key))available.insert(key);

        // While browsing, keep existing names in place and rank only newcomers.
        if(Tab==0 && !TraceOpen && InPage && Selection>=100)
            std::erase_if(FrozenShell,[&](const auto& key){return !available.erase(key);});
        else FrozenShell.clear();

        const auto start=FrozenShell.size();
        FrozenShell.insert(FrozenShell.end(),available.begin(),available.end());
        const auto rate=[&](const auto& key){
            const auto it=ScribeRank.find(key);
            return it==ScribeRank.end()?std::size_t{}:it->second;
        };
        std::sort(FrozenShell.begin()+start,FrozenShell.end(),[&](const auto& a,const auto& b){
            const bool chosen=Geometry.Reserved(a),otherChosen=Geometry.Reserved(b);
            if(chosen!=otherChosen)return chosen;
            const bool blocked=Geometry.ShellBlocked(a),otherBlocked=Geometry.ShellBlocked(b);
            if(blocked!=otherBlocked)return !blocked;
            const auto x=rate(a),y=rate(b);
            return x!=y?x>y:a<b;
        });
        return FrozenShell;
    }

    void Interface::FocusShellRow(int row) {
        if(row<0){Selection=25;return;}
        if(row>=static_cast<int>(ShellRows().size()))return;
        Selection=100+row;
        ShellScroll=std::clamp(ShellScroll,row-cachedShellCapacity+1,row);
    }

    void Interface::SelectShellEntry() {
        const auto& rows=ShellRows();
        const int index=Selection-100;
        if(index<0||index>=static_cast<int>(rows.size()))return;
        const auto& key=rows[index];
        try{
            const auto next=Geometry.Reserved(key)?Relic::Mode::Blocked:
                Geometry.ShellBlocked(key)?Relic::Mode::Transient:Relic::Mode::Retained;
            SetShellInterest(key,next);
            ShellFlashSelection=Selection;
            ShellFlashUntil=Clock::now()+Flux<6>;
        }catch(const std::exception& e){Note(e.what());}
    }

    void Interface::ToggleScribe() {
        Settings.Scribe=!Settings.Scribe;
        Geometry.SetScribe(Settings.Scribe);

        NextHeartbeat=Clock::time_point::min();
        RefreshHeartbeat(true);
        SaveSettings();
        ShellFlashSelection=24;ShellFlashUntil=Clock::now()+Flux<6>;
    }

    void Interface::StartNameEdit() {
        NameEditing=true; StageName=Settings.MowsieName;
        NameCursor=StageName.size();
    }
    void Interface::CommitNameEdit() {
        if(!Core::ValidPublicName(StageName)||StageName.find(':')!=std::string::npos){Note("Use 1–16 bytes without colons");return;}
        const auto key=*Custody.PublicArc();
        Custody.RenameIdentity(key,StageName);Geometry.SetName(key,StageName);
        Settings.MowsieName=StageName;Recite();SaveSettings();
        NameEditing=false;Selection=210;RefreshHeartbeat(true);
    }

    void Interface::RenderRelic(Canvas& c,int centerColumn) {
        using T=Canvas::Tone;

        const bool heartbeatFocused=InPage&&Selection==24;
        const bool heartbeatFlash=ShellFlashSelection==24&&Clock::now()<ShellFlashUntil;
        c.Panel(4,6,"",heartbeatFocused||heartbeatFlash);
        const auto ownName=ClipCells(Settings.MowsieName,16);
        // The heartbeat advertises occupied Origins, independent of Shell seats.
        const auto load=PercentText(Geometry.Saturation());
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
        const int nameLeft=ShellView::NameStart(centerColumn,ShellView::NameCells);
        const int nameRight=nameLeft+ShellView::NameCells-1;
        c.TopNotch(shellTop,"  Shell  ",InPage&&Selection==25,shellRail,25);
        const auto& shellRows=ShellRows();
        const int capacity=std::max(1,shellBottom-shellTop-4);
        const auto drawTraffic=[&](int y,Meter meter){
            c.EdgeFlowMeter(y,2,nameLeft-3,meter.Rx,true);
            c.EdgeFlowMeter(y,nameRight+2,c.Width-nameRight-2,meter.Tx,false);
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
            const auto& key=shellRows[static_cast<std::size_t>(ShellScroll+index)];
            const bool focused=focusVisible(100+ShellScroll+index);
            const auto* name=Geometry.NameFor(key);
            const int y=shellTop+3+index;
            const auto shown=ClipCells(name?*name:"",ShellView::NameCells);
            const int nameX=ShellView::NameStart(centerColumn,CellMetrics::ScreenCells(shown));
            c.Target(nameLeft,y,nameRight,y,100+ShellScroll+index,true);
            const auto mark=Geometry.Reserved(key)?Canvas::ScribeMark::Pinned:
                Geometry.ShellBlocked(key)?Canvas::ScribeMark::Blocked:Canvas::ScribeMark::Unpinned;
            c.PutScribe(y,nameX,shown,key.front(),mark,focused);
            const auto meter=ScribeMeters.find(key);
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
        const auto center=ThemeRgb(theme,Palette::Fade1),edge=ThemeRgb(theme,Palette::Fade2);
        const int columns=c.Width-2;
        const auto heights=ShellView::CpuHeights(CpuTrace,columns,graphRows,ShellView::CpuSpan::Live);
        for(int r=0;r<graphRows;++r){
            const double amplitude=(std::abs(2*r+1-graphRows)-1)/static_cast<double>(graphRows-2);
            const auto color=MixRgb(center,edge,amplitude);
            std::string cells;
            cells.reserve(static_cast<std::size_t>(std::max(0,columns))*3);
            for(std::size_t dot=0;dot<heights.size();dot+=2){
                const auto glyph=Canvas::MirroredBraille(r,heights[dot],heights[dot+1],graphRows);
                cells+=glyph=="⠀"?" ":glyph;
            }
            c.GraphRow(resourceTop+1+r,cells,color);
        }
    }

    void Interface::NavigateRelicVertical(bool down) {
        if(Selection==24){if(down)Selection=25;else{InPage=false;Selection=0;}}
        else if(Selection==25){Selection=down?28:24;}
        else if(Selection>=100)FocusShellRow(Selection-100+(down?1:-1));
        else if(Selection==28){if(!down)Selection=25;}
    }

} // namespace Mowsie
