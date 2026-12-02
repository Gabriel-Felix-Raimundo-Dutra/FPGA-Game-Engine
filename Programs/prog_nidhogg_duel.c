#define GFX_HAS_IDLE_BIT 1
//#define TOGGLE_HITBOXES 1

#include "fpga.h"
#include "ps2_kbd.h"

#pragma region Keyboard

typedef struct { uint8_t key; int x, y; } KeyPos;

static const KeyPos KEYS[] = {
    { KEY_W,      28,  40 },
    { KEY_A,      10,  60 }, { KEY_S,     28,  60 }, { KEY_D,     46,  60 },{ KEY_SPACE,  64, 60 },

    { KEY_UP,    210,  40 },
    { KEY_LEFT,  192,  60 }, { KEY_DOWN, 210,  60 }, { KEY_RIGHT, 228,  60 }, { KEY_RSHIFT, 174, 60 }
};
#define NKEYS ((int)(sizeof KEYS / sizeof KEYS[0]))

#pragma endregion

#pragma region Vars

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

short int getRandom (void){
    rndindex++;

    return rndtable[rndindex];
}

int var = 0;
int i;

short int SWORD_OFFSETX = 0;
short int SWORD_OFFSETY = 0;

#define IDLE 0
#define MOVING1 1
#define MOVING2 2
#define ATTACKING 3

#define UP 0
#define MIDDLE 1
#define DOWN 2
#define STUN 6
#define DEAD 7

#define ATK_UP 3
#define ATK_MIDDLE 4
#define ATK_DOWN 5

#define WALK_ANIM_FRMS 10
#define SWITCH_EFFECT_FRMS 15
#define DEAD_DELAY_MAX 150
#define DEAD_DELAY_HALF 70

#pragma endregion

#pragma region Sprites


#define IDLE_SPRITE 18
const short idle[IDLE_SPRITE][4] = {
    {20, 31, 19, 40},
    {19, 40, 17, 42},
    {17, 42, 17, 43},
    {17, 43, 21, 43},
    {21, 43, 21, 41},
    {21, 41, 22, 40},
    {22, 40, 22, 35},
    {22, 35, 24, 31},
    {24, 31, 27, 35},
    {27, 35, 25, 39},
    {25, 39, 25, 42},
    {25, 42, 29, 43},
    {29, 43, 29, 42},
    {29, 42, 27, 41},
    {27, 41, 30, 36},
    {30, 36, 30, 34},
    {30, 34, 27, 31},
    {27, 31, 20, 31},
};

#define MOVING_1 23
const short moving_1[MOVING_1][4] = {
    {13, 38, 14, 42},
    {14, 42, 15, 40},
    {15, 40, 18, 37},
    {18, 37, 20, 37},
    {20, 37, 20, 36},
    {20, 36, 22, 35},
    {22, 35, 22, 33},
    {22, 33, 24, 32},
    {24, 32, 29, 35},
    {29, 35, 29, 41},
    {29, 41, 30, 43},
    {30, 43, 34, 43},
    {34, 43, 34, 42},
    {34, 42, 31, 38},
    {31, 38, 31, 35},
    {31, 35, 30, 33},
    {30, 33, 26, 30},
    {26, 30, 21, 30},
    {21, 30, 20, 31},
    {20, 31, 20, 34},
    {20, 34, 19, 35},
    {19, 35, 15, 36},
    {15, 36, 13, 38},
};

#define MOVING_2 19
const short moving_2[MOVING_2][4] = {
    {30, 33, 26, 31},
    {26, 31, 22, 31},
    {22, 31, 22, 33},
    {22, 33, 24, 33},
    {24, 33, 25, 34},
    {25, 34, 23, 36},
    {23, 36, 21, 36},
    {21, 36, 21, 40},
    {21, 40, 29, 36},
    {29, 36, 30, 33},
    {25, 32, 22, 42},
    {22, 42, 24, 43},
    {24, 43, 27, 43},
    {27, 43, 25, 41},
    {25, 41, 26, 39},
    {26, 39, 26, 36},
    {26, 36, 27, 35},
    {27, 35, 27, 32},
    {27, 32, 25, 32},
};



