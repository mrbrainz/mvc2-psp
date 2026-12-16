/* P141: animated scenery.  Some stages move a mesh's vertices every game
 * step (the desert's scenery, the ice cave's light, stage 3's flags);
 * that, not the teams, is what makes their game update 2-3 ms dearer.  The
 * callbacks here write the same floats as the game's, without
 *   - three handle lookups, each three calls deep, for every vertex;
 *   - degrees to a 16-bit turn in (emulated) doubles for every vertex;
 *   - the EE data-cache walk after each mesh, hundreds of empty calls here. */
#include <math.h>
#include <stdint.h>
#include "mvc2_stubs.h"
#include "host.h"

typedef struct { s32 clay; u32 fl; s32 runs, offs; u16 at, next; s32 pad, get, put; } VMap;   /* func_0041B3C0 */
typedef struct { u8 pad[8]; s32 kind; u8 pad2[0x1C - 12]; s32 packet; u8 pad3[0x170 - 0x20]; } Slot;
typedef struct { u16 start, count; } Run;
typedef uint32_t __attribute__((may_alias)) w32;

/* func_001046D8: write back a range of the EE's data cache */
void __wrap_func_001046D8(void *start, void *end) { (void)start; (void)end; }

/* func_003DD030 -> func_003DB9D0 -> func_003F0DB0: a pool handle's address */
static inline u32 handle(s32 h)
{
    const s32 *p = (const s32 *)EE_BSS_PTR(0x005BF280);
    if (h - 1 >= p[0] || h == 0) return 0;
    return *(const u32 *)(uintptr_t)((u32)p[2] + ((u32)(h - 1) << 4));
}
s32 __wrap_func_003DD030(s32 h) { return (s32)handle(h); }

static inline Slot *slot(const VMap *m) { return (Slot *)EE_BSS_PTR(0x005BF2F0) + (m->clay - 1); }
typedef struct { u8 *base; const Run *run; const u16 *off; u32 i; } Walk;
static inline Walk walk(const VMap *m)
{
    Walk w = { (u8 *)(uintptr_t)handle(slot(m)->packet), (const Run *)(uintptr_t)handle(m->runs),
               (const u16 *)(uintptr_t)handle(m->offs), m->next };
    return w;
}
#define MORE(w) ((w).run[(w).i].start != 0xFFFF)
#define AT(w) ((w).base + (w).off[(w).run[(w).i].start])

/* the next vertex of a mesh: its first copy in the packet, 0 at the end */
u8 *__wrap_func_0041BBB0(VMap *m)
{
    Walk w = walk(m);
    if (!MORE(w)) { m->next = m->at = 0; return 0; }
    m->at = (u16)w.i;
    m->next = (u16)(w.i + 1);
    return AT(w);
}

static void done(VMap *a, VMap *b)
{
    extern void func_0041BB30(void *);
    a->next = a->at = b->next = b->at = 0;
    func_0041BB30(b);
}

/* (u16)(s32)(0.5 + 65536.0 * a / 360.0): the sum is never a whole number
 * ((16384a + 45) / 90 has an odd top), so no rounding mode changes it */
static inline u32 turn(s32 a)
{
    if ((u32)a + 100000u > 200000u) return (u16)(u32)(s32)(0.5 + 65536.0 * (double)a / 360.0);
    return (u16)((16384 * a + 45) / 90);
}

/* func_00417440: sine of a turn */
static inline float sine(u32 t)
{
    extern float D_00496A50[];
    t &= 0xFFFF;
    switch (t >> 14) {
    case 0: return D_00496A50[t];
    case 1: return D_00496A50[0x8000 - t];
    case 2: return -D_00496A50[t & 0x3FFF];
    default: return -D_00496A50[0x10000 - t];
    }
}

/* every copy of b's vertex w gets a's position x, y, z, colour and texture
 * coordinates (func_0041BC80/BD90 then BEC0/C010); fl is both meshes' */
static inline void put(const Walk *w, u32 fl, int uv, const u8 *from, float x, float y, float z)
{
    const Run *r = &w->run[w->i];
    const w32 *s = (const w32 *)(const void *)(from + 0x10);
    u32 j = r->start, n = r->count;
    if (fl & 2) s += 4;
    for (; n; n--, j++) {
        u8 *d = w->base + w->off[j];
        float *v = (float *)(void *)d;
        w32 *c = (w32 *)(void *)(d + ((const u8 *)s - from));
        v[0] = x; v[1] = y; v[2] = z;
        if (fl & 4) {
            c[0] = s[0]; c[1] = s[1]; c[2] = s[2]; c[3] = s[3];
            c += 4;
        }
        if (uv) { const w32 *t = s + (fl & 4 ? 4 : 0); c[0] = t[0]; c[1] = t[1]; }
    }
}
static inline int same_layout(const VMap *a, const VMap *b)
{
    s32 k = slot(a)->kind;
    return a != b && a->fl == b->fl && (a->fl & 1) && k == slot(b)->kind && (k == 0x25 || k == 0x35);
}

/* desert: what hangs from the top bends with its height (func_00330EF0) */
void __real_func_00331350(VMap *a, VMap *b, s32 ctx);
void __wrap_func_00331350(VMap *a, VMap *b, s32 ctx)
{
    const u8 *actor = (const u8 *)(uintptr_t)(u32)ctx;
    if (!same_layout(a, b)) { __real_func_00331350(a, b, ctx); return; }
    Walk p = walk(a), q = walk(b);
    const int uv = slot(a)->kind == 0x35 && (a->fl & 8);
    const s32 phase = *(const s16 *)(const void *)(actor + 0x1C);
    const float bend = *(const float *)(const void *)(actor + 0x68);
    for (; MORE(p) && MORE(q); p.i++, q.i++) {
        const u8 *from = AT(p);
        const float *s = (const float *)(const void *)from;
        float x = s[0], y = s[1], z = s[2];
        if (y < 0.0f)
            z -= bend * (y * y) * (1.0f + sine(turn((s32)(x / 2.0f) + (phase + (s32)y))));
        put(&q, a->fl, uv, from, x, y, z);
    }
    done(a, b);
}

