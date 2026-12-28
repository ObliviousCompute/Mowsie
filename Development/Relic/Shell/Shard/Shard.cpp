#include "Relic/Shell/Shard/Shard.hpp"
#include "Relic/Shell/Refract/Refract.hpp"
#include <iterator>
namespace Relic {
void Shard::Prepare(PreparedDatagram& result,std::span<const Core::Byte> bytes,const Origin& from) const {
    // An open traffic monitor may have classified this datagram at the socket.
    if(result.Kind==DatagramKind::Pending)result.Kind=Focus::Classify(bytes,&result);
    if (from.Port() && (result.Kind==DatagramKind::Arc || bytes.size()==Arcs::BeveledBytes ||
        result.Kind==DatagramKind::Scale || result.Kind==DatagramKind::Worm ||
        result.Kind==DatagramKind::Quark || result.Kind==DatagramKind::AntiMatter))
        result.Fingerprint=Focus::Fingerprint(bytes);
}
void Shard::Authenticate(PreparedDatagram& result,std::span<const Core::Byte> bytes) const {
    if (result.Kind!=Focus::Kind::Worm) return;
    try {result.Parsed=Worm::Decode(bytes);}
    catch (const Core::Fault& error) {result.Parsed=std::string(error.what());}
}
Encounter Shard::Collect(Refract& wire,std::span<const Core::Byte> bytes,const Origin& from,const PreparedDatagram& prepared){
    if (!wire.ObservedPrism) return {};
    auto& prism=*wire.ObservedPrism;
    const auto kind=prepared.Kind;
    if (kind==Focus::Kind::Arc || kind==Focus::Kind::DiminishedArc) {
        wire.Respond(bytes,from,prepared);
        return {};
    }
    if (!prism.Allows(from)) return {};
    if (kind==Focus::Kind::Blink) {wire.Greet(bytes,from);return {};}
    if (const auto* beat=std::get_if<Heartbeat>(&prepared.Parsed)) {
        if (prism.Blocked(beat->Arc) || prism.Custody.OwnsKey(beat->Arc)) return {};
        const bool fresh=prism.ReceiveHeartbeat(*beat,from);
        if (!fresh && !prism.HasHeartbeat(beat->Arc,from)) return {};
        if (prism.ScribeOn()) wire.Introduce(from,fresh);
        wire.Respond(beat->Arc,from,prepared);
        if (!fresh) return {};
        EvidenceEvent event;
        event.Type=EvidenceEvent::Kind::Heartbeat;
        event.Beat=*beat;
        return event;
    }
    if (kind==Focus::Kind::Worm || kind==Focus::Kind::Scale)
        return Refract::Collect(bytes,prism,&prism.Custody,&wire,&from,&prepared);
    return Economic(prism,wire.WireFocus,bytes,&from,&wire,&prepared);
}
namespace {
using Event=EvidenceEvent::Kind;
EvidenceEvent Busy(const Core::Key& field){return {Event::Fragment,{}, {},0,"Singularity assembly capacity full",field};}
EvidenceEvent Reject(std::string reason){return {Event::Rejected,{}, {},0,std::move(reason)};}
}

// Borrow the context of one Field encounter. Nothing survives this call on the worker.
struct Shard::Intake {
    Prism& Geometry;
    Focus& Cache;
    Refract* Wire;
    const Origin* From;
    const Core::Key& Field;

    Core::Outcome Assess(const Core::Packet& packet,const Refract::Original& original) const {
        const auto* quark=std::get_if<Core::QuarkMessage>(&packet.Content);
        auto phase=Geometry.Core.Phase(packet);
        // Only proofs travel before local Collapse. Snapshot replies follow admission.
        if(!quark && !phase.Outward().empty()){
            if(packet.Proof()){
                Cache.Encounters.Confirm(original.Fingerprint);
                if(From){Geometry.Renew(*From);Geometry.Etch(Field,*From);}
            }else if(Wire){
                Cache.ApplyVerdict(original.Bytes,original.Origins,true);
                Geometry.Renew(*From);
                Geometry.Etch(Field,*From);
                if(original.Origins)for(const auto& [origin,bits]:original.Origins->Sources())
                    if(origin!=*From)Geometry.Etch(Field,origin);
            }
        }
        if(Wire)Wire->Forward(phase,*From,original);
        auto outcome=Geometry.Apply(std::move(phase),Wire!=nullptr);
        if(!quark)return outcome;
        if(From && (outcome.Progressed() || outcome.Result==Core::Notice::EvidenceOnly || outcome.Result==Core::Notice::Duplicate)){
            Geometry.Renew(*From);
            Geometry.Etch(Field,*From);
        }
        if(outcome.Progressed()){
            // A derived proof may have evicted the original Dust entry.
            Cache.Encounters.Confirm(original.Fingerprint);
            Geometry.EtchRecipient(quark->Receipt);
            if(Wire)Wire->Transmit(packet,Refract::Delivery::Personal,From,&original);
        }
        return outcome;
    }

