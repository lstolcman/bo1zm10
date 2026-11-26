#pragma once

// Task 18: stable Windows hardware identity for the points store.
//
// The value is computed in user mode at first use (no admin, no UAC) from the
// SMBIOS board serial + system UUID + system disk serial, SHA-256 hashed, with the
// hw-profile GUID -> MachineGuid -> volume serial -> per-install local ID fallbacks.
// Only the digest is exposed; the raw serials/UUID are never logged or stored.
//
// The same key is sent to the server in the connect userinfo as "bo1_hwid"; the
// server only accepts it as a persistence key (a client-supplied value is
// spoofable by design, it is not anti-cheat).

void BO1Hwid_Init();
const char *BO1Hwid_GetClientKey();
void BO1Hwid_PrintIdentity();
// true for a value the server may use as a store key: non-empty, <= 96 chars,
// [A-Za-z0-9:_.-] only.
bool BO1Hwid_KeyValid(const char *key);
