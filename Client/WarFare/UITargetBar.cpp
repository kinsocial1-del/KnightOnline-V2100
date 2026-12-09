#include "resource.h"
#include "UITargetBar.h"

#include "N3UIProgress.h"
#include "N3UIString.h"

CUITargetBar::CUITargetBar()
{
	m_pProgressHP = NULL;
	m_pStringID = NULL;
	m_fTimeSendPacketLast = 0;
}

CUITargetBar::~CUITargetBar()
{
}

void CUITargetBar::Release()
{
	CN3UIBase::Release();

	m_pProgressHP = NULL;
	m_pStringID = NULL;
	m_fTimeSendPacketLast = 0;
}

void CUITargetBar::UpdateHP(int iHP, int iHPMax, bool bUpdateImmediately)
{
	__ASSERT(iHPMax > 0, "Invalid Max HP");
	if(iHP < 0 || iHPMax <= 0) 
		return;
	
	if(NULL == m_pProgressHP) 
		return;

	int iPercentage = iHP * 100 / iHPMax;

	if(bUpdateImmediately) m_pProgressHP->SetCurValue(iPercentage);
	else m_pProgressHP->SetCurValue(iPercentage, 0.5f, 50.0f);	
	return;
}

BOOL CUITargetBar::SetIDString(const std::string& szID, D3DCOLOR crID)
{
	m_pStringID->SetString(szID);
	m_pStringID->SetColor(crID);
	return TRUE;
}

bool CUITargetBar::Load(HANDLE hFile)
{
	if(CN3UIBase::Load(hFile)==false) 
		return false;
	
	CN3UIString* amountStr = new CN3UIString();
	amountStr->Init(this);

    m_pProgressHP = (CN3UIProgress*)GetChildByID("pro_target");	
	__ASSERT(m_pProgressHP, "m_pProgressHP NULL UI Component!!");
	
	m_pStringID = (CN3UIString*)GetChildByID("text_target");	
	__ASSERT(m_pStringID, "m_pStringID NULL UI Component!!");

	if(m_pProgressHP) m_pProgressHP->SetRange(0, 100);

	// The bar ships poison/curse overlays that this build never drives. A
	// CN3UIProgress keeps its fill at full width until it is given a range, and
	// the overlays are drawn after the HP bar, so the undriven curse bar covered
	// the whole target bar in solid purple and hid the HP fill as it changed.
	// The state bar hides its two for the same reason.
	CN3UIProgress* pOverlay = (CN3UIProgress*)GetChildByID("pro_poison");
	if(pOverlay) { pOverlay->SetRange(0, 100); pOverlay->SetVisible(false); }
	pOverlay = (CN3UIProgress*)GetChildByID("pro_curse");
	if(pOverlay) { pOverlay->SetRange(0, 100); pOverlay->SetVisible(false); }
	if(m_pStringID)
	{
		std::string szFontID; ::_LoadStringFromResource(IDS_FONT_ID, szFontID);	
		uint32_t dwH = m_pStringID->GetFontHeight();
		m_pStringID->SetFont(szFontID, dwH, FALSE, FALSE);
	}

	return true;
}
