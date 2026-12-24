#include "Relic/Inlay/Attune/Attune.hpp"
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <unistd.h>

namespace {
using namespace Relic;
namespace fs=std::filesystem;
void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
struct TestProfile {
    fs::path home;
    TestProfile(){
        std::string pattern=(fs::temp_directory_path()/"mowsie-names-XXXXXX").string();
        require(::mkdtemp(pattern.data())!=nullptr,"temporary profile");
        home=pattern;
        Crumb::Create(home/"Invoke",Crumb::Random(),"");
    }
    ~TestProfile(){std::error_code ec;fs::remove_all(home,ec);}
    void open(Attune& a)const{
        a.Custody.LoadCrumb(Crumb::Unlock(home/"Invoke",""));
        a.Conjure();
    }
};
}
int main()try{
    using namespace std::chrono_literals;
    const Origin origin{"192.0.2.41",42424},other{"192.0.2.42",42424};
    const auto t=Prism::Clock::now();
    Core::Key key{},second{};key[0]=31;second[0]=32;
    auto beat=[&](std::string name){return Heartbeat{key,name,std::uint8_t{0}};};
    TestProfile profile;
    {
        Attune a(profile.home/"Fields");profile.open(a);
        auto& p=a.Geometry;
        require(p.ReceiveHeartbeat(beat("Aux"),origin,t),"first observation");
        require(a.SetFacetInterest(key,Mode::Retained,"Aux"),"remember");
        a.Service(t+1s,{});
        auto bytes=beat("MrScuttleButtons").Wire();
        auto parsed=Heartbeat::Decode(bytes);
        require(bytes.size()==49 && parsed.has_value(),"unchanged Scribe wire");
        require(!p.ReceiveHeartbeat(*parsed,origin,t+2s),"same live endpoint");
        require(p.NameFor(key)&&*p.NameFor(key)=="MrScuttleButtons","immediate Prism rename");
        require(!p.ReceiveHeartbeat(*parsed,origin,t+3s),"repeat heartbeat");
        require(!beat("a:b").Valid(),"colon would invalidate Invoke");
        p.ReceiveHeartbeat({key,"",std::nullopt},other,t+4s);
        require(*p.NameFor(key)=="MrScuttleButtons","ordinary peer cannot blank a label");
        p.ReceiveHeartbeat(beat("NewOrigin"),other,t+5s);
        require(*p.NameFor(key)=="MrScuttleButtons","first packet at unknown Origin");
        a.Service(t+9s,{});
        const auto& text=a.Custody.Preferences();
        require(text.find("Scribe:MrScuttleButtons:"+Core::Hex(key)+":"+origin.Text())!=text.npos &&
                text.find("Scribe:Aux:")==text.npos,"automatic directory persistence");
    }
    {
        Attune b(profile.home/"Fields");profile.open(b);
        auto& p=b.Geometry;
        require(p.Selected(key) && p.NameFor(key) && *p.NameFor(key)=="MrScuttleButtons","reload pin and name");
        p.ReceiveHeartbeat({second,"MrScuttleButtons",std::uint8_t{10}},other,t);
        p.Sweep(t+Prism::FacetLifetime-1us);
        require(p.Contains(second),"no premature expiry");
        p.Sweep(t+Prism::FacetLifetime);
        require(p.Contains(key)&&!p.Contains(second),"retain only pinned Arc");
        p.SetInterest(key,Mode::Blocked,t+Prism::FacetLifetime);
        require(!p.ReceiveHeartbeat(beat("Blocked"),origin,t+Prism::FacetLifetime+1s) &&
                *p.NameFor(key)=="MrScuttleButtons","blocked heartbeat");
    }
    std::cout<<"Scribe rename, Invoke reload, identity isolation and expiry passed\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}

