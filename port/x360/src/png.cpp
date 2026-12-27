/* PNG pictures, 8 bits a channel and not interlaced: all the ones of the game. Read as SDL_image does, because the colour that the game asks to
   be transparent depends on it: a picture with a palette stays with one, and the others keep red in the low byte of a pixel. */
#include "sdl360.h"
#include <stdlib.h>
#include <string.h>

namespace {
struct Bits { const u8 *p, *e; u32 b; int n; int bad; };
inline void need(Bits &s, int k) { while (s.n < k) { s.b |= (u32)(s.p < s.e ? *s.p : 0) << s.n; if (s.p++ > s.e + 8) s.bad = 1; s.n += 8; } }
inline u32 take(Bits &s, int k) { u32 v; if (!k) return 0; need(s, k); v = s.b & ((1u << k) - 1); s.b >>= k; s.n -= k; return v; }
/* codes of up to 9 bits from a table, the longer ones bit by bit */
struct Huff { u16 fast[512], count[16], sym[288]; };
void make(Huff &h, const u8 *len, int n) {
    u16 at[16], code[16]; int i, k; memset(&h, 0, sizeof h);
    for (i = 0; i < n; i++) h.count[len[i]]++;
    h.count[0] = 0; at[1] = 0; code[1] = 0; for (i = 1; i < 15; i++) { at[i + 1] = at[i] + h.count[i]; code[i + 1] = (u16)((code[i] + h.count[i]) << 1); }
    for (i = 0; i < n; i++) if ((k = len[i])) {
        u32 c = code[k]++, r = 0; int j; h.sym[at[k]++] = (u16)i; if (k > 9) continue;
        for (j = 0; j < k; j++) r |= (c >> j & 1) << (k - 1 - j);
        for (; r < 512; r += 1u << k) h.fast[r] = (u16)(i << 4 | k);
    }
}
inline int sym(Bits &s, const Huff &h) {
    need(s, 15); u32 f = h.fast[s.b & 511]; if (f) { s.b >>= f & 15; s.n -= f & 15; return (int)(f >> 4); }
    int code = 0, first = 0, index = 0;
    for (int k = 1; k < 16; k++) { code |= (int)(s.b >> (k - 1) & 1); int c = h.count[k]; if (code - c < first) { s.b >>= k; s.n -= k; return h.sym[index + code - first]; } index += c; first = (first + c) << 1; code <<= 1; }
    s.bad = 1; return 256;
}
int inflate(const u8 *in, u32 n, u8 *out, u32 room) {
    static const u16 lb[] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 }, db[] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
    static const u8 lx[] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 }, dx[] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };
    static const u8 order[] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
    static Huff L, D; u8 len[320]; u32 o = 0; int last, type, i, k; Bits s = { in + 2, in + n, 0, 0, 0 };
    do {
        last = (int)take(s, 1); type = (int)take(s, 2);
        if (type == 0) {
            take(s, s.n & 7); u32 c = take(s, 16); take(s, 16); while (c && s.n >= 8 && o < room) { out[o++] = (u8)take(s, 8); c--; }
            if (c > room - o || c > (u32)(s.e - s.p)) return 0; memcpy(out + o, s.p, c); s.p += c; o += c; continue;
        }
        if (type == 1) { for (i = 0; i < 288; i++) len[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8; make(L, len, 288); memset(len, 5, 30); make(D, len, 30); }
        else if (type == 2) {
            int nl = (int)take(s, 5) + 257, nd = (int)take(s, 5) + 1, nc = (int)take(s, 4) + 4; u8 c[19]; memset(c, 0, sizeof c); for (i = 0; i < nc; i++) c[order[i]] = (u8)take(s, 3);
            make(L, c, 19);
            for (i = 0; i < nl + nd && !s.bad; ) { k = sym(s, L); if (k < 16) len[i++] = (u8)k; else { u8 v = 0; int r; if (k == 16) { if (!i) return 0; v = len[i - 1]; r = 3 + (int)take(s, 2); } else if (k == 17) r = 3 + (int)take(s, 3); else r = 11 + (int)take(s, 7); if (i + r > nl + nd) return 0; while (r--) len[i++] = v; } }
            make(D, len + nl, nd); { u8 t[288]; memcpy(t, len, (size_t)nl); make(L, t, nl); }
        } else return 0;
        while (!s.bad) {
            k = sym(s, L); if (k < 256) { if (o >= room) return 0; out[o++] = (u8)k; continue; } if (k == 256) break; if ((k -= 257) > 28) return 0;
            u32 c = lb[k] + take(s, lx[k]); k = sym(s, D); if (k > 29) return 0; u32 d = db[k] + take(s, dx[k]); if (d > o || o + c > room) return 0; for (; c; c--, o++) out[o] = out[o - d];
        }
    } while (!last && !s.bad);
    return !s.bad && o == room;
}
inline u32 be(const u8 *p) { return (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3]; }
inline u8 paeth(int a, int b, int c) { int p = a + b - c, x = abs(p - a), y = abs(p - b), z = abs(p - c); return (u8)(x <= y && x <= z ? a : y <= z ? b : c); }
}

