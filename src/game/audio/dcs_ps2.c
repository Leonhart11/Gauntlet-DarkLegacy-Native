#include "game/g3d/sndvoice.h"
#include "game/audio/dcs_ps2.h"
#include "game/audio/bank.h"
#include "game/audio/dcs.h"
#include "game/audio/adstream.h"
#include "game/game/controls.h"
#include "game/libc.h"

/*
 * game/audio/dcs_ps2.c: .text 0x8004239C-0x800433EC (27 functions).
 *
 * Client of the DCS sound driver: each aud_* call fills the 32-byte block rpc_tx_arg_buf,
 * calls IOPHandleAudioRequest(cmd, rpc_tx_arg_buf, rpc_rx_ret_buf) and returns from rpc_rx_ret_buf. Command
 * words can also be queued in rpc_tx_mbuf with a DcsResp to complete, and are
 * sent as one cmd 0x11 by mput_flush. Also owns the 14 sound-test AX voices.
 * It links where Xbox DCS_PS2.OBJ (the PS2 IOP client, aud_* functions) and
 * DEBUGIO.OBJ do, between DBMODES and DYNGRID. Functions take the DCS_PS2.OBJ
 * names: the main run is that list in reverse (aud_stream_put_buffer ..
 * aud_init, mput_flush, mput_reset), matched by the request each one sends
 * (dcs.c) and the "aud_load_bank"/"aud_stream_stop" strings of its audio.c
 * callers; stream_playing/set_stream_* lead the unit. Data names by use and
 * Xbox data order (disable_iop, block_reent, _mresp[32], _mresp_z, _mbuf_z,
 * rpc_string). aud_stream_rewind (Xbox int(), sits before aud_stream_play;
 * AudioStreamPlay sends it between aud_stream_set_file and aud_stream_play;
 * cmd 0xB is unhandled on GC) and aud_remove_bank (Xbox int(int bankidx);
 * AudioUnloadPart passes entry->bankidx; between aud_flush_banks and
 * aud_reset, as in the Xbox list) by signature, position and caller. The
 * sndTest* functions are GC-only (AX voices). Xbox static audIOP and the
 * static aux_update are in the PDB (see below).
 */

/* C library calls game/libc.h lacks */
char* strncpy(char* dst, const char* src, u32 n);

/* Dolphin SDK AX / AR; no header in include/dolphin declares these */
s32 AXAcquireVoice(s32 prio, s32 cb, s32 ctx);
void AXRegisterCallback(void* cb);
void* ARGetBaseAddress(void);

/* module .bss (0x8024C0E0..0x8024CE00); MWCC addresses these through one
 * pool base once a function touches several of them */
/* Xbox DCS_PS2.OBJ rpc_string, char[0x400] in the PDB: the name buffer
 * aud_stream_set_file/aud_load_bank send (strncpy 0x3FF). */
static char rpc_string[0x400];
/* 0x28 bytes after rpc_string that no GC code references: PS2 dcs_ps2.c's
 * rpcEntryDCS (the SIF RPC client block) sits right after rpc_string and is
 * 0x28 bytes (PS2 nm). Type not reproduced. */
static u8 rpcEntryDCS[0x28];
static DcsResp* _mresp[0x20];
/* PS2 dcs_ps2.c statics (0x400 each): rpc_tx_mbuf is the aud_mput word queue
 * mput_flush sends, rpc_rx_mbuf the status/response pairs it gets back;
 * rpc_tx_arg_buf/rpc_rx_ret_buf the request's argument and result words. */
static s32 rpc_rx_mbuf[0x100];
static s32 rpc_tx_mbuf[0x100];
static s32 rpc_rx_ret_buf[8];
static s32 rpc_tx_arg_buf[8];
AXVPB* sVoice[14];

/* .sbss 0x80344670..0x803446A0, allocated in reverse order of definition */
s32 sReset;
s32 sPending;
s32 sConfig;
s32 sFramePend;
s32 block_reent;
s32 _mbuf_z;
s32 _mresp_z;
/* Xbox/PS2 _resp and _dcsresp: the stream's DcsResp (aud_stream_play's
 * streamresp) and the bank load's (aud_load_bank's dcsresp); which name goes
 * with which is by those parameter names. sFramePend is stream_playing's
 * static `last`. */
