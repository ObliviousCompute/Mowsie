#include "ObserverC++/Lens/Clipboard/Clipboard.hpp"
#include "ObserverC++/Interface/Interface.hpp"
#include "ObserverC++/Lens/Window/Window.hpp"
#include <ctime>
#include <cstdlib>
#include <cerrno>
#include <unistd.h>

namespace Mowsie {

    void Interface::RefreshFieldRows(){
        const auto alive=[&](const auto& row){return Geometry.HasField(row.Address)||(Geometry.Contains(row.Address)&&Geometry.ContinuumPending(row.Address));};
        const auto allowed=[&](const auto& row){return !Geometry.Blocked(row.Address);};
        if(std::all_of(KnownFields.begin(),KnownFields.end(),alive) && std::is_partitioned(KnownFields.begin(),KnownFields.end(),allowed))return;
        const auto selected=[&](int i)->std::optional<Core::Hash>{return i>=0&&i<static_cast<int>(KnownFields.size())?std::optional{KnownFields[static_cast<std::size_t>(i)].Address}:std::nullopt;};
        const auto field=selected(FieldFocus-1),portal=selected(PortalActiveField);
        std::erase_if(KnownFields,[&](const auto& row){return !alive(row);});
        std::stable_partition(KnownFields.begin(),KnownFields.end(),allowed);
        const auto find=[&](const auto& key){return key?FieldIndex(*key):-1;};
        if(FieldFocus>0){FieldFocus=std::max(0,find(field)+1);if(!FieldFocus)FieldControl=0;if(Tab==3&&Selection>=100)Selection=100+FieldFocus;}
        if(PortalActiveField>=0){PortalActiveField=find(portal);if(PortalActiveField<0){HeaderFlashSelection=0;PortalRecipientMode=false;ClearPortalDraft();}}
    }
    void Interface::SetSelectedFieldSlots(std::size_t count){
        if(FieldFocus<=0 || FieldFocus>static_cast<int>(KnownFields.size()))return;
        const auto arc=KnownFields[static_cast<std::size_t>(FieldFocus-1)].Address;
        if(Geometry.Blocked(arc))return;
        SetFieldSlots(arc,count==1&&WireFocus.Slots(arc)==1?0:count);RefreshFieldRows();
    }

 // Admitted economic Fields; discovered Fields are observed, not auto-participants.
    int Interface::FieldCount() const {
        return 1+static_cast<int>(KnownFields.size());
    }


    bool Interface::OnNewField() const {return FieldFocus==0;}


    void Interface::FocusField(int index) {
        FieldControl=0;FieldFocus=std::clamp(index,0,FieldCount()-1);
        Selection=100+FieldFocus;
        const int columns=std::max(1,CachedFieldColumns);
        const int rows=std::max(1,CachedFieldCapacity/columns);
        const int row=FieldFocus/columns,first=FieldScroll/columns;
        if(row<first)FieldScroll=row*columns;
        if(row>=first+rows)FieldScroll=(row-rows+1)*columns;
    }


    void Interface::ResetFieldDraft(bool creating){
        FieldCreating=creating;
        FieldCreateFocus=creating?1:0;
        FieldInvalid.fill(false);
        FieldDraft={};
        FieldCursor={};
        if(creating)FieldScroll=0;
        FocusField(0);
    }

    void Interface::FieldGo(int target){
        FieldCreateFocus=target;
        if(target>=2&&target<=4){
            const auto& value=FieldDraft[static_cast<std::size_t>(target-2)];
            FieldCursor[static_cast<std::size_t>(target-2)]=value.size();
        }
    }


