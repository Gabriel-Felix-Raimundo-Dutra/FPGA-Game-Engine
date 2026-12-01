/*
 * ps2_kbd.h - Driver de teclado PS/2 (Scan Code Set 2) para o SoC PicoRV32
 *
 * Funcoes expostas para os jogos:
 *   void kbd_init(void)                  -> Limpa estado inicial das teclas
 *   void kbd_poll(void)                  -> Chamar 1 vez por frame no loop principal
 *   int  kbd_is_down(uint8_t key)        -> 1 enquanto a tecla estiver segurada
 *   int  kbd_was_pressed(uint8_t key)    -> 1 apenas no frame em que foi apertada
 *   int  kbd_was_released(uint8_t key)   -> 1 apenas no frame em que foi solta
 *   int  kbd_read_raw(void)              -> Le 1 byte cru da FIFO (-1 se vazia)
 */
#ifndef PS2_KBD_H
#define PS2_KBD_H

#include <stdint.h>

/* ---------------- Registradores mapeados em memoria ---------------- */
#define PS2_DATA    (*(volatile uint32_t *)0x20000008u)
#define PS2_STATUS  (*(volatile uint32_t *)0x2000000Cu)

/* ---------------- Codigos das teclas (Scan Code Set 2) ----------------
 * Teclas normais: 0x00..0x7F
 * Teclas estendidas (prefixo E0): bit 7 ligado (0x80 | scancode)
 */
#define KEY_ESC     0x76u
#define KEY_SPACE   0x29u
#define KEY_ENTER   0x5Au
#define KEY_TAB     0x0Du
#define KEY_LSHIFT  0x12u
#define KEY_RSHIFT  0x59u
#define KEY_LCTRL   0x14u
#define KEY_RCTRL   0x94u  /* E0 14 */

/* Letras */
#define KEY_A       0x1Cu
#define KEY_B       0x32u
#define KEY_C       0x21u
#define KEY_D       0x23u
#define KEY_E       0x24u
#define KEY_F       0x2Bu
#define KEY_G       0x34u
#define KEY_H       0x33u
#define KEY_I       0x43u
#define KEY_J       0x3Bu
#define KEY_K       0x42u
#define KEY_L       0x4Bu
#define KEY_M       0x3Au
#define KEY_N       0x31u
#define KEY_O       0x44u
#define KEY_P       0x4Du
#define KEY_Q       0x15u
#define KEY_R       0x2Du
#define KEY_S       0x1Bu
#define KEY_T       0x2Cu
#define KEY_U       0x3Cu
#define KEY_V       0x2Au
#define KEY_W       0x1Du
#define KEY_X       0x22u
#define KEY_Y       0x35u
#define KEY_Z       0x1Au

/* Numeros (fileira superior) */
#define KEY_0       0x45u
#define KEY_1       0x16u
#define KEY_2       0x1Eu
#define KEY_3       0x26u
#define KEY_4       0x25u
#define KEY_5       0x2Eu
#define KEY_6       0x36u
#define KEY_7       0x3Du
#define KEY_8       0x3Eu
#define KEY_9       0x46u

/* Setas direcionais (prefixo E0 -> 0x80 | scancode) */
#define KEY_UP      0xF5u  /* E0 75 */
#define KEY_DOWN    0xF2u  /* E0 72 */
#define KEY_LEFT    0xEBu  /* E0 6B */
#define KEY_RIGHT   0xF4u  /* E0 74 */

/* ---------------- Estado interno (256 bits = 8 palavras de 32 bits) ---------------- */
static uint32_t kbd_down[8];
static uint32_t kbd_pressed[8];
static uint32_t kbd_released[8];
static uint8_t  kbd_ext;
static uint8_t  kbd_brk;

static inline int kbd_read_raw(void)
{
    uint32_t v = PS2_DATA;
    if ((v & 0x100u) == 0u) return -1;
    return (int)(v & 0xFFu);
}

static inline void kbd_init(void)
{
    int i;
    for (i = 0; i < 8; i++) {
        kbd_down[i]     = 0u;
        kbd_pressed[i]  = 0u;
        kbd_released[i] = 0u;
    }
    kbd_ext = 0u;
    kbd_brk = 0u;
    /* Esvazia qualquer lixo inicial da FIFO */
    while (kbd_read_raw() >= 0) { }
}

static inline void kbd_poll(void)
{
    int i, raw;
    for (i = 0; i < 8; i++) {
        kbd_pressed[i]  = 0u;
        kbd_released[i] = 0u;
    }

    while ((raw = kbd_read_raw()) >= 0) {
        uint8_t sc = (uint8_t)raw;

        if (sc == 0xE0u) {
            kbd_ext = 1u;
        } else if (sc == 0xF0u) {
            kbd_brk = 1u;
        } else {
            uint8_t  code = (uint8_t)((sc & 0x7Fu) | (kbd_ext ? 0x80u : 0u));
            uint32_t word = code >> 5;
            uint32_t mask = 1u << (code & 31u);

            if (kbd_brk) {
                if (kbd_down[word] & mask) {
                    kbd_down[word]     &= ~mask;
                    kbd_released[word] |= mask;
                }
            } else {
                /* Ignora auto-repeat do teclado para kbd_was_pressed */
                if ((kbd_down[word] & mask) == 0u) {
                    kbd_down[word]    |= mask;
                    kbd_pressed[word] |= mask;
                }
            }
            kbd_ext = 0u;
            kbd_brk = 0u;
        }
    }
}

static inline int kbd_is_down(uint8_t key)
{
    return (int)((kbd_down[key >> 5] >> (key & 31u)) & 1u);
}

static inline int kbd_was_pressed(uint8_t key)
{
    return (int)((kbd_pressed[key >> 5] >> (key & 31u)) & 1u);
}

static inline int kbd_was_released(uint8_t key)
{
    return (int)((kbd_released[key >> 5] >> (key & 31u)) & 1u);
}

#endif /* PS2_KBD_H */