DcsResp* _resp;
DcsResp* _dcsresp;
s32 disable_iop;
s32 sBankLock;
u8  sSndActive;



/* Xbox DCS_PS2.OBJ static audIOP(uint dcsCommand, int want_result), 0x7E
 * bytes (PDB): the request sender that every aud_* function calls. Inlined on
 * GC (no symbol), where some callers carry an open-coded copy; the
 * want_result parameter is not reproduced. Sends `cmd` with the arguments
 * already in rpc_tx_arg_buf and returns the first result word (a zeroed rpc_rx_ret_buf while
 * disable_iop is set). Its result local is the 8-byte stack slot of each caller. */
static inline s32 audIOP(s32 dcsCommand)
{
    s32 rv;

    aux_update();
    if (disable_iop != 0) {
        memset(rpc_rx_ret_buf, 0, 0x20);
    } else {
        mput_flush();
        IOPHandleAudioRequest(dcsCommand, rpc_tx_arg_buf, rpc_rx_ret_buf);
    }
    rv = rpc_rx_ret_buf[0];
    return rv;
}

/* Appends one word to the command queue. Its parameter takes the stack
 * slot in aud_mput. Descriptive name: the Xbox PDB has no such function
 * (inlined source only). */
static inline void sndQueueWord(s32 w)
{
    rpc_tx_mbuf[_mbuf_z++] = w;
}

/* 0x8004239C */
s32 stream_playing(void)
{
    s32 pend = sConfig & 1;

    if (sFramePend != 0 && pend == 0) {
        if (_resp != 0 && _resp->complete != 0) {
            _resp->complete(_resp);
            _resp = 0;
        }
    }
    sFramePend = pend;
    return pend;
}

/* 0x8004240C */
void set_stream_looping(s32 yes)
{
    s32 b = yes ? 2 : 0;
    sConfig = (sConfig & 1) | b;
}

/* 0x80042434 */
void set_stream_playing(s32 yes)
{
    s32 b = yes ? 1 : 0;
    sConfig = (sConfig & 2) | b;
}

/* 0x8004245C  cmd 0x17 */
s32 aud_stream_put_buffer(u8* buf, s32 size)
{
    memset(rpc_tx_arg_buf, 0, 0x20);
    rpc_tx_arg_buf[0] = (s32)buf;
    rpc_tx_arg_buf[1] = size;
    if (disable_iop != 0) {
        return size;
    }
    return audIOP(0x17);
}

/* 0x800424F8  cmd 0x16 */
s32 aud_stream_set_buffer(s32 size)
{

    memset(rpc_tx_arg_buf, 0, 0x20);
    if (size <= 0) {
        return -1;
    }
    rpc_tx_arg_buf[0] = size;
    aux_update();
    if (disable_iop != 0) {
        memset(rpc_rx_ret_buf, 0, 0x20);
    } else {
        mput_flush();
        IOPHandleAudioRequest(0x16, rpc_tx_arg_buf, rpc_rx_ret_buf);
    }
    return rpc_rx_ret_buf[0];
}

/* 0x80042588  queue 0x55AB and a | 0xFFFF0000, then flush */
s32 aud_stream_volume(s32 volume)
{
    sndQueueWord(0x55ab);
    sndQueueWord(volume | 0xffff0000);
    mput_flush();
    return 0;
}

/* 0x800425EC  cmd 0xb */
s32 aud_stream_rewind(void)
{

    memset(rpc_tx_arg_buf, 0, 0x20);
    aux_update();
    if (disable_iop != 0) {
        memset(rpc_rx_ret_buf, 0, 0x20);
    } else {
        mput_flush();
        IOPHandleAudioRequest(0xb, rpc_tx_arg_buf, rpc_rx_ret_buf);
    }
    return 0;
}

