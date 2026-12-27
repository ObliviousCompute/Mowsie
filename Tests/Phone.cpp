#include <arpa/inet.h>
#include <thread>
#include "APK-Observer/app/src/main/cpp/Session.hpp"
#include <iostream>
#include <unistd.h>
namespace fs=std::filesystem;
void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
template<class F> void reject(F fn){
    try {fn();} catch(const std::exception&){return;}
    throw std::runtime_error("invalid input accepted");
}
struct Temp {
    fs::path root;
    Temp(){
        auto pattern=(fs::temp_directory_path()/"relic-phone-XXXXXX").string();
        check(::mkdtemp(pattern.data()),"temp");root=pattern;
    }
    ~Temp(){std::error_code ec;fs::remove_all(root,ec);}
};
int main(int argc,char** argv)try {
    using namespace Phone;
    if(argc==2){
        auto ref=DecodeShared(argv[1]);
        check(bool(ref),"desktop rejected QR");
        std::cout<<EncodeShared(*ref)<<'\n';return 0;
    }
    Temp temp;
    {
        const auto base=temp.root/"Prism";
        auto profile=Profiles::Open(base,"Original");
        const auto first=profile->Arc();
        const auto field=profile->Field("Bench","Stars",17);
        const auto worm=profile->Worm("Sketch");
        profile->Note(Key(worm),"test");
        auto mode=[&](const std::string& id){
            for(const auto& r:profile->Rows())if(r.Arc==id)return r.ModeName;
            return std::string{};
        };
        reject([&]{profile->Merit(Key(first),"Block");});
        for(const auto& id:{worm,field}){
            profile->Merit(Key(id),"Pin");check(mode(id)=="Pin","pin");
            profile->Merit(Key(id),"Align");check(mode(id)=="Align","release");
            profile->Merit(Key(id),"Block");check(mode(id)=="Block","block");
        }
        reject([&]{profile->Note(Key(worm),"blocked");});
        check(profile->Feed().empty(),"blocked feed");
        Phrase original;
        profile->Reveal(original);
        check(Inspect(original.text)==first,"Crumb round trip");
        reject([&]{Inspect("not twelve words");});
        reject([&]{Inspect(original.text+" extra");});
        Phrase other{Crumb::Words(Crumb::Random())};
        const auto second=Inspect(other.text);
        const auto fresh=temp.root/"FirstRecovery";
        auto blank=Profiles::Open(fresh,"");
        check(!blank,"unexpected profile");
        Profiles::Recover(blank,fresh,other.text,second);
        blank.reset();
        blank=Profiles::Open(fresh,"");
        check(blank->Arc()==second,"first recovery restart");
        reject([&]{Profiles::Recover(profile,base,other.text,first);});
        check(profile->Arc()==first && !fs::exists(base/"Active"),"preview changed identity");
        Profiles::Recover(profile,base,original.text,first);
        check(profile->Rows().size()==3,"same Prism reset");
        Profiles::Recover(profile,base,other.text,second);
        check(profile->Rows().size()==1 && profile->Arc()==second,"profile separation");
        profile->Rename("Other");
        profile.reset();
        profile=Profiles::Open(base,"");
        check(profile->Arc()==second && profile->Rows().front().Name=="Other","active profile restart");
        Profiles::Recover(profile,base,original.text,first);
        check(profile->Arc()==first && profile->Rows().size()==3,"original lost");
        check(mode(worm)=="Block" && mode(field)=="Block","blocked Facets restart");
        for(const auto& id:{worm,field})profile->Merit(Key(id),"Align");
        check(profile->Tails(Key(worm))==std::vector<std::string>{"test"},"blocked note lost");
        bool retained=false;
        for(const auto& row:profile->Rows())if(row.Arc==field && row.Held=="17")retained=true;
        check(retained,"blocked Field lost");
        Profiles::Recover(profile,base,other.text,second);
        check(profile->Rows().front().Name=="Other","second overwritten");
        Profiles::Recover(profile,base,original.text,first);
        profile.reset();
        profile=Profiles::Open(base,"");
        check(profile->Arc()==first && profile->Rows().front().Name=="Original","first overwritten");
        std::cout<<"Phone: Field/Worm pin, release, block, restart, Crumbs preview, switch and return passed\\n";
    }
    {
        Session test(temp.root/"Composition.invoke","Composition");
        const std::string sixteen="🔮🔮🔮🔮";
        test.Rename(sixteen);
        reject([&]{test.Rename(sixteen+"a");});
        reject([&]{test.Worm(sixteen+"a");});
        reject([&]{test.Field("Test",sixteen+"a",6);});
        const auto local=Key(test.Worm(sixteen));
        const std::string exact=std::string(508,'x')+"🔮";
        test.Note(local,exact);
        reject([&]{test.Note(local,exact+"a");});
        check(test.Tails(local)==std::vector<std::string>{exact},"512 byte text changed");
        const auto own=test.Rows().front().Share;
        test.Note(local,own);
        auto typed=test.Tails(local,true);
        check(typed.size()>=2 && typed.back()=="Facet" && typed[typed.size()-2]==own,"typed Mowsie");
        const auto publicField="Field:Test:"+test.Field("Test",sixteen,6);
        test.Note(local,publicField);
        auto feed=test.Feed(true);
        check(feed.size()>=4 && feed.back()=="Facet" && feed[feed.size()-2]==publicField,"typed feed");
        test.Note(local,"See "+publicField);
        check(test.Tails(local,true).back().empty(),"prose became a Facet");
        const auto peer="Mowsie:Friend:"+std::string(64,'f');
        test.Follow(peer);
        test.Merit(Key(std::string(64,'f')),"Block");
        reject([&]{test.Note(local,peer);});
        std::cout<<"Phone: UTF-8 limits, Facet type, plain text and block checks passed\n";
    }
    const auto file=temp.root/"Test.invoke";
    const std::string key(64,'a'),zero(64,'0');
    const auto friendText="Mowsie:Fox:"+key, other="Field:Garden:"+std::string(64,'b');
    for(const auto& invalid:{"Mowsie::"+key,"Field:Bad:Name:"+key,"Field:👋👋👋👋a:"+key,
        "Mowsie:Control\n:"+key,"Scale:X:"+key,"Worm:X:"+key,"Mowsie:X:"+zero,
        "Mowsie:X:"+key.substr(1),"Mowsie:X:"+key+"f","Mowsie:X:"+std::string(64,'g')})
        check(Public(invalid).empty(),"invalid QR");
    check(Public("  Mowsie:Fox:"+std::string(64,'A')+"\n")==friendText,"normalization");
    check(Public("Field:👋👋👋👋:"+key)=="Field:👋👋👋👋:"+key,"16 bytes");
    std::string self,worm,field;
    {
        Session session(file,"OzTest");
        self=session.Rows().front().Share;
        check(Public(self)==self && self.starts_with("Mowsie:OzTest:"),"own QR");
        reject([&]{session.Follow(self);});
        session.Follow(friendText);
        reject([&]{session.Rename("bad:name");});
        session.Rename("Edge");
        check(session.Rows()[0].Share=="Mowsie:Edge:"+session.Rows()[0].Arc,"rename");
        self=session.Rows()[0].Share;
        session.Merit(Key(key),"Align");
        session.Merit(Key(key),"Block");
        reject([&]{session.Follow("Field:Impostor:"+key);});
        session.Follow(other);
        worm=session.Worm("Notebook");
        session.Note(Key(worm),"one 🌱");
        reject([&]{session.Field("Water","Drops",4294967296LL);});
        field=session.Field("Wood","Nickels",1000);
        reject([&]{session.Note(Key(field),"not a Worm");});
        reject([&]{session.Send(Key(field),Key(key),10,"offline");});
        reject([&]{session.Scale(Key(worm),Key(key));});
        check(!session.Online(),"offline by default");
        reject([&]{Session overwrite(file,"Else");});
    }
    {
        Session session(file,"");
        auto rows=session.Rows();
        check(rows.size()==5 && rows[0].Share==self,"restart identity and roster");
        std::size_t seen=0;
        for(auto& r:rows){
            if(r.Arc==field){check(r.Share=="Field:Wood:"+field && r.Info.ends_with("1000 total"),"Field");++seen;}
            if(r.Share==other){check(r.Info.empty(),"fake balance");++seen;}
            if(r.Share==friendText){check(r.ModeName=="Block","block");++seen;}
            if(r.Arc==worm){check(r.Share.empty(),"shared private worm");++seen;}
        }
        session.Merit(Key(key),"Pin");
        auto feed=session.Feed();
        check(feed.size()>=3 && feed[0]==worm && feed[1]==rows.front().Arc && feed[2]=="one 🌱","feed");
        check(seen==4,"missing row");
        check(session.Tails(Key(worm))==std::vector<std::string>{"one 🌱"},"Worm tail persistence");
    }
    {
        Attune scribe;
        scribe.Custody.LoadCrumb(Crumb::Random());
        const auto scribeKey=*scribe.Custody.PublicArc();
        scribe.Custody.RenameIdentity(scribeKey,"Bench");
        scribe.Geometry.SetScribe(true);
        scribe.Conjure();
        scribe.OpenNetwork("127.0.0.1",0);
        sockaddr_in bound{};socklen_t len=sizeof(bound);
        check(::getsockname(scribe.Udp->Socket(),reinterpret_cast<sockaddr*>(&bound),&len)==0,"local socket");
        Session phone(temp.root/"Sender.invoke","Sender");
        const auto port=ntohs(bound.sin_port);
        phone.Connect("127.0.0.1",port);
        auto until=[&](auto ready,const char* reason){
            for(int i=0;i<160;++i){
                scribe.PollNetwork({});scribe.Service(Prism::Clock::now(),{});
                phone.Poll();
                if(ready())return;
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            throw std::runtime_error(reason);
        };
        until([&]{return phone.Online();},"loopback heartbeat");
        phone.Merit(scribeKey,"Pin");
        const auto trial=Key(phone.Field("Fair","Nickels",500));
        until([&]{return scribe.Geometry.HasField(trial);},"Scribe did not receive Genesis");
        check(scribe.Geometry.Describe(trial).Mass==500,"Genesis mass");
        Session otherPhone(temp.root/"Receiver.invoke","Receiver");
        auto receiverRef=otherPhone.Rows().front();
        auto senderRef=phone.Rows().front();
        otherPhone.Connect("127.0.0.1",port);
        auto both=[&](auto ready,const char* reason){
            until([&]{otherPhone.Poll();return ready();},reason);
        };
        both([&]{return otherPhone.Online();},"receiver heartbeat");
        otherPhone.Merit(scribeKey,"Pin");
        phone.Follow(receiverRef.Share);otherPhone.Follow(senderRef.Share);
        const auto to=Key(receiverRef.Arc);
        const auto localWorm=phone.Worm("Workshop");
        phone.Scale(Key(localWorm),to);
        both([&]{ for(const auto& r:otherPhone.Rows())if(r.Arc==localWorm && r.Kind=="Worm")return true;return false; },
            "Scale not received");
        phone.Note(Key(localWorm),"hello");
        both([&]{ auto tails=otherPhone.Tails(Key(localWorm));return !tails.empty() && tails.back()=="hello";},
            "Worm Tail not received");
        std::cout<<"Loopback: Scale + Worm Tail received by second phone adapter\n";
        const auto id=Core::Hex(trial);
        const auto share="Field:Fair:"+id;
        phone.Note(Key(localWorm),share);
        both([&]{
            const auto tails=otherPhone.Tails(Key(localWorm),true);
            return tails.size()>=2 && tails.back()=="Facet" && tails[tails.size()-2]==share;
        },"typed Field Facet not received");
        for(const auto& row:otherPhone.Rows())check(row.Arc!=id,"received reference auto-followed");
        std::cout<<"Loopback: Field Facet received inside Worm without auto-follow\n";
        otherPhone.Follow("Field:Fair:"+id);
        const auto holds=[&](const Session& client,const std::string& units){
            for(const auto& row:client.Rows())if(row.Arc==id)return row.Held==units;
            return false;
        };
        both([&]{return holds(otherPhone,"0");},"Field not synchronized");
        reject([&]{phone.Send(trial,to,25,std::string(55,'a'));});
        check(holds(phone,"500"),"failed input changed funds");
        phone.Send(trial,to,25,"Lunch");
        both([&]{return holds(otherPhone,"25");},"recipient did not receive 25");
        check(holds(phone,"475"),"wrong sender balance");
        const auto received=otherPhone.Tails(trial);
        check(std::ranges::any_of(received,[](auto& line){return line.find("Lunch")!=line.npos;}),"missing Quark text");
        std::cout<<"Loopback: Field sync, 475 + 25, and memo at recipient verified\n";
        otherPhone.Disconnect();
        phone.Disconnect();check(!phone.Online(),"disconnect");
        std::cout<<"Loopback: Scribe heartbeat, pin, Genesis received with mass 500, disconnect passed\n";
    }
    std::cout<<"Phone: QR, public/private separation, Field, Follow, Worm, Tail and restart passed\n";
    return 0;
}catch(const std::exception& ex){std::cerr<<ex.what()<<"\n";return 1;}
