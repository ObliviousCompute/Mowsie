#include "Relic/Inlay/Hex/Hex.hpp"
#include <openssl/hmac.h>
#include <openssl/sha.h>
#include <algorithm>
#include <stdexcept>
#include <array>
#include <chrono>
#include <utility>
#include <openssl/rand.h>
#include <limits>
#include <cstring>
#include <memory>
#include <openssl/evp.h>
#include <openssl/crypto.h>
#include <openssl/kdf.h>
#include <mutex>
#include <climits>

namespace Core {
bool ValidUtf8(std::string_view text) {
    for (std::size_t i=0;i<text.size();) {
        auto a=static_cast<Byte>(text[i]);
        if(a<0x80){++i;continue;}
        std::size_t need=0;
        if(a>=0xC2 && a<=0xDF)need=1;
        else if(a>=0xE0 && a<=0xEF)need=2;
        else if(a>=0xF0 && a<=0xF4)need=3;
        else return false;
        if(need>text.size()-i-1)return false;
        for(std::size_t j=1;j<=need;++j)
            if((static_cast<Byte>(text[i+j])&0xC0)!=0x80)return false;
        auto b=static_cast<Byte>(text[i+1]);
        if((a==0xE0 && b<0xA0) || (a==0xED && b>=0xA0) ||
           (a==0xF0 && b<0x90) || (a==0xF4 && b>=0x90)) return false;
        i+=need+1;
    }
    return true;
}
bool ValidPublicName(std::string_view text) {
    return !text.empty() && text.size()<=16 && ValidUtf8(text) &&
        std::ranges::none_of(text,[](unsigned char c){return c<32 || c==127;});
}
std::string Hex(std::span<const Byte> bytes) {
    constexpr char digits[]="0123456789abcdef";
    std::string out;out.reserve(bytes.size()*2);
    for(auto b:bytes){out+=digits[b>>4];out+=digits[b&15];}
    return out;
}
void Append(Bytes& target, std::span<const Byte> bytes) { target.insert(target.end(),bytes.begin(),bytes.end()); }
void AppendU16(Bytes& target,std::uint16_t value) { for (int i=1;i>=0;--i) target.push_back(static_cast<Byte>(value>>(8*i))); }
void AppendU32(Bytes& target,std::uint32_t value) { for (int i=3;i>=0;--i) target.push_back(static_cast<Byte>(value>>(8*i))); }
std::span<const Byte> Reader::Slice(std::size_t n) {
    if (n > Remaining()) throw Fault(ErrorKind::Invalid,"truncated wire bytes");
    auto part=BytesIn.subspan(At,n);
    At+=n;
    return part;
}
Byte Reader::U8(){return Take<1>()[0];}
std::uint16_t Reader::U16(){std::uint16_t value=0;for(auto b:Slice(2)) value=static_cast<std::uint16_t>((value<<8)|b);return value;}
std::uint32_t Reader::U32(){std::uint32_t value=0;for(auto b:Slice(4)) value=(value<<8)|b;return value;}
void Reader::Finish() const {if(Remaining())throw Fault(ErrorKind::Invalid,"unexpected trailing bytes");}

namespace {
using PKey = std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)>;
using Context = std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)>;
PKey Private(const Hash& seed) {
    PKey key(EVP_PKEY_new_raw_private_key(EVP_PKEY_ED25519, nullptr, seed.data(), seed.size()), EVP_PKEY_free);
    if (!key) throw Fault(ErrorKind::SignatureInvalid, "Ed25519 private key creation failed");
    return key;
}
}
Hash Digest(std::string_view domain, std::span<const Byte> body) {
    Context ctx(EVP_MD_CTX_new(), EVP_MD_CTX_free);
    Hash hash{};
    unsigned int length = 0;
    if (!ctx || EVP_DigestInit_ex(ctx.get(), EVP_sha256(), nullptr) != 1 ||
        EVP_DigestUpdate(ctx.get(), domain.data(), domain.size()) != 1 ||
        (body.size() && EVP_DigestUpdate(ctx.get(), body.data(), body.size()) != 1) ||
        EVP_DigestFinal_ex(ctx.get(), hash.data(), &length) != 1 || length != hash.size()) {
        throw Fault(ErrorKind::Invalid, "SHA256 failure");
    }
    return hash;
}
Secret::~Secret(){OPENSSL_cleanse(Seed.data(),Seed.size());}
Key Secret::PublicKey() const {
    auto p=Private(Seed);
    Key result{};
    std::size_t length=result.size();
    if(EVP_PKEY_get_raw_public_key(p.get(),result.data(),&length)!=1 || length!=result.size())
        throw Fault(ErrorKind::SignatureInvalid,"Ed25519 public key failure");
    return result;
}
namespace {
Signature SignMessage(const Hash& seed,std::span<const Byte> message,const char* error) {
    auto p=Private(seed);
    Context ctx(EVP_MD_CTX_new(),EVP_MD_CTX_free);
    Signature result{};
    std::size_t length=result.size();
    if(!ctx || EVP_DigestSignInit(ctx.get(),nullptr,nullptr,nullptr,p.get())!=1 ||
       EVP_DigestSign(ctx.get(),result.data(),&length,message.data(),message.size())!=1 || length!=result.size())
        throw Fault(ErrorKind::SignatureInvalid,error);
    return result;
}
}
Signature Secret::Sign(const Hash& digest) const {return SignMessage(Seed,digest,"Ed25519 signing failed");}
Signature Secret::SignBytes(std::span<const Byte> message) const {return SignMessage(Seed,message,"Ed25519 byte signing failed");}
void VerifyBytes(const Key& publicKey,std::span<const Byte> message,const Signature& signature) {
    PKey p(EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519,nullptr,publicKey.data(),publicKey.size()),EVP_PKEY_free);
    Context ctx(EVP_MD_CTX_new(),EVP_MD_CTX_free);
    if(!p || !ctx || EVP_DigestVerifyInit(ctx.get(),nullptr,nullptr,nullptr,p.get())!=1 ||
       EVP_DigestVerify(ctx.get(),signature.data(),signature.size(),message.data(),message.size())!=1)
        throw Fault(ErrorKind::SignatureInvalid,"invalid Ed25519 signature");
}
void Verify(const Key& publicKey,const Hash& digest,const Signature& signature) {
    VerifyBytes(publicKey,digest,signature);
}
}

