"""Lane estimate for the CRR engine (proposal objective O1.3).

First-order cycle and resource model for N = 500, compared with the measured single-core C++ time.
All assumptions are constants below: update them after synthesis and rerun.
"""
import os
import math
import numpy as np
import pandas as pd
import matplotlib.pyplot as plt

os.chdir(os.path.dirname(os.path.abspath(__file__)))
OUT = "Results/lanes"
os.makedirs(OUT, exist_ok=True)

# ---------- assumptions (update after synthesis) ----------
N = 500
P_NODE = 12          # cycles from reading a node's inputs to writing its V (pipelined node calculator)
P_MUL = 4            # latency of one pipelined 35x27 multiply (as synthesised in rtl_probe/, STAGES = 4)
DSP_PER_MUL = 4      # DSP48E1 slices per 35x27 multiply: MEASURED (rtl_probe, XC7A200T-1, 13 Dec 2026)
# Multiplier alone: setup slack 3.036 ns at 200 MHz, pulse-width slack 1.116 ns -> about 250 MHz ceiling.
# The full node (adder, compare, BRAM, routing) will be slower; plan for 150-200 MHz.
MULS_PER_LANE = 3    # ST*U, PU*V[j+1], PD*V[j]
CLOCKS_MHZ = [100, 150, 200]
LANES = [1, 2, 4, 8, 16, 32, 50, 60]
DSP_AVAIL, BRAM18_AVAIL = 740, 730   # XC7A200T

# ---------- CPU baseline (measured, single core, g++ -O2) ----------
crr = pd.read_csv("Data/crr_sweep.csv")
cpu_us = crr.loc[crr["N"] == N, "time_us"].median()

CPU_FAST_US = 25.4           # same code, g++ -O3 -march=native, measured natively on Windows (23 Dec 2026): the baseline

# ---------- cycle models ----------
expiry = (N + 1) * P_MUL     # ST[j] = ST[j-1]*U2 is a serial chain: one result every P_MUL cycles

def cycles_column_parallel(L):
    """A: L lanes share one column at a time; the next column waits for the pipeline (P_NODE)."""
    return expiry + sum(max(math.ceil((i + 1) / L), P_NODE) for i in range(N))

def cycles_systolic(L):
    """B: L processing elements in a chain, each one column behind the previous (Tavakkoli & Thomas style).
    Issues every node in order: one node per PE per cycle, and only once both child values are ready.
    The root depends on a chain of N columns, so the time can never fall below about N * P_NODE cycles."""
    done = [0] * (N + 1)          # cycle at which each value of the previous column is ready
    free = [0] * L                # next free cycle of each PE
    for c, i in enumerate(range(N - 1, -1, -1)):
        t, new = free[c % L], []
        for j in range(i + 1):
            t = max(t, done[j], done[j + 1])
            new.append(t + P_NODE)
            t += 1
        free[c % L] = t
        done = new
    return expiry + done[0]

rows = []
for L in LANES:
    for arch, f in [("A column-parallel", cycles_column_parallel), ("B systolic", cycles_systolic)]:
        cyc = f(L)
        row = {"lanes": L, "architecture": arch, "cycles": cyc,
               "dsp": L * MULS_PER_LANE * DSP_PER_MUL + DSP_PER_MUL,      # + 1 expiry-row multiplier
               "bram18": 2 * L if arch.startswith("A") else 4,
               "idle_pes_in_last_pass": (math.ceil(N / L) * L - N) if arch.startswith("B") else 0}           # A: V and ST banked by lane; B: 2 ping-pong column buffers x 2
        for mhz in CLOCKS_MHZ:
            row[f"us_at_{mhz}MHz"] = cyc / mhz
            row[f"speedup_at_{mhz}MHz"] = CPU_FAST_US / (cyc / mhz)
        rows.append(row)
tab = pd.DataFrame(rows)
tab.to_csv(f"{OUT}/lane_model.csv", index=False)

pd.set_option("display.width", 200)
print(f"CPU baseline (single core, -O3 -march=native, N = {N}): {CPU_FAST_US:.1f} us   (-O2 build: {cpu_us:.1f} us)")
print(f"Assumptions: P_NODE={P_NODE}, P_MUL={P_MUL}, DSP_PER_MUL={DSP_PER_MUL}, expiry row = {expiry} cycles\n")
print(tab[["architecture", "lanes", "cycles", "us_at_100MHz", "us_at_150MHz", "us_at_200MHz",
           "speedup_at_200MHz", "dsp", "bram18", "idle_pes_in_last_pass"]].round(2).to_string(index=False))

