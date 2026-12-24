#include "Relic/Inlay/Attune/Attune.hpp"
#include <fstream>
#include <iostream>
#include <unistd.h>

namespace {
using namespace Relic;
namespace fs=std::filesystem;
void check(bool value,const char* reason){if(!value)throw std::runtime_error(reason);}
struct Tmp{
    fs::path dir;
    Tmp(){auto name=(fs::temp_directory_path()/"continuum-XXXXXX").string();check(::mkdtemp(name.data()),"temp");dir=name;}
    ~Tmp(){std::error_code ignored;fs::remove_all(dir,ignored);}
};
void open(Attune& a,const fs::path& file){
    a.Custody.LoadCrumb(Crumb::Unlock(file,"fixture"));a.OpenInvoke(file);a.Conjure();
}
Core::Outcome intake(Attune& a,const Core::Bytes& bytes){
    auto event=a.Geometry.CollectEconomic(a.WireFocus,bytes);
    if(!event.EconomicOutcome)throw std::runtime_error("intake: "+event.Reason);
    return *event.EconomicOutcome;
}
void exchange(Attune& a,Attune& b,Core::Outcome sent){
    check(sent.Progressed(),"not admitted");
    for(const auto& packet:sent.Outbox)if(std::holds_alternative<Core::QuarkMessage>(packet.Content)){
        auto r=intake(b,packet.Encode());
        for(const auto& reply:r.Outbox)if(const auto* q=std::get_if<Core::QuarkMessage>(&reply.Content))
            if(b.Custody.OwnsKey(q->Receipt.Sender))intake(a,reply.Encode());
    }
}
void cannotSpend(Attune& a,const Core::Hash& field,const Core::Key& sender,const Core::Key& receiver){
    try{a.Submit({field,sender,receiver,1,"",false});}
    catch(const Core::Fault& e){if(e.Kind==Core::ErrorKind::Continuum)return;throw;}
    throw std::runtime_error("signed on stale Glyph");
}
}
int main()try{
    Tmp t;
    const auto file=t.dir/"Oz.invoke",glyph=t.dir/"Oz.glyph";
    Crumb::Create(file,Crumb::Random(),"fixture");
    Attune peer;peer.Custody.LoadCrumb(Crumb::Random());
    const auto other=*peer.Custody.PublicArc();
    Core::Hash field{},independent{};Core::Key own{};
    Core::Bytes before,latest;
    {
        Attune a;open(a,file);own=*a.Custody.PublicArc();
        field=a.Geometry.PrimeField(Core::Field::Amber("A","A",5000,own));a.RememberField(field);
        independent=a.Geometry.PrimeField(Core::Field::Amber("B","B",9000,own));a.RememberField(independent);
        a.SaveSingularity(independent);
        peer.Geometry.SetInterest(field,Mode::Retained);
        intake(peer,a.Geometry.FieldEvidence(field).Encode());peer.RememberField(field,false);
        exchange(a,peer,a.Submit({field,own,other,10,"",true}));
        a.SaveSingularity(field);a.Checkpoint();
        before=a.Geometry.FieldEvidence(field).Encode();
        const auto old=fs::file_size(glyph);
        check(a.Custody.Last(field,own) && a.Custody.Last(field,own)->Cusp==1,"first Continuum");
        check(peer.Custody.Last(field,other),"Prime guard");
        for(unsigned n=2;n<=88;++n){
            const auto sent=a.Submit({field,own,other,1,"",false});
            check(sent.Progressed(),"ordinary spend");
        }
        latest=a.Geometry.FieldEvidence(field).Encode();
        check(a.Custody.Last(field,own)->Cusp==88,"Cusp 88");
        check(!a.Custody.Last(independent,own),"other Field affected");
        check(fs::file_size(glyph)==old,"spend rewrote Glyph");
        // Simulated sudden loss: leave scope without a checkpoint.
        fs::copy_file(file,t.dir/"Purge.invoke");fs::copy_file(glyph,t.dir/"Purge.glyph");
        fs::copy_file(file,t.dir/"Solo.invoke");
    }
    {
        Attune a;open(a,file);
        const auto* guard=a.Custody.Last(field,own);
        check(guard && guard->Cusp==88,"Invoke lost signed transition");
        check(a.Geometry.Personal(field,own).Latest()->Cusp==1,"fixture not behind");
        cannotSpend(a,field,own,other);
        a.Geometry.RequestReplacement(field,false);
        const auto stale=a.Geometry.CollectEconomic(a.WireFocus,before);
        check(stale.Type==EvidenceEvent::Kind::Rejected && a.Geometry.AwaitingReplacement(field),"Sync accepted older Child");
        auto acquired=intake(a,latest);
        check(acquired.Realized() && guard->Matches(a.Geometry.Personal(field,own).Latest()),"matching Sync didn't recover");
        check(a.Submit({field,own,other,1,"",false}).Progressed(),"fresh Sync cannot continue");
        check(a.Custody.Last(field,own)->Cusp==89,"bad next Cusp");
        a.Flush();
    }
    {
        Attune a;open(a,t.dir/"Solo.invoke");
        check(!a.Geometry.HasField(field),"Invoke contains economic snapshot");
        a.Geometry.RequestReplacement(field,false);
        auto stale=a.Geometry.CollectEconomic(a.WireFocus,before);
        check(stale.Type==EvidenceEvent::Kind::Rejected && !a.Geometry.HasField(field),"missing Glyph bypassed guard");
        a.OpenNetwork("127.0.0.1",0);a.RequestField(field,true);
        check(a.Geometry.AwaitingReplacement(field),"no response must wait");
        auto reply=intake(a,before);check(reply.Realized()&&a.Custody.Last(field,own)->Cusp==90,"Invoke-only Purge");
    }
    {
        Attune a;open(a,t.dir/"Purge.invoke");a.OpenNetwork("127.0.0.1",0);a.RequestField(field,true);
        cannotSpend(a,field,own,other);
        auto response=intake(a,before);
        const auto* root=a.Geometry.Personal(field,own).Latest();
        check(root && root->IsRoot() && root->Cusp==90 && a.Custody.Last(field,own)->Matches(root),"88 -> 90");
        check(response.Result==Core::Notice::StartingPoint && !response.Outbox.empty(),"Purge projection");
        check(a.Geometry.Balance(independent,own)==9000,"collateral Field change");
        for(int i=0;i<6;++i)check(a.Submit({field,own,other,1,"",false}).Progressed(),"post-Purge");
        check(a.Custody.Last(field,own)->Cusp==96,"96");
        a.RequestField(field,true);intake(a,before);
        check(a.Custody.Last(field,own)->Cusp==100,"96 -> 100");
        a.RequestField(field,true);intake(a,before);
        check(a.Custody.Last(field,own)->Cusp==110,"100 -> 110");
        a.Flush();
    }
    {
        Attune a;open(a,t.dir/"Purge.invoke");
        check(a.Custody.Last(field,own)->Cusp==110 && a.Custody.Last(field,own)->Matches(a.Geometry.Personal(field,own).Latest()),"root restart");
        const auto previous=a.Geometry.FieldEvidence(field).Encode();
        auto backup=t.dir/"Purge.invoke";fs::rename(backup,t.dir/"missing");
        bool stopped=false;try{a.Submit({field,own,other,1,"",false});}catch(const std::exception&){stopped=true;}
        check(stopped && a.Custody.Last(field,own)->Cusp==110 && a.Geometry.FieldEvidence(field).Encode()==previous,"disk error exposed new spend");
    }
    std::cout<<"Continuum: stale guard, matching Sync, Invoke alone, 88 -> 90, 96 -> 100, 100 -> 110, restart and failed storage passed\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
