// =============================================================================
// Modulo: soc_ram_16kb.sv
// Descricao: RAM interna single-port de 16 KB (4096 palavras x 32 bits)
//            com byte-enable (wstrb) e inicializacao via $readmemh.
//            Usa vetor empacotado SystemVerilog para garantir inferencia M9K
//            no Quartus II 13.1 (Altera Cyclone III).
// =============================================================================
module soc_ram_16kb #(
    parameter INIT_FILE = "firmware.hex"
) (
    input  wire        clk,
    input  wire        en,        // Habilita escrita neste ciclo
    input  wire [3:0]  wstrb,     // Mascara de escrita por byte (bit 0 = byte baixo)
    input  wire [11:0] word_addr, // Indice da palavra (0..4095 -> mem_addr[13:2])
    input  wire [31:0] wdata,     // Dado de entrada (32 bits)
    output reg  [31:0] rdata      // Dado lido de forma sincrona (32 bits)
);

    // Forca o Quartus II a mapear este array em blocos de memoria M9K.
    // 4096 palavras x 4 bytes x 8 bits = 16.384 bytes = 16 KB (16 blocos M9K).
    (* ramstyle = "M9K" *)
    reg [3:0][7:0] mem [0:4095];

    // Carrega o binario convertido em hexadecimal na inicializacao.
    // Quando INIT_FILE == "" (nosso testbench unitario), pula o carregamento.
    initial begin
        if (INIT_FILE != "") begin
            $readmemh(INIT_FILE, mem);
        end
    end

    // Acesso sincrono no padrao Altera Recommended HDL Coding Styles
    always @(posedge clk) begin
        if (en) begin
            if (wstrb[0]) mem[word_addr][0] <= wdata[7:0];
            if (wstrb[1]) mem[word_addr][1] <= wdata[15:8];
            if (wstrb[2]) mem[word_addr][2] <= wdata[23:16];
            if (wstrb[3]) mem[word_addr][3] <= wdata[31:24];
        end
        // Leitura sincrona obrigatoria em blocos M9K (disponivel no clock seguinte)
        rdata <= mem[word_addr];
    end

endmodule