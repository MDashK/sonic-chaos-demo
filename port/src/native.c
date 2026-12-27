/* The functions of the exe that run thousands of times a frame, by hand (NATIVE in tools/lift.py): the sprite queue, the
   tile maps, the "is it on screen" test. Same arguments (on the guest stack), same writes, same result as the original:
   the bench compares .data and the picture with the exe. */
#include <math.h>
#include <stdlib.h>
#include "rt.h"
#include "funcs.h"
#include "host_protos.h"
#include "host.h"
#if defined(__PSP__) || defined(CHECK)
#define INDEXED                                /* the PSP has 16 KB of cache: it must not go through long lists. win\\check.cmd compares the answers */
#endif
#ifdef _MSC_VER
#include <xmmintrin.h>
#define PREFETCH(a) _mm_prefetch((const char *)(uintptr_t)(a), _MM_HINT_T0)
#else
#define PREFETCH(a) __builtin_prefetch((const void *)(uintptr_t)(a))
#endif
#define A(k) M32(esp + 4 + 4 * (k))
#define A16(k) M16(esp + 4 + 4 * (k))
#define A8(k) M8(esp + 4 + 4 * (k))
#define COUNT(l) M32(G(0x5af9a0u) + (l) * 4)
#define ENTRY(l, i) (G(0x4a95e0u) + (l) * 0x18000u + (i) * 0x30u)

/* 9 layers of up to 0x7ff sprites. e+0x2d..0x2f: "with alpha", blend mode, alpha, from the globals 0x4a95d8 da d9 */
RT_INLINE u32 look(u32 l) { return l | (M8(G(0x4a95d8u)) ? (u32)M8(G(0x4a95d8u)) << 8 | (u32)M8(G(0x4a95dau)) << 16 | (u32)M8(G(0x4a95d9u)) << 24 : 0xff000000u); }
RT_INLINE void put(u32 e, u32 tex, u32 x, u32 y, u32 b, u32 sx, u32 sy, u32 w, u32 h, u32 cx, u32 cy, u32 kx, u32 ky, u32 ang, u32 flip, u32 lk) {
    M32(e) = tex; M32(e + 4) = x; M32(e + 8) = y; M32(e + 0xc) = (b & 0xffff) | sx << 16; M32(e + 0x10) = (sy & 0xffff) | w << 16; M32(e + 0x14) = (h & 0xffff) | cx << 16;
    M32(e + 0x18) = cy & 0xffff; M32(e + 0x1c) = kx; M32(e + 0x20) = ky; M32(e + 0x24) = ang; M32(e + 0x28) = flip; M32(e + 0x2c) = lk;
}
u64 f_4845a0(u32 esp) {
    u32 l = A8(15), n; if (l > 7) l = 7;
    n = COUNT(l); if ((s32)n >= 0x7ff) return 0;
    put(ENTRY(l, n), A(0), A(1), A(2), A8(3) | A8(4) << 8, A(5), A(6), A(7), A(8), A(9), A(10), A(11), A(12), A(13), A(14), look(l)); COUNT(l) = n + 1; return 0;
}
/* many sprites in a row, not scaled nor turned */
typedef struct { u32 tex, l, n, e, one, lk; } Row;
RT_INLINE void row_begin(Row *r, u32 tex, u32 l) { if (l > 7) l = 7; r->tex = tex; r->l = l; r->n = COUNT(l); r->e = ENTRY(l, r->n); r->one = M32(G(0x49736cu)); r->lk = look(l); }
RT_INLINE void plain(Row *r, u32 x, u32 y, u32 sx, u32 sy, u32 w, u32 h, u32 flip) {
    if ((s32)r->n >= 0x7ff) return;
    put(r->e, r->tex, x, y, 0, sx, sy, w, h, 0, 0, r->one, r->one, 0, flip, r->lk); r->n++; r->e += 0x30;
}
RT_INLINE void row_end(Row *r) { COUNT(r->l) = r->n; }
u64 f_487ba0(u32 esp) { Row r; row_begin(&r, A(0), A8(8)); plain(&r, A(1), A(2), A(3), A(4), A(5), A(6), A(7)); row_end(&r); return 0; }

