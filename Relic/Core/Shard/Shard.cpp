#include "Relic/Core/Shard/Shard.hpp"
#include "Relic/Core/Horizon/Capture/Capture.hpp"
#include "Relic/Core/Horizon/Trace/Trace.hpp"
#include "Relic/Core/Occlusions/Occlusions.hpp"
#include <algorithm>
namespace Core {
Phase Shard::Phase(Horizon& horizon,const Packet& packet) {
    const auto field=packet.FieldAddress();
    const auto it=horizon.Fields().find(field);
    const auto* local=it==horizon.Fields().end()?nullptr:&it->second.Current;
    Core::Phase result(packet,local?std::optional{it->second.Fingerprint}:std::nullopt);
    auto& outward=result.Particles;
    std::set<std::tuple<Key,Hash,Hash,Hash>> seen;
    auto add=[&](const CompactAntiMatter& p){if(seen.emplace(p.Sender,p.Parent,p.FirstChild,p.SecondChild).second)outward.push_back(Packet::CompactPacket(p));};
    auto extend=[&](const auto& proofs){for(const auto& p:proofs)add(p);};
    auto collide=[&](const CompactAntiMatter& p){
        if(!local)return;
        if(auto own=local->Annihilations.find(p.Sender);own!=local->Annihilations.end())extend(CompactAntiMatter::Collide(own->second,p));
        if(const auto* q=local->Latest(p.Sender))extend(CompactAntiMatter::Collide(p,*q));
    };
    if(const auto* remote=std::get_if<Singularity>(&packet.Content)) {
        if(packet.ClaimedFingerprint && SnapshotFingerprint(*remote)!=*packet.ClaimedFingerprint)
            throw Fault(ErrorKind::Invalid,"Singularity fingerprint mismatch at Horizon");
        remote->Validate(&horizon.Machines);
        if(local && !remote->FieldDefinition.SameDefinition(local->FieldDefinition))
            throw Fault(ErrorKind::Invalid,"remote Field parameters differ");
        for(const auto& [key,p]:remote->Annihilations) {
            add(p);collide(p);
        }
        if(local){
            for(const auto& [key,p]:local->Annihilations)
                if(const auto* q=remote->Latest(key))extend(CompactAntiMatter::Collide(p,*q));
            for(const auto& [key,entry]:remote->Strings) {
                const auto* previous=local->Latest(key);
                if(previous && entry.Receipt && previous->WitnessParent()==entry.Receipt->WitnessParent() && previous->Child!=entry.Receipt->Child)
                    add(CompactAntiMatter::FromPair(AntiMatter::New(*previous,*entry.Receipt)));
            }
        }
        outward.push_back(packet);
    }else if(const auto* message=std::get_if<QuarkMessage>(&packet.Content)) {
        const auto& q=message->Receipt;
        if(message->Text && !TextMatches(q.Tail,*message->Text))throw Fault(ErrorKind::Invalid,"Quark message text mismatch");
        if(!horizon.Authenticated(q))q.Verify();
        if(local){
            if(q.Salt>local->FieldDefinition.Mass)throw Fault(ErrorKind::InsufficientSalt,"Quark exceeds entire Field Mass");
            if(auto retained=local->Annihilations.find(q.Sender);retained!=local->Annihilations.end() && retained->second.Parent==q.WitnessParent()) {
                for(const auto& proof:CompactAntiMatter::Collide(retained->second,q))if(proof!=retained->second)add(proof);
            }else if(const auto* latest=local->Latest(q.Sender);latest && latest->WitnessParent()==q.WitnessParent() && latest->Child!=q.Child) {
                outward.push_back(Packet::AntiMatterPacket(AntiMatter::New(*latest,q)));
            }
        }
        outward.push_back(packet);
    }else if(const auto* proof=std::get_if<CompactAntiMatter>(&packet.Content)) {
        if(!horizon.Authenticated(*proof))proof->Verify();
        add(*proof);collide(*proof);
    }else if(const auto* pair=std::get_if<AntiMatter>(&packet.Content)) {
        const auto verified=AntiMatter::New(pair->First,pair->Second);
        outward.push_back(packet);
        const auto compact=CompactAntiMatter::FromPair(verified);
        seen.emplace(compact.Sender,compact.Parent,compact.FirstChild,compact.SecondChild);collide(compact);
    }
    return result;
}
Outcome Shard::Observe(Horizon& horizon,Core::Phase encounter,bool projected,bool relayIncoming) {
    const auto field=encounter.Input.FieldAddress();
    const auto it=horizon.Fields().find(field);
    const auto base=it==horizon.Fields().end()?std::nullopt:std::optional{it->second.Fingerprint};
    // A prepared encounter cannot commit against a different realization.
    if(base!=encounter.Base){encounter=Phase(horizon,encounter.Input);projected=false;}
    auto outcome=Admit(horizon,encounter);
    if(relayIncoming && !projected)outcome.Outbox.insert(outcome.Outbox.begin(),std::make_move_iterator(encounter.Particles.begin()),std::make_move_iterator(encounter.Particles.end()));
    if (outcome.Realized() || outcome.Result == Notice::Deferred) {
        const auto current = horizon.Fields().find(field);
        if (current != horizon.Fields().end()) outcome.Fingerprint = current->second.Fingerprint;
    }
    return outcome;
}
Outcome Shard::Admit(Horizon& horizon,const Core::Phase& encounter) {
    const auto& packet=encounter.Input;
    const auto field=packet.FieldAddress();
    auto& medium = horizon.Medium;
    const auto it = medium.Positions.find(field);
    if(std::holds_alternative<ArcRequest>(packet.Content)){
        if(it==medium.Positions.end())return {Notice::NoField,{}, {},""};
        return {Notice::ArcAnswered,{Packet::SingularityPacket(it->second.Current,it->second.Fingerprint)}, {},""};
    }
    if(it==medium.Positions.end()) {
        if(const auto* incoming=std::get_if<Singularity>(&packet.Content)) {
            incoming->ValidateEconomic();
            medium.Place(*incoming);
            horizon.Replacement.erase(field);
            return {Notice::StartingPoint,{}, {},"first encountered Singularity adopted"};
        }
        return {Notice::NoField,{}, {},""};
    }
    auto& local=it->second;
    Change change;
    bool repaired=false,contradiction=false;
    for(const auto& particle:encounter.Particles){
        if(const auto* proof=std::get_if<CompactAntiMatter>(&particle.Content)){
            const bool known=local.Current.Annihilations.contains(proof->Sender);
            auto result=medium.ObserveCompact(local, *proof);
            if(!contradiction)change=result;
            contradiction=true;repaired=repaired || !known || result.Result==Event::Collapsed;
            if(result.Result==Event::Collapsed)change.Result=Event::Collapsed;
        }else if(const auto* pair=std::get_if<AntiMatter>(&particle.Content)){
            change=medium.ObservePair(local, *pair);contradiction=true;
        }
    }
    if(const auto* message=std::get_if<QuarkMessage>(&packet.Content)) {
        const auto& q=message->Receipt;
        if(contradiction && std::holds_alternative<CompactAntiMatter>(encounter.Particles.front().Content) && change.Result!=Event::Collapsed)
            return {Notice::EvidenceOnly,{}, {},"AntiMatter freezes sender"};
        if(!contradiction){
            if((!local.Current.Strings.contains(q.Sender) && !(q.Tail[0]==PrimeMarker && q.Sender==q.Recipient)) || local.Current.Frozen(q.Sender))
                return {Notice::Irrelevant,{}, {},"no admitted sender String or frozen Continuum"};
            change=horizon.Admit(local,q);
        }
    }else if(const auto* remote=std::get_if<Singularity>(&packet.Content)) {
        if(auto requested=horizon.Replacement.find(field);requested!=horizon.Replacement.end()) {
            if(Occlusions::ReplacementFits(local.Current,*remote,requested->second.Protected,requested->second.Purge)) {
                const bool purge=requested->second.Purge;
                auto candidate=*remote;medium.Collapse(local, candidate);horizon.Replacement.erase(requested);
                return {Notice::StartingPoint,{}, {},purge?"Purge acquisition":"Sync acquisition"};
            }
        }
        // Phase already checked any supplied fingerprint against this state.
        const auto claim=packet.ClaimedFingerprint ? *packet.ClaimedFingerprint : SnapshotFingerprint(*remote);
        const auto mine=local.Fingerprint;
        if(!repaired && (claim==mine || local.Current.Equivalent(*remote)))return {Notice::SnapshotMatched,{},mine,"same economic state"};
        change=medium.ObserveSingularity(local, *remote);
        if(repaired)change.Result=Event::Collapsed;
    }
    if(change.Result==Event::Deferred)return {Notice::Deferred,{Packet::ArcPacket(field)}, {},change.Reason};
    if(change.Result==Event::Duplicate)return {Notice::Duplicate,{}, {},change.Reason};
    if(change.Result==Event::Advanced)return {Notice::Advanced,{}, {},""};
    if(change.Result==Event::Collapsed)return {Notice::Collapsed,{}, {},""};
    return {Notice::EvidenceOnly,{}, {},change.Reason};
}
}
