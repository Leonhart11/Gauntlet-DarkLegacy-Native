/* game/movie/movie_delete.h: the movie heap's operator delete.
 *
 * Separate file on purpose: movieplayer.cpp is built with -sym on, and MWCC then emits the code of every function
 * whose body comes from an #included file into a per-file ".text" section that the linker places after the main
 * one, while the function's extab entry stays in code-generation order (mwcceppc 1.2.5 FUN_0048b1f0/FUN_0049c540).
 * Pasting this body into movieplayer.cpp in place of the #include breaks main.dol.
 */
#pragma push
#pragma optimize_for_size off
#pragma opt_propagation off
extern "C++" void operator delete(void* this_) NOTHROW {
    if (this_ != NULL) {
        gMovieAllocCount--;
        if (gMovieAllocCount == 0) {
            ResetAllocTot();
        }
    }
}
#pragma pop