    void Interface::FieldArrow(bool horizontal,bool positive){
        if(FieldCreating){
            if(horizontal&&FieldCreateFocus>=2&&FieldCreateFocus<=4){
                const auto i=static_cast<std::size_t>(FieldCreateFocus-2);
                Runes{FieldDraft[i],FieldCursor[i]}.Key(positive?"right":"left",i==2?10:16);
            }else if(!horizontal){
                FieldGo(std::clamp(FieldCreateFocus+(positive?1:-1),1,4));
            }
            return;
        }
        if(FieldControl){
            const int cell=FieldControl-1,delta=positive?1:-1;
            const int axis=horizontal?cell%3:cell/3;
            if(axis+delta>=0&&axis+delta<3)FieldControl+=delta*(horizontal?1:3);
            return;
        }
        if(!horizontal)return;
        const int columns=std::max(1,CachedFieldColumns);
        const int neighbor=FieldFocus+(positive?1:-1);
        if(neighbor>=0&&neighbor<FieldCount()&&neighbor/columns==FieldFocus/columns){
            FocusField(neighbor);
        }
    }

    void Interface::FieldTab(bool backwards){
        if(FieldCreating){FieldGo(std::clamp(FieldCreateFocus+(backwards?-1:1),1,4));return;}
        FocusField((FieldFocus+FieldCount()+(backwards?-1:1))%FieldCount());
    }

    // The three draft rows are immediately editable; placeholders are never saved.
    bool Interface::FieldEditKey(std::string_view key){
        if(!FieldCreating)return false;
        // No accidental q/typing while the draft's outer frame is selected.
        if(FieldCreateFocus<2||FieldCreateFocus>4)
            return key.size()==1||key=="clear"||key=="backspace"||key=="delete";
        const auto i=static_cast<std::size_t>(FieldCreateFocus-2);
        FieldInvalid[i]=false;
        const bool mass=i==2;
        const auto result=Runes{FieldDraft[i],FieldCursor[i]}.Key(key,mass?10:16,mass);
        if(result==Runes::Result::Invalid)Note("Mass takes digits only");
        if(result==Runes::Result::Full)Note(mass?"Mass is at most ten digits":"Names max 16 bytes");
        return result!=Runes::Result::Pass;
    }


    void Interface::GenesisField(){
        // The currency may use the natural default, but Field and Mass
        // must be explicitly supplied. Invalid rows remain visibly red.
        if(FieldDraft[1].empty())FieldDraft[1]="Salt";
        FieldInvalid={FieldDraft[0].empty(),false,FieldDraft[2].empty()};
        std::uint64_t mass=0;
        if(!FieldInvalid[2]){
            for(char ch:FieldDraft[2]){
                if(ch<'0'||ch>'9'){FieldInvalid[2]=true;break;}
                mass=mass*10u+static_cast<unsigned>(ch-'0');
            }
            if(!FieldInvalid[2]&&(mass==0||mass>UINT32_MAX))FieldInvalid[2]=true;
        }
        if(FieldInvalid[0]||FieldInvalid[2]){
            Note("Genesis needs a Field name and Mass (1–4,294,967,295)");return;
        }
        const std::string name=FieldDraft[0],currency=FieldDraft[1];

        const auto owner=Custody.PublicArc();
        if(!owner){
            Note("Configure a signed public identity before Genesis");return;
        }
        try {
            const auto field=Core::Field::Amber(name,currency,mass,*owner);
            const auto address=Geometry.PrimeField(field);
            ResetFieldDraft(false);
            try {
                SaveSingularity(address);
                RememberField(address);
                Note("Genesis saved locally: "+name);
            }catch(const std::exception& error){
                Note(std::string("Genesis is in RAM, but not saved: ")+error.what());
            }
        }catch(const std::exception& e){Note(std::string("Genesis refused: ")+e.what());}
    }


    void Interface::RememberField(Core::Hash address){
        if(!Geometry.HasField(address))return;
        Relic::Attune::RememberField(address);
        ShowRememberedField(address);
    }

    void Interface::ShowRememberedField(Core::Hash address){
        if(std::none_of(KnownFields.begin(),KnownFields.end(),
            [&](const CreatedField& entry){return entry.Address==address;})){
            // Selection is a position in the roster, not an economic key.
            // Preserve any currently selected Field as new entries arrive.
            if(PortalActiveField>=0)++PortalActiveField;
            if(FieldFocus>0)++FieldFocus;
            KnownFields.insert(KnownFields.begin(),{address});
        }
    }