/* The original wipes the queue after drawing it. Nobody reads an entry before it is written again, so it stays (cmp.py leaves it out). */
u64 f_484a10(u32 esp) { (void)esp; return 0; }
static void draw(u32 tex, u32 x, u32 y, u32 sx, u32 sy, u32 w, u32 h, u32 cx, u32 cy, float kx, float ky, float ang, u32 flip, float camx, float camy) {
    s32 s[4], d[4], c[2]; float f;
    if (!tex) return;
    c[0] = (s16)cx; c[1] = (s16)cy;
    f = (float)c[0]; f = f * kx; f = (float)(s32)x - f; f = f - camx; d[0] = (s32)R_f2i(f);
    f = (float)c[1]; f = f * ky; f = (float)(s32)y - f; f = f - camy; d[1] = (s32)R_f2i(f);
    f = (float)(s32)(w & 0xffff); f = f * kx; d[2] = (s32)R_f2i(f);
    f = (float)(s32)(h & 0xffff); f = f * ky; d[3] = (s32)R_f2i(f);
    s[0] = sx & 0xffff; s[1] = sy & 0xffff; s[2] = w & 0xffff; s[3] = h & 0xffff;
    host_draw(tex, s, d, (Angle)-ang, c, flip);
}
static void drawn(u32 n) { u32 o = M32(G(0x5afbf8u)); M32(G(0x5afbf8u)) = o + n; if (o + n < o) M32(G(0x5afbfcu))++; }      /* the game's 64-bit count */
u64 f_484fa0(u32 esp) {
    draw(A(0), A(1), A(2), A(5), A(6), A(7), A(8), A(9), A(10), MF(esp + 48), MF(esp + 52), MF(esp + 56), A(14), MF(G(0x5afb80u)), MF(G(0x5afb84u))); if (A(0)) drawn(1); return 0;
}
#ifdef __PSP__                                 /* psp/src/video.c has the loop, and calls this for the sprites that are scaled or turned */
void queue_slow(u32 e, float camx, float camy) {
    u32 a = M32(e + 0xc), b = M32(e + 0x10), c = M32(e + 0x14);
    draw(M32(e), M32(e + 4), M32(e + 8), a >> 16, b, b >> 16, c, c >> 16, M16(e + 0x18), MF(e + 0x1c), MF(e + 0x20), MF(e + 0x24), M32(e + 0x28), camx, camy);
}
u32 video_queue(u32 counts, u32 entries, float camx, float camy);
static u32 unseen;                             /* tiles that did not go to the queue, but count */
const u8 *video_cells(u32 tex, u32 w, u32 h, u32 lk, u32 *n);
u64 f_484cb0(u32 esp) { (void)esp; drawn(unseen + video_queue(G(0x5af9a0u), G(0x4a95e0u), MF(G(0x5afb80u)), MF(G(0x5afb84u)))); unseen = 0; return 0; }
#else
u64 f_484cb0(u32 esp) {                        /* draws the queue */
    u32 l, i, e, n, all = 0; float camx = MF(G(0x5afb80u)), camy = MF(G(0x5afb84u)); (void)esp;
    for (l = 0; l < 8; l++) for (i = 0, n = COUNT(l), e = ENTRY(l, 0); (s32)i < (s32)n; i++, e += 0x30) {
        u32 tex = M32(e), a = M32(e + 0xc), b = M32(e + 0x10), c = M32(e + 0x14);
        PREFETCH(e + 0x80);
        if (M8(e + 0x2d)) { h_SDL_SetTextureBlendMode(tex, M8(e + 0x2e)); h_SDL_SetTextureAlphaMod(tex, M8(e + 0x2f)); }
        if (!tex) continue;
        all++;
        if (M32(e + 0x1c) == 0x3f800000u && M32(e + 0x20) == 0x3f800000u && !(M32(e + 0x24) << 1)) {      /* size 1, not turned: nearly all */
            s32 s[4], d[4], p[2]; p[0] = (s32)c >> 16; p[1] = (s16)M16(e + 0x18); d[2] = s[2] = b >> 16; d[3] = s[3] = c & 0xffff;
            d[0] = (s32)R_f2i((float)(s32)M32(e + 4) - (float)p[0] - camx); if (d[0] >= host_tw || d[0] + d[2] <= 0) continue;
            d[1] = (s32)R_f2i((float)(s32)M32(e + 8) - (float)p[1] - camy); s[0] = a >> 16; s[1] = b & 0xffff;
            host_draw(tex, s, d, 0, p, M32(e + 0x28));
        } else draw(tex, M32(e + 4), M32(e + 8), a >> 16, b, b >> 16, c, c >> 16, M16(e + 0x18), MF(e + 0x1c), MF(e + 0x20), MF(e + 0x24), M32(e + 0x28), camx, camy);
    }
    drawn(all); return 0;
}
#endif

/* (int)(cam * k + n) in doubles, which the PSP does by hand and slowly: the same in integers, but where the sum might be rounded up to a whole number */
#if defined(__PSP__) || defined(CHECK)
static u32 follow(float cam, const u32 *k, s32 n) {
    u32 c = R_fu(cam), ec = c >> 23 & 255, ek = k[1] >> 20 & 0x7ff, sh = 1193 - ec - ek, f; u64 a, b, t; s32 r; double d;
    if (!ec || !ek) return (u32)n;             /* a product of 0 */
    if (sh >= 26 && sh < 64 && ec != 255 && ek != 0x7ff && n < 1000000 && n > -1000000) {
        a = (u64)((c & 0x7fffff) | 0x800000) * ((k[1] & 0xfffff) | 0x100000); b = (u64)((c & 0x7fffff) | 0x800000) * k[0]; t = a + (b >> 32); r = (s32)(u32)(t >> sh); f = (u32)(t << (64 - sh) >> 32);
        if (!(t << (64 - sh)) && !(u32)b) return (u32)(n + ((s32)(c ^ k[1]) < 0 ? -r : r));
        if (f - 0x1000u < 0xffffe000u) { r = (s32)(c ^ k[1]) < 0 ? n - r - 1 : n + r; return (u32)(r < 0 ? r + 1 : r); }
    }
    memcpy(&d, k, 8); return R_d2i((double)cam * d + (double)n);
}
#endif
#ifdef CHECK
static u32 follow_(float cam, u32 a, s32 n) { static int said; double d = MD(a); u32 k[2], x = R_d2i((double)cam * d + (double)n), y; memcpy(k, &d, 8); y = follow(cam, k, n); if (x != y && said++ < 20) host_log("FOLLOW %.9g %.17g %d: %d, not %d\n", cam, d, n, (s32)y, (s32)x); return x; }
#define CAMK(cam, a, n) follow_(cam, a, (s32)(n))
#elif defined(__PSP__)
#define CAMK(cam, a, n) follow(cam, (const u32 *)(uintptr_t)(a), (s32)(n))
#else
#define CAMK(cam, a, n) R_d2i((double)cam * MD(a) + (double)(s32)(n))
#endif
/* a strip of background repeated over the screen: mode bit 0 across, bit 1 down; kx ky: how it follows the camera */
u64 f_485b20(u32 esp) {
    float camx = MF(G(0x5afb80u)), camy = MF(G(0x5afb84u)); u32 w = A(9), h = A(10), mode = A(11), x, y, sx, sy, X, Y, xe, ye; Row r;
    if (!M8(G(0x5af9c4u))) { x = CAMK(camx, esp + 16, A(1)); y = CAMK(camy, esp + 24, A(2)); }
    else { double kx = MD(esp + 16), ky = MD(esp + 24); x = R_d2i((double)MF(G(0x5afbb4u)) / kx + (double)(s32)A(1)); y = R_d2i((double)MF(G(0x5afbb8u)) / ky + (double)(s32)A(2)); }
#define ATX(v) R_f2i((float)(s32)(v) - camx)
#define ATY(v) R_f2i((float)(s32)(v) - camy)
    sx = ATX(x); sy = ATY(y);
    if (mode & 1) { while ((s32)sx <= (s32)(0u - w)) { x += w; sx = ATX(x); } while ((s32)sx > 0) { x -= w; sx = ATX(x); } }
    if (mode & 2) { while ((s32)sy <= (s32)(0u - h)) { y += h; sy = ATY(y); } while ((s32)sy > 0) { y -= h; sy = ATY(y); } }
    xe = M32(G(0x5afb24u)) + w; ye = M32(G(0x5afb20u)) + h; X = sx + w; Y = sy + h; row_begin(&r, A(0), A8(13));
#define STRIP plain(&r, x, y, A16(7), A16(8), w, h, A(12))
    if (mode == 1) for (; X < xe; X += w, x += w) STRIP;
    else if (mode == 2) for (; Y < ye; Y += h, y += h) STRIP;
    else if (mode == 3) for (; Y < ye; Y += h, y += h) { u32 x0 = x; for (X = sx + w; X < xe; X += w, x += w) STRIP; x = x0; }
    row_end(&r); return 0;
}

