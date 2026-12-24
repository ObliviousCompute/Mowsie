#include "Observer/Interface/Interface.hpp"
#include "Observer/Relic/ShellView.hpp"
#include "Observer/Session/Session.hpp"
#include <openssl/crypto.h>
#include <sstream>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>

namespace Mowsie {

    void Interface::SaveSettings(){
        if(!Portable()){Save(Settings);return;}
        ComputeRows=ConfigText(Settings);
        if(!Recite())throw std::runtime_error("Cannot save portable settings");
    }
    Interface::Interface(std::optional<std::uint16_t> listen,std::string bind,
                 std::optional<Relic::Crumb::Entropy> soulcrum,std::filesystem::path portable)
        :Relic::Attune(portable.empty()?ConfigFile().parent_path()/"Fields":std::filesystem::path{}) {
        if(!soulcrum)throw std::runtime_error("Crumb is not unlocked");
        Custody.LoadCrumb(*soulcrum);
        OPENSSL_cleanse(soulcrum->data(),soulcrum->size());
        if(portable.empty())Load(Settings);
        else {
            OpenInvoke(portable);
            std::istringstream rows(ComputeRows);ReadConfig(Settings,rows);
            if(!Custody.Preferences().empty())Settings.MowsieName=Custody.Name(*Custody.PublicArc());
            ComputeRows=ConfigText(Settings);
        }
        Geometry.SetScribe(Settings.Scribe);
        ApplyComputePolicy(Settings,Geometry,WireFocus);
        Listen=listen.value_or(Settings.Port);
        Bind=std::move(bind);
        Custody.RenameIdentity(*Custody.PublicArc(),Settings.MowsieName);
        OpenNetwork(Bind,Listen);
        LastSample=Clock::now();
        Udp->Limit(Settings.RelayBytesPerSecond);

        // Resolve the shipped first-run template independently of the working
        // directory. An explicit override (including an empty one) still wins.
        if(const char* seed=std::getenv("MOWSIE_INVOKE"))Conjure(seed);
        else {
            std::error_code error;
            const auto binary=std::filesystem::read_symlink("/proc/self/exe",error);
            Conjure(error?std::filesystem::path("Invoke"):binary.parent_path()/"Invoke");
        }
        // Optional one-shot LAN contacts for routers that hide peers behind hairpin NAT.
        if(Settings.Scribe)if(const char* peers=std::getenv("MOWSIE_LAN_PEERS")){
            std::istringstream input(peers);
            for(std::string ip;input>>ip;){
                const Relic::Origin peer{ip,42424};
                const auto address=Relic::Origin::Pack(peer);
                if(!address)continue;
                const auto& b=address->Bytes;
                if(b[3]!=255 && (b[0]==10 || (b[0]==172 && (b[1]&240)==16) || (b[0]==192 && b[1]==168)))
                    Udp->Announce(peer);
            }
        }
        Settings.MowsieName=Custody.Name(*Custody.PublicArc());
        Settings.Colors=ReadPhotons(PhotonRows);
        PhotonRows=WritePhotons(Settings.Colors);
        if(!Recite())Note("Could not save Photons");
        for(const auto& arc:Geometry.FieldArcs())ShowRememberedField(arc);
        for(const auto& [arc,label]:Geometry.Named())
            if(Geometry.ContinuumPending(arc))ShowRememberedField(arc);
    }