    void Interface::SyncField(Core::Hash address){

        if(Geometry.Blocked(address)){Note("Inactive Facet");return;}
        if(!Udp || (!Geometry.HasField(address)&&!Geometry.ContinuumPending(address))){
            Note("Sync requires a locally admitted Field and network");return;
        }
        try {
            RequestField(address);
            Note("Sync requested");
        }catch(const std::exception& e){Note(std::string("Sync not sent: ")+e.what());}
    }

    void Interface::PurgeField(Core::Hash address){
        try{
            const auto owner=Custody.PublicArc();
            const auto cusp=owner?Geometry.Continuum(address,*owner):0;
            RequestField(address,true);
            PurgeNotice=PurgeStatus{address,(cusp/10+1)*10,{}};
        }
        catch(const std::exception& e){Note(e.what());}
    }
    void Interface::SyncSelectedField(){
        int index=-1;
        if(Tab==3)index=FieldFocus-1;
        else if(PortalActiveField>=0)index=PortalActiveField;
        if(index<0 || index>=static_cast<int>(KnownFields.size())){
            Note("Choose an admitted Field for Sync");return;
        }
        SyncField(KnownFields[static_cast<std::size_t>(index)].Address);
    }


void Interface::TraceEnter(){
    if(Selection<1||Selection>TraceControls)return;
    if(Selection==3){
        MatrixLeave();Selection=3;AlignFlashUntil=Clock::now()+Flux<5>;return;
    }
    const int i=Selection-1;
    if(!TraceEditing){
        const int values[]={static_cast<int>(Settings.Origins),Settings.Dust,0,Settings.Tails,static_cast<int>(Settings.Shards),static_cast<int>(Geometry.ShellCapacity())};
        TraceNumber.Begin(values[i]);TraceEditing=true;return;
    }
    const int value=TraceNumber.Value(TraceMin[i],TraceMax[i]);
    switch(Selection){
        case 6:
            try{SetShellCapacity(static_cast<std::size_t>(value));TraceEditing=false;}
            catch(const std::exception& e){MatrixAppend(e.what());}
            return; // Saved in [Shell], not [Compute].
        case 1: Settings.Origins=value;Geometry.SetOriginCapacity(value);break;
        case 5: Settings.Shards=value;Geometry.SetShardCapacity(value);WireFocus.ResizeSet(value);break;
        case 2: Settings.Dust=value;WireFocus.SetDustWindow(value);break;
        case 4: Settings.Tails=value;Geometry.SetTailCapacity(value);break;
    }
    SaveSettings();TraceEditing=false;
}
void Interface::MatrixFreeze(){
    Selection=0;TraceEditing=false;
    // Freeze the VIEW only. The 500-entry flight recorder continues receiving
    // real observations, even while the operator browses older evidence.
    MatrixFrozen=true;FieldMatrixFrozen=FieldMatrixLog;
    FieldMatrixLine=-1;
    FieldMatrixTop=std::max(0,static_cast<int>(FieldMatrixFrozen.size())-
                             std::max(0,CurrentTerminalHeight-9));
    FieldMatrixFocus=1;
}

void Interface::MatrixLeave(){
    FieldMatrixFocus=0;FieldMatrixLine=-1;FieldMatrixTop=0;TraceEditing=false;Selection=0;
    MatrixFrozen=false;FieldMatrixFrozen.clear();
}

void Interface::CopyMatrixLine(){
    if(FieldMatrixFocus!=2||FieldMatrixLine<0||
       FieldMatrixLine>=static_cast<int>(FieldMatrixFrozen.size()))return;
    MatrixCopy(FieldMatrixFrozen[static_cast<std::size_t>(FieldMatrixLine)]);
}

void Interface::MatrixCopy(std::string_view data){
    const bool ok=!data.empty()&&Clipboard::CopyPublic(data,false);
    TraceFlashUntil=Clock::now()+Flux<5>;
    MatrixAppend(ok?"Copied":"Copy failed");
}

static constexpr std::size_t TraceCapacity=500;

void Interface::MatrixAppend(std::string entry){
    // A bounded diagnostic recording, not an economic ledger. Use wall-clock
    // time only for operator correlation across computers, never admissibility.
    const auto now=Relic::Hex::Wall::now();
    const auto ms=std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count()%1000;
    const std::time_t seconds=Relic::Hex::Wall::to_time_t(now);
    std::tm utc{};
    gmtime_r(&seconds,&utc);
    char clock[24]{};
    std::snprintf(clock,sizeof(clock),"%02d:%02d:%02d.%03d",utc.tm_hour,utc.tm_min,utc.tm_sec,static_cast<int>(ms));
    // Keep the 500-line OSC 52 clipboard snapshot within typical terminal
    // size limits; never silently discard the beginning during Copy.
    if(entry.size()>108)entry.resize(108);
    FieldMatrixLog.emplace_back(std::string(clock)+"  "+entry);
    if(FieldMatrixLog.size()>TraceCapacity)FieldMatrixLog.pop_front();
}

std::string Interface::TraceSnapshot() const {
    // Copy the entire bounded recording, without silently truncating older
    // lines. Terminal clipboard support/size limits remain external.
    std::string data;
    const auto& snapshot=MatrixFrozen?FieldMatrixFrozen:FieldMatrixLog;
    for(const auto& line:snapshot)data+=line+'\n';
    return data;
}

void Interface::CopyMatrixLog(){MatrixCopy(TraceSnapshot());}

void Interface::SaveTrace(){
    // Manual export only. Unique 0600 files; never overwrite an earlier trace.
    const auto data=TraceSnapshot();
    const char* home=std::getenv("HOME");
    if(data.empty() || !home || *home!='/'){Note("Trace not saved");return;}
    std::string path=std::string(home)+"/Mowsie-Trace-XXXXXX.txt";
    const int fd=::mkstemps(path.data(),4);
    if(fd<0){Note("Cannot create Trace file");return;}
    std::size_t offset=0;
    while(offset<data.size()){
        const auto n=::write(fd,data.data()+offset,data.size()-offset);
        if(n<0 && errno==EINTR)continue;
        if(n<=0)break;
        offset+=static_cast<std::size_t>(n);
    }
    if(::close(fd)!=0 || offset!=data.size()){
        ::unlink(path.c_str());Note("Trace write failed");return;
    }
    const auto result="Saved ~/"+path.substr(path.rfind('/')+1);
    Note(result);MatrixAppend(result);
}

void Interface::RenderTrace(Canvas& c){
        using T=Canvas::Tone;
        constexpr int x=1,y=4,frameY=y+3,buttonWidth=11;
        constexpr int groupWidth=TraceControls*buttonWidth;
        const int w=c.Width,bottom=c.Height,first=(w-groupWidth)/2+1;
        const auto now=Clock::now();
        const bool flash=now<TraceFlashUntil;
        const bool inside=flash||(InPage&&FieldMatrixFocus==2);
        const auto rail=inside?T::Primary:T::HeaderBorder;
        c.Panel(frameY,bottom,"",inside);
        c.TopNotch(frameY,"  Trace  ",flash||(InPage&&FieldMatrixFocus==1),rail,25);
        // Mirror Shell’s corner cutouts above the frame. Leave the center
        // notch, its underline and the first log row in their original cells.
        const std::string version="v" MOWSIE_VERSION;
        const auto count=std::to_string(FieldMatrixLog.size())+"/"+std::to_string(TraceCapacity);
        const int corner=std::max({13,Window::Cells(version)+2,Window::Cells(count)+2});
        const auto blank=std::string(corner,' ');
        const auto edge=Canvas::Repeat("─",corner-1);
        c.Put(frameY,1,blank+"╭",rail);
        c.Put(frameY,w-corner,"╮"+blank,rail);
        c.Put(frameY+1,1,"╭"+edge+"╯",rail);
        c.Put(frameY+1,w-corner,"╰"+edge+"╮",rail);
        c.PutSlot(frameY,1+(corner-Window::Cells(version))/2,version,Palette::SecondaryInactive);
        c.PutSlot(frameY,w-corner+1+(corner-Window::Cells(count))/2,count,Palette::SecondaryInactive);
        Window::Inset(c,y,x,first-x,Palette::SecondaryBorder);
        Window::Inset(c,y,first+groupWidth,w-first-groupWidth+1,Palette::SecondaryBorder);
        constexpr std::string_view labels[TraceControls]={"Origins","Dust","Align","Tails","Shards","Scribes"};
        for(int i=0;i<TraceControls;++i){
            const bool active=InPage&&!FieldMatrixFocus&&Selection==i+1;
            const bool editing=active&&TraceEditing;
            const bool aligned=i==2&&now<AlignFlashUntil;
            const bool lit=active||aligned;
            const auto label=editing?(TraceNumber.Text.empty()?std::string_view("…"):std::string_view(TraceNumber.Text)):labels[i];
            const int bx=first+i*buttonWidth;
            // Round Dust left and Shards right on the half-cell tie.
            const int offset=!editing&&i==4?1:0;
            Window::Inset(c,y,bx,buttonWidth,lit&&!editing?Palette::Focus:Palette::SecondaryBorder);
            const int textX=bx+(buttonWidth-Window::Cells(label))/2+offset;
            c.PutBold(y+1,textX,label,(aligned||(active&&i!=2&&!editing))?Palette::Focus:Palette::Secondary);
            if(editing)c.PutCursor(y+1,textX,TraceNumber.Text,TraceNumber.Cursor);
            c.Target(bx,y,bx+buttonWidth-1,y+2,i+1,true);
            if(editing)c.Editor(y+1,bx+1,bx+buttonWidth-2,i+1,textX,TraceNumber.Text);
        }
        const auto& entries=MatrixFrozen?FieldMatrixFrozen:FieldMatrixLog;
        const int available=std::max(0,bottom-frameY-2);
        const int size=static_cast<int>(entries.size());
        // Follow the live tail in live mode; scroll the frozen view around
        // the selected line without changing what is being recorded.
        const int start=MatrixFrozen?
            std::clamp(FieldMatrixTop,0,std::max(0,size-available)):
            std::max(0,size-available);
        for(int i=0;i<available&&start+i<size;++i){
            const int index=start+i;
            const auto& line=entries[static_cast<std::size_t>(index)];
            const bool selected=InPage&&FieldMatrixFocus==2&&FieldMatrixLine==index;
            c.Target(x+1,frameY+2+i,w-1,frameY+2+i,400+index);
            c.Put(frameY+2+i,x+2,line.substr(0,static_cast<std::size_t>(std::max(0,w-4))),
                  flash||selected?T::Primary:T::Secondary);
        }
}


void Interface::RenderFields(Canvas& c,Clock::time_point now) {
    using T=Canvas::Tone;
    // Two adjoining compartments in a seven-row brick. Bricks touch in
    // both directions; only the terminal's outer rail has unused space.
    constexpr int tileWidth=40,tileHeight=7,gapX=0,gapY=0,top=4;
    const int rows=std::max(1,(c.Height-top+1+gapY)/(tileHeight+gapY));
    // Stable row-major chambers, with Genesis occupying slot zero.
    const int columns=std::max(1,c.Width/tileWidth);
    const int left=std::clamp(c.Width/2-(columns*tileWidth-1)/2,
                              1,c.Width-columns*tileWidth+1);
    CachedFieldColumns=columns;
    CachedFieldCapacity=columns*rows;
    const int count=FieldCount();
    const int maxFirstRow=std::max(0,(count+columns-1)/columns-rows);
    FieldScroll=std::clamp(FieldScroll/columns,0,maxFirstRow)*columns;
    const int focusedRow=FieldFocus/columns;
    if(focusedRow<FieldScroll/columns)FieldScroll=focusedRow*columns;
    else if(focusedRow>=FieldScroll/columns+rows)FieldScroll=(focusedRow-rows+1)*columns;
    const auto border=ThemeRgb(c.ThemeConfig.Colors,Palette::PrimaryBorder);
    const auto bitmapBorder=ThemeRgb(c.ThemeConfig.Colors,Palette::SecondaryBorder);
    const auto infoBorder=ThemeRgb(c.ThemeConfig.Colors,Palette::SecondaryBorder);
    const auto focus=ThemeRgb(c.ThemeConfig.Colors,Palette::Focus);
    const auto inactive=ThemeRgb(c.ThemeConfig.Colors,Palette::SecondaryInactive);
    const auto warning=ThemeRgb(c.ThemeConfig.Colors,Palette::Warning);
    const auto graphA=ThemeRgb(c.ThemeConfig.Colors,Palette::Fade1);
    const auto graphB=ThemeRgb(c.ThemeConfig.Colors,Palette::Fade2);

    for(int offset=0;offset<CachedFieldCapacity&&FieldScroll+offset<count;++offset){
        const int local=FieldScroll+offset;
        const bool draft=local==0;
        const int field=local,data=local-1;
        const int x=left+(offset%columns)*(tileWidth+gapX);
        const int y=top+(offset/columns)*(tileHeight+gapY);
        if(y+tileHeight-1>c.Height)break;
        if(!draft)c.Target(x,y,x+tileWidth-1,y+tileHeight-1,100+field);
        else c.Target(x,y,x+tileWidth-1,y+tileHeight-1,603,true);
        const bool selected=InPage&&FieldFocus==field&&!draft;
        const bool actual=!draft&&data>=0&&data<static_cast<int>(KnownFields.size());
        int active=0,occupied=0;bool blocked=false,pending=false;
        auto verdict=bitmapBorder;
        std::string name,currency,amount,strings;
        if(actual){
            const auto& tile=KnownFields[static_cast<std::size_t>(data)];
            const auto& address=tile.Address;
            if(now<tile.VerdictUntil)verdict=ThemeRgb(c.ThemeConfig.Colors,tile.Verdict);
            pending=Geometry.ContinuumPending(address);
            if(pending){
                name=PortalFieldName(data);
                currency="Sync pending";
            }else{
                const auto state=Geometry.Describe(address);
                name=state.Name;
                currency=state.Currency;
                amount=CompactMass(state.Mass);
                strings=CompactMass(state.Strings);
            }
            blocked=Geometry.Blocked(address);
            if(!Geometry.Blocked(address)){active=static_cast<int>(WireFocus.Slots(address));occupied=static_cast<int>(WireFocus.ActiveAssemblies(address));}
        }
        const auto& outer=draft&&InPage&&FieldFocus==0&&(!FieldCreating||FieldCreateFocus<=1)?focus:
            (selected&&FieldControl==0?focus:(draft||active?border:inactive));
        const auto& inner=draft||active?bitmapBorder:inactive;
        const auto& textFrame=draft&&InPage&&FieldCreateFocus>=2?focus:
            (draft||active?infoBorder:inactive);
        c.PutRgb(y,x,"╭"+Canvas::Repeat("─",tileWidth-2)+"╮",outer);
        c.PutRgb(y+tileHeight-1,x,"╰"+Canvas::Repeat("─",tileWidth-2)+"╯",outer);
        for(int r=y+1;r<y+tileHeight-1;++r){
            c.PutRgb(r,x,"│",outer);c.PutRgb(r,x+tileWidth-1,"│",outer);
        }
        // 40 columns: one blank cell beside each outer wall, a full
        // 10-cell bitmap frame, and a 26-cell text frame (24 inside).
        const int bx=x+2,rx=bx+10,by=y+1;
        c.PutRgb(by,bx,"╭────────╮",inner);
        c.PutRgb(by+4,bx,"╰────────╯",inner);
        c.PutRgb(by,rx,"╭"+Canvas::Repeat("─",24)+"╮",textFrame);
        c.PutRgb(by+4,rx,"╰"+Canvas::Repeat("─",24)+"╯",textFrame);
        for(int row=0;row<3;++row){
            c.PutRgb(by+1+row,bx,"│",inner);c.PutRgb(by+1+row,bx+9,"│",inner);
            c.PutRgb(by+1+row,rx,"│",textFrame);c.PutRgb(by+1+row,rx+25,"│",textFrame);
            for(int col=0;col<3;++col){
                const int slot=3*row+col;
                const bool lit=slot<active;
                if(actual&&!blocked)c.Target(bx+2+2*col,by+1+row,bx+3+2*col,by+1+row,1000+field*10+slot,true);

                c.PutRgb(by+1+row,bx+2+2*col,"⣿⣿",selected&&FieldControl==slot+1?focus:slot<occupied?MixRgb(graphA,graphB,static_cast<double>(slot)/8.0):lit?verdict:inactive);
            }
        }
        // "Field: " + 16 bytes + a trailing blank fits the 24-cell chamber.
        int tx=rx+1;
        if(draft){
            for(int i=0;i<3;++i){
                const int r=y+2+i;
                if(FieldCreating)c.Target(rx+1,r,rx+24,r,600+i);
                const auto index=static_cast<std::size_t>(i);
                const bool editing=InPage&&FieldCreating&&FieldCreateFocus==i+2;
                const auto& value=FieldDraft[index];
                const bool invalid=FieldInvalid[index];
                const auto label=FieldLabels[index];
                const auto shown=i==2?PortalGroupedMass(value):value;
                const int valueX=tx+static_cast<int>(label.size());
                if(editing)c.Put(r,tx,label,T::Primary);
                else if(invalid)c.PutRgb(r,tx,label,warning);
                else c.Put(r,tx,label,T::Secondary);
                if(!value.empty()){
                    if(invalid)c.PutRgb(r,valueX,shown,warning);
                    else c.Put(r,valueX,shown,T::Secondary);
                }
                if(editing)c.PutCursor(r,valueX,shown,FieldCursor[index],i==2);
                if(FieldCreating)c.Editor(r,valueX-1,rx+24,600+i,valueX,shown,i==2);
            }
        }else{
            ++tx; // Existing Field titles retain their one-cell inset.
            // Bold Field name; metadata labels Secondary, numeric values Muted. Fields without activity
            // remain Disabled, but real admitted Fields always show their data.
            const bool available=actual&&!blocked&&active>0;
            const auto detail=[&](int r,int col,std::string_view value,int slot,bool bold=false){
                const int ink=available?slot:Palette::SecondaryInactive;
                if(bold)c.PutBold(r,col,value,ink);
                else c.PutSlot(r,col,value,ink);
            };
            const auto shownCurrency=currency.substr(0,16);
            detail(y+2,tx,name.substr(0,16),Palette::Primary,true);
            detail(y+3,tx,shownCurrency,Palette::Secondary);
            detail(y+3,tx+static_cast<int>(shownCurrency.size())+1,amount,Palette::PrimaryInactive);
            if(!pending)detail(y+4,tx,"Strings",Palette::Secondary);
            detail(y+4,tx+8,strings,Palette::PrimaryInactive);
        }
    }
}

void Interface::NavigateTraceVertical(bool down){
    if(!FieldMatrixFocus){
        if(down)FieldMatrixFocus=1;
        else{InPage=false;Selection=0;}
        return;
    }
    if(FieldMatrixFocus==1){
        if(!down){FieldMatrixFocus=0;Selection=3;return;}
        if(!MatrixFrozen){
            if(FieldMatrixLog.empty())return;
            MatrixFreeze();
        }
        if(FieldMatrixLine<0)FieldMatrixLine=static_cast<int>(FieldMatrixFrozen.size())-1;
        FieldMatrixFocus=2;
    }else{
        const int next=FieldMatrixLine+(down?1:-1);
        if(next<0||next>=static_cast<int>(FieldMatrixFrozen.size())){
            FieldMatrixFocus=1;return;
        }
        FieldMatrixLine=next;
    }
    const int page=std::max(1,CurrentTerminalHeight-9);
    FieldMatrixTop=std::clamp(FieldMatrixTop,FieldMatrixLine-page+1,FieldMatrixLine);
}

void Interface::NavigateFieldsVertical(bool down) {
    if(FieldCreating){FieldArrow(false,down);return;}
    const int columns=std::max(1,CachedFieldColumns);
    if(FieldControl){FieldArrow(false,down);return;}
    if(down){
        if(FieldFocus+columns<FieldCount())FocusField(FieldFocus+columns);
    }else if(FieldFocus>=columns)FocusField(FieldFocus-columns);
    else{InPage=false;Selection=0;}

}

} // namespace Mowsie
