module rand_reset (
    input  logic        clk,
    input  logic        rst,
    output logic [15:0] out
);
    always_ff @(posedge clk) begin
        if (rst) begin
            out <= 0;
        end
    end
endmodule
