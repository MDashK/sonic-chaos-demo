/* PSP: SDL's renderer as the game uses it, on the GE (the PSP's GPU), and src/batch.c with it.
   The game draws a picture of 424 x 240, kept in video memory with 32 bits. From there it goes to the screen, 480 x 272, twice as large with hard
   pixels and then filtered: 1.13 times larger, with pixels that stay sharp and even. Three screens take turns, so the game may be a picture ahead. */
#include <stdlib.h>
#include <malloc.h>
#include <math.h>
#include "psp.h"
#include "../../src/batch.h"
#include <pspdisplay.h>
#include <pspge.h>
#include <pspgu.h>
#define W 424
#define H 240
#define SCREEN (512 * 272 * 2)                 /* bytes: 16 bits a pixel */
#define V_GAME (3 * SCREEN)                    /* places in the 2 MB of video memory: the screens, the game's picture, two bands of it twice as large */
#define V_BAND (V_GAME + 512 * H * 4)
#define BANDW 896                              /* pixels from one line of a band to the next */
#define BANDH 64
#define V_FREE (V_BAND + 2 * BANDW * BANDH * 4)

/* ---- pictures: 16 or 256 colours, straight from data.bin. Those of the same file share them, not the colours, which the game changes */
typedef struct Pix { const Entry *e; int users; u32 used; u8 *px; struct Pix *next; } Pix;      /* px: 0 when it had to make room (video_room); used: the picture it was last drawn in */
typedef struct { int w, h, mode, target, soft; u8 alpha; Pix *p; u32 *clut; u8 *cells; u32 cw, ch, nc; } Tex;      /* soft: colours that are neither there nor not */
typedef struct { u32 flags, format; u8 rest[56]; int w, h, bpp, colours, keyed; u32 key; Pix *p; u8 pal[256][4]; } Surf;      /* the game sees its start, an SDL_Surface: it passes on the format at 4 */
u32 os_waited; static Pix *g_pix; static Tex *cur; static u32 colour = 0xff000000u; static int g_open, g_skip;
static u32 g_sent, g_frame; static int g_drawing;
static void list_begin(void); static void idle(void); static void blit_make(int k); static int nq, nb, nt, nord;

