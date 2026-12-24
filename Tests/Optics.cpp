// Loopback only. No persistent profile, public network or deployment.
#include "Relic/Inlay/Attune/Attune.hpp"
#include <iostream>
#include <netinet/in.h>
#include <sys/socket.h>

using namespace Relic;
namespace {
void Need(bool value, const char* reason) {
    if (!value) throw std::runtime_error(reason);
}

struct Peer {
    Attune Node;
    Origin Endpoint;
    Peer() {
        Node.OpenNetwork("127.0.0.1", 0);
        sockaddr_in address{};
        socklen_t size = sizeof(address);
        Need(getsockname(Node.Udp->Socket(), reinterpret_cast<sockaddr*>(&address), &size) == 0,
             "no loopback endpoint");
        Endpoint = {"127.0.0.1", ntohs(address.sin_port)};
    }
    void Expect(std::span<const Core::Byte> bytes) {
        auto packet = Node.Udp->Receive();
        Need(packet && std::ranges::equal(packet->first, bytes), "wrong or missing datagram");
    }
    void Quiet() { Need(!Node.Udp->Receive(), "unexpected datagram"); }
};

void Projection() {
    Peer host, first, second;
    auto& node = host.Node;
    node.Custody.LoadCrumb(Crumb::Random());
    const auto arc = node.Geometry.PrimeField(
        Core::Field::Amber("Optics", "Light", 100, *node.Custody.PublicArc()));
    const auto snapshot = node.Geometry.FieldEvidence(arc).Encode();

    node.Udp->Collect(arc, first.Endpoint);
    first.Expect(snapshot);
    first.Node.Udp->SendDirect(arc, host.Endpoint);
    second.Node.Udp->SendDirect(arc, host.Endpoint);
    node.PollNetwork({});
    first.Quiet();
    second.Expect(snapshot);
    Need(node.Geometry.Find(arc).size() == 2, "second Origin lost");

    // Both requested this Arc. Only the first supplied this payload.
    first.Node.Custody.LoadCrumb(Crumb::Random());
    const auto recipient = *node.Custody.PublicArc();
    auto invite = first.Node.Custody.CreateWorm("Optics", recipient, "Prism");
    const auto worm = first.Node.Geometry.CommitCreated(std::move(invite), recipient, "Prism");
    const auto payload = first.Node.Geometry.Snapshot(worm).Wire();
    node.Udp->Collect(payload, first.Endpoint);
    Need(node.Geometry.FindWorm(worm) != nullptr, "signed Worm not cached");
    Need(node.Udp->ReturnOpaque(payload, arc, {}), "no relay to second Origin");
    first.Quiet();
    second.Expect(payload);
    Need(!node.Udp->ReturnOpaque(payload, arc, second.Endpoint), "echo to ingress");
    first.Quiet();
    second.Quiet();
}
}

int main() try {
    Projection();
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
