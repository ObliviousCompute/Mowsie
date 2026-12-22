#pragma once
#include "Relic/Inlay/Covet/Covet.hpp"
#include "Relic/Shell/Prism/Prism.hpp"
#include "Relic/Shell/Refract/Refract.hpp"
#include "Relic/Inlay/Invoke/Invoke.hpp"
#include <memory>
#include <set>
#include "Relic/Core/Horizon/Capture/Capture.hpp"
#include <chrono>
#include <map>
#include <span>
#include <vector>
#include <functional>
#include <string>

namespace Relic {
enum class SharedKind { Mowsie=1, Field=2 };
struct SharedObject {
    SharedKind Kind=SharedKind::Mowsie;
    Core::Key Address{};
    std::string Name;
    std::vector<Core::Byte> Wire;
};
std::string SharedKindName(SharedKind kind);
std::string EncodeShared(const SharedObject& item);
std::optional<SharedObject> DecodeShared(std::string_view text);
std::optional<SharedObject> DecodeEvidenceReference(std::span<const Core::Byte> bytes);
std::optional<SharedObject> FacetReference(const Core::Key& address,std::string_view name,SharedKind kind=SharedKind::Mowsie);
// Shared local machinery; the frontend owns only its presentation and controls.
struct Attune {
    Relic::Prism::Time NextHeartbeat=Relic::Prism::Time::min();
    Covet Custody;
    Relic::Focus WireFocus;
    Relic::Prism Geometry;
    std::unique_ptr<Relic::Refract> Udp;
    std::filesystem::path FieldPath;
    explicit Attune(std::filesystem::path fields={}, std::size_t dust=10,
        std::size_t pending=Relic::Focus::PendingLimit,std::size_t assemblies=Relic::Focus::AssemblyLimit,std::size_t completed=Relic::Focus::CompletedLimit);
    bool SetFacetInterest(const Core::Key& arc,Relic::Mode state,std::string name);
    void Conjure(const std::filesystem::path& seed={});
    void Bootstrap(const std::filesystem::path& seed={});
    std::string PhotonRows;
    void ParseProfile(std::string_view profile);
    void SetFieldSlots(const Core::Key& arc,std::size_t count);
    void HandleConversation(const WormEvent& event,const Origin& from);
    bool Follow(const Relic::SharedObject& item);
    struct ViewEvents {
        std::function<void(std::string)> Note, Diagnostic;
        std::function<void(const WormEvent&,const Relic::Origin&)> Conversation;
        std::function<void(const EvidenceEvent&,const Relic::Origin&,std::size_t)> Evidence;
        std::function<void(Core::Hash)> Field;
        std::function<void()> BeforeExpiry, AfterExpiry;
    };
    void PollNetwork(const ViewEvents& view);
    void Service(Relic::Prism::Time now,const ViewEvents& view);
    void RefreshHeartbeat(bool announce);
    void Flush();
    void RememberField(Core::Hash address,bool acquire=true);
    bool Recite() const;
    bool SaveGeometry() const;
    void ExpireMemory();
    void OpenNetwork(const std::string& bind,std::uint16_t port);
    void Contact(const Core::Key& key);
    void RequestField(const Core::Hash& field,bool purge=false);
    bool KillWorm(const Core::Key& arc);
    void SyncWorm(const Core::Hash& arc);
    void SaveSingularity(const Core::Hash& field);
    Core::Outcome Submit(const Relic::LocalQuarkIntent& intent);
    using Time=Relic::Prism::Time;
    void ServiceInterests(Time now=Relic::Prism::Clock::now());
private:
    void Recover(const ViewEvents& view);
    void Deliver(const ViewEvents& view, const EvidenceEvent& observed, const Origin& from, std::size_t size);
    Time NextDirectory=Time::min();
    Time NextMemorySweep=Time::min();
    std::map<Core::Key,Time> WormHeartbeats;
    std::filesystem::path DexFile;
    std::vector<Core::Key> Interests() const;

};
}
