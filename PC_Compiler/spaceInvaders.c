#define GFX_HAS_IDLE_BIT 1

#include "fpga.h"
#include "ps2_kbd.h"

/* ---- Screen / layout (adjust to your display) ---- */
#define SCR_W        255
#define SCR_H        196

/* ---- Invaders ---- */
#define ROWS         3
#define COLS         9
#define INV_W        24
#define INV_H        16
#define INV_DX       24          /* horizontal spacing */
#define INV_DY       24          /* vertical spacing   */
#define INV_X0       20
#define INV_Y0       16
#define INV_STEP     4           /* pixels per move    */
#define INV_DROP     6           /* drop when hitting edge */

/* ---- Player ---- */
#define PLAYER_W     48
#define PLAYER_H     8
#define PLAYER_Y     150
#define PLAYER_SPEED 2

/* ---- Bullets ---- */
#define PBUL_SPEED   3
#define EBUL_SPEED   2

/* ---- State ---- */
static int alive[ROWS][COLS];
static int alive_count;
static int inv_x, inv_y, inv_dir;
static unsigned char step_timer, step_period;

static int px;
static int pb_active, pbx, pby;
static int eb_active, ebx, eby;

static int life_active, lx, ly;

static int score, lives, wave;
static unsigned char game_over;

#pragma region Sprites

// Generated from SpaceSprites1.png (48x48), epsilon=0.25
#define INVADER_SPR_CNT 29
const short InvaderSprite[INVADER_SPR_CNT][4] = {
    {1, 13, 4, 9},
    {4, 9, 10, 6},
    {10, 6, 13, 6},
    {13, 6, 19, 9},
    {19, 9, 22, 13},
    {22, 13, 22, 15},
    {22, 15, 19, 18},
    {19, 18, 15, 16},
    {15, 16, 12, 19},
    {12, 19, 11, 19},
    {11, 19, 8, 16},
    {8, 16, 4, 18},
    {4, 18, 1, 15},
    {1, 15, 1, 13},
    {0, 16, 4, 20},
    {4, 20, 5, 20},
    {5, 20, 7, 18},
    {7, 18, 8, 18},
    {8, 18, 11, 21},
    {11, 21, 12, 21},
    {12, 21, 15, 18},
    {15, 18, 19, 20},
    {19, 20, 23, 16},
    {23, 12, 21, 10},
    {21, 10, 21, 9},
    {21, 9, 14, 5},
    {14, 5, 9, 5},
    {9, 5, 3, 8},
    {3, 8, 0, 12},
};

#define TANK_BOTTOM_CNT 21
const short TankBottom[TANK_BOTTOM_CNT][4] = {
    {36, 35, 37, 36},
    {29, 35, 30, 36},
    {23, 35, 24, 36},
    {17, 35, 18, 36},
    {10, 35, 11, 36},
    {6, 34, 8, 32},
    {8, 32, 39, 32},
    {39, 32, 41, 34},
    {41, 34, 41, 38},
    {41, 38, 39, 40},
    {39, 40, 8, 40},
    {8, 40, 6, 38},
    {6, 38, 6, 34},
    {5, 33, 5, 39},
    {5, 39, 7, 41},
    {7, 41, 40, 41},
    {40, 41, 42, 39},
    {42, 39, 42, 33},
    {42, 33, 40, 31},
    {40, 31, 7, 31},
    {7, 31, 5, 33},
};

#define TANK_TOP_CNT 18
const short TankTop[TANK_TOP_CNT][4] = {
    {16, 27, 18, 25},
    {18, 25, 29, 25},
    {29, 25, 31, 27},
    {31, 27, 31, 30},
    {31, 30, 17, 31},
    {17, 31, 16, 27},
    {21, 15, 23, 17},
    {23, 17, 23, 23},
    {23, 23, 17, 24},
    {17, 24, 15, 26},
    {15, 26, 15, 32},
    {15, 32, 32, 32},
    {32, 32, 32, 26},
    {32, 26, 30, 24},
    {30, 24, 24, 23},
    {24, 23, 24, 17},
    {24, 17, 26, 15},
    {26, 15, 21, 15},
};

#define TANK_LOST_CNT 40
const short TankLost[TANK_LOST_CNT][4] = {
    {17, 35, 18, 36},
    {6, 38, 11, 36},
    {11, 36, 12, 32},
    {12, 32, 22, 32},
    {22, 32, 26, 37},
    {26, 37, 31, 35},
    {31, 35, 37, 36},
    {37, 36, 37, 32},
    {37, 32, 41, 34},
    {41, 34, 41, 38},
    {41, 38, 39, 40},
    {39, 40, 20, 40},
    {20, 40, 18, 38},
    {18, 38, 8, 40},
    {8, 40, 6, 38},
    {16, 27, 18, 25},
    {18, 25, 21, 25},
    {21, 25, 23, 30},
    {23, 30, 17, 31},
    {17, 31, 16, 27},
    {5, 37, 7, 41},
    {7, 41, 13, 41},
    {13, 41, 17, 39},
    {17, 39, 19, 41},
    {19, 41, 40, 41},
    {40, 41, 42, 39},
    {42, 39, 42, 33},
    {42, 33, 40, 31},
    {40, 31, 36, 31},
    {36, 31, 33, 35},
    {33, 35, 30, 34},
    {30, 34, 27, 36},
    {27, 36, 25, 34},
    {25, 34, 23, 24},
    {23, 24, 17, 24},
    {17, 24, 15, 26},
    {15, 26, 15, 30},
    {15, 30, 11, 31},
    {11, 31, 10, 34},
    {10, 34, 5, 37},
};

