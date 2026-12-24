// A saved Merit preference must outlive session alignment, but not create a Worm.
#include "Relic/Inlay/Attune/Attune.hpp"
#include <array>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <unistd.h>

namespace {
using namespace Relic;
namespace fs=std::filesystem;
void check(bool ok,const char* what){if(!ok)throw std::runtime_error(what);}
struct Workspace {
    fs::path home;
    Workspace(){
        auto pattern=(fs::temp_directory_path()/"mowsie-merit-XXXXXX").string();
        check(::mkdtemp(pattern.data()),"private test directory");home=pattern;
    }
    ~Workspace(){std::error_code ignored;fs::remove_all(home,ignored);}
};
void roundTrip(bool portable){
    Workspace tmp;
    const auto file=tmp.home/(portable?"Demo.inv":"Invoke");
    const auto fields=portable?fs::path{}:tmp.home/"Fields";
    const auto pass=portable?"fixture":"";
    Crumb::Create(file,Crumb::Random(),pass);
    auto load=[&](Attune& a){
        a.Custody.LoadCrumb(Crumb::Unlock(file,pass));
        if(portable)a.OpenInvoke(file);
        a.Conjure();
    };
    constexpr std::array modes{Mode::Retained,Mode::Blocked,Mode::Transient};
    constexpr std::array names{"PinnedRoom","FrozenRoom","FreeRoom"};
    std::array<Core::Key,3> arcs;
    {
        Attune a(fields);load(a);
        const auto own=*a.Custody.PublicArc();
        for(std::size_t i=0;i<arcs.size();++i){
            auto invitation=a.Custody.CreateWorm("Demo",own,names[i]);
            arcs[i]=a.Geometry.CommitCreated(std::move(invitation),own,"Demo");
            check(a.SetFacetInterest(arcs[i],modes[i],names[i]),"save preference");
        }
        a.Flush();
    }
    Attune b(fields);load(b);
    for(std::size_t i=0;i<arcs.size();++i){
        const auto& g=b.Geometry;
        check(g.HasWorm(arcs[i]),"lost private Scale");
        check(g.State(arcs[i])==modes[i],names[i]);
        check(g.Classification(arcs[i])==FacetKind::Worm,"changed Worm type");
        check((g.FindWorm(arcs[i])!=nullptr)==(modes[i]!=Mode::Blocked),"head visibility");
    }
    std::cout<<(portable?"Portable":"Legacy")<<": all three Worm preferences restored\n";
}
}
int main()try{
    roundTrip(true);roundTrip(false);
    return 0;
}catch(const std::exception& e){std::cerr<<"Merit mismatch: "<<e.what()<<'\n';return 1;}
