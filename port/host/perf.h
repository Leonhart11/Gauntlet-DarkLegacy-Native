/* Where a frame's time goes (perf.c): the game's log gets a line when play stays slow, and one for each level. */
#ifndef PORT_PERF_H
#define PORT_PERF_H
#ifdef __cplusplus
extern "C" {
#endif
/* the parts a frame is made of: exactly one is running at any time */
enum { PERF_GAME,      /* the rules of the game, sound mixing for a test, everything not named below */
       PERF_SCENE,     /* going through the scene: moving, lighting and sorting what is drawn */
       PERF_WINDOWS,   /* the same for the windows of Party Cameras and other small views */
       PERF_GL,        /* handing it to the graphics driver */
       PERF_SHOW,      /* the finished picture to the screen: waits here when the graphics chip is behind */
       PERF_WAIT,      /* nothing to do until the next frame is due */
       PERF_PARTS };
int perf_in(int part);          /* starts a part, returns the one that ran: give it back to perf_in to go on with that */
extern struct PerfCount { unsigned draws, batches, corners, programs, textures; } g_perf;    /* this frame's, counted by gfx_gl.c */
void perf_gpu(double seconds);  /* the graphics chip's time for a frame, some frames later */
void perf_frame(int frame);     /* a frame is done */
#ifdef __cplusplus
}
#endif
#endif
