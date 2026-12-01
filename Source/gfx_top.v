// Top level: 640x480@60 VGA timing, 256x192 image scaled 2x and centred.
// Assumes a 50 MHz clock. Replace port names with your board's pin names.
module gfx_top (
    input             clk50,
    input             rst_n,           // active-low reset
    input             cmd_wr,          // command port from the game side
    input      [31:0] cmd_din,
    output            cmd_full,
    output            gpu_idle,        // 1 = GPU ociosa em S_FETCH com FIFO vazia
    output            vga_hs,
    output            vga_vs,
    output     [3:0]  vga_r, vga_g, vga_b
);
    // 25 MHz pixel enable
    reg pix_en;
    always @(posedge clk50 or negedge rst_n)
        if (!rst_n) pix_en <= 1'b0; else pix_en <= ~pix_en;

    // 640x480 timing
    reg [9:0] hcnt, vcnt;
    always @(posedge clk50 or negedge rst_n) begin
        if (!rst_n) begin
            hcnt <= 0; vcnt <= 0;
        end else if (pix_en) begin
            if (hcnt == 10'd799) begin
                hcnt <= 0;
                vcnt <= (vcnt == 10'd524) ? 10'd0 : vcnt + 1'b1;
            end else
                hcnt <= hcnt + 1'b1;
        end
    end

    wire hs = ~(hcnt >= 10'd656 && hcnt < 10'd752);
    wire vs = ~(vcnt >= 10'd490 && vcnt < 10'd492);
    wire vblank_start = pix_en && (hcnt == 10'd0) && (vcnt == 10'd480);

    // 512x384 window at (64,48) showing the 256x192 framebuffer
    wire in_fb = (hcnt >= 10'd64) && (hcnt < 10'd576) &&
                 (vcnt >= 10'd48) && (vcnt < 10'd432);
    wire [9:0]  fbx = (hcnt - 10'd64) >> 1;
    wire [9:0]  fby = (vcnt - 10'd48) >> 1;
    wire [15:0] scan_addr = {fby[7:0], fbx[7:0]};

    wire [11:0] scan_rgb;
    wire        gpu_core_idle;

    gfx_core u_gfx (
        .clk(clk50), .rst_n(rst_n),
        .cmd_wr(cmd_wr), .cmd_din(cmd_din), .cmd_full(cmd_full),
        .gpu_idle(gpu_core_idle),
        .vsync_pulse(vblank_start),
        .scan_addr(scan_addr), .scan_rgb(scan_rgb));

    assign gpu_idle = gpu_core_idle && (vcnt >= 10'd380) && (vcnt < 10'd480);
    
    // registered outputs, updated on pixel enables
    reg       hs_r, vs_r;
    reg [11:0] rgb_r;
    always @(posedge clk50) begin
        if (pix_en) begin
            hs_r  <= hs;
            vs_r  <= vs;
            rgb_r <= in_fb ? scan_rgb : 12'h000;
        end
    end

    assign vga_hs = hs_r;
    assign vga_vs = vs_r;
    assign vga_r  = rgb_r[11:8];
    assign vga_g  = rgb_r[7:4];
    assign vga_b  = rgb_r[3:0];
endmodule