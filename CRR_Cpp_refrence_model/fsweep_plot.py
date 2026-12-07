import os
import numpy as np
import pandas as pd
import matplotlib.pyplot as plt

os.chdir(os.path.dirname(os.path.abspath(__file__)))
OUT = "Results/f_sweep"
os.makedirs(OUT, exist_ok=True)

# ---------- settings (from the proposal) ----------
K = 100
FIXED_TOL = 1e-5 * K   # |fixed - double| target
TOTAL_TOL = 1e-4 * K   # |fixed - QuantLib| target
INT_BITS = {"put value V, strike K": 7, "stock price ST (cap 256)": 9, "coefficients U, U2, PU, PD": 1}

# ---------- data ----------
fx = pd.read_csv("Data/fixed_sweep.csv")
ref = pd.read_csv("Data/refs.csv")
fx["err_fixed"] = (fx["price_fixed"] - fx["price_double"]).abs()
df = fx.merge(ref[["S", "sigma", "r", "T", "ref"]], on=["S", "sigma", "r", "T"])
df["err_tree"] = (df["price_double"] - df["ref"]).abs()
df["err_total"] = (df["price_fixed"] - df["ref"]).abs()
Ns = sorted(df["N"].unique())
Fs = sorted(df["F"].unique())
n_cases = df.groupby("N").size().iloc[0] // len(Fs)

g = df.groupby(["N", "F"])
summary = pd.DataFrame({
    "worst_fixed_err": g["err_fixed"].max(),
    "p95_fixed_err": g["err_fixed"].quantile(0.95),
    "median_fixed_err": g["err_fixed"].median(),
    "worst_total_err": g["err_total"].max(),
})
summary["passes"] = summary["worst_fixed_err"] <= FIXED_TOL
worst = df.loc[g["err_fixed"].idxmax()].set_index(["N", "F"])
summary["worst_case"] = worst.apply(lambda c: f"S={c.S:g} sigma={c.sigma:g} r={c.r:g} T={c['T']:g}", axis=1)
summary.to_csv(f"{OUT}/f_sweep_summary.csv")

# smallest F that passes AND every larger F also passes (errors are noisy, not monotone)
def robust_min_F(n):
    s = summary.loc[n, "passes"]
    for F in Fs:
        if s.loc[F:].all():
            return int(F)
    return None

F_by_N = {n: robust_min_F(n) for n in Ns}
N_DESIGN = 500                       # tree size carried forward
F_choice = 26                        # N = 500: grid-safe from F = 24; random check (panels E-F) shows why +2 bits

pd.set_option("display.width", 220)
print(summary.drop(columns="worst_case").unstack(0).round(7).to_string())
print("\nSmallest grid-safe F per N:", F_by_N, f" ->  chosen: N = {N_DESIGN}, F = {F_choice}")
if F_choice:
    print("\nAt the chosen F:")
    print(summary.xs(F_choice, level="F")[["worst_fixed_err", "worst_total_err", "worst_case"]].to_string())
    print("Word widths:", {k: v + F_choice for k, v in INT_BITS.items()})

# ---------- random-case check (optional file) ----------
RAND = "Data/random_check.csv"
rnd = None
if os.path.exists(RAND):
    rnd = pd.read_csv(RAND)
    rnd["err_fixed"] = (rnd["price_fixed"] - rnd["price_double"]).abs()
    rg = rnd.groupby("F")["err_fixed"]
    rand_summary = pd.DataFrame({
        "cases": rg.size(),
        "worst_random": rg.max(),
        "p99_random": rg.quantile(0.99),
        "fails_random": rg.apply(lambda e: int((e > FIXED_TOL).sum())),
    })
    rand_summary["worst_grid"] = [summary.loc[(N_DESIGN, F), "worst_fixed_err"] for F in rand_summary.index]
    rand_summary.to_csv(f"{OUT}/random_check_summary.csv")
    print(f"\nRandom-case check at N = {rnd['N'].iloc[0]} ({rnd['case'].nunique()} cases):")
    print(rand_summary.to_string())

# ---------- style ----------
INK, MUTED, GRID = "#1f2430", "#6b7280", "#e5e7eb"
COL = {Ns[0]: "#2563eb", Ns[-1]: "#0d9488"}
CORAL, AMBER = "#e11d48", "#d97706"
plt.rcParams.update({
    "font.family": "DejaVu Sans", "font.size": 10.5, "text.color": INK,
    "axes.edgecolor": MUTED, "axes.labelcolor": INK, "axes.titleweight": "bold",
    "axes.titlesize": 12, "axes.titlelocation": "left", "axes.spines.top": False,
    "axes.spines.right": False, "axes.grid": True, "grid.color": GRID,
    "grid.linewidth": 0.8, "xtick.color": MUTED, "ytick.color": MUTED,
    "legend.frameon": False, "figure.facecolor": "white",
})

