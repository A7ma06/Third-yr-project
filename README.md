# FPGA American-Put Pricing Engine

**A verified, fixed-point CRR binomial-tree pricer for American put options on a Xilinx Artix-7 FPGA.**

UCL Electronic & Electrical Engineering · ELEC0036 third-year project, 2026–27
Supervisor: Dr Robert Killey

![C++](https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus&logoColor=white)
![SystemVerilog](https://img.shields.io/badge/RTL-SystemVerilog-8A2BE2)
![Board](https://img.shields.io/badge/board-Nexys%20Video%20(Artix--7%20XC7A200T)-E31B23)
![Reference](https://img.shields.io/badge/reference-QuantLib-2E8B57)
![Status](https://img.shields.io/badge/status-M1%20complete-16A34A)

---

## What this project does

When a stock price moves, every option written on it has to be **repriced**. American options can be
exercised early, which rules out a closed-form formula, so they are priced numerically, here with a
Cox–Ross–Rubinstein (CRR) binomial tree.

This project asks:

> **What accuracy, calculation latency and resource cost can a compact, verified FPGA American-put pricer achieve,
> and how much time does the software link to it add?**

A laptop streams spot-price updates for one option contract to the FPGA over Gigabit Ethernet (UDP).
The FPGA walks the tree in fixed-point hardware and returns the price, the request ID and a cycle count.
Every result is checked against software models, and timings are compared with single-core C++.

| | |
|---|---|
| **Pricing method** | CRR binomial tree, backward induction with an early-exercise check at every node |
| **Tree size** | N = 500 steps (≈125,000 nodes per price) |
| **Arithmetic** | Unsigned fixed point, F = 26 fractional bits, round-to-nearest |
| **Accuracy target** | Within 10⁻⁴·K of an independent reference (1p on a £100 strike) |
| **Hardware** | Digilent Nexys Video, Xilinx Artix-7 XC7A200T |
| **Host link** | Gigabit Ethernet / UDP, with USB-UART as a fallback |

---

## System architecture

```mermaid
flowchart TB
    subgraph HOST["💻 Laptop · C++"]
        direction LR
        H1["<b>Once per contract</b><br/>compute u, u², pu, pd<br/>quantise: round(x·2^F)"]
        H2["<b>Every spot-price tick</b><br/>compute S·dᴺ, quantise<br/>send job + request ID"]
        H3["<b>On each result</b><br/>price = V₀ / 2^F<br/>check vs bit-accurate model"]
        H1 --> H2
    end

    subgraph FPGA["🟥 Nexys Video FPGA · SystemVerilog · planned"]
        direction LR
        F1["Ethernet / UDP<br/>RX + TX"]
        F2["Job controller<br/>request ID · busy · ack<br/>cycle counter"]
        subgraph ENGINE["CRR engine · systolic chain of L PEs (L = 1 baseline)"]
            direction TB
            E1["<b>1. Expiry row</b><br/>ST₀ = S·dᴺ<br/>ST ← ST·u² up the row<br/>V = max(K − ST, 0)"]
            E2["<b>2. Walk back N columns</b><br/>ST ← ST·u<br/>hold = pu·V[j+1] + pd·V[j]<br/>V ← max(hold, K − ST)"]
            B[("Two row buffers<br/>V: 501 × 33 bit<br/>ST: 501 × 35 bit")]
            E1 -->|fill| B
            B <-->|read / write| E2
        end
        F1 <-->|"job / result"| F2
        F2 <-->|"start / done, V₀"| ENGINE
    end

    H2 ==>|UDP job| F1
    F1 ==>|"UDP result: price, ID, cycles"| H3

    classDef host fill:#e0f2fe,stroke:#0284c7,color:#0c4a6e
    classDef fpga fill:#fee2e2,stroke:#dc2626,color:#7f1d1d
    classDef mem fill:#fef3c7,stroke:#d97706,color:#78350f
    class H1,H2,H3 host
    class F1,F2,E1,E2 fpga
    class B mem
```

*This is the planned design: the C++ models are built and verified, the RTL is the next stage.*

The laptop does all the exponentials and square roots: once per contract for u, u², pu and pd, and once per
spot-price tick for S·dᴺ. The FPGA only ever multiplies, adds, compares and shifts, all in integers.

---

## How the CRR tree works

The time to expiry is split into N steps. At each step the stock moves **up** (× u) or **down** (× d = 1/u):

$$u = e^{\sigma\sqrt{\Delta t}},\quad d = \frac{1}{u},\quad p = \frac{e^{r\Delta t} - d}{u - d},\quad p_u = e^{-r\Delta t}\,p,\quad p_d = e^{-r\Delta t}\,(1-p)$$

1. **Last day:** the put is worth its payoff, `V = max(K − S, 0)`.
2. **Every earlier node:** compare two choices and keep the larger:
   - **hold:** `pu · V(up) + pd · V(down)`, the discounted value of waiting one more step
   - **exercise:** `max(K − S, 0)` at this node
3. The single value left at the start is the **price**.

**Worked example** (the hand-checked case): S = 90, K = 100, σ = 0.2, r = 0.05, T = 1, **N = 3**,
so u = 1.1224, d = 0.8909, pu = 0.5348, pd = 0.4487. Each node shows **stock price → put value**:

```mermaid
flowchart LR
    A0["S = 90.00<br/><b>V = 11.29</b><br/>hold"]
    B1["S = 101.02<br/>V = 4.49<br/>hold"]
    B0["S = 80.19<br/>V = 19.81<br/><b>exercise</b>"]
    C2["S = 113.38<br/>V = 0<br/>hold"]
    C1["S = 90.00<br/>V = 10.00<br/><b>exercise</b>"]
    C0["S = 71.44<br/>V = 28.56<br/><b>exercise</b>"]
    D3["S = 127.26<br/>V = 0"]
    D2["S = 101.02<br/>V = 0"]
    D1["S = 80.19<br/>V = 19.81"]
    D0["S = 63.65<br/>V = 36.35"]

    A0 --> B1
    A0 --> B0
    B1 --> C2
    B1 --> C1
    B0 --> C1
    B0 --> C0
    C2 --> D3
    C2 --> D2
    C1 --> D2
    C1 --> D1
    C0 --> D1
    C0 --> D0

    classDef hold fill:#dbeafe,stroke:#2563eb,color:#1e3a8a
    classDef ex fill:#fee2e2,stroke:#dc2626,color:#7f1d1d
    classDef leaf fill:#f3f4f6,stroke:#6b7280,color:#111827
    class A0,B1,C2 hold
    class B0,C1,C0 ex
    class D3,D2,D1,D0 leaf
```

At the red nodes, exercising now beats waiting (e.g. at S = 90 in step 2: exercise 10.00 vs hold 8.89); that
early-exercise check is what makes the option *American*. Today's node is in the money too (exercise is worth 10.00),
but holding is worth more, so the price is **11.29**: exactly what the C++ model returns (`11.29003881`).

In hardware, the tree is never stored whole: two row buffers (`V` and `ST`) hold one column, which is updated
in place as the engine walks back towards today.

---

## Verification strategy

Each layer is checked against the one above it, so a mismatch always points to exactly one cause:

```mermaid
flowchart TB
    Q["📚 <b>QuantLib</b><br/>finite-difference reference<br/>independent method, grid-refined"]
    D["🧮 <b>Double-precision CRR</b><br/>C++ reference model"]
    X["🔢 <b>Bit-accurate fixed-point model</b><br/>C++, F = 26"]
    R["🔧 <b>SystemVerilog RTL</b><br/>cocotb testbenches"]
    B["🟥 <b>Nexys Video board</b><br/>over UDP"]

    Q -->|"tree error ≤ 0.009<br/>✔ worst 0.0079"| D
    D -->|"rounding error ≤ 0.001<br/>✔ worst 0.00033 (random)"| X
    X -->|"must match bit for bit"| R
    R -->|"same bits + request IDs"| B

    classDef done fill:#dcfce7,stroke:#16a34a,color:#14532d
    classDef todo fill:#f3f4f6,stroke:#9ca3af,color:#374151,stroke-dasharray: 5 5
    class Q,D,X done
    class R,B todo
```

🟩 done · ⬜ to do

---

## Results so far

### 1. Choosing the tree size N

The double-precision tree against QuantLib on **180 cases** covering the full input range
(S 80–120, σ 0.1–0.4, r 0–0.1, T 0.25–1 year):

![N sweep](CRR_Cpp_refrence_model/Results/n_sweep.png)

| N | worst error vs QuantLib | within tree budget (0.009)? |
|---|---|---|
| 400 | 0.0099 | ❌ |
| **500** | **0.0079** | ✅ **chosen** |
| 1000 | 0.0040 | ✅ (but needs 4 more bits, 4× the work) |

The error falls as 1/N and the work grows as N², so **N = 500** is the smallest tree that meets the target.
*(Timings in panel B: single-core C++, `g++ -O2`, median over the 180 cases.)*

### 2. Choosing the fixed-point width F

The bit-accurate model against the double model, for every F from 16 to 34, plus **3,000 random cases** at N = 500:

![F sweep](CRR_Cpp_refrence_model/Results/f_sweep/f_sweep.png)

| F | worst on 180-case grid | worst on 3,000 random cases | random cases failing |
|---|---|---|---|
| 24 | 0.00076 ✅ | 0.00131 ❌ | 51 (1.7%) |
| 25 | 0.00051 ✅ | 0.00068 ✅ | 0 |
| **26** | **0.00017 ✅** | **0.00033 ✅** | **0 (3× margin)** |

**Key finding:** F = 24 *looked* safe on the grid but fails on random inputs, because the rounding error behaves
almost randomly from case to case. **F = 26** passes everything with a 3× margin.

### 3. The resulting number formats

| Signal | Integer bits | Fraction bits | Total width |
|---|---|---|---|
| Put value `V`, strike `K` | 7 | 26 | **33 bits** |
| Stock price `ST` (capped at 256) | 9 | 26 | **35 bits** |
| Coefficients `U`, `U²`, `PU`, `PD` | 1 | 26 | **27 bits** |

Capping the stored stock price at 256 changes no result: during the backward pass each stored `ST` entry is only
ever multiplied by u > 1, so once an entry passes 256 it stays above K = 100 and its exercise value stays 0.
The cap saves about 17 bits per number.

**Notes for the RTL**
- **Three multipliers per node (per lane):** `ST × U` for the stock-price update, plus `PU × V[j+1]` and `PD × V[j]`
  for hold. At F = 26 each is wider than one DSP48E1 input (25 × 18), so each multiply uses several DSP slices.
- **Unsigned payoff:** with unsigned words, `K − ST` wraps to a huge value when ST > K. The RTL must compare first,
  `(K > ST) ? K − ST : 0`, matching the C++ model's `max(K − ST, 0)`.
- **Product width:** the largest product (`ST × U`) is about 61 bits before rounding.

**End to end:** at N = 500 and F = 26, the worst total error against QuantLib is **0.0079**, inside the **0.01** target.

### 4. How many lanes? (architecture estimate)

Optimised single-core C++ (`g++ -O3 -march=native`) prices one option (N = 500) in **25 µs**. One FPGA lane at 100 MHz would take about
**1,270 µs**, so beating the CPU needs many processing elements (PEs) working in parallel:

![Lane estimate](CRR_Cpp_refrence_model/Results/lanes/lane_model.png)

| PEs (systolic chain) | Core time at 200 MHz | Speed vs 1 CPU core (25 µs) | DSP48E1 used |
|---|---|---|---|
| 1 (baseline) | 637 µs | 0.04× | 16 (2%) |
| 16 | 57 µs | 0.45× | 196 (26%) |
| 32 | 43 µs | 0.59× | 388 (52%) |
| 50 | 43 µs | 0.60× | 604 (82%) |

- **More lanes stop helping at about 32.** Each column must wait for the one before it, so a single price takes at least
  500 × the pipeline depth, whichever way the lanes are arranged.
- **This M1 design would not beat the CPU on a single price.** (An earlier `-O2` build took 62 µs, which made it look as if
  it would.) An FPGA win needs a shorter pipeline and several prices interleaved: throughput rather than latency.
- Synthesis of one 35 × 27 multiply on the XC7A200T-1: **4 DSP48E1**, about 250 MHz ceiling. The full node will set
  the final clock.
- **M1 decision:** a systolic chain with the number of PEs as a parameter, verified at L = 1 (the proposal's baseline)
  first, then scaled to 16–32 PEs.

Model and assumptions: [`lane_model.py`](CRR_Cpp_refrence_model/lane_model.py) ·
full freeze record: [`docs/M1_freeze.md`](docs/M1_freeze.md)

Full method, tables and decisions: [`RESULTS.md`](CRR_Cpp_refrence_model/RESULTS.md) · interface: [`docs/job_spec.md`](docs/job_spec.md)

---

## Milestones

```mermaid
gantt
    title Project plan · 26 Oct 2026 to 28 Mar 2027
    dateFormat YYYY-MM-DD
    axisFormat %d %b

    section Models & spec
    Board & tool access                 :done,    a1, 2026-10-26, 2026-11-08
    C++ reference model + hand tree     :done,    a2, 2026-11-09, 2026-11-22
    QuantLib refs + choose N            :done,    a3, 2026-11-16, 2026-11-29
    Fixed-point model + choose F        :done,    a4, 2026-11-23, 2026-12-07
    Pricing-job spec + test vectors     :done,    a5, 2026-12-01, 2026-12-13
    Lane estimate + multiplier synthesis :done,   a6, 2026-12-01, 2026-12-13
    M1 numerical & architecture freeze  :milestone, m1, 2026-12-13, 0d

    section RTL
    Node arithmetic, init, BRAM control :         b1, 2026-12-07, 2027-01-17
    cocotb checks + early synthesis     :         b2, 2026-12-14, 2027-01-17
    Winter break                        :         brk, 2026-12-21, 2027-01-03
    M2 verified pricing RTL             :milestone, m2, 2027-01-17, 0d

    section Integration
    Timing closure + UDP integration    :         c1, 2027-01-18, 2027-02-14
    M3 integrated baseline              :milestone, m3, 2027-02-14, 0d

    section Measurement & report
    Paired FPGA vs CPU timings          :         d1, 2027-02-15, 2027-02-28
    M4 measurements ready               :milestone, m4, 2027-02-28, 0d
    Analysis + focused retests          :         d2, 2027-03-01, 2027-03-14
    Report + reproducibility checks     :         d3, 2027-03-01, 2027-03-28
    M5 final package                    :milestone, m5, 2027-03-28, 0d
```

| Milestone | Target | Status |
|---|---|---|
| **M1** Numerical & architecture freeze | 6 Dec 2026 | ✅ Done 13 Dec: N = 500, F = 26, job spec, test vectors, systolic PE chain ([freeze note](docs/M1_freeze.md)) |
| **M2** Verified pricing RTL | 17 Jan 2027 | ⬜ Next: single-PE engine, cocotb tests against `test_vectors.csv` |
| **M3** Integrated baseline + test plan | 14 Feb 2027 | ⬜ |
| **M4** Baseline measurements | 28 Feb 2027 | ⬜ |
| **M5** Reviewed final package | 28 Mar 2027 | ⬜ |

<details>
<summary><b>Detailed checklist</b></summary>

**Weeks 1–6: setup, reference model, numerical design**
- [x] Board and tool access confirmed
- [x] Double-precision C++ CRR model (expiry row + backward induction)
- [x] Hand-worked tree check
- [x] QuantLib reference prices, 180 cases, grid-refined until stable
- [x] Tree size chosen: **N = 500**
- [x] Model rewritten in hardware form (no `pow`: each stock price is updated with one multiply)
- [x] Bit-accurate fixed-point model, verified against the double model
- [x] Fraction width chosen: **F = 26** (grid sweep + 3,000 random cases)
- [x] Pricing-job spec: request/result fields, bit widths, busy/ack rules ([`docs/job_spec.md`](docs/job_spec.md))
- [x] 1,019 repeatable test vectors + 200-case held-out evaluation set
- [x] Lane estimate: cycles, DSPs, BRAM and clock for 1–60 PEs, plus one-multiplier synthesis
- [x] M1 freeze note written ([`docs/M1_freeze.md`](docs/M1_freeze.md))
- [ ] Freeze note signed off by supervisor

</details>

---

## Repository layout

```
Third-yr-project/
├── README.md
├── docs/
│   ├── job_spec.md         # laptop <-> FPGA interface (messages, status, behaviour, arithmetic)
│   └── M1_freeze.md        # frozen numerical + architecture decisions
├── rtl_probe/              # Vivado synthesis probe: one 35 x 27 multiply
└── CRR_Cpp_refrence_model/
    ├── Tree.cpp            # double + bit-accurate models (make_job / engine), sweeps, test vectors
    ├── refs.py             # QuantLib finite-difference reference prices
    ├── plotsweep.py        # N-sweep analysis and figure
    ├── fsweep_plot.py      # F-sweep + random-check analysis and figure
    ├── lane_model.py       # lane / processing-element estimate
    ├── RESULTS.md          # results log: method, tables, decisions
    ├── Data/               # raw CSV outputs
    └── Results/            # figures and summary tables
```

## Reproducing the results

Requires g++ (C++17, e.g. MSYS2 UCRT64) and Python with `QuantLib`, `pandas` and `matplotlib`.

```bash
cd CRR_Cpp_refrence_model
python refs.py                      # QuantLib references -> Data/refs.csv (~3 min)
g++ -O2 -std=c++17 Tree.cpp -o Tree
./Tree                              # N sweep, F sweep, random check, test vectors -> Data/*.csv
python plotsweep.py                 # N-sweep figure  -> Results/n_sweep.png
python fsweep_plot.py               # F-sweep figure  -> Results/f_sweep/f_sweep.png
python lane_model.py                # lane estimate   -> Results/lanes/lane_model.png
```

---

## References

1. J. C. Cox, S. A. Ross and M. Rubinstein, "Option pricing: A simplified approach," *J. Financial Economics*, 7(3), 1979.
2. A. Tavakkoli and D. B. Thomas, "Low-latency option pricing using systolic binomial trees," *Proc. FPT*, 2014.
3. Q. Jin, W. Luk and D. B. Thomas, "On comparing financial option price solvers on FPGA," *Proc. FCCM*, 2011.
4. QuantLib, the free/open-source library for quantitative finance: <https://www.quantlib.org>
5. Digilent, *Nexys Video FPGA Board Reference Manual*.

<sub>The plotting scripts were drafted with help from an AI assistant and checked by me; The models, analysis, results and decisions are my own work.</sub>
