.section .text.start
.global _start

_start:
    # 1. Aponta o Stack Pointer (sp) para o topo dos 16 KB de RAM (0x00004000)
    la sp, _stack_top

    # 2. Zera a secao .bss (variaveis globais do jogo)
    la t0, _bss_start
    la t1, _bss_end
bss_clear:
    bgeu t0, t1, bss_done
    sw zero, 0(t0)
    addi t0, t0, 4
    j bss_clear
bss_done:

    # 3. Pula para a funcao main() do nidhogg_duel.c
    call main

    # 4. Trava aqui caso main() algum dia retorne
halt:
    j halt