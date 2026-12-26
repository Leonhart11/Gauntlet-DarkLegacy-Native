/* Joins the pieces of models whose edges almost meet (port/host/seams.c). */
#ifndef PC_SEAMS_H
#define PC_SEAMS_H
#include "types.h"
#ifdef __cplusplus
extern "C" {
#endif
struct mbnode;
struct anode;
void pc_seams_find(struct anode* piece);                              /* a new tree's piece, still in the model's own pose */
void pc_seams_forget(const void* from, size_t size);                 /* other models are loaded there now */
void pc_seams_draw(const struct mbnode* node);                       /* the object drawn next; NULL: done */
extern int pc_seam_count;                                            /* corners of that object that move */
void pc_seam_move(f32* pos);                                         /* a corner as in the file; stays or goes to its place */
#ifdef __cplusplus
}
#endif
#endif
