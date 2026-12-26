/* PC version of the Nintendo SDK: ARAM (AR, ARQ), the audio interface (AI) and AX.
 * ARAM is a 32 MB block (the game uses the 16 MB it had) in PC memory and its transfers are copies that finish at once (the callback runs
 * before ARQPostRequest returns, which the game's callers allow: they set their busy flag first).
 * AX keeps a table of 64 voices for the game to fill in. The mixer below plays them as the GameCube's DSP
 * does: 32 kHz stereo in 5 ms frames of 160 samples, the game's AX callback before each frame (under the
 * OSDisableInterrupts lock, as an interrupt would be), DSP-ADPCM / PCM16 / PCM8 voices read from ARAM by
 * nibble, byte or word address, linear resampling, volume and left/right mix with per-sample ramps, loops,
 * and the current address written back for the game to poll.
 * The player's Music and Sfx volumes are applied here (ax_pc_set_volume), not in the game's own levels.
 * Windowed: a thread feeds waveOut. Headless: no output; each game frame mixes 34 ms (the game's own frame
 * time) so the game sees its voices move on, and -wav writes that mix to audio.wav. */
#include <stdio.h>
#include <stdlib.h>
#include <windows.h>
#include <mmsystem.h>
#include <string.h>
#include "types.h"
#include <dolphin/ax.h>
#include <dolphin/ai.h>
#include <dolphin/ar.h>
#include <dolphin/arq.h>
#include "../host/host.h"
#include "../host/lowmem.h"

#define ARAM_SIZE 0x02000000    /* the console has 16 MB; host/narrator.c keeps its words above that */
#define ARAM_USER_BASE 0x4000   /* the SDK keeps the first 16 KB for itself */
u8* g_aram;

u32 ARInit(u32* stack_index_addr, u32 num_entries) {
    if (!g_aram) g_aram = (u8*)calloc(1, ARAM_SIZE);
    return ARAM_USER_BASE;
}
u32 ARGetBaseAddress(void) { return ARAM_USER_BASE; }
void ARQInit(void) {}

void ARQPostRequest(ARQRequest* request, u32 owner, u32 type, u32 priority, uptr source, uptr dest, u32 length,
                    ARQCallback callback) {
    u32 aram_addr = (u32)(type == ARQ_TYPE_MRAM_TO_ARAM ? dest : source);
    request->owner = owner;
    request->type = type;
    request->priority = priority;
    request->source = source;
    request->destination = dest;
    request->length = length;
    request->callback = callback;
    if (aram_addr >= ARAM_SIZE || length > ARAM_SIZE - aram_addr) {
        host_log("ARQPostRequest: ARAM range 0x%X+0x%X out of bounds\n", aram_addr, length);
    } else if (type == ARQ_TYPE_MRAM_TO_ARAM) {
        memcpy(g_aram + dest, (void*)source, length);
    } else {
        memcpy((void*)dest, g_aram + source, length);
    }
    if (callback) callback((u32)(uptr)request);
}

/* ---- AI: disc audio streaming is not used by this game; the PC sound output comes in phase 5 ---- */
void AIInit(u8* stack) {}
void AISetStreamPlayState(u32 state) {}

/* ---- AX: a table of 64 voices, as the GameCube's AX ---- */
#define AX_VOICES 64
static AXVPB s_voices[AX_VOICES];
static AXUserCallback s_user_callback;

static void ax_start_output(void);
void AXInit(void) {
    memset(s_voices, 0, sizeof s_voices);
    ax_start_output();
}
void AXRegisterCallback(AXUserCallback callback) { s_user_callback = callback; }

AXVPB* AXAcquireVoice(u32 priority, AXVoiceCallback callback, u32 userContext) {
    int i;
    for (i = 0; i < AX_VOICES; i++) {
        if (!s_voices[i].priority) {
            memset(&s_voices[i], 0, sizeof s_voices[i]);
            s_voices[i].priority = priority ? priority : 1;
            s_voices[i].callback = callback;
            s_voices[i].userContext = userContext;
            s_voices[i].index = i;
            return &s_voices[i];
        }
    }
    return NULL;
}

void AXSetVoiceAddr(AXVPB* voice, AXPBADDR* addr) { voice->pb.addr = *addr; }
void AXSetVoiceAdpcm(AXVPB* voice, AXPBADPCM* adpcm) { voice->pb.adpcm = *adpcm; }
void AXSetVoiceAdpcmLoop(AXVPB* voice, AXPBADPCMLOOP* adpcmloop) { voice->pb.adpcmLoop = *adpcmloop; }
void AXSetVoiceSrc(AXVPB* voice, AXPBSRC* src) { voice->pb.src = *src; }
void AXSetVoiceSrcType(AXVPB* voice, u32 type) { voice->pb.srcSelect = (u16)type; }
void AXSetVoiceState(AXVPB* voice, u16 state) { voice->pb.state = state; }
void AXSetVoiceType(AXVPB* voice, u16 type) { voice->pb.type = type; }

