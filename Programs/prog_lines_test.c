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

#define SPRITE_LINES_COUNT 14
const short sprite_lines[SPRITE_LINES_COUNT][4] = {
    {11, 4, 14, 5},
    {14, 5, 13, 8},
    {13, 8, 17, 12},
    {17, 12, 16, 14},
    {16, 14, 13, 12},
    {13, 12, 16, 18},
    {16, 18, 13, 21},
    {13, 21, 11, 16},
    {11, 16, 7, 21},
    {7, 21, 9, 11},
    {9, 11, 5, 8},
    {5, 8, 8, 5},
    {8, 5, 10, 8},
    {10, 8, 11, 4},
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

    int l = 0;
    for (;;) {
        GFX_CMD = CMD_CLEAR;


        for(l = 0; l < SPRITE_LINES_COUNT; l++){
            
            line(1, sprite_lines[l][0]+ px, sprite_lines[l][1] + py, sprite_lines[l][2] + px,sprite_lines[l][3] + py);

        }


        line(1, 0, 150, 255, 150);
        line(1, 60, 110, 200, 110);
        line(1, 60, 120, 200, 120);

        GFX_CMD = CMD_PRESENT;

        cur = PAL_DAY; pal_apply(&cur);
    }
    return 0;
}