/* w x h pixels: *bpp 1, a number of the palette (pal, RGB and alpha); 3 or 4: bytes R G B (A). 0 when it is no such picture */
u8 *png_read(const u8 *f, u32 n, int *w, int *h, int *bpp, u8 pal[256][4], int *colours, int *trans) {
    u32 i, z = 0, row, y; u8 *idat, *raw = 0, *o; int type = -1; *colours = 0; *trans = 0;
    if (n < 57 || memcmp(f, "\211PNG\r\n\032\n", 8) || !(idat = (u8 *)malloc(n))) return 0;
    for (i = 8; i + 12 <= n; ) {
        u32 l = be(f + i), t = be(f + i + 4), k; const u8 *d = f + i + 8; if (l > n - i - 12) break;
        if (t == 0x49484452) { *w = (int)be(d); *h = (int)be(d + 4); type = d[8] == 8 && !d[12] ? d[9] : -1; }                 /* IHDR */
        else if (t == 0x504c5445) for (*colours = (int)l / 3, k = 0; k < l / 3 && k < 256; k++) { memcpy(pal[k], d + k * 3, 3); pal[k][3] = 255; }      /* PLTE */
        else if (t == 0x74524e53) { *trans = (int)l; if (type == 3) for (k = 0; k < l && k < 256; k++) pal[k][3] = d[k]; }      /* tRNS */
        else if (t == 0x49444154) { memcpy(idat + z, d, l); z += l; }                                                       /* IDAT */
        i += l + 12;
    }
    *bpp = type == 3 ? 1 : type == 2 ? 3 : type == 6 ? 4 : 0; row = (u32)(*w * *bpp);
    if (*bpp && *w > 0 && *h > 0 && (raw = (u8 *)malloc((row + 1) * (u32)*h)) && !inflate(idat, z, raw, (row + 1) * (u32)*h)) { free(raw); raw = 0; }
    free(idat); if (!raw) return 0;
    for (y = 0, o = raw; y < (u32)*h; y++, o += row) {                 /* the filters, in place: a row moves back by one byte for every one before it */
        const u8 *s = raw + y * (row + 1), *up = o - row; int k = *bpp; u32 x; u8 fl = *s++;
        switch (y || fl == 1 || fl == 3 ? fl : fl == 4 ? 1 : 0) {      /* above the first row there are zeros */
        case 0: memmove(o, s, row); break;
        case 1: for (x = 0; x < row; x++) o[x] = (u8)(s[x] + (x >= (u32)k ? o[x - k] : 0)); break;
        case 2: for (x = 0; x < row; x++) o[x] = (u8)(s[x] + up[x]); break;
        case 3: for (x = 0; x < row; x++) o[x] = (u8)(s[x] + (((x >= (u32)k ? o[x - k] : 0) + (y ? up[x] : 0)) >> 1)); break;
        case 4: for (x = 0; x < row; x++) o[x] = (u8)(s[x] + (x >= (u32)k ? paeth(o[x - k], up[x], up[x - k]) : up[x])); break;
        default: free(raw); return 0;
        }
    }
    return raw;
}
