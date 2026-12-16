/* P136: the wide (16:9) view: pieces of the HUD and select screen that the
 * PSP side (port/psp/host/psp_wide.c) moves or lengthens */
#ifndef R_GU_WIDE_H
#define R_GU_WIDE_H
enum { WIDE_NONE, WIDE_OUT, WIDE_BAR, WIDE_GAUGE, WIDE_BAR_FRAME, WIDE_FRAME, WIDE_BACK,
       WIDE_FAR = 100 /* + percent */ };
/* outer ends of the life bars and power gauges, game pixels from the centre */
#define WIDE_BAR_END 273.f
#define WIDE_BAR_STRAIGHT 270.f   /* past it: the bar's cap and the portrait's border */
#define WIDE_GAUGE_END 242.f
/* the straight part of a gauge's frame */
#define WIDE_GAUGE_IN 45.f
#define WIDE_GAUGE_STRAIGHT 190.f
int r_gu_wide(void);
void r_gu_wide_op(int op);
#endif
