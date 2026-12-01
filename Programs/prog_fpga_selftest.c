/* fpga_selftest.c - exercises every fpga.h helper. Run it on the board or the PC.
 *
 * Top: BUTTON0..2 boxes (orange when pressed). BUTTON0 counts up on HEX.
 * Middle: 10 switch bars (cyan when on). LEDs mirror the switches.
 * Centre: a spinning line, using fx_sin and fx_cos.
 * Palette fades day to night over 16 frames, then back, every 128 frames.
 */
#include "fpga.h"

static int frame_no;
static int presses;
static int spin;

static const uint16_t DAY[4]   = { 0x000, 0x555, 0xF80, 0x0EF };
static const uint16_t NIGHT[4] = { 0x001, 0x224, 0x84F, 0xFF8 };

void app_setup(void)
{
    frame_no = 0;
    presses = 0;
    spin = 0;
}

void app_frame(void)
{
    int i, x, top;
    int dx, dy;

    /* input */
    if (btn_edge(0)) presses++;
    leds_set(sw_all());
    hex_num(presses);

    /* graphics */
    gfx_clear(COL_BLACK);

    for (i = 0; i < 3; i++) {
        x = 40 + i * 60;
        gfx_rect(btn_on(i) ? COL_ORANGE : COL_GREY, x, 10, x + 30, 40);
    }

    for (i = 0; i < 10; i++) {
        x = 20 + i * 22;
        top = sw_on(i) ? 90 : 150;
        gfx_rect(sw_on(i) ? COL_CYAN : COL_GREY, x, top, x + 12, 180);
    }

    dx = fx_mul(fx_cos(spin), 80) >> 7;
    dy = fx_mul(fx_sin(spin), 80) >> 7;
    gfx_line(COL_CYAN, 128 - dx, 96 - dy, 128 + dx, 96 + dy);

    /* palette: fade day -> night over 32 frames, then back */
    {
        int phase = (frame_no >> 7) & 1;
        int t = frame_no & 127;
        if (t <= 16) {
            if (phase == 0) gfx_pal_fade(DAY, NIGHT, t);
            else            gfx_pal_fade(NIGHT, DAY, t);
        }
    }

    spin = (spin + 1) & 63;
    frame_no++;
}

FPGA_APP(app_setup, app_frame)
