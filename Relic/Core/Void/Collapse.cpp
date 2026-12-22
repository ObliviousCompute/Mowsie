#include "Relic/Core/Void/Void.hpp"
#include <type_traits>
#include <utility>

namespace Core {
bool Void::PrepareCollapse(const Position& local, Singularity& candidate) const {
    if(!candidate.FieldDefinition.SameDefinition(local.Current.FieldDefinition))
        throw Fault(ErrorKind::Invalid,"Collapse cannot cross Fields");
    // Signed healthy zeros now survive normal Quark admission. Only unsigned
    // zero placeholders (never valid standalone public Strings) are removed.
    for(auto it=candidate.Strings.begin();it!=candidate.Strings.end();) {
        if(candidate.IsBirthState(it->first) || it->second.Salt!=0 || candidate.Frozen(it->first) ||
           it->second.Receipt) {++it;continue;}
        it=candidate.Strings.erase(it);
    }
    candidate.ValidateEconomic();
    return !candidate.SameCanonical(local.Current);
}
// Compute both cached properties before touching the realized position.
// Parallel preparation joins before the owning admission stage commits.
Void::Position Void::Realize(Singularity&& state) {
    static_assert(std::is_nothrow_move_assignable_v<Position>);
    const auto bytes = state.CanonicalBytes();
    return {std::move(state), Digest("OC:SINGULARITY:STATE:1", bytes), bytes.size()};
}

bool Void::Collapse(Position& local, Singularity& candidate) {
    if (!PrepareCollapse(local, candidate)) return false;
    local = Realize(std::move(candidate));
    return true;
}

Change Void::Collapse(Position& local, Prepared&& prepared) {
    if (prepared.State) local = Realize(std::move(*prepared.State));
    return std::move(prepared.Result);
}
}
