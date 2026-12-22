#ifndef _INCLUDE_FKZ_CROSS_CHAT_PREFS_H_
#define _INCLUDE_FKZ_CROSS_CHAT_PREFS_H_

#include <cstdint>
#include <map>
#include <string>

// As the API names them.
inline constexpr const char *kCrossChatGames[] = {"counterstrike2", "csgo"};

struct CrossChatPrefs
{
	bool off = false;
	// A game or a SteamID64, to the player's name when muted.
	std::map<std::string, std::string> hidden;

	bool Shows(const std::string &game, const std::string &steamId) const
	{
		return !off && !hidden.count(game) && !hidden.count(steamId);
	}
};

const CrossChatPrefs &FKZ_CrossChatPrefs(int slot);

// These save too, so only for a player Steam has confirmed.
void FKZ_CrossChat_SetOff(int slot, bool off);
void FKZ_CrossChat_SetHidden(int slot, const std::string &target, const std::string &name, bool hidden);

// Async. Call once the player has a valid steamID.
void FKZ_CrossChat_LoadPrefs(int slot, uint64_t steamId64);
void FKZ_CrossChat_OnClientDisconnect(int slot);

#endif // _INCLUDE_FKZ_CROSS_CHAT_PREFS_H_
