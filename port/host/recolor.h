/* The colours of players 5 to 8 (recolor.c): teal, Tyrian purple, orange-red and white, made from the player's own disc
 * art as it loads. Colours are the game's class_id numbers: 0-3 are the disc's own and are left alone. */
#ifndef PORT_RECOLOR_H
#define PORT_RECOLOR_H
#ifdef __cplusplus
extern "C" {
#endif

void recolor_rgb(int colour, unsigned char* rgb);   /* one colour of the art of pc_base_color[colour] */
void recolor_model(int model, int colour);          /* a hero's own model that was just loaded, in place */
/* 2D art shared by everybody is drawn from a recoloured copy: binds it to the texture map; 0: draw the original */
int recolor_bind(int texidx, int colour, int stage);

#ifdef __cplusplus
}
#endif
#endif
