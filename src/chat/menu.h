#ifndef _INCLUDE_FKZ_CROSS_CHAT_MENU_H_
#define _INCLUDE_FKZ_CROSS_CHAT_MENU_H_

#include "interfaces/cs2menus/menus_client.h"

#include <steam/steamtypes.h>

#include <string>
#include <utility>
#include <vector>

class CrossChatMenu
{
public:
	// Call from AllPluginsLoaded, OnPluginLoad and OnPluginUnload.
	void Refresh();
	// Before HttpClient::ReleasePending, its handlers update menus.
	void Shutdown();

	// False when no menu was shown.
	bool ShowMain(int slot);

private:
	struct Player
	{
		std::string steamId;
		std::string name;
	};

	struct Server
	{
		std::string alias;
		std::string game;
		std::string map;
		std::vector<Player> players;
	};

	enum class ListState
	{
		Loading,
		Ready,
		Failed,
	};

	MenuSpec MainSpec(int slot);
	MenuSpec ServersSpec(int slot, ListState state);
	MenuSpec PlayersSpec(int slot, const std::string &title, const std::vector<Player> &players);

	void ShowServers(int slot, MenuShow how);
	void Fetch();
	static void OnServers(bool success, int statusCode, const char *body, uint32 len, void *data);

	CS2MenusClient m_menus;

	std::vector<Server> m_servers;
	double m_serversUntil = 0.0;
	double m_fetchUntil = 0.0;                         // 0 without a request in flight
	std::vector<std::pair<int, MenuHandle>> m_waiting; // server lists shown as loading
};

extern CrossChatMenu g_CrossChatMenu;

#endif // _INCLUDE_FKZ_CROSS_CHAT_MENU_H_
