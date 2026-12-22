#pragma once
#include <cerrno>
#include <string>
#include <unistd.h>
#include <utility>

namespace Mowsie::TerminalOutput {
// Single UI thread. Never start another frame while a partial write is queued.
inline std::string pending;
inline std::size_t offset=0;
inline bool Busy(){return offset<pending.size();}
inline void Reset(){pending.clear();offset=0;}
inline bool Drain(){
    while(Busy()){
        const auto n=::write(STDOUT_FILENO,pending.data()+offset,pending.size()-offset);
        if(n>0){offset+=static_cast<std::size_t>(n);continue;}
        if(n<0 && errno==EINTR)continue;
        if(n<0 && (errno==EAGAIN || errno==EWOULDBLOCK))return true;
        return false;
    }
    Reset();
    return true;
}
inline bool Send(std::string bytes){
    if(Busy())return false;
    pending=std::move(bytes);
    return Drain();
}
}
