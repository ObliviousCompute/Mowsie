#pragma once
#include "Relic/Core/Entropy/AntiMatter/AntiMatter.hpp"
#include "Relic/Core/Void/Singularity/Singularity.hpp"
#include <string_view>
namespace Core {
struct Amber {
    static Hash ExpectedParent(const Singularity& state,const Key& sender);
    static const Quark* PrimeFunding(const Singularity& state,const Key& recipient);
    static bool PrimeFits(const Singularity& state,const Quark& q);
    static const Quark* InvitationFor(const Singularity& state,const Key& recipient);
    static const Quark* AcceptanceFunding(const Singularity& state,const Quark& q);
    static bool InvitationFits(const Singularity& state,const Quark& q);
    static void AcceptQuark(Singularity& state,const Quark& q);
    static bool ReplacementFits(const Singularity& current,const Singularity& incoming,const std::vector<Key>& protectedFrontiers,bool purge);
    static void ReconcileCompact(Singularity& state,const CompactAntiMatter& proof);
};
struct Calcite : Amber {};
struct Occlusions {
    static void ValidateGemstone(std::string_view name);
    static Hash ExpectedParent(const Singularity& state,const Key& sender);
    static const Quark* PrimeFunding(const Singularity& state,const Key& recipient);
    static bool PrimeFits(const Singularity& state,const Quark& q);
    static const Quark* InvitationFor(const Singularity& state,const Key& recipient);
    static bool InvitationFits(const Singularity& state,const Quark& q);
    static void AcceptQuark(Singularity& state,const Quark& q);
    static bool ReplacementFits(const Singularity& current,const Singularity& incoming,const std::vector<Key>& protectedFrontiers,bool purge);
    static void ReconcileCompact(Singularity& state,const CompactAntiMatter& proof);
};
}
