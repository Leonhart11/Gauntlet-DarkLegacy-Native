/* game/audio/dcsdrv.c: 0x800D4960-0x800D5260. From sabishii-bit's Gauntlet decomp (game/audio/dcsdrv.c), names mapped to this project's symbols. */
/*
 * dcsdrv.c - DCS driver request/worker layer, GameCube port.
 * Xbox DCS.OBJ corroborates the file-open and bank-init descriptors below.
 *
 * Text 0x800D4960-0x800D5260.  Owns driver init, the per-frame poll, and the
 * numeric command dispatcher that game code (game/audio/soundmgr.c) posts
 * sound/resource requests through.  Debug: "dcs_driver", "/gauntlet/".
 *
 * Driver-state ownership and the existing frame/inline scaffolding remain
 * incompletely recovered.
 */
#include "types.h"
#include "game/audio/dcsdrv.h"
#include "game/audio/dcs.h"
#include "game/audio/mempool.h"
#include "game/audio/buffile.h"

/* audio/dcs.c functions as this driver calls them: the definitions take
 * one argument (see game/audio/dcs.h). */
void dcsAllocReset(s32* high, s32* current, s32* low);
s32 dcsBankLoad(FILEBUF_OPEN* open, s32 mode);

/* GC dcsBankUnload consumes +0/+4 as numeric ARAM address/size and +28 as
 * duckScale. addrEE is retained as the stored RPC address word on this port;
 * unlike the Xbox pointer spelling, neither address is dereferenced here.
 * The two reserved spans are present in the BankInitInfo PDB field records. */
typedef struct BankInitInfo {
    u32 addrSPU;
    s32 sizeSPU;
    u8 pad[8];
    u32 addrEE;
    u8 pad1[4];
    s32 padPools;
    s32 duckScale;
} BankInitInfo;

/* .bss: Xbox DCS.OBJ has fileopen and bankInfo; on GC they are followed by
 * the stream path buffers. The functions address them from one pooled base.
 * GUESS: the names sStreamPath/sStreamName. */
static FILEBUF_OPEN fileopen;
static BankInitInfo bankInfo;
static char sStreamPath[240];
static char sStreamName[240];
/* GUESS: 0x804 bytes before the lock table that no code on GC references
 * (name, type and size split unknown). */
static u8 sDcsDrvUnused[0x804];
/* Lock table tagged by mempool.c's dcsMemLockTag (next to gDcsMemLockOwner, the
 * lock owner it also reads). GUESS: owned here rather than by mempool.c. */
u32 gDcsMemLockTable[4];
/* GUESS: "dcs_driver" leads this unit's .rodata and is the base the
 * dcsMain strings are addressed from, but nothing on GC names it (the Xbox
 * DCS.OBJ worker-thread code that would use it is absent). */
static const char sDcsDriverName[] = "dcs_driver";
/* .sbss (reverse definition order). gDcsMemLockOwner is the DCS memory-lock
 * owner read by mempool.c's dcsMemLockOwner. */
s32 gDcsMemLockOwner;
s32 mono_forced;
void* ads;
u32 gDcsCommand;
u8 sWorkerThreadCreated;
extern s32 sConfig;
extern s32 sPending;
extern s32 sReset;

void mathStub1b__Fv();
void mathStub0__Fv();
void AdsSetVolumeDirect(void* ads, s32 volume);
void AdsKeyVoices(void* ads);
u32 AdsGetStatus(void* ads);
void AdsQuit(void);
void AdsClose(void* ads);
s32 AdsDelete(void* ads);
s32 AdsStart(void* ads);
int printf(const char* format, ...);
void* memset(void* dst, s32 value, u32 size);
void* memcpy(void* dst, const void* src, u32 size);
char* strcpy(char* dst, const char* src);
char* strcat(char* dst, const char* src);
u32 AdsGetMode(void* ads);
void AdsSetMode(void* ads, u32 mode);
void AdsSetVolume(void* ads, s32 volume);
void AdsInit(s32 memory, s32 block, s32 mode);
void* AdsNew(s32 size);
s32 AdsOpen(void* ads, void* desc);
s32 AdsPutBuffer(void* ads, void* data, u32 size, s32 flags);
s32 adsUpdateStream(void* ads);

#define DCS_REQUEST_ARG(base, n) \
    (*(s32*)((u8*)(base) + ((n) * sizeof(s32))))

/* 0x800D4960  init driver + block pool (-> pool_init) */
void dcsInit(void)
{
    s32 i;

    sWorkerThreadCreated = 1;
    for (i = 0; i < 2; i++) {
        mathStub1b__Fv(i | 0x980, 0x3FFF);
        mathStub1b__Fv(i | 0xA80, 0x3FFF);
    }
    pool_init(0x2000);
    bankInfo.addrSPU = 0x4000;
    bankInfo.sizeSPU = 0x9D8000;
    bankInfo.addrEE = 0;
    bankInfo.padPools = 0;
}