#ifdef INDEXED
static u32 swap_n[2] = { ~0u, ~0u };           /* see swappers() */
#endif
/* The player against every object of the level, for the ones of one kind (0xf2): the original only runs when one is near. */
#ifdef INDEXED                                 /* a list that had none of that kind has none until something is added to it; only the monitors change to it on their own */
#define MONITORS G(0x597a40u)
static struct { u32 list, e, n; } none[64];
static void list_changed(u32 l) { u32 i; for (i = 0; i < 64; i++) if (none[i].list == l) none[i].list = 0; if (l == G(0x597940u)) swap_n[0] = ~0u; if (l == G(0x597980u)) swap_n[1] = ~0u; }
static int has_none(u32 c, u32 l) {
    u32 i, n = M32(l + 0x1c), o = M32(l + 0x14); if (c >= 64 || l == MONITORS) return 0; if (none[c].list == l && none[c].e == o && none[c].n == n) return 1;
    for (i = 0; i < n; i++, o += 0x28) if (M8(o + 3) == 0xf2) return 0; none[c].list = l; none[c].e = M32(l + 0x14); none[c].n = n; return 1;
}
#else
static void list_changed(u32 l) { (void)l; }
#endif
u64 f_481450(u32 esp) { list_changed(A(0)); return o_481450(esp); }      /* adds to a list */
u64 f_481870(u32 esp) { list_changed(A(0)); return o_481870(esp); }      /* takes from it */
u64 f_46a970(u32 esp) {
    u32 c, i, n, o, cats = M32(G(0x5af9e4u)), list = M32(G(0x5af9e0u)); float x = MF(A(0) + 0xc);
    for (c = 0; c < cats; c++) { u32 l = M32(list + c * 4);
#ifdef INDEXED
        if (has_none(c, l)) {
#ifdef CHECK
            for (i = 0, n = M32(l + 0x1c), o = M32(l + 0x14); i < n; i++, o += 0x28) if (M8(o + 3) == 0xf2) { static int said; if (said++ < 20) host_log("INDEX kind: list %u entry %u\n", c, i); }
#endif
            continue;
        }
#endif
        for (i = 0, n = M32(l + 0x1c), o = M32(l + 0x14); i < n; i++, o += 0x28) { PREFETCH(o + 0x80); if (M8(o + 3) == 0xf2 && M8(o + 6)) { float d = MF(o + 8) - x, m = M16(o + 0x1a) * 2.0f + 64.0f; if (!(d > m) && !(d < -m)) return o_46a970(esp); } } }
    return 0;
}

/* x, y, x0, x1, y0, y1, relative to the camera */
static int inside(s32 x, s32 y, u32 x0, u32 x1, u32 y0, u32 y1, u32 cam) {
    s32 cx = 0, cy = 0;
    if (cam) { cx = (s32)R_f2i(MF(G(0x5afb80u))); cy = (s32)R_f2i(MF(G(0x5afb84u))); }
    return !(x < (s32)(cx + x0) || (s32)(cx + x1) < x || y < (s32)(cy + y0) || (s32)(cy + y1) < y);
}
u64 f_481360(u32 esp) { return inside((s32)A(0), (s32)A(1), A(2), A(3), A(4), A(5), A8(6)); }

/* The two lists of path swappers (thousands of 0x28-byte entries in Act 2): every one in use, each player, when on screen.
   Original: 0x4586f0 -> 0x4583a0 (high), 0x458c40 -> 0x4588f0 (low). The screen is turned into a range of floats, compared as integers. */
