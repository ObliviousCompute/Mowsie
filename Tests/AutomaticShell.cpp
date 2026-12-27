#include "APK-Observer/app/src/main/cpp/Session.hpp"
#include <iostream>
#include <unistd.h>
using namespace Relic;
namespace {
void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
Core::Key id(unsigned n){Core::Key k{};k.front()=static_cast<Core::Byte>(n);return k;}
Origin route(unsigned n){return {"127.0.0.1",static_cast<std::uint16_t>(33000+n)};}
struct Fixture{
    std::filesystem::path dir;
    Fixture(){
        auto tmp=(std::filesystem::temp_directory_path()/"auto-shell-XXXXXX").string();
        check(::mkdtemp(tmp.data()),"fixture");dir=tmp;
    }
    ~Fixture(){std::error_code ec;std::filesystem::remove_all(dir,ec);}
};
void automatic(){
    Fixture tmp;
    const auto path=tmp.dir/"Auto.invoke";
    Crumb::Create(path,Crumb::Random(),std::nullopt);
    {
        Attune a;
        a.Custody.LoadCrumb(Crumb::Unlock(path,""));a.OpenInvoke(path);a.Conjure();
        auto& p=a.Geometry;
        a.SetShellCapacity(7);
        const auto t=Prism::Clock::now();
        for(unsigned i=1;i<=7;++i){
            p.ReceiveHeartbeat({id(i),"Peer",static_cast<std::uint8_t>(25+i)},route(i),t);
            if(i<=3)a.SetReservation(id(i),true);
        }
        check(p.Shell().size()==7 && p.Morph().size()==7,"seven routes");
        const auto stale=t+Prism::Reachability;
        p.Sweep(stale);
        check(!p.Size(stale) && !p.HasHeartbeat(id(4),route(4),stale),"no live leases");
        const auto seats=p.Shell(stale);
        check(seats.size()==7 && p.Morph().size()==7,"three chosen + four silent transient routes");
        check(std::ranges::none_of(seats,[](const auto& s){return s.Live;}),"silence is not liveness");
        p.Sweep(t+Prism::FacetLifetime+Prism::Reachability);
        check(p.Shell().size()==7 && !p.Pinned(id(4)),"occupancy, not a pin");
        check(a.Recite(),"save");
    }
    {
        Attune a;
        a.Custody.LoadCrumb(Crumb::Unlock(path,""));a.OpenInvoke(path);a.Conjure();
        auto& p=a.Geometry;
        check(p.ShellCapacity()==7 && p.PinnedShards().size()==3 && p.Morph().size()==7 && !p.Size(),"restart");
        p.ReceiveHeartbeat({id(8),"New",8},route(8));
        check(p.Morph().size()==7 && p.Shell()[3].Arc==id(8),"live replaces silence");
        p.ReceiveHeartbeat({id(8),"New",8},route(18));
        check(p.Shell()[3].Route==route(18),"newest port");
        for(unsigned i=9;i<=12;++i)p.ReceiveHeartbeat({id(i),"Peer",50},route(i));
        check(p.Morph().size()==7 && std::ranges::none_of(p.Shell(),[](const auto& s){return s.Arc==id(8);}),"better load");
        a.SetShellInterest(id(1),Mode::Blocked);
        check(p.Pinned(id(1)) && !p.Blocked(id(1)) && p.Morph().size()==7,"exclude and refill");
        p.ReceiveHeartbeat({id(1),"One",50},route(1));
        check(std::ranges::none_of(p.Shell(),[](const auto& s){return s.Arc==id(1);}),"exclusion wins");
        a.SetShellCapacity(10);
        check(p.Shell().size()==7,"no resurrection of displaced silent peers");
        for(unsigned i=13;i<=15;++i)p.ReceiveHeartbeat({id(i),"Peer",45},route(i));
        check(p.Morph().size()==10,"ten seats");
        a.SetFacetInterest(id(15),Mode::Blocked,"Peer");
        check(p.Shell().size()==9 && p.Blocked(id(15)),"Prism block");
        a.SetShellCapacity(2);
        check(p.Morph().size()==2 && p.OriginCapacity()==10,"Origins independent");
    }
}
}
int main()try{
    automatic();
    std::cout<<"Automatic Shell: fallback, rotation, restart, exclusions, resizing passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
