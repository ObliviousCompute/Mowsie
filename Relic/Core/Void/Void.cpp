#include "Relic/Core/Void/Void.hpp"
#include "Relic/Core/Occlusions/Occlusions.hpp"
#include "Relic/Core/Entropy/DarkMatter/DarkMatter.hpp"
#include <utility>

namespace Core {

void Void::Place(Singularity state) {
    const auto field = state.FieldDefinition.FieldAddress;
    if (!Positions.emplace(field, Realize(std::move(state))).second)
        throw Fault(ErrorKind::Duplicate, "already joined Field");
}

Change Void::ObserveSingularity(Position& local, const Singularity& state) {
    if(!state.FieldDefinition.SameDefinition(local.Current.FieldDefinition))
        throw Fault(ErrorKind::Invalid,"another Field's Singularity");
    state.ValidateEconomic();
    Change change;
    if(local.Current.Equivalent(state)) {
        change.Result=Event::Duplicate;
        return change;
    }
    // All candidate economic changes happen on scratch, with ONE atomic Collapse.
    Singularity candidate(local.Current);
    // A repaired peer's present Singularity already carries portable,
    // authenticated Annihilation evidence. Use a proof that matches OUR
    // locally incorporated child to reconcile OUR scratch, independently
    // of the peer's own (possibly different) branch. No remote state is
    // wholesale adopted and no second economic history is retained.
    bool reconciled = false;
    const auto Reconcile = [&](const Key& key, const CompactAntiMatter& proof) {
        if (candidate.Annihilations.try_emplace(key, proof).second) reconciled = true;
        try {
            Occlusions::ReconcileCompact(candidate, proof);
            reconciled = true;
        } catch (const Fault& f) {
            // Retain new evidence even if the local repair must wait.
            if (f.Kind != ErrorKind::Deferred && f.Kind != ErrorKind::Continuum) throw;
        }
    };
    for (const auto& [key, proof] : state.Annihilations)
        if (!candidate.Annihilated(key)) Reconcile(key, proof);
    for(const auto& [key,entry]:state.Strings) {
        const auto* previous=candidate.Latest(key);
        if(!previous || !entry.Receipt || previous->WitnessParent()!=entry.Receipt->WitnessParent() || previous->Child==entry.Receipt->Child)continue;
        const auto pair=AntiMatter::New(*previous,*entry.Receipt);
        Reconcile(key, CompactAntiMatter::FromPair(pair));
    }
    DarkMatter dream(candidate);
    const bool advanced=dream.Scry(state)>0;
    if(advanced) {
        candidate=dream.Finish();
    }
    if(advanced || reconciled) {
        const bool committed=Collapse(local, candidate);
        if(committed) {
            change.Result=reconciled?Event::Collapsed:Event::Advanced;
            return change;
        }
    }
    change.Result=Event::Deferred;
    change.Reason="no locally absorbable advancement; request fresh Singularity";
    return change;
}

std::optional<Void::Prepared> Void::Evaluate(const Position& local, const Quark& q) const {
    if(q.FieldAddress!=local.Current.FieldDefinition.FieldAddress)throw Fault(ErrorKind::Invalid,"wrong Field");
    if(q.Salt>local.Current.FieldDefinition.Mass)
        throw Fault(ErrorKind::InsufficientSalt,"Quark exceeds the entire Field Mass");
    Change change;
    if(local.Current.Frozen(q.Sender)) {
        change.Result=Event::Duplicate;
        change.Reason="sender frozen by committed Annihilation";
        return Prepared{std::move(change),{}};
    }
    if(const Quark* previous=local.Current.Latest(q.Sender)) {
        if(previous->Child==q.Child) {change.Result=Event::Duplicate;return Prepared{std::move(change),{}};}
        if(previous->WitnessParent()==q.WitnessParent())return std::nullopt;
    }
    Singularity candidate(local.Current);
    try {
        Occlusions::AcceptQuark(candidate,q);
        const bool ready=PrepareCollapse(local, candidate);
        change.Result=ready?Event::Advanced:Event::Duplicate;
        if(ready)return Prepared{std::move(change),std::move(candidate)};
    }catch(const Fault& f) {
        if(f.Kind!=ErrorKind::Continuum && f.Kind!=ErrorKind::InsufficientSalt &&
           f.Kind!=ErrorKind::Deferred)throw;
        change.Result=Event::Deferred;
        change.Reason="Quark not absorbable; request fresh Singularity";
    }
    return Prepared{std::move(change),{}};
}
Change Void::ObserveQuark(Position& local, const Quark& q){
    auto prepared=Evaluate(local, q);
    if(!prepared)return ObservePair(local, AntiMatter::FromVerified(*local.Current.Latest(q.Sender),q));
    return Collapse(local, std::move(*prepared));
}

Change Void::ObservePair(Position& local, const AntiMatter& pair) {
    const auto proof=CompactAntiMatter::FromPair(pair);
    return ObserveCompact(local, proof);
}

Change Void::ObserveCompact(Position& local, const CompactAntiMatter& proof) {
    if(proof.FieldAddress!=local.Current.FieldDefinition.FieldAddress)
        throw Fault(ErrorKind::Invalid,"wrong compact AntiMatter Field");
    Change change;
    if(local.Current.Annihilated(proof.Sender)) {
        change.Result=Event::Duplicate;
        return change;
    }
    Singularity candidate(local.Current);
    const bool inserted=candidate.Annihilations.try_emplace(proof.Sender,proof).second;
    try {
        Occlusions::ReconcileCompact(candidate,proof);
        change.Result=Collapse(local, candidate)?Event::Collapsed:Event::Duplicate;
    }catch(const Fault& f) {
        if(f.Kind!=ErrorKind::Deferred && f.Kind!=ErrorKind::Continuum)throw;
        if(inserted)Collapse(local, candidate);
        change.Result=Event::Deferred;
        change.Reason="authenticated AntiMatter freezes Continuum pending applicable Unwind";
    }
    return change;
}
}
