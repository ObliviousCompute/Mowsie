#include "Observer/Interface/Interface.hpp"
#include "Observer/Session/Session.hpp"
#include "Relic/Inlay/Attune/Attune.hpp"
#include "Relic/Inlay/Covet/Covet.hpp"
#include "Observer/Crumb/Crumb.hpp"
#include <openssl/crypto.h>
#include <sstream>

namespace Mowsie {


    Interface::Interface(std::optional<std::uint16_t> listen,std::string bind,
                 std::optional<Relic::Crumb::Entropy> soulcrum)
        :Relic::Attune(ConfigFile().parent_path()/"Fields") {
        Load(Settings);
        Geometry.SetScribe(Settings.Scribe);
        ApplyComputePolicy(Settings,Geometry,WireFocus);
        Listen=listen.value_or(Settings.Port);
        Bind=std::move(bind);
        CpuTrace.assign(80,0.0); // genuine CPU samples replace idle readings


        const char* seed=std::getenv("MOWSIE_INVOKE");
        const std::filesystem::path invoke=seed?seed:"Invoke";
        if(!soulcrum)throw std::runtime_error("Crumb is not unlocked");
        {
            Custody.LoadCrumb(*soulcrum);
            OPENSSL_cleanse(soulcrum->data(),soulcrum->size());
            Custody.RenameIdentity(*Custody.PublicArc(),Settings.MowsieName);
            OpenNetwork(Bind,Listen);
            AttachMatrixMonitor();
            Udp->Limit(Settings.RelayBytesPerSecond);

            Conjure(invoke);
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
        }
    }


    void Interface::SmoothMeters(Clock::time_point now){
        const double dt=LastMeter==Clock::time_point::min()?0:std::chrono::duration<double>(now-LastMeter).count();
        LastMeter=now;
        const double weight=1-std::exp(-std::max(0.0,dt)/0.32);
        const auto approach=[&](double& value,double target){value+=(target-value)*weight;if(std::abs(value-target)<0.001)value=target;};
        const auto smooth=[&](Meter& meter,double rx,double tx){approach(meter.Rx,rx);approach(meter.Tx,tx);};
        const double rx=static_cast<double>(TotalRates.Rx),tx=static_cast<double>(TotalRates.Tx);
        smooth(DisplayedRates,rx,tx);
        approach(CpuLoad,CpuTarget);
        approach(ScribeLoad,ScribeTarget);
        const double scale=std::max(1.0,tx>0?tx:rx);
        // A shared, slowly releasing peak makes ordinary heartbeat traffic visible.
        const double release=std::exp(-std::max(0.0,dt)/5.0);
        HeaderScale=std::max({1024.0,rx,tx,HeaderScale*release});
        TotalMeter={DisplayedRates.Rx/(HeaderScale*1.15),DisplayedRates.Tx/(HeaderScale*1.15)};
        const auto link=[&](Meter& meter,Bandwidth rate){smooth(meter,std::min(1.0,static_cast<double>(rate.Rx)/scale),std::min(1.0,static_cast<double>(rate.Tx)/scale));};
        link(OriginMeter,OriginRates);
        for(const auto& [key,rate]:ScribeRates)ScribeMeters.try_emplace(key);
        for(auto& [key,meter]:ScribeMeters){const auto it=ScribeRates.find(key);link(meter,it==ScribeRates.end()?Bandwidth{}:it->second);}
        std::erase_if(ScribeMeters,[&](const auto& item){return !ScribeRates.contains(item.first)&&item.second.Rx==0&&item.second.Tx==0;});
    }

    void Interface::AttachMatrixMonitor(){
        if(!Udp)return;
        ScribeRates.clear();OriginRates={};TotalRates={};LastSample=Clock::now();
        ScribeLoad=ScribeTarget=Geometry.Saturation();
        Udp->Sample();Udp->Drain();Udp->Monitor(TraceOpen);
    }

