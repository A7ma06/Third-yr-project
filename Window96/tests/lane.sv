// One lane of the 96-lane engine: works out one tree node per clock.
//   avg  = (Vu + Vd) / 2
//   hold = avg + Q*(Vu - Vd) - c*avg
//   V    = max(hold, payoff)
// Q = disc*(p - 0.5), 22 fractional bits.   c = 1 - disc, 29 fractional bits.
// V and payoff are unsigned with 26 fractional bits.
// 6 register stages from V back to V, so 6 prices share the lane.
module lane (
    input  logic               clk,
    input  logic               odd,       // 1 = working on an odd column
    input  logic signed [17:0] Q, c,      // one clock after odd
    input  logic               first,     // four clocks after odd: 1 = last column of the tree, V = payoff
    input  logic        [32:0] V_below,   // V of the lane below (lower stock price)
    input  logic        [32:0] V_above,   // V of the lane above (higher stock price)
    input  logic               we,        // payoff write
    input  logic        [4:0]  waddr,     // {bank, odd, price 0-5}
    input  logic        [32:0] wdata,
    input  logic        [4:0]  raddr,     // four clocks after odd
    output logic        [32:0] V
);
    (* ram_style = "distributed" *) logic [32:0] payoff_mem [0:31];

    logic        [32:0] Vu, Vd, hold, payoff;
    logic signed [24:0] diff;
    logic        [33:0] sum1, sum2, sum3;
    logic signed [17:0] Q_r, c_r;
    logic signed [42:0] prod_Q, prod_c;   // both have 44 fractional bits
    logic signed [47:0] corr;
    logic        [35:0] hold2;            // 2*hold + 1, the +1 rounds to nearest

    assign hold2 = {2'b0, sum3} + {{5{corr[47]}}, corr[47:17]} + 36'd1;

    always_ff @(posedge clk) begin
        if (we) payoff_mem[waddr] <= wdata;

        // 1: pick the up and down neighbours
        Vu <= odd ? V_above : V;
        Vd <= odd ? V       : V_below;

        // 2: difference (22 fractional bits) and sum
        diff <= $signed(Vu[28:4]) - $signed(Vd[28:4]);
        sum1 <= Vu + Vd;
        Q_r  <= Q;
        c_r  <= c;

        // 3: the two multiplies, one DSP each
        prod_Q <= diff * Q_r;
        prod_c <= $signed({1'b0, sum1[33:12]}) * c_r;
        sum2   <= sum1;

        // 4: join the two corrections
        corr <= prod_Q - prod_c;
        sum3 <= sum2;

        // 5: hold value, and read the payoff
        hold   <= first ? 33'd0 : hold2[33:1];
        payoff <= payoff_mem[raddr];

        // 6: early-exercise check
        V <= (hold > payoff) ? hold : payoff;
    end
endmodule
