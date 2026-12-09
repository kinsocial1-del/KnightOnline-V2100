// N3AnimControl.cpp: implementation of the CN3AnimControl class.
//
//////////////////////////////////////////////////////////////////////
#include "N3AnimControl.h"

#ifdef _DEBUG
#undef THIS_FILE
static char THIS_FILE[]=__FILE__;
#endif

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

CN3AnimControl::CN3AnimControl()
{
	m_dwType |= OBJ_ANIM_CONTROL;
}

CN3AnimControl::~CN3AnimControl()
{
}

void CN3AnimControl::Release()
{
	m_Datas.clear(); // animation Data List

	CN3BaseFileAccess::Release();
}

bool CN3AnimControl::Load(HANDLE hFile)
{
	if(m_Datas.size() > 0) this->Release();

	DWORD dwRWC = 0;
	int nCount = 0;

	// nCount decides how many records are pushed into the vector. A missing,
	// truncated or different-version .N3Anim - this install has NPCs whose
	// animation file does not match the client - produced a count in the
	// hundreds of millions and a single 1.16 GB allocation inside
	// MsgRecv_NPCIn, which killed the client on the first NPC packet.
	if(FALSE == ::ReadFile(hFile, &nCount, 4, &dwRWC, NULL) || dwRWC != 4)
	{
		CLogWriter::Write("CN3AnimControl::Load: cannot read the animation count of '%s'", m_szFileName.c_str());
		return false;
	}
	if(nCount < 0 || nCount > 4096)
	{
		CLogWriter::Write("CN3AnimControl::Load: implausible animation count %d in '%s'", nCount, m_szFileName.c_str());
		return false;
	}

	m_Datas.clear(); // animation Data List
	m_Datas.reserve(nCount);
	for(int i = 0; i < nCount; i++)
	{
		__AnimData Data;
		Data.Load(hFile);
		m_Datas.push_back(Data);
	}

	return true;
}

bool CN3AnimControl::ClipRangesSane()
{
	int nCount = (int)m_Datas.size();
	if(nCount <= 0) return false;

	for(int i = 0; i < nCount; i++)
	{
		const __AnimData& d = m_Datas[i];
		// One negated test covers NaN too: a NaN compares false everywhere. A
		// clip of a single frame (end == start) is legitimate and passes, and
		// so does fFrmPerSec == 0 in the shipped tables (a clip that holds its
		// start pose, since squeezing advances by fFrmPerSec * dt).
		if(!(d.fFrmStart >= 0.0f && d.fFrmStart <= 1000000.0f
			&& d.fFrmEnd >= d.fFrmStart && d.fFrmEnd <= 1000000.0f
			&& d.fFrmPerSec >= 0.0f && d.fFrmPerSec < 1000.0f))
			return false;
	}
	return true;
}

bool CN3AnimControl::ClampClipRanges(int nFrames)
{
	if(nFrames <= 0) return false;

	float fMax = (float)nFrames;
	bool bMoved = false;
	for(int i = 0; i < (int)m_Datas.size(); i++)
	{
		__AnimData& d = m_Datas[i];
		if(d.fFrmStart > fMax) { d.fFrmStart = fMax; bMoved = true; }
		if(d.fFrmEnd > fMax) { d.fFrmEnd = fMax; bMoved = true; }
		if(d.fFrmEnd < d.fFrmStart) { d.fFrmEnd = d.fFrmStart; bMoved = true; }
	}
	return bMoved;
}

bool CN3AnimControl::RepairClipRanges(int nFrames)
{
	int nCount = (int)m_Datas.size();
	if(nCount <= 0) return false;
	if(ClipRangesSane()) return false;

	if(nFrames < nCount) nFrames = nCount; // at least one frame per clip
	int nSlice = nFrames / nCount;

	for(int i = 0; i < nCount; i++)
	{
		__AnimData& d = m_Datas[i];
		d.fFrmStart = (float)(i * nSlice);
		d.fFrmEnd = (float)((i == nCount - 1) ? nFrames : (i + 1) * nSlice - 1);
		d.fFrmPerSec = 30.0f;
		d.fFrmPlugTraceStart = d.fFrmPlugTraceEnd = 0.0f;
		d.fFrmSound0 = d.fFrmSound1 = 0.0f;
		d.fFrmStrike0 = d.fFrmStrike1 = 0.0f;
		d.fTimeBlend = 0.25f;
		d.iBlendFlags = 0;
	}
	return true;
}

#ifdef _N3TOOL
bool CN3AnimControl::Save(HANDLE hFile)
{
	DWORD dwRWC = 0;

	int nL = 0;
	int iSize = m_Datas.size();
	WriteFile(hFile, &iSize, 4, &dwRWC, NULL);

	for(int i = 0; i < iSize; i++)
	{
		m_Datas[i].Save(hFile);
	}

	return true;
}
#endif // endof #ifdef _N3TOOL

#ifdef _N3TOOL
__AnimData* CN3AnimControl::Add()
{
	__AnimData Data;
	Data.szName = "No Name";
	m_Datas.push_back(Data);

	return &(m_Datas[m_Datas.size() - 1]);
}
#endif // endof #ifdef _N3TOOL

#ifdef _N3TOOL
__AnimData* CN3AnimControl::Insert(int nIndex)
{
	if(nIndex < 0 || nIndex >= m_Datas.size()) return NULL;
	
	it_Ani it = m_Datas.begin();
	for(int i = 0; i < nIndex; i++, it++);

	__AnimData Data;
	Data.szName = "No Name";
	it = m_Datas.insert(it, Data);

	return &(*it);
}
#endif // endof #ifdef _N3TOOL

#ifdef _N3TOOL
void CN3AnimControl::Swap(int nAni1, int nAni2)
{
	if(nAni1 == nAni2) return;
	if(nAni1 < 0 || nAni1 >= m_Datas.size()) return;
	if(nAni2 < 0 || nAni2 >= m_Datas.size()) return;

	__AnimData Tmp = m_Datas[nAni2];
	m_Datas[nAni2] = m_Datas[nAni1];
	m_Datas[nAni1] = Tmp;
}
#endif // endof #ifdef _N3TOOL

#ifdef _N3TOOL
void CN3AnimControl::Delete(int nIndex)
{
	if(nIndex < 0 || nIndex >= m_Datas.size()) return;

	it_Ani it = m_Datas.begin();
	for(int i = 0; i < nIndex; i++, it++);

	m_Datas.erase(it);
}
#endif // endof #ifdef _N3TOOL
