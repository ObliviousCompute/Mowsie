#include "ObserverC++/Interface/Interface.hpp"
#include <cstdio>

namespace Mowsie {


    void Interface::Click(int column,int row) {
        PortalMouseStart=std::string_view::npos;
        if(row==2){Picker.Open=false;ClickTab(column,row);return;}
        // The palette and Core editor have their own hit regions, but keep
        // the ordinary navigation actions untouched.
        if(ColorsEditing){
            if(row==3){
                winsize ws{};
                if(ioctl(STDOUT_FILENO,TIOCGWINSZ,&ws)==0){
                    const int first=(static_cast<int>(ws.ws_col)-32)/2+2;
                    const int index=(column-first)/3;
                    if(column>=first && index>=0 && index<10 &&
                       column<first+index*3+3)ColorFocus=index;
                }
            }
            return;
        }
        if(NameEditing){
            if(Tab==2)for(auto it=ClickTargets.rbegin();it!=ClickTargets.rend();++it){
                if(column<it->Left||column>it->Right||row<it->Top||row>it->Bottom)continue;
                if(it->Selection==204)Runes{StageName,NameCursor}.Place(it->Caret,column);
                if(it->Selection==210){NameEditing=false;Selection=210;}
                break;
            }
            return;
        }
        const bool traceEditing=TraceEditing;
        TraceEditing=false;
        const bool gridEditing=Tab==3&&FieldControl;
        if(gridEditing)FieldControl=0;
        // Latest rendered control wins if hit regions ever overlap.
        for(auto it=ClickTargets.rbegin();it!=ClickTargets.rend();++it){
            if(column<it->Left||column>it->Right||row<it->Top||row>it->Bottom)continue;
            if(Tab==2&&it->Selection<0){
                // When browsing, the grid and its toggle share focus.
                if(it->Selection==Charms::Toggle && Selection!=Charms::Toggle &&
                   !(Picker.Open&&Picker.Focused)){
                    if(!CanCharm())return;
                    FocusComposer(205);
                    Selection=Charms::Toggle;PortalTyping=false;
                }else CharmHit(it->Selection,column,row);
                return;
            }
            if(Picker.Open){
                if(it->Selection!=205&&it->Selection!=207&&it->Selection!=212){
                    Picker.Open=false;
                    if(it->Selection!=215)return;
                }
                Picker.Focus(false);
            }
            if(gridEditing&&(it->Selection<1000||(it->Selection-1000)/10!=FieldFocus))return;
            if(Tab==2&&(it->Selection==205||it->Selection==207)){
                FocusComposer(it->Selection);
                if(it->Caret&&Selection==it->Selection&&InPage&&CanCompose()){
                    if(Selection==207)Runes{PortalAmount,PortalAmountCursor}.Place(it->Caret,column);
                    else if(PortalWormNaming)Runes{PortalWormTitle,PortalWormCursor}.Place(it->Caret,column);
                    else if(!PortalComposeObject){
                        const bool field=PortalEconomicComposer();
                        Runes{field?PortalMemo:PortalText,field?PortalMemoCursor:PortalTextCursor}.Place(it->Caret,column);
                        PortalMouseStart=it->Caret.Offsets.front();
                    }
                }
                return;
            }
            if(Tab==2&&!PortalActionReady(it->Selection)&&it->Selection!=PortalLeftAction())return;
            const bool alreadySelected=InPage&&Selection==it->Selection;
            const int previous=InPage?Selection:0;
            InPage=true;
            // A boundary or entry can be focused without performing its action.
            const auto drill=[&](bool selected){if(selected&&it->Activate)Enter();};
            if(Tab==0&&TraceOpen){
                if(it->Selection==25){
                    FieldMatrixFocus=1;Selection=0;CopyMatrixLog();return;
                }
                if(it->Selection>=1&&it->Selection<=TraceControls){
                    if(traceEditing&&Selection==it->Selection){
                        TraceEditing=true;
                        if(it->Caret)Runes{TraceNumber.Text,TraceNumber.Cursor}.Place(it->Caret,column);
                        else TraceEnter();
                        return;
                    }
                    FieldMatrixFocus=0;Selection=it->Selection;TraceEnter();return;
                }
                if(traceEditing)return;
                if(it->Selection>=400){
                    const bool repeat=FieldMatrixFocus==2&&FieldMatrixLine==it->Selection-400;
                    if(!MatrixFrozen)MatrixFreeze();
                    FieldMatrixFocus=2;
                    FieldMatrixLine=std::clamp(it->Selection-400,0,std::max(0,static_cast<int>(FieldMatrixFrozen.size())-1));
                    if(repeat)Enter();
                }
            }else if(Tab==3){
                if(it->Selection>=1000){
                    if(FieldCreating)ResetFieldDraft(false);
                    const int id=it->Selection-1000;FocusField(id/10);
                    if(FieldFocus>0 && FieldFocus<=static_cast<int>(KnownFields.size())){
                        const auto count=static_cast<std::size_t>(id%10+1);
                        SetSelectedFieldSlots(count);
                    }
                    return;
                }
                if(it->Selection>=600&&it->Selection<=602&&FieldCreating){
                    FocusField(0);FieldGo(it->Selection-598);
                    const auto index=static_cast<std::size_t>(it->Selection-600);
                    Runes{FieldDraft[index],FieldCursor[index]}.Place(it->Caret,column);
                    return;
                }
                if(it->Selection==603){
                    FocusField(0);if(!FieldCreating)ResetFieldDraft(true);FieldGo(2);return;
                }
                if(it->Selection>=100){
                    if(FieldCreating)ResetFieldDraft(false);
                    FieldMatrixFocus=0;
                    FocusField(it->Selection-100);
                    // Outside the nine cells, select only the outer Field frame.
                }else{
                    FocusField(it->Selection);
                    if(it->Activate)Enter();
                }
            }else{
                if(Tab==0){
                    if(it->Selection==24||it->Selection>=100){
                        Selection=it->Selection;
                        drill(Selection>=100 || alreadySelected);
                        return;
                    }
                    if(it->Selection==25){
                        Selection=25;
                        drill(previous==25);
                        return;
                    }
                }
                if(Tab==2&&CatalogPreview()&&(it->Selection==206||it->Selection==PortalLeftAction()||it->Selection==204||it->Selection==211||(it->Selection>=3000&&it->Selection<5000))){
                    const auto preview=PreviewCatalogRow();
                    PortalTailPreview=PortalTailCollection()+1;
                    PortalPreviewKey=preview?preview->Key:std::optional<Core::Key>{};
                }

                Selection=it->Selection;
                if(Tab==2){
                    PortalMouseTail=0;
                    if(Selection==204){PortalTyping=false;return;}
                    if(Selection==203){PortalTyping=false;PortalTailPreview=0;PortalPreviewKey.reset();return;}
                    if(Selection>=220&&Selection<=223){PortalTyping=false;drill(alreadySelected);return;}
                    if(Selection==211){
                        PortalTyping=false;
                        drill(previous==211);
                        return;
                    }
                    if(Selection>=3000&&Selection<5000){
                        PortalTyping=false;PortalMouseTail=Selection;
                        if(Selection>=4000)WormEventFocus=Selection-4000;
                        else PortalActivityFocus=Selection-3000;
                        drill(alreadySelected);
                        return;
                    }
                    if(Selection>=100&&Selection<200)WormFocus=Selection-100;
                    if(Selection>=4000&&Selection<5000)WormEventFocus=Selection-4000;
                    PortalTyping=false;
                    if(Selection==206||Selection==215){drill(alreadySelected);return;}
                    // Ordinary roster clicks preview first; recipient pickers act directly.
                    if(Selection>=100&&Selection<200){
                        drill(alreadySelected||PortalRecipientMode||WormPicker());return;
                    }
                }
                drill(true);
            }
            return;
        }
        Picker.Open=false;
        if(gridEditing||traceEditing)return;
    }

