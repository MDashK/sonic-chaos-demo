/* SC_OUT=dir       write dumps there        SC_SCRIPT=file   lines "from to scancode"
   SC_FRAMES=n      stop after n frames      SC_EVERY=n       dump .data + layer 0 every n frames
   SC_FROM=n        first dumped frame
   SC_REAL=1        real clock, no dumps: writes the work time of the frames (ms) to perf.txt; 2: the same without waiting for 60 Hz
   SC_HOLD=n        Vita: every n frames from SC_FROM on, the picture stays 1.5 s, for a photograph      SC_BATCH=0  Vita: SDL does not group
   On the Vita these come from ux0:data/sonicchaos/bench.txt, one NAME=value per line; no such file, no bench.
   script line "P frame addr value" : write a float (value with a dot) or an int into .data (or .rdata) at that frame
   script line "C frame dst src n"  : copy n bytes there (scene table entries) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "harness.h"
#include "sdlmin.h"
#include "host.h"
#if defined(__vita__) || defined(_XBOX) || defined(__PSP__)
#ifdef _XBOX
#define VROOT "game:\\user\\"
#elif defined(__PSP__)
#define VROOT "user/"
#else
#define VROOT "ux0:data/sonicchaos/"
#endif
static char cfgtext[2048];
static const char *cfg(const char *n) {
    static char v[8][200]; static int k, once; char *p = cfgtext; size_t l = strlen(n); FILE *f;
    if (!once) { once = 1; if ((f = fopen(VROOT "bench.txt", "rb"))) { fread(cfgtext, 1, sizeof cfgtext - 1, f); fclose(f); } }
    while (p && *p) {
        if (!strncmp(p, n, l) && p[l] == '=') { char *q = v[k++ % 8]; int i = 0; for (p += l + 1; *p && *p != '\r' && *p != '\n' && i < 199; ) q[i++] = *p++; q[i] = 0; return q; }
        p = strchr(p, '\n'); if (p) p++;
    }
    return 0;
}
#define VirtualProtect(a, b, c, d) (void)old
#else
#define cfg(n) getenv(n)
__declspec(dllimport) int __stdcall VirtualProtect(void *, unsigned, unsigned long, unsigned long *);
#endif
#define DATA_SIZE 0x107c68
#define LAYER0 (0x5afb40 - 0x4a8000)
int hz_on, hz_real; static char out[512]; static int frame, nframes = 600, every = 60, from;
static struct { int f; uint32_t a, v; int n; } pk[256]; static int npk; static uint8_t *dat;
static struct { int a, b, k; } ev[512]; static int nev; static uint8_t keys[512]; static uint64_t clk; static FILE *trace;
static int envi(const char *n, int d) { const char *e = cfg(n); return e ? atoi(e) : d; }
/* SDL's software renderer draws bits of fresh memory in some flipped sprites: with zeroed memory both versions draw the same */
#if defined(_WIN32) && !defined(_XBOX)
#include <windows.h>
typedef void *(__cdecl *Mal)(size_t); typedef void *(__cdecl *Cal)(size_t, size_t); typedef void *(__cdecl *Rea)(void *, size_t); typedef void (__cdecl *Fre)(void *);
static Cal g_cal; static void *__cdecl zmalloc(size_t n) { return g_cal(1, n); }
static void clean_memory(void) {
    HMODULE m = GetModuleHandleA("SDL2_real.dll"); Mal a; Rea r; Fre f; if (!m) m = GetModuleHandleA("SDL2.dll");
    void (__cdecl *get)(Mal *, Cal *, Rea *, Fre *) = (void *)GetProcAddress(m, "SDL_GetMemoryFunctions");
    int (__cdecl *set)(Mal, Cal, Rea, Fre) = (void *)GetProcAddress(m, "SDL_SetMemoryFunctions");
    if (get && set) { get(&a, &g_cal, &r, &f); set(zmalloc, g_cal, r, f); }
}
#else
static void clean_memory(void) {}
#endif
void hz_init(void) {
    const char *o = cfg("SC_OUT"), *s = cfg("SC_SCRIPT"); FILE *f; char p[600];
    if (!o || hz_on) return;
    clean_memory();
    hz_on = 1; strcpy(out, o); nframes = envi("SC_FRAMES", 600); every = envi("SC_EVERY", 60); from = envi("SC_FROM", 0); hz_real = envi("SC_REAL", 0);
#ifdef __PSP__
    { int k = envi("SC_EAT", 0); if (k) host_log("%d KB taken: %d\n", k, malloc((size_t)k * 1024) != 0); }      /* less memory, to try video_room */
#endif
    if (s && (f = fopen(s, "r"))) {
        char l[128], v[32];
        while (fgets(l, sizeof l, f)) {
            if (l[0] == 'P') { if (npk < 256 && sscanf(l + 1, "%d %x %31s", &pk[npk].f, &pk[npk].a, v) == 3) { float x = (float)atof(v); if (strchr(v, '.')) memcpy(&pk[npk].v, &x, 4); else pk[npk].v = strtoul(v, 0, 0); npk++; } }
#ifdef __PSP__
            else if (l[0] == 'M') { float x; if (npk < 256 && sscanf(l + 1, "%d %f", &pk[npk].f, &x) == 2) { pk[npk].a = 0; pk[npk++].v = (uint32_t)(x * 1000); } }      /* the music goes on from there */
#endif
            else if (l[0] == 'C') { if (npk < 256 && sscanf(l + 1, "%d %x %x %d", &pk[npk].f, &pk[npk].a, &pk[npk].v, &pk[npk].n) == 4) npk++; }
            else if (nev < 512 && sscanf(l, "%d %d %d", &ev[nev].a, &ev[nev].b, &ev[nev].k) == 3) nev++;
        }
        fclose(f);
    }
    sprintf(p, "%s/trace.txt", out); trace = fopen(p, "w");
}
const uint8_t *hz_keys(void) {
    int i; memset(keys, 0, sizeof keys);
    for (i = 0; i < nev; i++) if (frame >= ev[i].a && frame < ev[i].b) keys[ev[i].k] = 1;
    return keys;
}
static uint64_t now(void) { return SDL_GetPerformanceCounter() * 10000000u / SDL_GetPerformanceFrequency(); }      /* 0.1 us */
uint64_t hz_counter(void) { return hz_real == 1 ? now() / 10 : (clk += 20000); }
#ifdef __PSP__
extern unsigned int os_waited;
#define WAITED os_waited
#else
#define WAITED 0
#endif
static uint16_t work[20000], whole[20000]; static uint64_t t_out;         /* us */
static void perf(void) {
    uint64_t t = now(), w = (t - t_out) / 10 - WAITED, a; static uint64_t last; a = (t - last) / 10; if (frame < 20000 && last) { work[frame] = w > 65535 ? 65535 : (uint16_t)w; whole[frame] = a > 65535 ? 65535 : (uint16_t)a; } last = t;
}
static void perf_write(void) {
    char p[600]; FILE *f; int i; sprintf(p, "%s/perf.txt", out); if (!(f = fopen(p, "w"))) return;
    for (i = 0; i < frame && i < 20000; i++) fprintf(f, "%d %.3f %.3f\n", i, work[i] / 1000.0, whole[i] / 1000.0);
    fclose(f);
}
int hz_frame(void) { return frame; }
int hz_batch(void) { return envi("SC_BATCH", 1); }
#ifdef __vita__
int sceKernelDelayThread(unsigned);
void hz_hold(void) { static int n = -1; if (n < 0) n = envi("SC_HOLD", 0); if (n && frame >= from && frame % n == 0) sceKernelDelayThread(1500000); }
#endif
void hz_begin(void) { if (hz_real) t_out = now(); }
void hz_present(void *r, const uint8_t *data) {
    static uint32_t px[424 * 240]; uint32_t h = 2166136261u; int i; void *t; memcpy(&t, data + LAYER0, sizeof t); char p[600]; FILE *f;
    if (hz_real) { perf(); goto next; }
#if defined(_XBOX) || defined(__PSP__)
    if (every && frame >= from && frame % every == 0) {      /* the picture as it leaves the GPU, before it is enlarged */
#ifdef _XBOX
        t = (void *)(uintptr_t)__builtin_bswap32((uint32_t)(uintptr_t)t);
#endif
        SDL_SetRenderTarget(r, t); SDL_RenderReadPixels(r, 0, 0x16362004, px, 424 * 4); SDL_SetRenderTarget(r, 0);
        sprintf(p, "%s/d%05d.bin", out, frame); if ((f = fopen(p, "wb"))) { fwrite(data, 1, DATA_SIZE, f); fwrite(px, 1, sizeof px, f); fclose(f); }
    }
    fprintf(trace, "%d\n", frame); fflush(trace); (void)h;
#elif defined(__vita__)
    if (every && frame >= from && frame % every == 0) {      /* no reading back of layers there: .data, and the screen apart */
        static uint32_t scr[960 * 544];
        sprintf(p, "%s/d%05d.bin", out, frame); if ((f = fopen(p, "wb"))) { fwrite(data, 1, DATA_SIZE, f); fclose(f); }
        SDL_RenderReadPixels(r, 0, 0x16362004, scr, 960 * 4);
        sprintf(p, "%s/s%05d.raw", out, frame); if ((f = fopen(p, "wb"))) { fwrite(scr, 1, sizeof scr, f); fclose(f); }
    }
    fprintf(trace, "%d\n", frame); fflush(trace); (void)h; (void)t; (void)px;
#else
    memset(px, 0, sizeof px);
    if (!cfg("SC_NODRAW")) { SDL_SetRenderTarget(r, t); SDL_RenderReadPixels(r, 0, 0x16362004, px, 424 * 4); SDL_SetRenderTarget(r, 0); }
    for (i = 0; i < 424 * 240; i++) h = (h ^ (px[i] & 0xffffff)) * 16777619u;
    fprintf(trace, "%d %08x\n", frame, h);
    if (every && frame >= from && frame % every == 0) {
        sprintf(p, "%s/d%05d.bin", out, frame); if ((f = fopen(p, "wb"))) { fwrite(data, 1, DATA_SIZE, f); fwrite(px, 1, sizeof px, f); fclose(f); }
    }
#endif
next:
    dat = (uint8_t *)data; frame++;
    for (i = 0; i < npk; i++) if (pk[i].f == frame) {
#ifdef __PSP__
        if (!pk[i].a) { Mix_SetMusicPosition(pk[i].v / 1000.0); continue; }
#endif
        uint8_t *d = dat + (int)(pk[i].a - 0x4a8000); unsigned long old; VirtualProtect(d, 64, 4, &old);
        if (pk[i].n) memcpy(d, dat + (int)(pk[i].v - 0x4a8000), pk[i].n); else { uint32_t v = pk[i].v;
#ifdef _XBOX
            v = __builtin_bswap32(v);          /* the game's memory is little-endian */
#endif
            memcpy(d, &v, 4); }
    }
    if (frame >= nframes) { fclose(trace); if (hz_real) perf_write(); hz_exit(); }
}
int hz_draws(void) { static int n = -1; if (n < 0) { const char *e = cfg("SC_DRAWS"); n = e ? atoi(e) : 0; } return n && frame + 1 == n; }