    Core::Outcome Particle(std::span<const Core::Byte> bytes,const PreparedDatagram* prepared) const {
        using namespace Core;
        const bool held=Geometry.HasField(Field);
        static const Outcome unknown{Notice::NoField,{}, {},"no matching local Arc"};
        static const Outcome waiting{Notice::NoField,{}, {},"awaiting Singularity"};
        if(!held && !From)return unknown;
        try {
            const auto packet=Packet::Decode(bytes,Field);
            // No speculative proof storage. Only a personal receipt or a recognized Gluon can pull.
            if(!held){
                const auto* q=std::get_if<QuarkMessage>(&packet.Content);
                if(!q || Geometry.Blocked(q->Receipt.Recipient))return waiting;
                const auto& receipt=q->Receipt;
                if(!Geometry.Custody.OwnsKey(receipt.Recipient)){
                    if(!Wire || !IsGluon(receipt) || !Geometry.ScribeOn() ||
                       !Geometry.Live(*From,Prism::Clock::now()))return waiting;
                    if(!Geometry.Familiar(receipt.Recipient,*From)){
                        // The signed Gluon already carries the full recipient Arc.
                        // Search one step further, without pulling or storing this Field.
                        receipt.Verify();
                        Wire->Explore(receipt.Recipient,From);
                        return waiting;
                    }
                }
                receipt.Verify();
            }
            const Refract::Original original{bytes,Focus::Fingerprint(bytes,prepared)};
            const auto visit=Cache.Encounters.Record(original.Fingerprint,From,Geometry.OriginCapacity());
            if(!held){
                visit.Object.Valid=true;
                Geometry.Renew(*From);
                Geometry.Etch(Field,*From);
                if(visit.Fresh && !Geometry.Queue(Field,Bytes(bytes.begin(),bytes.end())))return waiting;
                if(Wire && visit.Added){
                    Geometry.Seek(Field);
                    Wire->TrySend(Field,*From);
                }
                return waiting;
            }
            if(visit.Fresh)return Assess(packet,original);
            if(From && visit.Object.Valid){Geometry.Renew(*From);Geometry.Etch(Field,*From);}
            return {Notice::Duplicate,{}, {},"Dust already saw this object"};
        }catch(const Fault& failure){
            if(!held || (failure.Kind!=ErrorKind::SignatureInvalid && failure.Kind!=ErrorKind::Invalid))throw;
            return unknown;
        }
    }

