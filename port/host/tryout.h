/* The launcher's "Try the controls": it starts the game with -tryout and shows the game's picture in a small window of its bind
 * screen (launcher/src/trywin.c). The game runs without a window of its own and shows no level, only the hero saved last (or any) in an empty
 * room; both sides meet in this piece of shared memory. Nothing is saved and nothing goes online; the launcher ends the game when the
 * page is left. Plain C without anything else of either side. */
#ifndef PORT_TRYOUT_H
#define PORT_TRYOUT_H
#ifdef __cplusplus
extern "C" {
#endif

#define TRYOUT_MAGIC 0x32545247u   /* another number when the layout changes: a launcher and a game that don't match say so */
#define TRY_W 960
#define TRY_H 540
#define TRY_BUFFERS 3
typedef struct {
    unsigned magic, size;
    /* from the launcher */
    volatile int active;                 /* the player has taken control: keys, mouse and controllers count */
    volatile int reload;                 /* counts up when controls.ini was changed */
    volatile int wheel;                  /* the notches turned so far, + = up */
    volatile int mouse_moves;            /* counts up when the pointer moved in the window */
    volatile float mouse_x, mouse_y;     /* in the picture, 0..1 */
    volatile unsigned char key[256];     /* held now, by Windows key code; the mouse's buttons too (1, 2, 4, 5, 6: the physical ones) */
    /* from the game */
    volatile int state;                  /* 0 loading, 1 the hero can be played */
    volatile int shown;                  /* pictures finished so far; the newest is number shown % TRY_BUFFERS */
    volatile unsigned pad;               /* controller buttons held, as GP_ bits: the game also hears what the launcher does not */
    char error[256];
    unsigned px[TRY_BUFFERS][TRY_W * TRY_H];   /* 0xFFRRGGBB, the top line first */
} TryShare;

/* the game's side (tryout.c) */
void tryout_open(const char* name);      /* -tryout <name> */
int pc_tryout(void);                     /* the game was started for this */
int tryout_active(void);
int tryout_fps(int setting);              /* pictures a second in the small window: the game's own Frame Rate, 60 to 120 */
int pc_tryout_loading(void);             /* nobody sees these frames: they need not take their time */
int tryout_key(int vk);
int tryout_reload(void);                 /* 1 once after controls.ini was changed */
int tryout_wheel(void);                  /* notches since the last call */
int tryout_mouse(float* x, float* y);    /* 1: it moved since the last call */
void tryout_pad(unsigned buttons);
void tryout_error(const char* text);
void tryout_picture(const unsigned* bottom_up);   /* TRY_W x TRY_H */
void pc_tryout_run(void);                /* main.c: shows the hero until the launcher ends the game */

#ifdef __cplusplus
}
#endif
#endif
