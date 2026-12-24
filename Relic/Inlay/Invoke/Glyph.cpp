#include "Relic/Inlay/Attune/Attune.hpp"
#include "Relic/Core/Horizon/Trace/Trace.hpp"
#include <openssl/crypto.h>
#include <sys/stat.h>
#include <unistd.h>
#include <algorithm>
#include <fstream>
#include <stdexcept>

namespace Relic {
namespace fs=std::filesystem;
namespace {
struct ClearText {
    Core::Bytes Bytes;
    ~ClearText(){if(!Bytes.empty())OPENSSL_cleanse(Bytes.data(),Bytes.size());}
};
void Space(std::size_t used,std::size_t needed){
    if(used>Attune::StasisLimit || needed>Attune::StasisLimit-used)
        throw std::runtime_error("Glyph exceeds 128 MiB; previous file preserved");
}
void CheckFile(const fs::path& file,bool creating,bool optional){
    struct stat info{};
    if(::lstat(file.c_str(),&info)!=0){
        if(errno==ENOENT && (creating || optional))return;
        throw std::runtime_error("Missing or inaccessible portable profile");
    }
    if(creating)throw std::runtime_error("Invoke or companion file already exists; refusing overwrite");
    if(!S_ISREG(info.st_mode) || info.st_uid!=::geteuid() || (info.st_mode&0077) || info.st_nlink!=1)
        throw std::runtime_error("Portable profiles require private regular files (0600), no links");
}
}
void CheckInvokePath(const fs::path& path,bool creating){
    if((path.extension()!=".inv" && path.extension()!=".invoke") || path.stem().empty())
        throw std::runtime_error("Expected a named .invoke or legacy .inv file");
    auto file=fs::absolute(path);
    struct stat dir{};
    if(::lstat(file.parent_path().c_str(),&dir)!=0 || !S_ISDIR(dir.st_mode) ||
       dir.st_uid!=::geteuid() || (dir.st_mode&0077))
        throw std::runtime_error("Choose an existing private folder you own (0700)");
    CheckFile(file,creating,false);
    CheckFile(file.replace_extension(path.extension()==".invoke"?".glyph":".stasis"),creating,true);
}
fs::path Attune::InvokePath() const {
    return Portable()?PortableFile:DexFile.parent_path()/"Invoke";
}
void Attune::OpenInvoke(const fs::path& file){
    if(!Custody.File.empty() || !Custody.Entropy || Udp)throw std::logic_error("Open Invoke before networking on a fresh unlocked Observer");
    CheckInvokePath(file,false);
    PortableFile=fs::absolute(file);
    FieldPath.clear();DexFile.clear();
    Custody.Portable=true;Custody.Indexed=PortableFile.extension()==".invoke";Custody.Restoring=true;
    Custody.Attach(Geometry,PortableFile);
    if(Custody.Preferences().empty())GlyphID=Core::RandomKey();
    else {
        ParseProfile(Custody.Preferences());
        if(GlyphID==Core::Key{})throw std::runtime_error("Not a portable Invoke; export the legacy profile first");
    }
}
void Attune::SaveGlyph() const {
    if(!Portable() || Custody.Restoring || GlyphID==Core::Key{})throw std::logic_error("No active portable profile");
    // Same logical image for both formats. A Glyph keeps separate row boundaries,
    // so adding a Tail or dropping the oldest one doesn't rewrite its neighbors.
    Records batch;auto& rows=batch.Rows;
    rows.emplace_back();
    std::size_t size=32+4+2+4+4,tailBytes=2;
    for(const auto& tail:Geometry.Tails()){
        auto& bytes=rows.emplace_back(Prism::EncodeTail(tail));
        Space(size,bytes.size());size+=bytes.size();tailBytes+=bytes.size();
    }
    Core::Append(rows.front(),GlyphID);
    Core::AppendU32(rows.front(),static_cast<std::uint32_t>(tailBytes));
    Core::AppendU16(rows.front(),static_cast<std::uint16_t>(Geometry.Tails().size()));
    const auto count=rows.size();rows.emplace_back();
    for(const auto& arc:Geometry.Worms())if(const auto* head=Geometry.LocalHead(arc)){
        Space(size,Worm::Size);size+=Worm::Size;
        Core::Append(rows.emplace_back(),head->Wire());
    }
    Core::AppendU32(rows[count],static_cast<std::uint32_t>(rows.size()-count-1));
    auto fields=Geometry.FieldArcs();
    std::erase_if(fields,[&](const auto& arc){return !Geometry.ShouldRetain(arc);});
    Core::AppendU32(rows.emplace_back(),static_cast<std::uint32_t>(fields.size()));
    for(const auto& arc:fields){
        const auto& state=Geometry.Core.Fields().at(arc);
        auto wire=Core::SnapshotWire(state.Current,state.Fingerprint);
        if(wire.empty() || wire.size()>Core::MaxSnapshotBytes)throw std::runtime_error("Invalid Glyph Field size");
        const auto n=arc.size()+4+wire.size();
        Space(size,n);size+=n;
        auto& row=rows.emplace_back();row.reserve(n);
        Core::Append(row,arc);Core::AppendU32(row,static_cast<std::uint32_t>(wire.size()));Core::Append(row,wire);
    }
    if(Custody.Indexed){
        auto file=PortableFile;
        Custody.GlyphLog.Commit(file.replace_extension(".glyph"),Custody.StorageKey,Custody.StorageIdentity,batch);
    }else{
        ClearText plain{batch.Join()};Custody.WriteStasis(plain.Bytes);
    }
    Custody.ContentsChanged=false;
}
std::vector<Core::Hash> Attune::RestoreGlyph(){
    std::vector<Core::Hash> fields;
    ClearText data;
    if(Custody.Indexed){
        auto file=PortableFile;Records image;
        Custody.GlyphLog.Read(file.replace_extension(".glyph"),Custody.StorageKey,Custody.StorageIdentity,image);
        data.Bytes=image.Join();
    }else data.Bytes=Custody.ReadStasis();
    if(data.Bytes.empty())return fields; // Invoke alone: interests remain unresolved, never zero balances.
    Core::Reader reader(data.Bytes);
    if(reader.Take<32>()!=GlyphID)throw std::runtime_error("Companion belongs to another Invoke export");
    const auto length=reader.U32();
    Geometry.DecodeTails(reader.Slice(length));
    const auto count=reader.U32();
    if(count>data.Bytes.size()/Worm::Size)throw std::runtime_error("Invalid Glyph Worm count");
    std::set<Core::Key> seen;
    for(std::uint32_t i=0;i<count;++i){
        const auto head=Worm::Decode(reader.Slice(Worm::Size));
        if(!seen.insert(head.Address).second)throw std::runtime_error("Duplicate Glyph Worm");
        // Only a live private Scale can restore a head, even for local viewing.
        Geometry.RestoreHead(head);
    }
    const auto n=reader.U32();
    if(n>data.Bytes.size()/37)throw std::runtime_error("Invalid Glyph Field count");
    for(std::uint32_t i=0;i<n;++i){
        const auto arc=reader.Take<32>();
        const auto size=reader.U32();
        const auto wire=reader.Slice(size);
        if(!Geometry.Contains(arc) || Geometry.Classification(arc)!=FacetKind::Field)continue;
        fields.push_back(Geometry.AdmitSavedField(wire,Core::Hex(arc)));
    }
    reader.Finish();
    return fields;
}
void Attune::ExportLegacy(const fs::path& home,const fs::path& destination,std::string_view password){
    if(!Custody.File.empty() || !Custody.Entropy || Udp)throw std::logic_error("Export requires an offline unlocked Observer");
    CheckInvokePath(destination,true);
    if(password.size()>32)throw std::runtime_error("Secret must be at most 32 bytes");
    Custody.Restoring=true;
    Custody.Attach(Geometry,home/"Invoke");
    ParseProfile(Custody.Preferences());
    // Do not start the Observer, activate Fields, send traffic, or update source files.
    if(fs::exists(home/"Prism")){
        std::ifstream memory(home/"Prism");std::string value;
        if(!memory)throw std::runtime_error("Cannot read legacy Prism");
        while(memory>>value){
            const auto bytes=FromHex(value);
            if(!bytes || bytes->size()!=Worm::Size)throw std::runtime_error("Malformed legacy Prism");
            Geometry.RestoreHead(Worm::Decode(*bytes));
        }
        if(memory.bad())throw std::runtime_error("Cannot finish reading legacy Prism");
    }
    const auto restored=Geometry.RestoreFieldStates(home/"Fields");
    if(!restored.Rejected.empty())throw std::runtime_error("Cannot export rejected Field: "+restored.Rejected.front());
    for(const auto& arc:restored.Fields){
        Geometry.SetName(arc,Geometry.Describe(arc).Name);
        Geometry.Facets.at(arc).Kind=FacetKind::Field;
        if(!Geometry.Blocked(arc))Geometry.SetInterest(arc,Mode::Retained);
    }
    const auto arc=*Custody.PublicArc();
    Geometry.SetName(arc,Custody.Name(arc));Geometry.SetInterest(arc,Mode::Retained);
    ExportPair(destination,password);
}
void Attune::Migrate(const fs::path& source,const fs::path& destination,std::string_view password){
    if(source.extension()!=".inv" || destination.extension()!=".invoke")
        throw std::runtime_error("Migrate a stopped .inv to a new .invoke");
    CheckInvokePath(destination,true);
    OpenInvoke(source);
    // Read only: no Conjure, network, automatic signers or writes to the old pair.
    RestoreGlyph();
    ExportPair(destination,password);
}
void Attune::ExportPair(const fs::path& destination,std::string_view password){
    PortableFile=fs::absolute(destination);FieldPath.clear();DexFile.clear();
    GlyphID=Core::RandomKey();
    Crumb::Create(PortableFile,*Custody.Entropy,Crumb::OptionalSecret(password));
    try{
        Custody.File=PortableFile;Custody.Portable=true;Custody.Profile.clear();Custody.Restoring=false;
        Custody.Indexed=PortableFile.extension()==".invoke";
        if(Custody.Indexed){
            Records blank;
            Custody.InvokeLog.Read(PortableFile,Custody.StorageKey,Custody.StorageIdentity,blank);
            for(const auto& field:Geometry.FieldArcs())for(const auto& key:Custody.IdentityKeys()){
                const auto& state=Geometry.Core.Fields().at(field).Current;
                if(const auto* q=state.Latest(key))Custody.Children[{field,key}]={q->Parent,q->Child,q->Cusp};
            }
        }
        if(!Recite())throw std::runtime_error("Cannot export Invoke");
        SaveGlyph();
    }catch(...){
        std::error_code ignored;fs::remove(PortableFile,ignored);throw;
    }
}
}