int IMG_Init(int f) { (void)f; return 2; }
void IMG_Quit(void) {}
static void pix_drop(Pix *p) { Pix **q; if (--p->users) return; for (q = &g_pix; *q != p; q = &(*q)->next) {} *q = p->next; free(p->px); free(p); }
/* a PSP-1000 has 19 MB for the game, and it still holds act 1 while it loads act 2: pictures not drawn for the longest time make room, and are read again if they are wanted after all */
int video_room(u32 n) {
    u32 got = 0, k = 0; int all = 0;
    for (;;) {
        Pix *p, *old = 0; for (p = g_pix; p; p = p->next) if (p->px && (all || g_frame - p->used > 3) && (!old || (s32)(p->used - old->used) < 0)) old = p;      /* the GE may still be drawing the last ones */
        if (!old) { if (all || g_drawing) break; idle(); all = 1; continue; }
        free(old->px); old->px = 0; got += old->e->size; k++; if (got >= n + 0x20000) break;
    }
    if (k) host_log("room for %u KB: %u pictures, %u KB\n", n / 1024, k, got / 1024); return k != 0;
}
static int pix_in(Pix *p) {
    u32 n = p->e->size - 1024; p->used = g_frame; if (p->px) return 1;
    while (!(p->px = (u8 *)memalign(64, (n + 63) & ~63u)) && video_room(n)) {}
    if (p->px && pack_read(p->e->at + 1024, p->px, n) != (int)n) { free(p->px); p->px = 0; }
    if (p->px) sceKernelDcacheWritebackRange(p->px, (n + 63) & ~63u); return p->px != 0;
}
void *IMG_Load(const char *name) {
    const Entry *e = pack_find(name); Surf *s; Pix *p; static u8 pal[1024] __attribute__((aligned(64)));
    if (!e || e->kind != P_IMG) { sdl_error("no such picture", 0); return 0; }
    for (p = g_pix; p && p->e != e; p = p->next) {}
    if (pack_read(e->at, pal, 1024) != 1024) { sdl_error("reading", 0); return 0; }
    if (p) p->users++;
    else {
        p = (Pix *)calloc(1, sizeof(Pix)); if (p) p->e = e; if (!p || !pix_in(p)) { free(p); sdl_error("no memory for a picture", e->size); return 0; }
        p->users = 1; p->next = g_pix; g_pix = p;
    }
    s = (Surf *)calloc(1, sizeof(Surf)); if (!s) { pix_drop(p); return 0; } s->p = p; s->w = (int)e->v[0]; s->h = (int)e->v[1]; s->bpp = (int)e->v[2]; s->colours = (int)e->v[3]; memcpy(s->pal, pal, 1024); s->format = (u32)(uintptr_t)s; return s;
}
uint32_t SDL_MapRGB(const void *p, u8 r, u8 g, u8 b) {
    const Surf *s = (const Surf *)p; u32 best = 0xffffffffu, at = 0; int i; if (s->bpp != 1) return (u32)r | (u32)g << 8 | (u32)b << 16;
    for (i = 0; i < s->colours; i++) { int x = s->pal[i][0] - r, y = s->pal[i][1] - g, z = s->pal[i][2] - b, a = s->pal[i][3] - 255; u32 d = (u32)(x * x + y * y + z * z + a * a); if (d < best) { best = d; at = (u32)i; } } return at;
}
int SDL_SetColorKey(void *p, int on, uint32_t k) {      /* in a palette one more colour becomes transparent, the ones before stay so */
    Surf *s = (Surf *)p; if (s->bpp == 1) { if (k >= (u32)s->colours) return -1; if (on) s->pal[k][3] = 0; } s->keyed = on; s->key = k & 0xffffff; return 0;
}
void SDL_FreeSurface(void *p) { Surf *s = (Surf *)p; if (s->p->users == 1) idle(); pix_drop(s->p); free(s); }
void *SDL_CreateTextureFromSurface(void *r, void *p) {
    Surf *s = (Surf *)p; Tex *t = (Tex *)calloc(1, sizeof(Tex)); u32 n = s->colours > 16 ? 1024 : 64; int i, clear = 0; (void)r;
    if (!t || !(t->clut = (u32 *)memalign(64, n))) { free(t); sdl_error("no memory for a texture", 0); return 0; }
    for (i = 0; i < (int)n / 4; i++) {
        u8 *c = s->pal[i]; u32 v = (u32)c[0] | (u32)c[1] << 8 | (u32)c[2] << 16, a = c[3]; if (s->bpp == 3) a = 255; if (s->bpp != 1 && s->keyed && v == s->key) a = v = 0;
        t->clut[i] = v | a << 24; if (i < s->colours) { clear |= a == 0; t->soft |= a > 0 && a < 255; }
    }
    sceKernelDcacheWritebackRange(t->clut, n); t->w = s->w; t->h = s->h; t->alpha = 255; t->mode = s->bpp == 4 || s->keyed || (s->bpp == 1 && clear); t->p = s->p; t->p->users++; return t;
}
void *SDL_CreateTexture(void *r, uint32_t f, int a, int w, int h) { Tex *t = (Tex *)calloc(1, sizeof(Tex)); (void)r; (void)f; (void)a; t->w = w; t->h = h; t->alpha = 255; t->target = 1; return t; }      /* only to draw into; the game makes ten and uses one */
void SDL_DestroyTexture(void *p) { Tex *t = (Tex *)p; if (!t) return; if (cur == t) cur = 0; idle(); if (t->p) pix_drop(t->p); free(t->cells); free(t->clut); free(t); }
int SDL_QueryTexture(void *p, uint32_t *f, int *a, int *w, int *h) { Tex *t = (Tex *)p; (void)f; (void)a; if (w) *w = t->w; if (h) *h = t->h; return 0; }
int SDL_SetTextureBlendMode(void *t, int m) { ((Tex *)t)->mode = m; return 0; }
int SDL_SetTextureAlphaMod(void *t, u8 a) { ((Tex *)t)->alpha = a; return 0; }

/* ---- lists for the GE and the screens. Two lists take turns: the GE draws the last picture while the game makes the next one. When it is done a thread
   puts the picture on the screen at the next refresh, each one for at least one refresh. */
