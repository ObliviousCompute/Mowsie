#include "Relic/Core/Horizon/Trace/Trace.hpp"
#include <algorithm>
#include <utility>
namespace Core {
namespace {
constexpr std::size_t FingerprintBytes=32;
Hash Fingerprint(std::span<const Byte> canonical) {
    return Digest("OC:SINGULARITY:STATE:1",canonical);
}
}
Hash SnapshotFingerprint(const Singularity& state) {
    return Fingerprint(state.CanonicalBytes());
}
Bytes SnapshotWire(const Singularity& state,std::optional<Hash> prepared) {
    state.Validate();
    const Bytes canonical=state.CanonicalBytes();
    if(canonical.size()<StateHeaderBytes)throw Fault(ErrorKind::Invalid,"short canonical Singularity");
    const Hash hash=prepared ? *prepared : Fingerprint(canonical);
    Bytes wire;wire.reserve(canonical.size()+FingerprintBytes);
    Append(wire,std::span<const Byte>(canonical).first(StateHeaderBytes));
    Append(wire,hash);
    Append(wire,std::span<const Byte>(canonical).subspan(StateHeaderBytes));
    if(wire.size()>MaxSnapshotBytes)throw Fault(ErrorKind::Invalid,"snapshot exceeds wire limit");
    return wire;
}
ParsedSnapshot ParseSnapshot(std::span<const Byte> bytes) {
    if(bytes.size()<StateHeaderBytes+FingerprintBytes+StringBytes || bytes.size()>MaxSnapshotBytes)
        throw Fault(ErrorKind::Invalid,"invalid Singularity snapshot length");
    const auto head=bytes.first(StateHeaderBytes);
    const auto claimed=bytes.subspan(StateHeaderBytes,FingerprintBytes);
    const auto rest=bytes.subspan(StateHeaderBytes+FingerprintBytes);
    Bytes canonical;canonical.reserve(bytes.size()-FingerprintBytes);
    Append(canonical,head);Append(canonical,rest);
    const Hash actual=Fingerprint(canonical);
    if(!std::equal(actual.begin(),actual.end(),claimed.begin()))
        throw Fault(ErrorKind::Invalid,"Singularity fingerprint mismatch");
    Singularity state=Singularity::DecodeUnverified(canonical);
    if(state.CanonicalBytes()!=canonical)
        throw Fault(ErrorKind::Invalid,"noncanonical Singularity encoding");
    return {std::move(state),actual};
}
}
