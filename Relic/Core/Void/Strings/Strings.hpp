#pragma once
#include "Relic/Core/Entropy/Quark/Quark.hpp"
#include <optional>

namespace Core {
inline constexpr std::size_t StringBytes=260;
struct String {
    Key PublicKey{};
    std::uint32_t Salt=0;
    std::optional<Quark> Receipt;
    String()=default;
    String(Key key,std::uint64_t salt) : PublicKey(key) {
        if(salt>UINT32_MAX)throw Fault(ErrorKind::Overflow,"String Mass exceeds 4 bytes");
        Salt=static_cast<std::uint32_t>(salt);
    }
    void Encode(Bytes& destination) const;
    static String DecodeUnverified(Reader& r,const Hash& field);
    void ValidateEconomic(const Hash& field) const;
};
}