#define LIST (128 * 1024)
#define MAXQ 4096
#ifdef BENCH                                   /* the tests that compare pictures do not wait for the screen */
extern int hz_on, hz_real;
#define FAST (hz_on && !hz_real)
#else
#define FAST 0
#endif
typedef struct { s16 u0, v0, x0, y0, z0, u1, v1, x1, y1, z1; } Quad;      /* two corners, as the GE wants them */
typedef struct { float u, v, x, y, z; } VtxF;
static u32 g_list[2][LIST / 4] __attribute__((aligned(64))); static Quad g_quad[2][MAXQ] __attribute__((aligned(64))); static int g_i;
static volatile u32 g_done, g_flip, g_flipv; static SceUID g_sdone, g_sflip;      /* lists sent and done; the picture being made; the last one on the screen, and since which refresh */
static volatile u32 g_told; u32 video_ge;     /* when the last list was complete; us the GE went on after that, for the log */
static void on_finish(int id) { g_done++; if (id) video_ge += sceKernelGetSystemTimeLow() - g_told; sceKernelSignalSema(g_sdone, 1); if (id) sceKernelSignalSema(g_sflip, 1); }
static void flipper(void) {
    for (;;) {
        sceKernelWaitSema(g_sflip, 1, 0); if (sceDisplayGetVcount() == g_flipv) sceDisplayWaitVblankStart();
        sceDisplaySetFrameBuf((u8 *)sceGeEdramGetAddr() + (g_flip + 1) % 3 * SCREEN, 512, PSP_DISPLAY_PIXEL_FORMAT_565, PSP_DISPLAY_SETBUF_NEXTFRAME); g_flipv = sceDisplayGetVcount(); g_flip++;
    }
}
static void wait_done(u32 n) { while ((s32)(g_done - n) < 0) { SceUInt us = 200000; if (sceKernelWaitSema(g_sdone, 1, &us) < 0 && (s32)(g_done - n) < 0) { static int said; if (!said++) host_log("the GE is late: %u of %u\n", g_done, n); } } }
static void list_begin(void) {
    if (g_open) return; wait_done(g_sent - 1); g_i = g_sent & 1; nq = nb = nt = nord = 0; g_open = 1;      /* the list before the last one is done: its memory is free */
    sceGuStart(GU_DIRECT, (void *)((uintptr_t)g_list[g_i] | 0x40000000));
    sceGuOffset(2048 - 240, 2048 - 136); sceGuViewport(2048, 2048, 480, 272); sceGuEnable(GU_SCISSOR_TEST); sceGuDisable(GU_DEPTH_TEST); sceGuDepthMask(GU_TRUE); sceGuDisable(GU_CULL_FACE); sceGuDisable(GU_STENCIL_TEST); sceGuEnable(GU_TEXTURE_2D);
    sceGuTexWrap(GU_CLAMP, GU_CLAMP); sceGuAlphaFunc(GU_GREATER, 0, 0xff); sceGuShadeModel(GU_FLAT); sceGuDisable(GU_DITHER); sceGuSendCommandi(0x15, 0); sceGuSendCommandi(0x16, 1023 << 10 | 1023);      /* the region: all that can be, a band is wider than the screen */
    sceGuDrawBufferList(GU_PSM_8888, (void *)V_GAME, 512); sceGuScissor(0, 0, W, H);
}
static void list_end(int shown) { if (!g_open) return; g_open = 0; g_sent++; g_told = sceKernelGetSystemTimeLow(); sceGuFinishId((unsigned)shown); }
static void idle(void) { batch_flush(0); list_end(0); wait_done(g_sent); }      /* nothing left for the GE: what it was reading may go */

