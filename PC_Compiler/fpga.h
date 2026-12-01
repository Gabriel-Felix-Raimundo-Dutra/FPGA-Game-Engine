/*
 * fpga.h - quick-test helpers for the PicoRV32 SoC on the DE0.
 *
 * The same file builds for the board (riscv gcc + firmware.hex flow) and for
 * the PC (./build.sh yourapp.c, which uses GLFW and OpenGL).
 *
 * Minimal program:
 *
 *     #include "fpga.h"
 *
 *     void app_setup(void) { ... run once ... }
 *     void app_frame(void)
 *     {
 *         gfx_clear(COL_BLACK);            // always clear first, the back buffer is old
 *         gfx_line(COL_CYAN, 0, 0, 255, 191);
 *     }
 *     FPGA_APP(app_setup, app_frame)
 *
 * FPGA_APP sets the default palette, runs app_setup once, then loops:
 * refresh input, call app_frame, present (waits for vsync).
 *
 * Coordinates: x 0..255, y 0..191, origin top-left. Colours: 0..3.
 * Angles for fx_sin/fx_cos: 0..63 for one full turn.
 *
 * No multiply or divide is used anywhere (the CPU has neither in this build).
 */
#ifndef FPGA_H
#define FPGA_H

#include <stdint.h>

#ifdef FPGA_PC
#define FPGA_MAIN game_main          /* build.sh and pc_platform.c call this */
#else
#define FPGA_MAIN main
#endif

/* ---------------- hardware addresses (soc_bus_bridge.v) ----------------
 * build.sh rewrites these for the PC. Do not use them directly in apps. */
#define GFX_CMD   (*(volatile uint32_t *)0x10000000u)
#define IO_IN     (*(volatile uint32_t *)0x20000000u)
#define IO_OUT    (*(volatile uint32_t *)0x20000004u)

/* ---------------- constants ---------------- */
#define FB_W 256
#define FB_H 192

#define COL_BLACK   0
#define COL_GREY    1
#define COL_ORANGE  2
#define COL_CYAN    3

#define FPGA_CMD_CLEAR    (0u << 30)
#define FPGA_CMD_POLY     (1u << 30)
#define FPGA_CMD_PRESENT  (2u << 30)
#define FPGA_CMD_SETPAL   (3u << 30)
#define FPGA_POLY_CLOSED  (1u << 8)

