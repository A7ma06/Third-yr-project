// Vivado test: ENGINES separate rows of LANES lanes on one chip.
// Each engine has its own inputs so Vivado cannot merge them into one.
module engines #(
    parameter int ENGINES = 3,
    parameter int LANES   = 96
) (
    input  logic                      clk,
    input  logic [ENGINES-1:0]        odd, first, we,
    input  logic [ENGINES-1:0][17:0]  Q, c,
    input  logic [ENGINES-1:0][6:0]   wlane,
    input  logic [ENGINES-1:0][4:0]   waddr, raddr,
    input  logic [ENGINES-1:0][32:0]  wdata, V_bottom, V_top,
    output logic [ENGINES-1:0][32:0]  V_out
);
    genvar e;
    generate
        for (e = 0; e < ENGINES; e++) begin : eng
            lane_row #(.LANES(LANES), .WE_REG(1)) row (
                .clk(clk), .odd(odd[e]), .first(first[e]), .we(we[e]),
                .Q(Q[e]), .c(c[e]), .wlane(wlane[e]), .waddr(waddr[e]), .raddr(raddr[e]),
                .wdata(wdata[e]), .V_bottom(V_bottom[e]), .V_top(V_top[e]), .V_out(V_out[e]));
        end
    endgenerate
endmodule
