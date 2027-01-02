#include "Relic/Core/Entropy/Quark/Quark.hpp"
#include <algorithm>
namespace Core {
namespace {
// FC kind : name : raw Arc, followed by zero padding. Only colon-bearing
// names need a length in the last pad byte; preserve every legacy Tail.
constexpr std::size_t NameStart=3, MaxName=16, FacetOverhead=NameStart+1+ArcBytes;
// Even the longest name leaves room for FD and the colon length byte.
static_assert(FacetOverhead+MaxName < GluonTextBytes);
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
    // An invitation wraps the same FC record in FD. Both end at the
    // last byte of the Tail, including the optional name length.
    const auto payload=std::span(data).subspan(data[0]==GluonMarker ? 1 : 0);
    if(payload[0]!=FacetMarker)return {};
    // The Arc can contain both ':' and trailing zeroes. Never search it backwards.
    const std::string_view prefix(reinterpret_cast<const char*>(payload.data()+NameStart),MaxName+1);
    const auto length=payload.back() ? std::size_t{payload.back()} : prefix.find(':');
    if(length>MaxName || prefix[length]!=':' || payload[1]<'1' || payload[1]>'3' || payload[2]!=':')
        throw Fault(ErrorKind::Invalid,"invalid typed Facet");
    const auto name=prefix.substr(0,length);
    const auto arc=payload.subspan(NameStart+length+1,ArcBytes);
    const auto padding=payload.subspan(FacetOverhead+length);
    if(!ValidPublicName(name) || (payload.back() && name.find(':')==name.npos) ||
       std::ranges::all_of(arc,[](Byte b){return b==0;}) ||
       std::any_of(padding.begin(),padding.end()-1,[](Byte b){return b!=0;}))
        throw Fault(ErrorKind::Invalid,"invalid typed Facet");
    return payload.subspan(1,FacetOverhead+length-1);
}
std::optional<std::string> ExtractInlineText(const TailData& data) {
    if(!FacetPayload(data).empty())return {};
    if(data[0]==PrimeMarker)return std::nullopt;
    // No typed record: skip FD before checking UTF-8 and zero padding.
    const auto begin=data.begin()+(data[0]==GluonMarker ? 1 : 0);
    const auto end=std::find(begin,data.end(),Byte{0});
    if(std::any_of(end,data.end(),[](Byte b){return b!=0;}))
        throw Fault(ErrorKind::Invalid,"nonzero bytes after inline zero padding");
    std::string result(begin,end);
    CheckText(result);
    if(result.empty())return std::nullopt;
    return result;
}
bool TextMatches(const TailData& data,std::string_view text) {
    if(data[0]==PrimeMarker)return false;
    try {
        if(data[0]==GluonMarker)return ExtractInlineText(data)==text;
        return data==InlineTail(text);
    }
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

static TailData MessageTail(std::string_view message,bool invite) {
    TailData content{};
    if(invite)content[0]=GluonMarker;
    auto payload=std::span(content).subspan(invite ? 1 : 0);
    if(message.size()>payload.size())throw Fault(ErrorKind::Invalid,"message exceeds Tail capacity");
    if(message.empty() || static_cast<Byte>(message.front())!=FacetMarker){
        CheckText(message);
        std::copy(message.begin(),message.end(),payload.begin());
        return content;
    }
    if(message.size()<=FacetOverhead || message.size()>FacetOverhead+MaxName)
        throw Fault(ErrorKind::Invalid,"wrong Facet length");
    std::copy(message.begin(),message.end(),payload.begin());
    const auto name=message.substr(NameStart,message.size()-FacetOverhead);
    if(name.find(':')!=name.npos)content.back()=static_cast<Byte>(name.size());
    if(FacetPayload(content).size()+1!=message.size())throw Fault(ErrorKind::Invalid,"wrong Facet length");
    return content;
}

Quark Quark::Prepare(const Hash& field,const Key& sender,const Key& recipient,
                  std::uint64_t salt,const Hash& parent,std::string_view message,std::uint32_t base,std::uint16_t cusp){
    if(salt>UINT32_MAX)throw Fault(ErrorKind::Overflow,"Quark Mass exceeds 4 bytes");
    if(sender!=recipient && salt==0)throw Fault(ErrorKind::Invalid,"zero Salt requires self-directed Quark");
    const auto content=MessageTail(message,false);
    return Build(field, sender, recipient, salt, parent, content, base, cusp);
}
Quark Quark::PrepareInvite(const Hash& field,const Key& sender,const Key& recipient,
                        std::uint64_t salt,const Hash& parent,std::uint32_t base,std::uint16_t cusp,
                        std::string_view memo) {
    if(salt>UINT32_MAX)throw Fault(ErrorKind::Overflow,"Quark Mass exceeds 4 bytes");
    if(sender==recipient || salt==0)
        throw Fault(ErrorKind::Invalid,"Gluon needs a positive external recipient");
    const auto content=MessageTail(memo,true);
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
