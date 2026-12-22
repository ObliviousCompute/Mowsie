// External fixture and loopback peers. No production Demo hooks.
#include "Relic/Inlay/Attune/Attune.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <iostream>
#include <memory>
#include <thread>
#include <netinet/in.h>
#include <sys/socket.h>
namespace fs=std::filesystem;
using namespace Relic;
using namespace std::chrono_literals;
static void Need(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
static WormMessage Text(const Core::Key& sender,std::string_view text){
    WormMessage m;std::copy_n(sender.begin(),8,m.SenderPrefix.begin());
    m.Kind=WormKind::Text;m.Payload.assign(text.begin(),text.end());return m;
}
struct Peer {
    Attune R;
    std::string Name;
    bool Scribe;
    Peer(std::string name,bool scribe):Name(std::move(name)),Scribe(scribe){
        R.Custody.LoadCrumb(Crumb::Random());R.Custody.RenameIdentity(Key(),Name);
        R.Geometry.SetScribe(scribe);R.Geometry.SetOriginCapacity(32);
        R.OpenNetwork("127.0.0.1",0);R.Udp->Limit(500000);R.Conjure();
    }
    Core::Key Key() const{return *R.Custody.PublicArc();}
    Origin Endpoint() const {sockaddr_in a{};socklen_t n=sizeof(a);Need(getsockname(R.Udp->Socket(),reinterpret_cast<sockaddr*>(&a),&n)==0,"peer socket");return {"127.0.0.1",ntohs(a.sin_port)};}
};
int main(int argc,char** argv){try{
    if(argc!=3 && argc!=4)throw std::runtime_error("usage: DemoSeed EMPTY_CONFIG_DIRECTORY PORT [--seed-only|--verify]");
    const fs::path root=argv[1];const int port=std::stoi(argv[2]);
    Need(port>0 && port<=65535,"invalid port");const Origin target{"127.0.0.1",static_cast<std::uint16_t>(port)};
    Need(fs::is_directory(root)&&fs::is_empty(root),"Demo requires an empty directory");
    const auto home=root/"Observer";fs::create_directories(home);
    Attune local(home/"Fields");const auto entropy=Crumb::Random();local.Custody.LoadCrumb(entropy);
    const auto own=*local.Custody.PublicArc();local.Custody.RenameIdentity(own,"FishWhiskers");
    Crumb::Create(home/"Invoke",entropy,"");
    Need(Verse(home/"Dex.conf","mowsie_name \"FishWhiskers\"\norigins 32\nshards 4\nscribe 1\ndust 100\nrelayBytesPerSecond 500000\n"),"config write failed");
    local.Geometry.SetScribe(true);local.Geometry.SetOriginCapacity(32);local.Conjure();
    std::vector<std::unique_ptr<Peer>> peers;
    for(const auto* name:{"MrScuttlebuttons","QorksCrystal","MoonCrystal","GlassPrism"})peers.push_back(std::make_unique<Peer>(name,true));
    for(const auto* name:{"CheddarBob","Alice","CopperCat","QuietMouse"})peers.push_back(std::make_unique<Peer>(name,false));
    for(std::size_t i=0;i<peers.size();++i){auto& p=*peers[i];
        local.Geometry.ReceiveHeartbeat({p.Key(),p.Name,p.Scribe?std::optional<std::uint8_t>(static_cast<std::uint8_t>(15+i*19)):std::nullopt},p.Endpoint());
        if(i<3 || i==4)local.SetFacetInterest(p.Key(),Mode::Retained,p.Name);
        if(i==7)local.SetFacetInterest(p.Key(),Mode::Blocked,p.Name);
    }
    std::vector<Core::Key> fields;
    const std::array<std::pair<const char*,const char*>,8> names{{{"BobsDonuts","Sprinkles"},{"NerdDen","Cuckbucks"},{"Oblivion","Photons"},{"CopperMarket","Copper"},{"MoonGarden","Seeds"},{"StarForge","Sparks"},{"GlassHarbor","Pearls"},{"NineVoltLab","Volts"}}};
    for(std::size_t i=0;i<names.size();++i){
        const auto [name,salt]=names[i];auto arc=local.Geometry.PrimeField(Core::Field::Amber(name,salt,100000+static_cast<unsigned>(i)*25000,own));
        local.RememberField(arc);local.SetFieldSlots(arc,1+i%4);
        // Give the incoming-only feed genuine receipts as well as outgoing history.
        auto& peer=*peers[i%4];
        peer.R.Geometry.SetInterest(arc,Mode::Retained);
        const auto intake=[](Attune& target,const Core::Packet& packet){
            auto event=target.Geometry.CollectEconomic(target.WireFocus,packet.Encode());
            Need(event.EconomicOutcome.has_value(),"seed economic encounter failed");
            return *event.EconomicOutcome;
        };
        intake(peer.R,local.Geometry.FieldEvidence(arc));peer.R.RememberField(arc,false);
        const auto exchange=[&](Attune& from,Attune& to,Core::Outcome result){
            Need(result.Result==Core::Notice::Advanced||result.Result==Core::Notice::Collapsed,"seed transfer failed");
            for(const auto& packet:result.Outbox)if(const auto* q=std::get_if<Core::QuarkMessage>(&packet.Content);q&&from.Custody.OwnsKey(q->Receipt.Sender)){
                const auto accepted=intake(to,packet);
                for(const auto& response:accepted.Outbox)if(const auto* r=std::get_if<Core::QuarkMessage>(&response.Content);r&&to.Custody.OwnsKey(r->Receipt.Sender))intake(from,response);
            }
        };
        for(unsigned j=0;j<2;++j)exchange(local,peer.R,local.Submit({arc,own,peer.Key(),5000+j*1000,j?"Demo exchange 2":"",false}));
        for(unsigned j=0;j<2;++j)exchange(peer.R,local,peer.R.Submit({arc,peer.Key(),own,100+j*50,j?"Incoming demo gift":"",false}));
        local.SaveSingularity(arc);
        fields.push_back(arc);
    }
    std::vector<Core::Key> worms;
    for(std::size_t i=0;i<4;++i){auto& peer=*peers[i];const char* name=std::array{"DonutRoom","Nerd Den","Moon Talk","Workshop"}[i];
        auto invite=local.Custody.CreateWorm("FishWhiskers",peer.Key(),name);
        Need(peer.R.Geometry.Accept(peer.R.Custody.OpenWorm(invite.Packet)),"invitation failed");
        const auto arc=local.Geometry.CommitCreated(std::move(invite),peer.Key(),peer.Name);worms.push_back(arc);
        for(unsigned j=0;j<3;++j){auto a=local.Geometry.Prepare(arc,Text(own,std::array{"Hello from the demo!","How is your Prism?","See you soon."}[j]));Need(peer.R.Geometry.Merge(a.Packet),"seed message failed");local.Geometry.Commit(arc,std::move(a));
            auto b=peer.R.Geometry.Prepare(arc,Text(peer.Key(),std::array{"Hello FishWhiskers!","Everything is looking good.","Talk later!"}[j]));Need(local.Geometry.Merge(b.Packet),"seed reply failed");peer.R.Geometry.Commit(arc,std::move(b));}
    }
    // Include a real shared Facet near the newest Tails, not a synthetic UI row.
    WormMessage shared;
    const auto sender=peers[3]->Key();std::copy_n(sender.begin(),8,shared.SenderPrefix.begin());
    shared.Kind=WormKind::Facet;shared.Payload=FacetReference(peers[4]->Key(),peers[4]->Name)->Wire;
    auto object=peers[3]->R.Geometry.Prepare(worms[3],std::move(shared));
    Need(local.Geometry.Merge(object.Packet),"seed Facet failed");peers[3]->R.Geometry.Commit(worms[3],std::move(object));
    local.Flush();
    Attune restored(home/"Fields");restored.Custody.LoadCrumb(entropy);restored.Custody.RenameIdentity(own,"FishWhiskers");restored.Conjure();
    Need(restored.Geometry.FieldArcs().size()==8 && restored.Geometry.WormCount()==4 && restored.Geometry.Tails().size()>=40,"fixture restore failed");
    std::cout<<"Restored: "<<restored.Geometry.FieldArcs().size()<<" Fields, "<<restored.Geometry.WormCount()<<" Worms, "<<restored.Geometry.Tails().size()<<" Tails\n"<<std::flush;
    if(argc==4 && std::string_view(argv[3])=="--verify"){
        const auto field=fields.front();
        const auto blink=Origin::Pack({"192.0.2.17",54321});
        Need(blink && Focus::Classify(blink->Bytes)==Focus::Kind::Blink &&
             blink->Unpack().Port==54321 && Focus::Classify(std::span(blink->Bytes).first(4))==Focus::Kind::DiminishedArc,
             "Blink and lineage framing");
        bool rejected=false;
        try{restored.Submit({field,own,own,1,"",false});}
        catch(const Core::Fault& e){rejected=std::string_view(e.what())=="Choose another Mowsie to receive Salt";}
        Need(rejected,"own Salt transfer was not rejected before signing");
        const auto snapshot=restored.Geometry.FieldEvidence(field).Encode();
        const auto checkTails=[&](Attune& node){
            std::vector<unsigned> amounts;
            for(const auto& t:node.Geometry.CurrentTails(field,node.Custody.IdentityKeys())){
                Need(t.Arc==field,"unrelated Field Tail");
                if(const auto* q=std::get_if<Core::Quark>(&t.Evidence)){
                    if(q->Salt)amounts.push_back(q->Salt);
                }
            }
            Need(amounts==std::vector<unsigned>{5000,6000,100,150},"Field history lost or duplicated");
        };
        checkTails(restored);
        auto& other=peers.front()->R;
        auto invite=other.Custody.CreateWorm("Peer",own,"KillTest");
        const auto wire=invite.Packet.Wire();
        const auto killed=other.Geometry.CommitCreated(std::move(invite),own,"FishWhiskers");
        Need(Refract::Collect(wire,restored.Geometry,&restored.Custody).Type==WormEvent::Kind::Invited,"Scale not accepted");
        Need(restored.KillWorm(killed) && !restored.KillWorm(killed),"Kill must remove exactly once");
        Need(other.Geometry.HasWorm(killed),"other peer lost its Worm");
        const auto checkRemoval=[&](Attune& node){
            auto& prism=node.Geometry;
            Need(!prism.Blocked(killed) && !prism.Contains(killed) && !prism.HasWorm(killed) && !prism.FindWorm(killed),"residual Worm");
            Need(!prism.MessagesFor(killed) && prism.WormCount()==4,"Tail or collateral removal");
            Need(prism.FieldEvidence(field).Encode()==snapshot,"Singularity changed");
            checkTails(node);
        };
        checkRemoval(restored);
        Attune reopened(home/"Fields");
        reopened.Custody.LoadCrumb(entropy);
        reopened.Conjure();
        checkRemoval(reopened);
        // Drop the outgoing history but keep both later incoming transfers.
        const auto& history=reopened.Geometry.Tails();
        const auto firstIncoming=std::ranges::find_if(history,[&](const auto& t){
            const auto* q=std::get_if<Core::Quark>(&t.Evidence);
            return t.Arc==field && q && q->Salt==100;
        });
        Need(firstIncoming!=history.end(),"missing incoming fixture");
        reopened.Geometry.SetTailCapacity(static_cast<std::size_t>(history.end()-firstIncoming));
        std::vector<unsigned> mixed;
        for(const auto& t:reopened.Geometry.CurrentTails(field,reopened.Custody.IdentityKeys()))
            if(const auto* q=std::get_if<Core::Quark>(&t.Evidence);q && q->Salt)mixed.push_back(q->Salt);
        Need(mixed==std::vector<unsigned>{6000,100,150},"snapshot receipt appeared after retained transfers");
        reopened.Geometry.SetTailCapacity(2);
        Need(reopened.Geometry.Tails().size()==2,"Tail bound");
        return 0;
    }
    if(argc==4 && std::string_view(argv[3])=="--seed-only")return 0;
    Need(Verse(root/"ready","ready\n"),"ready write failed");
    // Independent peers use normal wire traffic. Field requests are serviced by production Mowsie.
    for(auto& peer:peers){peer->R.Geometry.ReceiveHeartbeat({own,"FishWhiskers",std::uint8_t{20}},target);peer->R.SetFacetInterest(own,Mode::Retained,"FishWhiskers");}
    auto next=Prism::Clock::now();unsigned tick=0;
    for(;;){
        for(auto& p:peers){p->R.PollNetwork({});p->R.Service(Prism::Clock::now(),{});}
        if(Prism::Clock::now()>=next){next=Prism::Clock::now()+1s;
            for(std::size_t i=0;i<peers.size();++i){auto& p=*peers[i];
                if(tick%(2+i)==0)p.R.Udp->Announce(target);
                if(i<4 && tick%(1+i)==0){const auto field=fields[(tick+i)%fields.size()];p.R.SetFacetInterest(field,Mode::Retained,"Demo Field");p.R.Udp->SendDirect(field,target);}
            }
            if(tick>5 && tick%9==0){const auto i=(tick/9)%worms.size();auto& p=*peers[i];auto update=p.R.Geometry.Prepare(worms[i],Text(p.Key(),"Live loopback message "+std::to_string(tick)));p.R.Udp->SendDirect(update.Packet.Wire(),target);p.R.Geometry.Commit(worms[i],std::move(update));}
            if(tick>10 && tick%7==0){const auto i=(tick/7)%fields.size();auto& p=*peers[i%4];const auto field=fields[i];
                if(p.R.Geometry.HasField(field) && p.R.Geometry.Balance(field,p.Key())>10){try{auto result=p.R.Submit({field,p.Key(),own,10,"Live loopback transfer",false});for(const auto& packet:result.Outbox)p.R.Udp->Obscure(packet,target,true,true);}catch(const std::exception& e){std::cerr<<"Peer transfer: "<<e.what()<<'\n';}}
            }
            ++tick;
        }
        std::this_thread::sleep_for(40ms);
    }
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
