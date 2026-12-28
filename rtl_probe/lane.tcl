# Run from this folder:
#   vivado -mode batch -source lane.tcl                 (1 lane)
#   vivado -mode batch -source lane.tcl -tclargs 96     (96 lanes)
# Out-of-context synthesis, place and route on the Nexys Video part at 200 MHz.
set part  xc7a200tsbg484-1
set lanes 1
if {$argc > 0} { set lanes [lindex $argv 0] }
set out reports/lane_$lanes
file mkdir $out

read_verilog -sv {../Window96/tests/lane.sv lane_row.sv}
read_xdc -mode out_of_context probe.xdc
synth_design -top lane_row -generic LANES=$lanes -part $part -mode out_of_context
opt_design
place_design
phys_opt_design
route_design

report_utilization    -file $out/utilization.txt
report_timing_summary -file $out/timing.txt
report_timing -setup -max_paths 5 -file $out/worst_paths.txt

set setup [get_property SLACK [get_timing_paths -max_paths 1 -setup]]
set hold  [get_property SLACK [get_timing_paths -max_paths 1 -hold]]
set dsp   [llength [get_cells -hierarchical -filter {REF_NAME == DSP48E1}]]
puts "=========================================="
puts "Lanes               : $lanes"
puts "DSP48E1 slices used : $dsp  (aim: [expr {2 * $lanes}])"
puts "Worst setup slack   : $setup ns at 5.000 ns (200 MHz)"
puts "Worst hold slack    : $hold ns"
if {$setup >= 0 && $hold >= 0} { puts "200 MHz             : PASS" } else { puts "200 MHz             : FAIL" }
puts "Setup-limited clock : [format %.0f [expr {1000.0 / (5.0 - $setup)}]] MHz"
puts "=========================================="