/* 0x80042664  cmd 0xa, arms a frame callback */
s32 aud_stream_play(s32 volume, s32 loop, s32 stereo, DcsResp* streamresp)
{
    s32 r;

    memset(rpc_tx_arg_buf, 0, 0x20);
    if (streamresp == 0) {
        return -3;
    }
    rpc_tx_arg_buf[0] = volume;
    rpc_tx_arg_buf[1] = loop;
    rpc_tx_arg_buf[2] = stereo;
    aux_update();
    if (disable_iop != 0) {
        memset(rpc_rx_ret_buf, 0, 0x20);
    } else {
        mput_flush();
        IOPHandleAudioRequest(0xa, rpc_tx_arg_buf, rpc_rx_ret_buf);
    }
    {
        s32 r2 = rpc_rx_ret_buf[0];
        *(DcsResp* volatile*)&_resp = streamresp;
        r = r2;
    }
    return r;
}

/* 0x8004270C  cmd 0x8, by name */
s32 aud_stream_set_file(char* filename, s32 offset, s32 length)
{
    s32 rv = -4;

    memset(rpc_tx_arg_buf, 0, 0x20);
    if (filename == 0) {
        rv = -1;
    } else if (sBankLock == 0) {
        strncpy(rpc_string, filename, 0x3ff);
        rpc_tx_arg_buf[0] = (s32)rpc_string;
        rpc_tx_arg_buf[1] = strlen(rpc_string) + 1;
        rpc_tx_arg_buf[2] = offset;
        rpc_tx_arg_buf[3] = length;
        aux_update();
        if (disable_iop != 0) {
            memset(rpc_rx_ret_buf, 0, 0x20);
        } else {
            mput_flush();
            IOPHandleAudioRequest(0x8, rpc_tx_arg_buf, rpc_rx_ret_buf);
        }
        rv = rpc_rx_ret_buf[0];
    }
    return rv;
}

/* 0x800427E0  cmd 0xc */
s32 aud_stream_stop(void)
{
    memset(rpc_tx_arg_buf, 0, 0x20);
    return audIOP(0xc);
}

/* 0x80042858  cmd 0xd, then clear pending callbacks */
s32 aud_stop_all_sounds(void)
{
    memset(rpc_tx_arg_buf, 0, 0x20);
    audIOP(0xd);
    memset(rpc_tx_mbuf, 0, 0x400);
    _mbuf_z = 0;
    while (_mresp_z-- > 0) {
        DcsResp* node;
        node = _mresp[_mresp_z];
        _mresp[_mresp_z] = 0;
        node->status = 0;
        node->response = 0;
        node->complete(node);
    }
    _mresp_z = 0;
    memset(rpc_rx_mbuf, 0, 0x400);
    return 0;
}

/* 0x80042940  queue count words plus a DcsResp completed by the flush */
s32 aud_mput_cb(s32* buf, s32 bufsize, DcsResp* dcsresp)
{
    s32 i;

    if (_mbuf_z >= 0x100) {
        return 0;
    }
    if (_mresp_z >= 0x20) {
        return 0;
    }
    for (i = 0; i < bufsize; i++) {
        sndQueueWord(buf[i]);
    }
    _mresp[_mresp_z++] = dcsresp;
    mput_flush();
    return bufsize;
}

/* 0x800429F4 */
s32 aud_mput(u32* buf, s32 bufsize)
{
    s32 i;

    for (i = 0; i < bufsize; i++) {
        sndQueueWord(buf[i]);
    }
    mput_flush();
    return bufsize;
}

/* 0x80042A5C  cmd 0x4, by name */
s32 aud_load_bank(char* filename, s32 offset, s32 length, DcsResp* dcsresp, s32 play_while_loading)
{
    if (_dcsresp != 0) {
        return -1;
    }
    memset(rpc_tx_arg_buf, 0, 0x20);
    strncpy(rpc_string, filename, 0x3ff);
    rpc_tx_arg_buf[0] = (s32)rpc_string;
    rpc_tx_arg_buf[1] = strlen(rpc_string) + 1;
    rpc_tx_arg_buf[2] = offset;
    rpc_tx_arg_buf[3] = length;
    aux_update();
    if (disable_iop != 0) {
        memset(rpc_rx_ret_buf, 0, 0x20);
    } else {
        mput_flush();
        IOPHandleAudioRequest(0x4, rpc_tx_arg_buf, rpc_rx_ret_buf);
    }
    {
        u32 value = rpc_rx_ret_buf[0];
        s32 r = value;
        if ((s32)value >= 0) {
            dcsresp->status = rpc_rx_ret_buf[1];
            _dcsresp = dcsresp;
        }
        return r;
    }
}

