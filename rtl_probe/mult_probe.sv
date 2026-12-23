// Synthesis probe for the lane estimate (O1.3): one unsigned 35 x 27 multiply, as used for ST*U at F = 26.
// Registered inputs and STAGES output registers so Vivado can pack them into the DSP48E1 pipeline.
// Reports: DSP slices per multiply (DSP_PER_MUL) and the clock it closes at (Fmax).
module mult_probe #(
    parameter int WA     = 33,   // ST width
    parameter int WB     = 24,   // U width
    parameter int STAGES = 4     // product pipeline depth (P_MUL in lane_model.py)
) (
    input  logic                 clk,
    input  logic [WA-1:0]        a,
    input  logic [WB-1:0]        b,
    output logic [WA+WB-1:0]     p
);
    logic [WA-1:0]    a_r;
    logic [WB-1:0]    b_r;
    logic [WA+WB-1:0] pipe [STAGES];

    always_ff @(posedge clk) begin
        a_r     <= a;
        b_r     <= b;
        pipe[0] <= a_r * b_r;
        for (int i = 1; i < STAGES; i++) pipe[i] <= pipe[i-1];
    end

    assign p = pipe[STAGES-1];
endmodule