rows = 3 if rnd is not None else 2
fig, axes = plt.subplots(rows, 2, figsize=(14, 5 * rows), layout="constrained")
fig.get_layout_engine().set(rect=(0, 0, 1, 1 - 0.7 / (5 * rows)), h_pad=0.08, w_pad=0.08)
(ax1, ax2), (ax3, ax4) = axes[0], axes[1]
fig.text(0.01, 1 - 0.15 / (5 * rows), "Choosing the fixed-point fraction width F", ha="left", va="top",
         fontsize=17, fontweight="bold")
fig.text(0.01, 1 - 0.5 / (5 * rows),
         f"Bit-accurate C++ model vs double CRR, {n_cases} cases per tree size, N = {', '.join(map(str, Ns))}  ·  "
         f"round-to-nearest, one rounding per node, stock price capped at 256",
         ha="left", color=MUTED, fontsize=10.5)

def mark_F(ax):
    if F_choice:
        ax.axvline(F_choice, color=AMBER, lw=1.3, ls=(0, (4, 3)), zorder=0)
        ax.text(F_choice + 0.2, 0.97, f"F = {F_choice}", transform=ax.get_xaxis_transform(),
                ha="left", va="top", color=AMBER, fontsize=10, fontweight="bold")

# A: error vs F
for n in Ns:
    s = summary.loc[n]
    ax1.semilogy(s.index, s["worst_fixed_err"], "o-", color=COL[n], lw=2.2, ms=5, label=f"N = {n}, worst case")
    ax1.semilogy(s.index, s["median_fixed_err"], ":", color=COL[n], lw=1.3, alpha=0.8, label=f"N = {n}, median")