# ---------- figure ----------
INK, MUTED, GRID = "#1f2430", "#6b7280", "#e5e7eb"
CA, CB, CORAL = "#2563eb", "#0d9488", "#e11d48"
plt.rcParams.update({
    "font.family": "DejaVu Sans", "font.size": 10.5, "text.color": INK, "axes.edgecolor": MUTED,
    "axes.labelcolor": INK, "axes.titleweight": "bold", "axes.titlesize": 12, "axes.titlelocation": "left",
    "axes.spines.top": False, "axes.spines.right": False, "axes.grid": True, "grid.color": GRID,
    "xtick.color": MUTED, "ytick.color": MUTED, "legend.frameon": False, "figure.facecolor": "white",
})
fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(14, 5.6), layout="constrained")
fig.get_layout_engine().set(rect=(0, 0, 1, 0.86), w_pad=0.08)
fig.text(0.01, 0.98, "Lane estimate: can the FPGA beat single-core C++?", ha="left", va="top",
         fontsize=17, fontweight="bold")
fig.text(0.01, 0.90, f"N = {N}, F = 26  ·  first-order model: node pipeline {P_NODE} cycles, multiply latency {P_MUL}, "
         f"{DSP_PER_MUL} DSPs per multiply  ·  CPU: measured medians", ha="left", color=MUTED, fontsize=10.5)

styles = {100: ":", 150: "--", 200: "-"}
for arch, col in [("A column-parallel", CA), ("B systolic", CB)]:
    t = tab[tab["architecture"] == arch]
    for mhz in [100, 200]:
        ax1.loglog(t["lanes"], t[f"us_at_{mhz}MHz"], styles[mhz], marker="o", ms=4, lw=2, color=col,
                   label=f"{arch[0]}: {arch[2:]}, {mhz} MHz")
ax1.axhline(cpu_us, color=CORAL, lw=1.8)
ax1.text(1.1, cpu_us * 1.08, f"CPU, 1 core, -O2: {cpu_us:.0f} µs", color=CORAL, ha="left", va="bottom",
         fontweight="bold")
ax1.fill_between([LANES[0] * 0.8, LANES[-1] * 1.25], 1, CPU_FAST_US, color="#dcfce7", alpha=0.5, zorder=0)
ax1.text(1.1, CPU_FAST_US * 0.62, "FPGA core faster than optimised CPU", color="#15803d", fontsize=9.5)
ax1.axhline(CPU_FAST_US, color=CORAL, lw=1.8, ls="--")
ax1.text(1.1, CPU_FAST_US * 0.95, f"CPU, 1 core, -O3 -march=native: {CPU_FAST_US:.0f} µs", color=CORAL, ha="left",
         va="top", fontweight="bold")
ax1.axhline(expiry / 200, color=MUTED, lw=1, ls=(0, (1, 2)))
ax1.text(1.1, expiry / 200 * 0.8, f"serial expiry row alone at 200 MHz ({expiry / 200:.0f} µs)",
         color=MUTED, fontsize=8.5, va="top")
floor = (expiry + N * P_NODE) / 200
ax1.axhline(floor, color=INK, lw=1, ls="--")
ax1.text(1.1, floor * 0.93, f"limit for one price at 200 MHz: {floor:.0f} µs, however many lanes", color=INK,
         fontsize=8.5, va="top")
ax1.set_xticks(LANES, [str(L) for L in LANES])
ax1.set_xlim(LANES[0] * 0.8, LANES[-1] * 1.25)
ax1.set_ylim(5, 2500)
ax1.set(title="A  ·  Core time per price vs number of lanes", xlabel="lanes / processing elements",
        ylabel="core time per price (µs)")
ax1.legend(loc="upper right", fontsize=8.5)

dsp = tab[tab["architecture"] == "A column-parallel"][["lanes", "dsp"]]
x = np.arange(len(LANES))
ax2.bar(x, dsp["dsp"], 0.6, color=["#93c5fd" if d <= DSP_AVAIL else "#fda4af" for d in dsp["dsp"]])
for i, d in enumerate(dsp["dsp"]):
    ax2.text(x[i], d, f"{d}\n({100 * d / DSP_AVAIL:.0f}%)", ha="center", va="bottom", fontsize=8.5)
ax2.axhline(DSP_AVAIL, color=CORAL, lw=1.6, ls="--")
ax2.text(x[0] - 0.3, DSP_AVAIL * 1.03, f"XC7A200T: {DSP_AVAIL} DSP48E1", color=CORAL, fontsize=9.5)
ax2.set_xticks(x, [str(L) for L in LANES])
ax2.set_ylim(0, max(dsp["dsp"].max(), DSP_AVAIL) * 1.22)
ax2.set(title="B  ·  DSP slices needed (3 multipliers per lane)", xlabel="lanes / processing elements",
        ylabel="DSP48E1 slices")
ax2.grid(axis="x", visible=False)

plt.savefig(f"{OUT}/lane_model.png", dpi=200)
plt.savefig(f"{OUT}/lane_model.pdf")
print(f"\nsaved {OUT}/lane_model.png, lane_model.pdf, lane_model.csv")
