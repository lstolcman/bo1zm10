#ifndef BO1_MASTERLIST_H
#define BO1_MASTERLIST_H

#include <qcommon/net_chan_mp.h>

// Issue #21: fetch the shared master server list over HTTP and install it into
// the stock unranked server list (source 0) so the existing browser and the
// stock UDP getinfo ping path keep working unchanged.

void BO1_MasterList_Init(void);      /* register commands; call from CL_Init once */
void BO1_MasterList_Refresh(void);   /* async fetch + merge; safe to call from the UI */
int  BO1_MasterList_Count(void);
void BO1_MasterList_Status(char *buf, int bufLen);

// Issue #33: bounded getinfo verification of the installed rows.
void BO1_MasterList_VerifyFrame(void);
bool BO1_MasterList_HandleInfoResponse(netadr_t from, const char *line);
int  BO1_MasterList_Revision(void);

#endif
