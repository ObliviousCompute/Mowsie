#pragma once
#include "Relic/Core/Entropy/Quark/Quark.hpp"
namespace Core {
struct AntiMatter {
    Quark First;
    Quark Second;
    static AntiMatter New(Quark a,Quark b);
    bool operator==(const AntiMatter&) const = default;
private:
    friend struct Void;
    friend struct Singularity;
    friend struct CompactAntiMatter;
    // Signed frontiers already authenticated at Horizon or in current Void.
    static AntiMatter FromVerified(Quark a,Quark b);
};
// Two full Quarks remain an internal scratch/economic representation in this pass.
static_assert(sizeof(AntiMatter)==2*sizeof(Quark), "scratch AntiMatter holds two complete Quarks");

// Wire AntiMatter: 32-byte Arc plus 272-byte Annihilation proof.
// Proof = Sender+Parent+2 Children+2 signatures (256),
// two (4-byte recipient prefix + 4-byte Mass) pairs (16).
inline constexpr std::size_t CompactProofBytes=272;
inline constexpr std::size_t AntiMatterWireBytes=ArcBytes+CompactProofBytes;
struct CompactAntiMatter {
    Hash FieldAddress{};
    Key Sender{};
    Hash Parent{};
    Hash FirstChild{};
    Hash SecondChild{};
    Signature FirstSignature{};
    Signature SecondSignature{};
    RecipientPrefix FirstRecipient{};
    std::uint32_t FirstSalt=0;
    RecipientPrefix SecondRecipient{};
    std::uint32_t SecondSalt=0;
    static std::vector<CompactAntiMatter> Collide(const CompactAntiMatter& a,const CompactAntiMatter& b);
    static std::vector<CompactAntiMatter> Collide(const CompactAntiMatter& a,const Quark& b);
    static CompactAntiMatter FromPair(const AntiMatter& pair);
    static CompactAntiMatter Decode(std::span<const Byte> wire,const Hash& field);
    void ValidateShape() const;
    void Verify() const;
    Bytes Wire() const;
    Bytes ProofBytes() const; // exactly 272 B, Arc omitted inside Singularity
    static CompactAntiMatter FromProof(const Hash& field,std::span<const Byte> proof);
    bool Contains(const Hash& child) const {return FirstChild==child || SecondChild==child;}
    bool operator==(const CompactAntiMatter&) const = default;
private:
    friend struct Amber;
    friend struct Singularity;
    // Only Singularity may serialize an already authenticated proof without
    // repeating Ed25519 verification during scratch or fingerprinting.
    static CompactAntiMatter DecodeProof(const Hash& field,std::span<const Byte> proof);
    Bytes ProofBytesUnchecked() const;
};

}
