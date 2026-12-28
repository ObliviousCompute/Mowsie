#pragma once
#include "Relic/Core/Void/Singularity/Singularity.hpp"
namespace Core {
// Canonical fingerprint over economic bytes only. Void caches it per position.
// Exact canonical state, including Field, Strings, Escrow, Gluon,
// and Annihilation sections. The fingerprint is not part of these bytes.
Hash SnapshotFingerprint(const Singularity& state);
Bytes SnapshotWire(const Singularity& state,std::optional<Hash> prepared={});
struct ParsedSnapshot { Singularity State; Hash ClaimedFingerprint; };
ParsedSnapshot ParseSnapshot(std::span<const Byte> bytes);
}
