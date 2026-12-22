#pragma once
#include <filesystem>
#include <functional>
#include <array>
#include <span>
namespace Mowsie {
// One live worker per configuration root; authenticated Observer clients lend a TTY.
struct Session {
    int Listener=-1, Client=-1, Null=-1;
    std::array<unsigned char,32> Proof;
    Session(int listener,const std::array<unsigned char,32>& proof);
    ~Session();
    void Update();
    void Detach();
    bool Attached() const {return Client>=0;}
    static bool Stopping();
};
int AttachRelic(const std::filesystem::path& root,
                   std::span<const unsigned char> entropy,const std::function<void(Session&)>& start);
}
