inline Theme ReadPhotons(std::string_view rows){
    std::istringstream input{std::string(rows)};
    Theme result;
    for(auto& p:result.Values){
        char sep;
        if(!(input>>p.Hue>>sep>>p.Shade)||sep!=':'||p.Hue<0||p.Hue>255||p.Shade<0||p.Shade>=ShadeCycle)return {};
    }
    input>>std::ws;
    return input.eof()?result:Theme{};
}
inline std::string WritePhotons(const Theme& theme){
    std::ostringstream out;
    int index=0;
    for(auto p:theme.Values)out<<p.Hue<<':'<<p.Shade<<(++index%5?' ':'\n');
    return out.str();
}
