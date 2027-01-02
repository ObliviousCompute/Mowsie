#include "Relic/Inlay/Attune/Attune.hpp"
#include "Relic/Shell/Refract/Refract.hpp"
#include <algorithm>
#include "Relic/Shell/Prism/Prism.hpp"
#include <iostream>
#include <sstream>
#include <cctype>

namespace Relic {
FacetKind SharedType(SharedKind kind){
    return kind==SharedKind::Worm?FacetKind::Worm:kind==SharedKind::Field?FacetKind::Field:FacetKind::Mowsie;
}
bool Compatible(SharedKind kind,FacetKind type){
    return type==FacetKind::Unknown || type==SharedType(kind) || (kind==SharedKind::Mowsie && type==FacetKind::Scribe);
}
std::string SharedKindName(SharedKind kind){
    return kind==SharedKind::Worm?"Worm":kind==SharedKind::Field?"Field":"Mowsie";
}
std::string EncodeShared(const SharedObject& item){
    return SharedKindName(item.Kind)+":"+item.Name+":"+Core::Hex(item.Address);
}
std::optional<SharedObject> FacetReference(const Core::Key& address,std::string_view name,SharedKind kind){
    if(!Core::ValidPublicName(name)||name.find_first_not_of(' ')==name.npos||address==Core::Key{})return {};
    if(kind<SharedKind::Mowsie || kind>SharedKind::Worm)return {};
    Core::Bytes wire{static_cast<Core::Byte>('0'+static_cast<unsigned>(kind)),':'};
    wire.insert(wire.end(),name.begin(),name.end());wire.push_back(':');
    wire.insert(wire.end(),address.begin(),address.end());
    return SharedObject{kind,address,std::string(name),std::move(wire)};
}
std::optional<SharedObject> DecodeShared(std::string_view text){
    while(!text.empty()&&std::isspace(static_cast<unsigned char>(text.front())))text.remove_prefix(1);
    while(!text.empty()&&std::isspace(static_cast<unsigned char>(text.back())))text.remove_suffix(1);
    SharedKind kind;
    if(text.starts_with("Field:"))kind=SharedKind::Field;
    else if(text.starts_with("Worm:"))kind=SharedKind::Worm;
    else if(text.starts_with("Mowsie:"))kind=SharedKind::Mowsie;
    else return {};
    text.remove_prefix(text.find(':')+1);
    const auto split=text.rfind(':');if(split==text.npos||text.size()!=split+65)return {};
    auto bytes=FromHex(text.substr(split+1));if(!bytes||bytes->size()!=32)return {};
    return FacetReference(Prism::Prefix(*bytes),text.substr(0,split),kind);
}
std::optional<SharedObject> DecodeEvidenceReference(std::span<const Core::Byte> b){
    if(b.size()<36||b.size()>51||(b[0]<'1'||b[0]>'3')||b[1]!=':'||b[b.size()-33]!=':')return {};
    return FacetReference(Prism::Prefix(b.last(32)),std::string_view(reinterpret_cast<const char*>(b.data()+2),b.size()-35),
        static_cast<SharedKind>(b[0]-'0'));
}

Attune::Attune(std::filesystem::path fields,std::size_t dust,std::size_t pending,
                 std::size_t assemblies,std::size_t completed)
    :WireFocus(pending,assemblies,completed),Geometry(Custody),FieldPath(fields),DexFile(fields.empty()?std::filesystem::path{}:fields.parent_path()/"Dex.conf") {
    WireFocus.SetDustWindow(dust);
}
std::vector<Core::Key> Attune::Interests() const {
    std::vector<Core::Key> arcs;
    for (const auto& [arc,facet]:Geometry.Facets) {
        if (facet.Flag==Mode::Blocked || (facet.Flag!=Mode::Retained && facet.Type.Particles.empty() && facet.EtchedUntil<=Prism::Clock::now())) continue;
        if(Custody.OwnsKey(arc) || Geometry.Classification(arc)==FacetKind::Scribe)continue;
        if(Geometry.HasWorm(arc) && (!Portable() || Geometry.FindWorm(arc)))continue;
        arcs.push_back(arc);
    }
    return arcs; // Facets already orders each Arc exactly once.
}
bool Attune::SetFacetInterest(const Core::Key& arc,Relic::Mode state,std::string name){
    auto& prism=Geometry;
    if(!prism.Contains(arc) && WireFocus.SlotOverrides().contains(arc)){WireFocus.ForgetSlots(arc);}
    prism.SetName(arc,std::move(name));
    const auto prior=prism.State(arc);
    const bool reserved=prism.Reserved(arc);
    const auto previousSeats=prism.TransientSeats;
    prism.SetInterest(arc,state);
    if(state==Mode::Retained && Udp && !Custody.OwnsKey(arc) && !Geometry.Resolved(arc))Udp->Request(std::span<const Core::Key>(&arc,1));
    if(state==Mode::Transient && Geometry.HasField(arc) && !Geometry.ShouldRetain(arc))SaveSingularity(arc);
    if(SaveGeometry()){
        if(prism.Classification(arc)==FacetKind::Scribe)prism.RefreshShell(Prism::Clock::now());
        return true;
    }
    prism.TransientSeats=previousSeats;
    prism.SetInterest(arc,prior);
    if(reserved)prism.Facets.at(arc).ShellMode=Mode::Retained;
    return false;
}
void Attune::SetReservation(const Core::Key& arc,bool reserve){
    SetShellInterest(arc,reserve?Mode::Retained:Mode::Transient);
}
void Attune::SetShellInterest(const Core::Key& arc,Mode state){
    auto& p=Geometry;
    if(!p.Contains(arc) || p.Classification(arc)!=FacetKind::Scribe ||
       p.Blocked(arc) || Custody.OwnsKey(arc))throw std::runtime_error("Choose an unblocked Scribe.");
    auto& f=p.Facets.at(arc);
    const auto priorShell=f.ShellMode;
    if(priorShell==state)return;
    const bool reserve=state==Mode::Retained;
    if(reserve && p.PinnedShards().size()>=p.ShellCapacity())
        throw std::runtime_error("All Shell seats are chosen.");
    const auto prior=f.Flag;
    if(reserve)p.SetInterest(arc,Mode::Retained);
    f.ShellMode=state;
    if(!SaveGeometry()){
        p.SetInterest(arc,prior);f.ShellMode=priorShell;
        throw std::runtime_error("Cannot save Shell.");
    }
    p.RefreshShell(Prism::Clock::now());
    NextHeartbeat=Time::min();
}
void Attune::SetShellCapacity(std::size_t count){
    if(count<1 || count>Prism::MaxShell)throw std::runtime_error("Choose 1 to 10 Shell seats.");
    if(count<Geometry.PinnedShards().size())throw std::runtime_error("Release a chosen Scribe first.");
    const auto prior=Geometry.ShellLimit;
    Geometry.ShellLimit=count;
    if(!SaveGeometry()){Geometry.ShellLimit=prior;throw std::runtime_error("Cannot save Shell size.");}
    Geometry.RefreshShell(Prism::Clock::now());
    NextHeartbeat=Time::min();
}
void Attune::SetFieldSlots(const Core::Key& arc,std::size_t count){
    if(!Geometry.Contains(arc))return;
    WireFocus.SetSlots(arc,count);
    SaveGeometry();
}
void Attune::Contact(const Core::Key& key){
    if(!Udp || Geometry.Blocked(key) || Geometry.ShellBlocked(key))return;
    const auto endpoint=Geometry.ScribeEndpoint(key);if(!endpoint)return;
    Udp->Announce(*endpoint);
    Udp->Request(Interests(),std::span<const Origin>(&*endpoint,1));
}
void Attune::OpenNetwork(const std::string& bind,std::uint16_t port){
    Udp=std::make_unique<Relic::Refract>(bind,port,WireFocus);
    Udp->Attach(Geometry);
    NextHeartbeat=Time::min();
}
void Attune::ServiceInterests(Time now){
    for(const auto& field:Geometry.FieldArcs())if(Geometry.State(field)==Mode::Transient && Geometry.ShouldRetain(field))Geometry.SetInterest(field,Mode::Retained);
    if(Geometry.Sweep(now))Recite();
    std::vector<Core::Key> forgotten;
    for(const auto& [arc,count]:WireFocus.SlotOverrides())if(!Geometry.Contains(arc))forgotten.push_back(arc);
    for(const auto& arc:forgotten)WireFocus.ForgetSlots(arc);
    if(!forgotten.empty())SaveGeometry();
    for(const auto& field:Geometry.FieldArcs()){
        if(!Geometry.Contains(field)){
            if(!FieldPath.empty())std::filesystem::remove(FieldPath/(Core::Hex(field)+".singularity"));
            Geometry.ForgetField(field);
            if(Portable())Custody.Dirty();
            WireFocus.Reopen(field);
        }
    }
}

void Attune::HandleConversation(const WormEvent& event,const Origin& from){
    if(event.Type==WormEvent::Kind::Invited){
        SaveGeometry();
        if(Udp)try{
            if(const auto owner=Custody.PublicArc()){
                if(auto self=FacetReference(*owner,Custody.Name(*owner))){
                    WormMessage intro;intro.Kind=WormKind::Facet;intro.Payload=self->Wire;
                    std::copy_n(owner->begin(),8,intro.SenderPrefix.begin());
                    Geometry.Commit(event.Address,Geometry.Prepare(event.Address,std::move(intro)));
                    SaveGeometry();
                }
            }
            // Publish already includes the selected routes as well as the reply.
            if(const auto* head=Geometry.FindWorm(event.Address))Udp->Publish(*head,from);
        }catch(const std::exception&){}
    }else if(event.Type==WormEvent::Kind::Updated)SaveGeometry();
}
bool Attune::Follow(const Relic::SharedObject& item){
    const auto& arc=item.Address;
    if(Geometry.Blocked(arc) || Custody.OwnsKey(arc) || !FacetReference(arc,item.Name,item.Kind) ||
       !Compatible(item.Kind,Geometry.Classification(arc)))return false;
    auto* facet=Geometry.Ensure(arc,Prism::Clock::now());
    if(!facet)return false;
    const auto prior=facet->Kind;
    const auto previous=facet->EtchedUntil;
    const auto oldName=facet->Text;
    if(prior==FacetKind::Unknown)facet->Kind=SharedType(item.Kind);
    if(facet->Flag==Mode::Transient && !Geometry.HasWorm(arc) && !Geometry.HasField(arc) && facet->Kind!=FacetKind::Scribe){
        facet->Line=facet->EtchedUntil=Prism::Clock::now()+Prism::FacetLifetime;
    }
    Geometry.SetName(arc,oldName.empty()?item.Name:oldName);
    if(!SaveGeometry()){
        facet->Text=oldName;facet->Kind=prior;facet->EtchedUntil=previous;
        return false;
    }
    if(Udp)Udp->Request(std::span<const Core::Key>(&arc,1));
    return true;
}

void Attune::RememberField(Core::Hash address,bool acquire){
    if(address==Core::Hash{} || !Geometry.HasField(address))return;
    for(const auto& key:Custody.IdentityKeys())Custody.Bind(address,key);
    const auto* name=Geometry.NameFor(address);
    const bool fresh=!name || name->empty();
    Geometry.SetName(address,Geometry.Describe(address).Name);
    Geometry.Facets.at(address).Kind=FacetKind::Field;
    if(acquire && fresh && !Geometry.Blocked(address))Geometry.SetInterest(address,Mode::Retained);
    if(!Geometry.Blocked(address) && Custody.PublicArc())try{
        const auto bound=Geometry.Activate(address);
        if(bound.Result==Core::Notice::Advanced)SaveSingularity(address);
        if(Udp)Relic::Project(*Udp,bound);
    }catch(const std::exception& e){std::cerr<<"Field identity binding: "<<e.what()<<'\n';}
    if(!Recite())std::cerr<<"Could not save admitted Field's Facet\n";
    if(acquire && fresh && Udp && Geometry.State(address)==Mode::Retained){
        const auto& state=Geometry.Core.Fields().at(address).Current;
        if(!state.Strings.empty() && state.IsBirthState(state.Strings.begin()->first))
            Udp->Supply(Geometry.FieldEvidence(address),Geometry.Morph(),false);
    }
}

void Attune::PollNetwork(const ViewEvents& view) {
    if(!Udp)return;
    const auto note=[&](std::string text){if(view.Note)view.Note(std::move(text));};
    const auto inputs=Udp->Poll();
    std::vector<std::span<const Core::Byte>> spans;for(const auto& item:inputs)if(item.First)spans.emplace_back(item.Input.first);
    auto batch=Geometry.Core.Prepare(spans);
    for(const auto& [next,prepared,first]:inputs){
        const auto& bytes=next.first;
        const auto& from=next.second;
        Refract::Encounter encounter;
        try {encounter=Udp->Collect(bytes,from,&prepared);}catch(const std::exception& e){note(e.what());continue;}
        if(const auto* event=std::get_if<WormEvent>(&encounter)){
            HandleConversation(*event,from);
            if(view.Conversation)view.Conversation(*event,from);
            continue;
        }
        if (const auto* evidence = std::get_if<EvidenceEvent>(&encounter))
            Deliver(view, *evidence, from, bytes.size());
    }
    Recover(view);
}

void Attune::Recover(const ViewEvents& view) {
    if (!Udp) return;
    for (const auto& item : WireFocus.TakeRecovered()) {
        const auto event = Udp->Resume(item);
        Deliver(view, event, item.HeaderSource, 0); // no extra bytes received
    }
}

void Attune::Deliver(const ViewEvents& view, const EvidenceEvent& observed, const Origin& from, std::size_t size) {
    if (view.Evidence) view.Evidence(observed, from, size);
    if (observed.Type != EvidenceEvent::Kind::Economic || !observed.EconomicOutcome) return;

    const auto& outcome = *observed.EconomicOutcome;
    // Covet already committed any local Continuum; large Glyphs wait for Flux 3.
    if (outcome.Recordable() && observed.EconomicField && Geometry.HasField(*observed.EconomicField)) {
        try {
            SaveSingularity(*observed.EconomicField);
        } catch (const std::exception& error) {
            std::cerr << "Economic state was admitted but not saved: " << error.what() << '\n';
            return;
        }
    }
    try {
        Relic::Project(*Udp, outcome, from, true);
    } catch (const std::exception& error) {
        std::cerr << "Economic projection failed: " << error.what() << '\n';
    }
    if (!observed.StartingField) return;
    const auto address = *observed.StartingField;
    RememberField(address, false);
    if (view.Field) view.Field(address);
    if (view.Note) view.Note("Field observed: " + Geometry.Describe(address).Name + " (no transfer)");
}

// A Scribe may have restarted between Genesis and a payment. Reproject
// existing signed invitations, never submit or sign a second expenditure.
// Rotate through the ordered maps so one busy Field cannot starve the rest.
void Attune::ReannounceInvitations(){
    if(!Udp)return;
    const auto& fields=Geometry.Core.Fields();
    auto position=InvitationCursor?fields.lower_bound(InvitationCursor->first):fields.begin();
    unsigned remaining=8;
    for(;position!=fields.end();++position){
        const auto& [field,entry]=*position;
        if(Geometry.Blocked(field) || Geometry.Core.AwaitingReplacement(field))continue;
        const auto& state=entry.Current;
        auto it=InvitationCursor && field==InvitationCursor->first
            ? state.Invitations.upper_bound(InvitationCursor->second) : state.Invitations.begin();
        for(;it!=state.Invitations.end();++it){
            const auto& [child,q]=*it;
            if(!Custody.OwnsKey(q.Sender) || state.Frozen(q.Sender) || state.Frozen(q.Recipient) ||
               Geometry.Blocked(q.Sender) || Geometry.Blocked(q.Recipient))continue;
            Udp->Obscure(Core::Packet::QuarkPacket(q));
            if(--remaining==0){InvitationCursor=std::pair{field,child};return;}
        }
    }
    InvitationCursor.reset();
}

void Attune::Service(Time now,const ViewEvents& view){
    if(now>=Geometry.DirectoryDue)Geometry.DirectoryDue=Recite()?Time::max():now+DirectoryWindow;
    // Flux 3 starts at the first unsaved observation. No periodic writes while idle.
    const bool due=Custody.Indexed ? Custody.ContentsChanged && now>=Custody.DirtySince+GlyphWindow
                                   : Portable() && Custody.ContentsChanged && Hex::Due(NextSnapshot,now,SnapshotWindow);
    if(due){
        try{SaveGlyph();}
        catch(const std::exception& e){
            Custody.DirtySince=now;
            if(view.Note)view.Note(e.what());else std::cerr<<"Glyph: "<<e.what()<<'\n';
        }
    }
    if(Hex::Due(NextMemorySweep,now,Focus::AssemblyLifetime)){
        try{ServiceInterests(now);}catch(const std::exception& e){if(view.Note)view.Note(e.what());}
    }
    if(Udp && Hex::Due(NextHeartbeat,now,Prism::Reachability)){
        try{
            Udp->Announce();
            ReannounceInvitations();
            for(const auto& [arc,f]:Geometry.Facets){
                if(f.Flag==Mode::Blocked || Geometry.HasWorm(arc))continue;
                if((f.Kind==FacetKind::Worm && f.Flag==Mode::Retained) || now<f.EtchedUntil)
                    Udp->Request(std::span<const Core::Key>(&arc,1));
            }
        }catch(const std::exception& ex){if(view.Note)view.Note(ex.what());}
    }
    if(Udp){
        std::erase_if(WormHeartbeats,[&](const auto& entry){return !Geometry.HasWorm(entry.first) || Geometry.Blocked(entry.first);});
        for(const auto& arc:Geometry.Worms())if(!Geometry.Blocked(arc) && now>=WormHeartbeats[arc]){
            WormHeartbeats[arc]=now+Hex::RandomFlux(Refract::RefreshMin,Refract::RefreshMax);
            try{if(const auto* head=Geometry.FindWorm(arc))Udp->Publish(*head);else Udp->Publish(Geometry.Snapshot(arc));}catch(const std::exception& ex){if(view.Note)view.Note(ex.what());}
        }
    }
    if(Udp)Udp->Align();else {const auto capacity=Geometry.SetCapacity();WireFocus.ResizeSet(capacity);Geometry.RefreshSet();}
    for(const auto& field:WireFocus.TakeExpired(&Geometry.Core))
        if(view.Diagnostic){
            std::ostringstream label;
            label<<"RX BUCKET TIMEOUT  "<<Core::Hex(field).substr(0,12)<<"  "
                 <<std::chrono::duration<double,std::milli>(Focus::AssemblyLifetime).count()<<"ms";
            view.Diagnostic(label.str());
        }
    Recover(view);
}
void Attune::RefreshHeartbeat(bool announce){
    const auto arc=Custody.PublicArc();
    if (!arc) return;
    if (announce && Udp && !Geometry.Blocked(*arc)) Udp->Announce();
    else Geometry.SetSelfHeartbeat(Geometry.Pulse(*arc));
}

bool Attune::NeedsGluon(const Core::Hash& field,const Core::Key& recipient) const {
    const auto& state=Geometry.Core.Fields().at(field).Current;
    return !state.Latest(recipient) && !state.IsBirthState(recipient);
}

Core::Outcome Attune::Submit(Relic::LocalQuarkIntent intent){
    if(Geometry.Blocked(intent.Field) || Geometry.Blocked(intent.Recipient))return {Core::Notice::Irrelevant,{}, {},"Inactive Facet"};
    if(Geometry.Core.AwaitingReplacement(intent.Field) && Geometry.Facets.at(intent.Field).Type.Purge)throw Core::Fault(Core::ErrorKind::Continuum,"Field acquisition pending");
    const auto& state=Geometry.Core.Fields().at(intent.Field).Current;
    if(state.Frozen(intent.Recipient))throw Core::Fault(Core::ErrorKind::Continuum,"recipient frozen after equivocation");
    // An unsigned balance cannot establish a first spend after its funding
    // receipt rotates away. Reserve each credit until the recipient has a
    // signed frontier. A pending Gluon is not itself an acceptance.
    intent.Invite=intent.Invite || NeedsGluon(intent.Field,intent.Recipient);
    if(intent.Invite && !intent.Text.empty()){
        if(static_cast<Core::Byte>(intent.Text.front())==Core::FacetMarker){
            const auto* bytes=reinterpret_cast<const Core::Byte*>(intent.Text.data());
            if(!DecodeEvidenceReference({bytes+1,intent.Text.size()-1}))
                throw std::invalid_argument("Invalid Facet.");
        }else if(intent.Text.size()>Core::GluonTextBytes || intent.Text.find('\0')!=std::string::npos ||
                 !Core::ValidUtf8(intent.Text))
            throw std::invalid_argument("Shorten the message for this first payment.");
    }
    const auto bytes=Core::Packet::QuarkPacket(Custody.Advance(intent,Geometry.Personal(intent.Field,intent.Sender))).Encode();
    auto event=Geometry.CollectEconomic(WireFocus,bytes);
    if(!event.EconomicOutcome)throw std::runtime_error(event.Reason.empty()?"local evidence refused":event.Reason);
    auto outcome=std::move(*event.EconomicOutcome);
    if(outcome.Progressed()){
        // Invoke now guards the signed transition; legacy stores still save synchronously.
        try{SaveSingularity(intent.Field);}
        catch(const std::exception& e){throw std::runtime_error(std::string("Local Quark admitted but NOT projected; storage failed: ")+e.what());}
        if(Udp)Project(*Udp,outcome);
    }
    return outcome;
}
}
