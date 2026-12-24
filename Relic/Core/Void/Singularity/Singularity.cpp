#include "Relic/Core/Void/Singularity/Singularity.hpp"
#include "Relic/Core/Occlusions/Occlusions.hpp"
#include <algorithm>
#include <limits>
namespace Core {
namespace {
// Section markers are reserved Field prefixes, not economic evidence.
constexpr std::array<Byte,16> GluonMagic={
    0x4f,0x42,0x4c,0x49,0x56,0x49,0x4f,0x55,0x53,0x3a,0x47,0x4c,0x55,0x3a,0x34,0x30};
constexpr std::array<Byte,16> RetiredCompactMagic={
    0x4f,0x42,0x4c,0x49,0x56,0x49,0x4f,0x55,0x53,0x3a,0x43,0x4d,0x50,0x3a,0x33,0x34};
// V35 section appends one independent 272-byte Annihilation per sender.
// Both sections have a 16-byte magic and four-byte leaf count.
constexpr std::array<Byte,16> AnnihilationMagic={
    0x4f,0x42,0x4c,0x49,0x56,0x49,0x4f,0x55,0x53,0x3a,0x41,0x4e,0x4e,0x3a,0x33,0x35};

bool Header(std::span<const Byte> bytes, const std::array<Byte,16>& marker) {
    return bytes.size() >= marker.size() + 4 && std::equal(marker.begin(), marker.end(), bytes.begin());
}
}
bool Singularity::AccountsDeficit(const Key& key,std::uint64_t amount,const Singularity* prior) const {
    if(!amount)return true;
    const auto prefix=Quark::Prefix(key);
    // Only a deficit covered under both authenticated branches is portable
    // without retaining the applied full receipt. Reject ambiguous prefixes.
    for(const auto& [other,entry]:Strings) {
        (void)entry;
        if(other!=key && Quark::Prefix(other)==prefix)return false;
    }
    for(const auto& [offender,proof]:Annihilations) {
        if((prior && prior->Annihilated(offender)) || offender==key || !Annihilated(offender) || proof.FirstRecipient!=prefix || proof.SecondRecipient!=prefix)continue;
        const auto bound=std::min<std::uint64_t>({proof.FirstSalt,proof.SecondSalt,Escrow});
        if(bound>=amount)return true;
        amount-=bound;
    }
    return false;
}
void Singularity::ValidateEconomic() const {
    (void)FieldDefinition.EncodeUnchecked();

    Occlusions::ValidateGemstone(FieldDefinition.Gemstone);
    if(Strings.size()+Invitations.size()+Annihilations.size()>MaxStrings)throw Fault(ErrorKind::Invalid,"too many strings");
    if(Escrow>FieldDefinition.Mass || (Escrow && std::none_of(Annihilations.begin(),Annihilations.end(),[&](const auto& item){return Annihilated(item.first); })))
        throw Fault(ErrorKind::Invalid,"Escrow lacks settled AntiMatter");
    std::uint64_t total=Escrow, deficits=0;
    for(const auto& [key,entry]:Strings) {
        if(key!=entry.PublicKey || key==Key{})
            throw Fault(ErrorKind::Invalid,"invalid String identity");
        // New funded recipients are unsigned until they Prime. Their
        // balance is retained, but they cannot spend without a signed Prime.
        // An unsigned zero is only meaningful in the initial birth state.
        if(!entry.Receipt && entry.Salt==0 && !IsBirthState(key))
            throw Fault(ErrorKind::Invalid,"invalid unsigned zero String");
        entry.ValidateEconomic(FieldDefinition.FieldAddress);
        if(entry.Receipt && entry.Receipt->Base>entry.Salt) {
            const auto deficit=entry.Receipt->Base-entry.Salt;
            deficits+=deficit;
            if(deficits>Escrow || !AccountsDeficit(key,deficit))
                throw Fault(ErrorKind::Invalid,"Salt deficit lacks unambiguous AntiMatter accounting");
        }
        if(entry.Salt>FieldDefinition.Mass-total)throw Fault(ErrorKind::Invalid,"Mass conservation overflow");
        total+=entry.Salt;
    }
    for(const auto& [child,q]:Invitations) {
        if(child!=q.Child || !IsGluon(q) || q.FieldAddress!=FieldDefinition.FieldAddress ||
           !Strings.contains(q.Sender))
            throw Fault(ErrorKind::Invalid,"invalid outstanding Gluon");
        if(q.Salt>FieldDefinition.Mass-total)
            throw Fault(ErrorKind::Invalid,"reserved Gluon Mass overflow");
        total+=q.Salt;
    }
    if(Header(FieldDefinition.FieldAddress, GluonMagic))
        throw Fault(ErrorKind::Invalid,"reserved Field prefix for Gluon framing");
    for(const auto& [key,proof]:Annihilations) {
        if(key!=proof.Sender)
            throw Fault(ErrorKind::Invalid,"Annihilation conflicts with existing evidence");
        proof.ValidateShape();
        if(proof.FieldAddress!=FieldDefinition.FieldAddress)
            throw Fault(ErrorKind::Invalid,"Annihilation Field mismatch");
    }
    if(Header(FieldDefinition.FieldAddress, AnnihilationMagic))
        throw Fault(ErrorKind::Invalid,"reserved Field prefix for Annihilation framing");
    if(Header(FieldDefinition.FieldAddress, RetiredCompactMagic))
        throw Fault(ErrorKind::Invalid,"reserved retired compression prefix");
    if(total!=FieldDefinition.Mass)throw Fault(ErrorKind::Invalid,"Field Mass conservation failed");
 }

bool Singularity::Equivalent(const Singularity& other) const {
    if(!FieldDefinition.SameDefinition(other.FieldDefinition) ||
       Escrow!=other.Escrow || Strings.size()!=other.Strings.size() || Invitations!=other.Invitations || Annihilations!=other.Annihilations)return false;
    for(const auto& [key,entry]:Strings) {
        const auto it=other.Strings.find(key);
        if(it==other.Strings.end())return false;
        const String& peer=it->second;
        if(entry.Salt!=peer.Salt ||
           entry.Receipt!=peer.Receipt)return false;
    }
    return true;
}
bool Singularity::IsBirthState(const Key& key) const {
    if(Escrow || Strings.size()!=1 || !Invitations.empty() ||
       !Annihilations.empty())
        return false;
    const auto it=Strings.find(key);
    if(it==Strings.end() || key==Key{})return false;
    const String& s=it->second;
    return !s.Receipt && s.Salt==FieldDefinition.Mass;
}
std::uint64_t Singularity::Balance(const Key& key) const {
    auto it=Strings.find(key);return it==Strings.end()?0:it->second.Salt;
}
const Quark* Singularity::Latest(const Key& key) const {
    auto it=Strings.find(key);
    if(it==Strings.end() || !it->second.Receipt)return nullptr;
    return &*it->second.Receipt;
}
Bytes Singularity::CanonicalBytes() const {
    Bytes bytes;bytes.reserve(StateHeaderBytes+Strings.size()*StringBytes+
        (Invitations.empty()?0:20+Invitations.size()*QuarkBytes)+
        (Annihilations.empty()?0:20+Annihilations.size()*CompactProofBytes));
    Append(bytes,FieldDefinition.EncodeUnchecked());
    AppendU32(bytes,Escrow);
    for(const auto& [key,entry]:Strings) {
        entry.Encode(bytes);
    }
    if(!Invitations.empty()) {
        Append(bytes,GluonMagic);
        AppendU32(bytes,static_cast<std::uint32_t>(Invitations.size()));
        for(const auto& [child,q]:Invitations) { (void)child;Append(bytes,q.Wire()); }
    }
    if(!Annihilations.empty()) {
        Append(bytes,AnnihilationMagic);
        AppendU32(bytes,static_cast<std::uint32_t>(Annihilations.size()));
        for(const auto& [key,proof]:Annihilations) { (void)key;Append(bytes,proof.ProofBytesUnchecked()); }
    }
    if(bytes.size()>MaxSnapshotBytes)throw Fault(ErrorKind::Invalid,"snapshot too large");
    return bytes;
}
Bytes Singularity::Encode() const {
    Validate();
    return CanonicalBytes();
}
bool Singularity::SameCanonical(const Singularity& other) const {
    return CanonicalBytes()==other.CanonicalBytes();
}
Singularity Singularity::Decode(std::span<const Byte> bytes){
    auto state=DecodeUnverified(bytes);
    state.Validate();
    return state;
}
Singularity Singularity::DecodeUnverified(std::span<const Byte> bytes){
    if(bytes.size()<StateHeaderBytes+StringBytes || bytes.size()>MaxSnapshotBytes)
        throw Fault(ErrorKind::Invalid,"snapshot size/shape");
    Reader header(bytes);
    auto definition=Field::Decode(header.Slice(FieldBytes));
    Singularity state{};
    state.FieldDefinition=std::move(definition);
    state.Escrow=header.U32();
    std::size_t offset=StateHeaderBytes, fullCount=0;
    std::optional<Key> last;
    while (offset < bytes.size()) {
        const auto rest = bytes.subspan(offset);
        if (Header(rest, GluonMagic) || Header(rest, AnnihilationMagic) || Header(rest, RetiredCompactMagic)) break;
        if(bytes.size()-offset<StringBytes || ++fullCount>MaxStrings)
            throw Fault(ErrorKind::Invalid,"truncated or oversized full String section");
        Reader r(bytes.subspan(offset,StringBytes));
        auto entry=String::DecodeUnverified(r,state.FieldDefinition.FieldAddress);r.Finish();offset+=StringBytes;
        if(entry.PublicKey==Key{} || (last && entry.PublicKey<=*last))
            throw Fault(ErrorKind::Invalid,"unsorted or invalid String identity");
        const Key key=entry.PublicKey;
        last=key;
        state.Strings.emplace(key,std::move(entry));
    }
    if(offset<bytes.size() && Header(bytes.subspan(offset), GluonMagic)) {
        Reader r(bytes.subspan(offset));r.Slice(16);
        const std::uint32_t count=r.U32();
        if(count==0 || count>MaxStrings-fullCount ||
           r.Remaining()<static_cast<std::size_t>(count)*QuarkBytes)
            throw Fault(ErrorKind::Invalid,"invalid Gluon section size");
        std::optional<Hash> previous;
        for(std::uint32_t i=0;i<count;++i) {
            const Quark invite=Quark::DecodeUnverified(r.Slice(QuarkBytes),state.FieldDefinition.FieldAddress);
            if(!IsGluon(invite) || (previous && invite.Child<=*previous))
                throw Fault(ErrorKind::Invalid,"noncanonical Gluon section order");
            previous=invite.Child;
            state.Invitations.emplace(invite.Child,invite);
        }
        offset+=20+static_cast<std::size_t>(count)*QuarkBytes;
    }
    if(offset<bytes.size()) {
        if(!Header(bytes.subspan(offset), AnnihilationMagic))
            throw Fault(ErrorKind::Invalid,"unrecognized Singularity section");
        Reader r(bytes.subspan(offset));r.Slice(16);
        const std::uint32_t count=r.U32();
        if(count==0 || count>MaxStrings-fullCount ||
           r.Remaining()!=static_cast<std::size_t>(count)*CompactProofBytes)
            throw Fault(ErrorKind::Invalid,"invalid Annihilation section size");
        std::optional<Key> previous;
        for(std::uint32_t i=0;i<count;++i) {
            const auto proof=CompactAntiMatter::DecodeProof(
                state.FieldDefinition.FieldAddress,r.Slice(CompactProofBytes));
            if(previous && proof.Sender<=*previous)
                throw Fault(ErrorKind::Invalid,"noncanonical Annihilation ordering");
            previous=proof.Sender;state.Annihilations.emplace(proof.Sender,proof);
        }
        r.Finish();offset=bytes.size();
    }
    if(offset!=bytes.size())throw Fault(ErrorKind::Invalid,"unexpected Singularity bytes");
    return state;
}
}
