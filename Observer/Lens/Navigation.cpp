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
        if(TraceOpen&&!FieldMatrixFocus)Selection=std::clamp(Selection+(right?1:-1),1,TraceControls);
    }


    void Interface::Enter() {
        if(NameEditing){CommitNameEdit();return;}
        if(!InPage){
            if(Tab==0){
                if(TraceOpen){MatrixLeave();TraceOpen=false;return;}
                TraceOpen=true;MatrixLeave();
                FieldMatrixLog.clear();
                NextTraceReport=Time::min();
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
                PortalWormNaming=true;PortalWormTitle.clear();PortalWormCursor=0;
                Selection=205;PortalTyping=true;return;
            }else if(Selection==209){
                HeaderFlashSelection=0;
                if(const auto row=CopyTarget();row&&ClipboardCopy(*row->Object)){
                    HeaderFlashSelection=209;
                    HeaderFlashUntil=Clock::now()+Flux<6>;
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
            }else if(Selection==215){
                PurgeField(KnownFields[PortalActiveField].Address);
                HeaderFlashSelection=Selection;HeaderFlashUntil=Clock::now()+Flux<6>;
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
        PortalMouseStart=std::string_view::npos;
        if(key=="quit") {DetachRequested=true;return;}
        if(Tab==2&&InPage&&Selection==Charms::Toggle){
            if(key=="enter"||key=="charms"){CharmHit(Charms::Toggle);return;}
            if(key=="tab"||key=="shift-tab"){NavigatePortalTab(key=="shift-tab");return;}
            if(key=="esc")Picker.Open=false;
            if(key=="up"&&Picker.Open)Picker.Focus(true);
            if(key=="right"||key=="left"||key=="esc"||key=="up"||key=="down")
                FocusComposer(key=="right"&&PortalActionReady(207)?207:205);
            return;
        }
        if(key=="charms"){
            if(Tab==2&&InPage&&(Selection==205||Selection==207))CharmHit(Charms::Toggle);
            return;
        }
        if(Picker.Open){
            if(key=="esc"){Picker.Open=false;return;}
            const bool up=key=="up"||key=="shift-up",down=key=="down"||key=="shift-down";
            if(key=="tab"||key=="shift-tab"||(!Picker.Focused&&(up||down))){
                if(Selection!=205)FocusComposer(205);
                Picker.Focus(!Picker.Focused);
                return;
            }
            if(Picker.Focused){
                if(key=="left"||key=="right")Picker.Move(key=="right"?1:-1);
                else if(up||down){
                    const int lines=key.starts_with("shift-")?Picker.Rows:1;
                    Picker.Vertical(up?-lines:lines);
                }else if(key.size()==1&&key[0]>='0'&&key[0]<='8')
                    Picker.Select(Emoji::Section(key[0]-'0'));
                else if(key=="enter")InsertMessageGlyph(Emoji::Choice(Picker.Index).Text);
                return; // Grid Enter inserts only. Never dispatch to Send or Salt.
            }
            // Runes and Salt retain their own normal input paths.
            if(key=="enter")Picker.Open=false;
        }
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
            Runes{StageName,NameCursor}.Key(key,16);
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
                Runes{PortalWormTitle,PortalWormCursor}.Key(key,16);
                return;
            }
            if((Selection==205||Selection==207)&&!PortalActionReady(Selection)){Selection=204;PortalTyping=false;return;}
            const bool economic=PortalEconomicComposer();
            if(economic&&Selection==207){
                if(key=="enter"){PortalTrySubmit();return;}
                if(key=="left"&&!PortalAmountCursor){
                    Selection=205;PortalTyping=true;PortalMemoCursor=PortalMemo.size();return;
                }
                const auto result=Runes{PortalAmount,PortalAmountCursor}.Amount(key);
                if(result!=Runes::Result::Pass){
                    if(key!="left"&&key!="right"&&key!=",")PortalAmountError=result!=Runes::Result::Handled;
                    return;
                }
            }
            if(Selection==205){
                auto& text=economic?PortalMemo:PortalText;
                auto& cursor=economic?PortalMemoCursor:PortalTextCursor;
                if(key=="enter"){
                    if(economic)PortalTrySubmit();else SubmitPortalInput();
                    return;
                }
                if(key=="esc"){PortalTyping=false;return;}
                if(key=="up"||key=="shift-up"||key=="down"||key=="shift-down"){
                    PortalTyping=false;NavigateVertical(key=="down"||key=="shift-down");return;
                }
                if(key=="left"&&(PortalComposeObject||!cursor)){
                    PortalTyping=false;Selection=PortalActionReady(212)?212:PortalLeftAction();return;
                }
                if(economic&&key=="right"&&cursor==text.size()&&PortalActionReady(207)){
                    PortalTyping=false;Selection=207;PortalAmountCursor=PortalAmount.size();return;
                }
                if(PortalComposeObject){
                    // A prepared public card is atomic, not an editable byte string.
                    if(key=="backspace"||key=="delete"||key=="clear"){
                        PortalComposeObject.reset();text.clear();cursor=0;PortalTyping=true;
                    }
                    return;
                }
                PortalTyping=true;
                Runes{text,cursor}.Key(key,economic?Core::InlineTextBytes:512);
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
