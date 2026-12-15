#include "common.h"
/* game/sound/sounds.c: 0x800a00a0-0x800a18ac, merged from 31 single-function units. */
#include "game/sndid.h"
#include "game/player.h"
#include "game/leveldata.h"

typedef struct ElevSound { /* elev_sound[]: per-elevator-type sound ids */
    s32 move; /* "S_%sROTATE" / "S_ELV%s%c" loop */
    s32 stop; /* "S_%sSTOP" / "S_ELV%sSTP%c" */
} ElevSound;

/* Slice of Xbox audio_data (level_data.audio): stream name/area info. */
struct audio_data {
    u8 bank[16];   /* 0x00 */
    s16 entersnd;  /* 0x10 */
    s16 hitsnd;    /* 0x12 */
    s32 namesnd;   /* 0x14 */
    char stream[16]; /* 0x18 stream name/prefix */
    s16 nareas;    /* 0x28 */
    s16 stereo;    /* 0x2A */
    s16 nparts[8]; /* 0x2C */
};


/* module-local forward declarations */
void AudioWithName(s32, s32, s32, s32, f32);
void AudioRegisterNameBanks(char*, s32);
void AudioSetupLevelStreams(void);
void AudioBuildMusicName(void);
void InitNameAudio(void);

extern level_data* gCurLevel;
extern f32 sMusicVolScale;
extern f32 sMusicVolPrev;
extern f32 gGameTime;
extern f32 sMusicFadeCur;

/* shared .sdata2 pool of the audio TU (also read by sounds_evt code) */

/* Speech/music name tables and boss-stream ids (one contiguous .bss block). */
static char sSpeechNameBuf[0x40];
static ElevSound elev_sound[6];
static s32 sNameA[4];
static s32 sNameB[4];
static s32 sNameC[4][16];
static s32 sNameD[4][16];
static s32 sNameE[4];
static s32 sNameF[4];
static s32 sNameG[4][16];
static s32 sNameH[4][16];
static s32 sActiveTrackId[45];
static s32 sBossSnd564[8];
static s32 sBossSnd584[8];
static s32 sBossSnd5A4[8];
static s32 sBossSnd5C4[8];
static s32 sBossSnd5E4[8];
static s32 sBossSnd604[8];
static s32 sBossSnd624[8];
static s32 sBossSnd644[8];
static s32 sBossSnd664[8];
static s32 sBossSnd684[8];
static s32 sBossSnd6A4[8];
static s32 sBossSnd6C4[9];

/* sound-engine callees */
extern f32 sndFxQueAddEx(s32, s32, s32, s32, s32, f32, f32);
extern void sndFxQueAdd(s32, s32, s32, s32, f32, f32);
extern void sndFxQueEmpty(void);
extern s32 sndFxUpdate(s32);
extern void sndFxResetVoices(void);
extern u16 sndFxPlay3DTracked(s32, f32*, s32, s32);
extern s32 sndFxPlayHandle(s32, s32, s32);
extern s32 sndFxPlay3D(s32, f32*, s32, s32);
extern s32 sndFxPlay3DAtten(s32, f32*, s32, s32);
extern s32 sndFxPlayEx(s32, s32, s32, s32);
extern s32 AudioSetTrackPan(u32, s32);
extern s32 AudioSetTrackVolMusic(u32, s32);
extern s32 AudioSetTrackVolSfx(u32, s32);
extern s32 AudioMaskByEvent(s32);
extern s32 AudioMaskBySound(s32);
extern s32 AudioMaskByInstance(s32);
extern s32 AudioSoundExists(s32);
extern s32 AudioKillByEvent(s32);
extern s32 AudioKillBySound(s32);
extern s32 AudioKillMask(void);
extern s32 AudioAng(f32*);
extern f32 AudioGetSoundVol(s32);
extern u32 RandInt(u32);
extern s32 AudioBankLoadName(const char*, const char*, s32);
extern s32 AudioStreamPlay(u16, s32, s32);
extern void AudioStreamStop(void);
extern s32 AudioSysUpdate(s32);
extern void audio_init(void);
extern s32 AudioFindSound(char*, s32, s32);
extern s32 AudioIsActive(void);
extern void AudioDeferSlot(s32, f32);
extern char LevelLetter(s32);
extern void serve_busy(s32);
extern void sprintf(char*, const char*, ...);
extern char* strcat(char*, const char*);
extern char* strcpy(char*, const char*);
extern void mbBlitInit3414(void*, s32);
extern void modify_sandglass(f32, f32);
extern s32 sumnerSpeechActive(void);
extern void FatalErrorf(const char*, ...);
extern s32 sndSysFrameCallback(void);
extern void sndSysSetBit0(s32);
extern void ErrorPrintf(const char*, ...);
extern int FileExists(char*, char*);
extern s32 level_intro_state;
extern s32 num_joined_players;
extern s32 gNextLevelWorld;
extern s32 sAudioOverride;
extern s32 sVoiceRotIdxA;
extern s32 sVoiceRotIdxB;
extern u32 snd_volsfx_idx;
extern s32 snd_click2[2];
extern s32 snd_click[2];
extern s32 snd_volsfx[2];
extern s32 gLevelEnemyVariant[];
extern s32 gLevelEnemyIds[];
extern s32 gBossType;
extern char* gWorldData;
extern s32 good_wiz_state;
extern char player_desc_uc[16][4];
extern char* player_color_uc[4];
extern void* SandglassBlit[4];
extern f32 xray_time_total;
extern char sStreamNameBuf[];
extern s32 sAudioVolMusic;
extern s32 sSelectStreamHandle;
extern s32 sSelectStreamState;
extern s32 sCurSelectTrack;
extern s32 sCurMusicVol;
extern s32 gCurLevelIdx;
extern s32 gCurWorldIdx;
extern s32 sMusicSubState;
extern s32 sMusicSubIndex;
extern s32 sMusicStreamPart;
extern s32 gGameMode;
extern s32 gTriggerCameraState;
extern s32 wave_end_state;
extern s32 time_stop_active;
extern s32 sMusicRepeat;
extern s32 sMusicLastStreamPart;
extern s32 sAudioMute;
extern s32 sAudioInitFlag;
extern s32 sMusicSlot0;
extern s32 sMusicSlot1;
extern s32 sMusicSlot2;
extern Player gPlayers[4];


