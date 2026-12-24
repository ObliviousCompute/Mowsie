#pragma once
#include "Relic/Shell/Prism/Prism.hpp"
#include "Relic/Core/Horizon/Capture/Capture.hpp"
#include <variant>
namespace Relic {
// Authenticated private Worm/Scale outcomes.
// Observer receives typed outcomes, not plaintext packets or crypto decisions.
struct WormEvent {
    enum class Kind { OtherPacket, Ignored, Invited, Updated, Blocked, Full, Rejected };
    Kind Type=Kind::OtherPacket;
    Core::Key Address{};
    std::string Name{};
    std::string Reason{};
};

// One shared public/economic datagram entrance for Mowsie and headless Relic.
// Classification/structural checks are not global coordination: the attached
// Core::Horizon independently decides what economic evidence is admissible.
struct EvidenceEvent {
    enum class Kind { OtherPacket, Heartbeat, Fragment, Economic, Rejected };
    Kind Type=Kind::OtherPacket;
    std::optional<Core::Outcome> EconomicOutcome;
    std::optional<Core::Hash> StartingField;
    std::size_t ReassembledBytes=0;
    std::string Reason{};
    std::optional<Core::Hash> EconomicField{};
    std::optional<Heartbeat> Beat{};
    bool Snapshot=false; // complete Singularity, including a failed admission
};

class Refract;
class FocusOrigins;
enum class DatagramKind { Pending, Invalid, Fragment, DiminishedArc, Heartbeat, Arc, Quark, AntiMatter, Scale, Worm, Snapshot, Blink };
class PreparedDatagram {
    friend class Shard;friend class Focus;friend class Refract;
    DatagramKind Kind=DatagramKind::Pending;
    std::optional<Core::Hash> Fingerprint;
    // A single packet can hold a heartbeat, an authenticated Worm, or a decoding error.
    std::variant<std::monostate,Heartbeat,Worm,std::string> Parsed;
};
using Encounter=std::variant<std::monostate,WormEvent,EvidenceEvent>;
class Shard {
    friend class Refract;friend class Prism;
    struct Intake;
    void Prepare(PreparedDatagram& result,std::span<const Core::Byte> bytes,const Origin& from) const;
    void Authenticate(PreparedDatagram& result,std::span<const Core::Byte> bytes) const;
    Encounter Collect(Refract& wire,std::span<const Core::Byte> bytes,const Origin& from,const PreparedDatagram& prepared);
    EvidenceEvent Economic(Prism& prism,Focus& focus,std::span<const Core::Byte> bytes,
        const Origin* from=nullptr,Refract* transport=nullptr,const PreparedDatagram* prepared=nullptr,
        std::shared_ptr<const FocusOrigins> origins={});
};
}
