#pragma once
#include "Relic/Inlay/Hex/Hex.hpp"
#include <algorithm>
#include <cerrno>
#include <filesystem>
#include <openssl/crypto.h>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

namespace Relic::PrivateFile {
constexpr std::array<Core::Byte,8> Magic{'M','O','W','S','I','N','V','1'};
// A separate authenticated marker allows direct opening without probing a password.
constexpr std::array<Core::Byte,8> OpenMagic{'M','O','W','O','P','E','N','1'};
inline bool VaultHeader(std::span<const Core::Byte> header){
    return header.size()>=Magic.size() && (std::equal(Magic.begin(),Magic.end(),header.begin()) ||
                                          std::equal(OpenMagic.begin(),OpenMagic.end(),header.begin()));
}
constexpr Core::Byte Version=1;
constexpr std::size_t VaultSize=8+1+16+24+16+16;
struct Scrub {
    Core::Bytes Value;
    ~Scrub(){if(!Value.empty())OPENSSL_cleanse(Value.data(),Value.size());}
};
struct Fd {
    int Value=-1;
    explicit Fd(int value):Value(value){}
    ~Fd(){if(Value>=0)::close(Value);}
    Fd(const Fd&)=delete;Fd& operator=(const Fd&)=delete;
};
constexpr std::size_t InvokeLimit=VaultSize+32*1024*1024;
inline struct stat Inspect(int fd, const char* failure) {
    struct stat st{};
    if (::fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_uid != ::geteuid() || (st.st_mode & 0077) != 0 ||
        st.st_size < static_cast<off_t>(VaultSize) || st.st_size > static_cast<off_t>(InvokeLimit))
        throw std::runtime_error(failure);
    return st;
}
struct ProfileLock {
    Fd dir;
    explicit ProfileLock(const std::filesystem::path& file):
        dir(::open(file.parent_path().c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC)){
        if(dir.Value<0||::flock(dir.Value,LOCK_EX)!=0)throw std::runtime_error("Cannot lock Invoke");
    }
};
inline void WriteAll(int fd,std::span<const Core::Byte> bytes){
    while(!bytes.empty()){
        const auto n=::write(fd,bytes.data(),bytes.size());
        if(n<0&&errno==EINTR)continue;
        if(n<=0)throw std::runtime_error("Relic disk write failed");
        bytes=bytes.subspan(static_cast<std::size_t>(n));
    }
}
inline void ReadAll(int fd,std::span<Core::Byte> bytes){
    while(!bytes.empty()){
        const auto n=::read(fd,bytes.data(),bytes.size());
        if(n<0&&errno==EINTR)continue;
        if(n<=0)throw std::runtime_error("Relic disk read truncated");
        bytes=bytes.subspan(static_cast<std::size_t>(n));
    }
}
}
