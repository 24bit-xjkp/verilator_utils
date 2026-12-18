module error_handle (
    input  logic clk,
    input  logic rst,
    input  logic in,
    output logic out
);
    logic has_been_reset;

    initial begin
        has_been_reset = 0;
    end

    always @(posedge clk) begin
        if (rst) begin
            has_been_reset <= 1;
            out            <= 0;
        end else begin
            out <= in;
        end
    end

    in_must_be_high :
    assert property (@(posedge clk) disable iff (!has_been_reset) in)
    else $error("Signal `in` is not high.");
endmodule
