#include "Relic/Core/Void/Strings/Strings.hpp"
#include <algorithm>

namespace Core {
void String::Encode(Bytes& dest) const {
    // Exactly 256 bytes of signed Quark body (no Arc), or an unsigned key anchor.
    // All-zero sender key distinguishes the unsigned genesis anchor.
    if(Receipt)Append(dest,Receipt->Wire());
    else {
        std::array<Byte,QuarkBytes> anchor{};
        std::copy(PublicKey.begin(),PublicKey.end(),anchor.begin()+32);
        Append(dest,anchor);
    }
    AppendU32(dest,Salt);
}
String String::DecodeUnverified(Reader& r,const Hash& field) {
    String entry;
    auto raw=r.Slice(QuarkBytes);
    const bool unsignedAnchor=std::all_of(raw.begin(),raw.begin()+32,[](Byte b){return b==0;});
    if(unsignedAnchor){
        entry.PublicKey={};std::copy_n(raw.begin()+32,32,entry.PublicKey.begin());
        if(std::any_of(raw.begin()+64,raw.end(),[](Byte b){return b!=0;}))
            throw Fault(ErrorKind::Invalid,"noncanonical unsigned String anchor");
    }else{
        entry.Receipt=Quark::DecodeUnverified(raw,field);
        entry.PublicKey=entry.Receipt->Sender;
    }
    entry.Salt=r.U32();
    return entry;
}
void String::ValidateEconomic(const Hash& field) const {
    // All metadata fields have native 32-bit widths in this wire version.
    if(Receipt && (Receipt->FieldAddress!=field || Receipt->Sender!=PublicKey))
        throw Fault(ErrorKind::Invalid,"String signed receipt mismatch");
}

}