RT_INLINE s32 key(u32 f) { return (s32)(f ^ (u32)((s32)f >> 31) >> 1); }      /* bits of a float -> integers in the same order */
typedef struct { s32 x0, y0; u32 xn, yn; } Win;
static float up(float v) { u32 b = R_fu(v); return v == 0 ? R_uf(1) : R_uf(v > 0 ? b + 1 : b - 1); }      /* the next float */
static float from(s32 c) { return c > 0 ? (float)c : up((float)(c - 1)); }    /* (int)v >= c  is  v >= from(c);  (int)v <= c  is  v < from(c + 1) */
static void window(Win *w) {
    s32 cx = (s32)R_f2i(MF(G(0x5afb80u))), cy = (s32)R_f2i(MF(G(0x5afb84u)));
    w->x0 = key(R_fu(from(cx))); w->xn = (u32)(key(R_fu(from(cx + (s32)M32(G(0x5afb24u)) + 1))) - w->x0);
    w->y0 = key(R_fu(from(cy))); w->yn = (u32)(key(R_fu(from(cy + (s32)M32(G(0x5afb20u)) + 1))) - w->y0);
}
static void touch(u32 e, u32 low) {
    u32 p = G(0x597cc0u), n = M8(G(0x597cafu)); float x = MF(e + 8), y = MF(e + 12), k = MF(G(0x497e9cu)), xe = x + k, ye = y + k;
    for (; n; n--, p += 0x7d90) if (MF(p + 0x10) >= y && ye >= MF(p + 0x10) && MF(p + 0xc) >= x && xe >= MF(p + 0xc)) { M8(p + 8) = (u8)low; M8(p + 7) = (u8)(4 - low); }
}
#ifdef INDEXED                                 /* they never move: sorted from left to right when the level begins, only the ones at a player's place are looked at */
typedef struct { s32 x; u32 e; } Swap;
static int by_x(const void *a, const void *b) { s32 x = ((const Swap *)a)->x, y = ((const Swap *)b)->x; return x < y ? -1 : x > y; }
static void swappers_near(const Win *w, u32 count, u32 list, u32 low) {
    static Swap *s[2]; static u32 base[2]; u32 n = M32(count), i, lo, hi, p = G(0x597cc0u), k = M8(G(0x597cafu));
    if (swap_n[low] != n || base[low] != M32(list)) {
        free(s[low]); s[low] = (Swap *)malloc((n + 1) * sizeof(Swap)); swap_n[low] = n; base[low] = M32(list);
        for (i = 0; i < n; i++) { s[low][i].e = base[low] + i * 0x28; s[low][i].x = key(M32(s[low][i].e + 8)); } qsort(s[low], n, sizeof(Swap), by_x);
    }
    for (; k; k--, p += 0x7d90) {
        s32 x0 = key(R_fu(MF(p + 0xc) - MF(G(0x497e9cu)) - 1.0f)), x1 = key(M32(p + 0xc)); for (lo = 0, hi = n; lo < hi; ) { i = (lo + hi) / 2; if (s[low][i].x < x0) lo = i + 1; else hi = i; }
        for (; lo < n && s[low][lo].x <= x1; lo++) { u32 e = s[low][lo].e; if ((u32)(s[low][lo].x - w->x0) < w->xn && M16(e) == 1 && (u32)(key(M32(e + 12)) - w->y0) < w->yn) touch(e, low); }
    }
}
#endif
static void swappers(u32 on, u32 count, u32 list, u32 low) {
    u32 e, n; Win w; if (!M8(on)) return;
    window(&w);
#ifdef CHECK
    u32 was[2], now[2], i, P = G(0x597cc0u); static int said;
#define PATH(i) (M8(P + (i) * 0x7d90 + 7) | (u32)M8(P + (i) * 0x7d90 + 8) << 8)
    for (i = 0; i < 2; i++) was[i] = PATH(i); swappers_near(&w, count, list, low); for (i = 0; i < 2; i++) { now[i] = PATH(i); M8(P + i * 0x7d90 + 7) = (u8)was[i]; M8(P + i * 0x7d90 + 8) = (u8)(was[i] >> 8); }
#endif
#ifdef __PSP__
    swappers_near(&w, count, list, low); return;
#endif
    for (e = M32(list), n = M32(count); n; n--, e += 0x28) {
        PREFETCH(e + 0xa0);
        if ((u32)(key(M32(e + 8)) - w.x0) < w.xn && M16(e) == 1 && (u32)(key(M32(e + 12)) - w.y0) < w.yn) touch(e, low);
    }
#ifdef CHECK
    for (i = 0; i < 2; i++) if (now[i] != PATH(i) && said++ < 20) host_log("INDEX swappers %u: %04x, not %04x\n", low, now[i], PATH(i));
#endif
}
static void swapper(u32 e, u32 low) { Win w; window(&w); if ((u32)(key(M32(e + 8)) - w.x0) < w.xn && (u32)(key(M32(e + 12)) - w.y0) < w.yn) touch(e, low); }
u64 f_4586f0(u32 esp) { swapper(M32(G(0x597954u)) + A(0) * 0x28, 0); return 0; }
u64 f_458c40(u32 esp) { swapper(M32(G(0x597994u)) + A(0) * 0x28, 1); return 0; }
u64 f_458490(u32 esp) { (void)esp; swappers(G(0x597948u), G(0x59795cu), G(0x597954u), 0); return 0; }
u64 f_4589e0(u32 esp) { (void)esp; swappers(G(0x597988u), G(0x59799cu), G(0x597994u), 1); return 0; }

/* a block (mode 0) or the visible part (mode 1) of a tile map. Map: 0 tiles per row of the picture, 2 3 size of a tile,
   4 5 tiles in a block, 9 blocks, 10 rows of the map; entry: 14 bits of tile, 15 14 flips */
