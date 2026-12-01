/*
 * pc_platform.c - runs the game on a PC with GLFW and OpenGL lines.
 *
 * GPU command words are decoded here in the same format as gfx_core.v and
 * drawn as GL_LINES. Input comes from the keyboard in one of two modes,
 * chosen with NIDHOGG_INPUT:
 *
 *   switches (default)  keys drive the board's switches and buttons (IO_IN)
 *   ps2                 switches and buttons stay at 0. Keys reach only the
 *                       simulated PS/2 keyboard (pc_ps2_sim.c), so the game
 *                       gets input only through ps2_kbd.h, as on the board.
 *
 * Keys in switches mode:
 *   P1: D advance (SW0), A retreat (SW1), S block (SW2), W low (SW3),
 *       F attack (BUTTON0), G jump (BUTTON1)
 *   P2: Right advance (SW8), Left retreat (SW7), Down block (SW6), Up low (SW5),
 *       Right Ctrl attack (BUTTON2), Right Shift jump (SW9)
 *   Esc quits.
 *
 * Environment variables:
 *   NIDHOGG_INPUT=ps2|switches   input source (see above)
 *   NIDHOGG_PS2_LOG=1            print each byte the game reads from PS2_DATA
 *   NIDHOGG_FRAMES=N             exit after N frames
 *   NIDHOGG_SHOT=file            save the last frame as a PPM
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <GLFW/glfw3.h>
#include "pc_hooks.h"

#define GAME_W  256
#define GAME_H  192
#define SCALE   3
#define MAXSEG  8192
#define FRAME_T (1.0 / 60.0)

int game_main(void);            /* the game's main(), renamed by build.sh */

typedef struct { float x0, y0, x1, y1; int col; } Seg;   /* colour index, looked up at PRESENT like the board */

static Seg segs[MAXSEG];
static int nseg;
static float pal[4][3] = {
    {0.0f, 0.0f, 0.0f},         /* 0 background */
    {0.33f, 0.33f, 0.33f},      /* 1 dim        */
    {1.0f, 0.5f, 0.0f},         /* 2 P2 orange  */
    {0.0f, 0.93f, 0.93f},       /* 3 P1 cyan    */
};
static int bg;
static GLFWwindow *win;
static double next_t;
static long frame_count;
static long frame_limit;
static const char *shot_path;

/* ---- polygon assembly ---- */
static int poly_left, poly_closed, poly_have;
static int poly_x[256], poly_y[256], poly_c[256];

static void add_seg(int x0, int y0, int x1, int y1, int col)
{
    Seg *s;
    if (nseg >= MAXSEG) return;
    s = &segs[nseg++];
    s->x0 = x0 + 0.5f; s->y0 = y0 + 0.5f;
    s->x1 = x1 + 0.5f; s->y1 = y1 + 0.5f;
    s->col = col;
}

static void finish_poly(void)
{
    int i;
    for (i = 0; i + 1 < poly_have; i++)
        add_seg(poly_x[i], poly_y[i], poly_x[i + 1], poly_y[i + 1], poly_c[i + 1]);
    if (poly_closed && poly_have > 2)
        add_seg(poly_x[poly_have - 1], poly_y[poly_have - 1], poly_x[0], poly_y[0], poly_c[0]);
}

static void save_ppm(const char *path, int w, int h)
{
    unsigned char *px = malloc((size_t)w * h * 3);
    FILE *f;
    int y;
    if (!px) return;
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, px);
    f = fopen(path, "wb");
    if (f) {
        fprintf(f, "P6\n%d %d\n255\n", w, h);
        for (y = h - 1; y >= 0; y--)            /* GL reads bottom-up; write top-down */
            fwrite(px + (size_t)y * w * 3, 1, (size_t)w * 3, f);
        fclose(f);
    }
    free(px);
}

static void present(void)
{
    int fw, fh, i;
    double now, wait_left;

    glfwGetFramebufferSize(win, &fw, &fh);
    glViewport(0, 0, fw, fh);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, GAME_W, GAME_H, 0, -1, 1);       /* y grows downward, like the framebuffer */
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    glClearColor(pal[bg][0], pal[bg][1], pal[bg][2], 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    glLineWidth((float)SCALE);
    glBegin(GL_LINES);
    for (i = 0; i < nseg; i++) {
        glColor3f(pal[segs[i].col][0], pal[segs[i].col][1], pal[segs[i].col][2]);
        glVertex2f(segs[i].x0, segs[i].y0);
        glVertex2f(segs[i].x1, segs[i].y1);
    }
    glEnd();

    frame_count++;
    if (shot_path && frame_limit && frame_count == frame_limit)
        save_ppm(shot_path, fw, fh);

    glfwSwapBuffers(win);
    glfwPollEvents();                           /* key callbacks run here */

    if (glfwWindowShouldClose(win) ||
        glfwGetKey(win, GLFW_KEY_ESCAPE) == GLFW_PRESS ||
        (frame_limit && frame_count >= frame_limit)) {
        exit(0);
    }

    /* Pace to 60 Hz. Vsync is off, because a 144 Hz monitor would run the game 2.4x fast. */
    now = glfwGetTime();
    if (next_t == 0.0) next_t = now;
    next_t += FRAME_T;
    if (next_t < now) next_t = now;             /* fell behind: resync */
    while ((wait_left = next_t - glfwGetTime()) > 0.0)
        glfwWaitEventsTimeout(wait_left);
}

