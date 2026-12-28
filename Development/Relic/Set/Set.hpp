#pragma once
#include <algorithm>
#include <atomic>
#include <cstddef>
#include <exception>
#include <mutex>
#include <thread>
#include <vector>
namespace Relic {
// Caller owns geometry. Independent tasks may overlap; Run joins before
// resize or mutation. Shards have no affinity to network suppliers.
template<class Machine> class Set {
public:
    void Resize(std::size_t capacity) {
        capacity=std::max<std::size_t>(1,capacity);
        if(capacity!=Shards.size()) {Shards.resize(capacity);Cursor%=capacity;}
    }
    std::size_t Capacity() const {return Shards.size();}
    Machine& Next() {
        auto& shard=Shards[Cursor];Cursor=(Cursor+1)%Shards.size();return shard;
    }
    template<class Work> void Run(std::size_t count,Work work) {
        const auto lanes=std::min(count,Capacity());
        if(!lanes)return;
        if(lanes==1){for(std::size_t i=0;i<count;++i)work(Next(),i);return;}
        std::atomic_size_t next{0};
        std::atomic_bool failed{false};
        std::mutex guard;
        std::exception_ptr error;
        auto run=[&](std::size_t lane){
            try {
                while(!failed.load(std::memory_order_relaxed)){
                    const auto i=next.fetch_add(1,std::memory_order_relaxed);
                    if(i>=count)break;
                    work(Shards[lane],i);
                }
            }catch(...){
                std::lock_guard lock(guard);
                if(!error)error=std::current_exception();
                failed.store(true,std::memory_order_relaxed);
            }
        };
        std::vector<std::jthread> workers;workers.reserve(lanes-1);
        for(std::size_t lane=1;lane<lanes;++lane)workers.emplace_back(run,lane);
        run(0);
        workers.clear(); // join all workers even on a failed task
        if(error)std::rethrow_exception(error);
    }
private:
    std::vector<Machine> Shards=std::vector<Machine>(1);
    std::size_t Cursor=0;
};
}