#pragma endregion


unsigned char rndtable[256] = {
    0,   8, 109, 220, 222, 241, 149, 107,  75, 248, 254, 140,  16,  66 ,
    74,  21, 211,  47,  80, 242, 154,  27, 205, 128, 161,  89,  77,  36 ,
    95, 110,  85,  48, 212, 140, 211, 249,  22,  79, 200,  50,  28, 188 ,
    52, 140, 202, 120,  68, 145,  62,  70, 184, 190,  91, 197, 152, 224 ,
    149, 104,  25, 178, 252, 182, 202, 182, 141, 197,   4,  81, 181, 242 ,
    145,  42,  39, 227, 156, 198, 225, 193, 219,  93, 122, 175, 249,   0 ,
    175, 143,  70, 239,  46, 246, 163,  53, 163, 109, 168, 135,   2, 235 ,
    25,  92,  20, 145, 138,  77,  69, 166,  78, 176, 173, 212, 166, 113 ,
    94, 161,  41,  50, 239,  49, 111, 164,  70,  60,   2,  37, 171,  75 ,
    136, 156,  11,  56,  42, 146, 138, 229,  73, 146,  77,  61,  98, 196 ,
    135, 106,  63, 197, 195,  86,  96, 203, 113, 101, 170, 247, 181, 113 ,
    80, 250, 108,   7, 255, 237, 129, 226,  79, 107, 112, 166, 103, 241 ,
    24, 223, 239, 120, 198,  58,  60,  82, 128,   3, 184,  66, 143, 224 ,
    145, 224,  81, 206, 163,  45,  63,  90, 168, 114,  59,  33, 159,  95 ,
    28, 139, 123,  98, 125, 196,  15,  70, 194, 253,  54,  14, 109, 226 ,
    71,  17, 161,  93, 186,  87, 244, 138,  20,  52, 123, 251,  26,  36 ,
    17,  46,  52, 231, 232,  76,  31, 221,  84,  37, 216, 165, 212, 106 ,
    197, 242,  98,  43,  39, 175, 254, 145, 190,  84, 118, 222, 187, 136 ,
    120, 163, 236, 249
};

unsigned char rndindex = 0;

short int rnd (void){
    rndindex++;

    return rndtable[rndindex];
}


static void start_wave(void){
    int r, c;

    for (r = 0; r < ROWS; r++)
        for (c = 0; c < COLS; c++)
            alive[r][c] = 1;
    alive_count = ROWS * COLS;

    inv_x = INV_X0;
    inv_y = INV_Y0;
    inv_dir = 1;

    step_period = 24 - wave * 3;
    if (step_period < 4) step_period = 4;
    step_timer = 0;

    pb_active = 0;
    eb_active = 0;
}

static void reset_game(void){
    score = 0;
    lives = 3;
    wave = 1;
    game_over = 0;
    px = (SCR_W - PLAYER_W) / 2;
    start_wave();
}

static int hit_invader(int x, int y){
    int r, c, ix, iy;

    for (r = 0; r < ROWS; r++) {
        for (c = 0; c < COLS; c++) {
            if (!alive[r][c]) continue;
            ix = inv_x + c * INV_DX;
            iy = inv_y + r * INV_DY;

            if (x >= ix && x < ix + INV_W && y >= iy && y < iy + INV_H) {
                alive[r][c] = 0;
                alive_count--;

                if(rnd() & 2 && rnd() >= 220 && life_active == 0){
                    life_active = 1;
                    lx = x - 4;
                    ly = inv_y + r;
                }
                    
                return 1;
            }



        }
    }
    return 0;
}

static void enemy_fire(void)
{
    int c = (int)(rnd() % COLS);
    int r;

    for (r = ROWS - 1; r >= 0; r--) {
        if (alive[r][c]) {
            eb_active = 1;
            ebx = inv_x + c * INV_DX + INV_W / 2;
            eby = inv_y + r * INV_DY + INV_H;
            return;
        }
    }
}

