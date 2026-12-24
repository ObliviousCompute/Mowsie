#pragma once
#include "Relic/Core/Entropy/Prime/Prime.hpp"
#include "Relic/Core/Void/Void.hpp"
#include <map>
#include <set>
#include <tuple>
#include <deque>
#include <variant>
#include <functional>
#include <type_traits>
#include "Relic/Set/Set.hpp"
#include "Relic/Core/Shard/Shard.hpp"
namespace Core {
struct QuarkMessage {Quark Receipt; std::optional<std::string> Text;};
using Arc=std::array<Byte,ArcBytes>;
inline constexpr std::size_t ArcRequestBytes=32;
struct ArcRequest {Hash Address{};};
struct Packet {
    std::variant<QuarkMessage,AntiMatter,CompactAntiMatter,ArcRequest,Singularity> Content;
    // Transport-only fingerprint, never committed to Void.
    std::optional<Hash> ClaimedFingerprint;
    static Packet QuarkPacket(Quark receipt,std::optional<std::string> text=std::nullopt);
    static Packet AntiMatterPacket(AntiMatter pair);
    static Packet CompactPacket(CompactAntiMatter proof);
    static Packet ArcPacket(Hash address);
    static Packet SingularityPacket(Singularity state,std::optional<Hash> fingerprint={});
    Hash FieldAddress() const;
    bool Proof() const {
        return std::holds_alternative<AntiMatter>(Content) || std::holds_alternative<CompactAntiMatter>(Content);
    }
    Bytes Encode() const;
    // Structural decode only. Packet is NOT authenticated until Horizon::Observe.
    static Packet Decode(std::span<const Byte> bytes,std::optional<Hash> resolvedField={});
};
enum class Notice {NoField,Irrelevant,Advanced,Duplicate,EvidenceOnly,Collapsed,Deferred,ArcAnswered,Dormant,StartingPoint,SnapshotMatched};
struct Outcome {
    Notice Result;
    std::vector<Packet> Outbox;
    std::optional<Hash> Fingerprint;
    std::string Reason;
    bool Progressed() const { return Result == Notice::Advanced || Result == Notice::Collapsed; }
    bool Realized() const { return Progressed() || Result == Notice::StartingPoint; }
    // Deferred and evidence-only outcomes can still carry an admissible proof.
    bool Recordable() const { return Realized() || Result == Notice::EvidenceOnly || Result == Notice::Deferred; }
};
// A fingerprint-relative encounter: immutable authenticated evidence and outward particles.
class Phase {
    friend struct Horizon;friend class Shard;
    Packet Input;
    std::optional<Hash> Bias;
    std::vector<Packet> Particles;
    explicit Phase(Packet packet,std::optional<Hash> bias):Input(std::move(packet)),Bias(bias){}
public:
    const Packet& Evidence() const {return Input;}
    const std::vector<Packet>& Outward() const {return Particles;}
};
struct Horizon {
    const auto& Fields() const { return Medium.Positions; }
    Hash PrimeField(Field definition);
    void ForgetField(const Hash& field){Medium.Positions.erase(field);Replacement.erase(field);}
    // Replacement constraints are public keys, not private identity authority.
    void RequestReplacement(Hash field,bool purge=false,std::vector<Key> protectedFrontiers={}){Replacement.insert_or_assign(field,Acquisition{purge,std::move(protectedFrontiers)});}
    bool AwaitingReplacement(Hash field) const {return Replacement.contains(field);}
    // Direct economic inbox (no transport Dust). Relic owns message retention.
    Outcome Receive(std::span<const Byte> packet);
    // Ordered batch ingress uses the same Shards as single ingress.
    std::vector<Outcome> ReceiveBatch(const std::vector<Bytes>& packets);
    // Borrow exact authenticated particles for this encounter batch only.
    class Batch;
    [[nodiscard]] Batch Prepare(const std::vector<std::span<const Byte>>& inputs);
    Core::Phase Phase(const Packet& packet);
    Outcome Observe(Core::Phase encounter,bool projected=false,bool relayIncoming=true);
    Outcome Observe(const Packet& packet,bool relayIncoming=true);
    void SetCapacity(std::size_t count){Machines.Resize(count);}
    std::size_t Capacity() const {return Machines.Capacity();}
    Hash SingularityFingerprint(Hash field) const;
private:
    Void Medium;
    struct Acquisition {bool Purge;std::vector<Key> Protected;};
    std::map<Hash,Acquisition> Replacement;
    friend class Shard;
    struct PreparedEvidence {std::optional<Packet> Evidence;std::optional<Void::Prepared> Candidate;Hash Bias{};};
    std::vector<PreparedEvidence>* BatchEvidence=nullptr;
    Change Admit(Void::Position& local,const Quark& q);
    template<class T> bool Authenticated(const T& evidence) const {
        if(BatchEvidence)for(const auto& item:*BatchEvidence)if(const auto& p=item.Evidence){
            if constexpr(std::is_same_v<T,Quark>){if(auto* q=std::get_if<QuarkMessage>(&p->Content);q && q->Receipt==evidence)return true;}
            else if(auto* proof=std::get_if<T>(&p->Content);proof && *proof==evidence)return true;
        }
        return false;
    }
    Relic::Set<Shard> Machines;
};
class Horizon::Batch {
    friend struct Horizon;
    Horizon& Owner;
    std::vector<PreparedEvidence> Evidence;
    std::vector<PreparedEvidence>* Prior;
    Batch(Horizon& owner,std::vector<PreparedEvidence> evidence):Owner(owner),Evidence(std::move(evidence)),Prior(owner.BatchEvidence){Owner.BatchEvidence=&Evidence;}
public:
    Batch(const Batch&)=delete;
    Batch& operator=(const Batch&)=delete;
    ~Batch(){Owner.BatchEvidence=Prior;}
};
}
