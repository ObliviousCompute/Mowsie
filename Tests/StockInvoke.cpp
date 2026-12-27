#include "APK-Observer/app/src/main/cpp/Session.hpp"
#include <arpa/inet.h>
#include <iostream>
#include <thread>
#include <unistd.h>

namespace fs=std::filesystem;
using namespace Relic;
using Phone::Session;
namespace {
void check(bool ok,const char* reason){if(!ok)throw std::runtime_error(reason);}
template<class F> void reject(F fn){
    try{fn();}catch(const std::invalid_argument&){return;}
    throw std::runtime_error("invalid operation accepted");
}
struct Fixture {
    fs::path dir;
    Fixture(){
        auto tmp=(fs::temp_directory_path()/"stock-test-XXXXXX").string();
        check(::mkdtemp(tmp.data()),"temporary folder");dir=tmp;
    }
    ~Fixture(){std::error_code ec;fs::remove_all(dir,ec);}
};
Phone::Row row(const Session& s,const std::string& arc){
    for(auto item:s.Rows())if(item.Arc==arc)return item;
    throw std::runtime_error("missing Facet");
}
}
int main()try{
    Fixture t;
    const auto one=std::string(64,'a'),two=std::string(64,'b');
    const auto base=std::string("[Photons]\n1:2 3:4 5:6 7:8 9:10\n11:12 13:14 15:16 17:18 19:20\n")
        +"[Glass]\nAccent:#22CC88\n[Scribes]\nScribe:One:"+one+":127.0.0.1:20201\n";
    const auto more=base+"Scribe:Two:"+two+":127.0.0.1:20202\n";
    const auto file=t.dir/"Invoke";
    {std::ofstream out(file);out<<more;}
    const auto old=t.dir/"Old.invoke";
    std::string id,field,worm;
    {
        Session s(old,"Existing");
        id=s.Arc();field=s.Field("Fair","Units",500);worm=s.Worm("Notebook");
        s.Note(Phone::Key(worm),"saved draft");
        check(s.Accent().empty() && s.Offers().empty(),"legacy fixture");
    }
    {
        Session s(old,"",nullptr,base,"#EA2877");
        check(s.Arc()==id && s.Accent()=="#EA2877","legacy tint");
        check(s.Offers()==std::vector<std::string>{one,"One"},"one missing default");
        check(row(s,field).Held=="500" && s.Tails(Phone::Key(worm)).back()=="saved draft","legacy content");
        reject([&]{s.PinDefault(Phone::Key(two));});
        s.PinDefault(Phone::Key(one));
        check(s.Offers().empty() && row(s,one).Info=="Ready" && !s.Online(),"pin offline");
        s.Merit(Phone::Key(one),"Block");
        reject([&]{s.ConnectPinned();});
    }
    {
        Session s(old,"",nullptr,more,"#000001");
        check(s.Accent()=="#EA2877" && row(s,one).ModeName=="Block","saved user choices");
        check(s.Offers()==std::vector<std::string>{two,"Two"},"new Lantern offered once");
        reject([&]{s.PinDefault(Phone::Key(one));});
        s.PinDefault(Phone::Key(two));
        s.Merit(Phone::Key(two),"Align");
        reject([&]{s.ConnectPinned();});
        reject([&]{s.SaveAccent("#FF\n[Scribes]");});
        s.SaveAccent("#BEEFFE");
    }
    {
        Session s(old,"",nullptr,more);
        check(s.Offers().empty() && row(s,one).ModeName=="Block" && row(s,two).ModeName=="Align","no re-pin");
        check(s.Arc()==id && s.Accent()=="#BEEFFE" && row(s,field).Held=="500","profile persistence");
    }
    const auto fresh=t.dir/"Fresh.invoke";
    {
        Session s(fresh,"Fresh",nullptr,more);
        check(s.Offers().empty() && s.Accent()=="#22CC88","stock accent");
        for(const auto& arc:{one,two}){
            const auto f=row(s,arc);
            check(f.Kind=="Scribe" && f.ModeName=="Pin" && f.Info=="Ready","stock Scribe");
        }
        check(!s.Online(),"fresh phone offline");
        s.SaveAccent("#ADE123");
    }
    const auto desktop=t.dir/"Desktop.invoke";
    {
        auto open=[&](Attune& a,fs::path path){
            a.Custody.LoadCrumb(Crumb::Unlock(path,""));
            a.OpenInvoke(path);a.Conjure(file);
        };
        Attune a;open(a,fresh);
        check(a.GlassAccent=="#ADE123" && a.PhotonRows.starts_with("1:2 "),"desktop preserved phone");
        a.PhotonRows="2:1 3:4 5:6 7:8 9:10\n11:12 13:14 15:16 17:18 19:20\n";
        a.ComputeRows="origins 19\n";
        check(a.Recite(),"desktop save");
        Crumb::Create(desktop,Crumb::Random(),std::nullopt);
        Attune b;open(b,desktop);
        check(b.StockScribes().size()==2 && b.GlassAccent=="#22CC88","fresh desktop");
    }
    {
        Session s(fresh,"",nullptr,base);
        check(s.Accent()=="#ADE123","desktop preserved Glass");
        s.SaveAccent("#CC8811");
    }
    {
        Attune a;a.Custody.LoadCrumb(Crumb::Unlock(fresh,""));
        a.OpenInvoke(fresh);a.Conjure(file);
        check(a.PhotonRows.starts_with("2:1 ") && a.ComputeRows=="origins 19\n" &&
            a.GlassAccent=="#CC8811","phone preserved desktop");
    }
    // Only an explicitly opened, disposable loopback Scribe. No stock routes.
    Attune peer;
    peer.Custody.LoadCrumb(Crumb::Random());
    const auto key=*peer.Custody.PublicArc();
    peer.Custody.RenameIdentity(key,"Bench");
    peer.Geometry.SetScribe(true);peer.Conjure();peer.OpenNetwork("127.0.0.1",0);
    sockaddr_in addr{};socklen_t len=sizeof(addr);
    check(!::getsockname(peer.Udp->Socket(),reinterpret_cast<sockaddr*>(&addr),&len),"socket");
    const auto stock="[Scribes]\nScribe:Bench:"+Core::Hex(key)+":127.0.0.1:"+std::to_string(ntohs(addr.sin_port))+"\n";
    Session s(t.dir/"Connect.invoke","Phone",nullptr,stock);
    check(!s.Online(),"no automatic connection");
    s.ConnectPinned();
    for(int n=0;n<180 && !s.Online();++n){
        peer.PollNetwork({});peer.Service(Prism::Clock::now(),{});s.Poll();
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    check(s.Online(),"pinned route handshake");
    s.Disconnect();check(!s.Online(),"disconnect");
    std::cout<<"Shared Invoke: desktop/phone preservation, multiple routes, upgrade, opt-in and loopback passed\n";
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
