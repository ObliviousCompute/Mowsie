#pragma once
#include "Relic/Inlay/Covet/Covet.hpp"
#include "Relic/Shell/Prism/Prism.hpp"
#include "Relic/Shell/Refract/Refract.hpp"
#include "Relic/Inlay/Invoke/Invoke.hpp"
#include <memory>
#include <set>
#include "Relic/Core/Horizon/Capture/Capture.hpp"
#include <map>
#include <span>
#include <vector>
#include <functional>
#include <string>

namespace Relic {
enum class SharedKind { Mowsie=1, Field=2, Worm=3 };
struct SharedObject {
    SharedKind Kind=SharedKind::Mowsie;
    Core::Key Address{};
    std::string Name;
    std::vector<Core::Byte> Wire;
};
FacetKind SharedType(SharedKind kind);
bool Compatible(SharedKind kind,FacetKind type);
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
    // Use after unlocking, before Conjure. Portable mode never consults sibling legacy caches.
    void OpenInvoke(const std::filesystem::path& file);
    bool Portable() const {return !PortableFile.empty();}
    std::filesystem::path InvokePath() const;
    std::string ComputeRows;
    static constexpr std::size_t StasisLimit=128u*1024u*1024u;
    void ExportLegacy(const std::filesystem::path& home,const std::filesystem::path& destination,std::string_view password);
    void SaveGlyph() const;
    void Migrate(const std::filesystem::path& source,const std::filesystem::path& destination,std::string_view password);
    static constexpr auto GlyphWindow=Hex::Flux<3>;
    void Checkpoint();
    void Bootstrap(const std::filesystem::path& seed={});
    std::string PhotonRows;
    // Both observers preserve the other's presentation settings.
    std::string GlassAccent; // empty for pre-Glass profiles, otherwise #RRGGBB
    unsigned GlassFlux=2; // Off, Low, Normal (default), High. Local display only.
    static bool ValidAccent(std::string_view value);
    void ConjurePortable(std::string_view seed);
    struct StockScribe { std::string Name; std::set<Origin> Routes; bool Reserved=true; };
    std::map<Core::Key,StockScribe> StockScribes() const;
    bool PinStockScribe(const Core::Key& arc,const StockScribe& scribe);
    void ParseProfile(std::string_view profile);
    void SetShellInterest(const Core::Key& arc,Mode state);
    void SetReservation(const Core::Key& arc,bool reserve);
    void SetShellCapacity(std::size_t count);
    void SetFieldSlots(const Core::Key& arc,std::size_t count);
    void HandleConversation(const WormEvent& event,const Origin& from);
    bool Follow(const Relic::SharedObject& item);
    struct ViewEvents {
        std::function<void(std::string)> Note, Diagnostic;
        std::function<void(const WormEvent&,const Relic::Origin&)> Conversation;
        std::function<void(const EvidenceEvent&,const Relic::Origin&,std::size_t)> Evidence;
        std::function<void(Core::Hash)> Field;
    };
    void PollNetwork(const ViewEvents& view);
    static constexpr auto DirectoryWindow=Hex::Flux<5>, SnapshotWindow=Hex::Flux<4>;
    void Service(Relic::Prism::Time now,const ViewEvents& view);
    void RefreshHeartbeat(bool announce);
    void Flush();
    void RememberField(Core::Hash address,bool acquire=true);
    bool Recite() const;
    bool SaveGeometry() const;
    void OpenNetwork(const std::string& bind,std::uint16_t port);
    void Contact(const Core::Key& key);
    void RequestField(const Core::Hash& field,bool purge=false);
    bool KillWorm(const Core::Key& arc);
    void SyncWorm(const Core::Hash& arc);
    void SaveSingularity(const Core::Hash& field);
    bool NeedsGluon(const Core::Hash& field,const Core::Key& recipient) const;
    Core::Outcome Submit(Relic::LocalQuarkIntent intent);
    using Time=Relic::Prism::Time;
    void ServiceInterests(Time now=Relic::Prism::Clock::now());
private:
    void ReannounceInvitations();
    std::optional<std::pair<Core::Hash,Core::Hash>> InvitationCursor;
    void Recover(const ViewEvents& view);
    void Deliver(const ViewEvents& view, const EvidenceEvent& observed, const Origin& from, std::size_t size);
    Time NextSnapshot=Time::min(),NextMemorySweep=Time::min();
    std::map<Core::Key,Time> WormHeartbeats;
    std::filesystem::path DexFile;
    std::filesystem::path PortableFile;
    Core::Key GlyphID{};
    std::vector<Core::Hash> RestoreGlyph();
    void ExportPair(const std::filesystem::path& destination,std::string_view password);
    void FinishRestoration(const std::vector<Core::Hash>& fields);
    std::vector<Core::Key> Interests() const;

};
}
