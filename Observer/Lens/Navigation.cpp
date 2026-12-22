#include "Observer/Interface/Interface.hpp"

namespace Mowsie {

    void Interface::NavigateVertical(bool down) {
        if(NameEditing)return;
        if(!InPage) {
            if(Tab==0&&!TraceOpen&&!down){InPage=true;Selection=28;return;} // reverse wrap
            if(Tab==2){
                // Portal is the roof: Up/wheel-up cannot silently re-enter
                // the page with selection 0 and then wrap to the composer.
                if(!down)return;
                InPage=true;
                Selection=204;PortalTyping=false;
                ClampWormScroll(CurrentTerminalHeight);return;
            }
            if(!down)return;
            InPage=true;
            if(Tab==0){if(TraceOpen){Selection=3;}else Selection=24;}
            else if(Tab==3){
                FieldControl=0;
                FocusField(0);
            }
            else Selection=0;
            return;
        }
        if(Tab==0){
            if(TraceOpen)NavigateTraceVertical(down);
            else NavigateRelicVertical(down);
        }else if(Tab==3){
            NavigateFieldsVertical(down);
        }else if(Tab==2){
            NavigatePortalVertical(down);
        }
    }

    void Interface::NavigateHorizontal(bool right) {
        if(NameEditing)return;
        if(!InPage){
            HeaderFlashSelection=0;
            const auto at=std::find(MainTabs.begin(),MainTabs.end(),Tab);
            const int index=at==MainTabs.end()?2:static_cast<int>(at-MainTabs.begin());
            const int count=static_cast<int>(MainTabs.size());
            Tab=MainTabs[static_cast<std::size_t>((index+count+(right?1:-1))%count)];
            Selection=0;return;
        }
        if(Tab==3) {FieldArrow(true,right);return;}
        if(Tab==2){NavigatePortalHorizontal(right);return;}
        if(Tab!=0)return;
        if(TraceOpen&&!FieldMatrixFocus)Selection=std::clamp(Selection+(right?1:-1),1,5);
    }


