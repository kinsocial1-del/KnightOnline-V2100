#include "UILoading.h"
#include "GameDef.h"
#include "GameEng.h"
#include "GameProcedure.h"
#include "UIManager.h"

#include "N3UIProgress.h"
#include "N3UIString.h"

#ifdef _DEBUG
#undef THIS_FILE
static char THIS_FILE[]=__FILE__;
#define new DEBUG_NEW
#endif

CUILoading::CUILoading()
{
	m_pText_Info = NULL;
	m_pText_Version = NULL;
	m_pProgress_Loading = NULL;
}

CUILoading::~CUILoading()
{
	CUILoading::Release();
}

void CUILoading::Release()
{
	CN3UIBase::Release();

	m_pText_Info = NULL;
	m_pText_Version = NULL;
	m_pProgress_Loading = NULL;
}

bool CUILoading::Load(HANDLE hFile)
{
	if(CN3UIBase::Load(hFile)==false) return false;

	m_pText_Version = (CN3UIString*)(CN3UIBase::GetChildByID("Text_Version")); 
	__ASSERT(m_pText_Version, "m_pText_Version NULL UI Component!!");
	if(m_pText_Version)
	{
		char szVersion[128];
		sprintf(szVersion, "Ver. %.3f", CURRENT_VERSION/1000.0f);
		m_pText_Version->SetString(szVersion);
	}
	m_pText_Info = (CN3UIString*)(CN3UIBase::GetChildByID("Text_Info")); 
	__ASSERT(m_pText_Info, "m_pText_Info NULL UI Component!!");
	
	m_pProgress_Loading = (CN3UIProgress*)(CN3UIBase::GetChildByID("Progress_Loading"));
	__ASSERT(m_pProgress_Loading, "m_pProgress_Loading NULL UI Component!!");

	this->SetPosCenter();
	// Every one of these children comes from the .uif and may be absent (the
	// asserts above are compiled out in Release). Dereferencing one of them
	// unconditionally crashed the client with an access violation in this
	// function the moment a character was selected.
	if(m_pText_Version) m_pText_Version->SetPos(10, 10);
	
	if(m_pProgress_Loading) m_pProgress_Loading->SetRange(0, 100);

	return true;
}

void CUILoading::Render(const std::string& szInfo, int iPercentage)
{
	if(m_pText_Info) m_pText_Info->SetString(szInfo);
	if(m_pProgress_Loading) m_pProgress_Loading->SetCurValue(iPercentage);

	D3DCOLOR crEnv = 0x00000000;
	CGameProcedure::s_pEng->Clear(crEnv);
	CN3Base::s_lpD3DDev->BeginScene();
	
	CN3UIBase::Tick();
	CUIManager::RenderStateSet();
	CN3UIBase::Render();
	CUIManager::RenderStateRestore();
	
	CN3Base::s_lpD3DDev->EndScene();
	CGameProcedure::s_pEng->Present(CN3Base::s_hWndBase);

	// Nothing in the client ever pumps the window queue, so a load that takes
	// more than a few seconds left the window answering nothing: Windows
	// declared it unresponsive and offered to close it, which looked like a
	// freeze part way through a loading bar. Keep the window serviced by
	// consuming just the paint messages this loop produces - dispatching
	// everything else here would let a message queued before the load
	// re-enter game code that is only half loaded.
	MSG msg;
	while(::PeekMessage(&msg, NULL, WM_PAINT, WM_PAINT, PM_REMOVE))
	{
		::ValidateRect(msg.hwnd, NULL);
	}
}
