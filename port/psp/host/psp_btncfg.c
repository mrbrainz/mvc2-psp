/* Button config for the PSP (P64, P145): one player, the four face buttons
 * and L / R only.  The game has two copies of the screen, Options
 * (func_00149380 input, func_00149690 column, func_00149020 panel and cursor
 * bars) and the pause menu (func_003D4C10 input and column, func_003D4950
 * cursor bars), each with a 12-row column per player.  Both are replaced here
 * (--wrap, src/ unchanged) by one centred 9-row column without L2, R2 and
 * VIBRATE.  The state record D_004F7D10, the saved settings behind it and the
 * game's own row numbers are kept: +0 row, +3 command, +4..+11 the buttons'
 * actions by row, +0xC highlighted entry. */
#include "host.h"
#include "../../../src/data/button_config_render.h"

extern ButtonConfigRenderRecord data_button_config_render_004B36E0[42];   /* Options */
extern ButtonConfigRenderRecord data_button_config_render_004B9208[37];   /* pause: the same from entry 7 */
extern u16 D_004F4484[], D_004F4490[];   /* player 1: pressed, repeating */
extern s8 D_004F7D10[], D_004F7D20[];
extern f32 D_004F7FD0[], D_004F7FD4[];   /* screen origin */
extern f32 D_00443B70[], D_00477290[];
extern u8 *D_004C2840;
extern char gPlayerFormat_004B3890[];
extern void func_003D7350(unsigned char, unsigned char, unsigned char, const char *, ...);
extern void func_00417AE0(s32, f32 *);
extern void func_001E3CE0(int);
extern int func_001315E0(void);
extern void func_003D4B70(u8 *);
extern void func_003D47E0(void);
void __real_func_00149020(void);

/* The PS2 defaults put PARTNER-B on L2 and L.P+H.P on R1.  The PSP has no L2,
 * so the two trade places: L calls character 1, R character 2. */
s32 __real_func_0012F6F0(s32 i);
s32 __wrap_func_0012F6F0(s32 i) { return __real_func_0012F6F0(i == 5 ? 6 : i == 6 ? 5 : i); }
/* A save made before that has the PS2 pair; a choice made on this screen
 * cannot (L2 keeps its new default), so only the old default is changed. */
extern u16 D_004F7FE0[];   /* saved actions: faces, L1, R1, L2, R2 */
void __real_func_0038B8C0(u8 a);
void __wrap_func_0038B8C0(u8 a)
{
    __real_func_0038B8C0(a);
    if (D_004F7FE0[5] == 6 && D_004F7FE0[6] == 5) { D_004F7FE0[5] = 5; D_004F7FE0[6] = 6; }
}

#define DX 26   /* the column's 30..78 moved to the middle of 160 */
#define DY 6
enum { R_R1 = 4, R_L1 = 6, R_COMMAND = 9, R_DEFAULTS = 10, R_EXIT = 11 };
#define NROWS 9
static const s8 rows[NROWS] = { 0, 1, 2, 3, R_L1, R_R1, R_COMMAND, R_DEFAULTS, R_EXIT };   /* top to bottom */
static const u8 label[NROWS] = { 12, 13, 14, 15, 0, 0, 17, 18, 19 };                        /* table entries */

static int row_pos(int row)
{
    for (int i = 0; i < NROWS; i++) if (rows[i] == row) return i;
    return 0;
}

/* the entry a row highlights: its value, or the row's own label */
static int row_entry(const s8 *p)
{
    int r = p[0];
    if (r < 8) return 22 + p[4 + r];
    if (r == R_COMMAND) return 36 + p[3];
    return r == R_DEFAULTS ? 18 : 19;
}

static int y_of(int pos) { return 0x28 + DY + 4 * pos; }

