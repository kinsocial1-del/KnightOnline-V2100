#pragma once

#include "../shared/types.h"

#include <mutex>
#include <set>

#	define LUA_SCRIPT_DIRECTORY					"./Quests/"
#	define LUA_SCRIPT_BUFFER_SIZE				20000

// If defined, scripts are not cached. This is for testing/development purposes only.
#ifdef _DEBUG
#	define LUA_SCRIPT_CACHE_DISABLED
#endif

extern "C" {
#	include <lualib.h>
#	include <lauxlib.h>
}

#include "../scripting/lua_helpers.h"
#include "lua_bindings.h"

// Called by the startup scan: true when no quest script is installed at all, which
// silences the per-NPC log note (the startup line already reports it).
void SetAllQuestScriptsMissing(bool bAllMissing);

// Full path of a quest script (empty when filename is null).
std::string GetQuestScriptPath(const char * filename);

// True if the quest script exists under LUA_SCRIPT_DIRECTORY (does not compile it).
bool QuestScriptExists(const char * filename);

typedef std::vector<uint8_t> BytecodeBuffer;
typedef std::map<std::string, BytecodeBuffer> ScriptBytecodeMap;
class CUser;
class CNpc;
class CLuaScript
{
public:
	CLuaScript();
	bool Initialise();

	// Compiles script to bytecode
	bool CompileScript(const char * filename, BytecodeBuffer & buffer);

	// Loads bytecode one chunk at a time.
	static int LoadBytecodeChunk(lua_State * L, uint8_t * bytes, size_t len, BytecodeBuffer * buffer);

	// Executes script from bytecode
	bool ExecuteScript(CUser * pUser, CNpc * pNpc, int32_t nEventID, int8_t bSelectedReward, const char * filename, BytecodeBuffer & bytecode);

	// Handles the retrieval of error messages (same error codes used in both the compilation & execution stages)
	void RetrieveLoadError(int err, const char * filename);

	void Shutdown();
	~CLuaScript();

private:
	lua_State * m_luaState;
	std::recursive_mutex m_lock;
};

class RWLock;
class CLuaEngine
{
public:
	CLuaEngine();
	bool Initialise();
	CLuaScript * SelectAvailableScript();
	bool ExecuteScript(CUser * pUser, CNpc * pNpc, int32_t nEventID, int8_t bSelectedReward, const char * filename);
	void Shutdown();
	~CLuaEngine();

private:
	// For now, we'll only use a single instance for such.
	// In the future, however, it would be wise to spread the load across 
	// multiple script instances (which have been completely thread-safe since Lua 5.1)
	CLuaScript m_luaScript;
	RWLock * m_lock;

	ScriptBytecodeMap m_scriptMap;

	// Scripts referenced by QUEST_HELPER that are not installed; reported once each.
	std::mutex m_missingScriptLock;
	std::set<std::string> m_missingScripts;
};