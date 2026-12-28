#include "batch.hpp"
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <random>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

using namespace tree;
constexpr int jobs=1000, reps=30;
using Batch = std::array<double,jobs>;

template<class Real>
void run(const Fast<Real>& cpu, const Batch& spots, Batch& out) {
    for (int j=0;j<jobs;++j) out[j]=cpu.price(spots[j]);
}

int main() {
#ifdef _WIN32
    if (!SetThreadAffinityMask(GetCurrentThread(),DWORD_PTR{1} << 4)) return 2;
#endif
    std::ofstream csv("results/timings.csv");
    if (!csv) return 3;
    csv<<"rate,model,rep,us_per_price,checksum\n"<<std::setprecision(15);
    std::mt19937 rng(194);
    Batch spots, out, ref;
    for (double& s:spots) s=80.+40.*rng()/rng.max();
    for (double rate:{.05,0.}) {
        Contract contract(.20,rate,1.);
        Fast<float> fp32(contract);
        Fast<double> fp64(contract);
        run(fp32,spots,out);
        run(fp64,spots,ref);
        for (int i=0;i<jobs;++i)
            if (!(std::abs(out[i]-ref[i])<=.001)) return 4;

        const char* names[]={"float","double","batch8"};
        auto batch8 = [&] {
            for (int j=0;j<jobs;j+=8) eight(fp32,spots.data()+j,out.data()+j);
        };
        batch8();
        for (int i=0;i<jobs;++i)
            if (!(std::abs(out[i]-ref[i])<=.001)) return 5;
        double timings[3][reps];
        for (int r=0;r<reps;++r) {
            for (int i=0;i<3;++i) {
                int method=(r+i)%3;
                auto t0=std::chrono::steady_clock::now();
                if (method==0) run(fp32,spots,out);
                else if (method==1) run(fp64,spots,out);
                else batch8();
                auto t1=std::chrono::steady_clock::now();
                double us=std::chrono::duration<double,std::micro>(t1-t0).count()/jobs;
                timings[method][r]=us;
                csv<<rate<<','<<names[method]<<','<<r<<','<<us<<','
                   <<std::accumulate(out.begin(),out.end(),0.)<<'\n';
            }
        }
        for (int i=0;i<3;++i) {
            auto& times=timings[i];
            std::sort(times,times+reps);
            std::cout<<"r="<<rate<<" "<<names[i]<<" median us/price "
                     <<(times[14]+times[15])/2<<"\n";
        }
    }
}
