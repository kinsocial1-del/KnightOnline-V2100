//
// N3Terrain.cpp: implementation of the CLyTerrain class.
//	2001. 10. 22.
//
//////////////////////////////////////////////////////////////////////

//#include "StdAfx.h"
#include <stdio.h>
#include "..\WarFare\N3Terrain.h"
#include "..\WarFare\N3TerrainPatch.h"
#include "..\WarFare\PlayerMySelf.h"
#include "..\WarFare\GameBase.h"
#include "..\WarFare\GameProcedure.h"
#include "..\WarFare\UILoading.h"

#include "N3River.h"
#include "N3Pond.h"

#ifdef _DEBUG
#undef THIS_FILE
static char THIS_FILE[]=__FILE__;
#endif

const float COLLISION_BOX = 100.0f;

static bool DecodeEncryptedName(const char* pSrc, int iLen, std::string& strName)
{
	// v2xxx .gtd/.opd headers store the zone name with a rolling cipher:
	// out = (vol >> 8) ^ raw; vol = ((raw + vol) * 0x6081 + 0x1608) & 0xFFFF.
	if(NULL == pSrc || iLen <= 0 || iLen > 256) return false;

	const uint16_t wKey1 = 0x6081, wKey2 = 0x1608;
	uint16_t wVol = 0x0816;
	strName.clear();
	for(int i = 0; i < iLen; i++)
	{
		unsigned char cRaw = (unsigned char)pSrc[i];
		char c = (char)(((wVol >> 8) & 0xFF) ^ cRaw);
		if(c < 32 || c > 126) return false;
		strName += c;
		wVol = (uint16_t)(((uint32_t)cRaw + wVol) * wKey1 + wKey2);
	}
	return !strName.empty();
}


//
// Construction/Destruction
//
CN3Terrain::CN3Terrain()
{
	m_Material.Init();
	m_ShadeMode = D3DSHADE_GOURAUD;
	m_FillMode = D3DFILL_SOLID;
	m_iLodLevel = MIN_LOD_LEVEL;

	m_ppPatch = NULL;

	m_pat_CenterPos.x = m_pat_CenterPos.y = 0;
	m_pat_LBPos.x = m_pat_LBPos.y = 0;
	m_pat_PrevLBPos.x = m_pat_PrevLBPos.y = 0;

	SetRectEmpty(&m_pat_BoundRect);
	m_iNumPatch = 0;
	
	m_pMapData = NULL;
	m_ti_MapSize = 0;
	m_pat_MapSize = 0;

	//m_ppIsLightMap = NULL;
	//m_pppLightMapTex = NULL;

	m_ti_CenterPos.x = m_ti_CenterPos.y = 0;
	m_ti_PrevCenterPos = m_ti_CenterPos;

	m_ppPatchRadius = NULL;
	m_ppPatchMiddleY = NULL;
	
	ZeroMemory(m_pGrassFileName, MAX_PATH);

	for(int i=0;i<MAX_GRASS;i++) ZeroMemory(m_pGrassTextureName[i], MAX_PATH);
	m_iNumGrass = 0;

	m_NumTileTex = 0;
	m_pTileTex = NULL;
	m_ppColorMapTex = NULL;
	m_iNumColorMap = 0;	

	float TileDirU[8][4] = {
		{ 0.0f,	1.0f, 0.0f,	1.0f},		//[up][LT, RT, LB, RB]
		{ 0.0f,	0.0f, 1.0f, 1.0f},		//[right][ // ]
		{ 1.0f,	0.0f, 1.0f, 0.0f},		//[left][ // ]
		{ 1.0f, 1.0f, 0.0f,	0.0f},		//[bottom][ // ]

		{ 1.0f,	0.0f, 1.0f,	0.0f},		//[up_mirr][LT, RT, LB, RB]
		{ 0.0f,	0.0f, 1.0f, 1.0f},		//[right_mirr][ // ]
		{ 0.0f,	1.0f, 0.0f, 1.0f},		//[left_mirr][ // ]
		{ 1.0f, 1.0f, 0.0f,	0.0f}		//[bottom_mirr][ // ]
	};
	memcpy(m_fTileDirU, TileDirU, sizeof(float)*8*4);

	float TileDirV[8][4] = {
		{ 0.0f, 0.0f, 1.0f, 1.0f},		//[up][ // ]
		{ 1.0f, 0.0f, 1.0f, 0.0f},		//[right][ // ]
		{ 1.0f, 1.0f, 0.0f, 0.0f},		//[left][ // ]
		{ 0.0f, 1.0f, 0.0f, 1.0f},		//[bottom][ // ]

		{ 0.0f, 0.0f, 1.0f, 1.0f},		//[up_mirr][ // ]
		{ 0.0f, 1.0f, 0.0f, 1.0f},		//[right_mirr][ // ]
		{ 1.0f, 1.0f, 0.0f, 0.0f},		//[left_mirr][ // ]
		{ 1.0f, 0.0f, 1.0f, 0.0f}		//[bottom_mirr][ // ]
	};
	memcpy(m_fTileDirV, TileDirV, sizeof(float)*8*4);

	MakeDistanceTable();

	m_pGrassAttr = NULL;
	m_pGrassNum = NULL;
	
	m_pRiver = NULL;
	m_pPond = NULL;
	m_pNormal = NULL;

	m_bAvailableTile = true;

	for(int i=0;i<3;i++)
		for(int j=0;j<3;j++) m_LightMapPatch[i][j].clear();
}

CN3Terrain::~CN3Terrain()
{
	Release();
}


//
//	MakeDistanceTable
//	�Ÿ��� ������� ���� ���̺����� ������ �� �ְ� �̸� ���̺� ����..
//	���� ���� �Ÿ�..
//
void CN3Terrain::MakeDistanceTable()
{
	int x,z;
	double dist;
	for(x=0;x<DISTANCE_TABLE_SIZE;x++)
	{
		for(z=0;z<DISTANCE_TABLE_SIZE;z++)
		{
			dist = sqrt( (double)((x*x) + (z*z)) ) + 0.6;
			m_iDistanceTable[x][z] = (int)dist;
		}
	}
}


//
//	Release....
//
void CN3Terrain::Release()
{	
	int x;

	if(m_pGrassAttr)
	{
		//free(m_pGrassAttr);
		GlobalFree(m_pGrassAttr);
		m_pGrassAttr = NULL;
	}

	if(m_pGrassNum)
	{
		//free(m_pGrassAttr);
		GlobalFree(m_pGrassNum);
		m_pGrassNum = NULL;
	}

//	{
//		for(x=0;x<m_ti_MapSize;x++)
//		{
//			if(m_ppGrassAttr[x])
//			{
//				delete[] m_ppGrassAttr[x];
//				m_ppGrassAttr[x] = NULL;
//			}
//		}
//		delete[] m_ppGrassAttr;
//		m_ppGrassAttr = NULL;
//	}

	if(m_pRiver)
	{
		m_pRiver->Release();
		delete m_pRiver;
		m_pRiver = NULL;
	}

	if(m_pPond)
	{
		delete m_pPond;
		m_pPond = NULL;
	}

	if(m_pTileTex)
	{
//		for(x=0;x<m_NumTileTex;x++)
//			m_pTileTex[x].Release();
		delete[] m_pTileTex;
		m_pTileTex = NULL;
	}
	
	if(m_ppColorMapTex)
	{
		for(x=0;x<m_iNumColorMap;x++)
		{
//			for(z=0;z<m_iNumColorMap;z++)
//			{
//				m_ppColorMapTex[x][z].Release();
//			}
			delete[] m_ppColorMapTex[x];
			m_ppColorMapTex[x] = NULL;
		}
		delete[] m_ppColorMapTex;
		m_ppColorMapTex = NULL;
	}

	if(m_ppPatch)
	{
		for(x=0;x<m_iNumPatch;x++)
		{
//			for(z=0;z<m_iNumPatch;z++)
//			{
//				m_ppPatch[x][z].Release();
//			}
			delete[] m_ppPatch[x];
			m_ppPatch[x] = NULL;
		}
		delete[] m_ppPatch;
		m_ppPatch = NULL;
	}

	if(m_pMapData)
	{
		//free(m_pMapData);
		GlobalFree(m_pMapData);
		m_pMapData = NULL;
	}

	if(m_pNormal)
	{
		GlobalFree(m_pNormal);
		m_pNormal = NULL;
	}

	if(m_ppPatchRadius)
	{
		for(x=0;x<m_pat_MapSize;x++)
		{
			delete[] m_ppPatchRadius[x];
			m_ppPatchRadius[x] = NULL;
		}
		delete[] m_ppPatchRadius;
		m_ppPatchRadius = NULL;
	}

	if(m_ppPatchMiddleY)
	{
		for(x=0;x<m_pat_MapSize;x++)
		{
			delete[] m_ppPatchMiddleY[x];
			m_ppPatchMiddleY[x] = NULL;
		}
		delete[] m_ppPatchMiddleY;
		m_ppPatchMiddleY = NULL;
	}

	int z;
	for(x=0;x<3;x++)
	{
		for(z=0;z<3;z++)
		{
			stlMap_N3TexIt itBegin = m_LightMapPatch[x][z].begin();
			stlMap_N3TexIt itEnd = m_LightMapPatch[x][z].end();
			stlMap_N3TexIt it;

			for(it=itBegin; it!=itEnd; it++)
			{
				CN3Texture* pTex = (*it).second;
				if(pTex) delete pTex;
			}
			m_LightMapPatch[x][z].clear();
		}
	}

	CN3BaseFileAccess::Release();
}


//
//	Init...
//
void CN3Terrain::Init()
{
	Release();

	TestAvailableTile();

	m_Material.Init();
	m_ShadeMode = D3DSHADE_GOURAUD;
	m_FillMode = D3DFILL_SOLID;
	//m_FillMode = D3DFILL_WIREFRAME;

	m_pat_CenterPos.x = m_pat_CenterPos.y = -100;
	m_pat_LBPos.x = m_pat_LBPos.y = -100;
	m_pat_PrevLBPos.x = m_pat_PrevLBPos.y = -100;

	SetRectEmpty(&m_pat_BoundRect);
	//m_pat_Center2Side = ((int)CN3Base::s_CameraData.fFP / (PATCH_TILE_SIZE * TILE_SIZE)) + 1;
//	m_pat_Center2Side = 17;		// CN3Base::s_CameraData.fFP = 512 ��� �����Ҷ�...
	m_pat_Center2Side = 33;		// CN3Base::s_CameraData.fFP = 1024 ��� �����Ҷ�...
	
	m_iNumPatch = (m_pat_Center2Side<<1) + 1;
	
	int x;
	m_ppPatch = new CN3TerrainPatch* [m_iNumPatch];
	for(x=0;x<m_iNumPatch;x++)
	{
		m_ppPatch[x] = new CN3TerrainPatch [m_iNumPatch];		
	}
	int z;
	for(x=0;x<m_iNumPatch;x++)
	{
		for(z=0;z<m_iNumPatch;z++)
		{
			m_ppPatch[x][z].Init(this);
		}
	}

	m_pBaseTex.LoadFromFile("Misc\\Terrain_Base.bmp");

	m_iLodLevel = MIN_LOD_LEVEL;
	SetLODLevel(3);
	
	m_pMapData = NULL;
	m_pNormal = NULL;
	m_ti_MapSize = 0;
	m_pat_MapSize = 0;

	m_ti_CenterPos.x = m_ti_CenterPos.y = -100;
	m_ti_PrevCenterPos = m_ti_CenterPos;
	
	ZeroMemory(m_pGrassFileName, MAX_PATH);
	for(int i=0;i<MAX_GRASS;i++) ZeroMemory(m_pGrassTextureName[i], MAX_PATH);
	m_iNumGrass = 0;

	m_NumTileTex = 0;
	m_pTileTex = NULL;
	m_ppColorMapTex = NULL;
	m_iNumColorMap = 0;

	m_pGrassAttr = NULL;
	m_pGrassNum = NULL;

	m_pRiver = new CN3River();
	m_pPond = new CN3Pond();
}


