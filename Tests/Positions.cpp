// Multi-Field admission against the public Core interface. No files or network.
#include "Relic/Inlay/Attune/Attune.hpp"
#include "Relic/Core/Horizon/Trace/Trace.hpp"
#include <iostream>
#include <type_traits>

using namespace Relic;
namespace {
void Need(bool ok, const char* reason) {
    if (!ok) throw std::runtime_error(reason);
}

Core::Bytes Transfer(Attune& source, const Core::Hash& field, const Core::Key& recipient,
                     std::uint32_t amount) {
    const auto owner = *source.Custody.PublicArc();
    const auto result = source.Submit({field, owner, recipient, amount, "", false});
    Need(result.Result == Core::Notice::Advanced, "producer did not advance");
    for (const auto& packet : result.Outbox)
        if (const auto* q = std::get_if<Core::QuarkMessage>(&packet.Content);
            q && q->Receipt.Sender == owner) return packet.Encode();
    throw std::runtime_error("missing signed transfer");
}

void Check(const Core::Horizon& core, const Core::Hash& field, const Core::Bytes& expected) {
    const auto& position = core.Fields().at(field);
    Need(position.Current.FieldDefinition.FieldAddress == field, "wrong position");
    Need(position.CanonicalSize == position.Current.CanonicalBytes().size(), "stale length");
    Need(core.SingularityFingerprint(field) == Core::SnapshotFingerprint(position.Current),
         "stale fingerprint");
    Need(Core::SnapshotWire(position.Current) == expected, "wrong state");
}

void Exercise() {
    Attune source, peer;
    source.Custody.LoadCrumb(Crumb::Random());
    peer.Custody.LoadCrumb(Crumb::Random());
    const auto owner = *source.Custody.PublicArc();
    const auto recipient = *peer.Custody.PublicArc();
    const auto a = source.Geometry.PrimeField(Core::Field::Amber("First", "Light", 1000, owner));
    const auto b = source.Geometry.PrimeField(Core::Field::Amber("Second", "Light", 2000, owner));
    source.RememberField(a);
    source.RememberField(b);
    const auto first = source.Geometry.FieldEvidence(a).Encode();
    const auto second = source.Geometry.FieldEvidence(b).Encode();
    Core::Horizon core;
    static_assert(std::is_const_v<std::remove_reference_t<decltype(core.Fields())>>);
    core.SetCapacity(4);
    core.Receive(second);
    core.Receive(first);
    Need(core.Fields().size() == 2, "not two independent positions");
    Check(core, a, first);
    Check(core, b, second);

    const auto qa = Transfer(source, a, recipient, 17);
    const auto qb = Transfer(source, b, recipient, 83);
    auto stale = core.Phase(Core::Packet::Decode(qa, a));
    const auto result = core.ReceiveBatch({qa, qb});
    Need(result.size() == 2 && result[0].Result == Core::Notice::Advanced &&
         result[1].Result == Core::Notice::Advanced, "independent batch");
    const auto afterA = source.Geometry.FieldEvidence(a).Encode();
    const auto afterB = source.Geometry.FieldEvidence(b).Encode();
    Check(core, a, afterA);
    Check(core, b, afterB);
    Need(core.Observe(std::move(stale)).Result == Core::Notice::Duplicate, "stale phase reapplied");
    Check(core, a, afterA);
    Check(core, b, afterB);

    core.RequestReplacement(a);
    core.RequestReplacement(b);
    core.ForgetField(a);
    Need(!core.Fields().contains(a) && !core.AwaitingReplacement(a) &&
         core.AwaitingReplacement(b), "forget crossed Field boundary");
    Need(core.Observe(Core::Packet::ArcPacket(a)).Result == Core::Notice::NoField,
         "forgotten position still answered");
    const auto answer = core.Observe(Core::Packet::ArcPacket(b));
    Need(answer.Result == Core::Notice::ArcAnswered && answer.Outbox.at(0).Encode() == afterB,
         "unrelated Arc lost or changed");
    core.Receive(afterA);
    Check(core, a, afterA);
    Check(core, b, afterB);
}
}

int main() try {
    Exercise();
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
