# Window96 architecture

[Overview](../README.md) · [Build](../Window96/README.md) · [Results](../RESULTS.md)

![Pricing array and the six register stages in one lane](assets/architecture.svg)

## From a spot update to a price

The host sets the strike, volatility, rate and time to expiry once for a contract. A new spot price changes the exercise payoffs. In the current experiment [C++](../Window96/window.hpp) generates them and the [testbench](../Window96/tests/test_row.sv) loads them into the lanes. On-chip payoff generation and the host link are future work.

1. **At expiry**, load the 96 even-column exercise values.
2. **At each earlier column**, select two children per lane, calculate the discounted value of waiting and compare it with immediate exercise.
3. **At column zero**, read lane 48. The testbench calls this wire `v[49]` because `v[0]` carries the lower boundary value.

### Why 194 payoffs are enough

A path with $j$ up moves after $t$ steps has stock price $S_0u^{2j-t}$. Many nodes share the same exponent. The [payoff table](../Window96/window.hpp) stores one exercise value per exponent, $E(k)=\max(K-S_0u^k,0)$.

| Column being computed | Exponent in lane i | Down child | Up child |
|---|---|---|---|
| Odd | 2i − 95 | i | i + 1 |
| Even | 2i − 96 | i − 1 | i |

The 96 even and 96 odd positions span exponents −96 through +95. Two guard values at −97 and +96 supply missing children. Using immediate exercise at a guard approximates the continuation beyond the window. A zero exercise value inside the window can still have positive continuation value.

The root stays in the middle. Close to it, the array still evaluates 96 positions, although only a subset can affect the answer. This regular layout avoids changing the wiring as the tree narrows.

## One lane

Let $p$ be the risk-neutral up probability, $d=e^{-r\Delta t}$ the discount factor, $A=(V_u+V_d)/2$, $Q=d(p-1/2)$ and $c=1-d$. The continuation value can be written as

$$
d\big[pV_u+(1-p)V_d\big] = A + Q(V_u-V_d) - cA.
$$

The [RTL](../Window96/tests/lane.sv) keeps the leading sum at full precision and uses narrower operands for the two correction products. This rearrangement is exact in real arithmetic. Truncation and rounding introduce error in the implementation.

| Stage | Operation |
|---|---|
| 1 | Select the current lane and the neighbour indicated by column parity. |
| 2 | Add the child values. Drop four low bits from each child before subtracting. |
| 3 | Multiply the difference by Q and the shifted sum by c in parallel. |
| 4 | Subtract the correction products and carry the original sum forward. |
| 5 | Align and round the continuation value. Read the local exercise payoff. |
| 6 | Register the larger value and feed it back to the row. |

Prices are unsigned 33-bit words with 26 fractional bits. Q and c are signed 18-bit coefficients with 22 and 29 fractional bits respectively. The following code reflects the shifts in [the integer model](../Window96/window.hpp).

~~~cpp
Word sum = up + down;
Word diff = (up >> 4) - (down >> 4);
Word correction = diff * a.Q - (sum >> 12) * a.c;
Word hold = (sum + (correction >> 17) + 1) >> 1;
return std::max(hold, exercise);
~~~

## Six jobs in flight

Each letter is a separate spot update. All lanes work on the same job at each issue clock. The next five jobs occupy the pipeline while the first job waits for feedback.

| Issue clock | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|---|
| Job | A | B | C | D | E | F | A | B |
| Column | 500 | 500 | 500 | 500 | 500 | 500 | 499 | 499 |

The testbench delays Q and c by one clock and the expiry flag and payoff read address by four. The result appears at stage six. Each lane's distributed memory uses a bank bit, a parity bit and a three-bit job index. The testbench loads one group of six at a time. It alternates banks between groups without overlapping writes and computation.

## Integration work

A hardware controller must track the six slots, column, bank and job IDs. It must also handle incomplete groups, stalls and reset. The next step is to check back-to-back groups while filling the inactive payoff bank, then route the complete engine and measure board latency and sustained throughput separately.

## What crosses the interface

Today [vectors.cpp](../Window96/tests/vectors.cpp) writes a text file for simulation. Each case contains Q, c, the expected root and 194 exercise payoffs in hexadecimal. The [testbench](../Window96/tests/test_row.sv) uses the expected root only for comparison. C++ has no UDP sender yet.

The proposed one-contract interface would load Q, c and 194 reusable stock factors once. Each update would send a request ID and a fixed-point spot. The FPGA would generate 194 payoffs locally and return the ID and raw root. C++ divides the root by 2²⁶. Packet layout, byte order and batching are still open. The six pipeline slots do not dictate the packet size.

## Engine pairs

![Three proposed pairs of engines, each with a payoff generator, two banks of payoffs and a queue per engine](assets/engine-pairs.svg)

The proposed host loads one contract, then sends spot updates tagged with request IDs. The parser extracts the fields. The input FIFO queues requests as they cross from the Ethernet clock to the pricing clock. The scheduler sends work to an available pair.

Each engine needs six sets of 194 payoffs. A pair therefore needs **2,328 values** for its next 12 requests. A generator producing one value per clock would have 3,006 clocks to write them into the inactive bank, leaving 678 clocks for setup and stalls. Testing the generator and simultaneous reads and writes is part of the build plan.

Each engine has its own result FIFO so simultaneous completions can wait safely. A round-robin arbiter takes turns draining these queues. The transmit FIFO crosses back to the Ethernet clock. The reply includes the request ID so the host can match results even when they arrive out of order.

## KR260 throughput model

Each price needs 501 column starts, including expiry. With six interleaved jobs, an engine can start one column per clock. In the ideal schedule it finishes a group of six prices every 3,006 clocks. At 200 MHz that is about **15.03 µs per request** through the pipeline and **399,202 prices/s per engine** in a continuous stream.

| Engines | Ideal prices/s at 200 MHz | Estimated DSPs for rows | Share of peak needed to beat eight cores |
|---:|---:|---:|---:|
| 3 | 1,197,605 | 576 | Unreachable |
| 4 | 1,596,806 | 768 | Unreachable |
| 5 | 1,996,008 | 960 | 96.62% |
| 6 | 2,395,210 | 1,152 | 80.52% |

Peak rate equals engine count × clock frequency / 501. The crossover uses the [eight-core aggregate of 1,928,577 prices/s](../RESULTS.md#multicore-cpu-benchmark). To beat the higher rate implied by the median CPU batch, six engines need more than 89.24% of peak. Five engines cannot reach that target at 200 MHz.

**Will six fit?** The [KR260](https://www.amd.com/en/products/system-on-modules/kria/k26/kr260-robotics-starter-kit.html) uses the [K26 module with 1,248 DSP slices](https://docs.amd.com/r/en-US/ds987-k26-som/Programmable-Logic). If each row maps to the same 192 DSPs as the [Artix-7 probe](../RESULTS.md#routed-lane-array), six rows would use 92.3% of them. That leaves 96 DSPs for three payoff generators and the rest of the design. The [three-row probe](../RESULTS.md#three-rows-on-artix-7) used 576 DSPs on the Artix-7. The different FPGA family, routing congestion and memory layout all need checking in Vivado.

**How to test it.** Route complete designs with four, five and six engines. Record achieved clock, resources and idle cycles. On hardware, replay the same 30 batches of 100,000 spots, verify prices and count completed request IDs. Compare aggregate rates over the same workload. Report core timing, host-to-host throughput and single-request round-trip latency separately. The projection assumes full banks, continuous work and no network stalls.
