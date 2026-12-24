#pragma once
#include <array>
#include <string_view>

namespace Mowsie::Emoji {
struct Entry {
    std::string_view Text; // Exact UTF-8 for editing/transmission
    int Vte,Tmux;          // Raw terminal measurements
    std::string_view Fallback{};
    int Columns=2;
    std::string_view Display() const {return Fallback.empty()?Text:Fallback;}
    int Slot() const {return Columns<=2?2:Columns+1;}
};
inline constexpr int Count=3963;
// 0 quick shelf; 1 faces, 2 people, 3 nature, 4 food, 5 travel,
// 6 activities, 7 objects, 8 symbols, 9 flags.
inline constexpr std::array<int,10> Sections{0,128,191,2613,2768,2900,3119,3202,3469,3693};
const Entry& At(int index);
// The picture-only picker is separate from the full receive/paste catalogue.
int PictureCount();
const Entry& Choice(int position);
int Section(int number);
const Entry* Find(std::string_view text);
} // namespace Mowsie::Emoji
