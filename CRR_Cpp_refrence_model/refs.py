import QuantLib as ql, itertools, csv, os

os.chdir(os.path.dirname(os.path.abspath(__file__)))
os.makedirs("Data", exist_ok=True)

today = ql.Date(23, 11, 2026)
ql.Settings.instance().evaluationDate = today
dc = ql.Thirty360(ql.Thirty360.BondBasis)   # makes 3 months exactly 0.25 years

def ql_price(S, K, r, sigma, months, grid):
    spot = ql.QuoteHandle(ql.SimpleQuote(S))
    rate = ql.YieldTermStructureHandle(ql.FlatForward(today, r, dc))
    div  = ql.YieldTermStructureHandle(ql.FlatForward(today, 0.0, dc))
    vol  = ql.BlackVolTermStructureHandle(ql.BlackConstantVol(today, ql.NullCalendar(), sigma, dc))
    proc = ql.BlackScholesMertonProcess(spot, div, rate, vol)
    expiry = today + ql.Period(months, ql.Months)
    opt = ql.VanillaOption(ql.PlainVanillaPayoff(ql.Option.Put, K),
                           ql.AmericanExercise(today, expiry))
    opt.setPricingEngine(ql.FdBlackScholesVanillaEngine(proc, grid, grid))
    return opt.NPV()

with open("Data/refs.csv", "w", newline="") as f:
    w = csv.writer(f)
    w.writerow(["S", "sigma", "r", "T", "ref", "change_2000_to_4000"])
    for S, sigma, r, months in itertools.product([80, 90, 100, 110, 120], [0.1, 0.2, 0.3, 0.4],
                                                 [0.0, 0.05, 0.1], [3, 6, 12]):
        p2000 = ql_price(S, 100, r, sigma, months, 2000)
        p4000 = ql_price(S, 100, r, sigma, months, 4000)
        w.writerow([S, sigma, r, months / 12, p4000, abs(p4000 - p2000)])
print("wrote Data/refs.csv")
