/* Co-op rules: the PC's own additions to the couch game, on the Coop Rules page (Options).
 * coop.ini beside the program, [Coop], each 0 or 1 (0: as the original game) but MultiplayerMode:
 *   Revive      a fallen hero can be brought back by a teammate who stands at the spot, and returns at the next level
 *   SharedLoot  gold is split evenly between the heroes in play; everything else stays with who picks it up
 *   SharedXP    the experience for each kill is split evenly between the heroes still standing
 *   PartyCameras  (on by default) a hero who walks out of the shared view gets a window of their own (party.h)
 *   PlayerMarkers (on by default) arrows on the edge of the screen point to heroes who are out of view (party.c)
 *   HeroCollision (on by default) heroes block and push each other, as in the original; off: they walk through each other
 *   VeteranMode (on by default) each hero beyond the first adds 35% enemy health, 25% enemy damage, 25% spawn rate and most enemies at
 *               once, and 35% experience and gold (heroes are counted when a level starts)
 *   MultiplayerMode  Friendly Fire in the menus, the original's own option: 0 off, 1 shots stun other heroes, 2 shots hurt them; GamePrefs.multiplayer
 *               follows it (options.c pc_prefs_frame) */
#ifndef PORT_COOP_H
#define PORT_COOP_H
#ifdef __cplusplus
extern "C" {
#endif

typedef struct CoopSettings {
    int revive, shared_loot, shared_xp, veteran, party_cameras, player_markers, hero_collision, multiplayer;
} CoopSettings;
extern CoopSettings g_coop;
/* headless tests, -coop "TestKill=<frame>,...": at that frame strike down player 2 (Kill), put gold, a key and food by
 * player 1 and have them kill an enemy (Loot), go to level TestWave (Go), finish the level (Next) */
extern int g_coop_test_kill, g_coop_test_loot, g_coop_test_go, g_coop_test_next, g_coop_test_wave;
extern int g_coop_test_god;     /* TestGod: heroes keep full health */
extern int g_coop_test_tour;    /* TestTour, online: the heroes call at every item (net_game.c) */
extern int g_coop_test_movies;  /* TestMovies=1: -nomovies leaves the ones between the levels */
extern int g_coop_test_exit;    /* TestExit=N: N frames into each level the heroes walk out by an exit; odd: only the first of them */
extern int g_coop_test_far;     /* TestFar: the hero has finished everything */
extern int g_coop_test_find;    /* TestFind=<frame>: finds a crystal, a golden claw, a rune, a boss weakener and beats a boss */
extern int g_coop_test_boss;    /* TestBoss=N, online: from N frames into a boss level the heroes hit the boss (net_game.c) */
extern int g_coop_test_weak;    /* TestWeak: the hero brings the weakener for the boss of TestWave */
extern int g_coop_test_slow;    /* TestSlow=N, online: this PC takes N frames longer to load a level */
extern int g_coop_test_sounds;  /* TestSounds=1: every sound goes to the log */
extern int g_coop_test_item;    /* TestItem=N, online: N frames after the hero first stands somewhere they have a shield, switched on */
extern int g_coop_test_secret;  /* TestSecret=N, online: N frames into its first level the host goes to a secret level */
extern int g_coop_test_prompts; /* TestPrompts=1: the A, B, X and Y prompts on screen during play */
extern int g_coop_test_scroll;  /* TestScroll=<frame>: a message on a scroll */
extern int g_coop_test_quit;    /* TestQuit=<frame>: Quit Game */
extern int g_coop_test_class;   /* TestClass=N: player p is class p+N-1 */
extern int g_coop_test_level;   /* TestLevel=N: every hero is of that level */
extern int g_coop_test_join;    /* TestJoin: -join waits until this frame */
extern int g_coop_test_door, g_coop_test_open;   /* TestDoor, TestOpen: the host closes and opens the room at these frames */
extern int g_coop_test_combo;   /* TestCombo=N: every N frames this PC's first hero starts a team combo with the nearest other one (negative: only writes them down) */
extern int g_coop_test_watch;   /* TestWatch=N: N frames into each level this PC's first hero spectates; again whenever they can */
extern int g_coop_test_fall;    /* TestFall=N, online: every N frames an enemy appears by the host's hero and falls, each in another way */
extern int g_coop_test_party;   /* TestParty: Veteran Mode counts this many heroes */

void coop_settings_load(void);   /* settings.c: coop.ini, then -coop "Key=Value,..." */
void coop_settings_save(void);

/* coop.c, called from the game's code; every one does nothing while its rule is off */
void coop_frame(void);                             /* player.c do_players: once per frame of play */
void coop_level_start(int reload);                 /* gamemain.c init_next_level, before the heroes are placed */
void coop_player_killed(int num);                  /* player.c kill_player, before the hero is removed */
void coop_net_xp(int num, float xp);                /* net_game.c: this hero's part of what another PC's hero earned */
void coop_net_gold(int num, int gold);
int coop_shares_loot(void);
int coop_fallen_text(int num, const char** line);  /* the fallen hero's panel: 1 and the line to show */
int coop_split_gold(int num, int amount);          /* items.c: returns the finder's gold, gives the others theirs */
void coop_add_xp(int num, int xp, int close, int split);   /* combat.c, critter.c: in place of AddExp */

/* Veteran Mode; all of them change nothing while it is off or one hero plays */
float coop_enemy_health(void);                     /* enemy.c, critter.c: times the level's enemy health */
float coop_enemy_damage(void);                     /* enemy.c, critter.c, combat.c: times enemies' damage */
int coop_enemy_cap(int cap);                       /* items.c: the most enemies one generator has out */
int coop_enemy_slots(int slots);                   /* camera.c, enemy.c: the most enemies in the level at once */
int coop_spawn_wait(int ticks);                    /* items.c: time to a generator's next enemy */

#ifdef __cplusplus
}
#endif
#endif