void *SDL_CreateRenderer(void *w, int i, uint32_t f) {
    (void)w; (void)i; (void)f; g_sdone = sceKernelCreateSema("GE", 0, 0, 1, 0); g_sflip = sceKernelCreateSema("flip", 0, 0, 1000000, 0);
    memset((u8 *)((uintptr_t)sceGeEdramGetAddr() | 0x40000000), 0, V_FREE);
    sceKernelDcacheWritebackInvalidateAll();   /* what follows writes past the cache */
    sceGuInit(); sceGuSetCallback(GU_CALLBACK_FINISH, (void *)on_finish); g_sent = 1; g_done = 1; list_begin(); sceGuDispBuffer(480, 272, 0, 512); list_end(0); wait_done(g_sent); sceDisplayWaitVblankStart(); sceGuDisplay(GU_TRUE);
    sceDisplaySetFrameBuf(sceGeEdramGetAddr(), 512, PSP_DISPLAY_PIXEL_FORMAT_565, PSP_DISPLAY_SETBUF_NEXTFRAME); g_flipv = sceDisplayGetVcount(); g_frame = 1; g_flip = 0;
    blit_make(0); blit_make(1); blit_make(2); os_worker("flip", flipper, 18, 0x1000); pads_read(); return g_list;
}
void SDL_DestroyRenderer(void *r) { (void)r; }
int SDL_RenderSetLogicalSize(void *r, int w, int h) { (void)r; (void)w; (void)h; return 0; }
void video_skip(int on) { g_skip = on; }       /* host.c, when the game is late: the next picture is not drawn */
int video_ready(void) { return (int)(g_frame - 1 - g_flip); }      /* pictures made that the screen has not shown yet */

/* ---- sprites: kept until the target changes, and sent grouped by texture. A sprite joins an earlier group only if it touches nothing drawn since then.
   There are some 2000 a frame: each one is written once, as the GE reads it, and a group whose sprites are not in a row has a list of them */
#define MAXB 256
typedef struct { Tex *t; u32 look; int first, last, n, row, x0, y0, x1, y1; } Batch;      /* look: mode, alpha, page, and TURNED: vertices of its own */
#define TURNED 0x80000000u
static Batch b[MAXB]; static u16 next[MAXQ], order[2][MAXQ * 2] __attribute__((aligned(64))); static struct { float a; int cx, cy; } turn[MAXQ / 16]; int batch_draws, batch_calls;
void batch_look(void) {}