    void Interface::BeforeExpiry(){
        ExpiringSelection.reset();
        ExpiringCount=Geometry.WormCount();
        if(PortalActiveWorm>0 && PortalActiveWorm<=static_cast<int>(Geometry.WormCount()))
            ExpiringSelection=Geometry.Records()[static_cast<std::size_t>(PortalActiveWorm-1)].Address;
    }
    void Interface::AfterExpiry(){
        if(Geometry.WormCount()==ExpiringCount || !ExpiringSelection)return;
        auto roster=Geometry.Records();
        const auto it=std::find_if(roster.begin(),roster.end(),[&](const auto& item){return item.Address==*ExpiringSelection;});
        PortalActiveWorm=it==roster.end()?-1:static_cast<int>(it-roster.begin())+1;
        if(PortalActiveWorm<0){PortalWormTitle.clear();PortalWormPicking=false;PortalText.clear();PortalTextCursor=0;PortalComposeObject.reset();}
        SeedWormWindow();
    }
    void Interface::ExpireMemory(){BeforeExpiry();Relic::Attune::ExpireMemory();AfterExpiry();}
    void Interface::Tick(Clock::time_point now) {
        if(Udp){
            Udp->Monitor(TraceOpen);
            for(const auto& event:Udp->Drain())MatrixAppend(std::string(event.Action)+" "+std::string(Relic::Refract::Label(event.Type))+" "+std::to_string(event.Size)+" B  "+event.Endpoint.Text());
        }
        const bool sample=LastSample==Clock::time_point::min()||now-LastSample>=100ms;
        if(Udp && sample && LastSample!=Clock::time_point::min()){
            const double elapsed=std::chrono::duration<double>(now-LastSample).count();
            const auto rate=[&](const Relic::Refract::LinkTraffic& t){
                return Bandwidth{static_cast<std::size_t>(static_cast<double>(t.RxBytes)/elapsed),
                                 static_cast<std::size_t>(static_cast<double>(t.TxBytes)/elapsed)};
            };
            const auto traffic=Udp->Sample();
            ScribeRates.clear();for(const auto& [key,t]:traffic.Scribes)ScribeRates[key]=rate(t);
            if(LastRank==Clock::time_point::min())LastRank=now;
            for(const auto& [key,t]:traffic.Scribes)RankAccum[key]+=t.RxBytes;
            if(now-LastRank>=10s){ScribeRank=std::move(RankAccum);RankAccum.clear();LastRank=now;}
            OriginRates=rate(traffic.Other);TotalRates=rate(traffic.Total);
        }
        {
            if(Udp && TraceOpen && (LastTraceReport==Clock::time_point::min() || now-LastTraceReport>=5s)){
                LastTraceReport=now;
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
            if(LastChunkReport==Clock::time_point::min() || now-LastChunkReport>=1s) {
                if(LimitedChunks && TraceOpen)
                    MatrixAppend("RX BUCKET FULL  ignored="+std::to_string(LimitedChunks)+" fragments");
                LimitedChunks=0;
                LastChunkReport=now;
            }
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
            constexpr std::size_t traceCapacity=1024;
            if(CpuTrace.size()>traceCapacity)CpuTrace.pop_back();
        }
    }

    void Interface::Note(std::string message) {
        if(Tab==2)return;
        Message=std::move(message);MessageUntil=Clock::now()+4s;
    }


    void Interface::Exit() {
        const auto arc=Custody.PublicArc();
        TitleScreen=OpenTitle(ConfigFile().parent_path(),arc?Hex(*arc):std::string{});ClickTargets.clear();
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
        view.BeforeExpiry=[this]{BeforeExpiry();};
        view.AfterExpiry=[this]{AfterExpiry();};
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
                    if(PortalCollection==1 && PortalActiveWorm>0 &&
                       PortalActiveWorm<=static_cast<int>(Geometry.WormCount()) &&
                       Geometry.Records()[static_cast<std::size_t>(PortalActiveWorm-1)].Address==event.Address)
                        SeedWormWindow();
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
        while(Running&&!Session::Stopping()) {
            const bool wasAttached=session.Attached();
            session.Update();
            if(wasAttached&&!session.Attached()){TitleScreen.reset();Pending.clear();TerminalPaste=PasteOverflow=false;}
            const auto now=Clock::now();
            Tick(now);
            Relic::Attune::Service(now,events);
            RefreshFieldRows();
            if(session.Attached() && !TerminalOutput::Drain())session.Detach();
            if(session.Attached() && !TerminalOutput::Busy()){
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
            const int result=poll(descriptors,3,Pending.size()==1&&Pending[0]==27?35:FrameMillis);
            if(result<0){if(errno==EINTR)continue;throw std::runtime_error(std::strerror(errno));}
            if(descriptors[0].revents&(POLLHUP|POLLERR|POLLNVAL))DetachRequested=true;
            if(descriptors[0].revents&POLLIN){
                char data[2048];const auto got=read(STDIN_FILENO,data,sizeof(data));
                if(got>0)ProcessInput(std::string_view(data,static_cast<std::size_t>(got)));
            }
            if(TitleScreen)FinishTitle(TickTitle(*TitleScreen));
            if(!TerminalPaste&&Pending.size()==1&&Pending[0]==27&&Clock::now()-PartialEscapeSince>60ms){Pending.clear();Key("esc");}
            if(DetachRequested){session.Detach();DetachRequested=false;TitleScreen.reset();Pending.clear();TerminalPaste=PasteOverflow=false;}
            if(descriptors[1].revents&POLLIN)Relic::Attune::PollNetwork(events);
        }
        Save(Settings);
        Flush();
    }

} // namespace Mowsie

// Observer entry point: platform startup and dispatch into the interface modules.
using namespace Mowsie;
int main(int argc,char** argv) {
    try {
        std::optional<std::uint16_t> listen;
        std::string bind="0.0.0.0";
        int FrameRate=30;
        for(int i=1;i<argc;++i) {
            const std::string arg=argv[i];
            if(arg=="--listen"&&i+1<argc) {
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
                    "  Mowsie --help         Show this help\n"
                    "  ./Mowsie.sh           Run from a source or portable directory\n\n"
                    "Advanced options: --fps 10|30|60, --listen PORT, --bind IPv4\n"
                    "Defaults: 30 fps, bind 0.0.0.0, saved UDP port or 42424.\n";
                return 0;
            }else throw std::runtime_error("unknown option: "+arg);
        }
        const auto root=ConfigFile().parent_path();
        auto selected=SelectCrumb(root);
        if(!selected)return 0;
        if(!selected->Entropy)throw std::runtime_error("Crumb is not unlocked");
        const int result=AttachRelic(root,*selected->Entropy,[&](Session& session){
            Interface app(listen,bind,std::move(selected->Entropy));
            if(selected->Entropy)OPENSSL_cleanse(selected->Entropy->data(),selected->Entropy->size());
            app.FrameMillis=1000/FrameRate;
            app.Run(session);
        });
        if(selected->Entropy)OPENSSL_cleanse(selected->Entropy->data(),selected->Entropy->size());
        return result;
    }catch(const std::exception& error){
        std::cerr<<"Mowsie: "<<error.what()<<'\n';return 1;
    }
}
