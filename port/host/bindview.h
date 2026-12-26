/* The bind screen and the first-time controls page (bindview.c); options.c opens them and answers what they return. */
#ifndef PORT_BINDVIEW_H
#define PORT_BINDVIEW_H
#ifdef __cplusplus
extern "C" {
#endif

enum { BINDVIEW_STAY, BINDVIEW_BACK, BINDVIEW_PLAY, BINDVIEW_CHANGE };
enum { BINDVIEW_NONE, BINDVIEW_UP, BINDVIEW_DOWN, BINDVIEW_LEFT, BINDVIEW_RIGHT, BINDVIEW_SELECT, BINDVIEW_LEAVE };

void bind_view_open(int pidx, int who, int first);   /* who: whose binds (pad.c), -1 everyone's; first: the first-time page */
int bind_view_frame(int key, float in);              /* one press of the menu's; in: 0-1, how far the page has faded in */
int bind_view_busy(void);                            /* it listens for a button, or the hero is played: the menu hears nothing */
int bind_view_changed(void);                         /* a bind was changed since the last call */
int bind_view_first_due(void);                       /* the first-time page was not seen on this PC yet */

#ifdef __cplusplus
}
#endif
#endif
