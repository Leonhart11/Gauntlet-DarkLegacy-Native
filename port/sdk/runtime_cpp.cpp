/* PC version of the CodeWarrior C++ runtime names the movie player calls directly (MoviePlayer.cpp). */
#include <new>

extern "C" void __dla__FPv(void* p) { operator delete[](p); }
extern "C" void __dl__FPv(void* p) { operator delete(p); }
