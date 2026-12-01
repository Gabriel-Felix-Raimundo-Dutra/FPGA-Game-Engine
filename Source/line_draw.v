// Bresenham line rasterizer, all octants, one pixel per clock
module line_draw (
    input             clk,
    input             rst_n,
    input             start,          // one-cycle pulse, ignored while busy
    input      [7:0]  x0, y0, x1, y1,
    output reg        busy,
    output reg        pix_we,         // pixel strobe
    output reg [7:0]  pix_x, pix_y
);
    reg signed [9:0]  x, y, xe, ye;
    reg signed [9:0]  adx;            // |dx|
    reg signed [9:0]  ady;            // -|dy|
    reg signed [9:0]  sx, sy;         // step direction
    reg signed [10:0] err;

    wire signed [9:0] ix0 = {2'b00, x0};
    wire signed [9:0] iy0 = {2'b00, y0};
    wire signed [9:0] ix1 = {2'b00, x1};
    wire signed [9:0] iy1 = {2'b00, y1};
    wire signed [9:0] dx  = ix1 - ix0;
    wire signed [9:0] dy  = iy1 - iy0;

    wire signed [9:0] i_adx = (dx < 0) ? -dx : dx;
    wire signed [9:0] i_ady = (dy > 0) ? -dy : dy;
    wire signed [9:0] i_sx  = (ix0 < ix1) ? 10'sd1 : -10'sd1;
    wire signed [9:0] i_sy  = (iy0 < iy1) ? 10'sd1 : -10'sd1;

    wire signed [10:0] e2   = err <<< 1;
    wire               stepx = (e2 >= ady);
    wire               stepy = (e2 <= adx);
    wire signed [10:0] err_n = err + (stepx ? ady : 10'sd0)
                                   + (stepy ? adx : 10'sd0);

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            busy <= 1'b0; pix_we <= 1'b0;
            pix_x <= 8'd0; pix_y <= 8'd0;
            x <= 0; y <= 0; xe <= 0; ye <= 0;
            adx <= 0; ady <= 0; sx <= 0; sy <= 0; err <= 0;
        end else begin
            pix_we <= 1'b0;
            if (!busy) begin
                if (start) begin
                    x <= ix0; y <= iy0; xe <= ix1; ye <= iy1;
                    adx <= i_adx; ady <= i_ady;
                    sx <= i_sx;   sy <= i_sy;
                    err <= i_adx + i_ady;
                    busy <= 1'b1;
                end
            end else begin
                pix_we <= 1'b1;
                pix_x  <= x[7:0];
                pix_y  <= y[7:0];
                if (x == xe && y == ye) begin
                    busy <= 1'b0;
                end else begin
                    if (stepx) x <= x + sx;
                    if (stepy) y <= y + sy;
                    err <= err_n;
                end
            end
        end
    end
endmodule