#define TILES 1024
u64 f_48c800(u32 esp) {
    static u16 tx[TILES], ty[TILES]; static u32 kw, kh, kn, ktw, kth; Row r; u32 inv;
    u32 tex = A(0), m = A(1), px = A(2), py = A(3), layer = A8(4), per = 0, tw, th, bw, bh, e, blk, fx, fy, i, n, X, Y;
    if (!M8(m + 0x2c)) return 0;
    per = M32(m); tw = M32(m + 8); th = M32(m + 12); bw = M32(m + 16); bh = M32(m + 20);
    e = M8(m + 0x2e) ? M16(M32(M32(m + 40))) : M16(M32(M32(m + 40) + py * 4) + px * 2);
    if (per < 2 || (M8(m + 0x2e) == 0 && bw * bh > TILES)) { host_log("tile map %u x %u, %u a row\n", bw, bh, per); return 0; }      /* not in this game */
    inv = 0xffffffffu / per + 1;               /* t / per, t < 0x4000: no division in this CPU */
    row_begin(&r, tex, layer);
#ifdef __PSP__
    u32 cells = 0; const u8 *empty = video_cells(tex, tw, th, r.lk, &cells);      /* tiles with nothing in them */
#define EMPTY(v) ((v) < cells && empty[v])
#endif
    if (M8(m + 0x2e) == 0) {
        X = bw * tw * px; Y = bh * th * py; fx = e >> 15; fy = e >> 14 & 1; blk = M32(M32(m + 36) + (e & 0x3fff) * 4); n = bw * bh;
        if (kw != bw || kh != bh || ktw != tw || kth != th || kn != n) for (kw = bw, kh = bh, ktw = tw, kth = th, kn = n, i = 0; i < n; i++) { tx[i] = (u16)(i % bw * tw); ty[i] = (u16)(i / bh * th); }
#ifdef __PSP__
        u32 cx = R_f2i(MF(G(0x5afb80u))) - tw - 24, cy = R_f2i(MF(G(0x5afb84u))) - th - 24, cw = M32(G(0x5afb24u)) + tw + 48, ch = M32(G(0x5afb20u)) + th + 48;
#endif
        for (i = 0; i < n; i++) {
            u32 z = n - 1 - i, t = M16(blk + (fx | fy ? z : i) * 2), v = t & 0x3fff, q;
            if (!v) continue;                  /* the first tile is empty */
#ifdef __PSP__
            if (EMPTY(v) || tx[fy && !fx ? z : i] + X - cx >= cw || ty[fx && !fy ? z : i] + Y - cy >= ch) { unseen++; continue; }
#endif
            q = (u32)((u64)v * inv >> 32);
            plain(&r, tx[fy && !fx ? z : i] + X, ty[fx && !fy ? z : i] + Y, (v - q * per) * tw, q * th, tw, th, ((t >> 15) ^ fx) | ((t >> 14 & 1) ^ fy) << 1);
        }
    } else if (M8(m + 0x2e) == 1) {
        u32 x, y, ye = py + 2 + M32(G(0x5afb20u)) / th, xe = px + 2 + M32(G(0x5afb24u)) / tw, b0 = M32(M32(m + 36)); blk = M32(M32(m + 36) + (e & 0x3fff) * 4);
        for (y = py; y < ye; y++) for (x = px; x < xe; x++) {
            u32 k = y * bw + x, f = M16(b0 + k * 2), t = M16(blk + k * 2) & 0x3fff, q = (u32)((u64)t * inv >> 32);
#ifdef __PSP__
            if (EMPTY(t)) { unseen++; continue; }
#endif
            plain(&r, x * tw, y * th, (t - q * per) * tw, q * th, tw, th, f >> 15 | (f >> 14 & 1) << 1);
        }
    }
    row_end(&r); return 0;
}

/* The peel out, the only move the original does not have (its pictures and sounds are in the demo, unused). Sonic only: while
   he looks up, jump starts it; when up is let go after half a second he leaves at 12, before that nothing happens.
   It lives in the fields of the spin dash, so whatever ends one ends the other: p+0x7ca4 is 1 in a spin dash and PEEL here,
   p+0x7ca8 (the charge) counts the frames and holds RAN from the start until he is slower than 10. */
#define PEEL 2
#define PEEL_FULL 30.0f
#define PEEL_SPEED 12.0f
#define RAN -1.0f
#define GSP 0x24
#define ANIM 0x7c5c                            /* number in sonic.cra: 1 to 4 on foot, 9 looks up, 0x18 legs in a figure of eight */
#define PLAYER2 0x7d90u
static u32 peel_sound;                         /* the player whose charge is heard, on channel 0 as in the spin dash */
static void call2(u64 (*f)(u32), u32 esp, u32 a, u32 b) { esp -= 32; M32(esp + 4) = a; M32(esp + 8) = b; f(esp); }
u64 f_469140(u32 esp) {
    u32 p = A(0), pad = M32(p + 0x7d80), up = M8(pad + 0x5b); s32 y;
    if (M32(p) != 0 || (M8(p + 0x7ca4) && M8(p + 0x7ca4) != PEEL)) return o_469140(esp);
    if (!M8(p + 0x7ca4)) {
        if (M16(p + ANIM) != 9 || !up || !(M8(pad + 0x48) || M8(pad + 0x4b))) return o_469140(esp);
        M8(p + 0x7ca4) = PEEL; MF(p + 0x7ca8) = 0; call2(f_46b3e0, esp, p, 1);
        h_Mix_HaltChannel(0); h_Mix_PlayChannelTimed(0, M32(G(0x5af7f0u)), 0, 0xffffffffu); peel_sound = p;
    } else if (!up) {
        int go = MF(p + 0x7ca8) >= PEEL_FULL;
        h_Mix_HaltChannel(0); peel_sound = 0; M8(p + 0x7ca4) = 0; MF(p + 0x7ca8) = go ? RAN : 0;
        if (go) { MF(p + GSP) = M8(p + 0x7c8e) == 1 ? -PEEL_SPEED : PEEL_SPEED; call2(f_481100, esp, M32(G(0x5af7ecu)), 0); }
        return 0;                              /* the caller goes on with a normal frame */
    } else if (MF(p + 0x7ca8) < PEEL_FULL) MF(p + 0x7ca8) += 1;
    y = (s16)M16(p + 0x7d30); if (y) M16(p + 0x7d30) = (u16)(y + (y > 0 ? -2 : 2));        /* the view comes back */
    return f_464140(esp);
}
/* Tails pushing something: his pictures for it (animation 6) have no tail, and the original forgot to draw it apart, as it does when he
   stands or brakes. The tail of the braking (animation 0x12), behind him, 4 pixels further in than there; with a counter of its own, so
   that the tail of the other animations goes on as in the original. */
