# Window96 results

[Overview](README.md) · [Architecture](docs/architecture.md) · [Reproduce the tests](Window96/README.md)

Recorded on 28 December 2026. The CPU results measure elapsed time. The FPGA results describe the routed lane array. A complete engine has yet to run on the Nexys Video, so there is no measured FPGA speedup.

## CPU benchmark

The [benchmark](Window96/benchmark.cpp) prices 1,000 spots for a single contract on one pinned thread of a Ryzen 7 7435HS. Each entry is the median of 30 batch times divided by 1,000, in microseconds per price. This measures throughput for a batch. It does not measure the latency of an isolated request.

| C++ model | 5% interest | 0% interest |
|---|---:|---:|
| [One spot, double](Window96/fast.hpp) | 5.58805 | 5.62725 |
| [One spot, float](Window96/fast.hpp) | 5.53070 | 5.59140 |
| [Eight spots together, float](Window96/batch.hpp) | **1.75455** | **1.80320** |

The contract has strike 100, 20% volatility, one year to expiry and 500 steps. All methods use the same generated spots from 80 to 120, seeded with 194. Each run includes spot-specific payoff generation and rollback. Shared contract setup, checksums and file I/O are outside the timed region. The benchmark warms up each method and rotates their order.

Windows · GCC 16.2.0 · `-std=c++20 -O3 -march=native -funroll-loops -flto`

[All 180 timings](Window96/results/timings.csv) · [Recorded medians](Window96/results/summary.txt) · [Compiler vectorisation report](Window96/results/vectorisation.txt)

## Accuracy

The [test program](Window96/tests/check.cpp) compares each implementation with the full 500-step double tree. The 180 grid cases also have [independent QuantLib prices](CRR_Cpp_refrence_model/Data/refs.csv). The other suites test agreement with the full tree only.

| Test set | Cases | Fixed-point maximum error | Eight-spot float maximum error |
|---|---:|---:|---:|
| Grid | 180 | 0.00006257 | 0.00037518 |
| Stress | 1,944 | 0.00006526 | 0.00038460 |
| Seeded random | 96,000 | 0.00009051 | 0.00035786 |

All **98,124** checks for each implementation passed the 0.001 absolute-error threshold. The fixed-point error includes both the window approximation and arithmetic rounding. The double-precision window model uses the same 96 positions without integer quantisation. Its largest observed difference from the full tree was 0.00000641.

Against QuantLib, the largest absolute error was **0.00792452** for fixed point and **0.00792698** for the eight-spot CPU model. Both passed the 0.01 limit on all 180 grid cases.

The tested range was strike 100, spot 80–120, volatility 10–40%, interest 0–10% and maturity 3–12 months, with no dividends. Random draws use seed 20261228. The separate evaluation set was excluded. These maxima describe the sampled cases.

[Accuracy CSV for all four implementations](Window96/results/accuracy.csv) · [QuantLib reference generator](CRR_Cpp_refrence_model/refs.py)

## Routed lane array

Vivado 2026.1 placed and routed the `lane_row` probe out of context on the XC7A200T-SBG484-1. The design contains 96 connected lanes, local payoff memories and a registered wrapper. It excludes the hardware scheduler, payoff generator and network interface.

| Report item | Routed result |
|---|---:|
| Clock constraint | 5.000 ns · 200 MHz |
| Worst setup slack | +0.079 ns |
| Worst hold slack | +0.096 ns |
| DSP48E1 slices | 192 / 740 |
| Slice LUTs | 14,912 / 133,800 |
| Slice registers | 19,152 / 267,600 |
| Block RAM tiles | 0 / 365 |

The critical setup path runs from the write-lane selector to a payoff-memory write enable. Routing accounts for 82.1% of the data-path delay. The internal clock passed the requested constraint. External input and output delays were unspecified in this probe. The 200 MHz figure covers this constraint only.

[Timing, critical path and utilisation excerpts](Window96/results/lane96-vivado.txt) · [Lane RTL](Window96/tests/lane.sv)

## RTL simulation

The [testbench](Window96/tests/test_row.sv) loaded 20 groups of six jobs and compared the 33-bit root with the C++ value. The [recorded run](Window96/results/rtl.txt) reports 120 matches. This is provisional. The local Icarus development build crashed after emitting the simulation file, which ran under vvp. XSim failed while compiling generated C. A clean rerun is needed before sign-off.

The testbench preloads the payoffs and supplies the control signals. The run does not test simultaneous loading, backpressure or a board interface.

## Earlier full-tree experiments

The original implementation used a stock-price update at every node. These results explain the choices of tree depth and word length. The earlier architecture estimates are separate from the measurements above.

- **Tree depth.** On the 180-case grid, 400 steps gave a maximum error of 0.009905 and 500 steps gave 0.007925. Of the depths tested, 500 was the first to meet the 0.009 budget. [Depth sweep](CRR_Cpp_refrence_model/Results/n_sweep_summary.csv)
- **Precision.** With 24 fractional bits, 51 of 3,000 random checks exceeded 0.001. Both 25 and 26 fractional bits passed. The 26-bit format reduced the worst error to 0.000334. [Precision sweep](CRR_Cpp_refrence_model/Results/f_sweep/random_check_summary.csv)
- **Historical design.** The original results log includes the old lane-count estimates, their assumptions and the full-tree reproduction commands. [M1 results log](CRR_Cpp_refrence_model/RESULTS.md)

<details>
<summary>Original depth and precision plots</summary>

![Full-tree depth sweep](CRR_Cpp_refrence_model/Results/n_sweep.png)

![Fractional precision sweep](CRR_Cpp_refrence_model/Results/f_sweep/f_sweep.png)

</details>