/* ---------------- math (shift-and-add, no multiply or divide) ---------------- */
static inline int fx_clamp(int v, int lo, int hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

static inline int fx_abs(int v)
{
    return v < 0 ? -v : v;
}

/* signed a * b */
static inline int fx_mul(int a, int b)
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

/* sin and cos scaled by 96: fx_sin(0) = 0, fx_sin(16) = 96, fx_cos(0) = 96 */
static const int8_t FX_SIN64[64] = {
     0,  9, 19, 28, 37, 45, 53, 61,
    68, 74, 80, 85, 89, 92, 94, 96,
    96, 96, 94, 92, 89, 85, 80, 74,
    68, 61, 53, 45, 37, 28, 19,  9,
     0, -9,-19,-28,-37,-45,-53,-61,
   -68,-74,-80,-85,-89,-92,-94,-96,
   -96,-96,-94,-92,-89,-85,-80,-74,
   -68,-61,-53,-45,-37,-28,-19, -9
};

static inline int fx_sin(int a)
{
    return FX_SIN64[a & 63];
}

static inline int fx_cos(int a)
{
    return FX_SIN64[(a + 16) & 63];
}

/* ---------------- input ----------------
 * Call input_update() once per frame (FPGA_APP does this for you).
 * Switches are bits 0..9. Buttons are bits 16..18 (BUTTON0..BUTTON2).
 * The _edge versions are 1 only on the frame the control was pressed. */
static uint32_t fx_in_now, fx_in_prev;

static inline void input_update(void)
{
    fx_in_prev = fx_in_now;
    fx_in_now  = IO_IN;
}

static inline int sw_on(int n)     { return (fx_in_now >> n) & 1u; }
static inline int sw_edge(int n)   { return ((fx_in_now & ~fx_in_prev) >> n) & 1u; }
static inline int btn_on(int n)    { return (fx_in_now >> (16 + n)) & 1u; }
static inline int btn_edge(int n)  { return ((fx_in_now & ~fx_in_prev) >> (16 + n)) & 1u; }
static inline uint32_t sw_all(void){ return fx_in_now & 0x3FFu; }

/* ---------------- LEDs and HEX ----------------
 * LEDG0..9 take 10 bits. HEX3..HEX0 take four 4-bit digits (BCD or hex). */
static uint16_t fx_leds, fx_hex;

static inline void fx_out_flush(void)
{
    IO_OUT = ((uint32_t)fx_hex << 16) | fx_leds;
}

static inline void leds_set(uint32_t v)
{
    fx_leds = (uint16_t)(v & 0x3FFu);
    fx_out_flush();
}
static inline void led_on(int n)  { leds_set(fx_leds |  (1u << n)); }
static inline void led_off(int n) { leds_set(fx_leds & ~(1u << n)); }
/* d = 0x3210 shows 3 on HEX3 down to 0 on HEX0 */
static inline void hex_set(uint16_t d)
{
    fx_hex = d;
    fx_out_flush();
}

/* decimal 0..9999 on the four HEX displays, no divide */
static inline int fx_take(int *n, int place)     /* how many times place fits, removes them */
{
    int d = 0;
    while (*n >= place) { *n -= place; d++; }
    return d;
}

static inline void hex_num(int n)
{
    int digits;
    n = fx_clamp(n, 0, 9999);
    digits = (fx_take(&n, 1000) << 12) | (fx_take(&n, 100) << 8)
           | (fx_take(&n, 10) << 4)    |  fx_take(&n, 1);
    hex_set((uint16_t)digits);
}

/* ---------------- graphics ----------------
 * Every call adds commands to the GPU. Nothing shows until gfx_present(). */
static inline void gfx_put(uint32_t w)
{
    GFX_CMD = w;
}

static inline uint32_t fx_pt(uint32_t col, int x, int y)
{
    x = fx_clamp(x, 0, FB_W - 1);
    y = fx_clamp(y, 0, FB_H - 1);
    return ((col & 3u) << 16) | (((uint32_t)x & 0xFFu) << 8) | ((uint32_t)y & 0xFFu);
}

static inline void gfx_clear(int col)
{
    gfx_put(FPGA_CMD_CLEAR | ((uint32_t)(col & 3) << 16));
}

static inline void gfx_line(int col, int x0, int y0, int x1, int y1)
{
    gfx_put(FPGA_CMD_POLY | 2u);
    gfx_put(fx_pt((uint32_t)col, x0, y0));
    gfx_put(fx_pt((uint32_t)col, x1, y1));
}

/* outline rectangle (not filled) */
static inline void gfx_rect(int col, int x0, int y0, int x1, int y1)
{
    gfx_put(FPGA_CMD_POLY | FPGA_POLY_CLOSED | 4u);
    gfx_put(fx_pt((uint32_t)col, x0, y0));
    gfx_put(fx_pt((uint32_t)col, x1, y0));
    gfx_put(fx_pt((uint32_t)col, x1, y1));
    gfx_put(fx_pt((uint32_t)col, x0, y1));
}

/* polyline or closed polygon. xy holds n pairs: x0,y0, x1,y1, ... (n <= 255) */
static inline void gfx_poly(int col, const int *xy, int n, int closed)
{
    int i;
    gfx_put(FPGA_CMD_POLY | (closed ? FPGA_POLY_CLOSED : 0u) | (uint32_t)(n & 0xFF));

    for (i = 0; i < n; i++)
        gfx_put(fx_pt((uint32_t)col, xy[2 * i], xy[2 * i + 1]));
    
}

/* show the frame. The CPU waits here until the screen refresh, so this sets the frame rate. */
static inline void gfx_present(void)
{
    gfx_put(FPGA_CMD_PRESENT);
}

/* ---------------- palette ----------------
 * Four entries, each 0xRGB with 4 bits per channel. Send palette changes
 * right after gfx_present(), before the next gfx_clear(). */
static inline void gfx_pal(int idx, uint16_t rgb)
{
    gfx_put(FPGA_CMD_SETPAL | ((uint32_t)(idx & 3) << 16) | (uint32_t)(rgb & 0xFFF));
}

static inline void gfx_pal_rgb8(int idx, int r, int g, int b)
{
    gfx_pal(idx, (uint16_t)(((r >> 4) << 8) | ((g >> 4) << 4) | (b >> 4)));
}

static inline void gfx_pal_default(void)
{
    gfx_pal(COL_BLACK,  0x000);
    gfx_pal(COL_GREY,   0x555);
    gfx_pal(COL_ORANGE, 0xF80);
    gfx_pal(COL_CYAN,   0x0EF);
}

/* blend one 0xRGB colour toward another, t = 0 (a) .. 16 (b) */
static inline uint16_t fx_pal_mix(uint16_t a, uint16_t b, int t)
{
    uint16_t out = 0;
    int shift;
    for (shift = 0; shift < 12; shift += 4) {
        int ca = (a >> shift) & 0xF;
        int cb = (b >> shift) & 0xF;
        int step = fx_mul(cb - ca, t) >> 4;
        out |= (uint16_t)((ca + step) & 0xF) << shift;
    }
    return out;
}

/* fade all four entries from palette a to palette b. a and b each hold 4 colours. */
static inline void gfx_pal_fade(const uint16_t *a, const uint16_t *b, int t)
{
    int i;
    for (i = 0; i < 4; i++)
        gfx_pal(i, fx_pal_mix(a[i], b[i], t));
}

/* ---------------- main loop ----------------
 * Define app_setup() and app_frame(), then write FPGA_APP(app_setup, app_frame). */
#define FPGA_APP(SETUP, FRAME)                 \
    int FPGA_MAIN(void)                        \
    {                                          \
        input_update();                        \
        gfx_pal_default();                     \
        SETUP();                               \
        for (;;) {                             \
            input_update();                    \
            FRAME();                           \
            gfx_present();                     \
        }                                      \
        return 0;                              \
    }

#endif