    EvidenceEvent Snapshot(std::span<const Core::Byte> bytes,std::shared_ptr<const FocusOrigins> origins,bool assembled=false) const {
        const auto packet=Core::Packet::Decode(bytes);
        if(packet.FieldAddress()!=Field)return Reject("Singularity address mismatch");
        if(!Geometry.HasField(Field)){
            if(!Geometry.WantsField(Field) && !(From && Geometry.Relevant(std::get<Core::Singularity>(packet.Content),*From)))
                return Reject("unsolicited Singularity (no matching relationship)");
            if(!Geometry.Fits(Field,bytes.size()))return Reject("transient Field capacity full");
        }
        EvidenceEvent event{Event::Economic,{}, {},origins ? bytes.size() : 0,{},Field};
        if(From && !assembled && !Cache.Slots(Field))return Busy(Field);
        if(From && !origins){
            auto [sources,fresh]=Cache.TrackSnapshot(bytes,*From);
            if(!sources)return Reject("conflicting Singularity completion fingerprint");
            if(!fresh){
                if(sources->Verified){Geometry.Renew(*From);Geometry.Etch(Field,*From);}
                event.EconomicOutcome=Core::Outcome{Core::Notice::Duplicate,{}, {},"Focus already completed this Singularity"};
                return event;
            }
            origins=std::move(sources);
        }
        try{event.EconomicOutcome=Assess(packet,{bytes,packet.ClaimedFingerprint.value(),origins.get()});}
        catch(...){Cache.ApplyVerdict(bytes,origins.get(),false);throw;}
        auto& outcome=*event.EconomicOutcome;
        if(!From && (outcome.Realized() || outcome.Result==Core::Notice::EvidenceOnly || outcome.Result==Core::Notice::SnapshotMatched)){
            if(origins)for(const auto& [origin,bits]:origins->Sources())Geometry.Etch(Field,origin);
            Geometry.Resolve(Field);
        }
        if(outcome.Result==Core::Notice::StartingPoint){
            event.StartingField=Field;
            for(const auto& pending:Geometry.Drain(Field))try{
                auto result=Assess(Core::Packet::Decode(pending,Field),{pending,Focus::Fingerprint(pending)});
                std::ranges::move(result.Outbox,std::back_inserter(outcome.Outbox));
            }catch(const Core::Fault&){}
        }
        if(Wire && From && (outcome.Realized() || outcome.Result==Core::Notice::SnapshotMatched))
            Wire->Deliver(Field,origins.get(),*From);
        return event;
    }
};
EvidenceEvent Shard::Economic(Prism& prism,Focus& focus,std::span<const Core::Byte> bytes,
    const Origin* from,Refract* transport,const PreparedDatagram* prepared,
    std::shared_ptr<const FocusOrigins> origins){
    using Kind=Focus::Kind;
    // A Parallax result is not another datagram from the header source.
    if(bytes.empty() || (!origins && from && bytes.size()>Focus::MaxDatagramBytes))return Reject("invalid datagram length");
    if(origins && from && !prism.Allows(*from))return Reject("Origin capacity or block");
    focus.SupplierLimit=prism.OriginCapacity();
    const auto kind=origins ? Kind::Snapshot : prepared ? prepared->Kind : Focus::Classify(bytes);
    const auto offset=kind==Kind::Fragment ? 4u : kind==Kind::Snapshot ? Core::FieldBytes-32 : 0u;
    if(bytes.size()<offset)return Reject("invalid datagram length");
    const auto field=Prism::Prefix(bytes.subspan(offset));
    if(bytes.size()>=offset+field.size() && prism.Blocked(field))return Reject("blocked Facet");
    const Intake incoming{prism,focus,transport,from,field};
    const auto snapshot=[&](std::span<const Core::Byte> body,std::shared_ptr<const FocusOrigins> sources,bool assembled){
        EvidenceEvent event;
        try{event=incoming.Snapshot(body,std::move(sources),assembled);}
        catch(const std::exception& error){event=Reject(error.what());}
        event.Snapshot=true;
        event.EconomicField=field;
        return event;
    };
    try {
        switch(kind){
        case Kind::Invalid:case Kind::Pending:return Reject("");
        case Kind::Heartbeat:return Reject("heartbeat requires live transport");
        case Kind::Arc:return {Event::Economic,prism.Core.Receive(bytes),{},0,{},field};
        case Kind::Quark:case Kind::AntiMatter:
            return {Event::Economic,incoming.Particle(bytes,prepared),{},0,{},field};
        case Kind::Snapshot:
            return snapshot(bytes,std::move(origins),false);
        case Kind::Fragment:break;
        default:return {};
        }
        // A live source may answer a personal Arc with a previously unseen Field.
        // Focus bounds incomplete bytes; relevance is rechecked on the assembled object.
        if(!prism.HasField(field) && !prism.WantsField(field) && !(from && prism.Live(*from,Prism::Clock::now())))
            return Reject("unsubscribed Singularity Field");
        auto chunk=focus.Receive(bytes,from,&prism.Core);
        if(chunk.State==Focus::Status::Invalid)return Reject("invalid Singularity fragment");
        if(chunk.State==Focus::Status::Busy)return Busy(field);
        if(chunk.State==Focus::Status::Fresh || chunk.State==Focus::Status::Complete)prism.ExtendSearch(field);
        if(chunk.Snapshot){
            auto event=snapshot(*chunk.Snapshot,chunk.Origins,true);
            if(event.Type==Event::Rejected)focus.ApplyVerdict(*chunk.Snapshot,chunk.Origins.get(),false);
            return event;
        }
        if(chunk.Origins && chunk.Origins->Verified && from)prism.Etch(field,*from);
        if(chunk.Started)return {Event::Fragment,{}, {},0,"Singularity bucket opened",field};
        return {Event::Fragment,{}, {}};
    }catch(const std::exception& error){return Reject(error.what());}
}
}
