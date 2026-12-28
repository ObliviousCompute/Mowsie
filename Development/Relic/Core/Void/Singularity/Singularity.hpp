#pragma once
#include "Relic/Core/Entropy/Field/Field.hpp"
#include "Relic/Core/Entropy/AntiMatter/AntiMatter.hpp"
#include "Relic/Core/Void/Strings/Strings.hpp"
#include <map>
#include <optional>
#include <set>
namespace Relic {template<class Machine> class Set;}
namespace Core {
class Shard;
inline constexpr std::size_t StateHeaderBytes=FieldBytes+4; // Field + conserved Escrow
inline constexpr std::size_t MaxStrings=100000;
inline constexpr std::size_t MaxSnapshotBytes=32*1024*1024;

struct Singularity {
    Field FieldDefinition;
    std::uint32_t Escrow=0;
    std::map<Key,String> Strings;
    // Unsettled signed invitations. Their Salt is reserved, not yet credited to
    // the recipient; each Child is unique and remains evidence while unresolved.
    std::map<Hash,Quark> Invitations;
    // Canonical 272-byte cryptographic proof, distinct from economic Salt.
    // A proof with a retained String is unresolved; proof alone is settled.
    std::map<Key,CompactAntiMatter> Annihilations;
    bool Frozen(const Key& key) const {return Annihilations.contains(key);}
    bool Annihilated(const Key& key) const {return Annihilations.contains(key) && !Strings.contains(key);}
    // Cheap invariant checks for an already authenticated scratch candidate.
    void ValidateEconomic() const;
    bool AccountsDeficit(const Key& key,std::uint64_t amount,const Singularity* prior=nullptr) const;
    // Full cryptographic check for ingress, recovery, and external APIs.
    void Validate(Relic::Set<Shard>* machines=nullptr) const;
    // Economic canonical body only: Field and sorted evidence, no fingerprint.
    Bytes CanonicalBytes() const;
    bool SameCanonical(const Singularity& other) const;
    bool Equivalent(const Singularity& other) const;
    // A single unsigned first String exists only at the actual initial state.
    // No identity retains an economic exception after that state advances.
    bool IsBirthState(const Key& key) const;
    std::uint64_t Balance(const Key& key) const;
    const Quark* Latest(const Key& key) const;
    Bytes Encode() const;
    static Singularity Decode(std::span<const Byte> bytes);
    static Singularity DecodeUnverified(std::span<const Byte> bytes);
};
}
