#pragma once
#include "Relic/Inlay/Hex/Hex.hpp"
#include <optional>
namespace Core {
// Canonical signed Quark BODY: four 32-byte keys/hashes, 4-byte Salt, 4-byte Base, 2-byte Cusp, 54-byte Tail, 64-byte signature.
// The separate 32-byte Arc is carried ONLY in network packets. The in-memory
// Quark retains its full Field for signature verification and local admission.
inline constexpr std::size_t QuarkBytes=256;
inline constexpr std::size_t ArcBytes=32;
inline constexpr std::size_t RoutedQuarkBytes=ArcBytes+QuarkBytes;
inline constexpr std::size_t InlineTextBytes=54;
using TailData=std::array<Byte,InlineTextBytes>;
using RecipientPrefix=std::array<Byte,4>;
// FE + SHA-256 commitment to a funding receipt's full 64-byte signature.
// The remaining fixed Tail bytes are zero padded.
inline constexpr Byte FacetMarker=0xfc;
std::span<const Byte> FacetPayload(const TailData& data);
inline constexpr Byte PrimeMarker=0xfe;
inline constexpr Byte GluonMarker=0xfd; // signed invitation, same 256-byte Quark
inline constexpr std::size_t GluonTextBytes=InlineTextBytes-1; // FD + optional UTF-8
TailData InlineTail(std::string_view text);
TailData PrimeCommitment(const Signature& fundingSignature);
std::optional<std::string> ExtractInlineText(const TailData& data);
bool TextMatches(const TailData& data,std::string_view text);
Hash PrimeChild(const Hash& field,const Key& sender);
struct Quark {
    Hash FieldAddress{};
    Key Sender{};
    Key Recipient{};
    Hash Parent{};
    Hash Child{};
    std::uint32_t Salt=0;
    std::uint32_t Base=0;
    std::uint16_t Cusp=0;
    TailData Tail{};
    Signature SignBytes{};
    bool IsRoot() const {return Parent==Hash{} && Salt==0 && Sender==Recipient && Tail==TailData{} && Cusp!=0 && Cusp%10==0;}
    Hash WitnessParent() const;
    static RecipientPrefix Prefix(const Key& recipient);
    static Hash Authorization(const Hash& field,const Key& sender,const Hash& parent,
                              const Hash& child,std::uint64_t salt,const RecipientPrefix& recipientPrefix);
    static Hash DeriveChild(const Hash& field,const Key& sender,const Key& recipient,
                            std::uint64_t salt,const Hash& parent,const TailData& content,std::uint32_t base=0,std::uint16_t cusp=0);
    // Pure unsigned construction. Only the Observer vault adds the signature.
    static Quark Prepare(const Hash& field,const Key& sender,const Key& recipient,
                      std::uint64_t salt,const Hash& parent,std::string_view message,std::uint32_t base=0,std::uint16_t cusp=1);
    static Quark PrepareInvite(const Hash& field,const Key& sender,const Key& recipient,
                            std::uint64_t salt,const Hash& parent,std::uint32_t base=0,std::uint16_t cusp=1,
                            std::string_view memo={});
    // Invitation acceptance and first funding use the same self-directed receipt.
    static Quark PreparePrime(const Hash& field,const Key& sender,const Hash& fundingChild,
                               const Signature& fundingSignature,std::uint32_t base=0,std::uint16_t cusp=1);
    void Verify() const;
    std::array<Byte,QuarkBytes> Wire() const; // packed body, no Arc
    std::array<Byte,RoutedQuarkBytes> RoutedWire() const; // Arc + body
    static Quark Read(Reader& reader,const Hash& field,bool authenticate=true);
    static Quark Decode(std::span<const Byte> body,const Hash& field);
    static Quark DecodeUnverified(std::span<const Byte> body,const Hash& field);
    bool operator==(const Quark&) const = default;
};
bool IsGluon(const Quark& q);
static_assert(QuarkBytes==256 && InlineTextBytes==54 && RoutedQuarkBytes==288);
static_assert(sizeof(Quark)==288, "Quark retains 32-byte Field context in memory");
static_assert(offsetof(Quark, FieldAddress)==0);
static_assert(offsetof(Quark, Sender)==32);
static_assert(offsetof(Quark, Recipient)==64);
static_assert(offsetof(Quark, Parent)==96);
static_assert(offsetof(Quark, Child)==128);
static_assert(offsetof(Quark, Salt)==160);
static_assert(offsetof(Quark, Base)==164);
static_assert(offsetof(Quark, Cusp)==168);
static_assert(offsetof(Quark, Tail)==170);
static_assert(offsetof(Quark, SignBytes)==224);
}
