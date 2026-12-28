# Window96 | Pricing an American put with 96 lanes

The [original model](../CRR_Cpp_refrence_model/Tree.cpp) visits all 125,250 internal nodes of a 500-step tree. This experiment uses a moving window of 96 nodes, giving 48,000 calculation slots. The key question is how much accuracy we lose and whether two engines could beat a single CPU core.

**Start with [the five example prices](main.cpp), then follow one price through [the fixed-point model](window.hpp).** At each node the holder can exercise now or wait. The larger value wins.

```mermaid
flowchart TD
    A["Contract and spot price"] --> B["make_payoffs · 194 values"]
    B --> C["Start with 96 expiry values"]
    C --> D["Select two children per lane"]
    D --> E["node · calculate value of waiting"]
    B --> F["Exercise value for this column"]
    E --> G["Keep the larger value in each lane"]
    F --> G
    G --> H{"At column zero?"}
    H -->|No| D
    H -->|Yes| I["Lane 48 holds the price"]
```

Each column takes six pipeline stages. Six independent jobs A to F share the array so the first job can use its updated values on clock 7.

| Issue clock | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|---|
| Job | A | B | C | D | E | F | A | B |
| Column | 500 | 500 | 500 | 500 | 500 | 500 | 499 | 499 |

| Check | Result | Evidence |
|---|---|---|
| Integer model vs full double | 0 failures in 98,124 cases at 0.001 | [Accuracy](results/accuracy.csv) |
| Single CPU thread, 5% rate | 5.53 µs per price for float, 1.75 µs for batches of eight | [Measurements](results/timings.csv) |
| 96 RTL lanes with simulated control | 120 matching prices, compiler issue pending retest | [Testbench](tests/test_row.sv) and [output](results/rtl.txt) |
| Two engines at 200 MHz | 1.2525 µs per price under ideal utilisation | Projection only |

The hardware work here covers the [lane](tests/lane.sv) and a simulation harness. The full controller, payoff generator and board measurements remain open. The [M1 specification](../docs/M1_freeze.md) is unchanged.

## Read these in order

1. Run the five examples with the commands below. For S = K = 100, volatility 20%, rate 5% and one year, expect raw 408611864, or 6.088791251.
2. Read the 500-step full double reference in tests/check.cpp. The two child values determine what waiting is worth. Exercising a put above strike gives zero now. Waiting can still pay off if the stock falls.
3. Read window.hpp. Trace make_payoffs, node and engine_window in that order. A single loop iteration represents one column. The 96 iterations inside it are the 96 physical lanes. Two C++ arrays keep the previous values intact while each neighbour is read.
4. Read fast.hpp to see how to approach the 5.7 microsecond target. Even and odd columns alternate, so process two columns per loop. The two inner loops have contiguous addresses and no branches for the edges.
5. Read batch.hpp. Add one dimension for eight spots on the same contract. GCC vectorises the inner loop with 32-byte vectors. This code uses no SIMD intrinsics, threads, sorting or early-exercise shortcut. Use the fixed-point implementation to check RTL and the faster float implementations to compete with the FPGA.

## Run from the Window96 folder

Use GCC with C++20. Windows tests here used PowerShell 7 and MSYS2 UCRT64 GCC 16.2.0. Keep the repository layout intact for the [reference grid](../CRR_Cpp_refrence_model/Data/refs.csv).

~~~powershell
g++ -std=c++20 -O3 -march=native main.cpp -o price.exe
./price.exe
./run.ps1 -Check -Benchmark
./run.ps1 -RTL
~~~

The script creates build and updates the selected local results. The optional RTL run needs Icarus and vvp on PATH or under C:\iverilog\bin. The C++ checks and CPU benchmark run independently. Use a quiet machine on mains power to repeat timings. Windows affinity selects logical processor 4 and requires that processor to be available. On Linux compile each .cpp independently with the same options plus -funroll-loops -flto. Run from this directory.

## Define the window precisely

For column t and up-count j, k = 2j - t and stock = S times u^k. With K = 100, N = 500, S = 80 to 120, sigma = 0.10 to 0.40, r = 0 to 0.10 and T = 0.25 to 1 year, use the non-dividend CRR model. Reject unsupported inputs in the host. The benchmark assumes valid spots. The full tree evaluates 125,250 continuation nodes. A fixed-width engine issues 500 x 96 = 48,000 continuation slots plus 96 expiry slots. Near the root some lanes compute values which cannot reach the root. Uniform scheduling keeps the wires and counters simple.

| Target column | Exponent in lane i | Down child | Up child | Missing child |
|---|---|---|---|---|
| Odd | 2i - 95 | i | i+1 | top at +96 |
| Even | 2i - 96 | i-1 | i | bottom at -97 |

Lane numbers run from 0 to 95. On expiry preload the even payoffs. The final even column gives k=0 in lane 48. The wrapper numbers the two guard connections too, so its output is V[49]. Keep 192 local payoffs and two external edge values. Approximate each missing child by its immediate exercise. The +96 guard is zero throughout this domain. The -97 guard may be nonzero. The extra low guard follows from this particular alignment of the 96 even and 96 odd positions. The PDF's short description does not define the edge treatment.

A proposed setup table stores round(2^26 min(1.25,u^k)) once per contract for k from -97 through +96. A factor at least 1.25 always makes S times the factor at least 100. Clipping preserves zero exercise. A fresh 33-bit spot times a 27-bit factor fits a 64-bit C++ integer. Round to F26 once before subtracting from strike. This is a proposed integer payoff builder, independent of the lane's two DSPs. Count its resources separately.

## Match the RTL

