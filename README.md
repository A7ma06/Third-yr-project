![American put pricing on FPGA](docs/assets/window96.svg)

[Architecture](docs/architecture.md) · [Build and run](Window96/README.md) · [Results](RESULTS.md) · [C++ model](Window96/window.hpp) · [SystemVerilog](Window96/tests/lane.sv)

**How many American puts can an FPGA price per second and per joule compared with one CPU core and all eight?**

I’m testing a 500-step binomial model on the **Nexys Video** first. The [fixed-point C++ model](RESULTS.md#accuracy) passed 98,124 comparisons against the full tree within 0.001. Both platforms must meet that limit. The **Kria KR260** is the next target for larger batches.

**Progress** — Three independent 96-lane rows met the 200 MHz internal timing constraint together on the Artix-7. They used 576 of 740 DSPs. The [routed design](RESULTS.md#three-rows-on-artix-7) covers the arithmetic and local memories. Complete engines, board throughput and power still need testing.

## How 96 lanes price one option

The Cox–Ross–Rubinstein model works backwards from expiry. At each node it compares the value of exercising the put now with the value of waiting. A **lane** is the hardware that makes that decision for one node.

The full tree reaches 501 nodes across. The FPGA keeps a window of 96 positions around the centre. With the inputs ready, **96 lanes start a whole window in one clock**.

![One pipelined lane finishes 96 updates on clock 101. With 96 lanes, all updates finish on clock 6.](docs/assets/parallel-lanes.svg)

Price A’s first column takes six clocks to finish. While it moves through the pipeline, the engine starts a column for each of five other prices, B through F. On clock 7 it starts A’s next column. Adding engines lets more independent prices run at once.

## What I’m building

1. **Verify one engine.** Replace the testbench controls with a hardware controller and check every result against the fixed-point C++ model.
2. **Run on Nexys Video.** Add payoff generation and UDP, measure one engine, then check whether two and three complete engines still meet timing.
3. **Scale on KR260.** Try four to six engines in Vivado. The six-engine design below groups them into three pairs. Each pair shares one payoff generator that prepares the next 12 requests while the current 12 run.

[![The C++ host sends spot updates over UDP. Three pairs of engines process up to 36 requests in flight. Queued results return with their request IDs.](docs/assets/engine-pairs.svg)](docs/architecture.md#engine-pairs)

## Could the KR260 beat eight CPU cores?

The Ryzen 7 7435HS processed **0.54 million prices/s on one core** and **1.93 million on eight** across 30 batches of 100,000 updates. These are [measured C++ rates](RESULTS.md#multicore-cpu-benchmark).

At 200 MHz, five engines could just clear the eight-core rate. Six could reach **2.40 million prices/s** in an ideal pipeline, about **1.24×** the eight-core result. To pull ahead, the six engines must fit and sustain over 80.52% of peak. Each request still takes about 15 µs of computation before queueing and Ethernet.

## How I’ll compare energy use

I’ll replay the same spot updates on each system and divide correct prices returned by energy consumed during the run. A lower-throughput design could still deliver more prices per joule. [The measurement plan](docs/project.md#energy-comparison) includes the host and FPGA board. **Power is unmeasured.**

[CPU timings](RESULTS.md#multicore-cpu-benchmark) · [Accuracy](RESULTS.md#accuracy) · [Vivado results](RESULTS.md#three-rows-on-artix-7) · [KR260 calculations](docs/architecture.md#kr260-throughput-model)

---

Ahmed Abdelrehim · UCL Electronic & Electrical Engineering · ELEC0036 · 2026–27 · Dr Robert Killey · [Project notes](docs/project.md)
