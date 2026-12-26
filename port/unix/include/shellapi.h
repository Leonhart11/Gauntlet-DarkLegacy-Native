#ifndef UNIX_SHELLAPI_H
#define UNIX_SHELLAPI_H
#include <windows.h>
#ifdef __cplusplus
extern "C"
#endif
LPWSTR* CommandLineToArgvW(LPCWSTR line, int* argc);   /* the program's own arguments, whatever line says */
#endif
