/* Xbox 360: SDL_mixer as the game uses it. A thread of its own mixes the sounds and the music (Ogg Vorbis, from memory) and keeps four buffers of
   512 frames ahead on an XAudio2 voice: 46 ms. The end of a music is told to the game between two frames, not from that thread. */
#include <xtl.h>
#include <xaudio2.h>
#include <stdlib.h>
#undef min
#undef max
#include "sdl360.h"
#define OV_EXCLUDE_STATIC_CALLBACKS
#include <vorbis/vorbisfile.h>
#define RATE 44100
#define FRAMES 512
#define BUFS 4
#define CHANS 64

struct RW { u8 *p; u32 n; int own; };
void *SDL_RWFromFile(const char *n, const char *) { RW *r = (RW *)calloc(1, sizeof(RW)); r->p = (u8 *)os_load(n, &r->n); r->own = 1; if (!r->p) { free(r); return 0; } return r; }
void *SDL_RWFromConstMem(const void *p, int n) { RW *r = (RW *)calloc(1, sizeof(RW)); r->p = (u8 *)p; r->n = (u32)n; return r; }
static void rw_close(RW *r) { if (r->own) free(r->p); free(r); }

struct Chunk { s16 *pcm; u32 n; };             /* n frames, stereo */
struct Channel { Chunk *c; u32 at; int loops, paused; };
struct Music { OggVorbis_File vf; const u8 *p; u32 n, at; };
static Channel ch[CHANS]; static int nch = 8, reserved; static CRITICAL_SECTION cs, ms;      /* the channels; the music */
static Music *mus; static int mus_loops, mus_paused, mus_vol = 128; static volatile int mus_ended; static void (*hook)(void);

/* ---- sounds */
static u32 le(const u8 *p, int n) { u32 v = 0; while (n--) v = v << 8 | p[n]; return v; }
void *Mix_LoadWAV_RW(void *h, int) {
    RW *r = (RW *)h; const u8 *p, *e, *d = 0; u32 dn = 0, rate = 0, k, i, n; int c = 0, bits = 0; if (!r) return 0; p = r->p + 12; e = r->p + r->n; Chunk *o = 0;
    while (p + 8 <= e) { u32 l = le(p + 4, 4); if (l > (u32)(e - p - 8)) l = (u32)(e - p - 8); if (!memcmp(p, "fmt ", 4)) { c = (int)le(p + 10, 2); rate = le(p + 12, 4); bits = (int)le(p + 22, 2); } else if (!memcmp(p, "data", 4)) { d = p + 8; dn = l; } p += 8 + l + (l & 1); }
    if (d && (c == 1 || c == 2) && (bits == 8 || bits == 16) && rate) {
        k = dn / (u32)(c * bits / 8); n = (u32)((u64)k * RATE / rate); o = (Chunk *)calloc(1, sizeof(Chunk)); o->n = n; o->pcm = (s16 *)malloc(n * 4 + 4);
        for (i = 0; i < n; i++) for (int s = 0; s < 2; s++) {
            u64 at = (u64)i * rate * 256 / RATE; u32 a = (u32)(at >> 8), b = a + 1 < k ? a + 1 : a; int f = (int)(at & 255), x, y;
            #define PCM(j) (bits == 16 ? (int)(s16)le(d + ((j) * c + (s & (c - 1))) * 2, 2) : ((int)d[(j) * c + (s & (c - 1))] - 128) * 256)
            x = PCM(a); y = PCM(b); o->pcm[i * 2 + s] = (s16)(x + (y - x) * f / 256);
        }
    } else sdl_error("WAV of an unknown kind", (u32)bits);
    rw_close(r); return o;
}
int Mix_AllocateChannels(int n) { if (n > CHANS) { host_log("%d channels wanted\n", n); n = CHANS; } if (n >= 0) nch = n; return nch; }
int Mix_ReserveChannels(int n) { reserved = n > nch ? nch : n; return reserved; }
int Mix_PlayChannelTimed(int i, void *c, int loops, int) {
    if (!c) return -1; EnterCriticalSection(&cs);
    if (i < 0) { for (i = reserved; i < nch && ch[i].c; i++) {} if (i >= nch) i = -1; } else if (i >= nch) i = -1;
    if (i >= 0) { ch[i].c = (Chunk *)c; ch[i].at = 0; ch[i].loops = loops; ch[i].paused = 0; } LeaveCriticalSection(&cs); return i;
}
int Mix_HaltChannel(int i) { EnterCriticalSection(&cs); for (int k = 0; k < CHANS; k++) if (i < 0 || k == i) ch[k].c = 0; LeaveCriticalSection(&cs); return 0; }
void Mix_Pause(int i) { for (int k = 0; k < CHANS; k++) if (i < 0 || k == i) ch[k].paused = 1; }
void Mix_Resume(int i) { for (int k = 0; k < CHANS; k++) if (i < 0 || k == i) ch[k].paused = 0; }
void Mix_FreeChunk(void *p) { Chunk *c = (Chunk *)p; EnterCriticalSection(&cs); for (int k = 0; k < CHANS; k++) if (ch[k].c == c) ch[k].c = 0; LeaveCriticalSection(&cs); free(c->pcm); free(c); }