// Generated from Sprites11.png (48x48), epsilon=0.25
#define DEAD_FRMS 80
const short dead[DEAD_FRMS][4] = {
    {14, 14, 13, 15},
    {13, 15, 13, 17},
    {13, 17, 12, 18},
    {12, 18, 12, 19},
    {12, 19, 13, 20},
    {13, 20, 13, 22},
    {13, 22, 19, 22},
    {19, 22, 20, 23},
    {20, 23, 20, 26},
    {20, 26, 21, 27},
    {21, 27, 21, 35},
    {21, 35, 20, 36},
    {20, 36, 20, 41},
    {20, 41, 19, 42},
    {19, 42, 19, 43},
    {19, 43, 22, 43},
    {22, 43, 22, 38},
    {22, 38, 23, 37},
    {23, 37, 23, 31},
    {23, 31, 24, 30},
    {24, 30, 25, 31},
    {25, 31, 25, 32},
    {25, 32, 26, 32},
    {26, 32, 28, 34},
    {28, 34, 28, 35},
    {28, 35, 27, 36},
    {27, 36, 27, 37},
    {27, 37, 26, 38},
    {26, 38, 26, 39},
    {26, 39, 27, 40},
    {27, 40, 27, 41},
    {27, 41, 28, 41},
    {28, 41, 29, 42},
    {29, 42, 31, 42},
    {31, 42, 31, 41},
    {31, 41, 30, 41},
    {30, 41, 29, 40},
    {29, 40, 29, 37},
    {29, 37, 30, 36},
    {30, 36, 30, 32},
    {30, 32, 29, 32},
    {29, 32, 26, 29},
    {26, 29, 26, 28},
    {26, 28, 27, 27},
    {27, 27, 28, 28},
    {28, 28, 29, 28},
    {29, 28, 30, 29},
    {30, 29, 33, 29},
    {33, 29, 34, 28},
    {34, 28, 35, 28},
    {35, 28, 35, 26},
    {35, 26, 33, 26},
    {33, 26, 32, 27},
    {32, 27, 31, 27},
    {31, 27, 30, 26},
    {30, 26, 29, 26},
    {29, 26, 28, 25},
    {28, 25, 28, 24},
    {28, 24, 26, 22},
    {26, 22, 26, 21},
    {26, 21, 23, 18},
    {23, 18, 24, 17},
    {24, 17, 24, 14},
    {24, 14, 23, 13},
    {23, 13, 23, 12},
    {23, 12, 19, 12},
    {19, 12, 19, 15},
    {19, 15, 20, 16},
    {20, 16, 20, 17},
    {20, 17, 21, 18},
    {21, 18, 20, 19},
    {20, 19, 17, 19},
    {17, 19, 16, 20},
    {16, 20, 14, 18},
    {14, 18, 15, 17},
    {15, 17, 15, 16},
    {15, 16, 14, 15},
    {14, 15, 15, 14},
    {15, 14, 16, 14},
    {16, 14, 14, 14},
};


#define ATTACKING_SPRITE 32
const short attacking[ATTACKING_SPRITE][4] = {
    {5, 5, 7, 4},
    {7, 4, 8, 5},
    {8, 5, 8, 7},
    {8, 7, 10, 8},
    {10, 8, 10, 5},
    {10, 5, 11, 4},
    {11, 4, 13, 4},
    {13, 4, 14, 5},
    {14, 5, 14, 7},
    {14, 7, 13, 8},
    {13, 8, 15, 10},
    {15, 10, 20, 10},
    {20, 10, 22, 12},
    {22, 12, 21, 13},
    {21, 13, 15, 13},
    {15, 13, 13, 12},
    {13, 12, 13, 13},
    {13, 13, 16, 16},
    {16, 16, 15, 20},
    {15, 20, 13, 21},
    {13, 21, 12, 20},
    {12, 20, 13, 17},
    {13, 17, 11, 16},
    {11, 16, 10, 19},
    {10, 19, 8, 21},
    {8, 21, 7, 21},
    {7, 21, 6, 19},
    {6, 19, 9, 14},
    {9, 14, 9, 11},
    {9, 11, 8, 11},
    {8, 11, 5, 8},
    {5, 8, 5, 5},
};

#define SWORD_UP 32
const short sword_up[SWORD_UP][4] = {
    {25, 18, 26, 17},
    {26, 17, 27, 18},
    {27, 18, 26, 19},
    {26, 19, 25, 18},
    {16, 13, 14, 17},
    {14, 17, 14, 21},
    {14, 21, 18, 21},
    {18, 21, 21, 23},
    {21, 23, 21, 30},
    {21, 30, 26, 30},
    {26, 30, 26, 21},
    {26, 21, 27, 20},
    {27, 20, 29, 20},
    {29, 20, 30, 19},
    {30, 19, 35, 19},
    {35, 19, 36, 20},
    {36, 20, 38, 20},
    {38, 20, 38, 18},
    {38, 18, 36, 17},
    {36, 17, 29, 17},
    {29, 17, 27, 18},
    {27, 18, 26, 17},
    {26, 17, 26, 12},
    {26, 12, 22, 12},
    {22, 12, 22, 18},
    {22, 18, 21, 19},
    {21, 19, 17, 19},
    {17, 19, 16, 17},
    {16, 17, 17, 15},
    {17, 15, 19, 14},
    {19, 14, 19, 13},
    {19, 13, 16, 13},
};

#define SWORD_ATKUP 31
const short sword_atku[SWORD_ATKUP][4] = {
    {26, 19, 27, 18},
    {27, 18, 31, 18},
    {31, 18, 32, 19},
    {32, 19, 31, 20},
    {31, 20, 27, 20},
    {27, 20, 26, 19},
    {13, 13, 13, 14},
    {13, 14, 15, 15},
    {15, 15, 17, 20},
    {17, 20, 21, 21},
    {21, 21, 23, 23},
    {23, 23, 20, 28},
    {20, 28, 20, 30},
    {20, 30, 26, 30},
    {26, 30, 30, 22},
    {30, 22, 35, 21},
    {35, 21, 42, 17},
    {42, 17, 44, 17},
    {44, 17, 44, 15},
    {44, 15, 42, 15},
    {42, 15, 37, 18},
    {37, 18, 32, 19},
    {32, 19, 31, 18},
    {31, 18, 31, 13},
    {31, 13, 27, 13},
    {27, 13, 27, 18},
    {27, 18, 24, 20},
    {24, 20, 23, 19},
    {23, 19, 19, 18},
    {19, 18, 15, 13},
    {15, 13, 13, 13},
};