/* 0x800D49E4  per-frame driver tick ("dcs_driver") */
void dcsMain(void)
{
    volatile u8 scratch[16];
    void* stream;
    s32 count;
    s32 i;
    s32 reset;

    (void)scratch;
    if (sWorkerThreadCreated != 0) {
        switch (gDcsCommand) {
        case 1:
        case 19:
            AudioStillLoading();
            dcsBankUnload((u32 *)&bankInfo);
            if (ads != 0) {
                AdsSetVolumeDirect(ads, 0);
                stream = ads;
                count = 0;
                AdsKeyVoices(stream);
                while (AdsGetStatus(stream) == 0x1000) {
                    mathStub0__Fv(1000);
                    count++;
                    if (count > 500) {
                        break;
                    }
                }
                if (count > 500) {
                    printf("DCSERROR: ");
                    printf("Ads HARD shutdown\n");
                    AdsQuit();
                }
                AdsClose(ads);
                AdsDelete(ads);
                ads = 0;
            }
            for (i = 0; i < 2; i++) {
                mathStub1b__Fv(i | 0x980, 0x3FFF);
                mathStub1b__Fv(i | 0xA80, 0x3FFF);
            }
            sConfig = 0;
            sPending = 1;
            break;

        case 4:
            reset = dcsBankLoad(&fileopen, 0);
            sReset = reset;
            if (reset > -2) {
                sPending = 1;
            }
            break;

        case 8:
            if (AdsStart(ads) < 0) {
                AdsClose(ads);
                AdsDelete(ads);
                ads = 0;
            }
            break;

        case 12:
            if (ads != 0) {
                stream = ads;
                count = 0;
                AdsKeyVoices(stream);
                while (AdsGetStatus(stream) == 0x1000) {
                    mathStub0__Fv(1000);
                    count++;
                    if (count > 500) {
                        break;
                    }
                }
                if (count > 500) {
                    printf("DCSERROR: ");
                    printf("Ads HARD shutdown\n");
                    AdsQuit();
                }
                AdsClose(ads);
                AdsDelete(ads);
                ads = 0;
            }
            sConfig = 0;
            break;
        }
        gDcsCommand = 0;
    }
}

/* This existing inline boundary has no recovered original-helper provenance.
 * Flattening it still changes the entry setup with the recovered reply cursor. */