    void Interface::SmoothMeters(Clock::time_point now){
        const double dt=LastMeter==Clock::time_point::min()?0:std::chrono::duration<double>(now-LastMeter).count();
        LastMeter=now;
        const double weight=1-std::exp(-std::max(0.0,dt)/FluxSeconds<5>);
        const auto approach=[&](double& value,double target){value+=(target-value)*weight;if(std::abs(value-target)<0.001)value=target;};
        const auto smooth=[&](Meter& meter,double rx,double tx){approach(meter.Rx,rx);approach(meter.Tx,tx);};
        const double rx=static_cast<double>(TotalRates.Rx),tx=static_cast<double>(TotalRates.Tx);
        smooth(DisplayedRates,rx,tx);
        approach(CpuLoad,CpuTarget);
        approach(ScribeLoad,ScribeTarget);
        const double scale=std::max(1.0,tx>0?tx:rx);
        // A shared, slowly releasing peak makes ordinary heartbeat traffic visible.
        const double release=std::exp(-std::max(0.0,dt)/FluxSeconds<4>);
        HeaderScale=std::max({1024.0,rx,tx,HeaderScale*release});
        TotalMeter={DisplayedRates.Rx/(HeaderScale*1.15),DisplayedRates.Tx/(HeaderScale*1.15)};
        const auto link=[&](Meter& meter,Bandwidth rate){smooth(meter,std::min(1.0,static_cast<double>(rate.Rx)/scale),std::min(1.0,static_cast<double>(rate.Tx)/scale));};
        link(OriginMeter,OriginRates);
        for(const auto& [key,rate]:ScribeRates)ScribeMeters.try_emplace(key);
        for(auto& [key,meter]:ScribeMeters){const auto it=ScribeRates.find(key);link(meter,it==ScribeRates.end()?Bandwidth{}:it->second);}
        std::erase_if(ScribeMeters,[&](const auto& item){return !ScribeRates.contains(item.first)&&item.second.Rx==0&&item.second.Tx==0;});
    }

    void Interface::Tick(Clock::time_point now) {
        if(Udp){
            Udp->Monitor(TraceOpen);
            for(const auto& event:Udp->Drain())MatrixAppend(std::string(event.Action)+" "+std::string(Relic::Refract::Label(event.Type))+" "+std::to_string(event.Size)+" B  "+event.Endpoint.Text());
        }
        const bool sample=now-LastSample>=Flux<6>;
        if(Udp && sample){
            const double elapsed=std::chrono::duration<double>(now-LastSample).count();
            const auto rate=[&](const Relic::Refract::LinkTraffic& t){
                return Bandwidth{static_cast<std::size_t>(static_cast<double>(t.RxBytes)/elapsed),
                                 static_cast<std::size_t>(static_cast<double>(t.TxBytes)/elapsed)};
            };
            const auto traffic=Udp->Sample();
            ScribeRates.clear();
            for(const auto& [key,t]:traffic.Scribes){ScribeRates[key]=rate(t);RankAccum[key]+=t.RxBytes;}
            if(NextRank==Time::min())NextRank=now+Flux<4>;
            if(Relic::Hex::Due(NextRank,now,Flux<4>))ScribeRank=std::exchange(RankAccum,{});
            OriginRates=rate(traffic.Other);TotalRates=rate(traffic.Total);
        }
        if(Udp && TraceOpen && Relic::Hex::Due(NextTraceReport,now,Flux<4>)){
            const auto& traffic=Udp->TrafficTotals();
            MatrixAppend("LOCAL "+std::string(Geometry.ScribeOn()?"Scribe":"Mowsie")+" "+Bind+":"+std::to_string(Listen)+
                " Shell="+std::to_string(Geometry.PinnedShards().size())+" Facets="+std::to_string(Geometry.FacetCount()));
            MatrixAppend("RX "+std::to_string(traffic.Rx)+" pkts/"+std::to_string(traffic.RxBytes)+" B TX "+std::to_string(traffic.Tx)+
                " pkts/"+std::to_string(traffic.TxBytes)+" B Drop="+std::to_string(traffic.Drops)+" Err="+std::to_string(traffic.Errors));
            const auto limit=Settings.RelayBytesPerSecond;
            MatrixAppend("Relay "+std::to_string(Udp->Rate())+" B/s  Limit="+
                (limit ? std::to_string(limit)+" B/s" : "unlimited"));
            MatrixAppend("Fields="+std::to_string(Geometry.FieldArcs().size())+" Assemblies="+std::to_string(WireFocus.ActiveAssemblies())+
                " Pending="+std::to_string(WireFocus.Pending())+" B Origins="+std::to_string(Geometry.Size()));
        }
        if(Relic::Hex::Due(NextChunkReport,now,Flux<5>)){
            if(LimitedChunks && TraceOpen)MatrixAppend("RX BUCKET FULL  ignored="+std::to_string(LimitedChunks)+" fragments");
            LimitedChunks=0;
        }
        if(sample){
            LastSample=now;
            ScribeTarget=Geometry.Saturation();
            // Genuine host CPU utilization, sampled alongside network.
            std::ifstream proc("/proc/stat");
            std::string cpu;std::uint64_t user=0,nice=0,system=0,idle=0,io=0,irq=0,soft=0,steal=0;
            if(proc>>cpu>>user>>nice>>system>>idle>>io>>irq>>soft>>steal && cpu=="cpu") {
                const auto all=user+nice+system+idle+io+irq+soft+steal;
                const auto idleTotal=idle+io;
                if(LastCpuAll && all>LastCpuAll && idleTotal>=LastCpuIdle)
                    CpuTarget=std::clamp(100.0*(1.0-static_cast<double>(idleTotal-LastCpuIdle)/static_cast<double>(all-LastCpuAll)),0.0,100.0);
                LastCpuAll=all;LastCpuIdle=idleTotal;
            }
        }
        SmoothMeters(now);
        if(sample){
            CpuTrace.push_front(CpuLoad);
            if(CpuTrace.size()>ShellView::LiveHistory)CpuTrace.pop_back();
        }
    }

