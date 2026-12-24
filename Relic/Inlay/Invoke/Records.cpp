#include "Relic/Inlay/Invoke/Records.hpp"
#include "Relic/Inlay/Invoke/PrivateFile.hpp"
#include "Relic/Inlay/Covet/Covet.hpp"
#include <algorithm>
#include <map>

namespace Relic {
using namespace Core;
using namespace PrivateFile;
namespace {
constexpr std::array<Byte,8> Mark{'M','O','W','R','O','W','0','1'};
constexpr std::size_t Head=8+1+32+16+24+4+4, Seal=16;
constexpr std::size_t MaxRows=262144;
constexpr Byte Invoke=1,Glyph=2;
Byte Kind(const std::filesystem::path& path){return path.extension()==".invoke"?Invoke:Glyph;}
std::size_t Limit(Byte kind){return (kind==Invoke?8u:128u)*1024u*1024u;}
void Need(bool condition,const char* reason){if(!condition)throw std::runtime_error(reason);}
std::size_t Size(int fd,Byte kind){
    struct stat st{};
    Need(::fstat(fd,&st)==0 && S_ISREG(st.st_mode) && st.st_uid==::geteuid() &&
         !(st.st_mode&0077) && st.st_nlink==1 && st.st_size>=0 &&
         static_cast<std::size_t>(st.st_size)<=Limit(kind)*4,"Unsafe or oversized private profile");
    return static_cast<std::size_t>(st.st_size);
}
std::vector<Hash> Fingerprints(const Records& data){
    std::vector<Hash> result;result.reserve(data.Rows.size());
    for(const auto& row:data.Rows)result.push_back(Digest("MOWSIE:RECORD:1",row));
    return result;
}
// Zero length denotes (start,count) in the previous image. Only forward,
// non-overlapping copies are valid. Nothing becomes visible until authentication.
void Encode(Bytes& data,const Records& rows,const std::vector<Hash>& before,const std::vector<Hash>& after){
    std::map<Hash,std::size_t> old;
    for(std::size_t i=0;i<before.size();++i)old.try_emplace(before[i],i);
    std::size_t low=0;
    for(std::size_t i=0;i<after.size();){
        auto it=old.find(after[i]);
        if(it!=old.end() && it->second>=low){
            const auto start=it->second;
            std::size_t n=1;
            while(i+n<after.size() && start+n<before.size() && before[start+n]==after[i+n])++n;
            AppendU32(data,0);AppendU32(data,static_cast<std::uint32_t>(start));AppendU32(data,static_cast<std::uint32_t>(n));
            low=start+n;i+=n;
        }else{
            const auto& row=rows.Rows[i++];
            AppendU32(data,static_cast<std::uint32_t>(row.size()));Append(data,row);
        }
    }
}
void Apply(Records& image,std::span<const Byte> body,std::size_t limit){
    Reader in(body);Records next;std::size_t low=0,used=0;
    while(in.Remaining()){
        const auto size=in.U32();
        if(size){
            Need(size<=limit-used && next.Rows.size()<MaxRows,"Record capacity exceeded");
            auto slice=in.Slice(size);next.Rows.emplace_back(slice.begin(),slice.end());used+=size;
        }else{
            const std::size_t start=in.U32(),count=in.U32();
            Need(count && start>=low && start<=image.Rows.size() && count<=image.Rows.size()-start &&
                 count<=MaxRows-next.Rows.size(),"Bad record reference");
            low=start+count;
            for(auto i=start;i<low;++i){
                used+=image.Rows[i].size();Need(used<=limit,"Record capacity exceeded");
                next.Rows.push_back(std::move(image.Rows[i]));
            }
        }
    }
    Need(!next.Rows.empty(),"Empty profile commit");
    image.Rows.swap(next.Rows);
}
}
Records::~Records(){for(auto& row:Rows)if(!row.empty())OPENSSL_cleanse(row.data(),row.size());}
Bytes Records::Join()const {
    std::size_t size=0;for(const auto& row:Rows)size+=row.size();
    Bytes all;all.reserve(size);for(const auto& row:Rows)Append(all,row);
    return all;
}
void Records::Lines(std::span<const Byte> data){
    while(!data.empty()){
        auto end=std::find(data.begin(),data.end(),'\n');
        if(end!=data.end())++end;
        Rows.emplace_back(data.begin(),end);
        data=data.subspan(static_cast<std::size_t>(end-data.begin()));
    }
}

void Journal::Read(const std::filesystem::path& file,const Key& key,const Key& owner,Records& into){
    const auto kind=Kind(file);
    ProfileLock lock(file);
    Fd fd(::open(file.c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK));
    if(fd.Value<0 && errno==ENOENT && kind==Glyph)return;
    Need(fd.Value>=0,"Cannot read private profile");
    Length=Size(fd.Value,kind);
    if(kind==Invoke){
        std::array<Byte,VaultSize> vault{};ReadAll(fd.Value,vault);End=VaultSize;
        Need(VaultHeader(vault),"Invalid Invoke vault");
        if(Length==End && vault[8]==Version)return;
        Need(vault[8]==2,"Invalid Invoke header");
    }
    while(Length-End>=Head){
        std::array<Byte,Head> header{};ReadAll(fd.Value,header);
        Reader in(header);
        Need(in.Take<8>()==Mark && in.U8()==kind && in.Take<32>()==owner &&
             in.Take<16>()==Tag,"Unpaired or out-of-order private record");
        const auto nonce=in.Take<24>();
        const auto size=in.U32();
        Need(size && in.U32()==~size && size<=Limit(kind)+MaxRows*12,"Invalid record size");
        if(Length-End<Head+size+Seal)break;
        Bytes cipher(size);ReadAll(fd.Value,cipher);
        std::array<Byte,Seal> tag{};ReadAll(fd.Value,tag);
        Scrub plain{XChaChaOpen(key,nonce,cipher,tag,header)};
        Apply(into,plain.Value,Limit(kind));
        Tag=tag;End+=Head+size+Seal;++Frames;
    }
    // Only a torn append following a valid image can be ignored. A damaged
    // complete frame, or an incomplete first image, must fail closed.
    Need(Frames!=0,"Incomplete private profile");
    Index=Fingerprints(into);
}

void Journal::Commit(const std::filesystem::path& file,const Key& key,const Key& owner,const Records& next){
    const auto kind=Kind(file);const auto limit=Limit(kind);
    Need(!next.Rows.empty() && next.Rows.size()<=MaxRows,"Invalid record count");
    std::size_t live=0;
    for(const auto& row:next.Rows){
        Need(!row.empty() && row.size()<=limit-live,"Private profile capacity exceeded");
        live+=row.size();
    }
    auto index=Fingerprints(next);
    if(index==Index)return;
    const bool compact=!Frames || Frames>=1024 || End>2*live+65536;
    Scrub delta;
    if(compact)Encode(delta.Value,next,{},index);else Encode(delta.Value,next,Index,index);
    Bytes frame;Append(frame,Mark);frame.push_back(kind);Append(frame,owner);
    Append(frame,compact?std::array<Byte,16>{}:Tag);
    std::array<Byte,24> nonce{};RandomFill(nonce);Append(frame,nonce);
    const auto size=static_cast<std::uint32_t>(delta.Value.size());
    AppendU32(frame,size);AppendU32(frame,~size);
    const auto sealed=XChaChaSeal(key,nonce,delta.Value,frame);
    Append(frame,sealed.Ciphertext);Append(frame,sealed.Tag);

    ProfileLock lock(file);
    Fd fd(::open(file.c_str(),O_RDWR|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC));
    if(fd.Value<0)Need(kind==Glyph && !Frames && errno==ENOENT,"Private profile disappeared");
    else {
        Need(Size(fd.Value,kind)==Length,"Private profile changed since opening");
        if(Frames){
            std::array<Byte,Seal> prior{};
            Need(::pread(fd.Value,prior.data(),Seal,static_cast<off_t>(End-Seal))==Seal &&
                 prior==Tag,"Private profile changed since opening");
        }
    }
    if(compact){
        Bytes image;
        if(kind==Invoke){
            image.resize(VaultSize);ReadAll(fd.Value,image);
            Need(VaultHeader(image),"Missing Invoke vault");image[8]=2;
        }
        Append(image,frame);
        Verse(file,image);
        End=image.size();Frames=1;
    }else{
        // Trim only a previously observed incomplete suffix under the same lock.
        if(Length>End)Need(::ftruncate(fd.Value,static_cast<off_t>(End))==0,"Cannot trim incomplete record");
        Length=End;
        Need(::lseek(fd.Value,static_cast<off_t>(End),SEEK_SET)>=0,"Cannot position private record");
        try{
            WriteAll(fd.Value,frame);
            Need(!::fsync(fd.Value),"Cannot sync private record");
        }catch(...){
            if(::ftruncate(fd.Value,static_cast<off_t>(End))==0)::fsync(fd.Value);
            throw;
        }
        End+=frame.size();++Frames;
    }
    Length=End;Tag=sealed.Tag;Index.swap(index);
}
}
