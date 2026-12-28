#pragma once
#include "fast.hpp"

namespace tree {
// Eight spots share the contract. One contiguous group fits a 256-bit float vector.
inline void eight(const Fast<float>& a, const double* spots, double* out) {
    alignas(64) float even[W+1][8], odd[W+1][8], ex_even[W+1][8], ex_odd[W+1][8];
    for (int i=0; i<=W; ++i)
        for (int j=0; j<8; ++j) {
            float s = float(spots[j]);
            ex_even[i][j] = std::max(100.f - s*a.even_factor[i], 0.f);
            ex_odd[i][j]  = std::max(100.f - s*a.odd_factor[i], 0.f);
            even[i][j] = ex_even[i][j];
        }
    for (int j=0; j<8; ++j) odd[0][j] = ex_odd[0][j];
    for (int pair=0; pair<N/2; ++pair) {
        for (int i=0; i<W; ++i)
            for (int j=0; j<8; ++j)
                odd[i+1][j] = std::max(a.pd*even[i][j] + a.pu*even[i+1][j], ex_odd[i+1][j]);
        for (int i=0; i<W; ++i)
            for (int j=0; j<8; ++j)
                even[i][j] = std::max(a.pd*odd[i][j] + a.pu*odd[i+1][j], ex_even[i][j]);
    }
    for (int j=0; j<8; ++j) out[j] = even[root][j];
}
}
