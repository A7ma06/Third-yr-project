![Window96 · American put pricing on FPGA](docs/assets/window96.svg)

[Architecture](docs/architecture.md) · [Build and run](Window96/README.md) · [Results](RESULTS.md) · [C++ model](Window96/window.hpp) · [SystemVerilog](Window96/tests/lane.sv)

**Window96** prices American put options with a 500-step Cox–Ross–Rubinstein tree. The project explores how much of the tree can be computed in parallel on a Digilent Nexys Video while keeping pricing error within a fixed limit.

An American put can be exercised early. At every node, the engine compares the payoff from exercising now with the discounted value of waiting. It keeps the larger value.

## Architecture

[![C++ prepares 194 payoffs. A row of 96 six-stage lanes works back from expiry to the root in lane 48.](docs/assets/architecture.svg)](docs/architecture.md)

The widest column contains 501 nodes. **96 lanes** follow the centre of the tree and use the immediate payoff for missing children at the edges. Each lane reads its own value and one neighbour, so the array can update a column without a shared row buffer.

A column takes six clocks to pass through the pipeline. The testbench interleaves six independent prices. When the first price returns, its next column can start.

## Measured results

- **1.75 µs per price** on one Ryzen 7 7435HS thread, processing eight spots together. Median of 30 batches of 1,000 prices at a 5% rate. [CPU benchmark](RESULTS.md#cpu-benchmark)
- **0.00009051 maximum absolute error** against the full double-precision tree across 98,124 fixed-point checks. The limit was 0.001. [Accuracy](RESULTS.md#accuracy)
- **200 MHz timing met with 192 DSPs** for the 96-lane array after place and route on the Artix-7 XC7A200T. [Vivado reports](RESULTS.md#routed-lane-array)

**Hardware status** — The testbench currently drives the control signals and loads the payoffs. Board throughput, latency and Ethernet transfers remain unmeasured.

---

Ahmed Abdelrehim · UCL Electronic & Electrical Engineering · ELEC0036 · 2026–27 · Dr Robert Killey · [Project notes](docs/project.md)