F_mid = Fs[len(Fs) // 2]
ref_line = summary.loc[(Ns[0], F_mid), "worst_fixed_err"] * 3 * 2.0 ** (-(np.array(Fs) - F_mid))
ax1.semilogy(Fs, ref_line, color=MUTED, lw=1, ls=(0, (1, 2)), label="halves per extra bit")
ax1.axhline(FIXED_TOL, color=CORAL, lw=1.6, ls="--")
ax1.text(Fs[0], FIXED_TOL * 1.15, "target 10⁻⁵·K = 0.001", color=CORAL, va="bottom", fontsize=9.5)
mark_F(ax1)
ax1.set(title="A  ·  Rounding error falls about 2× per bit", xlabel="fractional bits F",
        ylabel="|fixed − double|", xticks=Fs[::2])
ax1.legend(loc="lower left", fontsize=8.5)

# B: pass/fail map
ys = list(range(len(Ns)))
for y, n in zip(ys, Ns):
    for F in Fs:
        ok = summary.loc[(n, F), "passes"]
        ax2.add_patch(plt.Rectangle((F - 0.45, y - 0.35), 0.9, 0.7, color="#0d9488" if ok else CORAL,
                                    alpha=0.85 if ok else 0.55, lw=0))
    if F_by_N[n]:
        ax2.annotate(f"safe from F = {F_by_N[n]}", (F_by_N[n] - 0.45, y + 0.42), fontsize=9.5,
                     color=INK, fontweight="bold")
ax2.set(xlim=(Fs[0] - 0.7, Fs[-1] + 0.7), ylim=(-0.7, len(Ns) - 0.2), yticks=ys,
        yticklabels=[f"N = {n}" for n in Ns], xticks=Fs[::2], xlabel="fractional bits F",
        title="B  ·  Pass (green) / fail (red) against 0.001, worst of all cases")
ax2.grid(False)
mark_F(ax2)
ax2.text(Fs[0] - 0.5, -0.62, "Errors are not monotonic in F, so the rule is: the smallest F where it and every larger F pass.",
         fontsize=8.5, color=MUTED)

# C: word widths vs F
for (name, ib), c in zip(INT_BITS.items(), ["#2563eb", "#7c3aed", "#0d9488"]):
    ax3.plot(Fs, [ib + F for F in Fs], "o-", ms=3.5, lw=2, color=c, label=f"{name}: {ib} + F bits")
ax3.axhline(25, color=MUTED, lw=1, ls="--")
ax3.axhline(18, color=MUTED, lw=1, ls=":")
ax3.text(Fs[-1], 25.4, "DSP48E1 A-port (25-bit signed)", ha="right", fontsize=8.5, color=MUTED)
ax3.text(Fs[-1], 18.4, "DSP48E1 B-port (18-bit signed)", ha="right", fontsize=8.5, color=MUTED)
mark_F(ax3)
if F_choice:
    for ib in INT_BITS.values():
        ax3.annotate(f"{ib + F_choice}", (F_choice, ib + F_choice), xytext=(6, -3),
                     textcoords="offset points", fontsize=9, fontweight="bold")
ax3.set(title="C  ·  Hardware cost: word width grows 1 bit per F", xlabel="fractional bits F",
        ylabel="total bits per number", xticks=Fs[::2])
ax3.legend(loc="upper left", fontsize=8.5)

# D: end-to-end budget at the chosen F
Fd = F_choice or Fs[-1]
sub = df[df["F"] == Fd]
tree_w = sub.groupby("N")["err_tree"].max()
fix_w = sub.groupby("N")["err_fixed"].max()
tot_w = sub.groupby("N")["err_total"].max()
x = np.arange(len(Ns))
ax4.bar(x - 0.2, tree_w.values, 0.38, color="#93c5fd", label="tree error |double − QuantLib|")
ax4.bar(x + 0.2, tot_w.values, 0.38, color="#2563eb", label=f"total error |fixed − QuantLib| at F = {Fd}")
for i, n in enumerate(Ns):
    ax4.text(x[i] + 0.2, tot_w[n], f"{tot_w[n]:.4f}", ha="center", va="bottom", fontsize=9.5, fontweight="bold")
    ax4.text(x[i] - 0.2, tree_w[n], f"{tree_w[n]:.4f}", ha="center", va="bottom", fontsize=9, color=MUTED)
    ax4.text(x[i], -0.0009, f"fixed-point part: {fix_w[n]:.1e}", ha="center", va="top", fontsize=8.5, color=MUTED)
ax4.axhline(TOTAL_TOL, color=CORAL, lw=1.6, ls="--")
ax4.text(x[-1] + 0.45, TOTAL_TOL * 1.01, "target 10⁻⁴·K = 0.01", color=CORAL, ha="right", va="bottom", fontsize=9.5)
ax4.set(xticks=x, xticklabels=[f"N = {n}" for n in Ns], ylim=(0, TOTAL_TOL * 1.3),
        ylabel="worst |error| over all cases",
        title=f"D  ·  End-to-end error budget at F = {Fd}")
ax4.legend(loc="upper right", fontsize=8.5)

if rnd is not None:
    ax5, ax6 = axes[2]
    Fr = list(rand_summary.index)
    cols = {F: c for F, c in zip(Fr, ["#e11d48", "#d97706", "#0d9488", "#2563eb", "#7c3aed"])}
    n_r = rnd["case"].nunique()

    # E: how many random cases exceed each error level
    for F in Fr:
        e = np.sort(rnd.loc[rnd["F"] == F, "err_fixed"].values)[::-1]
        frac = np.arange(1, len(e) + 1) / len(e)
        ax5.loglog(e, frac, lw=2.2, color=cols[F],
                   label=f"F = {F}: worst {e[0]:.5f}, {rand_summary.loc[F, 'fails_random']} fail")
    ax5.axvline(FIXED_TOL, color=CORAL, lw=1.6, ls="--")
    ax5.text(FIXED_TOL * 1.08, 0.5, "target\n0.001", color=CORAL, fontsize=9.5, va="center")
    ax5.set_xlim(1e-6, 2.5e-3)
    ax5.set(title=f"E  ·  {n_r} random cases at N = {N_DESIGN}: who crosses the target?",
            xlabel="|fixed − double|", ylabel="fraction of cases with error ≥ x")
    ax5.legend(loc="lower left", fontsize=9)

    # F: grid worst vs random worst
    x = np.arange(len(Fr))
    ax6.bar(x - 0.2, rand_summary["worst_grid"], 0.38, color="#93c5fd", label=f"180-case grid (worst)")
    ax6.bar(x + 0.2, rand_summary["worst_random"], 0.38, color=[cols[F] for F in Fr],
            label=f"{n_r} random cases (worst)")
    for i, F in enumerate(Fr):
        g_w, r_w = rand_summary.loc[F, "worst_grid"], rand_summary.loc[F, "worst_random"]
        ax6.text(x[i] - 0.2, g_w, f"{g_w:.5f}", ha="center", va="bottom", fontsize=9, color=MUTED)
        ax6.text(x[i] + 0.2, r_w, f"{r_w:.5f}", ha="center", va="bottom", fontsize=9.5, fontweight="bold")
        verdict = "fails" if r_w > FIXED_TOL else f"passes, {FIXED_TOL / r_w:.1f}× margin"
        ax6.text(x[i], -0.00012, verdict, ha="center", va="top", fontsize=9,
                 color=CORAL if r_w > FIXED_TOL else "#0d9488", fontweight="bold")
    ax6.axhline(FIXED_TOL, color=CORAL, lw=1.6, ls="--")
    ax6.text(x[-1] + 0.45, FIXED_TOL * 1.02, "target 0.001", color=CORAL, ha="right", va="bottom", fontsize=9.5)
    ax6.set(xticks=x, xticklabels=[f"F = {F}" for F in Fr], ylim=(0, max(FIXED_TOL, rand_summary["worst_random"].max()) * 1.25),
            ylabel="worst |fixed − double|",
            title="F  ·  The grid underestimates the worst case")
    from matplotlib.patches import Patch
    ax6.legend(handles=[Patch(color="#93c5fd", label="180-case grid (worst)"),
                        Patch(color="#4b5563", label=f"{n_r} random cases (worst), coloured by F")],
               loc="upper right", fontsize=9)

plt.savefig(f"{OUT}/f_sweep.png", dpi=200)
plt.savefig(f"{OUT}/f_sweep.pdf")
print(f"\nsaved {OUT}/f_sweep.png, f_sweep.pdf and f_sweep_summary.csv")