    void Interface::Note(std::string message) {
        if(Tab==2)return;
        Message=std::move(message);MessageUntil=Clock::now()+Flux<4>;
    }


    void Interface::Exit() {
        const auto arc=Custody.PublicArc();
        TitleScreen=OpenTitle(InvokePath(),arc?Hex(*arc):std::string{});ClickTargets.clear();
        // The attached client already enables bracketed paste for this session.

    }


    void Interface::FinishTitle(TitleResult result){
        if(result==TitleResult::Active)return;
        TitleScreen.reset();ClickTargets.clear();Pending.clear();
        if(result==TitleResult::Detach)DetachRequested=true;
        if(result==TitleResult::Exit)Running=false;
    }

    std::vector<Core::Key> Interface::Keys(bool selectedOnly) const {
        std::vector<Core::Key> out;
        for(const auto& key:Geometry.Scribes())
            if(!selectedOnly||Geometry.Selected(key))out.push_back(key);
        return out;
    }


    Relic::Attune::ViewEvents Interface::Events(){
        ViewEvents view;
        view.Note=[this](std::string text){Note(std::move(text));};
        view.Diagnostic=[this](std::string text){if(TraceOpen)MatrixAppend(std::move(text));};
        view.Field=[this](Core::Hash field){ShowRememberedField(field);};
        view.Conversation=[this](const Relic::WormEvent& event,const Relic::Origin& from){
            if(TraceOpen && event.Type!=Relic::WormEvent::Kind::OtherPacket){
                const char* verdict="Ignored";
                switch(event.Type){
                case Relic::WormEvent::Kind::Invited:verdict="Invited";break;
                case Relic::WormEvent::Kind::Updated:verdict="Updated";break;
                case Relic::WormEvent::Kind::Blocked:verdict="Blocked";break;
                case Relic::WormEvent::Kind::Full:verdict="Full";break;
                case Relic::WormEvent::Kind::Rejected:verdict="Rejected";break;
                default:break;
                }
                MatrixAppend(std::string("WORM EVENT ")+verdict+"  "+from.Text());
            }
            switch(event.Type){
                case Relic::WormEvent::Kind::Invited:
                    Note("Wormhole received: "+event.Name);return;
                case Relic::WormEvent::Kind::Updated:
                    if(PortalCollection==1 && WormKey(PortalActiveWorm)==event.Address)SeedWormWindow();
                    return;
                case Relic::WormEvent::Kind::Blocked:
                    Note("Wormhole rejected from blocked Mowsie");return;
                case Relic::WormEvent::Kind::Full:
                    Note("Wormhole memory limit reached (64)");return;
                case Relic::WormEvent::Kind::Rejected:
                    Note("Rejected Wormhole traffic: "+event.Reason);return;
                case Relic::WormEvent::Kind::Ignored:return;
                case Relic::WormEvent::Kind::OtherPacket:break;
            }
        };
        view.Evidence=[this](const Relic::EvidenceEvent& observed,const Relic::Origin& from,std::size_t size){
            if(observed.Snapshot&&observed.EconomicField){
                // Never allocate a row for an unknown sender or an invalid packet.
                const auto row=std::ranges::find(KnownFields,*observed.EconomicField,&CreatedField::Address);
                if(row!=KnownFields.end()){
                    const auto& outcome=observed.EconomicOutcome;
                    if(observed.Type==Relic::EvidenceEvent::Kind::Rejected ||
                       (outcome&&outcome->Result==Core::Notice::Deferred)){
                        row->Verdict=Palette::Warning;
                        row->VerdictUntil=Clock::now()+Relic::Hex::Flux<5>;
                    }else if(outcome&&outcome->Realized()){
                        row->Verdict=Palette::Primary;
                        row->VerdictUntil=Clock::now()+Relic::Hex::Flux<5>;
                    }
                }
            }
            switch(observed.Type){
                case Relic::EvidenceEvent::Kind::Economic: {
                    const auto& outcome=*observed.EconomicOutcome;
                    if(TraceOpen){
                        const char* action="Other";
                        switch(outcome.Result){
                            case Core::Notice::StartingPoint:action="StartingPoint";break;
                            case Core::Notice::Advanced:action="Advanced";break;
                            case Core::Notice::Collapsed:action="Collapsed";break;
                            case Core::Notice::Duplicate:action="Duplicate";break;
                            case Core::Notice::Deferred:action="Deferred";break;
                            case Core::Notice::EvidenceOnly:action="EvidenceOnly";break;
                            case Core::Notice::NoField:action="NoField";break;
                            case Core::Notice::Irrelevant:action="Irrelevant";break;
                            case Core::Notice::ArcAnswered:action="ArcAnswered";break;
                            case Core::Notice::Dormant:action="Dormant";break;
                            case Core::Notice::SnapshotMatched:action="Matched";break;
                            default:break;
                        }
                        MatrixAppend(std::string("RX ")+action+"  "+
                            (observed.EconomicField?Hex(*observed.EconomicField).substr(0,12):"unknown Field")+
                            "  "+from.Text()+
                            (observed.ReassembledBytes?"  reassembled="+std::to_string(observed.ReassembledBytes):"")+
                            (outcome.Reason.empty()?"":"  "+outcome.Reason));
                    }
                    break;
                }
                case Relic::EvidenceEvent::Kind::Rejected:
                    // Matrix is an opt-in bounded diagnostic window. Keep normal
                    // status notifications quiet under unauthenticated traffic.
                    if(TraceOpen)
                        MatrixAppend("RX REJECT  "+from.Text()+
                            "  bytes="+std::to_string(size)+"  "+observed.Reason);
                    break;
                case Relic::EvidenceEvent::Kind::Fragment:
                    if(observed.Reason=="Singularity assembly capacity full")++LimitedChunks;
                    else if(TraceOpen && observed.Reason=="Singularity bucket opened" &&
                            observed.EconomicField)
                        MatrixAppend("RX BUCKET OPEN  "+Hex(*observed.EconomicField).substr(0,12)+
                            "  "+from.Text());
                    break;
                default:break;
            }
        };
        return view;
    }

