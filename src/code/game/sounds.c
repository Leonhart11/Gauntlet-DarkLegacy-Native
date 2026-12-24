#include "common.h"
#include "code/game/sounds.h"
/* Game sound and speech triggers: Xbox SOUNDS.OBJ. .text 0x8009C32C..0x800A1864
 * (splits.txt). */
#include "game/sndid.h"
#include "code/game/player.h"
#include "game/leveldata.h"
#include "code/mb/ml_error.h"
#include "code/mb/ml_fmath.h"
#include "code/mb/ml_mem.h"
#include "code/game/main.h"
#include "code/mb/mb_blit.h"
#include "code/game/dcs_ps2.h"
#include "code/game/audio.h"
#include "code/game/tower.h"
#include "code/game/gauntworld.h"
#include "code/game/items.h"
#include "code/game/clock.h"
#include "code/game/boss.h"
#include "code/game/bosscam.h"
#include "code/game/auxscreen.h"
#include "code/game/gamemain.h"
#include "code/game/gamedefs.h"
#include "code/mb/vsprintf.h"
#include "code/game/enemy.h"
#include "game/libc.h"


/* defined below */
void AudioWithName(s32, s32, s32, s32, f32);
#ifdef PLATFORM_PC
#include "../../../port/host/narrator.h"
#include "../../../port/host/net_game.h"
#include "../../../port/host/host.h"
#endif
void AudioLoadStage(char*, s32);
void BGPlayStream(void);
void AudioWorldInit(void);
void InitNameAudio(void);

/* This unit's .bss, 0x8028B5D0..0x8028BCB8, in this order. All names are Xbox
 * SOUNDS.OBJ data names, matched by size (Xbox spacing 0x40, 0x30, 0x10, 0x100, 0xB8,
 * 0x20) and use: snd_pname1/2 from "S_<color><desc>1/2", the s forms from "...1S/2S";
 * enemy_idx is indexed by enemy type. mon*: L3 = org_lvl >= 2 (the second name),
 * D0/D1 = damage_count <= 1 or not; 1/2 read as play_effects == 1 (CLOSE) or not
 * (FAR) -- the one inference here. monbiteL3 is 0x24 here, 0x20 on Xbox. */
static char tbuf[0x40];
static ElevSound elev_sound[6];
static s32 snd_pcolor1[4];
static s32 snd_pcolor2[4];
static s32 snd_pname1[4][16];
static s32 snd_pname2[4][16];
static s32 snd_pcolor1s[4];
static s32 snd_pcolor2s[4];
static s32 snd_pname1s[4][16];
static s32 snd_pname2s[4][16];
static s32 enemy_idx[45];
static s32 monkill1[8];
static s32 monkill1L3[8];
static s32 monkill2[8];
static s32 monkill2L3[8];
static s32 monhurt1[8];
static s32 monhurt2[8];
static s32 monhurt1L3D0[8];
static s32 monhurt1L3D1[8];
static s32 monhurt2L3D0[8];
static s32 monhurt2L3D1[8];
static s32 monbite[8];
static s32 monbiteL3[9];

/* audio.c defines these (audio.h leaves them out). AudioSFX and
 * AudioSFX3 return u16 there, but declared u16 here their callers
 * gain a zero-extension (clrlwi); AudioTrackPan takes a u16 pan, declared
 * u16 here its callers change the same way. */
extern s32 AudioSFX(s32, f32*, s32, s32);
extern s32 AudioSFX3(s32, f32*, s32, s32);
extern s32 AudioTrackPan(u32, s32);

const ElevSound sElevPairNone = {-1, -1};
long pantab[MAX_PLAYERS + 1] = {127, 127, 127, 127, 127
#ifdef PLATFORM_PC
    , 127, 127, 127, 127
#endif
};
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


void AudioPlaySound(s32 snd, s32 vol, f32 *pos, s32 distvol) {
    if (distvol != 0) {
        AudioSFX3(snd, pos, vol, 0xF);
    } else {
        AudioSFX(snd, pos, vol, 0xF);
    }
}


void AudioMissedRune(void) {
    s32 id = snd_missed_rune[missed_rune_idx];

    if (++missed_rune_idx >= 4) {
        missed_rune_idx = 0;
    }
    if (GoodWizard <= 2) {
        AudioAnyQueAdd4(1, id, 0xE0, 0x7F, 2, -1.0f, 0.5f);
    }
}

void AudioMissedLegend(void) {
    s32 id = snd_missed_legend[missed_legend_idx];

    if (++missed_legend_idx >= 4) {
        missed_legend_idx = 0;
    }
    if (GoodWizard <= 2) {
        AudioAnyQueAdd4(1, id, 0xE0, 0x7F, 2, -1.0f, 0.5f);
    }
}


void AudioTowerFX(s32 idx) {
    s32 id = -1;

    switch (idx) {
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
        AudioSFX(id, 0, 0xFF, 0xA);
    }
}