const ElevSound sElevPairNone = {-1, -1};
long pantab[5] = {127, 127, 127, 127, 127};
char elev_desc[6][8] = {"MET", "ROPE", "CHAIN", "ICE", "STONE", "*ROCK"};
static char letter[16] = "abcdefghijk";
static char* MovieBanks[32] = {"title.s", "story.s", "wizmus.s", "valmus.s", "warmus.s", "arcmus.s", "grunt_a.s", "grunt_b.s", "grunt_c.s", "grunt_d.s", "demon_a", "demon_b.s", "demon_c.s", "demon_d.s", "key.s", "atari.s", "3dfxsplash.s", "kata-sor.s", "kata-kni.s", "kata-dwf.s", "kata-jes.s", "grunt_g.s", "demon_k.s", "grunt_i.s", "demon_i.s", "grunt_j.s", "grunt_h.s", "attr-newgame.s", "attr-playme.s", "gamegiveaway.s", "skorne2garm.s", "completion.s"};
static int MovieMusic[32] = {1, 1, -1, -1, -1, -1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
long snd_mapdot[14] = {-1, S_MAPDOTA, S_MAPDOTB, S_MAPDOTC, S_MAPDOTD, S_MAPDOTE, S_MAPDOTF, S_MAPDOTG, S_MAPDOTH, S_MAPDOTI, S_MAPDOTJ, S_MAPDOTK, -1, 0x0};
long snd_tally[14] = {-1, S_TALLYSFXA, S_TALLYSFXB, S_TALLYSFXC, S_TALLYSFXD, S_TALLYSFXE, S_TALLYSFXF, S_TALLYSFXG, S_TALLYSFXH, S_TALLYSFXI, S_TALLYSFXJ, S_TALLYSFXK, -1, 0x0};
long snd_rune[11] = {S_RUNE2, S_RUNE3, S_RUNE4, S_RUNE5, S_RUNE6, S_RUNE7, S_RUNE8, S_RUNE9, S_RUNE10, S_RUNE11, S_RUNE12};
long snd_count[11] = {S_COUNT0, S_COUNT1, S_COUNT2, S_COUNT3, S_COUNT4, S_COUNT5, S_COUNT6, S_COUNT7, S_COUNT8, S_COUNT9, S_COUNT10};
long snd_pain[8][4] = {
    {S_WARPAIN1, S_WARPAIN2, S_WARPAIN3, S_WARPAIN4},
    {S_VALPAIN1, S_VALPAIN2, S_VALPAIN3, S_VALPAIN4},
    {S_WIZPAIN1, S_WIZPAIN2, S_WIZPAIN3, S_WIZPAIN4},
    {S_ARCPAIN1, S_ARCPAIN2, S_ARCPAIN3, S_ARCPAIN4},
    {S_DWFPAIN1, S_DWFPAIN2, S_DWFPAIN3, S_DWFPAIN4},
    {S_KNIPAIN1, S_KNIPAIN2, S_KNIPAIN3, S_KNIPAIN4},
    {S_SORPAIN1, S_SORPAIN2, S_SORPAIN3, S_SORPAIN4},
    {S_JESPAIN1, S_JESPAIN2, S_JESPAIN3, S_JESPAIN4}
};
long snd_die[8] = {S_WARDIE1, S_VALDIE1, S_WIZDIE1, S_ARCDIE1, S_DWFDIE1, S_KNIDIE1, S_SORDIE1, S_JESDIE1};
static int snd_eat[8][4] = {
    {S_WAREAT, S_WAREAT, S_WAREAT, S_WAREAT},
    {S_VALEAT, S_VALEAT, S_VALEAT, S_VALEAT},
    {S_WIZEAT, S_WIZEAT, S_WIZEAT, S_WIZEAT},
    {S_ARCEAT1, S_ARCEAT2, S_ARCEAT3, S_ARCEAT4},
    {S_DWFEAT, S_DWFEAT, S_DWFEAT, S_DWFEAT},
    {S_KNIEAT, S_KNIEAT, S_KNIEAT, S_KNIEAT},
    {S_SOREAT, S_SOREAT, S_SOREAT, S_SOREAT},
    {S_JESEAT, S_JESEAT, S_JESEAT, S_JESEAT}
};
static int snd_eatsfx[8] = {S_WAREATSFX, S_VALEATSFX, S_WIZEATSFX, S_ARCEATSFX, S_DWFEATSFX, S_KNIEATSFX, S_SOREATSFX, S_JESEATSFX};
long snd_poison[8] = {S_WARPOISON, S_VALPOISON, S_WIZPOISON, S_ARCPOISON, S_DWFPOISON, S_KNIPOISON, S_SORPOISON, S_JESPOISON};
long snd_stolen[8] = {S_WARSTEAL, S_VALSTEAL, S_WIZSTEAL, S_ARCSTEAL, S_DWFSTEAL, S_KNISTEAL, S_SORSTEAL, S_JESSTEAL};
long snd_obstruct[8] = {S_WAROBSTRUCT, S_VALOBSTRUCT, S_WIZOBSTRUCT, S_ARCOBSTRUCT, S_DWFOBSTRUCT, S_KNIOBSTRUCT, S_SOROBSTRUCT, S_JESOBSTRUCT};
long snd_vic[8] = {S_WARVICTORY, S_VALVICTORY, S_WIZVICTORY, S_ARCVICTORY, S_DWFVICTORY, S_KNIVICTORY, S_SORVICTORY, S_JESVICTORY};
long snd_throw[8] = {S_WARTHROW, S_VALTHROW, S_WIZTHROW, S_ARCTHROW, S_DWFTHROW, S_KNITHROW, S_SORTHROW, S_JESTHROW};
static int snd_turboA[8][4] = {
    {S_WARTURBOA2, S_WARTURBOA3, S_WARTURBOA4, S_WARTURBOA1},
    {S_VALTURBOA2, S_VALTURBOA3, S_VALTURBOA4, S_VALTURBOA1},
    {S_WIZTURBOA2, S_WIZTURBOA3, S_WIZTURBOA4, S_WIZTURBOA1},
    {S_ARCTURBOA2, S_ARCTURBOA3, S_ARCTURBOA4, S_ARCTURBOA1},
    {S_DWFTURBOA2, S_DWFTURBOA3, S_DWFTURBOA4, S_DWFTURBOA1},
    {S_KNITURBOA2, S_KNITURBOA3, S_KNITURBOA4, S_KNITURBOA1},
    {S_SORTURBOA2, S_SORTURBOA3, S_SORTURBOA4, S_SORTURBOA1},
    {S_JESTURBOA2, S_JESTURBOA3, S_JESTURBOA4, S_JESTURBOA1A}
};
static int snd_turboB[8] = {S_WARTURBOB, S_VALTURBOB, S_WIZTURBOB, S_ARCTURBOB, S_DWFTURBOB, S_KNITURBOB, S_SORTURBOB, S_JESTURBOB};
static int snd_turboC[8] = {S_WARTURBOC, S_VALTURBOC, S_WIZTURBOC, S_ARCTURBOC, S_DWFTURBOC, S_KNITURBOC, S_SORTURBOC, S_JESTURBOC};
long snd_bosskey[14] = {-1, S_BOSSKEYA, S_BOSSKEYB, S_BOSSKEYC, S_BOSSKEYD, -1, -1, S_BOSSKEYG, -1, S_BOSSKEYI, S_BOSSKEYJ, S_BOSSKEYK, -1, 0x0};
long snd_dmg[5][4] = {
    {0x2f, 0x2f, 0x2f, 0x2f},
    {0x31, 0x31, 0x31, 0x31},
    {0x33, 0x33, 0x33, 0x33},
    {0x35, 0x35, 0x35, 0x35},
    {0x36, 0x36, 0x36, 0x36}
};
long snd_dievox[8] = {S_WARDIE2, S_VALDIE2, S_WIZDIE2, S_ARCDIE2, S_DWFDIE2, S_KNIDIE2, S_SORDIE2, S_JESDIE2};
long snd_hazard[14][7] = {
    {-1, -1, -1, -1, -1, -1, -1},
    {S_SPIKEA, -1, S_FFIELDZAPA, S_BUZZSAW, S_TENTACLES, S_TENTACLES, -1},
    {-1, S_FIREHOLE, -1, -1, -1, -1, -1},
    {S_SPIKEC, S_FIREHOLEC, S_FFIELDZAPC, -1, -1, -1, S_SPIKEGATE},
    {S_LOGSPIKE, S_FIREHOLED, -1, S_SWINGBLADE, S_TENTACLESD, S_TENTACLESD, -1},
    {-1, -1, -1, -1, -1, -1, -1},
    {-1, S_FIREHOLEF, -1, -1, -1, -1, -1},
    {-1, S_FIREHOLEG, -1, -1, -1, -1, -1},
    {-1, S_FIREHOLEH, -1, -1, -1, -1, -1},
    {-1, S_FIREHOLEI, -1, -1, -1, -1, -1},
    {-1, S_FIREHOLEJ, -1, -1, -1, -1, -1},
    {-1, S_FIREHOLEK, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1},
    {0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0}
};
long snd_potion[2][5] = {
    {0x7, 0x7, 0x6, 0x8, 0x9},
    {0x4d, 0x4d, 0x4c, 0x4e, 0x4f}
};
long snd_walk[2][5] = {
    {0x1c, 0x20, 0x1e, 0x1a, 0x22},
    {0x1d, 0x21, 0x1f, 0x1b, 0x23}
};
long snd_barrel_wood[14] = {-1, S_BARREL_WOODA, S_BARREL_WOODB, S_BARREL_WOODC, S_BARREL_WOODD, -1, -1, S_BARREL_WOODG, S_BARREL_WOODH, S_BARREL_WOODI, S_BARREL_WOODJ, S_BARREL_WOODK, -1, 0x0};
long snd_barrel_gas[14] = {-1, S_BARREL_GASA, S_BARREL_GASB, S_BARREL_GASC, S_BARREL_GASD, -1, -1, S_BARREL_GASG, S_BARREL_GASH, S_BARREL_GASI, S_BARREL_GASJ, S_BARREL_GASK, -1, 0x0};
long snd_barrel_explo[14] = {-1, S_BARREL_EXPLOA, S_BARREL_EXPLOB, S_BARREL_EXPLOC, S_BARREL_EXPLOD, -1, -1, S_BARREL_EXPLOG, S_BARREL_EXPLOH, S_BARREL_EXPLOI, S_BARREL_EXPLOJ, S_BARREL_EXPLOK, -1, 0x0};
long snd_break[14] = {-1, S_FALLAWAY, S_ROCKBREAK, S_LIMBBREAKC, S_LIMBBREAK, S_ROCKBREAKE, S_ROCKBREAKF, S_ROCKBREAKG, S_LIMBBREAKH, S_ICEBREAK, -1, -1, -1, 0x0};
long snd_plantbreak[14] = {-1, -1, -1, -1, S_LEAFBREAK, -1, -1, -1, -1, S_WOODBREAKI, -1, -1, -1, 0x0};
long snd_rotate[14] = {-1, S_ROCKROTATE, -1, -1, -1, -1, -1, -1, -1, S_METLROTATE, -1, -1, -1, 0x0};
long snd_rotate_stop[14] = {-1, S_ROCKSTOP, -1, -1, -1, -1, -1, -1, -1, S_METLROTATESTO, -1, -1, -1, 0x0};
long snd_trap[2][14] = {
    {-1, S_TRAPA, -1, S_TRAPC, S_TRAPD, S_TRAPE, S_TRAPF, S_TRAPG, -1, S_TRAPI, S_TRAPJ, S_TRAPK, -1, 0x0},
    {-1, -1, -1, S_QUAKEC, -1, -1, -1, -1, -1, -1, -1, S_ELVCNNK, -1, 0x0}
};
long snd_bridge_open[14] = {-1, S_BRIDOPA, -1, S_BRIDOPC, S_BRIDOPD, -1, -1, -1, S_BRIDOPH, S_BRIDOPI, -1, -1, -1, 0x0};
long snd_bridge_close[14] = {-1, S_BRIDCLA, -1, S_BRIDCLC, S_BRIDCLD, -1, -1, -1, S_BRIDCLH, S_BRIDCLI, -1, -1, -1, 0x0};
long snd_gate[14][4] = {
    {-1, -1, -1, -1},
    {S_GATEA4, S_GATEA2, S_GATEA3, S_GATEA1},
    {S_GATEB1, S_GATEB1, S_GATEB1, S_GATEB1},
    {S_GATEC1, S_GATEC2, S_GATEC3, S_GATEC1},
    {S_GATED1, S_GATED1, S_GATED1, S_GATED1},
    {-1, -1, -1, -1},
    {-1, -1, -1, -1},
    {S_GATEWOODG, S_GATEWOODG, S_GATEWOODG, S_GATEMETG},
    {S_GATEWOODH, S_GATEWOODH, S_GATEWOODH, S_GATEWOODH},
    {S_GATEWOODI, S_GATEWOODI, S_GATEWOODI, S_GATEWOODI},
    {S_GATEWOODJ, S_GATEWOODJ, S_GATEWOODJ, S_GATEMETJ},
    {S_GATEWOODK, S_GATEWOODK, S_GATEWOODK, S_GATEWOODK},
    {-1, -1, -1, -1},
    {0x0, 0x0, 0x0, 0x0}
};
static int bronze[4] = {S_PKUPBRONZE1, S_PKUPBRONZE2, S_PKUPBRONZE3, S_PKUPBRONZE4};
static int silver[4] = {S_PKUPSILVER1, S_PKUPSILVER2, S_PKUPSILVER3, S_PKUPSILVER4};
static int gold[4] = {S_PKUPGOLD1, S_PKUPGOLD2, S_PKUPGOLD3, S_PKUPGOLD4};
long lvl_snd[16][9] = {
    {S_EXP10WAR, S_EXP20WAR, S_EXP30WAR, S_EXP40WAR, S_EXP50WAR, S_EXP60WAR, S_EXP70WAR, S_EXP80WAR, S_EXP90WAR},
    {S_EXP10VAL, S_EXP20VAL, S_EXP30VAL, S_EXP40VAL, S_EXP50VAL, S_EXP60VAL, S_EXP70VAL, S_EXP80VAL, S_EXP90VAL},
    {S_EXP10WIZ, S_EXP20WIZ, S_EXP30WIZ, S_EXP40WIZ, S_EXP50WIZ, S_EXP60WIZ, S_EXP70WIZ, S_EXP80WIZ, S_EXP90WIZ},
    {S_EXP10ARC, S_EXP20ARC, S_EXP30ARC, S_EXP40ARC, S_EXP50ARC, S_EXP60ARC, S_EXP70ARC, S_EXP80ARC, S_EXP90ARC},
    {S_EXP10DWA, S_EXP20DWA, S_EXP30DWA, S_EXP40DWA, S_EXP50DWA, S_EXP60DWA, S_EXP70DWA, S_EXP80DWA, S_EXP90DWA},
    {S_EXP10KNI, S_EXP20KNI, S_EXP30KNI, S_EXP40KNI, S_EXP50KNI, S_EXP60KNI, S_EXP70KNI, S_EXP80KNI, S_EXP90KNI},
    {S_EXP10SOR, S_EXP20SOR, S_EXP30SOR, S_EXP40SOR, S_EXP50SOR, S_EXP60SOR, S_EXP70SOR, S_EXP80SOR, S_EXP90SOR},
    {S_EXP10JES, S_EXP20JES, S_EXP30JES, S_EXP40JES, S_EXP50JES, S_EXP60JES, S_EXP70JES, S_EXP80JES, S_EXP90JES},
    {S_EXP10MIN, S_EXP20MIN, S_EXP30MIN, S_EXP40MIN, S_EXP50MIN, S_EXP60MIN, S_EXP70MIN, S_EXP80MIN, S_EXP90MIN},
    {S_EXP10FAL, S_EXP20FAL, S_EXP30FAL, S_EXP40FAL, S_EXP50FAL, S_EXP60FAL, S_EXP70FAL, S_EXP80FAL, S_EXP90FAL},
    {S_EXP10JAC, S_EXP20JAC, S_EXP30JAC, S_EXP40JAC, S_EXP50JAC, S_EXP60JAC, S_EXP70JAC, S_EXP80JAC, S_EXP90JAC},
    {S_EXP10TIG, S_EXP20TIG, S_EXP30TIG, S_EXP40TIG, S_EXP50TIG, S_EXP60TIG, S_EXP70TIG, S_EXP80TIG, S_EXP90TIG},
    {S_EXP10OGR, S_EXP20OGR, S_EXP30OGR, S_EXP40OGR, S_EXP50OGR, S_EXP60OGR, S_EXP70OGR, S_EXP80OGR, S_EXP90OGR},
    {S_EXP10UNI, S_EXP20UNI, S_EXP30UNI, S_EXP40UNI, S_EXP50UNI, S_EXP60UNI, S_EXP70UNI, S_EXP80UNI, S_EXP90UNI},
    {S_EXP10MED, S_EXP20MED, S_EXP30MED, S_EXP40MED, S_EXP50MED, S_EXP60MED, S_EXP70MED, S_EXP80MED, S_EXP90MED},
    {S_EXP10HYE, S_EXP20HYE, S_EXP30HYE, S_EXP40HYE, S_EXP50HYE, S_EXP60HYE, S_EXP70HYE, S_EXP80HYE, S_EXP90HYE}
};
static int legend_snd1[11] = {S_ALEGWTHROW, S_BLEGWTHROW, S_CLEGWTHROW, S_DLEGWTHROW, S_ELEGWTHROW, -1, S_GLEGWTHROW, -1, S_ILEGWTHROW, S_JEGWTHROW, S_KLEGWTHROW};
static int legend_snd2[11] = {S_ALEGWFLY, S_BLEGWFLY, S_CLEGWFLY, -1, S_ELEGWALL, -1, -1, -1, S_ILEGWALL, S_JLEGWALL, S_KLEGWFLY};
static int legend_snd3[11] = {S_ALEGWHIT, S_BLEGWHIT, S_CLEGWHIT, S_DLEGWHIT, S_ELEGWALSTP, -1, S_GLEGWALSTP, -1, S_ILEGWALSTP, S_JLEGWALSTP, S_KLEGWHIT};
static int legend_snd4[11] = {S_ALEGWPDN, S_BLEGWPDN, S_CLEGWPDN, S_DLEGWPDN, S_ELEGWPDN, -1, S_GLEGWPDN, -1, S_ILEGWPDN, S_JLEGWPDN, S_KLEGWPDN};
long snd_transport[14] = {-1, S_TRANSPORTA, -1, S_TRANSPORTC, -1, -1, -1, S_TRANSPORTG, S_TRANSPORTH, S_TRANSPORTI, S_TRANSPORTJ, S_TRANSPORTK, S_TRANSPORTS3, 0x0};
long snd_minecar_explo[14] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, S_MINECAREXPLO, -1, -1, -1, 0x0};
long snd_minecar_hit[14] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, S_MINECARPHIT, -1, -1, -1, 0x0};
long snd_genkill[13] = {-1, S_GENKILLA, S_GENKILLB, S_GENKILLC, S_GENKILLD, S_GENKILLE, S_GENKILLF, S_GENKILLG, S_GENKILLH, S_GENKILLI, S_GENKILLJ, S_GENKILLK, -1};
long snd_gendam[13] = {-1, S_GENDAMA, S_GENDAMB, S_GENDAMC, S_GENDAMD, S_GENDAME, S_GENDAMF, S_GENDAMG, S_GENDAMH, S_GENDAMI, S_GENDAMJ, S_GENDAMK, -1};
long gwiz_sidx[11][8] = {
    {S_DEFEATVOXB, S_RUNEVOX0B, S_RUNEVOX1B, S_RUNEVOX1B, S_RUNEVOX1B, -1, -1, -1},
    {S_DEFEATVOXA, S_RUNEVOX0A, S_RUNEVOX1A, S_RUNEVOX1A, S_RUNEVOX1A, -1, -1, -1},
    {S_DEFEATVOXC, S_RUNEVOX0C, S_RUNEVOX1C, S_RUNEVOX1C, S_RUNEVOX1C, -1, -1, -1},
    {S_DEFEATVOXD, S_RUNEVOX0D, S_RUNEVOX1D, S_RUNEVOX1D, S_RUNEVOX1D, -1, -1, -1},
    {S_DEFEATVOXK, S_RUNEVOX0K, S_RUNEVOX1K, S_RUNEVOX2K, S_RUNEVOX2K, -1, -1, -1},
    {S_DEFEATVOXI, S_RUNEVOX0I, S_RUNEVOX1I, S_RUNEVOX2I, S_RUNEVOX2I, -1, -1, -1},
    {S_DEFEATVOXJ, S_RUNEVOX0J, S_RUNEVOX1J, S_RUNEVOX2J, S_RUNEVOX2J, -1, -1, -1},
    {S_DEFEATVOXG, S_RUNEVOX0G, S_RUNEVOX1G, S_RUNEVOX2G, S_RUNEVOX2G, -1, -1, -1},
    {S_E2VOXA, S_E2VOXB, -1, -1, -1, -1, -1, -1},
    {S_ENDVOX, S_ENDVOX, -1, -1, -1, -1, -1, -1},
    {S_GRMDESTVOX, S_GRMDESTVOX, -1, -1, -1, -1, -1, -1}
};
long shard_sidx[9] = {-1, S_SHRD4TWN, S_SHRD4MNT, S_SHRD4CST, S_SHRD4SKY, S_SHRD4FOR, S_SHRD4DES, S_SHRD4ICE, S_SHRD4DRM};
long crystal_sidx[9] = {-1, S_CRYS4TWN, S_CRYS4MNT, S_CRYS4CST, S_CRYS4SKY, S_CRYS4FOR, S_CRYS4DES, S_CRYS4ICE, S_CRYS4DRM};
long garg_sidx[3] = {S_FNGS4WST, S_FTHS4WST, S_CLWS4BTL};
long snd_missed_legend[4] = {S_SKORNTAUNT3, S_QUIK2LEAVE, S_SKORNTAUNT4, S_FRGTLGND};
long snd_missed_rune[4] = {S_SKORNTAUNT1, S_TOOHASTY, S_SKORNTAUNT2, S_SRCHBTTR};