/* 0x80042B3C  cmd 0x7 */
s32 aud_bank_info(s32 bankidx, u16* first, u16* num)
{

    memset(rpc_tx_arg_buf, 0, 0x20);
    rpc_tx_arg_buf[0] = bankidx;
    if (disable_iop == 0) {
        s32 r;
        aux_update();
        if (disable_iop != 0) {
            memset(rpc_rx_ret_buf, 0, 0x20);
        } else {
            mput_flush();
            IOPHandleAudioRequest(0x7, rpc_tx_arg_buf, rpc_rx_ret_buf);
        }
        r = rpc_rx_ret_buf[0];
        *first = rpc_rx_ret_buf[1];
        *num = rpc_rx_ret_buf[2];
        return r;
    }
    *first = 0;
    *num = 0;
    return -1;
}

/* 0x80042BF4  cmd 0x6 */
s32 aud_flush_banks(void)
{

    memset(rpc_tx_arg_buf, 0, 0x20);
    aux_update();
    if (disable_iop != 0) {
        memset(rpc_rx_ret_buf, 0, 0x20);
    } else {
        mput_flush();
        IOPHandleAudioRequest(0x6, rpc_tx_arg_buf, rpc_rx_ret_buf);
    }
    return 0;
}

/* 0x80042C6C  cmd 0x18 */
s32 aud_remove_bank(s32 bankidx)
{

    memset(rpc_tx_arg_buf, 0, 0x20);
    rpc_tx_arg_buf[0] = bankidx;
    if (disable_iop == 0) {
        aux_update();
        if (disable_iop != 0) {
            memset(rpc_rx_ret_buf, 0, 0x20);
        } else {
            mput_flush();
            IOPHandleAudioRequest(0x18, rpc_tx_arg_buf, rpc_rx_ret_buf);
        }
        return rpc_rx_ret_buf[0];
    }
    return 0;
}

/* 0x80042D00  cmd 0x1, then clear pending callbacks */
s32 aud_reset(void)
{
    sPending = -2;
    memset(rpc_tx_arg_buf, 0, 0x20);
    rpc_tx_arg_buf[0] = 1;
    audIOP(0x1);
    memset(rpc_tx_mbuf, 0, 0x400);
    _mbuf_z = 0;
    while (_mresp_z-- > 0) {
        DcsResp* node;
        node = _mresp[_mresp_z];
        _mresp[_mresp_z] = 0;
        node->status = 0;
        node->response = 0;
        node->complete(node);
    }
    _mresp_z = 0;
    memset(rpc_rx_mbuf, 0, 0x400);
    return 0;
}

/* 0x80042DF8  per-frame poll / cmd 0x2 */
s32 aud_poll(f32 dtime)
{
    adsPoll();
    if (sReset != 0) {
        DcsResp* held = _dcsresp;
        _dcsresp = 0;
        if (sReset < 0) {
            held->status = 2;
            held->response = 0;
        } else {
            held->status = 0;
            held->response = sReset;
        }
        sReset = 0;
        held->complete(held);
    }
    if (sPending > 0) {
        rpc_tx_mbuf[_mbuf_z++] = 0x55af;
        rpc_tx_mbuf[_mbuf_z++] = PlayerControl[0].levels;
        if (mput_flush() == 0) {
            memset(rpc_tx_arg_buf, 0, 0x20);
            aux_update();
            if (disable_iop != 0) {
                memset(rpc_rx_ret_buf, 0, 0x20);
            } else {
                mput_flush();
                IOPHandleAudioRequest(0x2, rpc_tx_arg_buf, rpc_rx_ret_buf);
            }
        }
    }
    return sPending;
}

/* 0x80042F18  cmd 0x3 */
s32 aud_set_output_mode(s32 stereo)
{

    memset(rpc_tx_arg_buf, 0, 0x20);
    rpc_tx_arg_buf[0] = stereo;
    aux_update();
    if (disable_iop != 0) {
        memset(rpc_rx_ret_buf, 0, 0x20);
    } else {
        mput_flush();
        IOPHandleAudioRequest(0x3, rpc_tx_arg_buf, rpc_rx_ret_buf);
    }
    return 0;
}