    void Interface::Run(Session& session) {
        const auto events=Events();
        auto lastFrame=Clock::time_point::min();
        bool recentlyAttached=session.Attached();
        while(Running&&!Session::Stopping()) {
            const bool wasAttached=recentlyAttached;
            session.Update();
            recentlyAttached=session.Attached();
            if(wasAttached&&!recentlyAttached){
                Picker.Open=false;TitleScreen.reset();Pending.clear();TerminalPaste=PasteOverflow=false;
                try{Checkpoint();}catch(const std::exception& e){std::cerr<<"Detach checkpoint: "<<e.what()<<'\n';}
            }
            const auto now=Clock::now();
            Tick(now);
            const auto active=WormKey(PortalActiveWorm);
            const auto count=Geometry.WormCount();
            Service(now,events);
            if(active && count!=Geometry.WormCount()){
                PortalActiveWorm=WormRow(*active);
                if(PortalActiveWorm<0){PortalWormTitle.clear();PortalWormPicking=false;PortalText.clear();PortalTextCursor=0;PortalComposeObject.reset();}
                SeedWormWindow();
            }
            RefreshFieldRows();
            if(session.Attached() && !TerminalOutput::Drain())session.Detach();
            // FPS is a user-supplied display cap, not the network or input clock.
            const bool displayDue=!RequestedFPS || !wasAttached || lastFrame==Clock::time_point::min() ||
                std::chrono::duration<double>(now-lastFrame).count()*RequestedFPS>=1.0;
            if(session.Attached() && displayDue && !TerminalOutput::Busy()){
                lastFrame=now;
                winsize ws{};
                if(ioctl(STDOUT_FILENO,TIOCGWINSZ,&ws)!=0){ws.ws_col=80;ws.ws_row=24;}
                Config display=Settings;
                if(ColorsEditing)display.Colors=StageTheme;
                Canvas c(std::max(1,static_cast<int>(ws.ws_col)),std::max(1,static_cast<int>(ws.ws_row)),display);
                Frame(c,now);ClickTargets=std::move(c.Hits);
                if(!c.Show())session.Detach();
            }
            pollfd descriptors[3]{{session.Attached()?STDIN_FILENO:-1,POLLIN,0},
                                  {Udp?Udp->Socket():-1,POLLIN,0},
                                  {TerminalOutput::Busy()?STDOUT_FILENO:-1,POLLOUT,0}};
            auto deadline=now+(session.Attached() && RequestedFPS?Flux<7>:Flux<6>);
            if(!TerminalPaste && Pending.size()==1 && Pending[0]==27)
                deadline=std::min(deadline,PartialEscapeSince+Flux<6>);
            const int result=WaitUntil(descriptors,3,deadline);
            if(result<0){if(errno==EINTR)continue;throw std::runtime_error(std::strerror(errno));}
            if(descriptors[0].revents&(POLLHUP|POLLERR|POLLNVAL))DetachRequested=true;
            if(descriptors[0].revents&POLLIN){
                char data[2048];const auto got=read(STDIN_FILENO,data,sizeof(data));
                if(got>0)ProcessInput(std::string_view(data,static_cast<std::size_t>(got)));
            }
            if(TitleScreen)FinishTitle(TickTitle(*TitleScreen));
            if(!TerminalPaste&&Pending.size()==1&&Pending[0]==27&&Clock::now()-PartialEscapeSince>=Flux<6>){Pending.clear();Key("esc");}
            if(DetachRequested){Picker.Open=false;session.Detach();DetachRequested=false;TitleScreen.reset();Pending.clear();TerminalPaste=PasteOverflow=false;}
            if(descriptors[1].revents&POLLIN)Relic::Attune::PollNetwork(events);
        }
        SaveSettings();
        Flush();
    }

} // namespace Mowsie

