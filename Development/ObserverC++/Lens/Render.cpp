#include "ObserverC++/Interface/Interface.hpp"
#include "ObserverC++/Crumb/Crumb.hpp"

namespace Mowsie {


    void Interface::Frame(Canvas& c,Clock::time_point now) {
        CurrentTerminalHeight=c.Height;
        if(c.Width<MinimumWidth||c.Height<MinimumHeight) {
            c.Center(std::max(1,c.Height/2),"Mowsie requires 80 x 24",Canvas::Tone::Secondary);
            return;
        }
        if(TitleScreen){RenderTitle(*TitleScreen,c,now);return;}
        // Input and output flank the central navigation panel.
        using T=Canvas::Tone;
        const int width=c.Width;
        const int centerColumn=Canvas::CenterX(width);
        const auto navTone=[&](int id){
            return !InPage&&!ColorsEditing&&Tab==id?T::Primary:T::Secondary;
        };
        // Master Output is the denominator for EVERY per-Core bar. The
        // master rate and outgoing bars share the same send-batch accounting.
        const double totalIn=DisplayedRates.Rx,
                     totalOut=DisplayedRates.Tx;
        // Fixed 32-cell navigation chamber stays centered. Extra terminal
        // width belongs to the OUTER Input and Output chambers.
        const int leftEnd=(width-32)/2,navEnd=leftEnd+32;
        // Closed I/O chambers, mirroring outwards from the navigation box.
        // Keep the top and bottom rails intact, including the outside walls.
        const auto chamberPanel=[&](int x1,int x2,T border){
            c.Put(1,x1,"╭"+Canvas::Repeat("─",x2-x1-1)+"╮",border);
            c.Put(2,x1,"│",border);
            c.Put(2,x2,"│",border);
            c.Put(3,x1,"╰"+Canvas::Repeat("─",x2-x1-1)+"╯",border);
        };
        chamberPanel(1,leftEnd,T::HeaderBorder);
        chamberPanel(leftEnd+1,navEnd,!InPage&&!ColorsEditing?T::Primary:T::HeaderBorder);
        chamberPanel(navEnd+1,width,T::HeaderBorder);
        // The I/O rate notches are laid out from the center navigation
        // OUTWARD, with matching single-cell inner rails. Neither the words
        // Input / Output nor their unit suffixes may shift as traffic varies.
        // Only the four-character numeric readout is right-aligned in its own
        // fixed slot. This also keeps both downward-facing curls stationary.
        // At 80 columns, Input's inner curl is x22 and Output's x59,
        // leaving exactly one horizontal rail cell next to each nav wall.
        const auto rateNotch=[&](bool input,double bytes){
            const std::string_view name=input?"Input":"Output";
            const int centerCurl=input?leftEnd-2:navEnd+3;
            // One blank from the curl to its label, and one between the name,
            // numeric slot and unit. The outer end has one final blank.
            const int nameX=input?
                centerCurl-1-4-1-4-1-static_cast<int>(name.size()):
                centerCurl+2;
            const int numberX=nameX+static_cast<int>(name.size())+1;
            const int unitX=numberX+5;
            const int outerCurl=input?nameX-2:unitX+5;
            const auto curlRgb=ThemeRgb(c.ThemeConfig.Colors,Palette::PrimaryBorder);
            // Explicitly clear the horizontal rail in all four breathing
            // spaces. Otherwise the old border's dash shows through there.
            for(const int gapX:{nameX-1,numberX-1,unitX-1,unitX+4})
                c.Put(1,gapX," ",T::HeaderBorder);
            c.PutRgb(1,input?outerCurl:centerCurl,"╮",curlRgb);
            c.PutBold(1,nameX,name,T::PanelBorder);
            c.Put(1,numberX,RateText(bytes),T::PanelBorder);
            c.PutRgb(1,input?centerCurl:outerCurl,"╭",curlRgb);
        };
        rateNotch(true,totalIn);
        rateNotch(false,totalOut);
        // Space opens the shared ten-color palette along the navigation rail.
        if(ColorsEditing){
            for(int i=0;i<10;++i){
                const int x=leftEnd+2+i*3;
                const bool focused=ColorFocus==i;
                c.Put(3,x,"(",focused?T::Primary:T::HeaderBorder);
                c.PutRgb(3,x+1,"•",ThemeRgb(StageTheme,static_cast<std::size_t>(i)));
                c.Put(3,x+2,")",focused?T::Primary:T::HeaderBorder);
            }
        }
        const int navX=leftEnd+1;
        const int relicX=centerColumn-2; // Five-letter label centered with Shell
        c.PutBold(2,navX+3,"Prism",navTone(2));
        c.PutBold(2,relicX,"Relic",navTone(0));
        c.PutBold(2,navX+24,"Focus",navTone(3));
        // At full scale the meter fills all *interior* cells, stopping just
        // before the restored outer chamber walls.
        c.EdgeFlowMeter(2,2,leftEnd-2,TotalMeter.Rx,true);
        c.EdgeFlowMeter(2,navEnd+2,width-navEnd-2,TotalMeter.Tx,false);

        if(Tab==0) {
            if(TraceOpen)RenderTrace(c);
            else RenderRelic(c,centerColumn);
        }else if(Tab==2){
            RenderPortal(c);
        }else if(Tab==3){
            RenderFields(c,now);
        }
        // The three-box navigation header is shared by all main views.
        if(now<MessageUntil && Tab!=0 && Tab!=2){
            if(Tab==3){
                const int visible=std::min(CachedFieldCapacity,
                    std::max(0,FieldCount()-FieldScroll));
                const int usedRows=(visible+std::max(1,CachedFieldColumns)-1)/std::max(1,CachedFieldColumns);
                // Don't overwrite the bottom brick when the grid fits flush.
                if(3+7*usedRows<c.Height)c.Put(c.Height,3,Message,Canvas::Tone::Secondary);
            }else if(Tab!=3)
                c.Put(c.Height-2,3,Message,Canvas::Tone::Secondary);
        }
    }

} // namespace Mowsie
