#pragma once
#include "Relic/Core/Horizon/Capture/Capture.hpp"
#include "Relic/Shell/Prism/Prism.hpp"
#include "Relic/Shell/Focus/Focus.hpp"
#include "Relic/Inlay/Covet/Covet.hpp"
#include <chrono>
#include <deque>
#include <map>
#include <string_view>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include <utility>

#include "Relic/Shell/Shard/Shard.hpp"

namespace Relic {
// Refract transports bytes. It neither signs evidence nor admits economic state.
// Origins identify transport endpoints, not Field participants.
class Refract {
public:
    static constexpr auto RefreshMin=Hex::Flux<4>, RefreshMax=Hex::Flux<3>;
    static constexpr auto RelayWindow=Hex::Flux<5>, RelayBucket=Hex::Flux<7>, FrameGap=Hex::Flux<9>;
    static constexpr std::size_t BytesPerSecond(std::size_t bytes){
        // Window samples are not a one-second count. Report the same SI unit as Limit().
        return static_cast<std::size_t>(static_cast<double>(bytes)/std::chrono::duration<double>(RelayWindow).count()+0.5);
    }
    Refract(std::string bindAddress,std::uint16_t port,Focus& focus);
    ~Refract();
    Refract(const Refract&)=delete;
    Refract& operator=(const Refract&)=delete;
    using Kind=Focus::Kind;
    // Local transport observations, not proof of delivery.
    struct LinkTraffic {
        std::uint64_t Rx=0, Tx=0, RxBytes=0, TxBytes=0;
        void Count(bool incoming, std::size_t bytes) {
            if (incoming) {++Rx; RxBytes+=bytes;}
            else {++Tx; TxBytes+=bytes;}
        }
    };
    struct Traffic : LinkTraffic {std::uint64_t Drops=0, Errors=0;};
    struct TrafficWindow {
        std::map<Core::Key,LinkTraffic> Scribes;
        LinkTraffic Other,Total;
    };
    struct TrafficEvent {std::string_view Action;Kind Type;std::size_t Size;Origin Endpoint;};
    TrafficWindow Sample(){return std::exchange(Window,{});}
    std::deque<TrafficEvent> Drain(){return std::exchange(TrafficEvents,{});}
    void Monitor(bool enabled){CaptureTraffic=enabled;if(!enabled)TrafficEvents.clear();}
    const Traffic& TrafficTotals() const {return Totals;}
    static std::string_view Label(Kind kind);
    int Socket() const { return Descriptor; }
    void Attach(Prism& shell);
    using Encounter=Relic::Encounter;
    void Align();
    // Prepared metadata is optional; batched and direct input use the same dispatch.
    Encounter Collect(std::span<const Core::Byte> bytes,const Origin& from,
                     const PreparedDatagram* prepared=nullptr);
    using Datagram=std::pair<Core::Bytes,Origin>;
    static WormEvent Collect(std::span<const Core::Byte> bytes,Prism& prism,
        const Covet* identity=nullptr,Refract* transport=nullptr,const Origin* from=nullptr,
        const PreparedDatagram* prepared=nullptr);
    void Explore(const Core::Key& arc,const Origin* from=nullptr);
    std::size_t Rate() const;
    void Limit(std::uint32_t bytesPerSecond); // Relay traffic only; zero is unlimited.
    // Local observation only; no identity binding or endpoint advertisement.
    void Request(std::span<const Core::Key> arcs, std::optional<std::span<const Origin>> destinations={}) const;
    void Announce(const std::optional<Origin>& direct={}) const;
    bool ReturnOpaque(std::span<const Core::Byte> bytes,const Core::Key& arc,const Origin& from);
    bool Identify(const Core::Key& arc,const Origin& from) const;
    void Serve(const Core::Packet& packet,const Origin& requester) const;
    // Raw socket entry. Batch receipts can retain a monitor's classification.
    std::optional<Datagram> Receive(PreparedDatagram* input=nullptr);
    // One address, one datagram. Suitable for recipient-specific encrypted Worms.
    void SendDirect(std::span<const Core::Byte> bytes,const Origin& destination) const;
    void Publish(const Relic::Worm& state,
                        const std::optional<Origin>& reply={}) const;
    // Personal sends use Shell; voluntary economic projections use Field routes.
    void Obscure(const Core::Packet& packet,const std::optional<Origin>& ingress={},
                         bool personal=true,bool direct=false) const;
    void Dispatch(std::span<const Core::Byte> bytes,const std::optional<Origin>& reply={}) const;
private:
    friend class Shard;
    friend struct Attune;
    struct PreparedInput {Datagram Input;PreparedDatagram Prepared;bool First=true;};
    std::vector<PreparedInput> Poll();
    EvidenceEvent Resume(const Focus::Recovery& recovery);
    void Respond(std::span<const Core::Byte> bytes,const Origin& from,const PreparedDatagram& prepared);
    void Introduce(const Origin& from,bool announce);
    void Discover(const Core::Key& recipient,const Origin& from) const;
    void Deliver(const Core::Hash& field,const FocusOrigins* suppliers,const Origin& from) const;
    void Greet(std::span<const Core::Byte> bytes,const Origin& from);
    void Route(std::span<const Core::Byte> bytes,Kind kind,
                     const std::optional<Origin>& reply) const;
    std::vector<Origin> InterestRoutes() const;
    // Borrowed only during synchronous forwarding of the exact authenticated input.
    struct Original {
        std::span<const Core::Byte> Bytes;
        Core::Hash Fingerprint; // Dust digest or complete, validated snapshot fingerprint.
        const FocusOrigins* Origins=nullptr;
    };
    void Supply(const Core::Packet& packet,std::span<const Origin> routes,bool relay) const;
    enum class Delivery { Personal, Field, Direct };
    void Forward(const Core::Phase& phase,const Origin& from,const Original& original) const;
    void Transmit(const Core::Packet& packet,Delivery mode,const Origin* ingress,
                  const Original* original=nullptr) const;
    mutable Traffic Totals;
    mutable TrafficWindow Window;
    mutable std::deque<TrafficEvent> TrafficEvents;
    bool CaptureTraffic=false;
    void Record(std::string_view action,std::span<const Core::Byte> bytes,const Origin& endpoint,std::size_t wireSize=0,
                PreparedDatagram* input=nullptr) const noexcept;
    int Descriptor=-1;
    // Bytes per second. Zero is unlimited. One full datagram must always fit a fresh budget.
    double RelayLimit=0;
    mutable double Tokens=0;
    mutable Prism::Time Refill{};
    double Burst() const {return std::max<double>(Focus::MaxDatagramBytes,RelayLimit);}
    Focus& WireFocus;
    bool Blocked(const Core::Key& arc) const;
    mutable std::deque<std::pair<Prism::Time,std::size_t>> RelaySamples;
    void Prune(Prism::Time now) const;
    bool Relay(std::span<const Core::Byte> bytes,const Origin& destination) const;
    // Supplier evidence is shared across route groups, never between different objects.
    bool Eclipse(std::span<const Core::Byte> bytes, std::span<const Origin> routes, bool relay,
                 const Dust::Entry* known, const Origin* ingress=nullptr) const;
    bool TrySend(std::span<const Core::Byte> bytes,const Origin& destination) const;
    Prism* ObservedPrism=nullptr; // borrowed; Relic owns Shell for the entire Refract lifetime
};
// Match one full datagram to the Core's independent local observer.
// Only authenticated or admitted Core projections are sent outward.
void Project(Refract& transport,const Core::Outcome& outcome,
             const std::optional<Origin>& ingress={},bool localPrimes=false);
}
