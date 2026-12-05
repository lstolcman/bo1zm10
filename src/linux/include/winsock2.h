#pragma once
// Task 70: POSIX-backed Winsock shim for the Linux dedicated server.
// The engine's networking code (src/win32/win_net.cpp) uses the Win32 socket
// names; map them to BSD sockets. Only the UDP server path is exercised.
#include <windows.h>
#include <sys/select.h>
#include <sys/ioctl.h>
#include <sys/uio.h>
#include <netdb.h>
#include <netinet/tcp.h>
#include <errno.h>
#include <unistd.h>
#include <string.h>

typedef int SOCKET;
typedef unsigned short USHORT;
typedef unsigned int DWORD32;
typedef struct sockaddr SOCKADDR, *PSOCKADDR, *LPSOCKADDR;
typedef struct sockaddr_in SOCKADDR_IN, *PSOCKADDR_IN, *LPSOCKADDR_IN;
typedef struct addrinfo ADDRINFOA, *PADDRINFOA;
typedef unsigned long u_long;

typedef struct WSAData
{
    WORD wVersion;
    WORD wHighVersion;
    char szDescription[257];
    char szSystemStatus[129];
    unsigned short iMaxSockets;
    unsigned short iMaxUdpDg;
    char *lpVendorInfo;
} WSADATA, *LPWSADATA;
typedef WSADATA WSAData;

#define WSAEWOULDBLOCK EWOULDBLOCK
#define WSAEINPROGRESS EINPROGRESS
#define WSAEALREADY EALREADY
#define WSAENOTSOCK ENOTSOCK
#define WSAEADDRINUSE EADDRINUSE
#define WSAEADDRNOTAVAIL EADDRNOTAVAIL
#define WSAECONNREFUSED ECONNREFUSED
#define WSAECONNRESET ECONNRESET
#define WSAETIMEDOUT ETIMEDOUT
#define WSAEINTR EINTR
#define WSAEBADF EBADF
#define WSAEACCES EACCES
#define WSAEFAULT EFAULT
#define WSAEINVAL EINVAL
#define WSAEMFILE EMFILE
#define WSAEMSGSIZE EMSGSIZE
#define WSAENOBUFS ENOBUFS
#define WSAEISCONN EISCONN
#define WSAENOTCONN ENOTCONN
#define WSAESHUTDOWN ESHUTDOWN
#define WSAEOPNOTSUPP EOPNOTSUPP
#define WSAEAFNOSUPPORT EAFNOSUPPORT
#define WSAEPROTONOSUPPORT EPROTONOSUPPORT
#define WSAENETDOWN ENETDOWN
#define WSAENETUNREACH ENETUNREACH
#define WSAENETRESET ENETRESET
#define WSAEHOSTDOWN EHOSTDOWN
#define WSAELOOP ELOOP
#define WSAENAMETOOLONG ENAMETOOLONG
#define WSAHOST_NOT_FOUND HOST_NOT_FOUND
#define WSATRY_AGAIN TRY_AGAIN
#define WSANO_RECOVERY NO_RECOVERY
#define WSANO_DATA NO_DATA
#define WSAEDESTADDRREQ EDESTADDRREQ
#define WSAEPFNOSUPPORT EPFNOSUPPORT
#define WSAEALREADY EALREADY
#define WSAEDISCON 101
#define WSAVERNOTSUPPORTED 10092
#define WSASYSNOTREADY 10091
#define WSANOTINITIALISED 10093
#define WSAHOST_NOT_FOUND_ 11001

#define FIONBIO 0x5421
#define SD_BOTH SHUT_RDWR
#define SD_SEND SHUT_WR
#define SD_RECEIVE SHUT_RD
#define TF_DISCONNECT 0x01
#define TF_REUSE_SOCKET 0x02
#define MSG_PARTIAL 0x8000
#define NA_IPX 3

#ifdef __cplusplus
extern "C" {
#endif
int WSAStartup(WORD, WSADATA *);
int WSACleanup(void);
int WSAGetLastError(void);
void WSASetLastError(int);
const char *WSAStrError(int);
int closesocket(SOCKET);
int ioctlsocket(SOCKET, long, u_long *);
#ifdef __cplusplus
}
#endif

#ifndef NTSL
#define NTSL(x) (x)
#endif
