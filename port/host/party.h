/* Party Cameras (coop.ini PartyCameras, on by default; Options > Coop Rules): in local co-op a hero who walks past the
 * edge of the shared camera, where the original game stops them, goes on alone with a window of their own in the lower
 * corner on their side until they are back with the others. The heroes in the shared view are the main group; it is never
 * empty: the last hero keeps the main camera. Nothing here changes with one hero.
 * What the enemies and items do around a lone hero follows from where the hero stands (party_near), never from what
 * this PC draws. */
#ifndef PORT_PARTY_H
#define PORT_PARTY_H
#ifdef __cplusplus
extern "C" {
#endif

void party_reset(void);                                 /* a level starts: everyone together */
void party_frame(void);                                 /* newcam.c: after the main camera moved */
void party_draw(void);                                  /* mb_main.cpp: after the main view is drawn */
int party_apart(int num);                               /* newcam.c: the main camera leaves this hero out */
int party_leaves(int num, const float* dpos);           /* bosscam.c: 1: this move goes on past the camera's edge */
int party_near(const float* pos, float radius);         /* items.c, enemy.c: a lone hero is close enough to see it */
const float* party_focus(const float* pos, const float* attn);   /* the nearest of the main view's middle and lone heroes */
const float* party_camera(int num, const float* mat);   /* pmotion.c, controls.c: the camera this hero steers by */
int party_mouse_aim(int num, float x, float y, float* dx, float* dz);   /* controls.c: pointer (512x384) to a heading */
int party_enemy_slots(int slots);                       /* enemy.c: enemies the level holds now */
void party_base_slots(int slots);                       /* coop.c: ... with everyone together */

float party_out(int num);                               /* coop.c test log: how far out of the main view, 1 the edge */

/* gfx_gl.c: the 3D drawn between begin and end lands in a window above the status panels, `at` panels from the left
 * (`right` 0) or right side of the screen and `width` panels wide, `open` 0-1 grown; `lines`: the height of the game's 3D view on its 480 line
 * screen. begin returns 0 when nothing can be drawn. */
int gfx_subview_begin(int right, float at, float width, float open, float lines);
void gfx_subview_end(const unsigned char* rgb);
void gfx_subview_center(int right, float at, float width, float* x, float* y);   /* in 512x384 units, as the mouse */

/* a gold arrowhead with a stone in the hero's color at (x, y) of the picture (-1 to 1, y up), pointing along (dx, dy);
 * size 1 is normal */
float gfx_aspect(void);
float gfx_panel_scale(void);   /* the status panels' size: UI Scale */
float gfx_wide_factor(void);
void gfx_marker(float x, float y, float dx, float dy, const unsigned char* rgb, float alpha, float size);

#ifdef __cplusplus
}
#endif
#endif
