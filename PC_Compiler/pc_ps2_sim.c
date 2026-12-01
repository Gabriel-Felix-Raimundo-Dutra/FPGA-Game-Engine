/*
 * pc_ps2_sim.c - simulated PS/2 keyboard for the PC build.
 *
 * On the board, a keyboard sends Scan Code Set 2 bytes. The controller stores
 * them in a FIFO, and the CPU reads PS2_DATA: bit 8 = valid, bits 7..0 = byte.
 * Each read pops one byte. When the FIFO is empty, PS2_DATA returns 0.
 *
 * Here, GLFW key events become the same byte stream, and the rewritten
 * PS2_DATA reads from this FIFO. ps2_kbd.h runs unchanged.
 *
 * Byte rules (Scan Code Set 2):
 *   press             make code                e.g. A: 1C
 *   release           F0, make code            e.g. A: F0 1C
 *   extended press    E0, make code            e.g. Up: E0 75
 *   extended release  E0, F0, make code        e.g. Up: E0 F0 75
 *   held (repeat)     make code again, no break (typematic, like a real keyboard)
 *
 * Not simulated: the serial timing of the keyboard, power-on bytes (AA),
 * and ACK/resend replies. The driver never sends commands, so it never sees them.
 *
 * Env: NIDHOGG_PS2_LOG=1 prints each byte the game reads to stderr.
 */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <GLFW/glfw3.h>
#include "pc_hooks.h"

#define FIFO_SIZE 256u          /* power of two, like a small hardware FIFO */

typedef struct { int glfw; uint8_t code; uint8_t ext; } ScanMap;

static const ScanMap MAP[] = {
    { GLFW_KEY_A, 0x1C, 0 }, { GLFW_KEY_B, 0x32, 0 }, { GLFW_KEY_C, 0x21, 0 },
    { GLFW_KEY_D, 0x23, 0 }, { GLFW_KEY_E, 0x24, 0 }, { GLFW_KEY_F, 0x2B, 0 },
    { GLFW_KEY_G, 0x34, 0 }, { GLFW_KEY_H, 0x33, 0 }, { GLFW_KEY_I, 0x43, 0 },
    { GLFW_KEY_J, 0x3B, 0 }, { GLFW_KEY_K, 0x42, 0 }, { GLFW_KEY_L, 0x4B, 0 },
    { GLFW_KEY_M, 0x3A, 0 }, { GLFW_KEY_N, 0x31, 0 }, { GLFW_KEY_O, 0x44, 0 },
    { GLFW_KEY_P, 0x4D, 0 }, { GLFW_KEY_Q, 0x15, 0 }, { GLFW_KEY_R, 0x2D, 0 },
    { GLFW_KEY_S, 0x1B, 0 }, { GLFW_KEY_T, 0x2C, 0 }, { GLFW_KEY_U, 0x3C, 0 },
    { GLFW_KEY_V, 0x2A, 0 }, { GLFW_KEY_W, 0x1D, 0 }, { GLFW_KEY_X, 0x22, 0 },
    { GLFW_KEY_Y, 0x35, 0 }, { GLFW_KEY_Z, 0x1A, 0 },
    { GLFW_KEY_0, 0x45, 0 }, { GLFW_KEY_1, 0x16, 0 }, { GLFW_KEY_2, 0x1E, 0 },
    { GLFW_KEY_3, 0x26, 0 }, { GLFW_KEY_4, 0x25, 0 }, { GLFW_KEY_5, 0x2E, 0 },
    { GLFW_KEY_6, 0x36, 0 }, { GLFW_KEY_7, 0x3D, 0 }, { GLFW_KEY_8, 0x3E, 0 },
    { GLFW_KEY_9, 0x46, 0 },
    { GLFW_KEY_SPACE,         0x29, 0 }, { GLFW_KEY_ENTER,  0x5A, 0 },
    { GLFW_KEY_TAB,           0x0D, 0 }, { GLFW_KEY_ESCAPE, 0x76, 0 },
    { GLFW_KEY_LEFT_SHIFT,    0x12, 0 }, { GLFW_KEY_RIGHT_SHIFT,   0x59, 0 },
    { GLFW_KEY_LEFT_CONTROL,  0x14, 0 }, { GLFW_KEY_RIGHT_CONTROL, 0x14, 1 },
    { GLFW_KEY_UP,    0x75, 1 }, { GLFW_KEY_DOWN,  0x72, 1 },
    { GLFW_KEY_LEFT,  0x6B, 1 }, { GLFW_KEY_RIGHT, 0x74, 1 },
};

static uint8_t  fifo[FIFO_SIZE];
static unsigned head, tail;     /* write and read positions */
static int      overflow;       /* sticky, like an overflow flag */
static int      log_on;

static int map_key(int glfw_key, uint8_t *code, uint8_t *ext)
{
    unsigned i;
    for (i = 0; i < sizeof MAP / sizeof MAP[0]; i++) {
        if (MAP[i].glfw == glfw_key) {
            *code = MAP[i].code;
            *ext  = MAP[i].ext;
            return 1;
        }
    }
    return 0;
}

static void fifo_push(uint8_t b)
{
    unsigned next = (head + 1u) & (FIFO_SIZE - 1u);
    if (next == tail) { overflow = 1; return; }   /* full: byte lost, as on the board */
    fifo[head] = b;
    head = next;
}

void pc_ps2_init(void)
{
    const char *s = getenv("NIDHOGG_PS2_LOG");
    log_on = (s && s[0] == '1');
}

/* Called from the GLFW key callback for every key event. */
void pc_ps2_key(int glfw_key, int action)
{
    uint8_t code, ext;

    if (action != GLFW_PRESS && action != GLFW_RELEASE && action != GLFW_REPEAT)
        return;
    if (!map_key(glfw_key, &code, &ext))
        return;

    if (action == GLFW_RELEASE) {
        if (ext) fifo_push(0xE0u);
        fifo_push(0xF0u);
        fifo_push(code);
    } else {                    /* press, or typematic repeat: make code only */
        if (ext) fifo_push(0xE0u);
        fifo_push(code);
    }
}

/* Replaces the PS2_DATA read. Pops one byte. */
uint32_t pc_ps2_data(void)
{
    uint8_t b;
    if (tail == head) return 0u;            /* empty: valid bit is 0 */
    b = fifo[tail];
    tail = (tail + 1u) & (FIFO_SIZE - 1u);
    if (log_on) fprintf(stderr, "ps2 read %02X\n", b);
    return 0x100u | b;
}

/* Replaces the PS2_STATUS read. The real bit layout is not known here. */
uint32_t pc_ps2_status(void)
{
    return (head != tail ? 1u : 0u) | (overflow ? 2u : 0u);
}