#include "ObserverC++/Lens/Charms/Emoji.hpp"
#include "ObserverC++/Lens/Charms/Charms.hpp"
#include <unordered_map>

namespace Mowsie::Emoji {
static constexpr Entry Rest[]={
#include "ObserverC++/Lens/Charms/Emoji.inc"
};
static_assert(std::size(Rest)+Charms::Count==Count);

const Entry& At(int index){
    static constexpr auto quick=[]{
        std::array<Entry,Charms::Count> shelf{};
        for(int i=0;i<Charms::Count;++i)shelf[static_cast<std::size_t>(i)]={Charms::Glyph(i),2,2};
        return shelf;
    }();
    return index<Charms::Count?quick[static_cast<std::size_t>(index)]:Rest[index-Charms::Count];
}
// Keep every sequence in the lookup table for existing messages. Offer only
// complete, native, two-cell pictures in the picker. No fallback labels,
// composed parts, or flags, even when their native width would happen to fit.
namespace {
// Unicode 18 emoji-test.txt, fully qualified, filtered to native pictures.
// ShelfSlots[i] is Charms::Glyph(i)'s zero-based position in that order.
// The other pictures already follow it. Keep At() and the wire text intact.
constexpr std::array<int,Charms::Count> ShelfSlots{
    793,0,1,2,3,4,5,7,6,21,8,9,11,12,13,47,
    14,15,16,17,18,19,20,22,23,24,25,26,27,28,29,32,
    33,34,35,36,37,38,39,41,42,43,44,45,48,49,50,51,
    52,53,54,55,56,57,58,59,60,61,62,63,64,65,66,67,
    68,69,71,72,73,74,75,76,77,79,80,81,82,83,84,85,
    86,87,88,89,90,91,92,93,94,95,96,97,98,99,100,101,
    102,105,106,107,108,109,111,112,118,119,120,340,341,308,301,377,
    369,176,177,152,182,183,188,191,204,905,735,145,135,143,745,678,
};
constexpr bool Picture(const Entry& e){return e.Fallback.empty()&&e.Vte==2&&e.Tmux==2;}
constexpr int PictureTotal=Charms::Count+std::count_if(Rest,Rest+Sections[9]-Charms::Count,Picture);
const auto& Pictures(){
    static const auto pictures=[]{
        std::array<const Entry*,PictureTotal> items{};
        for(int i=0;i<Charms::Count;++i)items.at(ShelfSlots[i])=&At(i);
        std::size_t next=0;
        for(int i=Charms::Count;i<Sections[9];++i){
            const auto& e=At(i);
            if(!Picture(e))continue;
            while(items.at(next))++next;
            items[next++]=&e;
        }
        return items;
    }();
    return pictures;
}
} // namespace
int PictureCount(){return PictureTotal;}
const Entry& Choice(int position){return *Pictures().at(static_cast<std::size_t>(position));}
int Section(int number){
    // The first group has two shortcuts: 0 smileys and 1 hearts/emotion.
    static constexpr std::array<int,9> starts{0,121,152,296,443,569,738,812,1024};
    return starts.at(static_cast<std::size_t>(number));
}
const Entry* Find(std::string_view text){
    if(text.size()<3)return nullptr;
    static const auto catalogue=[]{
        std::unordered_map<std::string_view,const Entry*> index;
        index.reserve(Count);
        for(int i=0;i<Count;++i)index.emplace(At(i).Text,&At(i));
        return index;
    }();
    const auto found=catalogue.find(text);
    return found==catalogue.end()?nullptr:found->second;
}
} // namespace Mowsie::Emoji
