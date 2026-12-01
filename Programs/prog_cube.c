#include <stdint.h>

#define GFX_CMD (*(volatile uint32_t *)0x10000000u)

#define CMD_CLEAR    (0u << 30)
#define CMD_POLY     (1u << 30)
#define CMD_PRESENT  (2u << 30)
#define CMD_SETPAL   (3u << 30)

#define C_BG     0
#define C_BACK   1
#define C_FRONT  3

#define SIZE 40
#define CX   128
#define CY   96

static const int8_t SIN[64] = {
     0,  9, 19, 28, 37, 45, 53, 61,
    68, 74, 80, 85, 89, 92, 94, 96,
    96, 96, 94, 92, 89, 85, 80, 74,
    68, 61, 53, 45, 37, 28, 19,  9,
     0, -9,-19,-28,-37,-45,-53,-61,
   -68,-74,-80,-85,-89,-92,-94,-96,
   -96,-96,-94,-92,-89,-85,-80,-74,
   -68,-61,-53,-45,-37,-28,-19, -9
};

static const int8_t VX[8] = { -40,  40, -40,  40, -40,  40, -40,  40 };
static const int8_t VY[8] = { -40, -40,  40,  40, -40, -40,  40,  40 };
static const int8_t VZ[8] = { -40, -40, -40, -40,  40,  40,  40,  40 };

static int mul(int a, int b)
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

static uint32_t pt(uint32_t col, int x, int y)
{
    return ((col & 3) << 16) | (((uint32_t)x & 0xFFu) << 8) | ((uint32_t)y & 0xFFu);
}

int main(void)
{
    int t = 0;
    int i, b, j;
    int px[8], py[8], pz[8];

    GFX_CMD = CMD_SETPAL | (1u << 16) | 0x555u;
    GFX_CMD = CMD_SETPAL | (3u << 16) | 0x0EFu;

    for (;;) {
        int ay = t & 63;
        int ax = (t >> 1) & 63;
        int cy = SIN[(ay + 16) & 63], sy = SIN[ay];
        int cx = SIN[(ax + 16) & 63], sx = SIN[ax];

        for (i = 0; i < 8; i++) {
            int x = VX[i], y = VY[i], z = VZ[i];

            int x1 = (mul(x, cy) - mul(z, sy)) >> 7;
            int z1 = (mul(x, sy) + mul(z, cy)) >> 7;

            int y2 = (mul(y, cx) - mul(z1, sx)) >> 7;
            int z2 = (mul(y, sx) + mul(z1, cx)) >> 7;

            px[i] = CX + x1;
            py[i] = CY + y2;
            pz[i] = z2;
        }

        GFX_CMD = CMD_CLEAR;

        for (i = 0; i < 8; i++) {
            for (b = 1; b <= 4; b <<= 1) {
                j = i ^ b;
                if (j > i) {
                    uint32_t col = (pz[i] + pz[j] >= 0) ? C_FRONT : C_BACK;
                    GFX_CMD = CMD_POLY | 2;
                    GFX_CMD = pt(col, px[i], py[i]);
                    GFX_CMD = pt(col, px[j], py[j]);
                }
            }
        }

        GFX_CMD = CMD_PRESENT;
        t++;
    }
    return 0;
}
