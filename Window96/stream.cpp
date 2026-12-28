#include "batch.hpp"
#include <windows.h>
#include <immintrin.h>
#include <string_view>
#include <atomic>
#include <thread>
#include <chrono>
#include <iostream>
#include <fstream>
#include <iomanip>
#include <numeric>
#include <random>
using namespace std;
using namespace tree;
using Timer = chrono::steady_clock;
using Mask = DWORD_PTR;

// First use one logical processor per physical core. Only then use SMT siblings.
vector<Mask> topology() {
    DWORD bytes=0;
    GetLogicalProcessorInformation(nullptr,&bytes);
    vector<SYSTEM_LOGICAL_PROCESSOR_INFORMATION> rows(bytes/sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION));
    Mask allowed, system;
    if (!GetProcessAffinityMask(GetCurrentProcess(),&allowed,&system) ||
        !GetLogicalProcessorInformation(rows.data(),&bytes)) throw runtime_error("CPU topology");
    vector<Mask> first, extra;
    for (auto& r:rows) if (r.Relationship==RelationProcessorCore) {
        Mask m=r.ProcessorMask & allowed;
        if (!m) continue;
        cout<<"Core mask 0x"<<hex<<m<<dec<<'\n';
        first.push_back(m & -m);
        m &= m-1;
        while (m) { extra.push_back(m & -m); m &= m-1; }
    }
    cout<<first.size()<<" physical cores, "<<first.size()+extra.size()<<" logical CPUs\n";
    first.insert(first.end(),extra.begin(),extra.end());
    return first;
}
void pin(Mask m) {
    if (!SetThreadAffinityMask(GetCurrentThread(),m)) throw runtime_error("Affinity failed");
}
double median(vector<double> v) {
    sort(v.begin(),v.end());
    return (v[(v.size()-1)/2]+v[v.size()/2])/2;
}
constexpr int count_spots=100000;
using Prices=array<double,count_spots>;
const Contract contract(.2,.05,1.);
const Fast<float> engine(contract);
alignas(64) Prices spot, result, reference_prices;
ofstream csv_log;

void check(int i) {
    if (!(abs(result[i]-reference_prices[i])<=.001)) throw runtime_error("Incorrect price");
}
void single() {
    vector<double> times;
    for(int i=0;i<count_spots;++i) {
        result[i]=engine.price(spot[i]);
        check(i);
    }
    for(int i=0;i<count_spots;++i) {
        auto start=Timer::now();
        result[i]=engine.price(spot[i]);
        auto end=Timer::now();
        check(i);
        times.push_back(chrono::duration<double,micro>(end-start).count());
        csv_log<<"single,1,1,"<<i<<','<<times.back()<<','<<result[i]<<'\n';
    }
    cout<<"single median us "<<median(times)<<'\n';
}
void test(int n, int workers, bool simd, const vector<Mask>& masks, int first_rep=0, int reps=30) {
    // Keep workers hot. Each signals completion on a separate cache line.
    struct alignas(64) Flag { atomic<int> value{0}; };
    Flag go, done[16];
    constexpr int warm=8;
    auto run=[&](int id){
        if(simd) {
            // One task per complete group of eight. Price a short tail separately.
            for(int g=id;g<n/8;g+=workers)
                eight(engine,spot.data()+8*g,result.data()+8*g);
            for(int i=n/8*8;i<n;++i) if ((n/8+i%8)%workers==id) result[i]=engine.price(spot[i]);
        } else {
            for(int i=n*id/workers;i<n*(id+1)/workers;++i) result[i]=engine.price(spot[i]);
        }
    };
    vector<thread> pool;
    for(int id=1;id<workers;++id) pool.emplace_back([&,id]{
        pin(masks[id]);
        for(int r=-warm;r<reps;++r){
            const int seq=r+warm+1;
            while(go.value.load(memory_order_acquire)<seq) _mm_pause();
            run(id);
            done[id].value.store(seq,memory_order_release);
        }
    });
    vector<double> times;
    for(int r=-warm;r<reps;++r){
        fill_n(result.begin(),n,-1.);
        auto t0=Timer::now();
        const int seq=r+warm+1;
        if(workers>1) go.value.store(seq,memory_order_release);
        run(0);
        for(int id=1;id<workers;++id)
            while(done[id].value.load(memory_order_acquire)<seq) _mm_pause();
        auto t1=Timer::now();
        for(int i=0;i<n;++i) check(i);
        if(r<0) continue;
        times.push_back(chrono::duration<double,micro>(t1-t0).count());
        csv_log<<(simd?"batch8":"individual")<<','<<workers<<','<<n<<','<<(first_rep+r)<<','<<times.back()
            <<','<<accumulate(result.begin(),result.begin()+n,0.)<<'\n';
    }
    for(auto& t:pool) t.join();
    double us=median(times);
    cout<<workers<<" threads, "<<n<<" spots "<<(simd?"batch8":"individual")<<": "<<us<<" us/batch, "<<us/n<<" us/price, "<<n*1e6/us<<" prices/s\n";
}
int main(int argc, char** argv){
    const bool mixed=argc==2 && string_view(argv[1])=="--mixed";
    if(argc>1 && !mixed) {
        cerr<<"Usage: stream [--mixed]\n";
        return 2;
    }
    csv_log.open(mixed ? "mixed.csv" : "stream.csv");
    if(!csv_log) return 1;
    csv_log<<"method,threads,spots,rep,batch_us,checksum\n"<<setprecision(15);
    auto masks=topology();
    pin(masks.at(0));
    mt19937 rng(194);
    Fast<double> baseline(contract);
    for(int i=0;i<count_spots;++i){
        spot[i]=80.+40.*rng()/rng.max();
        reference_prices[i]=baseline.price(spot[i]);
    }

    vector<int> counts;
    for(int w:{1,2,4,8,16}) if(w<=int(masks.size())) counts.push_back(w);

    // Default reproduces the original CSV. Mixed mode rotates the starting
    // worker count. Five blocks of six give 30 timed batches per count.
    if(!mixed) {
        for(int w:counts) test(count_spots,w,true,masks);
    } else {
        for(int block=0;block<5;++block) {
            for(int w:counts) test(count_spots,w,true,masks,6*block,6);
            rotate(counts.begin(),counts.begin()+1,counts.end());
        }
    }
}
