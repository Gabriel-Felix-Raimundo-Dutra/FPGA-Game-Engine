// =============================================================================
// Modulo: soc_top.v
// Descricao: Top-Level do SoC (PicoRV32 + Ponte/RAM 16KB + GPU 2D + PS/2) na DE0.
// =============================================================================
module soc_top (
    input  wire       CLOCK_50,
    input  wire [2:0] BUTTON,    // Ativos em baixo (0 = pressionado)
    input  wire [9:0] SW,        // SW[4] = Reset manual (para cima = reset)
    output wire [9:0] LEDG,
    output wire [6:0] HEX0_D,
    output wire [6:0] HEX1_D,
    output wire [6:0] HEX2_D,
    output wire [6:0] HEX3_D,
    input  wire       PS2_KBCLK,
    input  wire       PS2_KBDAT,
    output wire       VGA_HS,
    output wire       VGA_VS,
    output wire [3:0] VGA_R,
    output wire [3:0] VGA_G,
    output wire [3:0] VGA_B
);

    // -------------------------------------------------------------------------
    // Power-On Reset automatico (~1.3 ms em 50 MHz) + Reset manual em SW[4]
    // -------------------------------------------------------------------------
    reg [15:0] por_cnt = 16'd0;
    wire por_done = &por_cnt; // 1 quando por_cnt atinge 16'hFFFF

    always @(posedge CLOCK_50) begin
        if (!por_done)
            por_cnt <= por_cnt + 16'd1;
    end

    // Reset ativo em baixo (0 = em reset, 1 = rodando)
    wire rst_n = por_done && !SW[4];

    // -------------------------------------------------------------------------
    // Fios internos do barramento nativo do PicoRV32
    // -------------------------------------------------------------------------
    wire        mem_valid;
    wire        mem_ready;
    wire [31:0] mem_addr;
    wire [31:0] mem_wdata;
    wire [3:0]  mem_wstrb;
    wire [31:0] mem_rdata;

    // -------------------------------------------------------------------------
    // Processador RISC-V PicoRV32 (RV32I enxuto para economizar LEs)
    // -------------------------------------------------------------------------
    picorv32 #(
        .ENABLE_COUNTERS      (0),
        .ENABLE_COUNTERS64    (0),
        .ENABLE_REGS_16_31    (1),
        .ENABLE_REGS_DUALPORT (1),
        .LATCHED_MEM_RDATA    (0),
        .TWO_STAGE_SHIFT      (1),
        .BARREL_SHIFTER       (0),
        .TWO_CYCLE_COMPARE    (0),
        .TWO_CYCLE_ALU        (0),
        .COMPRESSED_ISA       (0),
        .CATCH_MISALIGN       (0),
        .CATCH_ILLINSN        (0),
        .ENABLE_PCPI          (0),
        .ENABLE_MUL           (0),
        .ENABLE_FAST_MUL      (0),
        .ENABLE_DIV           (0),
        .ENABLE_IRQ           (0),
        .ENABLE_IRQ_QREGS     (0),
        .ENABLE_IRQ_TIMER     (0),
        .ENABLE_TRACE         (0),
        .PROGADDR_RESET       (32'h0000_0000),
        .STACKADDR            (32'h0000_4000)
    ) u_cpu (
        .clk       (CLOCK_50),
        .resetn    (rst_n),
        .trap      (),
        .mem_valid (mem_valid),
        .mem_instr (),
        .mem_ready (mem_ready),
        .mem_addr  (mem_addr),
        .mem_wdata (mem_wdata),
        .mem_wstrb (mem_wstrb),
        .mem_rdata (mem_rdata),
        // Portas opcionais nao utilizadas aterradas
        .mem_la_read  (),
        .mem_la_write (),
        .mem_la_addr  (),
        .mem_la_wdata (),
        .mem_la_wstrb (),
        .pcpi_valid   (),
        .pcpi_insn    (),
        .pcpi_rs1     (),
        .pcpi_rs2     (),
        .pcpi_wr      (1'b0),
        .pcpi_rd      (32'd0),
        .pcpi_wait    (1'b0),
        .pcpi_ready   (1'b0),
        .irq          (32'd0),
        .eoi          (),
        .trace_valid  (),
        .trace_data   ()
    );

    // -------------------------------------------------------------------------
    // Controlador de Teclado PS/2
    // -------------------------------------------------------------------------
    wire       ps2_rd;
    wire [7:0] ps2_dout;
    wire       ps2_empty;
    wire       ps2_full;

    ps2_rx u_ps2 (
        .clk     (CLOCK_50),
        .rst_n   (rst_n),
        .ps2_clk (PS2_KBCLK),
        .ps2_dat (PS2_KBDAT),
        .rd_en   (ps2_rd),
        .dout    (ps2_dout),
        .empty   (ps2_empty),
        .full    (ps2_full)
    );

    // -------------------------------------------------------------------------
    // Ponte de Barramento, RAM 16 KB (firmware.hex), I/O DE0 e PS/2
    // -------------------------------------------------------------------------
    wire        cmd_wr;
    wire [31:0] cmd_din;
    wire        cmd_full;
    wire        gpu_idle;
    wire [15:0] hex_bcd;

    soc_bus_bridge #(
        .RAM_INIT_FILE ("firmware.hex")
    ) u_bridge (
        .clk       (CLOCK_50),
        .rst_n     (rst_n),
        .mem_valid (mem_valid),
        .mem_ready (mem_ready),
        .mem_addr  (mem_addr),
        .mem_wdata (mem_wdata),
        .mem_wstrb (mem_wstrb),
        .mem_rdata (mem_rdata),
        .cmd_wr    (cmd_wr),
        .cmd_din   (cmd_din),
        .cmd_full  (cmd_full),
        .gpu_idle  (gpu_idle),
        .btn_n     (BUTTON),
        .sw        (SW),
        .ledg      (LEDG),
        .hex_bcd   (hex_bcd),
        .ps2_rd    (ps2_rd),
        .ps2_dout  (ps2_dout),
        .ps2_empty (ps2_empty),
        .ps2_full  (ps2_full)
    );

    // -------------------------------------------------------------------------
    // Decodificadores dos 4 Displays de 7 Segmentos (HEX3 = P1, HEX0 = P2)
    // -------------------------------------------------------------------------
    seven_seg_decoder u_hex0 (.val(hex_bcd[3:0]),   .seg(HEX0_D));
    seven_seg_decoder u_hex1 (.val(hex_bcd[7:4]),   .seg(HEX1_D));
    seven_seg_decoder u_hex2 (.val(hex_bcd[11:8]),  .seg(HEX2_D));
    seven_seg_decoder u_hex3 (.val(hex_bcd[15:12]), .seg(HEX3_D));

    // -------------------------------------------------------------------------
    // GPU Vetorial 2D + Saida VGA 640x480 @ 60 Hz
    // -------------------------------------------------------------------------
    gfx_top u_gpu (
        .clk50    (CLOCK_50),
        .rst_n    (rst_n),
        .cmd_wr   (cmd_wr),
        .cmd_din  (cmd_din),
        .cmd_full (cmd_full),
        .gpu_idle (gpu_idle),
        .vga_hs   (VGA_HS),
        .vga_vs   (VGA_VS),
        .vga_r    (VGA_R),
        .vga_g    (VGA_G),
        .vga_b    (VGA_B)
    );

endmodule