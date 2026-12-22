// Shared terminal drawing surface. Included in Mowsie namespace by Shared.hpp.
struct Canvas {
    int Width=80,Height=24;
    Config ThemeConfig;
    std::vector<std::string> Lines;
    // Click regions are registered by the same layout that draws each control.
    // Selection IDs already belong to the keyboard navigation system.
    struct Hit {int Left,Top,Right,Bottom,Selection;bool Activate;};
    std::vector<Hit> Hits;
    void Target(int left,int top,int right,int bottom,int selection,bool activate=false) {
        if(left<=right&&top<=bottom&&right>=1&&bottom>=1&&left<=Width&&top<=Height)
            Hits.push_back({std::max(1,left),std::max(1,top),std::min(Width,right),
                            std::min(Height,bottom),selection,activate});
    }

    explicit Canvas(int w,int h,const Config& config):Width(std::max(1,w)),Height(std::max(1,h)),ThemeConfig(config),Lines(static_cast<std::size_t>(Height)) {}
    enum class Tone {Gray,Dim,Primary,Secondary,White,HeaderBorder,PanelBorder};
    std::string Color(Tone tone) const {
        // All ten theme colors use the same continuous shade transformation.
        // Do not impose an additional implicit dim/white mix on fade slots 8/9.
        const std::size_t slot=tone==Tone::Dim?Palette::PrimaryInactive:
            tone==Tone::Gray || tone==Tone::White?Palette::Primary:
            tone==Tone::Primary?Palette::Focus:
            tone==Tone::Secondary?Palette::Secondary:
            tone==Tone::HeaderBorder?Palette::PrimaryBorder:Palette::SecondaryBorder;
        return RgbEscape(ThemeRgb(ThemeConfig.Colors,slot));
    }
    void Put(int row,int col,std::string_view text,Tone tone=Tone::Gray,
             int themeSlot=-1,bool bold=false) {
        if(row<1||row>Height||col<1||col>Width)return;
        std::string safe;
        int remaining=Width-col+1;
        // UTF-8 continuation bytes do not occupy additional terminal columns.
        // Names may contain non-ASCII letters; avoid breaking a codepoint.
        for(std::size_t i=0;i<text.size()&&remaining>0;) {
            unsigned char lead=static_cast<unsigned char>(text[i]);
            std::size_t size=(lead<128?1:(lead>=240?4:(lead>=224?3:2)));
            if(i+size>text.size())break;
            bool valid=true;
            for(std::size_t j=1;j<size;++j)if((static_cast<unsigned char>(text[i+j])&0xc0)!=0x80)valid=false;
            if(!valid)break;
            // Fixed-width presentation treats most printable UTF-8 codepoints as
            // one terminal column. Display of East Asian wide names may differ.
            safe.append(text.substr(i,size));i+=size;--remaining;
        }
        std::string fg=Color(tone);
        if(themeSlot>=0 && themeSlot<10)
            fg=RgbEscape(ThemeRgb(ThemeConfig.Colors,static_cast<std::size_t>(themeSlot)));
        Lines[static_cast<std::size_t>(row-1)]+="\033["+std::to_string(col)+"G"+
            (bold?"\033[1m":"")+fg+safe+"\033[0m";
    }
    void PutSlot(int row,int col,std::string_view text,int slot) {
        Put(row,col,text,Tone::Gray,slot);
    }
    // Bold conveys action/section hierarchy without changing cell geometry.
    void PutBold(int row,int col,std::string_view text,int slot) {
        Put(row,col,text,Tone::Gray,slot,true);
    }
    void PutBold(int row,int col,std::string_view text,Tone tone) {
        Put(row,col,text,tone,-1,true);
    }
    // Color only the glyph at the live editing position. Do not draw a
    // terminal caret, reverse-video cell, or background highlight.
    void PutCursor(int row,int col,std::string_view glyph={},Tone tone=Tone::Primary) {
        if(glyph.empty())glyph="…";
        Put(row,col,glyph,tone);
    }
    // Per-cell truecolor is only needed for the Shell's soft gradient.
    // Each glyph passed here is a single fixed-width terminal character.
    void PutRgb(int row,int col,std::string_view glyph,const std::array<int,3>& rgb) {
        if(row<1||row>Height||col<1||col>Width)return;
        Lines[static_cast<std::size_t>(row-1)]+="\033["+std::to_string(col)+"G"
            +"\033[38;2;"+std::to_string(rgb[0])+";"+std::to_string(rgb[1])+";"+
            std::to_string(rgb[2])+"m"+std::string(glyph)+"\033[0m";
    }
    static int CenterX(int width,int cells=1){return std::max(1,(width-cells+1)/2+1);}
    void Center(int row,std::string_view text,Tone tone=Tone::Gray) {
        // UTF-8 continuation bytes are not display columns: account keys use
        // an ellipsis and Secrets use bullet glyphs, each one terminal cell.
        int cells=0;
        for(unsigned char byte:text)if((byte&0xc0)!=0x80)++cells;
        Put(row,std::max(1,(Width-cells)/2+1),text,tone);
    }
    // btop-style UTF-8 rounded panels. Labels sit ON the border, not in a
    // separate header row. All characters are single terminal columns.
    void Panel(int top,int bottom,std::string_view label,bool selected=false) {
        if(bottom-top<2 || Width<4)return;
        const auto border=selected?Tone::Primary:Tone::HeaderBorder;
        std::string horizontal;
        for(int i=0;i<Width-2;++i)horizontal+="─";
        Put(top,1,"╭"+horizontal+"╮",border);
        Put(bottom,1,"╰"+horizontal+"╯",border);
        for(int row=top+1;row<bottom;++row) {
            Put(row,1,"│",border);
            Put(row,Width,"│",border);
        }
        if(!label.empty()) {
            const int x=std::max(3,(Width-static_cast<int>(label.size()))/2+1);
            Put(top,x-1," "+std::string(label)+" ",selected?Tone::White:Tone::Primary,-1,true);
        }
    }
    void TopNotch(int row,std::string_view label,bool focused,Tone rail,int target){
        const int x=CenterX(Width)-5;
        Notch(row,x,label,focused?Tone::Primary:Tone::Secondary,false,true,rail);
        Put(row+1,x,"╰─────────╯",rail);
        Target(x,row,x+10,row+1,target,true);
    }
    // Wrought-iron/btop-style close-coupled tabs, e.g. ╮→╭ or ╮Scan╭.
    // One terminal cell per Unicode code point in our tab labels. In
    // particular, the UTF-8 arrow is THREE bytes but occupies ONE column.
    // Count code points, never bytes, or the right-edge notch will drift.
    void Notch(int row,int x,std::string_view label,Tone labelTone,bool bottom=false,bool bold=true,Tone rail=Tone::HeaderBorder) {
        const int cells=static_cast<int>(std::count_if(label.begin(),label.end(),
            [](unsigned char ch){return (ch&0xC0)!=0x80;}));
        const int size=cells+2;
        if(x<2||x+size-1>=Width)return;
        Put(row,x,bottom?"╯":"╮",rail);
        Put(row,x+1,label,labelTone,-1,bold);
        Put(row,x+size-1,bottom?"╰":"╭",rail);
    }
    static std::string Repeat(std::string_view glyph,int count) {
        std::string out;
        if(count>0){out.reserve(glyph.size()*static_cast<std::size_t>(count));
            for(int i=0;i<count;++i)out+=glyph;}
        return out;
    }
    // Mirrored waveform across an adaptive Braille surface: graphRows * 4
    // subpixel rows. Each glyph contains two independent time samples.
    // The center stays fixed; each added pair of rows increases resolution.
    static std::string MirroredBraille(int row,int leftHalf,int rightHalf,int graphRows) {
        static constexpr std::array<unsigned,4> left{0x01,0x02,0x04,0x40};
        static constexpr std::array<unsigned,4> right{0x08,0x10,0x20,0x80};
        const auto mirrored=[&](int absolute,int half){
            const int mid=2*graphRows;
            return half>0 && absolute>=mid-half && absolute<mid+half;
        };
        unsigned bits=0;
        for(int y=0;y<4;++y){
            const int absolute=row*4+y;
            if(mirrored(absolute,std::clamp(leftHalf,0,2*graphRows)))bits|=left[static_cast<std::size_t>(y)];
            if(mirrored(absolute,std::clamp(rightHalf,0,2*graphRows)))bits|=right[static_cast<std::size_t>(y)];
        }
        const unsigned cp=0x2800+bits;
        return {static_cast<char>(0xE0|(cp>>12)),
                static_cast<char>(0x80|((cp>>6)&63)),
                static_cast<char>(0x80|(cp&63))};
    }
    // Braille uses a 2x4 subpixel grid in each terminal cell. Starting on
    // the RIGHT column means the leading cell visibly grows right-to-left.
    // Blank graph space is deliberately empty, never a line of fake dots.
    static std::string Braille(int dots) {
        constexpr std::array<unsigned,8> order{0x08,0x10,0x20,0x80,0x01,0x02,0x04,0x40};
        unsigned bits=0;
        for(int i=0;i<std::clamp(dots,0,8);++i)bits|=order[static_cast<std::size_t>(i)];
        const unsigned cp=0x2800+bits;
        return {static_cast<char>(0xE0|(cp>>12)),
                static_cast<char>(0x80|((cp>>6)&63)),
                static_cast<char>(0x80|(cp&63))};
    }
    // One 4x4 bitmap is TWO terminal cells, with eight Braille dots each.
    // Bits are in row-major order, so unfinished assemblies look patchy.
    static std::string Bitmap4x4(std::uint16_t bits) {
        static constexpr std::array<unsigned,4> left{1,2,4,64};
        static constexpr std::array<unsigned,4> right{8,16,32,128};
        std::string out;
        for(int cell=0;cell<2;++cell) {
            unsigned dots=0;
            for(int row=0;row<4;++row) {
                if(bits & (1u<<(row*4+cell*2)))dots|=left[static_cast<std::size_t>(row)];
                if(bits & (1u<<(row*4+cell*2+1)))dots|=right[static_cast<std::size_t>(row)];
            }
            const unsigned cp=0x2800+dots;
            out+=static_cast<char>(0xE0|(cp>>12));
            out+=static_cast<char>(0x80|((cp>>6)&63));
            out+=static_cast<char>(0x80|(cp&63));
        }
        return out;
    }
    // A common helper makes all bars pixel-dense and truecolor. The gradient
    // follows only the illuminated region, not the invisible empty cells.
    void PixelMeter(int row,int left,int width,double fraction,
                    const std::array<int,3>& leading,const std::array<int,3>& trailing) {
        if(width<=0)return;
        const int total=std::clamp(static_cast<int>(std::round(
            std::clamp(fraction,0.0,1.0)*width*8)),0,width*8);
        if(total==0)return;
        const int full=total/8,partial=total%8;
        const int first=width-full-(partial?1:0);
        if(partial)PutRgb(row,left+first,Braille(partial),leading);
        for(int i=0;i<full;++i) {
            const double along=full>1?static_cast<double>(i)/(full-1):0.0;
            PutRgb(row,left+width-full+i,"⣿",MixRgb(leading,trailing,along));
        }
    }
    void Meter(int row,int left,int width,double fraction,Tone tone=Tone::Secondary) {
        (void)tone; // All information meters share the graph color pair.
        PixelMeter(row,left,width,fraction,
            ThemeRgb(ThemeConfig.Colors,Palette::Fade1),
            ThemeRgb(ThemeConfig.Colors,Palette::Fade2));
    }
    // Left-anchored partial cell for EdgeFlowMeter.
    static std::string BrailleFromLeft(int dots) {
        constexpr std::array<unsigned,8> order{0x01,0x02,0x04,0x40,0x08,0x10,0x20,0x80};
        unsigned bits=0;
        for(int i=0;i<std::clamp(dots,0,8);++i)bits|=order[static_cast<std::size_t>(i)];
        const unsigned cp=0x2800+bits;
        return {static_cast<char>(0xE0|(cp>>12)),
                static_cast<char>(0x80|((cp>>6)&63)),
                static_cast<char>(0x80|(cp&63))};
    }
    // All graph surfaces share slots 9 and 10, regardless of page.
    void EdgeFlowMeter(int row,int left,int width,double fraction,bool rightToLeft) {
        if(width<=0)return;
        const int dots=std::clamp(static_cast<int>(std::lround(
            std::clamp(fraction,0.0,1.0)*width*8)),0,width*8);
        const int full=dots/8,partial=dots%8;
        const auto near=ThemeRgb(ThemeConfig.Colors,Palette::Fade1);
        const auto far=ThemeRgb(ThemeConfig.Colors,Palette::Fade2);
        const auto shade=[&](int distance){
            const double t=std::clamp((distance-0.5)/std::max(1.0,width*0.78),0.0,1.0);
            return MixRgb(near,far,t*t*(3.0-2.0*t));
        };
        for(int i=0;i<full;++i){
            PutRgb(row,rightToLeft?left+width-1-i:left+i,"⣿",shade(i));
        }
        if(partial)PutRgb(row,rightToLeft?left+width-1-full:left+full,
                          rightToLeft?Braille(partial):BrailleFromLeft(partial),shade(full));
    }
    // A graph row includes both panel edges and every cell between them.
    int GraphFirst=0,GraphLast=0;
    void GraphRow(int row,std::string_view cells,const std::array<int,3>& rgb){
        if(row<1 || row>Height || Width<3)return;
        PutRgb(row,2,cells,rgb);
        if(!GraphFirst)GraphFirst=row;
        GraphLast=row;
    }
    inline static std::vector<std::string> Previous;
    inline static int PreviousWidth=0;
    static void Reset(){
        Previous.clear();PreviousWidth=0;
        TerminalOutput::Reset();
    }
    bool Show() const {
        if(TerminalOutput::Busy())return false;
        const bool resize=Previous.size()!=Lines.size() || PreviousWidth!=Width;
        std::string frame;
        if(resize){
            Previous.assign(Lines.size(),{});
            PreviousWidth=Width;
            frame="\033[?2026h\033[2J";
        }
        for(std::size_t i=0;i<Lines.size();++i){
            if(Previous[i]==Lines[i])continue;
            if(frame.empty())frame="\033[?2026h";
            const int row=static_cast<int>(i)+1;
            frame+="\033["+std::to_string(row)+";1H";
            if(!resize && (row<GraphFirst || row>GraphLast))frame+="\033[2K";
            frame+=Lines[i];
            Previous[i]=Lines[i];
        }
        if(frame.empty())return true;
        frame+="\033[?2026l";
        return TerminalOutput::Send(std::move(frame));
    }
};
