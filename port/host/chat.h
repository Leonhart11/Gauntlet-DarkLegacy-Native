/* The online chat: what the players write to each other, from the waiting room on into the game (chat.c).
 *
 * In play the messages stand in a window nobody sees: only their text shows, and fades out. The chat key (pad.c, Tab by
 * default) opens it to write a line; while it is open the mouse can drag it, and its lower right corner resizes it. In the
 * waiting room the same messages stand on the page. Its switch, place and size are in game.ini, [Chat] (settings.h). */
#ifndef PORT_CHAT_H
#define PORT_CHAT_H
#ifdef __cplusplus
extern "C" {
#endif

#define CHAT_TEXT 100   /* the longest line and its end; online.c sends this many */

void chat_clear(void);                                              /* online.c: another match */
void chat_add(int slot, const char* name, const char* text, int own);   /* online.c: somebody's line; own: written here */
void chat_tick(void);                                               /* net_game.c, every frame: the key, typing, the mouse */
void chat_draw(void);                                               /* net_game.c, every frame: the window in play */
void chat_room(int x, int y, int w, int h);                         /* options.c: the waiting room shows it here */

int chat_right_corner(float w, float h);   /* gfx_gl.c: the chat's window in play is in the picture's upper right corner (w, h: shares of it) */

int chat_typing(void);        /* a line is being written: the keyboard and mouse are the chat's */
int chat_takes_keys(void);    /* pad.c: ... or the key that ended it is still held */
int chat_clicked_away(void);  /* options.c: this frame's click is beside the waiting room's chat, so it is the menu's */

#ifdef __cplusplus
}
#endif
#endif
