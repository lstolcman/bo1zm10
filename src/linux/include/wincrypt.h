#pragma once
// Minimal wincrypt.h for libtomcrypt's Windows CSP branch. The Linux server does
// not use the CryptoAPI; rng_get_bytes falls back to /dev/urandom first.
#include <windows.h>

typedef unsigned long HCRYPTPROV;
typedef unsigned long HCRYPTKEY;
typedef unsigned long ALG_ID;
#define PROV_RSA_FULL 1
#define CRYPT_VERIFYCONTEXT 0xF0000000
#define CRYPT_MACHINE_KEYSET 0x00000020
#define CRYPT_NEWKEYSET 0x00000008
#define MS_DEF_PROV "Microsoft Base Cryptographic Provider v1.0"

#ifdef __cplusplus
extern "C" {
#endif
BOOL CryptAcquireContextA(HCRYPTPROV *, const char *, const char *, ALG_ID, DWORD);
BOOL CryptGenRandom(HCRYPTPROV, DWORD, BYTE *);
BOOL CryptReleaseContext(HCRYPTPROV, DWORD);
#define CryptAcquireContext CryptAcquireContextA
#ifdef __cplusplus
}
#endif
