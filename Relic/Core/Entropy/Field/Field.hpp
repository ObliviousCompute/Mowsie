#pragma once
#include "Relic/Inlay/Hex/Hex.hpp"

namespace Core {
inline constexpr std::size_t FieldBytes=76; // immutable Field definition; Escrow belongs to Singularity
struct Field {
    std::string Gemstone;
    std::string FieldName;
    std::string CurrencyName;
    std::uint32_t Mass=0;
    Key BirthIdentity{}; // construction-only; cleared when the initial String is created
    Hash FieldAddress{};
    static Field New(std::string gemstone,std::string name,std::string currency,std::uint64_t mass,Key firstParticipant);
    static Field Amber(std::string name,std::string currency,std::uint64_t mass,Key firstParticipant);
    std::array<Byte,FieldBytes> Encode() const;
    static Field Decode(std::span<const Byte> bytes);
    void ValidateIdentity() const; // stable 32-byte Field ID; no permanent owner
    bool SameDefinition(const Field& other) const {
        return FieldAddress==other.FieldAddress && Gemstone==other.Gemstone &&
               FieldName==other.FieldName && CurrencyName==other.CurrencyName && Mass==other.Mass;
    }
private:
    friend struct Singularity;
    // Canonical bytes of an already authenticated Field, no repeated digest.
    std::array<Byte,FieldBytes> EncodeUnchecked() const;
};
}
