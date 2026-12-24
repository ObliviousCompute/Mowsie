// Palette wheel, theme and 80-step shade cycle for all Interface pages.
// Included by Shared.hpp inside namespace Mowsie.
// Every byte indexes an ordered HSV hue wheel. Cyclic, smooth, predictable.
inline std::array<int,3> HueRgb(int index) {
    const double hue=static_cast<double>((index%256+256)%256)/256.0*6.0;
    const double chroma=0.88*0.69;
    const double x=chroma*(1.0-std::abs(std::fmod(hue,2.0)-1.0));
    const double m=0.88-chroma;
    double r=0,g=0,b=0;
    if(hue<1){r=chroma;g=x;}
    else if(hue<2){r=x;g=chroma;}
    else if(hue<3){g=chroma;b=x;}
    else if(hue<4){g=x;b=chroma;}
    else if(hue<5){r=x;b=chroma;}
    else{r=chroma;b=x;}
    return {static_cast<int>(std::round((r+m)*255)),
            static_cast<int>(std::round((g+m)*255)),
            static_cast<int>(std::round((b+m)*255))};
}
inline std::string RgbEscape(const std::array<int,3>& rgb,bool background=false){
    return (background?"\033[48;2;":"\033[38;2;")+std::to_string(rgb[0])+";"+std::to_string(rgb[1])+";"+std::to_string(rgb[2])+"m";
}
inline std::array<int,3> MixRgb(const std::array<int,3>& a,const std::array<int,3>& b,double t){
    t=std::clamp(t,0.0,1.0);
    std::array<int,3> result{};
    for(int i=0;i<3;++i)result[static_cast<std::size_t>(i)]=static_cast<int>(std::round(
        a[static_cast<std::size_t>(i)]*(1.0-t)+b[static_cast<std::size_t>(i)]*t));
    return result;
}

// One semantic vocabulary for the global palette.
// Visible colors 1..10 correspond to these zero-based slot indexes exactly.
// A focused FRAME paints its rail in Focus; focused elements paint themselves.
namespace Palette {
constexpr int Primary=0, Secondary=1,
              PrimaryInactive=2, SecondaryInactive=3,
              PrimaryBorder=4, SecondaryBorder=5,
              Warning=6, Fade1=7, Fade2=8, Focus=9;
}
struct Photon {int Hue,Shade;};
struct Theme {
    std::array<Photon,10> Values{{{254,40},{213,47},{248,71},{203,68},{248,48},
                                  {216,69},{232,0},{250,2},{208,42},{130,44}}};
};
constexpr int ShadeQuarter=20;
constexpr int ShadeCycle=4*ShadeQuarter;
inline std::array<int,3> ThemeRgb(const Theme& theme,std::size_t slot){
    const auto base=HueRgb(theme.Values[slot].Hue);
    const auto white=MixRgb(base,{250,250,250},0.85); // neon tube, hue remains legible
    const auto dark=MixRgb({10,10,13},base,0.12);     // near-black tinted hue
    const int phase=(theme.Values[slot].Shade%ShadeCycle+ShadeCycle)%ShadeCycle;
    if(phase<ShadeQuarter)
        return MixRgb(base,white,static_cast<double>(phase)/ShadeQuarter);
    if(phase<2*ShadeQuarter)
        return MixRgb(white,base,static_cast<double>(phase-ShadeQuarter)/ShadeQuarter);
    if(phase<3*ShadeQuarter)
        return MixRgb(base,dark,static_cast<double>(phase-2*ShadeQuarter)/ShadeQuarter);
    return MixRgb(dark,base,static_cast<double>(phase-3*ShadeQuarter)/ShadeQuarter);
}
