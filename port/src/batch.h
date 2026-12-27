#pragma once
#include "host.h"
#include "sdlmin.h"
void batch_add(void *r, void *t, const SDL_Rect *s, const SDL_Rect *d, Angle a, const SDL_Point *c, int f);
void batch_flush(void *r);                     /* before anything else that draws, changes target or a texture */
void batch_look(void);                         /* a texture changes mode or alpha */
extern int batch_draws, batch_calls;
