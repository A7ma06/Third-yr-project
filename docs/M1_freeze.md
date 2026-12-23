# M1: numerical and architecture freeze

Third-year project (ELEC0036), FPGA American-put pricer. Frozen on **13 December 2026** (planned 6 December).
Everything below is fixed for the RTL stage. Any later change is recorded here and agreed with the supervisor
before the final tests.

## 1. Numerical design

| Item | Frozen value | Evidence |
|---|---|---|
| Pricing method | CRR binomial tree, American put, early-exercise check at every node | `Tree.cpp`, hand-worked N = 3 tree |
| Supported inputs | K = 100; S 80–120; σ 0.1–0.4; r 0–0.1; T 0.25–1 year | proposal O1.1 |
| Tree size | **N = 500** (engine accepts 1 ≤ N ≤ 500) | `RESULTS.md` §1, `Results/n_sweep.png` |
| Number format | Unsigned fixed point, **F = 26** fractional bits, round to nearest | `RESULTS.md` §2, `Results/f_sweep/f_sweep.png` |
| Word widths | V, K: 33 bits · ST, S0: 35 bits (capped at 256) · U, U², PU, PD: 27 bits | `docs/job_spec.md` §2 |

## 2. Accuracy targets

| Check | Target | Measured (N = 500, F = 26) |
|---|---|---|
| Double CRR vs QuantLib (180 grid cases) | ≤ 0.009 | 0.0079 |
| Fixed point vs double (180 grid + 3,000 random cases) | ≤ 1e-5·K = 0.001 | 0.00033 |
| Total, fixed point vs QuantLib (180 grid cases) | ≤ 1e-4·K = 0.01 | 0.0079 |
| RTL vs `engine()` in `Tree.cpp` | **bit for bit** | M2 |

## 3. Interface and test sets

- **Laptop ↔ FPGA interface:** `docs/job_spec.md`, version 1 (40-byte request, 20-byte result, OK/BUSY/INVALID,
  IDLE → BUSY → HOLD with acknowledge).
- **RTL regression set:** `Data/test_vectors.csv`: 16 corner cases, the hand-worked N = 3 tree, N = 1, the N-sweep
  worst case and 1,000 random cases (seed 1); quantised inputs plus the exact expected `price_raw`.
- **Held-out evaluation set:** `Data/eval_set.csv`: 200 random cases (seed 2), not used during development.

## 4. Architecture (O1.3 lane estimate)

> **Corrected 23 Dec 2026.** The first lane model ignored the dependency between columns and gave times that were too low
> above 16 PEs. The figures below are the corrected ones. Sections 1–3 are not affected.

**CPU baseline:** single-core C++, `g++ -O2`, N = 500: **62 µs per price** (median, my laptop).
The same code took about 24 µs with `g++ -O3 -march=native` in a Linux VM on the same CPU; to be confirmed natively.
**One lane at 100 MHz: about 1,270 µs**, roughly 21× slower. Model: `lane_model.py`, `Results/lanes/lane_model.png`.

| Option | Finding |
|---|---|
| A. Column-parallel (L lanes share a column) | Each column waits for the node pipeline, so it stops improving above about 32 lanes (≈80 µs at 100 MHz, ≈40 µs at 200 MHz) |
| B. Systolic chain of L processing elements | Same limit: each PE waits for the previous one, so it also stops improving above about 32 PEs (≈43 µs at 200 MHz); only 4 BRAM18 |
| Resources | 12 DSP48E1 per PE (3 multipliers × 4 DSPs, measured) + 4 for the expiry row: 16 PEs = 196 (26%), 32 = 388 (52%), 50 = 604 (82%), 60 = 724 (98%) |
| Break-even with the CPU (62 µs) | ≈16 PEs at 200 MHz, or ≈32 PEs at 150 MHz |
| Best realistic case | ≈1.4× the 62 µs CPU time (32 PEs, 200 MHz), core time only, before UDP overhead. Against the 24 µs figure it would be slower than the CPU |

**Synthesis check (one 35 × 27 multiply, 4 stages, XC7A200T-1, out of context, `rtl_probe/`):** **4 DSP48E1** per multiply
(as assumed). Setup slack 3.04 ns and pulse-width slack 1.12 ns at 5 ns, so the multiplier alone runs up to about 250 MHz.
The multiplier is not the clock limit; the full node will be, so the plan uses 150–200 MHz.

**Decision.**
- Build the engine as a **systolic chain with the number of processing elements L as a parameter**.
  At L = 1 it *is* the proposal's single-lane baseline, so the baseline is unchanged.
- **M2:** verify L = 1 and L = 2 bit for bit against `engine()` (the evaluation order changes; the arithmetic does not).
- **Speed target:** L = 16–32 at 200 MHz. More PEs do not make one price faster. Whether this is core work or the optional extension is to be agreed
  with the supervisor (see §5).
- **Known bottlenecks:** the column dependency (at least N × pipeline depth = 6,000 cycles per price), and the expiry row is a serial chain (`ST[j] = ST[j−1]·U2`), about 2,000 cycles at a 4-cycle
  multiply, which is about 20% of the time at 16–32 PEs. Removing it (interleaved chains) would change the arithmetic
  contract, so it is deferred and would be re-verified against an updated C++ model.

**Proposed revision (not part of this freeze).** Exercise payoffs read from a precomputed table instead of an `ST × U`
multiplier in each lane, `PU`/`PD` reduced to 24 bits, and several prices interleaved in the pipeline. It changes the
arithmetic contract, so it needs an updated C++ model, test vectors, job spec and freeze note before any RTL.

## 5. Changes from the proposal, for supervisor agreement

1. **One tree size (N = 500) instead of two.** N = 1000 needs F = 30, about 4× the work and 2× the memory, for
   accuracy the target does not require. N = 1000 stays in the report as software evidence.
2. **Lane options widened from 1/2/4 to 1–64**, because the optimised CPU baseline (62 µs) is about 20× faster than one lane.
   With 1–4 lanes the FPGA cannot be faster than the CPU; 16 PEs or more match the 62 µs build; beating
   the 24 µs build needs the proposed revision in §4.
3. **M1 completed one week late** (13 Dec instead of 6 Dec). The winter break (21 Dec – 3 Jan) is unchanged; M2 (17 Jan) is kept.

Agreed with supervisor: ☐ date: ________
