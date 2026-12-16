/* P101: call counts per function for the hot-routine ordering
 * (-DMVC2_PSP_HOTPROF=ON builds every o32 TU with
 * -finstrument-functions-after-inlining).  psp_hot_dump writes
 * <game dir>/hot.txt: "ref <runtime address of psp_hot_dump>", then one
 * "<runtime address> <calls>" line per function; port/psp/tools/hot_order.py
 * maps them to names with the ELF's symbols.  The audio thread's calls race
 * with the main thread's: counts may lose a few, a slot may appear twice
 * (the tool adds duplicates).
 *
 * P138: SLOW_STEP=N (env.txt) samples the main thread's call stack every
 * millisecond instead, and logs each game step that took N samples or more:
 * "[slow] frame F: S samples, W waiting", then "[slow] <address> <inclusive>
 * <self>" lines, most inclusive first.  Addresses are relative to
 * psp_hot_dump.
 * SLOW_BLOCK=N (with SLOW_STEP, P141) adds samples up over N frames instead,
 * counting only those inside func_003D6FF0 (the game update). */
#include <pspthreadman.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NI __attribute__((no_instrument_function))
#define SLOTS (1u << 16)
static struct { uint32_t fn, n; } tab[SLOTS];

/* the main thread's stack of instrumented calls; an entry at or below the
 * caller's stack pointer has returned (longjmp included) */
NI void psp_hot_dump(void);
#define DEPTH 256
static volatile uint32_t st_fn[DEPTH], st_sp[DEPTH];
static volatile int st_n;
static int slow, slow_block;                     /* 0 = count calls */
static uint32_t main_lo, main_hi;    /* the main thread's stack */

NI __attribute__((used)) void psp_hot_enter(void *fn, void *site)
{
    uint32_t a = (uint32_t)(uintptr_t)fn, h;
    (void)site;
    if (slow) {
        uint32_t sp = (uint32_t)(uintptr_t)__builtin_frame_address(0);
        int n = st_n;
        if (sp < main_lo || sp >= main_hi) return;
        while (n > 0 && st_sp[n - 1] <= sp) n--;
        if (n < DEPTH) { st_fn[n] = a; st_sp[n] = sp; n++; }
        st_n = n;
        return;
    }
    h = (a >> 2) * 2654435761u >> 16;
    for (unsigned k = 0; k < SLOTS; k++, h = (h + 1) & (SLOTS - 1)) {
        if (tab[h].fn == a) { tab[h].n++; return; }
        if (!tab[h].fn) { tab[h].fn = a; tab[h].n = 1; return; }
    }
}
NI __attribute__((used)) void psp_hot_exit(void *fn, void *site)
{
    uint32_t sp = (uint32_t)(uintptr_t)__builtin_frame_address(0);
    int n = st_n;
    (void)fn; (void)site;
    if (!slow || sp < main_lo || sp >= main_hi) return;
    while (n > 0 && st_sp[n - 1] <= sp) n--;
    st_n = n;
}

/* the hooks keep $v0/$v1: some game functions end without a return value and
 * rely on their last callee's */
#define HOOK(name, body)                                                     \
    __asm__(".text\n.globl " name "\n.ent " name "\n" name ":\n.set push\n.set noreorder\n" \
            "addiu $sp, $sp, -32\nsw $ra, 28($sp)\nsw $2, 24($sp)\n"        \
            "jal " body "\nsw $3, 20($sp)\n"                                \
            "lw $ra, 28($sp)\nlw $2, 24($sp)\nlw $3, 20($sp)\n"             \
            "jr $ra\naddiu $sp, $sp, 32\n.set pop\n.end " name "\n")
HOOK("__cyg_profile_func_enter", "psp_hot_enter");
HOOK("__cyg_profile_func_exit", "psp_hot_exit");

#define SEEN 512
static struct { uint32_t fn; int incl, self; } seen[SEEN];
static SceUID main_th;

