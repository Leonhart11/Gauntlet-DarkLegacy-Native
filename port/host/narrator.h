/* The narrator's words for the four new colours (narrator.c). A word is a number from 1 to 8; 0 is none. */
#ifndef PORT_NARRATOR_H
#define PORT_NARRATOR_H
#ifdef __cplusplus
extern "C" {
#endif

#define NARRATOR_RATE 12000
/* a name's sound number carries its word in the bits above the bank number, from sounds.c to audio.c */
#define NARRATOR_SHIFT 24
#define NARRATOR_WORD(id) ((id) >= 0 ? ((id) >> NARRATOR_SHIFT) & 15 : 0)
#define NARRATOR_SOUND(id) ((id) >= 0 ? (id) & ((1 << NARRATOR_SHIFT) - 1) : (id))

int narrator_word(int color, int starts);   /* starts: the name begins the sentence; 0 for the disc's own colours */
u32 narrator_word_samples(int word);
u32 narrator_word_address(int word);

#ifdef __cplusplus
}
#endif
#endif
