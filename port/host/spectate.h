/* Spectating: a hero steps out of the level (pause menu > Spectate), their player watches a teammate, and comes back beside
 * that one, also behind a gate that has closed. Online and with several players on one PC. */
#ifndef PORT_SPECTATE_H
#define PORT_SPECTATE_H
#ifdef __cplusplus
extern "C" {
#endif

int pc_spectating(int num);                  /* this PC's hero is out of the level and their player watches */
int pc_spectate_menu(int num);               /* options.c: 0 not now, 1 can start, 2 is watching, can come back, 3 ... not yet */
int pc_spectate_offered(void);               /* options.c: this level has the line in its pause menu */
void pc_spectate_ask(int num);               /* options.c: the line was chosen; it happens once the menu is closed */
void pc_spectate_frame(void);                /* gamemain.c: every frame of play */
int pc_spectate_focus(void);                 /* net_game.c: with nobody of this PC in play, the hero its camera shows; -1 as usual */
int pc_spectate_ends(int over);              /* player.c do_players: the level is over (1) or not; returns the same or 0: not yet */
int pc_spectate_text(int num, const char** name, const char** play);   /* player.c: the two lines of their panel */

void pc_player_stow(int num);                /* player.c: takes the hero out of the level as if they fell, but nothing is dropped */
int pc_place_with(int num, int other);       /* pmotion.c: on free ground beside `other`, wherever the camera is; 0: no room */
int pc_on_firm_ground(int num);              /* pmotion.c: stands, and not on a lift or anything else that moves */
void party_look_at(int num);                 /* party.c: the main camera cuts to this hero */
int net_watchers(void);                      /* net_game.c: a player of another PC watches right now */
const char* net_hero_name(int num);

#ifdef __cplusplus
}
#endif
#endif
