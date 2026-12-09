#include "UINotice.h"
#include "GameProcedure.h"
#include "UIManager.h"

#include "N3UIString.h"
#include "N3UIScrollBar.h"
#include "N3UIButton.h"

#ifdef _DEBUG
#undef THIS_FILE
static char THIS_FILE[]=__FILE__;
#define new DEBUG_NEW
#endif

CUINotice::CUINotice()
{
	m_pText_Notice = NULL;
	m_pScrollBar = NULL;
	m_pBtn_OK = NULL;
}

CUINotice::~CUINotice()
{
	m_Texts.clear();
}

void CUINotice::Release()
{
	m_Texts.clear();
	CN3UIBase::Release();
}

bool CUINotice::Load(HANDLE hFile)
{
	if(CN3UIBase::Load(hFile)==false) return false;

	m_pText_Notice = (CN3UIString*)GetChildByID("Text_Notice");
	if(m_pText_Notice == NULL) m_pText_Notice = (CN3UIString*)GetChildByID("Text_notice");
	m_pScrollBar = (CN3UIScrollBar*)GetChildByID("ScrollBar");
	m_pBtn_OK = (CN3UIButton*)GetChildByID("Btn_Quit"); 
	if(m_pBtn_OK == NULL) m_pBtn_OK = (CN3UIButton*)GetChildByID("Btn_OK");
	if(m_pBtn_OK == NULL) m_pBtn_OK = (CN3UIButton*)GetChildByID("Btn_Close");

	if(m_pScrollBar) 
	{
		m_pScrollBar->SetRange(0, 100);
	}

	return true;
}

bool CUINotice::ReceiveMessage(CN3UIBase* pSender, uint32_t dwMsg)
{
	if (dwMsg == UIMSG_BUTTON_CLICK)
	{
		// The notice art has one OK/close control whose ID differs
		// between shipped .uif builds; any button click dismisses it.
		if(m_pText_Notice) m_pText_Notice->SetString("");
		SetVisible(false);
		return true;
	}

	if(NULL == pSender) 
		return false;

	if (dwMsg == UIMSG_SCROLLBAR_POS)
	{
		if(pSender == m_pScrollBar)
		{
			int iCurLinePos = m_pScrollBar->GetCurrentPos();
		}
	}

	return true;
}

void CUINotice::GenerateText()
{
	if(NULL == m_pText_Notice) 
		return;
	
	int iTextLen = 0;
	it_String it = m_Texts.begin(), itEnd = m_Texts.end();
	for(; it != itEnd; it++)
		iTextLen += it->size() + 3; // LineFeed, Carriage return

	if(iTextLen <= 0) return;

	std::vector<char> szBuff(iTextLen * 2, 0);

	it = m_Texts.begin(); itEnd = m_Texts.end();
	for(; it != itEnd; it++)
	{
		lstrcat(&(szBuff[0]), it->c_str());
		lstrcat(&(szBuff[0]), "\n");
	}

	m_pText_Notice->SetString(&(szBuff[0]));
}

bool CUINotice::OnKeyPress(int iKey)
{
	switch(iKey)
	{
	case SDL_SCANCODE_ESCAPE://DIK_ESCAPE:
	case SDL_SCANCODE_RETURN://DIK_RETURN:
		if(m_pText_Notice) m_pText_Notice->SetString("");
		SetVisible(false);
		return true;
	}

	return CN3UIBase::OnKeyPress(iKey);
}

uint32_t CUINotice::MouseProc(uint32_t dwFlags, const POINT& ptCur, const POINT& ptOld)
{
	// A hidden or outside click must fall through so the world and other
	// UI keep receiving input.
	if (!IsVisible() || !IsIn(ptCur.x, ptCur.y))
		return CN3UIBase::MouseProc(dwFlags, ptCur, ptOld);

	// The shipped notice art is text-only in some builds, so the visible
	// OK is part of the panel, not a button control. Dismiss before the
	// base class can turn the click into window movement.
	if (dwFlags & UI_MOUSE_LBCLICK)
	{
		if(m_pText_Notice) m_pText_Notice->SetString("");
		SetVisible(false);
		return UI_MOUSEPROC_DONESOMETHING;
	}

	return CN3UIBase::MouseProc(dwFlags, ptCur, ptOld);
}

void CUINotice::SetVisible(bool bVisible)
{
	CN3UIBase::SetVisible(bVisible);
	if(bVisible)
		CGameProcedure::s_pUIMgr->SetVisibleFocusedUI(this);
	else
		CGameProcedure::s_pUIMgr->ReFocusUI();//this_ui
}

void CUINotice::RemoveNotice()
{
	m_Texts.clear();
}
