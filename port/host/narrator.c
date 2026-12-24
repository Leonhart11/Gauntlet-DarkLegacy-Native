/* The narrator's words for the four colours the disc has no recording of: teal, purple, orange and white.
 * On the disc a hero's name is a chain of two samples, the colour and the class. For a hero in a new colour the game
 * asks for the name in the colour the hero is made from, with one of these words in place of the first sample, so the
 * class (and the rest of the sentence) is the disc's own recording. Each word is there twice, like the disc's: as the
 * end of a sentence ("Welcome, ...") and as the start of one ("... needs food"). The words (narrator_words.inc) were
 * recorded for this project. They are played from the sound memory above the GameCube's 16 MB, which the game never
 * uses. */
#include "types.h"
#include "narrator.h"
#include "narrator_words.inc"

#define WORD_RAM 0x01000000   /* the first byte above the console's ARAM */
extern u8* g_aram;            /* port/sdk/audio.c */

static const struct { const s16* data; u32 count; } s_words[8] = {
#define WORD(w) {w, sizeof w / sizeof w[0]}
    WORD(word_teal1), WORD(word_teal2), WORD(word_purple1), WORD(word_purple2),
    WORD(word_orange1), WORD(word_orange2), WORD(word_white1), WORD(word_white2),
};

int narrator_word(int color, int starts) {
    return color >= 4 && color < 8 ? (color - 4) * 2 + (starts ? 1 : 0) + 1 : 0;
}

u32 narrator_word_samples(int word) {
    return word >= 1 && word <= 8 ? s_words[word - 1].count : 0;
}

/* where the word is, in 16-bit samples from the start of the sound memory; all eight are put there the first time */
u32 narrator_word_address(int word) {
    static u32 at[8];
    if (!at[0]) {
        u32 pos = WORD_RAM, i, k;
        for (i = 0; i < 8; i++) {
            at[i] = pos / 2;
            for (k = 0; k < s_words[i].count; k++, pos += 2) {   /* big-endian, as on the console */
                g_aram[pos] = (u8)((u16)s_words[i].data[k] >> 8);
                g_aram[pos + 1] = (u8)s_words[i].data[k];
            }
        }
    }
    return at[word - 1];
}
