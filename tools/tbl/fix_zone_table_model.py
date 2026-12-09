"""Final zone-loading fixes (safe to re-run, from the project root).

* TABLE_ZONE declares no zone-name column of its own, matching Zones.tbl, so
  every consumer reads the field it names instead of a shifted one.
* The by-extension helper and its call-site ternaries go away.
* CN3Terrain::Tick/Render bail out when a load left no patch grid.
* CLightMgr::LoadZoneLight bounds the count it reads from the file.
* InitZone explains a failed zone load to the player; MsgRecv_ZoneChange no
  longer reports a load that did not happen.
"""
import io
import os
import sys

ENC = 'latin-1'


def read(path):
    with io.open(path, 'r', encoding=ENC, newline='') as f:
        text = f.read()
    return text.replace('\r\n', '\n')


def write(path, text):
    with io.open(path, 'w', encoding=ENC, newline='') as f:
        f.write(text.replace('\n', '\r\n'))


def sub(text, old, new, label):
    if new in text:
        return text                      # already applied
    if text.count(old) != 1:
        sys.exit('%s: expected 1 match, found %d' % (label, text.count(old)))
    return text.replace(old, new)


# --------------------------------------------------------------------------
# GameDef.h: the zone record now mirrors Data\Zones.tbl exactly.
# --------------------------------------------------------------------------
path = 'Client/WarFare/GameDef.h'
text = read(path)

if 'szUnused1' in text:
    print('GameDef.h: zone struct already rewritten')
else:
    start = text.find('typedef struct _TBL_TABLE_ZONE')
    end = text.find('int\t\t\t\tbIndicateEnemyPlayer', start)
    if start < 0 or end < 0:
        sys.exit('GameDef.h: zone struct not found')
    NEW_HEADER = '''typedef struct _TBL_TABLE_ZONE
{
\tuint32_t        dwID;\t\t\t\t  // zone ID

\t// Ordered exactly as Data\\Zones.tbl stores the record. The shipped v2100
\t// table carries no separate zone-name column, so each field is named for
\t// the file it actually holds.
\tstd::string\t\tszTerrainFN;          // GTD
\tstd::string\t\tszColorMapFN;         // TCT
\tstd::string\t\tszLightMapFN;         // TLT
\tstd::string\t\tszObjectPostDataFN;   // OPD
\tstd::string\t\tszMiniMapFN;          // DXT
\tstd::string\t\tszSkySetting;         // N3Sky
\tstd::string\t\tszUnused1;            // column present in the table, unused

#if __VERSION > 1264
\tstd::string\t\tszUnused2;            // column present in the table, unused
#endif

\t'''
    text = text[:start] + NEW_HEADER + text[end:]
    write(path, text)
    print('GameDef.h: zone struct rewritten')

text = read(path)
if 'TblZoneFileByExt' not in text:
    print('GameDef.h: helper already removed')
else:
    h0 = text.find('// The Zones.tbl shipped with this asset set')
    h1 = text.find('typedef struct _TBL_TABLE_UI', h0)
    if h0 < 0 or h1 < 0:
        sys.exit('GameDef.h: helper block not found')
    text = text[:h0] + text[h1:]
    if 'TblZoneFileByExt' in text:
        sys.exit('GameDef.h: helper references remain')
    write(path, text)
    print('GameDef.h: by-extension helper removed')

# --------------------------------------------------------------------------
# N3TerrainManager.cpp: read the fields directly.
# --------------------------------------------------------------------------
path = 'Client/N3Base/N3TerrainManager.cpp'
text = read(path)
OLD = '''\tconst std::string& szTerrainExt = TblZoneFileByExt(*pZone, ".gtd");
\tconst std::string& szColorMapExt = TblZoneFileByExt(*pZone, ".tct");
\tconst std::string& szObjectsExt = TblZoneFileByExt(*pZone, ".opd");
\tconst std::string& szSkyExt = TblZoneFileByExt(*pZone, ".n3sky");

\tstd::string szTerrain = szTerrainExt.empty() ? pZone->szTerrainFN : szTerrainExt;
\tstd::string szColorMap = szColorMapExt.empty() ? pZone->szColorMapFN : szColorMapExt;
\tstd::string szObjects = szObjectsExt.empty() ? pZone->szObjectPostDataFN : szObjectsExt;
\tstd::string szSky = szSkyExt.empty() ? pZone->szSkySetting : szSkyExt;'''
NEW = '''\tstd::string szTerrain = pZone->szTerrainFN;
\tstd::string szColorMap = pZone->szColorMapFN;
\tstd::string szObjects = pZone->szObjectPostDataFN;
\tstd::string szSky = pZone->szSkySetting;'''
text = sub(text, OLD, NEW, 'N3TerrainManager.cpp field resolution')
write(path, text)
print('N3TerrainManager.cpp: fields read directly')

# --------------------------------------------------------------------------
# GameProcMain.cpp
# --------------------------------------------------------------------------
path = 'Client/WarFare/GameProcMain.cpp'
text = read(path)

