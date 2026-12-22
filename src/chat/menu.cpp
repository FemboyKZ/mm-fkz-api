#include "chat/menu.h"
#include "chat/prefs.h"
#include "common.h"
#include "config/config.h"
#include "http/http_client.h"
#include "lang/translations.h"
#include "report/json_builder.h"

#include "utils/json_doc.h"
#include "utils/log.h"
#include "utils/str.h"

#include <tier0/platform.h>

#include <algorithm>
#include <iterator>
#include <tuple>

#define SERVERS_KEEP_SECONDS    10.0 // the servers report as often
#define SERVERS_TIMEOUT_SECONDS 10

CrossChatMenu g_CrossChatMenu;

static size_t GameIndex(const std::string &game)
{
	return std::find(std::begin(kCrossChatGames), std::end(kCrossChatGames), game) - std::begin(kCrossChatGames);
}

static std::string GameName(const std::string &game)
{
	return game == "counterstrike2" ? "CS2" : game == "csgo" ? "CS:GO" : game;
}

void CrossChatMenu::Refresh()
{
	m_menus.Refresh();
}

void CrossChatMenu::Shutdown()
{
	m_menus.Shutdown();
}

bool CrossChatMenu::ShowMain(int slot)
{
	return m_menus.Show(slot, MainSpec(slot)) != kInvalidMenuHandle;
}

MenuSpec CrossChatMenu::MainSpec(int slot)
{
	const CrossChatPrefs &prefs = FKZ_CrossChatPrefs(slot);
	MenuSpec spec;
	spec.title = FKZ_Translate(slot, "Cross-server chat");
	spec.keepOpen = true;

	auto toggle = [&](const char *id, const std::string &text, bool on, bool disabled)
	{
		MenuItem item;
		item.kind = MenuItemKind::Toggle;
		item.id = id;
		item.text = text;
		item.value = on;
		item.disabled = disabled;
		spec.items.push_back(std::move(item));
	};
	toggle("all", FKZ_Translate(slot, "Show cross-server messages"), !prefs.off, false);
	for (const char *game : kCrossChatGames)
	{
		toggle(game, str::Format(FKZ_Translate(slot, "Messages from %s").c_str(), GameName(game).c_str()), !prefs.hidden.count(game), prefs.off);
	}

	auto button = [&](const char *id, const char *text)
	{
		MenuItem item;
		item.id = id;
		item.text = FKZ_Translate(slot, text);
		spec.items.push_back(std::move(item));
	};
	button("servers", "Players by server");
	button("muted", "Muted players");

	spec.onChange = [this](MenuHandle menu, int s, int, const std::string &id, int value)
	{
		if (id == "all")
		{
			FKZ_CrossChat_SetOff(s, !value);
			m_menus.Update(menu, MainSpec(s));
		}
		else
		{
			FKZ_CrossChat_SetHidden(s, id, "", !value);
		}
	};
	spec.onSelect = [this](MenuHandle, int s, int, const std::string &id)
	{
		if (id == "servers")
		{
			ShowServers(s, MenuShow::Push);
			return;
		}
		std::vector<Player> muted;
		for (const auto &[target, name] : FKZ_CrossChatPrefs(s).hidden)
		{
			if (GameIndex(target) == std::size(kCrossChatGames))
			{
				muted.push_back({target, name});
			}
		}
		m_menus.Show(s, PlayersSpec(s, FKZ_Translate(s, "Muted players"), muted), MenuShow::Push);
	};
	return spec;
}

void CrossChatMenu::ShowServers(int slot, MenuShow how)
{
	const bool known = Plat_FloatTime() < m_serversUntil;
	const MenuHandle menu = m_menus.Show(slot, ServersSpec(slot, known ? ListState::Ready : ListState::Loading), how);
	if (!known && menu != kInvalidMenuHandle)
	{
		m_waiting.push_back({slot, menu});
		Fetch();
	}
}

MenuSpec CrossChatMenu::ServersSpec(int slot, ListState state)
{
	MenuSpec spec;
	spec.title = FKZ_Translate(slot, "Players by server");
	spec.keepOpen = true;
	spec.onRefresh = [this](MenuHandle, int s) { ShowServers(s, MenuShow::Replace); };
	if (state != ListState::Ready)
	{
		const bool loading = state == ListState::Loading;
		spec.emptyTitle = FKZ_Translate(slot, loading ? "Loading..." : "Could not load the players");
		spec.emptyLoading = loading;
		return spec;
	}

	spec.emptyTitle = FKZ_Translate(slot, "No other server is online");
	for (const Server &server : m_servers)
	{
		MenuItem item;
		item.id = server.alias;
		item.text = server.alias + " (" + std::to_string(server.players.size()) + ")";
		item.sub = server.map;
		item.section = GameName(server.game);
		item.disabled = server.players.empty();
		spec.items.push_back(std::move(item));
	}
	// A copy, m_servers can change before the click.
	spec.onSelect = [this, servers = m_servers](MenuHandle, int s, int item, const std::string &)
	{ m_menus.Show(s, PlayersSpec(s, servers[item].alias, servers[item].players), MenuShow::Push); };
	return spec;
}

