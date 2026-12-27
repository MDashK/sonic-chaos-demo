/* PSP: SDL_mixer as the game uses it. One thread mixes the sounds and the music and gives them to the console, 512 frames at a time (12 ms, two buffers).
   Another one reads the music (ATRAC3) from data.bin a piece at a time and has the Media Engine, the second processor, decode it into a ring 186 ms ahead.
   The end of a music is told to the game when its last piece is decoded, between two pictures: what it asks for then follows without a gap. */
#include <stdlib.h>
#include <malloc.h>
#include "psp.h"
#include <pspaudio.h>
#include <pspatrac3.h>
#include <psputility.h>
#define FRAMES 512
#define CHANS 64
#define LATE 69                                /* samples the decoded music is behind the original, after what sceAtrac leaves out by itself (measured) */

typedef struct { const Entry *e; } RW;
typedef struct { s16 *pcm; u32 n; int step, two; } Chunk;      /* n frames; a step of 1: 22050 Hz, 2: 44100 Hz; two: stereo */
typedef struct { Chunk *c; u32 at; int loops, paused; } Channel;
typedef struct { const Entry *e; } Music;
static Channel ch[CHANS]; static int nch = 8, reserved; static SceUID g_cs, g_ms;      /* the channels; what the game asked of the music */
#define LOCK(s) sceKernelWaitSema(s, 1, 0)
#define UNLOCK(s) sceKernelSignalSema(s, 1)

void *SDL_RWFromFile(const char *n, const char *m) { const Entry *e = pack_find(n); RW *r; (void)m; if (!e) return 0; r = (RW *)malloc(sizeof(RW)); r->e = e; return r; }
void *Mix_LoadWAV_RW(void *h, int f) {
    RW *r = (RW *)h; const Entry *e; Chunk *c; (void)f; if (!r) return 0; e = r->e; free(r); if (e->kind != P_SND) { sdl_error("not a sound", e->kind); return 0; }
    c = (Chunk *)calloc(1, sizeof(Chunk)); c->n = e->v[2]; c->two = e->v[1] == 2; c->step = e->v[0] == 22050 ? 1 : 2; c->pcm = (s16 *)memalign(64, (e->size + 63) & ~63u);
    while (!c->pcm && video_room(e->size)) c->pcm = (s16 *)memalign(64, (e->size + 63) & ~63u);
    if (!c->pcm || pack_read(e->at, c->pcm, e->size) != (int)e->size) { free(c->pcm); free(c); sdl_error("no memory for a sound", e->size); return 0; } return c;
}
int Mix_AllocateChannels(int n) { if (n > CHANS) { host_log("%d channels wanted\n", n); n = CHANS; } if (n >= 0) nch = n; return nch; }
int Mix_ReserveChannels(int n) { reserved = n > nch ? nch : n; return reserved; }
int Mix_PlayChannelTimed(int i, void *c, int loops, int t) {
    (void)t; if (!c) return -1; LOCK(g_cs);
    if (i < 0) { for (i = reserved; i < nch && ch[i].c; i++) {} if (i >= nch) i = -1; } else if (i >= nch) i = -1;
    if (i >= 0) { ch[i].c = (Chunk *)c; ch[i].at = 0; ch[i].loops = loops; ch[i].paused = 0; } UNLOCK(g_cs); return i;
}
int Mix_HaltChannel(int i) { int k; LOCK(g_cs); for (k = 0; k < CHANS; k++) if (i < 0 || k == i) ch[k].c = 0; UNLOCK(g_cs); return 0; }
void Mix_Pause(int i) { int k; for (k = 0; k < CHANS; k++) if (i < 0 || k == i) ch[k].paused = 1; }
void Mix_Resume(int i) { int k; for (k = 0; k < CHANS; k++) if (i < 0 || k == i) ch[k].paused = 0; }
void Mix_FreeChunk(void *p) { Chunk *c = (Chunk *)p; int k; LOCK(g_cs); for (k = 0; k < CHANS; k++) if (ch[k].c == c) ch[k].c = 0; UNLOCK(g_cs); free(c->pcm); free(c); }

/* ---- music: what the game wants. The thread that plays it looks every few ms, a little after the request: a position may still follow */
static struct { Music *m; int loops, seq; double at; u32 when; } want; static volatile int mus_paused, mus_vol = 128, mus_on, mus_ended; static void (*hook)(void);
void *Mix_LoadMUS(const char *n) { const Entry *e = pack_find(n); Music *m; if (!e || e->kind != P_MUS) { sdl_error("no such music", 0); return 0; } m = (Music *)malloc(sizeof(Music)); m->e = e; return m; }
void audio_events(void) { if (mus_ended) { mus_ended = 0; if (hook) hook(); } }
static void ask(Music *m, int loops, double at) { LOCK(g_ms); want.m = m; want.loops = loops; want.at = at; want.when = os_us(); want.seq++; mus_ended = 0; UNLOCK(g_ms); }
int Mix_PlayMusic(void *p, int loops) { audio_events(); ask((Music *)p, loops ? loops : 1, 0); mus_paused = 0; return 0; }
int Mix_HaltMusic(void) { int was; audio_events(); was = want.m != 0; mus_on = 0; ask(0, 0, 0); if (was && hook) hook(); return 0; }
void Mix_FreeMusic(void *p) { if (want.m == p) { mus_on = 0; ask(0, 0, 0); } free(p); }
void Mix_HookMusicFinished(void (*f)(void)) { hook = f; }
int Mix_VolumeMusic(int v) { int o = mus_vol; if (v >= 0) mus_vol = v > 128 ? 128 : v; return o; }
void Mix_PauseMusic(void) { mus_paused = 1; }
void Mix_ResumeMusic(void) { mus_paused = 0; }
int Mix_SetMusicPosition(double s) { if (!want.m) return -1; ask(want.m, want.loops, s); return 0; }

