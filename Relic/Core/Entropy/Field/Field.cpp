#include "Relic/Core/Entropy/Field/Field.hpp"
#include <algorithm>
namespace Core {
namespace {
template<std::size_t N> std::array<Byte,N> Name(std::string_view str) {
    if(str.empty() || str.size()>N || str.find('\0')!=std::string::npos || !ValidUtf8(str)) throw Fault(ErrorKind::Invalid,"invalid fixed name");
    std::array<Byte,N> result{};
    std::copy(str.begin(),str.end(),result.begin());
    return result;
}
std::string ReadName(std::span<const Byte> raw) {
    auto end=std::find(raw.begin(),raw.end(),0);
    if(end==raw.begin() || std::any_of(end,raw.end(),[](Byte b){return b!=0;})) throw Fault(ErrorKind::Invalid,"invalid name padding");
    auto result=std::string(raw.begin(),end);
    if(!ValidUtf8(result))throw Fault(ErrorKind::Invalid,"invalid UTF-8 name");
    return result;
}
Bytes Prefix(const Field& h) {
    if(h.Gemstone.empty() || !std::all_of(h.Gemstone.begin(),h.Gemstone.end(),[](unsigned char c){return c>='A'&&c<='Z';}))
        throw Fault(ErrorKind::Invalid,"gemstone must be uppercase ASCII");
    Bytes bytes;
    auto gemstone=Name<8>(h.Gemstone);
    auto field=Name<16>(h.FieldName);
    auto currency=Name<16>(h.CurrencyName);
    Append(bytes,gemstone); Append(bytes,field);Append(bytes,currency);AppendU32(bytes,h.Mass);
    return bytes;
}
}
Field Field::New(std::string gemstone,std::string name,std::string currency,std::uint64_t mass,Key firstParticipant) {
    if(mass>UINT32_MAX)throw Fault(ErrorKind::Overflow,"Field Mass exceeds 4 bytes");
    Field h{std::move(gemstone),std::move(name),std::move(currency),static_cast<std::uint32_t>(mass),firstParticipant,{}};
    // Field identity is an independent random public address, not a
    // permanent derivation from the first participant.
    h.FieldAddress=RandomKey();
    return h;
}
Field Field::Amber(std::string name,std::string currency,std::uint64_t mass,Key firstParticipant) {
    return New("AMBER",std::move(name),std::move(currency),mass,firstParticipant);
}
std::array<Byte,FieldBytes> Field::EncodeUnchecked() const {
    const auto prefix=Prefix(*this); // immutable public definition; no birth identity
    std::array<Byte,FieldBytes> out{};
    // Gem 8 | Field Name 16 | Currency 16 | Mass 4 | Field Address 32.
    std::copy_n(prefix.begin(),44,out.begin());
    std::copy(FieldAddress.begin(),FieldAddress.end(),out.begin()+44);
    return out;
}
void Field::ValidateIdentity() const {
    (void)Prefix(*this); // canonical names, gem, fixed widths
    if(FieldAddress==Hash{})
        throw Fault(ErrorKind::Invalid,"Field address cannot be zero");
}
std::array<Byte,FieldBytes> Field::Encode() const {
    ValidateIdentity();
    return EncodeUnchecked();
}
Field Field::Decode(std::span<const Byte> bytes) {
    if(bytes.size()!=FieldBytes)throw Fault(ErrorKind::Invalid,"Field definition must be 76 bytes");
    Reader r(bytes);
    auto gemstone=ReadName(r.Slice(8)),name=ReadName(r.Slice(16));
    auto currency=ReadName(r.Slice(16));auto mass=r.U32();
    const auto address=r.Take<32>();r.Finish();
    Field h{std::move(gemstone),std::move(name),std::move(currency),mass,{},address};
    // Birth identity is deliberately absent from a received Field definition.
    return h;
}
}
