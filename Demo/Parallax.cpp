// Local, independent fixtures. Exercise normal Phase through the public network API.
#include "Relic/Inlay/Attune/Attune.hpp"
#include <iostream>
#include <thread>
#include <netinet/in.h>
#include <sys/socket.h>

using namespace Relic;
using namespace std::chrono_literals;
namespace {
void Need(bool value, const char* reason) {
    if (!value) throw std::runtime_error(reason);
}

const Origin A{"127.0.0.1", 51201}, B{"127.0.0.1", 51202}, C{"127.0.0.1", 51203};
using Frames = std::vector<Core::Bytes>;

Core::Singularity Sample() {
    Core::Singularity state;
    state.FieldDefinition = Core::Field::Amber("Parallax", "Light", 100, {});
    for (Core::Byte i = 1; i <= 10; ++i) {
        Core::Key key{i};
        state.Strings.emplace(key, Core::String{key, 10});
    }
    return state;
}

struct Snapshot {
    Core::Bytes Bytes;
    Frames Parts;
    explicit Snapshot(const Core::Singularity& state)
        : Bytes(Core::Packet::SingularityPacket(state).Encode()), Parts(Focus::Split(Bytes)) {
        Need(Parts.size() == 3, "fixture needs three fragments");
    }
};

struct Receiver {
    Attune Node;
    Attune::ViewEvents View;
    std::vector<Core::Outcome> Outcomes;
    unsigned Expired = 0, Rejected = 0, Recovered = 0;
    explicit Receiver(const Core::Hash& field) {
        Node.OpenNetwork("127.0.0.1", 0);
        Node.Geometry.SetInterest(field, Mode::Retained);
        View.Evidence = [&](const EvidenceEvent& event, const Origin&, std::size_t size) {
            if (event.Type == EvidenceEvent::Kind::Rejected) ++Rejected;
            if (event.EconomicOutcome) {
                Outcomes.push_back(*event.EconomicOutcome);
                if (!size && event.ReassembledBytes) ++Recovered;
            }
        };
        View.Diagnostic = [&](const std::string& text) {
            if (text.starts_with("RX BUCKET TIMEOUT")) ++Expired;
        };
    }
    void Part(const Snapshot& input, std::size_t i, const Origin& from = A) {
        const auto event = Node.Udp->Collect(input.Parts.at(i), from);
        const auto& evidence = std::get<EvidenceEvent>(event);
        Need(evidence.Type != EvidenceEvent::Kind::Rejected, "unexpected fragment rejection");
        View.Evidence(evidence, from, input.Parts.at(i).size());
    }
    void Tick() { Node.Service(Prism::Clock::now(), View); }
    void MissingMiddle(const Snapshot& target) {
        Part(target, 2, B);
        Part(target, 0);
    }
    void Load(const Snapshot& local) {
        auto result = Node.Geometry.CollectEconomic(Node.WireFocus, local.Bytes);
        Need(result.StartingField.has_value(), "local fixture not retained");
    }
};

void Exercise() {
    auto state = Sample();
    const auto field = state.FieldDefinition.FieldAddress;
    const Snapshot target(state);
    state.Strings.at(Core::Key{1}).Salt--;
    state.Strings.at(Core::Key{2}).Salt++;
    const Snapshot neighbor(state); // only chunk zero differs in the body
    auto other = state;
    other.FieldDefinition.FieldAddress = Core::RandomKey();
    const Snapshot foreign(other);
    state.Strings.at(Core::Key{5}).Salt--;
    state.Strings.at(Core::Key{6}).Salt++;
    const Snapshot wrong(state); // middle fragment also differs
    auto mismatch = Sample();
    mismatch.FieldDefinition = state.FieldDefinition;
    mismatch.FieldDefinition.FieldName = "Other";
    const Snapshot incompatible(mismatch);

    Receiver intact(field), cold(field), local(field), live(field), pair(field);
    Receiver head(field), holes(field), bad(field), prefix(field), separate(field), invalid(field);
    intact.MissingMiddle(target);
    intact.Part(target, 1);
    Need(intact.Outcomes.size() == 1 && !intact.Recovered, "ordinary path was delayed");

    cold.MissingMiddle(target);
    cold.Part(target, 2, C);
    cold.Part(neighbor, 1, C);
    local.Load(neighbor);
    local.Part(target, 0);
    local.Part(target, 1);
    live.Load(wrong);
    live.MissingMiddle(target);
    live.Part(neighbor, 1, C);
    pair.MissingMiddle(target);
    pair.Part(neighbor, 0, B);
    pair.Part(neighbor, 1, B);

    head.Part(target, 1);
    head.Part(target, 2);
    head.Load(neighbor);
    holes.Load(neighbor);
    holes.Part(target, 0);
    bad.MissingMiddle(target);
    bad.Part(wrong, 1, B);
    auto altered = target;
    altered.Parts[0][Focus::HeaderBytes + Core::StateHeaderBytes + 31] ^= 1;
    prefix.MissingMiddle(altered);
    prefix.Part(neighbor, 1, B);
    separate.Node.Geometry.SetInterest(other.FieldDefinition.FieldAddress, Mode::Retained);
    separate.MissingMiddle(target);
    separate.Part(foreign, 1, B);
    invalid.Load(neighbor);
    invalid.MissingMiddle(incompatible);

    // Drop the middle datagram on purpose. A different snapshot supplies its bytes.
    Receiver blocked(field);
    blocked.MissingMiddle(target);
    blocked.Part(neighbor, 1, C);
    blocked.Node.Geometry.SetInterest(field, Mode::Blocked);
    Receiver udp(field);
    sockaddr_in address{};
    socklen_t length = sizeof(address);
    Need(getsockname(udp.Node.Udp->Socket(), reinterpret_cast<sockaddr*>(&address), &length) == 0,
         "missing loopback endpoint");
    const Origin destination{"127.0.0.1", ntohs(address.sin_port)};
    intact.Node.Udp->SendDirect(target.Parts[2], destination);
    intact.Node.Udp->SendDirect(target.Parts[0], destination);
    cold.Node.Udp->SendDirect(neighbor.Parts[1], destination);
    udp.Node.PollNetwork(udp.View);
    Need(udp.Node.Udp->TrafficTotals().Rx == 3 && udp.Outcomes.empty(), "early UDP admission");

    const auto limit = target.Parts[0].size() + target.Parts[2].size();
    Focus limited(limit);
    Focus staged(target.Bytes.size());
    Core::Horizon cache;
    cache.Receive(neighbor.Bytes);
    staged.Receive(target.Parts[0], &A, &cache);
    staged.Receive(target.Parts[2], &B, &cache);
    limited.Receive(target.Parts[0], &A, &cache);
    limited.Receive(target.Parts[2], &A, &cache);
    Need(limited.Pending() == limit &&
         limited.Receive(target.Parts[1], &A, &cache).State == Focus::Status::Busy,
         "pending byte cap not enforced");

    Need(cold.Node.WireFocus.ActiveAssemblies() == 2, "lost concurrent donors");
    cold.Tick();
    Need(cold.Outcomes.empty() && !cold.Expired, "premature repair or expiry");
    std::this_thread::sleep_for(Focus::AssemblyLifetime + 20ms);
    cold.Tick();
    Need(cold.Recovered == 1 && cold.Expired == 1 && cold.Outcomes.size() == 1,
         "cold recovery without a local Field");
    Need(cold.Outcomes[0].Result == intact.Outcomes[0].Result &&
         cold.Outcomes[0].Fingerprint == intact.Outcomes[0].Fingerprint &&
         cold.Node.Geometry.FieldEvidence(field).Encode() == target.Bytes,
         "recovered and intact state differ");
    auto& focus = cold.Node.WireFocus;
    const auto* origins = focus.Provenance(target.Bytes);
    Need(origins && origins->Verified && origins->Sources().size() == 3 &&
         origins->Supplied(0, *Origin::Pack(A)) && origins->Supplied(2, *Origin::Pack(B)) &&
         origins->Supplied(2, *Origin::Pack(C)) && !origins->Supplied(1, *Origin::Pack(C)),
         "lost or invented provenance");
    cold.Part(target, 1, C);
    Need(cold.Outcomes.size() == 1 && origins->Supplied(1, *Origin::Pack(C)),
         "late real supplier should add provenance only");
    Need(!focus.Pending() && !focus.ActiveAssemblies(), "payloads not released");

    blocked.Tick();
    Need(blocked.Outcomes.empty() && !blocked.Node.Geometry.HasField(field) &&
         !blocked.Node.WireFocus.Provenance(target.Bytes), "blocked after assembly opened");
    Need(staged.TakeExpired(&cache).empty() && staged.Pending() == target.Bytes.size() &&
         staged.Receive(wrong.Parts[0], &A, &cache).State == Focus::Status::Busy,
         "recovered payload uncharged");
    const auto ready = staged.TakeRecovered();
    Need(ready.size() == 1 && ready.front().Snapshot == target.Bytes && !staged.Pending() &&
         staged.TakeRecovered().empty(), "incorrect or repeated queued recovery");
    udp.Tick();
    Need(udp.Recovered == 1 && udp.Node.Udp->TrafficTotals().Rx == 3 &&
         udp.Node.Geometry.FieldEvidence(field).Encode() == target.Bytes, "UDP recovery or accounting");
    Need(limited.TakeExpired(&cache).size() == 1 && limited.TakeRecovered().empty() &&
         !limited.Pending() && !limited.ActiveAssemblies(), "over-budget recovery");

    local.Tick();
    Need(local.Recovered == 1 && local.Node.WireFocus.Provenance(target.Bytes), "local tail");
    live.Part(target, 1, C); // receive triggers expiry before processing the new packet
    live.Node.PollNetwork(live.View);
    Need(live.Recovered == 1 && live.Outcomes.size() == 1 &&
         live.Node.WireFocus.Provenance(target.Bytes), "receive-triggered fallback");
    pair.Tick();
    Need(pair.Recovered == 2 && !pair.Expired, "simultaneous donors lost");
    for (auto* r : {&head, &holes, &bad, &prefix, &separate}) {
        r->Tick();
        Need(r->Outcomes.empty() && r->Expired && !r->Node.WireFocus.Pending(),
             "unjustified reconstruction or stale bytes");
    }
    bad.MissingMiddle(target);
    bad.Part(target, 1, C);
    Need(bad.Outcomes.size() == 1 && !bad.Recovered, "failed attempt poisoned a later intact retry");
    invalid.Tick();
    Need(invalid.Rejected == 1 && invalid.Outcomes.empty() &&
         !invalid.Node.WireFocus.Provenance(incompatible.Bytes) &&
         invalid.Node.Geometry.FieldEvidence(field).Encode() == neighbor.Bytes,
         "full fingerprint must not bypass Core");
}
}

int main() try {
    Exercise();
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
