#pragma once

namespace Core {
struct Horizon;
struct Packet;
struct Outcome;
class Phase;
struct Quark;
struct CompactAntiMatter;
class Shard {
public:
    void Authenticate(const Quark& q) const;
    void Authenticate(const CompactAntiMatter& proof) const;
    Core::Phase Phase(Horizon& horizon,const Packet& packet);
    Outcome Observe(Horizon& horizon,Core::Phase encounter,bool projected,bool relayIncoming);
private:
    Outcome Admit(Horizon& horizon,const Core::Phase& encounter);
};
}
