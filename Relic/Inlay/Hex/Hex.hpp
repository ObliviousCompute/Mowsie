#pragma once
#include <array>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#include <map>
#include <chrono>
#include <random>
#include <optional>
#include <filesystem>
#include <utility>

namespace Core {
using Byte = std::uint8_t;
using Hash = std::array<Byte, 32>;
using Key = std::array<Byte, 32>;
using Signature = std::array<Byte, 64>;
using Bytes = std::vector<Byte>;

enum class ErrorKind {
    Invalid, SignatureInvalid, Continuum, InsufficientSalt, Overflow,
    Duplicate, UnknownField, Deferred, UnverifiableSnapshot
};
class Fault : public std::runtime_error {
public:
    Fault(ErrorKind kind, const std::string& reason) : std::runtime_error(reason), Kind(kind) {}
    ErrorKind Kind;
};

bool ValidUtf8(std::string_view text);
bool ValidPublicName(std::string_view text);
std::string Hex(std::span<const Byte> bytes);
void Append(Bytes& target, std::span<const Byte> bytes);
void AppendU16(Bytes& target, std::uint16_t value);
void AppendU32(Bytes& target, std::uint32_t value);

class Reader {
public:
    explicit Reader(std::span<const Byte> bytes) : BytesIn(bytes) {}
    std::span<const Byte> Slice(std::size_t n);
    template<std::size_t N> std::array<Byte,N> Take() {
        auto part = Slice(N);
        std::array<Byte,N> out{};
        std::copy_n(part.begin(), N, out.begin());
        return out;
    }
    Byte U8();
    std::uint16_t U16();
    std::uint32_t U32();
    std::size_t Remaining() const { return BytesIn.size() - At; }
    void Finish() const;
private:
    std::span<const Byte> BytesIn;
    std::size_t At = 0;
};

Hash Digest(std::string_view domain, std::span<const Byte> body);
// Locally bound signing secret. Incoming evidence never authorizes signing.
class Secret {
public:
    explicit Secret(const Hash& seed) : Seed(seed) {}
    ~Secret(); // wipe local seed on destruction
    Key PublicKey() const;
    Signature Sign(const Hash& digest) const;
    Signature SignBytes(std::span<const Byte> message) const;
    // Conversion stays inside the protected Observer path; do not persist the result.
    Key X25519Private() const;
private:
    Hash Seed;
};
void Verify(const Key& publicKey, const Hash& digest, const Signature& signature);

// Raw-byte Ed25519 helpers support authenticated evidence.
// Covet requires the Observer's explicitly supplied Secret; public verification does not.
void VerifyBytes(const Key& publicKey,std::span<const Byte> message,const Signature& signature);

// Shared crypto primitives. The caller (Observer) retains all secret inputs.
Key RandomKey();
void Wipe(Key& key) noexcept;
Key X25519PublicFromEd25519(const Key& ed25519Public);
Key X25519Public(const Key& privateKey);
Key X25519Shared(const Key& privateKey,const Key& remotePublic);
Key DeriveKey(const Key& secret,std::string_view domain,std::span<const Byte> context);
struct Sealed {
    Bytes Ciphertext;
    std::array<Byte,16> Tag{};
};
Sealed XChaChaSeal(const Key& key,const std::array<Byte,24>& nonce,
                  std::span<const Byte> plaintext,std::span<const Byte> associatedData);
Bytes XChaChaOpen(const Key& key,const std::array<Byte,24>& nonce,
                  std::span<const Byte> ciphertext,const std::array<Byte,16>& tag,
                  std::span<const Byte> associatedData);
void RandomFill(std::span<Byte> destination);

Key PasswordKey(std::string_view password,std::span<const Byte,16> salt);
}

