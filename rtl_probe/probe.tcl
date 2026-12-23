# Run from this folder:  vivado -mode batch -source probe.tcl
# Out-of-context synthesis + implementation of one multiplier on the Nexys Video part.
set part xc7a200tsbg484-1
file mkdir reports
read_verilog -sv mult_probe.sv
read_xdc -mode out_of_context probe.xdc
synth_design -top mult_probe -part $part -mode out_of_context
opt_design
place_design
route_design
report_utilization     -file reports/utilization.txt
report_timing_summary  -file reports/timing.txt
set wns [get_property SLACK [get_timing_paths -max_paths 1 -nworst 1 -setup]]
set dsp [llength [get_cells -hierarchical -filter {REF_NAME == DSP48E1}]]
puts "=========================================="
puts "DSP48E1 slices used : $dsp"
puts "Worst setup slack   : $wns ns at 5.000 ns (200 MHz)"
puts "Estimated Fmax      : [format %.0f [expr {1000.0 / (5.0 - $wns)}]] MHz"
puts "=========================================="