static inline void dcsHandleRequestImpl(u32 request, s32* input, s32* output)
{
    s32 resultIndex;
    u32 index;
    s32 i;
    s32 value;
    s32 result;
    s32 opcode;
    u32 mode;

    memset(output, 0, 32);

    switch (request) {
    case 19:
        bankInfo.addrEE = input[0];
        bankInfo.padPools = input[2];
        bankInfo.duckScale = input[3];

    case 1:
        dcsRequestReset();
        gDcsCommand = request;
        dcsMain();
        break;

    case 25:
        dcsAllocReset(output + 5, output + 4, output + 3);
        output[2] = bankInfo.sizeSPU - output[5];
        output[1] = 0;
        break;

    case 3:
        mono_forced = !input[0];
        if (ads != 0) {
            mode = AdsGetMode(ads) & 0xFF0F;
            if (mono_forced != 0) {
                mode |= 0x10;
            }
            AdsSetMode(ads, mode);
        }
        break;

    case 18:
        for (i = 0; i < 2; i++) {
            mathStub1b__Fv(i | 0x980, 0x3FFF);
            mathStub1b__Fv(i | 0xA80, 0x3FFF);
        }
        break;

    case 4:
        memcpy(sStreamName, (void*)input[0],
               input[1] < 240 ? input[1] : 240);
        strcpy(sStreamPath, "/gauntlet/");
        strcat(sStreamPath, sStreamName);
        fileopen.pathname = sStreamPath;
        fileopen.start = input[2];
        fileopen.length = input[3];
        output[0] = 0;
        output[1] = 1;
        sPending = -1;
        gDcsCommand = request;
        dcsMain();
        break;

    case 7:
        if (dcsBankQuery(input[0], output + 1, output + 2) != 0) {
            output[0] = 0;
        } else {
            output[0] = -1;
        }
        break;

    case 24:
        AudioQueUpdate(input[0]);
        break;

    case 5:
        dcsQuePoll();
        break;

    case 6:
        AudioStillLoading();
        dcsBankUnload((u32 *)&bankInfo);
        break;

    case 17:
        index = resultIndex = 0;
        output[0] = 0;
        while (index < 32 && (opcode = input[index]) != 0) {
            switch (opcode) {
            case 0x55AA:
                index += 2;
                break;

            case 0x55AB:
                value = DCS_REQUEST_ARG(input, index + 1);
                if ((value & 0xFFFF0000) == 0xFFFF0000) {
                    DCS_REQUEST_ARG(input, index + 1) = value & 0xFFFF;
                    value =
                        (DCS_REQUEST_ARG(input, index + 1) * 0x1FFF) / 256;
                    AdsSetVolume(ads, value | (value << 16));
                } else {
                    dcsChannelSetVolPan2(value >> 16, value & 0xFFFF);
                }
                index += 2;
                break;

            case 0x55AC:
                if (mono_forced != 0) {
                    dcsChannelSetVolPan(
                        DCS_REQUEST_ARG(input, index + 1) >> 16, 0x7F);
                } else {
                    value = DCS_REQUEST_ARG(input, index + 1);
                    dcsChannelSetVolPan(value >> 16, value & 0xFFFF);
                }
                index += 2;
                break;

            case 0x55AD:
                index += 2;
                break;

            case 0x55AE:
                update_chinfo(DCS_REQUEST_ARG(input, index + 1) >> 16);
                index += 2;
                break;

            case 0x55D3:
                index += 2;
                break;

            case 0x55AF:
                dcsChannelPlay(DCS_REQUEST_ARG(input, index + 1));
                index += 2;
                break;

            default:
                if (mono_forced != 0) {
                    input[index + 1] =
                        (input[index + 1] & 0xFFFF0000) | 0x7F;
                }
                result = dcsVoiceStart(input[index], input[index + 1],
                                       input[index + 2]);
                if (result >= 0) {
                    output[resultIndex + 1] = 0;
                    output[resultIndex + 2] = 0;
                    output[resultIndex + 3] = (1 << result) << 16;
                } else {
                    output[resultIndex + 1] = -2;
                    output[resultIndex + 2] = 0;
                    output[resultIndex + 3] = 0;
                }
                /* sndSysFlush consumes a count followed by three-word replies. */
                resultIndex += 3;
                index += 3;
                output[0]++;
                break;
            }
        }
        break;

    case 13:
        update_chinfo(0xFFFFFF);
        break;

    case 8:
        value = input[1];
        memcpy(sStreamName, (void*)input[0],
               value < 240 ? value : 240);
        strcpy(sStreamPath, "/gauntlet/");
        strcat(sStreamPath, sStreamName);
        fileopen.pathname = sStreamPath;
        fileopen.start = input[2];
        fileopen.length = input[3];
        if (ads == 0) {
            AdsInit(0x9DC000, 0x2000, 2);
            ads = AdsNew(0x40000);
            if (ads != 0) {
                AdsSetVolume(ads, 0x1FFF1FFF);
            }
        }
        if (ads == 0) {
            output[0] = -4;
        } else {
            result = AdsOpen(ads, &fileopen);
            if (result >= 0) {
                gDcsCommand = request;
                dcsMain();
                output[0] = 0;
            } else {
                AdsClose(ads);
                AdsDelete(ads);
                ads = 0;
                output[0] = -5;
            }
        }
        break;

    case 22:
        if (ads != 0) {
            output[0] = -4;
        } else {
            AdsInit(0x9DC000, 0x2000, 2);
            ads = AdsNew(input[0] << 2);
            if (ads != 0) {
                AdsSetVolume(ads, 0x1FFF1FFF);
                fileopen.pathname = 0;
                output[0] = (s32)FileBufStart(&fileopen) + 0x40;
            } else {
                output[0] = -4;
            }
        }
        break;

    case 23:
        output[0] = 0;
        if (ads != 0) {
            output[0] = AdsPutBuffer(ads, (void*)input[0], input[1], 0);
        }
        break;

    case 10:
        value = (input[0] * 0x1FFF) / 256;
        AdsSetVolume(ads, value | (value << 16));
        result = mono_forced != 0 || input[2] == 0;
        if (result != 0) {
            mode = 0x10;
        } else {
            mode = 0;
        }
        value = input[1] != 0 ? 2 : 0;
        AdsSetMode(ads, value | mode);
        output[0] = adsUpdateStream(ads);
        break;

    case 12:
        if (ads != 0) {
            AdsSetVolumeDirect(ads, 0);
            gDcsCommand = request;
            dcsMain();
            result = 0;
        } else {
            result = -2;
        }
        output[0] = result;
        break;

    case 9:
        value = (input[0] * 0x1FFF) / 256;
        AdsSetVolume(ads, value | (value << 16));
        break;
    }
}

/* 0x800D4BF4  dispatch a numeric request (id,in,out) */
void dcsHandleRequest(u32 request, s32* input, s32* output)
{
    s32* out = output;
    dcsHandleRequestImpl(request, input, out);
}
