#include "ObserverC++/Lens/Clipboard/Clipboard.hpp"
#include "Relic/Inlay/Hex/Hex.hpp"
#include <sstream>
#include <locale>
#include <array>
#include "ObserverC++/Lens/TerminalOutput.hpp"
#include <cstdio>
#include <cstdlib>
#include <csignal>
#include <filesystem>
#include <unistd.h>

namespace Mowsie::Clipboard {
namespace {
std::string EncodeBase64(std::string_view bytes) {
    static constexpr char table[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;out.reserve(((bytes.size()+2)/3)*4);
    for(std::size_t i=0;i<bytes.size();i+=3) {
        const auto a=static_cast<unsigned char>(bytes[i]);
        const auto b=i+1<bytes.size()?static_cast<unsigned char>(bytes[i+1]):0;
        const auto c=i+2<bytes.size()?static_cast<unsigned char>(bytes[i+2]):0;
        out+=table[a>>2];out+=table[((a&3)<<4)|(b>>4)];
        out+=i+1<bytes.size()?table[((b&15)<<2)|(c>>6)]:'=';
        out+=i+2<bytes.size()?table[c&63]:'=';
    }
    return out;
}
struct Commands {const char* copy;const char* paste;};
constexpr Commands Wayland{"wl-copy 2>/dev/null","wl-paste --no-newline 2>/dev/null"};
constexpr Commands Xclip{"xclip -selection clipboard 2>/dev/null","xclip -selection clipboard -o 2>/dev/null"};
constexpr Commands Xsel{"xsel --clipboard --input 2>/dev/null","xsel --clipboard --output 2>/dev/null"};
std::array<Commands,3> Available() {
    if(const auto* wayland=std::getenv("WAYLAND_DISPLAY");wayland&&*wayland)
        return {Wayland,Xclip,Xsel};
    return {Xclip,Xsel,Wayland};
}
// Resolve beside the running binary, independent of the working directory.
// Quote the executable path only. Clipboard data travels over pipes.
std::string Companion(){
    std::error_code error;
    auto exe=std::filesystem::read_symlink("/proc/self/exe",error);
    if(error)return {};
    auto path=(exe.parent_path()/"MowsieClipboard").string();
    if(access(path.c_str(),X_OK)!=0)return {};
    std::string quoted="'";
    for(char c:path){
        if(c=='\'')quoted+="'\\''";
        else quoted+=c;
    }
    return quoted+"'";
}
std::optional<std::string> Read(const char* command){
    FILE* pipe=::popen(command,"r");
    if(!pipe)return std::nullopt;
    std::string result;std::array<char,256> buffer{};
    while(result.size()<=4096){
        const auto count=std::fread(buffer.data(),1,buffer.size(),pipe);
        result.append(buffer.data(),count);
        if(count<buffer.size())break;
    }
    const int status=::pclose(pipe);
    if(status!=0||result.size()>4096)return std::nullopt;
    // Some clipboard readers append a newline; mnemonics never contain one.
    while(!result.empty()&&(result.back()=='\n'||result.back()=='\r'))result.pop_back();
    return result;
}
std::optional<std::string> ReadSelection(const Commands& commands){
    std::ostringstream run;
    run.imbue(std::locale::classic());
    run<<"timeout -k "<<Relic::Hex::FluxSeconds<6><<"s "<<Relic::Hex::FluxSeconds<5><<"s "<<commands.paste;
    return Read(run.str().c_str());
}
bool Write(const char* command,std::string_view data){
    // A missing clipboard utility may close its input pipe early. Never let
    // SIGPIPE kill Mowsie while writing a recovery phrase to the clipboard.
    const auto previous=std::signal(SIGPIPE,SIG_IGN);
    FILE* pipe=::popen(command,"w");
    if(!pipe){std::signal(SIGPIPE,previous);return false;}
    const bool wrote=std::fwrite(data.data(),1,data.size(),pipe)==data.size();
    const bool flushed=std::fflush(pipe)==0;
    const int status=::pclose(pipe);
    std::signal(SIGPIPE,previous);
    return wrote&&flushed&&status==0;
}
}
bool Copy(std::string_view text){
    if(!Desktop()||text.empty())return false;
    const auto helper=Companion();
    if(!helper.empty() && Write((helper+" copy 2>/dev/null").c_str(),text))return true;
    for(const auto& commands:Available()){
        if(Write(commands.copy,text)){
            const auto readback=ReadSelection(commands);
            if(readback&&*readback==text)return true;
        }
    }
    return false;
}
bool CopyPublic(std::string_view text,bool preferDesktop){
    if(preferDesktop && Copy(text))return true;
    return TerminalOutput::Send("\033]52;c;"+EncodeBase64(text)+"\a");
}
bool Desktop(){
    const auto display=std::getenv("DISPLAY"),wayland=std::getenv("WAYLAND_DISPLAY");
    return (display&&*display)||(wayland&&*wayland);
}
std::optional<std::string> Paste(){
    if(!Desktop())return {};
    const auto helper=Companion();
    if(!helper.empty())if(auto value=Read((helper+" paste 2>/dev/null").c_str()))return value;
    for(const auto& commands:Available())if(auto value=ReadSelection(commands))return value;
    return std::nullopt;
}
}