/* ===== auto/text_8009C2CC.c ===== */

/* ===== auto/text_8009C32C.c ===== */
#pragma push
void AudioPlay3DSel(s32 arg0, s32 arg1, f32 *arg2, s32 arg3) {
    if (arg3 != 0) {
        sndFxPlay3DAtten(arg0, arg2, arg1, 0xF);
    } else {
        sndFxPlay3D(arg0, arg2, arg1, 0xF);
    }
}
#pragma pop

/* ===== auto/text_8009C378.c ===== */
#pragma push
#pragma exceptions on

void AudioMissedRune(void) {
    s32 id = snd_missed_rune[sVoiceRotIdxA];

    if (++sVoiceRotIdxA >= 4) {
        sVoiceRotIdxA = 0;
    }
    if (good_wiz_state <= 2) {
        sndFxQueAddEx(1, id, 0xE0, 0x7F, 2, -1.0f, 0.5f);
    }
}
#pragma pop

/* ===== auto/text_8009C3EC.c ===== */
#pragma push
void AudioMissedLegend(void) {
    s32 id = snd_missed_legend[sVoiceRotIdxB];

    if (++sVoiceRotIdxB >= 4) {
        sVoiceRotIdxB = 0;
    }
    if (good_wiz_state <= 2) {
        sndFxQueAddEx(1, id, 0xE0, 0x7F, 2, -1.0f, 0.5f);
    }
}
#pragma pop

/* ===== auto/text_8009C460.c ===== */
#pragma push
#pragma exceptions on

void AudioTowerFX(s32 arg0) {
    s32 id = -1;

    switch (arg0) {
    case 1:
        id = 0xE00A3;
        break;
    case 2:
        id = 0x16;
        break;
    case 10:
        id = 0xE00AA;
        break;
    case 14:
        id = 0xE00AB;
        break;
    case 21:
        id = 0xE00A9;
        break;
    }
    if (id >= 0) {
        sndFxPlay3D(id, 0, 0xFF, 0xA);
    }
}
#pragma pop

/* ===== auto/text_8009C4F0.c ===== */
#pragma push
s32 AudioRuneSpeech(s32 arg0) {
    s32 var_r31;

    var_r31 = -1;
    switch (arg0) {                                 /* irregular */
    case 0:
        var_r31 = 0xE00A4;
        break;
    case 13:
        var_r31 = 0xE00A8;
        break;
    case 36:
        var_r31 = 0xE00A7;
        break;
    case 25:
        var_r31 = 0xE00A5;
        break;
    case 26:
        var_r31 = 0xE00A6;
        break;
    }
    if (var_r31 >= 0) {
        sndFxQueAddEx(1, var_r31, 0xE0, 0x7F, 2, -1.0f, 10.0f);
    }
    return var_r31;
}
#pragma pop

/* ===== auto/text_8009C5B8.c ===== */
#pragma push

#pragma exceptions on
#pragma exceptions on
s32 AudioGargSpeech(s32 arg0) {
    u32 id = garg_sidx[arg0];

    if ((s32)id >= 0) {
        sndFxQueAddEx(1, id, 0xE0, 0x7F, 2, -1.0f, 10.0f);
    }
    return id;
}
#pragma pop

/* ===== auto/text_8009C620.c ===== */
#pragma push
s32 AudioCrystalSpeech(s32 arg0) {
    u32 id = crystal_sidx[arg0];

    if ((s32)id >= 0) {
        sndFxQueAddEx(1, id, 0xE0, 0x7F, 2, -1.0f, 10.0f);
    }
    return id;
}
#pragma pop

/* ===== auto/text_8009C688.c ===== */
#pragma push
void AudioShardSpeech(s32 arg0) {
    s32 id = -1;

    if (arg0 < 9) {
        id = shard_sidx[arg0];
    } else if (arg0 == 15) {
        id = 0xE00AC;
    } else if (arg0 == 16) {
        id = 0x3000B;
    }
    if (id >= 0) {
        sndFxQueAddEx(1, id, 0xE0, 0x7F, 2, -1.0f, 10.0f);
    }
}
#pragma pop

/* ===== auto/text_8009C710.c ===== */
#pragma push
#pragma exceptions on

void AudioGoodWizard(s32 arg0, s32 arg1) {
    u32 id;

    arg0 -= 0x22;
    id = gwiz_sidx[arg0][arg1];
    if ((s32)id >= 0) {
        sndFxQueAddEx(1, id, 0xE0, 0x7F, 2, -1.0f, 10.0f);
    }
}
#pragma pop

/* ===== auto/text_8009C774.c ===== */
#pragma push
void AudioGeneratorDamaged(f32 *arg0, s32 arg1) {
    s32 id = snd_gendam[gCurWorldIdx];
    if (gCurWorldIdx == 0xA && arg1 == 0x18) {
        id = 0x2C0024;
    }
    sndFxPlay3DAtten(id, arg0, 0xB4, 0x5B);
}
#pragma pop

/* ===== auto/text_8009C7D8.c ===== */
#pragma push
void AudioGeneratorDies(f32 *arg0, s32 arg1) {
    s32 id = snd_genkill[gCurWorldIdx];
    if (gCurWorldIdx == 0xA && arg1 == 0x18) {
        id = 0x2C0025;
    }
    if (gBossType < 0 && id >= 0) {
        sndFxPlay3DAtten(id, arg0, 0x7F, 0x51);
    }
}
#pragma pop

/* ===== auto/text_8009C850.c ===== */
#pragma push
s32 AudioWorldHitPlyr(f32 *arg0) {
    s32 id = snd_minecar_hit[gCurWorldIdx];
    s32 ret = id;

    if (id >= 0) {
        ret = sndFxPlay3DAtten(ret, arg0, 0x7F, 0x64);
    }
    return ret;
}
#pragma pop

/* ===== auto/text_8009C8A0.c ===== */
#pragma push
s32 AudioWorldExplosion(f32 *arg0) {
    s32 id = snd_minecar_explo[gCurWorldIdx];
    s32 ret = id;
    if (id >= 0) {
        ret = sndFxPlay3DAtten(ret, arg0, 0x7F, 0x65);
    }
    return ret;
}
#pragma pop

/* ===== auto/text_8009C8F0.c ===== */
#pragma push
#pragma exceptions on

void AudioExplodeWall(f32 *arg0, s32 arg1) {
    if (arg1 > 0) {
        s32 idx = gCurLevel->audio->hitsnd;
        if (idx >= 0) {
            char *e = *(char **)(gWorldData + 0x2C) + idx * 0x18;
            if (*(s32 *)(e + 0x10) >= 0) {
                s32 vol = *(s16 *)(e + 0x14) ? *(s16 *)(e + 0x14) : 0xE0;
                s32 pitch = *(s16 *)(e + 0x16) ? *(s16 *)(e + 0x16) : 0x7E;
                sndFxPlay3DAtten(*(s32 *)(e + 0x10), arg0, vol, pitch);
            }
        }
    } else {
        sndFxPlay3DAtten(0x2E, arg0, 0x7F, 0x18);
    }
}
#pragma pop

/* ===== auto/text_8009C98C.c ===== */
#pragma push
s32 AudioTransport(f32 *arg0) {
    s32 id = snd_transport[gCurWorldIdx];
    s32 ret = id;

    if (id >= 0) {
        ret = sndFxPlay3DAtten(ret, arg0, 0x7F, 0x44);
    }
    return ret;
}
#pragma pop

/* ===== auto/text_8009C9DC.c ===== */
#pragma push
#pragma exceptions on

#pragma optimize_for_size on
void AudioLegendItem(s32 arg0, f32 *arg1) {
    s32 i = gCurWorldIdx - 1;

    switch (arg0) {
    case 0:
        sndFxPlay3D(0x64, arg1, 0xE0, 0xA);
        break;
    case 1:
        sndFxPlay3D(legend_snd1[i], arg1, 0xE0, 0xA);
        break;
    case 2:
        sndFxPlay3D(legend_snd2[i], arg1, 0xE0, 0xA);
        break;
    case 3:
        AudioKillBySound(legend_snd2[i]);
        sndFxPlay3D(legend_snd3[i], arg1, 0xE0, 0xA);
        break;
    case 4:
        sndFxPlay3D(legend_snd4[i], arg1, 0xE0, 0xA);
        break;
    }
}
#pragma pop

/* ===== auto/text_8009CADC.c ===== */
#pragma push
void AudioExp(s32 arg0, s32 arg1) {
    if (arg1 > 0) {
        AudioWithName(-1, arg0, 0x20010, 0x1003D, 3.0f);
    } else if (arg1 < 0) {
        AudioWithName(-1, arg0, 0x1003E, -1, 3.0f);
    }
}
#pragma pop

/* ===== auto/text_8009CB44.c ===== */
#pragma push
#pragma exceptions on

void AudioHelp(s32 arg0, s32 id, s32 arg2) {
    s32 vol = pantab[arg0];
    f32 f;

    if (num_joined_players <= 1) {
        switch (id) {
        case 0x1003D:
        case 0x2002C:
            f = 4.0f;
            if (id == 0x1003D) {
                f = 1.0f;
            }
            AudioWithName(-1, arg0, 0x20010, id, f);
            break;
        case 0x2000F:
            AudioWithName(-1, arg0, id, arg2, 5.0f);
            break;
        case 0x1002C:
            AudioWithName(-1, arg0, id, arg2, 5.0f);
            break;
        default:
            if (good_wiz_state <= 2) {
                sndFxQueAddEx(1, id, 0xE0, vol, 2, -1.0f, 0.5f);
            }
            break;
        }
    } else {
        switch (id) {
        case 0x1003D:
        case 0x20011: case 0x20012: case 0x20013: case 0x20014:
        case 0x20015: case 0x20016: case 0x20017: case 0x20018:
        case 0x20019: case 0x2001A: case 0x2001B: case 0x2001C:
        case 0x2001D: case 0x2001E: case 0x2001F: case 0x20020:
        case 0x20021: case 0x20022: case 0x20023: case 0x20024:
        case 0x20025: case 0x20026: case 0x20027: case 0x20028:
        case 0x2002B: case 0x2002C: case 0x2002D: case 0x2002E:
        case 0x2002F: case 0x20030: case 0x20031:
        case 0x20035: case 0x20036: case 0x20037: case 0x20038:
        case 0x20039: case 0x2003A: case 0x2003B: case 0x2003C:
        case 0x2003D:
            f = 4.0f;
            if (id == 0x1003D) {
                f = 1.0f;
            }
            AudioWithName(-1, arg0, 0x20010, id, f);
            break;
        case 0x2000F:
            AudioWithName(-1, arg0, id, arg2, 5.0f);
            break;
        case 0x1002C:
            AudioWithName(-1, arg0, id, arg2, 5.0f);
            break;
        default:
            if (good_wiz_state <= 2) {
                sndFxQueAddEx(1, id, 0xE0, vol, 2, -1.0f, 0.5f);
            }
            break;
        }
    }
}
#pragma pop

