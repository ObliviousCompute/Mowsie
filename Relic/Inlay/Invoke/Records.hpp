#pragma once
#include "Relic/Inlay/Hex/Hex.hpp"
#include <filesystem>

namespace Relic {
// Record boundaries are logical (a Scale, a Tail, one Field...), never disk sectors.
// A new encrypted batch contains literals and runs reused from the previous batch.
// Only the record hashes and last commit tag are retained between saves.
struct Records {
    std::vector<Core::Bytes> Rows;
    ~Records();
    Core::Bytes Join() const;
    void Lines(std::span<const Core::Byte> data);
};
class Journal {
    std::vector<Core::Hash> Index;
    std::array<Core::Byte,16> Tag{};
    std::size_t End=0,Length=0;
    unsigned Frames=0;
public:
    void Read(const std::filesystem::path& file,const Core::Key& key,const Core::Key& owner,Records& into);
    void Commit(const std::filesystem::path& file,const Core::Key& key,const Core::Key& owner,const Records& next);
};
}
