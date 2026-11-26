#pragma once
// POSIX-backed Winsock shim for the Linux dedicated server. The engine's
// networking code uses the Win32 socket names; map them to BSD sockets.
#include <windows.h>
#include <sys/select.h>
#include <sys/ioctl.h>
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
#define WSAETIMEDOUT ETIMEDOUT
#define WSAHOST_NOT_FOUND HOST_NOT_FOUND
#define WSATRY_AGAIN TRY_AGAIN
#define WSANO_RECOVERY NO_RECOVERY
#define WSANO_DATA NO_DATA
#define WSAEINVAL EINVAL
#define WSAEMSGSIZE EMSGSIZE
#define FIONBIO 0x5421
#define SD_BOTH SHUT_RDWR
#define SD_SEND SHUT_WR
#define SD_RECEIVE SHUT_RD
#define TF_DISCONNECT 0x01
#define TF_REUSE_SOCKET 0x02
#define MSG_PARTIAL 0x8000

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

#define NTSL(x) (x)
