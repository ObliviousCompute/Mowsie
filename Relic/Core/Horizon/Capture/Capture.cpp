#include "Relic/Core/Horizon/Capture/Capture.hpp"
#include "Relic/Core/Horizon/Trace/Trace.hpp"
#include "Relic/Core/Occlusions/Occlusions.hpp"
#include <algorithm>
#include <type_traits>
#include <iterator>
#include <limits>
#include <utility>
namespace Core {
Packet Packet::QuarkPacket(Quark q,std::optional<std::string> text){return Packet{QuarkMessage{std::move(q),std::move(text)},{}};}
Packet Packet::AntiMatterPacket(AntiMatter p){return Packet{std::move(p),{}};}
Packet Packet::CompactPacket(CompactAntiMatter p){return Packet{std::move(p),{}};}
Packet Packet::ArcPacket(Hash address){return Packet{ArcRequest{address},{}};}
Packet Packet::SingularityPacket(Singularity state,std::optional<Hash> fingerprint){
    Packet packet{std::move(state),{}};packet.ClaimedFingerprint=fingerprint;return packet;
}
Hash Packet::FieldAddress() const {
    return std::visit([](const auto& item)->Hash{
        using T=std::decay_t<decltype(item)>;
        if constexpr(std::is_same_v<T,QuarkMessage>)return item.Receipt.FieldAddress;
        else if constexpr(std::is_same_v<T,AntiMatter>)return item.First.FieldAddress;
        else if constexpr(std::is_same_v<T,CompactAntiMatter>)return item.FieldAddress;
        else if constexpr(std::is_same_v<T,ArcRequest>)
            return item.Address;
        else return item.FieldDefinition.FieldAddress;
    },Content);
}
Bytes Packet::Encode() const {
    return std::visit([&](const auto& item)->Bytes{
        using T=std::decay_t<decltype(item)>;
        if constexpr(std::is_same_v<T,QuarkMessage>){
            item.Receipt.Verify();
            if(item.Text && !TextMatches(item.Receipt.Tail,*item.Text))
                throw Fault(ErrorKind::Invalid,"text does not match signed Salt content");
            const auto wire=item.Receipt.RoutedWire();return Bytes(wire.begin(),wire.end());
        }else if constexpr(std::is_same_v<T,AntiMatter>)return CompactAntiMatter::FromPair(item).Wire();
        else if constexpr(std::is_same_v<T,CompactAntiMatter>)return item.Wire();
        else if constexpr(std::is_same_v<T,ArcRequest>)return Bytes(item.Address.begin(),item.Address.end());
        else return SnapshotWire(item,ClaimedFingerprint);
    },Content);
}
Packet Packet::Decode(std::span<const Byte> bytes,std::optional<Hash> resolvedField){
    if(bytes.size()==ArcRequestBytes){
        Reader r(bytes);ArcRequest request{r.Take<32>()};r.Finish();
        return Packet{request,{}};
    }
    if(bytes.size()==AntiMatterWireBytes || bytes.size()==RoutedQuarkBytes){
        if(!resolvedField)throw Fault(ErrorKind::UnknownField,"Arc requires a matching local Field");
        if(!std::equal(bytes.begin(),bytes.begin()+ArcBytes,resolvedField->begin()))
            throw Fault(ErrorKind::Invalid,"Arc does not match the selected Field");
        if(bytes.size()==AntiMatterWireBytes)
            return CompactPacket(CompactAntiMatter::Decode(bytes,*resolvedField));
        const Quark receipt=Quark::DecodeUnverified(bytes.subspan(ArcBytes),*resolvedField);
        return QuarkPacket(receipt,ExtractInlineText(receipt.Tail));
    }
    // Projected header = 76-byte Field + 4-byte Escrow + 32-byte fingerprint, followed by Strings.
    if(bytes.size()<StateHeaderBytes+32+StringBytes || bytes.size()>MaxSnapshotBytes)
        throw Fault(ErrorKind::Invalid,"unrecognized packet size");
    auto parsed=ParseSnapshot(bytes);
    return SingularityPacket(std::move(parsed.State),parsed.ClaimedFingerprint);
}
Hash Horizon::PrimeField(Field definition){
    Occlusions::ValidateGemstone(definition.Gemstone);
    auto field=definition.FieldAddress;
    if(Fields().contains(field))throw Fault(ErrorKind::Duplicate,"already joined Field");
    Medium.Place(Prime::Create(std::move(definition)));
    return field;
}
Outcome Horizon::Receive(std::span<const Byte> packet){
    if(packet.size()==RoutedQuarkBytes || packet.size()==AntiMatterWireBytes){
        Hash field{};std::copy_n(packet.begin(),field.size(),field.begin());
        if(Fields().contains(field))try{return Observe(Packet::Decode(packet,field));}
        catch(const Fault& failure){if(failure.Kind!=ErrorKind::SignatureInvalid && failure.Kind!=ErrorKind::Invalid)throw;}
        return {Notice::NoField,{}, {},"no matching local Arc"};
    }
    return Observe(Packet::Decode(packet));
}
std::vector<Outcome> Horizon::ReceiveBatch(const std::vector<Bytes>& inputs) {
    std::vector<Outcome> results;results.reserve(inputs.size());
    std::vector<std::span<const Byte>> spans;for(const auto& bytes:inputs)spans.emplace_back(bytes);
    auto batch=Prepare(spans);
    for(const auto& bytes:inputs)results.push_back(Receive(bytes));
    return results;
}
Horizon::Batch Horizon::Prepare(const std::vector<std::span<const Byte>>& inputs){
    if(Capacity()==1 || inputs.size()<2)return Batch(*this,{});
    std::vector<PreparedEvidence> verified(inputs.size());
    const auto& fields=Fields();
    std::vector<std::size_t> work;
    std::map<Hash,std::size_t> first;
    for(std::size_t i=0;i<inputs.size();++i){
        const auto bytes=inputs[i];if(bytes.size()!=RoutedQuarkBytes && bytes.size()!=AntiMatterWireBytes)continue;
        Hash field{};std::copy_n(bytes.begin(),field.size(),field.begin());if(!fields.contains(field))continue;
        work.push_back(i);
        if(bytes.size()==RoutedQuarkBytes && first.size()<Capacity())first.try_emplace(field,i);
    }
    if(work.empty())return Batch(*this,{});
    const auto& candidates=std::as_const(first);
    Machines.Run(work.size(),[&](Shard& shard,std::size_t index){
        const auto i=work[index];const auto bytes=inputs[i];
        Hash field{};std::copy_n(bytes.begin(),field.size(),field.begin());
        auto& item=verified[i];
        try {
            auto packet=Packet::Decode(bytes,field);
            if(auto* q=std::get_if<QuarkMessage>(&packet.Content))shard.Authenticate(q->Receipt);
            else shard.Authenticate(std::get<CompactAntiMatter>(packet.Content));
            item.Evidence=std::move(packet);
            // Independent Fields can evaluate actual economic scratch in parallel.
            // Dependent same-Field chains are evaluated at their realized frontier.
            if(candidates.size()>1 && candidates.contains(field) && candidates.at(field)==i){
                const auto& local=fields.at(field);
                if(auto ready=Medium.Evaluate(local, std::get<QuarkMessage>(item.Evidence->Content).Receipt);ready && ready->State){
                    item.Bias=local.Fingerprint;item.Candidate=std::move(ready);
                }
            }
        }catch(const Fault&){} // ordinary intake handles rejected/unknown/stale evidence
    });
    return Batch(*this,std::move(verified));
}
Change Horizon::Admit(Void::Position& local,const Quark& q){
    if(BatchEvidence)for(auto& item:*BatchEvidence)if(item.Candidate && item.Evidence){
        const auto* prepared=std::get_if<QuarkMessage>(&item.Evidence->Content);
        if(prepared && prepared->Receipt==q && item.Bias==local.Fingerprint){
            auto ready=std::move(*item.Candidate);item.Candidate.reset();return Medium.Collapse(local, std::move(ready));
        }
    }
    return Medium.ObserveQuark(local, q);
}
Hash Horizon::SingularityFingerprint(Hash field) const {
    if(!Fields().contains(field))throw Fault(ErrorKind::UnknownField,"not tracking Field");
    return Fields().at(field).Fingerprint;
}
Phase Horizon::Phase(const Packet& packet) {return Machines.Next().Phase(*this,packet);}
Outcome Horizon::Observe(Core::Phase encounter,bool projected,bool relayIncoming) {
    return Machines.Next().Observe(*this,std::move(encounter),projected,relayIncoming);
}
Outcome Horizon::Observe(const Packet& packet,bool relayIncoming) {return Observe(Phase(packet),false,relayIncoming);}
}