#define BUF (64 * 1024)                        /* some 4 s */
#define RING 16384                             /* s16: a power of two */
static u8 at_buf[BUF] __attribute__((aligned(64))); static s16 at_pcm[4096] __attribute__((aligned(64))), ring[RING]; static volatile u32 r_get, r_put;
static int at_id = -1, at_stream, at_loops, at_seq, at_wakes; static const Entry *at_e; static u32 at_pos, at_skip; static int at_over = 1;      /* at_pos: the next sample of the encoded music */
static void at_close(void) { if (at_id >= 0) sceAtracReleaseAtracID(at_id); at_id = -1; at_over = 1; }
static int at_seek(u32 s) {
    PspBufferInfo i; int a = 0, b = 0; at_over = 0; at_pos = s; if (!at_stream) return sceAtracResetPlayPosition(at_id, s, 0, 0) >= 0;
    if (sceAtracGetBufferInfoForReseting(at_id, s, &i) < 0) return 0;
    if (i.uiWritableByteFirstBuf) a = pack_read(at_e->at + i.uiReadPositionFirstBuf, i.pucWritePositionFirstBuf, i.uiWritableByteFirstBuf);
    if (i.uiWritableByteSecondBuf) b = pack_read(at_e->at + i.uiReadPositionSecondBuf, i.pucWritePositionSecondBuf, i.uiWritableByteSecondBuf);
    return a >= 0 && b >= 0 && sceAtracResetPlayPosition(at_id, s, (u32)a, (u32)b) >= 0;
}
static int at_open(const Entry *e, u32 from) {      /* from: sample of the music */
    u32 n = e->size < BUF ? e->size : BUF; int r; at_close(); at_e = e; at_wakes = g_wakes; at_stream = e->size > BUF;
    if (pack_read(e->at, at_buf, n) != (int)n) return 0;
    if ((at_id = sceAtracSetDataAndGetID(at_buf, n)) < 0) { host_log("music refused: %08x\n", (u32)at_id); return 0; } sceAtracSetLoopNum(at_id, 0);
    at_over = 0; at_pos = 0; at_skip = 0; r = 1; if (from + LATE >= 2048) r = at_seek(from + LATE); else at_skip = from + LATE; return r;
}
static void at_feed(void) {
    u8 *p = 0; u32 room = 0, from = 0; int k; if (at_id < 0 || !at_stream || sceAtracGetStreamDataInfo(at_id, &p, &room, &from) < 0 || !room) return;
    if (room > 16384) room = 16384; if ((k = pack_read(at_e->at + from, p, room)) > 0) sceAtracAddStreamData(at_id, (u32)k);
}
static void at_decode(void) {
    static int bad; u32 end;
    while (at_id >= 0 && !at_over && r_put - r_get <= RING - 4096) {
        int n = 0, last = 0, rest = 0, i, r = sceAtracDecodeData(at_id, (u16 *)at_pcm, &n, &last, &rest); const s16 *p = at_pcm; end = at_e->v[0] + LATE;
        if (r < 0 && r != (int)0x80630024) { if (++bad == 50) host_log("music: decoding fails, %08x\n", (u32)r); return; }      /* the card is late: silence until it comes. 0x80630024: nothing left */
        bad = 0; i = n; if (at_pos + (u32)n > end) i = end > at_pos ? (int)(end - at_pos) : 0; at_pos += (u32)n;
        if (at_skip) { int k = (int)at_skip < i ? (int)at_skip : i; at_skip -= (u32)k; p += k * 2; i -= k; }
        for (n = 0; n < i * 2; n++) ring[(r_put + (u32)n) & (RING - 1)] = p[n]; r_put += (u32)i * 2;
        if (at_pos >= end || last || r < 0) {
            if (at_loops < 0 || --at_loops > 0) { if (!at_open(at_e, 0)) at_close(); } else { at_over = 1; mus_ended = 1; }
        }
    }
}
static void music(void) {
    for (;;) {
        int go = 0, loops = 0; double at = 0; const Entry *e = 0;
        LOCK(g_ms); if (want.seq != at_seq && (!want.m || os_us() - want.when > 8000)) { at_seq = want.seq; go = 1; e = want.m ? want.m->e : 0; loops = want.loops; at = want.at; } UNLOCK(g_ms);
        if (go) {
            if (!e) { at_close(); r_get = r_put; }
            else { u32 s = (u32)(at * 44100 + 0.5); if (!at_over || !mus_on) r_get = r_put; at_loops = loops; if (s >= e->v[0]) s = 0; if (at_open(e, s)) mus_on = 1; else at_close(); }      /* after the end of the one before, right behind its last sound */
        } else if (at_id >= 0 && at_wakes != g_wakes) { u32 s = at_pos > LATE ? at_pos - LATE : 0; sceKernelDelayThread(300000); if (!at_open(at_e, s)) at_close(); }      /* back from sleep mode */
        at_feed(); at_decode(); sceKernelDelayThread(5000);
    }
}

