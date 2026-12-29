#include "ObserverC++/Crumb/Crumb.hpp"
#include "ObserverC++/Lens/Shared.hpp"
#include "ObserverC++/Lens/Window/Window.hpp"
#include "ObserverC++/Lens/Clipboard/Clipboard.hpp"
#include "ObserverC++/Shard/Shard.hpp"
#include <openssl/crypto.h>
#include <sys/ioctl.h>

namespace Mowsie {
namespace {
using Entropy=Relic::Crumb::Entropy;
void Wipe(std::string& s){if(!s.empty())OPENSSL_cleanse(s.data(),s.size());s.clear();}
std::string RootKey(const Entropy& entropy){
    auto seed=Relic::Crumb::SpawnSeed(entropy,0);
    const auto pub=Core::Secret(seed).PublicKey();Core::Wipe(seed);
    return Hex(pub);
}
struct TitleGeometry {int ButtonTop,GemRows,GemColumns,GemTop;};
TitleGeometry TitleFrame(Canvas& c){
    c.PutSlot(1,1,"╭"+Canvas::Repeat("─",c.Width-2)+"╮",Palette::SecondaryBorder);
    for(int y=2;y<c.Height;++y){c.PutSlot(y,1,"│",Palette::SecondaryBorder);c.PutSlot(y,c.Width,"│",Palette::SecondaryBorder);}
    c.PutSlot(c.Height,1,"╰"+Canvas::Repeat("─",c.Width-2)+"╯",Palette::SecondaryBorder);
    const int extra=std::max(0,c.Height-MinimumHeight);
    const int buttonTop=c.Height-7-extra/8;
    const int gemRows=std::clamp(std::min({buttonTop-2-extra/10,
        std::max(14,(c.Width-4)/2),120}),14,120)-1;
    const int gemColumns=std::min(c.Width-4,gemRows*2);
    const int gemTop=buttonTop-gemRows;
    return {buttonTop,gemRows,gemColumns,gemTop};
}
void TitleGem(Canvas& c,Clock::time_point now,std::string_view key,Shard::Mesh& mesh,std::string& meshKey,
              int rows,int columns,int top){
    // An interrupted first launch can leave a vault without a public Arc.
    // Draw the default Prism until the identity is available.
    if(mesh.vertices.empty()||meshKey!=key){mesh=Shard::Generate(key);meshKey=key;}
    const double seconds=std::chrono::duration<double>(now.time_since_epoch()).count();
    for(const auto& cell:Shard::Render(mesh,columns,rows,seconds,
           ThemeRgb(c.ThemeConfig.Colors,Palette::Primary),
           ThemeRgb(c.ThemeConfig.Colors,Palette::Secondary)))
        c.PutRgb(top+cell.y,(c.Width-columns)/2+1+cell.x,cell.glyph,cell.color);
}
enum class Phase {Browse,Unlock,NewSecret,ConfirmNew,OldSecret,ResetNew,ResetConfirm,
                  RevealSecret,Revealed,Copied,RecoveryWords,Invalid};
}
struct TitleMenu {
    std::filesystem::path File;
    bool Fresh;
    Entropy Candidate{};
    std::string Identity;
    Config ThemeConfig;
    std::optional<CrumbSelection> Selected;
    int Choice=0;
    bool Reset=false,Done=false,Pasting=false,RecoveryAttempted=false;
    bool Attached=false,Recover=false,Detach=false,Recovered=false;
    TitleResult Result=TitleResult::Active;
    Clock::time_point EscapeSince{};
    std::vector<Canvas::Hit> Hits;
    Phase State=Phase::Browse;
    std::string Input,First,Words,Message,Pending,MeshKey;
    std::array<std::string,12> RecoveryDraft{};
    int RecoverySlot=0;
    Shard::Mesh Mesh;
    explicit TitleMenu(std::filesystem::path root,bool attached=false,std::string_view identity={}):File(std::move(root)),Fresh(!attached&&!Relic::Crumb::Exists(File)),Attached(attached),Recover(Fresh){
        Load(ThemeConfig);
        if(Attached)Identity=identity;
        else if(Fresh){Candidate=Relic::Crumb::Random();Identity=RootKey(Candidate);}
        else Identity=Relic::Crumb::PublicIdentity(File);
        StartSecret();
    }
    ~TitleMenu(){Wipe(Input);Wipe(First);Wipe(Words);Wipe(Pending);
             for(auto& word:RecoveryDraft)Wipe(word);
             OPENSSL_cleanse(Candidate.data(),Candidate.size());
             if(Selected && Selected->Entropy)OPENSSL_cleanse(Selected->Entropy->data(),Selected->Entropy->size());}
    void Clear(){Wipe(Input);Wipe(First);Wipe(Words);
                 for(auto& word:RecoveryDraft)Wipe(word);
                 RecoverySlot=0;RecoveryAttempted=false;Recovered=false;State=Phase::Browse;}
    bool RecoveryReady() const {
        return std::all_of(RecoveryDraft.begin(),RecoveryDraft.end(),[](const std::string& word){
            return Relic::Crumb::CompleteWord(word).has_value();
        });
    }
    std::string RecoveryPhrase() const {
        std::string phrase;
        for(const auto& draft:RecoveryDraft){
            const auto word=Relic::Crumb::CompleteWord(draft);
            if(!word)throw std::runtime_error("Complete all 12 Crumbs");
            if(!phrase.empty())phrase+=' ';
            phrase+=*word;
        }
        return phrase;
    }
    void PasteRecovery(std::string_view text){
        // Up to twelve alphabetic tokens populate the editable word grid.
        // An incomplete/unknown word is for Validate to reject, not Paste.
        std::istringstream input{std::string(text)};
        std::array<std::string,12> draft{};
        std::string word;std::size_t count=0;
        while(input>>word){
            if(count==draft.size() || word.size()>16 ||
               !std::all_of(word.begin(),word.end(),[](unsigned char c){
                   return (c>='a'&&c<='z')||(c>='A'&&c<='Z');
               })){
                Message="Clipboard is not a Crumb phrase";return;
            }
            std::transform(word.begin(),word.end(),word.begin(),[](unsigned char c){
                return static_cast<char>(std::tolower(c));
            });
            draft[count++]=std::move(word);
        }
        if(!count){Message="Clipboard is empty";return;}
        RecoveryDraft=std::move(draft);
        RecoverySlot=static_cast<int>(std::min<std::size_t>(count,11));
        Message.clear();
    }
    void RecoveryKey(std::string_view key){
        // The recovery grid owns all four arrows; none of them leave the editor.
        if(key=="up" || key=="down"){
            RecoverySlot=std::clamp(RecoverySlot+(key=="down"?4:-4),0,11);
            Message.clear();return;
        }
        if(key=="left"){
            if(RecoverySlot>0)--RecoverySlot;
            Message.clear();return;
        }
        if(key=="right" || key==" "){
            auto& draft=RecoveryDraft[static_cast<std::size_t>(RecoverySlot)];
            if(draft.empty())return; // Extra spaces in pasted phrases are harmless.
            const auto completed=Relic::Crumb::CompleteWord(draft);
            if(!completed){Message="Unknown Crumb";return;}
            draft=*completed;
            if(RecoverySlot<11)++RecoverySlot;
            Message.clear();return;
        }
        auto& draft=RecoveryDraft[static_cast<std::size_t>(RecoverySlot)];
        auto end=draft.size(); // Arrows navigate slots; each word edits at its end.
        if(key=="backspace"){
            if(!draft.empty())Runes{draft,end}.Key(key,16);
            else if(RecoverySlot>0)--RecoverySlot;
            Message.clear();return;
        }
        if(key.size()==1 && ((key[0]>='A'&&key[0]<='Z')||(key[0]>='a'&&key[0]<='z'))){
            const char ch=static_cast<char>(std::tolower(static_cast<unsigned char>(key[0])));
            Runes{draft,end}.Key(std::string_view(&ch,1),16);
            Message.clear();
        }
    }
    void StartSecret(){
        Clear();Message.clear();Choice=0;
        State=Fresh?Phase::NewSecret:(Reset?Phase::OldSecret:Phase::Unlock);
    }
    void Change(){
        if(Choice==0 && !Fresh){Reset=!Reset;StartSecret();}
        else if(Choice==1 && !Fresh)Recover=!Recover;
        else if(Choice==2 && Attached)Detach=!Detach;
    }
    void StartAction(){
        if(Choice==0)StartSecret();
        else if(Choice==1){Clear();State=Recover?Phase::RecoveryWords:Phase::RevealSecret;Message.clear();}
        else {Done=true;Result=Detach?TitleResult::Detach:TitleResult::Exit;}
    }
    Entropy Unlock(){
        auto entropy=Relic::Crumb::Unlock(File,Input);
        if(Attached && RootKey(entropy)!=Identity){
            OPENSSL_cleanse(entropy.data(),entropy.size());
            throw std::runtime_error("Secret does not match this Relic");
        }
        return entropy;
    }
    bool ConfirmedSecret(std::string_view first,std::string_view second){
        if(first!=second){Message="Secrets did not match";return false;}
        if(first.size()>32){Message="Secret must be at most 32 bytes";return false;}
        return true;
    }
    void FinishProfile(){
        if(Recovered && !Fresh)Relic::Crumb::ReplaceSecret(File,Candidate,Input);
        else Relic::Crumb::Create(File,Candidate,Relic::Crumb::OptionalSecret(Input));
        if(!Attached)Selected=CrumbSelection{Candidate};
        Done=true;Result=TitleResult::Resume;
    }
    void Submit(){
        if(State==Phase::Copied || State==Phase::Invalid){
            StartSecret();return;
        }
        if(State==Phase::Revealed){
            if(Clipboard::Copy(Words)){
                State=Phase::Copied;Message.clear();
            }else Message="Clipboard unavailable";
            return;
        }
        if(State==Phase::Browse){StartAction();return;}
        if(State==Phase::RecoveryWords){
            if(!RecoveryAttempted && !RecoveryReady()){
                // One Paste attempt always advances to Validate, even when
                // the clipboard is empty or holds an incomplete phrase.
                RecoveryAttempted=true;
                if(const auto text=Clipboard::Paste())PasteRecovery(*text);
                else Message="Clipboard unavailable";
                return;
            }
            // Validate is a single attempt: incomplete words and a bad
            // checksum both lead to Invalid, never to an implicit retry.
            if(!RecoveryReady()){
                State=Phase::Invalid;Message.clear();return;
            }
        }
        try{
            if(State==Phase::Unlock){
                auto entropy=Unlock();
                Identity=RootKey(entropy);
                if(!Attached)Selected=CrumbSelection{entropy};
                OPENSSL_cleanse(entropy.data(),entropy.size());Done=true;Result=TitleResult::Resume;
            }else if(State==Phase::NewSecret){
                First=std::move(Input);Input.clear();
                State=Phase::ConfirmNew;
                Message.clear();
            }else if(State==Phase::ConfirmNew){
                if(!ConfirmedSecret(First,Input)){Wipe(Input);return;}
                FinishProfile();
            }else if(State==Phase::OldSecret){
                auto entropy=Unlock();
                OPENSSL_cleanse(entropy.data(),entropy.size());
                First=std::move(Input);Input.clear();State=Phase::ResetNew;Message.clear();
            }else if(State==Phase::ResetNew){
                if(Input.size()>32){Message="Secret must be at most 32 bytes";return;}
                Words=std::move(Input);Input.clear();State=Phase::ResetConfirm;Message.clear();
            }else if(State==Phase::ResetConfirm){
                // Existing Secret is in First. New Secret is carried in Words.
                if(!ConfirmedSecret(Words,Input)){Wipe(Input);return;}
                Relic::Crumb::ChangeSecret(File,First,Input);
                Clear();Reset=false;Message.clear();
            }else if(State==Phase::RevealSecret){
                auto entropy=Unlock();
                Words=Relic::Crumb::Words(entropy);
                OPENSSL_cleanse(entropy.data(),entropy.size());
                Wipe(Input);State=Phase::Revealed;Message.clear();
            }else if(State==Phase::RecoveryWords){
                auto phrase=RecoveryPhrase();
                try{Candidate=Relic::Crumb::Decode(phrase);}
                catch(...){Wipe(phrase);throw;}
                Wipe(phrase);
                const auto recoveredKey=RootKey(Candidate);
                if(!Fresh && recoveredKey!=Identity){OPENSSL_cleanse(Candidate.data(),Candidate.size());State=Phase::Invalid;Message.clear();return;}
                Identity=recoveredKey;
                Clear();Choice=0;Recovered=true;Reset=false;State=Phase::NewSecret;Message.clear();
            }
        }catch(const std::exception& e){
            // Recovery gets one validation attempt, with a simple result.
            // No existing vault is overwritten on failure.
            if(State==Phase::RecoveryWords){State=Phase::Invalid;Message.clear();return;}
            Message=e.what();
            if(State==Phase::Unlock||State==Phase::RevealSecret||State==Phase::OldSecret)Wipe(Input);
        }
    }
    void Key(std::string_view key){
        if(key=="esc"){
            if(State!=Phase::Browse && !(Attached && State==Phase::Unlock && Input.empty())){Clear();Message.clear();return;}
            Done=true;Result=TitleResult::Resume;return;
        }
        if(State==Phase::RecoveryWords || State==Phase::Invalid){
            if(key=="enter")Submit();
            else RecoveryKey(key);
            return;
        }
        if(State!=Phase::Browse && (key=="up"||key=="down")){
            Clear();Message.clear();
            Choice=(Choice+3+(key=="down"?1:-1))%3;
            if(Choice==0)StartSecret();
            return;
        }
        if(State==Phase::Revealed || State==Phase::Copied){
            if(key=="enter")Submit();
            return;
        }
        if(key=="enter"){Submit();return;}
        if(State!=Phase::Browse){
            if(Choice==0 && Input.empty() && !Recovered &&
               (State==Phase::Unlock||State==Phase::OldSecret||State==Phase::NewSecret) &&
               (key=="left"||key=="right") && !Fresh){
                Reset=!Reset;StartSecret();return;
            }
            if(key=="backspace"){
                if(!Input.empty()){
                    const auto at=Runes::Previous(Input,Input.size());
                    OPENSSL_cleanse(Input.data()+at,Input.size()-at);
                    Input.resize(at);
                }
                return;
            }
            if(!key.empty() && key!="left" && key!="right" && key!="esc"){
                auto end=Input.size();Runes{Input,end}.Insert(key,32);
                Message.clear();
            }
            return;
        }
        if(key=="left"||key=="right"){Change();return;}
        if(key=="up"||key=="down"){
            Choice=(Choice+3+(key=="down"?1:-1))%3;
            Message.clear();
            // Secret is a live editor as soon as it receives keyboard focus.
            if(Choice==0)StartSecret();
            return;
        }
        // If a completed Reset left us on Secret, direct typing still works.
        if(Choice==0 && !key.empty() && key!="backspace"){
            StartSecret();Key(key);
        }
    }
    std::string Prompt() const{
        switch(State){
            case Phase::NewSecret:return "Tell me a secret";
            case Phase::ConfirmNew:case Phase::ResetConfirm:return "Confirm your secret";
            case Phase::OldSecret:return "Old secret";
            case Phase::ResetNew:return "New secret";
            case Phase::RevealSecret:return "What's your secret?";
            default:return "";
        }
    }
    void Render(Canvas& c,Clock::time_point now){
        using T=Canvas::Tone;
        if(c.Width<MinimumWidth||c.Height<MinimumHeight){c.Center(c.Height/2,"Mowsie requires 80 x 24",T::Secondary);return;}
        const auto [buttonTop,gemRows,gemColumns,gemTop]=TitleFrame(c);
        // Keep the word grid three clear rows above the action, at every height.
        const int wordTop=buttonTop-10;

        if(State!=Phase::Revealed && State!=Phase::Copied && State!=Phase::RecoveryWords && State!=Phase::Invalid){
            TitleGem(c,now,Identity,Mesh,MeshKey,gemRows,gemColumns,gemTop);
        }else if(State==Phase::RecoveryWords || State==Phase::Invalid){
            // Recovery is a 3x4 word editor, not a blind 256-character input.
            const int row=wordTop;
            for(int i=0;i<12;++i){
                const auto& word=RecoveryDraft[static_cast<std::size_t>(i)];
                const auto completed=Relic::Crumb::CompleteWord(word);
                const int col=Canvas::CenterX(c.Width,68)+1+(i%4)*17;
                const int y=row+i/4*3;
                const bool active=State==Phase::RecoveryWords&&i==RecoverySlot;
                c.PutSlot(y,col+(i<9),std::to_string(i+1),Palette::SecondaryInactive);
                // Keep even an overlong draft and its end mark in this 17-cell slot.
                auto shown=std::string_view(word);
                if(shown.size()>14)shown.remove_prefix(shown.size()-14);
                c.PutSlot(y,col+2,shown.empty()?"…":shown,active?Palette::Secondary:Palette::SecondaryInactive);
                if(active)c.PutCursor(y,col+2,shown,shown.size());
                if(active&&!word.empty()&&completed&&*completed!=word)
                    c.PutSlot(y,col+3+static_cast<int>(word.size()),"→"+completed->substr(word.size()),Palette::SecondaryInactive);
                if(State==Phase::RecoveryWords)c.Target(col,row+i/4*3,col+15,row+i/4*3,10+i);
            }
        }else{
            // Reveal is always deliberate, even without a Secret.
            std::istringstream in(Words);std::string word;std::vector<std::string> items;
            while(in>>word)items.push_back(word);
            // English BIP39 words are at most eight ASCII cells. Keep a
            // fixed left edge for each column, in mnemonic (row-major) order.
            constexpr int stride=12;
            int lastWidth=1;
            for(std::size_t i=3;i<std::min<std::size_t>(12,items.size());i+=4)
                lastWidth=std::max(lastWidth,static_cast<int>(items[i].size()));
            const int left=Canvas::CenterX(c.Width,3*stride+lastWidth);
            for(std::size_t i=0;i<std::min<std::size_t>(12,items.size());++i)
                c.PutBold(wordTop+static_cast<int>(i/4)*3,
                          left+static_cast<int>(i%4)*stride,items[i],Palette::Primary);
        }
        const std::array<std::string_view,3> actions{"Secret",Recover?"Recover":"Reveal",Detach?"Detach":"Exit"};
        constexpr int w=24;const int x=Canvas::CenterX(c.Width,w);
        c.PutSlot(buttonTop,x,"╭"+Canvas::Repeat("─",w-2)+"╮",Palette::Secondary);
        c.PutSlot(buttonTop+1,x,"│"+std::string(w-2,' ')+"│",Palette::Secondary);
        c.PutSlot(buttonTop+2,x,"╰"+Canvas::Repeat("─",w-2)+"╯",Palette::Secondary);
        std::string label=Choice==0 && Reset?"Reset Secret":
                         std::string(actions[static_cast<std::size_t>(Choice)]);
        if(State==Phase::Revealed)label="Copy";
        else if(State==Phase::Copied)label="Copied";
        else if(State==Phase::RecoveryWords)label=(RecoveryAttempted||RecoveryReady())?"Validate":"Paste";
        else if(State==Phase::Invalid)label="Invalid";
        c.PutBold(buttonTop+1,x+Canvas::CenterX(w,static_cast<int>(label.size()))-1,label,Palette::Primary);
        c.Target(x,buttonTop,x+w-1,buttonTop+2,0,true);
        const bool alternatives=(State==Phase::Browse && ((Choice!=2&&!Fresh)||(Choice==2&&Attached))) ||
            (Choice==0&&!Fresh&&!Recovered&&Input.empty()&&(State==Phase::Unlock||State==Phase::OldSecret));
        if(alternatives){
            c.PutSlot(buttonTop+1,x+2,"‹",Palette::SecondaryBorder);c.PutSlot(buttonTop+1,x+w-3,"›",Palette::SecondaryBorder);
            c.Target(x+1,buttonTop+1,x+3,buttonTop+1,1,true);
            c.Target(x+w-4,buttonTop+1,x+w-2,buttonTop+1,2,true);
        }
        const auto caption=Message.empty()?Prompt():Message;
        c.PutSlot(buttonTop+3,Canvas::CenterX(c.Width,Window::Cells(caption)),caption,Palette::SecondaryInactive);
        if(State==Phase::RecoveryWords||State==Phase::Invalid||State==Phase::Revealed||
           State==Phase::Copied||(State==Phase::Browse&&Choice!=0))return;
        if(Input.empty()){
            c.PutCursor(buttonTop+4,Canvas::CenterX(c.Width));
        }else{
            const int count=std::min(32,Window::Cells(Input));
            const auto mask=Canvas::Repeat("•",count);
            const int maskX=Canvas::CenterX(c.Width,count);
            c.PutSlot(buttonTop+4,maskX,mask,Palette::SecondaryInactive);
            c.PutCursor(buttonTop+4,maskX,mask,mask.size());
        }
    }
    void Click(int x,int y){
        for(auto it=Hits.rbegin();it!=Hits.rend();++it){
            if(x<it->Left||x>it->Right||y<it->Top||y>it->Bottom)continue;
            if(it->Selection>=10)RecoverySlot=it->Selection-10;
            else Key(it->Selection==0?"enter":it->Selection==1?"left":"right");
            return;
        }
    }
    void InputBytes(std::string_view data){
        Pending.append(data);
        for(;;){
            if(Pending.empty()||Done)break;
            const unsigned char b=static_cast<unsigned char>(Pending[0]);
            if(b==27){
                if(Pending.size()==1){EscapeSince=Clock::now();break;}
                if(Pending[1]=='['||Pending[1]=='O'){
                    const auto end=Pending.find_first_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz~",2);
                    if(end==std::string::npos)break;
                    const char cmd=Pending[end];
                    const auto modifier=Pending.substr(2,end-2);
                    Pending.erase(0,end+1);
                    if(cmd=='M' && !modifier.empty() && modifier[0]=='<'){
                        int button=-1,x=0,y=0;
                        if(std::sscanf(modifier.c_str(),"<%d;%d;%d",&button,&x,&y)==3){
                            if(button==0)Click(x,y);
                            else if(button==64||button==65)Key(button==64?"up":"down");
                        }
                    }else if(cmd=='~' && modifier=="200")Pasting=true;
                    else if(cmd=='~' && modifier=="201")Pasting=false;
                    else if(!Pasting && cmd=='A')Key("up");else if(!Pasting && cmd=='B')Key("down");
                    else if(cmd=='C')Key("right");else if(cmd=='D')Key("left");
                }else {Pending.erase(0,1);Key("esc");}
            }else if(b>=128){
                const std::size_t count=b<0xc2?1:b<0xe0?2:b<0xf0?3:b<0xf5?4:1;
                if(Pending.size()<count)break;
                const auto glyph=Pending.substr(0,count);
                Pending.erase(0,count);
                if(count>1 && Core::ValidUtf8(glyph))Key(glyph);
            }else{
                Pending.erase(0,1);
                if(b==3){Done=true;Result=TitleResult::Detach;return;}
                if(b==127||b==8)Key("backspace");
                else if(b==10||b==13){if(Pasting && State==Phase::RecoveryWords)Key(" ");
                                     else if(!Pasting)Key("enter");}
                else if(b==9 && Pasting && State==Phase::RecoveryWords)Key(" ");
                else if(b>=32&&b<127)Key(std::string(1,static_cast<char>(b)));
            }
        }
    }
    void Tick(){if(Pending=="\033"&&Clock::now()-EscapeSince>=Flux<6>){Pending.clear();Key("esc");}}
    std::optional<CrumbSelection> Run(){
        Canvas::Reset();RawTerminal terminal;
        // Ask terminals to mark pasted text so embedded newlines do not submit
        // a mnemonic prematurely. Plain Ctrl+Shift+V remains supported too.
        struct PasteGuard {
            PasteGuard(){std::cout<<"\033[?2004h\033[?1000h\033[?1006h"<<std::flush;}
            ~PasteGuard(){std::cout<<"\033[?2004l\033[?1006l\033[?1000l"<<std::flush;}
        } pasteGuard;
        while(!Done){
            winsize ws{};if(ioctl(STDOUT_FILENO,TIOCGWINSZ,&ws)!=0){ws.ws_col=80;ws.ws_row=24;}
            Canvas c(std::max(1,static_cast<int>(ws.ws_col)),std::max(1,static_cast<int>(ws.ws_row)),ThemeConfig);
            if(!TerminalOutput::Drain())break;
            if(!TerminalOutput::Busy()){
                Render(c,Clock::now());Hits=std::move(c.Hits);
                if(!c.Show())break;
            }
            pollfd pfd{STDIN_FILENO,POLLIN,0};
            const auto deadline=(Pending=="\033"?EscapeSince:Clock::now())+Flux<6>;
            const auto polled=WaitUntil(&pfd,1,deadline);
            if(polled<0){if(errno==EINTR)continue;throw std::runtime_error("title input poll failed");}
            if(pfd.revents&(POLLHUP|POLLERR|POLLNVAL))break;
            if(polled>0 && (pfd.revents&POLLIN)){
                char data[2048];const auto n=::read(STDIN_FILENO,data,sizeof(data));
                if(n>0)InputBytes({data,static_cast<std::size_t>(n)});
            }
            Tick();
        }
        return std::move(Selected);
    }
};
std::shared_ptr<TitleMenu> OpenTitle(const std::filesystem::path& root,std::string_view identity){return std::make_shared<TitleMenu>(root,true,identity);}
void RenderTitle(TitleMenu& title,Canvas& c,Clock::time_point now){
    if(!title.Attached)c.ThemeConfig.Colors=title.ThemeConfig.Colors;
    title.Render(c,now);title.Hits=c.Hits;
}
TitleResult InputTitle(TitleMenu& title,std::string_view bytes){title.InputBytes(bytes);return title.Result;}
TitleResult TickTitle(TitleMenu& title){title.Tick();return title.Result;}
std::optional<CrumbSelection> SelectCrumb(const std::filesystem::path& root){
    TitleMenu title(root);
    return title.Run();
}
}
