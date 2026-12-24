#include "Observer/Lens/Charms/Charms.hpp"
#include "Observer/Lens/Charms/Emoji.hpp"
#include <stdexcept>
#include <set>

using namespace Mowsie;
static void check(bool condition,const char* problem){
    if(!condition)throw std::runtime_error(problem);
}

int main(){
    const int total=Emoji::PictureCount();
    check(total==1166,"picture-only catalogue");
    CharmGrid g;
    g.Fit(26,8,79,20,total);
    g.Focus(true);
    check(g.Columns==27&&g.Rows==13&&g.End()==351,"minimum terminal");
    check(!g.Click(26,8)&&g.Click(27,8)&&g.Click(26,8),"initial selection, either cell, repeat");
    g.Focus(false);
    check(!g.Click(26,8)&&g.Focused,"returning from draft requires selection first");
    check(!g.Click(79,20)&&g.Index==350,"bottom-right selection");
    g.Vertical(1);
    check(g.Index==377&&g.First()==27,"vertical reveal");
    g.Scroll(true);
    check(g.First()==108&&g.Index==377,"wheel scrolls independently");
    g.Select(total-1);
    check(g.End()==total&&g.First()%27==0,"last row");
    check(!g.Click(79,20)&&g.Index==total-1,"empty tail");
    g.Move(1);check(g.Index==0&&g.First()==0,"wrap to first");
    g.Move(-1);check(g.Index==total-1,"wrap to last");
    g.Fit(26,8,119,32,total);
    check(g.Columns==47&&g.Rows==25&&g.First()==0&&g.End()==total&&g.Index==total-1,"resize retains selection");
    std::set<std::string_view> pictures;
    for(int i=0;i<total;++i){
        const auto& p=Emoji::Choice(i);
        check(p.Vte==2&&p.Tmux==2&&p.Fallback.empty()&&pictures.insert(p.Text).second,"unique native picture");
    }
    check(pictures.contains("🔮")&&Emoji::Choice(0).Text=="😀","crystal ball in collection, smileys first");
    for(int w:{80,81,100,120,144}){
        for(int h:{24,30,36,48}){
            g.Fit(26,8,w-1,h-4,total);
            check(!g.Contains(25,8)&&!g.Contains(w,8)&&!g.Contains(26,h-3),"borders");
            for(int i=0;i<total;++i){
                g.Select(i);
                check(g.First()<=i&&i<g.End()&&g.First()%g.Columns==0,"visible index");
                const int x=26+2*(i%g.Columns),y=8+(i-g.First())/g.Columns;
                check(x+1<w&&y<h-3&&!g.Click(x,y)&&g.Click(x+1,y)&&g.Index==i,"hit map");
            }
        }
    }
}
