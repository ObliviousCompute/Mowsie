#include "Relic/Core/Entropy/DarkMatter/DarkMatter.hpp"
#include "Relic/Core/Occlusions/Occlusions.hpp"
#include <algorithm>
#include <limits>

namespace Core {
void DarkMatter::Unwind(const Quark& applied) {
    auto sender=Scratch.Strings.find(applied.Sender);
    if(sender==Scratch.Strings.end() || !sender->second.Receipt || *sender->second.Receipt!=applied)
        throw Fault(ErrorKind::Deferred,"missing applied frontier");
    if(applied.Salt==0 || applied.Sender==applied.Recipient) {
        // A parentless root or zero-Salt funding acceptance does not by
        // itself reverse funding. Only roots/self transfers can settle here.
        if(applied.Tail[0]==PrimeMarker)throw Fault(ErrorKind::Deferred,"funding fork requires its Gluon witness");
        sender->second.Receipt.reset();
        return;
    }
    if(sender->second.Salt>UINT32_MAX-applied.Salt)
        throw Fault(ErrorKind::Overflow,"Unwind Salt overflow");
    if(IsGluon(applied) && Scratch.Invitations.contains(applied.Child)) {
        Scratch.Invitations.erase(applied.Child);
    }else {
        auto recipient=Scratch.Strings.find(applied.Recipient);
        if(recipient==Scratch.Strings.end() || Scratch.Frozen(applied.Recipient) ||
           recipient->second.Salt<applied.Salt)
            throw Fault(ErrorKind::Deferred,"Unwind lacks recoverable recipient Salt");
        // Exact locally applied sender witness authorizes the inverse. Never
        // erase a recipient signature to manufacture enough available Salt.
        recipient->second.Salt-=applied.Salt;
        if(recipient->second.Salt==0 && !recipient->second.Receipt)
            Scratch.Strings.erase(recipient);
    }
    sender->second.Salt+=applied.Salt;
    sender->second.Receipt.reset();
}

bool DarkMatter::Revoke(const Quark& applied,const CompactAntiMatter& proof) {
    if(Scratch.FieldDefinition.FieldAddress!=proof.FieldAddress ||
       applied.FieldAddress!=proof.FieldAddress ||
       applied.Sender!=proof.Sender || applied.WitnessParent()!=proof.Parent ||
       !proof.Contains(applied.Child) || Scratch.Annihilated(applied.Sender))
        throw Fault(ErrorKind::Deferred,"no locally incorporated signed fork to reverse");
    const RecipientPrefix prefix=Quark::Prefix(applied.Recipient);
    const bool first=(applied.Child==proof.FirstChild &&
        applied.SignBytes==proof.FirstSignature && applied.Salt==proof.FirstSalt &&
        prefix==proof.FirstRecipient);
    const bool second=(applied.Child==proof.SecondChild &&
        applied.SignBytes==proof.SecondSignature && applied.Salt==proof.SecondSalt &&
        prefix==proof.SecondRecipient);
    if(!first && !second)
        throw Fault(ErrorKind::Deferred,"proof witness does not match signed Quark");
    Unwind(applied);
    // Unaccepted invitations from the offender cannot settle.
    std::uint64_t recovered=Scratch.Balance(applied.Sender);
    for(auto it=Scratch.Invitations.begin();it!=Scratch.Invitations.end();) {
        if(it->second.Sender!=applied.Sender){++it;continue;}
        recovered+=it->second.Salt;it=Scratch.Invitations.erase(it);
    }
    if(recovered>Scratch.FieldDefinition.Mass-Scratch.Escrow)
        throw Fault(ErrorKind::Overflow,"Escrow overflow");
    Scratch.Escrow+=static_cast<std::uint32_t>(recovered);
    Scratch.Strings.erase(applied.Sender);
    Scratch.Annihilations.insert_or_assign(applied.Sender,proof);
    const auto* recipient=Scratch.Latest(applied.Recipient);
    if(recipient && recipient->Base>Scratch.Balance(applied.Recipient) &&
       !Scratch.AccountsDeficit(applied.Recipient,recipient->Base-Scratch.Balance(applied.Recipient)))
        throw Fault(ErrorKind::Deferred,"Unwind deficit has no unambiguous portable witness");
    return true;
}

std::size_t DarkMatter::Scry(const Singularity& incoming,const std::set<Key>& denied) {
    incoming.ValidateEconomic();
    Scratch.ValidateEconomic();
    if(!incoming.FieldDefinition.SameDefinition(Scratch.FieldDefinition))
        throw Fault(ErrorKind::Invalid,"Dream scratch cannot combine different Fields");

    // A complete remote state is a set of possible *signed* advancements.
    // Only an immediately provable parent-child continuation, or an admitted
    // first Prime, enters scratch. Behind/divergent/unprovable Strings remain
    // entirely invisible here. Missing intermediate receipts require another
    // Singularity, not guessed ancestry or an invented history.
    std::vector<Quark> candidates;
    for(const auto& [child,q]:incoming.Invitations) {
        (void)child;
        if(!Scratch.Frozen(q.Sender) && !denied.contains(q.Sender))candidates.push_back(q);
    }
    for(const auto& [key,string]:incoming.Strings) {
        if(!string.Receipt || Scratch.Frozen(key) || incoming.Frozen(key) || denied.contains(key))continue;
        const Quark& q=*string.Receipt;
        if(const auto* existing=Scratch.Latest(key);existing && existing->Child==q.Child)
            continue; // Idempotent.
        candidates.push_back(q);
    }
    std::size_t incorporated=0;
    bool progressed=true;
    while(progressed && !candidates.empty()) {
        progressed=false;
        for(auto it=candidates.begin();it!=candidates.end();) {
            const Quark& q=*it;
            if(Scratch.Frozen(q.Sender) || denied.contains(q.Sender)) {it=candidates.erase(it);continue;}
            const auto* current=Scratch.Latest(q.Sender);
            if(current && current->Child==q.Child) {it=candidates.erase(it);continue;}
            // Never infer that a later Child descends from an older one unless
            // its exact Parent reference establishes the link.
            const bool extends=q.IsRoot() || q.Parent==Occlusions::ExpectedParent(Scratch,q.Sender);
            const bool firstPrime=Occlusions::PrimeFits(Scratch,q);
            const bool newGluon=Occlusions::InvitationFits(Scratch,q);
            if(!extends && !firstPrime && !newGluon){++it;continue;}
            try {
                Occlusions::AcceptQuark(Scratch,q);
            }catch(const Fault& f) {
                if(f.Kind==ErrorKind::Continuum || f.Kind==ErrorKind::InsufficientSalt ||
                   f.Kind==ErrorKind::Deferred){++it;continue;}
                throw;
            }
            ++incorporated;
            it=candidates.erase(it);
            progressed=true;
        }
    }
    // This is precisely the Byzantium Underworld -> Crystallize boundary:
    // all proofs that fit were sampled together, and an invalid batch cannot
    // replace a realized position in Void. Reconciliation of conflicting pairs is separate.
    Scratch.ValidateEconomic();
    return incorporated;
}

Singularity DarkMatter::Finish() {
    Scratch.ValidateEconomic();
    return std::move(Scratch);
}
}
