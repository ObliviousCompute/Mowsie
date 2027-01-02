#pragma once
#include "Relic/Inlay/Hex/Hex.hpp"
#include <algorithm>
#include <array>
#include <variant>
#include <chrono>
#include <optional>
#include <string>
#include <vector>
#include <map>
#include <ranges>
#include <utility>
#include <cstddef>
#include <memory>
#include <filesystem>
#include "Relic/Inlay/Covet/Covet.hpp"
#include <cstdint>
#include <span>
#include "Relic/Core/Horizon/Capture/Capture.hpp"
#include <set>

namespace Relic::Arcs {
inline constexpr std::size_t FullBytes=Core::Key{}.size(), BeveledBytes=16;
constexpr bool Full(std::span<const Core::Byte> arc){return arc.size()==FullBytes;}
constexpr bool Matches(std::span<const Core::Byte> prefix,const Core::Key& arc){
    return prefix.size()==BeveledBytes && std::equal(prefix.begin(),prefix.end(),arc.begin());
}
}

namespace Relic {
class Prism;
class Focus;
class Refract;
struct EvidenceEvent;
struct FieldStates {
    std::vector<Core::Hash> Fields;
    std::vector<std::string> Rejected;
};
// One fixed 1,100-byte signed, encrypted Worm state.
// 32 Ed25519 group public key | 64 signature | 2-byte Birth epoch | 2-byte Age | 24 nonce |
// 960 encrypted conversation bytes | 16 Poly1305 tag.
// A participant holding the shared seed can sign; the public signature proves
// possession of the GROUP secret, not which human authored a message.
struct Worm {
    static constexpr std::size_t Size=1100;
    static constexpr std::size_t PlainBytes=960;
    static_assert(32+64+4+24+PlainBytes+16==Size);
    Core::Key Address{};
    Core::Signature Signature{};
    std::uint16_t Birth=0, Age=0;
    static constexpr std::uint16_t ExpiredAge=UINT16_MAX;
    bool operator==(const Worm&) const = default;
    std::chrono::seconds Remaining() const {return std::chrono::seconds(ExpiredAge-Age);}
    std::array<Core::Byte,24> Nonce{};
    std::array<Core::Byte,PlainBytes> Cipher{};
    std::array<Core::Byte,16> Tag{};
    std::array<Core::Byte,Size> Wire() const;
    Core::Bytes SigningMessage() const;
    void Verify() const;
    static Worm Decode(std::span<const Core::Byte> bytes); // verifies group Ed25519 signature
    static Worm DecodeStructure(std::span<const Core::Byte> bytes); // untrusted; MUST Verify before use
    bool Live(Hex::Wall::time_point now=Hex::Wall::now()) const {return Age!=ExpiredAge && Hex::InEpoch(Birth,now);}
};


// Scale notices are local history only.
enum class WormKind : std::uint8_t {Text=0,Facet=1,Scale=2,Binary=4};
struct WormMessage {
    std::array<Core::Byte,8> SenderPrefix{};
    WormKind Kind=WormKind::Text;
    std::array<Core::Byte,4> TailID{}; // presentation dedup, never a Worm authority
    Core::Bytes Payload;
    bool operator==(const WormMessage&) const = default;
};
// [usedBytes|0x8000:2] + repeated [sender:8, kind:1, TailID:4, len:2, payload],
// followed by RANDOM padding. Completes one fixed-size 960-byte plaintext.
std::array<Core::Byte,Worm::PlainBytes> EncodeWormMessages(std::span<const WormMessage> messages);
std::vector<WormMessage> DecodeWormMessages(std::span<const Core::Byte> plaintext);
struct Attune;
// Public roster metadata accompanies Relic-owned Scales. Observer renders the
// information, but never stores the private session secret or rolling messages.
struct WormRecord {
    Core::Key Address{},PeerArc{},Owner{}; // Spawn receiving or creating this conversation
    std::string Name,Peer;
    bool Incoming=false;
};

// A route and its observed source share one six-byte, network-order value.
// Text is reserved for human input, persistence and display.
struct Origin {
    std::array<Core::Byte,6> Bytes{};
    auto operator<=>(const Origin&) const = default;
    Origin() = default;
    Origin(const std::string& address, std::uint16_t port);
    std::uint16_t Port() const {return static_cast<std::uint16_t>((Bytes[4]<<8)|Bytes[5]);}
    bool Specified() const {return Bytes[0] || Bytes[1] || Bytes[2] || Bytes[3];}
    static std::optional<Origin> Pack(const Origin& endpoint);
    struct Coordinates {std::string Address; std::uint16_t Port;};
    Coordinates Unpack() const;
    std::string Text() const;
};
static_assert(sizeof(Origin)==6);

struct Heartbeat {
    static constexpr std::size_t ScribeBytes=49;
    Core::Key Arc{};
    std::string Name;
    std::optional<std::uint8_t> Utilization;
    bool Valid() const { return Arc != Core::Key{} && (!Utilization || (*Utilization<=100 && Core::ValidPublicName(Name))); }
    Core::Bytes Wire() const;
    static std::optional<Heartbeat> Decode(std::span<const Core::Byte> bytes);
};
enum class Mode : std::uint8_t { Transient, Retained, Blocked };
enum class FacetKind : std::uint8_t { Unknown, Mowsie, Scribe, Worm, Field };

class Prism {
public:
    static constexpr auto Reachability=Hex::Flux<3>, Discovery=Reachability;
    static constexpr auto FacetLifetime=Hex::Flux<2>, ScaleLifetime=FacetLifetime;
    static constexpr std::size_t FacetLimit=4096, DefaultOriginLimit=10;
    using Clock=Hex::Clock;
    using Time=Clock::time_point;
    explicit Prism(Covet& custody):Custody(custody){}
    Prism(const Prism&)=delete;
    Prism& operator=(const Prism&)=delete;
    bool Selected(const Core::Key& key) const {return (!SelfArc || key!=*SelfArc) && State(key)==Mode::Retained && Classification(key)==FacetKind::Scribe;}
    // Merit retains an identity. A local reservation additionally holds a
    // seat. Automatic seats are a projection, never a profile preference.
    struct Seat {
        Core::Key Arc;
        std::optional<Origin> Route;
        bool Reserved, Live;
    };
    static constexpr std::size_t DefaultShell=5, MaxShell=10;
    bool Reserved(const Core::Key& key) const;
    bool ShellBlocked(const Core::Key& key) const;
    // Optional legacy policy; both Observers now use the stored seat limit.
    void UseOriginsForShell(){ShellUsesOrigins=true;}
    std::size_t ShellCapacity() const {return ShellUsesOrigins?OriginLimit:ShellLimit;}
    std::vector<Seat> Shell(Time now=Clock::now()) const;
    std::vector<Core::Key> PinnedShards() const;
    std::size_t SetCapacity() const {return ShardLimit;}
    bool SaveMemory(const std::filesystem::path& file) const;
    void LoadMemory(const std::filesystem::path& file);
    std::optional<Origin> ScribeEndpoint(const Core::Key& key) const;
    enum class Projection { Selected, Presence };
    std::vector<Origin> Morph(Projection scope=Projection::Selected) const;
    std::size_t OriginCapacity() const {return OriginLimit;}
    void SetShardCapacity(std::size_t count){ShardLimit=std::clamp<std::size_t>(count,1,32);RefreshSet();}
    bool Allows(const Origin& from,Time now=Clock::now()) const;
    bool Renew(const Origin& from,Time now=Clock::now());
    bool ReceiveHeartbeat(const Heartbeat& beat,const Origin& from,Time now=Clock::now());
    bool HasHeartbeat(const Core::Key& arc,const Origin& from,Time now=Clock::now()) const;
    bool Resolved(const Core::Key& arc) const;
    FacetKind Classification(const Core::Key& arc) const;
    Heartbeat Pulse(const Core::Key& arc) const;
    void SetSelfHeartbeat(const Heartbeat& beat);
    bool Dissolved(const Core::Key& arc,Time now) const;
    unsigned Saturation() const {return static_cast<unsigned>(std::min<std::size_t>(100,100*Size()/OriginLimit));}
    void SetOriginCapacity(std::size_t count);
    bool ScribeOn() const {return Enabled;}
    void SetScribe(bool on) {Enabled=on;}

