#pragma once

// Task 18: server-authoritative persistent player points, keyed by a stable
// identity (SteamID/XUID when present, otherwise the client's HWID userinfo,
// then the client GUID, then the display name).
//
// The file lives under fs_homepath (the run/build folder, never the game
// install): "bo1_points.dat" by default, one "key<TAB>points" line per record.
// Writes are atomic: <file>.tmp + MoveFileEx(REPLACE_EXISTING), and the previous
// file is copied to <file>.bak first. A missing/corrupt file starts empty, logs
// and keeps the bad file as .bak. Duplicate keys: last line wins.
//
// Cvars (registered by SV_BO1Persist_Init, server side):
//   bo1_persist_points 1         master switch; 0 = no collection/store, the
//                                pre-Task-18 behaviour exactly
//   bo1_persist_points_file     "bo1_points.dat" relative to fs_homepath
//   bo1_persist_new_points 3200 first-ever points for a late joiner with no
//                                record (0 = use the captured difficulty_init grant)
//   bo1_persist_save_ms 5000    periodic flush interval
// Commands: bo1_persist_clear (empty the store + file), bo1_persist_dump,
// bo1_persist_save. The GSC store API is bo1_persist_get/set/key/label.

void SV_BO1Persist_Init();
void SV_BO1Persist_Frame();
void SV_BO1Persist_Flush(bool force);
void SV_BO1Persist_OnClientDrop(int clientNum);

// The full store key for a connected client ("hwid:v1:...", "xuid:...",
// "guid:...", "name:..."). Returns false when the slot is not connected.
bool SV_BO1Persist_ClientKey(int clientNum, char *out, int outSize);
// A short, log-safe label for a key (HWID shows hash8 only; override shows the
// override name; other keys are returned as-is).
void SV_BO1Persist_KeyLabel(const char *key, char *out, int outSize);

// -1 = no record. These are no-ops / -1 when bo1_persist_points is 0.
int SV_BO1Persist_Get(const char *key);
void SV_BO1Persist_Set(const char *key, int points);
