/**
 * FKZ API - Local database
 *
 * See database.h.
 */

#include "db/database.h"
#include "config/config.h"
#include "chat/prefs.h"
#include "player/player_manager.h"
#include "fkzapi.h"

#include "utils/log.h"
#include "utils/sql.h"

#include <tier0/platform.h>

static mmu::sql::Connection g_db;
static bool g_dbReady = false;
static bool g_schemaCreated = false;
// When a schema that could not be created is tried again, 0 while none is owed.
static double g_schemaRetryTime = 0.0;
static std::string g_prefsTable;
static std::string g_hiddenTable;

#define DB_RETRY_SECONDS 30.0

// One row per player, keyed by steamID64.
#define CREATE_PREFS_SQLITE "CREATE TABLE IF NOT EXISTS %s (steamid INTEGER PRIMARY KEY, crosschat_muted INTEGER NOT NULL DEFAULT 0);"
#define CREATE_PREFS_MYSQL  "CREATE TABLE IF NOT EXISTS %s (steamid BIGINT UNSIGNED PRIMARY KEY, crosschat_muted TINYINT NOT NULL DEFAULT 0);"

// CrossChatPrefs::hidden, a row per entry.
#define CREATE_HIDDEN_SQLITE \
	"CREATE TABLE IF NOT EXISTS %s (steamid INTEGER NOT NULL, target TEXT NOT NULL, name TEXT NOT NULL DEFAULT '', PRIMARY KEY (steamid, target));"
#define CREATE_HIDDEN_MYSQL \
	"CREATE TABLE IF NOT EXISTS %s (steamid BIGINT UNSIGNED NOT NULL, target VARCHAR(32) NOT NULL, name VARCHAR(64) NOT NULL DEFAULT '', " \
	"PRIMARY KEY (steamid, target)) DEFAULT CHARSET=utf8mb4;"

bool FKZ_Database_IsReady()
{
	return g_dbReady && g_db.IsConnected();
}

mmu::sql::Connection &Database_GetConnection()
{
	return g_db;
}

const char *Database_PrefsTable()
{
	return g_prefsTable.c_str();
}

const char *Database_HiddenTable()
{
	return g_hiddenTable.c_str();
}

static void OnSchemaSettled(ISQLQuery * /*q*/)
{
	if (!g_schemaCreated)
	{
		MMU_LOG_WARN("Could not create the tables %s and %s, trying again in %.0fs.\n", g_prefsTable.c_str(), g_hiddenTable.c_str(),
					 DB_RETRY_SECONDS);
		g_schemaRetryTime = Plat_FloatTime() + DB_RETRY_SECONDS;
		return;
	}

	g_dbReady = true;
	MMU_LOG_INFO("Local database ready.\n");

	// Anyone put in server before now, on a late load or ahead of a slow connect, had their prefs load skipped.
	for (int slot = 0; slot < MAXPLAYERS; slot++)
	{
		const PlayerInfo *p = g_PlayerManager.Get(slot);
		if (p && p->inGame && !p->fakePlayer)
		{
			FKZ_CrossChat_LoadPrefs(slot, p->steamid64);
		}
	}
}

static void CreateSchema()
{
	const bool mysql = g_db.IsMySQL();
	g_schemaCreated = true;
	auto created = [](ISQLQuery *q) { g_schemaCreated = g_schemaCreated && q; };
	g_db.QueryFmt(created, mysql ? CREATE_PREFS_MYSQL : CREATE_PREFS_SQLITE, g_prefsTable.c_str());
	g_db.QueryFmt(created, mysql ? CREATE_HIDDEN_MYSQL : CREATE_HIDDEN_SQLITE, g_hiddenTable.c_str());
	// A query that failed is only heard of once a later one is answered.
	g_db.Query("SELECT 1", OnSchemaSettled);
}

void FKZ_Database_Init()
{
	if (!g_FKZConfig.databaseEnabled || !g_db.Init(g_FKZConfig.database.DbType()))
	{
		return;
	}
	// Old prefixes brought their own underscore.
	const std::string &prefix = g_FKZConfig.database.prefix;
	const char *sep = (prefix.empty() || prefix.back() == '_') ? "" : "_";
	g_prefsTable = prefix + sep + "player_prefs";
	g_hiddenTable = prefix + sep + "crosschat_hidden";
	g_db.SetSchemaHook(CreateSchema);
	g_db.Connect(g_FKZConfig.database.ToConnectParams(g_SMAPI->GetBaseDir()), nullptr);
}

void FKZ_Database_RunFrame()
{
	double now = Plat_FloatTime();
	g_db.RunFrame(now);

	if (g_schemaRetryTime > 0.0 && now >= g_schemaRetryTime)
	{
		g_schemaRetryTime = 0.0;
		CreateSchema();
	}
}

void FKZ_Database_Refresh()
{
	g_db.Refresh();
}

void FKZ_Database_Cleanup()
{
	g_dbReady = false;
	g_schemaRetryTime = 0.0;
	g_db.Shutdown();
}
