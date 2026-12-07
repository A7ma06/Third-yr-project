import os
import numpy as np
import pandas as pd
import matplotlib.pyplot as plt
from matplotlib.ticker import NullFormatter

os.chdir(os.path.dirname(os.path.abspath(__file__)))
os.makedirs("Results", exist_ok=True)

# Settings
K = 100
TARGET = 1e-4 * K      # Proposal Accuracy Target
BUDGET = TARGET - 1e-5 * K   # Tree share of the target: 1e-4·K total minus 1e-5·K reserved for fixed point (proposal)

# Data
# Reads the data and combines them into a table 

ref = pd.read_csv("Data/refs.csv")
crr = pd.read_csv("Data/crr_sweep.csv")
df = crr.merge(ref, on=["S", "sigma", "r", "T"])
df["err"] = (df["price"] - df["ref"]).abs()
n_cases = len(ref)

# Summarize the Errors per N

g = df.groupby("N")
summary = pd.DataFrame({
    "worst_err": g["err"].max(),
    "p95_err":   g["err"].quantile(0.95),
    "median_err": g["err"].median(),
    "time_us":   g["time_us"].median(),
    "time_min":  g["time_us"].min(),
    "time_max":  g["time_us"].max(),
})
# Finds the worst case for each N and formats it nicely
# This Block chooses a suitable N for the CRR tree
# based on the error and budget constraints. 
# It finds the smallest N that meets the budget and 
# suggests a second size that is at least double the first.
# Then finds N1 and N2

worst_rows = df.loc[g["err"].idxmax(), ["N", "S", "sigma", "r", "T", "err"]].set_index("N")
summary["worst_case"] = worst_rows.apply(
    lambda c: f"S={c.S:g}, sigma={c.sigma:g}, r={c.r:g}, T={c['T']:g}", axis=1)
summary["passes"] = summary["worst_err"] <= BUDGET
summary.to_csv("Results/n_sweep_summary.csv")

Ns = summary.index.values
ok = summary[summary["passes"]]
N1 = int(ok.index.min()) if len(ok) else None
N2 = int(min((n for n in Ns if N1 and n >= 2 * N1), default=Ns.max())) if N1 else None

# Prints a summary of the Results

pd.set_option("display.width", 200)
print(summary.drop(columns="worst_case").round(6))
print("\nWorst case at every N:\n", summary["worst_case"].to_string())
print(f"\nSmallest N within tree budget ({BUDGET:g}): {N1}   suggested second size: {N2}")


# Style 
INK, MUTED, GRID = "#1f2430", "#6b7280", "#e5e7eb"
BLUE, TEAL, CORAL, AMBER = "#2563eb", "#0d9488", "#e11d48", "#d97706"
plt.rcParams.update({
    "font.family": "DejaVu Sans", "font.size": 10.5, "text.color": INK,
    "axes.edgecolor": MUTED, "axes.labelcolor": INK, "axes.titleweight": "bold",
    "axes.titlesize": 12, "axes.titlelocation": "left", "axes.spines.top": False,
    "axes.spines.right": False, "axes.grid": True, "grid.color": GRID,
    "grid.linewidth": 0.8, "xtick.color": MUTED, "ytick.color": MUTED,
    "legend.frameon": False, "figure.facecolor": "white",
})

# Layout 

fig, axes = plt.subplots(2, 2, figsize=(14, 10), layout="constrained")
fig.get_layout_engine().set(rect=(0, 0, 1, 0.93), h_pad=0.08, w_pad=0.08)
(ax1, ax2), (ax3, ax4) = axes
fig.text(0.01, 0.985, "Choosing the CRR tree size N", ha="left", va="top", fontsize=17, fontweight="bold")
fig.text(0.01, 0.95,
         f"American put, K = {K}, {n_cases} cases (S 80–120, σ 0.1–0.4, r 0–0.1, T 0.25–1)  ·  "
         f"reference: QuantLib finite differences, max grid change {ref.iloc[:, -1].max():.1e}",
         ha="left", color=MUTED, fontsize=10.5)

# Makes a vertical line and label for the chosen N values

def mark_choice(ax):
    for n, lab in [(N1, "N₁"), (N2, "N₂")]:
        if n:
            ax.axvline(n, color=AMBER, lw=1.2, ls=(0, (4, 3)), zorder=0)
            ax.text(n * 1.04, 0.97, f"{lab} = {n}", transform=ax.get_xaxis_transform(),
                    ha="left", va="top", color=AMBER, fontsize=9.5, fontweight="bold")

# A: error vs N
ax1.fill_between(Ns, summary["median_err"], summary["worst_err"], color=BLUE, alpha=0.10,
                 label="median → worst range")