/* stages 3 and 12: flags (func_0033AB50) */
typedef struct { u8 *actor; u32 phase; } Wave;
void __real_func_0033AD60(VMap *a, VMap *b, s32 ctx);
void __wrap_func_0033AD60(VMap *a, VMap *b, s32 ctx)
{
    Wave *c = (Wave *)(uintptr_t)(u32)ctx;
    if (!same_layout(a, b)) { __real_func_0033AD60(a, b, ctx); return; }
    Walk p = walk(a), q = walk(b);
    const int uv = slot(a)->kind == 0x35 && (a->fl & 8);
    const s32 at = *(const s16 *)(const void *)(c->actor + 0x1C);
    u32 phase = c->phase;
    for (; MORE(p) && MORE(q); p.i++, q.i++) {
        const u8 *from = AT(p);
        const float *s = (const float *)(const void *)from;
        float x = s[0], y = s[1], z = s[2];
        if (!(y <= 10.0f))
            z += 0.00019999999494757503f * y * y * sine(turn((s32)((u32)at + phase)));
        phase += 30;
        put(&q, a->fl, uv, from, x, y, z);
    }
    c->phase = phase;
    done(a, b);
}

/* desert: plants and cloth, only z moves (func_003305E0) */
void __real_func_00330820(VMap *a, VMap *b, s32 ctx);
void __wrap_func_00330820(VMap *a, VMap *b, s32 ctx)
{
    const u8 *actor = (const u8 *)(uintptr_t)(u32)ctx;
    if (a == b) { __real_func_00330820(a, b, ctx); return; }
    Walk p = walk(a), q = walk(b);
    const s32 phase = *(const s16 *)(const void *)(actor + 0x1C);
    const float bend = *(const float *)(const void *)(actor + 0x5C);
    for (; MORE(p) && MORE(q); p.i++, q.i++) {
        const float *s = (const float *)(const void *)AT(p);
        float y = s[1], z = s[2];
        if (y < 0.0f) {
            float k = 1.0f + sine(turn(phase + (s32)y));
            if (actor[0x20]) k = 3.0f * k;
            z -= bend * (y * y) * k;
        }
        for (u32 j = q.run[q.i].start, n = q.run[q.i].count; n; n--, j++)
            *(float *)(void *)(q.base + q.off[j] + 8) = z;
    }
    done(a, b);
}

/* desert: the sky's far edge, only y moves (func_003302E0) */
void __real_func_00330380(VMap *a, VMap *b, u8 *actor);
void __wrap_func_00330380(VMap *a, VMap *b, u8 *actor)
{
    extern float func_003DE790(float);
    if (a == b) { __real_func_00330380(a, b, actor); return; }
    Walk p = walk(a), q = walk(b);
    const s32 m = *(const s16 *)(const void *)(actor + 0x1C) * 30;
    for (; MORE(p) && MORE(q); p.i++, q.i++) {
        const float *s = (const float *)(const void *)AT(p);
        float x = s[0], y = s[1], z = s[2];
        if ((x < -350.0f || !(x <= 350.0f)) && z < -100.0f) {
            float r = sqrtf(x * x + y * y + z * z);
            y += 0.019999999552965164f * r * func_003DE790((float)((s32)r + m) * 0.01745329238474369f);
        }
        for (u32 j = q.run[q.i].start, n = q.run[q.i].count; n; n--, j++)
            *(float *)(void *)(q.base + q.off[j] + 4) = y;
    }
    done(a, b);
}

/* ice cave: light on the water, x and colour (func_00341CC0) */
typedef struct { u8 *actor; s32 phase; u32 t1, t2, t3; } Water;
void __real_func_00341DF0(VMap *a, VMap *b, s32 ctx);
void __wrap_func_00341DF0(VMap *a, VMap *b, s32 ctx)
{
    extern float D_004605B8[];
    extern float func_00117240(float);
    Water *c = (Water *)(uintptr_t)(u32)ctx;
    const u8 *actor = c->actor;
    if (a == b) { __real_func_00341DF0(a, b, ctx); return; }
    Walk p = walk(a), q = walk(b);
    const s32 at = *(const s16 *)(const void *)(actor + 0x1C) / 4;
    const float amp = 2000.0f * D_004605B8[actor[0x20]]
        * (1.0f + 0.5f * sine(turn(*(const s16 *)(const void *)(actor + 0x1E))));
    s32 phase = c->phase;
    u32 t1 = c->t1, t2 = c->t2, t3 = c->t3;
    for (; MORE(p) && MORE(q); p.i++, q.i++) {
        float x = *(const float *)(const void *)AT(p), r, g, bl;
        x += amp * func_00117240(0.017453292f * (float)(at + phase));
        phase += 30;
        t1 += 0x800; t2 += 0x800; t3 += 0x800;
        r = 96.0f + 64.0f * sine(t1);
        g = 96.0f + 64.0f * sine(t2);
        bl = 96.0f + 64.0f * sine(t3);
        for (u32 j = q.run[q.i].start, n = q.run[q.i].count; n; n--, j++) {
            float *v = (float *)(void *)(q.base + q.off[j]);
            v[0] = x; v[4] = r; v[5] = g; v[6] = bl;
        }
    }
    c->phase = phase; c->t1 = t1; c->t2 = t2; c->t3 = t3;
    done(a, b);
}
