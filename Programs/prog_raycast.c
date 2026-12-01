#include "fpga.h"
#include "prog_raytab.h"

#define MAP_W 16
#define MAP_H 16

#define PLAYER_R    40    /* collision radius, 1/256 cell */
#define MOVE_SPEED   5    /* 1/256 cell per frame */
#define TURN_SPEED   8    /* 1/1024 turn per frame */

/* '0' = empty, anything else = wall */
static const char MAPROWS[MAP_H][MAP_W + 1] = {
    "1111111111111111",
    "1000000000000001",
    "1000110000011001",
    "1000110000000001",
    "1000000000000001",
    "1011100000111001",
    "1000000000100001",
    "1000000000100001",
    "1000011100000001",
    "1000010000000001",
    "1000010000011101",
    "1000000000010001",
    "1000000000010001",
    "1000001110000001",
    "1000000000000001",
    "1111111111111111",
};

static int px, py;     /* player position, 1/256 cell units */
static int ang;        /* player facing, 0..RT_N-1 */

/* cos and sin of an angle, scaled by 1024 */
static inline int cos_a(int a) { return RT_COS[a & (RT_N - 1)]; }
static inline int sin_a(int a) { return RT_COS[(a - RT_QUARTER) & (RT_N - 1)]; }

static int wall_at(int x8, int y8)
{
    int cx = x8 >> 8, cy = y8 >> 8;
    if (cx < 0 || cy < 0 || cx >= MAP_W || cy >= MAP_H) return 1;
    return MAPROWS[cy][cx] != '0';
}

/* true if a box of radius PLAYER_R around (x8, y8) touches a wall */
static int blocked(int x8, int y8)
{
    return wall_at(x8 - PLAYER_R, y8 - PLAYER_R) ||
           wall_at(x8 + PLAYER_R, y8 - PLAYER_R) ||
           wall_at(x8 - PLAYER_R, y8 + PLAYER_R) ||
           wall_at(x8 + PLAYER_R, y8 + PLAYER_R);
}

/* move forward (+1), back (-1), or stay (0). Each axis is tested separately,
 * so the player slides along walls instead of stopping dead. */
static void move_player(int dir)
{
    int step = fx_mul(MOVE_SPEED, dir);
    int nx = px + (fx_mul(cos_a(ang), step) >> 10);
    int ny = py + (fx_mul(sin_a(ang), step) >> 10);
    if (!blocked(nx, py)) px = nx;
    if (!blocked(px, ny)) py = ny;
}

static void render(void)
{
    int x;

    gfx_clear(COL_BLACK);

    for (x = 0; x < FB_W; x++) {
        int r  = (ang + RT_OFF[x]) & (RT_N - 1);   /* this column's ray angle */
        int c  = RT_COS[r];
        int s  = sin_a(r);
        int ddx = RT_DDX[r];                  /* 1/|cos| in 8.8 */
        int ddy = RT_DDX[(r - RT_QUARTER) & (RT_N - 1)];   /* 1/|sin| in 8.8 */
        int fx = px & 255, fy = py & 255;     /* position inside the current cell */
        int mapx = px >> 8, mapy = py >> 8;
        int stepx, stepy, sdx, sdy;
        int side = 0, hit = 0, n;
        int perp, dist, d16, h, top, bottom;

        /* distance from the player to the first grid line in each axis */
        if (c < 0) { stepx = -1; sdx = fx_mul(fx, ddx) >> 8; }
        else       { stepx =  1; sdx = fx_mul(256 - fx, ddx) >> 8; }
        if (s < 0) { stepy = -1; sdy = fx_mul(fy, ddy) >> 8; }
        else       { stepy =  1; sdy = fx_mul(256 - fy, ddy) >> 8; }

        /* DDA: always step into whichever grid line is nearer */
        for (n = 0; !hit && n < 64; n++) {
            if (sdx < sdy) {
                sdx += ddx;
                mapx += stepx;
                side = 0;
            } else {
                sdy += ddy;
                mapy += stepy;
                side = 1;
            }
            if (mapx < 0 || mapy < 0 || mapx >= MAP_W || mapy >= MAP_H ||
                MAPROWS[mapy][mapx] != '0')
                hit = 1;
        }

        /* distance to the wall along this ray, 8.8 cells */
        perp = (side == 0) ? (sdx - ddx) : (sdy - ddy);

        /* remove fisheye: project onto the view direction */
        dist = fx_mul(perp, RT_COSOFF[x]) >> 10;

        /* wall height, from the distance in 1/16 cell units */
        d16 = dist >> 4;
        if (d16 < 0) d16 = 0;
        if (d16 > 511) d16 = 511;
        h = RT_HT[d16];

        top = (FB_H - h) >> 1;
        bottom = top + h;

        gfx_line(COL_GREY, x, bottom, x, FB_H - 1);                      /* floor */
        gfx_line(side ? COL_CYAN : COL_ORANGE, x, top, x, bottom);       /* wall  */
    }
}

void app_setup(void)
{
    px = 8 * 256 + 128;   /* centre of cell (8, 12), open floor in the middle room */
    py = 12 * 256 + 128;
    ang = 3 * RT_QUARTER; /* facing north (up the screen) */
}

void app_frame(void)
{
    int fwd  = sw_on(5) - sw_on(6);
    int turn = sw_on(8) - sw_on(7);

    ang = (ang + fx_mul(turn, TURN_SPEED)) & (RT_N - 1);
    move_player(fwd);
    render();
}

FPGA_APP(app_setup, app_frame)
