# Project notes

[Overview](../README.md) · [Architecture](architecture.md) · [Results](../RESULTS.md)

## Research question

How do fixed-point precision and parallelism affect pricing accuracy, latency and throughput for an American put on a Nexys Video FPGA? The primary comparison uses single-thread C++ with the same contracts and error limits. A second experiment asks whether [multiple engines on the KR260](architecture.md#kr260-throughput-model) could exceed the measured eight-core throughput on large batches. The Nexys Video remains the first hardware target.

## Energy comparison

Replay the same batches with the same contract, accuracy threshold and number of valid replies. Compare one CPU core, eight CPU cores and the host driving the FPGA. Record elapsed time and energy over the same interval from request submission to the last checked reply. Keep the mains-powered host in the same charge state and include the board supply once in the FPGA total.

Report correct prices per second, average watts and correct prices per joule (throughput divided by average watts). Record idle power separately and label any component-only estimates. A Vivado power estimate alone cannot establish a system-level efficiency advantage. There are no measured power results yet.

## Design history

The [original full-tree implementation](../CRR_Cpp_refrence_model/Tree.cpp) updates stock prices while walking back through the tree. The [M1 freeze](M1_freeze.md) and [job specification](job_spec.md) describe that design. Its request fields and fixed-point test vectors belong to that version.

Window96 replaces the per-node stock update with a table of exercise values. The proposed host interface loads contract parameters once, then sends spot updates with request IDs. The revised contract format and the change from the original lane-count study remain subject to review.

## Review targets

- **13 December 2026** · Original numerical design recorded in M1.
- **17 January 2027** · Verify the pricing RTL against the integer model, including arithmetic, complete trees, resets and job sequencing.
- **14 February 2027** · Integrate and test one engine on the board. Record timing and resources for the complete design.
- **28 February 2027** · Measure batch throughput and single-request latency. Report host processing, FPGA computation and communication separately.
- **28 March 2027** · Complete the report, supporting data and reproducibility checks.

## References

1. J. C. Cox, S. A. Ross and M. Rubinstein, "Option pricing: A simplified approach," *J. Financial Economics*, 7(3), 1979.
2. A. Tavakkoli and D. B. Thomas, "Low-latency option pricing using systolic binomial trees," *Proc. FPT*, 2014.
3. Q. Jin, W. Luk and D. B. Thomas, "On comparing financial option price solvers on FPGA," *Proc. FCCM*, 2011.
4. [QuantLib](https://www.quantlib.org), the open-source library for quantitative finance.
5. Digilent, *Nexys Video FPGA Board Reference Manual*.

## Development notes

AI assistance was used for the original analysis and plotting scripts, the Window96 C++ models, benchmark and simulation harness, and the documentation. The [results](../RESULTS.md) link to the data and describe the limits of each test.
