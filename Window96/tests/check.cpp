#include "../window.hpp"
#include "../batch.hpp"
#include <fstream>
#include <iostream>
#include <iomanip>
#include <sstream>
#include <random>
using namespace tree;

// Independent full tree. No window, exercise shortcut or integer rounding.
double full_tree(const Contract& a, double s) {
    double row[N+1], payoff[2][N+1];
    for (int k = 0; k <= 2*N; ++k)
        payoff[k%2][k/2] = std::max(100. - s*std::pow(a.u,k-N), 0.);
    std::copy_n(payoff[0],N+1,row);
    for (int step = 1; step <= N; ++step)
        for (int i = 0; i <= N-step; ++i)
            row[i] = std::max(a.pd*row[i]+a.pu*row[i+1],payoff[step%2][i+step/2]);
    return row[0];
}

struct Score {
    int count=0, failed=0, grid_failed=0;
    double worst=0, grid_worst=0;
    void add(double v, double ref, double grid) {
        if (!std::isfinite(v)) throw std::runtime_error("Nonfinite price");
        ++count;
        worst = std::max(worst,std::abs(v-ref));
        failed += std::abs(v-ref) > .001;
        if (grid >= 0) {
            grid_worst = std::max(grid_worst,std::abs(v-grid));
            grid_failed += std::abs(v-grid) > .01;
        }
    }
};

int main() {
    int failures = 0;
    std::cout << "suite,model,count,max_vs_full,failed_0.001,max_vs_QuantLib,failed_0.01\n"
              << std::setprecision(11);
    for (std::string suite : {"grid","stress","random"}) {
        Score scores[4];
        auto test = [&](double s,double vol,double rate,double t,double grid=-1) {
            Contract a(vol,rate,t);
            double ref = full_tree(a,s);
            scores[0].add(double(engine_window(a,make_payoffs(a,s)))/one,ref,grid);
            scores[1].add(Fast<float>(a).price(s),ref,grid);
            scores[2].add(Fast<double>(a).price(s),ref,grid);
            double inputs[8] = {80,85,90,95,100,105,110,120}, outputs[8];
            int slot = scores[3].count % 8;
            inputs[slot] = s;
            eight(Fast<float>(a),inputs,outputs);
            scores[3].add(outputs[slot],ref,grid);
        };
        if (suite == "grid") {
            std::ifstream in("../CRR_Cpp_refrence_model/Data/refs.csv");
            std::string line;
            std::getline(in,line);
            while (std::getline(in,line)) {
                std::replace(line.begin(),line.end(),',',' ');
                std::istringstream row(line);
                double s,v,r,t,g;
                if (!(row>>s>>v>>r>>t>>g)) return 2;
                test(s,v,r,t,g);
            }
            if (scores[0].count != 180) return 3;
        } else if (suite == "stress") {
            for (double vol : {.1,.2,.4})
                for (double rate : {0.,.000001,.05,.1})
                    for (double t : {.25,1.})
                        for (int i=0;i<=80;++i) test(80.+i*.5,vol,rate,t);
        } else {
            std::mt19937_64 gen(20261228);
            std::uniform_real_distribution<double> spot(80,120), vol(.1,.4), rate(0,.1), years(.25,1);
            for (int i=0;i<96000;++i) {
                double s=spot(gen), v=vol(gen), r=rate(gen), t=years(gen);
                test(s,v,r,t);
            }
        }
        int i=0;
        for (auto name : {"integer","float","double","batch8"}) {
            auto b = scores[i++];
            failures += b.failed + b.grid_failed;
            std::cout<<suite<<','<<name<<','<<b.count<<','<<b.worst<<','<<b.failed<<',';
            if (suite=="grid") std::cout<<b.grid_worst<<','<<b.grid_failed;
            else std::cout<<',';
            std::cout<<std::endl;
        }
    }
    return failures != 0;
}
