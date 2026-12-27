#include "Relic/Inlay/Invoke/PrivateFile.hpp"
#include "Relic/Inlay/Covet/Covet.hpp"
#include "Relic/Inlay/Invoke/Invoke.hpp"
#include "Relic/Inlay/Attune/Attune.hpp"
#include <fstream>
#include <iomanip>
#include <sstream>
#include <iostream>
#include <set>
#include <tuple>
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <openssl/sha.h>
#include <openssl/crypto.h>
#include <algorithm>
#include <stdexcept>
#include <array>
#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/file.h>
#ifdef __ANDROID__
#include <linux/fs.h>
#include <sys/syscall.h>
#endif
#include <unistd.h>
#include "Relic/Shell/Prism/Prism.hpp"
#include <ctime>
#include <utility>
#include "Relic/Core/Entropy/Quark/Quark.hpp"
#include <openssl/rand.h>
#include <limits>
#include <filesystem>
#include <cstring>

namespace Relic {
namespace {
using namespace PrivateFile;
}
bool Crumb::Exists(const std::filesystem::path& file){
    std::error_code error;
    const bool yes=std::filesystem::exists(file,error);
    if(error)throw std::runtime_error("cannot inspect Crumb vault path");
    return yes;
}
std::string Crumb::PublicIdentity(const std::filesystem::path& file){
    Fd fd(::open(file.c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK));
    struct stat info{};
    if(fd.Value<0||::fstat(fd.Value,&info)||!S_ISREG(info.st_mode)||info.st_uid!=::geteuid()||
       info.st_size<static_cast<off_t>(VaultSize+41))return {};
    std::array<Core::Byte,VaultSize+41> prefix{};
    ReadAll(fd.Value,prefix);
    if(!VaultHeader(prefix)||prefix[8]!=2)return {};
    return Core::Hex(std::span<const Core::Byte>(prefix).last(32));
}
bool Crumb::Passwordless(const std::filesystem::path& file){
    Fd fd(::open(file.c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK));
    if(fd.Value<0 && errno==ENOENT)return false;
    Inspect(fd.Value,"Private Invoke must be an owner-only file (0600)");
    std::array<Core::Byte,8> marker{};ReadAll(fd.Value,marker);
    return marker==OpenMagic;
}
void Crumb::Create(const std::filesystem::path& file,const Entropy& entropy,std::optional<std::string_view> password){
    if(password && password->empty() && (file.extension()==".inv" || file.extension()==".invoke"))
        throw std::runtime_error("Empty protected Secret; choose no Secret explicitly");
    const auto& marker=password?Magic:OpenMagic;
    // Keep the recovery words out of the vault. Only encrypted entropy persists.
    if(Exists(file))throw std::runtime_error("Crumb already exists; refusing overwrite");
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(),error);
    if(error)throw std::runtime_error("cannot create Crumb directory");
    struct stat st{};
    if(::lstat(file.parent_path().c_str(),&st)!=0||!S_ISDIR(st.st_mode)||st.st_uid!=::geteuid())
        throw std::runtime_error("Crumb directory must be owned by current user");
    // Existing Mowsie config folders may be wider than 0700. Lock them down.
    if(st.st_mode&0077 && ::chmod(file.parent_path().c_str(),0700)!=0)
        throw std::runtime_error("cannot protect Crumb directory");
    std::array<Core::Byte,16> salt{};std::array<Core::Byte,24> nonce{};
    Core::RandomFill(salt);Core::RandomFill(nonce);
    // With no Secret the file alone suffices to open the identity. Device
    // security and owner-only filesystem permissions are the access controls.
    Core::Key key=Core::PasswordKey(password.value_or(""),salt);
    Core::Sealed sealed;
    try {sealed=Core::XChaChaSeal(key,nonce,entropy,marker);}
    catch(...){Core::Wipe(key);throw;}
    Core::Wipe(key);
    if(sealed.Ciphertext.size()!=entropy.size())throw std::runtime_error("bad Crumb vault size");
    Core::Bytes out;out.reserve(VaultSize);
    Core::Append(out,marker);out.push_back(Version);Core::Append(out,salt);
    Core::Append(out,nonce);Core::Append(out,sealed.Ciphertext);Core::Append(out,sealed.Tag);
    const auto temp=file.string()+".new";
    Fd fd(::open(temp.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600));
    if(fd.Value<0)throw std::runtime_error("cannot exclusively create temporary Crumb vault");
    try{
        WriteAll(fd.Value,out);
        if(::fsync(fd.Value)!=0)throw std::runtime_error("Crumb vault fsync failed");
        if(Exists(file))throw std::runtime_error("Crumb vault appeared during creation");
#ifdef __ANDROID__
        // App-private Android storage can forbid hard links. Publish the synced
        // file atomically without replacing an existing identity, or fail closed.
        if(::syscall(SYS_renameat2,AT_FDCWD,temp.c_str(),AT_FDCWD,file.c_str(),RENAME_NOREPLACE)!=0)
            throw std::runtime_error("Crumb vault commit failed");
#else
        if(::link(temp.c_str(),file.c_str())!=0)throw std::runtime_error("Crumb vault commit failed");
        ::unlink(temp.c_str());
#endif
    }catch(...){::unlink(temp.c_str());throw;}
}
Crumb::Entropy Crumb::Unlock(const std::filesystem::path& file,std::string_view password){
    Fd fd(::open(file.c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK));
    if(fd.Value<0)throw std::runtime_error("Crumb vault missing or unsafe");
    Inspect(fd.Value, "Private Invoke must be an owner-only file (0600)");
    std::array<Core::Byte,VaultSize> bytes{};
    ReadAll(fd.Value,bytes);
    if(!VaultHeader(bytes) || (bytes[8]!=Version&&bytes[8]!=2))
        throw std::runtime_error("Invalid Invoke header");
    const auto& marker=std::equal(OpenMagic.begin(),OpenMagic.end(),bytes.begin())?OpenMagic:Magic;
    if((marker==OpenMagic && !password.empty()) ||
       (marker==Magic && password.empty() && (file.extension()==".inv" || file.extension()==".invoke")))
        throw std::runtime_error("Incorrect secret");
    std::array<Core::Byte,16> salt{};std::copy_n(bytes.begin()+9,16,salt.begin());
    std::array<Core::Byte,24> nonce{};std::copy_n(bytes.begin()+25,24,nonce.begin());
    std::array<Core::Byte,16> tag{};std::copy_n(bytes.begin()+65,16,tag.begin());
    Core::Key key=Core::PasswordKey(password,salt);
    Scrub plain;
    try {plain.Value=Core::XChaChaOpen(key,nonce,std::span(bytes.data()+49,16),tag,marker);}
    catch(...){Core::Wipe(key);throw std::runtime_error("incorrect Secret or damaged Crumb vault");}
    Core::Wipe(key);
    if(plain.Value.size()!=16)throw std::runtime_error("invalid Crumb entropy length");
    Entropy result{};std::copy_n(plain.Value.begin(),16,result.begin());return result;
}

