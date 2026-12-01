// =============================================================================
// Modulo: ps2_rx.v
// Descricao: Receptor PS/2 (Scan Code Set 2) com filtro de ruído, checagem de
//            paridade impar, watchdog de timeout e FIFO de 16 bytes em logica
//            (0 blocos M9K). Leitura combinacional em dout para resposta de
//            1 ciclo na soc_bus_bridge.
// =============================================================================
module ps2_rx (
    input  wire       clk,       // 50 MHz
    input  wire       rst_n,     // Reset ativo em baixo
    input  wire       ps2_clk,   // Pino fisico PS2_KBCLK (PIN_P22)
    input  wire       ps2_dat,   // Pino fisico PS2_KBDAT (PIN_P21)

    // Interface com a soc_bus_bridge
    input  wire       rd_en,     // Pulso de 1 ciclo para consumir 1 byte
    output wire [7:0] dout,      // Byte no topo da FIFO
    output wire       empty,     // 1 = sem dados na FIFO
    output wire       full       // 1 = FIFO cheia (16 bytes)
);

    // -------------------------------------------------------------------------
    // 1. Sincronizador de 2 estagios + filtro digital de 8 ciclos para PS2_CLK
    // -------------------------------------------------------------------------
    reg [1:0] clk_sync, dat_sync;
    reg [7:0] clk_filter;
    reg       clk_clean, clk_clean_q;

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            clk_sync    <= 2'b11;
            dat_sync    <= 2'b11;
            clk_filter  <= 8'hFF;
            clk_clean   <= 1'b1;
            clk_clean_q <= 1'b1;
        end else begin
            clk_sync    <= {clk_sync[0], ps2_clk};
            dat_sync    <= {dat_sync[0], ps2_dat};
            clk_filter  <= {clk_filter[6:0], clk_sync[1]};
            clk_clean_q <= clk_clean;

            if (clk_filter == 8'hFF)      clk_clean <= 1'b1;
            else if (clk_filter == 8'h00) clk_clean <= 1'b0;
        end
    end

    // Detecta borda de descida limpa do clock PS/2 (momento valido do dado)
    wire ps2_negedge = clk_clean_q && !clk_clean;

    // -------------------------------------------------------------------------
    // 2. Deserializador de 11 bits + Watchdog de timeout (~2 ms em 50 MHz)
    //    Frame PS/2: [0]=start(0), [8:1]=dado LSB-first, [9]=paridade, [10]=stop(1)
    // -------------------------------------------------------------------------
    reg [10:0] shift_reg;
    reg [3:0]  bit_cnt;
    reg [16:0] timeout_cnt;

    reg        rx_valid;
    reg [7:0]  rx_byte;

    wire       start_ok  = (shift_reg[1] == 1'b0);
    wire       stop_ok   = (dat_sync[1]  == 1'b1);
    wire       parity_ok = ((^shift_reg[9:2]) ^ shift_reg[10]) == 1'b1;

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            shift_reg   <= 11'd0;
            bit_cnt     <= 4'd0;
            timeout_cnt <= 17'd0;
            rx_valid    <= 1'b0;
            rx_byte     <= 8'd0;
        end else begin
            rx_valid <= 1'b0;

            if (ps2_negedge) begin
                timeout_cnt <= 17'd0;
                shift_reg   <= {dat_sync[1], shift_reg[10:1]};

                if (bit_cnt == 4'd10) begin
                    bit_cnt <= 4'd0;
                    if (start_ok && stop_ok && parity_ok) begin
                        rx_byte  <= shift_reg[9:2];
                        rx_valid <= 1'b1;
                    end
                end else begin
                    bit_cnt <= bit_cnt + 4'd1;
                end
            end else if (bit_cnt != 4'd0) begin
                // Se ficar mais de ~2 ms no meio de um byte, reseta o contador
                if (timeout_cnt == 17'd100_000) begin
                    bit_cnt     <= 4'd0;
                    timeout_cnt <= 17'd0;
                end else begin
                    timeout_cnt <= timeout_cnt + 17'd1;
                end
            end
        end
    end

    // -------------------------------------------------------------------------
    // 3. FIFO de 16 bytes em registradores (nao consome blocos M9K)
    // -------------------------------------------------------------------------
    reg [7:0] fifo_mem [0:15];
    reg [4:0] wptr, rptr;

    assign empty = (wptr == rptr);
    assign full  = (wptr[4] != rptr[4]) && (wptr[3:0] == rptr[3:0]);
    assign dout  = fifo_mem[rptr[3:0]];

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            wptr <= 5'd0;
            rptr <= 5'd0;
        end else begin
            if (rx_valid && !full) begin
                fifo_mem[wptr[3:0]] <= rx_byte;
                wptr <= wptr + 5'd1;
            end
            if (rd_en && !empty) begin
                rptr <= rptr + 5'd1;
            end
        end
    end

endmodule