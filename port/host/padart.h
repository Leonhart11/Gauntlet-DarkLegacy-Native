/* Drawings of the controllers and the keyboard for the bind screens, in the game (bindview.c) and in the launcher (launcher/src/ui.c):
 * plain C without anything else of either. A drawing is PADART_W x PADART_H units, drawn at any size. */
#ifndef PORT_PADART_H
#define PORT_PADART_H
#ifdef __cplusplus
extern "C" {
#endif

#define PADART_W 560
#define PADART_H 290
#define PADART_PARTS 80
enum { PADART_DECK, PADART_XBOX, PADART_PS, PADART_SWITCH, PADART_KEYS, PADART_FAMILIES };

/* a button: for a controller its bit (GP_A.. in gamepad.h, the same in the launcher), for the keyboard its Windows key code */
typedef struct { float x, y, w, h, r; unsigned id; } PadPart;

const char* padart_family(int family);                      /* "Steam Deck" */
int padart_parts(int family, PadPart out[PADART_PARTS]);    /* where the buttons are; how many */
int padart_same_key(unsigned key, unsigned part);           /* a bound key code is this part (Shift is both Shift keys) */
/* what is written on a button: short, for the drawing and the boxes; "" for one that only has a sign (padart_sign) */
const char* padart_label(int family, unsigned id);
void padart_colours(int family, unsigned id, unsigned* back, unsigned* ink);   /* 0xRRGGBB */
int padart_round(int family, unsigned id);                  /* the four face buttons */

enum { SIGN_NONE = -1, SIGN_CROSS, SIGN_CIRCLE, SIGN_SQUARE, SIGN_TRIANGLE, SIGN_UP, SIGN_DOWN, SIGN_LEFT, SIGN_RIGHT, SIGN_COUNT };
int padart_sign(int family, unsigned id);

/* RGBA, the top line first, not premultiplied */
void padart_draw(int family, int w, int h, unsigned char* rgba);                 /* the whole device, without the writing */
void padart_draw_sign(int sign, int size, unsigned char* rgba);                  /* white */
void padart_draw_disc(int size, unsigned char* rgba);                            /* white */
/* a floor to stand on, seen from a camera `up` units above it that looks `down` (radians), half of the view `tan_y` high; opaque */
void padart_draw_room(int w, int h, float up, float back, float down, float tan_y, unsigned char* rgba);

#ifdef __cplusplus
}
#endif
#endif
