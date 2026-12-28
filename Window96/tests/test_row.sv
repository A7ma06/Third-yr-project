// Simulation only. Supply the missing controller and edge inputs from a file.
// Load one group of six before issuing its columns. No overlap with loading.
module test_row;
    logic clk=0, odd=0, first=0, we=0;
    logic signed [17:0] Q,c;
    logic [4:0] waddr, raddr;
    logic [32:0] wdata; wire [32:0] v[0:97];
    logic [6:0] wlane;
    logic [32:0] payoff[0:5][0:193], expected[0:5];
    logic signed [17:0] qs[0:5], cs[0:5];
    logic [32:0] bottom, top;
    assign v[0]=bottom;
    assign v[97]=top;

    genvar g; generate for (g=0; g<96; g++) begin: row
        lane u(.clk, .odd, .Q, .c, .first, .V_below(v[g]), .V_above(v[g+2]),
               .we(we && wlane==g), .waddr, .wdata, .raddr, .V(v[g+1]));
    end endgenerate
    task automatic clock_once;
        begin #1; clk=1; #1; clk=0; end
    endtask
    integer group_id, j, i, t, parity, hits=0, addr, base;
    logic [32:0] data[0:23639];
    initial begin
        $readmemh("build/vectors.txt",data);
        for (group_id=0; group_id<20; group_id++) begin
            we=1;
            for (j=0; j<6; j++) begin
                base=(6*group_id+j)*197;
                qs[j]=data[base][17:0];
                cs[j]=data[base+1][17:0];
                expected[j]=data[base+2];
                for (i=0;i<194;i++) payoff[j][i]=data[base+3+i];
                for (parity=0; parity<2; parity++) begin
                    waddr=(group_id%2)*16+parity*8+j;
                    for (i=0; i<96; i++) begin
                        wlane=i;
                        wdata=payoff[j][1+2*i+parity];
                        clock_once();
                    end
                end
            end
            we=0;
            // Stages 1, 2, 5 and 6 consume tags 0, 1, 4 and 5 clocks apart.
            for (t=0;t<501*6+5;t++) begin
                j=t%6;
                odd=(t/6)%2;
                bottom=payoff[j][0];
                top=payoff[j][193];
                Q=qs[(t+5)%6];
                c=cs[(t+5)%6];
                first=(t>=4 && t<10);
                addr=(t>=4)?t-4:0;
                raddr=(group_id%2)*16+((addr/6)%2)*8+addr%6;
                clock_once();
                if (t>=3005) begin
                    j=t-3005;
                    if (v[49]!==expected[j])
                        $fatal(1,"group %d slot %d got %d expected %d",group_id,j,v[49],expected[j]);
                    hits=hits+1;
                end
            end
        end
        $display("PASS %0d prices. 96 lane instances, six interleaved jobs, two alternating banks.",hits);
        $finish;
    end
endmodule
