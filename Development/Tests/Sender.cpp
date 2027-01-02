#include "ObserverAPK/app/src/main/cpp/Session.hpp"
#include <iostream>
using namespace Relic;
using Phone::Require;
int main() try {
    umask(0077);Require(std::filesystem::is_empty("."),"requires isolated workspace");
    Attune hub;hub.Custody.LoadCrumb(Crumb::Random());const auto id=*hub.Custody.PublicArc();
    hub.Custody.RenameIdentity(id,"Station");hub.Geometry.SetScribe(true);
    hub.OpenNetwork("192.0.2.1",42424);hub.Conjure();
    auto key=Core::Hex(id);
    const auto file=std::filesystem::absolute("S.invoke");
    std::string defaults="[Scribes]\nScribe:Station:"+key+":192.0.2.1:42424\n[Shell]\nSlots:3\nReserved:"+key+"\n";
    auto app=std::make_unique<Phone::Session>(file,"Sample",nullptr,defaults);
    app->Connect("192.0.2.1",42424);
    for(int i=0;i<12;i++){app->Poll();hub.PollNetwork({});hub.Service(Prism::Clock::now(),{});}
    app->RequireRoute();
    auto field=Phone::Key(app->Field("Day One","Notes",1000));Covet next;next.LoadCrumb(Crumb::Random());
    auto peer=*next.PublicArc();app->Follow("Mowsie:Friend:"+Core::Hex(peer));
    Require(app->MemoLimit(field,peer)==53,"wrong first cap");
    const auto body=std::string(49,'a')+"🔮";
    bool refused=false;try{app->Send(field,peer,5,body+"x");}catch(const std::invalid_argument&){refused=true;}
    Require(refused,"over capacity accepted");
    app->Send(field,peer,5,body);
    auto check=[&]{
        auto hist=app->Tails(field,true),feed=app->Feed(true);
        Require(std::count(hist.begin(),hist.end(),"−5 Notes · "+body)==1,"sender history");
        Require(std::count(feed.begin(),feed.end(),"5 Notes · "+body)==1,"sender feed");
        for(auto& row:app->Rows())if(row.Arc==Core::Hex(field)){Require(row.Held=="995","incorrect debit");return;}
        throw std::runtime_error("missing Field");
    };
    check();app->Disconnect();app.reset();app=std::make_unique<Phone::Session>(file,"");check();
    std::cout<<"Android Session: 54 refused before signing, 53 incl emoji sent once, signed feed and persisted balance OK\n";
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
