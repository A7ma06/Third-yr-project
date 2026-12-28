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

### Multicore benchmark

From `Window96` in PowerShell on Windows with MSYS2 UCRT64 GCC, run each mode separately. The files stay in `build` so the [published timings](results/cpu-scaling.csv) are preserved.

~~~powershell
New-Item -ItemType Directory -Force build | Out-Null
g++ -O3 -march=native -funroll-loops -flto -std=c++20 -pthread stream.cpp -o build/stream.exe
Set-Location build
./stream.exe
./stream.exe --mixed
Set-Location ..
~~~

[stream.cpp](stream.cpp) tests 1, 2, 4, 8 and 16 workers where available. The default writes `stream.csv` in ascending worker order. The second run writes `mixed.csv` and rotates the starting count over five blocks of six timed batches. Each block warms each count for eight batches. For the comparison, use mains power, close Vivado after any active run finishes and avoid other heavy workloads.

Group the CSV by `threads`. For each group compute `1e6 * sum(spots) / sum(batch_us)` for prices per second. In mixed mode each console line summarises a single block.

### Vivado probes

From the repository root in a Vivado command prompt, run these commands in separate batch processes. Each uses the same [lane](tests/lane.sv) as the simulation.

~~~text
cd rtl_probe
vivado -mode batch -source lane.tcl -tclargs 96
vivado -mode batch -source engines.tcl
~~~

The [single row](../rtl_probe/lane.tcl) and [three rows](../rtl_probe/engines.tcl) write to `reports/lane_96` and `reports/engines_3`. The latter adds a register on the memory write path. Both are out-of-context probes of the Nexys Video part.
