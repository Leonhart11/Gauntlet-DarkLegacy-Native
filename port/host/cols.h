/* Per-player columns with more than four players (cols.c).
 *
 * The GameCube game gives every player a column 128 wide on its 512x384 2D screen: hero select, shop, inventory, name
 * entry, and the status panels at the bottom. The PC version keeps those places (player n starts at n * 128), so
 * players 5 to 8 lie past the right edge. 2D made between pc_cols_begin and pc_cols_end carries a mark, and the blit
 * code (mb_blit.c) draws marked 2D smaller and centered so all columns in use fit. With up to four players nothing
 * moves. The layout is worked out as it is drawn, so it follows players who join or leave.
 *
 * The status panels have a compact form with more than four: 96 wide instead of 128. Most of a panel is simply made
 * narrower; its texts and counts are placed for it by the game (player.c), in the first 96 of the column. */
#ifndef PORT_COLS_H
#define PORT_COLS_H
#ifdef __cplusplus
extern "C" {
#endif

#define PC_COLS_SCREEN 0x40000000   /* blit and text flags: a full-screen column, shrunk about the middle */
#define PC_COLS_PANEL  0x20000000   /* ... a status panel, shrunk about the bottom middle */
#define PC_COLS_MASK   (PC_COLS_SCREEN | PC_COLS_PANEL)
#define PC_COLS_COMPACT PC_COLS_MASK   /* ... a part of a compact panel, already placed for it */
#define PC_PANEL_W 96                  /* a compact panel */

int pc_cols_begin(int kind);   /* 2D made from now on is `kind` (0: ordinary); returns what it was */
void pc_cols_end(int before);
int pc_cols_now(void);
int pc_cols_count(void);       /* columns shown: 4, or up to the last player in the game */
int pc_cols_compact(void);     /* the status panels are compact now */
float pc_cols_panels(void);    /* how wide the row of status panels is: 1: the 4:3 part of the picture */
int pc_cols_mid(void);         /* the middle of the shown columns, in column coordinates (256 with four) */
void pc_cols_place(unsigned flags, int letter, float* x0, float* y0, float* x1, float* y1);   /* clip-space corners */
extern int pc_blit_letter;     /* mb_blit.c */
float pc_side_cover(void);     /* widescreen: how black the picture's sides belong now, 0 to 1; 2: a 4:3 screen, which leaves them black itself */
void pc_cols_mouse(int* x, int* y, int* inside);   /* the 2D screen's mouse position to column coordinates */

/* PC_COLS(kind): 2D made from here to the end of the block is `kind` */
static __inline__ void pc_cols_leave(int* before) { pc_cols_end(*before); }
#define PC_COLS(kind) int pc_cols_saved __attribute__((cleanup(pc_cols_leave), unused)) = pc_cols_begin(kind)

#ifdef __cplusplus
}
#endif
#endif
