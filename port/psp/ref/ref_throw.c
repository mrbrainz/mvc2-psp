/* P123: the throw check's result, for the reference (wasm) only.
 *
 * func_00185630 returns what slot 9 (+0x24) of the character's callback table
 * (+0x43C) returns: the player the throw caught, or 0.  For 34 characters
 * slot 9 is a one-line dispatcher credited as void; on MIPS (PS2 and PSP)
 * the callee's $v0 comes through it, in wasm a void function gives 0, so
 * those throws never happened in the reference.  Here the same table entry
 * is called with its result kept. */
#include "host.h"

typedef s32 (*Gate)(u8 *, int, int, int);
#define THROWS(X) \
    X(func_001ECFE0, jtbl_0044F490) \
    X(func_001FB410, jtbl_0044FD90) \
    X(func_00221DC0, jtbl_004513E0) \
    X(func_0020F2A0, jtbl_004509B0) \
    X(func_002148A0, jtbl_00450D20) \
    X(func_002255A0, jtbl_004515A0) \
    X(func_0023E9A0, jtbl_00452830) \
    X(func_00247A10, jtbl_00452DB0) \
    X(func_0024CEF0, jtbl_00453110) \
    X(func_00253180, jtbl_00453470) \
    X(func_0025B420, jtbl_004538D0) \
    X(func_00261AF0, jtbl_00454070) \
    X(func_00269DE0, jtbl_00454460) \
    X(func_0026E810, jtbl_00454710) \
    X(func_00272AE0, jtbl_00454A20) \
    X(func_00277900, jtbl_00454CE0) \
    X(func_00285AC0, jtbl_00455BE0) \
    X(func_0028D110, jtbl_00456CE0) \
    X(func_00294460, jtbl_00457C50) \
    X(func_0029A240, jtbl_00457F90) \
    X(func_002A5B70, jtbl_00458680) \
    X(func_002AB030, jtbl_004589B0) \
    X(func_002B7920, jtbl_00459220) \
    X(func_002BE530, jtbl_004596B0) \
    X(func_002C44A0, jtbl_00459BD0) \
    X(func_002CB6E0, jtbl_00459FE0) \
    X(func_002D0340, jtbl_0045A280) \
    X(func_002D53D0, jtbl_0045A580) \
    X(func_002ED1E0, jtbl_0045B690) \
    X(func_002FB410, jtbl_0045BFA0) \
    X(func_002FF3F0, jtbl_0045C1E0) \
    X(func_00304380, jtbl_0045CAA0) \
    X(func_0030BB40, jtbl_0045CF60) \
    X(func_00315370, jtbl_0045D570)

#define X(fn, tab) extern void fn(void *, int, int, int); extern void *const tab[];
THROWS(X)
#undef X

s32 __wrap_func_00185630(u8 *p)
{
    static const struct { void (*fn)(void *, int, int, int); void *const *tab; } t[] = {
#define X(fn, tab) { fn, tab },
        THROWS(X)
#undef X
    };
    void *cb = (*(void ***)(p + 0x43C))[9];
    unsigned i;
    for (i = 0; i < sizeof t / sizeof *t; i++)
        if (cb == (void *)t[i].fn)
            return ((Gate)t[i].tab[p[0x20D]])(p, 0, 0, 0);
    return ((Gate)cb)(p, 0, 0, 0);
}
