#include "../window.hpp"
#include <iostream>
#include <random>
using namespace tree;

int main() {
    std::mt19937 gen(376);
    auto draw = [&] { return double(gen()) / gen.max(); };
    for (int j=0; j<120; ++j) {
        double spot=80+40*draw(), vol=.1+.3*draw(), rate=.1*draw(), years=.25+.75*draw();
        if (j<16) {
            spot=(j&1)?120:80;
            vol=(j&2)?.4:.1;
            rate=(j&4)?.1:0;
            years=(j&8)?1:.25;
        }
        Contract a(vol,rate,years);
        auto p = make_payoffs(a,spot);
        std::cout << std::hex << (a.Q & 0x3ffff) << ' ' << a.c << ' ' << engine_window(a,p);
        for (auto x:p) std::cout << ' ' << x;
        std::cout << '\n';
    }
}