// Stable C ABI of libsodium 1.0.x. No bundled crypto and no local hand-written
// cipher implementation. Linux runtime package provides the shared library.
extern "C" {
int sodium_init(void);
void randombytes_buf(void*,std::size_t);
void sodium_memzero(void*,std::size_t);
int crypto_sign_ed25519_pk_to_curve25519(unsigned char*,const unsigned char*);
int crypto_sign_ed25519_seed_keypair(unsigned char*,unsigned char*,const unsigned char*);
int crypto_sign_ed25519_sk_to_curve25519(unsigned char*,const unsigned char*);
int crypto_scalarmult_curve25519_base(unsigned char*,const unsigned char*);
int crypto_scalarmult_curve25519(unsigned char*,const unsigned char*,const unsigned char*);
int crypto_aead_xchacha20poly1305_ietf_encrypt_detached(
    unsigned char*,unsigned char*,unsigned long long*,const unsigned char*,unsigned long long,
    const unsigned char*,unsigned long long,const unsigned char*,const unsigned char*,const unsigned char*);
int crypto_aead_xchacha20poly1305_ietf_decrypt_detached(
    unsigned char*,unsigned char*,const unsigned char*,unsigned long long,const unsigned char*,
    const unsigned char*,unsigned long long,const unsigned char*,const unsigned char*);
}
namespace Core {
namespace {
void Sodium() {
    static std::once_flag init;
    std::call_once(init,[]{if(sodium_init()<0)throw Fault(ErrorKind::Invalid,"libsodium initialization failed");});
}
}
void RandomFill(std::span<Byte> dest) {Sodium();if(!dest.empty())randombytes_buf(dest.data(),dest.size());}
Key RandomKey(){Key out{};RandomFill(out);return out;}
void Wipe(Key& key) noexcept {sodium_memzero(key.data(),key.size());}
Key Secret::X25519Private() const {
    Sodium();
    std::array<Byte,32> pk{};
    std::array<Byte,64> sk{};
    Key out{};
    if(crypto_sign_ed25519_seed_keypair(pk.data(),sk.data(),Seed.data())!=0)
        throw Fault(ErrorKind::Invalid,"Ed25519 seed expansion failed");
    const int ok=crypto_sign_ed25519_sk_to_curve25519(out.data(),sk.data());
    sodium_memzero(sk.data(),sk.size());
    if(ok!=0)throw Fault(ErrorKind::Invalid,"X25519 secret conversion failed");
    return out;
}
Key X25519PublicFromEd25519(const Key& key){
    Sodium();Key out{};
    if(crypto_sign_ed25519_pk_to_curve25519(out.data(),key.data())!=0)
        throw Fault(ErrorKind::Invalid,"invalid recipient Ed25519 point for X25519 conversion");
    return out;
}
Key X25519Public(const Key& secret){
    Sodium();Key out{};
    if(crypto_scalarmult_curve25519_base(out.data(),secret.data())!=0)
        throw Fault(ErrorKind::Invalid,"X25519 ephemeral key creation failed");
    return out;
}
Key X25519Shared(const Key& secret,const Key& peer){
    Sodium();Key out{};
    if(crypto_scalarmult_curve25519(out.data(),secret.data(),peer.data())!=0)
        throw Fault(ErrorKind::SignatureInvalid,"invalid X25519 shared key");
    return out;
}
Key DeriveKey(const Key& secret,std::string_view domain,std::span<const Byte> context){
    if(domain.empty() || domain.size()>1024 || context.size()>1024)
        throw Fault(ErrorKind::Invalid,"invalid key derivation context");
    using Pctx=std::unique_ptr<EVP_PKEY_CTX,decltype(&EVP_PKEY_CTX_free)>;
    Pctx pctx(EVP_PKEY_CTX_new_id(EVP_PKEY_HKDF,nullptr),EVP_PKEY_CTX_free);
    Key out{};std::size_t length=out.size();
    const Byte salt[]={'O','C',':','G','R','A','V','I','T','Y',':','1'};
    if(!pctx || EVP_PKEY_derive_init(pctx.get())!=1 ||
       EVP_PKEY_CTX_set_hkdf_md(pctx.get(),EVP_sha256())!=1 ||
       EVP_PKEY_CTX_set1_hkdf_salt(pctx.get(),salt,static_cast<int>(sizeof(salt)))!=1 ||
       EVP_PKEY_CTX_set1_hkdf_key(pctx.get(),secret.data(),static_cast<int>(secret.size()))!=1 ||
       EVP_PKEY_CTX_add1_hkdf_info(pctx.get(),reinterpret_cast<const Byte*>(domain.data()),static_cast<int>(domain.size()))!=1 ||
       (!context.empty() && EVP_PKEY_CTX_add1_hkdf_info(pctx.get(),context.data(),static_cast<int>(context.size()))!=1) ||
       EVP_PKEY_derive(pctx.get(),out.data(),&length)!=1 || length!=out.size())
        throw Fault(ErrorKind::Invalid,"HKDF-SHA256 failed");
    return out;
}
Sealed XChaChaSeal(const Key& key,const std::array<Byte,24>& nonce,
                  std::span<const Byte> plaintext,std::span<const Byte> aad){
    Sodium();
    if(plaintext.size()>ULLONG_MAX || aad.size()>ULLONG_MAX)
        throw Fault(ErrorKind::Invalid,"AEAD message too long");
    Sealed out;out.Ciphertext.resize(plaintext.size());unsigned long long macLength=0;
    if(crypto_aead_xchacha20poly1305_ietf_encrypt_detached(out.Ciphertext.data(),out.Tag.data(),&macLength,
       plaintext.data(),static_cast<unsigned long long>(plaintext.size()),
       aad.data(),static_cast<unsigned long long>(aad.size()),nullptr,nonce.data(),key.data())!=0 || macLength!=16)
        throw Fault(ErrorKind::Invalid,"XChaCha20-Poly1305 sealing failed");
    return out;
}
Bytes XChaChaOpen(const Key& key,const std::array<Byte,24>& nonce,
                 std::span<const Byte> ciphertext,const std::array<Byte,16>& tag,
                 std::span<const Byte> aad){
    Sodium();Bytes out(ciphertext.size());
    if(crypto_aead_xchacha20poly1305_ietf_decrypt_detached(out.data(),nullptr,
       ciphertext.data(),static_cast<unsigned long long>(ciphertext.size()),tag.data(),
       aad.data(),static_cast<unsigned long long>(aad.size()),nonce.data(),key.data())!=0)
        throw Fault(ErrorKind::SignatureInvalid,"XChaCha20-Poly1305 authentication failed");
    return out;
}

Key PasswordKey(std::string_view password,std::span<const Core::Byte,16> salt){
    if(password.size()>32)
        throw std::runtime_error("Crumb Secret must be at most 32 bytes");
    Core::Key result{};
    // Fixed v1 KDF parameters: ~64 MiB, N=65536, r=8, p=1.
    if(EVP_PBE_scrypt(password.data(),password.size(),salt.data(),salt.size(),
                      65536,8,1,128ULL*1024*1024,result.data(),result.size())!=1)
        throw std::runtime_error("Crumb scrypt key derivation failed");
    return result;
}
}