ax1.loglog(Ns, summary["worst_err"], "o-", color=BLUE, lw=2.2, ms=6, label="worst case")
ax1.loglog(Ns, summary["p95_err"], "s--", color=BLUE, lw=1.2, ms=4, alpha=0.7, label="95th percentile")
ax1.loglog(Ns, summary["median_err"], "^:", color=BLUE, lw=1.2, ms=4, alpha=0.6, label="median")
c = summary["worst_err"].iloc[0] * Ns[0]
ax1.loglog(Ns, c / Ns, color=MUTED, lw=1, ls=(0, (1, 2)), label="1/N slope")
ax1.axhline(TARGET, color=CORAL, lw=1.6, ls="--")
ax1.axhline(BUDGET, color=CORAL, lw=1, ls=":")
ax1.text(Ns[-1], TARGET * 1.06, "target 10⁻⁴·K", color=CORAL, ha="right", va="bottom", fontsize=9.5)
ax1.text(Ns[-1], BUDGET * 0.94, "tree budget (90%)", color=CORAL, ha="right", va="top", fontsize=9.5)
mark_choice(ax1)
ax1.set(title="A  ·  Pricing error falls as 1/N", xlabel="tree steps N", ylabel="|CRR − QuantLib|")
ax1.legend(loc="lower left", fontsize=9)

# B: time vs N
ax2.fill_between(Ns, summary["time_min"], summary["time_max"], color=TEAL, alpha=0.12, label="min → max")
ax2.loglog(Ns, summary["time_us"], "o-", color=TEAL, lw=2.2, ms=6, label="median time")
k = np.median(summary["time_us"] / Ns**2)
ax2.loglog(Ns, k * Ns**2, color=MUTED, lw=1, ls=(0, (1, 2)), label="N² fit")
for n in [N1, N2]:
    if n:
        t = summary.loc[n, "time_us"]
        ax2.annotate(f"{t/1000:.2f} ms", (n, t), xytext=(-12, 10), textcoords="offset points",
                     ha="right", color=TEAL, fontsize=9.5, fontweight="bold")
mark_choice(ax2)
ax2.set(title="B  ·  Single-core C++ time grows as N²", xlabel="tree steps N", ylabel="time per price (µs)")
ax2.legend(loc="upper left", fontsize=9)

# C: trade-off
colors = np.where(summary["passes"], TEAL, CORAL)
ax3.loglog(summary["time_us"], summary["worst_err"], color=MUTED, lw=1, zorder=1)
ax3.scatter(summary["time_us"], summary["worst_err"], c=colors, s=60, zorder=2, edgecolor="white")
for n, row in summary.iterrows():
    ax3.annotate(f"N={n}", (row.time_us, row.worst_err), xytext=(6, 4), textcoords="offset points",
                 fontsize=8.5, color=INK if n in (N1, N2) else MUTED,
                 fontweight="bold" if n in (N1, N2) else "normal")
ax3.axhline(BUDGET, color=CORAL, lw=1, ls=":")
ax3.axhline(TARGET, color=CORAL, lw=1.6, ls="--")
ax3.scatter([], [], c=TEAL, label="within tree budget")
ax3.scatter([], [], c=CORAL, label="over budget")
ax3.set(title="C  ·  Accuracy vs time trade-off", xlabel="time per price (µs)", ylabel="worst |error|")
ax3.legend(loc="upper right", fontsize=9)

# D: where the error lives at N1
nshow = N1 or Ns[len(Ns) // 2]
sub = df[df["N"] == nshow]
heat = sub.pivot_table(index="sigma", columns="S", values="err", aggfunc="max").sort_index(ascending=False)
im = ax4.imshow(heat.values, cmap="YlOrRd", aspect="auto")
ax4.set_xticks(range(len(heat.columns)), [f"{s:g}" for s in heat.columns])
ax4.set_yticks(range(len(heat.index)), [f"{s:g}" for s in heat.index])
for i in range(heat.shape[0]):
    for j in range(heat.shape[1]):
        v = heat.values[i, j]
        ax4.text(j, i, f"{v:.4f}", ha="center", va="center", fontsize=9,
                 color="white" if v > 0.6 * heat.values.max() else INK)
ax4.grid(False)
for s in ax4.spines.values():
    s.set_visible(False)
cb = fig.colorbar(im, ax=ax4, shrink=0.85)
cb.set_label("worst |error| over r and T")
ax4.set(title=f"D  ·  Where the error lives at N = {nshow}", xlabel="spot S (K = 100)", ylabel="volatility σ")

for ax in (ax1, ax2, ax3):
    ax.xaxis.set_minor_formatter(NullFormatter())

plt.savefig("Results/n_sweep.png", dpi=200)
plt.savefig("Results/n_sweep.pdf")
print("saved n_sweep.png, n_sweep.pdf and n_sweep_summary.csv")