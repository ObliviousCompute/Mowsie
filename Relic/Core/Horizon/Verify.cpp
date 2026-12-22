#include "Relic/Core/Entropy/Quark/Quark.hpp"
#include "Relic/Core/Entropy/AntiMatter/AntiMatter.hpp"
#include "Relic/Core/Void/Strings/Strings.hpp"
#include "Relic/Core/Void/Singularity/Singularity.hpp"
#include <algorithm>
#include <variant>
#include "Relic/Core/Shard/Shard.hpp"
#include "Relic/Set/Set.hpp"

// All complete cryptographic authentication at the Horizon boundary lives here.
// Occlusions and Void use ValidateEconomic() on already authenticated scratch.
namespace Core {
void Quark::Verify() const {
    if(Cusp==0)throw Fault(ErrorKind::Invalid,"zero signed Cusp");
    if(Parent==Hash{} && !IsRoot())throw Fault(ErrorKind::Invalid,"invalid parentless root");
    if(Salt==0 && Tail[0]!=PrimeMarker && !IsRoot())throw Fault(ErrorKind::Invalid,"zero expenditure requires funding or new root");
    if(Sender!=Recipient && Salt==0)throw Fault(ErrorKind::Invalid,"zero Salt requires a self-directed Quark");
    if(Tail[0]!=PrimeMarker && Tail[0]!=GluonMarker)
        (void)ExtractInlineText(Tail);
    if(Tail[0]==GluonMarker &&
       (Sender==Recipient || Salt==0 ||
        std::any_of(Tail.begin()+1,Tail.end(),[](Byte b){return b!=0;})))
        throw Fault(ErrorKind::Invalid,"noncanonical Gluon invitation Tail");
    if(Tail[0]==PrimeMarker && (Sender!=Recipient || Salt!=0))
        throw Fault(ErrorKind::Invalid,"Prime commitment requires zero self-Quark");
    if(DeriveChild(FieldAddress,Sender,Recipient,Salt,Parent,Tail,Flux,Cusp)!=Child)
        throw Fault(ErrorKind::Invalid,"Quark child mismatch");
    Core::Verify(Sender,Authorization(FieldAddress,Sender,WitnessParent(),Child,Salt,Prefix(Recipient)),SignBytes);
}

void CompactAntiMatter::Verify() const {
    ValidateShape();
    Core::Verify(Sender,Quark::Authorization(FieldAddress,Sender,Parent,FirstChild,FirstSalt,FirstRecipient),FirstSignature);
    Core::Verify(Sender,Quark::Authorization(FieldAddress,Sender,Parent,SecondChild,SecondSalt,SecondRecipient),SecondSignature);
}

void Shard::Authenticate(const Quark& q) const {q.Verify();}
void Shard::Authenticate(const CompactAntiMatter& proof) const {proof.Verify();}

void Singularity::Validate(Relic::Set<Shard>* machines) const {
    ValidateEconomic();
    // External evidence must be cryptographically authenticated once at
    // Horizon; candidate scratch only needs ValidateEconomic thereafter.
    (void)FieldDefinition.Encode();
    using Witness=std::variant<const Quark*,const CompactAntiMatter*>;
    std::vector<Witness> evidence;evidence.reserve(Strings.size()+Invitations.size()+Annihilations.size());
    for(const auto& [key,entry]:Strings)if(entry.Receipt)evidence.emplace_back(&*entry.Receipt);
    for(const auto& [child,q]:Invitations)evidence.emplace_back(&q);
    for(const auto& [key,proof]:Annihilations)evidence.emplace_back(&proof);
    auto verify=[&](Shard& shard,std::size_t i){std::visit([&](auto* item){shard.Authenticate(*item);},evidence[i]);};
    if(machines)machines->Run(evidence.size(),verify);
    else {Shard shard;for(std::size_t i=0;i<evidence.size();++i)verify(shard,i);}
}
}