static void move_invaders(void)
{
    int r, c, lc = -1, rc = -1, left, right;

    for (c = 0; c < COLS; c++)
        for (r = 0; r < ROWS; r++)
            if (alive[r][c]) {
                if (lc < 0) lc = c;
                rc = c;
            }
    if (lc < 0) return;

    left  = inv_x + lc * INV_DX;
    right = inv_x + rc * INV_DX + INV_W;

    if ((inv_dir > 0 && right + INV_STEP > SCR_W - 2) ||
        (inv_dir < 0 && left - INV_STEP < 2)) {
        inv_dir = -inv_dir;
        inv_y += INV_DROP;
    } else {
        inv_x += inv_dir * INV_STEP;
    }

    if (inv_y + (ROWS - 1) * INV_DY + INV_H >= PLAYER_Y)
        game_over = 1;
}

static void update(void){

    if (kbd_is_down(KEY_LEFT)  || kbd_is_down(KEY_A)) px -= PLAYER_SPEED;
    if (kbd_is_down(KEY_RIGHT) || kbd_is_down(KEY_D)) px += PLAYER_SPEED;
    if (px < 0) px = 0;
    if (px > SCR_W - PLAYER_W) px = SCR_W - PLAYER_W;


    if (kbd_was_pressed(KEY_SPACE) && !pb_active) {
        pb_active = 1;
        pbx = px + 24;
        pby = PLAYER_Y + 16;
    }
    if (pb_active) {

        pby -= PBUL_SPEED;
        if (pby < 0)
            pb_active = 0;

        else if (hit_invader(pbx, pby)) {
            pb_active = 0;
            score += 10;
        }
    }

    if (life_active == 1) {
        ly += EBUL_SPEED;

        if (ly > SCR_H)
            life_active = 0;

        else if (ly - 16 >= PLAYER_Y &&
                 lx >= px && lx <= px + PLAYER_W) {

            life_active = 0;
            lives++;

            if (lives > 3)
                lives = 3;

        }
    } 

    if (eb_active) {
        eby += EBUL_SPEED;

        if (eby > SCR_H)
            eb_active = 0;

        else if (eby - 16 >= PLAYER_Y &&
                 ebx >= px && ebx <= px + PLAYER_W) {

            eb_active = 0;
            lives--;

            if (lives <= 0)
                game_over = 1;

        }
    } else if ((rnd() & 31) == 0) {
        enemy_fire();
    }


    if (++step_timer >= step_period) {
        step_timer = 0;
        move_invaders();
    }

    if (alive_count == 0) {
        wave++;
        start_wave();
    }
}

static void draw(void){
    int r, c, ix, iy, i;

    gfx_clear(COL_BLACK);

    for (r = 0; r < ROWS; r++) {
        for (c = 0; c < COLS; c++) {
            if (!alive[r][c]) continue;

            ix = inv_x + c * INV_DX;
            iy = inv_y + r * INV_DY;
            
            for(i = 0; i < INVADER_SPR_CNT; i++){
                gfx_line(COL_ORANGE,
                    InvaderSprite[i][0] + ix, InvaderSprite[i][1] + iy,
                    InvaderSprite[i][2] + ix, InvaderSprite[i][3] + iy);
            }

        }
    }



    if (pb_active)
        gfx_rect(COL_CYAN, pbx - 1, pby, pbx + 1, pby + 4);

    if (life_active)
        gfx_rect(COL_CYAN, lx - 2, ly - 2, lx + 2, ly + 2);

    if (eb_active){
        gfx_rect(COL_ORANGE, ebx - 1, eby, ebx + 1, eby + 4);}


    for (i = 0; i < lives; i++)
        gfx_rect(COL_CYAN, 4 + i * 10, 4, 4 + i * 10 + 6, 8);

    if (game_over) {

        for(i = 0; i < TANK_LOST_CNT; i++){
            gfx_line(COL_CYAN,
                TankLost[i][0] + px, TankLost[i][1] + PLAYER_Y,
                TankLost[i][2] + px, TankLost[i][3] + PLAYER_Y);
        }

        gfx_line(COL_GREY, 0, 0, SCR_W - 1, SCR_H - 1);
        gfx_line(COL_GREY, SCR_W - 1, 0, 0, SCR_H - 1);
    }else{

        for(i = 0; i < TANK_BOTTOM_CNT; i++){
            gfx_line(COL_CYAN,
                TankBottom[i][0] + px, TankBottom[i][1] + PLAYER_Y,
                TankBottom[i][2] + px, TankBottom[i][3] + PLAYER_Y);
        }

        for(i = 0; i < TANK_TOP_CNT; i++){
            gfx_line(COL_CYAN,
                TankTop[i][0] + px, TankTop[i][1] + PLAYER_Y,
                TankTop[i][2] + px, TankTop[i][3] + PLAYER_Y);
        }

    }
}

void app_setup(void) {
    kbd_init();
    rndindex = 0;
    reset_game();
}

void app_frame(void)
{
    kbd_poll();

    if (game_over) {
        if (kbd_was_pressed(KEY_ENTER))
            reset_game();
    } else {
        update();
    }

    draw();
    hex_num(score);
}

FPGA_APP(app_setup, app_frame)