/* ---- the mixer */
static int out_ch = -1;
static inline s16 clip(int v) { return (s16)(v > 32767 ? 32767 : v < -32768 ? -32768 : v); }
#ifdef BENCH                                   /* what goes to the speakers, for 130 s: user/audio.raw, if there is one already */
static void record(const s16 *p) { static SceUID f = -2; static u32 n; char b[512]; if (f == -2) f = os_exists(USER_ROOT "audio.raw") ? sceIoOpen(os_full(USER_ROOT "audio.raw", b), PSP_O_WRONLY | PSP_O_TRUNC, 0777) : -1; if (f < 0 || n > 130 * 44100 * 4) return; sceIoWrite(f, p, FRAMES * 4); n += FRAMES * 4; }
#else
#define record(p)
#endif
static void mix(s16 *out) {
    static int a[FRAMES * 2]; int i, k; memset(a, 0, sizeof a);
    if (mus_on && !mus_paused) { u32 g = r_get, n = r_put - g; int v = mus_vol; if (n > FRAMES * 2) n = FRAMES * 2; for (i = 0; i < (int)n; i++) a[i] = ring[(g + (u32)i) & (RING - 1)] * v >> 7; r_get = g + n; }
    LOCK(g_cs);
    for (k = 0; k < CHANS; k++) {
        Channel *c = &ch[k]; if (!c->c || c->paused) continue;
        for (i = 0; i < FRAMES; ) {            /* at counts in frames of 44100 Hz */
            const Chunk *h = c->c; u32 all = h->n * (h->step == 1 ? 2u : 1u), n = all - c->at, j; const s16 *p = h->pcm; int *o = a + i * 2; if (n > (u32)(FRAMES - i)) n = (u32)(FRAMES - i);
            if (h->step == 1) for (j = 0; j < n; j++, o += 2) { u32 q = (c->at + j) >> 1, w = q + 1 < h->n ? q + 1 : q; if (h->two) { int l = p[q * 2], r = p[q * 2 + 1]; if ((c->at + j) & 1) { l = (l + p[w * 2]) >> 1; r = (r + p[w * 2 + 1]) >> 1; } o[0] += l; o[1] += r; } else { int l = p[q]; if ((c->at + j) & 1) l = (l + p[w]) >> 1; o[0] += l; o[1] += l; } }
            else if (h->two) { p += c->at * 2; for (j = 0; j < n; j++, o += 2, p += 2) { o[0] += p[0]; o[1] += p[1]; } }
            else { p += c->at; for (j = 0; j < n; j++, o += 2, p++) { o[0] += *p; o[1] += *p; } }
            i += (int)n; c->at += n;
            if (c->at >= all) { if (c->loops && all) { if (c->loops > 0) c->loops--; c->at = 0; } else { c->c = 0; break; } }
        }
    }
    UNLOCK(g_cs); for (i = 0; i < FRAMES * 2; i++) out[i] = clip(a[i]);
}
static void feed(void) { static s16 b[2][FRAMES * 2] __attribute__((aligned(64))); int i = 0; for (;; i ^= 1) { mix(b[i]); record(b[i]); sceAudioOutputPannedBlocking(out_ch, PSP_AUDIO_VOLUME_MAX, PSP_AUDIO_VOLUME_MAX, b[i]); } }
int Mix_OpenAudio(int rate, uint16_t f, int c, int n) {      /* the game asks for what it gets: 44100 Hz, stereo */
    static int once; int a, b; (void)rate; (void)f; (void)c; (void)n; if (once) return 0; once = 1; g_cs = sceKernelCreateSema("sounds", 0, 1, 1, 0); g_ms = sceKernelCreateSema("music", 0, 1, 1, 0);
    a = sceUtilityLoadModule(PSP_MODULE_AV_AVCODEC); b = sceUtilityLoadModule(PSP_MODULE_AV_ATRAC3PLUS); if ((a < 0 && a != (int)0x80020139) || (b < 0 && b != (int)0x80020139)) host_log("no music: %08x %08x\n", (u32)a, (u32)b);      /* 139: already there */
    if ((out_ch = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, PSP_AUDIO_SAMPLE_ALIGN(FRAMES), PSP_AUDIO_FORMAT_STEREO)) < 0) { sdl_error("sceAudioChReserve", (u32)out_ch); return -1; }
    os_worker("sound", feed, 16, 0x2000); os_worker("music", music, 26, 0x4000); return 0;
}
void Mix_Quit(void) {}