//
//	����ī�尡 Ÿ�ϸ��� �׸� �� �ִ��� ������ �˻�...
//
void CN3Terrain::TestAvailableTile()
{
	m_bAvailableTile = true;	

	if(CN3Base::s_DevCaps.MaxTextureBlendStages < 3 ||
		((CN3Base::s_DevCaps.PrimitiveMiscCaps & D3DPMISCCAPS_BLENDOP)==0) )
	{
#ifdef _N3GAME
		CLogWriter::Write("terrain tile not supported..");
#endif
		m_bAvailableTile = false; 
	}

	return;

	DWORD ColorOP[3], ColorArg1[3], ColorArg2[3];

	CN3Base::s_lpD3DDev->GetTextureStageState( 0, D3DTSS_COLOROP, &ColorOP[0]);
	CN3Base::s_lpD3DDev->GetTextureStageState( 0, D3DTSS_COLORARG1, &ColorArg1[0]);

	CN3Base::s_lpD3DDev->GetTextureStageState( 1, D3DTSS_COLOROP, &ColorOP[1]);
	CN3Base::s_lpD3DDev->GetTextureStageState( 1, D3DTSS_COLORARG1, &ColorArg1[1]);
	CN3Base::s_lpD3DDev->GetTextureStageState( 1, D3DTSS_COLORARG2, &ColorArg2[1]);

	CN3Base::s_lpD3DDev->GetTextureStageState( 2, D3DTSS_COLOROP, &ColorOP[2]);
	CN3Base::s_lpD3DDev->GetTextureStageState( 2, D3DTSS_COLORARG1, &ColorArg1[2]);
	CN3Base::s_lpD3DDev->GetTextureStageState( 2, D3DTSS_COLORARG2, &ColorArg2[2]);

	CN3Base::s_lpD3DDev->SetTextureStageState( 0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
	CN3Base::s_lpD3DDev->SetTextureStageState( 0, D3DTSS_COLORARG1, D3DTA_TEXTURE);

	CN3Base::s_lpD3DDev->SetTextureStageState( 1, D3DTSS_COLOROP, D3DTOP_ADD);
	CN3Base::s_lpD3DDev->SetTextureStageState( 1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
	CN3Base::s_lpD3DDev->SetTextureStageState( 1, D3DTSS_COLORARG2, D3DTA_CURRENT);

	CN3Base::s_lpD3DDev->SetTextureStageState( 2, D3DTSS_COLOROP, D3DTOP_MODULATE);
	CN3Base::s_lpD3DDev->SetTextureStageState( 2, D3DTSS_COLORARG1, D3DTA_CURRENT);
	CN3Base::s_lpD3DDev->SetTextureStageState( 2, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
	
	DWORD dwNumPasses;
	HRESULT hr;
	hr = CN3Base::s_lpD3DDev->ValidateDevice(&dwNumPasses);

	if( hr & D3DERR_TOOMANYOPERATIONS ) { m_bAvailableTile = false; }
	if( hr & D3DERR_UNSUPPORTEDCOLORARG ) { m_bAvailableTile = false; }
	if( hr & D3DERR_UNSUPPORTEDCOLOROPERATION ) { m_bAvailableTile = false; }

	CN3Base::s_lpD3DDev->SetTextureStageState( 0, D3DTSS_COLOROP, ColorOP[0]);
	CN3Base::s_lpD3DDev->SetTextureStageState( 0, D3DTSS_COLORARG1, ColorArg1[0]);

	CN3Base::s_lpD3DDev->SetTextureStageState( 1, D3DTSS_COLOROP, ColorOP[1]);
	CN3Base::s_lpD3DDev->SetTextureStageState( 1, D3DTSS_COLORARG1, ColorArg1[1]);
	CN3Base::s_lpD3DDev->SetTextureStageState( 1, D3DTSS_COLORARG2, ColorArg2[1]);

	CN3Base::s_lpD3DDev->SetTextureStageState( 2, D3DTSS_COLOROP, ColorOP[2]);
	CN3Base::s_lpD3DDev->SetTextureStageState( 2, D3DTSS_COLORARG1, ColorArg1[2]);
	CN3Base::s_lpD3DDev->SetTextureStageState( 2, D3DTSS_COLORARG2, ColorArg2[2]);
}


//
//	Load...
//
bool CN3Terrain::Load(HANDLE hFile)
{
	DWORD dwRWC;
	std::string szFNBackup = m_szFileName; // Init �� �ϰ� ���� ���� �̸��� ��������.... �׷���...

	Init();

	// Two .gtd layouts are in circulation:
	//   classic (v1068/v1298, OpenKO): [iIdk0][nameLen][name][mapSize]...
	//   newer   (v2xxx forks):         [mapSize]...  - the name header was dropped
	// Everything from mapSize on is identical. Test the first dword as a map size
	// and peek at the MAPDATA array that must follow it, so a classic file (whose
	// first dword is not a map size) still takes the old path.
	bool bMapSizeRead = false;
	bool bNewFormat = false;
	if(m_iFileFormatVersion >= N3FORMAT_VER_1264)
	{
		DWORD dwStart = ::SetFilePointer(hFile, 0, NULL, FILE_CURRENT);
		int iFirst = 0;
		ReadFile(hFile, &iFirst, sizeof(int), &dwRWC, NULL);

		// v2xxx .gtd: [nameLen:4][encrypted name][flags:4][mapSize:4]. Try this
		// before treating the first dword as a map size. The name length is a
		// four byte field, not one byte: reading it as one put the whole terrain
		// 4 bytes early, which made the tile table read as garbage.
		// Some zones ship the newer header with an empty name: [0][flags][mapSize].
		// Only the named variant was recognised, so these fell through to the
		// classic path, which took the flags dword for a name length, consumed one
		// byte out of the map size and read the rest four bytes out of phase. That
		// is why karus_start reported a map size of -249606321 and freezone
		// -2078322868, and why neither zone could be entered. Accept the unnamed
		// header only when the decoded size describes a terrain that fits in the
		// file, so a classic file that happens to start with 0 still takes the old
		// path below.
		if(0 == iFirst)
		{
			uint32_t dwFlags = 0, dwRawSize = 0;
			if(ReadFile(hFile, &dwFlags, sizeof(dwFlags), &dwRWC, NULL) && dwRWC == sizeof(dwFlags)
				&& ReadFile(hFile, &dwRawSize, sizeof(dwRawSize), &dwRWC, NULL) && dwRWC == sizeof(dwRawSize))
			{
				int iSize = (int)(dwRawSize ^ ((dwFlags & 1) ? 0x1F4F4D90u : 0u));
				DWORD dwFileSize = ::GetFileSize(hFile, NULL);
				if(iSize >= 33 && iSize <= 8192 && ((iSize - 1) % PATCH_TILE_SIZE) == 0
					&& (INVALID_FILE_SIZE == dwFileSize
						|| (size_t)12 + (size_t)8 * iSize * iSize <= (size_t)dwFileSize))
				{
					m_ti_MapSize = iSize;
					bMapSizeRead = true;
					bNewFormat = true;
#ifdef _N3GAME
					CLogWriter::Write("CN3Terrain::Load: '%s' unnamed header, flags 0x%X, map size %d",
						szFNBackup.c_str(), dwFlags, m_ti_MapSize);
#endif
				}
			}
			if(!bMapSizeRead) ::SetFilePointer(hFile, (LONG)dwStart, NULL, FILE_BEGIN);
		}

		if(!bMapSizeRead && iFirst >= 1 && iFirst <= 256)
		{
			std::vector<char> encName(iFirst);
			if(ReadFile(hFile, &encName[0], iFirst, &dwRWC, NULL) && dwRWC == (DWORD)iFirst)
			{
				std::string strName;
				if(DecodeEncryptedName(&encName[0], iFirst, strName))
				{
					// The newer header is [nameLen][name][flags:4][mapSize:4]. Reading the flags as
					// one byte shifted mapSize by three and the rest of the file was parsed from
					// the wrong offset, so the tile table read as zero entries.
					uint32_t dwFlags = 0, dwRawSize = 0;
					if(ReadFile(hFile, &dwFlags, sizeof(dwFlags), &dwRWC, NULL) && dwRWC == sizeof(dwFlags)
						&& ReadFile(hFile, &dwRawSize, sizeof(dwRawSize), &dwRWC, NULL) && dwRWC == sizeof(dwRawSize))
					{
						m_szName = strName;
						m_ti_MapSize = (int)(dwRawSize ^ ((dwFlags & 1) ? 0x1F4F4D90u : 0u));
						bMapSizeRead = true;
						bNewFormat = true;
#ifdef _N3GAME
						CLogWriter::Write("CN3Terrain::Load: '%s' new header, name '%s', flags 0x%X, map size %d", szFNBackup.c_str(), m_szName.c_str(), dwFlags, m_ti_MapSize);
#endif
					}
				}
			}
		}

		if(!bMapSizeRead)
		{
		bool bMapSizeFirst = false;
		if(iFirst >= 33 && iFirst <= 8192 && ((iFirst - 1) % 4) == 0)
		{
			const int PEEK_COUNT = 64;
			unsigned char buf[PEEK_COUNT * sizeof(MAPDATA)];
			DWORD dwRead = 0;
			if(ReadFile(hFile, buf, sizeof(buf), &dwRead, NULL) && dwRead == sizeof(buf))
			{
				int iGood = 0;
				for(int i = 0; i < PEEK_COUNT; i++)
				{
					MAPDATA md;
					memcpy(&md, buf + i * sizeof(MAPDATA), sizeof(MAPDATA));
					if(md.bIsTileFull && md.fHeight > -2000.0f && md.fHeight < 20000.0f) iGood++;
				}
				if(iGood >= PEEK_COUNT - 8) bMapSizeFirst = true;
			}
		}
		::SetFilePointer(hFile, (LONG)dwStart, NULL, FILE_BEGIN);

		if(bMapSizeFirst)
		{
			ReadFile(hFile, &(m_ti_MapSize), sizeof(int), &dwRWC, NULL);
			bMapSizeRead = true;
#ifdef _N3GAME
			CLogWriter::Write("CN3Terrain::Load: '%s' has no name header, map size %d", szFNBackup.c_str(), m_ti_MapSize);
#endif
		}
		else
		{
			int iIdk0 = 0;
			ReadFile(hFile, &iIdk0, sizeof(int), &dwRWC, NULL);

			int iNL = 0;
			ReadFile(hFile, &iNL, sizeof(int), &dwRWC, NULL);
			// This length comes straight out of the file. A terrain written with a
			// different layout yields a garbage value, and sizing a vector from it
			// threw std::length_error/bad_alloc, which terminates the process.
			if(iNL > 0 && iNL <= 256) {
				std::vector<char> buffer(iNL+1, NULL);
				ReadFile(hFile, &buffer[0], iNL, &dwRWC, NULL);
				m_szName = &buffer[0];
			}
#ifdef _N3GAME
			else if(iNL != 0) {
				CLogWriter::Write("CN3Terrain::Load: implausible name length %d in '%s'", iNL, szFNBackup.c_str());
			}
#endif
		}
		}
	}
	m_szFileName = szFNBackup;

	CUILoading* pUILoading = NULL;
#ifdef _N3GAME
	pUILoading = CGameProcedure::s_pUILoading; // �ε���..
#endif
	if(pUILoading) pUILoading->Render("Allocating Terrain...", 0);

	if(!bMapSizeRead)
		ReadFile(hFile, &(m_ti_MapSize), sizeof(int), &dwRWC, NULL);
#ifdef _N3GAME
	CLogWriter::Write("CN3Terrain::Load: '%s' map size %d", szFNBackup.c_str(), m_ti_MapSize);
#endif
	// A size from a mismatched layout overflows the allocation below and leaves
	// the following ReadFile without a buffer, which ends the process.
	if(m_ti_MapSize < 1 || m_ti_MapSize > 8192)
	{
#ifdef _N3GAME
		CLogWriter::Write("CN3Terrain::Load: refusing implausible map size %d in '%s'", m_ti_MapSize, szFNBackup.c_str());
#endif
		// Leave the object in a state the render/tick path can inspect safely:
		// CheckRenderablePatch() bounds-checks against m_pat_MapSize, which is
		// still 0 here, so the patch arrays are never dereferenced.
		this->Release();
		m_ti_MapSize = 0;
		m_pat_MapSize = 0;
		return false;
	}
	m_pat_MapSize = (m_ti_MapSize-1) / PATCH_TILE_SIZE;

	int x, z;

	//m_pMapData = (LPMAPDATA)malloc(sizeof(MAPDATA)*m_ti_MapSize*m_ti_MapSize);
	m_pMapData = (LPMAPDATA)GlobalAlloc(GMEM_FIXED, sizeof(MAPDATA)*m_ti_MapSize*m_ti_MapSize);
#ifdef _N3GAME
	if(m_pMapData==NULL) CLogWriter::Write("Terrain Error : MapData Memory Allocation Failed..-.-");
#endif
	__ASSERT(m_pMapData, "MapData Memory Allocation Failed..-.-");
	if(m_pMapData == NULL)
	{
		this->Release();
		m_ti_MapSize = 0;
		m_pat_MapSize = 0;
		return false;
	}
	ReadFile(hFile, m_pMapData, sizeof(MAPDATA)*m_ti_MapSize*m_ti_MapSize, &dwRWC, NULL);

	m_pNormal = (__Vector3*)GlobalAlloc(GMEM_FIXED, sizeof(__Vector3)*m_ti_MapSize*m_ti_MapSize);
#ifdef _N3GAME
	if(m_pNormal==NULL) CLogWriter::Write("Terrain Error : Normal Vector Memory Allocation Failed..-.-");
#endif
	__ASSERT(m_pNormal, "Normal Vector Memory Allocation Failed..-.-");
	if(m_pNormal == NULL)
	{
		this->Release();
		m_ti_MapSize = 0;
		m_pat_MapSize = 0;
		return false;
	}
	SetNormals();

	if(pUILoading) pUILoading->Render("", 100);

	//patch middleY & radius...

	m_ppPatchRadius = new float* [m_pat_MapSize];
	m_ppPatchMiddleY = new float* [m_pat_MapSize];
	for(x=0;x<m_pat_MapSize;x++)
	{
		m_ppPatchMiddleY[x] = new float [m_pat_MapSize];
		m_ppPatchRadius[x] = new float [m_pat_MapSize];
	}

	if(pUILoading) pUILoading->Render("Loading Terrain Patch Data...", 0);

	char szLoadingBuff[128];
	for(x=0; x<m_pat_MapSize; x++)
	{
		for(z=0; z<m_pat_MapSize; z++)
		{
			ReadFile(hFile, &(m_ppPatchMiddleY[x][z]), sizeof(float), &dwRWC, NULL);
			ReadFile(hFile, &(m_ppPatchRadius[x][z]), sizeof(float), &dwRWC, NULL);

		}

		int iLoading = (x+1) * 100 / m_pat_MapSize;
		sprintf(szLoadingBuff, "Loading Terrain Patch Data... %d %%", iLoading);

		if(pUILoading) pUILoading->Render(szLoadingBuff, iLoading);
	}

	// The patch block above cannot be trusted as a bounding volume: the
	// v2xxx files store values from -30 to +60 here and
	// CN3Camera::IsOutOfFrustum treats a negative radius as "cull sooner",
	// which cut patches out of the view and left blank strips of ground at
	// the screen edges. Derive the centre and radius from the heightfield
	// instead: a patch is 32 world units square, so its bounding sphere is
	// at least 22.6 across no matter what the file says.
	for(x=0; x<m_pat_MapSize; x++)
	{
		for(z=0; z<m_pat_MapSize; z++)
		{
			float fMin = 1.0e30f, fMax = -1.0e30f;
			int iCount = 0;
			for(int tz=0; tz<PATCH_TILE_SIZE; tz++)
			{
				for(int tx=0; tx<PATCH_TILE_SIZE; tx++)
				{
					int mx = x * PATCH_TILE_SIZE + tx;
					int mz = z * PATCH_TILE_SIZE + tz;
					if(mx >= m_ti_MapSize || mz >= m_ti_MapSize) continue;
					float fH = m_pMapData[mx * m_ti_MapSize + mz].fHeight;
					if(fH < fMin) fMin = fH;
					if(fH > fMax) fMax = fH;
					iCount++;
				}
			}
			if(0 == iCount) continue;
			float fHalf = (PATCH_TILE_SIZE * TILE_SIZE) / 2.0f;
			float fHalfY = (fMax - fMin) / 2.0f;
			m_ppPatchMiddleY[x][z] = (fMin + fMax) / 2.0f;
			m_ppPatchRadius[x][z] = sqrtf(fHalf * fHalf * 2.0f + fHalfY * fHalfY) + 1.0f;
		}
	}

//	m_ppGrassAttr = new uint8_t* [m_ti_MapSize];
//	for(x=0; x<m_ti_MapSize; x++)
//	{
//		m_ppGrassAttr[x] = new uint8_t[m_ti_MapSize];
//		ReadFile(hFile, m_ppGrassAttr[x], sizeof(uint8_t)*m_ti_MapSize, &dwRWC, NULL);
//
//		if(!(x%256))
//		{
//			pUILoading->SetValue(20 + 7 * x / m_ti_MapSize); 
//			pUILoading->Render();
//		}
//
//	}
	
	//m_pGrassAttr = (uint8_t*)malloc(sizeof(uint8_t)*m_ti_MapSize*m_ti_MapSize);
	m_pGrassAttr = (uint8_t*)GlobalAlloc(GMEM_FIXED, sizeof(uint8_t)*m_ti_MapSize*m_ti_MapSize);
#ifdef _N3GAME
	if(m_pGrassAttr==NULL) CLogWriter::Write("Terrain Error : GrassAttr Data Memory Allocation Failed..-.-");
#endif
	__ASSERT(m_pGrassAttr, "GrassAttr Data Memory Allocation Failed..-.-");
	if(m_pGrassAttr == NULL)
	{
		this->Release();
		m_ti_MapSize = 0;
		m_pat_MapSize = 0;
		return false;
	}
	ReadFile(hFile, m_pGrassAttr, sizeof(uint8_t)*m_ti_MapSize*m_ti_MapSize, &dwRWC, NULL);

	//^^vǮ���� ���� �ֱ�...(������ �־��..)
		m_pGrassNum = (uint8_t*)GlobalAlloc(GMEM_FIXED, sizeof(uint8_t)*m_ti_MapSize*m_ti_MapSize);
#ifdef _N3GAME
	if(m_pGrassNum==NULL) CLogWriter::Write("Terrain Error : GrassNum Data Memory Allocation Failed..-.-");
#endif
	__ASSERT(m_pGrassNum, "GrassNum Data Memory Allocation Failed..-.-");
	//ReadFile(hFile, m_pGrassNum, sizeof(uint8_t)*m_ti_MapSize*m_ti_MapSize, &dwRWC, NULL);
	if(m_pGrassNum == NULL)
	{
		this->Release();
		m_ti_MapSize = 0;
		m_pat_MapSize = 0;
		return false;
	}
	memset(m_pGrassNum, 5, sizeof(uint8_t)*m_ti_MapSize*m_ti_MapSize);
	
	//load colormap....
	if(bNewFormat)
	{
		// The newer layout keeps a reserved block between the grass attribute
		// grid and the grass file name: four bytes per patch. It was hard-coded
		// as 4096, which is right for a 32 patch map (moradon, battlezone) but a
		// quarter of the real size for a 64 patch one (karus_start, 16384), so
		// that zone's grass name and tile table were read from 12288 bytes early
		// and its ground came out with no tile textures at all.
		::SetFilePointer(hFile, (LONG)(m_pat_MapSize * m_pat_MapSize * 4), NULL, FILE_CURRENT);
	}
	ZeroMemory(m_pGrassFileName, MAX_PATH);
	ReadFile(hFile, m_pGrassFileName, MAX_PATH, &dwRWC, NULL);
	LoadGrassInfo();

	LoadTileInfo(hFile, bNewFormat);

	if(bNewFormat)
	{
		// Newer .gtd files carry a reworked trailing section (embedded
		// lightmap/river records) that this client does not decode. The
		// heightfield, patches, grass and tile bindings above are the
		// terrain itself; the separate .tlt supplies the lighting.
#ifdef _N3GAME
		CLogWriter::Write("CN3Terrain::Load: '%s' newer trailing data skipped", szFNBackup.c_str());
#endif
		if(pUILoading) pUILoading->Render("", 100);
		return true;
	}

	//load lightmap..
	if(pUILoading) pUILoading->Render("Loading Lightmap Data...", 0);
	
	int NumLightMap = 0;
	ReadFile(hFile, &NumLightMap, sizeof(int), &dwRWC, NULL);
	if(NumLightMap < 0 || NumLightMap > 4096)
	{
		CLogWriter::Write("CN3Terrain::Load: implausible lightmap count %d in '%s'", NumLightMap, szFNBackup.c_str());
		this->Release();
		m_ti_MapSize = 0;
		m_pat_MapSize = 0;
		return false;
	}
	
	int16_t sx,sz;
	CN3Texture* pTmpTex = new CN3Texture;
	for(int i=0;i<NumLightMap;i++)
	{
		ReadFile(hFile, &sx, sizeof(int16_t), &dwRWC, NULL);
		ReadFile(hFile, &sz, sizeof(int16_t), &dwRWC, NULL);
		pTmpTex->Load(hFile);

		//loading bar...
		int iLoading = (i+1) * 100 / NumLightMap;
		sprintf(szLoadingBuff, "Loading Lightmap Data... %d %%", iLoading);
		if (pUILoading) pUILoading->Render(szLoadingBuff, iLoading);
	}
	delete pTmpTex;

	if(pUILoading) pUILoading->Render("Loading River Data...", 0);
	// A river section that does not parse leaves the file pointer in an
	// unknown place, so treat it as a broken terrain instead of reading the
	// pond data from the wrong offset.
	if(!m_pRiver->Load(hFile))
	{
		CLogWriter::Write("CN3Terrain::Load: river data is malformed in '%s'", szFNBackup.c_str());
		this->Release();
		m_ti_MapSize = 0;
		m_pat_MapSize = 0;
		return false;
	}
	m_pPond->Load(hFile); 

	if(pUILoading) pUILoading->Render("", 100);
	return true;
}


//
//
//
void CN3Terrain::SetNormals()
{
	return;
/*
	int x,z;
	__Vector3 vNormalTmp(0.0f, 0.0f, 0.0f);
	__Vector3 V1, V2;
	for(x=0;x<m_ti_MapSize;x++)
	{
		for(z=0;z<m_ti_MapSize;z++)
		{
			if( x==0 || z==0 || x==(m_ti_MapSize-1) || z==(m_ti_MapSize-1) )
			{
				m_pNormal[z + x*m_ti_MapSize].Set(0.0f, 1.0f, 0.0f);
			}
			else
			{
				int c = x*m_ti_MapSize + z;
				if ((x+z)%2==1)
				{
					int u,v;
					for(int i=0;i<4;i++)
					{
						if(i==0) { u = x*m_ti_MapSize + (z+1); v = (x+1)*m_ti_MapSize + z; }
						else if(i==1) { u = (x+1)*m_ti_MapSize + z; v = x*m_ti_MapSize + (z-1); }
						else if(i==2) { u = x*m_ti_MapSize + (z-1); v = (x-1)*m_ti_MapSize + z; }
						else if(i==3) { u = (x-1)*m_ti_MapSize + z; v = x*m_ti_MapSize + (z+1); }						
					}

					V1.Set(0.0f, m_pMapData[u].fHeight - m_pMapData[c].fHeight, 4.0f);
					V2.Set(4.0f, m_pMapData[v].fHeight - m_pMapData[c].fHeight, 0.0f);
					vNormalTmp.Cross(V1, V2);
					vNormalTmp.Normalize();



				}
			}
		}
	}
*/
}


//
//
//
uint16_t CN3Terrain::GetGrassAttr(int x, int z)
{
	uint16_t Attr;
	if(x<0 || x>=m_ti_MapSize || z<0 || z>=m_ti_MapSize) return 0;
	if(m_pGrassAttr && m_pGrassNum)
	{
		Attr = (((uint16_t)m_pGrassAttr[x*m_ti_MapSize + z])<<8) + m_pGrassNum[x*m_ti_MapSize + z];
		return Attr;
	}
	return 0;
}


//
//
//
MAPDATA	CN3Terrain::GetMapData(int x, int z)
{
	MAPDATA MapData;
	if(x<0 || x>=m_ti_MapSize || z<0 || z>=m_ti_MapSize) return MapData;
	MapData = m_pMapData[(x*m_ti_MapSize) + z];

	return MapData;
}


//
//
//
void CN3Terrain::LoadGrassInfo()
{
	CUILoading* pUILoading = NULL;
#ifdef _N3GAME
	pUILoading = CGameProcedure::s_pUILoading; // �ε���..
#endif
	if(pUILoading) pUILoading->Render("Loading Terrain Grass Data...", 0);

	m_iNumGrass = 0;
	if(strcmp(m_pGrassFileName,"")==0)
	{
		ZeroMemory(m_pGrassAttr, sizeof(uint8_t)*m_ti_MapSize*m_ti_MapSize);
		return;
	}

	char szDrive[_MAX_DRIVE];
	char szDir[_MAX_DIR];
	char szGrassDir[_MAX_DIR];
	char szModuleFilePath[_MAX_PATH];
	GetModuleFileName(NULL, szModuleFilePath, _MAX_PATH);	
	_splitpath(szModuleFilePath, szDrive, szDir, NULL, NULL);
	char szDir2[MAX_PATH];
	sprintf(szDir2,"misc\\grass");
	sprintf(szGrassDir, "%s%s", "", szDir2); //sprintf(szGrassDir, "%s%s", szDir, szDir2);

	char szFullPath[MAX_PATH];
	sprintf(szFullPath, ".\\%s\\%s.%s", szGrassDir, "elmorad_start"/*m_pGrassFileName*/, "grs"); //_makepath(szFullPath, szDrive, szGrassDir, m_pGrassFileName, "grs");

	DWORD dwRWC;
	HANDLE hFile = CreateFile(szFullPath, GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	
	char Buff[80];
	if(!ReadFile(hFile, Buff, 80, &dwRWC, NULL)) { CloseHandle(hFile); return; }
	if(strcmp(Buff, "GrassInfoFile")!=0) { CloseHandle(hFile); return; }

	if(!ReadFile(hFile, &m_iNumGrass, sizeof(int), &dwRWC, NULL)) { CloseHandle(hFile); return; }
	if(m_iNumGrass < 0 || m_iNumGrass > 1024) { CloseHandle(hFile); return; }

	int id;
	char FileName[MAX_PATH];
	char szLoadingBuff[128];
	for(int i=0;i<m_iNumGrass;i++)
	{
		if(!ReadFile(hFile, &id, sizeof(int), &dwRWC, NULL)) { CloseHandle(hFile); return; }
		if(!ReadFile(hFile, FileName, MAX_PATH, &dwRWC, NULL)) { CloseHandle(hFile); return; }

		char szDxtFullPath[_MAX_PATH];
		snprintf(szDxtFullPath, sizeof(szDxtFullPath), ".\\%s\\%s", szGrassDir, FileName); //_makepath(szDxtFullPath, szDrive, szGrassDir, FileName, NULL);

		// Log2(256) is 8, one past the 8 grass slots; a bad id must not write there.
		int iGrassSlot = Log2(id);
		if(iGrassSlot < 0 || iGrassSlot >= MAX_GRASS) continue;
		strncpy(m_pGrassTextureName[iGrassSlot], szDxtFullPath, MAX_PATH - 1);
		m_pGrassTextureName[iGrassSlot][MAX_PATH - 1] = 0;

		//loading bar...
		int iLoading = (i+1) * 100 / m_iNumGrass;
		sprintf(szLoadingBuff, "Loading Terrain Grass Data... %d %%", iLoading);
		if(pUILoading) pUILoading->Render(szLoadingBuff, iLoading);
	}
	CloseHandle(hFile);
}


//
//
//
void CN3Terrain::LoadTileInfo(HANDLE hFile, bool bXorSourceCount)
{
	CUILoading* pUILoading = NULL;
#ifdef _N3GAME
	pUILoading = CGameProcedure::s_pUILoading; // �ε���..
#endif
	if(pUILoading) pUILoading->Render("Loading Terrain Tile Data...", 0);

	DWORD dwRWC;
	ReadFile(hFile, &m_NumTileTex, sizeof(uint32_t), &dwRWC, NULL);
	if(m_NumTileTex==0)
	{
		CLogWriter::Write("CN3Terrain::LoadTileInfo: 'moradon' gtd has no tile texture table", m_NumTileTex);
		return;
	}
	if(m_NumTileTex > 4096)
	{
		CLogWriter::Write("CN3Terrain::LoadTileInfo: implausible tile texture count %u in '%s'",
			m_NumTileTex, m_szFileName.c_str());
		return;
	}

	m_pTileTex = new CN3Texture [m_NumTileTex];

	// NOTE: kinda a temp thing...
	for(uint32_t i=0; i<m_NumTileTex; ++i) {
		m_pTileTex[i].m_iFileFormatVersion = m_iFileFormatVersion;
	}

	int NumTileTexSrc;
	ReadFile(hFile, &NumTileTexSrc, sizeof(int), &dwRWC, NULL);
	// Newer .gtd files obfuscate the tile source count when bit 0 of
	// the header flags is set.
	if(bXorSourceCount) NumTileTexSrc = (int)((uint32_t)NumTileTexSrc ^ 0x1F4F4D90u);
	if(NumTileTexSrc==0) return;
	if(NumTileTexSrc < 0 || NumTileTexSrc > 4096)
	{
		CLogWriter::Write("CN3Terrain::LoadTileInfo: implausible tile texture source count %d", NumTileTexSrc);
		return;
	}

	char** SrcName = new char* [NumTileTexSrc];
	for(int i=0;i<NumTileTexSrc;i++)
	{
		SrcName[i] = new char [MAX_PATH];
		ReadFile(hFile, SrcName[i], MAX_PATH, &dwRWC, NULL);
	}

	int16_t SrcIdx, TileIdx;
	HANDLE hTTGFile;
	char szLoadingBuff[128];
	// Every tile texture re-opens its .gtt and skips to its entry, so on a slow
	// or cloud-backed folder one entry can hold this loop for a long time. Time
	// each step so the log names the file and the step responsible.
	CLogWriter::Write("CN3Terrain::LoadTileInfo: %u tile textures from %u sources", m_NumTileTex, NumTileTexSrc);
	DWORD dwTileStart = ::GetTickCount();
	DWORD dwSlowest = 0;
	uint32_t iSlowest = 0;
	uint32_t iSkippedV7 = 0;
	for(uint32_t i=0;i<m_NumTileTex;i++)
	{
		ReadFile(hFile, &SrcIdx, sizeof(int16_t), &dwRWC, NULL);
		ReadFile(hFile, &TileIdx, sizeof(int16_t), &dwRWC, NULL);

		if(SrcIdx < 0 || SrcIdx >= NumTileTexSrc)
		{
			CLogWriter::Write("CN3Terrain::LoadTileInfo: tile texture source index %d out of range", SrcIdx);
			break;
		}

		// SrcName[] is relative to the client folder; do not depend on the
		// working directory, which other loaders move around.
		char szSrcName[MAX_PATH + 1] = { 0 };
		strncpy(szSrcName, SrcName[SrcIdx], MAX_PATH);
		std::string szTTGPath = CN3Base::PathGet() + szSrcName;

		DWORD dwOpenStart = ::GetTickCount();
		hTTGFile = CreateFile(szTTGPath.c_str(), GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
		DWORD dwOpenMs = ::GetTickCount() - dwOpenStart;
		if(INVALID_HANDLE_VALUE == hTTGFile)
		{
			CLogWriter::Write("CN3Terrain::LoadTileInfo: cannot open '%s' for tile texture %u", szTTGPath.c_str(), i);
			continue;
		}

		DWORD dwSkipStart = ::GetTickCount();
		for(int j=0;j<TileIdx;j++)
		{
			m_pTileTex[i].SkipFileHandle(hTTGFile);
		}
		DWORD dwSkipMs = ::GetTickCount() - dwSkipStart;

		// NTF version 7 DXT payloads are ciphertext: every v7 DXT file sampled
		// sits at full byte entropy with no flat blocks, so the bytes are not
		// DXT blocks at all. Binding one paints noise over the ground, so leave
		// the tile empty here - the patch then draws its colormap instead. This
		// is the only place v7 is skipped; object and UI textures still load it.
		int iNTFVer = -1;
		{
			LONG lEntryPos = ::SetFilePointer(hTTGFile, 0, NULL, FILE_CURRENT);
			int iNameLen = 0;
			DWORD dwPeek = 0;
			if(::ReadFile(hTTGFile, &iNameLen, 4, &dwPeek, NULL) && 4 == dwPeek
				&& iNameLen >= 0 && iNameLen <= 256)
			{
				::SetFilePointer(hTTGFile, iNameLen, NULL, FILE_CURRENT);
				char szNTF[20] = { 0 };
				if(::ReadFile(hTTGFile, szNTF, 20, &dwPeek, NULL) && 20 == dwPeek
					&& 'N' == szNTF[0] && 'T' == szNTF[1] && 'F' == szNTF[2])
					iNTFVer = (int)(unsigned char)szNTF[3];
			}
			::SetFilePointer(hTTGFile, lEntryPos, NULL, FILE_BEGIN);
		}

		if(7 == iNTFVer)
		{
			iSkippedV7++;
			static int s_iSkippedV7 = 0;
			if(s_iSkippedV7 < 3)
			{
				s_iSkippedV7++;
				CLogWriter::Write("CN3Terrain::LoadTileInfo: '%s' entry %d is NTF v7 (ciphertext) - tile left untextured, colormap used", szSrcName, (int)TileIdx);
			}
			CloseHandle(hTTGFile);
			continue;
		}

		DWORD dwLoadStart = ::GetTickCount();
		m_pTileTex[i].m_iLOD = s_Options.iTexLOD_Terrain;
		m_pTileTex[i].Load(hTTGFile);
		DWORD dwLoadMs = ::GetTickCount() - dwLoadStart;
		CloseHandle(hTTGFile);

		if(dwLoadMs > dwSlowest) { dwSlowest = dwLoadMs; iSlowest = i; }
		CLogWriter::Write("CN3Terrain::LoadTileInfo: tile %u/%u '%s' entry %d open %u ms skip %u ms load %u ms",
			(unsigned)(i + 1), m_NumTileTex, szSrcName, (int)TileIdx, dwOpenMs, dwSkipMs, dwLoadMs);

		// Presenting costs a full vsync (D3DPRESENT_INTERVAL_DEFAULT), so draw
		// every few tiles: the numbers above stay clean and the window still
		// answers Windows often enough not to be called unresponsive.
		if(pUILoading && (0 == (i % 8) || (i + 1) == m_NumTileTex))
		{
			int iLoading = (i+1) * 100 / m_NumTileTex;
			sprintf(szLoadingBuff, "Loading Terrain Tile Data... %d %%", iLoading);
			pUILoading->Render(szLoadingBuff, iLoading);
		}
	}
	CLogWriter::Write("CN3Terrain::LoadTileInfo: %u textures in %u ms, slowest tile %u at %u ms",
		m_NumTileTex, ::GetTickCount() - dwTileStart, (unsigned)(iSlowest + 1), dwSlowest);

	// The ground fix is otherwise invisible to the log: a skipped tile is not an
	// error, it just makes that patch draw its colormap. Count both so a login
	// proves the fallback ran without anyone having to judge colour by eye.
	uint32_t iNoTex = 0;
	for(uint32_t i = 0; i < m_NumTileTex; i++)
	{
		if(NULL == m_pTileTex[i].Get()) iNoTex++;
	}
	CLogWriter::Write("CN3Terrain::LoadTileInfo: %u tile textures, %u skipped as NTF v7 (ciphertext), %u without a texture - those patches draw their colormap",
		m_NumTileTex, iSkippedV7, iNoTex);

	for(int i=0;i<NumTileTexSrc;i++)
	{
		delete[] SrcName[i];
		SrcName[i] = NULL;
	}

	delete[] SrcName;
}


//
//	lod level ����..
//	default�� 3...
//	min = 0, max = 10..
//
bool CN3Terrain::SetLODLevel(int level)
{
	if(level == m_iLodLevel) return false;
	m_iLodLevel = level;

	if(m_iLodLevel<2) m_iLodLevel = 2; 

	int x,z;
	int dist;
	for(x=0;x<m_iNumPatch;x++)
	{
		for(z=0;z<m_iNumPatch;z++)
		{
			dist = m_iDistanceTable[T_Abs(m_pat_Center2Side-x)][T_Abs(m_pat_Center2Side-z)];
			if(dist <= m_iLodLevel) m_ppPatch[x][z].SetLevel(1);
			else if(dist <= m_iLodLevel+3) m_ppPatch[x][z].SetLevel(2);
			else m_ppPatch[x][z].SetLevel(3);
		}
	}

	SetBlunt();

	return true;
}


//
//	SetBlunt...
//	�� ��ġ�� �׸���� ���ϱ�..������� ����� �Ұ�����..
//
void CN3Terrain::SetBlunt()
{
	for(int x=0;x<m_iNumPatch;x++)
	{
		for(int z=0;z<m_iNumPatch;z++)
		{
			m_ppPatch[x][z].m_IsBlunt[0] = true;
			m_ppPatch[x][z].m_IsBlunt[1] = true;
			m_ppPatch[x][z].m_IsBlunt[2] = true;
			m_ppPatch[x][z].m_IsBlunt[3] = true;
			if(m_ppPatch[x][z].GetLevel()==1)
			{
				m_ppPatch[x][z].m_IsBlunt[0] = false;
				m_ppPatch[x][z].m_IsBlunt[1] = false;
				m_ppPatch[x][z].m_IsBlunt[2] = false;
				m_ppPatch[x][z].m_IsBlunt[3] = false;
				continue;
			}

			if(m_ppPatch[x][z].GetLevel()==2)
			{
				if(x>0)
				{
					if( m_ppPatch[x][z].GetLevel() > m_ppPatch[x-1][z].GetLevel()) m_ppPatch[x][z].m_IsBlunt[0] = false;
				}
				if((z+1)<m_iNumPatch)
				{
					if( m_ppPatch[x][z].GetLevel() > m_ppPatch[x][z+1].GetLevel()) m_ppPatch[x][z].m_IsBlunt[1] = false;
				}
				if((x+1)<m_iNumPatch)
				{
					if( m_ppPatch[x][z].GetLevel() > m_ppPatch[x+1][z].GetLevel()) m_ppPatch[x][z].m_IsBlunt[2] = false;
				}
				if(z>0)
				{
					if( m_ppPatch[x][z].GetLevel() > m_ppPatch[x][z-1].GetLevel()) m_ppPatch[x][z].m_IsBlunt[3] = false;
				}
				continue;
			}

			if(x>0)
			{
				if( m_ppPatch[x][z].GetLevel() >= m_ppPatch[x-1][z].GetLevel()) m_ppPatch[x][z].m_IsBlunt[0] = false;
			}
			if((z+1)<m_iNumPatch)
			{
				if( m_ppPatch[x][z].GetLevel() >= m_ppPatch[x][z+1].GetLevel()) m_ppPatch[x][z].m_IsBlunt[1] = false;
			}
			if((x+1)<m_iNumPatch)
			{
				if( m_ppPatch[x][z].GetLevel() >= m_ppPatch[x+1][z].GetLevel()) m_ppPatch[x][z].m_IsBlunt[2] = false;
			}
			if(z>0)
			{
				if( m_ppPatch[x][z].GetLevel() >= m_ppPatch[x][z-1].GetLevel()) m_ppPatch[x][z].m_IsBlunt[3] = false;
			}
		}
	}
}


//
//	Tick..
//
void CN3Terrain::Tick()
{
	// A failed or empty load leaves no patch grid; nothing to update.
	if(m_pat_MapSize <= 0 || m_ppPatch == NULL) return;

	int iLOD = 0; // LOD ���� ���.. ���߿� ������ �ٲپ�� �Ѵ�.
	iLOD = (int)(3.0f * s_CameraData.fFP / 512.0f);
	bool ChangeLOD = this->SetLODLevel(iLOD);

	m_pat_PrevLBPos = m_pat_LBPos;
	m_ti_PrevCenterPos = m_ti_CenterPos;

	bool bMovePatch = CheckMovePatch();
	if(bMovePatch || ChangeLOD)
	{
		DispositionPatch();
	}

	bool bChangeBound = CheckBound();

	int x,z;
	if( (bMovePatch) || (bChangeBound) || ChangeLOD)
	{
		for(x=m_pat_BoundRect.left; x<=m_pat_BoundRect.right; x++)
		{
			for(z=m_pat_BoundRect.top; z<=m_pat_BoundRect.bottom; z++)
			{
				if(x<0 || z<0) continue;
				m_ppPatch[x][z].Tick();
			}
		}		
	}
	if(m_pRiver) m_pRiver->Tick();
	if(m_pPond) m_pPond->Tick();
}


//
//	CheckMovePatch
//	��ġ������ �̵��� �̷�� ������...
//
bool CN3Terrain::CheckMovePatch()
{
	m_ti_CenterPos.x = Real2Tile(CN3Base::s_CameraData.vEye.x);
	m_ti_CenterPos.y = Real2Tile(CN3Base::s_CameraData.vEye.z);
	
	m_pat_LBPos.x = Tile2Patch(m_ti_CenterPos.x) - m_pat_Center2Side;
	m_pat_LBPos.y = Tile2Patch(m_ti_CenterPos.y) - m_pat_Center2Side;

	if(m_pat_PrevLBPos.x == m_pat_LBPos.x &&
		m_pat_PrevLBPos.y == m_pat_LBPos.y) return false;

	return true;
}


//
//	DispositionPatch
//
void CN3Terrain::DispositionPatch()
{
	int x,z;
	int px,pz;
	int cx,cz;
	for(x=0; x<m_iNumPatch; x++)
	{
		for(z=0; z<m_iNumPatch; z++)
		{
			px = m_pat_LBPos.x+x;
			pz = m_pat_LBPos.y+z;

			if(px<0 || pz<0 || px >= m_pat_MapSize || pz >= m_pat_MapSize) continue;

			m_ppPatch[x][z].m_ti_LBPoint.x = px * PATCH_TILE_SIZE;
			m_ppPatch[x][z].m_ti_LBPoint.y = pz * PATCH_TILE_SIZE;

			cx = px*PATCH_PIXEL_SIZE/COLORMAPTEX_SIZE;
			cz = pz*PATCH_PIXEL_SIZE/COLORMAPTEX_SIZE;
			if(cx < 0 || cz < 0 || cx >= m_iNumColorMap || cz >= m_iNumColorMap) m_ppPatch[x][z].m_pRefColorTex = NULL;
			else m_ppPatch[x][z].m_pRefColorTex = &(m_ppColorMapTex[cx][cz]);
		}
	}

	//lightmap�о ��ġ�ϰ�...
	//�ִ��� �����...
	POINT PrevCenter = m_pat_CenterPos;
	m_pat_CenterPos.x = m_pat_LBPos.x + ( m_iNumPatch / 2 );
	m_pat_CenterPos.y = m_pat_LBPos.y + ( m_iNumPatch / 2 );
	
	if(PrevCenter.x==m_pat_CenterPos.x)
	{
		if(PrevCenter.y==m_pat_CenterPos.y) SetLightMap(DIR_CM);
		else if(PrevCenter.y==(m_pat_CenterPos.y+1)) SetLightMap(DIR_CB);
		else if(PrevCenter.y==(m_pat_CenterPos.y-1)) SetLightMap(DIR_CT);
		else SetLightMap(DIR_WARP);
	}
	else if(PrevCenter.x==(m_pat_CenterPos.x-1))
	{
		if(PrevCenter.y==m_pat_CenterPos.y) SetLightMap(DIR_RM);
		else if(PrevCenter.y==(m_pat_CenterPos.y+1)) SetLightMap(DIR_RB);
		else if(PrevCenter.y==(m_pat_CenterPos.y-1)) SetLightMap(DIR_RT);
		else SetLightMap(DIR_WARP);
	}
	else if(PrevCenter.x==(m_pat_CenterPos.x+1))
	{
		if(PrevCenter.y==m_pat_CenterPos.y) SetLightMap(DIR_LM);
		else if(PrevCenter.y==(m_pat_CenterPos.y+1)) SetLightMap(DIR_LB);
		else if(PrevCenter.y==(m_pat_CenterPos.y-1)) SetLightMap(DIR_LT);
		else SetLightMap(DIR_WARP);
	}
	else SetLightMap(DIR_WARP);
		

	//m_pRiver->SetPatchPos(m_pat_LBPos.x+m_pat_Center2Side, m_pat_LBPos.y+m_pat_Center2Side);
}

void CN3Terrain::SetLightMap(int dir)
{
	_TBL_TABLE_ZONE* pZoneData = CGameBase::file_Tbl_Zones.Find(CGameBase::s_pPlayer->m_InfoExt.iZoneCur);
	if(!pZoneData) return;

	HANDLE hFile = CreateFile(pZoneData->szLightMapFN.c_str(), GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	// CreateFile reports failure with INVALID_HANDLE_VALUE, which is truthy, so
	// the old `if(!hFile)` let a zone without a .lgt through: both reads failed,
	// Addr stayed uninitialised and SetLightMapPatch seeked wherever the garbage
	// pointed. A zone without a lightmap file simply gets no lightmaps.
	if(INVALID_HANDLE_VALUE == hFile) return;

	DWORD dwRWC = 0;
	int* Addr = new int [m_pat_MapSize*m_pat_MapSize];
	memset(Addr, 0, sizeof(int)*m_pat_MapSize*m_pat_MapSize);
	int iVersion = 0;
	if(!ReadFile(hFile, &(iVersion), sizeof(int), &dwRWC, NULL) || dwRWC != sizeof(int)
		|| !ReadFile(hFile, &(Addr[0]), sizeof(int)*m_pat_MapSize*m_pat_MapSize, &dwRWC, NULL)
		|| dwRWC != sizeof(int)*m_pat_MapSize*m_pat_MapSize)
	{
		CLogWriter::Write("CN3Terrain::SetLightMap: cannot read lightmap '%s'", pZoneData->szLightMapFN.c_str());
		delete[] Addr;
		CloseHandle(hFile);
		return;
	}

	//DIR_LT = 0, DIR_CT = 1, DIR_RT = 2,
	//DIR_LM = 3, DIR_CM = 4, DIR_RM = 5,
	//DIR_LB = 6, DIR_CB = 7, DIR_RB = 8,
	//DIR_WARP = 9	
	switch(dir)
	{
	case DIR_LT:
		{
			SetLightMapPatch(0, 0, hFile, Addr);
			ReplaceLightMapPatch(1, 0, m_LightMapPatch[0][1]);
			ReplaceLightMapPatch(2, 0, m_LightMapPatch[1][1]);

			SetLightMapPatch(0, 1, hFile, Addr);
			ReplaceLightMapPatch(1, 1, m_LightMapPatch[0][2]);
			ReplaceLightMapPatch(2, 1, m_LightMapPatch[1][2]);

			SetLightMapPatch(0, 2, hFile, Addr);
			SetLightMapPatch(1, 2, hFile, Addr);
			SetLightMapPatch(2, 2, hFile, Addr);
			break;
		}
	case DIR_CT:
		{
			ReplaceLightMapPatch(0, 0, m_LightMapPatch[0][1]);
			ReplaceLightMapPatch(1, 0, m_LightMapPatch[1][1]);
			ReplaceLightMapPatch(2, 0, m_LightMapPatch[2][1]);

			ReplaceLightMapPatch(0, 1, m_LightMapPatch[0][2]);
			ReplaceLightMapPatch(1, 1, m_LightMapPatch[1][2]);
			ReplaceLightMapPatch(2, 1, m_LightMapPatch[2][2]);

			SetLightMapPatch(0, 2, hFile, Addr);
			SetLightMapPatch(1, 2, hFile, Addr);
			SetLightMapPatch(2, 2, hFile, Addr);
			break;
		}
	case DIR_RT:
		{
			ReplaceLightMapPatch(0, 0, m_LightMapPatch[1][1]);
			ReplaceLightMapPatch(1, 0, m_LightMapPatch[2][1]);
			SetLightMapPatch(2, 0, hFile, Addr);

			ReplaceLightMapPatch(0, 1, m_LightMapPatch[1][2]);
			ReplaceLightMapPatch(1, 1, m_LightMapPatch[2][2]);
			SetLightMapPatch(2, 1, hFile, Addr);

			SetLightMapPatch(0, 2, hFile, Addr);
			SetLightMapPatch(1, 2, hFile, Addr);
			SetLightMapPatch(2, 2, hFile, Addr);
			break;
		}
	case DIR_LM:
		{
			ReplaceLightMapPatch(2, 0, m_LightMapPatch[1][0]);
			ReplaceLightMapPatch(2, 1, m_LightMapPatch[1][1]);
			ReplaceLightMapPatch(2, 2, m_LightMapPatch[1][2]);

			ReplaceLightMapPatch(1, 0, m_LightMapPatch[0][0]);
			ReplaceLightMapPatch(1, 1, m_LightMapPatch[0][1]);
			ReplaceLightMapPatch(1, 2, m_LightMapPatch[0][2]);

			SetLightMapPatch(0, 0, hFile, Addr);
			SetLightMapPatch(0, 1, hFile, Addr);
			SetLightMapPatch(0, 2, hFile, Addr);
			break;
		}
	case DIR_WARP:
		{
			SetLightMapPatch(0, 0, hFile, Addr);
			SetLightMapPatch(1, 0, hFile, Addr);
			SetLightMapPatch(2, 0, hFile, Addr);

			SetLightMapPatch(0, 1, hFile, Addr);
			SetLightMapPatch(1, 1, hFile, Addr);
			SetLightMapPatch(2, 1, hFile, Addr);

			SetLightMapPatch(0, 2, hFile, Addr);
			SetLightMapPatch(1, 2, hFile, Addr);
			SetLightMapPatch(2, 2, hFile, Addr);
			break;
		}
	case DIR_RM:
		{
			ReplaceLightMapPatch(0, 0, m_LightMapPatch[1][0]);
			ReplaceLightMapPatch(0, 1, m_LightMapPatch[1][1]);
			ReplaceLightMapPatch(0, 2, m_LightMapPatch[1][2]);

			ReplaceLightMapPatch(1, 0, m_LightMapPatch[2][0]);
			ReplaceLightMapPatch(1, 1, m_LightMapPatch[2][1]);
			ReplaceLightMapPatch(1, 2, m_LightMapPatch[2][2]);

			SetLightMapPatch(2, 0, hFile, Addr);
			SetLightMapPatch(2, 1, hFile, Addr);
			SetLightMapPatch(2, 2, hFile, Addr);
			break;
		}
	case DIR_LB:
		{
			ReplaceLightMapPatch(2, 2, m_LightMapPatch[1][1]);
			ReplaceLightMapPatch(1, 2, m_LightMapPatch[0][1]);
			SetLightMapPatch(0, 2, hFile, Addr);
			
			ReplaceLightMapPatch(2, 1, m_LightMapPatch[1][0]);
			ReplaceLightMapPatch(1, 1, m_LightMapPatch[0][0]);
			SetLightMapPatch(0, 1, hFile, Addr);

			SetLightMapPatch(0, 0, hFile, Addr);
			SetLightMapPatch(1, 0, hFile, Addr);
			SetLightMapPatch(2, 0, hFile, Addr);
			break;
		}
	case DIR_CB:
		{
			ReplaceLightMapPatch(0, 2, m_LightMapPatch[0][1]);
			ReplaceLightMapPatch(1, 2, m_LightMapPatch[1][1]);
			ReplaceLightMapPatch(2, 2, m_LightMapPatch[2][1]);

			ReplaceLightMapPatch(0, 1, m_LightMapPatch[0][0]);
			ReplaceLightMapPatch(1, 1, m_LightMapPatch[1][0]);
			ReplaceLightMapPatch(2, 1, m_LightMapPatch[2][0]);

			SetLightMapPatch(0, 0, hFile, Addr);
			SetLightMapPatch(1, 0, hFile, Addr);
			SetLightMapPatch(2, 0, hFile, Addr);
			break;
		}
	case DIR_RB:
		{
			ReplaceLightMapPatch(0, 2, m_LightMapPatch[1][1]);
			ReplaceLightMapPatch(1, 2, m_LightMapPatch[2][1]);
			SetLightMapPatch(2, 2, hFile, Addr);
			
			ReplaceLightMapPatch(0, 1, m_LightMapPatch[1][0]);
			ReplaceLightMapPatch(1, 1, m_LightMapPatch[2][0]);
			SetLightMapPatch(2, 1, hFile, Addr);

			SetLightMapPatch(0, 0, hFile, Addr);
			SetLightMapPatch(1, 0, hFile, Addr);
			SetLightMapPatch(2, 0, hFile, Addr);
			break;
		}
	}

	delete[] Addr;
	CloseHandle(hFile);
}


//
//
//
void CN3Terrain::ReplaceLightMapPatch(int x, int z, stlMap_N3Tex& LightMapPatch)
{
	stlMap_N3TexIt itBegin = m_LightMapPatch[x][z].begin();
	stlMap_N3TexIt itEnd = m_LightMapPatch[x][z].end();
	stlMap_N3TexIt it;

	for(it=itBegin; it!=itEnd; it++)
	{
		CN3Texture* pTex = (*it).second;
		if(pTex) delete pTex;
	}
	m_LightMapPatch[x][z].clear();
	m_LightMapPatch[x][z] = LightMapPatch;
	LightMapPatch.clear();
}


//
//
//
void CN3Terrain::SetLightMapPatch(int x, int z, HANDLE hFile, int* pAddr)
{
	stlMap_N3TexIt itBegin = m_LightMapPatch[x][z].begin();
	stlMap_N3TexIt itEnd = m_LightMapPatch[x][z].end();
	stlMap_N3TexIt it;

	for(it=itBegin; it!=itEnd; it++)
	{
		CN3Texture* pTex = (*it).second;
		if(pTex) delete pTex;
	}
	m_LightMapPatch[x][z].clear();

	DWORD dwRWC;
	int px, pz;
	px = m_pat_CenterPos.x-1 + x;
	pz = m_pat_CenterPos.y-1 + z;

	if(px<0 || px>=m_pat_MapSize || pz<0 || pz>=m_pat_MapSize) return;

	int jump = pAddr[px + (m_pat_MapSize*pz)];
	if(jump<=0) return;
	uint32_t dwPtr = SetFilePointer (hFile, jump, NULL, FILE_BEGIN) ;	

	int TexCount = 0;
	if(!ReadFile(hFile, &TexCount, sizeof(int), &dwRWC, NULL) || dwRWC != sizeof(int)
		|| TexCount < 0 || TexCount > 64)
	{
		CLogWriter::Write("CN3Terrain::SetLightMapPatch: implausible lightmap texture count");
		return;
	}
	
	int tx, tz;
	int rtx, rtz;
	for(int i=0;i<TexCount;i++)
	{
		if(!ReadFile(hFile, &tx, sizeof(int), &dwRWC, NULL) || dwRWC != sizeof(int)
			|| !ReadFile(hFile, &tz, sizeof(int), &dwRWC, NULL) || dwRWC != sizeof(int)) break;

		CN3Texture* pTex = new CN3Texture;
		pTex->m_iFileFormatVersion = m_iFileFormatVersion;

		if(!pTex->Load(hFile))
		{
			delete pTex;
			break;
		}
		rtx = px*PATCH_TILE_SIZE + tx;
		rtz = pz*PATCH_TILE_SIZE + tz;

		uint32_t key = rtx*10000+rtz;
		m_LightMapPatch[x][z].insert(stlMap_N3TexValue(key,pTex));
	}	
}

CN3Texture* CN3Terrain::GetLightMap(int tx, int tz)
{
	int px, pz;
	px = tx / PATCH_TILE_SIZE;
	pz = tz / PATCH_TILE_SIZE;

	px -= (m_pat_CenterPos.x-1);
	pz -= (m_pat_CenterPos.y-1);
	if(px<0 || px>2 || pz<0 || pz>2) return NULL;

	uint32_t key = tx*10000 + tz;
	stlMap_N3TexIt it = m_LightMapPatch[px][pz].find(key);
	if(it!=m_LightMapPatch[px][pz].end())
	{
		return (*it).second;
	}
	return NULL;
}

bool CN3Terrain::CheckBound()
{
	RECT prevPatRc = m_pat_BoundRect;

	RECT rc;
	rc.left = rc.right = Real2Patch(CN3Base::s_CameraData.vEye.x);
	rc.top = rc.bottom = Real2Patch(CN3Base::s_CameraData.vEye.z);

	
	// ���ü�� ���� ���Ϳ� Far �� ������ ��ġ ���..
	float fS = sinf(CN3Base::s_CameraData.fFOV / 2.0f);
	float fPL = CN3Base::s_CameraData.fFP;
	float fAspect = CN3Base::s_CameraData.fAspect; // ��Ⱦ��
	
	// Far Plane �� �� ������ ��ġ ���
	__Vector3 vFPs[4] = {	__Vector3(fPL * -fS * fAspect, fPL * fS, fPL),	// LeftTop
							__Vector3(fPL * fS * fAspect, fPL * fS, fPL),		// rightTop
							__Vector3(fPL * fS * fAspect, fPL * -fS, fPL),	// RightBottom
							__Vector3(fPL * -fS * fAspect, fPL * -fS, fPL) }; // LeftBottom
	// ������ ��ġ�� ȸ�� ����� �����Ѵ�..
	for(int i = 0; i < 4; i++)
		vFPs[i] = vFPs[i] * CN3Base::s_CameraData.mtxViewInverse;

	
	for(int i=0;i<4;i++)
	{
		POINT FarPoint;
		FarPoint.x = Real2Patch(vFPs[i].x);
		FarPoint.y = Real2Patch(vFPs[i].z);

		if( FarPoint.x < rc.left ) rc.left = FarPoint.x;
		if( FarPoint.x > rc.right ) rc.right = FarPoint.x;
		if( FarPoint.y < rc.top ) rc.top = FarPoint.y;
		if( FarPoint.y > rc.bottom ) rc.bottom = FarPoint.y;
	}

	rc.left = rc.left - m_pat_LBPos.x - 1;
	rc.right = rc.right - m_pat_LBPos.x + 1;
	rc.top = rc.top - m_pat_LBPos.y - 1;
	rc.bottom = rc.bottom - m_pat_LBPos.y + 1;

	if(rc.left < 0) rc.left = 0;
	if(rc.left >= m_iNumPatch) rc.left = m_iNumPatch - 1;
	if(rc.right < 0) rc.right = 0;
	if(rc.right >= m_iNumPatch) rc.right = m_iNumPatch - 1;
	if(rc.top < 0) rc.top = 0;
	if(rc.top >= m_iNumPatch) rc.top = m_iNumPatch - 1;
	if(rc.bottom < 0) rc.bottom = 0;
	if(rc.bottom >= m_iNumPatch) rc.bottom = m_iNumPatch - 1;
	
	m_pat_BoundRect = rc;

	bool bChangeRender = CheckRenderablePatch();
	
	if(!bChangeRender && EqualRect(&m_pat_BoundRect, &prevPatRc)) return false;

	return true;
}


bool CN3Terrain::CheckRenderablePatch()
{
	bool bChange = false;
	__Vector3 CenterPoint;
	int px, pz;
	int x,z;
	BOOL PrevState;
	for(x=m_pat_BoundRect.left; x<=m_pat_BoundRect.right; x++)
	{
		for(z=m_pat_BoundRect.top; z<=m_pat_BoundRect.bottom; z++)
		{
			if(x<0 || z<0) continue;

			PrevState = m_ppPatch[x][z].m_bIsRender;
			m_ppPatch[x][z].m_bIsRender = TRUE;

			px = m_pat_LBPos.x + x;
			pz = m_pat_LBPos.y + z;

			if(px<0 || pz<0 || px >= m_pat_MapSize || pz >= m_pat_MapSize)
			{
				m_ppPatch[x][z].m_bIsRender = FALSE;
				continue;
			}
			
			CenterPoint.Set((float)( (m_ppPatch[x][z].m_ti_LBPoint.x + (PATCH_TILE_SIZE>>1)) * TILE_SIZE),
							m_ppPatchMiddleY[px][pz],
							(float)( (m_ppPatch[x][z].m_ti_LBPoint.y + (PATCH_TILE_SIZE>>1)) * TILE_SIZE) );

			m_ppPatch[x][z].m_bIsRender = (!(CN3Base::s_CameraData.IsOutOfFrustum(CenterPoint, m_ppPatchRadius[px][pz] * 2.0f)));
			if(m_ppPatch[x][z].m_bIsRender != PrevState) bChange = true;
		}
	}
	return bChange;
}


//
//
//
void CN3Terrain::Render()
{
	// A failed or empty load leaves no patch grid; nothing to draw.
	if(m_pat_MapSize <= 0 || m_ppPatch == NULL) return;

	__Matrix44 WorldMtx;
	WorldMtx.Identity();
	CN3Base::s_lpD3DDev->SetTransform(D3DTS_WORLD, &WorldMtx);
	
	__Material mtl;
	mtl.Init();
	CN3Base::s_lpD3DDev->SetMaterial(&mtl);

	CN3Base::s_lpD3DDev->SetRenderState(D3DRS_FILLMODE, m_FillMode);
	CN3Base::s_lpD3DDev->SetRenderState(D3DRS_SHADEMODE, m_ShadeMode);

	DWORD CullMode, ZEnable;
	CN3Base::s_lpD3DDev->GetRenderState(D3DRS_CULLMODE, &CullMode);
	CN3Base::s_lpD3DDev->GetRenderState(D3DRS_ZENABLE, &ZEnable);

	CN3Base::s_lpD3DDev->SetRenderState(D3DRS_CULLMODE, D3DCULL_CCW);
	CN3Base::s_lpD3DDev->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
	//CN3Base::s_lpD3DDev->SetRenderState(D3DRS_ZBIAS, 1);

	DWORD ColorOP0, ColorOP1, ColorOP2;
	DWORD ColorArg01, ColorArg02, ColorArg11, ColorArg12, ColorArg21, ColorArg22;

	HRESULT hr;
	hr = CN3Base::s_lpD3DDev->GetTextureStageState( 0, D3DTSS_COLOROP, &ColorOP0);
	hr = CN3Base::s_lpD3DDev->GetTextureStageState( 0, D3DTSS_COLORARG1, &ColorArg01);
	hr = CN3Base::s_lpD3DDev->GetTextureStageState( 0, D3DTSS_COLORARG2, &ColorArg02);
	hr = CN3Base::s_lpD3DDev->GetTextureStageState( 1, D3DTSS_COLOROP, &ColorOP1);
	hr = CN3Base::s_lpD3DDev->GetTextureStageState( 1, D3DTSS_COLORARG1, &ColorArg11);
	hr = CN3Base::s_lpD3DDev->GetTextureStageState( 1, D3DTSS_COLORARG2, &ColorArg12);
	hr = CN3Base::s_lpD3DDev->GetTextureStageState( 2, D3DTSS_COLOROP, &ColorOP2);
	hr = CN3Base::s_lpD3DDev->GetTextureStageState( 2, D3DTSS_COLORARG1, &ColorArg21);
	hr = CN3Base::s_lpD3DDev->GetTextureStageState( 2, D3DTSS_COLORARG2, &ColorArg22);

	DWORD AddressU1, AddressV1, AddressU2, AddressV2;
	//hr = s_lpD3DDev->GetTextureStageState( 0, D3DTSS_ADDRESSU, &AddressU1 );
	//hr = s_lpD3DDev->GetTextureStageState( 0, D3DTSS_ADDRESSV, &AddressV1 );
	//hr = s_lpD3DDev->GetTextureStageState(1, D3DTSS_ADDRESSU, &AddressU2);
	//hr = s_lpD3DDev->GetTextureStageState(1, D3DTSS_ADDRESSV, &AddressV2);
	hr = s_lpD3DDev->GetSamplerState(0, D3DSAMP_ADDRESSU, &AddressU1);
	hr = s_lpD3DDev->GetSamplerState(0, D3DSAMP_ADDRESSV, &AddressV1);
	hr = s_lpD3DDev->GetSamplerState(1, D3DSAMP_ADDRESSU, &AddressU2);
	hr = s_lpD3DDev->GetSamplerState(1, D3DSAMP_ADDRESSV, &AddressV2);

	// ������ �ؽ��ĵ��� ���������� ��輱�� ���� �� �ִ�..^^
	//hr = s_lpD3DDev->SetTextureStageState( 0, D3DTSS_ADDRESSU,  D3DTADDRESS_MIRROR );
	//hr = s_lpD3DDev->SetTextureStageState( 0, D3DTSS_ADDRESSV,  D3DTADDRESS_MIRROR );
	//hr = s_lpD3DDev->SetTextureStageState( 1, D3DTSS_ADDRESSU,  D3DTADDRESS_MIRROR );
	//hr = s_lpD3DDev->SetTextureStageState( 1, D3DTSS_ADDRESSV,  D3DTADDRESS_MIRROR );
	hr = s_lpD3DDev->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_MIRROR);
	hr = s_lpD3DDev->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_MIRROR);
	hr = s_lpD3DDev->SetSamplerState(1, D3DSAMP_ADDRESSU, D3DTADDRESS_MIRROR);
	hr = s_lpD3DDev->SetSamplerState(1, D3DSAMP_ADDRESSV, D3DTADDRESS_MIRROR);

	int x,z;
	for(x=m_pat_BoundRect.left; x<=m_pat_BoundRect.right; x++)
	{
		for(z=m_pat_BoundRect.top; z<=m_pat_BoundRect.bottom; z++)
		{
			if(x<0 || z<0) continue;
			m_ppPatch[x][z].Render();
		}
	}

	/*
	hr = s_lpD3DDev->SetTextureStageState( 0, D3DTSS_ADDRESSU, AddressU1 );
	hr = s_lpD3DDev->SetTextureStageState( 0, D3DTSS_ADDRESSV, AddressV1 );
	hr = s_lpD3DDev->SetTextureStageState( 1, D3DTSS_ADDRESSU, AddressU2 );
	hr = s_lpD3DDev->SetTextureStageState( 1, D3DTSS_ADDRESSV, AddressV2 );
	*/
	hr = s_lpD3DDev->SetSamplerState(0, D3DSAMP_ADDRESSU, AddressU1);
	hr = s_lpD3DDev->SetSamplerState(0, D3DSAMP_ADDRESSV, AddressV1);
	hr = s_lpD3DDev->SetSamplerState(1, D3DSAMP_ADDRESSU, AddressU2);
	hr = s_lpD3DDev->SetSamplerState(1, D3DSAMP_ADDRESSV, AddressV2);

	// restor texture stage state settings...
	hr = CN3Base::s_lpD3DDev->SetTextureStageState( 0, D3DTSS_COLOROP, ColorOP0);
	hr = CN3Base::s_lpD3DDev->SetTextureStageState( 0, D3DTSS_COLORARG1, ColorArg01);
	hr = CN3Base::s_lpD3DDev->SetTextureStageState( 0, D3DTSS_COLORARG2, ColorArg02);
	hr = CN3Base::s_lpD3DDev->SetTextureStageState( 1, D3DTSS_COLOROP, ColorOP1);
	hr = CN3Base::s_lpD3DDev->SetTextureStageState( 1, D3DTSS_COLORARG1, ColorArg11);
	hr = CN3Base::s_lpD3DDev->SetTextureStageState( 1, D3DTSS_COLORARG2, ColorArg12);
	hr = CN3Base::s_lpD3DDev->SetTextureStageState( 2, D3DTSS_COLOROP, ColorOP2);
	hr = CN3Base::s_lpD3DDev->SetTextureStageState( 2, D3DTSS_COLORARG1, ColorArg21);
	hr = CN3Base::s_lpD3DDev->SetTextureStageState( 2, D3DTSS_COLORARG2, ColorArg22);
	hr = CN3Base::s_lpD3DDev->SetTexture( 0, NULL);
	hr = CN3Base::s_lpD3DDev->SetTexture( 1, NULL);
	hr = CN3Base::s_lpD3DDev->SetTexture( 2, NULL);

	CN3Base::s_lpD3DDev->SetRenderState(D3DRS_CULLMODE, CullMode);
	CN3Base::s_lpD3DDev->SetRenderState(D3DRS_ZENABLE, ZEnable);

	if(m_pRiver) m_pRiver->Render();
	if(m_pPond) m_pPond->Render();
}


//
//	Log2(x) = l..
//	2�� �¼��� ���ؼ��� ����� �۵�...(x>0)
//
inline int CN3Terrain::Log2(int x)
{
	// x >> 1 keeps 0 at 0, so the old loop spun forever on a zero id from
	// the grass file.
	if(x <= 1) return 0;
	int l = 0; 
	while(x!=1)
	{
		x = x >> 1;
		l++;
	}
	return l;
}


//
//
//
float CN3Terrain::GetHeight(float x, float z)
{
	int ix, iz;
	ix = ((int)x) / (int)TILE_SIZE;
	iz = ((int)z) / (int)TILE_SIZE;

	if(ix<0 || ix>(m_ti_MapSize-2)) return -FLT_MAX;
	if(iz<0 || iz>(m_ti_MapSize-2)) return -FLT_MAX;

	float dX, dZ;
	dX = (x - (ix*TILE_SIZE)) / TILE_SIZE;
	dZ = (z - (iz*TILE_SIZE)) / TILE_SIZE;

	float y;
	float h1, h2, h3, h12, h13;

	if((ix+iz)%2==0)	//�簢���� / ���.. 
	{
		h1 = m_pMapData[ix*m_ti_MapSize + iz].fHeight;
		h3 = m_pMapData[(ix+1)*m_ti_MapSize + (iz+1)].fHeight;
		if (dZ > dX)	//���� �ﰢ��..
		{
			h2 = m_pMapData[ix*m_ti_MapSize + (iz+1)].fHeight;
						
			h12 = h1 + (h2-h1) * dZ;	// h1�� h2������ ���̰�
			h13 = h1 + (h3-h1) * dZ;	// h1�� h3������ ���̰�

			y = h12 + ((h13-h12) * (dX/dZ));	// ã���� �ϴ� ���̰�
			return y;
		}
		else	//�Ʒ��� �ﰢ��..
		{
			if(dX==0.0f) return h1;

			h2 = m_pMapData[(ix+1)*m_ti_MapSize + iz].fHeight;
			
			h12 = h1 + (h2-h1) * dX;	// h1�� h2������ ���̰�
			h13 = h1 + (h3-h1) * dX;	// h1�� h3������ ���̰�
			
			y = h12 + ((h13-h12) * (dZ/dX));	// ã���� �ϴ� ���̰�
			return y;
		}
	}
	
	else if ((ix+iz)%2==1)	//�簢���� �������� ���..
	{
		h1 = m_pMapData[(ix+1)*m_ti_MapSize + iz].fHeight;
		h3 = m_pMapData[ix*m_ti_MapSize + (iz+1)].fHeight;

		if ((dX+dZ) > 1.0f)	//���� �ﰢ��..
		{
			if(dZ==0.0f) return h1;
			h2 = m_pMapData[(ix+1)*m_ti_MapSize + (iz+1)].fHeight;
			
			h12 = h1 + (h2-h1) * dZ;
			h13 = h1 + (h3-h1) * dZ;

			y = h12 + ((h13-h12) * ((1.0f-dX)/dZ));
			return y;
		}
		else	//�Ʒ��� �ﰢ��..
		{
			if(dX==1.0f) return h1;
			h2 = m_pMapData[ix*m_ti_MapSize + iz].fHeight;

			h12 = h2+(h1-h2)*dX;	// h1�� h2������ ���̰�
			h13 = h3+(h1-h3)*dX;	// h1�� h3������ ���̰�
			
			y = h12 + ((h13-h12) * (dZ/(1.0f-dX)));
			return y;
		}
	}
	
	return -FLT_MAX;
}



//
//	GetNormal(float x, float z, __Vector3& vNormal)
//
void CN3Terrain::GetNormal(float x, float z, __Vector3& vNormal)
{
	if(x<10.0f || x>((m_ti_MapSize-1)*TILE_SIZE - 10.0f) || z<10.0f || z>((m_ti_MapSize-1)*TILE_SIZE - 10.0f))
	{
		vNormal.Set(0.0f, 1.0f, 0.0f);
		return;
	}

	int ix, iz;
	ix = ((int)x) / (int)TILE_SIZE;
	iz = ((int)z) / (int)TILE_SIZE;

	float dX, dZ;
	dX = (x - ix*TILE_SIZE)/TILE_SIZE;
	dZ = (z - iz*TILE_SIZE)/TILE_SIZE;

	__Vector3 v1,v2;
	vNormal.Set(0,1,0);
	float Height;
	if ((ix+iz)%2==1)
	{
		if ((dX+dZ) < 1.0f)
		{
			Height = m_pMapData[ix*m_ti_MapSize + (iz+1)].fHeight - m_pMapData[ix*m_ti_MapSize + iz].fHeight;
			v1.Set(0, Height, TILE_SIZE);

			Height = m_pMapData[(ix+1)*m_ti_MapSize + iz].fHeight - m_pMapData[ix*m_ti_MapSize + iz].fHeight;
			v2.Set(TILE_SIZE, Height, 0);

			vNormal.Cross(v1, v2);
			return;
		}
		else
		{
			Height = m_pMapData[(ix+1)*m_ti_MapSize + iz].fHeight - m_pMapData[(ix+1)*m_ti_MapSize + (iz+1)].fHeight;
			v1.Set(0.0f, Height, (-1)*TILE_SIZE);

			Height = m_pMapData[ix*m_ti_MapSize + (iz+1)].fHeight - m_pMapData[(ix+1)*m_ti_MapSize + (iz+1)].fHeight;
			v2.Set((-1)*TILE_SIZE, Height, 0.0f);

			vNormal.Cross(v1, v2);
			return;
		}
	}
	else
	{
		if (dZ > dX)
		{
			Height = m_pMapData[(ix+1)*m_ti_MapSize + (iz+1)].fHeight - m_pMapData[ix*m_ti_MapSize + (iz+1)].fHeight;
			v1.Set(TILE_SIZE, Height, 0.0f);

			Height = m_pMapData[ix*m_ti_MapSize + iz].fHeight - m_pMapData[ix*m_ti_MapSize + (iz+1)].fHeight;
			v2.Set(0.0f ,Height, (-1)*TILE_SIZE);

			vNormal.Cross(v1, v2);
			return;
		}
		else
		{
			Height = m_pMapData[ix*m_ti_MapSize + iz].fHeight - m_pMapData[(ix+1)*m_ti_MapSize + iz].fHeight;
			v1.Set((-1)*TILE_SIZE, Height, 0.0f);

			Height = m_pMapData[(ix+1)*m_ti_MapSize + (iz+1)].fHeight - m_pMapData[(ix+1)*m_ti_MapSize + iz].fHeight;
			v2.Set(0.0f ,Height, TILE_SIZE);

			vNormal.Cross(v1, v2);
			return;
		}
	}
	return;
}


//
//
//
bool CN3Terrain::IsInTerrain(float x, float z)
{

	if(x<30.0f || x>((m_ti_MapSize-1)*TILE_SIZE - 30.0f) || z<30.0f || z>((m_ti_MapSize-1)*TILE_SIZE - 30.0f)) return false;
	return true;
}


//
///////////////////////////////////////////////////////////////////////////////////////////////////////
//


#define OFFSET_COLLISION_TERRAIN 0.5f


BOOL CN3Terrain::Pick(int x, int y, __Vector3& vPick)
{
	// Compute the vector of the pick ray in screen space
	__Vector3 vTmp;
	vTmp.x =  ( ( ( 2.0f * x ) / (CN3Base::s_CameraData.vp.Width) ) - 1 ) / CN3Base::s_CameraData.mtxProjection._11;
	vTmp.y = -( ( ( 2.0f * y ) / (CN3Base::s_CameraData.vp.Height) ) - 1 ) / CN3Base::s_CameraData.mtxProjection._22;
	vTmp.z =  1.0f;

	// Transform the screen space pick ray into 3D space
	__Matrix44* pMtxVI = &CN3Base::s_CameraData.mtxViewInverse;
	__Vector3 vDir;
	vDir.x  = vTmp.x * pMtxVI->_11 + vTmp.y * pMtxVI->_21 + vTmp.z * pMtxVI->_31;
	vDir.y  = vTmp.x * pMtxVI->_12 + vTmp.y * pMtxVI->_22 + vTmp.z * pMtxVI->_32;
	vDir.z  = vTmp.x * pMtxVI->_13 + vTmp.y * pMtxVI->_23 + vTmp.z * pMtxVI->_33;
	__Vector3 vPos = pMtxVI->Pos();
	__Vector3 vPosCur = vPos;

	bool bCollision = FALSE;
	__Vector3 A, B, C;
	float t, u, v;
	
	int ix = ((int)vPosCur.x) / (int)TILE_SIZE;
	int iz = ((int)vPosCur.z) / (int)TILE_SIZE;

	if((ix+iz)%2==1)				// ���.. �޼� ���ε�...
	{
		A.Set((float)ix*TILE_SIZE, GetHeight(ix*TILE_SIZE, iz*TILE_SIZE), (float)iz*TILE_SIZE);
		C.Set((float)(ix+1)*TILE_SIZE, GetHeight((ix+1)*TILE_SIZE, iz*TILE_SIZE), (float)iz*TILE_SIZE);
		B.Set((float)ix*TILE_SIZE, GetHeight(ix*TILE_SIZE, (iz+1)*TILE_SIZE), (float)(iz+1)*TILE_SIZE);
		A.y += OFFSET_COLLISION_TERRAIN;
		C.y += OFFSET_COLLISION_TERRAIN;
		B.y += OFFSET_COLLISION_TERRAIN;
	}
	if((ix+iz)%2==0)
	{
		A.Set((float)ix*TILE_SIZE, GetHeight(ix*TILE_SIZE, (iz+1)*TILE_SIZE), (float)(iz+1)*TILE_SIZE);
		C.Set((float)ix*TILE_SIZE, GetHeight(ix*TILE_SIZE, iz*TILE_SIZE), (float)iz*TILE_SIZE);
		B.Set((float)(ix+1)*TILE_SIZE, GetHeight((ix+1)*TILE_SIZE, (iz+1)*TILE_SIZE), (float)(iz+1)*TILE_SIZE);
		A.y += OFFSET_COLLISION_TERRAIN;
		C.y += OFFSET_COLLISION_TERRAIN;
		B.y += OFFSET_COLLISION_TERRAIN;
	}
	bCollision = ::_IntersectTriangle(vPos, vDir, A, B, C, t, u, v, &vPick);
	
	if(FALSE == bCollision) // �浹���� ���� ���....
	{
		vPick.Set(0,0,0); // �ϴ� �浹 ���� ����..

		// ��....		!!����!!  ���ؽ� ���ۿ� �ε��� ���� �����..
		__Vector3	AA[8];							// ���� ���ؽ� ����..
		int			pIndex[36];						// ���� �ε��� ����..
		int*		pIdx = pIndex;

		AA[0] = __Vector3( vPos.x-COLLISION_BOX,	vPos.y-COLLISION_BOX, vPos.z+COLLISION_BOX );
		AA[1] = __Vector3( vPos.x+COLLISION_BOX,	vPos.y-COLLISION_BOX, vPos.z+COLLISION_BOX );
		AA[2] = __Vector3( vPos.x+COLLISION_BOX,	vPos.y-COLLISION_BOX, vPos.z-COLLISION_BOX );
		AA[3] = __Vector3( vPos.x-COLLISION_BOX,	vPos.y-COLLISION_BOX, vPos.z-COLLISION_BOX );
		AA[4] = __Vector3( vPos.x-COLLISION_BOX,	vPos.y+COLLISION_BOX, vPos.z+COLLISION_BOX );
		AA[5] = __Vector3( vPos.x+COLLISION_BOX,	vPos.y+COLLISION_BOX, vPos.z+COLLISION_BOX );
		AA[6] = __Vector3( vPos.x+COLLISION_BOX,	vPos.y+COLLISION_BOX, vPos.z-COLLISION_BOX );
		AA[7] = __Vector3( vPos.x-COLLISION_BOX,	vPos.y+COLLISION_BOX, vPos.z-COLLISION_BOX );

		// ����.
		*pIdx++ = 0;  *pIdx++ = 1;  *pIdx++ = 3;
		*pIdx++ = 2;  *pIdx++ = 3;  *pIdx++ = 1;

		// �ո�..
		*pIdx++ = 7;  *pIdx++ = 3;  *pIdx++ = 6;
		*pIdx++ = 2;  *pIdx++ = 6;  *pIdx++ = 3;

		// ����..
		*pIdx++ = 4;  *pIdx++ = 0;  *pIdx++ = 7;
		*pIdx++ = 3;  *pIdx++ = 7;  *pIdx++ = 0;

		// ������..
		*pIdx++ = 6;  *pIdx++ = 2;  *pIdx++ = 5;
		*pIdx++ = 1;  *pIdx++ = 5;  *pIdx++ = 2;

		// �޸�..
		*pIdx++ = 5;  *pIdx++ = 1;  *pIdx++ = 4;
		*pIdx++ = 0;  *pIdx++ = 4;  *pIdx++ = 1;

		// �ظ�..
		*pIdx++ = 7;  *pIdx++ = 6;  *pIdx++ = 4;
		*pIdx++ = 5;  *pIdx++ = 4;  *pIdx++ = 6;

		for ( int i = 0; FALSE == bCollision && i < 36; i += 3 )
		{
			float t, u, v;
			bCollision = ::_IntersectTriangle( vPos, vDir, AA[pIndex[i]], AA[pIndex[i+1]], AA[pIndex[i+2]], t, u, v, &vPick);
		}
	}

	return bCollision;
}

BOOL CN3Terrain::PickWide(int x, int y, __Vector3& vPick)
{
	// Compute the vector of the pick ray in screen space
	__Vector3 vTmp;
	vTmp.x =  ( ( ( 2.0f * x ) / (CN3Base::s_CameraData.vp.Width) ) - 1 ) / CN3Base::s_CameraData.mtxProjection._11;
	vTmp.y = -( ( ( 2.0f * y ) / (CN3Base::s_CameraData.vp.Height) ) - 1 ) / CN3Base::s_CameraData.mtxProjection._22;
	vTmp.z =  1.0f;

	// Transform the screen space pick ray into 3D space
	__Matrix44* pMtxVI = &CN3Base::s_CameraData.mtxViewInverse;
	__Vector3 vDir;
	vDir.x  = vTmp.x * pMtxVI->_11 + vTmp.y * pMtxVI->_21 + vTmp.z * pMtxVI->_31;
	vDir.y  = vTmp.x * pMtxVI->_12 + vTmp.y * pMtxVI->_22 + vTmp.z * pMtxVI->_32;
	vDir.z  = vTmp.x * pMtxVI->_13 + vTmp.y * pMtxVI->_23 + vTmp.z * pMtxVI->_33;
	__Vector3 vPos = pMtxVI->Pos();
	__Vector3 vPosCur = vPos;

	vDir.Normalize();

	bool bCollision = FALSE;
	__Vector3 A, B, C;
	float t, u, v;

	while ( (vPosCur.x >= 0.0f ) && ( vPosCur.z >= 0.0f ) && ( IsInTerrain(vPosCur.x, vPosCur.z) ) )
	{
		if ( bCollision )	return bCollision;
	
		int ix = ((int)vPosCur.x) / (int)TILE_SIZE;
		int iz = ((int)vPosCur.z) / (int)TILE_SIZE;

		for ( int i = 0; i < 10; i++ )
		{
			switch( i )
			{
				case 0:			//  0, 0
					break;
				case 1:
					ix--;		// -1, 0
					break;
				case 2:			//  0, -1
					ix++;
					iz--;
					break;
				case 3:			// -1, -1
					ix--;
					break;
				case 4:			//  1, -1
					ix++;
					ix++;
					break;
				case 5:			// -1, 1
					ix--;
					ix--;
					iz++;
					iz++;
					break;
				case 6:			//  0, 1
					ix++;
					break;
				case 7:			//  1, 1		
					ix++;
					break;
				case 8:			//  1, 0
					iz--;
					break;
				case 9:			//  0, 0
					ix--;
					break;
			};

			if((ix+iz)%2==1)				// ���.. �޼� ���ε�...
			{
				A.Set((float)ix*TILE_SIZE, GetHeight(ix*TILE_SIZE, iz*TILE_SIZE), (float)iz*TILE_SIZE);
				C.Set((float)(ix+1)*TILE_SIZE, GetHeight((ix+1)*TILE_SIZE, iz*TILE_SIZE), (float)iz*TILE_SIZE);
				B.Set((float)ix*TILE_SIZE, GetHeight(ix*TILE_SIZE, (iz+1)*TILE_SIZE), (float)(iz+1)*TILE_SIZE);

				bCollision = ::_IntersectTriangle(vPos, vDir, A, B, C, t, u, v, &vPick);
				if ( bCollision == TRUE )		break;

				A.Set((float)(ix+1)*TILE_SIZE, GetHeight((ix+1)*TILE_SIZE, (iz+1)*TILE_SIZE), (float)(iz+1)*TILE_SIZE);
				B.Set((float)(ix+1)*TILE_SIZE, GetHeight((ix+1)*TILE_SIZE, iz*TILE_SIZE), (float)iz*TILE_SIZE);
				C.Set((float)ix*TILE_SIZE, GetHeight(ix*TILE_SIZE, (iz+1)*TILE_SIZE), (float)(iz+1)*TILE_SIZE);

				bCollision = ::_IntersectTriangle(vPos, vDir, A, B, C, t, u, v, &vPick);
				if ( bCollision == TRUE )		break;
			}
			if((ix+iz)%2==0)
			{
				A.Set((float)ix*TILE_SIZE, GetHeight(ix*TILE_SIZE, (iz+1)*TILE_SIZE), (float)(iz+1)*TILE_SIZE);
				C.Set((float)ix*TILE_SIZE, GetHeight(ix*TILE_SIZE, iz*TILE_SIZE), (float)iz*TILE_SIZE);
				B.Set((float)(ix+1)*TILE_SIZE, GetHeight((ix+1)*TILE_SIZE, (iz+1)*TILE_SIZE), (float)(iz+1)*TILE_SIZE);

				bCollision = ::_IntersectTriangle(vPos, vDir, A, B, C, t, u, v, &vPick);
				if ( bCollision == TRUE )		break;

				A.Set((float)(ix+1)*TILE_SIZE, GetHeight((ix+1)*TILE_SIZE, iz*TILE_SIZE), (float)iz*TILE_SIZE);
				B.Set((float)ix*TILE_SIZE, GetHeight(ix*TILE_SIZE, iz*TILE_SIZE), (float)iz*TILE_SIZE);
				C.Set((float)(ix+1)*TILE_SIZE, GetHeight((ix+1)*TILE_SIZE, (iz+1)*TILE_SIZE), (float)(iz+1)*TILE_SIZE);

				bCollision = ::_IntersectTriangle(vPos, vDir, A, B, C, t, u, v, &vPick);
				if ( bCollision == TRUE )		break;
			}
		}
		vPosCur += (vDir*TILE_SIZE);
		//vDir ũ�Ⱑ �۱� ������ Nomalize�ϰ� TILE_SIZE��ŭ ���ؼ� ���� üũ�� ��ġ�� �ٲ��ش�.
		//�̷��� ���� ������ üũ�� �κ��� ������ üũ�ϱ� ������ ���ϰ� Ŀ����.
	}
	
	if(FALSE == bCollision) // �浹���� ���� ���....
	{
		vPick.Set(0,0,0); // �ϴ� �浹 ���� ����..

		// ��....		!!����!!  ���ؽ� ���ۿ� �ε��� ���� �����..
		__Vector3	AA[8];							// ���� ���ؽ� ����..
		int			pIndex[36];						// ���� �ε��� ����..
		int*		pIdx = pIndex;

#define COL_BOX_OFF 2000

		AA[0] = __Vector3( vPos.x-COL_BOX_OFF,	vPos.y-COL_BOX_OFF, vPos.z+COL_BOX_OFF );
		AA[1] = __Vector3( vPos.x+COL_BOX_OFF,	vPos.y-COL_BOX_OFF, vPos.z+COL_BOX_OFF );
		AA[2] = __Vector3( vPos.x+COL_BOX_OFF,	vPos.y-COL_BOX_OFF, vPos.z-COL_BOX_OFF );
		AA[3] = __Vector3( vPos.x-COL_BOX_OFF,	vPos.y-COL_BOX_OFF, vPos.z-COL_BOX_OFF );
		AA[4] = __Vector3( vPos.x-COL_BOX_OFF,	vPos.y+COL_BOX_OFF, vPos.z+COL_BOX_OFF );
		AA[5] = __Vector3( vPos.x+COL_BOX_OFF,	vPos.y+COL_BOX_OFF, vPos.z+COL_BOX_OFF );
		AA[6] = __Vector3( vPos.x+COL_BOX_OFF,	vPos.y+COL_BOX_OFF, vPos.z-COL_BOX_OFF );
		AA[7] = __Vector3( vPos.x-COL_BOX_OFF,	vPos.y+COL_BOX_OFF, vPos.z-COL_BOX_OFF );

		// ����.
		*pIdx++ = 0;  *pIdx++ = 1;  *pIdx++ = 3;
		*pIdx++ = 2;  *pIdx++ = 3;  *pIdx++ = 1;

		// �ո�..
		*pIdx++ = 7;  *pIdx++ = 3;  *pIdx++ = 6;
		*pIdx++ = 2;  *pIdx++ = 6;  *pIdx++ = 3;

		// ����..
		*pIdx++ = 4;  *pIdx++ = 0;  *pIdx++ = 7;
		*pIdx++ = 3;  *pIdx++ = 7;  *pIdx++ = 0;

		// ������..
		*pIdx++ = 6;  *pIdx++ = 2;  *pIdx++ = 5;
		*pIdx++ = 1;  *pIdx++ = 5;  *pIdx++ = 2;

		// �޸�..
		*pIdx++ = 5;  *pIdx++ = 1;  *pIdx++ = 4;
		*pIdx++ = 0;  *pIdx++ = 4;  *pIdx++ = 1;

		// �ظ�..
		*pIdx++ = 7;  *pIdx++ = 6;  *pIdx++ = 4;
		*pIdx++ = 5;  *pIdx++ = 4;  *pIdx++ = 6;

		for ( int i = 0; FALSE == bCollision && i < 36; i += 3 )
		{
			float t, u, v;
			bCollision = ::_IntersectTriangle( vPos, vDir, AA[pIndex[i]], AA[pIndex[i+1]], AA[pIndex[i+2]], t, u, v, &vPick);
		}
	}

	return bCollision;
}

#define __MAX_DISTANCE 6000


//
//
//
void CN3Terrain::CalcCollisionTerrainByOTPlayer(__Vector3 vOrig, __Vector3 vAt, __Vector3& Vec)
{
	bool boo = FALSE;
	__Vector3 vec2, vec3, vec4, vDir;		// vec1 & vec2 is 2D..  vec3 & vec4 is 3D..
	__Vector3 A, B, C, AB, AC;
	float ftx, fty, ftz;
	vec2 = vOrig;
	vec3 = vAt;
	vOrig = vec2;
	vec3.Normalize(); vec3 *= TILE_SIZE;
	vDir  = vec3;
	vec4 = vec2;

	int ix = ((int)vec2.x) / (int)TILE_SIZE;
	int iz = ((int)vec2.z) / (int)TILE_SIZE;

	if((ix+iz)%2==1)						// ���.. �޼� ���ε�...
	{
		A.Set((float)ix*TILE_SIZE, GetHeight(ix*TILE_SIZE, iz*TILE_SIZE), (float)iz*TILE_SIZE);
		C.Set((float)(ix+1)*TILE_SIZE, GetHeight((ix+1)*TILE_SIZE, iz*TILE_SIZE), (float)iz*TILE_SIZE);
		B.Set((float)ix*TILE_SIZE, GetHeight(ix*TILE_SIZE, (iz+1)*TILE_SIZE), (float)(iz+1)*TILE_SIZE);

		boo = ::_IntersectTriangle( vOrig, vDir, A, B, C, ftx, fty, ftz );
		if ( boo == TRUE ) 
		{
			Vec = vOrig + ftx*vDir;	
			return;
		}

		A.Set((float)(ix+1)*TILE_SIZE, GetHeight((ix+1)*TILE_SIZE, (iz+1)*TILE_SIZE), (float)(iz+1)*TILE_SIZE);
		B.Set((float)(ix+1)*TILE_SIZE, GetHeight((ix+1)*TILE_SIZE, iz*TILE_SIZE), (float)iz*TILE_SIZE);
		C.Set((float)ix*TILE_SIZE, GetHeight(ix*TILE_SIZE, (iz+1)*TILE_SIZE), (float)(iz+1)*TILE_SIZE);

		boo = ::_IntersectTriangle( vOrig, vDir, A, B, C, ftx, fty, ftz );
		if ( boo == TRUE ) 
		{
			Vec = vOrig + ftx*vDir;	
			return;
		}
	}
	if((ix+iz)%2==0)
	{
		A.Set((float)ix*TILE_SIZE, GetHeight(ix*TILE_SIZE, (iz+1)*TILE_SIZE), (float)(iz+1)*TILE_SIZE);
		C.Set((float)ix*TILE_SIZE, GetHeight(ix*TILE_SIZE, iz*TILE_SIZE), (float)iz*TILE_SIZE);
		B.Set((float)(ix+1)*TILE_SIZE, GetHeight((ix+1)*TILE_SIZE, (iz+1)*TILE_SIZE), (float)(iz+1)*TILE_SIZE);

		boo = ::_IntersectTriangle( vOrig, vDir, A, B, C, ftx, fty, ftz );
		if ( boo == TRUE ) 
		{
			Vec = vOrig + ftx*vDir;	
			return;
		}

		A.Set((float)(ix+1)*TILE_SIZE, GetHeight((ix+1)*TILE_SIZE, iz*TILE_SIZE), (float)iz*TILE_SIZE);
		B.Set((float)ix*TILE_SIZE, GetHeight(ix*TILE_SIZE, iz*TILE_SIZE), (float)iz*TILE_SIZE);
		C.Set((float)(ix+1)*TILE_SIZE, GetHeight((ix+1)*TILE_SIZE, (iz+1)*TILE_SIZE), (float)(iz+1)*TILE_SIZE);

		boo = ::_IntersectTriangle( vOrig, vDir, A, B, C, ftx, fty, ftz );
		if ( boo == TRUE ) 
		{
			Vec = vOrig + ftx*vDir;	
			return;
		}
	}

//#define COLLISION_BOX 6000

	// ��....		!!����!!  ���ؽ� ���ۿ� �ε��� ���� �����..
	__Vector3	AA[8];							// ���� ���ؽ� ����..
	int			pIndex[36];						// ���� �ε��� ����..
	int*		pIdx = pIndex;

	AA[0] = __Vector3( vec4.x-COLLISION_BOX,	vec4.y-COLLISION_BOX, vec4.z+COLLISION_BOX );
	AA[1] = __Vector3( vec4.x+COLLISION_BOX,	vec4.y-COLLISION_BOX, vec4.z+COLLISION_BOX );
	AA[2] = __Vector3( vec4.x+COLLISION_BOX,	vec4.y-COLLISION_BOX, vec4.z-COLLISION_BOX );
	AA[3] = __Vector3( vec4.x-COLLISION_BOX,	vec4.y-COLLISION_BOX, vec4.z-COLLISION_BOX );
	AA[4] = __Vector3( vec4.x-COLLISION_BOX,	vec4.y+COLLISION_BOX, vec4.z+COLLISION_BOX );
	AA[5] = __Vector3( vec4.x+COLLISION_BOX,	vec4.y+COLLISION_BOX, vec4.z+COLLISION_BOX );
	AA[6] = __Vector3( vec4.x+COLLISION_BOX,	vec4.y+COLLISION_BOX, vec4.z-COLLISION_BOX );
	AA[7] = __Vector3( vec4.x-COLLISION_BOX,	vec4.y+COLLISION_BOX, vec4.z-COLLISION_BOX );

	// ����.
	*pIdx++ = 0;  *pIdx++ = 1;  *pIdx++ = 3;
	*pIdx++ = 2;  *pIdx++ = 3;  *pIdx++ = 1;

	// �ո�..
	*pIdx++ = 7;  *pIdx++ = 3;  *pIdx++ = 6;
	*pIdx++ = 2;  *pIdx++ = 6;  *pIdx++ = 3;

	// ����..
	*pIdx++ = 4;  *pIdx++ = 0;  *pIdx++ = 7;
	*pIdx++ = 3;  *pIdx++ = 7;  *pIdx++ = 0;

	// ������..
	*pIdx++ = 6;  *pIdx++ = 2;  *pIdx++ = 5;
	*pIdx++ = 1;  *pIdx++ = 5;  *pIdx++ = 2;

	// �޸�..
	*pIdx++ = 5;  *pIdx++ = 1;  *pIdx++ = 4;
	*pIdx++ = 0;  *pIdx++ = 4;  *pIdx++ = 1;

	// �ظ�..
	*pIdx++ = 7;  *pIdx++ = 6;  *pIdx++ = 4;
	*pIdx++ = 5;  *pIdx++ = 4;  *pIdx++ = 6;

	for ( int i = 0; i < 36; i += 3 )
	{
		boo = ::_IntersectTriangle( vOrig, vDir, AA[pIndex[i]], AA[pIndex[i+1]], AA[pIndex[i+2]], ftx, fty, ftz );
		if ( boo == TRUE )
			break;
	}
	Vec = vOrig + ftx*vDir;
}

bool CN3Terrain::CheckIncline(const __Vector3& vPos, const __Vector3& vDir, float fIncline)
{
	__Vector3 vNormal;
	this->GetNormal(vPos.x, vPos.z, vNormal);
	vNormal.Normalize();
	vNormal.y	= 0.0f;
	if ( vNormal.Magnitude() > fIncline && vNormal.Dot(vDir) <= 0.0f ) return true;
	return false;
}

bool CN3Terrain::CheckCollisionCamera(__Vector3& vEyeResult, const __Vector3& vAt, float fNP)
{
	float fHeight = this->GetHeight(vEyeResult.x, vEyeResult.z);
	float fDelta = fHeight - vEyeResult.y + fNP;
	if(fDelta < 0) return false;
	
	__Vector3 vDir = vAt - vEyeResult;
	vDir.Normalize();
	vDir.Set(0,1,0);

	vEyeResult += vDir * fDelta;
	return true;
}


bool CN3Terrain::CheckCollision(__Vector3& vPos, __Vector3& vDir, float fVelocity, __Vector3* vCol)
{
	float fHeight1, fHeight2;
	vDir.Normalize();

	fHeight1 = vPos.y - this->GetHeight(vPos.x, vPos.z);
	__Vector3 vNextPos = vPos + (fVelocity*CN3Base::s_fSecPerFrm*vDir);
	fHeight2 = vNextPos.y - this->GetHeight(vNextPos.x, vNextPos.z);
	if(fHeight1<=0) 
	{
		(*vCol) = vPos;
		(*vCol).y = this->GetHeight(vPos.x, vPos.z)+0.1f;
		return true;
	}
	if(fHeight1*fHeight2>0) return false; // both would be positive

	/////////////////////////////////////////////
	//�� �� �����ϰ� �Ϸ���..����...
	//
	(*vCol) = vPos;
	(*vCol).y = this->GetHeight(vPos.x, vPos.z)+0.1f;
	return true;
	//
	/////////////////////////////////////////////

	//�����ϰ� �Ϸ��� ������ ������...
	//�浹�ߴ�...
	RECT rt;
	rt.left = Real2Tile(vPos.x);
	rt.bottom = Real2Tile(vPos.z);
	rt.right = Real2Tile(vNextPos.x);
	rt.top = Real2Tile(vNextPos.z);

	if(rt.left > rt.right) 
	{
		int tmp = rt.left;
		rt.left =rt.right;
		rt.right = rt.left;
	}
	if(rt.bottom > rt.top)
	{
		int tmp = rt.top;
		rt.top =rt.bottom;
		rt.bottom = rt.top;
	}

	__Vector3 A,B,C;
	BOOL bCollision;
	__Vector3 vPick;
	float t,u,v;
	for(int ix=rt.left; ix<=rt.right;ix++)
	{
		for(int iz=rt.bottom; iz<=rt.top;iz++)
		{
			if((ix+iz)%2==1)				// ���.. �޼� ���ε�...
			{
				A.Set((float)ix*TILE_SIZE, GetHeight(ix*TILE_SIZE, iz*TILE_SIZE), (float)iz*TILE_SIZE);
				C.Set((float)(ix+1)*TILE_SIZE, GetHeight((ix+1)*TILE_SIZE, iz*TILE_SIZE), (float)iz*TILE_SIZE);
				B.Set((float)ix*TILE_SIZE, GetHeight(ix*TILE_SIZE, (iz+1)*TILE_SIZE), (float)(iz+1)*TILE_SIZE);

				bCollision = ::_IntersectTriangle(vPos, vDir, A, B, C, t, u, v, &vPick);
				if ( bCollision == TRUE )
				{
					(*vCol) = vPick;
					return true;
				}

				A.Set((float)(ix+1)*TILE_SIZE, GetHeight((ix+1)*TILE_SIZE, (iz+1)*TILE_SIZE), (float)(iz+1)*TILE_SIZE);
				B.Set((float)(ix+1)*TILE_SIZE, GetHeight((ix+1)*TILE_SIZE, iz*TILE_SIZE), (float)iz*TILE_SIZE);
				C.Set((float)ix*TILE_SIZE, GetHeight(ix*TILE_SIZE, (iz+1)*TILE_SIZE), (float)(iz+1)*TILE_SIZE);

				bCollision = ::_IntersectTriangle(vPos, vDir, A, B, C, t, u, v, &vPick);
				if ( bCollision == TRUE )
				{
					(*vCol) = vPick;
					return true;
				}
			}
			if((ix+iz)%2==0)
			{
				A.Set((float)ix*TILE_SIZE, GetHeight(ix*TILE_SIZE, (iz+1)*TILE_SIZE), (float)(iz+1)*TILE_SIZE);
				C.Set((float)ix*TILE_SIZE, GetHeight(ix*TILE_SIZE, iz*TILE_SIZE), (float)iz*TILE_SIZE);
				B.Set((float)(ix+1)*TILE_SIZE, GetHeight((ix+1)*TILE_SIZE, (iz+1)*TILE_SIZE), (float)(iz+1)*TILE_SIZE);

				bCollision = ::_IntersectTriangle(vPos, vDir, A, B, C, t, u, v, &vPick);
				if ( bCollision == TRUE )
				{
					(*vCol) = vPick;
					return true;
				}

				A.Set((float)(ix+1)*TILE_SIZE, GetHeight((ix+1)*TILE_SIZE, iz*TILE_SIZE), (float)iz*TILE_SIZE);
				B.Set((float)ix*TILE_SIZE, GetHeight(ix*TILE_SIZE, iz*TILE_SIZE), (float)iz*TILE_SIZE);
				C.Set((float)(ix+1)*TILE_SIZE, GetHeight((ix+1)*TILE_SIZE, (iz+1)*TILE_SIZE), (float)(iz+1)*TILE_SIZE);

				bCollision = ::_IntersectTriangle(vPos, vDir, A, B, C, t, u, v, &vPick);
				if ( bCollision == TRUE )
				{
					(*vCol) = vPick;
					return true;
				}
			}
		}
	}

	(*vCol) = vPos;
	(*vCol).y = this->GetHeight(vPos.x, vPos.z);
	return true;
}

bool CN3Terrain::LoadColorMap(const std::string& szFN)
{
	CUILoading* pUILoading = NULL;
#ifdef _N3GAME
	pUILoading = CGameProcedure::s_pUILoading;
#endif

	// One 128x128 colormap tile covers 4x4 patches (see SetPatchPos), so a map
	// of m_pat_MapSize patches needs (m_pat_MapSize + 3) / 4 tiles per axis.
	// The old (m_pat_MapSize * PATCH_PIXEL_SIZE) / COLORMAPTEX_SIZE computed
	// that same axis value and then used it as BOTH dimensions: for moradon
	// (32 patches) it asked 8x8 but iterated 1024 rows, reading 4096 textures
	// from a 64-texture file. Past end of file a texture read fails without
	// advancing the pointer, so the loading screen hung forever at 87%.
	int iSide = (m_pat_MapSize + 3) / 4;
	if(iSide < 1) iSide = 1;

	HANDLE hColorMapFile = CreateFile(szFN.c_str(), GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if(INVALID_HANDLE_VALUE == hColorMapFile)
	{
#ifdef _N3GAME
		CLogWriter::Write("Failed to load ColorMap - %s", szFN.c_str());
#endif
		m_iNumColorMap = 0;
		m_ppColorMapTex = NULL;
		return false;
	}

	m_iNumColorMap = iSide;
	m_ppColorMapTex = new CN3Texture* [m_iNumColorMap];
	for(int x=0;x<m_iNumColorMap;x++)
	{
		m_ppColorMapTex[x] = new CN3Texture [m_iNumColorMap];

		for(int i=0; i<m_iNumColorMap; ++i) {
			m_ppColorMapTex[x][i].m_iFileFormatVersion = m_iFileFormatVersion;
		}
	}

	DWORD dwFileSize = ::GetFileSize(hColorMapFile, NULL);
	int iTotal = m_iNumColorMap * m_iNumColorMap;

#ifdef _N3GAME
	CLogWriter::Write("CN3Terrain::LoadColorMap: '%s' %d patches -> %dx%d = %d textures, file %u bytes",
		szFN.c_str(), m_pat_MapSize, m_iNumColorMap, m_iNumColorMap, iTotal, dwFileSize);
#endif

	char szBuff[128];
	int iNumLoaded = 0;
	bool bUnreadable = false;
	for(int x=0;x<m_iNumColorMap && false == bUnreadable;x++)
	{
		for(int z=0;z<m_iNumColorMap;z++)
		{
			m_ppColorMapTex[x][z].m_iLOD = s_Options.iTexLOD_Terrain;
			if(m_ppColorMapTex[x][z].Load(hColorMapFile)) iNumLoaded++;
			else
			{
				// A failed read leaves the file pointer where it was, so retrying
				// the same bytes can never succeed. The whole file is one format,
				// so stop at the first refusal instead of looping.
				bUnreadable = true;
				break;
			}
		}
		if(bUnreadable) break;

		DWORD dwPos = ::SetFilePointer(hColorMapFile, 0, NULL, FILE_CURRENT);
		if(dwFileSize != INVALID_FILE_SIZE && dwPos >= dwFileSize && iNumLoaded < iTotal)
		{
#ifdef _N3GAME
			CLogWriter::Write("CN3Terrain::LoadColorMap: '%s' ended at texture %d/%d (offset %u of %u bytes)",
				szFN.c_str(), iNumLoaded, iTotal, dwPos, dwFileSize);
#endif
			break;
		}

		sprintf(szBuff, "Loading colormap %d %%", x * 100 / m_iNumColorMap);
		if(pUILoading) pUILoading->Render(szBuff, 60 + 15 * x / m_iNumColorMap);
	}

	CloseHandle(hColorMapFile);
#ifdef _N3GAME
	CLogWriter::Write("CN3Terrain::LoadColorMap: '%s' loaded %d of %d textures", szFN.c_str(), iNumLoaded, iTotal);
#endif

	// A colormap this build cannot decode would leave 64 empty textures bound on
	// the patches, and an empty texture modulates as white - the distant ground
	// would turn flat white. A neutral grey keeps it coherent; the patches the
	// player stands on draw their tile textures regardless of the colormap.
	if(0 == iNumLoaded && iTotal > 0)
	{
		for(int x=0;x<m_iNumColorMap;x++)
			for(int z=0;z<m_iNumColorMap;z++)
				m_ppColorMapTex[x][z].CreateSolid(D3DCOLOR_XRGB(128, 128, 128));

		CLogWriter::Write("CN3Terrain::LoadColorMap: '%s' is in a payload format this build cannot decode - distant ground will use a flat tint", szFN.c_str());
	}

	return iNumLoaded > 0;
}

CN3Texture* CN3Terrain::GetTileTex(int x, int z)
{
	if(x<0 || x>=m_ti_MapSize || z<0 || z>=m_ti_MapSize) return NULL;

	MAPDATA MapData;
	MapData = m_pMapData[(x*m_ti_MapSize) + z];

	// Tex1Idx is 1023 for a tile that uses the colormap only; indexing m_pTileTex
	// with it read past the array.
	if(NULL == m_pTileTex || MapData.Tex1Idx >= m_NumTileTex) return NULL;
	return &(m_pTileTex[MapData.Tex1Idx]);
}

bool CN3Terrain::GetTileTexInfo(float x, float z, TERRAINTILETEXINFO& TexInfo1, TERRAINTILETEXINFO& TexInfo2)
{
	int tx, tz;
	tx = (int)x / (int)TILE_SIZE;
	tz = (int)z / (int)TILE_SIZE;

	if(tx<0 || tx>=m_ti_MapSize || tz<0 || tz>=m_ti_MapSize) return false;

	MAPDATA MapData = m_pMapData[(tx*m_ti_MapSize) + tz];


	if (MapData.Tex1Idx >= m_NumTileTex)
	{
		TexInfo1.pTex = NULL;
		TexInfo1.u = TexInfo1.v = 0.0f;
	}
	else
	{
		TexInfo1.pTex = &(m_pTileTex[MapData.Tex1Idx]);
		TexInfo1.u = TexInfo1.v = 0.0f;
		//u1[0] = m_pRefTerrain->m_fTileDirU[dir1][2];
		//u1[1] = m_pRefTerrain->m_fTileDirU[dir1][0];
		//u1[2] = m_pRefTerrain->m_fTileDirU[dir1][1];
		//u1[3] = m_pRefTerrain->m_fTileDirU[dir1][3];

		//v1[0] = m_pRefTerrain->m_fTileDirV[dir1][2];
		//v1[1] = m_pRefTerrain->m_fTileDirV[dir1][0];
		//v1[2] = m_pRefTerrain->m_fTileDirV[dir1][1];
		//v1[3] = m_pRefTerrain->m_fTileDirV[dir1][3];

		//u2[0] = m_pRefTerrain->m_fTileDirU[dir2][2];
		//u2[1] = m_pRefTerrain->m_fTileDirU[dir2][0];
		//u2[2] = m_pRefTerrain->m_fTileDirU[dir2][1];
		//u2[3] = m_pRefTerrain->m_fTileDirU[dir2][3];

		//v2[0] = m_pRefTerrain->m_fTileDirV[dir2][2];
		//v2[1] = m_pRefTerrain->m_fTileDirV[dir2][0];
		//v2[2] = m_pRefTerrain->m_fTileDirV[dir2][1];
		//v2[3] = m_pRefTerrain->m_fTileDirV[dir2][3];

	}

	if (MapData.Tex2Idx >= m_NumTileTex)
	{
		TexInfo2.pTex = NULL;
		TexInfo2.u = TexInfo2.v = 0.0f;
	}
	else
	{
		TexInfo2.pTex = &(m_pTileTex[MapData.Tex2Idx]);
		TexInfo2.u = TexInfo2.v = 0.0f;
		//u1[0] = m_pRefTerrain->m_fTileDirU[dir1][2];
		//u1[1] = m_pRefTerrain->m_fTileDirU[dir1][0];
		//u1[2] = m_pRefTerrain->m_fTileDirU[dir1][1];
		//u1[3] = m_pRefTerrain->m_fTileDirU[dir1][3];

		//v1[0] = m_pRefTerrain->m_fTileDirV[dir1][2];
		//v1[1] = m_pRefTerrain->m_fTileDirV[dir1][0];
		//v1[2] = m_pRefTerrain->m_fTileDirV[dir1][1];
		//v1[3] = m_pRefTerrain->m_fTileDirV[dir1][3];

		//u2[0] = m_pRefTerrain->m_fTileDirU[dir2][2];
		//u2[1] = m_pRefTerrain->m_fTileDirU[dir2][0];
		//u2[2] = m_pRefTerrain->m_fTileDirU[dir2][1];
		//u2[3] = m_pRefTerrain->m_fTileDirU[dir2][3];

		//v2[0] = m_pRefTerrain->m_fTileDirV[dir2][2];
		//v2[1] = m_pRefTerrain->m_fTileDirV[dir2][0];
		//v2[2] = m_pRefTerrain->m_fTileDirV[dir2][1];
		//v2[3] = m_pRefTerrain->m_fTileDirV[dir2][3];

	}

	return true;
}
