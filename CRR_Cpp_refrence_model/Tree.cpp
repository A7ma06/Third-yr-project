#include <iostream>
#include <vector>
#include <cmath>
#include <algorithm>
#include <iomanip>



int main(){

double S=90, K = 100, sigma = 0.2, r = 0.05, T = 1.0; int N = 3;
double dt = T/N;
double u = std::exp(sigma * std::sqrt(dt));
double d = 1/u;
double p = (std::exp(r * dt) - d) / (u - d);
double disc = std::exp(-r * dt);
double pu = p * disc;
double pd = (1 - p) * disc;

std::cout << std::setprecision(10)
     << u << ' ' << d << ' ' << pu << ' ' << pd << "\n";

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
       // std::cout << "stock " << j << " : " << V[j] << "\n";    
       // std::cout << "ST " << j << " : " << ST << "\n";
       
    }
}
 std::cout <<std::setprecision(10) << "price: " << V[0] << "\n";

return 0;

}





