static void state(const Batch *g) {
    const Tex *t = g->t; const Entry *e = t->p->e; int bits = (int)e->v[4], row = (int)e->v[5], mode = g->look & 255, alpha = g->look >> 8 & 255, px = g->look >> 16 & 7, py = g->look >> 20 & 255; static const u32 ones = 0xffffff;
    const u8 *at = pix_in(t->p) ? t->p->px + py * 256 * row + px * 256 * bits : (u8 *)sceGeEdramGetAddr();
    sceGuTexMode(bits == 4 ? GU_PSM_T4 : GU_PSM_T8, 0, 0, 1); sceGuClutMode(GU_PSM_8888, 0, 0xff, 0); sceGuClutLoad(bits == 4 ? 2 : 32, t->clut);
    sceGuTexImage(0, 512, 512, bits == 4 ? row * 2 : row, at); sceGuTexFilter(GU_NEAREST, GU_NEAREST);      /* the blocks are 16 bytes by 8 rows */
    if (alpha == 255) sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGBA); else { sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA); sceGuColor((u32)alpha << 24 | 0xffffff); }
    if (mode && mode != 4) sceGuEnable(GU_ALPHA_TEST); else sceGuDisable(GU_ALPHA_TEST);
    if (mode == 0 || (mode == 1 && alpha == 255 && !t->soft)) { sceGuDisable(GU_BLEND); return; }
    sceGuEnable(GU_BLEND); if (mode == 4) sceGuBlendFunc(GU_ADD, GU_FIX, GU_SRC_COLOR, 0, 0); else if (mode == 2) sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_FIX, 0, ones); else sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
}
static void turned(const Quad *z, int cx, int cy, float a) {
    static const u8 c[6] = { 0, 1, 2, 0, 2, 3 }; VtxF v[4], *f = (VtxF *)sceGuGetMemory(6 * sizeof(VtxF)); float s = sinf(a), co = cosf(a), x = (float)(z->x0 + cx), y = (float)(z->y0 + cy); int j;
    for (j = 0; j < 4; j++) { int rt = j == 1 || j == 2; float dx = (rt ? z->x1 : z->x0) - x, dy = (j > 1 ? z->y1 : z->y0) - y; v[j].u = rt ? z->u1 : z->u0; v[j].v = j > 1 ? z->v1 : z->v0; v[j].x = co * dx - s * dy + x; v[j].y = s * dx + co * dy + y; v[j].z = 0; }
    for (j = 0; j < 6; j++) f[j] = v[c[j]];
    sceGuDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_2D, 6, 0, f);
}
static void flush(void *r) {
    int i, k, n; const Quad *z; (void)r; if (!nb) return; z = g_quad[g_i]; sceKernelDcacheWritebackRange(z + b[0].first, (u32)(nq - b[0].first) * sizeof(Quad)); n = nord;
    for (i = 0; i < nb; i++) if (!b[i].row && !(b[i].look & TURNED)) { u16 *o = order[g_i] + nord; b[i].last = nord; for (k = b[i].first; k != 0xffff; k = next[k]) { *o++ = (u16)(k * 2); *o++ = (u16)(k * 2 + 1); } nord += b[i].n * 2; }
    if (nord > n) sceKernelDcacheWritebackRange(order[g_i] + n, (u32)(nord - n) * 2);
    for (i = 0; i < nb; i++) {
        Batch *g = &b[i]; state(g); batch_calls++;
        if (g->look & TURNED) for (k = g->first; k != 0xffff; k = next[k]) { int w = z[k].z0; Quad q = z[k]; turned(&q, turn[w].cx, turn[w].cy, turn[w].a); }
        else if (g->row) sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, g->n * 2, 0, z + g->first);
        else sceGuDrawArray(GU_SPRITES, GU_INDEX_16BIT | GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D, g->n * 2, order[g_i] + g->last, z);
    }
    batch_draws += nq - b[0].first; nb = nt = 0; if (nq > MAXQ - 64 || sceGuCheckList() > LIST - 80 * 1024) list_end(0);
}
void batch_flush(void *r) { g_drawing++; flush(r); g_drawing--; }
/* x0 y0 x1 y1: the place it may cover */
static inline __attribute__((always_inline)) Quad *join(Tex *t, u32 look, int x0, int y0, int x1, int y1) {
    Batch *g; int i, k;
    if (__builtin_expect(!g_open || nq == MAXQ || nb == MAXB || nt == MAXQ / 16, 0)) { batch_flush(0); if (nq == MAXQ) list_end(0); list_begin(); }
    k = nq++; next[k] = 0xffff;
    for (i = nb - 1; i >= 0 && i >= nb - 16; i--) {
        g = &b[i];
        if (g->t == t && g->look == look) { next[g->last] = (u16)k; if (g->last != k - 1) g->row = 0; g->last = k; g->n++; if (x0 < g->x0) g->x0 = x0; if (y0 < g->y0) g->y0 = y0; if (x1 > g->x1) g->x1 = x1; if (y1 > g->y1) g->y1 = y1; return &g_quad[g_i][k]; }
        if (x0 < g->x1 && x1 > g->x0 && y0 < g->y1 && y1 > g->y0) break;
    }
    g = &b[nb++]; g->t = t; g->look = look; g->first = g->last = k; g->n = g->row = 1; g->x0 = x0; g->y0 = y0; g->x1 = x1; g->y1 = y1; return &g_quad[g_i][k];
}
static inline __attribute__((always_inline)) u32 page(int *sx, int *sy, int sw, int sh) {      /* the GE sees 512 x 512 of a picture, from a multiple of 256 on */
    int px = *sx + sw <= 512 ? 0 : *sx >> 8, py = *sy + sh <= 512 ? 0 : *sy >> 8; *sx -= px << 8; *sy -= py << 8; return (u32)(px << 16 | py << 20);
}
static inline __attribute__((always_inline)) void fill(Quad *z, int u0, int v0, int u1, int v1, int x0, int y0, int x1, int y1, int f) {
    if (f & 1) { int u = u0; u0 = u1; u1 = u; } if (f & 2) { int v = v0; v0 = v1; v1 = v; }
    z->u0 = (s16)u0; z->v0 = (s16)v0; z->x0 = (s16)x0; z->y0 = (s16)y0; z->z0 = 0; z->u1 = (s16)u1; z->v1 = (s16)v1; z->x1 = (s16)x1; z->y1 = (s16)y1; z->z1 = 0;
}
#define LOOK(t) ((u32)(t)->mode | (u32)(t)->alpha << 8)
void batch_add(void *r, void *p, const SDL_Rect *s, const SDL_Rect *d, Angle a, const SDL_Point *c, int f) {
    Tex *t = (Tex *)p; int sx = s->x, sy = s->y, sw = s->w, sh = s->h, cut, k, x0 = d->x, y0 = d->y, x1 = d->x + d->w, y1 = d->y + d->h; u32 look; if (g_skip || !cur || !t->p) return;
    if (sx < 0) { sw += sx; sx = 0; } if (sy < 0) { sh += sy; sy = 0; } if (sx + sw > t->w) sw = t->w - sx; if (sy + sh > t->h) sh = t->h - sy;      /* the part inside, stretched over the whole destination: what SDL does */
    if (sw <= 0 || sh <= 0) return;
    if (a == 0 && (cut = (sx & ~255) + 512 - sx) < sw && sx + sw > 512) {      /* wider than what the GE sees: two pieces */
        SDL_Rect s1 = { sx, sy, cut, sh }, s2 = { sx + cut, sy, sw - cut, sh }, d1 = *d, d2 = *d; k = d->w * cut / sw; d1.w = k; d2.w = d->w - k; if (f & 1) d1.x += d2.w; else d2.x += k; batch_add(r, t, &s1, &d1, 0, 0, f); batch_add(r, t, &s2, &d2, 0, 0, f); return;
    }
    look = LOOK(t) | page(&sx, &sy, sw, sh);
    if (a == 0) fill(join(t, look, x0, y0, x1, y1), sx, sy, sx + sw, sy + sh, x0, y0, x1, y1, f);
    else {                                     /* the circle that holds it, whatever the angle */
        int w = d->w, h = d->h, cx = c ? c->x : w / 2, cy = c ? c->y : h / 2, m = abs(cx) + w + abs(cy) + h + 2; Quad *z = join(t, look | TURNED, x0 + cx - m, y0 + cy - m, x0 + cx + m, y0 + cy + m);
        fill(z, sx, sy, sx + sw, sy + sh, x0, y0, x1, y1, f); z->z0 = (s16)nt; turn[nt].a = a * (3.14159265358979f / 180); turn[nt].cx = cx; turn[nt].cy = cy; nt++;
    }
}
/* which tiles of w x h of a picture have nothing in them, counted from left to right: they need not be drawn. lk: as in the queue */
const u8 *video_cells(u32 tex, u32 w, u32 h, u32 lk, u32 *n) {
    Tex *t = (Tex *)tex; u32 mode, x, y, i, j, cols; *n = 0; if (host_dead(tex) || !t->p || !w || !h) return 0; mode = lk & 0xff00 ? lk >> 16 & 255 : (u32)t->mode; if (mode != 1 && mode != 2) return 0;
    if (!t->cells || t->cw != w || t->ch != h) {
        int bits = (int)t->p->e->v[4]; u32 row = t->p->e->v[5]; const u8 *px; if (!pix_in(t->p)) return 0; px = t->p->px; free(t->cells); t->cells = 0; cols = (u32)t->w / w; t->cw = w; t->ch = h; t->nc = cols * ((u32)t->h / h); if (!(t->cells = (u8 *)malloc(t->nc + 1))) return 0;
        for (i = 0; i < t->nc; i++) {
            u32 x0 = i % cols * w, y0 = i / cols * h, full = 0;
            for (y = y0; y < y0 + h && !full; y++) for (x = x0; x < x0 + w && !full; x++) { j = x * (u32)bits / 8; j = px[y / 8 * 8 * row + j / 16 * 128 + y % 8 * 16 + j % 16]; if (bits == 4) j = x & 1 ? j >> 4 : j & 15; full = t->clut[j] >> 24; }
            t->cells[i] = !full;
        }
    }
    *n = t->nc; return t->cells;
}
/* the game's queue: 8 layers of up to 0x7ff entries of 0x30 bytes (src/native.c, put()). Returns how many were drawn, or would have been */
void queue_slow(u32 e, float camx, float camy);
u32 video_queue(u32 counts, u32 entries, float camx, float camy) {
    u32 l, e, all = 0, last = 0; s32 n; Tex *t = 0; int tw = cur ? cur->w : 0, th = cur ? cur->h : 0, off = g_skip || !cur;
    for (l = 0; l < 8; l++) for (n = (s32)M32(counts + l * 4), e = entries + l * 0x18000u; n > 0; n--, e += 0x30) {
        const m32 *q = (const m32 *)e; u32 tex = q[0], lk = q[11], f; int x, y, w, h, sx, sy;
        if (!tex) continue; if (tex != last) { last = tex; t = host_dead(tex) ? 0 : (Tex *)tex; }
        all++; if (!t) continue; if (lk & 0xff00) { t->mode = lk >> 16 & 255; t->alpha = (u8)(lk >> 24); } if (off) continue;
        if (q[7] != 0x3f800000u || q[8] != 0x3f800000u || q[9] << 1) { queue_slow(e, camx, camy); continue; }      /* scaled or turned: few */
        w = (int)(q[4] >> 16); x = (int)R_f2i((float)((s32)q[1] - ((s32)q[5] >> 16)) - camx); if (x >= tw || x + w <= 0) continue;
        h = (int)(q[5] & 0xffff); y = (int)R_f2i((float)((s32)q[2] - (s32)(s16)q[6]) - camy); if (y >= th || y + h <= 0) continue;      /* more than half of them */
        sx = (int)(q[3] >> 16); sy = (int)(q[4] & 0xffff); f = q[10];
        if (sx + w <= t->w && sy + h <= t->h) {      /* only what is on the screen: no negative places for the GE, and less of the wide strips of the background */
            if (w > 256 && x + w > tw) { int k = x + w - tw; if (f & 1) sx += k; w -= k; }
            if (x < 0) { if (!(f & 1)) sx -= x; w += x; x = 0; }
            if (y < 0) { if (!(f & 2)) sy -= y; h += y; y = 0; }
        }
        if (sx + w > t->w || sy + h > t->h || w > 256 || !w || !h || !t->p) { SDL_Rect s = { sx, sy, w, h }, d = { x, y, w, h }; batch_add(0, t, &s, &d, 0, 0, (int)f); continue; }
        lk = LOOK(t) | page(&sx, &sy, w, h); fill(join(t, lk, x, y, x + w, y + h), sx, sy, sx + w, sy + h, x, y, x + w, y + h, (int)f);
    }
    return all;
}