    void SetName(const Core::Key& arc,std::string name);
    const std::string* NameFor(const Core::Key& arc) const;
    auto Named() const {
        return Facets | std::views::filter([](const auto& e){return !e.second.Text.empty();})
            | std::views::transform([](const auto& e){return std::pair<const Core::Key&,const std::string&>{e.first,e.second.Text};});
    }
    bool Etch(const Core::Key& arc,const Origin& from,Time now=Clock::now());
    std::vector<Origin> Morph(const Core::Key& arc,std::span<const Origin> selected={}) const;
    std::vector<Origin> Find(const Core::Key& arc,Time now=Clock::now()) const;
    bool Sweep(Time now=Clock::now());
    void ForgetField(const Core::Hash& field);
    bool Blocked(const Core::Key& arc) const;
    bool Pinned(const Core::Key& arc) const;
    Mode State(const Core::Key& arc) const;
    void SetInterest(const Core::Key& arc,Mode state,Time now=Clock::now());
    auto Scribes() const {return Facets | std::views::filter([](const auto& e){return e.second.Kind==FacetKind::Scribe;}) | std::views::transform([](const auto& e){return e.first;});}
    bool Contains(const Core::Key& arc) const {return Facets.contains(arc);}
    bool Seek(const Core::Key& arc,const Origin* from=nullptr,Time now=Clock::now());
    bool Seeking(const Core::Key& arc,Time now=Clock::now()) const;
    void ExtendSearch(const Core::Key& arc,Time now=Clock::now());
    std::set<Origin> Resolve(const Core::Key& arc,Time now=Clock::now());
    bool WantsField(const Core::Key& arc,Time now=Clock::now()) const;
    bool Queue(const Core::Key& arc,Core::Bytes bytes,Time now=Clock::now());
    std::vector<Core::Bytes> Drain(const Core::Key& arc);
    void Touch(const Core::Key& arc,Time now=Clock::now());
    void RefreshSet(){Core.SetCapacity(SetCapacity());}
    bool HasField(const Core::Hash& field) const {return Core.Fields().contains(field);}
    bool AwaitingReplacement(const Core::Hash& field) const {return Core.AwaitingReplacement(field);}
    std::vector<Core::Hash> FieldArcs() const;
    struct FieldView {std::string Name,Currency;std::uint64_t Mass,Held;std::size_t Strings;};
    FieldView Describe(const Core::Hash& field) const;
    std::uint64_t Balance(const Core::Hash& field,const Core::Key& owner) const;
    bool ShouldRetain(const Core::Hash& field) const;
    bool ContinuumPending(const Core::Hash& field) const;
    Core::Packet FieldEvidence(const Core::Hash& field) const;
    Core::Hash PrimeField(Core::Field field);
    const PersonalCell& Personal(Core::Hash field,Core::Key owner);
    Core::Outcome Activate(Core::Hash field);
    unsigned Continuum(const Core::Hash& field,const Core::Key& owner) const;
    bool Purging(const Core::Hash& field) const;
    void RequestReplacement(Core::Hash field,bool purge,std::optional<Core::Key> owner={});
    // Public realized view; also used by non-Observer fixtures.
    static PersonalCell ReadPersonal(const Core::Void::Position& field,Core::Key owner);
    EvidenceEvent CollectEconomic(Focus& focus,std::span<const Core::Byte> bytes);
    void SaveFieldState(const std::filesystem::path& folder,const Core::Hash& field) const;
    FieldStates RestoreFieldStates(const std::filesystem::path& folder);
    std::size_t Size(Time now=Clock::now()) const {
        return static_cast<std::size_t>(std::ranges::count_if(Origins,[now](const auto& item){return now<item.second;}));
    }
    std::size_t FacetCount() const {return Facets.size();}
    bool RememberScale(const Relic::Scale& packet,bool personal,Time now=Clock::now(),const Origin* from=nullptr);
    std::vector<Relic::Scale> Invites(const Core::Key& worm,bool pendingOnly=false) const;
    bool Related(const Core::Key& arc) const;
    bool Familiar(const Core::Key& arc,const Origin& source) const;
    bool Relevant(const Core::Singularity& state,const Origin& source) const;
    void EtchRecipient(const Core::Quark& q);
    const Worm* FindWorm(const Core::Key& arc,Time now=Clock::now()) const;
    bool KillWorm(const Core::Key& arc);
    void HealCache(Time now=Clock::now());
    static Core::Key Prefix(std::span<const Core::Byte> bytes);
    static constexpr std::size_t PrivateWormLimit=64;
    struct Published {Worm Packet;std::vector<WormMessage> Messages;};
    std::vector<Relic::WormRecord> Records() const;
    auto Worms() const {return std::as_const(Custody.Scales) | std::views::keys;}
    std::size_t WormCount() const noexcept;
    bool HasWorm(const Core::Key& address) const noexcept;
    std::vector<Core::Key> ExpireWorms(Hex::Wall::time_point now=Hex::Wall::now());
    const Covet::Scale* ScaleFor(const Core::Key& address) const noexcept;
    struct Tail {Core::Key Arc;std::variant<Core::Quark,WormMessage,Core::CompactAntiMatter> Evidence;};
    static constexpr std::size_t TailLimit=100;
    const std::vector<Tail>& Tails() const {return History;}
    void SetTailCapacity(std::size_t count);
    std::vector<Tail> CurrentTails(const Core::Key& arc,std::span<const Core::Key> ours) const;
    std::optional<std::vector<WormMessage>> MessagesFor(const Core::Key& address) const;
    void ForgetTails(const Core::Key& arc);
    void ScaleNotice(const Core::Key& address,const Core::Key& sender);
    bool Accept(Relic::OpenedWorm opened);
    Core::Key CommitCreated(Relic::PreparedWorm prepared,const Core::Key& recipient,std::string recipientName);
    bool Merge(const Worm& state);
    Worm Snapshot(const Core::Key& address);
    Published Prepare(const Core::Key& address,WormMessage message);
    void Commit(const Core::Key& address,Published update);
    // Transient edge signal for observers, never part of economic state.
    std::uint64_t FieldRevision() const {return fieldRevision;}
private:
    std::uint64_t fieldRevision=0;
    Core::Horizon Core;
    Core::Outcome Apply(Core::Phase evidence,bool projected);
    friend struct Relic::Attune;
    friend class Refract;
    friend class Shard;
    bool MergeVerified(const Worm& state);
    friend class Relic::Covet;
    void ClearWormFacet(const Core::Key& arc);
    void Persist(bool credentials=true) const;
    bool Known(const Core::Key& arc,const WormMessage& message) const;
    void Assign(const Core::Key& arc,WormMessage& message,std::span<const WormMessage> current={}) const;
    bool RememberMessage(const Core::Key& arc,const WormMessage& message);
    static Core::Bytes EncodeTail(const Tail& tail);
    Core::Bytes EncodeTails() const;
    void DecodeTails(std::span<const Core::Byte> bytes);
    Core::Hash AdmitSavedField(std::span<const Core::Byte> bytes,std::string_view expected);
    std::vector<Tail> History;
    std::size_t TailCapacity=TailLimit;
    Relic::Covet& Custody;
    struct Head {Worm Packet;Time Line,Limit;};
    void Store(const Core::Key& arc,Covet::Scale scale,bool restoring=false);
    std::vector<WormMessage> Rolling(const Core::Key& arc,Covet::Scale& scale);
    std::vector<Core::Key> Match(std::span<const Core::Byte> prefix) const;
    // Private view and persistence only. Network callers use FindWorm.
    const Worm* LocalHead(const Core::Key& arc,Time now=Clock::now()) const;
    void RestoreHead(const Worm& state);
    enum class Source { Remote, Local, Restore };
    void StoreHead(const Worm& state,Source source=Source::Remote);
    using Seed=std::map<Origin,Time>; // Absolute local lease deadlines.
    struct ScaleEntry {Relic::Scale Packet;bool Personal;Time Line;bool Pending;};
    struct Data {
        std::map<Core::Hash,ScaleEntry> Scales;
        std::unique_ptr<Head> WormHead;
        Time Invitation{};
        std::vector<Core::Bytes> Particles;
        std::map<Core::Key,PersonalCell> Personal;
        std::optional<Core::Hash> FieldFingerprint;
        std::optional<std::pair<Core::Key,unsigned>> Purge;
    };
    struct Facet {
        std::string Text;
        Mode Flag=Mode::Transient;
        Mode ShellMode=Mode::Transient;
        std::optional<Origin> LastRoute;
        FacetKind Kind=FacetKind::Unknown;
        Time EtchedUntil=Time::min(); // Local public reference, independent of a relay cache lease.
        Time Line=Time::min();
        Seed List;
        struct HeartbeatOrigin {std::optional<std::uint8_t> Utilization;Time Line;};
        std::map<Origin,HeartbeatOrigin> Heartbeats;
        std::set<Origin> Remembered;
        Data Type;
    };
    // The last automatic occupants, not a second lease or a Merit flag.
    std::vector<Core::Key> TransientSeats;
    void RefreshShell(Time now);
    bool ShellUsesOrigins=false;
    std::size_t ShellLimit=DefaultShell;
    bool RenewOrigin(const Origin& origin,Time now);
    std::optional<Origin> LiveRoute(const Facet& facet,Time now) const;
    std::size_t OriginLimit=DefaultOriginLimit, ShardLimit=1;
    Time DirectoryDue=Time::max();
    void MarkDirectory(Time now){if(DirectoryDue==Time::max())DirectoryDue=Custody.Incremental()?now:now+Hex::Flux<5>;}
    const Core::Key* ScribeAt(const Origin& origin, Time now) const;
    Seed Origins;
    bool Fits(const Core::Key& field,std::size_t bytes) const;
    bool Live(const Origin& origin, Time now) const;
    static void Expire(Seed& leases,Time now);
    Seed BlinkProbes; // Transient suppression only. Never a route or a Facet.
    Seed BlinkAnnouncements;
    // A cursor is neither a learned route nor a claim that the probe succeeded.
    // Keep it past the 65.536 s send cooldown, never across a restart.
    struct Referral {Origin Last;Time Until;};
    std::map<Origin,Referral> BlinkTurns;
    void TrimBlinks(Time now);
    std::vector<Origin> Candidates(Time now) const;
    std::vector<Origin> Bootstrap; // Initial coordinates, not observed leases.
    void TrimOrigins();
    bool Enabled=false;
    std::optional<Core::Key> SelfArc;
    std::map<Core::Key,Facet> Facets;
    static constexpr std::size_t ScaleLimit=128;
    static constexpr std::ptrdiff_t WormLimit=128;
    using BevelArc=std::array<Core::Byte,Arcs::BeveledBytes>;
    static BevelArc Diminish(const Core::Key& arc);
    struct Bevel {Time Line;std::map<Core::Key,std::set<Origin>> Requests;};
    std::map<BevelArc,Bevel> Bevels;
    static void Embed(Data& data,Time now);
    bool Alive(const Head& head,Time now) const;
    void PruneScales(Time now);
    std::size_t ScaleCount() const;
    static Core::Hash ScaleFingerprint(const Relic::Scale& packet){return Core::Digest("OC:SCALE:CACHE:1",packet.Wire());}
    Facet* Ensure(const Core::Key& arc,Time now,bool personal=false);

};

}
