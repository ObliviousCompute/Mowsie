#include "APK-Observer/app/src/main/cpp/Session.hpp"
#include <arpa/inet.h>
#include <iostream>
#include <thread>
#include <unistd.h>

using namespace Phone;
namespace {
void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
template<class F> void refuse(F f){
    try{f();}catch(const std::exception&){return;}
    throw std::runtime_error("unauthorized operation");
}
struct Temp {
    std::filesystem::path root;
    Temp(){
        auto name=(std::filesystem::temp_directory_path()/"facet-flow-XXXXXX").string();
        check(mkdtemp(name.data()),"temp");root=name;
    }
    ~Temp(){std::error_code ec;std::filesystem::remove_all(root,ec);}
};
Row row(const Session& phone,const std::string& arc){
    for(auto r:phone.Rows())if(r.Arc==arc)return r;
    return {};
}
}
int main()try{
    Temp temp;
    const std::string sample(64,'a');
    const auto locator="Worm:Workshop:"+sample;
    const auto arc=Key(sample);
    check(Public(locator)==locator && !DecodeShared("Scale:Workshop:"+sample),"public reference");
    check(!DecodeShared("Worm:Workshop:"+std::string(64,'0')),"empty Arc");
    for(auto kind:{SharedKind::Mowsie,SharedKind::Field,SharedKind::Worm}){
        const auto object=FacetReference(arc,"0123456789abcdef",kind);
        check(object && object->Wire.size()==51,"compact size");
        Core::TailData bytes{};
        bytes[0]=Core::FacetMarker;
        std::copy(object->Wire.begin(),object->Wire.end(),bytes.begin()+1);
        const auto decoded=DecodeEvidenceReference(Core::FacetPayload(bytes));
        check(decoded && EncodeShared(*decoded)==EncodeShared(*object),"wire round trip");
        bytes[1]='4';refuse([&]{Core::FacetPayload(bytes);});
    }
    Attune test;
    test.Custody.LoadCrumb(Crumb::Random());
    test.Conjure();
    test.OpenNetwork("127.0.0.1",0);
    sockaddr_in local{};socklen_t length=sizeof(local);
    Attune capture;
    capture.OpenNetwork("127.0.0.1",0);
    const int listener=capture.Udp->Socket();
    check(getsockname(listener,reinterpret_cast<sockaddr*>(&local),&length)==0,"bind");
    const auto endpoint=Origin::Pack({"127.0.0.1",ntohs(local.sin_port)});
    const auto peer=Key(std::string(64,'b'));
    check(endpoint && test.PinStockScribe(peer,{"Peer",{*endpoint},true}),"peer");
    auto pulls=[&](){
        std::array<Core::Byte,512> buffer{};
        bool found=false;
        for(ssize_t n;(n=recv(listener,buffer.data(),buffer.size(),MSG_DONTWAIT))>0;)
            if(n==32 && std::equal(arc.begin(),arc.end(),buffer.begin()))found=true;
        return found;
    };
    const auto ref=*DecodeShared(locator);
    check(test.Follow(ref) && !test.Geometry.Pinned(arc) && !test.Geometry.HasWorm(arc),"neutral");
    check(pulls(),"interest not projected");
    auto now=Prism::Clock::now();
    test.Geometry.Sweep(now+Prism::FacetLifetime-std::chrono::seconds(1));
    check(test.Geometry.Contains(arc),"expired too early");
    test.Geometry.Sweep(now+Prism::FacetLifetime);
    test.Contact(peer);
    check(!test.Geometry.Contains(arc) && !pulls(),"expiry");
    auto profile=temp.root/"Merit.invoke";
    { Session p(profile,"Public");p.Follow(locator); }
    { Session p(profile,"");check(row(p,sample).ModeName=="Align","transient restart");p.Merit(arc,"Pin"); }
    { Session p(profile,"");check(row(p,sample).ModeName=="Pin","pinned restart");p.Merit(arc,"Block"); }
    { Session p(profile,"");check(row(p,sample).ModeName=="Block","blocked restart");refuse([&]{p.Follow(locator);}); }
    std::cout<<"PASS: codec, interest, expiry, transient/pin/block restart"<<std::endl;

    Attune relay;
    relay.Custody.LoadCrumb(Crumb::Random());
    relay.Custody.RenameIdentity(*relay.Custody.PublicArc(),"Local");
    relay.Geometry.SetScribe(true);relay.Conjure();relay.OpenNetwork("127.0.0.1",0);
    sockaddr_in addr{};socklen_t size=sizeof(addr);
    check(getsockname(relay.Udp->Socket(),reinterpret_cast<sockaddr*>(&addr),&size)==0,"loopback");
    Session a(temp.root/"A.invoke","Alice"),b(temp.root/"B.invoke","Bob");
    for(auto* p:{&a,&b})p->Connect("127.0.0.1",ntohs(addr.sin_port));
    auto wait=[&](auto ready,const char* why){
        for(int i=0;i<400;++i){
            relay.PollNetwork({});relay.Service(Prism::Clock::now(),{});a.Poll();b.Poll();
            if(ready())return;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        throw std::runtime_error(why);
    };
    wait([&]{return a.Online() && b.Online();},"heartbeat");
    const auto to=Key(b.Arc());
    a.Follow(b.Rows().front().Share);b.Follow(a.Rows().front().Share);
    const auto field=a.Field("Fair","Stars",500);
    wait([&]{return relay.Geometry.HasField(Key(field));},"Genesis");
    b.Follow("Field:Fair:"+field);
    wait([&]{return row(b,field).Held=="0";},"sync");
    const auto shared=a.Worm("Shared"),secret=a.Worm("Secret");
    a.Scale(Key(shared),to);
    wait([&]{return row(b,shared).Kind=="Worm";},"Scale");
    const auto worm="Worm:Secret:"+secret;
    int sent=0;
    for(const auto& message:{a.Rows().front().Share,std::string("Field:Fair:")+field,worm}){
        a.Note(Key(shared),message);
        wait([&]{
            const auto tails=b.Tails(Key(shared),true);
            return tails.size()>=4 && tails.back()=="Facet" && tails[tails.size()-2]==message;
        },"Worm attachment");
        a.Send(Key(field),to,5,message);sent+=5;
        wait([&]{
            auto tails=b.Tails(Key(field),true);
            return row(b,field).Held==std::to_string(sent) &&
                std::ranges::find(tails,"Quark:"+message)!=tails.end();
        },"Quark attachment");
    }
    check(row(a,field).Held=="485" && row(b,secret).Kind.empty(),"receipt auto-follow or balance");
    std::cout<<"PASS: three attachment types via both channels; balances 485 + 15"<<std::endl;
    a.Note(Key(secret),"before");
    b.Follow(worm);
    check(row(b,secret).Info=="Locator" && b.Tails(Key(secret)).empty(),"private data visible");
    refuse([&]{b.Note(Key(secret),"no");});refuse([&]{b.Scale(Key(secret),Key(a.Arc()));});
    b.Merit(Key(secret),"Pin");
    a.Scale(Key(secret),to);
    wait([&]{return row(b,secret).Info.empty() && row(b,secret).Kind=="Worm";},"unlock");
    a.Note(Key(secret),"after");
    wait([&]{
        const auto tails=b.Tails(Key(secret));
        return std::ranges::find(tails,"after")!=tails.end();
    },"unlocked note");
    std::cout<<"PASS: public locator locked until matching Scale"<<std::endl;
    const int cusp=std::stoi(row(a,field).Continuum);
    refuse([&]{a.Purge(Key(field),cusp+1);});
    a.Purge(Key(field),cusp);
    check(row(a,field).Continuum=="pending","pending request");
    refuse([&]{a.Sync(Key(field));});refuse([&]{a.Purge(Key(field),cusp);});
    wait([&]{return row(a,field).Continuum=="10";},"replacement");
    check(row(a,field).Held=="485","Purge changed balance");
    std::cout<<"PASS: Purge "<<cusp<<" -> 10, balance unchanged"<<std::endl;
    return 0;
}catch(const std::exception& ex){std::cerr<<ex.what()<<'\n';return 1;}
