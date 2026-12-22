#pragma once
#include "Relic/Core/Void/Singularity/Singularity.hpp"
#include <set>

namespace Core {
// Amber's isolated, single-use scratch surface. Inspired by Byzantium's
// Underworld/Trance: dissolve provably linked downstream effects first,
// validate the complete candidate, and only then commit at Void::Collapse.
// No historical ledger is constructed and no conflicting child is paid.
class DarkMatter {
public:
    explicit DarkMatter(const Singularity& original): Scratch(original) {}
    bool Revoke(const Quark& applied,const CompactAntiMatter& proof);
    // Dream-inspired one-hop sampling of forward Continuums from a complete
    // Singularity. Incorporate all independently provable advancements on one
    // scratch surface, never importing an unverified economic leaf wholesale.
    std::size_t Scry(const Singularity& incoming,const std::set<Key>& denied={});
    Singularity Finish();
private:
    // Preserve every innocent signed frontier; defer if Flux prevents reversal.
    void Unwind(const Quark& applied);
    Singularity Scratch;
};
}
