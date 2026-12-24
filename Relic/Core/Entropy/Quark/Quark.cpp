#include "Relic/Core/Entropy/Quark/Quark.hpp"
#include <algorithm>
namespace Core {
namespace {
TailData Commitment(Byte marker,std::string_view domain,std::span<const Byte> raw) {
    const Hash digest=Digest(domain,raw);
    TailData data{};data[0]=marker;
    std::copy(digest.begin(),digest.end(),data.begin()+1);
    return data;
}
void CheckText(std::string_view text) {
    if(text.find('\0')!=std::string_view::npos || !ValidUtf8(text))
        throw Fault(ErrorKind::Invalid,"text must be canonical non-NUL UTF-8");
}
}
TailData InlineTail(std::string_view text) {
    if(text.size()>InlineTextBytes)throw Fault(ErrorKind::Invalid,"inline text exceeds Tail capacity");
    CheckText(text);
    TailData data{};
    std::copy(text.begin(),text.end(),data.begin());
    return data;
}
TailData PrimeCommitment(const Signature& fundingSignature) {
    return Commitment(PrimeMarker,"OC:AMBER:FUNDINGSIGNATURE:2",fundingSignature);
}
std::span<const Byte> FacetPayload(const TailData& data){
    if(data[0]!=FacetMarker)return {};
    const auto sep=std::find(data.begin()+3,data.begin()+20,':');
    if((data[1]!='1'&&data[1]!='2')||data[2]!=':'||sep==data.begin()+20||
       !ValidPublicName(std::string_view(reinterpret_cast<const char*>(data.data()+3),sep-data.begin()-3))||
       std::all_of(sep+1,sep+33,[](Byte b){return !b;})||
       std::any_of(sep+33,data.end(),[](Byte b){return b!=0;}))
        throw Fault(ErrorKind::Invalid,"invalid typed Facet");
    return std::span<const Byte>(data).subspan(1,sep-data.begin()+32);
}
std::optional<std::string> ExtractInlineText(const TailData& data) {
    if(!FacetPayload(data).empty())return {};
    if(data[0]==PrimeMarker || data[0]==GluonMarker)return std::nullopt;
    const auto end=std::find(data.begin(),data.end(),Byte{0});
    if(std::any_of(end,data.end(),[](Byte b){return b!=0;}))
        throw Fault(ErrorKind::Invalid,"nonzero bytes after inline zero padding");
    std::string result(data.begin(),end);
    CheckText(result);
    if(result.empty())return std::nullopt;
    return result;
}
bool TextMatches(const TailData& data,std::string_view text) {
    if(data[0]==PrimeMarker || data[0]==GluonMarker)return false;
    try {return data==InlineTail(text);}
    catch(const Fault&){return false;}
}
Hash PrimeChild(const Hash& field,const Key& sender){Bytes data;Append(data,field);Append(data,sender);return Digest("OC:AMBER:GENESISCHILD:1",data);}
Hash Quark::DeriveChild(const Hash& field,const Key& sender,const Key& recipient,
                        std::uint64_t salt,const Hash& parent,const TailData& content,std::uint32_t base,std::uint16_t cusp){
    if(salt>UINT32_MAX)throw Fault(ErrorKind::Overflow,"Quark Mass exceeds 4 bytes");
    Bytes data;data.reserve(160);Append(data,field);Append(data,sender);Append(data,recipient);
    AppendU32(data,static_cast<std::uint32_t>(salt));Append(data,parent);AppendU32(data,base);AppendU16(data,cusp);Append(data,content);
    return Digest("OC:AMBER:CHILD:3",data);
}
Hash Quark::WitnessParent() const {
    if(!IsRoot())return Parent;
    Bytes data;Append(data,FieldAddress);Append(data,Sender);AppendU16(data,Cusp);
    return Digest("OC:AMBER:ROOT:1",data);
}
RecipientPrefix Quark::Prefix(const Key& recipient) {
    RecipientPrefix result{};std::copy_n(recipient.begin(),result.size(),result.begin());return result;
}
Hash Quark::Authorization(const Hash& field,const Key& sender,const Hash& parent,
                          const Hash& child,std::uint64_t salt,const RecipientPrefix& recipientPrefix){
    if(salt>UINT32_MAX)throw Fault(ErrorKind::Overflow,"Quark Mass exceeds 4 bytes");
    Bytes data;data.reserve(32+32+32+32+4+4);
    Append(data,field);Append(data,sender);Append(data,parent);Append(data,child);
    AppendU32(data,static_cast<std::uint32_t>(salt));Append(data,recipientPrefix);
    return Digest("OC:AMBER:AUTH:34",data);
}
static Quark Build(const Hash& field, const Key& sender, const Key& recipient, std::uint64_t salt,
                   const Hash& parent, const TailData& content, std::uint32_t base, std::uint16_t cusp) {
    const auto child = Quark::DeriveChild(field, sender, recipient, salt, parent, content, base, cusp);
    return {field, sender, recipient, parent, child, static_cast<std::uint32_t>(salt), base, cusp, content, {}};
}

Quark Quark::Prepare(const Hash& field,const Key& sender,const Key& recipient,
                  std::uint64_t salt,const Hash& parent,std::string_view message,std::uint32_t base,std::uint16_t cusp){
    if(salt>UINT32_MAX)throw Fault(ErrorKind::Overflow,"Quark Mass exceeds 4 bytes");
    if(sender!=recipient && salt==0)throw Fault(ErrorKind::Invalid,"zero Salt requires self-directed Quark");
    TailData content{};
    if(!message.empty()&&static_cast<Byte>(message.front())==FacetMarker){
        if(message.size()>content.size())throw Fault(ErrorKind::Invalid,"oversized Facet");
        std::copy(message.begin(),message.end(),content.begin());
        if(FacetPayload(content).size()+1!=message.size())throw Fault(ErrorKind::Invalid,"wrong Facet length");
    }else content=InlineTail(message);
    return Build(field, sender, recipient, salt, parent, content, base, cusp);
}
Quark Quark::PrepareInvite(const Hash& field,const Key& sender,const Key& recipient,
                        std::uint64_t salt,const Hash& parent,std::uint32_t base,std::uint16_t cusp) {
    if(salt>UINT32_MAX)throw Fault(ErrorKind::Overflow,"Quark Mass exceeds 4 bytes");
    if(sender==recipient || salt==0)
        throw Fault(ErrorKind::Invalid,"Gluon needs a positive external recipient");
    TailData content{};content[0]=GluonMarker;
    return Build(field, sender, recipient, salt, parent, content, base, cusp);
}
bool IsGluon(const Quark& q) {return q.Tail[0]==GluonMarker;}
Quark Quark::PreparePrime(const Hash& field,const Key& sender,const Hash& fundingChild,
                           const Signature& fundingSignature,std::uint32_t base,std::uint16_t cusp) {
    return Build(field, sender, sender, 0, fundingChild, PrimeCommitment(fundingSignature), base, cusp);
}

std::array<Byte,QuarkBytes> Quark::Wire() const {
    Bytes data;data.reserve(QuarkBytes);
    Append(data,Sender);Append(data,Recipient);Append(data,Parent);
    Append(data,Child);AppendU32(data,Salt);AppendU32(data,Base);AppendU16(data,Cusp);Append(data,Tail);Append(data,SignBytes);
    if(data.size()!=QuarkBytes)throw Fault(ErrorKind::Invalid,"Quark wire length invariant");
    std::array<Byte,QuarkBytes> result{};
    std::copy(data.begin(),data.end(),result.begin());
    return result;
}
std::array<Byte,RoutedQuarkBytes> Quark::RoutedWire() const {
    std::array<Byte,RoutedQuarkBytes> result{};
    std::copy_n(FieldAddress.begin(),ArcBytes,result.begin());
    const auto body=Wire();
    std::copy(body.begin(),body.end(),result.begin()+ArcBytes);
    return result;
}
Quark Quark::Read(Reader& r,const Hash& field,bool authenticate) {
    Quark q;
    q.FieldAddress=field;q.Sender=r.Take<32>();q.Recipient=r.Take<32>();q.Parent=r.Take<32>();
    q.Child=r.Take<32>();q.Salt=r.U32();q.Base=r.U32();q.Cusp=r.U16();q.Tail=r.Take<InlineTextBytes>();q.SignBytes=r.Take<64>();
    if(authenticate)q.Verify();
    return q;
}
Quark Quark::Decode(std::span<const Byte> bytes,const Hash& field) {
    Reader r(bytes);auto q=Read(r,field);r.Finish();return q;
}
Quark Quark::DecodeUnverified(std::span<const Byte> bytes,const Hash& field) {
    Reader r(bytes);auto q=Read(r,field,false);r.Finish();return q;
}
}
