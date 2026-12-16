/* P123: the PS2's bytes for a read before a table in func_00195B40.
 *
 * It places a character's attached objects from D_00449E20, row = the
 * owner's pose (signed byte +0x151). Retail means to skip pose 0x80 but
 * compares the sign-extended byte with 0x80, so row -128 is read: EE
 * 0x00449220, which holds four pointers. Here those are host addresses, so
 * the objects' place, layer and draw depth depended on the build. For that
 * call only, the four words hold the PS2's values. Also linked into the
 * reference (port/psp/ref). */
#include <string.h>
#include "host.h"

extern unsigned char D_00449220[];
void __real_func_00195B40(void *a, void *b, int c, int d);

void __wrap_func_00195B40(void *a, void *b, int c, int d)
{
    static const u32 ps2[4] = { 0x00446F20, 0x00446F20, 0x00446F40, 0x00446F60 };
    u32 host[4];
    if (((u8 *)b)[0x151] != 0x80) {
        __real_func_00195B40(a, b, c, d);
        return;
    }
    memcpy(host, D_00449220, sizeof host);
    memcpy(D_00449220, ps2, sizeof ps2);
    __real_func_00195B40(a, b, c, d);
    memcpy(D_00449220, host, sizeof host);
}
