/* PSP audio binding (o32), as port/host/fe/fe_audio.c without the settings
 * and Dreamcast-disc options: the port mixer (port/audio/audio_psp.c) plays
 * the game's TSD queue and ADXT music from the disc image. */
#include <stdlib.h>
#include <string.h>
#include "host.h"
#include "host_cri.h"
#include "../../audio/audio.h"
#include "psp_disc_io.h"

int psp_disc_read_bg(const FsSource *src, uint64_t off, void *dst, size_t n);   /* psp_disc.c */

/* P138: a track is 3-9 MB, a sixth of a second or more off the memory stick.
 * Only its start is read here (over two seconds of sound); the rest arrives in
 * the background while it plays. */
#define TRACK_HEAD (128u << 10)

static uint8_t *afs_loader(void *ctx, int ptid, int fid, size_t *size)
{
    GameDisc *d = host_disc();
    (void)ctx;
    if (!d || ptid < 0 || ptid > 3 || !d->afs_ok[ptid])
        return NULL;
    const Afs *f = &d->afs[ptid];
    if (fid < 0 || fid >= f->count || f->entries[fid].size <= TRACK_HEAD)
        return disc_load(d, ptid, fid, size);
    const AfsEntry *e = &f->entries[fid];
    uint8_t *b = (uint8_t *)malloc(e->size + 16);
    if (!b) return NULL;
    memset(b + e->size, 0, 16);
    if (iso_read(f->iso, &f->file, e->offset, b, TRACK_HEAD) != TRACK_HEAD) { free(b); return NULL; }
    if ((uint64_t)e->offset + e->size > f->file.size
        || psp_disc_read_bg(&f->iso->src, (uint64_t)f->file.lba * 2048 + e->offset + TRACK_HEAD, b + TRACK_HEAD, e->size - TRACK_HEAD) != 0) {
        free(b);
        return disc_load(d, ptid, fid, size);
    }
    *size = e->size;
    return b;
}

static int ops_start_afs(int ptid, int fid)
{
    int r;
    psp_disc_io_bg_stop();   /* it writes into the track this replaces */
    r = padx_start_afs(ptid, fid);
    host_log("audio: music %d/%d %s (stat %d, vol %d)", ptid, fid, r ? "failed" : "started", padx_get_stat(), padx_get_out_vol());   /* rare: once a track */
    return r;
}
static void ops_stop(void) { psp_disc_io_bg_stop(); padx_stop(); }
static int ops_get_stat(void) { return padx_get_stat(); }
static void ops_set_out_vol(int vol) { padx_set_out_vol(vol); }
static void ops_pause(int sw) { padx_pause(sw); }
static void ops_set_mono(int mono) { padx_set_output_mono(mono); }

static const HostAdxtOps ops = {
    ops_start_afs, ops_stop, ops_get_stat, ops_set_out_vol, ops_pause, ops_set_mono, NULL,
};

int psp_audio_init(void)
{
    if (getenv("NO_AUDIO"))
        return 0;
    if (audio_init(1) != 0) {
        host_log("audio: no sceAudio channel; headless");
        if (audio_init(0) != 0)
            return -1;
    }
    audio_set_loader(afs_loader, NULL);
    host_adxt_ops = &ops;
    return 0;
}
