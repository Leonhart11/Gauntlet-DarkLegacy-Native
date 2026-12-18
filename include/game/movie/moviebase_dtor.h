/* game/movie/moviebase_dtor.h: MoviePlayerBase destructor.
 *
 * Separate file on purpose: MoviePlayer.cpp is built with -sym on, and MWCC then emits the code of every function
 * whose body comes from an #included file into its own ".text" section that the linker places after the main one,
 * while the function's extab entry stays in code-generation order. Writing this destructor in MoviePlayer.cpp
 * itself breaks the match.
 */
MoviePlayerBase::~MoviePlayerBase() {}
