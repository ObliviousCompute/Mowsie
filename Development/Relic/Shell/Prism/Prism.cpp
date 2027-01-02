#include <utility>
#include "Relic/Inlay/Attune/Attune.hpp"
#include "Relic/Core/Occlusions/Occlusions.hpp"
#include "Relic/Core/Horizon/Trace/Trace.hpp"
#include "Relic/Shell/Prism/Prism.hpp"
#include "Relic/Shell/Focus/Focus.hpp"
#include <sstream>
#include <iostream>
#include <algorithm>
#include <set>
#include <arpa/inet.h>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <string_view>
#include <iterator>
#include <tuple>
#include <array>

namespace Relic {
Origin::Origin(const std::string& address, std::uint16_t port) {
    in_addr ip{};
    if (!port || inet_pton(AF_INET, address.c_str(), &ip) != 1) return;
    std::memcpy(Bytes.data(), &ip, 4);
    Bytes[4] = static_cast<Core::Byte>(port >> 8);
    Bytes[5] = static_cast<Core::Byte>(port);
}
std::optional<Origin> Origin::Pack(const Origin& endpoint) {
    if (!endpoint.Port()) return {};
    return endpoint;
}
Origin::Coordinates Origin::Unpack() const {
    std::array<char,INET_ADDRSTRLEN> text{};
    inet_ntop(AF_INET,Bytes.data(),text.data(),text.size());
    return {text.data(),Port()};
}
std::string Origin::Text() const {
    return Unpack().Address + ":" + std::to_string(Port());
}

Core::Key Prism::Prefix(std::span<const Core::Byte> bytes){
    Core::Key key{};std::copy_n(bytes.begin(),std::min(bytes.size(),key.size()),key.begin());return key;
}
Prism::Facet* Prism::Ensure(const Core::Key& arc,Time now,bool personal){
    if(auto it=Facets.find(arc);it!=Facets.end())return &it->second;
    if(!personal && Facets.size()>=Relic::Prism::FacetLimit){Sweep(now);if(Facets.size()>=Relic::Prism::FacetLimit)return nullptr;}
    auto& facet=Facets[arc];facet.Line=now+Relic::Prism::FacetLifetime;return &facet;
}
Mode Prism::State(const Core::Key& arc) const {
    const auto it=Facets.find(arc);return it==Facets.end()?Mode::Transient:it->second.Flag;
}
void Prism::SetName(const Core::Key& arc,std::string name){
    const auto now=Clock::now();
    if(auto* facet=Ensure(arc,now,true);facet && !name.empty() && facet->Text!=name){facet->Text=std::move(name);Touch(arc,now);}
}
const std::string* Prism::NameFor(const Core::Key& arc) const {
    const auto it=Facets.find(arc);return it==Facets.end()?nullptr:&it->second.Text;
}
void Prism::SetOriginCapacity(std::size_t count){
    if(count<1 || count>999)throw std::runtime_error("Origins must be 1..999");
    OriginLimit=count;TrimOrigins();TrimBlinks(Clock::now());RefreshShell(Clock::now());
}
void Prism::Expire(Seed& leases,Time now){
    std::erase_if(leases,[now](const auto& item){return now>=item.second;});
}
void Prism::TrimBlinks(Time now){
    std::erase_if(BlinkTurns,[now](const auto& row){return now>=row.second.Until;});
    while(BlinkTurns.size()>OriginLimit){
        const auto first=std::ranges::min_element(BlinkTurns,{},[](const auto& row){return row.second.Until;});
        BlinkTurns.erase(first);
    }
}
void Prism::TrimOrigins(){
    const auto now=Clock::now();
    Expire(Origins,now);
    // When the operator shrinks the address budget, keep the routes
    // actually serving Shell first. No reservation creates a live lease.
    if(Origins.size()>OriginLimit){
        std::set<Origin> pinned,active,reserved;
        for(const auto& seat:Shell(now))if(seat.Live && seat.Route){
            active.insert(*seat.Route);
            if(seat.Reserved)reserved.insert(*seat.Route);
        }
        for(const auto& [arc,facet]:Facets)if(facet.Flag==Mode::Retained && (!SelfArc || arc!=*SelfArc))
            for(const auto& [origin,beat]:facet.Heartbeats)if(now<beat.Line)pinned.insert(origin);
        std::vector<std::tuple<int,Time,Origin>> order;
        order.reserve(Origins.size());
        for(const auto& [peer,until]:Origins){
            const int rank=reserved.contains(peer)?3:active.contains(peer)?2:pinned.contains(peer)?1:0;
            order.emplace_back(rank,until,peer);
        }
        std::ranges::sort(order);
        for(std::size_t i=0;Origins.size()>OriginLimit;++i)Origins.erase(std::get<2>(order[i]));
    }
    for(auto& [arc,facet]:Facets){
        std::erase_if(facet.List,[&](const auto& item){return !Origins.contains(item.first);});
        std::erase_if(facet.Heartbeats,[&](const auto& item){return !Origins.contains(item.first);});
    }
}
bool Prism::Allows(const Origin& origin,Time now) const {
    return origin.Port() && origin.Specified() && (Origins.size()<OriginLimit || Live(origin,now) || Size(now)<OriginLimit);
}
bool Prism::Renew(const Origin& origin,Time now){
    // Existing accepted-packet paths know the UDP source, not the author.
    // Only extend an established Scribe association, never invent one.
    if(const auto* arc=ScribeAt(origin,now)){
        auto& facet=Facets.at(*arc);
        auto& until=facet.Heartbeats.at(origin).Line;
        until=std::max(until,now+Reachability);
        if(facet.LastRoute!=origin && facet.Remembered.contains(origin)){
            facet.LastRoute=origin;MarkDirectory(now);
        }
        Etch(*arc,origin,now);
    }
    return RenewOrigin(origin,now);
}
bool Prism::RenewOrigin(const Origin& origin,Time now){
    if(!Allows(origin,now))return false;
    if(auto it=Origins.find(origin);it!=Origins.end() && now<it->second){
        it->second=std::max(it->second,now+Reachability);return true;
    }
    Expire(Origins,now);
    Origins[origin]=now+Reachability;return true;
}
void Prism::SetInterest(const Core::Key& arc,Mode state,Time now){
    if(state==Mode::Transient && !Contains(arc))return;
    auto& facet=*Ensure(arc,now,true);
    if(facet.Flag!=state)facet.Line=now+FacetLifetime;
    if(state!=Mode::Transient)facet.EtchedUntil=Time::min();
    else if(facet.Kind==FacetKind::Worm && !HasWorm(arc) && !facet.Text.empty())facet.EtchedUntil=now+FacetLifetime;
    facet.Flag=state;
    if(state==Mode::Blocked)std::erase(TransientSeats,arc);
    if(state!=Mode::Retained && facet.ShellMode==Mode::Retained)facet.ShellMode=Mode::Transient;

    if(state==Mode::Blocked)if(auto it=Bevels.find(Diminish(arc));it!=Bevels.end()){
        it->second.Requests.erase(arc);if(it->second.Requests.empty())Bevels.erase(it);
    }
}
bool Prism::Blocked(const Core::Key& arc) const {return State(arc)==Mode::Blocked;}
bool Prism::Pinned(const Core::Key& arc) const {return State(arc)!=Mode::Transient;}
Prism::BevelArc Prism::Diminish(const Core::Key& arc){BevelArc key{};std::copy_n(arc.begin(),key.size(),key.begin());return key;}
bool Prism::Seek(const Core::Key& arc,const Origin* from,Time now){
    if(Blocked(arc))return false;
    std::erase_if(Bevels,[&](const auto& item){return now>=item.second.Line;});
    const auto key=Diminish(arc);
    if(!Bevels.contains(key) && Bevels.size()>=FacetLimit)return false;
    auto [it,fresh]=Bevels.try_emplace(key,Bevel{now+Discovery,{}});
    auto& bevel=it->second;
    if(!bevel.Requests.contains(arc) && bevel.Requests.size()>=8)return false;
    auto [request,added]=bevel.Requests.try_emplace(arc);
    if(from && from->Port() && request->second.size()<OriginLimit)
        added=request->second.insert(*from).second || added;
    if(added)bevel.Line=now+Discovery;
    return fresh;
}
bool Prism::Seeking(const Core::Key& arc,Time now) const {
    const auto it=Bevels.find(Diminish(arc));
    return !Blocked(arc) && it!=Bevels.end() && now<it->second.Line && it->second.Requests.contains(arc);
}
void Prism::ExtendSearch(const Core::Key& arc,Time now){
    if(Seeking(arc,now))Bevels.at(Diminish(arc)).Line=now+Discovery;
}
std::set<Origin> Prism::Resolve(const Core::Key& arc,Time now){
    if(!Seeking(arc,now))return {};
    auto it=Bevels.find(Diminish(arc));auto& bevel=it->second;
    auto origins=std::move(bevel.Requests.at(arc));bevel.Requests.erase(arc);
    if(bevel.Requests.empty())Bevels.erase(it);else bevel.Line=now+Discovery;
    for(const auto& origin:origins)Etch(arc,origin,now);
    return origins;
}
bool Prism::WantsField(const Core::Key& arc,Time now) const {
    if(Blocked(arc))return false;
    const auto it=Facets.find(arc);
    return Seeking(arc,now) || (it!=Facets.end() && (it->second.Flag==Mode::Retained ||
        (it->second.Kind==FacetKind::Field && now<it->second.EtchedUntil) ||
        (now<it->second.Line && !it->second.Type.Particles.empty())));
}
bool Prism::Fits(const Core::Key& field,std::size_t bytes) const {
    if(Pinned(field))return true;
    std::size_t count=0;
    for(const auto& [arc,state]:Core.Fields())if(!Pinned(arc)){
        if(++count>=128)return false;
        bytes+=state.CanonicalSize;
    }
    return bytes<=128*1024*1024;
}
void Prism::Touch(const Core::Key& arc,Time now){
    if(auto* facet=Ensure(arc,now);facet && facet->Flag!=Mode::Blocked)facet->Line=now+FacetLifetime;
}
bool Prism::Queue(const Core::Key& arc,Core::Bytes bytes,Time now){
    auto* facet=Ensure(arc,now);
    if(!facet || facet->Flag==Mode::Blocked)return false;
    // Global and per-Facet bounds, without another index or timer.
    std::size_t count=0;for(const auto& [key,value]:Facets)count+=value.Type.Particles.size();
    auto& particles=facet->Type.Particles;
    if(count>=16384 || particles.size()>=4096)return false;
    particles.push_back(std::move(bytes));facet->Line=now+FacetLifetime;return true;
}
std::vector<Core::Bytes> Prism::Drain(const Core::Key& arc){
    if(auto it=Facets.find(arc);it!=Facets.end())return std::exchange(it->second.Type.Particles,{});
    return {};
}
bool Prism::Sweep(Time now){
    bool privateChanged=!ExpireWorms().empty();
    HealCache(now);
    std::erase_if(Bevels,[&](const auto& item){return now>=item.second.Line;});
    Expire(Origins,now);Expire(BlinkProbes,now);Expire(BlinkAnnouncements,now);TrimBlinks(now);
    RefreshShell(now);
    for(auto it=Facets.begin();it!=Facets.end();){
        auto& facet=it->second;
        Expire(facet.List,now);
        std::erase_if(facet.Heartbeats,[&](const auto& e){return now>=e.second.Line || !Origins.contains(e.first);});
        if(facet.Flag==Mode::Blocked && now>=facet.Line){
            // Discard leases and relay material, not our own frozen Worm.
            // ExpireWorms still owns the original Scale deadline.
            facet.List.clear();facet.Heartbeats.clear();
            Data kept;
            if(HasWorm(it->first))kept.WormHead=std::move(facet.Type.WormHead);
            facet.Type=std::move(kept);
        }
        if(facet.EtchedUntil!=Time::min() && now>=facet.EtchedUntil){
            facet.EtchedUntil=Time::min();
            // Traffic may keep an encrypted head cached, not the user's interest in it.
            if(facet.Flag==Mode::Transient && !HasWorm(it->first) && !HasField(it->first) && facet.Kind!=FacetKind::Scribe){
                facet.Text.clear();
                facet.Line=now;
            }
            MarkDirectory(now);
        }
        // Retain a local Shell exclusion independently of Prism Merit.
        if(facet.ShellMode==Mode::Blocked ||
           (facet.Kind==FacetKind::Scribe && std::ranges::find(TransientSeats,it->first)!=TransientSeats.end())){
            ++it;continue;
        }
        if(facet.Flag==Mode::Transient && now>=facet.Line && !facet.Remembered.empty()){
            facet.Remembered.clear();MarkDirectory(now);
        }
        if(facet.Flag==Mode::Transient && !facet.Type.WormHead && !HasWorm(it->first) && facet.Type.Scales.empty() && now>=facet.Line){ForgetTails(it->first);it=Facets.erase(it);}else ++it;
    }
    if(privateChanged)Persist();
    return privateChanged;
}
void Prism::ForgetField(const Core::Hash& field){
    ForgetTails(field);Core.ForgetField(field);Custody.ForgetField(field);
    if(auto it=Facets.find(field);it!=Facets.end()){it->second.Type.Personal.clear();it->second.Type.FieldFingerprint.reset();it->second.Type.Purge.reset();}
}
std::vector<Origin> Prism::Find(const Core::Key& arc,Time now) const {
    std::vector<Origin> result;
    auto it=Facets.find(arc);
    if (it!=Facets.end() && it->second.Flag!=Mode::Blocked)
        for (const auto& [origin,until] : it->second.List)
            if (now<until && Live(origin,now)) result.push_back(origin);
    return result;
}
// A selected path always takes precedence over a relay to the same Origin.
std::vector<Origin> Prism::Morph(const Core::Key& arc, std::span<const Origin> selected) const {
    auto paths=Find(arc);
    if (paths.empty() || selected.empty()) return paths;
    // Do not reorder the personal route priority. One flat copy replaces a node per peer.
    std::vector<Origin> direct(selected.begin(),selected.end());
    std::ranges::sort(direct);
    std::erase_if(paths,[&](const Origin& peer){return std::ranges::binary_search(direct,peer);});
    return paths;
}
bool Prism::Live(const Origin& origin, Time now) const {
    const auto it = Origins.find(origin);
    return it != Origins.end() && now < it->second;
}
std::vector<Core::Key> Prism::Match(std::span<const Core::Byte> prefix) const {
    // Only a terminal Bevel reaches here. The full key remains authoritative.
    const auto start=Prefix(prefix);
    const auto now=Clock::now();
    std::set<Core::Key> hits;
    const auto keep=[&](const Core::Key& key){
        if(!Arcs::Matches(prefix,key) || Blocked(key))return;
        hits.insert(key);
        if(hits.size()>8)hits.erase(std::prev(hits.end()));
    };
    for(auto it=Facets.lower_bound(start);it!=Facets.end() && Arcs::Matches(prefix,it->first);++it){
        const auto& facet=it->second;
        if(facet.Flag==Mode::Retained || now<facet.Line || facet.Type.WormHead || HasWorm(it->first))keep(it->first);
    }
    for(const auto& [arc,position]:Core.Fields()){
        if(Blocked(arc))continue;
        keep(arc);
        const auto& state=position.Current;
        for(auto it=state.Strings.lower_bound(start);it!=state.Strings.end() && Arcs::Matches(prefix,it->first);++it)
            keep(it->first);
        for(const auto& [child,q]:state.Invitations)keep(q.Recipient);
    }
    return {hits.begin(),hits.end()};
}
bool Prism::Etch(const Core::Key& arc,const Origin& origin,Time now){
    if(!Allows(origin,now))return false;
    auto* facet=Ensure(arc,now);
    if(!facet || facet->Flag==Mode::Blocked)return false;
    auto& origins=facet->List;
    if(origins.size()>=OriginLimit && !origins.contains(origin)){
        Expire(origins,now);
        if(origins.size()>=OriginLimit)return false;
    }
    auto [it,inserted]=origins.try_emplace(origin,now+FacetLifetime);
    const bool fresh=inserted || now>=it->second;
    it->second=std::max(it->second,now+FacetLifetime);
    facet->Line=now+FacetLifetime;return fresh;
}
std::size_t Prism::ScaleCount() const {
    std::size_t count=0;for(const auto& [arc,facet]:Facets)count+=facet.Type.Scales.size();return count;
}
std::vector<Relic::Scale> Prism::Invites(const Core::Key& worm,bool pendingOnly) const {
    if(Blocked(worm))return {};
    std::vector<Relic::Scale> result;const auto now=Clock::now();
    for(const auto& [arc,facet]:Facets)if(facet.Flag!=Mode::Blocked)for(const auto& [hash,scale]:facet.Type.Scales)
        if(scale.Packet.WormArc==worm && now<scale.Line && (!pendingOnly || scale.Pending))
            result.push_back(scale.Packet);
    return result;
}
void Prism::PruneScales(Time now){
    for(auto& [arc,facet]:Facets)
        std::erase_if(facet.Type.Scales,[now](const auto& item){return now>=item.second.Line;});
}
// The public association can retain a signed head, never grant private access.
void Prism::Embed(Data& data,Time now){
    if(auto& head=data.WormHead;head && now<data.Invitation && now<head->Line)
        head->Line=head->Limit;
}
bool Prism::RememberScale(const Relic::Scale& packet,bool personal,Time now,const Origin* from){
    if(Blocked(packet.RecipientArc) || Blocked(packet.WormArc))return false;
    PruneScales(now);
    const auto fingerprint=ScaleFingerprint(packet);
    auto* recipient=Ensure(packet.RecipientArc,now);
    if(!recipient)return false;
    auto& scales=recipient->Type.Scales;
    if(!scales.contains(fingerprint) && ScaleCount()>=ScaleLimit)return false;
    auto [it,added]=scales.try_emplace(fingerprint,ScaleEntry{packet,personal,now+ScaleLifetime,personal});
    auto& entry=it->second;
    const bool promoted=personal && !entry.Personal;
    if(promoted)entry.Personal=entry.Pending=true;
    const auto until=entry.Line; // Repeats may supply new routes, not a new invitation lifetime.
    recipient->Line=std::max(recipient->Line,until);
    if(auto* worm=Ensure(packet.WormArc,now)){
        worm->Line=std::max(worm->Line,until);
        worm->Type.Invitation=std::max(worm->Type.Invitation,until);
        Embed(worm->Type,now);
    }
    if(from)Etch(packet.WormArc,*from,now);
    Resolve(packet.RecipientArc,now);
    return added || promoted;
}
bool Prism::Alive(const Head& head,Time now) const {
    return head.Packet.Live() && (now<head.Line || HasWorm(head.Packet.Address));
}
void Prism::HealCache(Time now){
    for(auto& [arc,facet]:Facets)
        if(auto& head=facet.Type.WormHead;head && !Alive(*head,now))head.reset();
    PruneScales(now);
}
void Prism::StoreHead(const Worm& state,Source source){
    const auto& arc=state.Address;
    if((Blocked(arc) && source!=Source::Restore) || !state.Live())return;
    const auto now=Clock::now();
    const bool local=source!=Source::Remote;
    if(!local)HealCache(now);
    const auto* cached=LocalHead(arc,now);
    if(cached && !local && state.Birth!=cached->Birth)return;
    if(cached && *cached==state)return;
    const bool personal=HasWorm(arc);
    if(!local && !personal && !cached &&
       std::ranges::count_if(Facets,[&](const auto& e){return e.second.Type.WormHead && !HasWorm(e.first);})>=WormLimit)return;
    auto* facet=Ensure(arc,now);if(!facet)return;
    auto& head=facet->Type.WormHead;
    if(head && state.Age<head->Packet.Age)return;
    if(!local)facet->Kind=FacetKind::Worm;
    // A private head is replaced only by the local publisher or verified merge.
    if(local || !personal){
        const auto limit=std::min(now+state.Remaining(),head ? head->Limit : Time::max());
        const bool held=head && head->Line==head->Limit;
        head=std::make_unique<Head>(Head{state,held ? limit : std::min(limit,now+FacetLifetime),limit});
        Embed(facet->Type,now);
    }
    facet->Line=now+FacetLifetime;
    Resolve(arc,now);PruneScales(now);
}
void Prism::RestoreHead(const Worm& state){
    if(auto* scale=Custody.FindScale(state.Address);scale && state.Live()){
        scale->Open(state);
        StoreHead(state,Source::Restore);
    }
}
const Worm* Prism::FindWorm(const Core::Key& arc,Time now) const {
    return Blocked(arc)?nullptr:LocalHead(arc,now);
}
const Worm* Prism::LocalHead(const Core::Key& arc,Time now) const {
    const auto it=Facets.find(arc);
    if(it==Facets.end())return nullptr;
    const auto& head=it->second.Type.WormHead;
    return head && Alive(*head,now) ? &head->Packet : nullptr;
}

std::vector<Core::Key> Prism::PinnedShards() const {
    std::vector<Core::Key> result;
    for(const auto& key:Scribes())if(Reserved(key))result.push_back(key);
    return result;
}
Core::Bytes Heartbeat::Wire() const {
    if(!Valid())throw std::runtime_error("invalid heartbeat");
    if(!Utilization)return {Arc.begin(),Arc.end()};
    Core::Bytes bytes(ScribeBytes);
    std::copy(Arc.begin(),Arc.end(),bytes.begin());std::copy(Name.begin(),Name.end(),bytes.begin()+32);
    bytes.back()=*Utilization;
    return bytes;
}
std::optional<Heartbeat> Heartbeat::Decode(std::span<const Core::Byte> bytes){
    if(bytes.size()!=ScribeBytes)return {};
    Heartbeat beat;beat.Arc=Prism::Prefix(bytes);const auto name=bytes.subspan(32,16);
    const auto end=std::find(name.begin(),name.end(),Core::Byte{0});
    if(std::any_of(end,name.end(),[](auto b){return b!=0;}))return {};
    beat.Name.assign(name.begin(),end);
    beat.Utilization=bytes.back();
    if(!beat.Valid())return {};
    return beat;
}
static bool Involves(const Core::Singularity& state, const Core::Key& arc) {
    return state.Strings.contains(arc) || state.Annihilations.contains(arc) ||
           std::ranges::any_of(state.Invitations, [&](const auto& entry) { return entry.second.Recipient == arc; });
}
bool Prism::Related(const Core::Key& arc) const {
    if (Custody.OwnsKey(arc)) return true;
    const auto kind = Classification(arc);
    if (kind == FacetKind::Mowsie || kind == FacetKind::Scribe) return true;
    return std::ranges::any_of(Core.Fields(), [&](const auto& entry) { return Involves(entry.second.Current, arc); });
}
// An independent relationship survives a brief disconnect. A supplier cannot
// establish the match merely by asking us for that same address.
bool Prism::Familiar(const Core::Key& arc,const Origin& source) const {
    if(Blocked(arc))return false;
    if(Custody.OwnsKey(arc))return true;
    const auto it=Facets.find(arc);
    if(!Enabled || it==Facets.end())return false;
    const auto now=Clock::now();
    for(const auto& [peer,until]:it->second.List)if(peer!=source && now<until)return true;
    return false;
}
bool Prism::Relevant(const Core::Singularity& state,const Origin& source) const {
    if(!Live(source,Clock::now()))return false;
    if(Enabled && state.Strings.size()==1 && state.IsBirthState(state.Strings.begin()->first))return true;
    for(const auto& key:Custody.IdentityKeys())if(Involves(state,key))return true;
    for(const auto& [child,q]:state.Invitations)if(Familiar(q.Recipient,source) || Seeking(q.Recipient))return true;
    return false;
}
void Prism::EtchRecipient(const Core::Quark& q){
    if(!Core.Fields().contains(q.FieldAddress) || Blocked(q.Recipient))return;
    for(const auto& endpoint:Find(q.Recipient))Etch(q.FieldAddress,endpoint);
}
// Shell and introductions prefer the Scribe nearest 50%, then the higher load.
using ScribeRank=std::pair<int,int>;
static ScribeRank NomadicRank(int load){return {std::abs(load-50),-load};}

std::vector<Origin> Prism::Candidates(Time now) const {
    std::vector<std::pair<ScribeRank,Origin>> order;
    for(const auto& [arc,facet]:Facets){
        if(facet.Flag==Mode::Blocked || facet.ShellMode==Mode::Blocked || Custody.OwnsKey(arc))continue;
        for(const auto& [origin,beat]:facet.Heartbeats){
            if(!beat.Utilization || *beat.Utilization>=100 || now>=beat.Line || !Live(origin,now))continue;
            order.emplace_back(NomadicRank(*beat.Utilization),origin);
        }
    }
    std::ranges::sort(order);
    std::vector<Origin> result;
    for(const auto& [rank,origin]:order)result.push_back(origin);
    return result;
}
bool Prism::HasHeartbeat(const Core::Key& arc,const Origin& origin,Time now) const {
    const auto it=Facets.find(arc);
    if(it==Facets.end())return false;
    const auto beat=it->second.Heartbeats.find(origin);
    return beat!=it->second.Heartbeats.end() && now<beat->second.Line && Live(origin,now);
}
bool Prism::ReceiveHeartbeat(const Heartbeat& beat,const Origin& from,Time now){
    if(!beat.Valid() || Classification(beat.Arc)==FacetKind::Worm || Blocked(beat.Arc) || Custody.OwnsKey(beat.Arc) || !Allows(from,now))return false;
    auto* facet=Ensure(beat.Arc,now);if(!facet)return false;
    const bool fresh=!HasHeartbeat(beat.Arc,from,now);
    if(!RenewOrigin(from,now))return false;
    BlinkProbes.erase(from);
    std::erase_if(facet->Heartbeats,[&](const auto& e){return now>=e.second.Line || !Origins.contains(e.first);});
    if(!facet->Heartbeats.contains(from) && facet->Heartbeats.size()>=OriginLimit)return false;
    facet->Heartbeats[from]={beat.Utilization,now+Reachability};
    // A Scribe advertises a display name, not proof of identity. Match the Arc
    // and an already remembered Origin before changing an established label.
    const bool knownScribe=beat.Utilization && facet->Kind==FacetKind::Scribe &&
                           facet->Remembered.contains(from);
    if(facet->Text!=beat.Name && (knownScribe || facet->Text.empty() ||
       facet->Kind==FacetKind::Field || facet->Text=="Nameless")){
        facet->Text=beat.Name;MarkDirectory(now);
    }
    const auto old=facet->Kind;
    if(beat.Utilization){
        // A changing port should not freeze a Scribe on its first N addresses.
        if(!facet->Remembered.contains(from) && facet->Remembered.size()>=OriginLimit){
            const auto stale=std::ranges::find_if(facet->Remembered,[&](const auto& oldRoute){
                return !HasHeartbeat(beat.Arc,oldRoute,now);
            });
            if(stale!=facet->Remembered.end())facet->Remembered.erase(stale);
        }
        if(facet->Remembered.size()<OriginLimit && facet->Remembered.insert(from).second)MarkDirectory(now);
        if(facet->Remembered.contains(from) && facet->LastRoute!=from){
            facet->LastRoute=from;MarkDirectory(now);
        }
        facet->Kind=FacetKind::Scribe;
    }else if(facet->ShellMode==Mode::Transient && !std::ranges::any_of(facet->Heartbeats,[](const auto& h){return h.second.Utilization.has_value();}))
        facet->Kind=FacetKind::Mowsie;
    if(old!=facet->Kind && (facet->Flag!=Mode::Transient||!facet->Remembered.empty()))MarkDirectory(now);
    if(beat.Utilization || old==FacetKind::Scribe)RefreshShell(now);
    Etch(beat.Arc,from,now);Resolve(beat.Arc,now);
    if(beat.Utilization)for(auto& [arc,value]:Facets)if(value.List.contains(from) && value.Type.WormHead && value.Flag!=Mode::Blocked && value.Type.WormHead->Packet.Live())Etch(arc,from,now);
    return fresh;
}
Heartbeat Prism::Pulse(const Core::Key& arc) const {
    Heartbeat beat{arc,Custody.Name(arc),{}};
    if (Enabled) beat.Utilization=static_cast<std::uint8_t>(Saturation());
    return beat;
}
void Prism::SetSelfHeartbeat(const Heartbeat& beat){
    SelfArc=beat.Arc;auto& facet=*Ensure(beat.Arc,Clock::now(),true);facet.Text=beat.Name;facet.Kind=beat.Utilization?FacetKind::Scribe:FacetKind::Mowsie;
}
FacetKind Prism::Classification(const Core::Key& arc) const {
    if(HasField(arc))return FacetKind::Field;
    if(HasWorm(arc) || FindWorm(arc))return FacetKind::Worm;
    const auto it=Facets.find(arc);return it==Facets.end()?FacetKind::Unknown:it->second.Kind;
}
bool Prism::Resolved(const Core::Key& arc) const {
    if(HasField(arc) || HasWorm(arc) || FindWorm(arc))return true;
    const auto it=Facets.find(arc);if(it==Facets.end())return false;
    if(it->second.Kind==FacetKind::Mowsie)return true;
    const auto now=Clock::now();
    for(const auto& [origin,beat]:it->second.Heartbeats)if(now<beat.Line && Live(origin,now))return true;
    return false;
}
bool Prism::Dissolved(const Core::Key& arc,Time now) const {
    const auto it=Facets.find(arc);return it!=Facets.end() && it->second.Flag==Mode::Blocked && now>=it->second.Line;
}
// Attribute a datagram to one live Scribe by IP *and* port, never by payload.
// A Scribe may have several routes. Shared endpoints use the first Arc in map order.
const Core::Key* Prism::ScribeAt(const Origin& origin, Time now) const {
    if (!Live(origin,now)) return nullptr;
    for (const auto& [arc,facet] : Facets) {
        if (facet.Kind!=FacetKind::Scribe || facet.Flag==Mode::Blocked) continue;
        const auto it=facet.Heartbeats.find(origin);
        if (it!=facet.Heartbeats.end() && it->second.Utilization && now<it->second.Line) return &arc;
    }
    return nullptr;
}
bool Prism::Reserved(const Core::Key& key) const {
    const auto it=Facets.find(key);
    return it!=Facets.end() && it->second.ShellMode==Mode::Retained && Selected(key);
}
bool Prism::ShellBlocked(const Core::Key& key) const {
    const auto it=Facets.find(key);
    return it!=Facets.end() && it->second.ShellMode==Mode::Blocked;
}
std::optional<Origin> Prism::LiveRoute(const Facet& facet,Time now) const {
    const Origin* newest=nullptr;
    Time line=now;
    for(const auto& [origin,beat]:facet.Heartbeats){
        if(!beat.Utilization || beat.Line<=line || !Live(origin,now))continue;
        newest=&origin;line=beat.Line;
    }
    if(newest)return *newest;
    return {};
}
std::optional<Origin> Prism::ScribeEndpoint(const Core::Key& key) const {
    const auto it=Facets.find(key);
    if(it==Facets.end() || it->second.Kind!=FacetKind::Scribe || it->second.Flag==Mode::Blocked)return {};
    if(auto route=LiveRoute(it->second,Clock::now()))return route;
    // A saved contact target is not evidence of reachability.
    if((Selected(key) || std::ranges::find(TransientSeats,key)!=TransientSeats.end()) &&
       !it->second.Remembered.empty())
        return it->second.LastRoute.value_or(*it->second.Remembered.begin());
    return {};
}
std::vector<Prism::Seat> Prism::Shell(Time now) const {
    std::vector<Seat> seats;
    std::vector<std::tuple<ScribeRank,Origin,Core::Key>> eligible;
    for(const auto& [arc,f]:Facets){
        if(f.Kind!=FacetKind::Scribe || f.Flag==Mode::Blocked || f.ShellMode==Mode::Blocked || Custody.OwnsKey(arc) ||
           (SelfArc && arc==*SelfArc))continue;
        const auto route=LiveRoute(f,now);
        if(f.ShellMode==Mode::Retained){
            auto target=route;
            if(!target && !f.Remembered.empty())target=f.LastRoute.value_or(*f.Remembered.begin());
            seats.push_back({arc,target,true,route.has_value()});
        }else if(route){
            const int load=*f.Heartbeats.at(*route).Utilization;
            if(load<100)eligible.emplace_back(NomadicRank(load),*route,arc);
        }
    }
    std::ranges::sort(eligible);
    for(const auto& [rank,route,arc]:eligible){
        if(seats.size()>=ShellCapacity())break;
        seats.push_back({arc,route,false,true});
    }
    // Live challengers take precedence. Only an actual previous occupant
    // can fill a gap from its last route. Never revive a live but full peer.
    for(const auto& arc:TransientSeats){
        if(seats.size()>=ShellCapacity())break;
        const auto it=Facets.find(arc);
        if(it==Facets.end())continue;
        const auto& f=it->second;
        if(f.Kind!=FacetKind::Scribe || f.Flag==Mode::Blocked || f.ShellMode!=Mode::Transient ||
           Custody.OwnsKey(arc) || (SelfArc && *SelfArc==arc) || !f.LastRoute ||
           !f.Remembered.contains(*f.LastRoute) || LiveRoute(f,now))continue;
        seats.push_back({arc,f.LastRoute,false,false});
    }
    return seats;
}
void Prism::RefreshShell(Time now){
    std::vector<Core::Key> occupants;
    for(const auto& seat:Shell(now))if(!seat.Reserved)occupants.push_back(seat.Arc);
    if(occupants!=TransientSeats){
        TransientSeats=std::move(occupants);
        MarkDirectory(now);
    }
}
std::vector<Origin> Prism::Morph(Projection scope) const {
    const auto now=Clock::now();
    const bool presence=scope==Projection::Presence;
    std::vector<Origin> result;
    std::set<Origin> selected;
    const auto add=[&](const Origin& origin){if(selected.insert(origin).second)result.push_back(origin);};
    // Slots count identities, not IPs. An active relay still announces to
    // its clients; ordinary direct Mowsie routes never consume Shell seats.
    for(const auto& seat:Shell(now))if(seat.Route)add(*seat.Route);
    if(presence && Enabled){
        std::set<Origin> excluded;
        for(const auto& [arc,f]:Facets)if(f.Flag==Mode::Blocked || f.ShellMode==Mode::Blocked)
            for(const auto& [peer,beat]:f.Heartbeats)if(now<beat.Line)excluded.insert(peer);
        for(const auto& [origin,until]:Origins)if(now<until && !excluded.contains(origin))add(origin);
    }
    if(!presence)for(const auto& [arc,facet]:Facets){
        if(facet.Flag!=Mode::Retained || facet.Kind==FacetKind::Scribe || (SelfArc && arc==*SelfArc))continue;
        for(const auto& [origin,beat]:facet.Heartbeats)
            if(now<beat.Line && Live(origin,now))add(origin);
    }
    // Probe other remembered Scribes without giving them a seat.
    if(presence && result.size()<OriginLimit)for(const auto& [arc,facet]:Facets){
        if(facet.Kind!=FacetKind::Scribe || facet.Flag==Mode::Blocked || facet.ShellMode!=Mode::Transient ||
           (SelfArc && arc==*SelfArc))continue;
        for(const auto& origin:facet.Remembered)
            if(result.size()<OriginLimit && !Live(origin,now))add(origin);
    }
    if(presence)for(const auto& seed:Bootstrap)if(result.size()<OriginLimit && !Live(seed,now))add(seed);
    return result;
}

using namespace Core;
std::array<Byte,Worm::Size> Worm::Wire() const {
    std::array<Byte,Size> out{};std::size_t p=0;
    auto add=[&](auto& a){std::copy(a.begin(),a.end(),out.begin()+static_cast<std::ptrdiff_t>(p));p+=a.size();};
    add(Address);add(Signature);
    for(auto value:{Birth,Age}){out[p++]=static_cast<Byte>(value>>8);out[p++]=static_cast<Byte>(value);}
    add(Nonce);add(Cipher);add(Tag);
    return out;
}
Bytes Worm::SigningMessage() const {
    constexpr std::string_view domain="OC:WORMHOLE:STATE:1100:2";
    Bytes body;body.reserve(domain.size()+Size-64);
    body.insert(body.end(),domain.begin(),domain.end());
    Append(body,Address);AppendU16(body,Birth);AppendU16(body,Age);
    Append(body,Nonce);Append(body,Cipher);Append(body,Tag);
    return body;
}
void Worm::Verify() const {
    VerifyBytes(Address,SigningMessage(),Signature);
}
Worm Worm::DecodeStructure(std::span<const Byte> bytes) {
    if(bytes.size()!=Size)throw Fault(ErrorKind::Invalid,"Worm must be 1,100 bytes");
    Reader r(bytes);Worm result;
    result.Address=r.Take<32>();result.Signature=r.Take<64>();result.Birth=r.U16();result.Age=r.U16();
    result.Nonce=r.Take<24>();result.Cipher=r.Take<PlainBytes>();result.Tag=r.Take<16>();
    r.Finish();return result;
}
Worm Worm::Decode(std::span<const Byte> bytes) {
    auto result=DecodeStructure(bytes);result.Verify();return result;
}
namespace {
void Check(const WormMessage& message){
    if(static_cast<unsigned>(message.Kind)>4)throw Fault(ErrorKind::Invalid,"unknown Worm message kind");
    const auto n=message.Payload.size();
    if(n>Worm::PlainBytes-17)throw Fault(ErrorKind::Invalid,"Worm message exceeds window");
    if(message.Kind==WormKind::Facet && !DecodeEvidenceReference(message.Payload))
        throw Fault(ErrorKind::Invalid,"invalid Worm Facet");
    if((message.Kind==WormKind::Scale&&n!=0)||static_cast<unsigned>(message.Kind)==3)
        throw Fault(ErrorKind::Invalid,"invalid local Scale notice");
    if(message.Kind==WormKind::Text && !ValidUtf8(std::string_view(
        reinterpret_cast<const char*>(message.Payload.data()),message.Payload.size())))
        throw Fault(ErrorKind::Invalid,"Worm text is not UTF-8");
}
std::size_t Length(const WormMessage& message){return 15+message.Payload.size();}
void EncodeOne(Bytes& data,const WormMessage& msg){
    Check(msg);
    Append(data,msg.SenderPrefix);data.push_back(static_cast<Byte>(msg.Kind));
    Append(data,msg.TailID);AppendU16(data,static_cast<std::uint16_t>(msg.Payload.size()));
    Append(data,msg.Payload);
}
WormMessage DecodeOne(Reader& r){
    WormMessage msg;
    msg.SenderPrefix=r.Take<8>();msg.Kind=static_cast<WormKind>(r.U8());
    msg.TailID=r.Take<4>();
    const auto len=r.U16();const auto payload=r.Slice(len);
    msg.Payload.assign(payload.begin(),payload.end());Check(msg);return msg;
}
}
std::array<Byte,Worm::PlainBytes> EncodeWormMessages(std::span<const WormMessage> messages){
    Bytes data;data.reserve(Worm::PlainBytes);AppendU16(data,0);
    for(const auto& msg:messages){
        if(data.size()+Length(msg)>Worm::PlainBytes)
            throw Fault(ErrorKind::Overflow,"Worm messages exceed rolling window");
        if(msg.Kind==WormKind::Scale)throw Fault(ErrorKind::Invalid,"local notice in Worm");
        EncodeOne(data,msg);
    }
    const auto used=static_cast<std::uint16_t>(data.size()-2);
    data[0]=static_cast<Byte>((used|0x8000)>>8);data[1]=static_cast<Byte>(used);
    std::array<Byte,Worm::PlainBytes> out{};
    RandomFill(out);std::copy(data.begin(),data.end(),out.begin());
    return out;
}
std::vector<WormMessage> DecodeWormMessages(std::span<const Byte> plain){
    if(plain.size()!=Worm::PlainBytes)throw Fault(ErrorKind::Invalid,"wrong decrypted Worm size");
    Reader header(plain);const auto label=header.U16();
    if(!(label&0x8000))throw Fault(ErrorKind::Invalid,"unsupported Worm message format");
    const auto used=static_cast<std::size_t>(label&0x7fff);
    if(used>Worm::PlainBytes-2)throw Fault(ErrorKind::Invalid,"Worm used length exceeds window");
    Reader r(plain.subspan(2,used));std::vector<WormMessage> messages;
    while(r.Remaining()){
        auto msg=DecodeOne(r);
        if(msg.Kind==WormKind::Scale)throw Fault(ErrorKind::Invalid,"local notice in Worm");
        messages.push_back(std::move(msg));
    }
    return messages;
}
// Only the outgoing window is bounded. Older messages survive in local history.
static void Window(std::vector<WormMessage>& messages){
    std::size_t used=2;
    auto begin=messages.end();
    while(begin!=messages.begin()){
        used+=Length(*std::prev(begin));
        if(used>Worm::PlainBytes)break;
        --begin;
    }
    messages.erase(messages.begin(),begin);
}
static void MergeRolling(std::vector<WormMessage>& into,const std::vector<WormMessage>& incoming){
    // The preceding incoming ID already has a place; only the next anchor needs a search.
    auto after=into.end();
    for(auto it=incoming.begin();it!=incoming.end();++it){
        Check(*it);
        auto at=std::ranges::find(into,it->TailID,&WormMessage::TailID);
        if(at==into.end()){
            auto next=into.end();
            for(auto j=std::next(it);j!=incoming.end() && next==into.end();++j)
                next=std::ranges::find(into,j->TailID,&WormMessage::TailID);
            at=into.insert(next==into.end()?after:next,*it);
        }
        after=std::next(at);
    }
}
void Prism::Persist(bool credentials) const {Custody.Save(*this,credentials);}
std::size_t Prism::WormCount() const noexcept {return Custody.Scales.size();}
std::vector<WormRecord> Prism::Records() const {
    std::vector<WormRecord> result;
    for(const auto& [arc,scale]:Custody.Scales){
        const auto* label=NameFor(arc);
        result.push_back({arc,scale.PeerArc,scale.Owner,label && !label->empty()?*label:scale.Name(),scale.Peer,scale.Incoming});
    }
    return result;
}
void Prism::Store(const Core::Key& arc,Covet::Scale scale,bool restoring){
    auto& facet=*Ensure(arc,Clock::now(),true);
    facet.EtchedUntil=Time::min();
    facet.Kind=FacetKind::Worm;
    if(facet.Text.empty())SetName(arc,scale.Name());
    if(auto& head=facet.Type.WormHead;head)try{scale.OpenVerified(head->Packet);}catch(const Core::Fault&){head.reset();}
    Custody.Scales.emplace_back(arc,std::move(scale));
    if((!restoring || Custody.Portable) && !Blocked(arc))SetInterest(arc,Mode::Retained);
}
void Prism::ClearWormFacet(const Core::Key& arc){
    if(!Blocked(arc))Facets.erase(arc);
    else Facets.at(arc).Type.WormHead.reset();
    for(auto& [key,facet]:Facets)std::erase_if(facet.Type.Scales,[&](const auto& item){return item.second.Packet.WormArc==arc;});
    std::erase_if(History,[&](const Tail& t){return t.Arc==arc;});
}
bool Prism::KillWorm(const Core::Key& arc){
    if(!std::erase_if(Custody.Scales,[&](const auto& entry){return entry.first==arc;}))return false;
    ClearWormFacet(arc);
    Persist();
    return true;
}
std::vector<Core::Key> Prism::ExpireWorms(Hex::Wall::time_point now){
    std::vector<Core::Key> dead;
    std::erase_if(Custody.Scales,[&](const auto& entry){if(entry.second.Live(now))return false;dead.push_back(entry.first);return true;});
    for(const auto& arc:dead)ClearWormFacet(arc);
    if(!dead.empty()){std::ranges::sort(dead);Persist();}return dead;
}
bool Prism::HasWorm(const Core::Key& address) const noexcept {return Custody.FindScale(address)!=nullptr;}
const Covet::Scale* Prism::ScaleFor(const Core::Key& address) const noexcept {return Custody.FindScale(address);}
std::optional<std::vector<WormMessage>> Prism::MessagesFor(const Core::Key& arc) const {
    std::vector<WormMessage> messages;
    for(const auto& tail:History)if(tail.Arc==arc)if(const auto* msg=std::get_if<WormMessage>(&tail.Evidence);msg&&msg->Kind!=WormKind::Scale)messages.push_back(*msg);
    if(messages.empty())return {};
    return messages;
}
void Prism::SetTailCapacity(std::size_t count){
    TailCapacity=std::min<std::size_t>(500,count);
    if(History.size()>TailCapacity){History.erase(History.begin(),History.end()-static_cast<std::ptrdiff_t>(TailCapacity));Persist(false);}
}
static void AppendTail(std::vector<Prism::Tail>& tails,Prism::Tail entry,std::size_t limit){
    if(limit && tails.size()>=limit)tails.erase(tails.begin());
    tails.push_back(std::move(entry));
}
static bool Concerns(const Core::Quark& receipt,std::span<const Core::Key> ours){
    return std::ranges::find(ours,receipt.Sender)!=ours.end() || std::ranges::find(ours,receipt.Recipient)!=ours.end();
}
static bool RememberReceipt(std::vector<Prism::Tail>& tails,const Core::Hash& arc,
                            const Core::Quark& q,std::size_t limit){
    if(std::ranges::any_of(tails,[&](const Prism::Tail& tail){
        const auto* saved=std::get_if<Core::Quark>(&tail.Evidence);
        return tail.Arc==arc && saved && saved->Child==q.Child;
    }))return false;
    AppendTail(tails,{arc,q},limit);
    return true;
}
// No limit for the transient display. Only bounded, retained evidence is persisted.
static bool Fill(const Core::Singularity& state,std::span<const Core::Key> ours,
                 std::vector<Prism::Tail>& tails,std::size_t limit=0,std::span<const Core::Hash> previous={}){
    const auto& arc=state.FieldDefinition.FieldAddress;
    bool changed=false;
    for(const auto& [sender,cell]:state.Strings)if(cell.Receipt){
        const auto& q=*cell.Receipt;
        if(!Concerns(q,ours))continue;
        if(std::ranges::binary_search(previous,q.Child))continue;
        if(RememberReceipt(tails,arc,q,limit))changed=true;
    }
    for(const auto& [sender,proof]:state.Annihilations){
        if(std::ranges::any_of(tails,[&](const Prism::Tail& tail){
            const auto* saved=std::get_if<Core::CompactAntiMatter>(&tail.Evidence);
            return tail.Arc==arc && saved && saved->Sender==sender;
        }))continue;
        if(limit)proof.Verify();
        AppendTail(tails,{arc,proof},limit);
        changed=true;
    }
    return changed;
}
std::vector<Prism::Tail> Prism::CurrentTails(const Core::Key& arc,std::span<const Core::Key> ours) const {
    // Read-only local presentation; a block is not a history deletion.
    std::vector<Tail> result;
    if(const auto field=Core.Fields().find(arc);field!=Core.Fields().end()){
        // History is bounded and local. Include current evidence from before
        // retention began (or with retention disabled), without duplicating it.
        for(const auto& t:History)if(t.Arc==arc)result.push_back(t);
        const auto retained=result.size();
        Fill(field->second.Current,ours,result);
        // Snapshot-only evidence has no local arrival order. Keep the newest
        // retained Tail at the bottom without reordering either group.
        if(retained && result.size()>retained)
            std::rotate(result.begin(),result.begin()+static_cast<std::ptrdiff_t>(retained),result.end());
    }else if(const auto* scale=ScaleFor(arc);scale)if(const auto* head=LocalHead(arc))
        for(auto& message:scale->Inspect(*head))result.push_back({arc,std::move(message)});
    return result;
}
void Prism::ForgetTails(const Core::Key& arc){
    if(std::erase_if(History,[&](const Tail& t){return t.Arc==arc;}))Persist(false);
}
bool Prism::Known(const Core::Key& arc,const WormMessage& message) const {
    for(const auto& tail:History)if(tail.Arc==arc)
        if(const auto* msg=std::get_if<WormMessage>(&tail.Evidence);msg && msg->TailID==message.TailID)return true;
    return false;
}
void Prism::Assign(const Core::Key& arc,WormMessage& message,std::span<const WormMessage> current) const {
    while(message.TailID==std::array<Byte,4>{} || Known(arc,message) ||
          std::ranges::find(current,message.TailID,&WormMessage::TailID)!=current.end())
        RandomFill(message.TailID);
}
bool Prism::RememberMessage(const Core::Key& arc,const WormMessage& message){
    if(!TailCapacity || Known(arc,message))return false;
    AppendTail(History,{arc,message},TailCapacity);
    return true;
}
Core::Bytes Prism::EncodeTail(const Tail& tail){
    Core::Bytes bytes;Core::Append(bytes,tail.Arc);
    if(const auto* q=std::get_if<Core::Quark>(&tail.Evidence)){bytes.push_back(0);Core::Append(bytes,q->Wire());}
    else if(const auto* msg=std::get_if<WormMessage>(&tail.Evidence)){bytes.push_back(1);EncodeOne(bytes,*msg);}
    else {bytes.push_back(2);Core::Append(bytes,std::get<Core::CompactAntiMatter>(tail.Evidence).ProofBytes());}
    return bytes;
}
Core::Bytes Prism::EncodeTails() const {
    Core::Bytes bytes;Core::AppendU16(bytes,static_cast<std::uint16_t>(History.size()));
    for(const auto& tail:History)Core::Append(bytes,EncodeTail(tail));
    return bytes;
}
void Prism::DecodeTails(std::span<const Core::Byte> bytes){
    Core::Reader reader(bytes);const auto count=reader.U16();if(count>500)throw std::runtime_error("Tails capacity exceeded");
    std::vector<Tail> restored;
    for(std::size_t i=0;i<count;++i){
        const auto arc=reader.Take<32>();const auto kind=reader.U8();
        if(kind==0){auto q=Core::Quark::Decode(reader.Slice(Core::QuarkBytes),arc);restored.push_back({arc,std::move(q)});}
        else if(kind==1){auto msg=DecodeOne(reader);if(HasWorm(arc))restored.push_back({arc,std::move(msg)});}
        else if(kind==2){auto proof=Core::CompactAntiMatter::FromProof(arc,reader.Slice(Core::CompactProofBytes));restored.push_back({arc,std::move(proof)});}
        else throw std::runtime_error("Invalid Tail kind");
    }
    reader.Finish();
    if(restored.size()>TailCapacity)restored.erase(restored.begin(),restored.end()-static_cast<std::ptrdiff_t>(TailCapacity));
    History=std::move(restored);
}
std::vector<WormMessage> Prism::Rolling(const Core::Key& arc,Covet::Scale& scale){
    if(const auto& head=Facets.at(arc).Type.WormHead;head && head->Packet.Live())return scale.OpenVerified(head->Packet);
    auto retained=MessagesFor(arc);
    if(!retained)return {};
    Window(*retained);
    return std::move(*retained);
}
void Prism::ScaleNotice(const Core::Key& address,const Core::Key& sender){
    WormMessage notice;notice.Kind=WormKind::Scale;
    std::copy_n(sender.begin(),8,notice.SenderPrefix.begin());
    Assign(address,notice);
    RememberMessage(address,notice);Persist(false);
}
bool Prism::Accept(OpenedWorm opened){
    const auto address=opened.Material.Address();
    if(!opened.Material.Live() || HasWorm(address) || Blocked(address))return false;
    if(WormCount()>=PrivateWormLimit)throw std::runtime_error("Worm limit reached (64)");
    opened.Material.PeerArc=opened.Sender;opened.Material.Owner=opened.Recipient;opened.Material.Peer=std::move(opened.SenderName);opened.Material.Incoming=true;
    Store(address,std::move(opened.Material));
    if(const auto* head=FindWorm(address)){for(const auto& msg:Custody.FindScale(address)->OpenVerified(*head))RememberMessage(address,msg);}
    else Snapshot(address);
    Persist();
    ScaleNotice(address,opened.Sender);
    return true;
}
Core::Key Prism::CommitCreated(PreparedWorm prepared,const Core::Key& recipient,std::string recipientName){
    const auto address=prepared.Material.Address();
    if(HasWorm(address) || Blocked(address))throw std::runtime_error("Worm already open or blocked");
    if(WormCount()>=PrivateWormLimit)throw std::runtime_error("Worm limit reached (64)");
    prepared.Material.PeerArc=recipient;prepared.Material.Owner=prepared.Sender;prepared.Material.Peer=std::move(recipientName);
    Store(address,std::move(prepared.Material));Snapshot(address);Persist();return address;
}
bool Prism::Merge(const Relic::Worm& state){
    if(!HasWorm(state.Address) || Blocked(state.Address))return false;
    state.Verify();return MergeVerified(state);
}
bool Prism::MergeVerified(const Relic::Worm& state){
    auto* scale=Custody.FindScale(state.Address);if(!scale || Blocked(state.Address))return false;
    const auto* previous=FindWorm(state.Address);const bool evolved=previous && state.Age>previous->Age;
    const auto age=scale->Age();auto prior=Rolling(state.Address,*scale);auto incoming=scale->OpenVerified(state);
    if(evolved)for(auto& [arc,facet]:Facets)for(auto& [hash,entry]:facet.Type.Scales)
        if(entry.Packet.WormArc==state.Address)entry.Pending=false;
    bool changed=false;
    for(const auto& message:incoming)if(std::ranges::none_of(prior,[&](const auto& old){return old.TailID==message.TailID;})){
        changed=RememberMessage(state.Address,message) || changed;
    }
    auto merged=prior;MergeRolling(merged,incoming);Window(merged);
    const auto& head=Facets.at(state.Address).Type.WormHead;
    if(merged!=prior || !head || state.Age>head->Packet.Age){
        if(merged==incoming && (!head || state.Age>=head->Packet.Age))StoreHead(state,Source::Local);
        else StoreHead(scale->Publish(merged),Source::Local);
    }
    if(changed || scale->Age()>age)Persist(scale->Age()>age);
    return changed || merged!=prior;
}
Relic::Worm Prism::Snapshot(const Core::Key& address){
    auto* scale=Custody.FindScale(address);if(!scale || Blocked(address))throw std::runtime_error("Unknown or blocked Worm");
    auto state=scale->Publish(Rolling(address,*scale));StoreHead(state,Source::Local);return state;
}
Prism::Published Prism::Prepare(const Core::Key& address,Relic::WormMessage message){
    auto* scale=Custody.FindScale(address);if(!scale || Blocked(address))throw std::runtime_error("Worm unavailable");
    Check(message);
    auto updated=Rolling(address,*scale);
    Assign(address,message,updated);
    updated.push_back(std::move(message));
    Window(updated);
    auto packet=scale->Publish(updated);return {std::move(packet),std::move(updated)};
}
void Prism::Commit(const Core::Key& address,Published update){
    if(!HasWorm(address))throw std::runtime_error("Unknown Worm");
    if(update.Packet.Address!=address || Blocked(address))throw std::runtime_error("Worm publication does not match active Facet");
    if(!update.Messages.empty())RememberMessage(address,update.Messages.back());
    StoreHead(update.Packet,Source::Local);Persist(false);
}

// Only private rolling computational heads survive awakening. No remote cache or leases.
bool Prism::SaveMemory(const std::filesystem::path& file) const {
    std::ostringstream out;
    for(const auto& [arc,facet]:Facets)
        if(const auto& head=facet.Type.WormHead;head && HasWorm(arc) && head->Packet.Live())
            out<<Core::Hex(head->Packet.Wire())<<'\n';
    return Verse(file,out.str());
}
void Prism::LoadMemory(const std::filesystem::path& file){
    std::ifstream in(file);std::string value;
    while(in>>value)try{
        if(const auto bytes=FromHex(value);bytes && bytes->size()==Worm::Size)RestoreHead(Worm::Decode(*bytes));
    }catch(const std::exception& error){std::cerr<<"Prism skipped invalid material: "<<error.what()<<'\n';}
}

std::vector<Core::Hash> Prism::FieldArcs() const {
    std::vector<Core::Hash> arcs;for(const auto& [arc,state]:Core.Fields())arcs.push_back(arc);return arcs;
}
Prism::FieldView Prism::Describe(const Core::Hash& field) const {
    const auto& state=Core.Fields().at(field).Current;
    const auto keys=Custody.IdentityKeys();
    std::uint64_t held=0;for(const auto& key:keys)held+=state.Balance(key);
    return {state.FieldDefinition.FieldName,state.FieldDefinition.CurrencyName,state.FieldDefinition.Mass,held,state.Strings.size()};
}
std::uint64_t Prism::Balance(const Core::Hash& field,const Core::Key& owner) const {return Core.Fields().at(field).Current.Balance(owner);}
bool Prism::ContinuumPending(const Core::Hash& field)const{
    if(!Custody.Incremental())return false;
    const auto owner=Custody.PublicArc();if(!owner)return false;
    const auto it=Core.Fields().find(field);
    return !Custody.Ready(field,*owner,it==Core.Fields().end()?nullptr:it->second.Current.Latest(*owner));
}
bool Prism::ShouldRetain(const Core::Hash& field) const {
    if(Pinned(field))return true; // Includes blocked Fields: keep the local snapshot.
    const auto it=Core.Fields().find(field);if(it==Core.Fields().end())return false;
    const auto& state=it->second.Current;
    const auto keys=Custody.IdentityKeys();
    for(const auto& key:keys){
        if(state.Balance(key)>0 || state.Latest(key) || state.Frozen(key))return true;
        for(const auto& [child,q]:state.Invitations)if(q.Sender==key || q.Recipient==key)return true;
    }
    return false;
}
Core::Packet Prism::FieldEvidence(const Core::Hash& field) const {
    const auto& position=Core.Fields().at(field);
    return Core::Packet::SingularityPacket(position.Current,position.Fingerprint);
}
Core::Hash Prism::PrimeField(Core::Field field){const auto arc=Core.PrimeField(std::move(field));++fieldRevision;Touch(arc);return arc;}
PersonalCell Prism::ReadPersonal(const Core::Void::Position& field,Core::Key owner){
    const auto& state=field.Current;PersonalCell view;view.Fingerprint=field.Fingerprint;
    if(auto it=state.Strings.find(owner);it!=state.Strings.end())view.Cell=it->second;
    view.Birth=state.IsBirthState(owner);view.Frozen=state.Frozen(owner);
    if(const auto* q=Core::Occlusions::InvitationFor(state,owner))view.Invitation=*q;
    if(const auto* q=Core::Occlusions::PrimeFunding(state,owner))view.Funding=*q;
    return view;
}
const PersonalCell& Prism::Personal(Core::Hash field,Core::Key owner){
    auto* facet=Ensure(field,Clock::now(),true);if(!facet)throw std::runtime_error("personal Facet capacity");
    auto& data=facet->Type;const auto& realized=Core.Fields().at(field);
    if(data.FieldFingerprint!=realized.Fingerprint){data.Personal.clear();data.FieldFingerprint=realized.Fingerprint;}
    if (const auto it = data.Personal.find(owner); it != data.Personal.end()) return it->second;
    return data.Personal.emplace(owner, ReadPersonal(realized, owner)).first->second;
}
Core::Outcome Prism::Activate(Core::Hash field){
    Core::Outcome result{Core::Notice::EvidenceOnly,{}, {},""};
    bool remembered=false;
    for(const auto& key:Custody.Signers(field))while(true){
        const auto& cell=Personal(field,key);
        const auto q=Custody.Excite(field,key,cell);if(!q)break;
        // A sender can advance again before we join. Keep the signed
        // invitation that this Prime will consume, not the latest String.
        const auto invitation=cell.Invitation;
        auto packet=Core::Packet::QuarkPacket(*q);auto admitted=Core.Observe(packet,false);
        if(admitted.Result!=Core::Notice::Advanced)break;
        ++fieldRevision;
        result.Result=Core::Notice::Advanced;result.Outbox.push_back(std::move(packet));result.Fingerprint=admitted.Fingerprint;
        if(TailCapacity && invitation && invitation->Tail[1] && !Blocked(field)){
            if(RememberReceipt(History,field,*invitation,TailCapacity))remembered=true;
        }
    }
    if(remembered)try{Persist(false);}
    catch(const std::exception& error){std::cerr<<"Gluon memo capture: "<<error.what()<<'\n';}
    for(const auto& key:Custody.IdentityKeys())(void)Personal(field,key);
    return result;
}
unsigned Prism::Continuum(const Core::Hash& field,const Core::Key& owner) const {
    const auto* prior=Core.Fields().contains(field)?Core.Fields().at(field).Current.Latest(owner):nullptr;
    const auto* saved=Custody.Last(field,owner);
    return std::max<unsigned>(prior?prior->Cusp:0,saved?saved->Cusp:0);
}
bool Prism::Purging(const Core::Hash& field) const {
    const auto it=Facets.find(field);
    return it!=Facets.end() && it->second.Type.Purge && Core.AwaitingReplacement(field);
}
void Prism::RequestReplacement(Core::Hash field,bool purge,std::optional<Core::Key> owner){
    auto* facet=Ensure(field,Clock::now(),true);if(!facet)throw std::runtime_error("acquisition Facet capacity");
    facet->Type.Purge.reset();
    if(purge && owner){
        if(!Custody.CanSign(field,*owner))throw Core::Fault(Core::ErrorKind::SignatureInvalid,"Purge needs a bound identity");
        const auto cusp=Continuum(field,*owner);
        if((cusp/10+1)*10>UINT16_MAX)throw Core::Fault(Core::ErrorKind::Overflow,"Cusp exhausted");
        facet->Type.Purge=std::pair{*owner,cusp};
    }
    // Do not protect a stale Glyph against its own newer Invoke. Apply checks
    // the signed transition first; all other economic constraints stay in Core.
    auto protect=Custody.Signers(field);
    if(!purge && ContinuumPending(field))
        if(const auto ownerKey=Custody.PublicArc())std::erase(protect,*ownerKey);
    Core.RequestReplacement(field,purge,std::move(protect));
}
Core::Outcome Prism::Apply(Core::Phase evidence,bool projected){
    const auto& packet=evidence.Evidence();
    const auto field=packet.FieldAddress();
    const auto& fields=Core.Fields();
    const auto prior=fields.find(field);
    const auto ours=Custody.IdentityKeys();
    std::optional<Core::Hash> previous;
    std::vector<Core::Hash> receipts;
    if(prior!=fields.end()){
        previous=prior->second.Fingerprint;
        if(TailCapacity && !ours.empty())for(const auto& [sender,cell]:prior->second.Current.Strings)
            if(cell.Receipt && Concerns(*cell.Receipt,ours))receipts.push_back(cell.Receipt->Child);
    }
    // A saved Child is a check on our own String only. Other balances and
    // other participants' Strings may advance without changing that Child.
    if(Custody.Incremental())if(const auto* remote=std::get_if<Core::Singularity>(&packet.Content)){
        const auto facet=Facets.find(field);
        const bool purge=facet!=Facets.end() && facet->second.Type.Purge && Core.AwaitingReplacement(field);
        if(const auto signer=Custody.PublicArc();signer && Custody.Last(field,*signer)){
            const auto* q=remote->Latest(*signer);
            if(!purge && !Custody.Ready(field,*signer,q) && !remote->Frozen(*signer)){
                // Never suppress a verified conflict proof produced by Phase.
                const bool conflict=std::ranges::any_of(evidence.Outward(),[&](const auto& p){
                    const auto* proof=std::get_if<Core::CompactAntiMatter>(&p.Content);
                    return proof && proof->Sender==*signer;
                });
                if(!conflict)throw Core::Fault(Core::ErrorKind::Continuum,"Singularity does not match Invoke Continuum");
            }
            if(purge && !q && !remote->Frozen(*signer))
                throw Core::Fault(Core::ErrorKind::Continuum,"Purge needs a signed String");
        }
    }
    // Retain the highest realized pre-acquisition Cusp. Never sign on an unadmitted snapshot.
    if(auto it=Facets.find(field);it!=Facets.end() && it->second.Type.Purge && Core.AwaitingReplacement(field)){
        auto& [owner,cusp]=*it->second.Type.Purge;
        if(prior!=fields.end())if(const auto* q=prior->second.Current.Latest(owner))cusp=std::max<unsigned>(cusp,q->Cusp);
        if(const auto* remote=std::get_if<Core::Singularity>(&packet.Content))if(const auto* q=remote->Latest(owner);q && !remote->Frozen(owner))
            if((std::max<unsigned>(cusp,q->Cusp)/10+1)*10>UINT16_MAX)throw Core::Fault(Core::ErrorKind::Overflow,"Purge Cusp exhausted");
    }
    auto outcome=Core.Observe(std::move(evidence),projected);
    if(!fields.contains(field))return outcome;
    auto& purge=Ensure(field,Clock::now(),true)->Type.Purge;
    if(outcome.Result==Core::Notice::StartingPoint && !Core.AwaitingReplacement(field) && purge){
        const auto [owner,cusp]=*purge;purge.reset();
        if(auto root=Custody.Root(field,owner,Personal(field,owner),cusp)){
            auto prime=Core::Packet::QuarkPacket(*root);auto admitted=Core.Observe(prime,false);
            if(admitted.Result!=Core::Notice::Advanced)throw std::runtime_error("Purge root not admitted");
            outcome.Outbox.push_back(std::move(prime));outcome.Fingerprint=admitted.Fingerprint;
        }
    }
    if(outcome.Realized()){
        auto active=Activate(field);
        if(active.Fingerprint)outcome.Fingerprint=active.Fingerprint;
        std::ranges::move(active.Outbox,std::back_inserter(outcome.Outbox));
    }else for(const auto& key:ours)(void)Personal(field,key);
    const auto& current=fields.at(field);
    if(previous!=current.Fingerprint){++fieldRevision;Touch(field);}
    if(outcome.Recordable() && TailCapacity && !Blocked(field))try {
        std::ranges::sort(receipts);
        if(Fill(current.Current,ours,History,TailCapacity,receipts))Persist(false);
    } catch(const std::exception& error){std::cerr<<"Tail capture: "<<error.what()<<'\n';}
    return outcome;
}
EvidenceEvent Prism::CollectEconomic(Focus& focus,std::span<const Core::Byte> bytes){
    focus.ResizeSet(SetCapacity());
    return focus.Machines.Next().Economic(*this,focus,bytes);
}
void Prism::SaveFieldState(const std::filesystem::path& folder,const Core::Hash& field) const {
    const auto it=Core.Fields().find(field);
    if(it==Core.Fields().end())throw std::runtime_error("Field state cannot save an unknown Field");
    const auto bytes=Core::SnapshotWire(it->second.Current,it->second.Fingerprint);
    Verse(folder/(Core::Hex(field)+".singularity"),bytes);
}
Core::Hash Prism::AdmitSavedField(std::span<const Core::Byte> bytes,std::string_view expected){
    if(bytes.empty() || bytes.size()>Core::MaxSnapshotBytes)throw std::runtime_error("Invalid Field size");
    const auto packet=Core::Packet::Decode(bytes);
    const auto* state=std::get_if<Core::Singularity>(&packet.Content);
    if(!state||Core::Hex(packet.FieldAddress())!=expected)
        throw std::runtime_error("Field address and local Field state name disagree");
    if(Core.Fields().contains(packet.FieldAddress()))
        throw std::runtime_error("Field already present; refusing Field state replacement");
    const auto outcome=Core.Observe(packet);
    if(outcome.Result!=Core::Notice::StartingPoint)
        throw std::runtime_error("local Field state was not independently admitted");
    return packet.FieldAddress();
}
FieldStates Prism::RestoreFieldStates(const std::filesystem::path& folder) {
    FieldStates report;
    if(folder.empty())return report;
    std::error_code ec;
    const bool exists=std::filesystem::exists(folder,ec);
    if(ec)throw std::runtime_error("Field state directory inaccessible: "+ec.message());
    if(!exists)return report;
    for(const auto& entry:std::filesystem::directory_iterator(folder)){
        if(!entry.is_regular_file()||entry.path().extension()!=".singularity")continue;
        try {
            if(entry.path().stem().string().size()!=64 ||
                entry.file_size()==0 || entry.file_size()>Core::MaxSnapshotBytes)
                throw std::runtime_error("invalid Field state filename or size");
            std::ifstream in(entry.path(),std::ios::binary);
            if(!in)throw std::runtime_error("cannot read Field state");
            Core::Bytes bytes(static_cast<std::size_t>(entry.file_size()));
            in.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));
            if(!in || in.peek()!=std::char_traits<char>::eof())
                throw std::runtime_error("incomplete or extended Field state");
            report.Fields.push_back(AdmitSavedField(bytes,entry.path().stem().string()));
        }catch(const std::exception& failure){
            report.Rejected.push_back(entry.path().filename().string()+": "+failure.what());
        }
    }
    return report;
}
}
