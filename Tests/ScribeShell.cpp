#include "APK-Observer/app/src/main/cpp/Session.hpp"
#include <iostream>
#include <arpa/inet.h>
#include <unistd.h>
using namespace Relic;
using namespace std::chrono_literals;
namespace {
void expect(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
template<class F>void reject(F f){
    try{f();}catch(const std::exception&){return;}
    throw std::runtime_error("unexpectedly accepted");
}
Core::Key key(Core::Byte id){Core::Key arc{};arc[0]=id;return arc;}
struct Fixture {
    std::filesystem::path dir;
    Fixture(){
        auto tmp=(std::filesystem::temp_directory_path()/"shell-test-XXXXXX").string();
        expect(::mkdtemp(tmp.data()),"fixture");dir=tmp;
    }
    ~Fixture(){std::error_code ec;std::filesystem::remove_all(dir,ec);}
};
const auto one=key(1),two=key(2),three=key(3);
const Origin a{"127.0.0.1",32001},b{"127.0.0.1",32002},c{"127.0.0.1",32003};
void rotation(){
    Attune app;
    auto& p=app.Geometry;
    const auto t=Prism::Clock::now();
    expect(p.ShellCapacity()==5 && p.Shell().empty(),"default");
    app.SetShellCapacity(1);
    p.ReceiveHeartbeat({one,"One",10},a,t);
    expect(!p.Reserved(one) && !p.Pinned(one) && p.Shell().front().Arc==one,"automatic arrival");
    app.SetReservation(one,true);
    expect(p.Reserved(one) && p.Selected(one),"reserve pins");
    app.SetReservation(one,false);
    expect(p.Selected(one) && !p.Reserved(one) && p.Shell().front().Arc==one,"only candidate comes back");
    p.ReceiveHeartbeat({two,"Two",51},b,t);
    expect(p.Shell().front().Arc==two && p.Morph()==std::vector<Origin>{b},"better automatic supersedes pin");
    app.SetReservation(one,true);
    expect(p.Morph()==std::vector<Origin>{a},"reservation priority");
    reject([&]{app.SetReservation(two,true);});
    expect(!p.Pinned(two),"failed move did not pin");
    app.SetShellCapacity(2);
    app.SetReservation(two,true);
    reject([&]{app.SetShellCapacity(1);});
    app.SetFacetInterest(two,Mode::Transient,"Two");
    expect(!p.Reserved(two) && !p.Pinned(two) && p.Shell().size()==2,"unpin clears reservation");
    p.ReceiveHeartbeat({one,"One",25},c,t+1s);
    expect(p.Shell().size()==2 && p.Shell()[0].Route==c && p.Morph().size()==2,"two Origins one seat");
    const auto later=t+Prism::Reachability+2s;
    const auto seats=p.Shell(later);
    expect(seats.size()==1 && !seats[0].Live && seats[0].Route==c,"only reserved last route survives");
    p.Sweep(later);
    expect(p.Morph()==std::vector<Origin>{c},"dormant projection");
    app.SetFacetInterest(one,Mode::Blocked,"One");
    expect(!p.Reserved(one) && p.Morph().empty(),"block");
    reject([&]{app.SetReservation(one,true);});
    p.Sweep(t+Prism::FacetLifetime+5s);
    expect(p.Contains(one) && p.Blocked(one) && !p.Contains(two),"block outlives transient");
    p.ReceiveHeartbeat({three,"",std::nullopt},a);
    reject([&]{app.SetReservation(three,true);});
    reject([&]{app.SetShellCapacity(11);});
}
void leases(){
    Attune app;
    auto& p=app.Geometry;
    const auto t=Prism::Clock::now();
    p.ReceiveHeartbeat({one,"One",30},a,t);
    p.ReceiveHeartbeat({two,"Two",40},b,t);
    const auto near=t+Prism::Reachability-1s;
    expect(p.Renew(a,near) && p.Renew(c,near),"accepted sources");
    const auto after=t+Prism::Reachability+1s;
    p.Sweep(after);
    expect(p.HasHeartbeat(one,a,after) && p.Shell(after).size()==1,"data lease extended");
    expect(!p.HasHeartbeat(two,b,after) && !p.HasHeartbeat(one,c,after),"IP alone cannot renew");
    p.Renew(b,after);
    expect(!p.HasHeartbeat(two,b,after),"no fabricated heartbeat");
    expect(p.Shell(near+Prism::Reachability).empty(),"silence expires exactly");
    p.SetOriginCapacity(1);
    const auto changed=near+Prism::Reachability+1s;
    p.Sweep(changed);
    p.ReceiveHeartbeat({one,"One",30},c,changed);
    app.SetReservation(one,true);
    expect(p.Shell(changed+Prism::Reachability).front().Route==c,"replace obsolete saved port");
}
void dormantRoute(){
    Fixture tmp;
    Attune sink;
    sink.OpenNetwork("127.0.0.1",0);
    sockaddr_in bound{};socklen_t len=sizeof(bound);
    const int fd=sink.Udp->Socket();
    expect(::getsockname(fd,reinterpret_cast<sockaddr*>(&bound),&len)==0,"sink");
    const auto stock="[Scribes]\nScribe:Quiet:"+Core::Hex(one)+":127.0.0.1:"+std::to_string(ntohs(bound.sin_port))+"\n";
    Phone::Session phone(tmp.dir/"Send.invoke","Sender",nullptr,stock);
    Phone::Session recipient(tmp.dir/"To.invoke","Receiver");
    const auto to=recipient.Rows().front();
    phone.Follow(to.Share);
    const auto field=Phone::Key(phone.Field("Fair","Nickels",500));
    phone.ConnectPinned();
    expect(phone.Link()=="remembered" && !phone.Online(),"no response expected");
    phone.Send(field,Phone::Key(to.Arc),25,"Saved route");
    // Do not service this socket: it must never reply to the sender.
    std::array<Core::Byte,4096> packet{};
    int payments=0;
    for(;;){
        const auto n=::recv(fd,packet.data(),packet.size(),MSG_DONTWAIT);
        if(n<=0)break;
        if(Focus::Classify(std::span(packet).first(static_cast<std::size_t>(n)))==Focus::Kind::Quark)++payments;
    }
    expect(payments==1 && !phone.Online(),"exactly one projection without heartbeat");
    phone.Reserve(one,false);
    expect(phone.Link()=="seeking","no route after dormant release");
    reject([&]{phone.Send(field,Phone::Key(to.Arc),25,"No route");});
    phone.Disconnect();
}
void persistence(){
    Fixture tmp;
    const auto path=tmp.dir/"Test.invoke";
    const auto hex=Core::Hex(one);
    const auto stock="[Scribes]\nScribe:One:"+hex+":"+a.Text()+"\n";
    {
        Phone::Session phone(path,"Fresh",nullptr,stock);
        expect(phone.Shell()==std::vector<std::string>{"5",hex,"reserved"},"stock reserved");
        expect(phone.Link().empty(),"no automatic networking");
        phone.ResizeShell(7);phone.Reserve(one,false);
    }
    {
        Attune desktop;
        desktop.Custody.LoadCrumb(Crumb::Unlock(path,""));desktop.OpenInvoke(path);desktop.Conjure();
        auto& p=desktop.Geometry;
        expect(p.ShellCapacity()==7 && p.Selected(one) && p.Shell().empty(),"released pin after restart");
        expect(p.Morph().empty(),"unreserved dormant not a personal route");
        p.ReceiveHeartbeat({one,"One",35},c);
        desktop.SetReservation(one,true);
    }
    {
        Phone::Session phone(path,"",nullptr,stock);
        expect(phone.Shell()==std::vector<std::string>{"7",hex,"reserved"},"desktop to phone");
        phone.ConnectPinned();
        expect(phone.Link()=="remembered" && !phone.Online(),"saved is not live");
        phone.Disconnect();
        phone.Merit(one,"Block");
    }
    {
        Phone::Session phone(path,"",nullptr,stock);
        expect(phone.Shell()==std::vector<std::string>{"7"},"blocked removed");
        reject([&]{phone.Reserve(one,true);});
        reject([&]{phone.ConnectPinned();});
    }
    Attune upgraded;
    upgraded.ParseProfile(stock+"Scribe:Two:"+Core::Hex(two)+":"+b.Text()+"\n[Interests]\nBlocked Scribe "+hex+" 1\n");
    expect(upgraded.Geometry.Blocked(one) && !upgraded.Geometry.Reserved(one) && upgraded.Geometry.Reserved(two),
        "old profiles honor blocks before migrating pins");
}
}
int main()try{
    rotation();leases();persistence();dormantRoute();
    std::cout<<"Shell, leases, merit, migration and both profile readers passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
