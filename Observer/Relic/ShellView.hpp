#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <deque>
#include <vector>

namespace Mowsie::ShellView {
inline constexpr int NameCells=16;
// Axis is the l of Relic. For an even span, round its center to the right.
constexpr int NameStart(int axis,int cells){return axis-(cells-1)/2;}

// Each half of the graph has one horizontal Braille dot per interior column.
enum class CpuSpan : std::size_t { Live=1, Compact=2 };
inline constexpr std::size_t LiveHistory=1024, HistoryLimit=2*LiveHistory;
inline std::vector<int> CpuHeights(const std::deque<double>& newestFirst,int columns,int rows,
                                   CpuSpan span=CpuSpan::Compact){
    const auto mid=static_cast<std::size_t>(columns);
    std::vector<int> heights(2*mid,0);
    // Live shifts the whole trace by exactly one dot per sample.
    const auto stride=static_cast<std::size_t>(span);
    for(std::size_t d=0,i=0;d<mid&&i<newestFirst.size();++d,i+=stride){
        double load=newestFirst[i];
        if(span==CpuSpan::Compact && i+1<newestFirst.size())load=(load+newestFirst[i+1])*0.5;
        const int height=static_cast<int>(std::ceil(std::clamp(load,0.0,100.0)*2*rows/100.0));
        heights[mid-1-d]=heights[mid+d]=height;
    }
    return heights;
}
} // namespace Mowsie::ShellView