#define SWORD_MIDDLE 28
const short sword_middle[SWORD_MIDDLE][4] = {
    {14, 17, 14, 21},
    {14, 21, 18, 21},
    {18, 21, 21, 23},
    {21, 23, 21, 30},
    {21, 30, 26, 30},
    {26, 30, 26, 24},
    {26, 24, 27, 23},
    {27, 23, 29, 25},
    {29, 25, 34, 25},
    {34, 25, 38, 23},
    {38, 23, 38, 21},
    {38, 21, 36, 21},
    {36, 21, 35, 23},
    {35, 23, 30, 23},
    {30, 23, 28, 22},
    {28, 22, 25, 18},
    {25, 18, 26, 17},
    {26, 17, 26, 12},
    {26, 12, 22, 12},
    {22, 12, 22, 18},
    {22, 18, 21, 19},
    {21, 19, 17, 19},
    {17, 19, 16, 18},
    {16, 18, 17, 15},
    {17, 15, 19, 14},
    {19, 14, 19, 13},
    {19, 13, 16, 13},
    {16, 13, 14, 17},
};

#define SWORD_ATKMIDDLE 35
const short sword_atkm[SWORD_ATKMIDDLE][4] = {
    {13, 13, 13, 14},
    {13, 14, 15, 15},
    {15, 15, 17, 20},
    {17, 20, 21, 21},
    {21, 21, 23, 23},
    {23, 23, 20, 28},
    {20, 28, 20, 30},
    {20, 30, 26, 30},
    {26, 30, 28, 25},
    {28, 25, 31, 22},
    {31, 22, 33, 23},
    {33, 23, 36, 23},
    {36, 23, 37, 24},
    {37, 24, 40, 24},
    {40, 24, 43, 26},
    {43, 26, 46, 26},
    {46, 26, 46, 23},
    {46, 23, 44, 24},
    {44, 24, 43, 23},
    {43, 23, 37, 22},
    {37, 22, 36, 21},
    {36, 21, 33, 21},
    {33, 21, 32, 20},
    {32, 20, 27, 20},
    {27, 20, 26, 19},
    {26, 19, 27, 18},
    {27, 18, 31, 18},
    {31, 18, 31, 13},
    {31, 13, 27, 13},
    {27, 13, 27, 18},
    {27, 18, 24, 20},
    {24, 20, 23, 19},
    {23, 19, 19, 18},
    {19, 18, 15, 13},
    {15, 13, 13, 13},
};

#define SWORD_DOWN 24
const short sword_down[SWORD_DOWN][4] = {
    {16, 13, 14, 17},
    {14, 17, 14, 21},
    {14, 21, 18, 21},
    {18, 21, 21, 23},
    {21, 23, 21, 30},
    {21, 30, 26, 30},
    {26, 30, 27, 28},
    {27, 28, 31, 31},
    {31, 31, 33, 31},
    {33, 31, 33, 29},
    {33, 29, 32, 29},
    {32, 29, 29, 26},
    {29, 26, 25, 18},
    {25, 18, 26, 17},
    {26, 17, 26, 12},
    {26, 12, 22, 12},
    {22, 12, 22, 18},
    {22, 18, 21, 19},
    {21, 19, 17, 19},
    {17, 19, 16, 18},
    {16, 18, 17, 15},
    {17, 15, 19, 14},
    {19, 14, 19, 13},
    {19, 13, 16, 13},
};

#define SWORD_ATKDOWN 22
const short sword_atkd[SWORD_ATKDOWN][4] = {
    {13, 13, 17, 20},
    {17, 20, 21, 21},
    {21, 21, 23, 23},
    {23, 23, 20, 28},
    {20, 28, 20, 30},
    {20, 30, 26, 30},
    {26, 30, 29, 24},
    {29, 24, 40, 30},
    {40, 30, 42, 30},
    {42, 30, 42, 28},
    {42, 28, 35, 25},
    {35, 25, 30, 20},
    {30, 20, 26, 19},
    {26, 19, 27, 18},
    {27, 18, 31, 18},
    {31, 18, 31, 13},
    {31, 13, 27, 13},
    {27, 13, 27, 18},
    {27, 18, 24, 20},
    {24, 20, 19, 18},
    {19, 18, 15, 13},
    {15, 13, 13, 13},
};

// Generated from Sprites10.png (48x48), epsilon=0.25
#define SWORD 16
const short sword[SWORD][4] = {
    {15, 23, 15, 24},
    {15, 24, 17, 24},
    {17, 24, 18, 25},
    {18, 25, 18, 26},
    {18, 26, 19, 26},
    {19, 26, 19, 25},
    {19, 25, 20, 24},
    {20, 24, 35, 24},
    {35, 24, 35, 23},
    {35, 23, 20, 23},
    {20, 23, 19, 22},
    {19, 22, 19, 21},
    {19, 21, 18, 21},
    {18, 21, 18, 22},
    {18, 22, 17, 23},
    {17, 23, 15, 23},
};

