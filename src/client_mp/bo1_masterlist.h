#ifndef BO1_MASTERLIST_H
#define BO1_MASTERLIST_H

#include <qcommon/net_chan_mp.h>

// Issue #21: query the shared master server list over the classic UDP master
// protocol (getservers 1044) and install it into the stock unranked server list
// (source 0) so the existing browser and the stock UDP getinfo ping path keep
// working unchanged.

void BO1_MasterList_Init(void);      /* register commands; call from CL_Init once */
void BO1_MasterList_Refresh(void);   /* async UDP query + merge; safe to call from the UI */
void BO1_MasterList_Frame(void);     /* drive query retries/timeouts; call every client frame */
int  BO1_MasterList_Count(void);
void BO1_MasterList_Status(char *buf, int bufLen);

// Issue #33: bounded getinfo verification of the installed rows.
void BO1_MasterList_VerifyFrame(void);
bool BO1_MasterList_HandleInfoResponse(netadr_t from, const char *line);
// Issue #21: raw UDP getserversResponse packet from a master (called from CL_ConnectionlessPacket).
bool BO1_MasterList_HandleServersResponse(netadr_t from, const unsigned char *data, int len);
int  BO1_MasterList_Revision(void);

#endif
