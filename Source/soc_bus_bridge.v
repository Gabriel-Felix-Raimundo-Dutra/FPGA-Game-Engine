// =============================================================================
// Modulo: soc_bus_bridge.v
// Descricao: Decodificador de enderecos para interface nativa do PicoRV32,
//            instancia da RAM 16 KB, ponte com STALL + gpu_idle para a GPU,
//            registradores de I/O da Terasic DE0 e interface PS/2.
// =============================================================================
module soc_bus_bridge #(
    parameter RAM_INIT_FILE = "firmware.hex"
) (
    input  wire        clk,
    input  wire        rst_n,     // Reset ativo em baixo (igual ao gfx_top.v)

    // --- Interface Nativa do PicoRV32 ---
    input  wire        mem_valid,
    output reg         mem_ready,
    input  wire [31:0] mem_addr,
    input  wire [31:0] mem_wdata,
    input  wire [3:0]  mem_wstrb,
    output wire [31:0] mem_rdata,

    // --- Interface de Comandos e Status para gfx_top.v ---
    output reg         cmd_wr,    // Pulso de exatamente 1 ciclo para a cmd_fifo
    output reg  [31:0] cmd_din,   // Comando/vertice de 32 bits
    input  wire        cmd_full,  // 1 = FIFO cheia (gera STALL na CPU)
    input  wire        gpu_idle,  // 1 = GPU ociosa em S_FETCH com FIFO vazia

    // --- Perifericos Fisicos da Terasic DE0 ---
    input  wire [2:0]  btn_n,     // BUTTON[2:0] (ativos em baixo: 0 = pressionado)
    input  wire [9:0]  sw,        // SW[9:0]
    output reg  [9:0]  ledg,      // LEDG[9:0]
    output reg  [15:0] hex_bcd,   // 4 digitos BCD: [3:0]=HEX0 ... [15:12]=HEX3

    // --- Interface com Controlador de Teclado PS/2 (ps2_rx.v) ---
    output wire        ps2_rd,    // Pulso de 1 ciclo para consumir 1 byte da FIFO
    input  wire [7:0]  ps2_dout,  // Byte no topo da FIFO PS/2
    input  wire        ps2_empty, // 1 = FIFO PS/2 vazia
    input  wire        ps2_full   // 1 = FIFO PS/2 cheia
);

    // -------------------------------------------------------------------------
    // 1. Sincronizador de 2 estagios para entradas mecanicas (anti-metaestabilidade)
    // -------------------------------------------------------------------------
    reg [2:0] btn_sync1, btn_sync2;
    reg [9:0] sw_sync1,  sw_sync2;

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            btn_sync1 <= 3'b111; // 111 = botoes soltos (ativo em baixo)
            btn_sync2 <= 3'b111;
            sw_sync1  <= 10'd0;
            sw_sync2  <= 10'd0;
        end else begin
            btn_sync1 <= btn_n;
            btn_sync2 <= btn_sync1;
            sw_sync1  <= sw;
            sw_sync2  <= sw_sync1;
        end
    end

    // -------------------------------------------------------------------------
    // 2. Decodificacao de Enderecos (Address Decoding)
    // -------------------------------------------------------------------------
    wire is_write       = |mem_wstrb; // OR de reducao: 1 se qualquer bit de wstrb for 1
    wire sel_ram        = (mem_addr[31:14] == 18'd0);       // 0x0000_0000 .. 0x0000_3FFF
    wire sel_gfx_cmd    = (mem_addr == 32'h1000_0000);      // Escrita na FIFO da GPU
    wire sel_gfx_status = (mem_addr == 32'h1000_0004);      // Leitura de gpu_idle e cmd_full
    wire sel_io_input   = (mem_addr == 32'h2000_0000);      // Leitura de SW e BUTTON
    wire sel_io_output  = (mem_addr == 32'h2000_0004);      // Escrita de LEDG e HEX
    wire sel_ps2_data   = (mem_addr == 32'h2000_0008);      // Leitura + pop da FIFO PS/2
    wire sel_ps2_status = (mem_addr == 32'h2000_000C);      // Leitura de status PS/2

    // Consome 1 byte da FIFO PS/2 exatamente na borda em que a CPU le PS2_DATA
    assign ps2_rd = mem_valid && !mem_ready && !is_write && sel_ps2_data && !ps2_empty;

    // -------------------------------------------------------------------------
    // 3. Instancia da RAM Interna de 16 KB (M9K)
    // -------------------------------------------------------------------------
    wire [31:0] ram_rdata;
    // Garante escrita apenas no primeiro ciclo valido (!mem_ready)
    wire        ram_en    = mem_valid && !mem_ready && sel_ram;
    wire [3:0]  ram_wstrb = ram_en ? mem_wstrb : 4'b0000;

    soc_ram_16kb #(
        .INIT_FILE (RAM_INIT_FILE)
    ) u_ram (
        .clk       (clk),
        .en        (ram_en),
        .wstrb     (ram_wstrb),
        .word_addr (mem_addr[13:2]),
        .wdata     (mem_wdata),
        .rdata     (ram_rdata)
    );

    // -------------------------------------------------------------------------
    // 4. Maquina de Transacoes, Controle de STALL da GPU e Registradores I/O
    // -------------------------------------------------------------------------
    reg [31:0] periph_rdata; // Dado lido de GFX_STATUS, IO ou PS/2
    reg        sel_ram_q;    // Lembra se a resposta atual vem da RAM ou de periferico

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            mem_ready    <= 1'b0;
            cmd_wr       <= 1'b0;
            cmd_din      <= 32'd0;
            ledg         <= 10'd0;
            hex_bcd      <= 16'd0;
            periph_rdata <= 32'd0;
            sel_ram_q    <= 1'b0;
        end else begin
            // Valores padrao em todo ciclo: garantem pulsos de EXATAMENTE 1 clock
            mem_ready <= 1'b0;
            cmd_wr    <= 1'b0;

            // So atende se houver transacao ativa E ainda nao concluida
            if (mem_valid && !mem_ready) begin
                if (sel_ram) begin
                    // A RAM realiza a leitura/escrita nesta mesma borda de clock
                    sel_ram_q <= 1'b1;
                    mem_ready <= 1'b1;

                end else if (sel_gfx_cmd) begin
                    sel_ram_q <= 1'b0;
                    if (is_write) begin
                        // CONTROLE DE FLUXO (STALL):
                        // Se cmd_full == 0: envia dado para FIFO e libera CPU.
                        // Se cmd_full == 1: nao altera nada -> mem_ready fica 0 (STALL)!
                        if (!cmd_full) begin
                            cmd_din   <= mem_wdata;
                            cmd_wr    <= 1'b1;
                            mem_ready <= 1'b1;
                        end
                    end else begin
                        // Seguranca: se o software ler GFX_CMD, responde 0 sem travar
                        periph_rdata <= 32'd0;
                        mem_ready    <= 1'b1;
                    end

                end else if (sel_gfx_status) begin
                    sel_ram_q    <= 1'b0;
                    // Bit [1] = gpu_idle, Bit [0] = cmd_full
                    periph_rdata <= {30'd0, gpu_idle, cmd_full};
                    mem_ready    <= 1'b1;

                end else if (sel_io_input) begin
                    sel_ram_q    <= 1'b0;
                    // [31:19]=0 | [18:16]=~BUTTON (1=apertado) | [15:10]=0 | [9:0]=SW
                    periph_rdata <= {13'd0, ~btn_sync2, 6'd0, sw_sync2};
                    mem_ready    <= 1'b1;

                end else if (sel_io_output) begin
                    sel_ram_q <= 1'b0;
                    if (is_write) begin
                        if (mem_wstrb[0]) ledg[7:0]     <= mem_wdata[7:0];
                        if (mem_wstrb[1]) ledg[9:8]     <= mem_wdata[9:8];
                        if (mem_wstrb[2]) hex_bcd[7:0]  <= mem_wdata[23:16];
                        if (mem_wstrb[3]) hex_bcd[15:8] <= mem_wdata[31:24];
                    end
                    // Permite ler de volta o que esta escrito nos LEDs e HEX
                    periph_rdata <= {hex_bcd, 6'd0, ledg};
                    mem_ready    <= 1'b1;

                end else if (sel_ps2_data) begin
                    sel_ram_q    <= 1'b0;
                    // Bit [8] = 1 se dado valido (!ps2_empty), [7:0] = scancode
                    periph_rdata <= {23'd0, !ps2_empty, ps2_dout};
                    mem_ready    <= 1'b1;

                end else if (sel_ps2_status) begin
                    sel_ram_q    <= 1'b0;
                    // Bit [1] = full, Bit [0] = tem dado disponivel (!empty)
                    periph_rdata <= {30'd0, ps2_full, !ps2_empty};
                    mem_ready    <= 1'b1;

                end else begin
                    // Endereco invalido: evita travamento (deadlock) e ajuda no debug
                    sel_ram_q    <= 1'b0;
                    periph_rdata <= 32'hDEAD_BEEF;
                    mem_ready    <= 1'b1;
                end
            end
        end
    end

    // Mux de leitura entregue ao PicoRV32
    assign mem_rdata = sel_ram_q ? ram_rdata : periph_rdata;

endmodule