/* the game's own SDL: a flipped copy of a sprite in the software renderer, without the game */
#include <stdio.h>
#include <stdlib.h>
#include "../src/sdlmin.h"

int main(int c, char **v) {
    static unsigned px[48 * 48]; int s[4] = {0, 0, 48, 48}, d[4] = {0, 0, 48, 48}, f, i, n, up; void *w, *r, *t, *tg, *junk[200];
    for (i = 0; i < 200; i++) { junk[i] = malloc(4000 + i * 64); memset(junk[i], 0xA5, 4000 + i * 64); } for (i = 0; i < 200; i += 2) free(junk[i]);
    SDL_Init(0x20); w = SDL_CreateWindow("", 0, 0, 64, 64, 0); r = SDL_CreateRenderer(w, -1, 1 | 8); { void *q = IMG_Load(v[1]); SDL_SetColorKey(q, 1, SDL_MapRGB(((void **)q)[1], 0, 255, 0)); t = SDL_CreateTextureFromSurface(r, q); } tg = SDL_CreateTexture(r, 0x16362004, 2, 48, 48);
    for (f = 0; f < 2; f++) { SDL_SetRenderTarget(r, tg); SDL_SetRenderDrawColor(r, 0, 0, 0, 255); SDL_RenderClear(r); SDL_RenderCopyEx(r, t, s, d, -0.0, 0, f);
        SDL_RenderReadPixels(r, 0, 0x16362004, px, 48 * 4); for (n = up = i = 0; i < 48 * 48; i++) if (px[i] & 0xffffff) { if (i / 48 >= 29) n++; else up++; } printf("flip %d: %d coloured pixels above row 29, %d below\n", f, up, n); }
    return 0;
}
