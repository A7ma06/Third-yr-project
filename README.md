# ⚡ FPGA American-Put Pricing Engine

**A verified, fixed-point CRR binomial-tree pricer for American put options on a Xilinx Artix-7 FPGA.**

UCL Electronic & Electrical Engineering · ELEC0036 third-year project, 2026–27
Supervisor: Dr Robert Killey

![C++](https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus&logoColor=white)
![SystemVerilog](https://img.shields.io/badge/RTL-SystemVerilog-8A2BE2)
![Board](https://img.shields.io/badge/board-Nexys%20Video%20(Artix--7%20XC7A200T)-E31B23)
![Reference](https://img.shields.io/badge/reference-QuantLib-2E8B57)
![Status](https://img.shields.io/badge/status-numerical%20design%20frozen-F59E0B)

---

## 🎯 What this project does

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

## 🏗️ System architecture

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
        subgraph ENGINE["CRR engine · lane count set at M1"]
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

## 🌳 How the CRR tree works

The time to expiry is split into N steps. At each step the stock moves **up** (× u) or **down** (× d = 1/u).

1. **Last day:** the put is worth its payoff, `V = max(K − S, 0)`.
2. **Every earlier node:** compare two choices and keep the larger:
   - **hold:** `pu · V(up) + pd · V(down)`, the discounted average of the two nodes one step later
   - **exercise:** `K − S` at this node
3. The single value left at the start is the **price**.

A two-step example (K = 100, up × 1.1, down × 0.9, weights 0.6/0.4, no discounting). Each node shows
**stock price → put value**:

```mermaid
flowchart LR
    A["S = 100<br/><b>V = 4.24</b><br/>hold"] --> B["S = 110<br/>V = 0.4<br/>hold"]
    A --> C["S = 90<br/>V = 10<br/><b>exercise early</b>"]
    B --> D["S = 121<br/>V = 0"]
    B --> E["S = 99<br/>V = 1"]
    C --> E
    C --> F["S = 81<br/>V = 19"]

    classDef hold fill:#dbeafe,stroke:#2563eb,color:#1e3a8a
    classDef ex fill:#fee2e2,stroke:#dc2626,color:#7f1d1d
    classDef leaf fill:#f3f4f6,stroke:#6b7280,color:#111827
    class A,B hold
    class C ex
    class D,E,F leaf
```

At S = 90, exercising now (worth 10) beats waiting (worth 8.2). That early-exercise check is what makes the
option *American*, and it's why every node needs the `max`.

In hardware, the tree is never stored whole: two row buffers (`V` and `ST`) hold one column, which is updated
in place as the engine walks back towards today.

---

## ✅ Verification strategy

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

## 📊 Results so far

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
*(The timings in panel B are from an unoptimised build and will be rerun with `-O2`.)*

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

Capping the stock price at 256 changes no result (a stock above the strike can only grow, so its exercise value
stays 0) but saves about 17 bits per number.

**End to end:** at N = 500 and F = 26, the worst total error against QuantLib is **0.0079**, inside the **0.01** target.

Full method, tables and decisions: [`RESULTS.md`](CRR_Cpp_refrence_model/RESULTS.md)

---

## 🗓️ Milestones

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
    Pricing-job spec                    :active,  a5, 2026-12-01, 2026-12-11
    Lane estimate (1, 2, 4 lanes)       :active,  a6, 2026-12-01, 2026-12-13
    M1 numerical & architecture freeze  :milestone, m1, 2026-12-06, 0d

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
| **M1** Numerical & architecture freeze | 6 Dec 2026 | 🟡 Numerics frozen (N = 500, F = 26); job spec and lane estimate in progress |
| **M2** Verified pricing RTL | 17 Jan 2027 | ⬜ Not started |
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
- [x] Model rewritten in hardware form (no `pow`, one multiply per node)
- [x] Bit-accurate fixed-point model, verified against the double model
- [x] Fraction width chosen: **F = 26** (grid sweep + 3,000 random cases)
- [ ] Pricing-job spec (request/result fields, bit widths, busy/ack rules)
- [ ] 1,000 repeatable test vectors + held-out evaluation set
- [ ] Lane estimate: cycles, DSPs, BRAM, clock for 1, 2 and 4 lanes
- [ ] M1 freeze note agreed with supervisor

</details>

---

## 📁 Repository layout

```
Third-yr-project/
├── README.md
└── CRR_Cpp_refrence_model/
    ├── Tree.cpp            # double + bit-accurate fixed-point CRR models, sweeps
    ├── refs.py             # QuantLib finite-difference reference prices
    ├── plotsweep.py        # N-sweep analysis and figure
    ├── fsweep_plot.py      # F-sweep + random-check analysis and figure
    ├── RESULTS.md          # results log: method, tables, decisions
    ├── Data/               # raw CSV outputs
    └── Results/            # figures and summary tables
```

## ▶️ Reproducing the results

Requires g++ (C++17, e.g. MSYS2 UCRT64) and Python with `QuantLib`, `pandas` and `matplotlib`.

```bash
cd CRR_Cpp_refrence_model
python refs.py                      # QuantLib references (~3 min)
g++ -O2 -std=c++17 Tree.cpp -o Tree
./Tree                              # fixed-point sweep + random check
python plotsweep.py                 # N-sweep figure
python fsweep_plot.py               # F-sweep figure
```

---

## 📚 References

1. J. C. Cox, S. A. Ross and M. Rubinstein, "Option pricing: A simplified approach," *J. Financial Economics*, 7(3), 1979.
2. A. Tavakkoli and D. B. Thomas, "Low-latency option pricing using systolic binomial trees," *Proc. FPT*, 2014.
3. Q. Jin, W. Luk and D. B. Thomas, "On comparing financial option price solvers on FPGA," *Proc. FCCM*, 2011.
4. QuantLib, the free/open-source library for quantitative finance: <https://www.quantlib.org>
5. Digilent, *Nexys Video FPGA Board Reference Manual*.

<sub>The analysis and plotting scripts were drafted with help from an AI assistant and checked by me; the models, results and decisions are my own work.</sub>
