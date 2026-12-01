#include <stdint.h>

#define GFX_CMD (*(volatile uint32_t *)0x10000000u)
#define CMD_CLEAR    (0u << 30)
#define CMD_POLY     (1u << 30)
#define CMD_PRESENT  (2u << 30)
#define CMD_SETPAL   (3u << 30)

#include "palette.h"

static uint32_t pt(uint32_t col, int x, int y){
    return ((col & 3) << 16) | (((uint32_t)x & 0xFFu) << 8) | ((uint32_t)y & 0xFFu);
}

static void line(uint32_t col, int x0, int y0, int x1, int y1){
    GFX_CMD = CMD_POLY | 2;
    GFX_CMD = pt(col, x0, y0);
    GFX_CMD = pt(col, x1, y1);
}

const unsigned char testsprite_lines[] = {
    0, 0, 0, 32, 0,
    0, 13, 7, 18, 7,
    0, 18, 9, 19, 9,
    0, 12, 12, 13, 12,
    0, 16, 12, 18, 12,
    0, 18, 11, 19, 11,
    0, 10, 14, 12, 14,
    0, 16, 14, 20, 14,
    0, 16, 16, 20, 16,
    0, 10, 19, 12, 19,
    0, 14, 20, 15, 20,
    0, 16, 20, 17, 20,
    0, 11, 21, 12, 21,
    0, 13, 21, 14, 21,
    0, 15, 27, 17, 27,
    0, 11, 29, 13, 29,
    0, 0, 32, 32, 32,
    0, 0, 0, 0, 32,
    0, 32, 0, 32, 32,
    0, 13, 7, 13, 12,
    0, 13, 21, 13, 29,
    0, 18, 7, 18, 9,
    0, 18, 11, 18, 12,
    0, 19, 9, 19, 11,
    0, 12, 12, 12, 14,
    0, 12, 19, 12, 21,
    0, 16, 12, 16, 14,
    0, 16, 16, 16, 20,
    0, 10, 14, 10, 19,
    0, 20, 14, 20, 16,
    0, 14, 20, 14, 21,
    0, 15, 20, 15, 27,
    0, 17, 20, 17, 27,
    0, 11, 21, 11, 29,
};
const int testsprite_count = 34;

int main(void){
    int f = 0;
    int i = 0;
    Palette cur = PAL_DAY;
    pal_apply(&PAL_DAY);
    GFX_CMD = CMD_PRESENT;   /* palette sent after a PRESENT, as the header recommends */

    int px, py;
    px = 50; py =50;
    for (;;) {
        GFX_CMD = CMD_CLEAR;


    
        for(i = 0; i < testsprite_count; i += 5){
            
            line(1, testsprite_lines[i+1] + px, testsprite_lines[i+2] + py, testsprite_lines[i+3] + px,testsprite_lines[i+4] + py);

        }

        line(1, 0, 150, 255, 150);
        line(1, 60, 110, 200, 110);
        line(1, 60, 120, 200, 120);

        GFX_CMD = CMD_PRESENT;

        cur = PAL_DAY; pal_apply(&cur);
    }
    return 0;
}
