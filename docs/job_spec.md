# Pricing-job specification

The contract between the laptop (C++ host) and the FPGA pricing engine. The RTL, the host's UDP code and the
cocotb testbenches are all built against this document. Version 1, December 2026 (M1).

## 1. Who computes what

| Step | Where | Arithmetic |
|---|---|---|
| Choose the contract: K, σ, r, T, N | Laptop | — |
| Compute u, u², pu, pd **once per contract** | Laptop | `double` |
| Compute S0 = S·dᴺ **for every spot-price update** | Laptop | `double` |
| Quantise all of them: `q(x) = round(x · 2^F)` | Laptop | `double` → integer |
| Walk the tree, return V₀ | FPGA | unsigned fixed point only |
| Convert the result: `price = V₀ / 2^F` | Laptop | integer → `double` |

The FPGA never sees a real number. For a stream of spot-price updates on one contract, only `S0q` changes
between requests; `U`, `U2`, `PU`, `PD`, `Kq` and `N` are reused.

## 2. Number formats

Fixed point with **F = 26** fractional bits. `ONE = 2^26`.

| Signal | Meaning | Range | Integer bits | Width |
|---|---|---|---|---|
| `Kq` | strike | K < 128 | 7 | 33 |
| `V` | put value | 0 ≤ V ≤ K | 7 | 33 |
| `S0q`, `ST` | stock price, capped at `CAP = 256 · ONE` | 0 ≤ ST ≤ 256 | 9 | 35 |
| `U`, `U2` | up factor u, u² | 1 < u, u² < 2 | 1 | 27 |
| `PU`, `PD` | discounted weights | 0 < pu, pd < 1 | 1 | 27 |

## 3. Messages (UDP payload, big-endian, fields byte-aligned)

### 3.1 Price request: laptop → FPGA (40 bytes)

| Offset | Size | Field | Notes |
|---|---|---|---|
| 0 | 1 | `msg_type` | `0x01` = PRICE_REQUEST |
| 1 | 1 | `version` | `0x01` |
| 2 | 4 | `request_id` | chosen by the laptop, echoed in the result |
| 6 | 2 | `N` | tree steps, 1 … 500 |
| 8 | 8 | `S0q` | 35 bits used |
| 16 | 4 | `U` | 27 bits used |
| 20 | 4 | `U2` | 27 bits used |
| 24 | 4 | `PU` | 27 bits used |
| 28 | 4 | `PD` | 27 bits used |
| 32 | 8 | `Kq` | 33 bits used |

### 3.2 Acknowledge: laptop → FPGA (6 bytes)

| Offset | Size | Field | Notes |
|---|---|---|---|
| 0 | 1 | `msg_type` | `0x02` = ACK |
| 1 | 1 | `version` | `0x01` |
| 2 | 4 | `request_id` | the result being acknowledged |

### 3.3 Price result: FPGA → laptop (20 bytes)

| Offset | Size | Field | Notes |
|---|---|---|---|
| 0 | 1 | `msg_type` | `0x81` = PRICE_RESULT |
| 1 | 1 | `version` | `0x01` |
| 2 | 4 | `request_id` | copied from the request |
| 6 | 1 | `status` | see §4 |
| 7 | 1 | — | padding, `0x00` |
| 8 | 8 | `price_raw` | V₀, 33 bits used; 0 unless status is OK |
| 16 | 4 | `cycles` | engine clock cycles from start to done; 0 unless status is OK |

## 4. Status codes

| Code | Name | Meaning |
|---|---|---|
| 0 | OK | `price_raw` and `cycles` are valid |
| 1 | BUSY | rejected: the engine is running a job or holding an unacknowledged result |
| 2 | INVALID | rejected: a field is outside the ranges in §5 |

## 5. Input checks (done by the FPGA before starting)

A request is INVALID if any of these hold:
- `N = 0` or `N > 500` (the row buffers hold 501 entries)
- `S0q = 0` or `S0q > CAP`
- `U ≤ ONE` or `U2 ≤ ONE` (u must be greater than 1)
- `PU + PD > ONE` (the discounted weights sum to e^(−rΔt) ≤ 1)
- `Kq ≥ 2^33`
- `version ≠ 0x01`

Within these ranges no intermediate value can overflow its width (§2), so there is no separate overflow status.
The laptop additionally restricts inputs to the tested range: S 80–120, σ 0.1–0.4, r 0–0.1, T 0.25–1, K = 100.

## 6. Behaviour

The job controller has three states:

```
IDLE ──valid request──► BUSY ──engine done──► HOLD ──ACK with matching ID──► IDLE
```

| Situation | Response |
|---|---|
| Valid request in IDLE | Start the engine; no reply until done |
| Invalid request in IDLE | Reply INVALID immediately; stay IDLE |
| Engine finishes | Send PRICE_RESULT (OK); move to HOLD and keep the result |
| Any request in BUSY or HOLD with a **different** ID | Reply BUSY; the current job and held result are unaffected |
| Request in HOLD with the **same** ID as the held result | Resend the held result (no recomputation): this is how lost results are recovered |
| Request in BUSY with the **same** ID as the running job | Ignore; the result will follow |
| ACK in HOLD with matching ID | Clear the result; go to IDLE |
| ACK with any other ID, or in any other state | Ignore |
| Reset (button or power-up) | Cancel any job, clear any held result, go to IDLE; no message is sent |

**Laptop side:** if no result arrives within a timeout (initially 10 ms), resend the same request with the same ID,
up to 3 times, then report a failure. A reset on the FPGA therefore appears to the laptop as a timeout followed by a
fresh computation. Request IDs increase by one per new request, so a late duplicate result can be recognised and dropped.

## 7. Arithmetic contract

The engine must reproduce `price_fixed_raw()` in `Tree.cpp` **bit for bit**:
1. Expiry row: `ST[0] = S0q`; for j ≥ 1, `ST[j] = min(mul(ST[j−1], U2), CAP)`; `V[j] = (Kq > ST[j]) ? Kq − ST[j] : 0`.
2. For each column i = N−1 … 0 and j = 0 … i:
   - `ST[j] = min(mul(ST[j], U), CAP)`
   - `hold = (PU·V[j+1] + PD·V[j] + 2^(F−1)) >> F`: both products summed at full width, rounded **once**
   - `ex = (Kq > ST[j]) ? Kq − ST[j] : 0`: compare first, never subtract into a negative unsigned value
   - `V[j] = max(hold, ex)`
3. `price_raw = V[0]`.

Here `mul(a, b) = (a·b + 2^(F−1)) >> F` (round to nearest, ties up). All products are at most 62 bits before rounding.

## 8. What is deliberately left out

- Lane count and memory layout: an internal design choice (see the lane estimate). This interface does not change with it.
- Ethernet, IP and UDP addresses and ports: set in the reused networking RTL.
- More than one contract in flight: one job at a time, by design.
