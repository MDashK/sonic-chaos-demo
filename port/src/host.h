#pragma once
void host_log(const char *fmt, ...);
void host_fatal(void);
extern int host_tw;                            /* width of the render target */
#ifdef __PSP__
typedef float Angle;                           /* no doubles in its FPU, and the game's angles are floats */
#else
typedef double Angle;
#endif
void host_draw(unsigned tex, int *s, int *d, Angle a, int *c, unsigned flip);
int host_dead(unsigned tex);                   /* freed already */
void R_callback(unsigned va);
