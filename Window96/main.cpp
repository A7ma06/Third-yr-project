#include "window.hpp"
#include <iostream>
#include <iomanip>

int main() {
    tree::Contract contract(.20, .05, 1.0);
    for (double spot : {80., 90., 100., 110., 120.}) {
        auto payoff = tree::make_payoffs(contract, spot);
        auto raw = tree::engine_window(contract, payoff);
        std::cout << "S = " << spot << "   raw = " << raw
                  << "   price = " << std::setprecision(10) << double(raw)/tree::one << '\n';
    }
}
