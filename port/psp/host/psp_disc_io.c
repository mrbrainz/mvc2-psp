/* sceIo disc reader (psp-gcc, EABI32): the ISO without newlib's stdio buffer.
 * Sequential reads skip the seek. */
#include <pspkernel.h>
#include <pspiofilemgr.h>
#include <string.h>
#include "psp_disc_io.h"
#include "psp_entry.h"

static SceOff pos = -1;
static int pos_fd = -1;
static unsigned st_bytes, st_us;

/* P144: a file left open on the memory stick is dead after sleep (reads fail
 * until it is opened again, and the stick itself takes a while to return).
 * Callers hold a slot number; the real descriptor is renewed behind it. */
#define SLOTS 4
static struct { SceUID fd; SceOff size; char path[200]; } slot[SLOTS] = { { -1 }, { -1 }, { -1 }, { -1 } };
int psp_disc_drop;   /* testing (DISC_DROP): close the descriptor behind the reader's back once */

int psp_disc_io_open(const char *path, unsigned *size_lo, unsigned *size_hi)
{
    SceUID fd;
    SceOff sz;
    int s = 0;
    while (s < SLOTS && slot[s].path[0]) s++;
    if (s == SLOTS || strlen(path) >= sizeof slot[s].path) return -1;
    fd = sceIoOpen(path, PSP_O_RDONLY, 0);
    if (fd < 0) return -1;
    sz = sceIoLseek(fd, 0, PSP_SEEK_END);
    if (sz <= 0) { sceIoClose(fd); return -1; }
    *size_lo = (unsigned)sz;
    *size_hi = (unsigned)(sz >> 32);
    slot[s].fd = fd;
    slot[s].size = sz;
    strcpy(slot[s].path, path);
    pos_fd = -1;
    return s;
}

static int read_once(int s, SceOff off, void *dst, unsigned n)
{
    int r;
    if (slot[s].fd < 0) return -1;
    if (pos_fd != s || pos != off) {
        if (sceIoLseek(slot[s].fd, off, PSP_SEEK_SET) != off) { pos_fd = -1; return -1; }
        pos_fd = s;
    }
    r = sceIoRead(slot[s].fd, dst, n);
    if (r < 0 || (r == 0 && n && off < slot[s].size)) { pos_fd = -1; return -1; }
    pos = off + r;
    return r;
}

int psp_disc_io_read(const PspDiscRead *a)
{
    SceOff off = (SceOff)a->off_lo | (SceOff)a->off_hi << 32;
    unsigned t0 = sceKernelGetSystemTimeLow();
    int r, s = a->fd, tries = 0;
    if (s < 0 || s >= SLOTS || !slot[s].path[0]) return 0;
    if (psp_disc_drop) { psp_disc_drop = 0; sceIoClose(slot[s].fd); }
    while ((r = read_once(s, off, a->dst, a->n)) < 0 && tries < 200) {   /* up to 10 s */
        if (tries++) sceKernelDelayThread(50000);
        if (slot[s].fd >= 0) sceIoClose(slot[s].fd);
        slot[s].fd = sceIoOpen(slot[s].path, PSP_O_RDONLY, 0);
    }
    if (tries) psp_log(r < 0 ? "[disc] read failed, file could not be reopened\n" : "[disc] file reopened after a failed read\n");
    if (r < 0) return 0;
    st_bytes += (unsigned)r;
    st_us += sceKernelGetSystemTimeLow() - t0;
    return r;
}

void psp_disc_io_close(int s)
{
    if (s < 0 || s >= SLOTS || !slot[s].path[0]) return;
    if (slot[s].fd >= 0) sceIoClose(slot[s].fd);
    slot[s].fd = -1;
    slot[s].path[0] = 0;
    if (s == pos_fd) pos_fd = -1;
}

void psp_disc_io_stats(unsigned *bytes, unsigned *us)
{
    *bytes = st_bytes; *us = st_us;
    st_bytes = st_us = 0;
}
