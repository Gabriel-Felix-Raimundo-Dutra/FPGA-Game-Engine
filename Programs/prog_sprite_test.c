#include <stdint.h>
#include "palette.h"

/* ---------------- memory map ---------------- */
#define GFX_CMD     (*(volatile uint32_t *)0x10000000u)
#define GFX_STATUS  (*(volatile uint32_t *)0x10000004u)
#define IO_IN       (*(volatile uint32_t *)0x20000000u)
#define IO_OUT      (*(volatile uint32_t *)0x20000004u)

#pragma region Keyboard

#define BTN(n) (1u << (16 + (n)))
#define SW(n)  (1u << (n))

#define PLAYER_SIZE 7

typedef struct { int fwd, back, block, low, jump, attack; } Pad;

static uint32_t in_now, in_prev;

static void read_pads(Pad pad[2]){
    uint32_t rise;
    in_prev = in_now;
    in_now  = IO_IN;
    rise    = in_now & ~in_prev;

    pad[0].attack = (rise   & BTN(0)) != 0;   /* P1 attack  = BUTTON0 */
    pad[0].jump   = (rise   & BTN(1)) != 0;   /* P1 jump    = BUTTON1 */
    pad[0].fwd    = (in_now & SW(0)) != 0;    /* P1 advance = SW0    */
    pad[0].back   = (in_now & SW(1)) != 0;    /* P1 retreat = SW1    */
    pad[0].block  = (in_now & SW(2)) != 0;    /* P1 block   = SW2    */
    pad[0].low    = (in_now & SW(3)) != 0;    /* P1 low     = SW3    */

    pad[1].attack = (rise   & BTN(2)) != 0;   /* P2 attack  = BUTTON2 */
    pad[1].jump   = (rise   & SW(9)) != 0;    /* P2 jump    = flip SW9 up */
    pad[1].fwd    = (in_now & SW(8)) != 0;    /* P2 advance = SW8    */
    pad[1].back   = (in_now & SW(7)) != 0;    /* P2 retreat = SW7    */
    pad[1].block  = (in_now & SW(6)) != 0;    /* P2 block   = SW6    */
    pad[1].low    = (in_now & SW(5)) != 0;    /* P2 low     = SW5    */
}

int force = 0;
static void moveSprite(short int* x, short int* y, Pad* p){    
    if (p->fwd && !p->back)      *x += 2;
    else if (p->back && !p->fwd) *x -= 2;


    *y += 2 - force;

    force -= 1;

    if(*y > 150) {
        *y = 150;
        force = -2;

        if (p->jump) force = 15;
    }


    if(*x < 0) *x = 0;
    if(*x > 255 - PLAYER_SIZE) *x = 255 - PLAYER_SIZE;

}

#pragma endregion

#pragma  region Graphics

#define GFX_CMD (*(volatile uint32_t *)0x10000000u)
#define CMD_CLEAR    (0u << 30)
#define CMD_POLY     (1u << 30)
#define CMD_PRESENT  (2u << 30)
#define CMD_SETPAL   (3u << 30)


static uint32_t pt(uint32_t col, int x, int y)
{
    return ((col & 3) << 16) | (((uint32_t)x & 0xFFu) << 8) | ((uint32_t)y & 0xFFu);
}

static void line(uint32_t col, int x0, int y0, int x1, int y1)
{
    GFX_CMD = CMD_POLY | 2;
    GFX_CMD = pt(col, x0, y0);
    GFX_CMD = pt(col, x1, y1);
}

#pragma endregion

static void DrawSprite(int x, int y, Pad* p){


    for(short int i = 0; i < PLAYER_SIZE; i++){
        line(1, x, y+i, x + PLAYER_SIZE, y+i);

    }



}

int main(void)
{
    int f = 0;
    int i;

    Palette cur = PAL_PAPER;
    pal_apply(&PAL_PAPER);
    
    GFX_CMD = CMD_PRESENT;

    const short int SUN_SIZE = 25;
    const short int GROUND_TICC = 50;

    short int ground_x = 0;
    short int ground_y = 0;

    short int px = 50;
    short int py = 125;
    short int sw = 0;

    Pad pad[2];

    for (;;) {
        GFX_CMD = CMD_CLEAR;

        for(short int i = 0; i < SUN_SIZE; i++){
            line(1, 25+i, 25, 25+i, 25 + SUN_SIZE);  
        }

        ground_x = 0;
        ground_y = 0;

        read_pads(pad);
        moveSprite(&px, &py, &pad[0]);

        for(short int i = 0; i < 10; i++){
            line(2,     75,     150,    165,   140 + i);
            line(2,     165,    140 + i,    255,   150);
        }

        for(short int i = 0; i < GROUND_TICC; i++){
            line(2,     0,      150+i,    255,    150+i);

        }



        DrawSprite(px,py,&pad[0]);

        GFX_CMD = CMD_PRESENT;
    }
    return 0;
}
