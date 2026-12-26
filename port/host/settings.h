/* Graphics settings: graphics.ini beside the program, shared with the Gauntlet Launcher.
 * [Graphics] keys, all whole numbers (see settings.c for ranges):
 *   DisplayMode    0 windowed, 1 fullscreen (borderless, the monitor's own resolution)
 *   Monitor        0 the main monitor, 1.. a monitor by number
 *   WindowWidth/WindowHeight  the window's inside size at start
 *   ScaleMode      0 fit 4:3, 1 whole-number steps (pixel perfect), 2 stretch to the window
 *   UpscaleFilter  0 smooth, 1 sharp (nearest)
 *   RenderScale    percent of the on-screen picture the game is drawn at (25-400; above 100 = supersampling)
 *   MSAA           0, 2, 4 or 8 samples
 *   TextureFilter  0 original (as the GameCube), 1 smooth (bilinear), 2 smooth with mipmaps (trilinear)
 *   Anisotropy     1, 2, 4, 8 or 16 (with TextureFilter 2)
 *   SharpText      "HD Interface": 1 the HD art (hdart.c) and sharpened font pages, 0 the original glyphs and pictures
 *   HDAssetsFolder a path (UTF-8), read by hdart.c only: where the HD art is; missing or empty: "HD Assets" beside the program
 *   VSync          0 off, 1 on
 *   Brightness, Contrast, Saturation  percent (100 = original)
 *   Gamma          percent (100 = original; 120 = brighter mid-tones)
 *   ShowFPS        1: frames per second in the picture's upper right corner
 *   FrameRate      30 (the original), 60, 90, 120, 144, 165, 240, ... or 0 unlimited; above 30 the game keeps its
 *                  30 Hz timing and the screen shows blended in-between pictures
 *   Cursor         the gauntlet pointer's finish: 0 steel, 1 gilded, 2 blackened, 3 painted
 *   Widescreen     1: the 3D view fills the window's shape (more to the sides); HUD and 2D screens stay 4:3 */
#ifndef PORT_SETTINGS_H
#define PORT_SETTINGS_H
#ifdef __cplusplus
extern "C" {
#endif

typedef struct GfxSettings {
    int display_mode, monitor, win_w, win_h, scale_mode, upscale_filter, render_scale, msaa;
    int tex_filter, aniso, sharp_text, vsync, brightness, contrast, saturation, gamma, show_fps;
    int widescreen, frame_rate, ui_scale, cursor;
} GfxSettings;

extern GfxSettings g_gfx;

void gfx_settings_load(void);   /* defaults, then graphics.ini, then -gfx "Key=Value,..." */
void gfx_settings_save(void);
void gfx_settings_clamp(GfxSettings* s);
void gfx_settings_defaults(void);
int gfx_monitor_count(void);
void gfx_settings_apply(void);  /* gfx_gl.c: puts changed settings into effect (from the in-game page) */

/* ---- game.ini beside the program, also written by the launcher: the game's own options ----
 *   [Audio]  MusicVolume, SfxVolume 0-255 (128; how loud: ax_pc_set_volume), Stereo 0 or 1 (1)
 *   [Game]   Difficulty 0 easy, 1 medium, 2 hard (1); Compass 0 hidden, 1 shown (0)
 *   [Chat]   Left, Top, Width, Height: the online chat's window in play, on the 512x384 2D screen (Left: from
 *            the picture's left edge). The game writes them when the window is moved
 *   [Player1]-[Player8]  Rumble, AutoAim, AutoAttack 0 or 1 (1);
 *            ItemsKeyboard, ItemsController: how special items are picked with that device, 0 as on the GameCube, 1 a bar, 2 a grid
 *            (1) (itembar.c); ItemSlot1-ItemSlot12: the item kept in that box of the bar and grid, 0 any (0), else its number in
 *            itemicon.c's list
 * Only keys that were changed are written. Multiplayer Mode is in coop.ini, Cursor in graphics.ini. */
typedef struct GamePlayerSettings { int rumble, auto_aim, auto_attack, items_kb, items_pad, slot[12]; } GamePlayerSettings;
typedef struct GameSettings {
    int music, sfx, stereo, difficulty, compass;
    int controls_seen;        /* the first-time controls page was shown (bindview.c) */
    int chat_x, chat_y, chat_w, chat_h;
    GamePlayerSettings player[8];
} GameSettings;
extern GameSettings g_game;
void game_settings_load(void);                 /* once; the first call reads the file */
void game_settings_save(void);                 /* writes what changed */
int game_setting_known(const int* field);      /* game.ini has this one */

#ifdef __cplusplus
}
#endif
#endif
