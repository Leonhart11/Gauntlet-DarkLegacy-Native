/* Online play, the game's side. The host's PC runs the enemies, their shots, the items and the level's switches; every PC
 * runs its own heroes, so their moves and hits are felt at once. The heroes of the other PCs are puppets here: they stand
 * where their owner says, do what their owner's hero does, and hurt nothing themselves.
 * `num` is a hero slot (0-7), the same on every PC. Offline, every call leaves the game as it is.
 * Program options: -host PORT, -join ADDRESS[:PORT]; tests: -netsim LOSS%,DELAYms,JITTERms */
#ifndef PORT_NET_GAME_H
#define PORT_NET_GAME_H
#ifdef __cplusplus
extern "C" {
#endif

/* what every message between the PCs starts with */
typedef struct NetHead {
    unsigned char kind, slot;
    unsigned short seq;      /* the level it belongs to */
} NetHead;
#define NET_K_NAME 9         /* online.c: who a player is, before their hero is known */
#define NET_K_SAY 11         /* online.c: a line somebody wrote */
#define NET_K_LOBBY 10       /* online.c: the match, as the host sees it */
#define NET_K_READY 12       /* online.c: a guest in the waiting room is ready, or not any more */

struct item;
struct Enemy;
struct Critter;
struct Player;

/* what the party has reached, together: the tower's gates, crystals and windows follow it on every PC. NULL: offline, or not
 * in the host's level. In crystals and garg_items -1 means all of them, and the gate has been opened */
typedef struct NetProgress {
    unsigned char waves[14];
    unsigned char veterans;           /* somebody has played before */
    unsigned char pad;
    short crystals[9], garg_items[3];
    unsigned short shards, shards_seen, runes, runes_seen, legend_items;
} NetProgress;
struct NetProgress* net_progress(void);
void net_wave_finished(int world, int level);          /* tower.c */
/* what somebody finds or does while they play together is every hero's in the match; what came before is not */
enum { NET_GAIN_CRYSTAL, NET_GAIN_GARG, NET_GAIN_RUNE, NET_GAIN_SHARD, NET_GAIN_LEGEND, NET_GAIN_WAVE };
int net_gain(int kind, int index);                     /* tower.c: 1 when everybody got it; 0: go on as usual */
int net_level_won(void);                               /* online: the others completed the level this PC's heroes fell in */
int net_was_called_away(void);                         /* gamemain.c: this level was left to follow the host, not finished */

int net_item_bar(int num);                             /* player.c: what another PC's hero has in the item bar (pc_item_bar), 0 closed */
void net_draw_away(void);                              /* gamemain.c: the panels of the players whose hero is not here (yet) */
void net_draw_select(const int* xpos);                 /* select.c: the other PCs' players on the hero screen */

int net_on(void);                 /* hosting or joined: menus and messages do not stop the game */
int net_guest(void);              /* another PC runs the enemies and items */
int net_follows(void);            /* ... and this PC is in the host's level with them */
int net_remote(int num);          /* this hero belongs to another PC */
int net_first_slot(void);         /* pad.c: the first hero slot of this PC (0; a guest's own) */
/* A PC takes part with the slot the host gave it (net_slot) and one more, a seat, for each friend beside it. */
int net_owner(int num);           /* the PC (its first slot) of another PC's hero, else 0; the host's view, and a guest's */
int net_extra_seat(int num);      /* a friend beside a guest has this slot */
int net_seat(int friend_number);  /* a guest: the slot of its 1st, 2nd... friend; -1 not yet, the host is asked for it */
int net_slot_free(int num);       /* pad.c: a device here may take this slot */
int net_no_help(void);            /* tutorial.c: hint boxes would hold everybody up; message.c: a scroll shows over play */

/* main loop */
void net_start(void);             /* main.c, once */
void net_input(void);             /* main.c, after the controls and menus were read */
void net_play_frame(void);        /* gamemain.c, before a frame of play */
void net_frame_end(void);         /* main.c, after the frame */

/* levels */
void net_level_begin(void);       /* gamemain.c init_next_level: the next level is known, not loaded */
void net_level_ready(void);       /* ... it has been set up */
void net_level_over(void);        /* gamemain.c: this PC leaves the level */
unsigned net_item_seed(unsigned seed);    /* items.c: what random chests hold */
int net_party(int count);         /* gamedefs.c, coop.c: heroes the level is made for */
int net_next_level(int wave);     /* player.c: a guest leaves only when the host does */
void net_leaving(int dest);       /* player.c do_exit: the heroes are on their way out to `dest` */
void net_quit_level(void);        /* options.c: Quit Level */
void net_quit_game(void);         /* gamemain.c: Quit Game: a guest leaves the game, a host ends it for the others */
void net_level_ends(void);        /* gamemain.c: the level is over, by whatever way */
int net_guest_wave(int wave);     /* gamemain.c */
void net_shop_open(void);         /* shop.c: the results screen opens after a level: the other PCs' heroes get their columns too */
int net_shop_page(int num);       /* ... the page (shop_x) this hero's owner is on, with the hero's numbers; 0: not known yet */
const char* net_hero_name(int num);
float net_listen_distance(const float* pos);   /* from pos to the nearest hero who listens on this PC */
void net_hero_sound(int num, int sound, int vol, int pri);   /* this PC's hero made it: the others hear it from there */
int net_hero_colour(int num);     /* chat.c: of another PC's hero, 0-7; -1: not known yet */
void net_menu_screen(void);       /* options.c, gamemain.c: hero select or the shop opens over the tower */
int net_camera_skips(int num);    /* newcam.c, party.c: not this PC's hero */
int net_camera_players(int count);        /* newcam.c */
int net_near(const float* pos, float radius);          /* party.c: another PC's hero is close enough to see it */
const float* net_focus(const float* pos, const float* focus);  /* party.c: the nearer of `focus` and another PC's hero */
int net_enemy_parts(void);        /* party.c: heroes of other PCs who are far from this PC's */

/* movies (MoviePlayer.cpp, auxscreen.c). Offline each call leaves the player as it is */
enum { NET_MOVIE_WAITS, NET_MOVIE_GOES, NET_MOVIE_OVER };
int net_movie_called(void);
/* loading (auxscreen.c): every frame of the map screen; done: this PC is. 1: the level may start, everybody has loaded it */
int net_all_loaded(int done);
/* back from a secret level (recorder.c, pmotion.c, for net_game.c and each other) */
const float* pc_stage_pos(void);
void pc_stage_place(int wave, int leader, const float* pos);
void pc_place_beside(int num, int other, const float* at);
int pc_loading_picture(void);                          /* auxscreen.c, for gamemain.c */
int net_movie_begin(const char* name);                 /* 0: the others are past it: not to be shown */
int net_movie_frame(void);                             /* every frame of it */
int net_movie_press(int pad);                          /* 1: it was a vote, 0: the game's own skip */
const char* net_movie_text(void);                      /* what stands over the picture, or NULL */
int net_movie_seen(void);
void net_movie_end(void);

/* puppets (pmotion.c, action.c) */
int net_puppet_camera(int num, float* yaw);
int net_puppet_move(int num, const float* pos, float* dpos);
int net_puppet_yaw(int num, float* yaw);
int net_puppet_action(int num, int now, int* next);    /* 1: go to *next at once */
void net_puppet_grabs(struct Player* p);               /* player.c: what a puppet touches is its owner's to take */

/* team combos between PCs (pmotion.c, player.c) */
void net_combo_partner(struct Player* p);
void net_combo_break(int num);                         /* also offline: this hero leaves the level */
int net_combo_xp(int from, int num, int xp);           /* 1: the partner's points are taken care of */

/* damage. -2: go on as usual; anything else is the result to return */
int net_damage_player(int num, float amount, int sound, int type, const float* dir);
int net_shows_hit(int num);        /* a guest: the hit of another PC's hero is only shown here */
int net_damage_enemy(struct Enemy* e, float amount, int num, int type, float* pos, float* dir, int effects);
int net_damage_critter(struct Critter* c, float amount, int num, unsigned type, float* pos, float* dir, int audio);
int net_damage_item(struct item* item, float amount, unsigned type, int num, float* result);   /* 1: *result */
void net_enemies_run(int on);     /* enemy.c: do_enemies is running */
void net_heal(int from, int num, float amount);        /* player.c: a hero's power heals another PC's hero */
int net_give_xp(int num, float xp);                    /* coop.c: 1 when it went to (or is left to) the hero's own PC */
int net_give_gold(int num, int gold);                  /* coop.c: likewise */
void net_awards(int on);          /* coop.c: these points are a split, so the other heroes' PCs hear of them */

/* enemies (enemy.c) */
void net_enemy_made(int slot, int level);
void net_enemy_shot(struct Enemy* e, int kind, const float* to, const float* from);
int net_mirror_enemy(int slot);                        /* a guest: 1 when the host moved it */
/* the host: this enemy falls now. Many are gone a frame later, long before the next word on where they all are */
enum { NET_FELL_SHOWN = 1, NET_FELL_HEARD = 2, NET_FELL_LAUGHS = 4 /* Death, who has had enough */, NET_FELL_GONE = 8 /* with its boss */ };
void net_enemy_fell(struct Enemy* e, int how, int damage_type);
void pc_enemy_falls(struct Enemy* e, int how, int ai, int damage_type);   /* enemy.c: a guest's does the same */
void pc_death_drains(struct Enemy* e, int on);
void net_critter_made(struct Critter* c);
void net_critters_frame(void);
int net_critter_move(struct Critter* c, int* move);    /* critter.c: the move the host's critter does */
void net_critter_place(struct Critter* c);
/* bosses (critter.c, boss.c): each PC has the level's boss; a guest's does what the host's does */
int net_boss_follows(void);
int net_boss_awake(void);
int net_boss_moves(struct Critter* c);                 /* 1: the moves of the boss and its parts are set */
int net_boss_grabs(const struct Critter* c);           /* the hero the host's boss holds, -1 none */
void net_boss_place(struct Critter* c);
int net_quest_hero(void);                              /* gauntworld.c: who brings the boss weakener, -1 nobody */
void net_item_thrown(struct item* item, const float* vel);     /* boss.c: a new item flies off */

/* items (items.c) */
void net_items_loaded(void);
void net_item_slot(int index);                         /* a new item takes this place in Items */
int net_target(void);              /* the level the host plays */
int net_replays(void);             /* what happened in the level is being done again */
void net_item_made(struct item* item);                 /* AddItem: the host's others hear of it */
void net_chest_child(struct item* chest, struct item* child);
int net_chest_index(int index);                        /* what a chest holds: this PC's roll, or the one it was told */
void net_chest_opened(struct item* chest, int num);    /* by a key; a broken one is damage */
void net_door_opened(struct item* door, int num);
void net_gold_taken(struct item* chest, int num);
void net_grabbed(struct item* item, int num, int before);      /* before: its value before the grab */
void net_trigger(struct item* item, int daction, int state, int flags, int camera);    /* the switch as it was */
void net_item_woke(struct item* item);
void net_item_gone(struct item* item);
void net_coin_found(void);         /* a hero of this PC took a coin of a secret level: it is saved soon */
void net_item_bag(struct item* item, const float* pos);        /* sfx.c StartBagFX */

#ifdef __cplusplus
}
#endif
#endif
