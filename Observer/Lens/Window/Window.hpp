#pragma once

namespace Mowsie {
struct Window {
    struct View {int First=0,Last=0,Rows=0,Skip=0;};
    struct Entry {
        std::string Source,Sender,Recipient,Body,Value,Type;
        bool Own=false,Added=false;
    };
    static int Cells(std::string_view text){
        return static_cast<int>(std::count_if(text.begin(),text.end(),[](unsigned char b){return (b&0xc0)!=0x80;}));
    }
    static std::string Clip(std::string_view text,int room){
        if(room<=0)return {};
        if(Cells(text)<=room)return std::string(text);
        std::size_t at=0;
        for(int i=0;i<room-1;++i){++at;while(at<text.size()&&(static_cast<unsigned char>(text[at])&0xc0)==0x80)++at;}
        return std::string(text.substr(0,at))+"…";
    }
    // Preserve the balance (or countdown) before optional title context.
    struct Heading {std::string Owner,Context,Value;};
    static Heading FitHeading(std::string owner,std::string context,std::string value,std::string unit,int room){
        const int contextCells=Cells(context),numberCells=Cells(value);
        const int valueCells=numberCells+(unit.empty()?0:1+Cells(unit));
        const int gap=value.empty()?0:1;
        if(Cells(owner)+3+contextCells+gap+valueCells>room)owner.clear();
        if(contextCells+gap+valueCells>room)unit.clear();
        if(!unit.empty())value+=" "+unit;
        context=Clip(context,room-Cells(value)-gap-(owner.empty()?0:Cells(owner)+3));
        return {std::move(owner),std::move(context),std::move(value)};
    }
    // A Tail is selected as one object, but its lines enter and leave separately.
    template<class Height>
    static View Fit(int count,int room,int& scroll,int focus,Height height,const View* retained=nullptr){
        room=std::max(1,room);
        if(count<=0){scroll=0;return {};}
        int skip=0;
        if(retained&&focus>=retained->First&&focus<retained->Last&&focus<count){
            scroll=retained->First;skip=std::clamp(retained->Skip,0,height(scroll)-1);
        }else if(focus<0){
            int used=0;scroll=count;
            while(scroll>0&&used<room)used+=height(--scroll);
            skip=std::max(0,used-room);
        }else{
            focus=std::min(focus,count-1);scroll=std::clamp(scroll,0,focus);
            int used=0;
            for(int i=scroll;i<=focus;++i)used+=height(i);
            while(scroll<focus&&used-height(scroll)>=room)used-=height(scroll++);
            skip=scroll==focus?0:std::max(0,used-room);
        }
        View view{scroll,scroll,0,skip};
        int used=-skip;
        while(view.Last<count&&used<room)used+=height(view.Last++);
        view.Rows=std::min(room,used);
        if(retained&&focus>=view.Last&&focus<count)return Fit(count,room,scroll,focus,height);
        return view;
    }
    static void Frame(Canvas& c,int y,int bottom,int left,int right,int ink){
        c.PutSlot(y,left,"╭"+Canvas::Repeat("─",right-left-1)+"╮",ink);
        for(int r=y+1;r<bottom;++r){c.PutSlot(r,left,"│",ink);c.PutSlot(r,right,"│",ink);}
        c.PutSlot(bottom,left,"╰"+Canvas::Repeat("─",right-left-1)+"╯",ink);
    }
    static void Inset(Canvas& c,int y,int x,int width,int border){
        Frame(c,y,y+2,x,x+width-1,border);
    }
    static void Button(Canvas& c,int y,int x,int width,std::string_view label,bool active,int ink,bool highlightLabel=true){
        Inset(c,y,x,width,active?Palette::Focus:Palette::PrimaryBorder);
        const auto shown=Clip(label,width-2);
        c.PutBold(y+1,x+(width-Cells(shown))/2,shown,active&&highlightLabel?Palette::Focus:ink);
    }
    // The composer and the received Facet share the same object anatomy.
    static void FacetLine(Canvas& c,int y,int left,int right,std::string_view name,bool added,bool own,bool selected,std::string_view type="Scale"){
        const int typeX=right-1-Cells(type);
        c.PutBold(y,left+2,added?"✓":"+",selected?Palette::Focus:own?Palette::PrimaryInactive:Palette::Primary);
        c.PutBold(y,left+4,Clip(name,typeX-left-5),selected?Palette::Focus:own?Palette::SecondaryInactive:Palette::Secondary);
        c.PutSlot(y,typeX,type,selected?Palette::Focus:own?Palette::SecondaryInactive:Palette::Secondary);
    }
    static void Tail(Canvas& c,int y,int left,int right,int top,int bottom,const Entry& item,bool selected){
        const int x=left+2,end=right-1;
        const int prose=selected?Palette::Focus:item.Own?Palette::SecondaryInactive:Palette::Secondary;
        const int primary=item.Own?Palette::PrimaryInactive:Palette::Primary;
        const int heading=selected?Palette::Focus:primary;
        if(y>=top&&y<=bottom){
            const auto value=Clip(item.Value,std::max(0,end-x-12));
            const int valueX=end-Cells(value);
            const int headerEnd=value.empty()?end:valueX-1;
            const auto& first=item.Recipient.empty()?item.Source:item.Sender;
            const auto& last=item.Recipient.empty()?item.Sender:item.Recipient;
            int nameX=x;
            if(!first.empty()){
                const auto label=Clip(first,std::min(16,std::max(1,headerEnd-x-8)));
                c.PutBold(y,x,label,heading);
                const int arrow=x+Cells(label)+1;
                c.PutBold(y,arrow,"→",prose);
                nameX=arrow+2;
            }
            const auto name=Clip(last,headerEnd-nameX-1);
            c.PutBold(y,nameX,name,heading);
            if(nameX<headerEnd)c.PutBold(y,nameX+Cells(name),":",prose);
            if(!value.empty())c.PutBold(y,valueX,value,heading);
        }
        if(item.Type.empty()){
            if(y+1>=top&&y+1<=bottom)c.PutSlot(y+1,x,Clip(item.Body.empty()?"…":item.Body,end-x),prose);
        }else{
            const int l=left+1,r=right-1;
            const int ink=selected?Palette::Focus:Palette::SecondaryBorder;
            if(y+1>=top&&y+1<=bottom)c.PutSlot(y+1,l,"╭"+Canvas::Repeat("─",r-l-1)+"╮",ink);
            if(y+2>=top&&y+2<=bottom){
                c.PutSlot(y+2,l,"│",ink);c.PutSlot(y+2,r,"│",ink);
                FacetLine(c,y+2,l,r,item.Body,item.Added,item.Own,selected,item.Type);
            }
            if(y+3>=top&&y+3<=bottom)c.PutSlot(y+3,l,"╰"+Canvas::Repeat("─",r-l-1)+"╯",ink);
        }
    }
};
} // namespace Mowsie