#define WINNER_POSE_SIZE 80
const short winnerPose[WINNER_POSE_SIZE][4] = {
    {11, 7, 11, 9},
    {11, 9, 12, 10},
    {12, 10, 12, 13},
    {12, 13, 13, 14},
    {13, 14, 13, 16},
    {13, 16, 14, 17},
    {14, 17, 15, 17},
    {15, 17, 16, 18},
    {16, 18, 18, 18},
    {18, 18, 19, 19},
    {19, 19, 20, 19},
    {20, 19, 21, 20},
    {21, 20, 21, 27},
    {21, 27, 20, 28},
    {20, 28, 20, 30},
    {20, 30, 19, 31},
    {19, 31, 19, 36},
    {19, 36, 18, 37},
    {18, 37, 18, 41},
    {18, 41, 17, 42},
    {17, 42, 17, 43},
    {17, 43, 20, 43},
    {20, 43, 20, 39},
    {20, 39, 21, 38},
    {21, 38, 21, 33},
    {21, 33, 22, 32},
    {22, 32, 22, 29},
    {22, 29, 23, 28},
    {23, 28, 24, 28},
    {24, 28, 25, 29},
    {25, 29, 25, 32},
    {25, 32, 26, 33},
    {26, 33, 26, 38},
    {26, 38, 27, 39},
    {27, 39, 27, 43},
    {27, 43, 30, 43},
    {30, 43, 30, 42},
    {30, 42, 29, 41},
    {29, 41, 29, 37},
    {29, 37, 28, 36},
    {28, 36, 28, 31},
    {28, 31, 27, 30},
    {27, 30, 27, 28},
    {27, 28, 26, 27},
    {26, 27, 26, 20},
    {26, 20, 27, 19},
    {27, 19, 28, 19},
    {28, 19, 29, 18},
    {29, 18, 31, 18},
    {31, 18, 32, 17},
    {32, 17, 33, 17},
    {33, 17, 34, 16},
    {34, 16, 34, 14},
    {34, 14, 35, 13},
    {35, 13, 35, 10},
    {35, 10, 36, 9},
    {36, 9, 36, 7},
    {36, 7, 34, 7},
    {34, 7, 34, 9},
    {34, 9, 33, 10},
    {33, 10, 33, 13},
    {33, 13, 30, 16},
    {30, 16, 28, 16},
    {28, 16, 27, 17},
    {27, 17, 26, 17},
    {26, 17, 25, 16},
    {25, 16, 26, 15},
    {26, 15, 26, 10},
    {26, 10, 21, 10},
    {21, 10, 21, 15},
    {21, 15, 22, 16},
    {22, 16, 21, 17},
    {21, 17, 20, 17},
    {20, 17, 19, 16},
    {19, 16, 17, 16},
    {17, 16, 14, 13},
    {14, 13, 14, 10},
    {14, 10, 13, 9},
    {13, 9, 13, 7},
    {13, 7, 11, 7},
};


#pragma endregion

#pragma region LEVEL HANDLING

#define PAL_NEUTRAL      0
#define PAL_CYAN_SMALL   1
#define PAL_CYAN_BIG     2
#define PAL_ORANGE_SMALL 3
#define PAL_ORANGE_BIG   4

static unsigned char CurrentLevel = 0;

static const uint16_t PALETTES[5][4] = {
    /*                      BLACK       GREY        ORANGE      CYAN   */
    [PAL_NEUTRAL]      = { 0x000, 0x555, 0xF80, 0x0EF },
    [PAL_CYAN_SMALL]   = { 0x001, 0x446, 0xB84, 0x0FF },
    [PAL_CYAN_BIG]     = { 0x002, 0x225, 0x744, 0x08F },
    [PAL_ORANGE_SMALL] = { 0x100, 0x644, 0xFA0, 0x4BB },
    [PAL_ORANGE_BIG]   = { 0x200, 0x422, 0xF60, 0x477 },
};

static inline int pal_for_score(int diff){
    if (diff >= 2)  return PAL_CYAN_BIG;
    if (diff == 1)  return PAL_CYAN_SMALL;
    if (diff == 0)  return PAL_NEUTRAL;
    if (diff == -1) return PAL_ORANGE_SMALL;
    return PAL_ORANGE_BIG;
}

/* Send all four entries of a palette */
static inline void gfx_pal_load(int pal)
{
    int i;
    for (i = 0; i < 4; i++)
        gfx_pal(i, PALETTES[pal][i]);
}

#define MIDDLE_ARENA_SIZE 12
const short middleArena[MIDDLE_ARENA_SIZE][4] = {
    {0, 153, 56, 153},
    {56, 153, 108, 166},
    {108, 166, 168, 161},
    {168, 161, 201, 163},
    {201, 163, 228, 157},
    {228, 157, 254, 157},
    {254, 152, 223, 152},
    {223, 152, 196, 158},
    {196, 158, 163, 156},
    {163, 156, 114, 161},
    {114, 161, 61, 148},
    {61, 148, 0, 148},
};

#define BLUEGOAL_SIZE 8
const short blueGoal[BLUEGOAL_SIZE][4] = {
    {0, 106, 77, 119},
    {77, 119, 108, 119},
    {108, 119, 210, 158},
    {210, 158, 254, 158},
    {254, 153, 215, 153},
    {215, 153, 113, 114},
    {113, 114, 82, 114},
    {82, 114, 0, 100},
};


#define BLUE_COURT_SIZE 10
const short blueCourt[BLUE_COURT_SIZE][4] = {
    {254, 148, 221, 148},
    {221, 148, 176, 160},
    {176, 160, 123, 160},
    {123, 160, 98, 153},
    {98, 153, 0, 153},
    {0, 158, 93, 158},
    {93, 158, 118, 165},
    {118, 165, 181, 165},
    {181, 165, 226, 153},
    {226, 153, 254, 153},
};

#define ORANGE_GOAL_SIZE 4
const short orangeGoal[ORANGE_GOAL_SIZE][4] ={
    {254, 127, 159, 148},
    {159, 148, 0, 148},
    {0, 153, 165, 153},
    {165, 153, 254, 133},
};


#define ORANGE_COURT_SIZE 14
const short orangeCourt[ORANGE_COURT_SIZE][4] = {
    {254, 148, 249, 148},
    {249, 148, 219, 131},
    {219, 131, 132, 131},
    {132, 131, 109, 142},
    {109, 142, 62, 142},
    {62, 142, 29, 152},
    {29, 152, 0, 152},
    {0, 157, 34, 157},
    {34, 157, 67, 147},
    {67, 147, 114, 147},
    {114, 147, 137, 136},
    {137, 136, 213, 136},
    {213, 136, 244, 153},
    {244, 153, 254, 153},
};

