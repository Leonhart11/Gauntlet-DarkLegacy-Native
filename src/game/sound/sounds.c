#include "common.h"
#include "game/sound/sounds.h"
/* Game sound and speech triggers: Xbox SOUNDS.OBJ. .text 0x8009C32C..0x800A1864
 * (splits.txt). */
#include "game/sndid.h"
#include "game/game/player.h"
#include "game/leveldata.h"
#include "game/ps2/ml_error.h"
#include "game/ps2/ml_fmath.h"
#include "game/sys/ml_mem.h"
#include "game/sys/main.h"
#include "game/mb/mb_blit.h"
#include "game/audio/soundmgr.h"
#include "game/audio/sndfx.h"
#include "game/world/tower.h"
#include "game/world/gauntworld.h"
#include "game/world/items.h"
#include "game/game/clock.h"
#include "game/boss/boss.h"
#include "game/boss/bosscam.h"
#include "game/ui/auxscreen.h"
#include "game/game/gamemain.h"
#include "game/crt/vsprintf.h"
#include "game/enemy/enemy.h"

/* Xbox struct audio_data (0x3C), field for field; gCurLevel->audio. */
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


/* defined below */
void AudioWithName(s32, s32, s32, s32, f32);
void AudioRegisterNameBanks(char*, s32);
void AudioSetupLevelStreams(void);
void AudioBuildMusicName(void);
void InitNameAudio(void);

/* This unit's .bss, 0x8028B5D0..0x8028BCB8, in this order (sBossSndNNN:
 * NNN is the offset in it). elev_sound is an Xbox SOUNDS.OBJ name. */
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

/* sndfx.c defines these (sndfx.h leaves them out). sndFxPlay3D and
 * sndFxPlay3DAtten return u16 there, but declared u16 here their callers
 * gain a zero-extension (clrlwi); AudioSetTrackPan takes a u16 pan, declared
 * u16 here its callers change the same way. */
extern s32 sndFxPlay3D(s32, f32*, s32, s32);
extern s32 sndFxPlay3DAtten(s32, f32*, s32, s32);
extern s32 AudioSetTrackPan(u32, s32);
extern char* strcat(char*, const char*);
extern char* strcpy(char*, const char*);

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


void AudioPlay3DSel(s32 id, s32 vol, f32 *pos, s32 atten) {
    if (atten != 0) {
        sndFxPlay3DAtten(id, pos, vol, 0xF);
    } else {
        sndFxPlay3D(id, pos, vol, 0xF);
    }
}


void AudioMissedRune(void) {
    s32 id = snd_missed_rune[sVoiceRotIdxA];

    if (++sVoiceRotIdxA >= 4) {
        sVoiceRotIdxA = 0;
    }
    if (good_wiz_state <= 2) {
        AudioAnyQueAdd4(1, id, 0xE0, 0x7F, 2, -1.0f, 0.5f);
    }
}

void AudioMissedLegend(void) {
    s32 id = snd_missed_legend[sVoiceRotIdxB];

    if (++sVoiceRotIdxB >= 4) {
        sVoiceRotIdxB = 0;
    }
    if (good_wiz_state <= 2) {
        AudioAnyQueAdd4(1, id, 0xE0, 0x7F, 2, -1.0f, 0.5f);
    }
}


