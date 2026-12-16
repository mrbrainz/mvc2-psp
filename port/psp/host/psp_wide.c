/*
 * P136: the wide (16:9) view's layout.  The game places the fight HUD and
 * the select screen's side panels for 4:3; with "screen=wide" they go out to
 * the screen edges.  Each object is known by its update function (+0x10),
 * the same on every stage.  Only the drawing moves (r_gu.c wide_clip): the
 * game's objects are not written.
 */
#include "host.h"
#include "../../render/r_gu_wide.h"

extern u8 D_004F80D0[];   /* the stage's models */
extern u8 D_004F8110[];   /* the fight HUD's models */
extern u8 D_004F8290[];   /* mode select's */
#define FN(n) extern void func_##n(void);
FN(00132810) FN(00132BD0) FN(00133140)   /* life bar: frame, fill, back */
FN(00132F70) FN(00133510)                /* portrait, name */
FN(00132C70) FN(00134EA0)                /* power gauge fill, level number */
FN(001331A0) FN(001331E0)                /* Super time: frame, bar */
FN(001319E0)                             /* fixed parts: timer, gauge frames, LEVEL */
FN(00139540) FN(00138980)                /* select: team panels and their frames */
FN(00136D00)                             /* select: backdrop */
FN(00139A90) FN(001380A0)                /* select: name strip */
FN(00139760) FN(0013A210) FN(0013A3F0)   /* select: chosen mark; assist and mode menus, */
FN(0013A5B0) FN(0013A9D0) FN(0013ABD0)   /* their parts and the Recommend badge */
FN(0013ADA0) FN(0013B4A0) FN(0013B5F0) FN(0013BA40) FN(0013BB80)
FN(00146BD0)                             /* mode select */
FN(0013FF00) FN(00140F30)                /* title: the water below and above */
FN(00141130)                             /* title: a glow over the 4:3 width */

/* Far scenery that ends inside the wide view near the walls (P135): made
 * wider about the middle of the screen, only as much as the stage needs. */
int psp_wide_stage = -1;   /* the stage loaded (func_00170170) */
static int far_scenery(int mesh)
{
    switch (psp_wide_stage) {
    case 0: return mesh == 33 ? WIDE_FAR + 10 : WIDE_NONE;    /* sky */
    case 4: return mesh == 74 ? WIDE_FAR + 14 : WIDE_NONE;
    case 13: return mesh == 1 ? WIDE_FAR + 21 : WIDE_NONE;
    case 1: case 10:                                         /* the desert's hills, together */
        return mesh == 18 || mesh == 22 || mesh == 23 || (mesh >= 27 && mesh <= 32) ? WIDE_FAR + 14 : WIDE_NONE;
    }
    return WIDE_NONE;
}

int psp_wide_piece(const u8 *o, const u8 *models, int mesh)
{
    if (models == D_004F80D0) return far_scenery(mesh);
    void (*f)(void) = *(void (*const *)(void))(o + 0x10);
    if (f == func_00132810) return WIDE_BAR_FRAME;
    if (f == func_00132BD0 || f == func_00133140) return WIDE_BAR;
    if (f == func_00132F70 || f == func_00133510 || f == func_00134EA0 ||
        f == func_001331A0 || f == func_001331E0) return WIDE_OUT;
    if (f == func_00132C70) return WIDE_GAUGE;
    if (f == func_001319E0 && models == D_004F8110) return WIDE_FRAME;
    if (f == func_00139540 || f == func_00138980 || f == func_00139A90 || f == func_001380A0) return WIDE_OUT;
    if (f == func_00139760 || f == func_0013A210 || f == func_0013A3F0 || f == func_0013A5B0 || f == func_0013A9D0 ||
        f == func_0013ABD0 || f == func_0013ADA0 || f == func_0013B4A0 || f == func_0013B5F0 || f == func_0013BA40 ||
        f == func_0013BB80) return WIDE_OUT;
    if (f == func_0013FF00 || f == func_00140F30) return WIDE_FAR + 30;
    if (f == func_00141130) return WIDE_FAR + 25;
    if (f == func_00136D00) return WIDE_BACK;
    if (f == func_00146BD0 && models == D_004F8290 && (mesh == 0 || mesh == 2)) return WIDE_BACK;
    return WIDE_NONE;
}
