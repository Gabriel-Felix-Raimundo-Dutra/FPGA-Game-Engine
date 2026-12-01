// Synchronous FIFO, M9K-friendly. dout is registered: valid the cycle after rd_en.
module cmd_fifo #(parameter AW = 10, parameter DW = 32) (
    input              clk,
    input              rst_n,
    input              wr_en,
    input  [DW-1:0]    din,
    output             full,
    input              rd_en,
    output reg [DW-1:0] dout,
    output             empty
);
    reg [DW-1:0] mem [0:(1<<AW)-1];
    reg [AW:0]   wptr, rptr;

    assign empty = (wptr == rptr);
    assign full  = (wptr[AW] != rptr[AW]) && (wptr[AW-1:0] == rptr[AW-1:0]);

    always @(posedge clk) begin
        if (wr_en && !full) mem[wptr[AW-1:0]] <= din;
        if (rd_en && !empty) dout <= mem[rptr[AW-1:0]];
    end

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            wptr <= 0; rptr <= 0;
        end else begin
            if (wr_en && !full)  wptr <= wptr + 1'b1;
            if (rd_en && !empty) rptr <= rptr + 1'b1;
        end
    end
endmodule
