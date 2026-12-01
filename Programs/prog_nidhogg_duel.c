#include <stdint.h>

/* ---------------- memory map ---------------- */
#define GFX_CMD     (*(volatile uint32_t *)0x10000000u)
#define GFX_STATUS  (*(volatile uint32_t *)0x10000004u)
#define IO_IN       (*(volatile uint32_t *)0x20000000u)
#define IO_OUT      (*(volatile uint32_t *)0x20000004u)

#define CMD_CLEAR    (0u << 30)
#define CMD_POLY     (1u << 30)
#define CMD_PRESENT  (2u << 30)
#define CMD_SETPAL   (3u << 30)
#define POLY_CLOSED  (1u << 8)

#define ATTR(pal,col) ((((pal) & 3) << 2) | ((col) & 3))
#define PT(a,x,y)    (((uint32_t)(a) << 16) | (((x) & 0xFFu) << 8) | ((y) & 0xFFu))

/* Palette indices. The GPU has 4 entries; index 0 is the background. */
#define C_BG   0
#define C_DIM  1
#define C_P2   2
#define C_P1   3

/* Set to 1 after adding the optional GPU-idle bit (see the notes). */
#define GFX_HAS_IDLE_BIT 0

/* ---------------- tuning (frames at 60 fps) ---------------- */
#define GROUND_Y   150
#define X_MIN      10
#define X_MAX      245
#define EXIT_R     248      /* P1 walking past this enters the P2 side */
#define EXIT_L     7        /* P2 walking below this enters the P1 side */
#define MIN_GAP    12       /* fighters cannot overlap */
#define SPEED      2
#define JUMP_V     6
#define REACH      22
#define ATK_WINDUP 14       /* telegraph: stance is still live */
#define ATK_ACTIVE 4        /* the swing: stance locked, hits resolve */
#define ATK_TOTAL  (ATK_WINDUP + ATK_ACTIVE + 14)   /* plus recovery */
#define DRAW_STUN  12
#define DRAW_PUSH  6
#define SWITCH_T   24       /* blank frames during a stage change */
#define OVER_T     60       /* frames before a rematch can start */

/* ---------------- input map ----------------
 * Three buttons and ten switches cover two players. Buttons give momentary
 * presses (attack, jump). Switches give held controls (advance, retreat,
 * block, low sword). The table below is the only place to remap. */
#define BTN(n) (1u << (16 + (n)))
#define SW(n)  (1u << (n))

typedef struct { int fwd, back, block, low, jump, attack; } Pad;

static uint32_t in_now, in_prev;