/* ---- the mixer ---- */
#define AX_RATE 32000
#define AX_FRAME 160           /* samples in one 5 ms DSP frame */

BOOL OSDisableInterrupts(void);
BOOL OSRestoreInterrupts(BOOL level);

static inline u32 hl(u16 hi, u16 lo) { return ((u32)hi << 16) | lo; }

/* next source sample of a voice; *cur is the address (nibbles for ADPCM, bytes for PCM8, words for PCM16) */
static s16 voice_fetch(AXPB* pb, u32* cur, int* stop) {
    u32 a = *cur, end = hl(pb->addr.endAddressHi, pb->addr.endAddressLo);
    s32 out;
    switch (pb->addr.format) {
    case 0: { /* DSP-ADPCM: 8-byte frames, a header byte (predictor, scale) then 14 nibbles */
        u8 b = g_aram[(a >> 1) & (ARAM_SIZE - 1)];
        s32 nib = (a & 1) ? (b & 15) : (b >> 4);
        u32 ps = pb->adpcm.pred_scale;
        s32 c1 = (s16)pb->adpcm.a[(ps >> 4) & 7][0], c2 = (s16)pb->adpcm.a[(ps >> 4) & 7][1];
        if (nib >= 8) nib -= 16;
        out = ((nib << (ps & 15)) << 11) + 1024 + c1 * (s16)pb->adpcm.yn1 + c2 * (s16)pb->adpcm.yn2;
        out >>= 11;
        if (out > 32767) out = 32767;
        if (out < -32768) out = -32768;
        pb->adpcm.yn2 = pb->adpcm.yn1;
        pb->adpcm.yn1 = (u16)out;
        break;
    }
    case 10: { /* PCM16, big-endian in ARAM as on the GameCube */
        const u8* p = g_aram + ((a * 2) & (ARAM_SIZE - 2));
        out = (s16)((p[0] << 8) | p[1]);
        break;
    }
    case 0x19: out = (s8)g_aram[a & (ARAM_SIZE - 1)] << 8; break;
    default: out = 0; break;
    }
    if (a == end) {
        if (pb->addr.loopFlag) {
            a = hl(pb->addr.loopAddressHi, pb->addr.loopAddressLo);
            if (pb->addr.format == 0) {
                pb->adpcm.pred_scale = pb->adpcmLoop.loop_pred_scale;
                if (pb->type == 0) { /* a normal voice restarts its history; a stream keeps it */
                    pb->adpcm.yn1 = pb->adpcmLoop.loop_yn1;
                    pb->adpcm.yn2 = pb->adpcmLoop.loop_yn2;
                }
            }
        } else {
            *stop = 1;
            return (s16)out;
        }
    } else {
        a++;
    }
    if (pb->addr.format == 0 && (a & 15) == 0) { /* frame header */
        pb->adpcm.pred_scale = g_aram[(a >> 1) & (ARAM_SIZE - 1)];
        a += 2;
    }
    *cur = a;
    return (s16)out;
}