Use unsigned 33-bit F26 prices and payoffs. Q and c are signed 18-bit words with 22 and 29 fractional bits respectively. The real continuation equals A + Q times (up - down) - c times A, where A is the average, Q = disc times (p - 0.5) and c = 1 - disc. Preserve the sum for the main term. In the first correction shift each child right four before subtracting. In the second shift their sum right twelve. Both products have 44 fractional bits. Drop 17 bits of the signed difference, add the original sum and one, then shift right once. Check against immediate exercise. C++20 defines the signed right shift used here. The lane uses a 25-bit modular difference. C++ checks that the true shifted difference fits before relying on that equivalence. The earlier band experiment used different scales. Regenerate vectors when changing any of these rules.

| Register stage | Data | Control aligned to the issue clock |
|---|---|---|
| 1 | Select neighbours | parity, two guard values |
| 2 | Sum and difference | Q and c delayed one clock |
| 3 | Two products | job tag follows the data |
| 4 | Subtract corrections | retain unrounded sum |
| 5 | Round, read payoff | first and read address delayed four clocks |
| 6 | Maximum, feed back or emit | result valid and ID delayed five clocks |

Each job returns after six clocks. Schedule A500, B500, C500, D500, E500, F500, A499 and so on down to F0. Each label contains the job and column. A group issues 3,006 columns for six prices. Outputs arrive in bursts of six. Aggregate service time is 501 clocks per price if loading and drain are hidden. Core latency per job is 3,006 clocks counting both first and last edges, about 15.03 microseconds at 200 MHz before setup. An isolated request incurs extra preparation, transport and queue time.

## Evidence and limits

- See results/accuracy.csv. Each implementation passed 180 existing QuantLib grid cases, 1,944 stress cases and 96,000 fresh draws (mt19937_64 seed 20261228). Maximum absolute errors versus full double were 0.00009051 for fixed point and 0.00038460 for eight-wide float. Against the 180 QuantLib prices, maximum errors were 0.00792452 and 0.00792698. Limits are 0.001 and 0.01 respectively. Only the grid has independent QuantLib prices. Tests sample the stated range. The held-out evaluation set was excluded.
- The testbench drives 96 instances of the original lane.sv with 20 groups of six, including the 16 domain corners. It compares every 33-bit root with the integer model. It preloads payoffs, alternates banks and supplies counters and tags from simulation. No overlapping writes, synthesis of the controller or board traffic are tested. The RTL result is a lane-array check. Icarus 12 development build on this PC returned an access violation after emitting the simulation file, including on a trivial design. The emitted file ran under vvp with 120 matches. XSim failed while compiling generated C. Repeat on a clean toolchain before sign-off.
- The existing routed lane_row probe on xc7a200tsbg484-1 uses 192 DSPs, 14,912 LUTs including 3,456 memory LUTs, 19,152 registers and zero BRAM tiles. Setup slack +0.079 ns and hold slack +0.096 ns at 5 ns. The worst path is from wlane_r to a payoff write enable, with 82.1% of its data path delay in routing. Try registering a local one-hot write enable and delaying write data and address to match. Re-route to check.
- See results/timings.csv and results/summary.txt for a single pinned thread on a Ryzen 7 7435HS, 1,000 spots drawn with seed 194, 30 repetitions in rotating order after warm-up, K = 100, sigma = 20%, T = 1. Spot-specific work is timed. Shared contract setup, I/O and checksums are outside timing. These are medians of batch averages. Repeat for other market parameters and batch sizes. They are not individual request latency or a claim of the fastest possible CPU.

## What to build next

1. Agree with Dr Killey how the one-depth window experiment fits the original two-depth and 1/2/4-lane deliverables. Keep the old reference and vectors. Version the new arithmetic, alignment, edge values and job format separately. Use a contract-load operation for Q, c and the factor table, followed by spot updates with a contract version and request ID. Preserve validation, result retention, busy handling and duplicates. Allow several outstanding jobs for throughput.
2. Implement a six-slot controller with one column counter per lockstep group, parity, a slot counter and delayed valid, ID, bank and expiry flags. Simulate consecutive groups, empty slots, reset and output stalls. Use a result FIFO and reserve space before issuing the group. Check at least 1,000 arithmetic vectors and the full-tree regression with cocotb.
3. Build the payoff stream and overlap it with compute. Address each lane's local memory with bank, parity and slot. Fill the inactive bank while the active bank runs. For two engines a shared builder producing one value per clock needs 12 x 194 = 2,328 issue cycles per 3,006-clock group. This leaves 678 cycles for fill and scheduling if the builder sustains that rate. Verify it with counters and add its DSP, RAM and routing costs. The two engines need 384 lane DSPs before this support logic.
4. Route one complete engine and run it on the board first. Then duplicate the engine and check real clock, idle cycles and routing. At 200 MHz, ideal aggregate times are 2.505 and 1.2525 microseconds per price. At the 5% CPU median of 1.75455, two engines need more than 71.39% utilisation at 200 MHz or over 142.78 MHz at full utilisation. At 150 MHz the ideal time is 1.67 microseconds and the margin is small. Loading 194 values serially per engine with no overlap gives 695 cycles per price before any other overhead. That would nearly erase the advantage.
5. Record core throughput, latency, host work and UDP round trips separately. Compare the same spots, accuracy and batch sizes. Send batches and track IDs. Measure the one-price case separately. Keep the original 25.4 microsecond result as history.

Planning targets pending approval are 17 January 2027 for verification, 14 February for board integration and 28 February for benchmarking. No hardware throughput or two-engine timing result is claimed here.