NI static int sampler(SceSize args, void *argp)
{
    extern volatile long mvc2_host_frame;
    long frame = -1;
    int n_seen = 0, samples = 0, waits = 0;
    (void)args; (void)argp;
    for (;;) {
        SceKernelThreadInfo ti;
        int n, i, k;
        sceKernelDelayThread(1000);
        if (mvc2_host_frame != frame && (!slow_block || mvc2_host_frame / slow_block != frame / slow_block || frame < 0)) {
            if (samples >= slow) {
                fprintf(stderr, "[slow] frame %ld: %d samples, %d waiting\n", frame, samples, waits);
                for (k = 0; k < (slow_block ? 120 : 45); k++) {
                    int best = -1;
                    for (i = 0; i < n_seen; i++)
                        if (seen[i].incl > 0 && (best < 0 || seen[i].incl > seen[best].incl)) best = i;
                    if (best < 0 || seen[best].incl * (slow_block ? 150 : 50) < samples) break;
                    fprintf(stderr, "[slow] %d %d %d\n", (int)(seen[best].fn - (uint32_t)(uintptr_t)&psp_hot_dump),
                            seen[best].incl, seen[best].self);
                    seen[best].incl = 0;
                }
            }
            frame = mvc2_host_frame;
            n_seen = samples = waits = 0;
        }
        n = st_n;
        if (slow_block) {
            extern void __wrap_func_003D6FF0(int, int, int, int);
            for (i = 0; i < n && st_fn[i] != (uint32_t)(uintptr_t)&__wrap_func_003D6FF0; i++) ;
            if (i == n) continue;
        }
        samples++;
        memset(&ti, 0, sizeof ti);
        ti.size = sizeof ti;
        if (sceKernelReferThreadStatus(main_th, &ti) >= 0 && (ti.status & PSP_THREAD_WAITING)) waits++;
        for (i = 0; i < n; i++) {
            uint32_t f = st_fn[i];
            for (k = 0; k < i && st_fn[k] != f; k++) ;
            if (k < i && i != n - 1) continue;   /* recursion: once */
            {
                int first = k == i;
                for (k = 0; k < n_seen && seen[k].fn != f; k++) ;
                if (k == n_seen) {
                    if (n_seen == SEEN) continue;
                    seen[k].fn = f; seen[k].incl = seen[k].self = 0; n_seen++;
                }
                seen[k].incl += first;
                seen[k].self += i == n - 1;
            }
        }
    }
    return 0;
}

NI void psp_hot_init(void)
{
    const char *e = getenv("SLOW_STEP");
    SceKernelThreadInfo ti;
    SceUID th;
    if (!e || atoi(e) <= 0) return;
    main_th = sceKernelGetThreadId();
    memset(&ti, 0, sizeof ti);
    ti.size = sizeof ti;
    if (sceKernelReferThreadStatus(main_th, &ti) < 0) return;
    main_lo = (uint32_t)(uintptr_t)ti.stack;
    main_hi = main_lo + ti.stackSize;
    slow = atoi(e);
    e = getenv("SLOW_BLOCK");
    slow_block = e ? atoi(e) : 0;
    th = sceKernelCreateThread("slow_step", sampler, 0x11, 0x4000, 0, NULL);
    if (th >= 0) sceKernelStartThread(th, 0, NULL);
    fprintf(stderr, "[slow] sampling, %d ms steps and over\n", slow);
}

NI void psp_hot_dump(void)
{
    extern const char *psp_game_dir(void);
    char path[256];
    FILE *f;
    if (slow) return;
    snprintf(path, sizeof path, "%s/hot.txt", psp_game_dir());
    if (!(f = fopen(path, "w"))) return;
    fprintf(f, "ref %08x\n", (unsigned)(uintptr_t)&psp_hot_dump);
    for (unsigned k = 0; k < SLOTS; k++)
        if (tab[k].fn) fprintf(f, "%08x %u\n", (unsigned)tab[k].fn, (unsigned)tab[k].n);
    fclose(f);
}