const short (*CurrentScene)[4];
short int currentSceneSize = 0;


void updateLevel(unsigned char level){

    leds_set(0); // 0 -> 9  OFF

    if (level == 2)  led_on(3);
    if (level == 1)  led_on(4);
    if (level == 0)  led_on(5);
    if (level == 3)  led_on(6);
    if (level == 4)  led_on(7);

    switch (level) {
        case 0: {
            CurrentScene = middleArena;
            currentSceneSize = MIDDLE_ARENA_SIZE;
            break;
        }
        case 1: {
            CurrentScene = orangeCourt;
            currentSceneSize = ORANGE_COURT_SIZE;
            break;
        }
        case 2: {
            CurrentScene = orangeGoal;
            currentSceneSize = ORANGE_GOAL_SIZE;
            break;
        }
        case 3: {
            CurrentScene = blueCourt;
            currentSceneSize = BLUE_COURT_SIZE;
            break;
        }
        case 4: {
            CurrentScene = blueGoal;
            currentSceneSize = BLUEGOAL_SIZE;
            break;
        }
    }

    
    gfx_pal_load(level);


}

#pragma endregion

#pragma PARTICLES

#define MAX_PARTICLES 64

typedef struct {
    int x, y;          /* position (fixed-point or whole pixels) */
    int xvel, yvel;    /* velocity per frame */
    int sizeSqr;       /* square size in pixels */
    int color;         /* COL_* value */
    int alive;         /* 0 = slot free */
    int life;          /* frames remaining */
} Particle;

static Particle parts[MAX_PARTICLES];

static void spawn_particle(int x, int y, int xvel, int yvel, int size, int color, int life) {
    int i;
    for (i = 0; i < MAX_PARTICLES; i++) {
        if (!parts[i].alive) {
            parts[i].x = x;
            parts[i].y = y;
            parts[i].xvel = xvel;
            parts[i].yvel = yvel;
            parts[i].sizeSqr = size;
            parts[i].color = color;
            parts[i].life = life;
            parts[i].alive = 1;
            return;
        }
    }
}
static void update_particles(void) {
    int i;
    for (i = 0; i < MAX_PARTICLES; i++) {
        Particle *p = &parts[i];
        if (!p->alive) continue;

        p->x += p->xvel;
        p->y += p->yvel;
        p->yvel += 1;              /* gravity, optional */

        if (--p->life <= 0 || p->x < 0 || p->x >= 255 || p->y < 0 || p->y >= 129)
            p->alive = 0;
    }
}

static void draw_particles(void){
    int i;
    for (i = 0; i < MAX_PARTICLES; i++) {
        const Particle *p = &parts[i];
        if (!p->alive) continue;
        gfx_rect(p->color, p->x, p->y, p->x + p->sizeSqr, p->y + p->sizeSqr);
    }
}

static void explode(int x, int y, int qnt, int color){
    int i;
    for (i = 0; i < qnt; i++) {
        int xv = (int)(getRandom() % 7) - 3;   /* -3..3 */
        int yv = (int)(getRandom() % 7) - 4;   /* -4..2 */
        spawn_particle(x, y, xv, yv, 2, color, 20);
    }
}

#pragma endregion

#pragma region Players

struct player {
    short int x;
    short int y;
    short int yVel;
    short int walkCD;

    unsigned char Blink;
    unsigned char onGround;

    unsigned char SWITCHEFF;
    unsigned char CD;
    unsigned char COL;
    unsigned char SWRD;  // down, middle, up, atk up, atk middle, atk down
    unsigned char STATE; // idle, moving, attack, dead

    short int hitbox[4];
    short int swordbox[4];
};

struct player p1;
struct player p2;


#define CENTERX -32
#define CENTERY 0

