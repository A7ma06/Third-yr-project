#include <iostream>
#include <vector>
#include <cmath>
#include <algorithm>
#include <iomanip>
#include <chrono>
#include <fstream>
#include <cstdint>
#include <random>  

__extension__ typedef __int128 int128;


// real number -> fixed point with F fractional bits
int64_t q(double x, int F) {
    return std::llround(x * std::ldexp(1.0, F));    // ldexp(1.0, F) = 2^F
}

// fixed-point multiply: (a*b + half) >> F, in 128 bits so it can't overflow
int64_t mul(int64_t a, int64_t b, int F) {
int128 p = (int128)a * b;
    return (int64_t)((p + ((int128)1 << (F - 1))) >> F);
}


double price_fixed(double S, double K, double sigma, double r, double T, int N, int F) {
    double dt = T/N;
    double u = std::exp(sigma * std::sqrt(dt));
    double d = 1/u;
    double p = (std::exp(r * dt) - d) / (u - d);
    double disc = std::exp(-r * dt);
    double pu = p * disc;
    double pd = (1 - p) * disc;
    double S0 = S * std::pow(d, N);
    double u2 = u * u;


    // ---- convert once to fixed point ----
    int64_t U   = q(u, F);
    int64_t U2  = q(u2, F);
    int64_t PU  = q(pu, F);
    int64_t PD  = q(pd, F);
    int64_t S0q = q(S0, F);
    int64_t Kq  = q(K, F);
    int64_t CAP = q(256.0, F);                  // stock-price cap
    int128 half = (int128)1 << (F - 1);     // for rounding hold

    std::vector<int64_t> ST(N+1), V(N+1);

    // ---- loop 1: last column ----
    ST[0] = S0q;
    V[0]  = std::max<int64_t>(Kq - ST[0], 0);
    for (int j = 1; j <= N; j++) {
        ST[j] = std::min(mul(ST[j-1], U2, F), CAP);          // ST[j-1] times U2, using mul
        V[j]  = std::max<int64_t>(Kq - ST[j], 0);                         // put payoff
    }

    // ---- loop 2: walk back ----
    for (int i = N-1; i >= 0; i--) {
        for (int j = 0; j <= i; j++) {
            ST[j] = std::min(mul(ST[j], U, F), CAP);      // ST[j] times U, using mul
            int128 sum = (int128)PU * V[j+1] + (int128)PD * V[j];
            int64_t hold = (int64_t)((sum + half) >> F);              // round sum back down: add half, shift by F
            int64_t ex   = std::max<int64_t>(Kq - ST[j], 0);              // exercise value
            V[j] = std::max(hold, ex);
        }
    }

    return (double)V[0] / std::ldexp(1.0, F);   // back to a real number
}
double price(double S, double K, double sigma, double r, double T, int N) {
    double dt = T/N;
    double u = std::exp(sigma * std::sqrt(dt));
    double d = 1/u;
    double p = (std::exp(r * dt) - d) / (u - d);
    double disc = std::exp(-r * dt);
    double pu = p * disc;
    double pd = (1 - p) * disc;
    double S0 = S * std::pow(d, N);
    double u2 = u * u;

    std::vector<double> ST(N+1);
    std::vector<double> V(N+1);

ST[0] = S0;
V[0] = std::max(0.0, K - ST[0]);
for (int j = 1; j <= N; j++) {
    ST[j] = ST[j-1] * u2;          // one up-move above the node below
    V[j] = std::max(0.0, K - ST[j]);
}

for (int i = N-1 ; i >= 0; i--) {
    for (int j = 0; j <= i; j++) {

        ST[j] = ST[j] * u;    
        double hold = pu * V[j + 1] + pd * V[j];
        double exercise = std::max<double>(0.0, K - ST[j]);
        V[j] = std::max<double>(hold, exercise);
            }
            }
            return V[0];
}   

