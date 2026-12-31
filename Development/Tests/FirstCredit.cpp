// Run in a fresh private working directory and loopback namespace. See README.
#include "ObserverAPK/app/src/main/cpp/Session.hpp"
#include "Relic/Core/Occlusions/Occlusions.hpp"
#include <chrono>
#include <filesystem>
#include <iostream>
#include <thread>

using namespace Relic;
using namespace std::chrono_literals;
using Phone::Require;

int main(int argc, char **argv) try {
    if (argc != 3)
        return 2;
    const std::string scenario = argv[1];
    const int extras = std::stoi(argv[2]);
    umask(0077);
    Require(std::filesystem::is_empty("."), "use a new empty test directory");
    Phone::Session phone(std::filesystem::absolute("Receiver.invoke"), "Receiver");
    Attune relay;
    relay.Custody.LoadCrumb(Crumb::Random());
    const auto sender = relay.Custody.PublicArc().value(), recipient = Phone::Key(phone.Arc());
    relay.Custody.RenameIdentity(sender, "Relay");
    relay.Geometry.SetScribe(true);
    relay.Conjure();
    relay.OpenNetwork("127.0.0.1", 42191);
    bool attached = true;
    auto pump = [&](int ms) {
        auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
        do {
            relay.PollNetwork({});
            relay.Service(Prism::Clock::now(), {});
            if (attached)
                phone.Poll();
            std::this_thread::sleep_for(4ms);
        } while (std::chrono::steady_clock::now() < end);
    };
    // Learn a Scribe without teaching the receiver anything about the Field.
    phone.Connect("127.0.0.1", 42191);
    pump(550);
    Require(phone.Online(), "no initial route");
    phone.Reserve(sender, true);
    phone.Disconnect();
    attached = false;
    auto join = [&] {
        phone.Foreground();
        attached = true;
        pump(620);
        Require(phone.Online(), "no live Scribe");
    };
    auto field = relay.Geometry.PrimeField(Core::Field::Amber("Demo", "Units", 1000000, sender));
    relay.RememberField(field);
    auto state = [&]() { return std::get<Core::Singularity>(relay.Geometry.FieldEvidence(field).Content); };
    auto held = [&]() {
        for (const auto &row : phone.Rows())
            if (row.Arc == Core::Hex(field))
                return row.Held;
        return std::string("absent");
    };
    auto pay = [&](const Core::Key &to, unsigned amount, std::string memo = "") {
        Require(relay.Submit({field, sender, to, amount, memo}).Progressed(), "payment failed");
    };
    auto third = [&] {
        Covet other;
        other.LoadCrumb(Crumb::Random());
        pay(*other.PublicArc(), 3);
    };
    for (int i = 0; i < extras; ++i)
        third();
    const bool warm = scenario == "warm";
    const bool burst = scenario == "burst";
    if (warm || burst || scenario == "online")
        join();
    // No silently discarded memo or consumed signing slot on rejection.
    const auto before = state().CanonicalBytes();
    bool rejected = false;
    try {
        pay(recipient, 10, "not disposable");
    } catch (const std::invalid_argument &) {
        rejected = true;
    }
    Require(rejected && state().CanonicalBytes() == before, "first memo did not fail safely");
    if (warm) {
        pay(recipient, 2);
        pump(1000);
        Require(held() == "2" && state().Latest(recipient), "initial payment did not settle");
        phone.Disconnect();
        attached = false;
    }
    pay(recipient, 10, warm ? "later memo" : "");
    const auto issued = state();
    const auto *receipt = issued.Latest(sender);
    Require(receipt && Core::IsGluon(*receipt) == !warm, "wrong credit type");
    if (warm)
        Require(Core::TextMatches(receipt->Tail, "later memo"), "lost memo");
    else
        Require(state().Balance(recipient) == 0 && state().Invitations.contains(receipt->Child),
                "unaccepted credit not reserved");
    if (scenario == "twice")
        pay(recipient, 3);
    if (scenario == "advanced" || burst || scenario == "twice")
        third();
    if (!attached)
        join();
    pump(1900);
    const unsigned expected = warm ? 12 : scenario == "twice" ? 13 : 10;
    auto check = [&](unsigned n) {
        Require(held() == std::to_string(n), ("wrong receiver balance: " + held()).c_str());
        Require(state().Latest(recipient) && state().Balance(recipient) == n, "wrong Scribe balance");
        Require(!Core::Occlusions::InvitationFor(state(), recipient), "invitation not consumed");
        state().Validate();
    };
    check(expected); // No Follow, no manual Sync.
    for (int i = 0; i < 2; ++i) {
        phone.Sync(field);
        pump(550);
        check(expected);
    }
    phone.Send(field, sender, 1, "return");
    pump(1000);
    check(expected - 1);
    Require(Core::TextMatches(state().Latest(recipient)->Tail, "return"), "missing return memo");
    phone.Disconnect();
    std::cout << scenario << " extras=" << extras << " accepted=" << expected << " spent=1 OK\n";
} catch (const std::exception &e) {
    std::cerr << e.what() << "\n";
    return 1;
}