    void Interface::ClickTab(int column,int row) {
        if(row!=2)return;
        winsize ws{};
        if(ioctl(STDOUT_FILENO,TIOCGWINSZ,&ws)!=0)return;
        const int width=static_cast<int>(ws.ws_col);
        if(width<MinimumWidth || static_cast<int>(ws.ws_row)<MinimumHeight)return;
        const int navX=(width-32)/2+1;
        const int relicX=Canvas::CenterX(width,5);
        int target=-1;
        if(column>=navX+3 && column<navX+8)target=2; // Prism
        else if(column>=relicX && column<relicX+5)target=0; // Relic
        else if(column>=navX+24 && column<navX+29)target=3; // Focus
        if(target<0)return;
        if(TraceEditing){TraceEditing=false;}
        if(target==Tab&&!InPage&&!NameEditing){Key("enter");return;}
        if(ColorsEditing)Key("enter");
        if(FieldCreating)ResetFieldDraft(false);
        if(target==0&&Tab==0&&TraceOpen)FieldMatrixFocus=0;
        else MatrixLeave();
        FieldControl=0;
        InPage=false;NameEditing=false;PortalWormNaming=false;PortalTyping=false;PortalMouseTail=0;
        HeaderFlashSelection=0;Tab=target;Selection=0;
    }