/* ---- music */
static size_t m_read(void *o, size_t s, size_t n, void *u) { Music *m = (Music *)u; size_t k = s * n; if (k > m->n - m->at) k = m->n - m->at; memcpy(o, m->p + m->at, k); m->at += (u32)k; return s ? k / s : 0; }
static int m_seek(void *u, ogg_int64_t o, int w) { Music *m = (Music *)u; ogg_int64_t a = o + (w == 1 ? m->at : w == 2 ? m->n : 0); if (a < 0 || a > (ogg_int64_t)m->n) return -1; m->at = (u32)a; return 0; }
static long m_tell(void *u) { return (long)((Music *)u)->at; }
void *Mix_LoadMUS_RW(void *h, int) {
    RW *r = (RW *)h; Music *m = (Music *)calloc(1, sizeof(Music)); ov_callbacks c; int e; m->p = r->p; m->n = r->n; c.read_func = m_read; c.seek_func = m_seek; c.close_func = 0; c.tell_func = m_tell; rw_close(r);
    if ((e = ov_open_callbacks(m, &m->vf, 0, 0, c))) { sdl_error("Ogg Vorbis", (u32)e); free(m); return 0; } return m;
}
void *Mix_LoadMUS(const char *) { sdl_error("no such music", 0); return 0; }      /* host.c reads it itself */
void audio_events(void) { if (mus_ended) { mus_ended = 0; if (hook) hook(); } }
int Mix_PlayMusic(void *p, int loops) { audio_events(); EnterCriticalSection(&ms); mus = (Music *)p; ov_pcm_seek(&mus->vf, 0); mus_loops = loops ? loops : 1; mus_paused = 0; LeaveCriticalSection(&ms); return 0; }
int Mix_HaltMusic(void) { int was; audio_events(); EnterCriticalSection(&ms); was = mus != 0; mus = 0; LeaveCriticalSection(&ms); if (was && hook) hook(); return 0; }
void Mix_FreeMusic(void *p) { Music *m = (Music *)p; EnterCriticalSection(&ms); if (mus == m) mus = 0; LeaveCriticalSection(&ms); ov_clear(&m->vf); free(m); }
void Mix_HookMusicFinished(void (*f)(void)) { hook = f; }
int Mix_VolumeMusic(int v) { int o = mus_vol; if (v >= 0) mus_vol = v > 128 ? 128 : v; return o; }
void Mix_PauseMusic(void) { mus_paused = 1; }
void Mix_ResumeMusic(void) { mus_paused = 0; }
int Mix_SetMusicPosition(double s) { int r = -1; EnterCriticalSection(&ms); if (mus) r = ov_time_seek(&mus->vf, s) ? -1 : 0; LeaveCriticalSection(&ms); return r; }

