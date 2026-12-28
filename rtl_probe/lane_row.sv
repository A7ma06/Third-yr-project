// Vivado test wrapper: LANES lanes wired to their neighbours, all inputs registered.
// Not the real engine: there is no column counter or result output logic here.
module lane_row #(
    parameter int LANES  = 1,
    parameter int WE_REG = 0      // 1 = extra register on the payoff write select (fixes the slowest path)
) (
    input  logic               clk,
    input  logic               odd, first, we,
    input  logic signed [17:0] Q, c,
    input  logic        [6:0]  wlane,
    input  logic        [4:0]  waddr, raddr,
    input  logic        [32:0] wdata, V_bottom, V_top,
    output logic        [32:0] V_out
);
    logic               odd_r, first_r, we_r;
    logic signed [17:0] Q_r, c_r;
    logic        [6:0]  wlane_r;
    logic        [4:0]  waddr_r, raddr_r;
    logic        [32:0] wdata_r, bottom_r, top_r;
    logic        [32:0] V [0:LANES+1];    // 0 and LANES+1 are the outside neighbours

    always_ff @(posedge clk) begin
        odd_r   <= odd;    first_r <= first;  we_r    <= we;
        Q_r     <= Q;      c_r     <= c;      wlane_r <= wlane;
        waddr_r <= waddr;  raddr_r <= raddr;  wdata_r <= wdata;
        bottom_r <= V_bottom;  top_r <= V_top;
        V_out   <= V[LANES/2 + 1];
    end

    assign V[0]       = bottom_r;
    assign V[LANES+1] = top_r;

    // Payoff write: decode the lane number, then register it if WE_REG = 1
    logic [LANES-1:0] we_lane, we_use;
    logic      [4:0]  waddr_use;
    logic      [32:0] wdata_use;

    always_comb for (int i = 0; i < LANES; i++) we_lane[i] = we_r && (wlane_r == i);

    genvar n;
    generate
        if (WE_REG) begin : g_we
            always_ff @(posedge clk) begin
                we_use <= we_lane;  waddr_use <= waddr_r;  wdata_use <= wdata_r;
            end
        end else begin : g_no
            assign we_use = we_lane;
            assign waddr_use = waddr_r;
            assign wdata_use = wdata_r;
        end

        for (n = 0; n < LANES; n++) begin : g
            lane u (.clk(clk), .odd(odd_r), .Q(Q_r), .c(c_r), .first(first_r),
                    .V_below(V[n]), .V_above(V[n+2]),
                    .we(we_use[n]), .waddr(waddr_use), .wdata(wdata_use),
                    .raddr(raddr_r), .V(V[n+1]));
        end
    endgenerate
endmodule