s32 AudioRuneSpeech(s32 idx) {
    s32 speechId;

    speechId = -1;
    switch (idx) {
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

void AudioShardSpeech(s32 wld) {
    s32 id = -1;

    if (wld < 9) {
        id = shard_sidx[wld];
    } else if (wld == 15) {
        id = 0xE00AC;
    } else if (wld == 16) {
        id = 0x3000B;
    }
    if (id >= 0) {
        AudioAnyQueAdd4(1, id, 0xE0, 0x7F, 2, -1.0f, 10.0f);
    }
}


void AudioGoodWizard(s32 boss, s32 arg) {
    u32 id;

    boss -= 0x22;
    id = gwiz_sidx[boss][arg];
    if ((s32)id >= 0) {
        AudioAnyQueAdd4(1, id, 0xE0, 0x7F, 2, -1.0f, 10.0f);
    }
}

void AudioGeneratorDamaged(f32 *pos, s32 etype) {
    s32 id = snd_gendam[CurWorld];
    if (CurWorld == 0xA && etype == 0x18) {
        id = 0x2C0024;
    }
    AudioSFX3(id, pos, 0xB4, 0x5B);
}

void AudioGeneratorDies(f32 *pos, s32 etype) {
    s32 id = snd_genkill[CurWorld];
    if (CurWorld == 0xA && etype == 0x18) {
        id = 0x2C0025;
    }
    if (BossType < 0 && id >= 0) {
        AudioSFX3(id, pos, 0x7F, 0x51);
    }
}

s32 AudioWorldHitPlyr(f32 *pos) {
    s32 id = snd_minecar_hit[CurWorld];
    s32 ret = id;

    if (id >= 0) {
        ret = AudioSFX3(ret, pos, 0x7F, 0x64);
    }
    return ret;
}

s32 AudioWorldExplosion(f32 *pos) {
    s32 id = snd_minecar_explo[CurWorld];
    s32 ret = id;
    if (id >= 0) {
        ret = AudioSFX3(ret, pos, 0x7F, 0x65);
    }
    return ret;
}


void AudioExplodeWall(f32 *pos, s32 health) {
    if (health > 0) {
        s32 idx = level_data->audio->hitsnd;
        if (idx >= 0) {
            sound_data *e = &world_data->sounds[idx];
            if (e->idx >= 0) {
                s32 vol = e->vol ? e->vol : 0xE0;
                s32 pitch = e->pri ? e->pri : 0x7E;
                AudioSFX3(e->idx, pos, vol, pitch);
            }
        }
    } else {
        AudioSFX3(0x2E, pos, 0x7F, 0x18);
    }
}

s32 AudioTransport(f32 *pos) {
    s32 id = snd_transport[CurWorld];
    s32 ret = id;

    if (id >= 0) {
        ret = AudioSFX3(ret, pos, 0x7F, 0x44);
    }
    return ret;
}


void AudioLegendItem(s32 id, f32 *pos) {
    s32 i = CurWorld - 1;

    switch (id) {
    case 0:
        AudioSFX(0x64, pos, 0xE0, 0xA);
        break;
    case 1:
        AudioSFX(legend_snd1[i], pos, 0xE0, 0xA);
        break;
    case 2:
        AudioSFX(legend_snd2[i], pos, 0xE0, 0xA);
        break;
    case 3:
        AudioSoundKill(legend_snd2[i]);
        AudioSFX(legend_snd3[i], pos, 0xE0, 0xA);
        break;
    case 4:
        AudioSFX(legend_snd4[i], pos, 0xE0, 0xA);
        break;
    }
}

void AudioGainedLevel(s32 player, s32 gained) {
    if (gained > 0) {
        AudioWithName(-1, player, 0x20010, 0x1003D, 3.0f);
    } else if (gained < 0) {
        AudioWithName(-1, player, 0x1003E, -1, 3.0f);
    }
}


void AudioHelp(s32 player, s32 sound, s32 sound2) {
    s32 vol = pantab[player];
    f32 f;

    if (NumActivePlayers <= 1) {
        switch (sound) {
        case 0x1003D:
        case 0x2002C:
            f = 4.0f;
            if (sound == 0x1003D) {
                f = 1.0f;
            }
            AudioWithName(-1, player, 0x20010, sound, f);
            break;
        case 0x2000F:
            AudioWithName(-1, player, sound, sound2, 5.0f);
            break;
        case 0x1002C:
            AudioWithName(-1, player, sound, sound2, 5.0f);
            break;
        default:
            if (GoodWizard <= 2) {
                AudioAnyQueAdd4(1, sound, 0xE0, vol, 2, -1.0f, 0.5f);
            }
            break;
        }
    } else {
        switch (sound) {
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
            if (sound == 0x1003D) {
                f = 1.0f;
            }
            AudioWithName(-1, player, 0x20010, sound, f);
            break;
        case 0x2000F:
            AudioWithName(-1, player, sound, sound2, 5.0f);
            break;
        case 0x1002C:
            AudioWithName(-1, player, sound, sound2, 5.0f);
            break;
        default:
            if (GoodWizard <= 2) {
                AudioAnyQueAdd4(1, sound, 0xE0, vol, 2, -1.0f, 0.5f);
            }
            break;
        }
    }
}

s32 AudioExp(s32 player, s32 type, s32 lv) {
    s32 id;

    if (lv >= 99) {
        id = 0x1003F;
    } else {
        id = lvl_snd[type][lv / 10 - 1];
    }
    AudioWithName(-1, player, id, -1, 5.0f);
    return id;
}

void AudioKey(s32 player) {
#ifdef PLATFORM_PC
    if (net_remote(player)) {
        return;   /* the hero's own PC sends this one (net_hero_sound) */
    }
    net_hero_sound(player, 0x25, 0x7F, 0x42);
#endif
    AudioSFX2(0x25, pantab[player], 0x7F, 0x42);
}

void AudioPickupRune(s32 player) {
    f32 volScale;
    f32 t;

#ifdef PLATFORM_PC
    if (net_remote(player)) {
        return;   /* the hero's own PC sends this one (net_hero_sound) */
    }
    net_hero_sound(player, 0x28, 0x7F, 0x28);
#endif
    AudioSFX2(0x28, pantab[player], 0x7F, 0x28);
    volScale = 0.5f;
    t = AudioSoundLength(0x28) - 1.0;
    BGMusicLowerTime = Time + t;
    if (volScale < 0.0) {
        volScale = 0.0f;
    } else if (volScale < 0.2) {
        volScale = 0.2f;
    } else if (volScale > 1.0) {
        volScale = 1.0f;
    }
    BGMusicLowerAmt = volScale;
}


void AudioPickupSpecial(s32 player, s32 subtype, u32 sp) {
    s32 snd = pantab[player];
    s32 id = 0x27;
    s32 vol = 0x7F;

    switch (subtype) {
    case 15:
        id = 0x26;
        break;
    case 6:
        if (sp & 0x200000) {
            id = 0x29;
        }
        break;
    case 9:
        if (sp & 1) {
            id = 0x58;
        } else if (sp & 0x100) {
            id = 0x56;
            vol = 0xB4;
        } else if (sp & 0x200) {
            id = 0x54;
            vol = 0xB4;
        } else if (sp & 0x400) {
            id = 0x5E;
        }
        break;
    }
#ifdef PLATFORM_PC
    if (net_remote(player)) {
        return;   /* the hero's own PC sends this one (net_hero_sound) */
    }
    net_hero_sound(player, id, vol, 0x42);
#endif
    AudioSFX2(id, snd, vol, 0x42);
}


void AudioPickupGold(s32 player, s32 value) {
    s32 id = 0x26;
    s32 snd = pantab[player];
    if (CurWorld == 0xC) {
        switch (value) {
        case 50:
            id = bronze[BASE_COLOR(player)];
            break;
        case 100:
            id = silver[BASE_COLOR(player)];
            break;
        case 500:
        default:
            id = gold[BASE_COLOR(player)];
            break;
        }
    }
#ifdef PLATFORM_PC
    if (net_remote(player)) {
        return;   /* the hero's own PC sends this one (net_hero_sound) */
    }
    net_hero_sound(player, id, 0x7F, 0x42);
#endif
    AudioSFX2(id, snd, 0x7F, 0x42);
}

void AudioPickup(s32 player) {
#ifdef PLATFORM_PC
    if (net_remote(player)) {
        return;   /* the hero's own PC sends this one (net_hero_sound) */
    }
    net_hero_sound(player, 0x26, 0x7F, 0x42);
#endif
    AudioSFX2(0x26, pantab[player], 0x7F, 0x42);
}


void AudioOpenChest(f32 *pos) {
    AudioSFX3(0x2C, pos, 0x7F, 0x40);
}

s32 AudioDoor(f32 *pos, s32 type) {
    s32 id = snd_gate[CurWorld][type];
    s32 ret = id;
    if (id >= 0) {
        ret = AudioSFX3(ret, pos, 0x7F, 0x40);
    }
    return ret;
}

void AudioBridgeClose(f32 *pos) {
    s32 id = snd_bridge_close[CurWorld];
    if (start_of_stage != 0 || end_of_stage != 0) {
        return;
    }
    if (id >= 0) {
        AudioSFX(id, pos, 0xE0, 0x44);
    }
}

void AudioBridgeOpen(f32 *pos) {
    s32 id = snd_bridge_open[CurWorld];
    if (start_of_stage != 0 || end_of_stage != 0) {
        return;
    }
    if (id >= 0) {
        AudioSFX(id, pos, 0xE0, 0x1E);
    }
}


void AudioTrapSwitch(f32 *pos, s32 idx) {
    s32 id = snd_trap[idx][CurWorld];
    if (start_of_stage != 0 || end_of_stage != 0) {
        return;
    }
    if (BossType < 0 && id >= 0) {
        AudioSFX(id, pos, 0xE0, 0x1E);
    }
}


void AudioPlayerExit(f32 *pos) {
    AudioSFX(4, pos, 0x7F, 9);
}


void AudioPlayerEnter(f32* pos) {
    AudioFX(2, 0xE0, 9);
}

void AudioFindExit(void) {
    if (GoodWizard <= 2) {
        AudioAnyQueAdd4(1, 0x2000D, 0xE0, 0x7F, 2, -1.0f, 10.0f);
    }
}

void AudioStunPlayers(void) {
    if (GoodWizard <= 2) {
        AudioAnyQueAdd4(1, 0x10006, 0xE0, 0x7F, 2, -1.0f, 10.0f);
    }
}


void AudioEndGame(void) {

}


void AudioPlayerStart(s32 player) {
    AudioFX(0xC, 0xE0, 4);
}

void AudioMenuBurn(void) {
    AudioFX(0x13, 0xE0, 3);
}

void AudioMenuExit(void) {
    AudioFX(0x10, 0x7F, 3);
}


void AudioCursorSelect(void) {
    AudioFX(0x11, 0x7F, 3);
}


void AudioCursorChar(void) {
    AudioFX(0xF, 0x7F, 3);
}


void AudioCursorH(void) {
    AudioFX(0xE, 0x7F, 3);
}


void AudioCursorV(void) {
    AudioFX(0xD, 0x7F, 3);
}


void AudioBuzzer(void) {
    AudioFX(0xA, 0x7F, 0x30);
}


void AudioThunderHammer(s32 player) {
    AudioSFX(0x50, players[player].col_pos, 0xE0, 0x28);
}


void AudioLevitatedown(s32 player) {
    AudioSFX(0x59, players[player].col_pos, 0xE0, 0x28);
}


void AudioUnshrink(void) {
    AudioSFX2(0x55, 0x7F, 0xE0, 0x28);
}


void AudioUngrow(s32 player) {
    AudioSFX(0x57, players[player].col_pos, 0xE0, 0x28);
}


void AudioUnpojo(s32 player) {
    AudioSFX(0x63, players[player].col_pos, 0xE0, 0x28);
}


void AudioSplash(f32 *pos) {
    AudioSFX3(0x24, pos, 0xB4, 0x78);
}

void AudioExitAnim(s32 n, f32 *pos) {
    s32 p;

    if (n == 0) {
        if (AudioSoundExists(3) == 0) {
            AudioLOOP(3, pos, 0xE0, 0x76);
        }
        p = AudioPriExists(0x76);
        if (p != 0) {
            AudioTrackPan(p, AudioAng(pos));
        }
    } else {
        AudioSoundKill(3);
    }
}


s32 AudioElevator(s32 n, f32 *pos, s32 id) {
    s32 movesnd;
    s32 ret = 0;
    s32 stopsnd;
    s32 t;

    if (n < 0) {
        t = AudioPriExists(0x73);
        if (t != 0) {
            AudioTrackKill(t);
        }
        return 0;
    }
    if (id < 0 || (u32)id >= 6U) {
        return 0;
    }
    t = elev_sound[id].move;
    stopsnd = elev_sound[id].stop;
    movesnd = t;
    if (t < 0 || stopsnd < 0) {
        return 0;
    }
    if (start_of_stage != 0 || end_of_stage != 0) {
        n = 0;
    }
    if (n == 0) {
        if (AudioSoundExists(movesnd) != 0) {
            ret = 1;
        } else {
            AudioLOOP(movesnd, pos, 0xE0, 0x73);
            ret = 2;
        }
        movesnd = AudioPriExists(0x73);
        if (movesnd != 0) {
            AudioTrackPan(movesnd, AudioAng(pos));
        }
    } else if (AudioSoundExists(movesnd) != 0) {
        AudioSoundKill(movesnd);
        if (n >= 2) {
            AudioSFX(stopsnd, pos, 0xE0, 0x44);
        }
    }
    return ret;
}

void AudioRotator(s32 n, f32 *pos) {
    s32 id = snd_rotate[CurWorld];
    s32 id2 = snd_rotate_stop[CurWorld];

    if (start_of_stage != 0 || end_of_stage != 0) {
        n = 0;
    }
    if (n == 0) {
        if (AudioSoundExists(id) == 0) {
            AudioLOOP(id, pos, 0xE0, 0x72);
        }
        id = AudioPriExists(0x72);
        if (id != 0) {
            AudioTrackPan(id, AudioAng(pos));
        }
    } else {
        AudioSoundKill(id);
        if (n >= 2) {
            AudioSFX(id2, pos, 0xE0, 0);
        }
    }
}

s32 AudioLeafFall(f32 *pos) {
    s32 id = snd_plantbreak[CurWorld];
    s32 ret = id;
    if (id >= 0) {
        ret = AudioSFX3(ret, pos, 0xE0, 0x12);
    }
    return ret;
}

void AudioRockFall(f32 *pos) {
    s32 id = snd_break[CurWorld];

    if (CurWorld == 6 && CurLevel == 1) {
        id = 0x390000;
    } else if (CurWorld == 9 && CurLevel == 4) {
        id = 0x32000D;
    }
    if (id >= 0) {
        AudioSFX3(id, pos, 0xE0, 0x12);
    }
}


void AudioTentacle(f32 *pos) {
    AudioSFX3(0x250001, pos, 0xE0, 0x32);
}


void AudioBarrelExplode(f32 *pos) {
    s32 id = snd_barrel_explo[CurWorld];
    s32 sfx = id;

    if (id >= 0) {
        AudioSFX3(sfx, pos, 0xE0, 0x55);
    }
}

void AudioPoisonBarrel(f32 *pos) {
    s32 id = snd_barrel_gas[CurWorld];
    s32 sfx = id;

    if (id >= 0) {
        AudioSFX3(sfx, pos, 0xE0, 0x55);
    }
}

void AudioWoodBarrel(f32 *pos) {
    s32 id = snd_barrel_wood[CurWorld];
    s32 sfx = id;

    if (id >= 0) {
        AudioSFX3(sfx, pos, 0xE0, 0x55);
    }
}


void AudioSuicideBomb(f32 *pos) {
    AudioSFX3(0x38, pos, 0xE0, 0x32);
}


void AudioTimeBomb(void) {
    AudioFX(0x2D, 0xE0, 0x14);
}


static inline void PlayLevelSfx(f32 *pos) {
    s32 idx = level_data->audio->hitsnd;
    if (idx >= 0) {
        sound_data *e = &world_data->sounds[idx];
        if (e->idx >= 0) {
            s32 vol = e->vol ? e->vol : 0xE0;
            s32 pitch = e->pri ? e->pri : 0x7E;
            AudioSFX3(e->idx, pos, vol, pitch);
        }
    }
}
void AudioEffect(s32 type, f32 *pos) {
    s32 sfx;
    s32 vol;
    s32 pitch;

    vol = 0xE0;
    pitch = 0x7E;
    sfx = -1;

    switch (type) {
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
        sfx = type;
        break;
    }
    if (sfx >= 0) {
        AudioSFX3(sfx, pos, vol, pitch);
    }
}


void AudioItSwap(f32 *pos) {
    AudioSFX(0x3A, pos, 0xB4, 0x14);
}

void AudioDemonFireBall(f32 *pos) {
    s32 id = 0x260027;
    if (CurWorld == 3) {
        id = 0x270032;
    }
    if (CurWorld == 4) {
        id = 0x280000;
    }
    if (CurWorld == 6) {
        id = 0x38001F;
    }
    AudioSFX3(id, pos, 0x7F, 0x32);
}

void AudioSuicideYellKill(void) {

    AudioSoundKill(0x37);
}

void AudioSuicideYell(f32 *pos) {
    AudioSFX3(0x37, pos, 0xE0, 0x34);
}


void AudioGolemSwing(f32 *pos) {
    AudioSFX3(golswing, pos, 0xE0, 0xC);
}


void AudioGolemBorn(f32 *pos) {
    AudioSFX(golborn, pos, 0xE0, 0xD);
}


void AudioEnemyShootFireball(f32 *pos) {
    AudioSFX3(0x32, pos, 0x7F, 0x7E);
}

void AudioEnemyShootArrow(f32 *pos) {
    AudioSFX3(0x30, pos, 0x7F, 0x7E);
}

void AudioEnemyWeaponHit(s32 type, f32 *pos) {
    AudioSFX3(0x3C, pos, 0x7F, 0x78);
}


void AudioEnemyHurt(Enemy *e_ptr, s32 dist) {
    s32 idx;
    s32 id;

    idx = enemy_idx[e_ptr->type];
    if (idx >= 0) {
        if (dist == 1) {
            if (e_ptr->org_lvl >= 2) {
                if (e_ptr->damage_count <= 1) {
                    id = monhurt1L3D0[idx];
                } else {
                    id = monhurt1L3D1[idx];
                }
            } else {
                id = monhurt1[idx];
            }
            AudioSFX3(id, e_ptr->objgrp.worldmat[3], 0xE0, 0x23);
        } else {
            if (e_ptr->org_lvl >= 2) {
                if (e_ptr->damage_count <= 1) {
                    id = monhurt2L3D0[idx];
                } else {
                    id = monhurt2L3D1[idx];
                }
            } else {
                id = monhurt2[idx];
            }
            AudioSFX3(id, e_ptr->objgrp.worldmat[3], 0xE0, 0x5F);
        }
    }
}


void AudioEnemyDies(Enemy *e_ptr, s32 dist) {
    s32 idx;
    s32 id;

    idx = enemy_idx[e_ptr->type];
    if (idx >= 0) {
        if (dist == 1) {
            id = e_ptr->org_lvl >= 2 ? monkill1L3[idx] : monkill1[idx];
            AudioSFX3(id, e_ptr->objgrp.worldmat[3], 0xE0, 0x19);
        } else {
            if (e_ptr->org_lvl >= 2) {
                id = monkill2L3[idx];
            } else {
                id = monkill2[idx];
            }
            AudioSFX3(id, e_ptr->objgrp.worldmat[3], 0xE0, 0x55);
        }
    }
}

void AudioEnemyWalk(Enemy *e_ptr) {
    switch (e_ptr->type) {
    case 0x1D:
    case 0x20:
        AudioSFX3(golwalk, e_ptr->objgrp.worldmat[3], 0x7F, 0x1C);
        break;
    }
}

void AudioEnemyBite(Enemy *e_ptr) {
    s32 idx;
    s32 id;

    idx = enemy_idx[e_ptr->type];
    if (idx >= 0) {
        id = e_ptr->org_lvl >= 2 ? monbiteL3[idx] : monbite[idx];
        AudioSFX3(id, e_ptr->objgrp.worldmat[3], 0xB4, 0x4B);
    }
}


static inline s32 FindBossSpeechSound(void) {
    if (BossType > 0) {
        switch (BossType) {
        case 0x29:
            tbuf[0xE] = 0;
            strcat(tbuf, "B");
            break;
        case 0x25:
            tbuf[0xE] = 0;
            strcat(tbuf, "D");
            break;
        case 0x24:
            tbuf[0xE] = 0;
            strcat(tbuf, "C");
            break;
        }
    }
    return AudioFindSound(tbuf, -1, 1);
}

void SetEnemyAudio(s32 idx, char *name) {
    char name1[32];
    char name2[32];
    s32 slot = gLevelEnemyIds[idx];
    s32 count;
    s32 bite;
    char *death = "DIE";

    if (slot >= 0) {
        if (name == NULL || *name == 0) {
            idx = -1;
        }
        enemy_idx[slot] = idx;
        bite = 0;
        switch (slot) {
        case 29:
            sprintf(name1, "GOL%c", LevelLetter(0));
            sprintf(name2, "GOL%c", LevelLetter(0));
            count = 0;
            sprintf(tbuf, "S_GOL%cSTOMP", LevelLetter(0));
            golwalk = AudioFindSound(tbuf, -1, 1);
            sprintf(tbuf, "S_GOL%cBORN", LevelLetter(0));
            golborn = AudioFindSound(tbuf, -1, 1);
            sprintf(tbuf, "S_GOL%cSWING", LevelLetter(0));
            golswing = AudioFindSound(tbuf, -1, 1);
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
            strcpy(name1, name);
            strcpy(name2, name);
            count = 0;
            if (slot != 0x1D) {
                bite = 1;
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
            if (gLevelEnemyVariant[idx] >= 10 || BossType >= 0) {
                sprintf(name1, "%s2", name);
                sprintf(name2, "%s2", name);
                count = 2;
            } else {
                sprintf(name1, "%s1", name);
                sprintf(name2, "%s2", name);
                count = 1;
            }
            if (slot == 2 || slot == 8 || slot == 0x13 || slot == 0x11 || slot == 0x18 || slot == 0x19) {
                bite = 1;
            } else if (slot == 0xB) {
                bite = 2;
            }
            break;

        case 27:
            sprintf(name1, "%s1", name);
            sprintf(name2, "%s1", name);
            count = 0;
            break;
        }

        sprintf(tbuf, "S_%s%sCLOSE", name1, death);
        monkill1[idx] = FindBossSpeechSound();
        sprintf(tbuf, "S_%s%sCLOSE", name2, death);
        monkill1L3[idx] = FindBossSpeechSound();
        sprintf(tbuf, "S_%s%sFAR", name1, death);
        monkill2[idx] = FindBossSpeechSound();
        sprintf(tbuf, "S_%s%sFAR", name2, death);
        monkill2L3[idx] = FindBossSpeechSound();
        if (count < 2) {
            sprintf(tbuf, "S_%sHITCLOSE", name1);
            monhurt1[idx] = FindBossSpeechSound();
            sprintf(tbuf, "S_%sHITFAR", name1);
            monhurt2[idx] = FindBossSpeechSound();
        }
        if (count != 0) {
            sprintf(tbuf, "S_%sHIT1CLOSE", name2);
            monhurt1L3D0[idx] = FindBossSpeechSound();
            sprintf(tbuf, "S_%sHIT2CLOSE", name2);
            monhurt1L3D1[idx] = FindBossSpeechSound();
            sprintf(tbuf, "S_%sHIT1FAR", name2);
            monhurt2L3D0[idx] = FindBossSpeechSound();
            sprintf(tbuf, "S_%sHIT2FAR", name2);
            monhurt2L3D1[idx] = FindBossSpeechSound();
        } else {
            sprintf(tbuf, "S_%sHITCLOSE", name2);
            monhurt1L3D0[idx] = FindBossSpeechSound();
            monhurt1L3D1[idx] = monhurt1L3D0[idx];
            sprintf(tbuf, "S_%sHITFAR", name2);
            monhurt2L3D0[idx] = FindBossSpeechSound();
            monhurt2L3D1[idx] = monhurt2L3D0[idx];
        }
        if (bite == 2) {
            sprintf(tbuf, "S_%sSTRIKE", name1);
            monbite[idx] = FindBossSpeechSound();
            sprintf(tbuf, "S_%sSTRIKE", name2);
            monbiteL3[idx] = FindBossSpeechSound();
        } else if (bite == 1) {
            sprintf(tbuf, "S_%sBITE", name1);
            monbite[idx] = FindBossSpeechSound();
            sprintf(tbuf, "S_%sBITE", name2);
            monbiteL3[idx] = FindBossSpeechSound();
        }
    }
}



void InitEnemyAudio(void) {
    s32 i;

    for (i = 0; i < 45; i++) {
        enemy_idx[i] = -1;
    }
    golwalk = -1;
    golborn = -1;
    golswing = -1;
}


void AudioVolSfx(s32 change) {
    s32 saved = attract_audio_flag;
    attract_audio_flag = 1;
    if (change != 0) {
        AudioSFX2(0x14, 0x7F, 0x7F, 1);
    } else {
        AudioSFX2(snd_volsfx[snd_volsfx_idx], 0x7F, 0x7F, 1);
        if (++snd_volsfx_idx >= 2) {
            snd_volsfx_idx = 0;
        }
    }
    attract_audio_flag = saved;
}


void AudioClick2(s32 player, s32 num) {
    s32 val = pantab[player];
    AudioSFX2(snd_click[num], val, 0x7F, 0x7D);
}

void AudioClick(s32 player, s32 num) {
    s32 val = pantab[player];
    AudioSFX2(snd_click2[num], val, 0x7F, 0x7D);
}


void AudioWeaponHitBarrel(f32 *pos) {
    AudioSFX3(0x3C, pos, 0x7F, 0x78);
}

void AudioWeaponReflect(s32 type, f32 *pos) {
    if (Time >= 1.0 + ricochet_time) {
        AudioSFX3(0x41, pos, 0x7F, 0x28);
        ricochet_time = Time;
    }
}


void AudioWalk(s32 player, s32 rightflag, s32 floortype) {
    s32 id = snd_walk[rightflag][floortype];

    AudioSFX3(id, players[player].pos, 0x7F, 0x7D);
}

void AudioPotion(s32 color, f32 *pos, s32 shield) {
    AudioSFX(snd_potion[shield][color], pos, 0x7F, 0xF);
}

void AudioDamageTile(f32 *pos, s32 type) {
    s32 id;

    if (type < 7) {
        id = snd_hazard[CurWorld][type];
        if (id == 0x260027 && BossType == 0x22) {
            id = 0x2E0009;
        }
        if (id >= 0) {
            if (id == 0x250002 || id == 0x28002E) {
                AudioSFX(id, pos, 0xB4, 0x32);
            } else {
                AudioSFX(id, pos, 0x7F, 0x32);
            }
        }
    }
}


void AudioPlayerXray(s32 player) {
    AudioSFX(0x51, players[player].col_pos, 0x7F, 0x3C);
}


void AudioPlayerHalo(s32 player) {
    AudioSFX(0x52, players[player].col_pos, 0xE0, 0x3C);
}


void AudioHeartBeat(s32 player) {
    f32 v = players[player].health;
    s32 snd = pantab[player];

#ifdef PLATFORM_PC
    if (net_remote(player)) {
        return;
    }
#endif
    if (v <= 10.0) {
        AudioSFX2(0, snd, 0xCA, 9);
    } else if (v < 25.0) {
        AudioSFX2(0, snd, 0xB1, 9);
    } else if (v < 100.0) {
        AudioSFX2(0, snd, 0x98, 9);
    } else {
        AudioSFX2(0, snd, 0x7F, 9);
    }
}

void AudioPlayerDies(s32 player) {
    Player *p;
    s32 id;

    p = &players[player];
    if (p->state == 1) {
#ifdef PLATFORM_PC
        if (net_remote(player)) {
            return;
        }
#endif
        AudioSFX(1, p->pos, 0x7F, 8);
        id = snd_dievox[p->char_type];
        if (p->flags & 0x400) {
            id = 0x62;
        }
#ifdef PLATFORM_PC
        net_hero_sound(player, 1, 0x7F, 8);
        net_hero_sound(player, id, 0xE0, 7);
#endif
        AudioSFX(id, p->pos, 0xE0, 7);
    }
}


void AudioPlayerHit(s32 player, s32 type) {
    if (players[player].state == 1) {
#ifdef PLATFORM_PC
        if (net_remote(player)) {
            return;   /* the hero's own PC sends this one (net_hero_sound) */
        }
        net_hero_sound(player, snd_dmg[type][BASE_COLOR(player)], 0x7F, 0x4A);
#endif
        AudioSFX(snd_dmg[type][BASE_COLOR(player)], players[player].pos, 0x7F, 0x4A);
    }
}

s32 AudioBossKey(f32 *pos) {
    s32 id = snd_bosskey[CurWorld];
    s32 ret = id;
    if (id >= 0) {
        ret = AudioSFX(ret, pos, 0xE0, 6);
    }
    return ret;
}


void AudioTurboDefense(s32 player) {
    AudioSFX(5, players[player].effectpos, 0x7F, 0x13);
}


void AudioGauntletR(s32 player) {
    AudioSFX(0x5D, players[player].col_pos, 0xE0, 0x28);
}


void AudioGauntletL(s32 player) {
    AudioSFX(0x5C, players[player].col_pos, 0xE0, 0x28);
}


void AudioMask(s32 player) {
    AudioSFX(0x5B, players[player].col_pos, 0xE0, 0x28);
}


void AudioHorn(s32 player) {
    AudioSFX(0x5A, players[player].col_pos, 0xE0, 0x28);
}


void AudioPlayerBreath(s32 player) {
    s32 id;
    u32 flags = players[player].flags;
    if (flags & 0x10) {
        id = 0x47;
    } else if (flags & 0x20) {
        id = 0x48;
    } else if (flags & 0x40) {
        id = 0x49;
    } else {
        return;
    }
    AudioSFX(id, players[player].col_pos, 0xE0, 0x28);
}

void AudioPlayerTurbo(s32 player, s32 level, s32 dist) {
    u32 flags = players[player].flags;
    s32 type = players[player].char_type;
    f32 *slot = players[player].pos;

    if (flags & 0x400) {
        AudioSFX(0x5F, slot, 0xE0, 0x10);
    } else {
        switch (level) {
        case 0:
            AudioSFX(snd_turboA[type][dist], slot, 0xE0, 0x13);
            break;
        case 1:
            AudioSFX(snd_turboB[type], slot, 0xE0, 0x11);
            break;
        case 2:
            AudioSFX(snd_turboC[type], slot, 0xE0, 0x10);
            break;
        }
    }
}


void AudioThrowWeapon(s32 player) {
    s32 flags = players[player].atts_damagetype;

    if (flags & 0x580000) {
        AudioSFX3(0x42, players[player].pos, 0x7F, 0x28);
        return;
    }
    switch (flags & 0xF) {
    case 1:
        AudioSFX3(0x44, players[player].pos, 0x7F, 0x28);
        break;
    case 2:
        AudioSFX3(0x46, players[player].pos, 0x7F, 0x28);
        break;
    case 3:
        AudioSFX3(0x45, players[player].pos, 0x7F, 0x28);
        break;
    case 4:
        AudioSFX3(0x43, players[player].pos, 0x7F, 0x28);
        break;
    default:
        AudioSFX3(snd_throw[players[player].char_type], players[player].pos, 0x7F, 0x2A);
        break;
    }
}


void AudioPlayerStolen(s32 me, s32 thief) {
    Player *p;
    s32 vol;

    p = &players[me];
    if (!(p->flags & 0x400) && snd_stolen[p->char_type] >= 0) {
#ifdef PLATFORM_PC
        if (net_remote(thief)) {
            return;
        }
        net_hero_sound(me, snd_stolen[p->char_type], 0xC0, 0x6E);
#endif
        vol = AudioAng(p->pos);
        AudioQueAdd4(snd_stolen[p->char_type], 0xC0, vol, 0x6E, -1.0f, 1.0f);
    }
}

void AudioPlayerPoison(s32 player) {
    Player *p;
    s32 id;
    s32 vol;

    p = &players[player];
    id = snd_poison[p->char_type];
    if (id >= 0) {
        vol = AudioAng(p->pos);
        if (p->flags & 0x400) {
            id = 0x62;
        }
#ifdef PLATFORM_PC
    if (net_remote(player)) {
        return;   /* the hero's own PC sends this one (net_hero_sound) */
    }
    net_hero_sound(player, id, 0xC0, 0x42);
#endif
        AudioQueAdd4(id, 0xC0, vol, 0x42, -1.0f, 1.0f);
    }
}


static inline Player *PlayerByIndex(s32 i) {
    return &players[i];
}

void AudioPlayerEatSFX(s32 player, s32 type) {
    Player *p = PlayerByIndex(player);
    s32 vol;

#ifdef PLATFORM_PC
    if (net_remote(player)) {
        return;   /* the hero's own PC sends this one (net_hero_sound) */
    }
#endif
    if ((s32)RandInt(4) == 0) {
        if (!(p->flags & 0x400)) {
            if (snd_eat[p->char_type][type] >= 0) {
                vol = AudioAng(p->pos);
#ifdef PLATFORM_PC
                net_hero_sound(player, snd_eat[p->char_type][type], 0xC0, 0x42);
#endif
                AudioQueAdd4(snd_eat[p->char_type][type], 0xC0, vol, 0x42, -1.0f, 1.0f);
            }
        }
    } else {
        type = snd_eatsfx[p->char_type];
        if (type >= 0) {
            vol = AudioAng(p->pos);
            if (p->flags & 0x400) {
                type = 0x61;
            }
#ifdef PLATFORM_PC
            net_hero_sound(player, type, 0xC0, 0x42);
#endif
            AudioQueAdd4(type, 0xC0, vol, 0x42, -1.0f, 1.0f);
        }
    }
}

void AudioPlayerSeverePain(s32 player) {
    Player *p;
    s32 sound;
    s32 id;

    p = &players[player];
    if (p->state == 1 && !(p->shield_flags & 0x10000)) {
        id = sound = snd_die[p->char_type];
        if (sound >= 0) {
            if (p->flags & 0x400) {
                id = 0x60;
            }
#ifdef PLATFORM_PC
    if (net_remote(player)) {
        return;   /* the hero's own PC sends this one (net_hero_sound) */
    }
    net_hero_sound(player, id, 0xE0, 0x3E);
#endif
            AudioSFX(id, p->pos, 0xE0, 0x3E);
        }
    }
}


void AudioPlayerPain(s32 player) {
    Player *p;
    s32 id;
    s32 vol;

    p = &players[player];
    if (p->state == 1) {
        vol = AudioAng(p->pos);
        id = snd_pain[p->char_type][RandInt(4)];
        if (p->flags & 0x400) {
            id = 0x60;
        }
#ifdef PLATFORM_PC
    if (net_remote(player)) {
        return;   /* the hero's own PC sends this one (net_hero_sound) */
    }
    net_hero_sound(player, id, 0xE0, 0x64);
#endif
        AudioQueAdd4(id, 0xE0, vol, 0x64, -1.0f, 1.0f);
    }
}


void AudioTimeRunsOut(void) {
    AudioFX(0xC0085, 0xE0, 0x14);
}

void AudioGrabGold(void) {
    if (GoodWizard <= 2) {
        AudioAnyQueAdd4(1, 0x10029, 0xE0, 0x7F, 2, -1.0f, 1.0f);
    }
}


void AudioGameOver(void) {
    AudioFX(0x1005A, 0xE0, 0x14);
}

s32 AudioSecretChar(void) {
    s32 id = 0x3B0025;

    if (GoodWizard <= 2) {
        AudioAnyQueAdd4(1, id, 0xE0, 0x7F, 2, -1.0f, 1.0f);
    }
    return 0x3B0025;
}

void AudioCountDown(s32 num) {
    if (num < 0 || num > 10) {
        return;
    }
    AudioFX(snd_count[num], 0xE0, num + 0x15);
}


void AudioNumRunesFound(s32 num) {
    s32 id;

    if (num > 0) {
        if (num == 1) {
            if (GoodWizard <= 2) {
                AudioAnyQueAdd4(1, 0x10030, 0xE0, 0x7F, 2, -1.0f, -1.0f);
            }
        } else if (num <= 0xC) {
            id = snd_rune[num - 2];
            if (GoodWizard <= 2) {
                AudioAnyQueAdd4(1, id, 0xE0, 0x7F, 2, -1.0f, -1.0f);
            }
            if (GoodWizard <= 2) {
                AudioAnyQueAdd4(1, 0x10031, 0xE0, 0x7F, 2, -1.0f, -1.0f);
            }
        }
    }
}


void DoAudioTallySFX(s32 flag) {
    s32 id;
    s32 snd;

    snd = id = snd_tally[PrevGameWorld];
    if (id >= 0) {
        if (flag != 0) {
            if (AudioSoundExists(snd) == 0) {
                AudioLOOP(snd, 0, 0xE0, 0x7B);
            }
        } else if (AudioSoundExists(snd) != 0) {
            AudioSoundKill(snd);
        }
    }
}


void AudioMapDot(void) {
    s32 id = snd_mapdot[CurWorld];
    s32 ret = id;
    if (id >= 0) {
        ret = AudioFX(ret, 0xE0, 0x1E);
    }
}


static inline sound_data *GetWorldSound(s32 idx) {
    if (idx >= 0) {
        sound_data *e = &world_data->sounds[idx];
        if (e->idx >= 0) {
            return e;
        }
    }
    return NULL;
}

void AudioEnterNextStage(void) {
    struct audio_data *p = level_data->audio;
    sound_data *e = GetWorldSound(p->entersnd);
    s32 id;

    if (e != NULL && p->namesnd >= 0) {
        id = e->idx;
        if (GoodWizard <= 2) {
            AudioAnyQueAdd4(1, id, 0xE0, 0x7F, 2, -1.0f, -1.0f);
        }
        id = level_data->audio->namesnd;
        if (GoodWizard <= 2) {
            AudioAnyQueAdd4(1, id, 0xE0, 0x7F, 2, -1.0f, -1.0f);
        }
    }
}


void AudioWaitToExit(s32 player) {
    s32 id = (CurWorld == 0xD) ? 0x30014 : 0x2000C;
    s32 before = -1;

    AudioWithName(before, player, id, -1, 5.0f);
}

void AudioHeroicEffort(s32 player) {
    s32 vol = pantab[player];

    if (GoodWizard <= 2) {
        AudioAnyQueAdd4(1, 0x10001, 0xE0, vol, 2, -1.0f, 3.0f);
    }
}

void AudioSuchBravery(s32 player) {
    s32 vol = pantab[player];

    if (GoodWizard <= 2) {
        AudioAnyQueAdd4(1, 0x10000, 0xE0, vol, 2, -1.0f, 3.0f);
    }
}

void AudioRuneGetCloser(f32 *pos) {
    s32 vol = AudioAng(pos);

    if (GoodWizard <= 2) {
        AudioAnyQueAdd4(1, 0x20033, 0xE0, vol, 2, -1.0f, 3.0f);
    }
}

void AudioRuneIsNear(f32 *pos) {
    s32 vol = AudioAng(pos);

    if (GoodWizard <= 2) {
        AudioAnyQueAdd4(1, 0x20034, 0xE0, vol, 2, -1.0f, 3.0f);
    }
}

void AudioNeedFood(s32 param, s32 player) {
    switch (param) {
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

void AudioWelcomeBack(s32 player, s32 withname) {
    s32 vol = pantab[player];

    if (withname != 0) {
        AudioWithName(0xC0084, player, -1, -1, 10.0f);
    } else if (GoodWizard <= 2) {
        AudioAnyQueAdd4(1, 0xC0084, 0xE0, vol, 2, -1.0f, 10.0f);
    }
}

void AudioWelcome(s32 player, s32 withname) {
    s32 vol = pantab[player];

    if (withname != 0) {
        AudioWithName(0xC0083, player, -1, -1, 10.0f);
    } else if (GoodWizard <= 2) {
        AudioAnyQueAdd4(1, 0xC0083, 0xE0, vol, 2, -1.0f, 10.0f);
    }
}

static inline f32 AudioNameQueAdd(s32 id, s32 vol, f32 f) {
    if (GoodWizard > 2) {
        return 0.0f;
    }
    return AudioAnyQueAdd4(1, id, 0xE0, vol, 2, -1.0f, f);
}

void AudioWithName(s32 before, s32 player, s32 after, s32 after2, f32 max) {
    s32 type;
    s32 kind;
    s32 vol;
    s32 id1;
    s32 id2;
    
    vol = pantab[player];
    type = players[player].character;
    kind = BASE_COLOR(players[player].class_id);
    if (players[player].flags & 0x400) {
        id1 = -1;
        id2 = (before != -1) ? 0x1002A : 0x1002B;
    } else if (audio_select_state != 0) {
        id1 = (before != -1) ? snd_pcolor1s[kind] : snd_pcolor2s[kind];
        id2 = (before != -1) ? snd_pname1s[kind][type] : snd_pname2s[kind][type];
    } else {
        id1 = (before != -1) ? snd_pcolor1[kind] : snd_pcolor2[kind];
        id2 = (before != -1) ? snd_pname1[kind][type] : snd_pname2[kind][type];
    }
#ifdef PLATFORM_PC
    if (!(players[player].flags & 0x400) && id2 >= 0) { /* a new colour is said with its own word */
        id2 |= narrator_word(players[player].class_id, before == -1) << NARRATOR_SHIFT;
    }
#endif

    if (before >= 0) {
        max = AudioNameQueAdd(before, vol, max);
        if (max) {
            max = -1.0f;
        } else {
            return;
        }
    }
    if (id1 >= 0) {
        max = AudioNameQueAdd(id1, vol, max);
        if (max) {
            max = -1.0f;
        } else {
            return;
        }
    }
    if (id2 >= 0) {
        max = AudioNameQueAdd(id2, vol, max);
        if (max) {
            max = -1.0f;
        } else {
            return;
        }
    }
    if (after >= 0) {
        max = AudioNameQueAdd(after, vol, max);
        if (max) {
            max = -1.0f;
        } else {
            return;
        }
    }
    if (after2 >= 0) {
        AudioNameQueAdd(after2, vol, max);
    }
}


void InitNameAudio(void) {
    s32 i;
    s32 j;

    for (i = 0; i < 4; i++) {
        for (j = 0; j < 16; j++) {
            sprintf(tbuf, "S_%s%s1", player_color_uc[i], player_desc_uc[j]);
            snd_pname1[i][j] = AudioFindSound(tbuf, -1, 1);
            sprintf(tbuf, "S_%s%s2", player_color_uc[i], player_desc_uc[j]);
            snd_pname2[i][j] = AudioFindSound(tbuf, -1, 1);
        }
        snd_pcolor1[i] = -1;
        snd_pcolor2[i] = -1;
    }
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 16; j++) {
            sprintf(tbuf, "S_%s%s1S", player_color_uc[i], player_desc_uc[j]);
            snd_pname1s[i][j] = AudioFindSound(tbuf, -1, 1);
            sprintf(tbuf, "S_%s%s2S", player_color_uc[i], player_desc_uc[j]);
            snd_pname2s[i][j] = AudioFindSound(tbuf, -1, 1);
        }
        snd_pcolor1s[i] = -1;
        snd_pcolor2s[i] = -1;
    }
}

void AudioSecretTimer(s32 left) {
    s32 id;

    if (left == 0) {
        id = 0x19;
    } else {
        id = (left & 1) ? 0x18 : 0x17;
    }
    AudioSFX(id, 0, 0x7F, 4);
}


void DoTimestopSound(void) {
    s32 state;
    s32 i;
    s32 j;
    s32 k;
    s32 h;

    state = 0;
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (players[i].state == 1 && players[i].hourglass_flag != 0) {
            for (j = 0; j < 4; j++) {
                if (SandglassBlit[j] != 0) {
                    MBBlitSetHide(SandglassBlit[j], 0);
                }
            }
            for (k = 0; k < 11; k++) {
                if (players[i].powerup[k].specialflags & 8) {
                    modify_sandglass(MaxStopTime, players[i].powerup[k].timeleft);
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
                AudioLOOP(0x53, NULL, 0x7F, 0x71);
            } else {
                AudioLOOP(0x53, players[i].col_pos, 0x7F, 0x71);
            }
        }
        h = AudioPriExists(0x71);
        if (h != 0) {
            AudioTrackPan(h, state == 1 ? AudioAng(NULL) : AudioAng(players[i].col_pos));
        }
    } else {
        if (CurWorld != 0xC) {
            for (j = 0; j < 4; j++) {
                if (SandglassBlit[j] != 0) {
                    MBBlitSetHide(SandglassBlit[j], 1);
                }
            }
        }
        AudioSoundKill(0x53);
    }
}

void KillItemSound(u32 track) {
    AudioTrackKill(track);
}


s32 DoItemSound(s32 s, f32* pos, s32 lowerbg, s32 *tid, s32 *track, f32 rate) {
    f32 f;
    s32 result;
    s32 vol;
    s32 pri;
    s32 n;
    f32 scale;

    if (s < 0) {
        return 0;
    }
    scale = 224.0f * rate;
    vol = scale * level_data->soundvol;
    if (SumnerActive() != 0 || trig_cam_active != 0 || StopTime != 0) {
        vol = 0x10;
    }
    pri = 0x70;
    if (game_mode != 0x4014 && game_mode != 0x400C && end_of_stage == 0) {
        if (vol < 0) {
            vol = 0;
        }
        if (CurWorld == 0xC && CurLevel == 0) {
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
        if (lowerbg & 2) {
            pri = 3;
        }
        result = 1;
        if (*track != 0 && !(*track & AudioFindSoundTracks(s))) {
            *track = 0;
        }
        if (*track == 0) {
            if (*tid == 0) {
                *tid = AudioLOOP(s, pos, vol, pri);
                result = 3;
            }
            if (*tid != 0) {
                *track = AudioFindTID(*tid);
                if (*track & (*track - 1)) {
                    FatalErrorf("ITEM-SOUND 0x%08x TID %d **BAD** TRACK %08x\n", s, *tid, *track);
                }
                result = 2;
            }
        }
        if (*track != 0) {
            s = AudioAng(pos);
            AudioTrackVol(*track, vol);
            AudioTrackPan(*track, s);
        }
        if (lowerbg & 1) {
            f = 1.0 - 0.5 * rate;
            scale = 0.5f;
            BGMusicLowerTime = Time + scale;
            if (f < 0.0) {
                f = 0.0f;
            } else if (f < 0.2) {
                f = 0.2f;
            } else if (f > 1.0) {
                f = 1.0f;
            }
            BGMusicLowerAmt = f;
        }
        return result;
    }
    *tid = 0;
    *track = 0;
    AudioSoundKill(s);
    return 0;
}

void AudioDeathHurt(f32* pos) {
    if (AudioSoundExists(0x65) == 0) {
        AudioSFX(0x65, pos, 0x7F, 0x16);
    }
}


void AudioDeathDies(f32* pos) {
    AudioSFX(0x65, pos, 0x7F, 0x16);
}


void AudioDeathLaugh(f32* pos) {
    AudioSFX(0x68, pos, 0xE0, 0xC);
}


void AudioDeathShatter(f32* pos) {
    AudioSFX(0x67, pos, 0xE0, 0xD);
}

void kill_death_sound(void) {

    AudioSoundKill(0x66);
}

void do_death_sound(f32* pos, s32 player) {
    s32 p;

    if (AudioSoundExists(0x66) == 0) {
        AudioLOOP(0x66, pos, 0x7F, 0x6F);
    }
    p = AudioPriExists(0x6F);
    if (p != 0) {
        AudioTrackPan(p, AudioAng(pos));
    }
}

void AudioStreamStart(char *desc, s32 stereo) {
    sprintf(streambuf, "%s", desc);
    strcat(streambuf, ".ads");
    AudioStreamPlay(volMusic & 0xFFFF, 0, stereo);
}


void LowerBGMusic(f32 time, f32 amt) {

    BGMusicLowerTime = Time + time;
    if (amt < 0.0) {
        amt = 0.0f;
    } else if (amt < 0.2) {
        amt = 0.2f;
    } else if (amt > 1.0) {
        amt = 1.0f;
    }
    BGMusicLowerAmt = amt;
}


void AudioTuneUpdateVol(s32 vol) {
#ifndef PLATFORM_PC   /* the PC's Music volume reaches a playing tune by itself */
    s32 temp = AudioPriExists(1);

    if (temp != 0) {
        AudioTrackMusicVol(temp, vol);
    }
#endif
}


void ShopMusicEnd(void) {
    AudioPriKill(1);
}


void ShopMusicStart(void) {
    s8 c;
    s32 h;

    AudioSoundKill(0xC0000);
    if (BGMusicIdx >= 0) {
        AudioStreamStop();
    }
    BGMusicIdx = -1;
    BGMusicArea = -1;
    c = LevelLetter(0);
    if (c >= 0x4C) {
        c = 0x41;
    }
    sprintf(tbuf, "SHOP_%c", c);
    AudioLoadStage(tbuf, 0);
    sprintf(tbuf, "S_SHOP_%c", c);
    if ((h = AudioFindSound(tbuf, -1, 1)) >= 0) {
        AudioFX(h, volMusic, 1);
    }
}

void MapMusicEnd(void) {
    AudioPriKill(1);
}

void MapMusicStart(void) {
    s8 c = LevelLetter(0);
    s32 h;

    AudioSoundKill(0xC0000);
    if (BGMusicIdx >= 0) {
        AudioStreamStop();
    }
    BGMusicIdx = -1;
    BGMusicArea = -1;
    if (c != 0x53 && c != 0x4C) {
        sprintf(tbuf, "MAP_%c", c);
        AudioLoadStage(tbuf, 0);
        sprintf(tbuf, "S_MAP_%c", LevelLetter(0));
        if ((h = AudioFindSound(tbuf, -1, 1)) >= 0) {
            AudioFX(h, volMusic, 1);
        }
    }
}

void AudioSelect(s32 state) {
    if (audio_select_state != state) {
        if (audio_select_state == 0) {
            AudioLoadStage("SELECT", 0);
        }
        switch (state) {
        case 1:
            AudioFX(0xC0000, volMusic, 1);
            break;
        case 0:
        default:
            AudioSoundKill(0xC0000);
            break;
        }
        audio_select_state = state;
    }
}

#ifdef PLATFORM_PC
extern s32 pc_keep_music;   /* audio.c */

/* Each class has a sound bank of its own, which was loaded with the level for the heroes who stood in it then. Who comes
 * later (a hero of another PC, somebody who joins in the middle) had no voice and no attack sounds. */
static void pc_hero_banks(void) {
    char part[16];
    s32 i;

    if (game_mode != MG_PLAY || end_of_stage != 0) {
        return;
    }
    pc_keep_music = 1;
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (players[i].state == 1) {
            sprintf(part, "PLAYER%d", (int)i + 1);
            if (AudioReplaceBank(part, player_desc_uc[players[i].char_type], 2) != 2) {
                AudioStillLoading(0);
                host_log("sound: player %d's %s\n", (int)i + 1, player_desc_uc[players[i].char_type]);
            }
        }
    }
    pc_keep_music = 0;
}
#endif

void BGMusicUpdate(void) {
    f32 newVolF;
    s32 volDelta;
    s32 vol;

#ifdef PLATFORM_PC
    pc_hero_banks();
#endif
    if (AudioEnabled() != 0 && BGMusicIdx >= 0) {
        BGPlayStream();
        if (attn_change_now == 1 && attn_area != BGMusicArea && level_data->audio->nareas > 1) {
            vol = BGMusicCurVol;
            /* the cast is a no-op on an s32, but without it the code changes */
            if ((s32) BGMusicCurVol > 3) {
                vol -= 3;
            }
        } else if (Time < BGMusicLowerTime) {
            vol = (f32)volMusic * BGMusicLowerAmt;
        } else {
            vol = volMusic;
        }
        if (vol != BGMusicCurVol) {
            volDelta = vol - BGMusicCurVol;
            if (volDelta > 8) {
                vol = BGMusicCurVol + 8;
            }
            if (volDelta < -8) {
                vol = BGMusicCurVol - 8;
            }
            BGMusicCurVol = vol;
            newVolF = (f32) vol;
            AudioStreamSetVolume((s32) (newVolF * level_data->musicvol), newVolF);
        }
    }
}


void BGMusicStop(void) {
    if (BGMusicIdx >= 0) {
        AudioStreamStop();
    }
    BGMusicIdx = -1;
    BGMusicArea = -1;
}


void BGMusicStart(void) {
    s32 val = (CurWorld << 8) | (CurLevel & 0xFF);

    while (AudioStillPlaying(1)) {
        serve_busy(-1);
    }
    audio_stop_all();
    audio_select_state = 0;
    AudioLoadStage((char*)level_data->audio, 0);
    BGMusicIdx = val;
    BGMusicCurVol = volMusic;
    BGMusicArea = 0;
    BGMusicLowerTime = 0.0f;
    attn_area = 0;
    attn_change_now = 0;
    ricochet_time = 0.0f;
    streampart = 0;
    BGPlayStream();
    AudioWorldInit();
}


void AudioLoadStage(char *desc, s32 bgload) {
    char tbuf1[16];
    s32 i;
    s32 mode = bgload ? 2 : 1;
    Player* p;

    if (bgload == 0) {
        AudioQueEmpty();
    }
    for (i = 0; i < MAX_PLAYERS; i++) {
        p = &players[i];
        if (p->state != 0 && p->state != 2) {
            sprintf(tbuf1, "PLAYER%d", i + 1);
            AudioReplaceBank(tbuf1, player_desc_uc[p->char_type], mode);
        }
    }
    AudioReplaceBank("LEVELS", desc, mode);
    if (CurWorld == 0xD) {
        AudioReplaceBank("VOICE2", "TOWAMB", mode);
    } else {
        AudioReplaceBank("VOICE2", "VOICE2", mode);
    }
    if (bgload == 0) {
        while (AudioStillLoading(1) != 0) {
            serve_busy(-1);
        }
    }
}

void BGPlayStream(void) {
    s32 err = 0;
    s32 track;
    s32 last = 0;
    s32 sel;
    s32 req;
    char name[16];

    if (stream_playing() != 0) {
        if (attn_area == BGMusicArea || attn_change_now < 1 || (attn_change_now < 2 && BGMusicCurVol > 3)) {
            return;
        }
        if (level_data->audio->nareas <= 1) {
            attn_area = 0;
            attn_change_now = 0;
            return;
        }
    }
    if (level_data->audio != NULL && AudioLoading == 0) {
        req = attn_area;
        sel = req;
        if (req < 0) {
            sel = 0;
        }
        if (sel >= level_data->audio->nareas) {
            sel = level_data->audio->nareas - 1;
        }
        if (sel != BGMusicArea) {
            streampart = 0;
        }
        if (sel != BGMusicArea || streampart != oldstreampart) {
            streamloopcnt = 0;
        } else {
            streamloopcnt++;
        }
        BGMusicArea = sel;
        oldstreampart = streampart;
        track = level_data->audio->stereo;
        if (level_data->audio->nareas == 1) {
            sprintf(name, "%s", level_data->audio->stream);
        } else {
            sprintf(name, "%s%c", level_data->audio->stream, letter[BGMusicArea]);
        }
        if (level_data->audio->nparts[BGMusicArea] > 1) {
            sprintf(tbuf, "%s_%d", name, streampart + 1);
        } else {
            strcpy(tbuf, name);
        }
        strcat(tbuf, ".ads");
        if (streampart + 1 == level_data->audio->nparts[BGMusicArea]) {
            last = 1;
        }
        if (last != 0 && level_data->audio->nareas == 1) {
            last = 2;
        }
        if (FileExists("streams", tbuf) == 0) {
            Errorf("Audio stream does not exist: %s", tbuf);
            err = -1;
        } else {
            sprintf(streambuf, "%s", tbuf);
            attn_change_now = 0;
            if (AudioStreamPlay((u16)(s32)(BGMusicCurVol * level_data->musicvol), last, track) < 0) {
                Errorf("Audio stream won't play: %s", tbuf);
                err = -2;
            }
        }
        if (err != 0) {
            AudioStreamStop();
            if (last != 0) {
                set_stream_playing(1);
            } else {
                streampart++;
                set_stream_playing(0);
            }
        }
    }
}


static inline void FormatElevSoundName(char *buf, char *name, const char *star, const char *a, const char *b) {
    if (*name == '*') {
        sprintf(buf, star, name + 1);
    } else if (level_data->bosstype >= 0) {
        sprintf(buf, a, name, LevelLetter(0));
    } else {
        sprintf(buf, b, name, LevelLetter(0));
    }
}

void AudioWorldInit(void) {
    u32 i;
    ElevSound best = sElevPairNone;
    s32 a;
    s32 b;

    for (i = 0; i < 6; i++) {
        FormatElevSoundName(tbuf, elev_desc[i], "S_%sROTATE", "S_ELV%s%cB", "S_ELV%s%c");
        elev_sound[i].move = AudioFindSound(tbuf, -1, 0);
        if (elev_sound[i].move >= 0) {
            FormatElevSoundName(tbuf, elev_desc[i], "S_%sSTOP", "S_ELV%sSTP%cB", "S_ELV%sSTP%c");
            elev_sound[i].stop = AudioFindSound(tbuf, -1, 0);
            if (best.move < 0 && (a = elev_sound[i].move) >= 0 && (b = elev_sound[i].stop) >= 0) {
                best.move = a;
                best.stop = b;
            }
        }
    }
}

void AudioStopAll(void) {
    audio_stop_all();
    audio_select_state = 0;
}

void setup_audio(void) {
    s32 i;

    mono_flag = 0;
    audio_init();
    InitNameAudio();
    for (i = 0; i < 45; i++) {
        enemy_idx[i] = -1;
    }
    golwalk = -1;
    golborn = -1;
    golswing = -1;
}


/* .sdata */
s32 BGMusicIdx = -1;
s32 BGMusicArea = -1;
f32 BGMusicLowerAmt = 0.5f;
s32 snd_click2[2] = {11, 12};
s32 snd_click[2] = {24, 23};
s32 snd_volsfx[2] = {0, 38};
/* golwalk/golborn/golswing: Xbox SOUNDS.OBJ data names; S_GOL%cSTOMP/BORN/SWING,
 * played by AudioEnemyWalk (golem types), AudioGolemBorn, AudioGolemSwing */
s32 golwalk = -1;
s32 golborn = -1;
s32 golswing = -1;

/* .sbss (emitted in reverse definition order) */
s32 missed_rune_idx;
s32 missed_legend_idx;
u32 snd_volsfx_idx;
f32 BGMusicLowerTime;
s32 BGMusicCurVol;
s32 audio_select_state;
f32 ricochet_time;
