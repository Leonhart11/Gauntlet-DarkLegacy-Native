/*
 * code/iop/dcs.c - DCS driver request layer, GameCube port; .text
 * 0x800D4960-0x800D5260. Driver init, the per-frame poll (IOPWorkerThread), and the
 * numeric request dispatcher that dcs_ps2.c posts sound/resource requests
 * through. Xbox DCS.OBJ (the PS2 IOP-side code) has fileopen, bankInfo and
 * the .sbss names below; its worker-thread functions are not on GC.
 */
#include "types.h"
#include "code/iop/dcs.h"
#include "code/iop/bank.h"
#include "code/iop/mempool.h"
#include "code/iop/buffile.h"
#include "code/iop/adstream.h"
#include "code/game/dcs_ps2.h"
#include "code/fakeps2/fakelib.h"
#include "game/libc.h"
#ifdef PLATFORM_PC
#include "dolphin/os.h"
#endif

/* code/iop/bank.c; defined with one parameter, called with two (see code/iop/bank.h). */
s32 BankLoad(FILEBUF_OPEN* open, s32 mode);

/* Xbox misc.h BankInitInfo (0x20; same fields and offsets, pad and pad1
 * included). Xbox types addrSPU/addrEE as unsigned char *; here they are
 * numbers: BankInit uses +0/+4 as the ARAM address/size and +0x1C as
 * duckScale, and request 19 only stores addrEE. */
typedef struct BankInitInfo {
    u32 addrSPU;
    s32 sizeSPU;
    u8 pad[8];
    u32 addrEE;
    u8 pad1[4];
    s32 padPools;
    s32 duckScale;
} BankInitInfo;

/* .bss: fileopen and bankInfo are Xbox DCS.OBJ names (PDB statics). The two
 * 240-byte buffers are GC-only (the PDB's DCS.OBJ statics are fileopen,
 * bankInfo, gDcsThid and the .sbss words below): requests 4 and 8 copy the
 * caller's name into file and build "/gauntlet/" + name in path
 * for fileopen.pathname; descriptive names. The functions address them from
 * one pooled base. */
static FILEBUF_OPEN fileopen;
static BankInitInfo bankInfo;
static char path[240];
static char file[240];
/* 0x804 bytes at the end of this unit's .bss that no code on GC references;
 * without them main.dol changes. GC-only (no DCS.OBJ object of this size in
 * the PDB); type unknown. Any size 0x7FD-0x804 matches, since intq.o's .bss
 * starts 8-aligned (0x800 and 0x804 tested). */
static u8 sDcsUnused[0x804];
/* "dcs_driver" leads this unit's .rodata and is the base the IOPWorkerThread strings
 * are addressed from; no GC code references it (an unreferenced static
 * function using the literal matches as well). Descriptive name. */
static const char sDcsDriverName[] = "dcs_driver";
/* .sbss (reverse definition order). */
s32 mono_forced;
ADSTREAM* ads;
u32 gDcsCommand;
u8 sWorkerThreadCreated;


#ifdef PC_PTR8
extern const void* pc_dcs_address; /* dcs_ps2.c: the address that goes with the request */
#define DCS_REQUEST_ADDRESS(input) ((void*)pc_dcs_address)
#else
#define DCS_REQUEST_ADDRESS(input) ((void*)(input)[0])
#endif

/* input[n] of a request, addressed as a byte offset ((n) * 4 from input).
 * Needed in request 17: input[index + 1] (or *(input + index + 1),
 * (input + 1)[index]) folds the + 1 into the load displacement and changes
 * main.dol; each of the six uses does. */
#define DCS_REQUEST_ARG(base, n) \
    (*(s32*)((u8*)(base) + ((n) * sizeof(s32))))

/* 0x800D4960  init driver + block pool (-> pool_init) */
void IOPInitSound(void)
{
    s32 i;

    sWorkerThreadCreated = 1;
    for (i = 0; i < 2; i++) {
        sceSdSetParam(i | 0x980, 0x3FFF);
        sceSdSetParam(i | 0xA80, 0x3FFF);
    }
    pool_init(0x2000);
    bankInfo.addrSPU = 0x4000;
    bankInfo.sizeSPU = 0x9D8000;
    bankInfo.addrEE = 0;
    bankInfo.padPools = 0;
}

/* Xbox DCS.OBJ _streamStop(struct ADS *ads), 0x6C bytes (PDB); no GC symbol,
 * inlined twice in IOPWorkerThread. Both callers drop the int it returns, so
 * the values below are not shown by the code; its result local holds frame
 * space in the caller. AdsClose/AdsDelete take the global ads, not the
 * parameter: passing the parameter (or naming it ads, as the PDB does)
 * replaces the two global loads with register copies. */
static inline s32 _streamStop(ADSTREAM* stream)
{
    s32 count = 0;
    s32 result;

    AdsKeyVoices(stream);
    while (AdsGetStatus(stream) == 0x1000) {
        DelayThread(1000);
        count++;
        if (count > 500) {
            break;
        }
    }
    if (count > 500) {
        printf("DCSERROR: ");
        printf("Ads HARD shutdown\n");
        AdsQuit();
        result = -1;
    } else {
        result = 0;
    }
    AdsClose(ads);
    AdsDelete(ads);
    return result;
}