// Unmuting keeps the player listed, for a misclick.
MenuSpec CrossChatMenu::PlayersSpec(int slot, const std::string &title, const std::vector<Player> &players)
{
	const CrossChatPrefs &prefs = FKZ_CrossChatPrefs(slot);
	MenuSpec spec;
	spec.title = title;
	spec.emptyTitle = FKZ_Translate(slot, "No muted players");
	spec.keepOpen = true;
	for (const Player &player : players)
	{
		const bool muted = prefs.hidden.count(player.steamId) != 0;
		MenuItem item;
		item.id = player.steamId;
		item.text = player.name;
		item.sub = muted ? FKZ_Translate(slot, "Muted") : "";
		item.tone = muted ? MenuTone::Bad : MenuTone::Default;
		spec.items.push_back(std::move(item));
	}
	spec.onSelect = [this, title, players](MenuHandle menu, int s, int item, const std::string &id)
	{
		FKZ_CrossChat_SetHidden(s, id, players[item].name, !FKZ_CrossChatPrefs(s).hidden.count(id));
		m_menus.Update(menu, PlayersSpec(s, title, players));
	};
	return spec;
}

void CrossChatMenu::Fetch()
{
	const double now = Plat_FloatTime();
	if (now < m_fetchUntil)
	{
		return;
	}
	m_fetchUntil = now + SERVERS_TIMEOUT_SECONDS + 5;

	char ip[64];
	int port;
	FKZ_ResolveIpPort(ip, sizeof(ip), port);
	const std::string url = g_FKZConfig.apiUrl + "/chat/players?ip=" + ip + "&port=" + std::to_string(port);
	if (!g_HttpClient.Request("GET", url.c_str(), nullptr, SERVERS_TIMEOUT_SECONDS, OnServers, this))
	{
		OnServers(false, 0, "", 0, this);
	}
}

void CrossChatMenu::OnServers(bool success, int statusCode, const char *body, uint32 /*len*/, void *data)
{
	CrossChatMenu *self = static_cast<CrossChatMenu *>(data);
	self->m_fetchUntil = 0.0;

	const nlohmann::json doc = nlohmann::json::parse(success ? body : "", nullptr, false);
	const nlohmann::json *servers = doc.is_object() ? mmu::json::Field(doc, "servers") : nullptr;
	const bool ok = servers && servers->is_array();
	if (ok)
	{
		self->m_servers.clear();
		for (const nlohmann::json &entry : *servers)
		{
			if (!entry.is_object())
			{
				continue;
			}
			Server server;
			server.alias = mmu::json::StringField(entry, "alias");
			server.game = mmu::json::StringField(entry, "game");
			server.map = mmu::json::StringField(entry, "map");
			const nlohmann::json *players = mmu::json::Field(entry, "players");
			if (players && players->is_array())
			{
				for (const nlohmann::json &player : *players)
				{
					Player listed;
					if (player.is_object())
					{
						listed = {mmu::json::StringField(player, "steamid"), mmu::json::StringField(player, "name")};
					}
					// Muting an empty one would hide every message sent without a SteamID.
					if (!listed.steamId.empty())
					{
						server.players.push_back(std::move(listed));
					}
				}
			}
			self->m_servers.push_back(std::move(server));
		}
		// A menu section needs consecutive items.
		std::stable_sort(self->m_servers.begin(), self->m_servers.end(),
						 [](const Server &a, const Server &b)
						 {
							 return std::make_tuple(GameIndex(a.game), a.game, a.players.empty())
									< std::make_tuple(GameIndex(b.game), b.game, b.players.empty());
						 });
		self->m_serversUntil = Plat_FloatTime() + SERVERS_KEEP_SECONDS;
	}
	else
	{
		MMU_LOG_WARN("cross-chat player list failed, HTTP %d\n", statusCode);
	}

	const std::vector<std::pair<int, MenuHandle>> waiting = std::move(self->m_waiting);
	self->m_waiting.clear();
	for (const auto &[slot, menu] : waiting)
	{
		self->m_menus.Update(menu, self->ServersSpec(slot, ok ? ListState::Ready : ListState::Failed));
	}
}
