#include <iostream>
#include <vector>
#include <cmath>
#include <algorithm>
#include <iomanip>
#include <chrono>
#include <fstream>
#include <cstdint>

__extension__ typedef __int128 int128;  // for 128-bit integer type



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
int main() {
std::cout << std::setprecision(10);
for (int F : {16, 24, 28, 32, 40})
std::cout << "F=" << F << "  " << price_fixed(100, 100, 0.2, 0.05, 1.0, 1000, F) << "\n";

  std::cout << std::setprecision(10);
    std::cout << price(100, 100, 0.2, 0.05, 1.0, 1000) << "\n";   // expect 6.089595283
    std::cout << price(90, 100, 0.2, 0.05, 1.0, 3) << "\n";       // expect 11.29003881
    return 0;   // stop here for now, so the sweep doesn't run

     std::ofstream out("data/crr_sweep.csv");
       out << "N,S,sigma,r,T,price,time_us\n";
     out << std::setprecision(12);
     // There is 10 N values, 5 S values, 4 sigma values, 3 r values,
    // and 3 T values.
    // So there are 10*5*4*3*3 = 1800 total combinations.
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
        // Basically a stopwatch to time how long the price function
        //  takes to run.
         auto t0 = std::chrono::steady_clock::now();
         double v = price(S, 100, sigma, r, T, N);                                  // call your function
         auto t1 = std::chrono::steady_clock::now();
         double us = std::chrono::duration<double, std::micro>(t1 - t0).count();
         out << N << "," << S << "," << sigma << "," << r << "," << T << "," << v << "," << us << "\n";                              // N,S,sigma,r,T,price,time_us
     }
      std::cout << "wrote crr_sweep.csv\n"; 
      return 0;
    
}



