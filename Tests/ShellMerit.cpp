#include "Relic/Inlay/Attune/Attune.hpp"
#include <iostream>
#include <unistd.h>
using namespace Relic;
namespace {
void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
struct Fixture {
    std::filesystem::path dir;
    Fixture(){
        auto tmp=(std::filesystem::temp_directory_path()/"shell-merit-XXXXXX").string();
        check(::mkdtemp(tmp.data()),"fixture");dir=tmp;
    }
    ~Fixture(){std::error_code ec;std::filesystem::remove_all(dir,ec);}
};
}
int main()try{
    Fixture f;
    const auto file=f.dir/"Desktop.invoke";
    Crumb::Create(file,Crumb::Random(),std::nullopt);
    Core::Key first{};first[0]=1;
    const Origin peer{"127.0.0.1",30101};
    const auto open=[&](Attune& a){
        a.Custody.LoadCrumb(Crumb::Unlock(file,""));a.OpenInvoke(file);a.Conjure();
    };
    {
        Attune a;open(a);
        auto& p=a.Geometry;
        a.SetShellCapacity(6);
        p.UseOriginsForShell();
        p.SetOriginCapacity(19);
        check(p.ShellCapacity()==19,"Origins must control desktop");
        p.SetScribe(true);
        p.ReceiveHeartbeat({first,"One",50},peer);
        a.SetShellInterest(first,Mode::Retained);
        check(p.Reserved(first) && p.Selected(first),"shell pin");
        a.SetShellInterest(first,Mode::Blocked);
        check(!p.Reserved(first) && p.Selected(first) && !p.Blocked(first),"Prism pin unchanged");
        check(p.Shell().empty() && p.Morph().empty() && p.Morph(Prism::Projection::Presence).empty(),"no Shell projection");
        p.ReceiveHeartbeat({first,"One",49},peer);
        check(p.Shell().empty(),"heartbeat must not undo exclusion");
    }
    {
        Attune a;open(a);
        auto& p=a.Geometry;
        check(p.ShellCapacity()==6,"desktop overwrote phone capacity");
        check(p.ShellBlocked(first) && p.Selected(first) && !p.Blocked(first),"independent settings persisted");
        a.SetFacetInterest(first,Mode::Transient,"One");
        p.Sweep(Prism::Clock::now()+Prism::FacetLifetime);
        check(p.ShellBlocked(first) && !p.Pinned(first),"retain only exclusion");
        a.SetShellInterest(first,Mode::Transient);
        p.ReceiveHeartbeat({first,"One",50},peer);
        check(!p.ShellBlocked(first) && !p.Pinned(first) && p.Shell().size()==1,"automatic again");
        a.SetFacetInterest(first,Mode::Blocked,"One");
        check(p.Shell().empty(),"Prism block wins");
    }
    std::cout<<"Desktop Origins and separate Shell Merit passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
