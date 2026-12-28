#include "Relic/Shell/Focus/Focus.hpp"
#include "Relic/Core/Horizon/Trace/Trace.hpp"
#include <algorithm>
#include <limits>
#include <utility>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cerrno>
#include <cstring>

namespace Relic {
namespace {
using namespace Core;
constexpr std::array<Byte,4> Magic={0x4f,0x43,0x38,0x35}; // "OC85"
constexpr std::size_t SnapshotHeader=StateHeaderBytes+32;
constexpr std::size_t MaxChunkCount=(MaxSnapshotBytes+Focus::ChunkPayloadBytes-1)/Focus::ChunkPayloadBytes;
static_assert(MaxChunkCount<=UINT16_MAX);
}
int Focus::Open(const std::string& address,std::uint16_t port){
    sockaddr_in endpoint{};
    endpoint.sin_family=AF_INET;
    endpoint.sin_port=htons(port); // Port zero is valid only for a local bind.
    if(inet_pton(AF_INET,address.c_str(),&endpoint.sin_addr)!=1)
        throw std::runtime_error("expected numeric IPv4 bind address: "+address);
    int descriptor=::socket(AF_INET,SOCK_DGRAM,0);
    if(descriptor<0)throw std::runtime_error("UDP socket failed: "+std::string(std::strerror(errno)));
    // Limited broadcast discovery uses this socket, never a new interface or thread.
    // SO_REUSEADDR also permits same-port localhost discovery smoke tests.
    const int enabled=1;
    if(::setsockopt(descriptor,SOL_SOCKET,SO_BROADCAST,&enabled,sizeof(enabled))!=0 ||
       ::setsockopt(descriptor,SOL_SOCKET,SO_REUSEADDR,&enabled,sizeof(enabled))!=0) {
        const auto why=std::string(std::strerror(errno));
        ::close(descriptor);descriptor=-1;
        throw std::runtime_error("UDP socket options failed: "+why);
    }
    if(::bind(descriptor,reinterpret_cast<const sockaddr*>(&endpoint),sizeof(endpoint))!=0) {
        const auto why=std::string(std::strerror(errno));
        ::close(descriptor);descriptor=-1;
        throw std::runtime_error("UDP bind failed: "+why);
    }
    return descriptor;
}
void Focus::Close(int socket){if(socket>=0)::close(socket);}
std::optional<std::pair<Core::Bytes,Origin>> Focus::Read(int socket,std::size_t* wireSize){
    // One extra byte detects oversize UDP datagrams even when recvfrom truncates.
    std::array<Core::Byte,Focus::MaxDatagramBytes+1> buffer{};
    sockaddr_in sender{};
    socklen_t length=sizeof(sender);
    const ssize_t count=::recvfrom(socket,buffer.data(),buffer.size(),MSG_DONTWAIT|MSG_TRUNC,
        reinterpret_cast<sockaddr*>(&sender),&length);
    if(count<0){
        if(errno==EAGAIN || errno==EWOULDBLOCK || errno==EINTR)return std::nullopt;
        throw std::runtime_error("UDP receive failed: "+std::string(std::strerror(errno)));
    }
    Origin from;
    std::memcpy(from.Bytes.data(), &sender.sin_addr, 4);
    std::memcpy(from.Bytes.data()+4, &sender.sin_port, 2);
    if(wireSize)*wireSize=static_cast<std::size_t>(count);
    return std::make_pair(Core::Bytes(buffer.begin(),buffer.begin()+std::min(static_cast<std::size_t>(count),buffer.size())),std::move(from));
}
void Focus::Write(int socket,std::span<const Core::Byte> bytes,const Origin& destination){
    if(bytes.empty() || bytes.size()>MaxDatagramBytes)throw std::runtime_error("direct datagram exceeds selected UDP frame size");
    if(!destination.Port())throw std::runtime_error("destination UDP port is zero");
    sockaddr_in addr{};
    addr.sin_family=AF_INET;
    std::memcpy(&addr.sin_addr, destination.Bytes.data(), 4);
    std::memcpy(&addr.sin_port, destination.Bytes.data()+4, 2);
    const ssize_t sent=::sendto(socket,bytes.data(),bytes.size(),0,reinterpret_cast<const sockaddr*>(&addr),sizeof(addr));
    if(sent<0 || static_cast<std::size_t>(sent)!=bytes.size())throw std::runtime_error("UDP direct send failed: "+std::string(std::strerror(errno)));
}
void FocusOrigins::Mark(std::uint16_t index,const Origin& from,std::size_t limit){
    if(index>=Total || !from.Port())return;
    // Bound estimated bitmap and map storage independently of payload bytes.
    limit=std::min(limit,(2u*1024u*1024u)/(96u+(static_cast<std::size_t>(Total)+7)/8));
    if(Suppliers.size()>=limit && !Suppliers.contains(from))return;
    auto& bits=Suppliers[from];const auto slot=static_cast<std::size_t>(index)/8;
    if(bits.size()<=slot)bits.resize(slot+1);
    bits[slot]|=static_cast<Core::Byte>(1u<<(index%8));
}
void FocusOrigins::Seal(std::span<const Core::Byte> snapshot){
    Exact=Core::Digest("MOWSIE:CHUNK-ORIGINS",snapshot);
    Parts.reserve(Total);
    for(std::size_t offset=0;offset<snapshot.size();offset+=Focus::ChunkPayloadBytes)
        Parts.push_back(Core::Digest("MOWSIE:FRAGMENT",snapshot.subspan(offset,std::min(Focus::ChunkPayloadBytes,snapshot.size()-offset))));
}
bool FocusOrigins::MarkCompleted(std::uint16_t index,std::span<const Core::Byte> payload,const Origin* from,std::size_t limit){
    if(index>=Parts.size() || Parts[index]!=Core::Digest("MOWSIE:FRAGMENT",payload))return false;
    if(from)Mark(index,*from,limit);
    return true;
}
bool FocusOrigins::Matches(std::span<const Core::Byte> snapshot) const {
    return Exact && *Exact==Core::Digest("MOWSIE:CHUNK-ORIGINS",snapshot);
}
bool FocusOrigins::Supplied(std::size_t index,const Origin& origin) const {
    const auto it=Suppliers.find(origin);const auto slot=index/8;
    return index<Total && it!=Suppliers.end() && slot<it->second.size() &&
           (it->second[slot]&(1u<<(index%8)));
}
Focus::Kind Focus::Classify(std::span<const Core::Byte> bytes,PreparedDatagram* input){
    if(bytes.empty())return Kind::Invalid;
    if(bytes.size()==Heartbeat::ScribeBytes){
        auto beat=Heartbeat::Decode(bytes);
        if(!beat)return Kind::Invalid;
        if(input)input->Parsed=std::move(*beat);
        return Kind::Heartbeat;
    }
    if(Focus::Framed(bytes))return Kind::Fragment;
    switch(bytes.size()){
    case 4: // Incomplete Arc framing; Respond only acts on 16 or 32 bytes.
    case Arcs::BeveledBytes:return Kind::DiminishedArc;
    case 6:return Kind::Blink;
    case Arcs::FullBytes:return Kind::Arc;
    case Core::RoutedQuarkBytes:return Kind::Quark;
    case Core::AntiMatterWireBytes:return Kind::AntiMatter;
    case Scale::Size:return Kind::Scale;
    case Worm::Size:return Kind::Worm;
    default:return bytes.size()>=SnapshotHeader+Core::StringBytes && bytes.size()<=Core::MaxSnapshotBytes?Kind::Snapshot:Kind::Invalid;
    }
}
bool Focus::Framed(std::span<const Core::Byte> bytes) {
    return bytes.size()>HeaderBytes && bytes.size()<=MaxDatagramBytes &&
        std::equal(Magic.begin(),Magic.end(),bytes.begin());
}
std::vector<Core::Bytes> Focus::Split(std::span<const Core::Byte> snapshot) {
    using namespace Core;
    // Only publish an independently verified, self-consistent snapshot.
    const auto parsed=ParseSnapshot(snapshot);
    parsed.State.Validate();
    const std::size_t total=(snapshot.size()+ChunkPayloadBytes-1)/ChunkPayloadBytes;
    if(total>MaxChunkCount || total>std::numeric_limits<std::uint16_t>::max())
        throw Fault(ErrorKind::Invalid,"Singularity exceeds chunk index capacity");
    const Hash fingerprint=parsed.ClaimedFingerprint;
    const Hash& field=parsed.State.FieldDefinition.FieldAddress;
    std::vector<Bytes> packets;packets.reserve(total);
    for(std::size_t i=0;i<total;++i) {
        const std::size_t offset=i*ChunkPayloadBytes;
        const std::size_t length=std::min(ChunkPayloadBytes,snapshot.size()-offset);
        Bytes bytes;bytes.reserve(HeaderBytes+length);
        Append(bytes,Magic);
        Append(bytes,field);
        Append(bytes,std::span(fingerprint).first<16>());
        AppendU16(bytes,static_cast<std::uint16_t>(i));
        AppendU16(bytes,static_cast<std::uint16_t>(total));
        bytes.insert(bytes.end(),snapshot.begin()+static_cast<std::ptrdiff_t>(offset),
            snapshot.begin()+static_cast<std::ptrdiff_t>(offset+length));
        packets.push_back(std::move(bytes));
    }
    return packets;
}
void Focus::Erase(const Key& key) {
    auto it=Assemblies.find(key);
    if(it==Assemblies.end())return;
    PendingBytes-=it->second.Charge();
    Assemblies.erase(it);
}
bool Focus::Matches(const Key& key, std::span<const Core::Byte> snapshot) {
    try {
        // ParseSnapshot checks the full 32-byte fingerprint in target chunk zero
        // and canonical encoding. The transport prefix alone is insufficient.
        const auto parsed = Core::ParseSnapshot(snapshot);
        return key.Field == parsed.State.FieldDefinition.FieldAddress &&
               std::equal(key.Fingerprint.begin(), key.Fingerprint.end(), parsed.ClaimedFingerprint.begin());
    } catch (const Core::Fault&) {
        return false;
    }
}

Core::Bytes Focus::Parallax(const Key& key, const Fuse& target, const Core::Horizon* local,
                            Core::Bytes& canonical, std::size_t budget) const {
    using namespace Core;
    if (target.Parts.size() + 1 != target.Origins->Total || !target.Parts.contains(0)) return {};
    std::uint16_t gap = 0;
    for (const auto& [index, part] : target.Parts) {
        if (index != gap) break;
        ++gap;
    }
    const auto offset = gap * ChunkPayloadBytes;
    const bool tail = gap + 1 == target.Origins->Total;
    const auto limit = std::min(budget, MaxSnapshotBytes);
    if (target.Bytes >= limit || (!tail && target.Bytes + ChunkPayloadBytes > limit)) return {};
    // Borrow candidates in priority order. All assemblies remain intact until Sweep seals the winners.
    std::vector<std::span<const Byte>> candidates;
    if(local){
        const auto it=local->Fields().find(key.Field);
        const auto start=offset-Hash{}.size(); // Chunk zero holds the embedded wire fingerprint.
        if(it!=local->Fields().end() && start<it->second.CanonicalSize){
            if(canonical.empty())canonical=it->second.Current.CanonicalBytes();
            candidates.push_back(std::span(canonical).subspan(start,std::min(ChunkPayloadBytes,canonical.size()-start)));
        }
    }
    for(auto it=Assemblies.lower_bound(Key{key.Field,{}});it!=Assemblies.end() && it->first.Field==key.Field;++it){
        const auto& parts=it->second.Parts; // Neither the target nor sealed assemblies have this part.
        if(auto donor=parts.find(gap);donor!=parts.end())candidates.emplace_back(donor->second);
    }

    Bytes snapshot;
    for(auto it=candidates.begin();it!=candidates.end();++it){
        const auto piece=*it;
        if(piece.empty() || (!tail && piece.size()!=ChunkPayloadBytes) || target.Bytes+piece.size()>limit)continue;
        auto prior=candidates.begin();
        while(prior!=it && !std::ranges::equal(*prior,piece))++prior;
        if(prior!=it)continue;
        // Fill the fixed positions once. Only the gap changes; no supplier is invented.
        if(snapshot.empty()){
            snapshot.resize(target.Bytes+(tail ? 0 : ChunkPayloadBytes));
            for(const auto& [index,part]:target.Parts)
                std::copy(part.begin(),part.end(),snapshot.data()+index*ChunkPayloadBytes);
        }
        if(tail)snapshot.resize(offset+piece.size());
        std::copy(piece.begin(),piece.end(),snapshot.data()+offset);
        if(Matches(key,snapshot))return snapshot;
    }
    return {};
}

void Focus::Sweep(Clock::time_point now, const Core::Horizon* local) {
    // First look through all candidates, then release them. Two expiring
    // assemblies may each hold the other's missing fragment.
    std::vector<Key> expired;
    auto budget = MaxPendingBytes - PendingBytes;
    for (const auto& [key, target] : Assemblies) {
        if (target.Origins->Sealed() || now - target.Progress < Lifetime) continue;
        expired.push_back(key);
        budget += target.Charge();
    }
    if (expired.empty()) return;
    Core::Bytes canonical;
    const auto first = Recovered.size();
    const Core::Key* field = nullptr;
    for (const auto& key : expired) {
        const auto& target = Assemblies.at(key);
        if (Recovered.size() >= MaxAssemblies) break;
        const auto& sources = target.Origins->Sources();
        const auto source = std::ranges::find_if(sources, [&](const auto& item) {
            return target.Origins->Supplied(0, item.first);
        });
        if (source == sources.end()) continue;
        if (!field || *field != key.Field) canonical.clear();
        field = &key.Field;
        auto bytes = Parallax(key, target, local, canonical, budget);
        if (bytes.empty()) continue;
        budget -= bytes.size();
        Recovered.push_back({std::move(bytes), source->first, target.Origins});
    }
    for (auto i = first; i < Recovered.size(); ++i) {
        auto& snapshot = Recovered[i].Snapshot;
        Seal(Assemblies.at(SnapshotKey(snapshot)),snapshot);
    }
    for (const auto& key : expired) {
        const auto it = Assemblies.find(key);
        if (it == Assemblies.end() || it->second.Origins->Sealed()) continue;
        if (ExpiredFields.size() < MaxAssemblies) ExpiredFields.push_back(key.Field);
        Erase(key);
    }
    // Parts are now released; charge the exact recovered bodies until handoff.
    PendingBytes = MaxPendingBytes - budget;
}

std::vector<Focus::Recovery> Focus::TakeRecovered() {
    for (const auto& item : Recovered) PendingBytes -= item.Snapshot.size();
    return std::exchange(Recovered, {});
}
std::vector<Core::Key> Focus::TakeExpired(const Core::Horizon* local) {
    Sweep(Clock::now(), local);
    return std::exchange(ExpiredFields, {});
}
std::size_t Focus::Completed() const {
    return static_cast<std::size_t>(std::count_if(Assemblies.begin(),Assemblies.end(),[](const auto& e){return e.second.Origins->Sealed();}));
}
bool Focus::EvictCompleted(const Core::Key* field){
    auto oldest=Assemblies.end();
    for(auto it=Assemblies.begin();it!=Assemblies.end();++it)
        if(it->second.Origins->Sealed() && (!field || it->first.Field==*field) &&
           (oldest==Assemblies.end() || it->second.Progress<oldest->second.Progress))oldest=it;
    if(oldest==Assemblies.end())return false;
    Assemblies.erase(oldest);return true;
}
void Focus::Trim(const Core::Key& field) {
    auto count=static_cast<std::size_t>(std::ranges::count_if(Assemblies,[&](const auto& item){return item.first.Field==field;}));
    const auto slots=Slots(field);
    while(count>=slots && EvictCompleted(&field))--count;
}
std::shared_ptr<FocusOrigins> Focus::Seal(Fuse& entry,std::span<const Core::Byte> snapshot) {
    auto origins=entry.Origins;
    origins->Seal(snapshot);
    PendingBytes-=entry.Charge();
    entry.Parts.clear();
    entry.Bytes=0;
    while(Completed()>MaxCompleted)EvictCompleted();
    return origins; // The caller may still need provenance after eviction.
}
Focus::Key Focus::SnapshotKey(std::span<const Core::Byte> snapshot){
    Key key{};
    std::copy_n(snapshot.begin()+FieldBytes-32,32,key.Field.begin());
    std::copy_n(snapshot.begin()+Core::StateHeaderBytes,16,key.Fingerprint.begin());
    return key;
}
std::pair<std::shared_ptr<const FocusOrigins>,bool> Focus::TrackSnapshot(std::span<const Core::Byte> snapshot,const Origin& from){
    const auto key=SnapshotKey(snapshot);
    std::shared_ptr<FocusOrigins> sources;
    if(auto it=Assemblies.find(key);it!=Assemblies.end() && it->second.Origins->Sealed()){
        const auto& known=it->second.Origins;
        if(known->Matches(snapshot))sources=known;
        else if(known->Verified)return {};
    }
    const bool fresh=!sources;
    if(fresh){
        Erase(key);
        Trim(key.Field);
        const auto total=static_cast<std::uint16_t>((snapshot.size()+ChunkPayloadBytes-1)/ChunkPayloadBytes);
        auto slot=Assemblies.try_emplace(key,total,Clock::now()).first;
        sources=Seal(slot->second,snapshot);
    }
    for(std::uint16_t i=0;i<sources->Total;++i)sources->Mark(i,from,SupplierLimit);
    return {std::move(sources),fresh};
}
void Focus::ApplyVerdict(std::span<const Core::Byte> snapshot,const FocusOrigins* sources,bool valid){
    const auto key=SnapshotKey(snapshot);auto it=Assemblies.find(key);
    // A verdict belongs to this completed assembly, never a later occupant of its slot.
    if(it==Assemblies.end() || it->second.Origins.get()!=sources)return;
    if(valid)it->second.Origins->Verified=true;else if(!it->second.Origins->Verified)Erase(key);
}
const FocusOrigins* Focus::Provenance(std::span<const Core::Byte> snapshot) const {
    if(snapshot.size()<SnapshotHeader)return nullptr;
    const auto it=Assemblies.find(SnapshotKey(snapshot));
    return it!=Assemblies.end() && it->second.Origins->Matches(snapshot)?it->second.Origins.get():nullptr;
}
Core::Hash Focus::Fingerprint(std::span<const Core::Byte> bytes,const PreparedDatagram* prepared) {
    if(prepared && prepared->Fingerprint)return *prepared->Fingerprint;
    return Core::Digest("OC:DUST:ENCOUNTER:1",bytes);
}
const Dust::Entry* Focus::Verified(std::span<const Core::Byte> bytes) {
    const auto* entry=Encounters.Find(Fingerprint(bytes));
    return entry && entry->Valid ? entry : nullptr;
}
std::size_t Focus::ActiveAssemblies(const Core::Key& field) const {
    return static_cast<std::size_t>(std::count_if(Assemblies.begin(),Assemblies.end(),[&](const auto& e){return e.first.Field==field && !e.second.Origins->Sealed();}));
}
std::size_t Focus::Slots(const Core::Key& field) const {
    const auto it=Limits.find(field);return it==Limits.end()?Relic::Focus::AssembliesPerField:it->second;
}
void Focus::Reopen(const Core::Key& field){
    std::erase_if(Assemblies,[&](const auto& entry){return entry.first.Field==field && entry.second.Origins->Sealed();});
}
void Focus::SetSlots(const Core::Key& field,std::size_t count){
    count=std::min(count,Relic::Focus::AssembliesPerField);
    if(count==Relic::Focus::AssembliesPerField)Limits.erase(field);else Limits[field]=count;
    if(!count)for(auto it=Assemblies.begin();it!=Assemblies.end();){
        if(it->first.Field==field&&!it->second.Origins->Sealed()){const auto key=it++->first;Erase(key);}
        else ++it;
    }
}
Focus::Result Focus::Receive(std::span<const Core::Byte> bytes,
    const Origin* from, const Core::Horizon* local) {
    using namespace Core;
    if(!Framed(bytes))return {Status::NotChunk,{}};
    const auto now=Clock::now();
    Sweep(now, local);
    Reader header(bytes.subspan(Magic.size(),HeaderBytes-Magic.size()));
    const Key key{header.Take<32>(),header.Take<16>()};
    const auto index=header.U16(), total=header.U16();
    const auto payload=bytes.subspan(HeaderBytes);
    if(!total || total>MaxChunkCount || index>=total ||
       (index+1<total && payload.size()!=ChunkPayloadBytes) ||
       (total==1 && payload.size()<SnapshotHeader+StringBytes))return {Status::Invalid,{}};
    // Bind chunk zero to the actual snapshot header, not just its transport label.
    if(index==0 && SnapshotKey(payload)!=key)return {Status::Invalid,{}};
    const auto slots=Slots(key.Field);
    if(!slots)return {Status::Busy,{}};
    auto it=Assemblies.find(key);
    const bool started=it==Assemblies.end();
    if(!started){
        const auto& entry=it->second;
        const auto& sources=entry.Origins;
        if(sources->Total!=total)return {Status::Invalid,{}};
        if(sources->Sealed()){
            if(!sources->MarkCompleted(index,payload,from,SupplierLimit))return {Status::Invalid,{}};
            return {Status::Duplicate,{},false,sources};
        }
        if(auto part=entry.Parts.find(index);part!=entry.Parts.end()){
            if(from && std::ranges::equal(payload,part->second))sources->Mark(index,*from,SupplierLimit);
            return {Status::Duplicate,{}};
        }
    }
    // Duplicates consume no budget. A new assembly can only evict completed evidence.
    if(bytes.size()>MaxPendingBytes-PendingBytes)return {Status::Busy,{}};
    if(started){
        if(ActiveAssemblies(key.Field)>=slots || ActiveAssemblies()>=MaxAssemblies)return {Status::Busy,{}};
        Trim(key.Field);
        it=Assemblies.try_emplace(key,total,now).first;
    }
    auto& entry=it->second;
    entry.Parts.try_emplace(index,payload.begin(),payload.end());
    if(from)entry.Origins->Mark(index,*from,SupplierLimit);
    entry.Progress=now;
    entry.Bytes+=payload.size();
    PendingBytes+=bytes.size();
    if(entry.Parts.size()!=total)return {Status::Fresh,{},started};

    // Distinct indices, all below total: the ordered map is now a complete sequence.
    Bytes snapshot;
    snapshot.reserve(entry.Bytes);
    for(const auto& [number,part]:entry.Parts)Append(snapshot,part);
    if(!Matches(key,snapshot)){Erase(key);return {Status::Invalid,{}};}
    auto origins=Seal(entry,snapshot);
    return {Status::Complete,std::move(snapshot),false,std::move(origins)};
}
}
