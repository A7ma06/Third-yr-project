#pragma once
#include "window.hpp"

namespace tree {
// CPU only. Roll back two levels at a time to make both loops contiguous.
// All inputs are checked by the calling code. Contract setup is shared.
template<class Real>
struct Fast {
    Real pu, pd, even_factor[W+1], odd_factor[W+1];

    explicit Fast(const Contract& a) : pu(a.pu), pd(a.pd) {
        for (int i = 0; i <= W; ++i) {
            even_factor[i] = std::pow(a.u, 2*i - 96);
            odd_factor[i]  = std::pow(a.u, 2*i - 97);
        }
    }

    Real price(Real spot) const {
        alignas(64) Real even[W+1], odd[W+1], ex_even[W+1], ex_odd[W+1];
        for (int i = 0; i <= W; ++i) {
            ex_even[i] = std::max(Real(100) - spot*even_factor[i], Real(0));
            ex_odd[i]  = std::max(Real(100) - spot*odd_factor[i], Real(0));
            even[i] = ex_even[i];
        }
        odd[0] = ex_odd[0]; // low edge at -97, even[96] is the high edge at +96
        for (int pair = 0; pair < N/2; ++pair) {
            for (int i = 0; i < W; ++i)
                odd[i+1] = std::max(pd*even[i] + pu*even[i+1], ex_odd[i+1]);
            for (int i = 0; i < W; ++i)
                even[i] = std::max(pd*odd[i] + pu*odd[i+1], ex_even[i]);
        }
        return even[root];
    }
};
} // namespace tree
