# CRR reference model: results log

These results fix the numerical design of the FPGA American-put pricer (proposal objectives O1.1–O1.2).
All prices are for an American put with K = 100. The test grid has 180 cases, every combination of
S ∈ {80, 90, 100, 110, 120}, σ ∈ {0.1, 0.2, 0.3, 0.4}, r ∈ {0, 0.05, 0.1}, T ∈ {0.25, 0.5, 1}.

Accuracy targets (from the proposal):
- total error `|V_fixed − V_ref| ≤ 1e-4·K = 0.01`
- fixed-point error `|V_fixed − V_double| ≤ 1e-5·K = 0.001`, so the tree's share is at most 0.009

**Current design point: N = 500, F = 26.**

---

## 1. Tree size N (23 Nov 2026)

**Method.** The double-precision CRR model (`price()` in `Tree.cpp`) was run for
N ∈ {50, 100, 200, 300, 400, 500, 750, 1000, 1500, 2000} on all 180 cases and compared with
independent QuantLib finite-difference prices (`refs.py`, `FdBlackScholesVanillaEngine`).
Each reference was computed on 2000 and 4000 grids. The 4000-grid price is used, and the change between
the two grids is below 1e-5·K in every case (`Data/refs.csv`, column `change_2000_to_4000`).

**Result.** The worst error falls as 1/N. The worst case is the same at every N: S = 100, σ = 0.4, r = 0, T = 1.

| N | worst \|CRR − QuantLib\| | within 0.009? |
|---|---|---|
| 400 | 0.0099 | no |
| 500 | 0.0079 | yes |
| 1000 | 0.0040 | yes |

**Decision.** **N = 500**, the smallest N within the tree budget. N = 1000 was evaluated in software but not
carried forward: it needs F = 30 instead of F = 26 (section 2), about 4× the work per price and 2× the
buffer memory, for an accuracy gain the target does not require. *(Scope change from the proposal's two tree
sizes, to be agreed with the supervisor.)*

**Figure.** `Results/n_sweep.png` · data: `Data/crr_sweep.csv`, `Results/n_sweep_summary.csv`

**Timings.** The first version of this sweep was timed with an unoptimised MSVC debug build. It is now produced by
`run_n_sweep()` in `Tree.cpp` and timed with a single-core `g++ -O2` build (median over the 180 cases).
The accuracy results do not depend on the build.

---

## 2. Fixed-point fraction width F (7 Dec 2026)

**Model.** `price_fixed()` in `Tree.cpp` is the bit-accurate model the RTL must match.
- The laptop computes u, u², pu, pd and S0 = S·dᴺ in double, then quantises each once: `q(x) = round(x·2^F)`.
- Inside the tree everything is integer (`int64_t`, with 128-bit intermediates for products).
- Multiplies round to nearest: `(a·b + 2^(F−1)) >> F`.
- `hold = pu·V[j+1] + pd·V[j]` is summed at full width and rounded once.
- The stored stock price is capped at 256. During the backward pass each stored `ST` entry is only ever multiplied
  by u > 1, so once an entry passes 256 it stays above K and its exercise value stays 0. The cap saves about
  17 integer bits and does not change any result.
- Each stored stock price is updated with one multiply (× u² up the expiry row, × u back one step), not `pow`.
  A full backward node evaluates three products: `ST × U`, `PU × V[j+1]` and `PD × V[j]`.

**Verification.** At F = 40 the fixed-point price matches the double model to 1e-9
(S = K = 100, σ = 0.2, r = 0.05, T = 1, N = 1000: 6.089595282 vs 6.089595283).
The five check values for F = 16, 24, 28, 32, 40 match an independent implementation bit for bit.
After removing `pow`, the double model still gives 6.089595283 (N = 1000) and 11.29003881 (N = 3 hand-worked tree).

### 2a. Grid sweep
F = 16 … 34 for N = 500 and N = 1000 on all 180 grid cases, comparing `price_fixed` with `price`
(`run_f_sweep()` → `Data/fixed_sweep.csv`).

| F | worst error, N = 500 | worst error, N = 1000 |
|---|---|---|
| 24 | 0.00076 | 0.0106 |
| 25 | 0.00051 | 0.0084 |
| 26 | 0.00017 | 0.0021 |
| 28 | 0.00008 | 0.0020 |
| 30 | 0.00002 | 0.00018 |

- The error falls about 2× per extra bit on average, but **not monotonically**: the dominant error is
  rounding the coefficients once, and whether that lands well or badly varies with F. So the rule is
  *the smallest F where that F and every larger F pass*.
- On the grid, N = 500 is safe from **F = 24** and N = 1000 from **F = 30**.
- N = 1000 needs more bits because coefficient errors repeat at every one of the N steps, and S0 = S·dᴺ is tiny
  (about 4e-4 at σ = 0.4), so it is stored with few significant bits and its error shifts the whole price grid.

### 2b. Random-case check (N = 500)
The grid only samples the input range. 3,000 random cases drawn uniformly over the full range
(`std::mt19937_64`, seed 12345, so the run is repeatable) were priced at F = 24, 25 and 26
(`run_random_check()` → `Data/random_check.csv`).

| F | worst on 180-case grid | worst on 3,000 random cases | random cases over 0.001 |
|---|---|---|---|
| 24 | 0.00076 ✔ | **0.00131 ✘** | **51 (1.7%)** |
| 25 | 0.00051 ✔ | 0.00068 ✔ | 0 |
| 26 | 0.00017 ✔ | 0.00033 ✔ | 0 (3.0× margin) |