void Crumb::ReplaceSecret(const std::filesystem::path& file,const Entropy& entropy,std::string_view secret){
    // Re-encrypt to a separate 0600 file, then atomically replace only a regular,
    // owner-only existing vault. Failure leaves the original vault intact.
    ProfileLock lock(file);
    Fd old(::open(file.c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC));
    if(old.Value<0)throw std::runtime_error("Crumb vault is missing");
    const auto st = Inspect(old.Value, "unsafe Crumb vault; refusing replacement");
    std::array<Core::Byte,8> salt{};Core::RandomFill(salt);
    const auto temp=file.string()+"."+Core::Hex(salt)+".new";
    try{
        Create(temp,entropy,OptionalSecret(secret));
        if(st.st_size>static_cast<off_t>(VaultSize)){
            Fd staged(::open(temp.c_str(),O_WRONLY|O_APPEND|O_NOFOLLOW|O_CLOEXEC));
            Core::Bytes body(static_cast<std::size_t>(st.st_size)-VaultSize);
            if(staged.Value<0||::lseek(old.Value,VaultSize,SEEK_SET)<0)throw std::runtime_error("Cannot preserve Invoke");
            ReadAll(old.Value,body);
            auto seed=SpawnSeed(entropy,0);
            const auto id=Core::Secret(seed).PublicKey();Core::Wipe(seed);
            if(body.size()<41||!std::equal(id.begin(),id.end(),body.begin()+9))
                throw std::runtime_error("Crumb does not match Invoke");
            const Core::Byte ready=2;
            Fd mark(::open(temp.c_str(),O_WRONLY|O_NOFOLLOW|O_CLOEXEC));
            if(mark.Value<0||::pwrite(mark.Value,&ready,1,8)!=1)throw std::runtime_error("Invoke header failed");
            WriteAll(staged.Value,body);
            if(::fsync(staged.Value)!=0)throw std::runtime_error("Invoke sync failed");
        }
        // The target must still be the exact file we inspected.
        struct stat now{};
        if(::lstat(file.c_str(),&now)!=0||now.st_dev!=st.st_dev||now.st_ino!=st.st_ino)
            throw std::runtime_error("Crumb vault changed during Secret reset");
        if(::rename(temp.c_str(),file.c_str())!=0)
            throw std::runtime_error("Crumb Secret reset failed");
        Fd directory(::open(file.parent_path().c_str(),O_RDONLY|O_DIRECTORY|O_CLOEXEC));
        if(directory.Value>=0)::fsync(directory.Value);
    }catch(...){::unlink(temp.c_str());throw;}
}
void Crumb::ChangeSecret(const std::filesystem::path& file,std::string_view oldSecret,std::string_view newSecret){
    auto entropy=Unlock(file,oldSecret);
    try {ReplaceSecret(file,entropy,newSecret);}
    catch(...){OPENSSL_cleanse(entropy.data(),entropy.size());throw;}
    OPENSSL_cleanse(entropy.data(),entropy.size());
}

std::optional<Core::Key> Covet::PublicArc() const noexcept {
    return Held?std::optional{Held->Address}:std::nullopt;
}
void Covet::RenameIdentity(Core::Key key,std::string name){
    if(!Core::ValidPublicName(name))throw std::runtime_error("name must be 1..16 UTF-8 bytes");
    if(!OwnsKey(key))throw std::runtime_error("unknown local identity");
    Held->Name=std::move(name);
}
std::string Covet::Name(Core::Key key) const {
    return OwnsKey(key)?Held->Name:std::string{};
}

using namespace Core;
namespace {
std::array<Byte,24> EmptyNonce{}; // Unique ephemeral X25519 key per Invite => unique AEAD key.
Key InvitationKey(const Key& shared,const Key& alice,const Key& ephemeral){
    auto context=Relic::WormAssociatedData(alice,ephemeral);
    return DeriveKey(shared,"OC:WHISPER:INVITE:KEY:1",context);
}
Key WormEncryptionKey(const Key& seed,const Key& address){
    return DeriveKey(seed,"OC:WHISPER:STATE:AEAD:1",address);
}
}
Covet::Scale::Scale(Key seed,std::string name,std::uint32_t born)
    :Seed(seed),WormName(std::move(name)),BirthUtc(born){
    const auto now=Core::NowTick();
    if(now>=born)ObserveAge(static_cast<std::uint16_t>(std::min<std::uint32_t>(now-born,Relic::Worm::ExpiredAge)));
}
Covet::Scale::~Scale(){Wipe(Seed);}
Covet::Scale::Scale(Covet::Scale&& other) noexcept
    :Seed(other.Seed),PeerArc(other.PeerArc),Owner(other.Owner),Peer(std::move(other.Peer)),Incoming(other.Incoming),WormName(std::move(other.WormName)),
     BirthUtc(other.BirthUtc),AgeBase(other.AgeBase),AgeTick(other.AgeTick),AgeSince(other.AgeSince){Wipe(other.Seed);}