    void Interface::Enter() {
        if(NameEditing){CommitNameEdit();return;}
        if(!InPage){
            if(Tab==0){
                if(TraceOpen){MatrixLeave();TraceOpen=false;return;}
                TraceOpen=true;MatrixLeave();
                FieldMatrixLog.clear();
                LastTraceReport=Clock::time_point::min();
            }
            return;
        }

        if(Tab==0) {
            if(TraceOpen){
                if(!FieldMatrixFocus)TraceEnter();
                else if(FieldMatrixFocus==1)CopyMatrixLog();
                else CopyMatrixLine();
            }else if(Selection==24)ToggleScribe();
            else if(Selection==25){if(!ShellRows().empty())FocusShellRow(0,cachedShellCapacity);}
            else if(Selection>=100){SelectShellEntry();}
            else if(Selection==28){Exit();return;}
        }else if(Tab==2) {
            if(!PortalActionReady(Selection))return;
            if(Selection==212){if(PortalWormNaming)CommitSpawn();else PastePortalInput();return;}
            if(Selection==210){StartNameEdit();return;}
            if(Selection==206){AlignPortal();return;}
            if(Selection==203){
                NavigatePortalVertical(true);return;
            }else if(Selection==219){
                if(CatalogRoster())Selection=CatalogStops().front();
                else if(PortalCollection>0&&!PortalRecipientMode&&!WormPicker())Selection=219+PortalCollection;
                else if(const int first=SelectablePortalRow(0,1);first>=0){WormFocus=first;Selection=100+first;}
                ClampWormScroll(CurrentTerminalHeight);
            }else if(CatalogRoster()&&Selection>=220&&Selection<=223){
                const int group=Selection-219;
                if(!MeritMode){SetPortalCollection(group);PortalScope=group;Selection=219+group;}
            }else if(Selection==209&&SpawnAction()){
                if(PortalWormNaming){PortalWormNaming=false;PortalWormTitle.clear();PortalTyping=false;Selection=209;return;}
                PortalWormNaming=true;PortalWormTitle.clear();PortalWormCursor=0;WormNameError=false;
                Selection=205;PortalTyping=true;return;
            }else if(Selection==209){
                HeaderFlashSelection=0;
                if(const auto row=CopyTarget();row&&ClipboardCopy(*row->Object)){
                    HeaderFlashSelection=209;
                    HeaderFlashUntil=Clock::now()+150ms;
                    Note("Copied "+row->Name);
                }
            }else if(Selection==208){
                if(PortalCollection==0&&!PortalRecipientMode){
                    PastePortalInput();return;
                }
                if(PortalActiveField<0){Note("Choose a Field first");return;}
                if(PortalRecipientMode){PortalRecipientMode=false;PositionPortalContext();Selection=203;return;}
                PortalRecipientMode=true;WormFocus=0;WormScroll=0;
                if(const int first=SelectablePortalRow(0,1);first>=0){
                    WormFocus=first;Selection=100+first;ClampWormScroll(CurrentTerminalHeight);
                }else Selection=203;
            }else if(Selection==211){
                PortalMouseTail=0;PortalTyping=false;
                if(PortalActiveWorm>=0&&!CatalogPreview()){
                    const int count=static_cast<int>(WormTailRows(PortalActiveWorm).size());
                    if(count){WormEventFocus=count-1;Selection=4000+WormEventFocus;}
                }else{
                    const auto items=PortalActivityIndices();
                    if(!items.empty()){
                        PortalActivityFocus=items.back();
                        Selection=3000+PortalActivityFocus;ClampPortalActivity(CurrentTerminalHeight);
                    }
                }
            }else if(Selection==215 && PortalCollection==1){
                const auto arc=CommittedArc();
                if(!arc)return;
                try{
                    if(!KillWorm(*arc))return;
                    SetPortalCollection(1);
                    PortalScope=1;
                    Selection=220;
                }catch(const std::exception& error){
                    SetPortalCollection(1);
                    Note(error.what());
                }
            }else if(Selection==215){
                HeaderFlashSelection=Selection;HeaderFlashUntil=Clock::now()+150ms;
                PurgeField(KnownFields[PortalActiveField].Address);
            }else if(Selection==207){
                if(PortalEconomicComposer())PortalTrySubmit();
            }else if(Selection==201||Selection==202){
                if(PortalCollection==1){
                    if(Selection==202){PastePortalInput();return;}
                    // Open selects a PrivateScale using the same roster and focus
                    // mechanism as Dex Copy. Paste targets the composer.
                    if(PortalActiveWorm<0)return;
                    if(PortalWormPicking){PortalWormPicking=false;PositionPortalContext();Selection=203;return;}
                    PortalWormPicking=true;
                    if(const int first=SelectablePortalRow(0,1);first>=0){
                        WormFocus=first;WormScroll=0;Selection=100+first;
                        ClampWormScroll(CurrentTerminalHeight);
                    }
                    return;
                }
            }else if(Selection==205){
                if(PortalWormNaming){CommitSpawn();return;}
                if(PortalCollection>=3)return;
                if(PortalEconomicComposer())PortalTrySubmit();
                else if(!PortalText.empty()||PortalComposeObject)SubmitPortalInput();
                else PortalTyping=true;
            }
            else if(Selection>=4000&&Selection<5000){ActivateWormEvent(Selection-4000);}
            else if(Selection>=3000&&Selection<4000){OpenPortalActivity(Selection-3000);}
            else if(Selection>=100&&Selection<200){
                // A stale selection must never activate a blocked recipient,
                // PrivateScale invite or Wormhole Food object, even if the roster changed.
                if(PortalRowDisabled(WormFocus))return;
                if(PortalRecipientMode){
                    const auto choices=InviteChoices();
                    const auto& choice=choices[static_cast<std::size_t>(WormFocus)];
                    if(!choice.Recipient||PortalActiveField<0)return;
                    PortalRecipient=choice.Name;PortalRecipientKey=choice.Recipient;
                    PortalRecipientError=false;PortalRecipientMode=false;
                    PositionPortalContext();
                    PortalMemoCursor=PortalMemo.size();PortalTyping=true;Selection=205;
                }else if(CatalogRoster()){
                    if(MeritMode)ToggleDexPeer();else ActivateCatalogRow();return;
                }else if(WormPicker()){
                    (void)GrowSelectedWorm(InviteChoices()[static_cast<std::size_t>(WormFocus)]);
                }
            }
        }else if(Tab==3) {
            if(FieldCreating){
                if(FieldCreateFocus==0)EndFieldCreation();
                else GenesisField(); // Enter validates; Up/Down moves through draft rows.
                return;
            }
            if(OnNewField()){
                BeginFieldCreation();FieldGo(2);return;
            }
            if(FieldFocus>0 && FieldFocus<=static_cast<int>(KnownFields.size())){
                const auto arc=KnownFields[static_cast<std::size_t>(FieldFocus-1)].Address;
                if(FieldControl){const int count=FieldControl;FieldControl=0;SetSelectedFieldSlots(static_cast<std::size_t>(count));}
                else if(!Geometry.Blocked(arc))FieldControl=std::max(1,static_cast<int>(WireFocus.Slots(arc)));
            }
        }
    }

