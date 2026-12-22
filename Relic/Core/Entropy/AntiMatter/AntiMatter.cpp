#include "Relic/Core/Entropy/AntiMatter/AntiMatter.hpp"
#include <algorithm>
namespace Core {
AntiMatter AntiMatter::New(Quark a,Quark b){
    a.Verify();b.Verify();
    return FromVerified(std::move(a),std::move(b));
}
AntiMatter AntiMatter::FromVerified(Quark a,Quark b) {
    if(a.FieldAddress!=b.FieldAddress || a.Sender!=b.Sender || a.WitnessParent()!=b.WitnessParent() || a.Child==b.Child)
        throw Fault(ErrorKind::Invalid,"AntiMatter needs two distinct signed siblings");
    if(b.Child<a.Child)std::swap(a,b);
    return AntiMatter{std::move(a),std::move(b)};
}

CompactAntiMatter CompactAntiMatter::FromPair(const AntiMatter& pair){
    const AntiMatter verified=AntiMatter::New(pair.First,pair.Second);
    CompactAntiMatter proof;
    proof.FieldAddress=verified.First.FieldAddress;
    proof.Sender=verified.First.Sender;proof.Parent=verified.First.WitnessParent();
    proof.FirstChild=verified.First.Child;proof.SecondChild=verified.Second.Child;
    proof.FirstSignature=verified.First.SignBytes;proof.SecondSignature=verified.Second.SignBytes;
    proof.FirstSalt=verified.First.Salt;proof.SecondSalt=verified.Second.Salt;
    proof.FirstRecipient=Quark::Prefix(verified.First.Recipient);
    proof.SecondRecipient=Quark::Prefix(verified.Second.Recipient);
    return proof;
}
namespace {
struct Half { Hash Child; Signature Sig; RecipientPrefix Recipient; std::uint32_t Salt; };
std::vector<CompactAntiMatter> Combine(const CompactAntiMatter& a,std::vector<Half> halves) {
    halves.push_back({a.FirstChild,a.FirstSignature,a.FirstRecipient,a.FirstSalt});
    halves.push_back({a.SecondChild,a.SecondSignature,a.SecondRecipient,a.SecondSalt});
    std::sort(halves.begin(),halves.end(),[](const Half& x,const Half& y){return x.Child<y.Child;});
    halves.erase(std::unique(halves.begin(),halves.end(),[](const Half& x,const Half& y){return x.Child==y.Child;}),halves.end());
    std::vector<CompactAntiMatter> result;
    for(std::size_t i=0;i<halves.size();++i)for(std::size_t j=i+1;j<halves.size();++j) {
        const auto& x=halves[i];const auto& y=halves[j];
        CompactAntiMatter p{a.FieldAddress,a.Sender,a.Parent,x.Child,y.Child,x.Sig,y.Sig,x.Recipient,x.Salt,y.Recipient,y.Salt};
        p.Verify();result.push_back(p);
    }
    return result;
}
}
std::vector<CompactAntiMatter> CompactAntiMatter::Collide(const CompactAntiMatter& a,const CompactAntiMatter& b) {
    a.Verify();b.Verify();
    if(a.FieldAddress!=b.FieldAddress || a.Sender!=b.Sender || a.Parent!=b.Parent)return {};
    return Combine(a,{{b.FirstChild,b.FirstSignature,b.FirstRecipient,b.FirstSalt},{b.SecondChild,b.SecondSignature,b.SecondRecipient,b.SecondSalt}});
}
std::vector<CompactAntiMatter> CompactAntiMatter::Collide(const CompactAntiMatter& a,const Quark& b) {
    a.Verify();b.Verify();
    if(a.FieldAddress!=b.FieldAddress || a.Sender!=b.Sender || a.Parent!=b.WitnessParent())return {};
    return Combine(a,{{b.Child,b.SignBytes,Quark::Prefix(b.Recipient),b.Salt}});
}
void CompactAntiMatter::ValidateShape() const {
    if(FirstChild==SecondChild)
        throw Fault(ErrorKind::Invalid,"AntiMatter needs distinct signed children");
    if(!(FirstChild<SecondChild))
        throw Fault(ErrorKind::Invalid,"noncanonical AntiMatter pair ordering");
}

Bytes CompactAntiMatter::Wire() const {
    Bytes out;out.reserve(AntiMatterWireBytes);
    Append(out,FieldAddress);Append(out,ProofBytes());return out;
}
Bytes CompactAntiMatter::ProofBytes() const {
    Verify();return ProofBytesUnchecked();
}
Bytes CompactAntiMatter::ProofBytesUnchecked() const {
    ValidateShape();Bytes out;out.reserve(CompactProofBytes);
    Append(out,Sender);Append(out,Parent);Append(out,FirstChild);Append(out,SecondChild);
    Append(out,FirstSignature);Append(out,SecondSignature);
    Append(out,FirstRecipient);AppendU32(out,FirstSalt);
    Append(out,SecondRecipient);AppendU32(out,SecondSalt);
    if(out.size()!=CompactProofBytes)throw Fault(ErrorKind::Invalid,"AntiMatter proof invariant");
    return out;
}
CompactAntiMatter CompactAntiMatter::FromProof(const Hash& field,std::span<const Byte> proof) {
    auto result=DecodeProof(field,proof);result.Verify();return result;
}
CompactAntiMatter CompactAntiMatter::Decode(std::span<const Byte> wire,const Hash& field){
    if(wire.size()!=AntiMatterWireBytes || !std::equal(field.begin(),field.end(),wire.begin()))
        throw Fault(ErrorKind::Invalid,"AntiMatter wire size or Arc mismatch");
    return DecodeProof(field,wire.subspan(ArcBytes));
}
CompactAntiMatter CompactAntiMatter::DecodeProof(const Hash& field,std::span<const Byte> proof){
    if(proof.size()!=CompactProofBytes)throw Fault(ErrorKind::Invalid,"Annihilation proof must be 272 bytes");
    Reader r(proof);CompactAntiMatter p;
    p.FieldAddress=field;p.Sender=r.Take<32>();p.Parent=r.Take<32>();
    p.FirstChild=r.Take<32>();p.SecondChild=r.Take<32>();
    p.FirstSignature=r.Take<64>();p.SecondSignature=r.Take<64>();
    p.FirstRecipient=r.Take<4>();p.FirstSalt=r.U32();
    p.SecondRecipient=r.Take<4>();p.SecondSalt=r.U32();
    r.Finish();return p;
}

}
