#include "ObserverAPK/app/src/main/cpp/Session.hpp"
#include <chrono>
#include <iostream>
#include <thread>
using namespace Relic;
using namespace std::chrono_literals;
int main(int argc, char **argv) try {
    if (argc != 2)
        return 2;
    umask(0077);
    Phone::Require(std::filesystem::is_empty("."), "use a new empty test directory");
    std::string mode = argv[1];
    Phone::Session phone(std::filesystem::absolute("Late.invoke"), "Late");
    auto k = Phone::Key(phone.Arc());
    Attune a;
    a.Custody.LoadCrumb(Crumb::Random());
    auto me = a.Custody.PublicArc().value();
    a.Custody.RenameIdentity(me, "Payer");
    a.Conjure();
    std::unique_ptr<Attune> s;
    auto start = [&] {
        s = std::make_unique<Attune>();
        s->Custody.LoadCrumb(Crumb::Random());
        auto m = s->Custody.PublicArc().value();
        s->Custody.RenameIdentity(m, "Relay");
        s->Geometry.SetScribe(true);
        s->Conjure();
        s->OpenNetwork("127.0.0.1", 42191);
    };
    start();
    auto addr = *Origin::Pack({"127.0.0.1", 42191});
    bool up = true;
    auto pump = [&](int ms) {
        auto finish = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
        do {
            for (auto p : {s.get(), &a}) {
                p->PollNetwork({});
                p->Service(Prism::Clock::now(), {});
            }
            if (up)
                phone.Poll();
            std::this_thread::sleep_for(4ms);
        } while (std::chrono::steady_clock::now() < finish);
    };
    phone.Connect("127.0.0.1", 42191);
    a.OpenNetwork("127.0.0.1", 42192);
    a.Udp->Announce(addr);
    pump(700);
    Phone::Require(phone.Online(), "no scribe");
    auto f = a.Geometry.PrimeField(Core::Field::Amber("Demo", "Salt", 100, me));
    a.RememberField(f);
    pump(400);
    auto show = [&](std::string label) {
        std::cout << label;
        for (auto p : {&a, s.get()}) {
            if (!p->Geometry.HasField(f)) {
                std::cout << " noField";
                continue;
            }
            auto q = std::get<Core::Singularity>(p->Geometry.FieldEvidence(f).Content);
            std::cout << " pending:" << q.Invitations.size() << " held:" << q.Balance(k);
        }
        std::string bal = "absent";
        for (auto &r : phone.Rows())
            if (r.Arc == Core::Hex(f))
                bal = r.Held;
        std::cout << " receiver=" << bal << std::endl;
    };
    show("born");
    if (mode != "online") {
        phone.Disconnect();
        up = false;
    }
    if (mode == "cold" || mode == "restart") {
        s.reset();
        start();
        if (mode == "restart") {
            a.Udp->Announce(addr);
            pump(350);
        }
    }
    auto pay = [&](Core::Key to, int n) {
        auto res = a.Submit({f, me, to, (unsigned)n, ""});
        Phone::Require(res.Progressed(), "not issued");
    };
    pay(k, 10);
    pump(500);
    show("first");
    Covet other;
    other.LoadCrumb(Crumb::Random());
    pay(*other.PublicArc(), 7);
    pump(480);
    show("second");
    if (!up) {
        phone.Connect("127.0.0.1", 42191);
        up = true;
    }
    pump(1500);
    show("join");
    auto heartbeat = [&] {
        a.NextHeartbeat = Prism::Time::min();
        a.Service(Prism::Clock::now(), {});
        pump(1600);
    };
    heartbeat();
    show("heartbeat");
    Phone::Require(a.Geometry.Balance(f, me) == 83, "duplicate issuer debit");
    Phone::Require(s->Geometry.HasField(f) && s->Geometry.Balance(f, k) == 10, "relay failed to recover");
    Phone::Require(a.Geometry.Balance(f, k) == 10, "missing first receipt");
    heartbeat();
    show("repeat");
    Phone::Require(a.Geometry.Balance(f, me) == 83 && s->Geometry.Balance(f, k) == 10,
                   "non-idempotent reannouncement");
    bool unknown = false;
    try {
        phone.Send(f, me, 1, "return");
    } catch (const std::invalid_argument &e) {
        unknown = std::string(e.what()) == "Choose an active recipient.";
    }
    Phone::Require(unknown, "unregistered recipient not rejected");
    phone.Follow("Mowsie:Payer:" + Core::Hex(me));
    phone.Merit(me, "Pin");
    phone.Send(f, me, 1, "return");
    pump(1400);
    show("spent");
    Phone::Require(a.Geometry.Balance(f, me) == 84 && s->Geometry.Balance(f, k) == 9, "return unavailable");
    phone.Disconnect();
} catch (const std::exception &e) {
    std::cerr << e.what() << "\n";
    return 1;
}
