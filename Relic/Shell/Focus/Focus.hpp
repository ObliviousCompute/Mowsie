#pragma once
#include "Relic/Core/Void/Singularity/Singularity.hpp"
#include "Relic/Shell/Prism/Prism.hpp"
#include <memory>
#include <chrono>
#include <cstdint>
#include "Relic/Shell/Focus/Dust.hpp"
#include "Relic/Shell/Shard/Shard.hpp"
#include "Relic/Set/Set.hpp"
#include <map>
#include <optional>
#include <span>
#include <vector>

namespace Relic {
// Exact fragment provenance, scoped to one assembly. One pinned endpoint and
// one bitmap per supplier, never a claim that the supplier owns the whole state.
class FocusOrigins {
public:
    explicit FocusOrigins(std::uint16_t total):Total(total){}
    const std::uint16_t Total;
    bool Sealed() const {return Exact.has_value();}
    FocusOrigins(const FocusOrigins&)=delete;
    FocusOrigins& operator=(const FocusOrigins&)=delete;
    void Mark(std::uint16_t index,const Origin& from,std::size_t limit);
    void Seal(std::span<const Core::Byte> snapshot);
    bool MarkCompleted(std::uint16_t index,std::span<const Core::Byte> payload,const Origin* from,std::size_t limit);
    bool Verified=false;
    const auto& Sources() const {return Suppliers;}
    bool Matches(std::span<const Core::Byte> snapshot) const;
    bool Supplied(std::size_t index,const Origin& origin) const;
private:
    std::optional<Core::Hash> Exact;
    std::vector<Core::Hash> Parts;
    std::map<Origin,std::vector<Core::Byte>> Suppliers;
};
// Transport fragments are NOT economic packets and never occupy Dust.
// Arc chunk wire: "OC85"[4] + Full Field Arc[32] + Fingerprint[0:16] +
// Index:u16be + Total:u16be, followed by up to 1044 arbitrary bytes of a
// complete Singularity byte stream. Fragments are not independently authenticated.
// Fragment boundaries are independent of the 260-byte String and 112-byte header.
class Focus {
public:
    static constexpr std::size_t PendingLimit=32*1024*1024, AssemblyLimit=36, CompletedLimit=64, AssembliesPerField=9;
    static constexpr auto AssemblyLifetime=Prism::Reachability/100;
    static constexpr std::size_t HeaderBytes=56;
    static constexpr std::size_t MaxDatagramBytes=1100, ChunkPayloadBytes=MaxDatagramBytes-HeaderBytes;
    enum class Status {NotChunk, Duplicate, Fresh, Complete, Invalid, Busy};
    struct Result {
        Status State=Status::NotChunk;
        std::optional<Core::Bytes> Snapshot;
        bool Started=false;
        std::shared_ptr<const FocusOrigins> Origins={};
    };
    // Active work is protected; completed provenance rolls off in bounded order.
    Focus(std::size_t maxPendingBytes=PendingLimit,std::size_t maxAssemblies=AssemblyLimit,
          std::size_t maxCompleted=CompletedLimit,std::chrono::microseconds lifetime=AssemblyLifetime)
        :MaxPendingBytes(maxPendingBytes),MaxAssemblies(maxAssemblies),
         MaxCompleted(maxCompleted),Lifetime(lifetime) {}
    void ResizeSet(std::size_t capacity){Machines.Resize(capacity);}
    using Kind=DatagramKind;
    static Kind Classify(std::span<const Core::Byte> bytes,PreparedDatagram* input=nullptr);
    void SetDustWindow(std::size_t count){Encounters.Limit=std::max<std::size_t>(1,count);Encounters.Trim();}
    const FocusOrigins* Provenance(std::span<const Core::Byte> snapshot) const;
    static int Open(const std::string& address,std::uint16_t port);
    static void Close(int socket);
    static std::optional<std::pair<Core::Bytes,Origin>> Read(int socket,std::size_t* wireSize=nullptr);
    static void Write(int socket,std::span<const Core::Byte> bytes,const Origin& destination);
    static bool Framed(std::span<const Core::Byte> bytes);
    static std::vector<Core::Bytes> Split(std::span<const Core::Byte> snapshot);
    Result Receive(std::span<const Core::Byte> bytes, const Origin* from=nullptr,
                   const Core::Horizon* local=nullptr);
    struct Recovery {
        Core::Bytes Snapshot;
        Origin HeaderSource;
        std::shared_ptr<const FocusOrigins> Origins;
    };
    std::vector<Recovery> TakeRecovered();
    // Called periodically, including when no new datagrams arrive. Returns
    // Fields whose incomplete assemblies expired; callers may log diagnostics.
    std::vector<Core::Key> TakeExpired(const Core::Horizon* local=nullptr);
    std::size_t Pending() const {return PendingBytes;}
    std::size_t ActiveAssemblies() const {return Assemblies.size()-Completed();}
    std::size_t ActiveAssemblies(const Core::Key& field) const;
    std::size_t Slots(const Core::Key& field) const;
    void SetSlots(const Core::Key& field,std::size_t count);
    const auto& SlotOverrides() const {return Limits;}
    void Reopen(const Core::Key& field);
    void ForgetSlots(const Core::Key& field){Limits.erase(field);}
    std::size_t Completed() const;
private:
    friend class Prism;
    friend class Refract;
    friend class Shard;
    Set<Shard> Machines;
    struct Key {
        Core::Key Field{};
        std::array<Core::Byte,16> Fingerprint{};
        auto operator<=>(const Key&) const = default;
    };
    using Clock=std::chrono::steady_clock;
    struct Fuse {
        Fuse(std::uint16_t total,Clock::time_point now)
            :Progress(now),Origins(std::make_shared<FocusOrigins>(total)){}
        std::map<std::uint16_t,Core::Bytes> Parts;
        std::size_t Bytes=0;
        Clock::time_point Progress;
        std::shared_ptr<FocusOrigins> Origins;
        // Keep the admission budget in wire bytes even though we store payloads only.
        std::size_t Charge() const {return Bytes+Parts.size()*HeaderBytes;}
    };
    std::map<Key,Fuse> Assemblies;
    std::map<Core::Key,std::size_t> Limits;
    Dust Encounters;
    std::size_t SupplierLimit=100000;
    static Core::Hash Fingerprint(std::span<const Core::Byte> bytes,const PreparedDatagram* prepared=nullptr);
    const Dust::Entry* Verified(std::span<const Core::Byte> bytes);
    std::size_t PendingBytes=0;
    std::size_t MaxPendingBytes;
    std::size_t MaxAssemblies;
    std::size_t MaxCompleted;
    std::chrono::microseconds Lifetime;
    std::vector<Core::Key> ExpiredFields;
    std::vector<Recovery> Recovered;
    void Sweep(Clock::time_point now, const Core::Horizon* local);
    Core::Bytes Parallax(const Key& key, const Fuse& target, const Core::Horizon* local,
                         Core::Bytes& canonical, std::size_t budget) const;
    static bool Matches(const Key& key, std::span<const Core::Byte> snapshot);
    std::shared_ptr<FocusOrigins> Seal(Fuse& entry, std::span<const Core::Byte> snapshot);
    bool EvictCompleted(const Core::Key* field=nullptr);
    void Erase(const Key& key);
    void Trim(const Core::Key& field);
    std::pair<std::shared_ptr<const FocusOrigins>,bool> TrackSnapshot(std::span<const Core::Byte> snapshot,const Origin& from);
    void ApplyVerdict(std::span<const Core::Byte> snapshot,const FocusOrigins* sources,bool valid);
    static Key SnapshotKey(std::span<const Core::Byte> snapshot);
};
}
