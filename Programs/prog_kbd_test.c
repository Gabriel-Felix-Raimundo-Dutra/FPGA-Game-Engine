#define GFX_HAS_IDLE_BIT 1

#include "fpga.h"
#include "ps2_kbd.h"

typedef struct { uint8_t key; int x, y; } KeyPos;

static const KeyPos KEYS[] = {
    { KEY_W,      28,  40 },
    { KEY_A,      10,  60 }, { KEY_S,     28,  60 }, { KEY_D,     46,  60 },
    { KEY_F,      84,  60 }, { KEY_G,    102,  60 },
    { KEY_UP,    190,  40 },
    { KEY_LEFT,  172,  60 }, { KEY_DOWN, 190,  60 }, { KEY_RIGHT, 208,  60 },
    { KEY_SPACE,  60, 120 }, { KEY_ENTER, 150, 120 },
};
#define NKEYS ((int)(sizeof KEYS / sizeof KEYS[0]))

static int f_presses;

void app_setup(void)
{
    kbd_init();
}

void app_frame(void)
{
    int i;

    kbd_poll();
    if (kbd_was_pressed(KEY_F)) f_presses++;

    gfx_clear(COL_BLACK);
    for (i = 0; i < NKEYS; i++) {
        const KeyPos *k = &KEYS[i];
        gfx_rect(COL_GREY, k->x, k->y, k->x + 16, k->y + 16);
        if (kbd_is_down(k->key)) {
            gfx_line(COL_CYAN, k->x, k->y, k->x + 16, k->y + 16);
            gfx_line(COL_CYAN, k->x + 16, k->y, k->x, k->y + 16);
        }
    }
    hex_num(f_presses);
}

FPGA_APP(app_setup, app_frame)