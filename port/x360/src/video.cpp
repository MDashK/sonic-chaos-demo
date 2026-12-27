/* Xbox 360: SDL's renderer as the game uses it, on Direct3D. The game draws a picture of 424 x 240, which stays in the GPU's own memory behind the
   screen's; when it is done it goes to a texture and from there to the screen, three times as large: 1272 x 720, every pixel a square. */
#include <xtl.h>
#include <d3d9.h>
#include <stdlib.h>
#undef min
#undef max
#include "sdl360.h"
#include "../shaders/draw_vs.h"
#include "../shaders/draw_ps.h"
void pads_read(void); void audio_events(void);

struct Tex { int w, h, mode; u8 alpha; IDirect3DTexture9 *t; IDirect3DSurface9 *rt; };
/* A picture read from a file. The start is what the game sees of an SDL_Surface: the format (it only passes it on) at 4. */
struct Surf { m32 flags, format; u8 rest[56]; int w, h, bpp, colours; u8 pal[256][4]; int keyed; u32 key; u8 *px; };
static IDirect3DDevice9 *dev; static IDirect3DSurface9 *back; static Tex *cur; static u32 colour = 0xff000000u, edram;
int g_draws, g_quads, g_made;                  /* for the log of the test build */

static void WINAPI vbl(D3DVBLANKDATA *) { g_vblanks++; }
void *SDL_CreateRenderer(void *, int, u32) {
    IDirect3D9 *d = Direct3DCreate9(D3D_SDK_VERSION); D3DPRESENT_PARAMETERS p; HRESULT r; memset(&p, 0, sizeof p);
    p.BackBufferWidth = 1280; p.BackBufferHeight = 720; p.BackBufferFormat = D3DFMT_A8R8G8B8; p.BackBufferCount = 1; p.SwapEffect = D3DSWAPEFFECT_DISCARD; p.PresentationInterval = D3DPRESENT_INTERVAL_ONE;
    if (!d || FAILED(r = d->CreateDevice(0, D3DDEVTYPE_HAL, 0, D3DCREATE_HARDWARE_VERTEXPROCESSING, &p, &dev))) { sdl_error("CreateDevice", d ? (u32)r : 0); return 0; }
    static const D3DVERTEXELEMENT9 el[] = { { 0, 0, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 }, { 0, 8, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0 },
        { 0, 12, D3DDECLTYPE_FLOAT2, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0 }, D3DDECL_END() };      /* Vtx in batch.c */
    IDirect3DVertexDeclaration9 *vd; IDirect3DVertexShader9 *vs; IDirect3DPixelShader9 *ps;
    if (FAILED(r = dev->CreateVertexDeclaration(el, &vd)) || FAILED(r = dev->CreateVertexShader((const DWORD *)g_vs, &vs)) || FAILED(r = dev->CreatePixelShader((const DWORD *)g_ps, &ps)) || FAILED(r = dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back))) { sdl_error("shaders", (u32)r); return 0; }
    dev->SetVertexDeclaration(vd); dev->SetVertexShader(vs); dev->SetPixelShader(ps);
    dev->SetRenderState(D3DRS_HALFPIXELOFFSET, TRUE); dev->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE); dev->SetRenderState(D3DRS_ZENABLE, FALSE); dev->SetRenderState(D3DRS_ZWRITEENABLE, FALSE); dev->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    dev->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT); dev->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT); dev->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
    dev->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP); dev->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    dev->SetVerticalBlankCallback(vbl);
    edram = (1280 / GPU_EDRAM_TILE_WIDTH_1X) * (720 / GPU_EDRAM_TILE_HEIGHT_1X); pads_read(); return dev;
}
void SDL_DestroyRenderer(void *) {}
int SDL_RenderSetLogicalSize(void *, int, int) { return 0; }

/* ---- textures */
static Tex *tex_new(int w, int h) { Tex *t = (Tex *)calloc(1, sizeof(Tex)); t->w = w; t->h = h; t->alpha = 255; return t; }
void *SDL_CreateTexture(void *, u32, int, int w, int h) { return tex_new(w, h); }      /* only to draw into: the rest when it is first used (the game makes ten and uses one) */
void SDL_DestroyTexture(void *p) {
    Tex *t = (Tex *)p; if (!t) return; if (cur == t) SDL_SetRenderTarget(0, 0);
    dev->SetTexture(0, 0); if (t->t) { t->t->BlockUntilNotBusy(); t->t->Release(); } if (t->rt) t->rt->Release(); free(t);
}
int SDL_QueryTexture(void *p, u32 *, int *, int *w, int *h) { Tex *t = (Tex *)p; if (w) *w = t->w; if (h) *h = t->h; return 0; }
int SDL_SetTextureBlendMode(void *t, int m) { ((Tex *)t)->mode = m; return 0; }
int SDL_GetTextureBlendMode(void *t, int *m) { *m = ((Tex *)t)->mode; return 0; }
int SDL_SetTextureAlphaMod(void *t, u8 a) { ((Tex *)t)->alpha = a; return 0; }
int SDL_GetTextureAlphaMod(void *t, u8 *a) { *a = ((Tex *)t)->alpha; return 0; }