void AudioTowerFX(s32 event) {
    s32 id = -1;

    switch (event) {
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

s32 AudioRuneSpeech(s32 rune) {
    s32 speechId;

    speechId = -1;
    switch (rune) {
    case 0:
        speechId = 0xE00A4;
        break;
    case 13:
        speechId = 0xE00A8;
        break;
    case 36:
        speechId = 0xE00A7;
        break;
    case 25:
        speechId = 0xE00A5;
        break;
    case 26:
        speechId = 0xE00A6;
        break;
    }
    if (speechId >= 0) {
        AudioAnyQueAdd4(1, speechId, 0xE0, 0x7F, 2, -1.0f, 10.0f);
    }
    return speechId;
}


s32 AudioGargSpeech(s32 idx) {
    u32 id = garg_sidx[idx];

    if ((s32)id >= 0) {
        AudioAnyQueAdd4(1, id, 0xE0, 0x7F, 2, -1.0f, 10.0f);
    }
    return id;
}

s32 AudioCrystalSpeech(s32 idx) {
    u32 id = crystal_sidx[idx];

    if ((s32)id >= 0) {
        AudioAnyQueAdd4(1, id, 0xE0, 0x7F, 2, -1.0f, 10.0f);
    }
    return id;
}

void AudioShardSpeech(s32 idx) {
    s32 id = -1;

    if (idx < 9) {
        id = shard_sidx[idx];
    } else if (idx == 15) {
        id = 0xE00AC;
    } else if (idx == 16) {
        id = 0x3000B;
    }
    if (id >= 0) {
        AudioAnyQueAdd4(1, id, 0xE0, 0x7F, 2, -1.0f, 10.0f);
    }
}


void AudioGoodWizard(s32 bossType, s32 idx) {
    u32 id;

    bossType -= 0x22;
    id = gwiz_sidx[bossType][idx];
    if ((s32)id >= 0) {
        AudioAnyQueAdd4(1, id, 0xE0, 0x7F, 2, -1.0f, 10.0f);
    }
}

void AudioGeneratorDamaged(f32 *pos, s32 etype) {
    s32 id = snd_gendam[gCurWorldIdx];
    if (gCurWorldIdx == 0xA && etype == 0x18) {
        id = 0x2C0024;
    }
    sndFxPlay3DAtten(id, pos, 0xB4, 0x5B);
}

void AudioGeneratorDies(f32 *pos, s32 etype) {
    s32 id = snd_genkill[gCurWorldIdx];
    if (gCurWorldIdx == 0xA && etype == 0x18) {
        id = 0x2C0025;
    }
    if (gBossType < 0 && id >= 0) {
        sndFxPlay3DAtten(id, pos, 0x7F, 0x51);
    }
}

s32 AudioWorldHitPlyr(f32 *pos) {
    s32 id = snd_minecar_hit[gCurWorldIdx];
    s32 ret = id;

    if (id >= 0) {
        ret = sndFxPlay3DAtten(ret, pos, 0x7F, 0x64);
    }
    return ret;
}

s32 AudioWorldExplosion(f32 *pos) {
    s32 id = snd_minecar_explo[gCurWorldIdx];
    s32 ret = id;
    if (id >= 0) {
        ret = sndFxPlay3DAtten(ret, pos, 0x7F, 0x65);
    }
    return ret;
}


void AudioExplodeWall(f32 *pos, s32 health) {
    if (health > 0) {
        s32 idx = gCurLevel->audio->hitsnd;
        if (idx >= 0) {
            sound_data *e = (sound_data *)((char *)gWorldData->sounds + idx * 0x18);
            if ((s32)e->idx >= 0) {
                s32 vol = *(s16 *)&e->vol ? *(s16 *)&e->vol : 0xE0;
                s32 pitch = *(s16 *)&e->pri ? *(s16 *)&e->pri : 0x7E;
                sndFxPlay3DAtten((s32)e->idx, pos, vol, pitch);
            }
        }
    } else {
        sndFxPlay3DAtten(0x2E, pos, 0x7F, 0x18);
    }
}

s32 AudioTransport(f32 *pos) {
    s32 id = snd_transport[gCurWorldIdx];
    s32 ret = id;

    if (id >= 0) {
        ret = sndFxPlay3DAtten(ret, pos, 0x7F, 0x44);
    }
    return ret;
}


void AudioLegendItem(s32 stage, f32 *pos) {
    s32 i = gCurWorldIdx - 1;

    switch (stage) {
    case 0:
        sndFxPlay3D(0x64, pos, 0xE0, 0xA);
        break;
    case 1:
        sndFxPlay3D(legend_snd1[i], pos, 0xE0, 0xA);
        break;
    case 2:
        sndFxPlay3D(legend_snd2[i], pos, 0xE0, 0xA);
        break;
    case 3:
        AudioKillBySound(legend_snd2[i]);
        sndFxPlay3D(legend_snd3[i], pos, 0xE0, 0xA);
        break;
    case 4:
        sndFxPlay3D(legend_snd4[i], pos, 0xE0, 0xA);
        break;
    }
}

void AudioExp(s32 player, s32 delta) {
    if (delta > 0) {
        AudioWithName(-1, player, 0x20010, 0x1003D, 3.0f);
    } else if (delta < 0) {
        AudioWithName(-1, player, 0x1003E, -1, 3.0f);
    }
}


void AudioHelp(s32 player, s32 id, s32 id2) {
    s32 vol = pantab[player];
    f32 f;

    if (num_joined_players <= 1) {
        switch (id) {
        case 0x1003D:
        case 0x2002C:
            f = 4.0f;
            if (id == 0x1003D) {
                f = 1.0f;
            }
            AudioWithName(-1, player, 0x20010, id, f);
            break;
        case 0x2000F:
            AudioWithName(-1, player, id, id2, 5.0f);
            break;
        case 0x1002C:
            AudioWithName(-1, player, id, id2, 5.0f);
            break;
        default:
            if (good_wiz_state <= 2) {
                AudioAnyQueAdd4(1, id, 0xE0, vol, 2, -1.0f, 0.5f);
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
            AudioWithName(-1, player, 0x20010, id, f);
            break;
        case 0x2000F:
            AudioWithName(-1, player, id, id2, 5.0f);
            break;
        case 0x1002C:
            AudioWithName(-1, player, id, id2, 5.0f);
            break;
        default:
            if (good_wiz_state <= 2) {
                AudioAnyQueAdd4(1, id, 0xE0, vol, 2, -1.0f, 0.5f);
            }
            break;
        }
    }
}

s32 AudioGainedLevel(s32 player, s32 character, s32 level) {
    s32 id;

    if (level >= 99) {
        id = 0x1003F;
    } else {
        id = lvl_snd[character][level / 10 - 1];
    }
    AudioWithName(-1, player, id, -1, 5.0f);
    return id;
}

void AudioKey(s32 player) {
    sndFxPlayEx(0x25, pantab[player], 0x7F, 0x42);
}

void AudioPickupRune(s32 player) {
    f32 volScale;
    f32 t;

    sndFxPlayEx(0x28, pantab[player], 0x7F, 0x28);
    volScale = 0.5f;
    t = AudioGetSoundVol(0x28) - 1.0;
    sMusicFadeCur = gGameTime + t;
    if (volScale < 0.0) {
        volScale = 0.0f;
    } else if (volScale < 0.2) {
        volScale = 0.2f;
    } else if (volScale > 1.0) {
        volScale = 1.0f;
    }
    sMusicVolScale = volScale;
}


void AudioPickupSpecial(s32 player, s32 subtype, u32 flags) {
    s32 snd = pantab[player];
    s32 id = 0x27;
    s32 vol = 0x7F;

    switch (subtype) {
    case 15:
        id = 0x26;
        break;
    case 6:
        if (flags & 0x200000) {
            id = 0x29;
        }
        break;
    case 9:
        if (flags & 1) {
            id = 0x58;
        } else if (flags & 0x100) {
            id = 0x56;
            vol = 0xB4;
        } else if (flags & 0x200) {
            id = 0x54;
            vol = 0xB4;
        } else if (flags & 0x400) {
            id = 0x5E;
        }
        break;
    }
    sndFxPlayEx(id, snd, vol, 0x42);
}


void AudioPickupGold(s32 player, s32 value) {
    s32 id = 0x26;
    s32 snd = pantab[player];
    if (gCurWorldIdx == 0xC) {
        switch (value) {
        case 50:
            id = bronze[player];
            break;
        case 100:
            id = silver[player];
            break;
        case 500:
        default:
            id = gold[player];
            break;
        }
    }
    sndFxPlayEx(id, snd, 0x7F, 0x42);
}

void AudioPickup(s32 player) {
    sndFxPlayEx(0x26, pantab[player], 0x7F, 0x42);
}


void AudioOpenChest(f32 *pos) {
    sndFxPlay3DAtten(0x2C, pos, 0x7F, 0x40);
}

s32 AudioDoor(f32 *pos, s32 subtype) {
    s32 id = snd_gate[gCurWorldIdx][subtype];
    s32 ret = id;
    if (id >= 0) {
        ret = sndFxPlay3DAtten(ret, pos, 0x7F, 0x40);
    }
    return ret;
}

void AudioBridgeOpen(f32 *pos) {
    s32 id = snd_bridge_close[gCurWorldIdx];
    if (level_intro_state != 0 || wave_end_state != 0) {
        return;
    }
    if (id >= 0) {
        sndFxPlay3D(id, pos, 0xE0, 0x44);
    }
}

void AudioBridgeClose(f32 *pos) {
    s32 id = snd_bridge_open[gCurWorldIdx];
    if (level_intro_state != 0 || wave_end_state != 0) {
        return;
    }
    if (id >= 0) {
        sndFxPlay3D(id, pos, 0xE0, 0x1E);
    }
}


void AudioWorldObjectMotion(f32 *pos, s32 trap) {
    s32 id = snd_trap[trap][gCurWorldIdx];
    if (level_intro_state != 0 || wave_end_state != 0) {
        return;
    }
    if (gBossType < 0 && id >= 0) {
        sndFxPlay3D(id, pos, 0xE0, 0x1E);
    }
}


void AudioPlayerExit(f32 *pos) {
    sndFxPlay3D(4, pos, 0x7F, 9);
}


void AudioPlayerEnter(f32* pos) {
    sndFxPlayHandle(2, 0xE0, 9);
}

void AudioFindExit(void) {
    if (good_wiz_state <= 2) {
        AudioAnyQueAdd4(1, 0x2000D, 0xE0, 0x7F, 2, -1.0f, 10.0f);
    }
}

void AudioStunPlayers(void) {
    if (good_wiz_state <= 2) {
        AudioAnyQueAdd4(1, 0x10006, 0xE0, 0x7F, 2, -1.0f, 10.0f);
    }
}


void AudioEndGame(void) {

}


void AudioPlayerStart(s32 player) {
    sndFxPlayHandle(0xC, 0xE0, 4);
}

void AudioMenuBurn(void) {
    sndFxPlayHandle(0x13, 0xE0, 3);
}

void AudioMenuExit(void) {
    sndFxPlayHandle(0x10, 0x7F, 3);
}


void AudioCursorSelect(void) {
    sndFxPlayHandle(0x11, 0x7F, 3);
}


void AudioCursorChar(void) {
    sndFxPlayHandle(0xF, 0x7F, 3);
}


void AudioCursorH(void) {
    sndFxPlayHandle(0xE, 0x7F, 3);
}


void AudioCursorV(void) {
    sndFxPlayHandle(0xD, 0x7F, 3);
}


void AudioBuzzer(void) {
    sndFxPlayHandle(0xA, 0x7F, 0x30);
}


void AudioThunderHammer(s32 player) {
    sndFxPlay3D(0x50, gPlayers[player].col_pos, 0xE0, 0x28);
}


void AudioLevitatedown(s32 player) {
    sndFxPlay3D(0x59, gPlayers[player].col_pos, 0xE0, 0x28);
}


void AudioUnshrink(void) {
    sndFxPlayEx(0x55, 0x7F, 0xE0, 0x28);
}


void AudioUngrow(s32 player) {
    sndFxPlay3D(0x57, gPlayers[player].col_pos, 0xE0, 0x28);
}


void AudioUnpojo(s32 player) {
    sndFxPlay3D(0x63, gPlayers[player].col_pos, 0xE0, 0x28);
}


void AudioSplash(f32 *pos) {
    sndFxPlay3DAtten(0x24, pos, 0xB4, 0x78);
}

void AudioExitAnim(s32 stop, f32 *pos) {
    s32 p;

    if (stop == 0) {
        if (AudioSoundExists(3) == 0) {
            sndFxPlay3DTracked(3, pos, 0xE0, 0x76);
        }
        p = AudioMaskByEvent(0x76);
        if (p != 0) {
            AudioSetTrackPan(p, AudioAng(pos));
        }
    } else {
        AudioKillBySound(3);
    }
}


s32 AudioElevator(s32 state, f32 *pos, s32 type) {
    s32 id;
    s32 ret = 0;
    s32 id2;
    s32 t;

    if (state < 0) {
        t = AudioMaskByEvent(0x73);
        if (t != 0) {
            AudioKillMask(t);
        }
        return 0;
    }
    if (type < 0 || (u32)type >= 6U) {
        return 0;
    }
    t = elev_sound[type].move;
    id2 = elev_sound[type].stop;
    id = t;
    if (t < 0 || id2 < 0) {
        return 0;
    }
    if (level_intro_state != 0 || wave_end_state != 0) {
        state = 0;
    }
    if (state == 0) {
        if (AudioSoundExists(id) != 0) {
            ret = 1;
        } else {
            sndFxPlay3DTracked(id, pos, 0xE0, 0x73);
            ret = 2;
        }
        id = AudioMaskByEvent(0x73);
        if (id != 0) {
            AudioSetTrackPan(id, AudioAng(pos));
        }
    } else if (AudioSoundExists(id) != 0) {
        AudioKillBySound(id);
        if (state >= 2) {
            sndFxPlay3D(id2, pos, 0xE0, 0x44);
        }
    }
    return ret;
}

void AudioRotator(s32 state, f32 *pos) {
    s32 id = snd_rotate[gCurWorldIdx];
    s32 id2 = snd_rotate_stop[gCurWorldIdx];

    if (level_intro_state != 0 || wave_end_state != 0) {
        state = 0;
    }
    if (state == 0) {
        if (AudioSoundExists(id) == 0) {
            sndFxPlay3DTracked(id, pos, 0xE0, 0x72);
        }
        id = AudioMaskByEvent(0x72);
        if (id != 0) {
            AudioSetTrackPan(id, AudioAng(pos));
        }
    } else {
        AudioKillBySound(id);
        if (state >= 2) {
            sndFxPlay3D(id2, pos, 0xE0, 0);
        }
    }
}

s32 AudioLeafFall(f32 *pos) {
    s32 id = snd_plantbreak[gCurWorldIdx];
    s32 ret = id;
    if (id >= 0) {
        ret = sndFxPlay3DAtten(ret, pos, 0xE0, 0x12);
    }
    return ret;
}

void AudioRockFall(f32 *pos) {
    s32 id = snd_break[gCurWorldIdx];

    if (gCurWorldIdx == 6 && gCurLevelIdx == 1) {
        id = 0x390000;
    } else if (gCurWorldIdx == 9 && gCurLevelIdx == 4) {
        id = 0x32000D;
    }
    if (id >= 0) {
        sndFxPlay3DAtten(id, pos, 0xE0, 0x12);
    }
}


void AudioTentacle(f32 *pos) {
    sndFxPlay3DAtten(0x250001, pos, 0xE0, 0x32);
}


void AudioBarrelExplode(f32 *pos) {
    s32 id = snd_barrel_explo[gCurWorldIdx];
    s32 sfx = id;

    if (id >= 0) {
        sndFxPlay3DAtten(sfx, pos, 0xE0, 0x55);
    }
}

void AudioPoisonBarrel(f32 *pos) {
    s32 id = snd_barrel_gas[gCurWorldIdx];
    s32 sfx = id;

    if (id >= 0) {
        sndFxPlay3DAtten(sfx, pos, 0xE0, 0x55);
    }
}

void AudioWoodBarrel(f32 *pos) {
    s32 id = snd_barrel_wood[gCurWorldIdx];
    s32 sfx = id;

    if (id >= 0) {
        sndFxPlay3DAtten(sfx, pos, 0xE0, 0x55);
    }
}


void AudioSuicideBomb(f32 *pos) {
    sndFxPlay3DAtten(0x38, pos, 0xE0, 0x32);
}


void AudioTimeBomb(void) {
    sndFxPlayHandle(0x2D, 0xE0, 0x14);
}


static inline void PlayLevelSfx(f32 *pos) {
    s32 idx = gCurLevel->audio->hitsnd;
    if (idx >= 0) {
        sound_data *e = (sound_data *)((char *)gWorldData->sounds + idx * 0x18);
        if ((s32)e->idx >= 0) {
            s32 vol = *(s16 *)&e->vol ? *(s16 *)&e->vol : 0xE0;
            s32 pitch = *(s16 *)&e->pri ? *(s16 *)&e->pri : 0x7E;
            sndFxPlay3DAtten((s32)e->idx, pos, vol, pitch);
        }
    }
}
void AudioEffect(s32 id, f32 *pos) {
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
        PlayLevelSfx(pos);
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
        sndFxPlay3DAtten(sfx, pos, vol, pitch);
    }
}


void AudioItSwap(f32 *pos) {
    sndFxPlay3D(0x3A, pos, 0xB4, 0x14);
}

void AudioDemonFireBall(f32 *pos) {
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
    sndFxPlay3DAtten(id, pos, 0x7F, 0x32);
}

void AudioSuicideYellKill(void) {

    AudioKillBySound(0x37);
}

void AudioSuicideYell(f32 *pos) {
    sndFxPlay3DAtten(0x37, pos, 0xE0, 0x34);
}


void AudioGolemSwing(f32 *pos) {
    sndFxPlay3DAtten(sMusicSlot2, pos, 0xE0, 0xC);
}


void AudioGolemBorn(f32 *pos) {
    sndFxPlay3D(sMusicSlot1, pos, 0xE0, 0xD);
}


void AudioEnemyShootFireball(f32 *pos) {
    sndFxPlay3DAtten(0x32, pos, 0x7F, 0x7E);
}

void AudioEnemyShootArrow(f32 *pos) {
    sndFxPlay3DAtten(0x30, pos, 0x7F, 0x7E);
}

void AudioEnemyWeaponHit(s32 unused, f32 *pos) {
    sndFxPlay3DAtten(0x3C, pos, 0x7F, 0x78);
}


void AudioEnemyHurt(s32 *e, s32 play_effects) {
    s32 idx;
    s32 id;

    idx = sActiveTrackId[*e];
    if (idx >= 0) {
        if (play_effects == 1) {
            if (((Enemy *)e)->org_lvl >= 2) {
                if (((Enemy *)e)->damage_count <= 1) {
                    id = sBossSnd624[idx];
                } else {
                    id = sBossSnd644[idx];
                }
            } else {
                id = sBossSnd5E4[idx];
            }
            sndFxPlay3DAtten(id, ((Enemy *)e)->objgrp.worldmat[3], 0xE0, 0x23);
        } else {
            if (((Enemy *)e)->org_lvl >= 2) {
                if (((Enemy *)e)->damage_count <= 1) {
                    id = sBossSnd664[idx];
                } else {
                    id = sBossSnd684[idx];
                }
            } else {
                id = sBossSnd604[idx];
            }
            sndFxPlay3DAtten(id, ((Enemy *)e)->objgrp.worldmat[3], 0xE0, 0x5F);
        }
    }
}


void AudioEnemyDies(s32 *e, s32 play_effects) {
    s32 idx;
    s32 id;

    idx = sActiveTrackId[*e];
    if (idx >= 0) {
        if (play_effects == 1) {
            id = ((Enemy *)e)->org_lvl >= 2 ? sBossSnd584[idx] : sBossSnd564[idx];
            sndFxPlay3DAtten(id, ((Enemy *)e)->objgrp.worldmat[3], 0xE0, 0x19);
        } else {
            if (((Enemy *)e)->org_lvl >= 2) {
                id = sBossSnd5C4[idx];
            } else {
                id = sBossSnd5A4[idx];
            }
            sndFxPlay3DAtten(id, ((Enemy *)e)->objgrp.worldmat[3], 0xE0, 0x55);
        }
    }
}

void AudioEnemyWalk(s32 *e) {
    switch (e[0]) {
    case 0x1D:
    case 0x20:
        sndFxPlay3DAtten(sMusicSlot0, (f32 *)((u8 *)e + 0x34), 0x7F, 0x1C);
        break;
    }
}

void AudioEnemyBite(s32 *e) {
    s32 idx;
    s32 id;

    idx = sActiveTrackId[*e];
    if (idx >= 0) {
        id = ((Enemy *)e)->org_lvl >= 2 ? sBossSnd6C4[idx] : sBossSnd6A4[idx];
        sndFxPlay3DAtten(id, ((Enemy *)e)->objgrp.worldmat[3], 0xB4, 0x4B);
    }
}


static inline s32 FindBossSpeechSound(void) {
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

void AudioSetupBossStreams(s32 idx, char *name) {
    char first[32];
    char second[32];
    s32 slot = gLevelEnemyIds[idx];
    s32 count;
    s32 variant;
    char *death = "DIE";

    if (slot >= 0) {
        if (name == NULL || *name == 0) {
            idx = -1;
        }
        sActiveTrackId[slot] = idx;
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
            if (gLevelEnemyVariant[idx] >= 10 || gBossType >= 0) {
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
        sBossSnd564[idx] = FindBossSpeechSound();
        sprintf(sSpeechNameBuf, "S_%s%sCLOSE", second, death);
        sBossSnd584[idx] = FindBossSpeechSound();
        sprintf(sSpeechNameBuf, "S_%s%sFAR", first, death);
        sBossSnd5A4[idx] = FindBossSpeechSound();
        sprintf(sSpeechNameBuf, "S_%s%sFAR", second, death);
        sBossSnd5C4[idx] = FindBossSpeechSound();
        if (count < 2) {
            sprintf(sSpeechNameBuf, "S_%sHITCLOSE", first);
            sBossSnd5E4[idx] = FindBossSpeechSound();
            sprintf(sSpeechNameBuf, "S_%sHITFAR", first);
            sBossSnd604[idx] = FindBossSpeechSound();
        }
        if (count != 0) {
            sprintf(sSpeechNameBuf, "S_%sHIT1CLOSE", second);
            sBossSnd624[idx] = FindBossSpeechSound();
            sprintf(sSpeechNameBuf, "S_%sHIT2CLOSE", second);
            sBossSnd644[idx] = FindBossSpeechSound();
            sprintf(sSpeechNameBuf, "S_%sHIT1FAR", second);
            sBossSnd664[idx] = FindBossSpeechSound();
            sprintf(sSpeechNameBuf, "S_%sHIT2FAR", second);
            sBossSnd684[idx] = FindBossSpeechSound();
        } else {
            sprintf(sSpeechNameBuf, "S_%sHITCLOSE", second);
            sBossSnd624[idx] = FindBossSpeechSound();
            sBossSnd644[idx] = sBossSnd624[idx];
            sprintf(sSpeechNameBuf, "S_%sHITFAR", second);
            sBossSnd664[idx] = FindBossSpeechSound();
            sBossSnd684[idx] = sBossSnd664[idx];
        }
        if (variant == 2) {
            sprintf(sSpeechNameBuf, "S_%sSTRIKE", first);
            sBossSnd6A4[idx] = FindBossSpeechSound();
            sprintf(sSpeechNameBuf, "S_%sSTRIKE", second);
            sBossSnd6C4[idx] = FindBossSpeechSound();
        } else if (variant == 1) {
            sprintf(sSpeechNameBuf, "S_%sBITE", first);
            sBossSnd6A4[idx] = FindBossSpeechSound();
            sprintf(sSpeechNameBuf, "S_%sBITE", second);
            sBossSnd6C4[idx] = FindBossSpeechSound();
        }
    }
}



void AudioClearActiveTracks(void) {
    s32 i;

    for (i = 0; i < 45; i++) {
        sActiveTrackId[i] = -1;
    }
    sMusicSlot0 = -1;
    sMusicSlot1 = -1;
    sMusicSlot2 = -1;
}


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


void AudioClick(s32 player, s32 idx) {
    s32 val = pantab[player];
    sndFxPlayEx(snd_click[idx], val, 0x7F, 0x7D);
}

void AudioClick2(s32 player, s32 idx) {
    s32 val = pantab[player];
    sndFxPlayEx(snd_click2[idx], val, 0x7F, 0x7D);
}


void AudioWeaponHitBarrel(f32 *pos) {
    sndFxPlay3DAtten(0x3C, pos, 0x7F, 0x78);
}

void AudioWeaponReflect(s32 unused, f32 *pos) {
    if (gGameTime >= 1.0 + sMusicVolPrev) {
        sndFxPlay3DAtten(0x41, pos, 0x7F, 0x28);
        sMusicVolPrev = gGameTime;
    }
}


void AudioWalk(s32 player, s32 variant, s32 kind) {
    s32 id = snd_walk[variant][kind];

    sndFxPlay3DAtten(id, gPlayers[player].pos, 0x7F, 0x7D);
}

void AudioPotion(s32 player, f32 *pos, s32 kind) {
    sndFxPlay3D(snd_potion[kind][player], pos, 0x7F, 0xF);
}

void AudioDamageTile(f32 *pos, s32 type) {
    s32 id;

    if (type < 7) {
        id = snd_hazard[gCurWorldIdx][type];
        if (id == 0x260027 && gBossType == 0x22) {
            id = 0x2E0009;
        }
        if (id >= 0) {
            if (id == 0x250002 || id == 0x28002E) {
                sndFxPlay3D(id, pos, 0xB4, 0x32);
            } else {
                sndFxPlay3D(id, pos, 0x7F, 0x32);
            }
        }
    }
}


void AudioPlayerXray(s32 player) {
    sndFxPlay3D(0x51, gPlayers[player].col_pos, 0x7F, 0x3C);
}


void AudioPlayerHalo(s32 player) {
    sndFxPlay3D(0x52, gPlayers[player].col_pos, 0xE0, 0x3C);
}


void AudioHeartBeat(s32 player) {
    f32 v = gPlayers[player].health;
    s32 snd = pantab[player];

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

void AudioPlayerDies(s32 player) {
    Player *p;
    s32 id;

    p = &gPlayers[player];
    if (p->state == 1) {
        sndFxPlay3D(1, p->pos, 0x7F, 8);
        id = snd_dievox[p->char_type];
        if (p->flags & 0x400) {
            id = 0x62;
        }
        sndFxPlay3D(id, p->pos, 0xE0, 7);
    }
}


void AudioPlayerHit(s32 player, s32 kind) {
    if (gPlayers[player].state == 1) {
        sndFxPlay3D(snd_dmg[kind][player], gPlayers[player].pos, 0x7F, 0x4A);
    }
}

s32 AudioBossKey(f32 *pos) {
    s32 id = snd_bosskey[gCurWorldIdx];
    s32 ret = id;
    if (id >= 0) {
        ret = sndFxPlay3D(ret, pos, 0xE0, 6);
    }
    return ret;
}


void AudioTurboDefense(s32 player) {
    sndFxPlay3D(5, gPlayers[player].effectpos, 0x7F, 0x13);
}


void AudioGauntletR(s32 player) {
    sndFxPlay3D(0x5D, gPlayers[player].col_pos, 0xE0, 0x28);
}


void AudioGauntletL(s32 player) {
    sndFxPlay3D(0x5C, gPlayers[player].col_pos, 0xE0, 0x28);
}


void AudioMask(s32 player) {
    sndFxPlay3D(0x5B, gPlayers[player].col_pos, 0xE0, 0x28);
}


void AudioHorn(s32 player) {
    sndFxPlay3D(0x5A, gPlayers[player].col_pos, 0xE0, 0x28);
}


void AudioPlayerBreath(s32 player) {
    s32 id;
    u32 flags = gPlayers[player].flags;
    if (flags & 0x10) {
        id = 0x47;
    } else if (flags & 0x20) {
        id = 0x48;
    } else if (flags & 0x40) {
        id = 0x49;
    } else {
        return;
    }
    sndFxPlay3D(id, gPlayers[player].col_pos, 0xE0, 0x28);
}

void AudioPlayerTurbo(s32 player, s32 stage, s32 idx) {
    u32 flags = gPlayers[player].flags;
    s32 type = gPlayers[player].char_type;
    f32 *slot = gPlayers[player].pos;

    if (flags & 0x400) {
        sndFxPlay3D(0x5F, slot, 0xE0, 0x10);
    } else {
        switch (stage) {
        case 0:
            sndFxPlay3D(snd_turboA[type][idx], slot, 0xE0, 0x13);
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


void AudioPlayerEatSFX(s32 player) {
    s32 flags = gPlayers[player].atts_damagetype;

    if (flags & 0x580000) {
        sndFxPlay3DAtten(0x42, gPlayers[player].pos, 0x7F, 0x28);
        return;
    }
    switch (flags & 0xF) {
    case 1:
        sndFxPlay3DAtten(0x44, gPlayers[player].pos, 0x7F, 0x28);
        break;
    case 2:
        sndFxPlay3DAtten(0x46, gPlayers[player].pos, 0x7F, 0x28);
        break;
    case 3:
        sndFxPlay3DAtten(0x45, gPlayers[player].pos, 0x7F, 0x28);
        break;
    case 4:
        sndFxPlay3DAtten(0x43, gPlayers[player].pos, 0x7F, 0x28);
        break;
    default:
        sndFxPlay3DAtten(snd_throw[gPlayers[player].char_type], gPlayers[player].pos, 0x7F, 0x2A);
        break;
    }
}


void AudioPlayerStolen(s32 player, s32 index) {
    Player *p;
    s32 vol;

    p = &gPlayers[player];
    if (!(p->flags & 0x400) && snd_stolen[p->char_type] >= 0) {
        vol = AudioAng(p->pos);
        AudioQueAdd4(snd_stolen[p->char_type], 0xC0, vol, 0x6E, -1.0f, 1.0f);
    }
}

void AudioPlayerSeverePain(s32 player) {
    Player *p;
    s32 id;
    s32 vol;

    p = &gPlayers[player];
    id = snd_poison[p->char_type];
    if (id >= 0) {
        vol = AudioAng(p->pos);
        if (p->flags & 0x400) {
            id = 0x62;
        }
        AudioQueAdd4(id, 0xC0, vol, 0x42, -1.0f, 1.0f);
    }
}


static inline Player *PlayerByIndex(s32 i) {
    return &gPlayers[i];
}

void AudioPlayerEatFood(s32 player, s32 kind) {
    Player *p = PlayerByIndex(player);
    s32 vol;

    if ((s32)RandInt(4) == 0) {
        if (!(p->flags & 0x400)) {
            if (snd_eat[p->char_type][kind] >= 0) {
                vol = AudioAng(p->pos);
                AudioQueAdd4(snd_eat[p->char_type][kind], 0xC0, vol, 0x42, -1.0f, 1.0f);
            }
        }
    } else {
        kind = snd_eatsfx[p->char_type];
        if (kind >= 0) {
            vol = AudioAng(p->pos);
            if (p->flags & 0x400) {
                kind = 0x61;
            }
            AudioQueAdd4(kind, 0xC0, vol, 0x42, -1.0f, 1.0f);
        }
    }
}

void AudioPlayerPoison(s32 player) {
    Player *p;
    s32 sound;
    s32 id;

    p = &gPlayers[player];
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


void AudioPlayerPain(s32 player) {
    Player *p;
    s32 id;
    s32 vol;

    p = &gPlayers[player];
    if (p->state == 1) {
        vol = AudioAng(p->pos);
        id = snd_pain[p->char_type][RandInt(4)];
        if (p->flags & 0x400) {
            id = 0x60;
        }
        AudioQueAdd4(id, 0xE0, vol, 0x64, -1.0f, 1.0f);
    }
}


void AudioTimeRunsOut(void) {
    sndFxPlayHandle(0xC0085, 0xE0, 0x14);
}

void AudioGrabGold(void) {
    if (good_wiz_state <= 2) {
        AudioAnyQueAdd4(1, 0x10029, 0xE0, 0x7F, 2, -1.0f, 1.0f);
    }
}


void AudioGameOver(void) {
    sndFxPlayHandle(0x1005A, 0xE0, 0x14);
}

s32 AudioSecretChar(void) {
    s32 id = 0x3B0025;

    if (good_wiz_state <= 2) {
        AudioAnyQueAdd4(1, id, 0xE0, 0x7F, 2, -1.0f, 1.0f);
    }
    return 0x3B0025;
}

void DoAudioTallySFX(s32 count) {
    if (count < 0 || count > 10) {
        return;
    }
    sndFxPlayHandle(snd_count[count], 0xE0, count + 0x15);
}


void AudioNumRunesFound(s32 count) {
    s32 id;

    if (count > 0) {
        if (count == 1) {
            if (good_wiz_state <= 2) {
                AudioAnyQueAdd4(1, 0x10030, 0xE0, 0x7F, 2, -1.0f, -1.0f);
            }
        } else if (count <= 0xC) {
            id = snd_rune[count - 2];
            if (good_wiz_state <= 2) {
                AudioAnyQueAdd4(1, id, 0xE0, 0x7F, 2, -1.0f, -1.0f);
            }
            if (good_wiz_state <= 2) {
                AudioAnyQueAdd4(1, 0x10031, 0xE0, 0x7F, 2, -1.0f, -1.0f);
            }
        }
    }
}


void AudioCountDown(s32 on) {
    s32 id;
    s32 snd;

    snd = id = snd_tally[gNextLevelWorld];
    if (id >= 0) {
        if (on != 0) {
            if (AudioSoundExists(snd) == 0) {
                sndFxPlay3DTracked(snd, 0, 0xE0, 0x7B);
            }
        } else if (AudioSoundExists(snd) != 0) {
            AudioKillBySound(snd);
        }
    }
}


void AudioMapDot(void) {
    s32 id = snd_mapdot[gCurWorldIdx];
    s32 ret = id;
    if (id >= 0) {
        ret = sndFxPlayHandle(ret, 0xE0, 0x1E);
    }
}


static inline char *GetWorldSound(s32 idx) {
    if (idx >= 0) {
        char *e = (char *)gWorldData->sounds + idx * 0x18;
        if ((s32)((sound_data *)e)->idx >= 0) {
            return e;
        }
    }
    return NULL;
}

void AudioEnterNextStage(void) {
    struct audio_data *p = gCurLevel->audio;
    sound_data *e = (sound_data *)(GetWorldSound(p->entersnd));
    s32 id;

    if (e != NULL && p->namesnd >= 0) {
        id = (s32)e->idx;
        if (good_wiz_state <= 2) {
            AudioAnyQueAdd4(1, id, 0xE0, 0x7F, 2, -1.0f, -1.0f);
        }
        id = gCurLevel->audio->namesnd;
        if (good_wiz_state <= 2) {
            AudioAnyQueAdd4(1, id, 0xE0, 0x7F, 2, -1.0f, -1.0f);
        }
    }
}


void AudioWaitToExit(s32 pidx) {
    s32 id = (gCurWorldIdx == 0xD) ? 0x30014 : 0x2000C;
    s32 player = -1;

    AudioWithName(player, pidx, id, -1, 5.0f);
}

void AudioHeroicEffort(s32 player) {
    s32 vol = pantab[player];

    if (good_wiz_state <= 2) {
        AudioAnyQueAdd4(1, 0x10001, 0xE0, vol, 2, -1.0f, 3.0f);
    }
}

void AudioSuchBravery(s32 player) {
    s32 vol = pantab[player];

    if (good_wiz_state <= 2) {
        AudioAnyQueAdd4(1, 0x10000, 0xE0, vol, 2, -1.0f, 3.0f);
    }
}

void AudioRuneGetCloser(f32 *pos) {
    s32 vol = AudioAng(pos);

    if (good_wiz_state <= 2) {
        AudioAnyQueAdd4(1, 0x20033, 0xE0, vol, 2, -1.0f, 3.0f);
    }
}

void AudioRuneIsNear(f32 *pos) {
    s32 vol = AudioAng(pos);

    if (good_wiz_state <= 2) {
        AudioAnyQueAdd4(1, 0x20034, 0xE0, vol, 2, -1.0f, 3.0f);
    }
}

void AudioNeedFood(s32 level, s32 player) {
    switch (level) {
    default:
    case 0:
        AudioWithName(-1, player, 0x10004, -1, 2.0f);
        break;
    case 1:
        AudioWithName(-1, player, 0x10005, -1, 1.0f);
        break;
    case 2:
        AudioWithName(-1, player, 0x10003, -1, 1.0f);
        break;
    case 3:
        AudioWithName(-1, player, 0x20000, -1, 0.5f);
        break;
    }
}

void AudioWelcome(s32 player, s32 withName) {
    s32 vol = pantab[player];

    if (withName != 0) {
        AudioWithName(0xC0084, player, -1, -1, 10.0f);
    } else if (good_wiz_state <= 2) {
        AudioAnyQueAdd4(1, 0xC0084, 0xE0, vol, 2, -1.0f, 10.0f);
    }
}

void AudioWelcomeBack(s32 player, s32 withName) {
    s32 vol = pantab[player];

    if (withName != 0) {
        AudioWithName(0xC0083, player, -1, -1, 10.0f);
    } else if (good_wiz_state <= 2) {
        AudioAnyQueAdd4(1, 0xC0083, 0xE0, vol, 2, -1.0f, 10.0f);
    }
}

static inline f32 AudioNameQueAdd(s32 id, s32 vol, f32 f) {
    if (good_wiz_state > 2) {
        return 0.0f;
    }
    return AudioAnyQueAdd4(1, id, 0xE0, vol, 2, -1.0f, f);
}

void AudioWithName(s32 first, s32 player, s32 after, s32 after2, f32 f) {
    s32 type;
    s32 kind;
    s32 vol;
    s32 id1;
    s32 id2;
    
    vol = pantab[player];
    type = gPlayers[player].character;
    kind = gPlayers[player].class_id;
    if (gPlayers[player].flags & 0x400) {
        id1 = -1;
        id2 = (first != -1) ? 0x1002A : 0x1002B;
    } else if (sCurSelectTrack != 0) {
        id1 = (first != -1) ? sNameE[kind] : sNameF[kind];
        id2 = (first != -1) ? sNameG[kind][type] : sNameH[kind][type];
    } else {
        id1 = (first != -1) ? sNameA[kind] : sNameB[kind];
        id2 = (first != -1) ? sNameC[kind][type] : sNameD[kind][type];
    }

    if (first >= 0) {
        f = AudioNameQueAdd(first, vol, f);
        if (f) {
            f = -1.0f;
        } else {
            return;
        }
    }
    if (id1 >= 0) {
        f = AudioNameQueAdd(id1, vol, f);
        if (f) {
            f = -1.0f;
        } else {
            return;
        }
    }
    if (id2 >= 0) {
        f = AudioNameQueAdd(id2, vol, f);
        if (f) {
            f = -1.0f;
        } else {
            return;
        }
    }
    if (after >= 0) {
        f = AudioNameQueAdd(after, vol, f);
        if (f) {
            f = -1.0f;
        } else {
            return;
        }
    }
    if (after2 >= 0) {
        AudioNameQueAdd(after2, vol, f);
    }
}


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

void AudioFootstep(s32 step) {
    s32 id;

    if (step == 0) {
        id = 0x19;
    } else {
        id = (step & 1) ? 0x18 : 0x17;
    }
    sndFxPlay3D(id, 0, 0x7F, 4);
}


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

void AudioStopAll(u32 mask) {
    AudioKillMask(mask);
}


s32 AudioSecretProc(s32 id, f32* pos, s32 flags, s32 *tid, s32 *track, f32 volume) {
    f32 f;
    s32 result;
    s32 vol;
    s32 pan;
    s32 n;
    f32 scale;

    if (id < 0) {
        return 0;
    }
    scale = 224.0f * volume;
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
        if (flags & 2) {
            pan = 3;
        }
        result = 1;
        if (*track != 0 && !(*track & AudioMaskBySound(id))) {
            *track = 0;
        }
        if (*track == 0) {
            if (*tid == 0) {
                *tid = sndFxPlay3DTracked(id, pos, vol, pan);
                result = 3;
            }
            if (*tid != 0) {
                *track = AudioMaskByInstance(*tid);
                if (*track & (*track - 1)) {
                    FatalErrorf("ITEM-SOUND 0x%08x TID %d **BAD** TRACK %08x\n", id, *tid, *track);
                }
                result = 2;
            }
        }
        if (*track != 0) {
            id = AudioAng(pos);
            AudioSetTrackVolSfx(*track, vol);
            AudioSetTrackPan(*track, id);
        }
        if (flags & 1) {
            f = 1.0 - 0.5 * volume;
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
    *tid = 0;
    *track = 0;
    AudioKillBySound(id);
    return 0;
}

void AudioPlayEvt101IfIdle(f32* pos) {
    if (AudioSoundExists(0x65) == 0) {
        sndFxPlay3D(0x65, pos, 0x7F, 0x16);
    }
}


void AudioPlayEvt101(f32* pos) {
    sndFxPlay3D(0x65, pos, 0x7F, 0x16);
}


void AudioPlayEvt104(f32* pos) {
    sndFxPlay3D(0x68, pos, 0xE0, 0xC);
}


void AudioPlayEvt103(f32* pos) {
    sndFxPlay3D(0x67, pos, 0xE0, 0xD);
}

void AudioPlayEvt102(void) {

    AudioKillBySound(0x66);
}

void AudioPlayEvt102Follow(f32* pos, s32 player) {
    s32 p;

    if (AudioSoundExists(0x66) == 0) {
        sndFxPlay3DTracked(0x66, pos, 0x7F, 0x6F);
    }
    p = AudioMaskByEvent(0x6F);
    if (p != 0) {
        AudioSetTrackPan(p, AudioAng(pos));
    }
}

void AudioBuildStreamName(char *name, s32 track) {
    sprintf(sStreamNameBuf, "%s", name);
    strcat(sStreamNameBuf, ".ads");
    AudioStreamPlay(sAudioVolMusic & 0xFFFF, 0, track);
}


void AudioClampMusicVol(f32 time, f32 scale) {

    sMusicFadeCur = gGameTime + time;
    if (scale < 0.0) {
        scale = 0.0f;
    } else if (scale < 0.2) {
        scale = 0.2f;
    } else if (scale > 1.0) {
        scale = 1.0f;
    }
    sMusicVolScale = scale;
}


void AudioSetEvt1(s32 vol) {
    s32 temp = AudioMaskByEvent(1);

    if (temp != 0) {
        AudioSetTrackVolMusic(temp, vol);
    }
}


void AudioStopMusicA(void) {
    AudioKillByEvent(1);
}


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

void AudioStopMusicB(void) {
    AudioKillByEvent(1);
}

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

void AudioSelect(s32 track) {
    if (sCurSelectTrack != track) {
        if (sCurSelectTrack == 0) {
            AudioRegisterNameBanks("SELECT", 0);
        }
        switch (track) {
        case 1:
            sndFxPlayHandle(0xC0000, sAudioVolMusic, 1);
            break;
        case 0:
        default:
            AudioKillBySound(0xC0000);
            break;
        }
        sCurSelectTrack = track;
    }
}

void AudioMusicVolUpdate(void) {
    f32 newVolF;
    s32 volDelta;
    s32 newVol;

    if ((AudioIsActive() != 0) && ((s32) sSelectStreamHandle >= 0)) {
        AudioSetupLevelStreams();
        if (((s32) sMusicSubState == 1) && ((s32) sMusicSubIndex != (s32) sSelectStreamState) && ((gCurLevel->audio)->nareas > 1)) {
            newVol = sCurMusicVol;
            if ((s32) sCurMusicVol > 3) {
                newVol -= 3;
            }
        } else if (gGameTime < sMusicFadeCur) {
            newVol = (s32) ((f32) sAudioVolMusic * sMusicVolScale);
        } else {
            newVol = sAudioVolMusic;
        }
        if (newVol != (s32) sCurMusicVol) {
            volDelta = newVol - sCurMusicVol;
            if (volDelta > 8) {
                newVol = sCurMusicVol + 8;
            }
            if (volDelta < -8) {
                newVol = sCurMusicVol - 8;
            }
            sCurMusicVol = newVol;
            newVolF = (f32) newVol;
            AudioDeferSlot((s32) (newVolF * gCurLevel->musicvol), newVolF);
        }
    }
}


void AudioStopSelect(void) {
    if (sSelectStreamHandle >= 0) {
        AudioStreamStop();
    }
    sSelectStreamHandle = -1;
    sSelectStreamState = -1;
}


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


void AudioRegisterNameBanks(char *levelBank, s32 async) {
    char buf[16];
    s32 i;
    s32 mode = async ? 2 : 1;
    Player* p;

    if (async == 0) {
        AudioQueEmpty();
    }
    for (i = 0; i < 4; i++) {
        p = (Player*)((u8*)gPlayers + i * sizeof(Player));
        if (p->state != 0 && p->state != 2) {
            sprintf(buf, "PLAYER%d", i + 1);
            AudioBankLoadName(buf, player_desc_uc[p->char_type], mode);
        }
    }
    AudioBankLoadName("LEVELS", levelBank, mode);
    if (gCurWorldIdx == 0xD) {
        AudioBankLoadName("VOICE2", "TOWAMB", mode);
    } else {
        AudioBankLoadName("VOICE2", "VOICE2", mode);
    }
    if (async == 0) {
        while (AudioSysUpdate(1) != 0) {
            serve_busy(-1);
        }
    }
}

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


static inline void FormatElevSoundName(char *buf, char *name, const char *star, const char *a, const char *b) {
    if (*name == '*') {
        sprintf(buf, star, name + 1);
    } else if (gCurLevel->bosstype >= 0) {
        sprintf(buf, a, name, LevelLetter(0));
    } else {
        sprintf(buf, b, name, LevelLetter(0));
    }
}

void AudioBuildMusicName(void) {
    u32 i;
    ElevSound best = sElevPairNone;
    s32 a;
    s32 b;

    for (i = 0; i < 6; i++) {
        FormatElevSoundName(sSpeechNameBuf, elev_desc[i], "S_%sROTATE", "S_ELV%s%cB", "S_ELV%s%c");
        elev_sound[i].move = AudioFindSound(sSpeechNameBuf, -1, 0);
        if (elev_sound[i].move >= 0) {
            FormatElevSoundName(sSpeechNameBuf, elev_desc[i], "S_%sSTOP", "S_ELV%sSTP%cB", "S_ELV%sSTP%c");
            elev_sound[i].stop = AudioFindSound(sSpeechNameBuf, -1, 0);
            if (best.move < 0 && (a = elev_sound[i].move) >= 0 && (b = elev_sound[i].stop) >= 0) {
                best.move = a;
                best.stop = b;
            }
        }
    }
}

void AudioSelectReset(void) {
    sndFxResetVoices();
    sCurSelectTrack = 0;
}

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