Covet::Scale& Covet::Scale::operator=(Covet::Scale&& other) noexcept {
    if(this!=&other){Wipe(Seed);Seed=other.Seed;Wipe(other.Seed);
       PeerArc=other.PeerArc;Owner=other.Owner;Peer=std::move(other.Peer);Incoming=other.Incoming;
       WormName=std::move(other.WormName);BirthUtc=other.BirthUtc;
       AgeBase=other.AgeBase;AgeTick=other.AgeTick;AgeSince=other.AgeSince;}
    return *this;
}
Key Covet::Scale::Address() const {return Secret(Seed).PublicKey();}
std::uint16_t Covet::Scale::Age() const {
    const auto elapsed=std::chrono::duration_cast<std::chrono::seconds>(Relic::Hex::Clock::now()-AgeSince).count();
    return static_cast<std::uint16_t>(std::min<std::int64_t>(Relic::Worm::ExpiredAge,AgeBase+elapsed));
}
void Covet::Scale::ObserveAge(std::uint16_t age){
    if(age>Age()){AgeBase=age;AgeTick=Core::NowTick();AgeSince=Relic::Hex::Clock::now();}
}
std::uint16_t Covet::Scale::SecondsSinceBirth() const {
    if(!Live())throw Fault(ErrorKind::Deferred,"Worm expired");
    return Age();
}

namespace {
using Opaque=Relic::Scale;
using Iridescent=Covet::Scale;
Opaque MakeWorm(const Secret& sender,std::string_view senderName,const Key& recipient,
                      std::string_view name,const Key& seed,std::uint32_t birth){
    (void)Relic::Name16(senderName);(void)Relic::Name16(name);
    Relic::WormContents plain;
    plain.Sender=sender.PublicKey();plain.WormSeed=seed;
    plain.WormName=std::string(name);plain.Birth=birth;
    plain.SenderName=std::string(senderName);
    Key ephemeral=RandomKey();
    Opaque packet;
    packet.RecipientArc=recipient;
    packet.WormArc=Secret(seed).PublicKey();
    packet.EphemeralPublic=X25519Public(ephemeral);
    plain.SenderSignature=sender.SignBytes(Relic::WormSignatureMessage(recipient,packet.EphemeralPublic,plain));
    auto packed=Relic::EncodeWormPlain(plain);
    const Key peer=X25519PublicFromEd25519(recipient);
    Key shared=X25519Shared(ephemeral,peer);Wipe(ephemeral);
    Key key=InvitationKey(shared,recipient,packet.EphemeralPublic);Wipe(shared);
    auto aad=Relic::WormAssociatedData(recipient,packet.EphemeralPublic);Core::Append(aad,packet.WormArc);
    auto encrypted=XChaChaSeal(key,EmptyNonce,packed,aad);Wipe(key);
    OPENSSL_cleanse(packed.data(),packed.size());
    std::copy(encrypted.Ciphertext.begin(),encrypted.Ciphertext.end(),packet.Cipher.begin());
    packet.Tag=encrypted.Tag;
    Wipe(plain.WormSeed);
    return packet;
}
}
PreparedWorm Scales::Create(const Secret& sender,std::string_view senderName,
                                    const Key& recipient,std::string_view name){
    auto seed=RandomKey();
    const auto birth=Core::NowTick();
    try {
        auto packet=MakeWorm(sender,senderName,recipient,name,seed,birth);
        Iridescent channel(seed,std::string(name),birth);
        Wipe(seed);
        return PreparedWorm{packet,std::move(channel),sender.PublicKey()};
    }catch(...){Wipe(seed);throw;}
}
Relic::Scale Scales::Grow(const Secret& sender,std::string_view senderName,
                               const Key& recipient,const Covet::Scale& channel){
    (void)channel.SecondsSinceBirth();
    return MakeWorm(sender,senderName,recipient,channel.WormName,channel.Seed,channel.BirthUtc);
}
OpenedWorm Scales::Open(const Secret& alice,const Opaque& packet){
    const Key recipient=alice.PublicKey();
    if(!std::equal(packet.RecipientArc.begin(),packet.RecipientArc.end(),recipient.begin()))
        throw Fault(ErrorKind::Invalid,"Invite does not address this Observer");
    Key privateKey=alice.X25519Private();
    Key shared=X25519Shared(privateKey,packet.EphemeralPublic);Wipe(privateKey);
    Key key=InvitationKey(shared,recipient,packet.EphemeralPublic);Wipe(shared);
    auto aad=Relic::WormAssociatedData(recipient,packet.EphemeralPublic);Core::Append(aad,packet.WormArc);
    auto plaintext=XChaChaOpen(key,EmptyNonce,packet.Cipher,packet.Tag,aad);Wipe(key);
    auto data=Relic::DecodeWormPlain(plaintext);
    OPENSSL_cleanse(plaintext.data(),plaintext.size());
    VerifyBytes(data.Sender,Relic::WormSignatureMessage(recipient,packet.EphemeralPublic,data),data.SenderSignature);
    OpenedWorm out{data.Sender,data.SenderName,
        Iridescent(data.WormSeed,data.WormName,data.Birth),recipient};
    Wipe(data.WormSeed);
    const auto address=out.Material.Address();
    if(packet.WormArc!=address)throw Fault(ErrorKind::Invalid,"Scale Worm Arc mismatch");
    return out;
}
Relic::Worm Covet::Scale::Publish(std::span<const Relic::WormMessage> messages){
    const auto age=SecondsSinceBirth();
    auto plain=Relic::EncodeWormMessages(messages);
    Relic::Worm packet;packet.Address=Address();packet.Birth=Relic::Hex::EpochIndex(BirthUtc);
    packet.Age=age;
    RandomFill(packet.Nonce);
    Bytes aad;Append(aad,packet.Address);AppendU16(aad,packet.Birth);AppendU16(aad,packet.Age);
    Key key=WormEncryptionKey(Seed,packet.Address);
    auto encrypted=XChaChaSeal(key,packet.Nonce,plain,aad);Wipe(key);
    OPENSSL_cleanse(plain.data(),plain.size());
    std::copy(encrypted.Ciphertext.begin(),encrypted.Ciphertext.end(),packet.Cipher.begin());
    packet.Tag=encrypted.Tag;
    packet.Signature=Secret(Seed).SignBytes(packet.SigningMessage());
    packet.Verify();
    return packet;
}
std::vector<Relic::WormMessage> Covet::Scale::Open(const Relic::Worm& packet){
    packet.Verify();return OpenVerified(packet);
}
std::vector<Relic::WormMessage> Covet::Scale::OpenVerified(const Relic::Worm& packet){
    auto messages=Inspect(packet);ObserveAge(packet.Age);return messages;
}
std::vector<Relic::WormMessage> Covet::Scale::Inspect(const Relic::Worm& packet) const {
    if(packet.Address!=Address())throw Fault(ErrorKind::Invalid,"Worm belongs to another channel");
    if(packet.Birth!=Relic::Hex::EpochIndex(BirthUtc) || !packet.Live() || !Live())
        throw Fault(ErrorKind::Invalid,"Worm state outside signed Worm birth lifetime");
    Bytes aad;Append(aad,packet.Address);AppendU16(aad,packet.Birth);AppendU16(aad,packet.Age);
    Key key=WormEncryptionKey(Seed,packet.Address);
    auto plain=XChaChaOpen(key,packet.Nonce,packet.Cipher,packet.Tag,aad);Wipe(key);
    auto messages=Relic::DecodeWormMessages(plain);
    OPENSSL_cleanse(plain.data(),plain.size());
    return messages;
}

