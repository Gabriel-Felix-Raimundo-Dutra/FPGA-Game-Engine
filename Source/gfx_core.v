// Command processor, double-buffered 256x192 2bpp framebuffer, 4-entry palette
module gfx_core (
    input             clk,
    input             rst_n,
    input             cmd_wr,
    input      [31:0] cmd_din,
    output            cmd_full,
    output            gpu_idle,        // 1 = GPU ociosa em S_FETCH com FIFO vazia
    input             vsync_pulse,     // one clk pulse at start of vblank
    input      [15:0] scan_addr,       // {y[7:0], x[7:0]}
    output     [11:0] scan_rgb         // RGB444
);
    localparam OP_CLEAR = 2'd0, OP_POLY = 2'd1, OP_PRESENT = 2'd2, OP_SETPAL = 2'd3;

    localparam W = 256, H = 192, NPIX = W*H;   // 49152 pixels

    localparam S_FETCH = 4'd0, S_DECODE = 4'd1, S_CLEAR = 4'd2, S_WAIT_VS = 4'd3,
               S_PT_FETCH = 4'd4, S_PT_DECODE = 4'd5, S_NEXT = 4'd6, S_CLOSE = 4'd7,
               S_LINE_START = 4'd8, S_LINE_WAIT = 4'd9;

    reg [3:0]  state;
    reg [15:0] clr_cnt;
    reg [1:0]  clr_val;
    reg [7:0]  nleft;
    reg        closed, first, cont, front_sel;
    reg [7:0]  px, py, fx, fy;          // previous point, first point of polygon
    reg [1:0]  fattr, lattr;            // first point colour, current line colour
    reg [7:0]  lx0, ly0, lx1, ly1;

    // ---- command FIFO ----
    wire        q_empty;
    wire [31:0] q_dout;
    wire        q_rd = (state == S_FETCH || state == S_PT_FETCH) && !q_empty;

    // colour index is the low 2 bits of the attribute; palette bits are ignored
    wire [1:0]  q_col = q_dout[17:16];

    cmd_fifo #(.AW(10), .DW(32)) u_fifo (
        .clk(clk), .rst_n(rst_n),
        .wr_en(cmd_wr), .din(cmd_din), .full(cmd_full),
        .rd_en(q_rd), .dout(q_dout), .empty(q_empty));

    // Avisa a CPU quando a GPU terminou o frame/vsync e esvaziou a FIFO
    assign gpu_idle = (state == S_FETCH) && q_empty && !cmd_wr;

    // ---- line rasterizer ----
    wire       lbusy, lpix_we;
    wire [7:0] lpx, lpy;
    line_draw u_line (
        .clk(clk), .rst_n(rst_n),
        .start(state == S_LINE_START),
        .x0(lx0), .y0(ly0), .x1(lx1), .y1(ly1),
        .busy(lbusy), .pix_we(lpix_we), .pix_x(lpx), .pix_y(lpy));

    // ---- palette: 4 entries, index = 2-bit pixel value ----
    reg [11:0] pal [0:3];
    wire       pal_we = (state == S_DECODE) && (q_dout[31:30] == OP_SETPAL);
    always @(posedge clk) begin
        if (!rst_n) begin
            pal[0] <= 12'h000;   // black
            pal[1] <= 12'h555;   // dark grey
            pal[2] <= 12'hAAA;   // light grey
            pal[3] <= 12'hFFF;   // white
        end else if (pal_we)
            pal[q_dout[17:16]] <= q_dout[11:0];
    end

    // ---- framebuffer write port (always goes to back buffer) ----
    wire        fb_we   = (state == S_CLEAR) | (lpix_we & (lpy < H));
    wire [15:0] fb_addr = (state == S_CLEAR) ? clr_cnt : {lpy, lpx};
    wire [1:0]  fb_din  = (state == S_CLEAR) ? clr_val : lattr;

    reg [1:0] fb0 [0:NPIX-1];
    reg [1:0] fb1 [0:NPIX-1];
    reg [1:0] rd0, rd1;

    // front_sel=0: front = fb0, back = fb1. front_sel=1: the reverse.
    always @(posedge clk) begin
        if (fb_we & front_sel) fb0[fb_addr] <= fb_din;
        rd0 <= fb0[scan_addr];
    end
    always @(posedge clk) begin
        if (fb_we & ~front_sel) fb1[fb_addr] <= fb_din;
        rd1 <= fb1[scan_addr];
    end
    assign scan_rgb = pal[front_sel ? rd1 : rd0];

    // ---- command FSM ----
    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            state <= S_FETCH; front_sel <= 1'b0; clr_cnt <= 0;
            cont <= 1'b0; first <= 1'b0; nleft <= 0; closed <= 1'b0;
            clr_val <= 2'd0; lattr <= 2'd0; fattr <= 2'd0;
            px <= 0; py <= 0; fx <= 0; fy <= 0;
            lx0 <= 0; ly0 <= 0; lx1 <= 0; ly1 <= 0;
        end else begin
            case (state)
            S_FETCH:
                if (!q_empty) state <= S_DECODE;

            S_DECODE: begin
                case (q_dout[31:30])
                OP_CLEAR: begin
                    clr_val <= q_col;
                    clr_cnt <= 0;
                    state   <= S_CLEAR;
                end
                OP_POLY: begin
                    closed <= q_dout[8];
                    nleft  <= q_dout[7:0];
                    first  <= 1'b1;
                    state  <= (q_dout[7:0] == 8'd0) ? S_FETCH : S_PT_FETCH;
                end
                OP_PRESENT:
                    state <= S_WAIT_VS;
                OP_SETPAL:
                    state <= S_FETCH;
                endcase
            end

            S_CLEAR: begin
                clr_cnt <= clr_cnt + 1'b1;
                if (clr_cnt == NPIX-1) state <= S_FETCH;
            end

            S_WAIT_VS:
                if (vsync_pulse) begin
                    front_sel <= ~front_sel;
                    state     <= S_FETCH;
                end

            S_PT_FETCH:
                if (!q_empty) state <= S_PT_DECODE;

            S_PT_DECODE: begin
                nleft <= nleft - 1'b1;
                // first point plots itself (zero-length line); others connect to prev
                lx0   <= first ? q_dout[15:8] : px;
                ly0   <= first ? q_dout[7:0]  : py;
                lx1   <= q_dout[15:8];
                ly1   <= q_dout[7:0];
                lattr <= q_col;
                if (first) begin
                    first <= 1'b0;
                    fx    <= q_dout[15:8];
                    fy    <= q_dout[7:0];
                    fattr <= q_col;
                end
                px    <= q_dout[15:8];
                py    <= q_dout[7:0];
                cont  <= 1'b1;
                state <= S_LINE_START;
            end

            S_LINE_START:
                state <= S_LINE_WAIT;

            S_LINE_WAIT:
                if (!lbusy) state <= cont ? S_NEXT : S_FETCH;

            S_NEXT:
                state <= (nleft == 8'd0) ? S_CLOSE : S_PT_FETCH;

            S_CLOSE: begin
                if (closed) begin
                    lx0   <= px;  ly0 <= py;
                    lx1   <= fx;  ly1 <= fy;
                    lattr <= fattr;
                    cont  <= 1'b0;
                    state <= S_LINE_START;
                end else
                    state <= S_FETCH;
            end

            default: state <= S_FETCH;
            endcase
        end
    end
endmodule