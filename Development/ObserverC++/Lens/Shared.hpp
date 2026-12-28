#pragma once
#include "ObserverC++/Lens/TerminalOutput.hpp"
#include "ObserverC++/Lens/Runes/Runes.hpp"
// Terminal UI, palette, settings and rendering primitives.
#include "Relic/Shell/Refract/Refract.hpp"
#include "Relic/Inlay/Hex/Hex.hpp"
#include "Relic/Core/Horizon/Capture/Capture.hpp"
#include "Relic/Core/Entropy/Field/Field.hpp"
#include "Relic/Shell/Prism/Prism.hpp"
#include "Relic/Inlay/Attune/Attune.hpp"
#include "ObserverC++/Shard/Shard.hpp"
#include "Relic/Inlay/Covet/Covet.hpp"
#include <arpa/inet.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <limits>
#include <cctype>
#include <clocale>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <random>
#include <numeric>
#include <set>
#include <memory>
#include <optional>
#include <poll.h>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>
#include <vector>

namespace Mowsie {
using Relic::Hex::Clock;
using Relic::Hex::Flux;
using Relic::Hex::FluxSeconds;
// Do not quantize sub-millisecond deadlines to poll()'s integer milliseconds.
inline int WaitUntil(pollfd* fds,nfds_t size,Clock::time_point deadline){
    const auto left=std::max(Clock::duration::zero(),deadline-Clock::now());
    const auto seconds=std::chrono::duration_cast<std::chrono::seconds>(left);
    const timespec wait{static_cast<time_t>(seconds.count()),
        static_cast<long>(std::chrono::duration_cast<std::chrono::nanoseconds>(left-seconds).count())};
    return ::ppoll(fds,size,&wait,nullptr);
}

constexpr int MinimumWidth=80,MinimumHeight=24;
#include "ObserverC++/Lens/Colors/Colors.hpp"
#include "ObserverC++/Photons/Photons.hpp"
constexpr std::array<int,3> MainTabs{2,0,3}; // Prism, Relic, Focus

using Core::Hex;

struct RawTerminal {
    termios old{};
    bool ready=false;
    RawTerminal() {
        if(!isatty(STDIN_FILENO)||!isatty(STDOUT_FILENO))
            throw std::runtime_error("Mowsie needs an interactive terminal");
        if(tcgetattr(STDIN_FILENO,&old)!=0)throw std::runtime_error("termios unavailable");
        termios raw=old;
        raw.c_lflag&=static_cast<tcflag_t>(~(ICANON|ECHO|ISIG|IEXTEN));
        raw.c_iflag&=static_cast<tcflag_t>(~(IXON|ICRNL));
        raw.c_cc[VMIN]=0;raw.c_cc[VTIME]=0;
        if(tcsetattr(STDIN_FILENO,TCSANOW,&raw)!=0)
            throw std::runtime_error("unable to enter terminal mode");
        ready=true;
        std::cout<<"\033[?1049h\033[?25l\033[?7l\033[2J"<<std::flush;
    }
    ~RawTerminal() {
        if(ready) {
            std::cout<<"\033[0m\033[?7h\033[?25h\033[?1049l"<<std::flush;
            tcsetattr(STDIN_FILENO,TCSANOW,&old);
        }
    }
};
struct Config {
    Theme Colors; // Shared Observer palette.
    std::size_t Origins=10;
    std::size_t Shards=1;
    bool Scribe=false; // public refraction enabled
    int Dust=10,Tails=100;
    std::uint32_t RelayBytesPerSecond=0; // Zero leaves relaying unlimited.
    std::string MowsieName="Nameless";
    std::uint16_t Port=42424;
};
// One policy path for startup and Compute commit.
inline void ApplyComputePolicy(const Config& config,Relic::Prism& prism,
                               Relic::Focus& focus) {
    prism.SetOriginCapacity(config.Origins);
    prism.SetShardCapacity(config.Shards);
    focus.ResizeSet(config.Shards);
    focus.SetDustWindow(static_cast<std::size_t>(config.Dust));
    prism.SetTailCapacity(static_cast<std::size_t>(config.Tails));
}
inline std::filesystem::path ConfigFile() {
    const auto home=Relic::ProfileHome();return home.empty()?home:home/"Dex.conf";
}
inline void ReadConfig(Config& cfg,std::istream& in) {
    std::string line;
    while(std::getline(in,line)) {
        std::istringstream stream(line);
        std::string key;
        if(!(stream>>key))continue;
        if(key=="mowsie_name") {
            std::string name;
            if(stream>>std::quoted(name) && !name.empty() && name.size()<=16 &&
               std::all_of(name.begin(),name.end(),[](unsigned char c){return c>=32&&c<127;}))
                cfg.MowsieName=name;
            continue;
        }
        int value=0;if(!(stream>>value))continue;
        if(key=="origins"&&value>=1)cfg.Origins=static_cast<std::size_t>(std::min(value,999));
        else if(key=="shards"&&value>=1&&value<=32)cfg.Shards=static_cast<std::size_t>(value);
        else if(key=="scribe")cfg.Scribe=(value!=0);
        else if(key=="dust")cfg.Dust=std::clamp(value,1,65536);
        else if(key=="tails")cfg.Tails=std::clamp(value,0,500);
        else if(key=="relayBytesPerSecond" && value>=0 && value<=100000000)
            cfg.RelayBytesPerSecond=static_cast<std::uint32_t>(value);
        else if(key=="port" && value>0 && value<=65535)cfg.Port=static_cast<std::uint16_t>(value);
    }
}
inline void Load(Config& cfg,const std::filesystem::path& file) {
    if(file.empty())return;
    std::ifstream in(file);ReadConfig(cfg,in);
}
inline void Load(Config& cfg) {Load(cfg,ConfigFile());}
inline std::string ConfigText(const Config& cfg) {
    std::ostringstream out;
    out<<"origins "<<cfg.Origins<<"\nshards "<<cfg.Shards<<"\nscribe "<<int(cfg.Scribe)
       <<"\ndust "<<cfg.Dust<<"\ntails "<<cfg.Tails<<"\nrelayBytesPerSecond "<<cfg.RelayBytesPerSecond
       <<"\nmowsie_name "<<std::quoted(cfg.MowsieName)
       <<"\nport "<<cfg.Port
       <<'\n';
    return out.str();
}
inline void Save(const Config& cfg) {
    const auto file=ConfigFile();if(file.empty())return;
    (void)Relic::Verse(file,ConfigText(cfg),false);
}
#include "ObserverC++/Lens/Canvas/Canvas.hpp"
} // namespace Mowsie
