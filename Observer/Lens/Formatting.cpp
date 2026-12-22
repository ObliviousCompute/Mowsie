#include "Observer/Interface/Interface.hpp"

namespace Mowsie {


    std::string Interface::ClipCells(std::string_view value,int width){
        if(width<=0)return {};
        std::vector<std::string_view> cells;
        for(std::size_t i=0;i<value.size();){
            const auto b=static_cast<unsigned char>(value[i]);
            const std::size_t n=b<128?1:b>=240?4:b>=224?3:2;
            if(i+n>value.size())break;
            bool valid=true;
            for(std::size_t j=1;j<n;++j)
                if((static_cast<unsigned char>(value[i+j])&0xc0)!=0x80)valid=false;
            if(!valid)break;
            cells.push_back(value.substr(i,n));i+=n;
        }
        if(static_cast<int>(cells.size())<=width)return std::string(value);
        std::string out;
        for(int i=0;i<width-1;++i)out+=cells[static_cast<std::size_t>(i)];
        return out+"…";
    }


    // Amber Mass is an unsigned 4-byte integer. Commas are presentation only.
    std::optional<std::uint32_t> Interface::ParsePortalMass(std::string_view digits){
        if(digits.empty())return std::nullopt;
        std::uint64_t value=0;
        for(const char c:digits){
            if(c<'0'||c>'9')return std::nullopt;
            value=value*10+static_cast<unsigned>(c-'0');
            if(value>std::numeric_limits<std::uint32_t>::max())return std::nullopt;
        }
        if(value==0)return std::nullopt;
        return static_cast<std::uint32_t>(value);
    }


    // Find the rendered cell for a numeric digit. Formatting commas are never
    // represented in the editable cursor, so movement naturally skips them.
    int Interface::GroupedDigitCell(std::string_view grouped,std::size_t digit){
        std::size_t seen=0;
        for(std::size_t i=0;i<grouped.size();++i)if(grouped[i]>='0'&&grouped[i]<='9'){
            if(seen++==digit)return static_cast<int>(i);
        }
        return 0;
    }


    std::string Interface::PortalGroupedMass(std::string_view digits){
        std::string result;
        for(std::size_t i=0;i<digits.size();++i){
            if(i&&((digits.size()-i)%3==0))result+=',';
            result+=digits[i];
        }
        return result;
    }


    std::string Interface::MeterNumber(double value) {
        value=std::isfinite(value)?std::clamp(value,0.0,9999.0):0.0;
        char buf[32];
        for(int precision=2;precision>=0;--precision){
            const auto count=std::snprintf(buf,sizeof(buf),"%.*f",precision,value);
            if(count>0&&count<=4)return std::string(4-count,' ')+buf;
        }
        return "9999";
    }

    std::string Interface::RateText(double bytes) {
        double value=std::isfinite(bytes)?std::max(0.0,bytes):0.0;
        static constexpr std::array<std::string_view,5> units{" B/s","KB/s","MB/s","GB/s","TB/s"};
        std::size_t unit=0;
        while(value>=1024&&unit+1<units.size()){value/=1024.0;++unit;}
        return MeterNumber(value)+" "+std::string(units[unit]);
    }

    std::string Interface::PercentText(double value) {
        return MeterNumber(std::clamp(value,0.0,100.0))+" %";
    }

    std::string Interface::Decimal(std::uint64_t value) {
        return PortalGroupedMass(std::to_string(value));
    }


    // Compact FIELD-ONLY notation: values fit in exactly four columns.
    // Truncation only affects presentation. Stored Mass remains an exact uint64_t.
    std::string Interface::CompactMass(std::uint64_t value) {
        static constexpr std::array<std::string_view,7> suffixes{"","K","M","B","T","Qa","Qi"};
        std::uint64_t unit=1;
        std::size_t exponent=0;
        while(exponent+1<suffixes.size()&&value/unit>=1000) {
            unit*=1000;
            ++exponent;
        }
        const std::uint64_t major=value/unit;
        std::string out=std::to_string(major);
        if(exponent) {
            const auto suffix=suffixes[exponent];
            // A tenths digit is included only if it fits and is nonzero.
            // Integer arithmetic avoids floating-point imprecision and overflow.
            if(out.size()+2+suffix.size()<=4) {
                const auto tenth=(value%unit)/(unit/10);
                if(tenth)out+='.'+std::to_string(tenth);
            }
            out+=suffix;
        }
        return out;
    }


} // namespace Mowsie
