#include "Relic/Inlay/Attune/Attune.hpp"
#include "Relic/Inlay/Hex/Hex.hpp"
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <unistd.h>

namespace {
using namespace std::chrono_literals;
namespace h=Relic::Hex;
using Relic::Prism;
using Relic::Refract;
using Relic::Attune;

static_assert(h::BigBang==std::chrono::sys_days{std::chrono::year{2025}/11/21});
static_assert(h::FullEpoch==4294967296s);
static_assert(h::Epoch==65536s && h::WormLifetime==h::Epoch);
static_assert(h::EpochIndex(65535)==0 && h::EpochIndex(65536)==1 && h::EpochIndex(UINT32_MAX)==65535);
static_assert(h::Step<0> == h::Epoch);
static_assert(h::Step<1> == 6553600ms && h::Step<2> == 655360ms);
static_assert(Prism::FacetLifetime==655360ms && Prism::ScaleLifetime==655360ms);
static_assert(Prism::Reachability==65536ms && Prism::Discovery==65536ms);
static_assert(Refract::RefreshMin==6553600us && Refract::RefreshMax==65536ms);
static_assert(Attune::DirectoryWindow==655360us && Attune::SnapshotWindow==6553600us);
static_assert(Relic::Focus::AssemblyLifetime==655360us);
static_assert(h::Step<6> == 65536us && h::Step<7> == 6553600ns);
static_assert(h::Step<8> == 655360ns && h::Step<9> == 65536ns);
static_assert(Refract::RelayWindow==655360us && Refract::RelayBucket==6553600ns);
static_assert(Refract::FrameGap==65536ns);
static_assert(Refract::BytesPerSecond(65536)==100000 && Refract::BytesPerSecond(0)==0);

void check(bool ok,const char* reason){if(!ok)throw std::runtime_error(reason);}
void outside(std::chrono::system_clock::time_point now){
    try{(void)h::TickAt(now);}catch(const Core::Fault&){return;}
    throw std::runtime_error("out-of-range tick accepted");
}
struct Disposable {
    std::filesystem::path dir;
    Disposable(){
        auto name=(std::filesystem::temp_directory_path()/"mowsie-time-XXXXXX").string();
        check(::mkdtemp(name.data())!=nullptr,"create test directory");dir=name;
    }
    ~Disposable(){std::error_code ignored;std::filesystem::remove_all(dir,ignored);}
};
}
int main()try{
    outside(h::BigBang-1ns);
    check(h::TickAt(h::BigBang)==0 && h::TickAt(h::BigBang+1s)==1,"wire origin");
    check(h::TickAt(h::BigBang+h::FullEpoch-1ns)==UINT32_MAX,"last second");
    outside(h::BigBang+h::FullEpoch);
    for(int i=0;i<128;++i){
        const auto wait=h::RandomStep(Refract::RefreshMin,Refract::RefreshMax);
        check(wait==6553600us || wait==65536ms,"arbitrary intermediate Worm deadline");
    }
    Disposable disk;
    const auto file=disk.dir/"Test.inv";
    const auto seed=Relic::Crumb::Random();
    Relic::Crumb::Create(file,seed,"timing test");
    Attune a;a.Custody.LoadCrumb(seed);a.OpenInvoke(file);a.Conjure();
    const auto start=Prism::Clock::now();
    const auto arc=Core::RandomKey();const Relic::Origin endpoint{"127.0.0.1",42424};
    auto pulse=[&](const char* name,auto now){
        a.Geometry.ReceiveHeartbeat({arc,name,std::uint8_t{33}},endpoint,now);
        a.Service(now,{});
    };
    const auto old=a.Custody.Preferences();
    pulse("First",start);
    pulse("Second",start+400ms);
    a.Service(start+655360us-1ns,{});
    check(a.Custody.Preferences()==old,"directory persisted too early");
    a.Service(start+655360us,{});
    check(a.Custody.Preferences().find("Scribe:Second:")!=std::string::npos,"new edit postponed first deadline");
    Attune b;b.Custody.LoadCrumb(Relic::Crumb::Unlock(file,"timing test"));b.OpenInvoke(file);b.Conjure();
    check(b.Geometry.NameFor(arc) && *b.Geometry.NameFor(arc)=="Second","directory not on disk");
    std::cout<<"UTC boundaries, decimal timing, relay units and non-sliding persistence passed\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