/* 0x80042F98 */
void sndTestStartAll(void)
{
    s32 i;

    if (sSndActive != 0) {
        for (i = 0; i < 14; i++) {
            sndVoiceStart(sVoice[i]);
        }
    }
}

/* 0x80042FF4 */
void sndTestStopAll(void)
{
    s32 i;

    if (sSndActive != 0) {
        for (i = 0; i < 14; i++) {
            sndVoiceStop(sVoice[i]);
        }
    }
}

/* 0x80043050 */
s32 aud_init(s32 arg)
{
    s32 i;

    if (sSndActive == 0) {
        sSndActive = 1;
        ARGetBaseAddress();
        for (i = 0; i < 14; i++) {
            AXVPB* voice = (AXVPB*)AXAcquireVoice(0x1f, 0, 0);

            sVoice[i] = voice;
            sndVoiceSetParams(sVoice[i], 0, 0, -0x3e8, -0x3e8,
                              0x40, 0x40, 0);
        }
        AXRegisterCallback(sndTestAXCallback);
    }
    sReset = 0;
    sPending = 0;
    memset(rpc_tx_arg_buf, 0, 0x20);
    rpc_tx_arg_buf[1] = 0x40000;
    rpc_tx_arg_buf[2] = 0x18000;
    rpc_tx_arg_buf[3] = 0x100;
    aux_update();
    if (disable_iop != 0) {
        memset(rpc_rx_ret_buf, 0, 0x20);
    } else {
        mput_flush();
        IOPHandleAudioRequest(0x13, rpc_tx_arg_buf, rpc_rx_ret_buf);
    }
    return 0;
}

/* 0x80043168 */
void sndTestAXCallback(void)
{
    sndVoiceUpdateAll();
    bankPoll();
}

/* 0x8004318C  send the queued words as cmd 0x11 and complete the pending
 * DcsResps with the status/response pairs it returns in rpc_rx_mbuf */
s32 mput_flush(void)
{
    s32 ret = 0;
    s32 i;
    s32 n;
    s32* e = rpc_rx_mbuf;
    s32 _fpad[2];

    if (_mbuf_z > 0) {
        rpc_tx_mbuf[_mbuf_z] = 0;
        IOPHandleAudioRequest(0x11, rpc_tx_mbuf, e);
        _mbuf_z = 0;
        ret = 1;
        n = e[0];
        e++;
        for (i = 0; i < n; i++) {
            DcsResp* node;
            node = _mresp[i];
            _mresp[i] = 0;
            node->status = e[1];
            node->response = e[2];
            node->complete(node);
            e += 3;
        }
        _mresp_z = 0;
    }
    return ret;
}

/* needs auto_inline off: without it aux_update inlines mput_reset instead of calling it ; no pragma-free source found */
#pragma auto_inline off
/* 0x80043250  drop the queue; complete the pending DcsResps with status 0 */
void mput_reset(void)
{

    memset(rpc_tx_mbuf, 0, 0x400);
    _mbuf_z = 0;
    while (_mresp_z-- > 0) {
        DcsResp* node;
        node = _mresp[_mresp_z];
        _mresp[_mresp_z] = 0;
        node->status = 0;
        node->response = 0;
        node->complete(node);
    }
    _mresp_z = 0;
    memset(rpc_rx_mbuf, 0, 0x400);
}

/* 0x800432EC  Xbox DCS_PS2.OBJ aux_update (0x46 bytes; the PDB scopes the
 * static block_reent inside it, the re-entry guard this function tests).
 * disable_iop follows AuxLevels & 0x20; on entering it,
 * send cmds 0xc and 0xd and clear the queue. While disable_iop is set the aud_*
 * functions skip IOPHandleAudioRequest and read a zeroed rpc_rx_ret_buf. */
void aux_update(void)
{
    s32 _fpad[2];
    s32 want = AuxLevels & 0x20;

    if (block_reent != 0) {
        return;
    }
    if (want != 0 && disable_iop == 0) {
        block_reent = 1;
        memset(rpc_tx_arg_buf, 0, 0x20);
        audIOP(0xc);
        memset(rpc_tx_arg_buf, 0, 0x20);
        audIOP(0xd);
        mput_reset();
        block_reent = 0;
    }
    disable_iop = want;
}