void run_f_sweep() {
    std::ofstream out("Data/fixed_sweep.csv");
    out << "N,S,sigma,r,T,F,price_double,price_fixed\n";
    out << std::setprecision(15);

    int Ns[] = {500, 1000};
    double Ss[] = {80, 90, 100, 110, 120};
    double sigmas[] = {0.1, 0.2, 0.3, 0.4};
    double rs[] = {0.0, 0.05, 0.1};
    double Ts[] = {0.25, 0.5, 1.0};

    for (int N : Ns)
    for (double S : Ss)
    for (double sigma : sigmas)
    for (double r : rs)
    for (double T : Ts) {
        double vd = price(S, 100, sigma, r, T, N);                    // price(), once per case
        for (int F = 16; F <= 34; F++) {
            double vf = price_fixed(S, 100, sigma, r, T, N, F);                   // price_fixed() at this F
            out << N << "," << S << "," << sigma << "," << r << "," << T << "," << F << "," << vd << "," << vf << "\n";                // the 8 columns, same order as the header
        }
    }
    std::cout << "wrote Data/fixed_sweep.csv\n";
}
void run_random_check() {
    std::ofstream out("Data/random_check.csv");
    if (!out) { std::cout << "ERROR: can't open Data/random_check.csv\n"; return; }
    out << "case,N,S,sigma,r,T,F,price_double,price_fixed\n";
    out << std::setprecision(15);

    std::mt19937_64 rng(12345);                            // fixed seed = same cases every run
    std::uniform_real_distribution<double> dS(80.0, 120.0), dSigma(0.1, 0.4),
                                           dR(0.0, 0.1), dT(0.25, 1.0);
    const int N = 500;
    const int M = 3000;                                    // number of random cases
    int Fs[] = {24, 25, 26};

    for (int k = 0; k < M; k++) {
        double S = dS(rng), sigma = dSigma(rng), r = dR(rng), T = dT(rng);
        double vd = price(S, 100, sigma, r, T, N);                                // double price for this case
        for (int F : Fs) {
            double vf = price_fixed(S, 100, sigma, r, T, N, F);                            // fixed-point price at this F
            out << k << "," << N << "," << S << "," << sigma << "," << r << "," << T << ","
                << F << "," << vd << "," << vf << "\n";
        }
    }
    std::cout << "wrote Data/random_check.csv\n";
}

void run_n_sweep() {
    // Double model vs N on the 180-case grid, timed (compare with Data/refs.csv in plotsweep.py).
    std::ofstream out("Data/crr_sweep.csv");
    if (!out) { std::cout << "ERROR: can't open Data/crr_sweep.csv\n"; return; }
    out << "N,S,sigma,r,T,price,time_us\n";
    out << std::setprecision(12);
    // 10 N values x 5 S x 4 sigma x 3 r x 3 T = 1800 prices
    int Ns[] = {50, 100, 200, 300, 400, 500, 750, 1000, 1500, 2000};
    double Ss[] = {80, 90, 100, 110, 120};
    double sigmas[] = {0.1, 0.2, 0.3, 0.4};
    double rs[] = {0.0, 0.05, 0.1};
    double Ts[] = {0.25, 0.5, 1.0};
    for (int N : Ns)
    for (double S : Ss)
    for (double sigma : sigmas)
    for (double r : rs)
    for (double T : Ts) {
        // Basically a stopwatch to time how long the price function takes to run.
        auto t0 = std::chrono::steady_clock::now();
        double v = price(S, 100, sigma, r, T, N);
        auto t1 = std::chrono::steady_clock::now();
        double us = std::chrono::duration<double, std::micro>(t1 - t0).count();
        out << N << "," << S << "," << sigma << "," << r << "," << T << "," << v << "," << us << "\n";
    }
    std::cout << "wrote Data/crr_sweep.csv\n";
}

int main() {
    run_n_sweep();        // Data/crr_sweep.csv     -> plotsweep.py
    run_f_sweep();        // Data/fixed_sweep.csv   -> fsweep_plot.py
    run_random_check();   // Data/random_check.csv  -> fsweep_plot.py
    return 0;
}