/* 1 when EXIT was chosen */
static int input(s8 *p)
{
    u32 held = D_004F4484[0] | D_004F4490[0], ok = (u32)func_001315E0() & 0xFFFF & D_004F4484[0];
    int pos = row_pos(p[0]), old = pos, n, r = 0;
    s8 *v, was;
    if (held & 0x2000) pos--;
    if (held & 0x1000) pos++;
    pos = (pos + NROWS) % NROWS;
    p[0] = rows[pos];
    if (pos != old) func_001E3CE0(1);
    if (p[0] == R_DEFAULTS) {
        if (ok) { func_003D4B70((u8 *)p); func_003D47E0(); func_001E3CE0(2); }
    } else if (p[0] == R_EXIT) {
        if (ok) { func_001E3CE0(2); r = 1; }
    } else {
        v = p[0] == R_COMMAND ? p + 3 : p + 4 + p[0];
        n = p[0] == R_COMMAND ? 2 : 12;
        was = *v;
        if (held & 0x800) *v = (s8)(*v - 1);
        if (held & 0x400) *v = (s8)(*v + 1);
        *v = (s8)((*v + n) % n);
        if (was != *v) { func_003D47E0(); func_001E3CE0(4); }
    }
    p[0xC] = (s8)row_entry(p);
    return r;
}

static void text(const ButtonConfigRenderRecord *e, int pos, int id)
{
    func_003D7350((u8)(e->rendererArgs[0] + DX), (u8)y_of(pos), (u8)id, (const char *)e->resource);
}

/* t: the 42-entry table (the pause copy is passed 7 entries early) */
static void column(const s8 *p, const ButtonConfigRenderRecord *t)
{
    func_003D7350(30 + DX, 36, 32, gPlayerFormat_004B3890, 1);
    for (int i = 0; i < NROWS; i++) {
        int r = rows[i];
        if (r == R_L1 || r == R_R1)
            func_003D7350(30 + DX, (u8)y_of(i), (u8)(r == R_L1 ? 0x2D : 0x2C), r == R_L1 ? "L  <           >" : "R  <           >");
        else
            text(&t[label[i]], i, t[label[i]].rendererArgs[3]);
        if (r < 8) text(&t[22 + p[4 + r]], i, 0x28 + r);
        if (r == R_COMMAND) text(&t[36 + p[3]], i, t[36 + p[3]].rendererArgs[3]);
    }
}

/* the cursor bar, as func_00149020 / func_003D4950 place it */
static void bar(const s8 *p, const ButtonConfigRenderRecord *t, f32 *q)
{
    const u8 *a = t[row_entry(p)].rendererArgs;
    f32 y = D_004F7FD4[0] + 4.0f * (f32)y_of(row_pos(p[0]));
    q[0] = q[8] = D_004F7FD0[0] + 4.0f * (f32)(a[0] + DX) - 4.0f;
    q[4] = q[12] = 8.0f + (D_004F7FD0[0] + 4.0f * (f32)(a[2] + DX));
    q[1] = q[5] = y - 2.0f;
    q[9] = q[13] = y + 17.0f;
    func_00417AE0(4, q);
}

#define PAUSE_TABLE (data_button_config_render_004B9208 - 7)

/* Options */
s32 __wrap_func_00149380(s8 *p) { return p[1] == 1 ? 0 : input(p); }
void __wrap_func_00149690(u8 *p) { if (p[1] != 1) column((const s8 *)p, data_button_config_render_004B36E0); }
void __wrap_func_00149020(void)
{
    /* its panels, with both of its own bars placed below the display */
    s8 r0 = D_004F7D10[0], r1 = D_004F7D20[0];
    D_004F7D10[0] = D_004F7D20[0] = 127;
    __real_func_00149020();
    D_004F7D10[0] = r0; D_004F7D20[0] = r1;
    if (*(s16 *)(D_004C2840 + 0xE) == 8)
        bar(D_004F7D10, data_button_config_render_004B36E0, D_00443B70);
}

/* pause menu: a is its state D_004F7F50 (+0x19 page, +0x1A page open) */
void __wrap_func_003D4C10(s8 *a, s8 *p)
{
    if (p[1] == 1) return;
    if (input(p)) a[0x19] = a[0x1A] = 0;
    if (a[0x1A] != 0) column(p, PAUSE_TABLE);
}
void __wrap_func_003D4950(void) { bar(D_004F7D10, PAUSE_TABLE, D_00477290); }