int IMG_Init(int) { return 2; }
void IMG_Quit(void) {}
void *IMG_Load(const char *name) {
    u32 n, i, k; u8 *f = (u8 *)os_load(name, &n); int trans; Surf *s; if (!f) return 0;
    s = (Surf *)calloc(1, sizeof(Surf)); memset(s->pal, 255, sizeof s->pal); s->px = png_read(f, n, &s->w, &s->h, &s->bpp, s->pal, &s->colours, &trans); free(f);
    if (!s->px) { free(s); sdl_error("not a PNG for this reader", 0); return 0; }
    s->format = (u32)(uintptr_t)s;
    if (s->bpp == 1 && trans) {                /* one colour transparent and the others not at all: it keeps its palette; else alpha for every pixel */
        for (i = k = 0; i < (u32)trans && k < 2; i++) if (s->pal[i][3] == 0) k++; else if (s->pal[i][3] != 255) k = 2;
        if (k == 2) {
            u8 *q = (u8 *)malloc((u32)(s->w * s->h) * 4); for (i = 0; i < (u32)(s->w * s->h); i++) memcpy(q + i * 4, s->pal[s->px[i]], 4); free(s->px); s->px = q; s->bpp = 4;
        }
    }
    return s;
}
u32 SDL_MapRGB(const void *p, u8 r, u8 g, u8 b) {
    const Surf *s = (const Surf *)p; u32 best = 0xffffffffu, at = 0; if (s->bpp != 1) return (u32)r | (u32)g << 8 | (u32)b << 16;
    for (int i = 0; i < s->colours; i++) { int x = s->pal[i][0] - r, y = s->pal[i][1] - g, z = s->pal[i][2] - b, a = s->pal[i][3] - 255; u32 d = (u32)(x * x + y * y + z * z + a * a); if (d < best) { best = d; at = (u32)i; } } return at;
}
int SDL_SetColorKey(void *p, int on, u32 k) {  /* in a palette one more colour becomes transparent, the ones before stay so */
    Surf *s = (Surf *)p; if (s->bpp == 1) { if (k >= (u32)s->colours) return -1; if (on) s->pal[k][3] = 0; } s->keyed = on; s->key = k & 0xffffff; return 0;
}
void SDL_FreeSurface(void *p) { free(((Surf *)p)->px); free(p); }
void *SDL_CreateTextureFromSurface(void *, void *p) {
    Surf *s = (Surf *)p; Tex *t = tex_new(s->w, s->h); D3DLOCKED_RECT r; HRESULT e; const u8 *q = s->px; int x, y, k; u32 pal[256], *row;
    if (FAILED(e = dev->CreateTexture((UINT)s->w, (UINT)s->h, 1, 0, D3DFMT_LIN_A8R8G8B8, 0, &t->t, 0)) || FAILED(e = t->t->LockRect(0, &r, 0, 0))) { sdl_error("CreateTexture", (u32)e); if (t->t) t->t->Release(); free(t); return 0; }
    g_made++; for (x = k = 0; x < s->colours; x++) k |= s->pal[x][3] == 0; t->mode = s->bpp == 4 || s->keyed || k; row = (u32 *)malloc((u32)s->w * 4);
    for (x = 0; x < 256; x++) pal[x] = (u32)s->pal[x][3] << 24 | (u32)s->pal[x][0] << 16 | (u32)s->pal[x][1] << 8 | s->pal[x][2];
    for (y = 0; y < s->h; y++) {
        if (s->bpp == 1) for (x = 0; x < s->w; x++) row[x] = pal[*q++];
        else for (x = 0; x < s->w; x++, q += s->bpp) { u32 v = (u32)q[0] | (u32)q[1] << 8 | (u32)q[2] << 16; row[x] = s->keyed && v == s->key ? 0 : (s->bpp == 4 ? (u32)q[3] : 255u) << 24 | (u32)q[0] << 16 | (u32)q[1] << 8 | q[2]; }
        memcpy((u8 *)r.pBits + y * r.Pitch, row, (u32)s->w * 4);
    }
    free(row); t->t->UnlockRect(0); return t;
}