/* ---- drawing */
int SDL_SetRenderTarget(void *r, void *p) { (void)r; cur = (Tex *)p; return 0; }
int SDL_SetRenderDrawBlendMode(void *r, int m) { (void)r; (void)m; return 0; }
int SDL_SetRenderDrawColor(void *r, u8 x, u8 g, u8 z, u8 a) { (void)r; colour = (u32)a << 24 | (u32)z << 16 | (u32)g << 8 | x; return 0; }
int SDL_RenderClear(void *r) { (void)r; if (g_skip || !cur) return 0; list_begin(); sceGuClearColor(colour); sceGuClear(GU_COLOR_BUFFER_BIT); return 0; }
static void rect(float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1) {      /* in strips: the GE's texture cache is small */
    int n = (int)((u1 - u0) / 32 + 0.999f), i; VtxF *v; if (n < 1) n = 1; v = (VtxF *)sceGuGetMemory(n * 2 * (int)sizeof(VtxF));
    for (i = 0; i <= n; i++) {
        float a = (float)i / (float)n, x = x0 + (x1 - x0) * a, u = u0 + (u1 - u0) * a;
        if (i < n) { VtxF *o = v + i * 2; o->u = u; o->v = v0; o->x = x; o->y = y0; o->z = 0; } if (i) { VtxF *o = v + i * 2 - 1; o->u = u; o->v = v1; o->x = x; o->y = y1; o->z = 0; }
    }
    sceGuDrawArray(GU_SPRITES, GU_TEXTURE_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_2D, n * 2, 0, v);
}
static u32 g_blit[3][5120] __attribute__((aligned(64)));      /* the whole picture to each of the screens: the same commands every time */
static void blit_make(int k) {
    u8 *vram = (u8 *)sceGeEdramGetAddr(); void *to = (void *)(uintptr_t)(k * SCREEN); int y0, y1, band;
    sceGuStart(GU_CALL, (void *)((uintptr_t)g_blit[k] | 0x40000000)); sceGuEnable(GU_SCISSOR_TEST);      /* on for each kind of list: without it sceGuScissor writes nothing */
    sceGuDisable(GU_ALPHA_TEST); sceGuDisable(GU_BLEND); sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGB); sceGuTexMode(GU_PSM_8888, 0, 0, 0);
    for (y0 = band = 0; y0 < H; y0 = y1, band ^= 1) {      /* 30 lines, and one more on either side for the filter */
        u32 at = V_BAND + (u32)band * BANDW * BANDH * 4; int top, end; float a, z, mid; y1 = y0 + BANDH / 2 - 2; if (y1 > H) y1 = H; top = y0 ? y0 - 1 : 0; end = y1 < H ? y1 + 1 : H;
        sceGuDrawBufferList(GU_PSM_8888, (void *)at, BANDW); sceGuScissor(0, 0, W * 2, BANDH); sceGuTexImage(0, 512, 256, 512, vram + V_GAME); sceGuTexFilter(GU_NEAREST, GU_NEAREST); sceGuTexFlush();
        rect(0, (float)((top - y0 + 1) * 2), W * 2, (float)((end - y0 + 1) * 2), 0, (float)top, W, (float)end);
        if (!y0) rect(0, 0, W * 2, 2, 0, 0, W, 1); if (y1 == H) rect(0, (float)((H - y0 + 1) * 2), W * 2, (float)((H - y0 + 2) * 2), 0, H - 1, W, H);
        sceGuDrawBufferList(GU_PSM_5650, to, 512); sceGuScissor(0, 0, 480, 272); sceGuTexFilter(GU_LINEAR, GU_LINEAR); sceGuEnable(GU_DITHER);
        a = (float)y0 * (272.0f / H); z = (float)y1 * (272.0f / H); mid = 480.0f * 480 / (W * 2);      /* in two halves: 848 is more than the 512 the GE sees */
        sceGuTexImage(0, 512, 64, BANDW, vram + at); sceGuTexFlush(); rect(0, a, mid, z, 0.5f, 2, 480, (float)((y1 - y0 + 1) * 2));
        sceGuTexImage(0, 512, 64, BANDW, vram + at + 448 * 4); sceGuTexFlush(); rect(mid, a, 480, z, 32, 2, W * 2 - 448 - 0.5f, (float)((y1 - y0 + 1) * 2)); sceGuDisable(GU_DITHER);
    }
    { int n = sceGuFinish(); if (n > (int)sizeof g_blit[0]) host_log("blit: %d bytes\n", n); }
}
int SDL_RenderCopy(void *r, void *p, const SDL_Rect *s, const SDL_Rect *d) {      /* the whole picture to the screen */
    int tries = 0; u32 t0 = os_us(); (void)r; (void)p; (void)s; (void)d; if (g_skip || cur) return 0;
    if (!FAST) while ((s32)(g_flip - (g_frame - 1)) < 0 && !(g_flip == g_frame - 2 && sceDisplayGetVcount() != g_flipv) && tries++ < 60) sceDisplayWaitVblankStart();      /* the screen it goes to is not shown any more */
    os_waited += os_us() - t0; list_begin(); sceGuCallList((void *)((uintptr_t)g_blit[g_frame % 3] | 0x40000000)); return 0;
}
void SDL_RenderPresent(void *r) {
    (void)r; if (!g_skip) { list_begin(); list_end(1); g_frame++; }
    pads_read(); audio_events();
}
int SDL_RenderReadPixels(void *r, const SDL_Rect *s, uint32_t f, void *out, int pitch) {      /* tests: the picture the game drew. The GE copies it: the emulator only then has it */
    static u32 *px; u32 *o = (u32 *)out; int i; (void)r; (void)s; (void)f; (void)pitch; while (!px && !(px = (u32 *)memalign(64, 512 * H * 4))) if (!video_room(512 * H * 4)) return -1;
    sceKernelDcacheWritebackInvalidateRange(px, 512 * H * 4); list_begin(); sceGuCopyImage(GU_PSM_8888, 0, 0, W, H, 512, (u8 *)sceGeEdramGetAddr() + V_GAME, 0, 0, 512, px); sceGuTexSync(); idle(); sceKernelDcacheInvalidateRange(px, 512 * H * 4);
    for (i = 0; i < W * H; i++) { u32 v = px[i / W * 512 + i % W]; o[i] = (v & 0xff00ff00u) | (v & 255) << 16 | (v >> 16 & 255); } return 0;
}