namespace {
Quark Authorize(Quark q,const Secret& signer) {
    // Relic is the only holder of the private seed. The Core Quark
    // constructor sees public identity and economic details only.
    const Hash authorization=Quark::Authorization(q.FieldAddress,q.Sender,q.WitnessParent(),
        q.Child,q.Salt,Quark::Prefix(q.Recipient));
    q.SignBytes=signer.Sign(authorization);
    q.Verify();
    return q;
}
}
void Covet::Attach(Relic::Prism& sessions,const std::filesystem::path& file) const {
    if(!Held)throw std::runtime_error("no identity available for Worm custody");
    sessions.Custody.Restore(sessions,file,Held->Secret);
}
void Covet::LoadCrumb(const Crumb::Entropy& entropy){
    if(Entropy && *Entropy!=entropy)throw std::runtime_error("Covet already holds another Crumb");
    if(Held)return;
    Entropy=entropy;
    auto seed=Crumb::SpawnSeed(entropy,0);
    Core::Secret signer(seed);Core::Wipe(seed);
    Held.emplace(HeldIdentity{signer.PublicKey(),"Nameless",signer});
}
std::vector<Core::Key> Covet::IdentityKeys() const {
    return Held?std::vector<Core::Key>{Held->Address}:std::vector<Core::Key>{};
}
bool Covet::OwnsKey(Core::Key key) const {return Held && Held->Address==key;}
const Core::Secret& Covet::Identity(Core::Key key) const {
    if(OwnsKey(key))return Held->Secret;
    throw Core::Fault(Core::ErrorKind::SignatureInvalid,"identity not loaded");
}
void Covet::Bind(Core::Hash field,Core::Key key) {
    (void)Identity(key);BoundFields.insert(field);
}
PreparedWorm Covet::CreateWormAs(Core::Key sender,std::string_view ownName,
    const Core::Key& recipient,std::string_view wormName) const {
    return Relic::Scales::Create(Identity(sender),ownName,recipient,wormName);
}
PreparedWorm Covet::CreateWorm(std::string_view ownName,const Core::Key& recipient,
                                         std::string_view wormName) const {
    if(const auto selected=PublicArc())return CreateWormAs(*selected,ownName,recipient,wormName);
    throw std::runtime_error("configure signed public identity before Grow");
}
Relic::Scale Covet::GrowWormAs(Core::Key sender,std::string_view ownName,
                                   const Core::Key& recipient,const Covet::Scale& channel) const {
    return Relic::Scales::Grow(Identity(sender),ownName,recipient,channel);
}
OpenedWorm Covet::OpenWorm(const Relic::Scale& packet) const {
    return Relic::Scales::Open(Identity(packet.RecipientArc),packet);
}
void Covet::ForgetField(const Hash& field){
    BoundFields.erase(field);
    if(!Indexed)std::erase_if(Children,[&](const auto& item){return item.first.first==field;});
}
bool Covet::CanSign(Hash field,Key signer) const {
    return OwnsKey(signer) && BoundFields.contains(field);
}
std::vector<Key> Covet::Signers(Hash field) const {
    return BoundFields.contains(field)?IdentityKeys():std::vector<Key>{};
}
const Secret& Covet::Require(Hash field,Key signer) const {
    if(!CanSign(field,signer))
        throw Fault(ErrorKind::SignatureInvalid,"identity not locally bound to Observer for this Field");
    return Identity(signer);
}
Quark Covet::SignQuark(Hash field,Key signer,Key recipient,std::uint64_t salt,
                             const Hash& parent,std::string_view text,std::uint32_t base,std::uint16_t cusp) const {
    return Authorize(Quark::Prepare(field,signer,recipient,salt,parent,text,base,cusp),Require(field,signer));
}
Quark Covet::SignInvite(Hash field,Key signer,Key recipient,std::uint64_t salt,
                              const Hash& parent,std::uint32_t base,std::uint16_t cusp) const {
    return Authorize(Quark::PrepareInvite(field,signer,recipient,salt,parent,base,cusp),Require(field,signer));
}
Quark Covet::SignPrime(Hash field,Key signer,const Hash& fundingChild,
                              const Signature& fundingSignature,std::uint32_t base,std::uint16_t cusp) const {
    return Authorize(Quark::PreparePrime(field,signer,fundingChild,fundingSignature,base,cusp),Require(field,signer));
}
const Continuum* Covet::Last(const Hash& field,const Key& signer)const{
    auto it=Children.find({field,signer});return it==Children.end()?nullptr:&it->second;
}
bool Covet::Ready(const Hash& field,const Key& signer,const Quark* q)const{
    const auto* saved=Last(field,signer);
    return !saved || saved->Matches(q);
}
void Covet::CheckChild(Hash field,Key signer,const PersonalCell& cell) const {
    if(cell.Cell && cell.Cell->PublicKey!=signer)throw Fault(ErrorKind::Invalid,"wrong personal String");
    if(!Ready(field,signer,cell.Latest()))
        throw Fault(ErrorKind::Continuum,"Continuum mismatch: Sync this Field before spending");
}
Quark Covet::Retain(Quark q){
    const auto id=std::pair{q.FieldAddress,q.Sender};
    auto [it,created]=Children.try_emplace(id);
    const auto prior=it->second;
    it->second={q.Parent,q.Child,q.Cusp};
    // All local issuance (spend, invitation, Prime and Purge) passes here.
    // Never hand a newly signed packet to the caller until its guard is durable.
    if(Indexed)try{
        if(Restoring || Profile.empty())throw std::logic_error("Invoke not ready to sign");
        WriteProfile(Profile);
    }catch(...){
        if(created)Children.erase(it);else it->second=prior;
        throw;
    }
    return q;
}
Quark Covet::Advance(const LocalQuarkIntent& intent,const PersonalCell& cell){
    if(intent.Sender==intent.Recipient || OwnsKey(intent.Recipient))
        throw Fault(ErrorKind::Invalid,"Choose another Mowsie to receive Salt");
    CheckChild(intent.Field,intent.Sender,cell);
    if(!intent.Salt)throw Fault(ErrorKind::Invalid,"ordinary expenditure must move Salt");
    if(cell.Frozen)throw Fault(ErrorKind::Continuum,"sender frozen after equivocation");
    const auto* latest=cell.Latest();
    if(!latest && !cell.Birth)throw Fault(ErrorKind::Continuum,"first signed Quark requires admitted Prime");
    if(intent.Invite && !intent.Text.empty())throw Fault(ErrorKind::Invalid,"Gluon invitation does not carry text");
    if(latest && latest->Cusp==UINT16_MAX)throw Fault(ErrorKind::Overflow,"Cusp exhausted");
    if(intent.Salt>cell.Salt())throw Fault(ErrorKind::InsufficientSalt,"not enough Salt");
    const auto parent=latest?latest->Child:PrimeChild(intent.Field,intent.Sender);
    const auto cusp=static_cast<std::uint16_t>(latest?latest->Cusp+1:1);
    const auto base=static_cast<std::uint32_t>(intent.Sender==intent.Recipient?cell.Salt():cell.Salt()-intent.Salt);
    return Retain(intent.Invite?SignInvite(intent.Field,intent.Sender,intent.Recipient,intent.Salt,parent,base,cusp):
        SignQuark(intent.Field,intent.Sender,intent.Recipient,intent.Salt,parent,intent.Text,base,cusp));
}
std::optional<Quark> Covet::Excite(Hash field,Key signer,const PersonalCell& cell){
    if(cell.Frozen)return {};
    // A changing Field fingerprint cannot release a still-unrealized Child.
    if(!Ready(field,signer,cell.Latest()))return {};
    const auto* latest=cell.Latest();
    if(cell.Invitation){
        const auto base=std::uint64_t(cell.Salt())+cell.Invitation->Salt;
        if(base>UINT32_MAX || (latest && latest->Cusp==UINT16_MAX))return {};
        CheckChild(field,signer,cell);
        return Retain(SignPrime(field,signer,latest?latest->Child:cell.Invitation->Child,cell.Invitation->SignBytes,
            static_cast<std::uint32_t>(base),static_cast<std::uint16_t>(latest?latest->Cusp+1:1)));
    }
    if(!latest && !cell.Birth && cell.Salt() && cell.Funding){
        CheckChild(field,signer,cell);
        return Retain(SignPrime(field,signer,cell.Funding->Child,cell.Funding->SignBytes,cell.Salt(),1));
    }
    return {};
}
std::optional<Quark> Covet::Root(Hash field,Key signer,const PersonalCell& cell,unsigned priorCusp){
    if(!cell.Latest() || cell.Frozen)return {};
    if(const auto* last=Last(field,signer))priorCusp=std::max<unsigned>(priorCusp,last->Cusp);
    const unsigned next=(std::max<unsigned>(priorCusp,cell.Latest()->Cusp)/10+1)*10;
    if(next>UINT16_MAX)throw Fault(ErrorKind::Overflow,"Cusp exhausted");
    return Retain(SignQuark(field,signer,signer,0,Hash{},"",cell.Salt(),static_cast<std::uint16_t>(next)));
}
}

