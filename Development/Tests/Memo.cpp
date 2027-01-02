#include "ObserverAPK/app/src/main/cpp/Session.hpp"
#include <chrono>
#include <filesystem>
#include <iostream>
#include <thread>
using namespace Relic;
using Phone::Require;
int main(int argc,char** argv) try{
    umask(0077);
    Require(argc==2 && std::filesystem::is_empty("."),"empty private fixture required");
    const std::string mode=argv[1], memo=mode=="blank"?"":std::string(49,'x')+"🔮";
    const auto dir=std::filesystem::absolute("Receiver.invoke");
    auto phone=std::make_unique<Phone::Session>(dir,"Recipient");
    Attune station;station.Custody.LoadCrumb(Crumb::Random());
    const auto a=*station.Custody.PublicArc(), b=Phone::Key(phone->Arc());
    station.Custody.RenameIdentity(a,"Station");station.Geometry.SetScribe(true);
    station.Conjure();station.OpenNetwork("127.0.0.1",42191);
    auto pump=[&](int ms){
        auto stop=std::chrono::steady_clock::now()+std::chrono::milliseconds(ms);
        do {station.PollNetwork({});station.Service(Prism::Clock::now(),{});phone->Poll();
            std::this_thread::sleep_for(std::chrono::milliseconds(4));}while(std::chrono::steady_clock::now()<stop);
    };
    phone->Connect("127.0.0.1",42191);pump(620);Require(phone->Online(),"offline");
    phone->Reserve(a,true);
    if(mode!="online")phone->Disconnect();
    auto field=station.Geometry.PrimeField(Core::Field::Amber("Day One","Notes",10000,a));
    station.RememberField(field);
    auto state=[&]{return std::get<Core::Singularity>(station.Geometry.FieldEvidence(field).Content);};
    Require(station.NeedsGluon(field,b),"missing invite");
    auto before=state().CanonicalBytes();
    for(std::string bad:{std::string(54,'x'),std::string("x\0y",3),std::string("\x80"),std::string("\xfc")}) {
        bool denied=false;try{station.Submit({field,a,b,5,bad});}catch(const std::invalid_argument&){denied=true;}
        Require(denied && state().CanonicalBytes()==before,"malformed acceptance");
    }
    Require(station.Submit({field,a,b,5,memo}).Progressed(),"memo issuance");
    auto snap=state();auto q=*snap.Latest(a);
    Require(Core::IsGluon(q)&&q.Wire().size()==256&&q.RoutedWire().size()==288,"shape");
    Require(snap.Balance(b)==0&&snap.Balance(a)==9995&&snap.Invitations.contains(q.Child),"reservation");
    Require(Core::Singularity::Decode(snap.Encode()).CanonicalBytes()==snap.CanonicalBytes(),"snapshot");
    auto decoded=Core::Packet::Decode(q.RoutedWire(),field);Require(decoded.Encode().size()==288,"wire");
    if(memo.empty())Require(std::all_of(q.Tail.begin()+1,q.Tail.end(),[](auto x){return x==0;}),"blank");
    else Require(Core::TextMatches(q.Tail,memo) && !Core::TextMatches(q.Tail,"changed"),"text");
    for(int i=0;i<3;i++){
        auto invalid=q;invalid.Tail[1]=i==0?'Y':i==1?0:0xff;invalid.Tail[2]='Z';
        bool denied=false;try{invalid.Verify();}catch(const Core::Fault&){denied=true;}Require(denied,"changed memo");
    }
    if(mode=="twice")Require(station.Submit({field,a,b,2,"Second · note"}).Progressed(),"second invite");
    if(mode=="rotated"||mode=="twice"){
        Covet next;next.LoadCrumb(Crumb::Random());
        Require(station.Submit({field,a,*next.PublicArc(),4,"not yours"}).Progressed(),"rotate");
    }
    if(mode!="online")phone->Foreground();
    pump(2550);
    auto total=mode=="twice"?7:5;
    Require(state().Balance(b)==total && !station.NeedsGluon(field,b),"acceptance");
    auto inspect=[&]{
        auto hist=phone->Tails(field,true);auto feed=phone->Feed(true);
        std::string suffix=memo.empty()?"":" · "+memo;
        Require(std::count(hist.begin(),hist.end(),"+5 Notes"+suffix)==1,"first memo not in receiver history once");
        Require(std::count(feed.begin(),feed.end(),"5 Notes"+suffix)==1,"first memo not in receiver feed once");
        if(mode=="twice")Require(std::count(hist.begin(),hist.end(),"+2 Notes · Second · note")==1,"second memo missing");
        Require(std::ranges::find(hist,"4 Notes · not yours")==hist.end(),"unrelated");
        Require(phone->MemoLimit(field,a)==54,"regular limit");
    };
    inspect();phone->Sync(field);pump(680);inspect();
    Require(station.Submit({field,a,b,3,std::string(54,'n')}).Progressed(),"full regular memo");
    pump(850);inspect();phone->Disconnect();phone.reset();
    phone=std::make_unique<Phone::Session>(dir,"");inspect();
    auto history=phone->Tails(field,true);
    Require(std::count(history.begin(),history.end(),"+3 Notes · "+std::string(54,'n'))==1,"regular history");
    std::cout<<mode<<": receipt, exact-once memo, admission, refresh, 54-byte followup and restart OK\n";
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
