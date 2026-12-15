/* Autosave message (P147): the screen after leaving a mode (front-end message
 * 13, func_004216F0) warned about the "memory card (PS2) in MEMORY CARD slot
 * 1".  This --wrap draws a message about the Memory Stick in its place, in the
 * same byte code and font (func_00422150: header, then one glyph per byte,
 * 4 = next line, 1 = set x, 13 = space, 0 = end).  The other messages of the
 * autosave screens on PSP (32, 39, 40) do not name a card. */
typedef unsigned char u8;
typedef signed int s32;
typedef float f32;
typedef struct { s32 a, b, c, d; } Glyph;   /* left, top, right, bottom in the font texture */

extern Glyph D_004A6F80[];
s32 func_004220B0(u8 *p, s32 x, s32 y, f32 scale);   /* as defined in src/s9a_b.c */

#define CENTRE 320
#define TOP 176
static const char *const lines[] = {
    "WARNING: Autosaving to",
    "the Memory Stick. Do not",
    "remove it or switch off",
    "the PSP.",
};
#define NLINES (int)(sizeof lines / sizeof lines[0])

static u8 glyph(char c)
{
    if (c == ' ') return 13;
    if (c == '.') return 0x8E;
    if (c == ':') return 0x91;
    return (u8)(c >= 'a' ? c - 0x2D : c - 0x27);   /* A-Z, a-z */
}

static u8 *set_x(u8 *q, const char *s)
{
    int w = 0, x;
    for (; *s; s++) w += *s == ' ' ? 8 : D_004A6F80[glyph(*s)].c - D_004A6F80[glyph(*s)].a;
    x = CENTRE - w / 2;
    *q++ = 1; *q++ = (u8)(x >> 8); *q++ = (u8)x; *q++ = 0; *q++ = TOP; *q++ = 128;
    return q;
}

void __wrap_func_004216F0(void)
{
    static const u8 head[] = { 1, 0, 11, 0, 12, 0, 0, 5, 24, 6, 255, 7, 255, 8, 255, 9, 255 };   /* the original's */
    static u8 text[192];
    if (!text[0]) {
        u8 *q = text;
        for (unsigned i = 0; i < sizeof head; i++) *q++ = head[i];
        for (int i = 0; i < NLINES; i++) {
            if (i) { *q++ = 4; *q++ = 0; }
            q = set_x(q, lines[i]);
            for (const char *s = lines[i]; *s; s++) *q++ = glyph(*s);
        }
        *q = 0;
    }
    func_004220B0(text, 0, 2, 0.09f);
}
