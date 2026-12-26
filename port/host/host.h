/* The PC host: settings from the command line, the log, the frame hook, crash reports. */
#ifndef PORT_HOST_H
#define PORT_HOST_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct HostConfig {
    int headless;        /* -headless: no window, no sound, no waiting for the screen */
    int perf;            /* -perf: a line about every two seconds of play: where the time goes (perf.c) */
    int oneshader;       /* -oneshader: one shader program for everything, to compare with */
    int nogl;            /* -nogl: with -headless, the graphics driver is not touched at all (nothing is drawn) */
    unsigned seed;       /* -seed N: the random numbers start from N instead of the clock (tests) */
    int handheld;        /* -handheld: as on a Steam Deck, the keys and mouse belong to the built-in controller's player (pad.c) */
    int frames;          /* -frames N: quit after N frames (0: run until closed) */
    int log;             /* -log: write gdl.log beside the program */
    char game_dir[512];  /* -game <dir>: the disc's files (the folder that holds gauntlet/ and check.txt) */
    char input[1024];    /* -input "30:down,45:a": scripted presses on controller 1 (frame:button, held 4 frames) */
    char input2[1024];   /* -input2: the same for controller 2 */
    char input3[6][1024];   /* -input3 to -input8: ... and for controllers 3 to 8 */
    char coop[128];      /* -coop "Revive=1,SharedLoot=1": coop.ini overrides (tests) */
    int net_host;        /* -host PORT: other PCs can join (net_game.c); 0: not online */
    char net_join[128];  /* -join ADDRESS[:PORT]: play in that PC's game */
    char netsim[32];     /* -netsim LOSS%,DELAYms,JITTERms: a bad line (tests) */
    int stack_at;        /* -stackat N: log the call stack at frame N (headless default 150) */
    int gfxlog;          /* -gfxlog N: log the state and first vertices of the 3D draws in frame N */
    int fxlog;           /* -fxlog: log the live effects every 30 frames (sfx.c) */
    char devsim[256];    /* -devsim "F:k,F:1,F:1-": scripted device Starts/unplugs (pad.c join tests) */
    char keysim[512];    /* -keysim "F:74*8,F:p2000*8": with -devsim, key 74 held 8 frames; p: controller 1 buttons, hex */
    char mouse[512];     /* -mouse "300:256+200,310:L,320:U": scripted mouse (menu_pc.c) */
    int menulog;         /* -menulog: log each menu as it comes up, with where its items are */
    int text_original;   /* -textoriginal: the fonts as the GameCube drew them (not sharpened) */
    int res_w, res_h;    /* -res WxH: headless picture size (default 640x480) */
    int style;           /* -style gamecube|xbox|playstation|nintendo|keyboard: fixed button prompts (tests); 0 = by device */
    int padtest;         /* -padtest: headless runs also start the controller layer and log what it finds */
    int pace;            /* -pace: headless frames take at least 34 ms (the game's frame time), for movies */
    int nomovies;        /* -nomovies: skip the movies (for tests) */
    int wav;             /* -wav: headless runs write the sound mix to audio.wav beside the program */
    int interp_test;     /* -interp: headless runs record frames and also save a halfway blend (shot_N_half.bmp) */
    char gfx[512];       /* -gfx "RenderScale=200,MSAA=4": graphics.ini overrides (tests) */
    char shots[256];     /* -shots "300+600" (or commas): save the picture of these frames as shot_NNNNN.bmp beside the program */
} HostConfig;

extern HostConfig g_host;

void host_log(const char* fmt, ...);
void host_quit(void);   /* Quit to desktop (the title menu): stops any rumble and ends the program */
void host_fatal(const char* fmt, ...);   /* writes gdl_error.txt and the log, shows a message unless headless, quits */
void host_frame(void);                   /* once per finished frame (DEMOSwapBuffers) */
double host_seconds(void);               /* time since start-up */
int host_frame_number(void);
int host_test_clock(void);         /* the game's clock counts frames (a -seed run) */
void host_exe_dir(char* out, int size);  /* the program's folder, with a trailing backslash */            /* frames finished so far */

#ifdef __cplusplus
}
#endif
#endif