static void voice_mix(AXVPB* v, s32* acc, int n) {
    AXPB* pb = &v->pb;
    u32 cur = hl(pb->addr.currentAddressHi, pb->addr.currentAddressLo);
    u32 ratio = hl(pb->src.ratioHi, pb->src.ratioLo);
    u32 frac = pb->src.currentAddressFrac;
    s32 s0 = (s16)pb->src.last_samples[2], s1 = (s16)pb->src.last_samples[3];
    s32 vol = pb->ve.currentVolume, vl = pb->mix.vL, vr = pb->mix.vR, vs = pb->mix.vS;
    int ramp = (pb->mixerCtrl & 8) != 0, stop = 0, i;
    if (pb->srcSelect == 0) ratio = 0x10000;
    for (i = 0; i < n && !stop; i++) {
        s32 smp = s0 + (((s1 - s0) * (s32)(frac >> 1)) >> 15);
        s32 x = (s32)(((s64)smp * vol) >> 15);
        s32 side = (x * vs) >> 16; /* surround folded into both sides at half level */
        acc[i * 2] += ((x * vl) >> 15) + side;
        acc[i * 2 + 1] += ((x * vr) >> 15) + side;
        frac += ratio;
        while (frac >= 0x10000 && !stop) {
            frac -= 0x10000;
            s0 = s1;
            s1 = voice_fetch(pb, &cur, &stop);
        }
        vol += pb->ve.currentDelta;
        if (vol < 0) vol = 0;
        if (vol > 0xFFFF) vol = 0xFFFF;
        if (ramp) {
            vl += (s16)pb->mix.vDeltaL;
            vr += (s16)pb->mix.vDeltaR;
            vs += (s16)pb->mix.vDeltaS;
            if (vl < 0) vl = 0;
            if (vr < 0) vr = 0;
            if (vs < 0) vs = 0;
            if (vl > 0xFFFF) vl = 0xFFFF;
            if (vr > 0xFFFF) vr = 0xFFFF;
            if (vs > 0xFFFF) vs = 0xFFFF;
        }
    }
    if (stop) pb->state = 0;
    pb->addr.currentAddressHi = (u16)(cur >> 16);
    pb->addr.currentAddressLo = (u16)cur;
    pb->src.currentAddressFrac = (u16)frac;
    pb->src.last_samples[2] = (u16)s0;
    pb->src.last_samples[3] = (u16)s1;
    pb->ve.currentVolume = (u16)vol;
    pb->mix.vL = (u16)vl;
    pb->mix.vR = (u16)vr;
    pb->mix.vS = (u16)vs;
}

static int s_peak, s_active_max;

/* ---- the Music and Sfx volume options ----
 * The game multiplied its levels by the option, but its level-to-decibel step (bank.c SetChannelVolume) takes off only
 * 3 dB for each halving, so a bar at a sixth was still just 8 dB under full: loud at every setting but 0. On the PC the
 * game keeps its default levels, so its own balance and fades stay as made, and the bars turn the finished music and
 * effects down here: gain goes with the square of the bar (half is a quarter of the amplitude, -12 dB; a tenth is
 * -40 dB), 0 is silence and full is what the original started at with its bars at half (a choice, not a measurement). */
#define VOL_FULL 1.0f           /* the game's levels are at the original's default of 128 */
int dcs_pc_voice_music(const AXVPB* v);   /* bank.c */
static volatile float s_vol_want[2] = {VOL_FULL / 4, VOL_FULL / 4};   /* effects, music */
static float s_vol_now[2] = {VOL_FULL / 4, VOL_FULL / 4};
static int s_part_peak[2];

void ax_pc_set_volume(int music, int level) {
    float t = (level < 0 ? 0 : level > 255 ? 255 : level) / 255.0f;
    s_vol_want[music != 0] = VOL_FULL * t * t;
}

/* one DSP frame: the game's callback, then every running voice */
static void ax_run_frame(s16* out) {
    s32 acc[2][AX_FRAME * 2];   /* effects, music */
    float gain[2], step[2];
    int i, k, active = 0;
    BOOL lvl;
    memset(acc, 0, sizeof acc);
    lvl = OSDisableInterrupts();
    if (s_user_callback) s_user_callback();
    if (g_aram) {
        for (i = 0; i < AX_VOICES; i++) {
            if (s_voices[i].priority && s_voices[i].pb.state == 1) {
                voice_mix(&s_voices[i], acc[dcs_pc_voice_music(&s_voices[i])], AX_FRAME);
                active++;
            }
        }
    }
    OSRestoreInterrupts(lvl);
    if (active > s_active_max) s_active_max = active;
    for (k = 0; k < 2; k++) {   /* a moved bar takes effect over one frame, without a click */
        float want = s_vol_want[k];
        gain[k] = s_vol_now[k];
        step[k] = (want - gain[k]) / AX_FRAME;
        s_vol_now[k] = want;
    }
    for (i = 0; i < AX_FRAME * 2; i++) {
        s32 part[2], x;
        for (k = 0; k < 2; k++) {
            part[k] = (s32)((float)acc[k][i] * (gain[k] + step[k] * (i >> 1)));
            if (abs(part[k]) > s_part_peak[k]) s_part_peak[k] = abs(part[k]);
        }
        x = part[0] + part[1];
        if (x > 32767) x = 32767;
        if (x < -32768) x = -32768;
        if (x > s_peak) s_peak = x;
        if (-x > s_peak) s_peak = -x;
        out[i] = (s16)x;
    }
}

/* ---- windowed: waveOut fed by its own thread ---- */
#define OUT_FRAMES 4    /* DSP frames per buffer: 20 ms */
#define OUT_BUFS 4      /* buffers queued: about 80 ms of latency */
static HWAVEOUT s_wo;
static HANDLE s_wo_event;
static WAVEHDR s_hdr[OUT_BUFS];
static s16 s_buf[OUT_BUFS][AX_FRAME * 2 * OUT_FRAMES];

