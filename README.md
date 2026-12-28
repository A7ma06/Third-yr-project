![American put pricing on FPGA](docs/assets/window96.svg)

[Architecture](docs/architecture.md) · [Build and run](Window96/README.md) · [Results](RESULTS.md) · [C++ model](Window96/window.hpp) · [SystemVerilog](Window96/tests/lane.sv)

**Can an FPGA price more American puts per second than an eight-core CPU at the same error limit?**

The first target is the **Nexys Video**. I’m building one complete pricing engine, then testing how far it scales on the Artix-7. The **Kria KR260** is the proposed next step. With six engines at 200 MHz, it could exceed the measured eight-core C++ throughput on large batches.

## How 96 lanes price one option

The C++ model works backwards through a 500-step binomial tree. At each node it compares the value of exercising the put now with the value of waiting. A **lane** is the hardware that makes that decision for one node.

The full tree reaches 501 nodes across. The FPGA keeps a window of 96 positions around the centre. With the inputs ready, **96 lanes start a whole window in one clock**.

![One pipelined lane finishes 96 updates on clock 101. With 96 lanes, all updates finish on clock 6.](docs/assets/parallel-lanes.svg)

Price A’s first column takes six clocks to finish. While it moves through the pipeline, the engine starts a column for each of five other prices, B through F. On clock 7 it starts A’s next column. Adding engines lets more independent prices run at once.

## What I’m building

1. **Verify one engine.** Replace the testbench controls with a hardware controller and check every result against the fixed-point C++ model.
2. **Run on Nexys Video.** Add payoff generation and UDP, measure one engine, then try two and three if they fit and meet timing.
3. **Scale on KR260.** Try four to six engines in Vivado. The six-engine design below groups them into three pairs. Each pair shares one payoff generator that prepares the next 12 requests while the current 12 run.

[![The C++ host sends spot updates over UDP. Three pairs of engines process up to 36 requests in flight. Queued results return with their request IDs.](docs/assets/engine-pairs.svg)](docs/architecture.md#engine-pairs)

## Could the KR260 beat eight CPU cores?

The Ryzen 7 7435HS sustained **1.93 million prices/s** across 30 batches of 100,000 prices. At 200 MHz, five engines could just clear that rate. Six have an ideal ceiling of **2.40 million prices/s**, about **1.24×** the measured CPU rate. They would need to sustain over **80.52%** of that ceiling to win.

The main constraint is fitting six rows and their payoff generators on the chip. The rows alone could use **92% of the KR260’s DSPs**.

The projected gain is in batch throughput. A single request still needs about 15 µs of computation in this design, before Ethernet and queueing.

**Verified so far** — The fixed-point C++ model passed all 98,124 full-tree comparisons within 0.001. One 96-lane row met 200 MHz after routing on the Artix-7. Complete-engine timing, KR260 fit and board throughput remain unverified.

[CPU timings](RESULTS.md#multicore-cpu-benchmark) · [Accuracy](RESULTS.md#accuracy) · [Vivado results](RESULTS.md#routed-lane-array) · [KR260 calculations](docs/architecture.md#kr260-throughput-model)

---

Ahmed Abdelrehim · UCL Electronic & Electrical Engineering · ELEC0036 · 2026–27 · Dr Robert Killey · [Project notes](docs/project.md)
