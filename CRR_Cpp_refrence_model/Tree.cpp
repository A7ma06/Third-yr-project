#include <iostream>
#include <vector>
#include <cmath>
#include <algorithm>
#include <iomanip>
#include <chrono>
#include <fstream>

double price(double S, double K, double sigma, double r, double T, int N) {

double dt = T/N;
double u = std::exp(sigma * std::sqrt(dt));
double d = 1/u;
double p = (std::exp(r * dt) - d) / (u - d);
double disc = std::exp(-r * dt);
double pu = p * disc;
double pd = (1 - p) * disc;

std::vector<double> V(N+1);
for (int j = 0; j <= N; j++) {
    double ST = S * std::pow(u, j) * std::pow(d, (N - j));
    V[j] = std::max(0.0, K - ST);
}

for (int i = N-1 ; i >= 0; i--) {
    for (int j = 0; j <= i; j++) {

        double ST = S * std::pow(u, j) * std::pow(d, (i - j));
        double hold = pu * V[j + 1] + pd * V[j];
        double exercise = std::max<double>(0.0, K - ST);
        V[j] = std::max<double>(hold, exercise);
            }
            }
            return V[0];
}   
int main() {
    std::ofstream out("crr_sweep.csv");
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




