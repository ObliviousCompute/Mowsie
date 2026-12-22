#pragma once
#include "Relic/Core/Void/Singularity/Singularity.hpp"
#include <map>
#include <optional>

namespace Core {
enum class Event { Advanced, Duplicate, EvidenceOnly, Collapsed, Deferred };
struct Change {
    Event Result=Event::EvidenceOnly;
    std::string Reason;
};

struct Horizon;
// One medium per Horizon. Each Arc addresses an independent realization.
struct Void {
    struct Position {
        Singularity Current;
        Hash Fingerprint;
        std::size_t CanonicalSize;
    };
private:
    friend struct Horizon;
    friend class Shard;
    std::map<Hash, Position> Positions;

    // Only Horizon and its Shards may place or advance authenticated evidence.
    struct Prepared { Change Result; std::optional<Singularity> State; };
    static Position Realize(Singularity&& state);
    void Place(Singularity state);
    std::optional<Prepared> Evaluate(const Position& local, const Quark& q) const;
    Change ObserveQuark(Position& local, const Quark& q);
    Change ObservePair(Position& local, const AntiMatter& pair);
    Change ObserveCompact(Position& local, const CompactAntiMatter& proof);
    Change ObserveSingularity(Position& local, const Singularity& state);
    bool PrepareCollapse(const Position& local, Singularity& working) const;
    bool Collapse(Position& local, Singularity& working);
    Change Collapse(Position& local, Prepared&& prepared);
};
}
