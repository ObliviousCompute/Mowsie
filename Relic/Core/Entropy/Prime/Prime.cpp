#include "Relic/Core/Entropy/Prime/Prime.hpp"
#include "Relic/Core/Occlusions/Occlusions.hpp"
#include "Relic/Core/Void/Singularity/Singularity.hpp"
#include <utility>

namespace Core {
Singularity Prime::Create(Field definition) {
    Occlusions::ValidateGemstone(definition.Gemstone);
    (void)definition.Encode();
    if(definition.BirthIdentity==Key{})
        throw Fault(ErrorKind::Invalid,"Field creation requires a first participant");
    const Key first=definition.BirthIdentity;
    definition.BirthIdentity={}; // not retained in the Field after genesis
    Singularity state{};
    state.FieldDefinition=std::move(definition);
    state.Strings.emplace(first,String{first,state.FieldDefinition.Mass});
    state.Validate();
    return state;
}
}
