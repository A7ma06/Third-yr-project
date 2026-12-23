# 200 MHz target: if timing passes here, 100-150 MHz is comfortable
create_clock -period 5.000 -name clk [get_ports clk]