void drawPlayer(struct player *p, unsigned char flip){

    if(p->STATE == DEAD && p->CD <= DEAD_DELAY_HALF){
        p->hitbox[0] = 0; p->swordbox[0] = 0;
        p->hitbox[1] = 0; p->swordbox[1] = 0;
        p->hitbox[2] = 0; p->swordbox[2] = 0;
        p->hitbox[3] = 0; p->swordbox[3] = 0;
        return;
    }

    const short (*swrd_ptr)[4];
    const short (*player_ptr)[4];

    short int psize = 0;
    short int swsize = 0;

    short int swordX = 22;
    short int swordY = 0;

    
    switch (p->STATE) {
        case IDLE: {
            player_ptr = idle;
            psize = IDLE_SPRITE;

            break;
        }

        case MOVING1: {

            
            player_ptr = moving_1;
            psize = MOVING_1;

            break;
        }

        case MOVING2: {

            
            player_ptr = moving_2;
            psize = MOVING_2;

            break;
        }

        case ATTACKING: {
            player_ptr = idle;
            psize = IDLE_SPRITE;

            break;
        }

        default: {
            player_ptr = dead;
            psize = DEAD_FRMS;

            break;
        }
    }

    switch (p->SWRD) {
        case UP: {
            swrd_ptr = sword_up;
            swsize = SWORD_UP;

            swordY = -4;
            swordX = 22;
            break;
        }

        case MIDDLE: {
            swrd_ptr = sword_middle;
            swsize = SWORD_MIDDLE;

            swordY = 0;
            swordX = 20;

            break;
        }

        case DOWN: {
            swrd_ptr = sword_down;
            swsize = SWORD_DOWN;

            swordY = 7;
            swordX = 17;

            break;
        }

        case ATK_UP: {
            swrd_ptr = sword_atku;
            swsize = SWORD_ATKUP;

            swordY = -7;
            swordX = 30;

            break;
        }

        case ATK_MIDDLE: {
            swrd_ptr = sword_atkm;
            swsize = SWORD_ATKMIDDLE;

            swordY = 2;
            swordX = 32;

            break;
        }
        
        case ATK_DOWN: {
            swrd_ptr = sword_atkd;
            swsize = SWORD_ATKDOWN;

            swordY = 7;
            swordX = 28;

            break;
        }

        default: {
        
            break;
        }
    }

    unsigned char col = p->COL;
    if(p->SWITCHEFF > 0){
        if(col == COL_CYAN){
            col = COL_ORANGE;
        }else{
            col = COL_CYAN;
        }
    }

    if((flip == 1) && (p->Blink % 2 || p->Blink == 0)){

        // LEGS
        for(int i = 0; i < psize; i++){
            gfx_line(p->COL, 
                -player_ptr[i][0]   + p->x - CENTERX,
                player_ptr[i][1]    + p->y + CENTERY,
                -player_ptr[i][2]   + p->x - CENTERX,
                player_ptr[i][3]    + p->y + CENTERY 
            );

        }


        if(p->STATE != DEAD && p->STATE != STUN){
            // BODY
            for(int i = 0; i < swsize; i++){
                gfx_line(p->COL, 
                    -swrd_ptr[i][0] + p->x - SWORD_OFFSETX - CENTERX,
                    swrd_ptr[i][1]  + p->y + SWORD_OFFSETY + CENTERY,
                    -swrd_ptr[i][2] + p->x - SWORD_OFFSETX - CENTERX,
                    swrd_ptr[i][3]  + p->y + SWORD_OFFSETY + CENTERY
                );

            }

            for(int i = 0; i < SWORD; i++){
                gfx_line(col, 
                    -sword[i][0]    + p->x - swordX - CENTERX,
                    sword[i][1]     + p->y + swordY + CENTERY,
                    -sword[i][2]    + p->x - swordX - CENTERX,
                    sword[i][3]     + p->y + swordY + CENTERY
                );

            }
        }
    }else if(p->Blink % 2 || p->Blink == 0){

        // LEGS
        for(int i = 0; i < psize; i++){

            gfx_line(p->COL, 
                player_ptr[i][0] + p->x+ CENTERX,
                player_ptr[i][1] + p->y+ CENTERY,
                player_ptr[i][2] + p->x+ CENTERX,
                player_ptr[i][3] + p->y+ CENTERY
            );


        }

        if(p->STATE != DEAD && p->STATE != STUN){
            // BODY
            for(int i = 0; i < swsize; i++){

                gfx_line(p->COL, 
                    swrd_ptr[i][0] + p->x + SWORD_OFFSETX + CENTERX,
                    swrd_ptr[i][1] + p->y + SWORD_OFFSETY + CENTERY,
                    swrd_ptr[i][2] + p->x + SWORD_OFFSETX + CENTERX,
                    swrd_ptr[i][3] + p->y + SWORD_OFFSETY + CENTERY
                );


            }

            for(int i = 0; i < SWORD; i++){
                gfx_line(col, 
                    sword[i][0] + p->x + swordX + CENTERX,
                    sword[i][1] + p->y + swordY + CENTERY,
                    sword[i][2] + p->x + swordX + CENTERX,
                    sword[i][3] + p->y + swordY + CENTERY
                );

            }
        }

    }

    unsigned char hitboxSizeX = 5;
    unsigned char hitboxSizeY = 12;
    short int hbY = 24;
    short int hbX = -10;

    if(p->SWRD >= 3) hbX += 2;
    if(flip == 1) hbX = -hbX;

    p->hitbox[0] = (p->x - hitboxSizeX) + hbX;
    p->hitbox[1] = (p->y - hitboxSizeY) + hbY;
    p->hitbox[2] = (p->x + hitboxSizeX) + hbX;
    p->hitbox[3] = (p->y + hitboxSizeY) + hbY;

    short int swhbY = 24;
    short int swhbX = 6;
    short int swordboxSizeX = 10;
    short int swordboxSizeY = 2;

    if(p->SWRD >= 3) swhbX -= 3;

    if(flip == 0) swhbX = -swhbX;
    if(flip == 1) swordX = -swordX;

    if(p->Blink == 0 && p->STATE != DEAD && p->STATE != STUN){
        p->swordbox[0] = (p->x - swordboxSizeX) + swordX + swhbX;
        p->swordbox[2] = (p->x + swordboxSizeX) + swordX + swhbX;
        p->swordbox[1] = (p->y - swordboxSizeY) + swhbY + swordY;
        p->swordbox[3] = (p->y + swordboxSizeY) + swhbY + swordY;
        
    }else{
        for(i = 0; i < 4; i++){
            p->swordbox[i] = 0;
        }
    }

    #ifdef  TOGGLE_HITBOXES

    gfx_rect(p->COL,p->hitbox[0],p->hitbox[1],p->hitbox[2],p->hitbox[3]);
    gfx_rect(col,p->swordbox[0],p->swordbox[1],p->swordbox[2],p->swordbox[3]);

    #endif


}

static int boxesOverlap(const short int *a, const short int *b) {
    return a[0] < b[2] && a[2] > b[0] && a[1] < b[3] && a[3] > b[1];

}

static int groundYAt(int x, const short segs[][4], int n) {
    for (int i = 0; i < n; i++) {
        int x1 = segs[i][0], y1 = segs[i][1];
        int x2 = segs[i][2], y2 = segs[i][3];

        if (x1 > x2) {
            int tx = x1, ty = y1;
            x1 = x2; y1 = y2;
            x2 = tx; y2 = ty;
        }

        if (x < x1 || x > x2) continue;

        if (x1 == x2) return (y1 < y2) ? y1 : y2;

        return y1 + (x - x1) * (y2 - y1) / (x2 - x1);
    }
    return -1;
}