    void Interface::Key(std::string_view key) {
        if(key=="quit") {DetachRequested=true;return;}
        if(TraceEditing){
            if(key=="enter")TraceEnter();
            else if(key=="esc"||key=="tab"||key=="shift-tab")TraceEditing=false;
            else TraceNumber.Key(key,TraceMin[Selection-1],TraceMax[Selection-1]);
            return;
        }
        if(Tab==3&&InPage&&FieldControl&&
           key!="enter"&&key!="left"&&key!="right"&&key!="up"&&key!="down"&&key!="shift-up"&&key!="shift-down"){
            FieldControl=0;return;
        }
        if(ColorsEditing){
            if(key=="esc"||key=="backspace"){
                ColorsEditing=false;return; // discard preview
            }
            if(key=="left"){
                ColorFocus=(ColorFocus+9)%10;return;
            }
            if(key=="right"){
                ColorFocus=(ColorFocus+1)%10;return;
            }
            if(key=="up"||key=="down"||key=="shift-up"||key=="shift-down"){
                if(ColorFocus>=0){
                    int& v=StageTheme.Values[static_cast<std::size_t>(ColorFocus)].Hue;
                    v=(v+(key=="up"||key=="shift-up"?1:255))%256;
                }
                return;
            }
            if(key==" "&&ColorFocus>=0){
                int& shade=StageTheme.Values[static_cast<std::size_t>(ColorFocus)].Shade;
                shade=(shade+1)%ShadeCycle;
                // The terminal's ordinary keyboard repeat makes holding Space
                // sweep the continuous dark-to-neon gradient. No new timer.
                return;
            }
            if(key=="enter"){
                Settings.Colors=StageTheme;
                PhotonRows=WritePhotons(Settings.Colors);
                if(!Recite())
                    Note("Could not save Photons");
                ColorsEditing=false;InPage=false;
            }
            return;
        }
        if(!InPage){
            if(Tab==0&&TraceOpen&&(key=="esc"||key=="backspace")){
                MatrixLeave();TraceOpen=false;return;
            }
            if(key==" "&&(Tab==0||Tab==2||Tab==3)){
                ColorsEditing=true;StageTheme=Settings.Colors;ColorFocus=0;return;
            }
        }
        if(NameEditing){
            if(key=="esc"){NameEditing=false;Selection=210;return;}
            if(key=="enter"){CommitNameEdit();return;}
            if(key=="left"&&NameCursor>0)--NameCursor;
            else if(key=="right"&&NameCursor+1<StageName.size())++NameCursor;
            else if(key=="backspace"||key=="delete")Toolbox::EraseHighlighted(StageName,NameCursor);
            else if(key=="clear"){StageName.clear();NameCursor=0;}
            else if(key.size()==1&&key[0]>=32&&key[0]<127)Toolbox::InsertAfterHighlighted(StageName,NameCursor,key,16);
            return;
        }
        if(Tab==3&&InPage&&FieldCreating){
            if(key=="esc") {EndFieldCreation();return;}
            if(FieldEditKey(key))return;
        }
        if(Tab==2&&InPage&&Selection>=4000&&
           Selection<5000&&key=="c"){
            if(const auto event=WormTailAt(Selection-4000);event && event->PublicObject)ClipboardCopy(*event->PublicObject);
            return;
        }
        // Portal Tab switches whole regions, rather than changing pages.
        if(Tab==2&&
           (key=="tab"||key=="shift-tab")){
            if(PortalWormNaming){PortalWormNaming=false;PortalWormTitle.clear();}
            NavigatePortalTab(key=="shift-tab");return;
        }
        if(Tab==2&&InPage){
            // Spawn uses the existing bounded name editor in the composer.
            if(PortalWormNaming&&Selection==205){
                if(key=="esc"){PortalWormNaming=false;PortalWormTitle.clear();PortalTyping=false;Selection=209;return;}
                if(key=="enter"){CommitSpawn();return;}
                if(key=="up"||key=="shift-up"||key=="down"||key=="shift-down")return;
                if(key=="left"){
                    // Arrow keys remain *inside* the editable name. Enter or
                    // Escape explicitly leaves it; reaching an edge does not.
                    if(PortalWormCursor>0)--PortalWormCursor;
                    return;
                }
                if(key=="right"){
                    const auto length=PortalWormTitle.size();
                    if(length>0&&PortalWormCursor+1<length)++PortalWormCursor;
                    return;
                }
                if(key=="clear"){
                    PortalWormTitle.clear();
                    PortalWormCursor=0;WormNameError=false;return;
                }
                if(key=="backspace"||key=="delete"){
                    Toolbox::EraseHighlighted(PortalWormTitle,PortalWormCursor);
                    WormNameError=false;
                    return;
                }
                if(key.size()==1&&key[0]>=32&&key[0]<127){
                    if(PortalWormTitle.empty()){
                        PortalWormTitle.assign(key);PortalWormCursor=0;
                        WormNameError=false;
                    }else if(Toolbox::InsertAfterHighlighted(
                                 PortalWormTitle,PortalWormCursor,key,16)){
                        WormNameError=false;
                    }
                    return;
                }
                return;
            }
            if((Selection==205||Selection==207)&&!PortalActionReady(Selection)){Selection=204;PortalTyping=false;return;}
            const bool economic=PortalEconomicComposer();
            // The 18-column Mass control edits directly when focused. There
            // is no activation step, and only decimal digits or comma are
            // accepted. Its text is stored as digits (no separators).
            if(economic&&Selection==207){
                if(key=="enter"){PortalTrySubmit();return;}
                if(key=="left"){
                    if(PortalAmountCursor>0)--PortalAmountCursor;
                    else{Selection=205;PortalTyping=true;PortalMemoCursor=PortalMemo.size();}
                    return;
                }
                if(key=="right"){
                    if(PortalAmountCursor<PortalAmount.size())++PortalAmountCursor;
                    return;
                }
                if(key=="backspace"||key=="delete"){
                    if(PortalAmountCursor>0){
                        PortalAmount.erase(PortalAmountCursor-1,1);
                        --PortalAmountCursor;
                    }
                    PortalAmountError=false;return;
                }
                if(key=="clear"){
                    PortalAmount.clear();PortalAmountCursor=0;PortalAmountError=false;return;
                }
                if(key.size()==1&&(key[0]>='0'&&key[0]<='9')){
                    if(PortalAmount.size()>=10){PortalAmountError=true;return;}
                    std::string candidate=PortalAmount;
                    candidate.insert(PortalAmountCursor,1,key[0]);
                    // Check overflow with 64-bit scratch, without changing
                    // the stored unsigned 4-byte economic Mass.
                    std::uint64_t value=0;
                    for(const char ch:candidate)value=value*10+static_cast<unsigned>(ch-'0');
                    if(value>std::numeric_limits<std::uint32_t>::max()){
                        PortalAmountError=true;return;
                    }
                    PortalAmount=std::move(candidate);++PortalAmountCursor;
                    PortalAmountError=false;return;
                }
                if(key==",")return; // Formatting commas are not cursor stops.
                if(key.size()==1&&key[0]>=32&&key[0]<127){
                    PortalAmountError=true;return; // Ignore mistaken non-digits.
                }
            }
            // The Wormhole and Peers composer is directly editable whenever its
            // region has focus, not only after an extra Enter. Never let an
            // empty Backspace escape into the global navigation handler.
            if((!economic||PortalComposeObject)&&Selection==205){
                if(PortalComposeObject){
                    // A prepared signed object is atomic, not editable text.
                    if(key=="enter"){if(economic)PortalTrySubmit();else SubmitPortalInput();}
                    else if(key=="backspace"||key=="clear"||key=="delete"){
                        PortalComposeObject.reset();
                        PortalText.clear();PortalTextCursor=0;
                        PortalTyping=true;
                    }else if(key=="left"){
                        PortalTyping=false;
                        Selection=PortalActionReady(212)?212:PortalLeftAction();
                    }else if(key=="up"||key=="shift-up"||
                             key=="down"||key=="shift-down"){
                        PortalTyping=false;
                        NavigateVertical(key=="down"||key=="shift-down");
                    }else if(key=="esc")PortalTyping=false;
                    return;
                }
                PortalTyping=true;
                PortalTextCursor=std::min(PortalTextCursor,PortalText.size());
                if(key=="left"){
                    if(PortalTextCursor>0)--PortalTextCursor;
                    else{
                        PortalTyping=false;
                        Selection=PortalActionReady(212)?212:PortalLeftAction();
                    }
                    return;
                }
                if(key=="right"){
                    if(PortalTextCursor<PortalText.size())++PortalTextCursor;
                    return;
                }
                if(key=="enter"){
                    if(PortalCollection==1||(PortalCollection==0&&!PortalRecipientMode)){
                        SubmitPortalInput();return;
                    }
                    PortalTyping=false;
                    Selection=PortalActionReady(212)?212:PortalLeftAction();return;
                }
                if(key=="esc"){PortalTyping=false;return;}
                if(key=="up"||key=="shift-up"||
                   key=="down"||key=="shift-down"){
                    PortalTyping=false;
                    NavigateVertical(key=="down"||key=="shift-down");return;
                }
                if(key=="clear"){
                    PortalText.clear();PortalTextCursor=0;return;
                }
                if(key=="backspace"||key=="delete"){
                    if(PortalTextCursor>0){
                        PortalText.erase(PortalTextCursor-1,1);
                        --PortalTextCursor;
                    }
                    return;
                }
                if(key.size()==1&&key[0]>=32&&key[0]<127){
                    if(PortalText.size()<512){
                        PortalText.insert(PortalTextCursor,key);
                        ++PortalTextCursor;
                    }
                    return;
                }
                return;
            }
            if(PortalTyping&&economic&&Selection==205){
                // Same insertion-point editor as Wormhole messages; only the
                // 60-byte inline Tail limit and right-hand Mass field differ.
                if(key=="right"){
                    if(PortalMemoCursor<PortalMemo.size())++PortalMemoCursor;
                    else if(PortalActionReady(207)){PortalTyping=false;Selection=207;PortalAmountCursor=PortalAmount.size();}
                    return;
                }
                if(key=="left"){
                    if(PortalMemoCursor>0)--PortalMemoCursor;
                    else{PortalTyping=false;Selection=PortalActionReady(212)?212:PortalLeftAction();}
                    return;
                }
                if(key=="enter"){PortalTrySubmit();return;}
                if(key=="esc"){PortalTyping=false;return;}
                if(key=="up"||key=="shift-up"||key=="down"||key=="shift-down"){
                    PortalTyping=false;
                    NavigateVertical(key=="down"||key=="shift-down");return;
                }
                if(key=="clear"){PortalMemo.clear();PortalMemoCursor=0;return;}
                if(key=="backspace"||key=="delete"){
                    if(PortalMemoCursor>0){
                        PortalMemo.erase(PortalMemoCursor-1,1);--PortalMemoCursor;
                    }
                    return;
                }
                if(key.size()==1&&key[0]>=32&&key[0]<127){
                    if(PortalMemo.size()<Core::InlineTextBytes){
                        PortalMemo.insert(PortalMemoCursor,key);++PortalMemoCursor;
                    }
                    return;
                }
                return;
            }
            if(economic&&Selection==205&&!PortalTyping&&key.size()==1&&
               key[0]>=32&&key[0]<127){
                // Direct typing works after Escape or a keyboard focus jump.
                PortalTyping=true;
                if(PortalMemo.size()<Core::InlineTextBytes){
                    PortalMemo.insert(PortalMemoCursor,key);++PortalMemoCursor;
                }
                return;
            }
        }
        if(Tab==0&&InPage&&TraceOpen&&
           FieldMatrixFocus&&(key=="esc"||key=="backspace"||key=="tab"||key=="shift-tab")){
            if(FieldMatrixFocus==2)FieldMatrixFocus=1;
            else{FieldMatrixFocus=0;InPage=false;Selection=0;}
            return;
        }
        if(Tab==3&&InPage&&FieldCreating&&key=="backspace")return;
        if(key=="esc"||key=="backspace"){
            if(Tab==0&&InPage){
                if(TraceOpen){Selection=0;InPage=false;return;}
                if(Selection>=100){Selection=25;return;}
            }
            if(Tab==2&&InPage){
                if(MeritMode){AlignPortal();return;}
                if(Selection==204&&(PortalActiveField>=0||PortalActiveWorm>=0)){
                    ReturnPortalToActivity();return;
                }
                if(Selection>=3000&&Selection<5000){Selection=211;return;}
                if((Selection>=100&&Selection<200)||(Selection>=219&&Selection<=223)){
                    Selection=203;return;
                }
            }
            if(!InPage)Tab=0;
            InPage=false;Selection=0;return;
        }
        if(key=="enter"){Enter();return;}
        if(key=="left"||key=="right"){NavigateHorizontal(key=="right");return;}
        if(key=="up"||key=="down"||key=="shift-up"||key=="shift-down"){
            NavigateVertical(key=="down"||key=="shift-down");return;
        }
        if(key=="tab"||key=="shift-tab"){
            if(Tab==3&&InPage){FieldTab(key=="shift-tab");return;}
            if(FieldCreating)EndFieldCreation();
            MatrixLeave();InPage=false;
            NavigateHorizontal(key=="tab");return;
        }
        if(key=="q")Exit();
    }

} // namespace Mowsie
