/* Linux and Mac: waveOut, as port/sdk/audio.c uses it, on top of SDL2's sound output (win_media.c). */
#ifndef UNIX_MMSYSTEM_H
#define UNIX_MMSYSTEM_H
#include <windows.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct UnixWaveOut* HWAVEOUT;
typedef struct { WORD wFormatTag, nChannels; DWORD nSamplesPerSec, nAvgBytesPerSec; WORD nBlockAlign, wBitsPerSample, cbSize; } WAVEFORMATEX;
typedef struct wavehdr_tag { LPSTR lpData; DWORD dwBufferLength, dwBytesRecorded; DWORD_PTR dwUser; volatile DWORD dwFlags; DWORD dwLoops;
                             struct wavehdr_tag* lpNext; DWORD_PTR reserved; } WAVEHDR;
#define WAVE_FORMAT_PCM 1
#define WAVE_MAPPER ((UINT)-1)
#define CALLBACK_EVENT 0x50000
#define MMSYSERR_NOERROR 0
#define WHDR_DONE 1
UINT waveOutOpen(HWAVEOUT* out, UINT dev, const WAVEFORMATEX* wf, DWORD_PTR event, DWORD_PTR inst, DWORD flags);
UINT waveOutPrepareHeader(HWAVEOUT w, WAVEHDR* h, UINT size);
UINT waveOutWrite(HWAVEOUT w, WAVEHDR* h, UINT size);
DWORD timeGetTime(void);
#ifdef __cplusplus
}
#endif
#endif