#define GRAVITY 1
#define MAX_FALL 6

static unsigned char Winner = 0;

static void updateGround(struct player *p, unsigned char flip) {
    int feetY = p->y + 64;

    int gy = groundYAt(p->x, CurrentScene, currentSceneSize) + 16;

    if (gy < 0) {
        p->onGround = 0;

    } else if (feetY >= gy) {
        p->y = gy - 64;
        p->yVel = 0;
        p->onGround = 1;

        return;
    } else {
        p->onGround = 0;

    }

    if (!p->onGround) {
        p->yVel += GRAVITY;
        if (p->yVel > MAX_FALL) p->yVel = MAX_FALL;
        p->y += p->yVel;
    }

}

void ResetPlayer(struct player* p, short int offX, short int offY, unsigned char blnk, unsigned int COL){
    p->Blink = blnk;
    p->x = offX; p->y = offY;
    p->STATE = 0; p->SWRD = 0;
    p->COL = COL; p->CD = 0;
    p->SWITCHEFF = 0; p->yVel = 0;
    p->walkCD = 0;
}

void updatePlayer(struct player *p){
    if(p->Blink > 0) p->Blink--;

    if(p->CD <= 0 && p->STATE != DEAD){
        if(p->walkCD > 0) p->walkCD --; 
        if(p->SWITCHEFF > 0) p->SWITCHEFF --; 

        if((p->COL == COL_CYAN && kbd_is_down(KEY_A)) || (p->COL == COL_ORANGE && kbd_is_down(KEY_LEFT))){

            if (groundYAt((p->x) - 1, CurrentScene, currentSceneSize) >= 0) p->x -= 1;

            if(p->walkCD <= 0){
                if(p->STATE != MOVING2)p->STATE = MOVING2;
                else p->STATE = MOVING1;

                p->walkCD = WALK_ANIM_FRMS;

            }


        }else if((p->COL == COL_CYAN && kbd_is_down(KEY_D)) || (p->COL == COL_ORANGE && kbd_is_down(KEY_RIGHT))){
            if (groundYAt(p->x + 1, CurrentScene, currentSceneSize) >= 0) p->x += 1;


            if(p->walkCD <= 0){
                if(p->STATE != MOVING2)p->STATE = MOVING2;
                else p->STATE = MOVING1;

                p->walkCD = WALK_ANIM_FRMS;

            }

        }else {
            p->STATE = IDLE;
            SWORD_OFFSETY = 1;

        }


        #pragma region Winning

        if(p->x < -10) p->x = -10;
        if(p->x > 265) p->x = 265;

        if(p->x <= 0 && p->COL == COL_ORANGE && p1.STATE == DEAD){
            if(CurrentLevel > 2){ // OrangeWinning
                CurrentLevel++;

            }else if(CurrentLevel == 0){ // Neutral
                CurrentLevel = 3;

            }else{
                CurrentLevel--;

            }

            if(CurrentLevel > 4) {CurrentLevel = 0; Winner = 2;}


            updateLevel(CurrentLevel);
            ResetPlayer(&p1, 15, 0, 0, COL_CYAN);
            ResetPlayer(&p2, 245, p->y, 0, COL_ORANGE);


        }else if(p->x >= 250 && p->COL == COL_CYAN && p2.STATE == DEAD){
            if(CurrentLevel > 2){ // OrangeWinning
                CurrentLevel = 0;

            }else if(CurrentLevel <= 2){ // Neutral
                CurrentLevel++;

            }else{
                CurrentLevel--;

            }

            if(CurrentLevel > 2) {CurrentLevel = 0; Winner = 1;}


            updateLevel(CurrentLevel);
            ResetPlayer(&p1, 15, p->y, 0, COL_CYAN);
            ResetPlayer(&p2, 245, 0, 0, COL_ORANGE);


        }

        #pragma endregion


        if((p->COL == COL_CYAN && kbd_was_pressed(KEY_W)) || (p->COL == COL_ORANGE && kbd_was_pressed(KEY_UP))){
            if(p->SWRD == DOWN){
                p->SWRD = MIDDLE;

            } else{
                p->SWRD = UP;

            }

            if(p->SWITCHEFF == 0) p->SWITCHEFF = SWITCH_EFFECT_FRMS;
        }

        if((p->COL == COL_CYAN && kbd_was_pressed(KEY_S)) || (p->COL == COL_ORANGE && kbd_was_pressed(KEY_DOWN))){
            if(p->SWRD == UP){
                p->SWRD = MIDDLE;

            } else{
                p->SWRD = DOWN;

            }

            if(p->SWITCHEFF == 0) p->SWITCHEFF = SWITCH_EFFECT_FRMS;

        }

        if((p->COL == COL_CYAN && kbd_was_pressed(KEY_SPACE)) || (p->COL == COL_ORANGE && kbd_was_pressed(KEY_RSHIFT))){
            if(p->SWITCHEFF == 0){
                p->STATE = ATTACKING;
                p->CD = 15;

                if(p->SWRD == DOWN )p->SWRD = ATK_DOWN;
                if(p->SWRD == MIDDLE)p->SWRD = ATK_MIDDLE;
                if(p->SWRD == UP )p->SWRD = ATK_UP;
            } 


        }
    }else{

        p->CD -= 1;

        if(p->CD == 0){
            p->SWRD = p->SWRD - 3;

            if(p->STATE == DEAD){

                ResetPlayer(p,
                    128,
                    0,
                    45,
                    p->COL
                );
            }else if(p->STATE == STUN){
                p->SWRD = MIDDLE;
            }
        }

        
    }

    updateGround(p, p->COL == COL_ORANGE ? 1 : 0);

}