static void push_tail(u32 p, u32 esp) {
    static u32 tail[2][16]; u32 an = M16(p + ANIM), left = M8(p + 0x7c8e), e = esp - 64, t = (u32)(uintptr_t)tail[(p - G(0x597cc0u)) / PLAYER2 & 1];
    if (!(an == 6 || (an >= 1 && an <= 4 && !M8(p + 0x7c60) && M8(p + 0x7ca1)))) return;
#ifdef CHECK
    R_mark(t, sizeof tail[0], 1);
#endif
    M16(G(0x5972d0u)) = 0x12; call2(f_484240, esp, t, 4);
    M32(e + 4) = G(0x5972d0u); M32(e + 8) = t;
    M32(e + 12) = R_f2i(MF(p + 0xc) - (float)((s32)M16(p + 0x7c2e) - (s32)M16(p + 0x7c2a)) + (left ? -2.0f : 10.0f));
    M32(e + 16) = R_f2i(MF(p + 0x10) - (float)((s32)M16(p + 0x7c30) - (s32)M16(p + 0x7c2c)) + 4.0f);
    M32(e + 20) = M32(e + 24) = M32(e + 28) = 0; M32(e + 32) = left; M32(e + 36) = M8(p + 7); f_486d80(e);
}
static u64 body(u32 esp) {                     /* the picture of the player: chosen from the speed, which is 0 while he charges */
    u32 p = A(0), was = M32(p + GSP); float v; u64 r;
    if (peel_sound == p && M8(p + 0x7ca4) != PEEL) { peel_sound = 0; h_Mix_HaltChannel(0); }
    if (M32(p) != 0) { if (M32(p) == 1 && M8(p + 5)) push_tail(p, esp); return o_46bca0(esp); }
    if (M8(p + 0x7ca4) == PEEL) v = MF(p + 0x7ca8) * (PEEL_SPEED / PEEL_FULL);
    else if (M8(p + 0x7ca4) == 0 && MF(p + 0x7ca8) == RAN) {
        v = MF(p + GSP); if (v < 0) v = -v;
        if (v < 10) { MF(p + 0x7ca8) = 0; if (M16(p + ANIM) == 0x18) M16(p + ANIM) = 4; return o_46bca0(esp); }
        if (v >= PEEL_SPEED) return o_46bca0(esp);
        v = PEEL_SPEED;
    } else return o_46bca0(esp);
    MF(p + GSP) = v; r = o_46bca0(esp); M32(p + GSP) = was; return r;
}
u64 f_486be0(u32 esp) {                        /* no spin dash dust under the peel out */
    if (A(0) == G(0x5909a0u) && (A(1) - (G(0x597cc0u) + 0x7c64u)) % PLAYER2 == 0 && M8(A(1) + 0x40) == PEEL) return 0;
    return o_486be0(esp);
}

/* A broken monitor gives its prize when the picture in it has finished rising, 32 frames later, and the original stops that as soon as
   the monitor is 128 pixels off the screen: whoever ran past at full speed got the shield only on coming back. Here it goes on. */
u64 f_440980(u32 esp) {
    u32 k = A(0), e = M32(G(0x597a54u)) + k * 0x28, z = M32(G(0x597a60u)) + k * 0x174; u64 r = o_440980(esp);
    if (M8(e + 5) > 1 && M8(z + 0x7c) && M8(z + 0x90) < 2 && !inside((s32)R_f2i(MF(e + 8)), (s32)R_f2i(MF(e + 12)), -0x80u, M32(G(0x5afb24u)) + 0x80, -0x80u, M32(G(0x5afb20u)) + 0x80, 1)) call2(f_441240, esp, z + 0x54, k);
    return r;
}

/* Players inside walls. The original looks for walls at two points only, 10 pixels to each side, and for ceilings above the head: a
   fast jump into a ceiling 24 pixels thick puts the head out on the other side, where there is no ceiling any more, and Sonic
   stays inside; landing beside a wall lifts him up to 32 pixels, into it. So, in the air, a frame that takes the middle of the player
   into a wall is undone, and he goes on without the speed that took him there. Whoever stays inside, however he got there, goes
   back to the last place where he was free. Nothing changes for a player who never has his middle inside a wall.

   Collision map: 0 1 size of a tile, 2 3 tiles in a block, 4 5 blocks in the map, 7 blocks, 8 rows of the map; entry: 11 bits of tile,
   12 floor, 13 wall, 15 14 flips. Shapes: 3 the height of each column, from below when positive. */
