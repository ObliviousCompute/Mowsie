#pragma once
#include "Relic/Shell/Prism/Prism.hpp"
#include <deque>
#include <map>
#include <set>

namespace Relic {
// Local, bounded fingerprints for ordinary evidence. Singularity chunks
// have a separate bitmap managed by Focus.
struct Dust {
    struct Entry {bool Valid=false,Projected=false;std::set<Origin> Suppliers;};
    struct Visit {Entry& Object;bool Fresh,Added;}; // New object and new supplier are independent.
    std::size_t Limit=10;
    Prism::Time Last{};
    std::deque<Core::Hash> Order;
    std::map<Core::Hash,Entry> Seen;
    Visit Record(const Core::Hash& fingerprint,const Origin* from=nullptr,std::size_t limit=0) {
        const auto now=Prism::Clock::now();
        if(now-Last>=Prism::Reachability/10){Order.clear();Seen.clear();}
        auto [it,fresh]=Seen.try_emplace(fingerprint);
        if(fresh){
            Order.push_back(fingerprint);
            Trim();
            Last=now;
        }
        auto& suppliers=it->second.Suppliers;
        const bool added=from && suppliers.size()<limit && suppliers.insert(*from).second;
        return {it->second,fresh,added};
    }
    Entry* Find(const Core::Hash& fingerprint) {
        const auto it=Seen.find(fingerprint);
        return it==Seen.end()?nullptr:&it->second;
    }
    void Confirm(const Core::Hash& fingerprint) {
        if(auto* entry=Find(fingerprint))entry->Valid=true;
    }
    void Trim() {
        while(Order.size()>Limit){Seen.erase(Order.front());Order.pop_front();}
    }
};
}