text = sub(text,
    '\t\tconst std::string& szMiniMapExt = TblZoneFileByExt(*pZoneData, ".dxt");\n'
    '\t\tm_pUIStateBarAndMiniMap->LoadMap(szMiniMapExt.empty() ? pZoneData->szMiniMapFN : szMiniMapExt, fWidth, fWidth);',
    '\t\tm_pUIStateBarAndMiniMap->LoadMap(pZoneData->szMiniMapFN, fWidth, fWidth);',
    'GameProcMain.cpp minimap')

text = sub(text,
    '\t\tconst std::string& szLightObjExt = TblZoneFileByExt(*pZoneData, ".glo");\n'
    '\t\t// An empty path means the zone has no .glo entry; LoadZoneLight ignores it.\n'
    '\t\tm_pLightMgr->LoadZoneLight(szLightObjExt.c_str());',
    '\t\t// Only load a real light file: the table has no .glo column for every zone.\n'
    '\t\tconst std::string& szLightObjFN = pZoneData->szLightObjFN;\n'
    '\t\tif(szLightObjFN.size() > 4 && _stricmp(szLightObjFN.c_str() + szLightObjFN.size() - 4, ".glo") == 0)\n'
    '\t\t{\n'
    '\t\t\tm_pLightMgr->LoadZoneLight(szLightObjFN.c_str());\n'
    '\t\t}',
    'GameProcMain.cpp zone light')

text = sub(text,
    '\t\t\tCLogWriter::Write("CGameProcMain::InitZone: zone %d could not be initialised - returning to character selection", iZone);',
    '\t\t\tCLogWriter::Write("CGameProcMain::InitZone: zone %d could not be initialised - returning to character selection", iZone);\n'
    '\t\t\tCGameProcedure::MessageBoxPost(\n'
    '\t\t\t\t"The zone data for this area could not be loaded, so your character cannot enter it.\\n"\n'
    '\t\t\t\t"See KnightOnlineLog.txt for the missing file.",\n'
    '\t\t\t\t"Zone Data Error", MB_OK, BEHAVIOR_NOTHING);',
    'GameProcMain.cpp failure message')

text = sub(text,
    '\t\t\tthis->InitZone(iZone, __Vector3(fX, fY, fZ)); // Zone Update\n\n'
    '\t\t\tuint8_t byBuff[4];',
    '\t\t\tthis->InitZone(iZone, __Vector3(fX, fY, fZ)); // Zone Update\n\n'
    '\t\t\tif(!m_bLoadComplete)\n'
    '\t\t\t{\n'
    '\t\t\t\t// InitZone() bailed out; do not tell the server the load finished.\n'
    '\t\t\t\tCLogWriter::Write("CGameProcMain::MsgRecv_ZoneChange: zone %d did not load, not reporting it", iZone);\n'
    '\t\t\t\tbreak;\n'
    '\t\t\t}\n\n'
    '\t\t\tuint8_t byBuff[4];',
    'GameProcMain.cpp zone-change report')

write(path, text)
print('GameProcMain.cpp: patched')

# --------------------------------------------------------------------------
# N3Terrain.cpp: render/tick must survive a released terrain.
# --------------------------------------------------------------------------
path = 'Client/N3Base/N3Terrain.cpp'
text = read(path)

text = sub(text,
    'void CN3Terrain::Tick()\n{\n',
    'void CN3Terrain::Tick()\n{\n'
    '\t// A failed or empty load leaves no patch grid; nothing to update.\n'
    '\tif(m_pat_MapSize <= 0 || m_ppPatch == NULL) return;\n\n',
    'N3Terrain.cpp Tick guard')

text = sub(text,
    'void CN3Terrain::Render()\n{\n',
    'void CN3Terrain::Render()\n{\n'
    '\t// A failed or empty load leaves no patch grid; nothing to draw.\n'
    '\tif(m_pat_MapSize <= 0 || m_ppPatch == NULL) return;\n\n',
    'N3Terrain.cpp Render guard')

write(path, text)
print('N3Terrain.cpp: Tick/Render guarded')

# --------------------------------------------------------------------------
# LightMgr.cpp: bound the count read from a zone light file.
# --------------------------------------------------------------------------
path = 'Client/WarFare/LightMgr.cpp'
text = read(path)

text = sub(text,
    '\tint cnt;\n\tReadFile(hFile, &cnt, sizeof(int), &dwRWC, NULL);\n',
    '\tint cnt = 0;\n'
    '\tif(!ReadFile(hFile, &cnt, sizeof(int), &dwRWC, NULL) || cnt < 0 || cnt > 64)\n'
    '\t{\n'
    '\t\tCLogWriter::Write("CLightMgr::LoadZoneLight: implausible light count in \'%s\'", szFN);\n'
    '\t\tCloseHandle(hFile);\n'
    '\t\treturn;\n'
    '\t}\n',
    'LightMgr.cpp count guard')

write(path, text)
print('LightMgr.cpp: guarded')

# The one-shot source mutators must not be re-run: they are not idempotent.
for p in ('tools/tbl/patch_zone_init.py', 'tools/tbl/patch_terrain_count_guards.py'):
    if os.path.exists(p):
        os.remove(p)
        print('removed ' + p)

print('done')
