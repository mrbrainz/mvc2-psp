/* P138: scene loading, the game's slow loops.  A fight's start builds the
 * stage and character models in one game step; most of the time went into
 * byte-at-a-time copies and repeated list walks.  Each wrap here leaves the
 * same bytes and return values as the function it stands in for. */
#include <stdint.h>
#include <string.h>

extern volatile long mvc2_host_frame;

/* byte copy, lowest address first (an overlap above src repeats it) */
void __real_func_003DCDC0(int8_t *dst, int8_t *src, int32_t n);
void __wrap_func_003DCDC0(int8_t *dst, int8_t *src, int32_t n)
{
    if (n <= 0) return;
    if ((uintptr_t)dst - (uintptr_t)src < (uintptr_t)n) { __real_func_003DCDC0(dst, src, n); return; }
    if ((uintptr_t)src - (uintptr_t)dst < (uintptr_t)n) memmove(dst, src, (size_t)n);
    else memcpy(dst, src, (size_t)n);
}

/* byte fills */
void __wrap_func_003F55B0(uint8_t *p, int32_t v, int32_t n) { if (n > 0) memset(p, v, (size_t)n); }
void __wrap_func_003DCD40(uint8_t *p, uint8_t v, int32_t n) { if (n > 0) memset(p, v, (size_t)n); }

/* LZ unpack, 16-bit units: runs go a word at a time where both ends allow */
void __wrap_func_00176230(int16_t *src_, int16_t *dst_)
{
    typedef uint32_t __attribute__((may_alias)) w32;
    const uint16_t *src = (const uint16_t *)src_;
    uint16_t *dst = (uint16_t *)dst_;
    for (;;) {
        uint32_t bits = *src++, mask;
        for (mask = 0x8000; mask; mask >>= 1) {
            uint32_t v, cnt;
            if (!(bits & mask)) { *dst++ = *src++; continue; }
            v = *src++;
            cnt = v >> 11;
            if (cnt) v &= 0x7FF;
            else cnt = *src++;
            if (!v && !cnt) return;
            if (cnt >= 6 && (v == 0 || (v & 1) == 0)) {
                if ((uintptr_t)dst & 2) { *dst = v ? dst[-(int32_t)v] : 0; dst++; cnt--; }
                w32 *d = (w32 *)(void *)dst;
                uint32_t k = cnt >> 1;
                if (v) {
                    const w32 *s = (const w32 *)(const void *)(dst - v);
                    while (k >= 4) {
                        d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; d[3] = s[3];   /* in order: v may be 2 */
                        d += 4; s += 4; k -= 4;
                    }
                    while (k--) *d++ = *s++;
                } else {
                    while (k >= 4) { d[0] = 0; d[1] = 0; d[2] = 0; d[3] = 0; d += 4; k -= 4; }
                    while (k--) *d++ = 0;
                }
                dst = (uint16_t *)(void *)d;
                cnt &= 1;
            }
            if (v) { const uint16_t *s = dst - v; while (cnt--) *dst++ = *s++; }
            else while (cnt--) *dst++ = 0;
        }
    }
}

/* the n-th used record of a file (a count at +4, records from +12, each with
 * its length at +8), by walking from the start: callers ask for 0, 1, 2... (each
 * several times) in one game step, so go on from the last answer */
uint8_t *__wrap_func_003F15A0(uint8_t *a, uint32_t n)
{
    static uint8_t *file, *rec;
    static uint32_t rec_i, rec_n;
    static long frame;
    uint32_t total = ((uint32_t *)(void *)a)[1], i = 0, cnt = 0;
    uint8_t *r = a + 12;
    if (n >= total) return 0;
    if (a == file && frame == mvc2_host_frame && (n == rec_n || n == rec_n + 1)) { r = rec; i = rec_i; cnt = rec_n; }
    for (; i < total; i++) {
        if (*r) {
            if (cnt == n) {
                file = a; rec = r; rec_i = i; rec_n = n; frame = mvc2_host_frame;
                return r;
            }
            cnt++;
        }
        r += *(int32_t *)(void *)(r + 8);
    }
    return 0;
}

/* float to unsigned, toward zero (the EE library's fixunssfsi): four for every
 * vertex colour */
int32_t __wrap_func_00119098(float x)
{
    union { float f; uint32_t u; } b = { x };
    int32_t e = (int32_t)((b.u >> 23) & 0xFF) - 0x7F;
    uint32_t m = ((b.u & 0x7FFFFF) << 7) | 0x40000000;
    if (e < 0 || (int32_t)b.u < 0) return 0;   /* under 1, zero and denormals, negative */
    if (e >= 0x20) return -1;
    return (int32_t)(e > 0x1E ? m << (e - 0x1E) : m >> (0x1E - e));
}