static int solid(u32 m, u32 shapes, s32 x, s32 y, u32 bit) {
    s32 tw = (s32)M32(m), th = (s32)M32(m + 4), bw = (s32)M32(m + 8), bh = (s32)M32(m + 12), h, c; u32 t;
    if (x < 0 || y < 0 || x >= tw * bw * (s32)M32(m + 16) || y >= th * bh * (s32)M32(m + 20)) return 0;
    t = M16(M32(M32(m + 32) + (u32)(y / (th * bh)) * 4) + (u32)(x / (tw * bw)) * 2);
    t = M16(M32(M32(m + 28) + t * 4) + (u32)(y / th % bh * bw + x / tw % bw) * 2);
    if (!(t & 0x7ff) || !(t & bit)) return 0;
    c = x % tw; if (t & 0x8000) c = tw - 1 - c;
    h = (s8)M8(M32(M32(shapes + 12) + (t & 0x7ff) * 4) + (u32)c * 4); if (t & 0x4000) h = -h;
    return h > 0 ? y % th >= th - h : y % th < -h;
}
#ifdef CHECK
static void picture(u32 m, u32 hs, s32 ax, s32 ay, s32 bx, s32 by) {      /* walls # floors - around, 4 pixels a letter; A before, B after */
    s32 x, y, x0 = (ax & ~15) - 64, y0 = (ay & ~15) - 48; char l[64]; int n;
    host_log("  from x %d y %d\n", x0, y0);
    for (y = y0; y < y0 + 112; y += 4) { for (n = 0, x = x0; x < x0 + 176; x += 4) l[n++] = ax / 4 == x / 4 && ay / 4 == y / 4 ? 'A' : bx / 4 == x / 4 && by / 4 == y / 4 ? 'B' : solid(m, hs, x, y, 0x2000) ? '#' : solid(m, hs, x, y, 0x1000) ? '-' : '.'; l[n] = 0; host_log("  |%s|\n", l); }
}
#endif
#define WALL(dx, dy) solid(m, hs, a + (dx), b + (dy), 0x2000)
static int deep(u32 m, u32 hs, float x, float y) {      /* a point in a wall at least 7 pixels wide and high: some tiles have slivers of 4 */
    s32 a = (s32)x, b = (s32)y; if (!WALL(0, 0)) return 0;
    return (WALL(-3, 0) ? WALL(3, 0) || WALL(-6, 0) : WALL(3, 0) && WALL(6, 0)) && (WALL(0, -3) ? WALL(0, 3) || WALL(0, -6) : WALL(0, 3) && WALL(0, 6));
}
static int roomy(u32 m, u32 hs, float x, float y) { s32 a = (s32)x, b = (s32)y; return !WALL(0, 0) && !WALL(-7, 0) && !WALL(7, 0) && !WALL(0, -7) && !WALL(0, 7); }
static int into_wall(u32 m, u32 hs, float ax, float ay, float bx, float by) {      /* on the way from A to B */
    float dx = bx - ax, dy = by - ay, d = fabsf(dx) > fabsf(dy) ? fabsf(dx) : fabsf(dy); int k, n = (int)(d / 4) + 1;
    if (d < 64) for (k = 1; k <= n; k++) if (deep(m, hs, ax + dx * k / n, ay + dy * k / n)) return 1;
    return 0;
}
#define KEEP 0x7c28u                           /* what comes before is where he has been */
#define STUCK 10
static u64 frame(u32 esp) {
    static struct { float x, y; u32 in, ok; } was[2]; static u8 old[0x7d90 - KEEP];
    u32 p = A(0), m = A(1), hs = A(2), i = (p - G(0x597cc0u)) / 0x7d90u, k; float x = MF(p + 0xc), y = MF(p + 0x10), vx = MF(p + 0x14), vy = MF(p + 0x18), g = MF(p + 0x24), nx, ny; int air = M16(p + 0x7c92) & 1, in; u64 r;
    if (i > 1 || M8(G(0x597869u))) return o_469700(esp);      /* the game is stopped */
    memcpy(old, (void *)(uintptr_t)(p + KEEP), sizeof old); in = deep(m, hs, x, y);
    r = o_469700(esp); nx = MF(p + 0xc); ny = MF(p + 0x10);
#define FREE (M16(p + 0x7c90) != 2 && !(M32(p + 0x7c94) & 1))      /* neither dying nor carried by something */
    if (!FREE) { was[i].in = was[i].ok = 0; return r; }
    if (air && !in && into_wall(m, hs, x, y, nx, ny)) {
        float tx[4], ty[4]; tx[0] = tx[1] = x + vx; tx[2] = tx[3] = x; ty[0] = ty[2] = y + vy; ty[1] = ty[3] = y;
        for (k = 0; k < 3 && !roomy(m, hs, tx[k], ty[k]); k++) {}
        memcpy((void *)(uintptr_t)(p + KEEP), old, sizeof old);
        MF(p + 0xc) = tx[k]; MF(p + 0x10) = ty[k]; MF(p + 0x14) = k & 2 ? 0 : vx; MF(p + 0x18) = (k & 1 ? 0 : vy) + 0.21875f; MF(p + 0x24) = g;
#ifdef CHECK
        host_log("KEPT OUT frame %d player %u way %u: %.1f %.1f (v %.1f %.1f) -> not %.1f %.1f but %.1f %.1f\n", hz_frame(), i, k, x, y, vx, vy, nx, ny, tx[k], ty[k]); if (getenv("PIC")) picture(m, hs, (s32)x, (s32)y, (s32)nx, (s32)ny);
#endif
        return r;
    }
    if (!deep(m, hs, nx, ny)) { was[i].in = 0; if (roomy(m, hs, nx, ny)) { was[i].x = nx; was[i].y = ny; was[i].ok = 1; } return r; }
    if (++was[i].in < STUCK || !was[i].ok || fabsf(was[i].x - nx) > 160 || fabsf(was[i].y - ny) > 160) return r;
#ifdef CHECK
    host_log("FREED frame %d player %u: %.1f %.1f -> %.1f %.1f\n", hz_frame(), i, nx, ny, was[i].x, was[i].y);
#endif
    MF(p + 0xc) = was[i].x; MF(p + 0x10) = was[i].y; MF(p + 0x14) = MF(p + 0x18) = MF(p + 0x24) = 0; M16(p + 0x7c92) |= 1; was[i].in = 0; return r;
}

