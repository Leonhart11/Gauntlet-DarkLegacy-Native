/* The dragon's level (205): balls of lava fly out of the volcano behind the dragon and land all over the field (lava.c).
 * They take the place of the ten flame traps the level holds, which never lit in the original. */
#ifndef PORT_LAVA_H
#define PORT_LAVA_H
#ifdef __cplusplus
extern "C" {
#endif

void lava_frame(void);                                               /* gamemain.c: once per frame of play */
void lava_throw(const float* from, const float* to, float flight);   /* one ball, on this PC; net_game.c: the host threw it */
void net_lava(const float* from, const float* to, float flight);     /* net_game.c: the host tells the other PCs */

#ifdef __cplusplus
}
#endif
#endif