/* ===== auto/text_8009CD80.c ===== */
#pragma push
#pragma optimize_for_size on
s32 AudioGainedLevel(s32 arg0, s32 arg1, s32 arg2) {
    s32 id;

    if (arg2 >= 99) {
        id = 0x1003F;
    } else {
        id = lvl_snd[arg1][arg2 / 10 - 1];
    }
    AudioWithName(-1, arg0, id, -1, 5.0f);
    return id;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_8009CDF8.c ===== */
#pragma push
void AudioKey(s32 arg0) {
    sndFxPlayEx(0x25, pantab[arg0], 0x7F, 0x42);
}
#pragma pop

/* ===== auto/text_8009CE38.c ===== */
#pragma push
void AudioPickupRune(s32 arg0) {
    f32 var_f31;
    f32 t;

    sndFxPlayEx(0x28, pantab[arg0], 0x7F, 0x28);
    var_f31 = 0.5f;
    t = AudioGetSoundVol(0x28) - 1.0;
    sMusicFadeCur = gGameTime + t;
    if (var_f31 < 0.0) {
        var_f31 = 0.0f;
    } else if (var_f31 < 0.2) {
        var_f31 = 0.2f;
    } else if (var_f31 > 1.0) {
        var_f31 = 1.0f;
    }
    sMusicVolScale = var_f31;
}
#pragma pop

/* ===== auto/text_8009CEE0.c ===== */
#pragma push
#pragma exceptions on

void AudioPickupSpecial(s32 arg0, s32 arg1, u32 arg2) {
    s32 snd = pantab[arg0];
    s32 id = 0x27;
    s32 vol = 0x7F;

    switch (arg1) {
    case 15:
        id = 0x26;
        break;
    case 6:
        if (arg2 & 0x200000) {
            id = 0x29;
        }
        break;
    case 9:
        if (arg2 & 1) {
            id = 0x58;
        } else if (arg2 & 0x100) {
            id = 0x56;
            vol = 0xB4;
        } else if (arg2 & 0x200) {
            id = 0x54;
            vol = 0xB4;
        } else if (arg2 & 0x400) {
            id = 0x5E;
        }
        break;
    }
    sndFxPlayEx(id, snd, vol, 0x42);
}
#pragma pop

/* ===== auto/text_8009CFA8.c ===== */
#pragma push
#pragma exceptions on

#pragma opt_propagation off
void AudioPickupGold(s32 arg0, s32 arg1) {
    s32 id = 0x26;
    s32 snd = pantab[arg0];
    if (gCurWorldIdx == 0xC) {
        switch (arg1) {
        case 50:
            id = bronze[arg0];
            break;
        case 100:
            id = silver[arg0];
            break;
        case 500:
        default:
            id = gold[arg0];
            break;
        }
    }
    sndFxPlayEx(id, snd, 0x7F, 0x42);
}
#pragma opt_propagation reset
#pragma pop

/* ===== auto/text_8009D038.c ===== */
#pragma push
void AudioPickup(s32 arg0) {
    sndFxPlayEx(0x26, pantab[arg0], 0x7F, 0x42);
}
#pragma pop

/* ===== auto/text_8009D078.c ===== */
#pragma push
#pragma exceptions on

void AudioOpenChest(f32 *arg0) {
    sndFxPlay3DAtten(0x2C, arg0, 0x7F, 0x40);
}
#pragma pop

/* ===== auto/text_8009D0A8.c ===== */
#pragma push
s32 AudioDoor(f32 *arg0, s32 arg1) {
    s32 id = snd_gate[gCurWorldIdx][arg1];
    s32 ret = id;
    if (id >= 0) {
        ret = sndFxPlay3DAtten(ret, arg0, 0x7F, 0x40);
    }
    return ret;
}
#pragma pop

/* ===== auto/text_8009D100.c ===== */
#pragma push
void AudioBridgeOpen(f32 *arg0) {
    s32 id = snd_bridge_close[gCurWorldIdx];
    if (level_intro_state != 0 || wave_end_state != 0) {
        return;
    }
    if (id >= 0) {
        sndFxPlay3D(id, arg0, 0xE0, 0x44);
    }
}
#pragma pop

/* ===== auto/text_8009D16C.c ===== */
#pragma push
void AudioBridgeClose(f32 *arg0) {
    s32 id = snd_bridge_open[gCurWorldIdx];
    if (level_intro_state != 0 || wave_end_state != 0) {
        return;
    }
    if (id >= 0) {
        sndFxPlay3D(id, arg0, 0xE0, 0x1E);
    }
}
#pragma pop

/* ===== auto/text_8009D1D8.c ===== */
#pragma push
#pragma exceptions on

void AudioWorldObjectMotion(f32 *arg0, s32 arg1) {
    s32 id = snd_trap[arg1][gCurWorldIdx];
    if (level_intro_state != 0 || wave_end_state != 0) {
        return;
    }
    if (gBossType < 0 && id >= 0) {
        sndFxPlay3D(id, arg0, 0xE0, 0x1E);
    }
}
#pragma pop

/* ===== auto/text_8009D258.c ===== */
#pragma push
#pragma exceptions on

void AudioPlayerExit(f32 *arg0) {
    sndFxPlay3D(4, arg0, 0x7F, 9);
}
#pragma pop

/* ===== auto/text_8009D288.c ===== */
#pragma push
#pragma exceptions on

void AudioPlayerEnter(void) {
    sndFxPlayHandle(2, 0xE0, 9);
}
#pragma pop

/* ===== auto/text_8009D2B4.c ===== */
#pragma push
void AudioFindExit(void) {
    if (good_wiz_state <= 2) {
        sndFxQueAddEx(1, 0x2000D, 0xE0, 0x7F, 2, -1.0f, 10.0f);
    }
}
#pragma pop

/* ===== auto/text_8009D300.c ===== */
#pragma push
void AudioStunPlayers(void) {
    if (good_wiz_state <= 2) {
        sndFxQueAddEx(1, 0x10006, 0xE0, 0x7F, 2, -1.0f, 10.0f);
    }
}
#pragma pop

/* ===== auto/text_8009D34C.c ===== */
#pragma push
/* Functions from 0x8009D34C to 0x8009D350, found by decomp-toolkit. */

void AudioEndGame(void) {

}
#pragma pop

/* ===== auto/text_8009D350.c ===== */
#pragma push
#pragma exceptions on

void AudioPlayerStart(void) {
    sndFxPlayHandle(0xC, 0xE0, 4);
}
#pragma pop

/* ===== auto/text_8009D37C.c ===== */
#pragma push
void AudioMenuBurn(void) {
    sndFxPlayHandle(0x13, 0xE0, 3);
}
#pragma pop

/* ===== auto/text_8009D3A8.c ===== */
#pragma push
void AudioMenuExit(void) {
    sndFxPlayHandle(0x10, 0x7F, 3);
}
#pragma pop

/* ===== auto/text_8009D3D4.c ===== */
#pragma push
#pragma exceptions on

void AudioCursorSelect(void) {
    sndFxPlayHandle(0x11, 0x7F, 3);
}
#pragma pop

/* ===== auto/text_8009D400.c ===== */
#pragma push
#pragma exceptions on

void AudioCursorChar(void) {
    sndFxPlayHandle(0xF, 0x7F, 3);
}
#pragma pop

/* ===== auto/text_8009D42C.c ===== */
#pragma push
#pragma exceptions on

void AudioCursorH(void) {
    sndFxPlayHandle(0xE, 0x7F, 3);
}
#pragma pop

/* ===== auto/text_8009D458.c ===== */
#pragma push
#pragma exceptions on

void AudioCursorV(void) {
    sndFxPlayHandle(0xD, 0x7F, 3);
}
#pragma pop

/* ===== auto/text_8009D484.c ===== */
#pragma push
#pragma exceptions on

void AudioBuzzer(void) {
    sndFxPlayHandle(0xA, 0x7F, 0x30);
}
#pragma pop

/* ===== auto/text_8009D4B0.c ===== */
#pragma push


void AudioThunderHammer(s32 arg0) {
    sndFxPlay3D(0x50, gPlayers[arg0].col_pos, 0xE0, 0x28);
}
#pragma pop

/* ===== auto/text_8009D4F0.c ===== */
#pragma push

void AudioLevitatedown(s32 arg0) {
    sndFxPlay3D(0x59, gPlayers[arg0].col_pos, 0xE0, 0x28);
}
#pragma pop

/* ===== auto/text_8009D530.c ===== */
#pragma push
#pragma exceptions on

void AudioUnshrink(void) {
    sndFxPlayEx(0x55, 0x7F, 0xE0, 0x28);
}
#pragma pop

/* ===== auto/text_8009D560.c ===== */
#pragma push


void AudioUngrow(s32 arg0) {
    sndFxPlay3D(0x57, gPlayers[arg0].col_pos, 0xE0, 0x28);
}
#pragma pop

/* ===== auto/text_8009D5A0.c ===== */
#pragma push


void AudioUnpojo(s32 arg0) {
    sndFxPlay3D(0x63, gPlayers[arg0].col_pos, 0xE0, 0x28);
}
#pragma pop

/* ===== auto/text_8009D5E0.c ===== */
#pragma push
#pragma exceptions on

void AudioSplash(f32 *arg0) {
    sndFxPlay3DAtten(0x24, arg0, 0xB4, 0x78);
}
#pragma pop

/* ===== auto/text_8009D610.c ===== */
#pragma push
#pragma push
#pragma optimize_for_size on
void AudioExitAnim(s32 arg0, f32 *arg1) {
    s32 p;

    if (arg0 == 0) {
        if (AudioSoundExists(3) == 0) {
            sndFxPlay3DTracked(3, arg1, 0xE0, 0x76);
        }
        p = AudioMaskByEvent(0x76);
        if (p != 0) {
            AudioSetTrackPan(p, AudioAng(arg1));
        }
    } else {
        AudioKillBySound(3);
    }
}
#pragma pop
#pragma pop

/* ===== auto/text_8009D694.c ===== */
#pragma push
#pragma exceptions on

s32 AudioElevator(s32 arg0, f32 *arg1, s32 arg2) {
    s32 id;
    s32 ret = 0;
    s32 id2;
    s32 t;

    if (arg0 < 0) {
        if (AudioMaskByEvent(0x73) != 0) {
            AudioKillMask();
        }
        return 0;
    }
    if (arg2 < 0 || (u32)arg2 >= 6U) {
        return 0;
    }
    t = elev_sound[arg2].move;
    id2 = elev_sound[arg2].stop;
    id = t;
    if (t < 0 || id2 < 0) {
        return 0;
    }
    if (level_intro_state != 0 || wave_end_state != 0) {
        arg0 = 0;
    }
    if (arg0 == 0) {
        if (AudioSoundExists(id) != 0) {
            ret = 1;
        } else {
            sndFxPlay3DTracked(id, arg1, 0xE0, 0x73);
            ret = 2;
        }
        id = AudioMaskByEvent(0x73);
        if (id != 0) {
            AudioSetTrackPan(id, AudioAng(arg1));
        }
    } else if (AudioSoundExists(id) != 0) {
        AudioKillBySound(id);
        if (arg0 >= 2) {
            sndFxPlay3D(id2, arg1, 0xE0, 0x44);
        }
    }
    return ret;
}
#pragma pop

/* ===== auto/text_8009D7E4.c ===== */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on
void AudioRotator(s32 arg0, f32 *arg1) {
    s32 id = snd_rotate[gCurWorldIdx];
    s32 id2 = snd_rotate_stop[gCurWorldIdx];

    if (level_intro_state != 0 || wave_end_state != 0) {
        arg0 = 0;
    }
    if (arg0 == 0) {
        if (AudioSoundExists(id) == 0) {
            sndFxPlay3DTracked(id, arg1, 0xE0, 0x72);
        }
        id = AudioMaskByEvent(0x72);
        if (id != 0) {
            AudioSetTrackPan(id, AudioAng(arg1));
        }
    } else {
        AudioKillBySound(id);
        if (arg0 >= 2) {
            sndFxPlay3D(id2, arg1, 0xE0, 0);
        }
    }
}
#pragma pop

/* ===== auto/text_8009D8CC.c ===== */
#pragma push
s32 AudioLeafFall(f32 *arg0) {
    s32 id = snd_plantbreak[gCurWorldIdx];
    s32 ret = id;
    if (id >= 0) {
        ret = sndFxPlay3DAtten(ret, arg0, 0xE0, 0x12);
    }
    return ret;
}
#pragma pop

/* ===== auto/text_8009D91C.c ===== */
#pragma push
void AudioRockFall(f32 *arg0) {
    s32 id = snd_break[gCurWorldIdx];

    if (gCurWorldIdx == 6 && gCurLevelIdx == 1) {
        id = 0x390000;
    } else if (gCurWorldIdx == 9 && gCurLevelIdx == 4) {
        id = 0x32000D;
    }
    if (id >= 0) {
        sndFxPlay3DAtten(id, arg0, 0xE0, 0x12);
    }
}
#pragma pop

/* ===== auto/text_8009D9A4.c ===== */
#pragma push
#pragma exceptions on

void AudioTentacle(f32 *arg0) {
    sndFxPlay3DAtten(0x250001, arg0, 0xE0, 0x32);
}
#pragma pop

/* ===== auto/text_8009D9D8.c ===== */
#pragma push

void AudioBarrelExplode(f32 *arg0) {
    s32 id = snd_barrel_explo[gCurWorldIdx];
    s32 sfx = id;

    if (id >= 0) {
        sndFxPlay3DAtten(sfx, arg0, 0xE0, 0x55);
    }
}
#pragma pop

/* ===== auto/text_8009DA28.c ===== */
#pragma push
void AudioPoisonBarrel(f32 *arg0) {
    s32 id = snd_barrel_gas[gCurWorldIdx];
    s32 sfx = id;

    if (id >= 0) {
        sndFxPlay3DAtten(sfx, arg0, 0xE0, 0x55);
    }
}
#pragma pop

/* ===== auto/text_8009DA78.c ===== */
#pragma push
void AudioWoodBarrel(f32 *arg0) {
    s32 id = snd_barrel_wood[gCurWorldIdx];
    s32 sfx = id;

    if (id >= 0) {
        sndFxPlay3DAtten(sfx, arg0, 0xE0, 0x55);
    }
}
#pragma pop

/* ===== auto/text_8009DAC8.c ===== */
#pragma push
#pragma exceptions on

void AudioSuicideBomb(f32 *arg0) {
    sndFxPlay3DAtten(0x38, arg0, 0xE0, 0x32);
}
#pragma pop

/* ===== auto/text_8009DAF8.c ===== */
#pragma push
#pragma exceptions on

void AudioTimeBomb(void) {
    sndFxPlayHandle(0x2D, 0xE0, 0x14);
}
#pragma pop

/* ===== auto/text_8009DB24.c ===== */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on

static inline void PlayLevelSfx(f32 *pos) {
    s32 idx = gCurLevel->audio->hitsnd;
    if (idx >= 0) {
        char *e = *(char **)(gWorldData + 0x2C) + idx * 0x18;
        if (*(s32 *)(e + 0x10) >= 0) {
            s32 vol = *(s16 *)(e + 0x14) ? *(s16 *)(e + 0x14) : 0xE0;
            s32 pitch = *(s16 *)(e + 0x16) ? *(s16 *)(e + 0x16) : 0x7E;
            sndFxPlay3DAtten(*(s32 *)(e + 0x10), pos, vol, pitch);
        }
    }
}
#pragma exceptions on
#pragma optimize_for_size on
void AudioEffect(s32 id, f32 *arg0) {
    s32 sfx;
    s32 vol;
    s32 pitch;

    vol = 0xE0;
    pitch = 0x7E;
    sfx = -1;

    switch (id) {
    case 1:
        sfx = 0x30000B;
        pitch = 0xE;
        break;
    case 2:
        sfx = 0x39;
        pitch = 0x36;
        break;
    case 3:
        sfx = 0x30000D;
        pitch = 0xE;
        break;
    case 5:
        PlayLevelSfx(arg0);
        break;
    case 6:
        sfx = 0x3F;
        vol = 0x7F;
        pitch = 0x28;
        break;
    case 7:
        sfx = 0x40;
        vol = 0x7F;
        pitch = 0x28;
        break;
    case 4:
        sfx = 0x38;
        pitch = 0x32;
        break;
    case 8:
        sfx = snd_potion[0][1];
        vol = 0x7F;
        pitch = 0xF;
        break;
    case 9:
        sfx = snd_potion[0][2];
        vol = 0x7F;
        pitch = 0xF;
        break;
    case 10:
        sfx = snd_potion[0][3];
        vol = 0x7F;
        pitch = 0xF;
        break;
    case 11:
        sfx = snd_potion[0][4];
        vol = 0x7F;
        pitch = 0xF;
        break;
    case 12:
        sfx = 0x310011;
        vol = 0x7F;
        pitch = 0xE;
        break;
    default:
        sfx = id;
        break;
    }
    if (sfx >= 0) {
        sndFxPlay3DAtten(sfx, arg0, vol, pitch);
    }
}
#pragma pop

/* ===== auto/text_8009DCB4.c ===== */
#pragma push
#pragma exceptions on

void AudioItSwap(f32 *arg0) {
    sndFxPlay3D(0x3A, arg0, 0xB4, 0x14);
}
#pragma pop

/* ===== auto/text_8009DCE4.c ===== */
#pragma push
void AudioDemonFireBall(f32 *arg0) {
    s32 id = 0x260027;
    if (gCurWorldIdx == 3) {
        id = 0x270032;
    }
    if (gCurWorldIdx == 4) {
        id = 0x280000;
    }
    if (gCurWorldIdx == 6) {
        id = 0x38001F;
    }
    sndFxPlay3DAtten(id, arg0, 0x7F, 0x32);
}
#pragma pop

/* ===== auto/text_8009DD48.c ===== */
#pragma push
void AudioSuicideYellKill(void) {

    AudioKillBySound(0x37);
}
#pragma pop

/* ===== auto/text_8009DD6C.c ===== */
#pragma push
#pragma exceptions on
void AudioSuicideYell(f32 *arg0) {
    sndFxPlay3DAtten(0x37, arg0, 0xE0, 0x34);
}
#pragma pop

/* ===== auto/text_8009DD9C.c ===== */
#pragma push
#pragma exceptions on

void AudioGolemSwing(f32 *arg0) {
    sndFxPlay3DAtten(sMusicSlot2, arg0, 0xE0, 0xC);
}
#pragma pop

/* ===== auto/text_8009DDCC.c ===== */
#pragma push
#pragma exceptions on

void AudioGolemBorn(f32 *arg0) {
    sndFxPlay3D(sMusicSlot1, arg0, 0xE0, 0xD);
}
#pragma pop

/* ===== auto/text_8009DDFC.c ===== */
#pragma push
#pragma exceptions on

void AudioEnemyShootFireball(f32 *arg0) {
    sndFxPlay3DAtten(0x32, arg0, 0x7F, 0x7E);
}
#pragma pop

/* ===== auto/text_8009DE2C.c ===== */
#pragma push
#pragma exceptions on
void AudioEnemyShootArrow(f32 *arg0) {
    sndFxPlay3DAtten(0x30, arg0, 0x7F, 0x7E);
}
#pragma pop

/* ===== auto/text_8009DE5C.c ===== */
#pragma push
#pragma exceptions on
void AudioEnemyWeaponHit(s32 arg0, f32 *arg1) {
    sndFxPlay3DAtten(0x3C, arg1, 0x7F, 0x78);
}
#pragma pop

/* ===== auto/text_8009DE88.c ===== */
#pragma push
#pragma exceptions on

void AudioEnemyHurt(s32 *arg0, s32 arg1) {
    s32 idx;
    s32 id;

    idx = sActiveTrackId[*arg0];
    if (idx >= 0) {
        if (arg1 == 1) {
            if (*(s16 *)((u8 *)arg0 + 0x206) >= 2) {
                if (*(s16 *)((u8 *)arg0 + 0x204) <= 1) {
                    id = sBossSnd624[idx];
                } else {
                    id = sBossSnd644[idx];
                }
            } else {
                id = sBossSnd5E4[idx];
            }
            sndFxPlay3DAtten(id, (f32 *)((u8 *)arg0 + 0x34), 0xE0, 0x23);
        } else {
            if (*(s16 *)((u8 *)arg0 + 0x206) >= 2) {
                if (*(s16 *)((u8 *)arg0 + 0x204) <= 1) {
                    id = sBossSnd664[idx];
                } else {
                    id = sBossSnd684[idx];
                }
            } else {
                id = sBossSnd604[idx];
            }
            sndFxPlay3DAtten(id, (f32 *)((u8 *)arg0 + 0x34), 0xE0, 0x5F);
        }
    }
}
#pragma pop

/* ===== auto/text_8009DF7C.c ===== */
#pragma push
#pragma exceptions on

void AudioEnemyDies(s32 *arg0, s32 arg1) {
    s32 idx;
    s32 id;

    idx = sActiveTrackId[*arg0];
    if (idx >= 0) {
        if (arg1 == 1) {
            id = *(s16 *)((u8 *)arg0 + 0x206) >= 2 ? sBossSnd584[idx] : sBossSnd564[idx];
            sndFxPlay3DAtten(id, (f32 *)((u8 *)arg0 + 0x34), 0xE0, 0x19);
        } else {
            if (*(s16 *)((u8 *)arg0 + 0x206) >= 2) {
                id = sBossSnd5C4[idx];
            } else {
                id = sBossSnd5A4[idx];
            }
            sndFxPlay3DAtten(id, (f32 *)((u8 *)arg0 + 0x34), 0xE0, 0x55);
        }
    }
}
#pragma pop

/* ===== auto/text_8009E03C.c ===== */
#pragma push
void AudioEnemyWalk(s32 *arg0) {
    switch (arg0[0]) {
    case 0x1D:
    case 0x20:
        sndFxPlay3DAtten(sMusicSlot0, (f32 *)((u8 *)arg0 + 0x34), 0x7F, 0x1C);
        break;
    }
}
#pragma pop

/* ===== auto/text_8009E08C.c ===== */
#pragma push
#pragma exceptions on
void AudioEnemyBite(s32 *arg0) {
    s32 idx;
    s32 id;

    idx = sActiveTrackId[*arg0];
    if (idx >= 0) {
        id = *(s16 *)((u8 *)arg0 + 0x206) >= 2 ? sBossSnd6C4[idx] : sBossSnd6A4[idx];
        sndFxPlay3DAtten(id, (f32 *)((u8 *)arg0 + 0x34), 0xB4, 0x4B);
    }
}
#pragma pop

/* ===== auto/text_8009E108.c ===== */
#pragma push
#pragma exceptions on



static inline s32 fn_8009E108_load(void) {
    if (gBossType > 0) {
        switch (gBossType) {
        case 0x29:
            sSpeechNameBuf[0xE] = 0;
            strcat(sSpeechNameBuf, "B");
            break;
        case 0x25:
            sSpeechNameBuf[0xE] = 0;
            strcat(sSpeechNameBuf, "D");
            break;
        case 0x24:
            sSpeechNameBuf[0xE] = 0;
            strcat(sSpeechNameBuf, "C");
            break;
        }
    }
    return AudioFindSound(sSpeechNameBuf, -1, 1);
}

void AudioSetupBossStreams(s32 arg0, char *name) {
    char first[32];
    char second[32];
    s32 slot = gLevelEnemyIds[arg0];
    s32 count;
    s32 variant;
    char *death = "DIE";

    if (slot >= 0) {
        if (name == NULL || *name == 0) {
            arg0 = -1;
        }
        sActiveTrackId[slot] = arg0;
        variant = 0;
        switch (slot) {
        case 29:
            sprintf(first, "GOL%c", LevelLetter(0));
            sprintf(second, "GOL%c", LevelLetter(0));
            count = 0;
            sprintf(sSpeechNameBuf, "S_GOL%cSTOMP", LevelLetter(0));
            sMusicSlot0 = AudioFindSound(sSpeechNameBuf, -1, 1);
            sprintf(sSpeechNameBuf, "S_GOL%cBORN", LevelLetter(0));
            sMusicSlot1 = AudioFindSound(sSpeechNameBuf, -1, 1);
            sprintf(sSpeechNameBuf, "S_GOL%cSWING", LevelLetter(0));
            sMusicSlot2 = AudioFindSound(sSpeechNameBuf, -1, 1);
            death = "KILL";
            break;
        case 0:
        case 3:
        case 6:
        case 9:
        case 12:
        case 15:
        case 18:
        case 21:
        case 22:
        case 28:
        default:
            strcpy(first, name);
            strcpy(second, name);
            count = 0;
            if (slot != 0x1D) {
                variant = 1;
            }
            break;
        case 1:
        case 2:
        case 4:
        case 5:
        case 7:
        case 8:
        case 10:
        case 11:
        case 13:
        case 14:
        case 16:
        case 17:
        case 19:
        case 20:
        case 23:
        case 24:
        case 25:
        case 26:
            if (gLevelEnemyVariant[arg0] >= 10 || gBossType >= 0) {
                sprintf(first, "%s2", name);
                sprintf(second, "%s2", name);
                count = 2;
            } else {
                sprintf(first, "%s1", name);
                sprintf(second, "%s2", name);
                count = 1;
            }
            if (slot == 2 || slot == 8 || slot == 0x13 || slot == 0x11 || slot == 0x18 || slot == 0x19) {
                variant = 1;
            } else if (slot == 0xB) {
                variant = 2;
            }
            break;

        case 27:
            sprintf(first, "%s1", name);
            sprintf(second, "%s1", name);
            count = 0;
            break;
        }

        sprintf(sSpeechNameBuf, "S_%s%sCLOSE", first, death);
        sBossSnd564[arg0] = fn_8009E108_load();
        sprintf(sSpeechNameBuf, "S_%s%sCLOSE", second, death);
        sBossSnd584[arg0] = fn_8009E108_load();
        sprintf(sSpeechNameBuf, "S_%s%sFAR", first, death);
        sBossSnd5A4[arg0] = fn_8009E108_load();
        sprintf(sSpeechNameBuf, "S_%s%sFAR", second, death);
        sBossSnd5C4[arg0] = fn_8009E108_load();
        if (count < 2) {
            sprintf(sSpeechNameBuf, "S_%sHITCLOSE", first);
            sBossSnd5E4[arg0] = fn_8009E108_load();
            sprintf(sSpeechNameBuf, "S_%sHITFAR", first);
            sBossSnd604[arg0] = fn_8009E108_load();
        }
        if (count != 0) {
            sprintf(sSpeechNameBuf, "S_%sHIT1CLOSE", second);
            sBossSnd624[arg0] = fn_8009E108_load();
            sprintf(sSpeechNameBuf, "S_%sHIT2CLOSE", second);
            sBossSnd644[arg0] = fn_8009E108_load();
            sprintf(sSpeechNameBuf, "S_%sHIT1FAR", second);
            sBossSnd664[arg0] = fn_8009E108_load();
            sprintf(sSpeechNameBuf, "S_%sHIT2FAR", second);
            sBossSnd684[arg0] = fn_8009E108_load();
        } else {
            sprintf(sSpeechNameBuf, "S_%sHITCLOSE", second);
            sBossSnd624[arg0] = fn_8009E108_load();
            sBossSnd644[arg0] = sBossSnd624[arg0];
            sprintf(sSpeechNameBuf, "S_%sHITFAR", second);
            sBossSnd664[arg0] = fn_8009E108_load();
            sBossSnd684[arg0] = sBossSnd664[arg0];
        }
        if (variant == 2) {
            sprintf(sSpeechNameBuf, "S_%sSTRIKE", first);
            sBossSnd6A4[arg0] = fn_8009E108_load();
            sprintf(sSpeechNameBuf, "S_%sSTRIKE", second);
            sBossSnd6C4[arg0] = fn_8009E108_load();
        } else if (variant == 1) {
            sprintf(sSpeechNameBuf, "S_%sBITE", first);
            sBossSnd6A4[arg0] = fn_8009E108_load();
            sprintf(sSpeechNameBuf, "S_%sBITE", second);
            sBossSnd6C4[arg0] = fn_8009E108_load();
        }
    }
}
#pragma pop

/* ===== auto/text_8009EDF0.c ===== */
#pragma push
/* Functions from 0x8009EDF0 to 0x8009EE2C, found by decomp-toolkit. */


static inline void fn_8009EDF0_Set(s32 idx, s32 val) {
    sActiveTrackId[idx] = val;
}

#pragma optimize_for_size on
void AudioClearActiveTracks(void) {
    s32 i;

    for (i = 0; i < 45; i++) {
        sActiveTrackId[i] = -1;
    }
    sMusicSlot0 = -1;
    sMusicSlot1 = -1;
    sMusicSlot2 = -1;
}
#pragma pop

/* ===== auto/text_8009EE2C.c ===== */
#pragma push
#pragma exceptions on

void AudioVolSfx(s32 arg0) {
    s32 saved = sAudioOverride;
    sAudioOverride = 1;
    if (arg0 != 0) {
        sndFxPlayEx(0x14, 0x7F, 0x7F, 1);
    } else {
        sndFxPlayEx(snd_volsfx[snd_volsfx_idx], 0x7F, 0x7F, 1);
        if (++snd_volsfx_idx >= 2) {
            snd_volsfx_idx = 0;
        }
    }
    sAudioOverride = saved;
}
#pragma pop

/* ===== auto/text_8009EEBC.c ===== */
#pragma push
#pragma exceptions on

void AudioClick(s32 arg0, s32 arg1) {
    s32 val = pantab[arg0];
    sndFxPlayEx(snd_click[arg1], val, 0x7F, 0x7D);
}
#pragma pop

/* ===== auto/text_8009EF04.c ===== */
#pragma push
void AudioClick2(s32 arg0, s32 arg1) {
    s32 val = pantab[arg0];
    sndFxPlayEx(snd_click2[arg1], val, 0x7F, 0x7D);
}
#pragma pop

/* ===== auto/text_8009EF4C.c ===== */
#pragma push
#pragma exceptions on

void AudioWeaponHitBarrel(f32 *arg0) {
    sndFxPlay3DAtten(0x3C, arg0, 0x7F, 0x78);
}
#pragma pop

/* ===== auto/text_8009EF7C.c ===== */
#pragma push
void AudioWeaponReflect(s32 arg0, f32 *arg1) {
    if (gGameTime >= 1.0 + sMusicVolPrev) {
        sndFxPlay3DAtten(0x41, arg1, 0x7F, 0x28);
        sMusicVolPrev = gGameTime;
    }
}
#pragma pop

/* ===== auto/text_8009EFCC.c ===== */
#pragma push

void AudioWalk(s32 arg0, s32 arg1, s32 arg2) {
    s32 id = snd_walk[arg1][arg2];

    sndFxPlay3DAtten(id, gPlayers[arg0].pos, 0x7F, 0x7D);
}
#pragma pop

/* ===== auto/text_8009F028.c ===== */
#pragma push
void AudioPotion(s32 arg0, f32 *arg1, s32 arg2) {
    sndFxPlay3D(snd_potion[arg2][arg0], arg1, 0x7F, 0xF);
}
#pragma pop

/* ===== auto/text_8009F06C.c ===== */
#pragma push
void AudioDamageTile(f32 *arg0, s32 arg1) {
    s32 id;

    if (arg1 < 7) {
        id = snd_hazard[gCurWorldIdx][arg1];
        if (id == 0x260027 && gBossType == 0x22) {
            id = 0x2E0009;
        }
        if (id >= 0) {
            if (id == 0x250002 || id == 0x28002E) {
                sndFxPlay3D(id, arg0, 0xB4, 0x32);
            } else {
                sndFxPlay3D(id, arg0, 0x7F, 0x32);
            }
        }
    }
}
#pragma pop

/* ===== auto/text_8009F118.c ===== */
#pragma push


void AudioPlayerXray(s32 arg0) {
    sndFxPlay3D(0x51, gPlayers[arg0].col_pos, 0x7F, 0x3C);
}
#pragma pop

/* ===== auto/text_8009F158.c ===== */
#pragma push


void AudioPlayerHalo(s32 arg0) {
    sndFxPlay3D(0x52, gPlayers[arg0].col_pos, 0xE0, 0x3C);
}
#pragma pop

/* ===== auto/text_8009F198.c ===== */
#pragma push
#pragma exceptions on



void AudioHeartBeat(s32 arg0) {
    f32 v = gPlayers[arg0].health;
    s32 snd = pantab[arg0];

    if (v <= 10.0) {
        sndFxPlayEx(0, snd, 0xCA, 9);
    } else if (v < 25.0) {
        sndFxPlayEx(0, snd, 0xB1, 9);
    } else if (v < 100.0) {
        sndFxPlayEx(0, snd, 0x98, 9);
    } else {
        sndFxPlayEx(0, snd, 0x7F, 9);
    }
}
#pragma pop

/* ===== auto/text_8009F250.c ===== */
#pragma push
void AudioPlayerDies(s32 arg0) {
    Player *p;
    s32 id;

    p = &gPlayers[arg0];
    if (p->state == 1) {
        sndFxPlay3D(1, p->pos, 0x7F, 8);
        id = snd_dievox[p->char_type];
        if (p->flags & 0x400) {
            id = 0x62;
        }
        sndFxPlay3D(id, p->pos, 0xE0, 7);
    }
}
#pragma pop

/* ===== auto/text_8009F2DC.c ===== */
#pragma push



void AudioPlayerHit(s32 arg0, s32 arg1) {
    if (gPlayers[arg0].state == 1) {
        sndFxPlay3D(snd_dmg[arg1][arg0], gPlayers[arg0].pos, 0x7F, 0x4A);
    }
}
#pragma pop

/* ===== auto/text_8009F340.c ===== */
#pragma push
s32 AudioBossKey(f32 *arg0) {
    s32 id = snd_bosskey[gCurWorldIdx];
    s32 ret = id;
    if (id >= 0) {
        ret = sndFxPlay3D(ret, arg0, 0xE0, 6);
    }
    return ret;
}
#pragma pop

/* ===== auto/text_8009F390.c ===== */
#pragma push



void AudioTurboDefense(s32 arg0) {
    sndFxPlay3D(5, gPlayers[arg0].effectpos, 0x7F, 0x13);
}
#pragma pop

/* ===== auto/text_8009F3D0.c ===== */
#pragma push



void AudioGauntletR(s32 arg0) {
    sndFxPlay3D(0x5D, gPlayers[arg0].col_pos, 0xE0, 0x28);
}
#pragma pop

/* ===== auto/text_8009F410.c ===== */
#pragma push



void AudioGauntletL(s32 arg0) {
    sndFxPlay3D(0x5C, gPlayers[arg0].col_pos, 0xE0, 0x28);
}
#pragma pop

/* ===== auto/text_8009F450.c ===== */
#pragma push



void AudioMask(s32 arg0) {
    sndFxPlay3D(0x5B, gPlayers[arg0].col_pos, 0xE0, 0x28);
}
#pragma pop

/* ===== auto/text_8009F490.c ===== */
#pragma push



void AudioHorn(s32 arg0) {
    sndFxPlay3D(0x5A, gPlayers[arg0].col_pos, 0xE0, 0x28);
}
#pragma pop

/* ===== auto/text_8009F4D0.c ===== */
#pragma push
#pragma exceptions on



void AudioPlayerBreath(s32 arg0) {
    s32 id;
    u32 flags = gPlayers[arg0].flags;
    if (flags & 0x10) {
        id = 0x47;
    } else if (flags & 0x20) {
        id = 0x48;
    } else if (flags & 0x40) {
        id = 0x49;
    } else {
        return;
    }
    sndFxPlay3D(id, gPlayers[arg0].col_pos, 0xE0, 0x28);
}
#pragma pop

/* ===== auto/text_8009F550.c ===== */
void AudioPlayerTurbo(s32 arg0, s32 arg1, s32 arg2) {
    u32 flags = gPlayers[arg0].flags;
    s32 type = gPlayers[arg0].char_type;
    f32 *slot = gPlayers[arg0].pos;

    if (flags & 0x400) {
        sndFxPlay3D(0x5F, slot, 0xE0, 0x10);
    } else {
        switch (arg1) {
        case 0:
            sndFxPlay3D(snd_turboA[type][arg2], slot, 0xE0, 0x13);
            break;
        case 1:
            sndFxPlay3D(snd_turboB[type], slot, 0xE0, 0x11);
            break;
        case 2:
            sndFxPlay3D(snd_turboC[type], slot, 0xE0, 0x10);
            break;
        }
    }
}

/* ===== auto/text_8009F638.c ===== */
#pragma push
#pragma exceptions on

void AudioPlayerEatSFX(s32 arg0) {
    s32 flags = gPlayers[arg0].atts_damagetype;

    if (flags & 0x580000) {
        sndFxPlay3DAtten(0x42, gPlayers[arg0].pos, 0x7F, 0x28);
        return;
    }
    switch (flags & 0xF) {
    case 1:
        sndFxPlay3DAtten(0x44, gPlayers[arg0].pos, 0x7F, 0x28);
        break;
    case 2:
        sndFxPlay3DAtten(0x46, gPlayers[arg0].pos, 0x7F, 0x28);
        break;
    case 3:
        sndFxPlay3DAtten(0x45, gPlayers[arg0].pos, 0x7F, 0x28);
        break;
    case 4:
        sndFxPlay3DAtten(0x43, gPlayers[arg0].pos, 0x7F, 0x28);
        break;
    default:
        sndFxPlay3DAtten(snd_throw[gPlayers[arg0].char_type], gPlayers[arg0].pos, 0x7F, 0x2A);
        break;
    }
}
#pragma pop

/* ===== auto/text_8009F748.c ===== */
#pragma push
#pragma exceptions on

#pragma push
#pragma optimize_for_size on
void AudioPlayerStolen(s32 arg0) {
    Player *p;
    s32 vol;

    p = &gPlayers[arg0];
    if (!(p->flags & 0x400) && snd_stolen[p->char_type] >= 0) {
        vol = AudioAng(p->pos);
        sndFxQueAdd(snd_stolen[p->char_type], 0xC0, vol, 0x6E, -1.0f, 1.0f);
    }
}
#pragma pop
#pragma pop

/* ===== auto/text_8009F7D8.c ===== */
#pragma push
#pragma push
#pragma optimize_for_size on
void AudioPlayerSeverePain(s32 arg0) {
    Player *p;
    s32 id;
    s32 vol;

    p = &gPlayers[arg0];
    id = snd_poison[p->char_type];
    if (id >= 0) {
        vol = AudioAng(p->pos);
        if (p->flags & 0x400) {
            id = 0x62;
        }
        sndFxQueAdd(id, 0xC0, vol, 0x42, -1.0f, 1.0f);
    }
}
#pragma pop
#pragma pop

/* ===== auto/text_8009F860.c ===== */
#pragma push



static inline Player *fn_8009F860_Player(s32 i) {
    return &gPlayers[i];
}

#pragma exceptions on
#pragma push
#pragma optimize_for_size on
void AudioPlayerEatFood(s32 arg0, s32 arg1) {
    Player *p = fn_8009F860_Player(arg0);
    s32 vol;

    if ((s32)RandInt(4) == 0) {
        if (!(p->flags & 0x400)) {
            if (snd_eat[p->char_type][arg1] >= 0) {
                vol = AudioAng(p->pos);
                sndFxQueAdd(snd_eat[p->char_type][arg1], 0xC0, vol, 0x42, -1.0f, 1.0f);
            }
        }
    } else {
        arg1 = snd_eatsfx[p->char_type];
        if (arg1 >= 0) {
            vol = AudioAng(p->pos);
            if (p->flags & 0x400) {
                arg1 = 0x61;
            }
            sndFxQueAdd(arg1, 0xC0, vol, 0x42, -1.0f, 1.0f);
        }
    }
}
#pragma pop
#pragma pop

/* ===== auto/text_8009F960.c ===== */
#pragma push
void AudioPlayerPoison(s32 arg0) {
    Player *p;
    s32 sound;
    s32 id;

    p = &gPlayers[arg0];
    if (p->state == 1 && !(p->shield_flags & 0x10000)) {
        id = sound = snd_die[p->char_type];
        if (sound >= 0) {
            if (p->flags & 0x400) {
                id = 0x60;
            }
            sndFxPlay3D(id, p->pos, 0xE0, 0x3E);
        }
    }
}
#pragma pop

/* ===== auto/text_8009F9E8.c ===== */
#pragma push
#pragma exceptions on

#pragma push
#pragma optimize_for_size on
void AudioPlayerPain(s32 arg0) {
    Player *p;
    s32 id;
    s32 vol;

    p = &gPlayers[arg0];
    if (p->state == 1) {
        vol = AudioAng(p->pos);
        id = snd_pain[p->char_type][RandInt(4)];
        if (p->flags & 0x400) {
            id = 0x60;
        }
        sndFxQueAdd(id, 0xE0, vol, 0x64, -1.0f, 1.0f);
    }
}
#pragma pop
#pragma pop

/* ===== auto/text_8009FA84.c ===== */
#pragma push
#pragma exceptions on

void AudioTimeRunsOut(void) {
    sndFxPlayHandle(0xC0085, 0xE0, 0x14);
}
#pragma pop

/* ===== auto/text_8009FAB4.c ===== */
#pragma push
void AudioGrabGold(void) {
    if (good_wiz_state <= 2) {
        sndFxQueAddEx(1, 0x10029, 0xE0, 0x7F, 2, -1.0f, 1.0f);
    }
}
#pragma pop

/* ===== auto/text_8009FB00.c ===== */
#pragma push
#pragma exceptions on

void AudioGameOver(void) {
    sndFxPlayHandle(0x1005A, 0xE0, 0x14);
}
#pragma pop

/* ===== auto/text_8009FB30.c ===== */
#pragma push
s32 AudioSecretChar(void) {
    s32 id = 0x3B0025;

    if (good_wiz_state <= 2) {
        sndFxQueAddEx(1, id, 0xE0, 0x7F, 2, -1.0f, 1.0f);
    }
    return 0x3B0025;
}
#pragma pop

/* ===== auto/text_8009FB84.c ===== */
#pragma push
void DoAudioTallySFX(s32 arg0) {
    if (arg0 < 0 || arg0 > 10) {
        return;
    }
    sndFxPlayHandle(snd_count[arg0], 0xE0, arg0 + 0x15);
}
#pragma pop

/* ===== auto/text_8009FBD4.c ===== */
#pragma push
#pragma exceptions on

void AudioNumRunesFound(s32 arg0) {
    s32 id;

    if (arg0 > 0) {
        if (arg0 == 1) {
            if (good_wiz_state <= 2) {
                sndFxQueAddEx(1, 0x10030, 0xE0, 0x7F, 2, -1.0f, -1.0f);
            }
        } else if (arg0 <= 0xC) {
            id = snd_rune[arg0 - 2];
            if (good_wiz_state <= 2) {
                sndFxQueAddEx(1, id, 0xE0, 0x7F, 2, -1.0f, -1.0f);
            }
            if (good_wiz_state <= 2) {
                sndFxQueAddEx(1, 0x10031, 0xE0, 0x7F, 2, -1.0f, -1.0f);
            }
        }
    }
}
#pragma pop

/* ===== auto/text_8009FCA8.c ===== */
#pragma push
#pragma exceptions on

void AudioCountDown(s32 arg0) {
    s32 id;
    s32 snd;

    snd = id = snd_tally[gNextLevelWorld];
    if (id >= 0) {
        if (arg0 != 0) {
            if (AudioSoundExists(snd) == 0) {
                sndFxPlay3DTracked(snd, 0, 0xE0, 0x7B);
            }
        } else if (AudioSoundExists(snd) != 0) {
            AudioKillBySound(snd);
        }
    }
}
#pragma pop

/* ===== auto/text_8009FD38.c ===== */
#pragma push

static inline s32 fn_8009FD38_inline(s32 id) {
    if (id < 0) {
        return id;
    }
    return sndFxPlayHandle(id, 0xE0, 0x1E);
}

void AudioMapDot(void) {
    s32 id = snd_mapdot[gCurWorldIdx];
    s32 ret = id;
    if (id >= 0) {
        ret = sndFxPlayHandle(ret, 0xE0, 0x1E);
    }
}
#pragma pop

/* ===== auto/text_8009FD84.c ===== */
#pragma push
#pragma exceptions on


static inline char *fn_8009FD84_GetEntry(s32 idx) {
    if (idx >= 0) {
        char *e = *(char **)(gWorldData + 0x2C) + idx * 0x18;
        if (*(s32 *)(e + 0x10) >= 0) {
            return e;
        }
    }
    return NULL;
}

void AudioEnterNextStage(void) {
    char *p = (char *)gCurLevel->audio;
    char *e = fn_8009FD84_GetEntry(*(s16 *)(p + 0x10));
    s32 id;

    if (e != NULL && *(s32 *)(p + 0x14) >= 0) {
        id = *(s32 *)(e + 0x10);
        if (good_wiz_state <= 2) {
            sndFxQueAddEx(1, id, 0xE0, 0x7F, 2, -1.0f, -1.0f);
        }
        id = gCurLevel->audio->namesnd;
        if (good_wiz_state <= 2) {
            sndFxQueAddEx(1, id, 0xE0, 0x7F, 2, -1.0f, -1.0f);
        }
    }
}
#pragma pop

/* ===== auto/text_8009FE4C.c ===== */
#pragma push
#pragma exceptions on



#pragma push
#pragma opt_propagation off
void AudioWaitToExit(s32 arg0) {
    s32 id = (gCurWorldIdx == 0xD) ? 0x30014 : 0x2000C;
    s32 player = -1;

    AudioWithName(player, arg0, id, -1, 5.0f);
}
#pragma pop
#pragma pop

/* ===== auto/text_8009FEA0.c ===== */
#pragma push
void AudioHeroicEffort(s32 arg0) {
    s32 vol = pantab[arg0];

    if (good_wiz_state <= 2) {
        sndFxQueAddEx(1, 0x10001, 0xE0, vol, 2, -1.0f, 3.0f);
    }
}
#pragma pop

/* ===== auto/text_8009FEFC.c ===== */
#pragma push
void AudioSuchBravery(s32 arg0) {
    s32 vol = pantab[arg0];

    if (good_wiz_state <= 2) {
        sndFxQueAddEx(1, 0x10000, 0xE0, vol, 2, -1.0f, 3.0f);
    }
}
#pragma pop

/* ===== auto/text_8009FF54.c ===== */
#pragma push
void AudioRuneGetCloser(f32 *arg0) {
    s32 vol = AudioAng(arg0);

    if (good_wiz_state <= 2) {
        sndFxQueAddEx(1, 0x20033, 0xE0, vol, 2, -1.0f, 3.0f);
    }
}
#pragma pop

/* ===== auto/text_8009FFA4.c ===== */
#pragma push
void AudioRuneIsNear(f32 *arg0) {
    s32 vol = AudioAng(arg0);

    if (good_wiz_state <= 2) {
        sndFxQueAddEx(1, 0x20034, 0xE0, vol, 2, -1.0f, 3.0f);
    }
}
#pragma pop

/* ===== auto/text_8009FFF4.c ===== */
#pragma push
void AudioNeedFood(s32 arg0, s32 arg1) {
    switch (arg0) {
    default:
    case 0:
        AudioWithName(-1, arg1, 0x10004, -1, 2.0f);
        break;
    case 1:
        AudioWithName(-1, arg1, 0x10005, -1, 1.0f);
        break;
    case 2:
        AudioWithName(-1, arg1, 0x10003, -1, 1.0f);
        break;
    case 3:
        AudioWithName(-1, arg1, 0x20000, -1, 0.5f);
        break;
    }
}
#pragma pop

/* ===== auto/text_800A00A0.c ===== */
#pragma push
void AudioWelcome(s32 arg0, s32 arg1) {
    s32 vol = pantab[arg0];

    if (arg1 != 0) {
        AudioWithName(0xC0084, arg0, -1, -1, 10.0f);
    } else if (good_wiz_state <= 2) {
        sndFxQueAddEx(1, 0xC0084, 0xE0, vol, 2, -1.0f, 10.0f);
    }
}
#pragma pop

/* ===== auto/text_800A0124.c ===== */
#pragma push
void AudioWelcomeBack(s32 arg0, s32 arg1) {
    s32 vol = pantab[arg0];

    if (arg1 != 0) {
        AudioWithName(0xC0083, arg0, -1, -1, 10.0f);
    } else if (good_wiz_state <= 2) {
        sndFxQueAddEx(1, 0xC0083, 0xE0, vol, 2, -1.0f, 10.0f);
    }
}
#pragma pop

/* ===== auto/text_800A01A8.c ===== */
#pragma push
static inline f32 fn_800A01A8_play(s32 id, s32 vol, f32 f) {
    if (good_wiz_state > 2) {
        return 0.0f;
    }
    return sndFxQueAddEx(1, id, 0xE0, vol, 2, -1.0f, f);
}

void AudioWithName(s32 arg0, s32 arg1, s32 arg2, s32 arg3, f32 f) {
    s32 type;
    s32 kind;
    s32 vol;
    s32 id1;
    s32 id2;
    
    vol = pantab[arg1];
    type = gPlayers[arg1].character;
    kind = gPlayers[arg1].class_id;
    if (gPlayers[arg1].flags & 0x400) {
        id1 = -1;
        id2 = (arg0 != -1) ? 0x1002A : 0x1002B;
    } else if (sCurSelectTrack != 0) {
        id1 = (arg0 != -1) ? sNameE[kind] : sNameF[kind];
        id2 = (arg0 != -1) ? sNameG[kind][type] : sNameH[kind][type];
    } else {
        id1 = (arg0 != -1) ? sNameA[kind] : sNameB[kind];
        id2 = (arg0 != -1) ? sNameC[kind][type] : sNameD[kind][type];
    }

    if (arg0 >= 0) {
        f = fn_800A01A8_play(arg0, vol, f);
        if (f) {
            f = -1.0f;
        } else {
            return;
        }
    }
    if (id1 >= 0) {
        f = fn_800A01A8_play(id1, vol, f);
        if (f) {
            f = -1.0f;
        } else {
            return;
        }
    }
    if (id2 >= 0) {
        f = fn_800A01A8_play(id2, vol, f);
        if (f) {
            f = -1.0f;
        } else {
            return;
        }
    }
    if (arg2 >= 0) {
        f = fn_800A01A8_play(arg2, vol, f);
        if (f) {
            f = -1.0f;
        } else {
            return;
        }
    }
    if (arg3 >= 0) {
        fn_800A01A8_play(arg3, vol, f);
    }
}
#pragma pop

/* ===== auto/text_800A0490.c ===== */
#pragma push


#pragma optimize_for_size on
void InitNameAudio(void) {
    s32 i;
    s32 j;

    for (i = 0; i < 4; i++) {
        for (j = 0; j < 16; j++) {
            sprintf(sSpeechNameBuf, "S_%s%s1", player_color_uc[i], player_desc_uc[j]);
            sNameC[i][j] = AudioFindSound(sSpeechNameBuf, -1, 1);
            sprintf(sSpeechNameBuf, "S_%s%s2", player_color_uc[i], player_desc_uc[j]);
            sNameD[i][j] = AudioFindSound(sSpeechNameBuf, -1, 1);
        }
        sNameA[i] = -1;
        sNameB[i] = -1;
    }
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 16; j++) {
            sprintf(sSpeechNameBuf, "S_%s%s1S", player_color_uc[i], player_desc_uc[j]);
            sNameG[i][j] = AudioFindSound(sSpeechNameBuf, -1, 1);
            sprintf(sSpeechNameBuf, "S_%s%s2S", player_color_uc[i], player_desc_uc[j]);
            sNameH[i][j] = AudioFindSound(sSpeechNameBuf, -1, 1);
        }
        sNameE[i] = -1;
        sNameF[i] = -1;
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800A065C.c ===== */
#pragma push
void AudioFootstep(s32 arg0) {
    s32 id;

    if (arg0 == 0) {
        id = 0x19;
    } else {
        id = (arg0 & 1) ? 0x18 : 0x17;
    }
    sndFxPlay3D(id, 0, 0x7F, 4);
}
#pragma pop

/* ===== auto/text_800A06B0.c ===== */
#pragma push

#pragma optimize_for_size on
void AudioAmbientUpdate(void) {
    s32 state;
    s32 i;
    s32 j;
    s32 k;
    s32 h;

    state = 0;
    for (i = 0; i < 4; i++) {
        if (gPlayers[i].state == 1 && gPlayers[i].hourglass_flag != 0) {
            for (j = 0; j < 4; j++) {
                if (SandglassBlit[j] != 0) {
                    mbBlitInit3414(SandglassBlit[j], 0);
                }
            }
            for (k = 0; k < 11; k++) {
                if (gPlayers[i].powerup[k].specialflags & 8) {
                    modify_sandglass(xray_time_total, gPlayers[i].powerup[k].timeleft);
                    break;
                }
            }
            state = 2;
            break;
        }
    }
    if (state != 0) {
        if (AudioSoundExists(0x53) == 0) {
            if (state == 1) {
                sndFxPlay3DTracked(0x53, NULL, 0x7F, 0x71);
            } else {
                sndFxPlay3DTracked(0x53, gPlayers[i].col_pos, 0x7F, 0x71);
            }
        }
        h = AudioMaskByEvent(0x71);
        if (h != 0) {
            AudioSetTrackPan(h, state == 1 ? AudioAng(NULL) : AudioAng(gPlayers[i].col_pos));
        }
    } else {
        if (gCurWorldIdx != 0xC) {
            for (j = 0; j < 4; j++) {
                if (SandglassBlit[j] != 0) {
                    mbBlitInit3414(SandglassBlit[j], 1);
                }
            }
        }
        AudioKillBySound(0x53);
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800A0894.c ===== */
#pragma push
void AudioStopAll(void) {
    AudioKillMask();
}
#pragma pop

/* ===== auto/text_800A08B4.c ===== */
#pragma push

s32 AudioSecretProc(s32 arg0, f32* arg1, s32 arg2, s32 *arg3, s32 *arg4, f32 farg0) {
    f32 f;
    s32 result;
    s32 vol;
    s32 pan;
    s32 n;
    f32 scale;

    if (arg0 < 0) {
        return 0;
    }
    scale = 224.0f * farg0;
    vol = scale * gCurLevel->soundvol;
    if (sumnerSpeechActive() != 0 || gTriggerCameraState != 0 || time_stop_active != 0) {
        vol = 0x10;
    }
    pan = 0x70;
    if (gGameMode != 0x4014 && gGameMode != 0x400C && wave_end_state == 0) {
        if (vol < 0) {
            vol = 0;
        }
        if (gCurWorldIdx == 0xC && gCurLevelIdx == 0) {
            vol *= 4;
            if (vol < 0x40) {
                n = 0x40;
            } else if (vol > 0xFF) {
                n = 0xFF;
            } else {
                n = vol;
            }
            vol = n;
        }
        if (arg2 & 2) {
            pan = 3;
        }
        result = 1;
        if (*arg4 != 0 && !(*arg4 & AudioMaskBySound(arg0))) {
            *arg4 = 0;
        }
        if (*arg4 == 0) {
            if (*arg3 == 0) {
                *arg3 = sndFxPlay3DTracked(arg0, arg1, vol, pan);
                result = 3;
            }
            if (*arg3 != 0) {
                *arg4 = AudioMaskByInstance(*arg3);
                if (*arg4 & (*arg4 - 1)) {
                    FatalErrorf("ITEM-SOUND 0x%08x TID %d **BAD** TRACK %08x\n", arg0, *arg3, *arg4);
                }
                result = 2;
            }
        }
        if (*arg4 != 0) {
            arg0 = AudioAng(arg1);
            AudioSetTrackVolSfx(*arg4, vol);
            AudioSetTrackPan(*arg4, arg0);
        }
        if (arg2 & 1) {
            f = 1.0 - 0.5 * farg0;
            (void)1.0;
            scale = 0.5f;
            sMusicFadeCur = gGameTime + scale;
            if (f < 0.0) {
                f = 0.0f;
            } else if (f < 0.2) {
                f = 0.2f;
            } else if (f > 1.0) {
                f = 1.0f;
            }
            sMusicVolScale = f;
        }
        return result;
    }
    *arg3 = 0;
    *arg4 = 0;
    AudioKillBySound(arg0);
    return 0;
}
#pragma pop

/* ===== auto/text_800A0B24.c ===== */
#pragma push
void AudioPlayEvt101IfIdle(f32* arg0) {
    if (AudioSoundExists(0x65) == 0) {
        sndFxPlay3D(0x65, arg0, 0x7F, 0x16);
    }
}
#pragma pop

/* ===== auto/text_800A0B70.c ===== */
#pragma push

void AudioPlayEvt101(f32* arg0) {
    sndFxPlay3D(0x65, arg0, 0x7F, 0x16);
}
#pragma pop

/* ===== auto/text_800A0BA0.c ===== */
#pragma push

void AudioPlayEvt104(f32* arg0) {
    sndFxPlay3D(0x68, arg0, 0xE0, 0xC);
}
#pragma pop

/* ===== auto/text_800A0BD0.c ===== */
#pragma push

void AudioPlayEvt103(f32* arg0) {
    sndFxPlay3D(0x67, arg0, 0xE0, 0xD);
}
#pragma pop

/* ===== auto/text_800A0C00.c ===== */
#pragma push
void AudioPlayEvt102(void) {

    AudioKillBySound(0x66);
}
#pragma pop

/* ===== auto/text_800A0C24.c ===== */
#pragma push
#pragma push
#pragma optimize_for_size on
void AudioPlayEvt102Follow(f32* arg0) {
    s32 p;

    if (AudioSoundExists(0x66) == 0) {
        sndFxPlay3DTracked(0x66, arg0, 0x7F, 0x6F);
    }
    p = AudioMaskByEvent(0x6F);
    if (p != 0) {
        AudioSetTrackPan(p, AudioAng(arg0));
    }
}
#pragma pop
#pragma pop

/* ===== auto/text_800A0C94.c ===== */
#pragma push
#pragma optimize_for_size on
void AudioBuildStreamName(char *arg0, s32 arg1) {
    sprintf(sStreamNameBuf, "%s", arg0);
    strcat(sStreamNameBuf, ".ads");
    AudioStreamPlay(sAudioVolMusic & 0xFFFF, 0, arg1);
}
#pragma pop

/* ===== auto/text_800A0CF8.c ===== */
#pragma push
/* Functions from 0x800A0CF8 to 0x800A0D44, found by decomp-toolkit. */

void AudioClampMusicVol(f32 farg0, f32 farg1) {

    sMusicFadeCur = gGameTime + farg0;
    if (farg1 < 0.0) {
        farg1 = 0.0f;
    } else if (farg1 < 0.2) {
        farg1 = 0.2f;
    } else if (farg1 > 1.0) {
        farg1 = 1.0f;
    }
    sMusicVolScale = farg1;
}
#pragma pop

/* ===== auto/text_800A0D44.c ===== */
#pragma push

void AudioSetEvt1(s32 arg0) {
    s32 temp = AudioMaskByEvent(1);

    if (temp != 0) {
        AudioSetTrackVolMusic(temp, arg0);
    }
}
#pragma pop

/* ===== auto/text_800A0D84.c ===== */
#pragma push

void AudioStopMusicA(void) {
    AudioKillByEvent(1);
}
#pragma pop

/* ===== auto/text_800A0DA8.c ===== */
#pragma push

#pragma optimize_for_size on
void ShopMusicStart(void) {
    s8 c;
    s32 h;

    AudioKillBySound(0xC0000);
    if (sSelectStreamHandle >= 0) {
        AudioStreamStop();
    }
    sSelectStreamHandle = -1;
    sSelectStreamState = -1;
    c = LevelLetter(0);
    if (c >= 0x4C) {
        c = 0x41;
    }
    sprintf(sSpeechNameBuf, "SHOP_%c", c);
    AudioRegisterNameBanks(sSpeechNameBuf, 0);
    sprintf(sSpeechNameBuf, "S_SHOP_%c", c);
    if ((h = AudioFindSound(sSpeechNameBuf, -1, 1)) >= 0) {
        sndFxPlayHandle(h, sAudioVolMusic, 1);
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800A0E70.c ===== */
#pragma push
void AudioStopMusicB(void) {
    AudioKillByEvent(1);
}
#pragma pop

/* ===== auto/text_800A0E94.c ===== */
#pragma push
#pragma optimize_for_size on
void MapMusicStart(void) {
    s8 c = LevelLetter(0);
    s32 h;

    AudioKillBySound(0xC0000);
    if (sSelectStreamHandle >= 0) {
        AudioStreamStop();
    }
    sSelectStreamHandle = -1;
    sSelectStreamState = -1;
    if (c != 0x53 && c != 0x4C) {
        sprintf(sSpeechNameBuf, "MAP_%c", c);
        AudioRegisterNameBanks(sSpeechNameBuf, 0);
        sprintf(sSpeechNameBuf, "S_MAP_%c", LevelLetter(0));
        if ((h = AudioFindSound(sSpeechNameBuf, -1, 1)) >= 0) {
            sndFxPlayHandle(h, sAudioVolMusic, 1);
        }
    }
}
#pragma pop

/* ===== auto/text_800A0F64.c ===== */
#pragma push
void AudioSelect(s32 arg0) {
    if (sCurSelectTrack != arg0) {
        if (sCurSelectTrack == 0) {
            AudioRegisterNameBanks("SELECT", 0);
        }
        switch (arg0) {
        case 1:
            sndFxPlayHandle(0xC0000, sAudioVolMusic, 1);
            break;
        case 0:
        default:
            AudioKillBySound(0xC0000);
            break;
        }
        sCurSelectTrack = arg0;
    }
}
#pragma pop

/* ===== auto/text_800A0FDC.c ===== */
#pragma push
void AudioMusicVolUpdate(void) {
    f32 temp_f1;
    s32 temp_r0;
    s32 var_r4;

    if ((AudioIsActive() != 0) && ((s32) sSelectStreamHandle >= 0)) {
        AudioSetupLevelStreams();
        if (((s32) sMusicSubState == 1) && ((s32) sMusicSubIndex != (s32) sSelectStreamState) && ((gCurLevel->audio)->nareas > 1)) {
            var_r4 = sCurMusicVol;
            if ((s32) sCurMusicVol > 3) {
                var_r4 -= 3;
            }
        } else if (gGameTime < sMusicFadeCur) {
            var_r4 = (s32) ((f32) sAudioVolMusic * sMusicVolScale);
        } else {
            var_r4 = sAudioVolMusic;
        }
        if (var_r4 != (s32) sCurMusicVol) {
            temp_r0 = var_r4 - sCurMusicVol;
            if (temp_r0 > 8) {
                var_r4 = sCurMusicVol + 8;
            }
            if (temp_r0 < -8) {
                var_r4 = sCurMusicVol - 8;
            }
            sCurMusicVol = var_r4;
            temp_f1 = (f32) var_r4;
            AudioDeferSlot((s32) (temp_f1 * gCurLevel->musicvol), temp_f1);
        }
    }
}
#pragma pop

/* ===== auto/text_800A110C.c ===== */
#pragma push

void AudioStopSelect(void) {
    if (sSelectStreamHandle >= 0) {
        AudioStreamStop();
    }
    sSelectStreamHandle = -1;
    sSelectStreamState = -1;
}
#pragma pop

/* ===== auto/text_800A1144.c ===== */
#pragma push

#pragma optimize_for_size on
void BGMusicStart(void) {
    s32 val = (gCurWorldIdx << 8) | (gCurLevelIdx & 0xFF);

    while (sndFxUpdate(1)) {
        serve_busy(-1);
    }
    sndFxResetVoices();
    sCurSelectTrack = 0;
    AudioRegisterNameBanks((char*)gCurLevel->audio, 0);
    sSelectStreamHandle = val;
    sCurMusicVol = sAudioVolMusic;
    sSelectStreamState = 0;
    sMusicFadeCur = 0.0f;
    sMusicSubIndex = 0;
    sMusicSubState = 0;
    sMusicVolPrev = 0.0f;
    sMusicStreamPart = 0;
    AudioSetupLevelStreams();
    AudioBuildMusicName();
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800A11E4.c ===== */
#pragma push


extern char player_desc_uc[][4]; // character class names
void AudioRegisterNameBanks(char *arg0, s32 arg1) {
    char buf[16];
    s32 i;
    s32 mode = arg1 ? 2 : 1;
    Player* p;

    if (arg1 == 0) {
        sndFxQueEmpty();
    }
    for (i = 0; i < 4; i++) {
        p = (Player*)((u8*)gPlayers + i * sizeof(Player));
        if (p->state != 0 && p->state != 2) {
            sprintf(buf, "PLAYER%d", i + 1);
            AudioBankLoadName(buf, player_desc_uc[p->char_type], mode);
        }
    }
    AudioBankLoadName("LEVELS", arg0, mode);
    if (gCurWorldIdx == 0xD) {
        AudioBankLoadName("VOICE2", "TOWAMB", mode);
    } else {
        AudioBankLoadName("VOICE2", "VOICE2", mode);
    }
    if (arg1 == 0) {
        while (AudioSysUpdate(1) != 0) {
            serve_busy(-1);
        }
    }
}
#pragma pop

/* ===== auto/text_800A1308.c ===== */
#pragma push
#pragma optimize_for_size on
void AudioSetupLevelStreams(void) {
    s32 err = 0;
    s32 track;
    s32 last = 0;
    s32 sel;
    s32 req;
    char buf[16];

    if (sndSysFrameCallback() != 0) {
        if (sMusicSubIndex == sSelectStreamState || sMusicSubState < 1 || (sMusicSubState < 2 && sCurMusicVol > 3)) {
            return;
        }
        if (gCurLevel->audio->nareas <= 1) {
            sMusicSubIndex = 0;
            sMusicSubState = 0;
            return;
        }
    }
    if (gCurLevel->audio != NULL && sAudioMute == 0) {
        req = sMusicSubIndex;
        sel = req;
        if (req < 0) {
            sel = 0;
        }
        if (sel >= gCurLevel->audio->nareas) {
            sel = gCurLevel->audio->nareas - 1;
        }
        if (sel != sSelectStreamState) {
            sMusicStreamPart = 0;
        }
        if (sel != sSelectStreamState || sMusicStreamPart != sMusicLastStreamPart) {
            sMusicRepeat = 0;
        } else {
            sMusicRepeat++;
        }
        sSelectStreamState = sel;
        sMusicLastStreamPart = sMusicStreamPart;
        track = gCurLevel->audio->stereo;
        if (gCurLevel->audio->nareas == 1) {
            sprintf(buf, "%s", gCurLevel->audio->stream);
        } else {
            sprintf(buf, "%s%c", gCurLevel->audio->stream, letter[sSelectStreamState]);
        }
        if (gCurLevel->audio->nparts[sSelectStreamState] > 1) {
            sprintf(sSpeechNameBuf, "%s_%d", buf, sMusicStreamPart + 1);
        } else {
            strcpy(sSpeechNameBuf, buf);
        }
        strcat(sSpeechNameBuf, ".ads");
        if (sMusicStreamPart + 1 == gCurLevel->audio->nparts[sSelectStreamState]) {
            last = 1;
        }
        if (last != 0 && gCurLevel->audio->nareas == 1) {
            last = 2;
        }
        if (FileExists("streams", sSpeechNameBuf) == 0) {
            ErrorPrintf("Audio stream does not exist: %s", sSpeechNameBuf);
            err = -1;
        } else {
            sprintf(sStreamNameBuf, "%s", sSpeechNameBuf);
            sMusicSubState = 0;
            if (AudioStreamPlay((u16)(s32)(sCurMusicVol * gCurLevel->musicvol), last, track) < 0) {
                ErrorPrintf("Audio stream won't play: %s", sSpeechNameBuf);
                err = -2;
            }
        }
        if (err != 0) {
            AudioStreamStop();
            if (last != 0) {
                sndSysSetBit0(1);
            } else {
                sMusicStreamPart++;
                sndSysSetBit0(0);
            }
        }
    }
}
#pragma pop

/* ===== auto/text_800A1614.c ===== */
#pragma push


static inline void fn_800A1614_Format(char *buf, char *name, const char *star, const char *a, const char *b) {
    if (*name == '*') {
        sprintf(buf, star, name + 1);
    } else if (gCurLevel->bosstype >= 0) {
        sprintf(buf, a, name, LevelLetter(0));
    } else {
        sprintf(buf, b, name, LevelLetter(0));
    }
}

#pragma optimize_for_size on
void AudioBuildMusicName(void) {
    u32 i;
    ElevSound best = sElevPairNone;
    s32 a;
    s32 b;

    for (i = 0; i < 6; i++) {
        fn_800A1614_Format(sSpeechNameBuf, elev_desc[i], "S_%sROTATE", "S_ELV%s%cB", "S_ELV%s%c");
        elev_sound[i].move = AudioFindSound(sSpeechNameBuf, -1, 0);
        if (elev_sound[i].move >= 0) {
            fn_800A1614_Format(sSpeechNameBuf, elev_desc[i], "S_%sSTOP", "S_ELV%sSTP%cB", "S_ELV%sSTP%c");
            elev_sound[i].stop = AudioFindSound(sSpeechNameBuf, -1, 0);
            if (best.move < 0 && (a = elev_sound[i].move) >= 0 && (b = elev_sound[i].stop) >= 0) {
                best.move = a;
                best.stop = b;
            }
        }
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800A17D4.c ===== */
#pragma push
void AudioSelectReset(void) {
    sndFxResetVoices();
    sCurSelectTrack = 0;
}
#pragma pop

/* ===== auto/text_800A17FC.c ===== */
#pragma push
#pragma optimize_for_size on
void AudioInit(void) {
    s32 i;

    sAudioInitFlag = 0;
    audio_init();
    InitNameAudio();
    for (i = 0; i < 45; i++) {
        sActiveTrackId[i] = -1;
    }
    sMusicSlot0 = -1;
    sMusicSlot1 = -1;
    sMusicSlot2 = -1;
}
#pragma pop


/* .sdata */
s32 sSelectStreamHandle = -1;
s32 sSelectStreamState = -1;
f32 sMusicVolScale = 0.5f;
s32 snd_click2[2] = {11, 12};
s32 snd_click[2] = {24, 23};
s32 snd_volsfx[2] = {0, 38};
s32 sMusicSlot0 = -1;
s32 sMusicSlot1 = -1;
s32 sMusicSlot2 = -1;

/* .sbss (emitted in reverse definition order) */
s32 sVoiceRotIdxA;
s32 sVoiceRotIdxB;
u32 snd_volsfx_idx;
f32 sMusicFadeCur;
s32 sCurMusicVol;
s32 sCurSelectTrack;
f32 sMusicVolPrev;
