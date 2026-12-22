#pragma once
#include "Relic/Core/Entropy/Field/Field.hpp"
#include "Relic/Core/Entropy/Quark/Quark.hpp"
#include <optional>

namespace Core {
struct Singularity;
// Establishes the unsigned initial Field geometry.
struct Prime {
    static Singularity Create(Field definition);
};
}
