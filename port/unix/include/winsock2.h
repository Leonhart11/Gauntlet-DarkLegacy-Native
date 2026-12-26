/* Linux and Mac: the sockets are the same ones; only a few names differ. */
#ifndef UNIX_WINSOCK2_H
#define UNIX_WINSOCK2_H
#include <windows.h>
#include <mmsystem.h>           /* timeGetTime, which Windows' <windows.h> brings */
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <sys/ioctl.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <errno.h>
#include <unistd.h>
typedef int SOCKET;
#define INVALID_SOCKET (-1)
#define SOCKET_ERROR (-1)
#define closesocket close
#define ioctlsocket ioctl
typedef struct { int unused; } WSADATA;
#define MAKEWORD(a, b) ((a) | (b) << 8)
#define WSAStartup(v, d) ((void)(d), 0)
#define WSACleanup() 0
#define WSAGetLastError() errno
#define WSAECONNRESET ECONNRESET
#define WSAEWOULDBLOCK EWOULDBLOCK
#define IOC_VENDOR 0
#define _WSAIOW(a, b) 0
/* only asked for SIO_UDP_CONNRESET: here a UDP socket that isn't connected never reports that */
#define WSAIoctl(s, code, in, insize, out, outsize, got, ov, cb) ((void)(in), (void)(got), 0)
#endif