/* ---- drawing */
static void target(IDirect3DSurface9 *s, int w, int h) {
    D3DVIEWPORT9 v = { 0, 0, (DWORD)w, (DWORD)h, 0, 1 }; float c[4] = { 2.0f / w, -2.0f / h, 0, 0 };
    dev->SetRenderTarget(0, s); dev->SetViewport(&v); dev->SetVertexShaderConstantF(0, c, 1);
}
int SDL_SetRenderTarget(void *, void *p) {
    Tex *t = (Tex *)p;
    if (cur && cur != t) { dev->SetTexture(0, 0); dev->Resolve(D3DRESOLVE_RENDERTARGET0, 0, cur->t, 0, 0, 0, 0, 0, 0, 0); }
    if (t && !t->rt) {
        D3DSURFACE_PARAMETERS q; memset(&q, 0, sizeof q); q.Base = edram; HRESULT r; edram += (u32)((t->w + GPU_EDRAM_TILE_WIDTH_1X - 1) / GPU_EDRAM_TILE_WIDTH_1X * ((t->h + GPU_EDRAM_TILE_HEIGHT_1X - 1) / GPU_EDRAM_TILE_HEIGHT_1X));
        if (FAILED(r = dev->CreateRenderTarget((UINT)t->w, (UINT)t->h, D3DFMT_A8R8G8B8, D3DMULTISAMPLE_NONE, 0, FALSE, &t->rt, &q)) || FAILED(r = dev->CreateTexture((UINT)t->w, (UINT)t->h, 1, 0, D3DFMT_A8R8G8B8, 0, &t->t, 0))) { host_log("render target %d x %d: %08x\n", t->w, t->h, (u32)r); t->rt = 0; t = 0; }
    }
    cur = t; if (t) target(t->rt, t->w, t->h); else target(back, 1280, 720); return 0;
}
static void blend(int m) {
    dev->SetRenderState(D3DRS_ALPHABLENDENABLE, m != 0); dev->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);      /* 1 over, 2 added, 4 multiplied */
    dev->SetRenderState(D3DRS_SRCBLEND, m == 4 ? D3DBLEND_ZERO : D3DBLEND_SRCALPHA); dev->SetRenderState(D3DRS_DESTBLEND, m == 4 ? D3DBLEND_SRCCOLOR : m == 2 ? D3DBLEND_ONE : D3DBLEND_INVSRCALPHA);
}
struct Vtx { float x, y; u32 c; float u, v; };
int SDL_RenderGeometry(void *, void *p, const void *v, int n, const int *, int) {      /* n / 4 sprites of four corners */
    Tex *t = (Tex *)p; const Vtx *q = (const Vtx *)v; if (!t->t) return 0; dev->SetTexture(0, t->t); blend(t->mode); g_draws++; g_quads += n / 4;
    for (; n > 0; n -= 1024, q += 1024) dev->DrawPrimitiveUP(D3DPT_QUADLIST, (UINT)((n < 1024 ? n : 1024) / 4), q, sizeof(Vtx));
    return 0;
}
int SDL_SetRenderDrawBlendMode(void *, int) { return 0; }
int SDL_SetRenderDrawColor(void *, u8 r, u8 g, u8 b, u8 a) { colour = (u32)a << 24 | (u32)r << 16 | (u32)g << 8 | b; return 0; }
int SDL_RenderClear(void *) { dev->Clear(0, 0, D3DCLEAR_TARGET, colour, 1, 0); return 0; }
int SDL_RenderCopy(void *, void *p, const SDL_Rect *, const SDL_Rect *) {      /* the whole picture to the screen */
    Tex *t = (Tex *)p; if (!t || !t->t || cur) return -1; float w = (float)(t->w * 3), h = (float)(t->h * 3), x = (1280 - w) / 2, y = (720 - h) / 2;
    Vtx v[4] = { { x, y, 0xffffffffu, 0, 0 }, { x + w, y, 0xffffffffu, 1, 0 }, { x + w, y + h, 0xffffffffu, 1, 1 }, { x, y + h, 0xffffffffu, 0, 1 } };
    dev->Clear(0, 0, D3DCLEAR_TARGET, 0xff000000u, 1, 0); dev->SetTexture(0, t->t); blend(0); dev->DrawPrimitiveUP(D3DPT_QUADLIST, 1, v, sizeof(Vtx)); return 0;
}
void SDL_RenderPresent(void *) { dev->SetTexture(0, 0); dev->Present(0, 0, 0, 0); pads_read(); audio_events(); }

/* tests: the picture the game drew, out of a texture whose pixels are in blocks of 32 x 32 */
static u32 tiled(u32 x, u32 y, u32 w) {
    u32 aw = (w + 31) & ~31u, macro = ((x >> 5) + (y >> 5) * (aw >> 5)) << 9, micro = ((x & 7) + ((y & 6) << 2)) << 2, o = macro + ((micro & ~15u) << 1) + (micro & 15) + ((y & 8) << 5) + ((y & 1) << 4);
    return (((o & ~511u) << 3) + ((o & 448) << 2) + (o & 63) + ((y & 16) << 7) + (((((y & 8) >> 2) + (x >> 3)) & 3) << 6)) >> 2;
}
int SDL_RenderReadPixels(void *, const SDL_Rect *, u32, void *out, int) {
    D3DLOCKED_RECT r; Tex *t = cur; if (!t) return -1; SDL_SetRenderTarget(0, 0); dev->BlockUntilIdle(); if (FAILED(t->t->LockRect(0, &r, 0, D3DLOCK_READONLY))) return -1;
    for (int y = 0; y < t->h; y++) for (int x = 0; x < t->w; x++) ((u32 *)out)[y * t->w + x] = __builtin_bswap32(((const u32 *)r.pBits)[tiled((u32)x, (u32)y, (u32)t->w)]);      /* the file is as on the PC */
    t->t->UnlockRect(0); return 0;
}
