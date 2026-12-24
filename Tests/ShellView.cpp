#include "Observer/Relic/ShellView.hpp"
#include <iostream>
#include <stdexcept>

using namespace Mowsie::ShellView;
static void check(bool ok,const char* what){if(!ok)throw std::runtime_error(what);}
int main(){
    for(int width=80;width<=300;++width){
        const int axis=width/2+1;
        for(int n=1;n<=NameCells;++n){
            const int x=NameStart(axis,n);
            check(2*x+n-1==2*axis+int(n%2==0),"right half-cell tie");
            check(x>=NameStart(axis,NameCells)&&x+n<=NameStart(axis,NameCells)+NameCells,"name hitbox");
        }
    }
    check(CpuHeights({},2,4)==std::vector<int>({0,0,0,0}),"empty history");
    check(CpuHeights({50},2,4)==std::vector<int>({0,4,4,0}),"first reading");
    std::deque<double> trace{0,100,25,50};
    check(CpuHeights(trace,3,4)==std::vector<int>({0,3,4,4,3,0}),"paired and mirrored");
    trace.push_front(25);
    check(CpuHeights(trace,3,4)==std::vector<int>({4,5,1,1,5,4}),"roll on each sample");
    for(int width:{80,81,120,121,144,1026}){
        const int cols=width-2;
        const auto count=static_cast<std::size_t>(cols)*2;
        check(count<=HistoryLimit,"retained history");
        std::deque<double> samples(count+1,0);
        samples[count]=100;
        const auto blank=CpuHeights(samples,cols,8);
        check(std::ranges::all_of(blank,[](int n){return n==0;}),"oldest offscreen");
        samples[count-1]=100;
        const auto edge=CpuHeights(samples,cols,8);
        check(edge.size()==count&&edge.front()==8&&edge.back()==8,"oldest visible");
        std::fill_n(samples.begin(),12,100);
        const auto peak=CpuHeights(samples,cols,8);
        check(std::ranges::count(peak,16)==12,"12 readings span 6 dots per side");
        check(std::equal(peak.begin(),peak.end(),peak.rbegin()),"horizontal symmetry");
    }
    std::cout<<"PASS: right bias, rolling samples, mirrored 2x history, pulse width and capacity\\n";
}
