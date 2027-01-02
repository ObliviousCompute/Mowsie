#pragma once
#include <filesystem>
#include <set>
#include "Relic/Inlay/Hex/Hex.hpp"
#include "Relic/Inlay/Invoke/Records.hpp"
#include "Relic/Core/Void/Strings/Strings.hpp"
#include <map>
#include <optional>

namespace Relic {
// Version 1: BIP39 English 12-word phrase -> BIP39 seed (empty BIP39
// passphrase by default) -> SLIP-0010 ed25519 hardened m/0'/index'.
// Secret used for local encrypted vault is NOT the optional BIP39 passphrase.
class Crumb final {
public:
    using Entropy=Relic::Hex::BIP39::Entropy;
    static Entropy Random(){return Relic::Hex::BIP39::Random();}
    static std::string Words(const Entropy& entropy){return Relic::Hex::BIP39::Words(entropy);}
    static Entropy Decode(std::string_view words){return Relic::Hex::BIP39::Decode(words);}
    // Complete a unique English BIP39 prefix (four letters, or a shorter full word).
    static std::optional<std::string> CompleteWord(std::string_view prefix){return Relic::Hex::BIP39::CompleteWord(prefix);}
    static Core::Key SpawnSeed(const Entropy& entropy,std::uint32_t index){return Relic::Hex::BIP39::SpawnSeed(entropy,index);}
    static std::string PublicIdentity(const std::filesystem::path& file);
    static bool Exists(const std::filesystem::path& file);
    static bool Passwordless(const std::filesystem::path& file);
    // No Secret is an explicit choice, not a failed/empty protected password.
    static void Create(const std::filesystem::path& file,const Entropy& entropy,std::optional<std::string_view> password);
    static std::optional<std::string_view> OptionalSecret(std::string_view input){
        if(input.empty())return std::nullopt;
        return input;
    }
    static Entropy Unlock(const std::filesystem::path& file,std::string_view password);
    static void ChangeSecret(const std::filesystem::path& file,std::string_view oldSecret,std::string_view newSecret);
    // Recovery of a matching account: caller must verify the Spawn-0 account identity.
    static void ReplaceSecret(const std::filesystem::path& file,const Entropy& entropy,std::string_view newSecret);
};

class Prism; struct Worm; struct WormMessage;
// Only Relic holds an Ed25519 identity seed or a shared Worm seed.
// Prism stores applicable public bytes; private seeds remain protected.
struct PreparedWorm;
struct OpenedWorm;
class Scales;

// The sole long-lived local holder of bound economic identity seeds.
// Personal advancements are formed here, outside Core.
struct LocalQuarkIntent {
    Core::Hash Field{};
    Core::Key Sender{},Recipient{};
    std::uint64_t Salt=0;
    std::string Text;
    bool Invite=false; // Force a Gluon; Submit also invites unsigned recipients.
};
// One coherent personal view of a realized Field, never a mutable Core reference.
struct PersonalCell {
    Core::Hash Fingerprint{};
    std::optional<Core::String> Cell;
    std::optional<Core::Quark> Invitation,Funding;
    bool Birth=false,Frozen=false;
    const Core::Quark* Latest() const {return Cell && Cell->Receipt?&*Cell->Receipt:nullptr;}
    std::uint32_t Salt() const {return Cell?Cell->Salt:0;}
    Core::Hash Child() const {return Latest()?Latest()->Child:Core::Hash{};}
};
// A guard on our own signing line, not a balance, receipt or replacement snapshot.
struct Continuum {
    Core::Hash Parent{},Child{};
    std::uint16_t Cusp{};
    bool Matches(const Core::Quark* q)const{
        return q && q->Parent==Parent && q->Child==Child && q->Cusp==Cusp;
    }
};
class Covet final {
public:
    class Scale {
    public:
        ~Scale();
        Scale(Scale&&) noexcept;
        Scale& operator=(Scale&&) noexcept;
        Scale(const Scale&)=delete;
        Scale& operator=(const Scale&)=delete;
        const std::string& Name() const {return WormName;}
        Core::Key Address() const;
        std::chrono::seconds Remaining(Hex::Wall::time_point now=Hex::Wall::now()) const {return Hex::Remaining(BirthUtc,Age(),now);}
        bool Live(Hex::Wall::time_point now=Hex::Wall::now()) const {return Remaining(now).count()>0;}
        std::uint16_t SecondsSinceBirth() const;
        Relic::Worm Publish(std::span<const Relic::WormMessage> messages);
        std::vector<Relic::WormMessage> Open(const Relic::Worm& state);
    private:
        friend class Relic::Scales;
        friend class Covet;
        friend class Relic::Prism;
        std::vector<Relic::WormMessage> OpenVerified(const Relic::Worm& state);
        std::vector<Relic::WormMessage> Inspect(const Relic::Worm& state) const;
        Scale(Core::Key seed,std::string name,std::uint32_t born);
        Core::Key Seed{}, PeerArc{}, Owner{};
        std::string Peer;
        bool Incoming=false;
        std::string WormName;
        std::uint32_t BirthUtc=0;
        std::uint16_t AgeBase=0;
        std::uint32_t AgeTick=Core::NowTick();
        Hex::Clock::time_point AgeSince=Hex::Clock::now();
        std::uint16_t Age() const;
        void ObserveAge(std::uint16_t age);
    };
    ~Covet();
    Covet()=default;
    Covet(const Covet&)=delete;
    Covet& operator=(const Covet&)=delete;
    // Register deterministic Crumb identities, without persisting raw child seeds.
    void LoadCrumb(const Crumb::Entropy& entropy);
    std::vector<Core::Key> IdentityKeys() const;
    std::optional<Core::Key> PublicArc() const noexcept;
    void RenameIdentity(Core::Key key,std::string name);
    std::string Name(Core::Key key) const;
    bool OwnsKey(Core::Key key) const;
    void Bind(Core::Hash field,Core::Key identity);
    void ForgetField(const Core::Hash& field);
    const Continuum* Last(const Core::Hash& field,const Core::Key& signer) const;
    bool Incremental()const{return Indexed;}
    bool Ready(const Core::Hash& field,const Core::Key& signer,const Core::Quark* q)const;
    PreparedWorm CreateWormAs(Core::Key sender,std::string_view ownName,
                             const Core::Key& recipient,std::string_view wormName) const;
    // Relic binds its private Worm custody to the protected identity.
    const std::string& Preferences() const {return Profile;}
    void CommitProfile(std::string text) const;
    void Attach(Relic::Prism& sessions,const std::filesystem::path& file) const;
    // Worm creation and opening run within Relic's private-key boundary.
    PreparedWorm CreateWorm(std::string_view ownName,const Core::Key& recipient,
                              std::string_view wormName) const;
    Relic::Scale GrowWormAs(Core::Key sender,std::string_view ownName,
                         const Core::Key& recipient,const Scale& channel) const;
    OpenedWorm OpenWorm(const Relic::Scale& packet) const;
    bool CanSign(Core::Hash field,Core::Key signer) const;
    std::vector<Core::Key> Signers(Core::Hash field) const;
    Core::Quark SignQuark(Core::Hash field,Core::Key signer,Core::Key recipient,std::uint64_t salt,
                         const Core::Hash& parent,std::string_view text,std::uint32_t base=0,std::uint16_t cusp=1) const;
    Core::Quark SignInvite(Core::Hash field,Core::Key signer,Core::Key recipient,std::uint64_t salt,
                          const Core::Hash& parent,std::uint32_t base=0,std::uint16_t cusp=1,
                          std::string_view memo={}) const;
    Core::Quark SignPrime(Core::Hash field,Core::Key signer,const Core::Hash& fundingChild,
                          const Core::Signature& fundingSignature,std::uint32_t base=0,std::uint16_t cusp=1) const;
    Core::Quark Advance(const LocalQuarkIntent& intent,const PersonalCell& cell);
    std::optional<Core::Quark> Excite(Core::Hash field,Core::Key signer,const PersonalCell& cell);
    std::optional<Core::Quark> Root(Core::Hash field,Core::Key signer,const PersonalCell& cell,unsigned priorCusp);
private:
    void CheckChild(Core::Hash field,Core::Key signer,const PersonalCell& cell) const;
    Core::Quark Retain(Core::Quark q);
    std::map<std::pair<Core::Hash,Core::Key>,Continuum> Children;
    bool Indexed=false;
    mutable Journal InvokeLog,GlyphLog;
    mutable Hex::Clock::time_point DirtySince=Hex::Clock::time_point::max();
    void Dirty()const;
    void ReadInvoke(Core::Bytes& data);
    friend struct Attune;
    bool Portable=false,Restoring=false;
    mutable bool ContentsChanged=false;
    Core::Bytes ReadStasis() const;
    void WriteStasis(std::span<const Core::Byte> bytes) const;
    friend class Prism;
    std::vector<std::pair<Core::Key,Scale>> Scales;
    Scale* FindScale(const Core::Key& arc) noexcept;
    const Scale* FindScale(const Core::Key& arc) const noexcept;
    std::filesystem::path File;
    mutable std::string Profile;
    void WriteProfile(std::string_view text) const;
    Core::Key StorageKey{},StorageIdentity{};
    void Restore(Prism& prism,const std::filesystem::path& file,const Core::Secret& owner);
    void Save(const Prism& prism,bool credentials=true) const;
    Core::Bytes EncodeScales() const;
    void DecodeScales(std::span<const Core::Byte> plain,Prism& prism);
    Core::Bytes Read(const std::filesystem::path& file,Core::Byte version) const;
    void Write(const std::filesystem::path& file,Core::Byte version,std::span<const Core::Byte> plain) const;
    std::set<Core::Hash> BoundFields;
    std::optional<Crumb::Entropy> Entropy;
    struct HeldIdentity {Core::Key Address;std::string Name;Core::Secret Secret;};
    std::optional<HeldIdentity> Held;
    const Core::Secret& Identity(Core::Key key) const;
    const Core::Secret& Require(Core::Hash field,Core::Key signer) const;
};
struct PreparedWorm {
    Relic::Scale Packet;
    Covet::Scale Material;
    Core::Key Sender{};
};
struct OpenedWorm {
    Core::Key Sender{};
    std::string SenderName;
    Covet::Scale Material;
    Core::Key Recipient{};
};
class Scales {
public:
    // Bob must know Alice's authenticated Shard public key (Ed25519).
    static PreparedWorm Create(const Core::Secret& bob,std::string_view bobName,
                                 const Core::Key& alice,std::string_view whisperName);
    // Alice's own protected Ed25519 seed is never given to public caches.
    static OpenedWorm Open(const Core::Secret& alice,const Relic::Scale& incoming);
    // Invite another Scale to the SAME cryptographic channel, not a new channel.
    static Relic::Scale Grow(const Core::Secret& sender,std::string_view senderName,
                             const Core::Key& recipient,const Covet::Scale& channel);
};

void Verse(const std::filesystem::path& file,std::span<const Core::Byte> bytes,bool protectParent=true);
bool Verse(const std::filesystem::path& file,std::string_view text,bool protectParent=true);
}
