#include "chat/prefs.h"
#include "common.h"
#include "db/database.h"
#include "player/player_manager.h"

#include "interfaces/sql_mm/sql_mm.h"
#include "utils/sql.h"

static CrossChatPrefs g_prefs[MAXPLAYERS];

const CrossChatPrefs &FKZ_CrossChatPrefs(int slot)
{
	static const CrossChatPrefs none;
	return mmu::ValidSlot(slot) ? g_prefs[slot] : none;
}

// Empty when nothing can be saved.
static std::string SaveKey(int slot)
{
	const PlayerInfo *p = g_PlayerManager.Get(slot);
	const bool saves = FKZ_Database_IsReady() && p && !p->fakePlayer && p->steamid64 != 0;
	return saves ? std::to_string(p->steamid64) : std::string();
}

void FKZ_CrossChat_SetOff(int slot, bool off)
{
	if (!mmu::ValidSlot(slot))
	{
		return;
	}
	g_prefs[slot].off = off;

	const std::string key = SaveKey(slot);
	if (!key.empty())
	{
		mmu::sql::Connection &db = Database_GetConnection();
		db.Query(db.Upsert(Database_PrefsTable(), "steamid", "crosschat_muted", key + (off ? ", 1" : ", 0")).c_str(), nullptr);
	}
}

void FKZ_CrossChat_SetHidden(int slot, const std::string &target, const std::string &name, bool hidden)
{
	if (!mmu::ValidSlot(slot))
	{
		return;
	}
	if (hidden)
	{
		g_prefs[slot].hidden[target] = name;
	}
	else
	{
		g_prefs[slot].hidden.erase(target);
	}

	const std::string key = SaveKey(slot);
	if (key.empty())
	{
		return;
	}
	mmu::sql::Connection &db = Database_GetConnection();
	const std::string escaped = "'" + db.Escape(target.c_str()) + "'";
	const std::string query =
		hidden ? db.Upsert(Database_HiddenTable(), "steamid, target", "name", key + ", " + escaped + ", '" + db.Escape(name.c_str()) + "'")
			   : std::string("DELETE FROM ") + Database_HiddenTable() + " WHERE steamid = " + key + " AND target = " + escaped;
	db.Query(query.c_str(), nullptr);
}

void FKZ_CrossChat_LoadPrefs(int slot, uint64_t steamId64)
{
	if (!FKZ_Database_IsReady() || !mmu::ValidSlot(slot) || steamId64 == 0)
	{
		return;
	}

	const std::string where = " WHERE steamid = " + std::to_string(steamId64);
	// The slot may have been recycled by then.
	auto stillThere = [slot, steamId64]
	{
		const PlayerInfo *p = g_PlayerManager.Get(slot);
		return p && p->steamid64 == steamId64;
	};

	mmu::sql::Connection &db = Database_GetConnection();
	db.Query((std::string("SELECT crosschat_muted FROM ") + Database_PrefsTable() + where).c_str(),
			 [slot, stillThere](ISQLQuery *q)
			 {
				 if (stillThere())
				 {
					 mmu::sql::ForEachRow(q, [slot](ISQLResult *row) { g_prefs[slot].off = row->GetInt(0) != 0; });
				 }
			 });
	db.Query((std::string("SELECT target, name FROM ") + Database_HiddenTable() + where).c_str(),
			 [slot, stillThere](ISQLQuery *q)
			 {
				 if (!stillThere())
				 {
					 return;
				 }
				 mmu::sql::ForEachRow(q,
									  [slot](ISQLResult *row)
									  {
										  const char *target = row->GetString(0);
										  const char *name = row->GetString(1);
										  if (target)
										  {
											  g_prefs[slot].hidden[target] = name ? name : "";
										  }
									  });
			 });
}

void FKZ_CrossChat_OnClientDisconnect(int slot)
{
	if (mmu::ValidSlot(slot))
	{
		g_prefs[slot] = CrossChatPrefs();
	}
}
