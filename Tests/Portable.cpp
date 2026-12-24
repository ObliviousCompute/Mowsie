#include "Relic/Inlay/Attune/Attune.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <unistd.h>

namespace {
using namespace Relic;
namespace fs=std::filesystem;
void require(bool ok,const char* reason){if(!ok)throw std::runtime_error(reason);}
template<typename F>void reject(F f,const char* reason){
    try{f();}catch(const std::exception&){return;}
    throw std::runtime_error(reason);
}
struct Fixture {
    fs::path root;
    Fixture(){
        auto pattern=(fs::temp_directory_path()/"mowsie-invoke-XXXXXX").string();
        require(::mkdtemp(pattern.data())!=nullptr,"create private directory");root=pattern;
    }
    fs::path folder(std::string_view name)const{
        const auto path=root/name;
        fs::create_directory(path);fs::permissions(path,fs::perms::owner_all);return path;
    }
    ~Fixture(){std::error_code error;fs::remove_all(root,error);}
};
std::string readFile(const fs::path& file){
    std::ifstream input(file,std::ios::binary);require(bool(input),"read test file");
    return {std::istreambuf_iterator<char>(input),{}};
}
void load(Attune& agent,const fs::path& file,std::string_view password="test password"){
    agent.Custody.LoadCrumb(Crumb::Unlock(file,password));
    agent.OpenInvoke(file);
    agent.Conjure();
}
WormMessage message(const Core::Key& from,std::string_view body){
    WormMessage m;std::copy_n(from.begin(),8,m.SenderPrefix.begin());
    m.Kind=WormKind::Text;m.Payload.assign(body.begin(),body.end());return m;
}
void issue(Attune& agent,Attune& peer,const Core::Key& worm,std::string_view body){
    auto next=agent.Geometry.Prepare(worm,message(*agent.Custody.PublicArc(),body));
    require(peer.Geometry.Merge(next.Packet),"peer could not read message");
    agent.Geometry.Commit(worm,std::move(next));
}
}
int main()try{
    Fixture tmp;
    auto first=tmp.folder("first"),second=tmp.folder("second"),third=tmp.folder("third");
    const auto inv=first/"Lola.inv",stasis=first/"Lola.stasis";
    auto entropy=Crumb::Random();
    reject([&]{Crumb::Create(inv,entropy,"");},"blank portable password");
    CheckInvokePath(inv,true);
    Crumb::Create(inv,entropy,"test password");
    reject([&]{Crumb::Unlock(inv,"incorrect");},"bad password accepted");
    Attune peer;peer.Custody.LoadCrumb(Crumb::Random());
    const auto remote=*peer.Custody.PublicArc(),scribe=Core::RandomKey(),blocked=Core::RandomKey(),free=Core::RandomKey();
    Core::Key own{},field{},worm{};std::size_t tails=0;
    Core::Bytes evidence;
    const Origin origin{"127.0.0.1",42424};
    {
        Attune a;load(a,inv);own=*a.Custody.PublicArc();
        a.Custody.RenameIdentity(own,"Lola");
        a.ComputeRows="origins 73\nshards 3\nscribe 0\nmowsie_name \"Lola\"\n";
        a.PhotonRows="test-colour 4\n";
        require(a.SetFacetInterest(own,Mode::Retained,"Lola"),"self");
        require(a.Geometry.ReceiveHeartbeat({scribe,"MrScuttleButtons",std::uint8_t{17}},origin),"Scribe");
        require(a.SetFacetInterest(scribe,Mode::Retained,"MrScuttleButtons"),"pin");
        require(a.SetFacetInterest(blocked,Mode::Blocked,"BlockedPeer"),"block");
        require(a.SetFacetInterest(free,Mode::Transient,"Unpinned"),"unpin");
        require(a.SetFacetInterest(remote,Mode::Retained,"Watz"),"peer");
        field=a.Geometry.PrimeField(Core::Field::Amber("TestField","TestSalt",4321,own));
        a.RememberField(field);a.SetFieldSlots(field,2);a.SaveSingularity(field);
        evidence=a.Geometry.FieldEvidence(field).Encode();
        auto invite=a.Custody.CreateWorm("Lola",remote,"Dinner");
        require(peer.Geometry.Accept(peer.Custody.OpenWorm(invite.Packet)),"private invitation");
        worm=a.Geometry.CommitCreated(std::move(invite),remote,"Watz");
        issue(a,peer,worm,"Thanks for the tacos");
        a.Service(Prism::Clock::now(),{});
        require(fs::exists(stasis),"periodic Stasis write");
        const auto history=readFile(stasis);
        require(a.SetFacetInterest(blocked,Mode::Blocked,"BlockedAgain"),"update persistent label");
        require(readFile(stasis)==history,"label edit rewrote Stasis");
        a.Flush();tails=a.Geometry.Tails().size();require(tails>0,"missing local Tails");
    }
    require(!fs::exists(first/"Prism") && !fs::exists(first/"Fields") && !fs::exists(first/"Tails.bin") && !fs::exists(first/"Dex.conf"),"legacy file leakage");
    for(const auto& file:{inv,stasis}){
        require((fs::status(file).permissions()&(fs::perms::group_all|fs::perms::others_all))==fs::perms::none,"private permissions");
        const auto bytes=readFile(file);
        for(const auto* text:{"TestSalt","Thanks for the tacos","Dinner","[Roster]","test password","BlockedAgain"})
            require(bytes.find(text)==bytes.npos,"cleartext escaped");
        require(bytes.find(Crumb::Words(entropy))==bytes.npos,"Crumb words escaped");
    }
    const auto solo=second/"Renamed.inv",pair=third/"Lola.inv",side=third/"Lola.stasis";
    fs::copy_file(inv,solo);fs::copy_file(inv,pair);fs::copy_file(stasis,side);
    {
        Attune b;load(b,solo);
        require(b.Custody.PublicArc()==own && b.Custody.Name(own)=="Lola","Invoke-only identity");
        require(b.ComputeRows.find("origins 73")!=std::string::npos && b.PhotonRows=="test-colour 4\n","settings");
        auto& p=b.Geometry;
        require(p.Selected(scribe) && p.ScribeEndpoint(scribe)==origin,"remembered endpoint");
        require(p.Blocked(blocked) && p.NameFor(blocked) && *p.NameFor(blocked)=="BlockedAgain","blocked");
        require(p.Contains(free) && p.State(free)==Mode::Transient && p.Pinned(remote),"pinned and unpinned");
        require(p.Pinned(field) && p.Classification(field)==FacetKind::Field && b.WireFocus.Slots(field)==2,"typed Field and slots");
        require(!p.HasField(field) && !p.Resolved(field) && !p.FindWorm(worm) && p.Tails().empty(),"content leaked into Invoke");
        reject([&]{(void)p.Balance(field,own);},"invented a zero balance");
        require(p.HasWorm(worm) && p.State(worm)==Mode::Retained,"lost Worm credential or pin");
        issue(peer,b,worm,"Here's a fresh reply");
        const auto result=p.CollectEconomic(b.WireFocus,evidence);
        require(result.EconomicOutcome && p.HasField(field) && p.Balance(field,own)==4321,"cannot reacquire valid Field");
        b.RememberField(field,false);b.Flush();
    }
    {
        Crumb::ChangeSecret(pair,"test password","updated");
        reject([&]{Crumb::Unlock(pair,"test password");},"old password accepted");
        Attune a;load(a,pair,"updated");
        require(a.Geometry.HasField(field) && a.Geometry.Balance(field,own)==4321,"Field balance not restored");
        require(a.Geometry.FindWorm(worm) && a.Geometry.Tails().size()==tails,"Worm head or Tails missing");
        const auto messages=a.Geometry.MessagesFor(worm);
        require(messages && !messages->empty() && messages->back().Payload==message(own,"Thanks for the tacos").Payload,"restored message");
        require(a.KillWorm(worm),"remove private channel");a.Flush();
        Attune b;load(b,pair,"updated");require(!b.Geometry.HasWorm(worm) && !b.Geometry.FindWorm(worm),"deleted Worm returned");
    }
    const auto other=tmp.folder("another");
    Crumb::Create(other/"Lola.inv",entropy,"test password");
    {Attune a;load(a,other/"Lola.inv");a.Flush();}
    fs::copy_file(other/"Lola.stasis",side,fs::copy_options::overwrite_existing);
    auto failClosed=[&]{
        const auto old=readFile(pair),state=readFile(side);
        reject([&]{Attune a;load(a,pair,"updated");},"invalid pair accepted");
        require(old==readFile(pair) && state==readFile(side),"rejected files overwritten");
    };
    failClosed();
    Crumb::Create(other/"Other.inv",Crumb::Random(),"test password");
    {Attune a;load(a,other/"Other.inv");a.Flush();}
    fs::copy_file(other/"Other.stasis",side,fs::copy_options::overwrite_existing);failClosed();
    fs::copy_file(stasis,side,fs::copy_options::overwrite_existing);
    {std::fstream io(side,std::ios::binary|std::ios::out|std::ios::in);io.seekg(-1,std::ios::end);char c=0;io.get(c);io.seekp(-1,std::ios::end);io.put(static_cast<char>(c^1));}
    failClosed();
    fs::resize_file(side,12);failClosed();
    fs::remove(side);fs::create_symlink(stasis,side);
    reject([&]{CheckInvokePath(pair,false);},"sidecar symlink");
    const auto legacy=tmp.folder("legacy"),exported=tmp.folder("export")/"Copy.inv";
    Crumb::Create(legacy/"Invoke",entropy,"");
    {
        Attune a(legacy/"Fields");a.Custody.LoadCrumb(entropy);a.Custody.RenameIdentity(own,"OldProfile");a.Conjure();
        field=a.Geometry.PrimeField(Core::Field::Amber("LegacyField","LegacySalt",321,own));a.RememberField(field);
        auto invite=a.Custody.CreateWorm("OldProfile",remote,"Second");
        require(peer.Geometry.Accept(peer.Custody.OpenWorm(invite.Packet)),"legacy invitation");
        worm=a.Geometry.CommitCreated(std::move(invite),remote,"Watz");issue(a,peer,worm,"Old message");a.Flush();
    }
    std::map<fs::path,std::string> before;
    for(const auto& e:fs::recursive_directory_iterator(legacy))if(e.is_regular_file())before[e.path()]=readFile(e.path());
    {
        Attune a;a.Custody.LoadCrumb(Crumb::Unlock(legacy/"Invoke",""));
        a.ExportLegacy(legacy,exported,"test password");
        reject([&]{CheckInvokePath(exported,true);},"overwrite existing export");
    }
    for(const auto& [file,data]:before)require(readFile(file)==data,"export changed legacy data");
    {
        Attune a;load(a,exported);
        require(a.Custody.PublicArc()==own && a.Custody.Name(own)=="OldProfile","exported identity");
        require(a.Geometry.HasWorm(worm) && a.Geometry.FindWorm(worm) && !a.Geometry.Tails().empty(),"exported private history");
        require(a.Geometry.HasField(field) && a.Geometry.Balance(field,own)==321,"exported balance");
    }
    std::cout<<"Portable Invoke, paired Stasis, evidence recovery, rejection and legacy export passed\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
