/* game/movie/moviebase_dtor.h: MoviePlayerBase destructor.
 *
 * Separate file on purpose: movieplayer.cpp is built with -sym on, and MWCC then emits the code of every function
 * whose body comes from an #included file into a per-file ".text" section that the linker places after the main
 * one, while the function's extab entry stays in code-generation order (mwcceppc 1.2.5 FUN_0048b1f0/FUN_0049c540).
 */
MoviePlayerBase::~MoviePlayerBase() {}