static void fill_and_queue(int b) {
    int f;
    for (f = 0; f < OUT_FRAMES; f++) ax_run_frame(s_buf[b] + f * AX_FRAME * 2);
    waveOutWrite(s_wo, &s_hdr[b], sizeof s_hdr[b]);
}

static DWORD WINAPI audio_thread(LPVOID unused) {
    int b;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    for (b = 0; b < OUT_BUFS; b++) fill_and_queue(b);
    for (;;) {
        WaitForSingleObject(s_wo_event, 50);
        for (b = 0; b < OUT_BUFS; b++)
            if (s_hdr[b].dwFlags & WHDR_DONE) {
                s_hdr[b].dwFlags &= ~WHDR_DONE;
                fill_and_queue(b);
            }
    }
    return 0;
}

static void ax_start_output(void) {
    WAVEFORMATEX wf;
    int b;
    if (g_host.headless || s_wo) return;
    memset(&wf, 0, sizeof wf);
    wf.wFormatTag = WAVE_FORMAT_PCM;
    wf.nChannels = 2;
    wf.nSamplesPerSec = AX_RATE;
    wf.wBitsPerSample = 16;
    wf.nBlockAlign = 4;
    wf.nAvgBytesPerSec = AX_RATE * 4;
    s_wo_event = CreateEventA(NULL, FALSE, FALSE, NULL);
    if (waveOutOpen(&s_wo, WAVE_MAPPER, &wf, (DWORD_PTR)s_wo_event, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) {
        host_log("sound: no audio device, playing silently\n");
        s_wo = NULL;
        return;
    }
    for (b = 0; b < OUT_BUFS; b++) {
        memset(&s_hdr[b], 0, sizeof s_hdr[b]);
        s_hdr[b].lpData = (LPSTR)s_buf[b];
        s_hdr[b].dwBufferLength = sizeof s_buf[b];
        waveOutPrepareHeader(s_wo, &s_hdr[b], sizeof s_hdr[b]);
    }
    low_thread(audio_thread, NULL, 0);     /* the game's callback runs on it */
    host_log("sound: waveOut 32 kHz stereo\n");
}

/* ---- headless: 34 ms of sound per game frame, optionally written to audio.wav ---- */
static FILE* s_wav;
static u32 s_wav_bytes;
static u32 s_hl_samples;

static void wav_header(void) {
    u8 h[44];
    u32 v;
    memcpy(h, "RIFF", 4); v = 36 + s_wav_bytes; memcpy(h + 4, &v, 4);
    memcpy(h + 8, "WAVEfmt ", 8); v = 16; memcpy(h + 16, &v, 4);
    h[20] = 1; h[21] = 0; h[22] = 2; h[23] = 0;
    v = AX_RATE; memcpy(h + 24, &v, 4); v = AX_RATE * 4; memcpy(h + 28, &v, 4);
    h[32] = 4; h[33] = 0; h[34] = 16; h[35] = 0;
    memcpy(h + 36, "data", 4); memcpy(h + 40, &s_wav_bytes, 4);
    fseek(s_wav, 0, SEEK_SET);
    fwrite(h, 1, 44, s_wav);
    fseek(s_wav, 0, SEEK_END);
}

void ax_pc_frame(void) {
    s16 out[AX_FRAME * 2];
    int frame = host_frame_number() + 1;
    if (!g_host.headless) return;
    if (g_host.wav && !s_wav) {
        char path[600];
        host_exe_dir(path, 512);
        strcat(path, "audio.wav");
        s_wav = fopen(path, "wb");
        if (s_wav) wav_header();
    }
    s_hl_samples += AX_RATE * 34 / 1000;
    while (s_hl_samples >= AX_FRAME) {
        s_hl_samples -= AX_FRAME;
        ax_run_frame(out);
        if (s_wav) {
            fwrite(out, 1, sizeof out, s_wav);
            s_wav_bytes += sizeof out;
        }
    }
    if (s_wav && frame % 30 == 0) {
        wav_header();
        fflush(s_wav);
    }
    if (frame % 120 == 0) {
        host_log("frame %d sound: peak %d, most voices at once %d, music peak %d, effects peak %d\n", frame, s_peak, s_active_max,
                 s_part_peak[1], s_part_peak[0]);
        s_peak = s_active_max = s_part_peak[0] = s_part_peak[1] = 0;
    }
}
