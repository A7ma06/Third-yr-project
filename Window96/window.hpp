#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <stdexcept>

namespace tree {
using Word = std::int64_t;
constexpr int N = 500, W = 96, root = 48;
constexpr Word one = Word{1} << 26;
constexpr int centre = 97; // exponent k maps to array index 97+k
using Table = std::array<Word,194>; // k = -97 ... +96
using Row = std::array<Word,W>;

struct Contract {
    double u, pu, pd;
    Word Q, c;
    Table factor;

    Contract(double sigma, double rate, double years) {
        if (!(sigma >= .1 && sigma <= .4 && rate >= 0 && rate <= .1 &&
              years >= .25 && years <= 1)) throw std::invalid_argument("Contract out of range");
        double dt = years / N;
        u = std::exp(sigma * std::sqrt(dt));
        double p = (std::exp(rate * dt) - 1/u) / (u - 1/u);
        double disc = std::exp(-rate * dt);
        pu = disc * p;
        pd = disc * (1 - p);
        Q = std::llround(disc * (p - .5) * (1 << 22));
        c = std::llround((1 - disc) * (1 << 29));
        if (Q < -131072 || Q >= 131072 || c < 0 || c >= 131072)
            throw std::overflow_error("Coefficient needs more than 18 bits");
        for (int k = -97; k <= 96; ++k) {
            // At S >= 80, any factor >= 1.25 gives zero exercise.
            double f = std::min(1.25, std::pow(u,k));
            factor[centre+k] = std::llround(f * one);
        }
    }
};

inline Table make_payoffs(const Contract& a, double spot) {
    if (!(spot >= 80 && spot <= 120)) throw std::invalid_argument("Spot out of range");
    Word S = std::llround(spot * one);
    Table payoff;
    for (int i = 0; i < 194; ++i) {
        Word stock = (S * a.factor[i] + one/2) >> 26;
        payoff[i] = std::max<Word>(100 * one - stock, 0);
    }
    return payoff;
}

// Match lane.sv. Discard four low bits from EACH child before subtracting.
inline Word node(Word down, Word up, Word exercise, const Contract& a) {
    Word sum = up + down;
    Word diff = (up >> 4) - (down >> 4);
    if (diff < -(1<<24) || diff >= (1<<24))
        throw std::overflow_error("Difference needs more than 25 bits");
    Word correction = diff * a.Q - (sum >> 12) * a.c;
    Word hold = (sum + (correction >> 17) + 1) >> 1;
    if (hold < 0 || hold >= (Word{1} << 33))
        throw std::overflow_error("Hold outside unsigned 33 bits");
    return std::max(hold, exercise);
}

inline Word engine_window(const Contract& a, const Table& payoff) {
    Row value, next;
    for (int i = 0; i < W; ++i)
        value[i] = payoff[1 + 2*i]; // expiry is even

    for (int level = N-1; level >= 0; --level) {
        bool odd = level % 2;
        for (int i = 0; i < W; ++i) {
            Word below = (i == 0) ? payoff.front() : value[i-1];
            Word above = (i == W-1) ? payoff.back() : value[i+1];
            Word down = odd ? value[i] : below;
            Word up   = odd ? above : value[i];
            Word exercise = payoff[1 + 2*i + odd];
            next[i] = node(down, up, exercise, a);
        }
        value = next;
    }
    return value[root];
}
} // namespace tree