/* ---- the save menu: a slot in use by Sonic with Tails behind him keeps them (the original turned it into Sonic alone); see PATCH in tools/lift.py */
u64 f_460aa0(u32 esp) {
    u32 l = A(0), n = M8(l), i, e; u64 r = o_460aa0(esp);
    for (i = 0, e = M32(l + 4); i < n; i++, e += 0x88) if (!M8(e + 0x13) && !M8(e + 0x18) && M8(e + 0x19) == 1) M8(e + 0x11) = 0;
    return r;
}

/* ---- Tails behind Sonic. The demo has him nearly whole: he does what Sonic did 17 frames ago, flies back when left behind, dies alone, and the
   objects go through the list of players; but the two levels only move and draw the first one, and the menu skips the choice (0x597850 = 0).
   0x59786c: the second character, 0xff for none. +0x7d3e of his: 0 to be placed, 1 waiting to fly in, 2 flying in, 3 following, 4 lost. */
#define P1 G(0x597cc0u)
#define P2 (P1 + PLAYER2)
#define TWO (M8(G(0x59786cu)) == 1 && M8(G(0x597cafu)) > 1)
#define FOLLOW 0x7d3eu
#ifdef CHECK
static void kill_test(u32 esp) {                /* KILL=frame: Tails dies there; the log says if the level goes on */
    static int at = -1; int f = hz_frame(); if (at < 0) at = getenv("KILL") ? atoi(getenv("KILL")) : 0; if (!at || f < at || f > at + 400) return;
    if (f == at) { u32 e = esp - 256; M32(e + 4) = P2; host_log("KILL frame %d: %u\n", f, (u32)f_466aa0(e)); }
    if ((f - at) % 50 == 0) host_log("KILL +%d stop %u Sonic %.0f %.0f Tails %.0f %.0f state %u follow %u\n", f - at, M8(G(0x597869u)), MF(P1 + 0xc), MF(P1 + 0x10), MF(P2 + 0xc), MF(P2 + 0x10), M16(P2 + 0x7c90), M16(P2 + FOLLOW));
}
#else
#define kill_test(esp)
#endif
u64 f_4683f0(u32 esp) { u32 p = A(0); u64 r = o_4683f0(esp); if (p == P2) M16(p + FOLLOW) = 0; return r; }      /* a level begins */
u64 f_469700(u32 esp) {
    static float lx, ly; u32 p = A(0), m = A(1), e = esp - 64, pad = G(0x5afa00u), keys, k, any = 0; u64 r = frame(esp); float x, y; u8 own[0x74];
    if (p != P1 || !TWO) return r;
    kill_test(esp); x = MF(P1 + 0xc); y = MF(P1 + 0x10);
    if (M16(P2 + FOLLOW) == 0) {               /* beside Sonic, feet on the same ground */
        MF(P2 + 0xc) = x - 20; MF(P2 + 0x10) = y + (float)((s32)M16(P1 + 0x7c30) - (s32)M16(P2 + 0x7c30)); M8(P2 + 0x7c8e) = M8(P1 + 0x7c8e);
        M8(P2 + 8) = M8(P1 + 8); M8(P2 + 7) = M8(P1 + 7); M16(P2 + 0x7c92) = 0;
        M32(e + 4) = P1; f_4656a0(e); memset((void *)(uintptr_t)(P1 + 0x828), 0, 0x7400);      /* nothing to repeat yet: he jumped at once */
    } else if (fabsf(x - lx) > 2000) { MF(P2 + 0xc) += x - lx; MF(P2 + 0x10) += y - ly; }      /* from Act 1 to Act 2 without a stop */
    if (M16(P2 + FOLLOW) == 1 || M16(P2 + FOLLOW) == 2) { M8(P2 + 8) = M8(P1 + 8); M8(P2 + 7) = M8(P1 + 7); }
    lx = x; ly = y;
    /* a real button of the second pad gives him to that player for 10 s. The demo copies Sonic's whole pad over his, with its keys and its "some
       button": from the first one on, Tails was taken for someone else's, flew away at each second jump and stopped following. Only the state
       of the buttons (0x48 to 0x68) goes over here */
    keys = h_SDL_GetKeyboardState(0); for (k = 5; k < 16; k++) if (M32(pad + k * 4) && M32(pad + k * 4) < 512 && M8(keys + M32(pad + k * 4))) any = 1;
    M8(pad + 0x6a) = (u8)(any && !M8(pad + 0x6d)); memcpy(own, (void *)(uintptr_t)pad, sizeof own);
    m -= M8(P1 + 8) ? 0x40 : 0;                /* the ground of the high path; that of the low one is 0x40 bytes on */
    M32(e + 4) = P2; M32(e + 8) = m + (M8(P2 + 8) ? 0x40 : 0); M32(e + 12) = A(2); M32(e + 16) = A(3); frame(e);
    memcpy((void *)(uintptr_t)pad, own, 0x48); memcpy((void *)(uintptr_t)(pad + 0x69), own + 0x69, sizeof own - 0x69); return r;
}
/* a death: the original stops the whole level (0x597869) and gives up the pause and the controls until it begins again, as it should for Sonic.
   For Tails behind him that never ends: Sonic stood still with the clock and the music going on. Tails dies alone, the level goes on */
u64 f_466aa0(u32 esp) {
    u8 s[3] = { M8(G(0x597869u)), M8(G(0x59786au)), M8(G(0x597852u)) }; u64 r = o_466aa0(esp);
    if (A(0) == P2 && TWO) { M8(G(0x597869u)) = s[0]; M8(G(0x59786au)) = s[1]; M8(G(0x597852u)) = s[2]; }
    return r;
}
u64 f_46bca0(u32 esp) { if (A(0) == P1 && TWO) { u32 e = esp - 64; M32(e + 4) = P2; body(e); } return body(esp); }