**F = 24 passed the grid but fails on random inputs**: the grid underestimates the worst case by about 2×.

**Decision.** **F = 26**: it passes the random check with a 3× margin, for 2 extra bits per number.
At F = 24 the words are already wider than one DSP48E1 multiplier input, so the extra bits are expected to cost
little (to be confirmed in synthesis).

| Signal | Integer bits | Width at F = 26 |
|---|---|---|
| Put value V, strike K | 7 | 33 bits |
| Stock price ST (capped at 256) | 9 | 35 bits |
| Coefficients U, U², PU, PD | 1 | 27 bits |

The largest product (ST × U) is about 61 bits, so at F = 26 the model fits in 64-bit integers.

**End-to-end check at N = 500, F = 26** (worst over the 180 grid cases, against QuantLib):
tree error 0.0079, total error 0.0079, within the 0.01 target.

**Figure.** `Results/f_sweep/f_sweep.png` (panels A–D: grid sweep; E–F: random check) ·
data: `Data/fixed_sweep.csv`, `Data/random_check.csv`, `Results/f_sweep/*.csv`

**Implications for the architecture (O1.3) and the RTL.**
- Each lane needs **three multipliers** (`ST × U`, `PU × V[j+1]`, `PD × V[j]`), and all three operand widths exceed the
  Artix-7 DSP48E1 ports (25 × 18 bits signed), so each multiply needs several DSP slices. This feeds directly into
  the 1/2/4-lane estimate.
- **Unsigned payoff:** the C++ model computes `max(K − ST, 0)` in signed 64-bit arithmetic. With unsigned RTL words,
  `K − ST` wraps to a large positive value when ST > K, so the RTL must compare first: `(K > ST) ? K − ST : 0`.

## 3. Lane estimate (13 Dec 2026, corrected 23 Dec 2026)

> **Correction.** The first version of the systolic model ignored that each column must wait for the previous one, so it
> gave times that were too low for many PEs (for example 27 µs instead of 43 µs for 50 PEs at 200 MHz). The model
> now schedules every node in order. The numerical design (N, F, accuracy) is not affected.

**Question (O1.3).** How many parallel processing elements does the FPGA need to beat single-core C++, and do they fit?

**CPU baseline.** `price()` compiled with `g++ -O2`, single core, N = 500: **62 µs** median over the 180 grid cases
(`Data/crr_sweep.csv`). That is about 0.5 ns per node.
This is not the fastest the CPU can go: the full 180-case sweep on the same laptop took a median of **24 µs** with
`g++ -O3 -march=native` in a Linux VM (g++ 11, AVX2 vectorised, three runs), with identical prices. This has to be measured natively and used as the baseline before any speed-up is claimed.

**Model** (`lane_model.py`, first order). About 125,000 node updates per price, plus the expiry row.
- *A. Column-parallel:* L lanes share one column; each column waits `P_NODE = 12` cycles for the pipeline, so time
  stops improving above about 32 lanes.
- *B. Systolic chain:* L processing elements, each one column behind the previous. The columns overlap, but each PE
  still waits for the previous PE's first two results.
- **Limit for both:** the root depends on a chain of N columns, so one price takes at least N × `P_NODE` = 6,000 cycles
  plus the expiry row, about 40 µs at 200 MHz, however many lanes are used.
- The expiry row is a serial chain, `ST[j] = ST[j−1]·U2`: (N+1) × `P_MUL` = 2,004 cycles whatever L is.

**Synthesis check** (`rtl_probe/`, one 35 × 27 unsigned multiply, 4 pipeline stages, XC7A200T-1, out of context):
**4 DSP48E1**, setup slack 3.04 ns and pulse-width slack 1.12 ns at a 5 ns clock, so the multiplier alone runs up to
about 250 MHz. Each PE needs 3 multipliers → 12 DSP48E1 (plus 4 for the expiry row).

| PEs (B) | 100 MHz | 150 MHz | 200 MHz | vs CPU (62 µs) at 200 MHz | DSP48E1 |
|---|---|---|---|---|---|
| 1 | 1,273 µs | 849 µs | 637 µs | 0.10× | 16 (2%) |
| 16 | 113 µs | 75 µs | 57 µs | 1.1× | 196 (26%) |
| 32 | 87 µs | 58 µs | 43 µs | 1.4× | 388 (52%) |
| 50 | 85 µs | 57 µs | 43 µs | 1.5× | 604 (82%) |
| 60 | 85 µs | 57 µs | 43 µs | 1.5× | 724 (98%) |

**Decision.** A systolic chain with the number of PEs `L` as a parameter. At L = 1 it is the proposal's single-lane
baseline. Above about 32 PEs one price gets no faster, because of the column dependency above. After that, a shorter
node pipeline helps more than extra PEs, and extra PEs only raise throughput if several prices are interleaved.
Against the 24 µs AVX2 figure, this design would **not** be faster than the CPU for a single price.
These figures are core time only; UDP communication is added in M3–M4.

---

## Reproducing

```
g++ -O2 -std=c++17 Tree.cpp -o Tree
.\Tree                      # writes Data/crr_sweep.csv, fixed_sweep.csv, random_check.csv, test_vectors.csv, eval_set.csv
python refs.py              # writes Data/refs.csv (about 3 minutes)
python plotsweep.py         # N sweep figure
python fsweep_plot.py       # F sweep figure
python lane_model.py        # lane estimate figure
```

Tools: g++ (MSYS2 UCRT64), Python with QuantLib, pandas and matplotlib.
The analysis and plotting scripts were drafted with help from an AI assistant and checked by me.
