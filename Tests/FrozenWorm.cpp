// Disposable profiles and loopback only. Never use a configured network.
#include "Relic/Inlay/Attune/Attune.hpp"
#include <algorithm>
#include <iostream>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

namespace {
using namespace Relic;
namespace fs=std::filesystem;
void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
struct Folder {
    fs::path path;
    Folder(){
        auto pattern=(fs::temp_directory_path()/"mowsie-frozen-XXXXXX").string();
        check(::mkdtemp(pattern.data()),"private folder");path=pattern;
    }
    ~Folder(){std::error_code error;fs::remove_all(path,error);}
};
void load(Attune& node,const fs::path& path){
    node.Custody.LoadCrumb(Crumb::Unlock(path,"fixture"));
    node.OpenInvoke(path);
    node.Conjure();
}
WormMessage line(const Core::Key& from,char c){
    WormMessage msg;
    std::copy_n(from.begin(),8,msg.SenderPrefix.begin());
    msg.Payload.push_back(static_cast<Core::Byte>(c));return msg;
}
Origin local(Attune& node){
    node.OpenNetwork("127.0.0.1",0);
    sockaddr_in addr{};socklen_t n=sizeof(addr);
    check(!getsockname(node.Udp->Socket(),reinterpret_cast<sockaddr*>(&addr),&n),"loopback");
    return {"127.0.0.1",ntohs(addr.sin_port)};
}
}
int main()try{
    Folder tmp;
    const auto file=tmp.path/"Ice.inv";
    Crumb::Create(file,Crumb::Random(),"fixture");
    Attune peer;peer.Custody.LoadCrumb(Crumb::Random());
    const auto remote=*peer.Custody.PublicArc();
    const auto dest=local(peer);
    Core::Key arc{},field{};
    std::array<Core::Byte,Worm::Size> original{},later{};
    std::size_t tails=0;
    auto frozen=[&](const Attune& a){
        const auto& g=a.Geometry;
        check(g.HasWorm(arc)&&g.Blocked(arc)&&!g.FindWorm(arc),"frozen vs routable");
        check(g.NameFor(arc)&&*g.NameFor(arc)=="Ice","name missing");
        check(g.Tails().size()==tails&&g.MessagesFor(arc).has_value(),"lost history");
        auto rows=g.CurrentTails(arc,a.Custody.IdentityKeys());
        check(rows.size()==1&&std::get<WormMessage>(rows.front().Evidence).Payload==Core::Bytes{'A'},"head changed");
        check(g.HasField(field)&&g.Blocked(field)&&g.Balance(field,*a.Custody.PublicArc())==100,"blocked Field lost");
    };
    {
        Attune a;load(a,file);
        const auto own=*a.Custody.PublicArc();
        a.Custody.RenameIdentity(own,"Snow");
        field=a.Geometry.PrimeField(Core::Field::Amber("IceField","Snow",100,own));
        a.RememberField(field);a.SaveSingularity(field);
        auto invite=a.Custody.CreateWorm("Snow",remote,"Ice");
        const auto scale=invite.Packet;
        check(peer.Geometry.Accept(peer.Custody.OpenWorm(scale)),"invitation");
        arc=a.Geometry.CommitCreated(std::move(invite),remote,"Peer");
        auto msg=a.Geometry.Prepare(arc,line(own,'A'));
        check(peer.Geometry.Merge(msg.Packet),"initial merge");
        a.Geometry.Commit(arc,std::move(msg));
        original=a.Geometry.FindWorm(arc)->Wire();
        later=peer.Geometry.Prepare(arc,line(remote,'B')).Packet.Wire();
        tails=a.Geometry.Tails().size();
        a.Geometry.RememberScale(scale,true);
        local(a);
        check(a.SetFacetInterest(arc,Mode::Blocked,"Ice"),"block Worm");
        check(a.SetFacetInterest(field,Mode::Blocked,"IceField"),"block Field");
        const auto tx=a.Udp->TrafficTotals().Tx;
        a.Udp->Publish(Worm::Decode(original),dest);
        a.Udp->Dispatch(scale.Wire(),dest);
        a.Udp->Collect(arc,dest);
        check(a.Geometry.Invites(arc).empty()&&a.Udp->TrafficTotals().Tx==tx&&!peer.Udp->Receive(),"blocked traffic");
        check(Refract::Collect(later,a.Geometry,&a.Custody).Type==WormEvent::Kind::Blocked,"incoming head");
        check(!a.Geometry.Merge(Worm::Decode(later)),"merge while frozen");
        bool refused=false;
        try{(void)a.Geometry.Prepare(arc,line(own,'X'));}catch(const std::exception&){refused=true;}
        check(refused,"compose while blocked");
        frozen(a);
        a.ServiceInterests(Prism::Clock::now()+2*Prism::FacetLifetime);
        frozen(a);
        a.Flush();
    }
    {
        Attune a;load(a,file);frozen(a);
        check(a.SetFacetInterest(arc,Mode::Transient,"Ice"),"unblock");
        const auto* head=a.Geometry.FindWorm(arc);
        check(head&&head->Wire()==original,"restored head differs");
        local(a);
        a.Udp->Publish(*head,dest);
        auto packet=peer.Udp->Receive();
        check(packet&&std::ranges::equal(packet->first,original),"publication did not resume");
        check(a.Geometry.Merge(Worm::Decode(later))&&a.Geometry.MessagesFor(arc)->size()==2,"merge did not resume");
        check(a.SetFacetInterest(arc,Mode::Blocked,"Ice"),"reblock");
        a.Geometry.ExpireWorms(Hex::Wall::now()+2*Hex::WormLifetime);
        check(!a.Geometry.HasWorm(arc)&&!a.Geometry.MessagesFor(arc),"natural expiry");
    }
    std::cout<<"PASS frozen Worm: quiet, read-only, sweep, restart, exact head, resume and expiry\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