namespace Relic::Hex {
// UTC for wire coordinates; monotonic time for local deadlines.
using Clock=std::chrono::steady_clock;
using Wall=std::chrono::system_clock;
inline constexpr auto BigBang=std::chrono::sys_days{std::chrono::year{2025}/11/21};
inline constexpr std::uint32_t EpochSeconds=1u<<16;
inline constexpr auto Epoch=std::chrono::seconds(EpochSeconds), FullEpoch=Epoch*EpochSeconds, WormLifetime=Epoch;
static_assert(FullEpoch.count()==(std::int64_t{1}<<32));

// Epoch / 10^N, stopping before a step would lose nanosecond precision.
template<unsigned N> requires (N<=9) inline constexpr std::chrono::nanoseconds Flux=Flux<N-1>/10;
template<> inline constexpr std::chrono::nanoseconds Flux<0> = Epoch;
template<unsigned N> inline constexpr double FluxSeconds=std::chrono::duration<double>(Flux<N>).count();

constexpr std::uint16_t EpochIndex(std::uint32_t tick){return static_cast<std::uint16_t>(tick/EpochSeconds);}
constexpr bool InEpoch(std::uint16_t birth,Wall::time_point now){
    return now>=BigBang+Epoch*birth && now<BigBang+std::min(FullEpoch,Epoch*(birth+2));
}
constexpr std::chrono::seconds Remaining(std::uint32_t born,std::uint16_t age,Wall::time_point now){
    using namespace std::chrono;
    if(!InEpoch(EpochIndex(born),now))return {};
    const auto end=BigBang+std::min(FullEpoch,seconds(born)+WormLifetime);
    return std::clamp(ceil<seconds>(end-now),seconds::zero(),seconds(UINT16_MAX-age));
}
inline std::uint32_t TickAt(Wall::time_point now){
    const auto delta=std::chrono::floor<std::chrono::seconds>(now)-BigBang;
    if(delta<delta.zero() || delta>=FullEpoch)
        throw Core::Fault(Core::ErrorKind::Overflow,"four-byte UTC tick outside wire epoch range");
    return static_cast<std::uint32_t>(delta.count());
}
inline bool Due(Clock::time_point& next,Clock::time_point now,Clock::duration interval){
    if(now<next)return false;
    next=now+interval;
    return true;
}
template<class Duration> inline Duration RandomFlux(Duration low,Duration high){
    static thread_local std::mt19937 random(std::random_device{}());
    return std::bernoulli_distribution{}(random)?low:high;
}
// Pre-0.4.5 source compatibility: one clock, not another interval table.
template<unsigned N> inline constexpr auto Step=Flux<N>;
template<class Duration> inline Duration RandomStep(Duration a,Duration b){return RandomFlux(a,b);}
}
// Preserve Core's established call surface; implementation lives in Inlay.
namespace Core {
inline constexpr auto TickEpoch=Relic::Hex::BigBang;
inline std::uint32_t NowTick(){return Relic::Hex::TickAt(Relic::Hex::Wall::now());}
}
namespace Relic::Hex::BIP39 {
using Entropy=std::array<Core::Byte,16>;
Entropy Random();
std::string Words(const Entropy& entropy);
Entropy Decode(std::string_view words);
std::optional<std::string> CompleteWord(std::string_view prefix);
Core::Key SpawnSeed(const Entropy& entropy,std::uint32_t index);
}

namespace Relic {
// Encrypted one-shot Scale, independent of economic Gluon invites.
// Recipient Ed25519 Arc[32] | ephemeral X25519 public[32] |
// ciphertext[164] | Poly1305 tag[16] | Worm Arc[32] = 276 bytes.
struct Scale {
    static constexpr std::size_t Size=276;
    static constexpr std::size_t PlainBytes=164;
    static_assert(32+32+164+16+32==Size);
    Core::Key WormArc{};
    Core::Key RecipientArc{};
    Core::Key EphemeralPublic{};
    std::array<Core::Byte,PlainBytes> Cipher{};
    std::array<Core::Byte,16> Tag{};
    std::array<Core::Byte,Size> Wire() const;
    static Scale Decode(std::span<const Core::Byte> bytes); // structural ONLY; Observer opens/authenticates
};

// A signed invitation's decrypted contents. It is never retained in a
// Prism public geometry and must only be used in the Observer identity context.

struct WormContents {
    Core::Key Sender{};
    Core::Signature SenderSignature{};
    Core::Key WormSeed{};
    std::string WormName;
    std::uint32_t Birth=0; // UTC seconds since Relic::Hex::BigBang
    std::string SenderName;
};
std::array<Core::Byte,16> Name16(std::string_view name);
std::string ReadName16(std::span<const Core::Byte> bytes);

std::array<Core::Byte,Scale::PlainBytes> EncodeWormPlain(const WormContents& body);
WormContents DecodeWormPlain(std::span<const Core::Byte> plain);
Core::Bytes WormSignatureMessage(const Core::Key& recipient,const Core::Key& ephemeral,
                                   const WormContents& body);
Core::Bytes WormAssociatedData(const Core::Key& recipient,const Core::Key& ephemeral);
std::optional<Core::Bytes> FromHex(std::string_view text);
}
