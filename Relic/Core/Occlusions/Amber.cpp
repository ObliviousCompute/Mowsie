#include "Relic/Core/Occlusions/Occlusions.hpp"
#include <algorithm>
#include <limits>
#include <map>
#include <set>
#include <utility>
#include "Relic/Core/Entropy/DarkMatter/DarkMatter.hpp"
#include "Relic/Inlay/Hex/Hex.hpp"
namespace Core {
namespace {
// Reconciliation uses *only* the locally applied signed child. Neither
// AntiMatter sibling is an economic winner, and no sibling is paid again.
void ReconcileDarkMatter(Singularity& state,const CompactAntiMatter& proof) {
    if(state.Annihilated(proof.Sender))
        throw Fault(ErrorKind::Deferred,"Annihilation already settled; wait for complete Singularity refinement");
    const Quark* current=state.Latest(proof.Sender);
    if(!current || current->WitnessParent()!=proof.Parent || !proof.Contains(current->Child))
        throw Fault(ErrorKind::Deferred,"local matching outgoing Child not retained; require synchronization");
    DarkMatter sheet(state);
    sheet.Revoke(*current,proof);
    state=sheet.Finish(); // Verified scratch, atomic before Void::Collapse.
}
}

Hash Amber::ExpectedParent(const Singularity& state,const Key& sender){
    const auto* latest=state.Latest(sender);
    return latest?latest->Child:PrimeChild(state.FieldDefinition.FieldAddress,sender);
}
const Quark* Amber::PrimeFunding(const Singularity& state,const Key& recipient){
    if(state.Balance(recipient)==0 || state.Latest(recipient))return nullptr;
    const Quark* chosen=nullptr;
    for(const auto& [key,entry]:state.Strings){
        (void)key;
        if(entry.Receipt && !IsGluon(*entry.Receipt) && entry.Receipt->Sender!=recipient &&
           entry.Receipt->Recipient==recipient && entry.Receipt->Salt>0 &&
           (!chosen || entry.Receipt->Child<chosen->Child))chosen=&*entry.Receipt;
    }
    return chosen;
}
bool Amber::PrimeFits(const Singularity& state,const Quark& q){
    if(q.Sender!=q.Recipient || q.Salt!=0 || state.Latest(q.Sender) ||
       state.IsBirthState(q.Sender) || state.Balance(q.Sender)==0)return false;
    // Admission checks an existing CURRENT signed funding receipt, not merely a
    // copied signature/hash. No historical reconstruction is fabricated here.
    for(const auto& [key,entry]:state.Strings){
        (void)key;
        if(!entry.Receipt)continue;
        const Quark& funding=*entry.Receipt;
        if(IsGluon(funding) || funding.Sender==q.Sender || funding.Recipient!=q.Sender || funding.Salt==0)continue;
        if(q.Parent==funding.Child && q.Tail==PrimeCommitment(funding.SignBytes))
            return true;
    }
    return false;
}
const Quark* Amber::InvitationFor(const Singularity& state,const Key& recipient) {
    for(const auto& [child,invite]:state.Invitations) {
        (void)child;
        if(invite.Recipient==recipient && !state.Frozen(invite.Sender))return &invite;
    }
    return nullptr;
}
const Quark* Amber::AcceptanceFunding(const Singularity& state,const Quark& q) {
    if(q.Sender!=q.Recipient || q.Salt!=0 || q.Tail[0]!=PrimeMarker)return nullptr;
    for(const auto& [child,invite]:state.Invitations) {
        (void)child;
        if(invite.Recipient!=q.Sender || state.Frozen(invite.Sender) ||
           q.Tail!=PrimeCommitment(invite.SignBytes))continue;
        const auto* latest=state.Latest(q.Sender);
        if(latest) {
            if(q.Parent!=latest->Child)continue;
        } else if(q.Parent!=invite.Child)continue;
        return &invite;
    }
    return nullptr;
}
bool Amber::InvitationFits(const Singularity& state,const Quark& q) {
    return AcceptanceFunding(state,q)!=nullptr;
}
void Amber::AcceptQuark(Singularity& state,const Quark& q){
    if(q.FieldAddress!=state.FieldDefinition.FieldAddress)throw Fault(ErrorKind::Invalid,"wrong Field");
    if(state.Frozen(q.Sender))
        throw Fault(ErrorKind::Continuum,"frozen equivocator cannot send Quarks");
    if(state.Frozen(q.Recipient))throw Fault(ErrorKind::Continuum,"frozen recipient cannot receive Salt");
    const bool priming=PrimeFits(state,q);
    const Quark* acceptedInvite=AcceptanceFunding(state,q);
    const bool accepting=acceptedInvite!=nullptr;
    if(q.Tail[0]==PrimeMarker && !priming && !accepting)
        throw Fault(ErrorKind::Continuum,"unmatched signed funding acceptance");
    if(!state.Latest(q.Sender) && !state.IsBirthState(q.Sender) && !priming && !accepting)
        throw Fault(ErrorKind::Continuum,"first signed Quark requires admitted Prime funding");
    const bool root=q.IsRoot();
    if(root && !state.Latest(q.Sender))throw Fault(ErrorKind::Continuum,"root needs existing signed String");
    if(!priming && !accepting && !root && q.Parent!=ExpectedParent(state,q.Sender))
        throw Fault(ErrorKind::Continuum,"Quark doesn't extend current frontier");
    if(state.Balance(q.Sender)<q.Salt)throw Fault(ErrorKind::InsufficientSalt,"not enough Salt");
    Singularity candidate=state;
    if(accepting) {
        const Quark invitation=*acceptedInvite; // preserve after map removal
        const auto sender=candidate.Strings.find(invitation.Sender);
        if(sender==candidate.Strings.end())
            throw Fault(ErrorKind::Overflow,"Gluon sender accounting exhausted");
        auto [receiver,created]=candidate.Strings.try_emplace(q.Sender,q.Sender,0);
        (void)created;
        if(receiver->second.Salt>UINT32_MAX-invitation.Salt)
            throw Fault(ErrorKind::Overflow,"Gluon recipient accounting exhausted");
        receiver->second.Salt+=invitation.Salt;
        candidate.Invitations.erase(invitation.Child);
        // Zero-Salt self Quark will become this receiver's ordinary frontier below.
    }
    auto it=candidate.Strings.find(q.Sender);
    if(it==candidate.Strings.end())throw Fault(ErrorKind::InsufficientSalt,"missing sender");
    const auto* previous=state.Latest(q.Sender);
    const unsigned cusp=previous?static_cast<unsigned>(previous->Cusp)+1:1;
    if(root ? q.Cusp<cusp : q.Cusp!=cusp)throw Fault(ErrorKind::Continuum,"invalid forward Cusp");
    const auto remaining=it->second.Salt-q.Salt;
    const auto finalSalt=q.Sender==q.Recipient?it->second.Salt:remaining;
    if(q.Flux>finalSalt)throw Fault(ErrorKind::InsufficientSalt,"signed Flux exceeds realized Salt");
    if(previous && q.Flux<std::min<std::uint64_t>(previous->Flux,state.Balance(q.Sender))-std::min<std::uint64_t>(std::min<std::uint64_t>(previous->Flux,state.Balance(q.Sender)),q.Salt))
        throw Fault(ErrorKind::Continuum,"Flux reduction exceeds expenditure");
    it->second.Salt-=q.Salt;
    it->second.Receipt=q; // exactly one current signed Quark; no grandparent
    if(IsGluon(q))candidate.Invitations.emplace(q.Child,q); // Salt is reserved, not credited
    if(IsGluon(q)) {state=std::move(candidate);return;}
    auto [receiver,inserted]=candidate.Strings.try_emplace(q.Recipient,q.Recipient,0);
    (void)inserted;
    if(receiver->second.Salt>UINT32_MAX-q.Salt)throw Fault(ErrorKind::Overflow,"recipient Salt overflow");
    receiver->second.Salt+=q.Salt;
    // Final comprehensive state validation belongs to Void::Collapse.
    state=std::move(candidate);
}
bool Amber::ReplacementFits(const Singularity& current,const Singularity& incoming,const std::vector<Key>& protectedFrontiers,bool purge) {
    if(!current.FieldDefinition.SameDefinition(incoming.FieldDefinition))return false;
    for(const auto& [key,proof]:current.Annihilations) {
        (void)proof;
        if(!incoming.Annihilations.contains(key))return false;
        if(current.Annihilated(key) && !incoming.Annihilated(key))return false;
    }
    Singularity reconciled=current;
    for(const auto& [key,proof]:incoming.Annihilations) {
        if(!incoming.Annihilated(key) || reconciled.Annihilated(key))continue;
        if(!reconciled.Strings.contains(key))continue;
        try {Occlusions::ReconcileCompact(reconciled,proof);}
        catch(const Fault&){return false;}
    }
    if(incoming.Escrow!=reconciled.Escrow)return false;
    if(!purge) {
        DarkMatter scratch(reconciled);
        scratch.Scry(incoming);
        const auto reference=scratch.Finish();
        for(const auto& [key,entry]:reference.Strings) {
        const auto* before=reference.Latest(key);
        const auto* after=incoming.Latest(key);
        if(incoming.Annihilated(key))continue;
        if(before && (!after || after->Cusp<before->Cusp))return false;
        if(before && after && after->Cusp==before->Cusp && after->Child!=before->Child)return false;
        if(before && after && after->Child==before->Child && incoming.Balance(key)<entry.Salt && !incoming.AccountsDeficit(key,entry.Salt-incoming.Balance(key),&current))return false;
        if(!before && !after && incoming.Balance(key)<entry.Salt && !incoming.AccountsDeficit(key,entry.Salt-incoming.Balance(key),&current))return false;
        if(before && after && after->Parent==before->Child && incoming.Balance(key)<entry.Salt-std::min(entry.Salt,after->Salt))return false;
    }
    }
    if(!purge)for(const auto& key:protectedFrontiers) {
        const auto* before=current.Latest(key);
        const auto* after=incoming.Latest(key);
        if(before && (!after || after->Child!=before->Child) && !incoming.Annihilated(key))return false;
    }
    return true;
}
void Amber::ReconcileCompact(Singularity& state,const CompactAntiMatter& proof){
    ReconcileDarkMatter(state,proof);
}
namespace {
template <typename Action>
auto Dispatch(const Singularity& state,Action action) {
    if(state.FieldDefinition.Gemstone=="AMBER")return action.template operator()<Amber>();
    if(state.FieldDefinition.Gemstone=="CALCITE")return action.template operator()<Calcite>();
    throw Fault(ErrorKind::Invalid,"unsupported gemstone kernel");
}
}
void Occlusions::ValidateGemstone(std::string_view name) {
    if(name!="AMBER" && name!="CALCITE")
        throw Fault(ErrorKind::Invalid,"unsupported gemstone kernel");
}
Hash Occlusions::ExpectedParent(const Singularity& state,const Key& sender) {
    return Dispatch(state,[&]<typename Kernel>() { return Kernel::ExpectedParent(state,sender); });
}
const Quark* Occlusions::PrimeFunding(const Singularity& state,const Key& recipient) {
    return Dispatch(state,[&]<typename Kernel>() { return Kernel::PrimeFunding(state,recipient); });
}
bool Occlusions::PrimeFits(const Singularity& state,const Quark& q) {
    return Dispatch(state,[&]<typename Kernel>() { return Kernel::PrimeFits(state,q); });
}
const Quark* Occlusions::InvitationFor(const Singularity& state,const Key& recipient) {
    return Dispatch(state,[&]<typename Kernel>() {return Kernel::InvitationFor(state,recipient);});
}
bool Occlusions::InvitationFits(const Singularity& state,const Quark& q) {
    return Dispatch(state,[&]<typename Kernel>() {return Kernel::InvitationFits(state,q);});
}
void Occlusions::AcceptQuark(Singularity& state,const Quark& q) {
    Dispatch(state,[&]<typename Kernel>() { Kernel::AcceptQuark(state,q); });
}
bool Occlusions::ReplacementFits(const Singularity& current,const Singularity& incoming,const std::vector<Key>& protectedFrontiers,bool purge) {
    return Dispatch(current,[&]<typename Kernel>() {return Kernel::ReplacementFits(current,incoming,protectedFrontiers,purge);});
}
void Occlusions::ReconcileCompact(Singularity& state,const CompactAntiMatter& proof) {
    Dispatch(state,[&]<typename Kernel>() { Kernel::ReconcileCompact(state,proof); return true; });
}
}