namespace Relic::Hex::BIP39 {
namespace {
constexpr char English[] =
#include "Relic/Inlay/Hex/Glyphs.inc"
;
const std::vector<std::string_view>& WordList(){
    static const auto words=[] {
        std::vector<std::string_view> result;result.reserve(2048);
        const std::string_view source(English);
        for(std::size_t start=0;start<source.size();){
            while(start<source.size() && (source[start]=='\n'||source[start]==' '))++start;
            if(start==source.size())break;
            auto end=source.find_first_of("\n ",start);
            if(end==std::string_view::npos)end=source.size();
            result.push_back(source.substr(start,end-start));start=end;
        }
        if(result.size()!=2048 || !std::is_sorted(result.begin(),result.end()) ||
           std::adjacent_find(result.begin(),result.end())!=result.end())
            throw std::runtime_error("invalid bundled BIP39 English wordlist");
        return result;
    }();
    return words;
}
std::array<Core::Byte,64> Hmac512(std::span<const Core::Byte> key,std::span<const Core::Byte> message){
    std::array<Core::Byte,64> result{};unsigned int n=0;
    if(!HMAC(EVP_sha512(),key.data(),static_cast<int>(key.size()),message.data(),
             message.size(),result.data(),&n) || n!=result.size())
        throw std::runtime_error("Crumb HMAC-SHA512 failed");
    return result;
}
}
Entropy Random(){Entropy e{};Core::RandomFill(e);return e;}
std::string Words(const Entropy& entropy){
    std::array<Core::Byte,SHA256_DIGEST_LENGTH> hash{};
    SHA256(entropy.data(),entropy.size(),hash.data());
    std::array<Core::Byte,17> bits{};
    std::copy(entropy.begin(),entropy.end(),bits.begin());bits[16]=hash[0]&0xf0;
    const auto& list=WordList();std::string out;
    for(std::size_t i=0;i<12;++i){
        std::size_t word=0;
        for(std::size_t b=0;b<11;++b){
            const auto pos=i*11+b;
            word=(word<<1)|((bits[pos/8]>>(7-(pos%8)))&1);
        }
        if(i)out.push_back(' ');
        out+=list[word];
    }
    return out;
}
std::optional<std::string> CompleteWord(std::string_view prefix){
    if(prefix.empty())return std::nullopt;
    const auto& list=WordList();
    const auto found=std::lower_bound(list.begin(),list.end(),prefix);
    if(found==list.end() || !found->starts_with(prefix))return std::nullopt;
    // Exact short words are legitimate even if longer words share the prefix.
    if(prefix.size()<4)return *found==prefix?std::optional<std::string>{std::string(*found)}:std::nullopt;
    if(std::next(found)!=list.end() && std::next(found)->starts_with(prefix))
        return std::nullopt;
    return std::string(*found);
}
Entropy Decode(std::string_view words){
    std::array<std::uint16_t,12> indices{};
    const auto& list=WordList();std::size_t count=0;
    for(std::size_t at=0;at<words.size();){
        while(at<words.size() && (words[at]==' '||words[at]=='\n'||words[at]=='\t'))++at;
        if(at==words.size())break;
        if(count>=12)throw std::runtime_error("Crumb requires exactly twelve English words");
        const auto start=at;
        while(at<words.size() && words[at]!=' '&&words[at]!='\n'&&words[at]!='\t')++at;
        const auto word=words.substr(start,at-start);
        auto found=std::lower_bound(list.begin(),list.end(),word);
        if(found==list.end()||*found!=word)throw std::runtime_error("Crumb contains unknown BIP39 word");
        indices[count++]=static_cast<std::uint16_t>(found-list.begin());
    }
    if(count!=12)throw std::runtime_error("Crumb requires exactly twelve English words");
    std::array<Core::Byte,17> bits{};std::size_t pos=0;
    for(auto i:indices)for(int b=10;b>=0;--b){
        bits[pos/8]|=static_cast<Core::Byte>(((i>>b)&1)<<(7-pos%8));++pos;
    }
    Entropy entropy{};std::copy_n(bits.begin(),16,entropy.begin());
    std::array<Core::Byte,SHA256_DIGEST_LENGTH> hash{};
    SHA256(entropy.data(),entropy.size(),hash.data());
    if((bits[16]&0xf0)!=(hash[0]&0xf0))
        throw std::runtime_error("Crumb checksum mismatch");
    return entropy;
}
Core::Key SpawnSeed(const Entropy& entropy,std::uint32_t index){
    if(index>=0x80000000U)throw std::runtime_error("Spawn index must fit hardened path");
    // BIP39 English and empty optional BIP39 passphrase: ASCII is already NFKD.
    std::string words=Words(entropy);
    std::array<Core::Byte,64> seed{};
    if(PKCS5_PBKDF2_HMAC(words.c_str(),static_cast<int>(words.size()),
         reinterpret_cast<const unsigned char*>("mnemonic"),8,2048,EVP_sha512(),
         static_cast<int>(seed.size()),seed.data())!=1)
        throw std::runtime_error("BIP39 seed derivation failed");
    OPENSSL_cleanse(words.data(),words.size());
    constexpr std::string_view domain="ed25519 seed";
    auto derived=Hmac512(std::span(reinterpret_cast<const Core::Byte*>(domain.data()),domain.size()),seed);
    OPENSSL_cleanse(seed.data(),seed.size());
    // SLIP-0010 ed25519 hardened m/0'/index'. Distinct child derivations.
    for(std::uint32_t child:{0U,index}){
        std::array<Core::Byte,37> data{};
        std::copy_n(derived.begin(),32,data.begin()+1);
        child|=0x80000000U;
        for(int b=0;b<4;++b)data[33+b]=static_cast<Core::Byte>(child>>(24-8*b));
        std::array<Core::Byte,32> chain{};
        std::copy_n(derived.begin()+32,32,chain.begin());
        auto next=Hmac512(chain,data);
        OPENSSL_cleanse(chain.data(),chain.size());
        OPENSSL_cleanse(data.data(),data.size());
        OPENSSL_cleanse(derived.data(),derived.size());derived=next;
        OPENSSL_cleanse(next.data(),next.size());
    }
    Core::Key result{};std::copy_n(derived.begin(),32,result.begin());
    OPENSSL_cleanse(derived.data(),derived.size());return result;
}
}

