/* Sprites are kept until the target changes and leave grouped by texture. The game draws its backgrounds line by line,
   two textures in turn: some 800 draw calls a frame that become a handful.
   A sprite joins an earlier group only if it touches nothing drawn since then, so the picture is the same. The PC build
   groups too, but draws one by one: that is what the bench compares with the original. */
#include <math.h>
#include <stdlib.h>
#include "sdlmin.h"
#include "batch.h"
#define MAXQ 6144
#define MAXB 256
#ifdef _XBOX
#define ALPHA 0                                /* the byte of a colour that is its alpha */
#else
#define ALPHA 3
#endif
typedef struct { SDL_Rect s, d; SDL_Point c; double a; int f, next; uint8_t alpha; } Quad;
typedef struct { void *t; int mode, first, last, n, x0, y0, x1, y1; } Batch;
static Quad q[MAXQ]; static Batch b[MAXB]; static int nq, nb;
int batch_draws, batch_calls;
static void *lt; static int lw, lh, lmode; static uint8_t lalpha;      /* the last texture: asked once */
void batch_look(void) { lt = 0; }

void batch_flush(void *r) {
    int i, k, now; lt = 0;
    for (i = 0; i < nb; i++) {
        SDL_GetTextureBlendMode(b[i].t, &now); if (now != b[i].mode) SDL_SetTextureBlendMode(b[i].t, b[i].mode);
#if defined(__vita__) || defined(_XBOX)
        typedef struct { float x, y; uint8_t c[4]; float u, v; } Vtx;
        static Vtx v[MAXQ * 4]; static int ix[MAXQ * 6], ready; Vtx *p = v; int w, h, j; float iw, ih;
        if (!ready) for (ready = 1, j = 0; j < MAXQ; j++) { int *o = ix + j * 6; o[0] = j * 4; o[1] = j * 4 + 1; o[2] = j * 4 + 2; o[3] = j * 4; o[4] = j * 4 + 2; o[5] = j * 4 + 3; }
        SDL_QueryTexture(b[i].t, 0, 0, &w, &h); iw = 1.0f / w; ih = 1.0f / h;
        for (k = b[i].first; k >= 0; k = q[k].next, p += 4) {
            Quad *z = &q[k]; float u0 = z->s.x * iw, v0 = z->s.y * ih, u1 = (z->s.x + z->s.w) * iw, v1 = (z->s.y + z->s.h) * ih, t;
            float x0 = z->d.x, y0 = z->d.y, x1 = x0 + z->d.w, y1 = y0 + z->d.h;
            if (z->f & 1) { t = u0; u0 = u1; u1 = t; }
            if (z->f & 2) { t = v0; v0 = v1; v1 = t; }
            p[0].x = x0; p[0].y = y0; p[1].x = x1; p[1].y = y0; p[2].x = x1; p[2].y = y1; p[3].x = x0; p[3].y = y1;
            p[0].u = p[3].u = u0; p[1].u = p[2].u = u1; p[0].v = p[1].v = v0; p[2].v = p[3].v = v1;
            for (j = 0; j < 4; j++) { p[j].c[0] = p[j].c[1] = p[j].c[2] = p[j].c[3] = 255; p[j].c[ALPHA] = z->alpha; }
            if (z->a != 0) {
                float g = (float)(z->a * 3.14159265358979 / 180), s = sinf(g), c = cosf(g), cx = x0 + z->c.x, cy = y0 + z->c.y;
                for (j = 0; j < 4; j++) { float dx = p[j].x - cx, dy = p[j].y - cy; p[j].x = c * dx - s * dy + cx; p[j].y = s * dx + c * dy + cy; }
            }
        }
        SDL_RenderGeometry(r, b[i].t, v, b[i].n * 4, ix, b[i].n * 6);
#else
        uint8_t was; SDL_GetTextureAlphaMod(b[i].t, &was);
        for (k = b[i].first; k >= 0; k = q[k].next) { SDL_SetTextureAlphaMod(b[i].t, q[k].alpha); SDL_RenderCopyEx(r, b[i].t, &q[k].s, &q[k].d, q[k].a, &q[k].c, q[k].f); }
        SDL_SetTextureAlphaMod(b[i].t, was);
#endif
        if (now != b[i].mode) SDL_SetTextureBlendMode(b[i].t, now);
        batch_calls++;
    }
    batch_draws += nq; nq = nb = 0;
}
void batch_add(void *r, void *t, const SDL_Rect *s, const SDL_Rect *d, double a, const SDL_Point *c, int f) {
    int w, h, mode, x0 = d->x, y0 = d->y, x1 = d->x + d->w, y1 = d->y + d->h, i, k; Quad *z; Batch *g;
    if (nq == MAXQ || nb == MAXB) batch_flush(r);
    if (t != lt) { if (SDL_QueryTexture(t, 0, 0, &lw, &lh)) return; SDL_GetTextureBlendMode(t, &lmode); SDL_GetTextureAlphaMod(t, &lalpha); lt = t; }
    w = lw; h = lh; mode = lmode;
    z = &q[nq]; z->s = *s; z->d = *d; z->a = a; z->f = f; z->next = -1; z->alpha = lalpha;
    if (c) z->c = *c; else { z->c.x = d->w / 2; z->c.y = d->h / 2; }
    /* the part inside the texture, stretched over the whole destination: what SDL does */
    if (z->s.x < 0) { z->s.w += z->s.x; z->s.x = 0; }
    if (z->s.y < 0) { z->s.h += z->s.y; z->s.y = 0; }
    if (z->s.x + z->s.w > w) z->s.w = w - z->s.x;
    if (z->s.y + z->s.h > h) z->s.h = h - z->s.y;
    if (z->s.w <= 0 || z->s.h <= 0) return;
    if (a != 0) {                              /* the circle that holds it, whatever the angle */
        int dx = abs(z->c.x) + d->w, dy = abs(z->c.y) + d->h, m = dx + dy + 2; x0 = d->x + z->c.x - m; x1 = d->x + z->c.x + m; y0 = d->y + z->c.y - m; y1 = d->y + z->c.y + m;
    }
    for (i = nb - 1; i >= 0 && i >= nb - 16; i--) {
        g = &b[i];
        if (g->t == t && g->mode == mode) {
            k = nq++; q[g->last].next = k; g->last = k; g->n++;
            if (x0 < g->x0) g->x0 = x0;
            if (y0 < g->y0) g->y0 = y0;
            if (x1 > g->x1) g->x1 = x1;
            if (y1 > g->y1) g->y1 = y1;
            return;
        }
        if (x0 < g->x1 && x1 > g->x0 && y0 < g->y1 && y1 > g->y0) break;
    }
    g = &b[nb++]; g->t = t; g->mode = mode; g->first = g->last = nq++; g->n = 1; g->x0 = x0; g->y0 = y0; g->x1 = x1; g->y1 = y1;
}