    void Interface::ProcessInput(std::string_view bytes) {
        Pending.append(bytes);
        for(;;) {
            if(Pending.empty()||DetachRequested||!Running)break;
            if(TitleScreen){auto titleBytes=std::move(Pending);Pending.clear();FinishTitle(InputTitle(*TitleScreen,titleBytes));return;}
            // Treat a bracketed paste as one draft edit, never as keystrokes.
            // Keep a split closing marker even when discarding an oversized paste.
            if(TerminalPaste){
                constexpr std::string_view end="\033[201~";
                const auto pos=Pending.find(end);
                if(pos==std::string::npos){
                    if(Pending.size()>512+end.size()-1){
                        PasteOverflow=true;
                        Pending.erase(0,Pending.size()-(end.size()-1));
                    }
                    break;
                }
                if(Tab==2 && !NameEditing){
                    if(Picker.Open)Picker.Focus(false);
                    PortalMouseStart=std::string_view::npos;
                    if(PasteOverflow || pos>512)ClipboardFeedback("Paste exceeds 512 bytes");
                    else InsertPortalPaste(Pending.substr(0,pos));
                }
                Pending.erase(0,pos+end.size());
                TerminalPaste=PasteOverflow=false;
                continue;
            }
            unsigned char a=static_cast<unsigned char>(Pending[0]);
            if(a==27) {
                if(Pending.size()==1)break;
                if(Pending[1]=='['||Pending[1]=='O') {
                    const auto final=Pending.find_first_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz~",2);
                    if(final==std::string::npos)break; // wait for complete CSI
                    const char command=Pending[final];
                    const std::string modifier=Pending.substr(2,final-2);
                    Pending.erase(0,final+1);
                    if(command=='~' && modifier=="200"){TerminalPaste=true;continue;}
                    if(command=='M' && !modifier.empty() && modifier[0]=='<') {
                        // SGR mouse: button 0 selects; 64/65 scroll the current list.
                        int button=-1,column=0,row=0;
                        if(std::sscanf(modifier.c_str(),"<%d;%d;%d",&button,&column,&row)==3){
                            if(button==0)Click(column,row);
                            else if(button==2 && ColorsEditing && row==3){Click(column,row);Key(" ");}
                            else if((button==64||button==65)&&Picker.Open){
                                if(Picker.Contains(column,row))Picker.Scroll(button==65);
                            }
                            else if((button==64||button==65)&&(ColorsEditing||TraceEditing))
                                Key(button==64?"up":"down");
                            else if((button==64||button==65)&&!NameEditing)
                                NavigateVertical(button==65);
                        }
                        continue;
                    }
                    if(command=='m' && !modifier.empty() && modifier[0]=='<')continue; // release
                    const bool shift=modifier.find(";2")!=std::string::npos;
                    if(command=='A')Key(shift?"shift-up":"up");
                    else if(command=='B')Key(shift?"shift-down":"down");
                    else if(command=='C')Key("right");
                    else if(command=='D')Key("left");
                    else if(command=='Z')Key("shift-tab");
                    else if(command=='~'&&modifier=="3")Key("delete");
                    else Key("other");
                }else {Pending.erase(0,1);Key("esc");}
            }else if(a>=0xc2&&a<=0xf4){
                // A terminal input method may deliver a glyph over several reads.
                const std::size_t count=a<0xe0?2:a<0xf0?3:4;
                if(Pending.size()<count)break;
                const auto glyph=std::string_view(Pending).substr(0,count);
                if(!Core::ValidUtf8(glyph)){Pending.erase(0,1);continue;}
                if(!Picker.Open||!Picker.Focused)InsertMessageGlyph(glyph);
                Pending.erase(0,count);
            }else {
                Pending.erase(0,1);
                if(a==19 && Tab==0 && TraceOpen && !TraceEditing && !ColorsEditing){
                    SaveTrace();continue; // Ctrl+S; never triggered by bracketed paste
                }
                if(a==5){Key("charms");continue;} // Ctrl+E
                if(a==3){Key("quit");continue;}
                if(a==21){Key("clear");continue;}
                if(a==13||a==10){Key("enter");continue;}
                if(a==9){Key("tab");continue;}
                if(a==127||a==8){Key("backspace");continue;}
                if(a>=32&&a<127)Key(std::string(1,static_cast<char>(a)));
                else if(a<32)Key("other");
            }
        }
        if(Pending.size()==1 && Pending[0]==27)PartialEscapeSince=Clock::now();
    }

} // namespace Mowsie