void checkHits(struct player *p1, struct player *p2){

    // clash
    if (boxesOverlap(p2->swordbox, p1->swordbox)) {
        if(p1->x > p2->x){
            p1->x += 4;
            p2->x -= 4;
        }else{
            p1->x -= 4;
            p2->x += 4;
        }

        if(p2->SWITCHEFF > 0 ){
            p1->STATE = STUN; // parry
            p1->CD = 35;

        }else if(p1->SWITCHEFF > 0 ){
            p2->STATE = STUN; // parry
            p2->CD = 35;
        }else{
            p2->STATE = STUN; // off
            p2->CD = 10;  
            
            p1->STATE = STUN; // off
            p1->CD = 10;
        }

        explode(p2->x + ((p1->x - p2->y)) - 16, p2->y + 24, 32, 1);

    }

    // p1 atk p2
    if (p1->Blink == 0 && p2->Blink == 0 && p1->STATE != DEAD && p2->STATE != DEAD && boxesOverlap(p1->swordbox, p2->hitbox)) {
        
        if((p1->SWRD == p2->SWRD && p2->CD == 0)){

            if(p2->SWITCHEFF > 0 ){
                p1->STATE = STUN; // parry
                p1->CD = 10;
            }

            if(p1->SWITCHEFF > 0 ){
                p2->STATE = STUN; // parry
                p2->CD = 10;
            }


        }else{
            p2->STATE = DEAD;
            p2->CD = DEAD_DELAY_MAX;

            explode(p2->x, p2->y + 16, 32, p2->COL);

        }
    }

    // p2 atk p1
    if (p1->Blink == 0 && p2->Blink == 0 && p2->STATE != DEAD && p1->STATE != DEAD && boxesOverlap(p2->swordbox, p1->hitbox)) {
        if(p1->SWRD == p2->SWRD && p2->CD == 0){

            if(p2->SWITCHEFF > 0 ){
                p1->STATE = STUN; // parry
                p1->CD = 10;
            }

            if(p1->SWITCHEFF > 0 ){
                p2->STATE = STUN; // parry
                p2->CD = 10;
            }

        }else{
            p1->STATE = DEAD;
            p1->CD = DEAD_DELAY_MAX;

            explode(p1->x, p1->y + 16, 32, p1->COL);


        }
    }
}


#pragma endregion


void setup(void) {
    kbd_init();

    led_on(5);

    CurrentScene = middleArena;
    currentSceneSize = MIDDLE_ARENA_SIZE;

    ResetPlayer(&p1, 35, 50, 0, COL_CYAN);
    ResetPlayer(&p2, 220, 50, 0, COL_ORANGE);

}

static int Rounds = 0;
void frame(void) {

    kbd_poll();

    gfx_clear(COL_BLACK);

    if(Winner == 0){
        unsigned char col = COL_CYAN;

        for (i = 0; i < NKEYS; i++) {
            const KeyPos *k = &KEYS[i];

            gfx_rect(COL_GREY, k->x, k->y, k->x + 16, k->y + 16);

            if (kbd_is_down(k->key)) {

                if(i > 4) col = COL_ORANGE;

                gfx_line(col, k->x, k->y, k->x + 16, k->y + 16);
                gfx_line(col, k->x + 16, k->y, k->x, k->y + 16);

            }


        }

        for(int i = 0; i < currentSceneSize; i++){

            gfx_line(1, 
                CurrentScene[i][0], CurrentScene[i][1], // X - Y

                CurrentScene[i][2], CurrentScene[i][3]  // X - Y
            );


        }


        updatePlayer(&p1);
        updatePlayer(&p2);

        if(p1.x > p2.x && p1.STATE != DEAD && p2.STATE != DEAD){
            drawPlayer(&p1, 1);
            drawPlayer(&p2, 0);
        
        }else{
            drawPlayer(&p1, 0);
            drawPlayer(&p2, 1);
        
        }

        checkHits(&p1, &p2);
    }else{
        unsigned char col = (Winner == 1) ? COL_CYAN : COL_ORANGE;

        int i;
        for (i = 0; i < 5; i++) {
            int x  = (int)(getRandom() % 255);          /* random column across the top */
            int xv = (int)(getRandom() % 3) - 1;          /* -1..1 sideways drift */
            int yv = 1 + (int)(getRandom() % 3);          /* 1..3 falling speed */
            spawn_particle(x, 0, xv, yv, 2, col, 200);
        }

        CurrentScene = middleArena;
        currentSceneSize = MIDDLE_ARENA_SIZE;

        for(int i = 0; i < WINNER_POSE_SIZE; i++){
            gfx_line(col, 
                winnerPose[i][0] + 100,
                winnerPose[i][1] + 55,
                winnerPose[i][2] + 100,
                winnerPose[i][3] + 55 
            );

        }

        ResetPlayer(&p1, 35, 50, 0, COL_CYAN);
        ResetPlayer(&p2, 220, 50, 0, COL_ORANGE);

        updateLevel(0);

        if(kbd_was_pressed(KEY_ENTER)) {
            if(Winner == 0) Rounds++;
            else Rounds += 100;

            Winner = 0;

            hex_num(Rounds);

        }
    }


    update_particles();
    draw_particles();
}

FPGA_APP(setup, frame)