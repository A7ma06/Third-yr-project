# Build and run Window96

[Overview](../README.md) · [Architecture](../docs/architecture.md) · [Results](../RESULTS.md)

From the repository root, use a C++20 compiler to run the [five example prices](main.cpp). Keep the directory layout intact so the accuracy test can find the [QuantLib reference grid](../CRR_Cpp_refrence_model/Data/refs.csv).

### Windows

PowerShell 7 and MSYS2 UCRT64 GCC were used for the recorded runs.

~~~powershell
cd Window96
./run.ps1
./run.ps1 -Check
./run.ps1 -Benchmark
~~~

The first command after changing directory builds and runs the example. The other two rebuild the accuracy and performance tests and replace their local result files. The Windows benchmark pins its thread to logical processor 4. Select an available processor in [benchmark.cpp](benchmark.cpp) if the program exits with code 2.

### Linux

~~~bash
cd Window96
mkdir -p build
g++ -std=c++20 -O3 -march=native main.cpp -o build/price
./build/price
g++ -std=c++20 -O3 -march=native -funroll-loops -flto tests/check.cpp -o build/check
./build/check
g++ -std=c++20 -O3 -march=native -funroll-loops -flto benchmark.cpp -o build/benchmark
./build/benchmark
~~~

### Follow a price through the source

1. [main.cpp](main.cpp) creates one contract and changes the spot price.
2. [window.hpp](window.hpp) prepares the payoffs, evaluates one node with integer arithmetic and rolls the window back to the root.
3. [fast.hpp](fast.hpp) alternates odd and even columns. [batch.hpp](batch.hpp) adds eight independent spots to the inner loop so the compiler can vectorise it.
4. [tests/check.cpp](tests/check.cpp) compares each implementation against a complete double-precision tree.

### Simulate the lane array

From `Window96` in PowerShell, run `./run.ps1 -RTL` with Icarus Verilog and vvp on PATH or in `C:\iverilog\bin`. The [script](run.ps1) generates vectors, compiles [lane.sv](tests/lane.sv) and [test_row.sv](tests/test_row.sv), then compares raw root values.

The testbench supplies control signals and loads the memories. See the [simulator issue](../RESULTS.md#rtl-simulation) before interpreting a pass.
