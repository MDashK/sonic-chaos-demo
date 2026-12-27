/* Test bench shared by the port (PC build) and the SDL2.dll proxy put under the original exe. */
#pragma once
#include <stdint.h>
extern int hz_on;                              /* SC_OUT is set */
void hz_init(void);
const uint8_t *hz_keys(void);
uint64_t hz_counter(void);                     /* 1 MHz clock that lets every frame through at once */
void hz_present(void *renderer, const uint8_t *data /* the exe's .data */);
void hz_begin(void);                           /* the frame starts, after the wait for 60 Hz */
void hz_exit(void);                            /* host.c */
extern int hz_real; int hz_frame(void);
int hz_draws(void);                           /* true on the frame given by SC_DRAWS */
int hz_batch(void);
void hz_hold(void);                            /* Vita */
