#include "Relic/Shell/Refract/Refract.hpp"
#include "Relic/Shell/Prism/Prism.hpp"
#include "Relic/Shell/Focus/Focus.hpp"
#include "Relic/Core/Occlusions/Occlusions.hpp"
#include "Relic/Inlay/Covet/Covet.hpp"
#include <thread>
#include <algorithm>
#include <chrono>
#include <set>
#include <stdexcept>
#include <utility>
#include <iostream>

namespace Relic {
std::string_view Refract::Label(Kind kind){
    switch(kind){
    case Kind::Blink:return "Blink";
    case Kind::Fragment:return "Chunk";
    case Kind::DiminishedArc:return "Arc/16";
    case Kind::Heartbeat:return "Heartbeat";case Kind::Arc:return "Arc";
    case Kind::Quark:return "Quark";case Kind::AntiMatter:return "AntiMatter";
    case Kind::Scale:return "Scale";case Kind::Worm:return "Worm";
    case Kind::Snapshot:return "Candidate";default:return "Invalid";
    }
}
void Refract::Record(std::string_view action,std::span<const Core::Byte> bytes,const Origin& endpoint,std::size_t wireSize,PreparedDatagram* input) const noexcept {
    const auto size=wireSize ? wireSize : bytes.size();
    const bool incoming=action=="RX";
    const bool packet=incoming || action=="TX";
    if (packet) Totals.Count(incoming,size);
    else if (action=="DROP") ++Totals.Drops;
    else ++Totals.Errors;
    try {
        if (packet) {
            const auto* scribe=ObservedPrism ? ObservedPrism->ScribeAt(endpoint,Prism::Clock::now()) : nullptr;
            auto& bucket=scribe ? Window.Scribes[*scribe] : Window.Other;
            bucket.Count(incoming,size);
            Window.Total.Count(incoming,size);
        }
        if(CaptureTraffic){
            if(TrafficEvents.size()>=500)TrafficEvents.pop_front();
            const auto kind=action=="DROP" || size>Focus::MaxDatagramBytes ? Kind::Invalid : Focus::Classify(bytes,input);
            if(input)input->Kind=kind;
            TrafficEvents.push_back({action,kind,size,endpoint});
        }
    }catch(...){}
}
Refract::Refract(std::string bindAddress,std::uint16_t port,Focus& focus)
    :Descriptor(Focus::Open(bindAddress,port)),WireFocus(focus){}
Refract::~Refract(){Focus::Close(Descriptor);}
void Refract::Attach(Prism& shell){
    ObservedPrism=&shell;Align();
}
void Refract::Align(){
    const auto capacity=ObservedPrism?ObservedPrism->SetCapacity():1;
    WireFocus.ResizeSet(capacity);
    if(ObservedPrism){WireFocus.SupplierLimit=ObservedPrism->OriginCapacity();ObservedPrism->Core.SetCapacity(capacity);}
}
Refract::Encounter Refract::Collect(std::span<const Core::Byte> bytes,const Origin& from,const PreparedDatagram* prepared){
    if (!prepared) Align(); // Poll aligns the whole batch before parallel preparation.
    auto& shard=WireFocus.Machines.Next();
    if (prepared) return shard.Collect(*this,bytes,from,*prepared);
    PreparedDatagram input;
    shard.Prepare(input,bytes,from);
    return shard.Collect(*this,bytes,from,input);
}
EvidenceEvent Refract::Resume(const Focus::Recovery& recovery) {
    auto result = WireFocus.Machines.Next().Economic(*ObservedPrism, WireFocus, recovery.Snapshot,
        &recovery.HeaderSource, this, nullptr, recovery.Origins);
    if (result.Type == EvidenceEvent::Kind::Rejected) WireFocus.ApplyVerdict(recovery.Snapshot,recovery.Origins.get(),false);
    return result;
}
std::vector<Refract::PreparedInput> Refract::Poll(){
    std::vector<PreparedInput> batch;batch.reserve(16);
    while(batch.size()<16){
        auto& item=batch.emplace_back();
        auto next=Receive(&item.Prepared);
        if(!next){batch.pop_back();break;}
        item.Input=std::move(*next);
    }
    if(batch.empty())return batch;
    Align();
    WireFocus.Machines.Run(batch.size(),[&](Shard& shard,std::size_t i){auto& item=batch[i];shard.Prepare(item.Prepared,item.Input.first,item.Input.second);});
    std::set<Core::Hash> distinct;
    for(auto& item:batch)if(const auto& hash=item.Prepared.Fingerprint)
        item.First=!WireFocus.Encounters.Seen.contains(*hash) && distinct.insert(*hash).second;
    WireFocus.Machines.Run(batch.size(),[&](Shard& shard,std::size_t i){auto& item=batch[i];if(item.First)shard.Authenticate(item.Prepared,item.Input.first);});
    return batch;
}
void Refract::Prune(Prism::Time now) const {
    while(!RelaySamples.empty() && now-RelaySamples.front().first>=RelayWindow)
        RelaySamples.pop_front();
}
std::size_t Refract::Rate() const {
    Prune(Prism::Clock::now());
    std::size_t sum=0;
    for(const auto& sample:RelaySamples)sum+=sample.second;
    return BytesPerSecond(sum);
}
void Refract::Limit(std::uint32_t bytesPerSecond){
    RelayLimit=bytesPerSecond;
    Tokens=Burst();
    Refill=Prism::Clock::now();
}
bool Refract::Blocked(const Core::Key& arc) const {return ObservedPrism && ObservedPrism->Blocked(arc);}
void Refract::Request(std::span<const Core::Key> arcs,std::optional<std::span<const Origin>> destinations) const {
    const auto selected=destinations?std::vector<Origin>{}:InterestRoutes();
    const auto routes=destinations ? *destinations : std::span<const Origin>(selected);
    for(const auto& arc:arcs)if(!Blocked(arc))for(const auto& endpoint:routes)TrySend(arc,endpoint);
}
void Refract::Explore(const Core::Key& arc,const Origin* from){
    if(!ObservedPrism || Blocked(arc) || !ObservedPrism->Seek(arc,from))return;
    for(const auto& endpoint:InterestRoutes())if(!from || endpoint!=*from)Relay(Prism::Diminish(arc),endpoint);
}
void Refract::Discover(const Core::Key& recipient,const Origin& from) const {
    if(Blocked(recipient))return;
    for(const auto& peer:InterestRoutes())if(peer!=from)Relay(recipient,peer);
}
void Refract::Respond(std::span<const Core::Byte> bytes,const Origin& from,const PreparedDatagram& prepared){
    if(!Arcs::Full(bytes) && bytes.size()!=Arcs::BeveledBytes)return;
    auto& prism=*ObservedPrism;
    const bool full=Arcs::Full(bytes);
    const auto prefix=Prism::Prefix(bytes);
    // A heartbeat already renewed and etched this endpoint in ReceiveHeartbeat.
    if (prepared.Kind==Kind::Arc) {
        if (prism.Blocked(prefix) || !prism.Renew(from)) return;
        prism.Etch(prefix,from);
        // A bare Arc is an interest, not an identity or a Scribe announcement.
        if(prism.ScribeOn() && !prism.HasField(prefix) && !prism.HasWorm(prefix) &&
           !prism.FindWorm(prefix) && !prism.ScribeAt(from,Prism::Clock::now()))
            Introduce(from,true);
    } else if (!full && !prism.Renew(from)) return;
    if (!WireFocus.Encounters.Record(Focus::Fingerprint(bytes,&prepared),&from,prism.OriginCapacity()).Added) return;
    prism.HealCache();
    const auto matches=full ? std::vector<Core::Key>{} : prism.Match(bytes);
    const auto addresses=full ? std::span(&prefix,1) : std::span(matches);
    std::set<Core::Key> served;
    for(const auto& arc:addresses){
        const bool seeking=prism.Seeking(arc);
        if(seeking && full){
            for(const auto& peer:prism.Resolve(arc))if(peer!=from)Relay(arc,peer);
        }
        bool answered=Identify(arc,from);
        // Personal replies precede relays. Borrow the stored packets, not two copies of the lists.
        if(auto it=prism.Facets.find(arc);it!=prism.Facets.end()){
            const auto now=Prism::Clock::now();
            for(bool personal:{true,false})for(const auto& [id,scale]:it->second.Type.Scales){
                if(scale.Personal!=personal || now>=scale.Line || prism.Blocked(scale.Packet.WormArc))continue;
                if(personal)TrySend(scale.Packet.Wire(),from);else Relay(scale.Packet.Wire(),from);
                answered=true;
            }
        }
        if(const auto* worm=prism.FindWorm(arc)){Relay(worm->Wire(),from);answered=true;}
        else if(prism.HasWorm(arc)){answered=Relay(prism.Snapshot(arc).Wire(),from)||answered;}
        if(prism.HasField(arc)){
            if(served.insert(arc).second)Serve(prism.FieldEvidence(arc),from);
            answered=true;
        }
        // A personal Arc renews existing Field relationships. Only an outstanding
        // invitation, not a bare String, asks for the containing state.
        for(const auto& [field,position]:prism.Core.Fields()){
            if(prism.Blocked(field))continue;
            const auto& state=position.Current;
            if(Core::Occlusions::InvitationFor(state,arc)){
                if(served.insert(field).second)Serve(prism.FieldEvidence(field),from);
                answered=true;
            }else if(!state.Strings.contains(arc) && !state.Frozen(arc))continue;
            prism.Etch(field,from);
        }
        if (answered) {
            if (!full) prism.Etch(arc,from);
        } else if (!full) {
            Relay(arc,from);
        } else if (!seeking) {
            if (prism.Familiar(arc,from) && !prism.Custody.OwnsKey(arc)) Relay(arc,from);
            else if (!prism.Related(arc)) Explore(arc,&from);
        }
    }
}
bool Refract::ReturnOpaque(std::span<const Core::Byte> bytes,const Core::Key& arc,const Origin& from){
    if (!ObservedPrism) return false;
    const auto routes=ObservedPrism->Find(arc);
    return !routes.empty() && Eclipse(bytes,routes,true,WireFocus.Verified(bytes),&from);
}
bool Refract::Identify(const Core::Key& arc,const Origin& from) const {
    if(!ObservedPrism || Blocked(arc) || !ObservedPrism->Custody.OwnsKey(arc) || !ObservedPrism->ScribeOn())return false;
    const auto beat=ObservedPrism->Pulse(arc);
    return beat.Valid() && TrySend(beat.Wire(),from);
}
namespace {
// Never introduce local-only endpoints to Internet peers.
bool Blinkable(const Origin& target,const Origin& peer){
    const auto& ip=target.Bytes;
    if(target==peer || (ip[4]==0 && ip[5]==0) || ip[0]==0 || ip[0]==127 ||
       ip[0]>=224 || (ip[0]==169 && ip[1]==254) || ip[3]==255)return false;
    if(ip[0]==10 || (ip[0]==172 && (ip[1]&240)==16) || (ip[0]==192 && ip[1]==168) ||
       (ip[0]==100 && (ip[1]&192)==64))
        return std::equal(ip.begin(),ip.begin()+3,peer.Bytes.begin());
    return true;
}
}
void Refract::Introduce(const Origin& from,bool announce){
    auto& prism=*ObservedPrism;
    const auto now=Prism::Clock::now();
    auto& sent=prism.BlinkAnnouncements;
    Prism::Expire(sent,now);
    if(sent.contains(from) || sent.size()>=prism.OriginLimit)return;
    sent[from]=now+Prism::Discovery;
    if(announce)Announce(from);
    // A successful UDP send to the requester tells us nothing about direct
    // reachability between peers. Start ranked, then advance per requester.
    // Re-evaluate eligibility on every turn, including private network scope.
    auto choices=prism.Candidates(now);
    std::erase_if(choices,[&](const auto& peer){return !Blinkable(peer,from);});
    if(choices.empty())return;
    auto next=choices.begin();
    auto& turns=prism.BlinkTurns;
    if(auto it=turns.find(from);it!=turns.end() && now<it->second.Until){
        auto previous=std::ranges::find(choices,it->second.Last);
        if(previous!=choices.end() && ++previous!=choices.end())next=previous;
    }
    if(TrySend(next->Bytes,from)){
        turns[from]={*next,now+Prism::FacetLifetime};
        prism.TrimBlinks(now);
    }
}
void Refract::Greet(std::span<const Core::Byte> bytes,const Origin& from){
    Origin target;
    if(bytes.size()!=target.Bytes.size())return;
    std::copy(bytes.begin(),bytes.end(),target.Bytes.begin());
    if(!Blinkable(target,from))return;
    auto& prism=*ObservedPrism;
    const auto now=Prism::Clock::now();
    auto& probes=prism.BlinkProbes;
    Prism::Expire(probes,now);
    const auto* source=prism.ScribeAt(from,now);
    if(!source || prism.ShellBlocked(*source) || prism.Live(target,now) || probes.contains(target))return;
    if(prism.Size(now)+probes.size()>=prism.OriginLimit)return;
    prism.Renew(from,now);
    probes[target]=now+Prism::Discovery;
    Announce(target);
}
void Refract::Announce(const std::optional<Origin>& direct) const {
    if(!ObservedPrism)return;
    auto& prism=*ObservedPrism;
    const auto arc=prism.Custody.PublicArc();
    if (!arc || prism.Blocked(*arc)) return;
    const auto beat=prism.Pulse(*arc);
    if (!beat.Valid()) return;
    prism.SetSelfHeartbeat(beat);
    const auto bytes=beat.Wire();
    if (direct) TrySend(bytes,*direct);
    else for (const auto& endpoint:prism.Morph(Prism::Projection::Presence)) TrySend(bytes,endpoint);
}
// Reverse only an outstanding pull or a live recipient path. Never flood a snapshot.
void Refract::Deliver(const Core::Hash& field,const FocusOrigins* suppliers,const Origin& from) const {
    auto& prism=*ObservedPrism;
    auto routes=prism.Resolve(field);
    const auto& state=prism.Core.Fields().at(field).Current;
    for(const auto& [child,q]:state.Invitations)if(!state.Frozen(q.Sender)){
        prism.Resolve(q.Recipient);
        for(const auto& peer:prism.Find(q.Recipient))routes.insert(peer);
    }
    routes.erase(from);
    if(suppliers)for(const auto& [peer,bits]:suppliers->Sources())routes.erase(peer);
    std::vector<Origin> live;
    const auto now=Prism::Clock::now();
    for(const auto& peer:routes)if(prism.Live(peer,now)){
        prism.Etch(field,peer,now);
        live.push_back(peer);
    }
    if(!live.empty())Supply(prism.FieldEvidence(field),live,true);
}
void Refract::Serve(const Core::Packet& packet,const Origin& requester) const {
    Supply(packet,std::span(&requester,1),true);
}
// Only local Genesis and requested replies carry a complete Singularity.
// Encode and split once across the entire set of recipients.
void Refract::Supply(const Core::Packet& packet,std::span<const Origin> routes,bool relay) const {
    if(routes.empty() || !ObservedPrism || Blocked(packet.FieldAddress()) ||
       ObservedPrism->ContinuumPending(packet.FieldAddress()))return;
    const auto bytes=packet.Encode();
    if(bytes.size()<Focus::MaxDatagramBytes){Eclipse(bytes,routes,relay,nullptr);return;}
    const auto frames=Focus::Split(bytes);
    for(const auto& frame:frames){
        Eclipse(frame,routes,relay,nullptr);
        if(&frame!=&frames.back())std::this_thread::sleep_for(FrameGap);
    }
}
std::optional<Refract::Datagram> Refract::Receive(PreparedDatagram* input) {
    std::optional<Datagram> next;
    std::size_t wireSize=0;
    try {next=Focus::Read(Descriptor,&wireSize);}catch(...){++Totals.Errors;throw;}
    if(!next)return {};
    const auto& [bytes,from]=*next;
    Record("RX",bytes,from,wireSize,input);
    if(bytes.empty() || wireSize>Focus::MaxDatagramBytes){Record("DROP",bytes,from,wireSize);return {};}
    return next;
}
std::vector<Origin> Refract::InterestRoutes() const {
    return ObservedPrism?ObservedPrism->Morph():std::vector<Origin>{};
}
void Refract::Route(std::span<const Core::Byte> bytes, Kind kind, const std::optional<Origin>& reply) const {
    if (bytes.empty() || bytes.size() > Focus::MaxDatagramBytes)
        throw std::runtime_error("datagram exceeds selected UDP frame size; publish large evidence through chunk transport");
    const auto arc = Prism::Prefix(bytes);
    if (Blocked(arc)) return;
    const auto selected=InterestRoutes();
    const auto paths=ObservedPrism && kind!=Kind::Arc ? ObservedPrism->Morph(arc,selected) : std::vector<Origin>{};
    const bool extra=reply && std::ranges::find(selected,*reply)==selected.end()
                           && std::ranges::find(paths,*reply)==paths.end();
    const bool check=!paths.empty() || extra || (kind!=Kind::Worm && !selected.empty());
    const auto* known=check ? WireFocus.Verified(bytes) : nullptr;
    Eclipse(bytes,selected,false,kind==Kind::Worm ? nullptr : known);
    Eclipse(bytes,paths,true,known);
    if (extra) Eclipse(bytes,std::span(&*reply,1),false,known);
}
void Refract::SendDirect(std::span<const Core::Byte> bytes,const Origin& destination) const {
    try {Focus::Write(Descriptor,bytes,destination);}
    catch(const std::exception&){Record("TX-ERROR",bytes,destination);throw;}
    Record("TX",bytes,destination);
}
bool Refract::Relay(std::span<const Core::Byte> bytes,const Origin& destination) const {
    if(!ObservedPrism)return false;
    if(RelayLimit>0){
        const auto now=Prism::Clock::now();
        Tokens=std::min(Burst(),Tokens+std::chrono::duration<double>(now-Refill).count()*RelayLimit);
        Refill=now;
        const double cost=static_cast<double>(bytes.size());
        if(cost>Tokens)return false;
        Tokens-=cost;
    }
    if(!TrySend(bytes,destination))return false;
    const auto now=Prism::Clock::now();
    Prune(now);
    if(!RelaySamples.empty() && now-RelaySamples.back().first<RelayBucket)RelaySamples.back().second+=bytes.size();
    else RelaySamples.emplace_back(now,bytes.size());
    return true;
}
bool Refract::Eclipse(std::span<const Core::Byte> bytes, std::span<const Origin> routes, bool relay,
                      const Dust::Entry* known, const Origin* ingress) const {
    bool sent=false;
    for (const auto& destination : routes) {
        if (ingress && destination==*ingress) continue;
        if (known && known->Suppliers.contains(destination)) continue;
        if (relay ? Relay(bytes,destination) : TrySend(bytes,destination)) sent=true;
    }
    return sent;
}
bool Refract::TrySend(std::span<const Core::Byte> bytes,const Origin& destination) const {
    try {SendDirect(bytes,destination);return true;}
    catch(const std::exception&){return false;} // one bad route must not abort fan-out
}
void Refract::Publish(const Relic::Worm& state,const std::optional<Origin>& reply) const {
    if(state.Live())Route(state.Wire(),Kind::Worm,reply);
}
void Refract::Dispatch(std::span<const Core::Byte> bytes,const std::optional<Origin>& reply) const {
    const auto kind=Focus::Classify(bytes);
    if(kind==Kind::Worm){Publish(Worm::Decode(bytes),reply);return;}
    // A Scale is routed by recipient but also belongs to its trailing Worm Arc.
    if(kind==Kind::Scale && Blocked(Prism::Prefix(bytes.last(32))))return;
    if(kind==Kind::Arc || kind==Kind::Scale)Route(bytes,kind,reply);
}
void Refract::Obscure(const Core::Packet& packet, const std::optional<Origin>& ingress,
                      bool personal, bool direct) const {
    if(std::holds_alternative<Core::Singularity>(packet.Content)){
        if(direct && ingress)Serve(packet,*ingress);
        return;
    }
    if(ObservedPrism && personal && !ingress && !Blocked(packet.FieldAddress()))
        if(const auto* q=std::get_if<Core::QuarkMessage>(&packet.Content))ObservedPrism->EtchRecipient(q->Receipt);
    const auto mode=direct ? Delivery::Direct : personal ? Delivery::Personal : Delivery::Field;
    Transmit(packet,mode,ingress ? &*ingress : nullptr);
}
// Only the exact input may borrow its bytes. Derived proofs have their own identity.
void Refract::Forward(const Core::Phase& phase,const Origin& from,const Original& original) const {
    const auto& input=phase.Evidence();
    const auto* proof=std::get_if<Core::CompactAntiMatter>(&input.Content);
    for(const auto& particle:phase.Outward())try{
        if(!particle.Proof())continue;
        const auto* outward=std::get_if<Core::CompactAntiMatter>(&particle.Content);
        const bool same=proof && outward && *proof==*outward;
        Transmit(particle,Delivery::Personal,&from,same ? &original : nullptr);
    }catch(const std::exception& e){std::cerr<<"Horizon Phase failed: "<<e.what()<<'\n';}
}
void Refract::Transmit(const Core::Packet& packet,Delivery mode,const Origin* ingress,
                       const Original* original) const {
    const auto field=packet.FieldAddress();
    if(Blocked(field))return;
    const bool request=std::holds_alternative<Core::ArcRequest>(packet.Content);
    if(ObservedPrism && request){
        if(ObservedPrism->Seeking(field))return;
        ObservedPrism->Seek(field);
        if(!ObservedPrism->Seeking(field))return;
    }
    const bool proof=packet.Proof();
    std::vector<Origin> personal,relays;
    if(mode==Delivery::Personal)personal=InterestRoutes();
    if(ingress && (proof || original))std::erase(personal,*ingress);
    else if(ingress && mode!=Delivery::Field && std::ranges::find(personal,*ingress)==personal.end())
        personal.push_back(*ingress);
    if(mode!=Delivery::Direct && ObservedPrism && !request)relays=ObservedPrism->Morph(field,personal);
    if(personal.empty() && relays.empty() && !proof)return;
    const auto encoded=original ? Core::Bytes{} : packet.Encode();
    const auto bytes=original ? original->Bytes : std::span<const Core::Byte>(encoded);
    const Dust::Entry* known=nullptr;
    if(!request){
        auto& entry=WireFocus.Encounters.Record(original ? original->Fingerprint : Focus::Fingerprint(bytes)).Object;
        entry.Valid=true;
        if(proof && std::exchange(entry.Projected,true))return;
        if(mode!=Delivery::Direct)known=&entry;
    }
    Eclipse(bytes,personal,false,known);
    Eclipse(bytes,relays,true,known,ingress);
}
void Project(Refract& transport,const Core::Outcome& outcome,const std::optional<Origin>& ingress,
             bool localPrimes){
    for(const auto& packet:outcome.Outbox){
        // Post-admission Quarks may be locally generated Primes.
        const bool personal=!ingress || std::holds_alternative<Core::ArcRequest>(packet.Content) ||
            packet.Proof() ||
            (localPrimes && std::holds_alternative<Core::QuarkMessage>(packet.Content));
        transport.Obscure(packet,ingress,personal,
                                  ingress && outcome.Result==Core::Notice::ArcAnswered);
    }
}

WormEvent Refract::Collect(std::span<const Core::Byte> bytes,Prism& prism,
    const Covet* identity,Refract* transport,const Origin* from,const PreparedDatagram* prepared){
    const auto kind=prepared?prepared->Kind:Focus::Classify(bytes);
    if(kind!=Kind::Scale && kind!=Kind::Worm)return {WormEvent::Kind::OtherPacket};
    const auto arc=Prism::Prefix(bytes);
    if(prism.Blocked(arc) || (from && !prism.Allows(*from)))return {WormEvent::Kind::Blocked};
    Dust::Entry* record=nullptr;
    bool repeat=false;
    if(transport && from){
        auto visit=transport->WireFocus.Encounters.Record(Focus::Fingerprint(bytes,prepared),from,prism.OriginCapacity());
        record=&visit.Object;
        if(!visit.Fresh && !record->Valid)return {WormEvent::Kind::Ignored};
        repeat=!visit.Fresh && (kind==Kind::Scale || prism.FindWorm(arc));
        if(repeat && !visit.Added && record->Suppliers.contains(*from)){
            prism.Renew(*from);
            return {WormEvent::Kind::Ignored};
        }
    }
    try {
        if(kind==Kind::Scale){
            const auto packet=Scale::Decode(bytes);
            if(prism.Blocked(packet.WormArc))return {WormEvent::Kind::Blocked};
            const bool ours=identity && identity->OwnsKey(arc);
            const auto now=Prism::Clock::now();
            if(ours && !repeat){
                // A recipient can authenticate the invitation before creating any route.
                auto opened=identity->OpenWorm(packet);
                if(prism.Blocked(opened.Sender))return {WormEvent::Kind::Blocked};
                if(!opened.Material.Live())return {WormEvent::Kind::Ignored};
                if(record)record->Valid=true;
                if(from)prism.Renew(*from,now);
                prism.RememberScale(packet,false,now,from);
                if(prism.HasWorm(packet.WormArc))return {WormEvent::Kind::Ignored};
                if(prism.WormCount()>=Prism::PrivateWormLimit)return {WormEvent::Kind::Full};
                const auto name=opened.Material.Name();
                if(prism.Accept(std::move(opened)))return {WormEvent::Kind::Invited,packet.WormArc,name};
            }else if(record && (repeat || prism.Related(arc) || prism.Seeking(arc) || prism.Live(*from,now))){
                record->Valid=true;
                prism.Renew(*from,now);
                if(prism.RememberScale(packet,false,now,from) && !repeat){
                    transport->Eclipse(bytes,prism.Find(arc),true,record,from);
                    transport->Discover(arc,*from);
                }
            }
            return {WormEvent::Kind::Ignored};
        }

        if(prepared)if(const auto* error=std::get_if<std::string>(&prepared->Parsed))
            return {WormEvent::Kind::Rejected,{},"",*error};
        // Only an exact, already authenticated repeat with a live head can skip verification.
        const auto* checked=prepared ? std::get_if<Worm>(&prepared->Parsed) : nullptr;
        std::optional<Worm> local;
        const auto& packet=checked ? *checked : local.emplace(repeat ? Worm::DecodeStructure(bytes) : Worm::Decode(bytes));
        if(!packet.Live())return {WormEvent::Kind::Ignored};
        if(record)record->Valid=true;
        if(from){prism.Renew(*from);prism.Etch(arc,*from);}
        const auto* cached=repeat ? nullptr : prism.FindWorm(arc);
        const auto before=cached ? std::optional{*cached} : std::nullopt;
        const bool updated=!repeat && identity && prism.HasWorm(arc) && prism.MergeVerified(packet);
        prism.StoreHead(packet);
        if(record)if(const auto* head=prism.FindWorm(arc)){
            const bool changed=!repeat && (!before || *head!=*before);
            if(changed && *head==packet)transport->Eclipse(bytes,prism.Find(arc),true,record,from);
            else if(changed || head->Age>packet.Age){
                const auto wire=head->Wire();
                if(head->Age>packet.Age)transport->Relay(wire,*from);
                if(changed)transport->ReturnOpaque(wire,arc,*from);
            }
        }
        return {updated ? WormEvent::Kind::Updated : WormEvent::Kind::Ignored,updated ? arc : Core::Key{}};
    }catch(const std::exception& e){return {WormEvent::Kind::Rejected,{},"",e.what()};}
}

}
