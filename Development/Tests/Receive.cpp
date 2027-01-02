#include "ObserverAPK/app/src/main/cpp/Session.hpp"
#include <chrono>
#include <iostream>
#include <thread>
using namespace Relic;
using Phone::Require;
int main(int argc,char**argv) try{
    umask(0077);Require(argc==2 && std::filesystem::is_empty("."),"isolated profile only");
    const std::string mode=argv[1];
    const bool live=mode=="online";
    const auto file=std::filesystem::absolute("recipient.invoke");
    auto phone=std::make_unique<Phone::Session>(file,"Friend");
    Attune station;station.Custody.LoadCrumb(Crumb::Random());
    const auto a=*station.Custody.PublicArc(),b=Phone::Key(phone->Arc());
    station.Custody.RenameIdentity(a,"Station");station.Geometry.SetScribe(true);
    station.Conjure();station.OpenNetwork("127.0.0.1",42191);
    auto pump=[&](int ms){
        auto stop=std::chrono::steady_clock::now()+std::chrono::milliseconds(ms);
        do{station.PollNetwork({});station.Service(Prism::Clock::now(),{});phone->Poll();
            std::this_thread::sleep_for(std::chrono::milliseconds(4));}while(std::chrono::steady_clock::now()<stop);
    };
    phone->Connect("127.0.0.1",42191);pump(620);Require(phone->Online(),"offline");
    phone->Reserve(a,true);if(!live)phone->Disconnect();
    auto field=station.Geometry.PrimeField(Core::Field::Amber("Day One","Notes",10000,a));
    station.RememberField(field);
    auto state=[&]{return std::get<Core::Singularity>(station.Geometry.FieldEvidence(field).Content);};
    Require(station.NeedsGluon(field,b),"not a first Gluon");
    Core::Key arc{};arc[0]=0xfd;arc[3]=':';arc[19]=0xfc;arc[29]=0xfe;
    const auto ref=FacetReference(arc,"Test:1234567🔮",live?SharedKind::Worm:mode=="late"?SharedKind::Mowsie:SharedKind::Field).value();
    std::string typed(1,static_cast<char>(Core::FacetMarker));typed.append(ref.Wire.begin(),ref.Wire.end());
    Require(typed.size()==52,"max name");
    Require(station.Submit({field,a,b,5,typed}).Progressed(),"first Facet refused");
    auto snap=state();auto q=*snap.Latest(a);
    Require(Core::IsGluon(q)&&q.Wire().size()==256&&q.RoutedWire().size()==288,"wire shape");
    Require(snap.Balance(b)==0&&snap.Balance(a)==9995&&snap.Invitations.contains(q.Child),"reservation");
    Require(Core::Singularity::Decode(snap.Encode()).CanonicalBytes()==snap.CanonicalBytes(),"snapshot");
    auto decoded=Core::Quark::Decode(q.Wire(),field);
    Require(decoded==q&&!Core::ExtractInlineText(q.Tail),"typed receipt");
    Require(DecodeEvidenceReference(Core::FacetPayload(decoded.Tail)).value().Wire==ref.Wire,"wire changed");
    Require(q.Tail.back()==16,"colon length");
    for(int pos:{2,3,4,24,53}){
        auto invalid=q;invalid.Tail[pos]^=1;
        bool denied=false;try{invalid.Verify();}catch(const Core::Fault&){denied=true;}Require(denied,"changed signed evidence");
    }
    if(mode=="rotated"){
        Covet next;next.LoadCrumb(Crumb::Random());
        Require(station.Submit({field,a,*next.PublicArc(),4,"another"}).Progressed(),"rotate");
    }
    if(!live)phone->Foreground();pump(2650);
    Require(state().Balance(b)==5&&!station.NeedsGluon(field,b),"acceptance");
    auto inspect=[&]{
        auto hist=phone->Tails(field,true);auto feed=phone->Feed(true);
        auto tag="Quark:"+EncodeShared(ref);
        Require(std::count(hist.begin(),hist.end(),"+5 Notes")==1 && std::count(hist.begin(),hist.end(),tag)==1,"history");
        Require(std::count(feed.begin(),feed.end(),"5 Notes")==1&& std::count(feed.begin(),feed.end(),tag)==1,"feed");
    };
    inspect();phone->Sync(field);pump(700);inspect();
    Require(station.Submit({field,a,b,2,"ok"}).Progressed(),"regular follow-up");
    pump(900);inspect();phone->Disconnect();phone.reset();phone=std::make_unique<Phone::Session>(file,"");inspect();
    Require(std::ranges::count(phone->Tails(field,true),"+2 Notes · ok")==1,"followup");
    std::cout<<mode<<": "<<SharedKindName(ref.Kind)<<" first Gluon, 16-byte name, sync, followup, restart OK\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