namespace Relic {
namespace {
constexpr std::array<Core::Byte,8> WormMagic{'O','C','W','V','L','T','0','1'};
constexpr Core::Byte ProfileVersion=10, TailVersion=9, StasisVersion=11;
constexpr std::size_t HeaderSize=WormMagic.size()+1+32+24+4;
constexpr std::size_t MaxPlain=8*1024*1024;
std::size_t Capacity(Core::Byte version){
    return version==StasisVersion?Attune::StasisLimit:MaxPlain;
}

int SecureDir(const std::filesystem::path& dir,bool create,bool protect=true){
    if(dir.empty())throw std::runtime_error("Worm custody requires an absolute configuration directory");
    if(create){
        std::error_code error;
        std::filesystem::create_directories(dir,error);
        if(error)throw std::runtime_error("Cannot create Worm custody directory: "+error.message());
    }
    const int fd=::open(dir.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    if(fd<0){
        if(!create && errno==ENOENT)return -1;
        throw std::runtime_error("Worm custody directory is inaccessible or a symlink");
    }
    struct stat info{};
    if(::fstat(fd,&info)!=0 || !S_ISDIR(info.st_mode) || info.st_uid!=::geteuid()){
        ::close(fd);throw std::runtime_error("Worm custody directory must belong to current user");
    }
    if(create && protect && (info.st_mode & 0077)){
        if(::fchmod(fd,0700)!=0){::close(fd);throw std::runtime_error("Cannot restrict Worm custody directory");}
    }
    return fd;
}
std::string FileName(const std::filesystem::path& file){
    const auto name=file.filename().string();
    if(name.empty()||name=="."||name==".."||name.find('/')!=std::string::npos)
        throw std::runtime_error("Invalid Worm custody filename");
    return name;
}
void CheckName(const std::string& name){
    if(name.size()>16||name.find_first_of("\r\n")!=std::string::npos||!Core::ValidUtf8(name))throw std::runtime_error("Worm custody invalid name");
}
} // namespace
void Verse(const std::filesystem::path& file,std::span<const Core::Byte> bytes,bool protectParent){
    Fd dir(SecureDir(file.has_parent_path()?file.parent_path():std::filesystem::path("."),true,protectParent));
    const auto name=FileName(file);
    const auto temp=name+".tmp."+Core::Hex(Core::RandomKey()).substr(0,24);
    Fd fd(::openat(dir.Value,temp.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600));
    if(fd.Value<0)throw std::runtime_error("Cannot create Relic staging file");
    try {
        WriteAll(fd.Value,bytes);
        if(::fsync(fd.Value)!=0)throw std::runtime_error("Cannot sync Relic file");
        if(::close(fd.Value)!=0){fd.Value=-1;throw std::runtime_error("Cannot close Relic file");}
        fd.Value=-1;
        if(::renameat(dir.Value,temp.c_str(),dir.Value,name.c_str())!=0)
            throw std::runtime_error("Cannot atomically replace Relic");
        if(::fsync(dir.Value)!=0)throw std::runtime_error("Cannot sync Relic directory");
    }catch(...){::unlinkat(dir.Value,temp.c_str(),0);throw;}
}
bool Verse(const std::filesystem::path& file,std::string_view text,bool protectParent){
    if(file.empty())return false;
    std::error_code ec;
    if(std::filesystem::file_size(file,ec)==text.size() && !ec){
        std::ifstream in(file,std::ios::binary);
        if(in && std::string(std::istreambuf_iterator<char>(in),{})==text)return true;
    }
    try{Verse(file,std::span<const Core::Byte>(reinterpret_cast<const Core::Byte*>(text.data()),text.size()),protectParent);return true;}
    catch(const std::exception&){return false;}
}
Core::Bytes Covet::EncodeScales() const{
    if(Scales.size()>Relic::Prism::PrivateWormLimit)
        throw std::runtime_error("Worm custody session limit exceeded");
    Core::Bytes data;
    data.reserve(16+Scales.size()*420);
    auto append=[&](std::string_view s){data.insert(data.end(),s.begin(),s.end());};
    append("[Scales]\n");
    for(const auto& [arc,privateScale]:Scales){
        if(privateScale.Address()!=arc)
            throw std::runtime_error("Worm custody inconsistent session");
        CheckName(privateScale.Name());CheckName(privateScale.Peer);
        std::ostringstream row;
        row<<"Scale "<<std::quoted(privateScale.Name())<<' '<<Core::Hex(arc)<<' '
           <<(privateScale.Incoming?"Incoming":"Created")<<' '<<std::quoted(privateScale.Peer)<<' '
           <<Core::Hex(privateScale.PeerArc)<<' '<<Core::Hex(privateScale.Owner)<<' '
           <<privateScale.BirthUtc<<' '<<(Indexed?privateScale.AgeTick:Core::NowTick())<<' '
           <<(Indexed?privateScale.AgeBase:privateScale.Age())<<' ';
        append(row.str());
        auto key=Core::Hex(privateScale.Seed);append(key);OPENSSL_cleanse(key.data(),key.size());
        data.push_back('\n');
        if(data.size()>MaxPlain)throw std::runtime_error("Worm custody maximum size exceeded");
    }
    return data;
}
void Covet::DecodeScales(std::span<const Core::Byte> plain,Relic::Prism& sessions){
    std::string_view rows(reinterpret_cast<const char*>(plain.data()),plain.size());
    std::vector<std::pair<Core::Key,Covet::Scale>> items;
    auto readKey=[](std::string_view value){
        auto bytes=FromHex(value);
        if(!bytes||bytes->size()!=32)throw std::runtime_error("Invalid Scale key");
        Core::Key key{};std::copy(bytes->begin(),bytes->end(),key.begin());
        OPENSSL_cleanse(bytes->data(),bytes->size());return key;
    };
    while(!rows.empty()){
        const auto split=rows.find('\n');
        if(split==rows.npos||split<65||items.size()>=Prism::PrivateWormLimit)
            throw std::runtime_error("Invalid Scale row");
        const auto line=rows.substr(0,split);rows.remove_prefix(split+1);
        std::istringstream row{std::string(line.substr(0,split-64))};
        std::string label,wormName,arcHex,direction,peerName,peerHex,ownerHex;
        std::uint32_t birth,tick;std::uint16_t age;
        if(!(row>>label>>std::quoted(wormName)>>arcHex>>direction>>std::quoted(peerName)>>peerHex>>ownerHex>>birth>>tick>>age)
            ||label!="Scale"||(direction!="Incoming"&&direction!="Created"))throw std::runtime_error("Invalid Scale");
        CheckName(wormName);CheckName(peerName);
        const auto arc=readKey(arcHex),peerArc=readKey(peerHex),owner=readKey(ownerHex);
        const bool incoming=direction=="Incoming";
        if(owner!=StorageIdentity)throw std::runtime_error("Scale belongs to a different identity");
        auto seed=readKey(line.substr(split-64));
        Scale scale(seed,std::move(wormName),birth);Core::Wipe(seed);
        const auto now=Core::NowTick();
        scale.ObserveAge(static_cast<std::uint16_t>(std::min<std::uint64_t>(Relic::Worm::ExpiredAge,
            static_cast<std::uint64_t>(age)+(now>=tick?now-tick:0))));
        if(scale.Address()!=arc)throw std::runtime_error("Worm custody Scale address mismatch");
        if(std::ranges::find(items,arc,&std::pair<Core::Key,Scale>::first)!=items.end())
            throw std::runtime_error("Worm custody duplicate Scale address");
        scale.PeerArc=peerArc;scale.Owner=owner;scale.Peer=std::move(peerName);scale.Incoming=incoming!=0;
        items.emplace_back(arc,std::move(scale));
    }
    for(auto& [arc,channel]:items)sessions.Store(arc,std::move(channel),true);
}

const Covet::Scale* Covet::FindScale(const Core::Key& arc) const noexcept {
    const auto it=std::ranges::find(Scales,arc,&std::pair<Core::Key,Covet::Scale>::first);
    return it==Scales.end()?nullptr:&it->second;
}
Covet::Scale* Covet::FindScale(const Core::Key& arc) noexcept {
    return const_cast<Covet::Scale*>(std::as_const(*this).FindScale(arc));
}
void Covet::Restore(Prism& prism,const std::filesystem::path& file,const Core::Secret& owner){
    if(!File.empty())return;
    if(!Scales.empty())throw std::runtime_error("Cannot attach Covet after opening Worms");
    File=file;StorageIdentity=owner.PublicKey();
    auto privateKey=owner.X25519Private();
    try {StorageKey=Core::DeriveKey(privateKey,"OC:OBSERVER:WORMVAULT:1",StorageIdentity);}
    catch(...){Core::Wipe(privateKey);File.clear();throw;}
    Core::Wipe(privateKey);
    try{
        Scrub data;
        if(Indexed)ReadInvoke(data.Value);
        else data.Value=Read(File,ProfileVersion);
        if(!data.Value.empty()){
            const std::string_view rows(reinterpret_cast<const char*>(data.Value.data()),data.Value.size());
            constexpr std::string_view marker="[Scales]\n";
            const auto pos=rows.rfind(marker);
            if(pos==rows.npos)throw std::runtime_error("Missing Scales in Invoke");
            Profile.assign(rows.substr(0,pos));
            DecodeScales(std::span<const Core::Byte>(data.Value).subspan(pos+marker.size()),prism);
        }
    }catch(...){File.clear();Core::Wipe(StorageKey);throw;}
    if(!Portable){
        try{Scrub tails{Read(File.parent_path()/"Tails.bin",TailVersion)};if(!tails.Value.empty())prism.DecodeTails(tails.Value);}
        catch(const std::exception& error){
            if(Restoring)throw;
            std::cerr<<"Tails ignored: "<<error.what()<<'\n';
        }
    }
    prism.ExpireWorms();
}
Covet::~Covet(){Core::Wipe(StorageKey);if(Entropy)OPENSSL_cleanse(Entropy->data(),Entropy->size());}
Core::Bytes Covet::Read(const std::filesystem::path& file,Core::Byte version) const {
    Fd dir(SecureDir(file.parent_path(),false));
    if(dir.Value<0)throw std::runtime_error("Profile directory unavailable");
    const auto name=FileName(file);
    Fd fd(::openat(dir.Value,name.c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC));
    if(fd.Value<0){
        if(errno==ENOENT&&(version==TailVersion || version==StasisVersion))return {};
        throw std::runtime_error("Worm custody is unreadable or is a symlink");
    }
    struct stat info{};
    const std::size_t skip=version==ProfileVersion?VaultSize:0;
    if(::fstat(fd.Value,&info)!=0||!S_ISREG(info.st_mode)||info.st_uid!=::geteuid()||
       (info.st_mode&0077)!=0||info.st_size<static_cast<off_t>(skip)||
       info.st_size>static_cast<off_t>(HeaderSize+Capacity(version)+16+skip))
        throw std::runtime_error("Worm custody must be a bounded owner-only regular file (0600)");
    if(skip){
        std::array<Core::Byte,VaultSize> header{};
        ReadAll(fd.Value,header);
        if(!VaultHeader(header))throw std::runtime_error("Invalid Invoke");
        if(info.st_size==static_cast<off_t>(skip)&&header[8]==Version)return {};
        if(header[8]!=2)throw std::runtime_error("Incomplete Invoke");
    }
    if(info.st_size<static_cast<off_t>(skip+HeaderSize+16))throw std::runtime_error("Truncated profile");
    Scrub bytes;
    bytes.Value.resize(static_cast<std::size_t>(info.st_size)-skip);
    ReadAll(fd.Value,bytes.Value);
    if(!std::equal(WormMagic.begin(),WormMagic.end(),bytes.Value.begin())||
       bytes.Value[8]!=version)
        throw std::runtime_error("Unsupported Worm custody format");
    const auto publicKey=std::span<const Core::Byte>(bytes.Value).subspan(9,32);
    if(!std::equal(publicKey.begin(),publicKey.end(),StorageIdentity.begin()))
        throw std::runtime_error("Worm custody belongs to another Observer identity");
    Core::Reader header(std::span<const Core::Byte>(bytes.Value).subspan(9+32+24,4));
    const auto length=header.U32();
    if(length>Capacity(version)||bytes.Value.size()!=HeaderSize+static_cast<std::size_t>(length)+16)
        throw std::runtime_error("Worm custody invalid ciphertext size");
    std::array<Core::Byte,24> nonce{};
    std::copy_n(bytes.Value.begin()+41,24,nonce.begin());
    std::array<Core::Byte,16> tag{};
    std::copy_n(bytes.Value.end()-16,16,tag.begin());
    Scrub plain;
    plain.Value=Core::XChaChaOpen(StorageKey,nonce,
        std::span<const Core::Byte>(bytes.Value).subspan(HeaderSize,length),tag,
        std::span<const Core::Byte>(bytes.Value).first(HeaderSize));
    return std::move(plain.Value);
}
void Covet::Write(const std::filesystem::path& file,Core::Byte version,std::span<const Core::Byte> plain) const {
    if(plain.size()>Capacity(version))throw std::runtime_error("Worm custody content limit exceeded");
    std::array<Core::Byte,24> nonce{};
    Core::RandomFill(nonce);
    Scrub bytes;
    Core::Append(bytes.Value,WormMagic);
    bytes.Value.push_back(version);
    Core::Append(bytes.Value,StorageIdentity);
    Core::Append(bytes.Value,nonce);
    Core::AppendU32(bytes.Value,static_cast<std::uint32_t>(plain.size()));
    const auto sealed=Core::XChaChaSeal(StorageKey,nonce,plain,bytes.Value);
    Core::Append(bytes.Value,sealed.Ciphertext);
    Core::Append(bytes.Value,sealed.Tag);
    if(version==ProfileVersion){
        ProfileLock lock(file);
        Fd fd(::open(file.c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC));
        if(fd.Value<0)throw std::runtime_error("Missing Invoke");
        Core::Bytes envelope(VaultSize);
        ReadAll(fd.Value,envelope);
        if(!VaultHeader(envelope))throw std::runtime_error("Invalid Invoke");
        if(envelope[8]==2){
            std::array<Core::Byte,41> prefix{};
            ReadAll(fd.Value,prefix);
            if(!std::equal(StorageIdentity.begin(),StorageIdentity.end(),prefix.begin()+9))
                throw std::runtime_error("Invoke identity changed");
        }
        envelope[8]=2;
        Core::Append(envelope,bytes.Value);
        Verse(file,envelope);
    }else Verse(file,bytes.Value);

}
Core::Bytes Covet::ReadStasis() const {
    if(!Portable)throw std::logic_error("Not a portable Invoke");
    auto file=File;return Read(file.replace_extension(".stasis"),StasisVersion);
}
void Covet::WriteStasis(std::span<const Core::Byte> bytes) const {
    if(!Portable || Restoring)throw std::logic_error("Not an active portable Invoke");
    auto file=File;Write(file.replace_extension(".stasis"),StasisVersion,bytes);
}
void Covet::ReadInvoke(Bytes& data){
    Records records;InvokeLog.Read(File,StorageKey,StorageIdentity,records);
    if(records.Rows.empty())return;
    for(auto& row:records.Rows){
        if(row.front()!=0)continue; // text rows are newline-terminated
        Reader in(row);in.U8();
        const auto field=in.Take<32>(),signer=in.Take<32>();
        Continuum last{in.Take<32>(),in.Take<32>(),in.U16()};in.Finish();
        if(!OwnsKey(signer) || !last.Cusp || !Children.emplace(std::pair{field,signer},last).second)
            throw std::runtime_error("Invalid Invoke Continuum");
        row.clear();
    }
    data=records.Join();
    if(data.empty())throw std::runtime_error("Incomplete Invoke geometry");
}
void Covet::WriteProfile(std::string_view text) const {
    if(Indexed){
        Records rows;
        rows.Lines({reinterpret_cast<const Byte*>(text.data()),text.size()});
        Scrub scales{EncodeScales()};rows.Lines(scales.Value);
        for(const auto& [id,guard]:Children){
            auto& row=rows.Rows.emplace_back();row.reserve(131);row.push_back(0);
            Append(row,id.first);Append(row,id.second);
            Append(row,guard.Parent);Append(row,guard.Child);AppendU16(row,guard.Cusp);
        }
        InvokeLog.Commit(File,StorageKey,StorageIdentity,rows);
        return;
    }
    Scrub scales{EncodeScales()},plain;
    plain.Value.reserve(text.size()+scales.Value.size());
    plain.Value.insert(plain.Value.end(),text.begin(),text.end());
    Core::Append(plain.Value,scales.Value);
    Write(File,ProfileVersion,plain.Value);
}
void Covet::CommitProfile(std::string text) const {
    if(File.empty()||Restoring||text==Profile)return;
    WriteProfile(text);
    Profile=std::move(text);
}
void Covet::Dirty()const{
    if(!ContentsChanged)DirtySince=Hex::Clock::now();
    ContentsChanged=true;
}
void Covet::Save(const Prism& prism,bool credentials) const {
    if(File.empty()||Restoring)return;
    if(credentials)WriteProfile(Profile);
    if(Portable){Dirty();return;}
    Scrub tails{prism.EncodeTails()};Write(File.parent_path()/"Tails.bin",TailVersion,tails.Value);
}
} // namespace Relic
