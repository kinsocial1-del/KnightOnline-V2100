#include "..\WarFare\N3WorldManager.h"
#include "LogWriter.h"

#include "..\WarFare\N3TerrainManager.h"
#include "..\WarFare\DungeonManager.h"

#include "..\WarFare\APISocket.h"
#include "..\WarFare\PacketDef.h"

#include "..\WarFare\GameProcedure.h"
#include "..\WarFare\PlayerMySelf.h"

#include "..\WarFare\GameEng.h"

#include "N3SndObj.h"
#include "N3SndObjStream.h"
#include "N3SndMgr.h"

#ifdef _DEBUG
#undef THIS_FILE
static char THIS_FILE[]=__FILE__;
#endif

CN3WorldManager::CN3WorldManager()
{
	m_pActiveWorld = NULL;
	m_bIndoor = true;
}

CN3WorldManager::~CN3WorldManager()
{
	if (m_pActiveWorld)
		delete m_pActiveWorld;
	m_pActiveWorld = NULL;
}

bool CN3WorldManager::InitWorld(int iZoneID, const __Vector3& vPosPlayer)
{
	CLogWriter::Write("CN3WorldManager::InitWorld Pre delete"); // TmpLog_11_22

	if (m_pActiveWorld)
		delete m_pActiveWorld;

	// Zone
	// Every zone is a normal terrain map, 51 included: clanfight_b uses
	// the same .gtd/.opd pair as zones 52-55, and CDungeonManager (a PVS
	// shape loader) cannot read it, so zone 51 used to come up with no
	// ground at all.
	CLogWriter::Write("CN3WorldManager::InitWorld Pre new Terrain ZoneID(%d)", iZoneID); // TmpLog_11_22

	m_pActiveWorld = new CN3TerrainManager();
	m_bIndoor = false;

	// Zone
	// A world that cannot load its own data must not be reported as ready:
	// the caller uses this to decide whether the player may enter the zone.
	return m_pActiveWorld->InitWorld(iZoneID, vPosPlayer);
}

void CN3WorldManager::Tick()
{
	if (m_pActiveWorld)
		m_pActiveWorld->Tick();
}