/* 0x800D49E4  per-frame driver tick: runs the pending gDcsCommand */
void IOPWorkerThread(void)
{
    u8 scratch[4];
    s32 i;
    s32 reset;

    if (sWorkerThreadCreated != 0) {
        switch (gDcsCommand) {
        case 1:
        case 19:
            BankUnloadAll();
            BankInit((u32 *)&bankInfo);
            if (ads != 0) {
                AdsSetVolumeDirect(ads, 0);
                _streamStop(ads);
                ads = 0;
            }
            for (i = 0; i < 2; i++) {
                sceSdSetParam(i | 0x980, 0x3FFF);
                sceSdSetParam(i | 0xA80, 0x3FFF);
            }
            sConfig = 0;
            sPending = 1;
            break;

        case 4:
            reset = BankLoad(&fileopen, 0);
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
                _streamStop(ads);
                ads = 0;
            }
            sConfig = 0;
            break;
        }
        gDcsCommand = 0;
    }
}

/* Descriptive inline name; no Xbox function matches it. Needed: making this
 * the body of IOPHandleAudioRequest (dropping the wrapper) changes main.dol. */
static inline void IOPHandleAudioRequestImpl(u32 request, s32* input, s32* output)
{
    s32 resultIndex;
#ifdef PLATFORM_PC
    BOOL pc_sound_lock;
#endif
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
        BankCancelLoad();
        gDcsCommand = request;
        IOPWorkerThread();
        break;

    case 25:
        BankQueryMem(output + 5, output + 4, output + 3);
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
            sceSdSetParam(i | 0x980, 0x3FFF);
            sceSdSetParam(i | 0xA80, 0x3FFF);
        }
        break;

    case 4:
        memcpy(file, DCS_REQUEST_ADDRESS(input),
               input[1] < 240 ? input[1] : 240);
        strcpy(path, "/gauntlet/");
        strcat(path, file);
        fileopen.pathname = path;
        fileopen.start = input[2];
        fileopen.length = input[3];
        output[0] = 0;
        output[1] = 1;
        sPending = -1;
        gDcsCommand = request;
        IOPWorkerThread();
        break;

    case 7:
        if (BankInfo(input[0], output + 1, output + 2) != 0) {
            output[0] = 0;
        } else {
            output[0] = -1;
        }
        break;

    case 24:
        BankUnload(input[0]);
        break;

    case 5:
        BankUnloadTop();
        break;

    case 6:
        BankUnloadAll();
        BankInit((u32 *)&bankInfo);
        break;

    case 17:
        /* one chained assignment: two statements (either order) change the code */
        index = resultIndex = 0;
        output[0] = 0;
#ifdef PLATFORM_PC
        /* the voices run on the audio thread, which must not see one half changed */
        pc_sound_lock = OSDisableInterrupts();
#endif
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
                    VoiceVolume(value >> 16, value & 0xFFFF);
                }
                index += 2;
                break;

            case 0x55AC:
                if (mono_forced != 0) {
                    VoicePan(
                        DCS_REQUEST_ARG(input, index + 1) >> 16, 0x7F);
                } else {
                    value = DCS_REQUEST_ARG(input, index + 1);
                    VoicePan(value >> 16, value & 0xFFFF);
                }
                index += 2;
                break;

            case 0x55AD:
                index += 2;
                break;

            case 0x55AE:
                VoiceStop(DCS_REQUEST_ARG(input, index + 1) >> 16);
                index += 2;
                break;

            case 0x55D3:
                index += 2;
                break;

            case 0x55AF:
                skew_correct(DCS_REQUEST_ARG(input, index + 1));
                index += 2;
                break;

            default:
                if (mono_forced != 0) {
                    input[index + 1] =
                        (input[index + 1] & 0xFFFF0000) | 0x7F;
                }
                result = BankPlay(input[index], input[index + 1],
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
                /* mput_flush consumes a count followed by three-word replies. */
                resultIndex += 3;
                index += 3;
                output[0]++;
                break;
            }
        }
#ifdef PLATFORM_PC
        OSRestoreInterrupts(pc_sound_lock);
#endif
        break;

    case 13:
#ifdef PLATFORM_PC
        pc_sound_lock = OSDisableInterrupts();
#endif
        VoiceStop(0xFFFFFF);
#ifdef PLATFORM_PC
        OSRestoreInterrupts(pc_sound_lock);
#endif
        break;

    case 8:
        memcpy(file, DCS_REQUEST_ADDRESS(input),
               input[1] < 240 ? input[1] : 240);
        strcpy(path, "/gauntlet/");
        strcat(path, file);
        fileopen.pathname = path;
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
                IOPWorkerThread();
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
#ifdef PC_PTR8 /* the movie player only keeps it */
                output[0] = FileBufStart(&fileopen) != 0;
#else
                output[0] = (s32)FileBufStart(&fileopen) + 0x40;
#endif
            } else {
                output[0] = -4;
            }
        }
        break;

    case 23:
        output[0] = 0;
        if (ads != 0) {
            output[0] = AdsPutBuffer(ads, (u8*)DCS_REQUEST_ADDRESS(input), input[1], 0);
        }
        break;

    case 10:
        value = (input[0] * 0x1FFF) / 256;
        AdsSetVolume(ads, value | (value << 16));
        mode = (mono_forced != 0 || input[2] == 0) ? 0x10 : 0;
        value = input[1] != 0 ? 2 : 0;
        AdsSetMode(ads, value | mode);
        output[0] = adsUpdateStream(ads);
        break;

    case 12:
        if (ads != 0) {
            AdsSetVolumeDirect(ads, 0);
            gDcsCommand = request;
            IOPWorkerThread();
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
void IOPHandleAudioRequest(u32 command, s32* Args, s32* Rets)
{
    s32* out = Rets; /* needed: passing Rets directly changes the code */
    IOPHandleAudioRequestImpl(command, Args, out);
}