/* ---- the mixer */
static s32 clip(s32 v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : v; }
static void mix(s16 *out) {
    static s32 a[FRAMES * 2]; int i, k, got = 0; memset(a, 0, sizeof a);
    EnterCriticalSection(&ms);
    if (mus && !mus_paused) {
        float **f; int bit, dry = 0, stereo = ov_info(&mus->vf, -1)->channels > 1; float g = mus_vol * (32767.0f / 128);
        while (got < FRAMES) {
            long n = ov_read_float(&mus->vf, &f, FRAMES - got, &bit); if (n == OV_HOLE) continue;
            if (n <= 0) { if (++dry < 2 && (mus_loops < 0 || --mus_loops > 0)) { ov_pcm_seek(&mus->vf, 0); continue; } mus = 0; mus_ended = 1; break; }
            for (i = 0, dry = 0; i < n; i++, got++) { a[got * 2] = (s32)(f[0][i] * g); a[got * 2 + 1] = (s32)(f[stereo][i] * g); }
        }
        for (i = 0; i < got * 2; i++) a[i] = clip(a[i]);
    }
    LeaveCriticalSection(&ms);
    EnterCriticalSection(&cs);
    for (k = 0; k < CHANS; k++) { Channel *c = &ch[k]; if (!c->c || c->paused) continue;
        for (i = 0; i < FRAMES; ) {
            u32 n = c->c->n - c->at; const s16 *p = c->c->pcm + c->at * 2; if (n > (u32)(FRAMES - i)) n = (u32)(FRAMES - i);
            for (u32 j = 0; j < n * 2; j++) a[i * 2 + j] += p[j]; i += (int)n; c->at += n;
            if (c->at >= c->c->n) { if (c->loops && c->c->n) { if (c->loops > 0) c->loops--; c->at = 0; } else { c->c = 0; break; } }
        } }
    LeaveCriticalSection(&cs);
    for (i = 0; i < FRAMES * 2; i++) out[i] = (s16)clip(a[i]);
}

/* ---- XAudio2 */
struct Voice : IXAudio2VoiceCallback {
    HANDLE ev;
    STDMETHOD_(void, OnVoiceProcessingPassStart)(UINT32) {} STDMETHOD_(void, OnVoiceProcessingPassEnd)() {} STDMETHOD_(void, OnStreamEnd)() {} STDMETHOD_(void, OnBufferStart)(void *) {}
    STDMETHOD_(void, OnBufferEnd)(void *) { SetEvent(ev); } STDMETHOD_(void, OnLoopEnd)(void *) {} STDMETHOD_(void, OnVoiceError)(void *, HRESULT) {}
};
static Voice vc; static IXAudio2 *xa; static IXAudio2MasteringVoice *mv; static IXAudio2SourceVoice *sv; static s16 *buf[BUFS];
#ifdef BENCH                                   /* what goes to the speakers, from the start: user\audio.raw, if there is one already (RAW=1 with run.py) */
static void record(const s16 *p) { static u8 *r; static u32 n; static int on = os_exists(USER_ROOT "audio.raw"); enum { MAX = 60 * RATE * 4 }; if (!on || n >= MAX) return; if (!r) r = (u8 *)malloc(MAX + FRAMES * 4); memcpy(r + n, p, FRAMES * 4); n += FRAMES * 4; if (n >= MAX || n / 4 / FRAMES % 860 == 0) os_save(USER_ROOT "audio.raw", r, n); }
#else
#define record(p)
#endif
static u32 __stdcall feed(void *) {
    int at = 0; XAUDIO2_VOICE_STATE st; XAUDIO2_BUFFER b;
    for (;;) {
        for (sv->GetState(&st); st.BuffersQueued < BUFS; st.BuffersQueued++) {
            mix(buf[at]); record(buf[at]); memset(&b, 0, sizeof b); b.AudioBytes = FRAMES * 4; b.pAudioData = (const BYTE *)buf[at]; sv->SubmitSourceBuffer(&b); at = (at + 1) % BUFS;
        }
        WaitForSingleObject(vc.ev, 20);
    }
    return 0;
}
int Mix_OpenAudio(int, u16, int, int) {        /* the game asks for what it gets: 44100 Hz, stereo */
    WAVEFORMATEX f; HRESULT r; static int once; if (once) return 0; once = 1; InitializeCriticalSection(&cs); InitializeCriticalSection(&ms); memset(&f, 0, sizeof f);
    f.wFormatTag = WAVE_FORMAT_PCM; f.nChannels = 2; f.nSamplesPerSec = RATE; f.wBitsPerSample = 16; f.nBlockAlign = 4; f.nAvgBytesPerSec = RATE * 4; vc.ev = CreateEvent(0, FALSE, FALSE, 0);
    if (FAILED(r = XAudio2Create(&xa, 0, XboxThread5)) || FAILED(r = xa->CreateMasteringVoice(&mv)) || FAILED(r = xa->CreateSourceVoice(&sv, &f, 0, XAUDIO2_DEFAULT_FREQ_RATIO, &vc))) { sdl_error("XAudio2", (u32)r); return -1; }
    for (int i = 0; i < BUFS; i++) buf[i] = (s16 *)calloc(1, FRAMES * 4);
    sv->Start(0); os_worker(feed, 0, 256 * 1024, 3, THREAD_PRIORITY_HIGHEST); return 0;
}
void Mix_Quit(void) {}