/* ---- GPU command decoder (gfx_core.v format) ---- */
void pc_gfx_write(uint32_t w)
{
    if (poly_left > 0) {                        /* a point of the current POLY */
        poly_c[poly_have] = (int)((w >> 16) & 3);
        poly_x[poly_have] = (int)((w >> 8) & 0xFF);
        poly_y[poly_have] = (int)(w & 0xFF);
        poly_have++;
        if (--poly_left == 0) finish_poly();
        return;
    }
    switch (w >> 30) {
    case 0:                                     /* CLEAR: start a new frame */
        nseg = 0;
        bg = (int)((w >> 16) & 3);
        break;
    case 1:                                     /* POLY header */
        poly_closed = (int)((w >> 8) & 1);
        poly_left   = (int)(w & 0xFF);
        poly_have   = 0;
        break;
    case 2:                                     /* PRESENT */
        present();
        break;
    case 3: {                                   /* SETPAL: 12-bit RGB */
        int idx = (int)((w >> 16) & 3);
        uint32_t rgb = w & 0xFFF;
        pal[idx][0] = (float)((rgb >> 8) & 0xF) / 15.0f;
        pal[idx][1] = (float)((rgb >> 4) & 0xF) / 15.0f;
        pal[idx][2] = (float)(rgb & 0xF) / 15.0f;
        break;
    }
    }
}

/* ---- input ----
 * Every key event goes to the simulated PS/2 keyboard. In switches mode, the
 * keys in KEYS also set the board switch and button bits. */
typedef struct { int key; int bit; } KeyMap;
static const KeyMap KEYS[] = {
    { GLFW_KEY_D,              0 },  /* P1 advance  SW0     */
    { GLFW_KEY_A,              1 },  /* P1 retreat  SW1     */
    { GLFW_KEY_S,              2 },  /* P1 block    SW2     */
    { GLFW_KEY_W,              3 },  /* P1 low      SW3     */
    { GLFW_KEY_UP,             5 },  /* P2 low      SW5     */
    { GLFW_KEY_DOWN,           6 },  /* P2 block    SW6     */
    { GLFW_KEY_LEFT,           7 },  /* P2 retreat  SW7     */
    { GLFW_KEY_RIGHT,          8 },  /* P2 advance  SW8     */
    { GLFW_KEY_RIGHT_SHIFT,    9 },  /* P2 jump     SW9     */
    { GLFW_KEY_F,             16 },  /* P1 attack   BUTTON0 */
    { GLFW_KEY_G,             17 },  /* P1 jump     BUTTON1 */
    { GLFW_KEY_RIGHT_CONTROL, 18 },  /* P2 attack   BUTTON2 */
};
#define NKEYS ((int)(sizeof KEYS / sizeof KEYS[0]))

static int switches_on = 1;     /* 0 when NIDHOGG_INPUT=ps2 */
static uint32_t held_bits;      /* level: key is down now */
static uint32_t tap_bits;       /* latched: key went down since the last read */

static void key_cb(GLFWwindow *w, int key, int scancode, int action, int mods)
{
    int i;
    (void)w; (void)scancode; (void)mods;

    pc_ps2_key(key, action);
    if (!switches_on) return;

    for (i = 0; i < NKEYS; i++) {
        if (KEYS[i].key != key) continue;
        if (action == GLFW_PRESS) {
            held_bits |= 1u << KEYS[i].bit;
            tap_bits  |= 1u << KEYS[i].bit;
        } else if (action == GLFW_RELEASE) {
            held_bits &= ~(1u << KEYS[i].bit);
        }
    }
}

uint32_t pc_io_in(void)
{
    uint32_t v;
    if (!switches_on) return 0u;
    v = held_bits | tap_bits;
    tap_bits = 0;
    return v;
}

/* ---- output: LEDG and HEX shown in the window title ---- */
void pc_io_out(uint32_t value)
{
    static uint32_t last = 0xFFFFFFFFu;
    char title[128];
    uint32_t hex  = value >> 16;
    uint32_t leds = value & 0x3FF;

    if (value == last) return;
    last = value;
    snprintf(title, sizeof title, "Program Tester   LEDG %03X   HEX %X %X %X %X",
             (unsigned)leds,
             (unsigned)((hex >> 12) & 0xF), (unsigned)((hex >> 8) & 0xF),
             (unsigned)((hex >> 4) & 0xF),  (unsigned)(hex & 0xF));
    glfwSetWindowTitle(win, title);
}

int main(void)
{
    const char *s;

#ifdef __linux__
    glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_X11);
#endif

    if (!glfwInit()) {
        fprintf(stderr, "GLFW init failed\n");
        return 1;
    }

    glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);
    glfwWindowHint(GLFW_FLOATING, GLFW_TRUE);

    win = glfwCreateWindow(GAME_W * SCALE, GAME_H * SCALE, "Program Tester", NULL, NULL);
    if (!win) {
        fprintf(stderr, "Could not create window (is a display available?)\n");
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(win);
    glfwSwapInterval(0);
    glfwSetKeyCallback(win, key_cb);

    s = getenv("NIDHOGG_FRAMES");
    if (s) frame_limit = atol(s);
    shot_path = getenv("NIDHOGG_SHOT");

    s = getenv("NIDHOGG_INPUT");
    if (s && strcmp(s, "ps2") == 0) {
        switches_on = 0;
        fprintf(stderr, "input: simulated PS/2 keyboard only (switches and buttons are 0)\n");
    }
    pc_ps2_init();

    game_main();
    glfwTerminate();
    return 0;
}