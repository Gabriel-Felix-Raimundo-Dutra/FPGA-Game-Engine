/*
 * palette.h - switch the GPU's 4-entry palette at runtime.
 *
 * Pixels store a 2-bit index (0..3). The GPU looks up the RGB colour during
 * scan-out, so changing a palette entry recolours everything that uses it on
 * the next displayed frame, with no redraw.
 *
 * Send palette commands right after CMD_PRESENT, before the next CLEAR.
 * The vsync swap happens at PRESENT, so the change then starts at the top of
 * the screen and the frame doesn't split. Sending a palette change while the
 * scan is partway down the screen splits the frame at that point.
 *
 * Needs GFX_CMD and CMD_SETPAL, which the including file defines.
 */
#ifndef PALETTE_H
#define PALETTE_H

#include <stdint.h>

/* One palette = four 12-bit colours, 0xRGB with 4 bits per channel. */
typedef struct { uint16_t c[4]; } Palette;

/* Set one entry. idx 0..3, rgb 0xRGB. */
static void pal_set_entry(int idx, uint16_t rgb)
{
    GFX_CMD = CMD_SETPAL | ((uint32_t)(idx & 3) << 16) | (uint32_t)(rgb & 0xFFF);
}

/* Switch to a whole palette. Call right after PRESENT. */
static void pal_apply(const Palette *p)
{
    pal_set_entry(0, p->c[0]);
    pal_set_entry(1, p->c[1]);
    pal_set_entry(2, p->c[2]);
    pal_set_entry(3, p->c[3]);
}

/* signed a * b by shift-and-add (CPU has no multiply) */
static int pal_smul(int a, int b)
{
    int neg = 0, r = 0;
    if (a < 0) { a = -a; neg = !neg; }
    if (b < 0) { b = -b; neg = !neg; }
    while (b) {
        if (b & 1) r += a;
        a <<= 1;
        b >>= 1;
    }
    return neg ? -r : r;
}

/* Fade from palette a to palette b. t = 0..16 (0 = a, 16 = b).
 * Each channel: a + (b - a) * t / 16. The /16 is a right shift. */
static uint16_t pal_mix(uint16_t a, uint16_t b, int t)
{
    uint16_t out = 0;
    int shift;
    for (shift = 0; shift < 12; shift += 4) {
        int ca = (a >> shift) & 0xF;
        int cb = (b >> shift) & 0xF;
        int diff = cb - ca;
        int step = pal_smul(diff, t) >> 4;   /* /16 as a shift */
        out |= (uint16_t)((ca + step) & 0xF) << shift;
    }
    return out;
}

static void pal_fade(const Palette *a, const Palette *b, int t)
{
    int i;
    Palette m;
    for (i = 0; i < 4; i++) m.c[i] = pal_mix(a->c[i], b->c[i], t);
    pal_apply(&m);
}

/* Presets. Entry 0 is the background; 1..3 are drawn colours. */
static const Palette PAL_DAY   = { { 0x967d, 0xf705, 32610, 0x0000 } };  /* black, grey, orange, cyan */
static const Palette PAL_NIGHT = { { 0x001, 0x224, 0x84F, 0xFF8 } };  /* navy, dim blue, violet, yellow */
static const Palette PAL_PAPER = { { 0xFED, 0x876, 0x432, 0x000 } };  /* cream, tan, brown, black */

#endif