namespace Relic {
using namespace Core;
std::array<Byte,16> Name16(std::string_view name) {
    if(name.size()>16 || !ValidUtf8(name) || name.find('\0')!=std::string_view::npos)
        throw Fault(ErrorKind::Invalid,"name must be at most 16 UTF-8 bytes without NUL");
    std::array<Byte,16> out{};
    std::copy(name.begin(),name.end(),out.begin());
    return out;
}
std::string ReadName16(std::span<const Byte> bytes) {
    if(bytes.size()!=16)throw Fault(ErrorKind::Invalid,"incorrect name size");
    auto end=std::find(bytes.begin(),bytes.end(),Byte{0});
    if(std::any_of(end,bytes.end(),[](Byte b){return b!=0;}))
        throw Fault(ErrorKind::Invalid,"noncanonical name padding");
    const std::string name(bytes.begin(),end);
    if(!ValidUtf8(name))throw Fault(ErrorKind::Invalid,"invalid UTF-8 name");
    return name;
}
std::array<Byte,Scale::Size> Scale::Wire() const {
    std::array<Byte,Size> out{};std::size_t at=0;
    auto add=[&](auto& part){std::copy(part.begin(),part.end(),out.begin()+static_cast<std::ptrdiff_t>(at));at+=part.size();};
    add(RecipientArc);add(EphemeralPublic);add(Cipher);add(Tag);add(WormArc);
    return out;
}
Scale Scale::Decode(std::span<const Byte> bytes) {
    if(bytes.size()!=Size)throw Fault(ErrorKind::Invalid,"Scale must be 276 bytes");
    Reader r(bytes);Scale out;
    out.RecipientArc=r.Take<32>();out.EphemeralPublic=r.Take<32>();
    out.Cipher=r.Take<PlainBytes>();out.Tag=r.Take<16>();out.WormArc=r.Take<32>();r.Finish();
    if(out.WormArc==Key{} || out.RecipientArc==Key{} || out.WormArc==out.RecipientArc)
        throw Fault(ErrorKind::Invalid,"invalid Scale addresses");
    return out;
}
std::array<Byte,Scale::PlainBytes> EncodeWormPlain(const WormContents& body){
    Bytes out;out.reserve(Scale::PlainBytes);
    Append(out,body.Sender);Append(out,body.SenderSignature);Append(out,body.WormSeed);
    Append(out,Name16(body.WormName));AppendU32(out,body.Birth);Append(out,Name16(body.SenderName));
    if(out.size()!=Scale::PlainBytes)throw Fault(ErrorKind::Invalid,"bad Scale plaintext shape");
    std::array<Byte,Scale::PlainBytes> result{};std::copy(out.begin(),out.end(),result.begin());return result;
}
WormContents DecodeWormPlain(std::span<const Byte> plain){
    if(plain.size()!=Scale::PlainBytes)throw Fault(ErrorKind::Invalid,"bad Scale plaintext length");
    Reader r(plain);WormContents out;
    out.Sender=r.Take<32>();out.SenderSignature=r.Take<64>();out.WormSeed=r.Take<32>();
    out.WormName=ReadName16(r.Slice(16));out.Birth=r.U32();
    out.SenderName=ReadName16(r.Slice(16));r.Finish();return out;
}
Bytes WormSignatureMessage(const Key& recipient,const Key& ephemeral,const WormContents& body){
    constexpr std::string_view domain="OC:WORM:244:1";
    Bytes out;out.reserve(domain.size()+4*32+2*16+4);
    out.insert(out.end(),domain.begin(),domain.end());
    Append(out,recipient);Append(out,ephemeral);Append(out,body.Sender);
    Append(out,body.WormSeed);Append(out,Name16(body.WormName));
    AppendU32(out,body.Birth);Append(out,Name16(body.SenderName));return out;
}
Bytes WormAssociatedData(const Key& recipient,const Key& ephemeral){
    Bytes out;constexpr std::string_view domain="OC:WHISPER:INVITE:AEAD:1";
    out.insert(out.end(),domain.begin(),domain.end());
    Append(out,recipient);Append(out,ephemeral);return out;
}
}


namespace Relic {
std::optional<Core::Bytes> FromHex(std::string_view text){
    if(text.empty()||(text.size()&1)||text.size()>1100*2)return std::nullopt;
    auto digit=[](unsigned char c)->int {
        if(c>='0'&&c<='9')return c-'0';
        if(c>='a'&&c<='f')return c-'a'+10;
        if(c>='A'&&c<='F')return c-'A'+10;
        return -1;
    };
    std::vector<Core::Byte> result;result.reserve(text.size()/2);
    for(std::size_t i=0;i<text.size();i+=2){
        const int a=digit(static_cast<unsigned char>(text[i]));
        const int b=digit(static_cast<unsigned char>(text[i+1]));
        if(a<0||b<0)return std::nullopt;
        result.push_back(static_cast<Core::Byte>((a<<4)|b));
    }
    return result;
}
}