// Observer entry point: platform startup and dispatch into the interface modules.
using namespace Mowsie;
namespace {
namespace fs=std::filesystem;
fs::path PortableSession(const fs::path& file){
    const fs::path dir=file.parent_path()/("."+file.filename().string()+".session");
    if(::mkdir(dir.c_str(),0700)!=0 && errno!=EEXIST)throw std::runtime_error("Cannot create session directory");
    struct stat st{};
    if(::lstat(dir.c_str(),&st)!=0 || !S_ISDIR(st.st_mode) || st.st_uid!=::geteuid() || (st.st_mode&0077))
        throw std::runtime_error("Unsafe session directory");
    return dir;
}
struct Secret {
    std::array<char,32> bytes{};
    std::size_t size=0;
    ~Secret(){OPENSSL_cleanse(bytes.data(),bytes.size());}
    std::string_view Read(const char* prompt){
        std::cout<<prompt<<std::flush;
        for(;;){
            pollfd input{STDIN_FILENO,POLLIN,0};
            if(::poll(&input,1,-1)<0 && errno==EINTR)continue;
            char c=0;
            if(!(input.revents&POLLIN) || ::read(STDIN_FILENO,&c,1)!=1 || c==3 || c==27)
                throw std::runtime_error("Export cancelled");
            if(c=='\r' || c=='\n')break;
            if(c==127 || c==8){if(size)bytes[--size]=0;continue;}
            if(static_cast<unsigned char>(c)<32 || size==bytes.size())throw std::runtime_error("Use 1 to 32 bytes");
            bytes[size++]=c;
        }
        std::cout<<"\r\n"<<std::flush;
        return {bytes.data(),size};
    }
};
int MigratePair(const fs::path& source,const fs::path& destination){
    Relic::CheckInvokePath(source,false);Relic::CheckInvokePath(destination,true);
    if(source.extension()!=".inv" || destination.extension()!=".invoke")
        throw std::runtime_error("Use --migrate OLD.inv NEW.invoke");
    const auto root=PortableSession(source);
    struct Lock {int fd;~Lock(){if(fd>=0)::close(fd);}} lock{
        ::open((root/".observer.lock").c_str(),O_CREAT|O_RDWR|O_CLOEXEC|O_NOFOLLOW,0600)};
    if(lock.fd<0 || ::flock(lock.fd,LOCK_EX|LOCK_NB)!=0)
        throw std::runtime_error("Exit the running Observer before migration (do not detach)");
    Secret secret;
    if(!Relic::Crumb::Passwordless(source)){RawTerminal terminal;secret.Read("Existing password for migration (input hidden): ");}
    const std::string_view password{secret.bytes.data(),secret.size};
    Relic::Attune offline;
    auto entropy=Relic::Crumb::Unlock(source,password);
    offline.Custody.LoadCrumb(entropy);OPENSSL_cleanse(entropy.data(),entropy.size());
    offline.Migrate(source,destination,password);
    std::cout<<"Migrated to Invoke and Glyph. Original pair unchanged. Use only one copy.\n";
    return 0;
}
int ExportProfile(const fs::path& home,const fs::path& destination){
    Relic::CheckInvokePath(destination,true);
    if(!Relic::Crumb::Exists(home/"Invoke"))throw std::runtime_error("No legacy Invoke to export");
    struct Lock {int fd;~Lock(){if(fd>=0)::close(fd);}} lock{
        ::open((home/".observer.lock").c_str(),O_CREAT|O_RDWR|O_CLOEXEC|O_NOFOLLOW,0600)};
    if(lock.fd<0 || ::flock(lock.fd,LOCK_EX|LOCK_NB)!=0)
        throw std::runtime_error("Cannot lock profile. Exit the running Observer before export (do not detach).");
    auto selected=SelectCrumb(home/"Invoke");
    if(!selected || !selected->Entropy)return 0;
    Relic::Attune offline;
    offline.Custody.LoadCrumb(*selected->Entropy);
    OPENSSL_cleanse(selected->Entropy->data(),selected->Entropy->size());
    Config config;Load(config,home/"Dex.conf");
    offline.Custody.RenameIdentity(*offline.Custody.PublicArc(),config.MowsieName);
    ApplyComputePolicy(config,offline.Geometry,offline.WireFocus);
    offline.ComputeRows=ConfigText(config);
    Secret first,second;
    {
        RawTerminal terminal;
        const auto password=first.Read("New secret: ");
        if(!password.empty() && second.Read("Repeat new secret: ")!=password)
            throw std::runtime_error("Export secrets did not match");
    }
    offline.ExportLegacy(home,destination,{first.bytes.data(),first.size});
    std::cout<<"Exported private Invoke and matching companion. Keep both files private.\n";
    return 0;
}
}
int main(int argc,char** argv) {
    // wcwidth needs UTF-8; leave numeric formatting and parsing alone.
    if(!std::setlocale(LC_CTYPE,"")||MB_CUR_MAX==1)std::setlocale(LC_CTYPE,"C.UTF-8");
    try {
        std::optional<std::uint16_t> listen;
        std::string bind="0.0.0.0";
        int FrameRate=0;
        fs::path portable,source;
        std::string action;
        for(int i=1;i<argc;++i) {
            const std::string arg=argv[i];
            if(arg=="--migrate" && i+2<argc){
                if(!action.empty())throw std::runtime_error("Choose one profile action");
                action=arg;source=fs::absolute(argv[++i]);portable=fs::absolute(argv[++i]);
            }else if((arg=="--invoke" || arg=="--create" || arg=="--export") && i+1<argc){
                if(!action.empty())throw std::runtime_error("Choose one profile action");
                action=arg;portable=fs::absolute(argv[++i]);
            }else if(arg=="--listen"&&i+1<argc) {
                const auto text=std::string(argv[++i]);
                std::size_t used=0;const auto raw=std::stoul(text,&used);
                if(used!=text.size()||raw==0||raw>65535)throw std::runtime_error("invalid listen port");
                listen=static_cast<std::uint16_t>(raw);
            }else if(arg=="--bind"&&i+1<argc)bind=argv[++i];
            else if(arg=="--fps"&&i+1<argc) {
                const auto fps=std::stoi(argv[++i]);
                if(fps!=10&&fps!=30&&fps!=60)
                    throw std::runtime_error("--fps accepts 10, 30 or 60");
                // Saved below after constructing Interface.
                FrameRate=fps;
            }
            else if(arg=="--help") {
                std::cout<<"Mowsie " MOWSIE_VERSION "\n"
                    "Usage:\n"
                    "  Mowsie                Start Observer or attach to a running session\n"
                    "  Mowsie --create PATH.invoke   Create a portable Observer\n"
                    "  Mowsie --invoke PATH.invoke   Open with optional PATH.glyph (legacy .inv supported)\n"
                    "  Mowsie --export PATH.invoke   Export a stopped legacy Observer offline\n"
                    "  Mowsie --migrate OLD.inv NEW.invoke   Copy a stopped portable pair offline\n"
                    "Use a private folder (0700) and keep both files private (0600).\n"
                    "  Mowsie --help         Show this help\n"
                    "  ./Mowsie.sh           Run from a source or portable directory\n\n"
                    "Advanced options: --fps 10|30|60, --listen PORT, --bind IPv4\n"
                    "Default screen cycle: "<<FluxSeconds<6>*1000<<" ms; --fps sets a display cap.\n"
                    "Defaults: bind 0.0.0.0, saved UDP port or 42424.\n";
                return 0;
            }else throw std::runtime_error("unknown option: "+arg);
        }
        const auto home=ConfigFile().parent_path();
        if(action=="--export")return ExportProfile(home,portable);
        if(action=="--migrate")return MigratePair(source,portable);
        if(action.empty() && !home.empty() && !fs::exists(home/"Invoke")){
            if(!fs::exists(home)){
                fs::create_directories(home.parent_path());
                if(::mkdir(home.c_str(),0700)!=0 && errno!=EEXIST)throw std::runtime_error("Cannot create private profile directory");
            }
            for(const auto& item:fs::directory_iterator(home))if(item.path().extension()==".inv" || item.path().extension()==".invoke"){
                if(!portable.empty())throw std::runtime_error("Several Invokes: choose one with --invoke PATH.invoke");
                portable=fs::absolute(item.path());
            }
            if(portable.empty()){
                portable=fs::absolute(home/"Mowsie.invoke");action="--create";
            }
        }
        if(!portable.empty())Relic::CheckInvokePath(portable,action=="--create");
        const auto root=portable.empty()?home:PortableSession(portable);
        const auto file=portable.empty()?home/"Invoke":portable;
        auto selected=SelectCrumb(file);
        if(!selected)return 0;
        if(!selected->Entropy)throw std::runtime_error("Crumb is not unlocked");
        const int result=AttachRelic(root,*selected->Entropy,[&](Session& session){
            Interface app(listen,bind,std::move(selected->Entropy),portable);
            if(selected->Entropy)OPENSSL_cleanse(selected->Entropy->data(),selected->Entropy->size());
            app.RequestedFPS=FrameRate;
            app.Run(session);
        });
        if(selected->Entropy)OPENSSL_cleanse(selected->Entropy->data(),selected->Entropy->size());
        return result;
    }catch(const std::exception& error){
        std::cerr<<"Mowsie: "<<error.what()<<'\n';return 1;
    }
}
