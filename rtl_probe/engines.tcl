# In the Vivado Tcl shell, from this folder:
#   source engines.tcl                     (3 engines)
#   set engines 2 ; source engines.tcl     (any other number)
# Out-of-context synthesis, place and route on the Nexys Video part at 200 MHz, 96 lanes per engine.
if {![info exists engines]} { set engines 3 }
set part  xc7a200tsbg484-1
set width 96
set out   reports/engines_$engines
catch {close_project}
file mkdir $out

read_verilog -sv {../Window96/tests/lane.sv lane_row.sv engines.sv}
read_xdc -mode out_of_context probe.xdc
synth_design -top engines -generic ENGINES=$engines -generic LANES=$width -part $part -mode out_of_context
opt_design
place_design
phys_opt_design
route_design

# If it just misses, let Vivado have one more go at the slow paths
if {[get_property SLACK [get_timing_paths -max_paths 1 -setup]] < 0} { phys_opt_design }

report_utilization    -file $out/utilization.txt
report_timing_summary -file $out/timing.txt
report_timing -setup -max_paths 20 -file $out/worst_paths.txt

set setup [get_property SLACK [get_timing_paths -max_paths 1 -setup]]
set hold  [get_property SLACK [get_timing_paths -max_paths 1 -hold]]
set dsp   [llength [get_cells -hierarchical -filter {REF_NAME == DSP48E1}]]
set mhz   [expr {1000.0 / (5.0 - $setup)}]
puts "=========================================="
puts "Engines x lanes     : $engines x $width"
puts "DSP48E1 slices used : $dsp of 740  (aim: [expr {2 * $engines * $width}])"
puts "Worst setup slack   : $setup ns at 5.000 ns (200 MHz)"
puts "Worst hold slack    : $hold ns"
if {$setup >= 0 && $hold >= 0} { puts "200 MHz             : PASS" } else { puts "200 MHz             : FAIL" }
puts "Setup-limited clock : [format %.0f $mhz] MHz"
puts "=========================================="
