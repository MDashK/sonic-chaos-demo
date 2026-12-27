/* Test builds only (make X="-DPADTEST"): buttons for the Vita's own pad call, from ux0:data/sonicchaos/pad.txt, under SDL and the game.
   Lines "from to buttons lx ly": milliseconds since the first picture, SCE_CTRL_ bits in hex, stick 0..255 */
#if defined(__vita__) && defined(PADTEST)
#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>
#include <stdio.h>
#include "host.h"
static struct { unsigned a, b, k; int x, y; } g_l[200]; static int g_n = -1; static unsigned g_t0;
static void scenes(void);
void pad_start(void) { scenes(); if (!g_t0) g_t0 = (unsigned)(sceKernelGetProcessTimeWide() / 1000) | 1; }
static void apply(SceCtrlData *d, int count) {
    int i; unsigned t; static unsigned last;
    if (g_n < 0) { FILE *f = fopen("ux0:data/sonicchaos/pad.txt", "r"); g_n = 0;
        while (f && g_n < 200 && fscanf(f, "%u %u %x %d %d", &g_l[g_n].a, &g_l[g_n].b, &g_l[g_n].k, &g_l[g_n].x, &g_l[g_n].y) == 5) g_n++;
        if (f) fclose(f); }
    if (!g_t0 || count < 1) return;
    t = (unsigned)(sceKernelGetProcessTimeWide() / 1000) - g_t0;
    for (i = 0; i < g_n; i++) if (t >= g_l[i].a && t < g_l[i].b) { d->buttons |= g_l[i].k; d->lx = (unsigned char)g_l[i].x; d->ly = (unsigned char)g_l[i].y; }
    if (d->buttons != last) { last = d->buttons; host_log("pad %u ms: %x\n", t, last); }
}
int __real_sceCtrlPeekBufferPositive(int, SceCtrlData *, int);
int __real_sceCtrlPeekBufferPositiveExt2(int, SceCtrlData *, int);
int __wrap_sceCtrlPeekBufferPositive(int p, SceCtrlData *d, int n) { int r = __real_sceCtrlPeekBufferPositive(p, d, n); if (p <= 1) apply(d, r); return r; }
int __wrap_sceCtrlPeekBufferPositiveExt2(int p, SceCtrlData *d, int n) { int r = __real_sceCtrlPeekBufferPositiveExt2(p, d, n); if (p <= 1) apply(d, r); return r; }
/* GPU scenes a frame, in the log every 300 frames: 4 when SDL groups its commands, one for every draw call when it does not */
static int g_scenes;
int __real_sceGxmBeginScene(void *, unsigned, void *, void *, void *, void *, void *, void *);
int __wrap_sceGxmBeginScene(void *c, unsigned f, void *t, void *v, void *vs, void *fs, void *cs, void *ds) { g_scenes++; return __real_sceGxmBeginScene(c, f, t, v, vs, fs, cs, ds); }
static void scenes(void) { static int n; if (++n == 300) { host_log("%.1f scenes a frame\n", g_scenes / 300.0); n = g_scenes = 0; } }
/* what SDL_mixer sends to the console: ux0:data/sonicchaos/audio.raw, from pad.txt's first line on (s16, at the rate in the log) */
void Mix_SetPostMix(void (*f)(void *, unsigned char *, int), void *a);
int Mix_QuerySpec(int *f, unsigned short *fmt, int *ch);
static FILE *g_au; static int g_left = 24 << 20;
static void postmix(void *u, unsigned char *p, int n) { (void)u; if (g_au && g_left > 0) { fwrite(p, 1, (size_t)n, g_au); if ((g_left -= n) <= 0) { fclose(g_au); g_au = 0; } } }
void audio_start(void) {
    int f = 0, c = 0; unsigned short fmt = 0; static char buf[1 << 18];
    Mix_QuerySpec(&f, &fmt, &c); host_log("audio %d Hz format %x channels %d\n", f, fmt, c);
    if ((g_au = fopen("ux0:data/sonicchaos/audio.raw", "wb"))) setvbuf(g_au, buf, _IOFBF, sizeof buf);
    Mix_SetPostMix(postmix, 0);
}
#else
void pad_start(void) {}
void audio_start(void) {}
#endif
