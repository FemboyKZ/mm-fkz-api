#ifndef _INCLUDE_FKZ_CROSS_CHAT_H_
#define _INCLUDE_FKZ_CROSS_CHAT_H_

#include <tier0/convar.h>

// Cross-server chat relay for CS2.
//
//   Send:    FKZ_CrossChat_OnDispatchConCommand inspects every "say" the engine dispatches,
//            relays public lines to the API (/chat/messages),
//            and handles !crosschat, the player's settings (chat/menu.h, chat/prefs.h). team chat is never relayed.
//   Receive: a single long-poll GET /chat/stream is kept open while humans are present;
//            ncoming messages are printed via SayText2.
//            FKZ_CrossChat_Tick (re)opens the poll each game frame.

// Returns true when the chat line should be hidden (!crosschat sent with the silent prefix).
bool FKZ_CrossChat_OnDispatchConCommand(ConCommandRef cmd, const CCommandContext &ctx, const CCommand &args);

// Called every game frame.
// hasHumans gates the stream so empty servers hold noconnection.
void FKZ_CrossChat_Tick(bool hasHumans);

#endif // _INCLUDE_FKZ_CROSS_CHAT_H_