static void read_pads(Pad pad[2])
{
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

/* ---------------- small helpers ---------------- */
static int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
static int iabs(int v)                   { return v < 0 ? -v : v; }
/* v mirrored when facing left. Stands in for v * facing without a multiplier. */
static int ax(int facing, int v)         { return facing > 0 ? v : -v; }

/* ---------------- game state ---------------- */
typedef struct {
    int x;          /* 0..255 */
    int facing;     /* +1 right, -1 left; always toward the opponent */
    int y_off;      /* height above the ground while jumping */
    int vy;         /* vertical speed while jumping */
    int low;        /* sword stance from the switch: 1 = low, 0 = high */
    int atk;        /* attack timer: 0 = idle, 1..ATK_TOTAL */
    int atk_low;    /* swing height: live during windup, locked for the swing */
    int blocking;   /* guard raised this frame */
    int stun;       /* frames frozen after a draw */
    int alive;
    int wins;       /* matches won */
    uint32_t col;
} Fighter;

enum { PH_FIGHT, PH_WALK, PH_SWITCH, PH_OVER };

static Fighter P[2];        /* P[0] = Player 1, P[1] = Player 2 */
static int stage;           /* -1 = P1 side, 0 = middle, +1 = P2 side */
static int phase;
static int timer;
static int lead;            /* player walking to the exit, or the match winner */

/* ---------------- drawing ---------------- */
static uint32_t pt(uint32_t col, int x, int y)
{
    return PT(ATTR(0, col), clampi(x, 0, 255), clampi(y, 0, 191));
}

static void line(uint32_t col, int x0, int y0, int x1, int y1)
{
    GFX_CMD = CMD_POLY | 2;               /* open polyline, 2 points */
    GFX_CMD = pt(col, x0, y0);
    GFX_CMD = pt(col, x1, y1);
}

static const int8_t HX[8] = {  4,  3,  0, -3, -4, -3,  0,  3 };
static const int8_t HY[8] = {  0,  3,  4,  3,  0, -3, -4, -3 };

static void ring(uint32_t col, int cx, int cy)   /* 8-sided head, radius 4 */
{
    int i;
    GFX_CMD = CMD_POLY | POLY_CLOSED | 8;
    for (i = 0; i < 8; i++)
        GFX_CMD = pt(col, cx + HX[i], cy + HY[i]);
}

static void draw_fighter(const Fighter *f, int victory)
{
    uint32_t c = f->col;
    int x = f->x, F = f->facing;
    int base     = GROUND_Y - f->y_off;          /* feet */
    int shoulder = base - 23;
    int hip      = base - 12;
    int attacking = f->atk > 0;
    int low  = attacking ? f->atk_low : f->low;  /* a swing shows its locked height */
    int zone = low ? base - 10 : base - 20;      /* low = legs, high = chest/head */
    int lunge = (f->atk > ATK_WINDUP && f->atk <= ATK_WINDUP + ATK_ACTIVE) ? 6 : 0;
    int pull  = (attacking && f->atk <= ATK_WINDUP) ? -3 : 0;
    int reach_dx, sx;

    if (!f->alive) return;

    ring(c, x, base - 27);
    line(c, x, shoulder, x, hip);
    line(c, x, hip, x - 5, base);
    line(c, x, hip, x + 5, base);

    if (victory) {                                /* arms up */
        line(c, x, shoulder, x - 5, base - 36);
        line(c, x, shoulder, x + 5, base - 36);
        return;
    }
    if (f->blocking) {                            /* shield at the guard height */
        sx = x + ax(F, 9);
        line(c, x, shoulder, sx, zone);
        line(c, sx, zone - 8, sx, zone + 8);
        return;
    }
    reach_dx = 10 + lunge + pull;
    line(c, x, shoulder, x + ax(F, reach_dx), zone);                       /* arm  */
    line(c, x + ax(F, reach_dx), zone, x + ax(F, reach_dx + 12), zone);    /* sword */
}

static void draw_stage(void)
{
    line(C_DIM, 0, GROUND_Y, 255, GROUND_Y);
    if (stage == 0) {                             /* middle: both exits marked */
        line(C_DIM, 2,   GROUND_Y - 16, 2,   GROUND_Y);
        line(C_DIM, 253, GROUND_Y - 16, 253, GROUND_Y);
        line(C_DIM, 128, GROUND_Y - 6,  128, GROUND_Y);
    } else if (stage > 0) {                       /* P1 pushed into P2 side */
        line(C_P2, 253, GROUND_Y - 40, 253, GROUND_Y);
    } else {                                      /* P2 pushed into P1 side */
        line(C_P1, 2,   GROUND_Y - 40, 2,   GROUND_Y);
    }
}

static void draw_frame(void)
{
    GFX_CMD = CMD_CLEAR | ((uint32_t)C_BG << 16);
    draw_stage();
    if (phase == PH_OVER) {
        draw_fighter(&P[lead], 1);
    } else {
        draw_fighter(&P[1], 0);
        draw_fighter(&P[0], 0);
    }
}

/* ---------------- rules ---------------- */
static void spawn_round(void)
{
    int i;
    for (i = 0; i < 2; i++) {
        P[i].alive = 1; P[i].atk = 0; P[i].stun = 0;
        P[i].blocking = 0; P[i].y_off = 0; P[i].vy = 0;
    }
    P[0].facing = 1;
    P[1].facing = -1;
    if (stage == 0) {                 /* middle */
        P[0].x = 80;  P[1].x = 176;
    } else if (stage > 0) {           /* P1 pushed into P2's side */
        P[0].x = 20;  P[1].x = 230;
    } else {                          /* P2 pushed into P1's side */
        P[0].x = 25;  P[1].x = 236;
    }
}

static void move_fighter(int i, int dx)
{
    Fighter *f = &P[i];
    int o  = 1 - i;
    int nx = clampi(f->x + dx, X_MIN, X_MAX);
    int ng = iabs(nx - P[o].x);
    int og = iabs(f->x - P[o].x);
    /* cannot walk through the enemy; moving apart is always allowed */
    if (P[o].alive && ng < MIN_GAP && ng < og) return;
    f->x = nx;
}

static void update_fighter(int i, const Pad *p)
{
    Fighter *f = &P[i];
    int dx = 0, air;

    f->low      = p->low;
    f->facing   = (P[1 - i].x > f->x) ? 1 : -1;
    f->blocking = 0;

    if (f->stun > 0) { f->stun--; return; }

    if (f->atk > 0) {                              /* mid-swing: no move, no guard */
        f->atk++;
        if (f->atk > ATK_TOTAL)           f->atk = 0;
        else if (f->atk <= ATK_WINDUP)    f->atk_low = f->low;
        return;
    }

    air = (f->y_off > 0 || f->vy > 0);
    if (air) {
        f->y_off += f->vy;
        f->vy--;
        if (f->y_off <= 0) { f->y_off = 0; f->vy = 0; }
    } else if (p->block) {
        f->blocking = 1;                           /* hold to guard at the stance height */
        return;
    } else if (p->attack) {
        f->atk = 1;
        f->atk_low = f->low;
        return;
    } else if (p->jump) {
        f->vy = JUMP_V;
    }

    if (p->fwd && !p->back)      dx = ax(f->facing, SPEED);
    else if (p->back && !p->fwd) dx = ax(f->facing, -SPEED);
    if (dx) move_fighter(i, dx);
}

/* A swing connects if it is in its active window, within reach in front,
 * and not passing under a jump (low swings miss airborne targets). */
static int reaches(const Fighter *a, const Fighter *b)
{
    int d;
    if (a->atk <= ATK_WINDUP || a->atk > ATK_WINDUP + ATK_ACTIVE) return 0;
    d = (a->facing > 0) ? (b->x - a->x) : (a->x - b->x);
    if (d < 1 || d > REACH) return 0;
    if (a->atk_low && b->y_off > 0) return 0;
    return 1;
}

static void push_apart(int d)
{
    if (P[0].x < P[1].x) {
        P[0].x = clampi(P[0].x - d, X_MIN, X_MAX);
        P[1].x = clampi(P[1].x + d, X_MIN, X_MAX);
    } else {
        P[0].x = clampi(P[0].x + d, X_MIN, X_MAX);
        P[1].x = clampi(P[1].x - d, X_MIN, X_MAX);
    }
}

static void start_switch(void)
{
    phase = PH_SWITCH;
    timer = SWITCH_T;
}

static void round_over(int winner)
{
    int loser    = 1 - winner;
    int advancer = (stage > 0) ? 0 : 1;   /* who is attacking on enemy ground */

    P[loser].alive = 0;
    P[winner].atk  = 0;
    lead = winner;

    if (stage == 0) {
        phase = PH_WALK;                  /* winner walks toward the enemy side */
    } else if (winner == advancer) {
        P[winner].wins++;                 /* won on enemy ground: match over */
        phase = PH_OVER;
        timer = OVER_T;
    } else {
        stage = 0;                        /* defender pushed back to the middle */
        start_switch();
    }
}

static void resolve_hits(void)
{
    Fighter *a = &P[0], *b = &P[1];
    int ha = reaches(a, b);
    int hb = reaches(b, a);
    /* Guard at the same height as the swing: clash. Blocks never stop a swing
     * at the other height. */
    int clash = (ha && b->blocking && b->low == a->atk_low) ||
                (hb && a->blocking && a->low == b->atk_low);

    if (clash || (ha && hb)) {       /* draw: clash, or both swings land */
        a->atk = 0;  b->atk = 0;
        a->stun = DRAW_STUN;  b->stun = DRAW_STUN;
        push_apart(DRAW_PUSH);
    } else if (ha) {
        round_over(0);
    } else if (hb) {
        round_over(1);
    }
}

static void walk_step(void)
{
    Fighter *w = &P[lead];
    int dir = (lead == 0) ? 1 : -1;

    w->facing = dir;
    w->atk = 0; w->blocking = 0; w->stun = 0;
    w->x += ax(dir, SPEED);
    if ((lead == 0 && w->x >= EXIT_R) || (lead == 1 && w->x <= EXIT_L)) {
        stage += dir;
        start_switch();
    }
}

static void update_game(const Pad pad[2])
{
    switch (phase) {
    case PH_FIGHT:
        update_fighter(0, &pad[0]);
        update_fighter(1, &pad[1]);
        resolve_hits();
        break;
    case PH_WALK:
        walk_step();
        break;
    case PH_SWITCH:
        if (--timer <= 0) { spawn_round(); phase = PH_FIGHT; }
        break;
    case PH_OVER:
        if (timer > 0) timer--;
        else if (pad[0].attack || pad[1].attack) {
            stage = 0;
            spawn_round();
            phase = PH_FIGHT;
        }
        break;
    }
}

static void update_outputs(void)
{
    uint32_t leds, hex;
    if (phase == PH_OVER)   leds = 0x3FF;
    else if (stage < 0)     leds = 0x001;
    else if (stage == 0)    leds = 0x010;
    else                    leds = 0x200;

    /* HEX3 = P1 match wins, HEX0 = P2 match wins */
    hex = ((uint32_t)(P[0].wins & 0xF) << 12) | (uint32_t)(P[1].wins & 0xF);
    IO_OUT = (hex << 16) | leds;
}

static void wait_gpu_idle(void)
{
#if GFX_HAS_IDLE_BIT
    while ((GFX_STATUS & 2u) == 0) { }
#endif
}

int main(void)
{
    Pad pad[2];

    GFX_CMD = CMD_SETPAL | ((uint32_t)C_DIM << 16) | 0x555u;
    GFX_CMD = CMD_SETPAL | ((uint32_t)C_P2  << 16) | 0xF80u;   /* orange */
    GFX_CMD = CMD_SETPAL | ((uint32_t)C_P1  << 16) | 0x0EFu;   /* cyan   */

    P[0].col = C_P1;
    P[1].col = C_P2;
    stage = 0;
    phase = PH_FIGHT;
    spawn_round();

    for (;;) {
        read_pads(pad);
        update_game(pad);
        update_outputs();
        draw_frame();
        GFX_CMD = CMD_PRESENT;        /* GPU holds this until vsync and swaps */
        wait_gpu_idle();
    }
    return 0;
}
