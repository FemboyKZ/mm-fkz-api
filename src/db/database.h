#ifndef _INCLUDE_FKZ_DATABASE_H_
#define _INCLUDE_FKZ_DATABASE_H_

// One shared connection, through mm-utils' sql_mm wrapper, for local per-player preferences. All work is async.

namespace mmu
{
	namespace sql
	{
		class Connection;
	}
} // namespace mmu

// Opens the connection from g_FKZConfig and creates the prefs tables.
// No-op when db_driver is unset or sql_mm is absent.
// Call once all plugins are loaded (AllPluginsLoaded).
void FKZ_Database_Init();

// Destroys the connection for good, at unload. Safe to call when nothing was opened.
void FKZ_Database_Cleanup();

// Tries a failed connect or schema again. Call once per game frame.
void FKZ_Database_RunFrame();

void FKZ_Database_Refresh();

// True once connected and the schema exists.
bool FKZ_Database_IsReady();

mmu::sql::Connection &Database_GetConnection();

// The tables with db_prefix in front.
const char *Database_PrefsTable();
const char *Database_HiddenTable();

#endif // _INCLUDE_FKZ_DATABASE_H_
