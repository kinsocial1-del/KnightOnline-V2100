#include "PacketDef.h"
#include "LocalInput.h"
#include "APISocket.h"
#include "resource.h"
#include "UISkillTreeDlg.h"
#include "LogWriter.h"

#include "GameProcedure.h"
#include "PlayerMySelf.h"

#include "N3UIIcon.h"

#include "GameProcMain.h"
#include "UIHotKeyDlg.h"
#include "MagicSkillMng.h"
#include "UIManager.h"

#include "N3UIArea.h"
#include "N3UIString.h"
#include "N3SndObj.h"

#ifdef _DEBUG
#undef THIS_FILE
static char THIS_FILE[]=__FILE__;
#endif

static int GetTierClass(int iClass, int iTier);
static int ClassForButton(const std::string& szID)
{
	if (CGameBase::s_pPlayer == NULL) return 0;
	int iPlayerClass = CGameBase::s_pPlayer->m_InfoBase.eClass;
	if (szID == "btn_public" || szID == "btn_master") return iPlayerClass;

	// btn_<family><tier>: 0 = 1st class, 1 = 2nd class, 2 = 3rd class.
	// Every page loads the player's own class tree set; the page number
	// and the caption pick the tier.
	static const char* aMap[] = {
		"btn_berserker", "btn_hunter", "btn_sorcerer", "btn_shaman",
		"btn_blade", "btn_ranger", "btn_mage", "btn_cleric",
	};
	for (int i = 0; i < 8; i++)
	{
		size_t n = strlen(aMap[i]);
		if (szID.size() == n + 1 && szID.compare(0, n, aMap[i]) == 0)
		{
			char cTier = szID[n];
			if (cTier < '0' || cTier > '2') return 0;
			return iPlayerClass;
		}
	}
	return 0;
}

static const int SKILL_MAX_LEVEL = 83;

static const char* GetClassName(int iClass)
{
	switch(iClass)
	{
		case CLASS_KARUS_WARRIOR: return "Warrior";
		case CLASS_KARUS_ROGUE: return "Rogue";
		case CLASS_KARUS_WIZARD: return "Wizard";
		case CLASS_KARUS_PRIEST: return "Priest";
		case CLASS_KARUS_BERSERKER: return "Berserker";
		case CLASS_KARUS_GUARDIAN: return "Guardian";
		case CLASS_KARUS_HUNTER: return "Hunter";
		case CLASS_KARUS_PENETRATOR: return "Penetrator";
		case CLASS_KARUS_SORCERER: return "Sorcerer";
		case CLASS_KARUS_NECROMANCER: return "Necromancer";
		case CLASS_KARUS_SHAMAN: return "Shaman";
		case CLASS_KARUS_DARKPRIEST: return "Dark Priest";
		case CLASS_ELMORAD_WARRIOR: return "Warrior";
		case CLASS_ELMORAD_ROGUE: return "Rogue";
		case CLASS_ELMORAD_WIZARD: return "Wizard";
		case CLASS_ELMORAD_PRIEST: return "Priest";
		case CLASS_ELMORAD_BLADE: return "Blade";
		case CLASS_ELMORAD_PROTECTOR: return "Protector";
		case CLASS_ELMORAD_RANGER: return "Ranger";
		case CLASS_ELMORAD_ASSASIN: return "Assassin";
		case CLASS_ELMORAD_MAGE: return "Mage";
		case CLASS_ELMORAD_ENCHANTER: return "Enchanter";
		case CLASS_ELMORAD_CLERIC: return "Cleric";
		case CLASS_ELMORAD_DRUID: return "Druid";
	}
	return "Unknown";
}

static int GetTierClass(int iClass, int iTier)
{
	int iOffset = iClass % 100;
	int iFamily = 0;
	if (iOffset == 1 || iOffset == 5 || iOffset == 6) iFamily = 1;
	else if (iOffset == 2 || iOffset == 7 || iOffset == 8) iFamily = 2;
	else if (iOffset == 3 || iOffset == 9 || iOffset == 10) iFamily = 3;
	else if (iOffset == 4 || iOffset == 11 || iOffset == 12) iFamily = 4;
	if (iFamily == 0)
		return iClass;

	if ((iClass / 100) == 2)
	{
		if (iTier == 1) return 201 + iFamily - 1;
		if (iTier == 2) return 205 + (iFamily - 1) * 2;
		return 206 + (iFamily - 1) * 2;
	}

	if (iTier == 1) return 101 + iFamily - 1;
	if (iTier == 2) return 105 + (iFamily - 1) * 2;
	return 106 + (iFamily - 1) * 2;
}

CUISkillTreeDlg::CUISkillTreeDlg()
{
	m_bOpenningNow = false;
	m_bClosingNow = false;	
	m_fMoveDelta = 0.0f; 

	m_iRBtnDownOffs = -1;

	int i, j, k;

	m_pStr_tree_name	= NULL;
	m_iCurKindOf		= 0;
	m_iViewClass		= 0;
	m_iCurSkillPage		= 0;

	for( i = 0; i < MAX_SKILL_FROM_SERVER; i++ )
		m_iSkillInfo[i] = NULL;

	for( i = 0; i < MAX_SKILL_KIND_OF; i++ )
	for( j = 0; j < MAX_SKILL_PAGE_NUM; j++ )
	for( k = 0; k < MAX_SKILL_IN_PAGE; k++ )
	m_pMySkillTree[i][j][k] = NULL;	
			
	CN3UIWndBase::m_sSkillSelectInfo.UIWnd = UIWND_HOTKEY;
	CN3UIWndBase::m_sSkillSelectInfo.pSkillDoneInfo = NULL;
}

CUISkillTreeDlg::~CUISkillTreeDlg()
{
	Release();
}

void CUISkillTreeDlg::Release()
{
	m_pStr_tree_name = NULL;
	CN3UIBase::Release();

	m_bOpenningNow = false;
	m_bClosingNow = false;	
	m_fMoveDelta = 0.0f; 

	int i, j, k;

	for( i = 0; i < MAX_SKILL_KIND_OF; i++ )
	{
		for( j = 0; j < MAX_SKILL_PAGE_NUM; j++ )
		{
			for( k = 0; k < MAX_SKILL_IN_PAGE; k++ )
			{
				if ( m_pMySkillTree[i][j][k] != NULL )
				{
					delete m_pMySkillTree[i][j][k];
					m_pMySkillTree[i][j][k] = NULL;
				}
			}
		}
	}

	if ( (CN3UIWndBase::m_sSkillSelectInfo.pSkillDoneInfo != NULL) && (CN3UIWndBase::m_sSkillSelectInfo.UIWnd == UIWND_SKILL_TREE) )
	{
		delete CN3UIWndBase::m_sSkillSelectInfo.pSkillDoneInfo;
		CN3UIWndBase::m_sSkillSelectInfo.pSkillDoneInfo = NULL;
	}
}

bool CUISkillTreeDlg::HasIDSkill(int iID)
{
	int i, j, k;

	for( i = 0; i < MAX_SKILL_KIND_OF; i++ )
	for( j = 0; j < MAX_SKILL_PAGE_NUM; j++ )
	for( k = 0; k < MAX_SKILL_IN_PAGE; k++ )
		if (m_pMySkillTree[i][j][k] != NULL)
		{
			if (m_pMySkillTree[i][j][k]->pSkill->SkllNum == iID)
				return true;
		}

	return false;
}

void CUISkillTreeDlg::UpdateDisableCheck()
{
	int i, j, k;
	uint32_t bitMask;

	for( i = 0; i < MAX_SKILL_KIND_OF; i++ )
		for( j = 0; j < MAX_SKILL_PAGE_NUM; j++ )
			for( k = 0; k < MAX_SKILL_IN_PAGE; k++ )
				if ( m_pMySkillTree[i][j][k] != NULL )
				{
					bitMask = UISTYLE_ICON_SKILL;
					if (!CGameProcedure::s_pProcMain->m_pMagicSkillMng->CheckValidSkillMagic(m_pMySkillTree[i][j][k]->pSkill))
						bitMask |= UISTYLE_DISABLE_SKILL;
					m_pMySkillTree[i][j][k]->pUIIcon->SetStyle(bitMask);
				}
}

void CUISkillTreeDlg::Tick()
{
	if(m_bOpenningNow)
	{
		POINT ptCur = this->GetPos();
		RECT rc = this->GetRegion();
		float fWidth = (float)(rc.right - rc.left);

		float fDelta = 5000.0f * CN3Base::s_fSecPerFrm;
		fDelta *= (fWidth - m_fMoveDelta) / fWidth;
		if(fDelta < 2.0f) fDelta = 2.0f;
		m_fMoveDelta += fDelta;

		int iXLimit = CN3Base::s_CameraData.vp.Width - (int)fWidth;
		ptCur.x = CN3Base::s_CameraData.vp.Width - (int)m_fMoveDelta;
		if(ptCur.x <= iXLimit)
		{
			ptCur.x = iXLimit;
			m_bOpenningNow = false;
		}

		this->SetPos(ptCur.x, ptCur.y);
	}
	else if(m_bClosingNow) 
	{
		POINT ptCur = this->GetPos();
		RECT rc = this->GetRegion();
		float fWidth = (float)(rc.right - rc.left);

		float fDelta = 5000.0f * CN3Base::s_fSecPerFrm;
		fDelta *= (fWidth - m_fMoveDelta) / fWidth;
		if(fDelta < 2.0f) fDelta = 2.0f;
		m_fMoveDelta += fDelta;

		int iXLimit = CN3Base::s_CameraData.vp.Width;
		ptCur.x = CN3Base::s_CameraData.vp.Width - (int)(fWidth - m_fMoveDelta);
		if(ptCur.x >= iXLimit)
		{
			ptCur.x = iXLimit;
			m_bClosingNow = false;

			this->SetVisibleWithNoSound(false, false, true); 
		}

		this->SetPos(ptCur.x, ptCur.y);
	}

	CN3UIBase::Tick();
}

uint32_t CUISkillTreeDlg::MouseProc(uint32_t dwFlags, const POINT& ptCur, const POINT& ptOld)
{
	uint32_t dwRet = UI_MOUSEPROC_NONE;
	if ( !IsVisible() ) { dwRet |= CN3UIBase::MouseProc(dwFlags, ptCur, ptOld);  return dwRet; }
	if (CN3UIWndBase::m_sRecoveryJobInfo.m_bWaitFromServer) { dwRet |= CN3UIBase::MouseProc(dwFlags, ptCur, ptOld);  return dwRet; }

	if ( GetState() == UI_STATE_ICON_MOVING ) 
	{
		if(CN3UIWndBase::m_sSkillSelectInfo.pSkillDoneInfo && CN3UIWndBase::m_sSkillSelectInfo.pSkillDoneInfo->pUIIcon)
		{
			CN3UIWndBase::m_sSkillSelectInfo.pSkillDoneInfo->pUIIcon->SetRegion(GetSampleRect());
			CN3UIWndBase::m_sSkillSelectInfo.pSkillDoneInfo->pUIIcon->SetMoveRect(GetSampleRect());
		}
	}

	return CN3UIWndBase::MouseProc(dwFlags, ptCur, ptOld);
}

int CUISkillTreeDlg::GetIndexInArea(POINT pt)
{
	CN3UIArea* pArea;
	RECT	rect;

	for (int i = 0; i < MAX_SKILL_IN_PAGE; i++)
	{
		pArea = CN3UIWndBase::GetChildAreaByiOrder(UI_AREA_TYPE_SKILL_TREE, i);
		if (pArea == NULL) continue;
		rect = pArea->GetRegion();

		if ( (pt.x >= rect.left) && (pt.x <= rect.right) && (pt.y >= rect.top) && (pt.y <= rect.bottom) )
			return i;
	}

	return -1;
}	

bool CUISkillTreeDlg::ReceiveMessage(CN3UIBase* pSender, uint32_t dwMsg)
{
	if(NULL == pSender) return false;

	if (dwMsg == UIMSG_BUTTON_CLICK)					
	{
		if(pSender->m_szID == "btn_close")
			Close();

		if(pSender->m_szID == "btn_left")
			PageLeft();
		if(pSender->m_szID == "btn_right")
			PageRight();

		if(pSender->m_szID == "btn_0")
			PointPushUpButton(1);
		if(pSender->m_szID == "btn_1")
			PointPushUpButton(2);
		if(pSender->m_szID == "btn_2")
			PointPushUpButton(3);
		if(pSender->m_szID == "btn_3")
			PointPushUpButton(4);
		if(pSender->m_szID == "btn_4")
			PointPushUpButton(5);
		if(pSender->m_szID == "btn_5")
			PointPushUpButton(6);
		if(pSender->m_szID == "btn_6")
			PointPushUpButton(7);
		if(pSender->m_szID == "btn_7")
			PointPushUpButton(8);
		if (pSender->m_szID == "btn_8")
			PointPushUpButton(9);

		//..
		if(pSender->m_szID == "btn_public")
		{
			SetPageInIconRegion(0, 0);
		}
		else
		{
			int iBtnClass = ClassForButton(pSender->m_szID);
			if(iBtnClass) SetViewClass(iBtnClass);
		}
		if( (pSender->m_szID == "btn_ranger0") || (pSender->m_szID == "btn_blade0") || (pSender->m_szID == "btn_mage0") || 
				(pSender->m_szID == "btn_cleric0") || (pSender->m_szID == "btn_hunter0") || (pSender->m_szID == "btn_berserker0") || 
				(pSender->m_szID == "btn_sorcerer0") || (pSender->m_szID == "btn_shaman0") )
			SetPageInIconRegion(1, 0);
		if( (pSender->m_szID == "btn_ranger1") || (pSender->m_szID == "btn_blade1") || (pSender->m_szID == "btn_mage1") || 
				(pSender->m_szID == "btn_cleric1") || (pSender->m_szID == "btn_hunter1") || (pSender->m_szID == "btn_berserker1") || 
				(pSender->m_szID == "btn_sorcerer1") || (pSender->m_szID == "btn_shaman1") )
			SetPageInIconRegion(2, 0);
		if( (pSender->m_szID == "btn_ranger2") || (pSender->m_szID == "btn_blade2") || (pSender->m_szID == "btn_mage2") || 
				(pSender->m_szID == "btn_cleric2") || (pSender->m_szID == "btn_hunter2") || (pSender->m_szID == "btn_berserker2") || 
				(pSender->m_szID == "btn_sorcerer2") || (pSender->m_szID == "btn_shaman2") )
			SetPageInIconRegion(3, 0);
		if ((pSender->m_szID == "btn_master"))
			SetPageInIconRegion(4, 0);
	}

// Temp Define
#define FAIL_CODE {		\
				SetState(UI_STATE_COMMON_NONE);	\
				return false;	\
			}

	__IconItemSkill* spSkill, *spSkillCopy;

	uint32_t dwLBitMask = 0x000f0000;
	uint32_t dwRBitMask = 0x0f000000;
	uint32_t dwBitMask = dwLBitMask | dwRBitMask;

	POINT ptCur = CGameProcedure::s_pLocalInput->MouseGetPos();
	uint32_t bitMask;

	switch (dwMsg & dwBitMask)
	{
		case UIMSG_ICON_RDOWN_FIRST:
			m_iRBtnDownOffs = GetIndexInArea(ptCur);
			break;

		case UIMSG_ICON_RUP:
			{
				int iRBtn = GetIndexInArea(ptCur);
				if (iRBtn != -1 && m_iRBtnDownOffs != -1 && m_iRBtnDownOffs == iRBtn)
				{
					CUIHotKeyDlg* pDlg = CGameProcedure::s_pProcMain->m_pUIHotKeyDlg;
					int iIndex;
					if (pDlg->GetEmptySlotIndex(iIndex))
					{
						// Get Item..
						spSkill = GetHighlightIconItem((CN3UIIcon* )pSender);
						if (spSkill == NULL || spSkill->pSkill == NULL)
						{
							CLogWriter::Write("[SKILL] right-click: the icon is not on the current page");
							break;
						}
						if (CheckSkillCanBeUse(spSkill->pSkill))
						{
							spSkillCopy = new __IconItemSkill();
							spSkillCopy->pSkill = spSkill->pSkill;
							spSkillCopy->szIconFN = spSkill->szIconFN;

							spSkillCopy->pUIIcon = new CN3UIIcon;
							spSkillCopy->pUIIcon->Init(this);
							spSkillCopy->pUIIcon->SetTex(spSkill->szIconFN);
							spSkillCopy->pUIIcon->SetUVRect(0, 0, 1, 1);
							spSkillCopy->pUIIcon->SetUIType(UI_TYPE_ICON);

							bitMask = UISTYLE_ICON_SKILL;
							if (!CGameProcedure::s_pProcMain->m_pMagicSkillMng->CheckValidSkillMagic(spSkillCopy->pSkill))
							bitMask |= UISTYLE_DISABLE_SKILL;
							spSkillCopy->pUIIcon->SetStyle(bitMask);

							// Save Select Info..
							CN3UIWndBase::m_sSkillSelectInfo.UIWnd = UIWND_SKILL_TREE;
							CN3UIWndBase::m_sSkillSelectInfo.pSkillDoneInfo = spSkillCopy;

							if (!pDlg->SetReceiveSelectedSkill(iIndex))
							{
								if (spSkillCopy->pUIIcon)
								{
									spSkillCopy->pUIIcon->Release();
									delete spSkillCopy->pUIIcon;
									spSkillCopy->pUIIcon = NULL;
								}
								delete spSkillCopy;
								spSkillCopy = NULL;
							}

							CN3UIWndBase::m_sSkillSelectInfo.pSkillDoneInfo = NULL;
							pDlg->CloseIconRegistry();
						}
					}
				}
			}
			break;

		case UIMSG_ICON_DOWN_FIRST:
			// Get Item..
			spSkill = GetHighlightIconItem((CN3UIIcon* )pSender);
			if (spSkill == NULL || spSkill->pSkill == NULL)
			{
				CLogWriter::Write("[SKILL] drag: the icon is not on the current page");
				break;
			}

			spSkillCopy = new __IconItemSkill();
			spSkillCopy->pSkill = spSkill->pSkill;
			spSkillCopy->szIconFN = spSkill->szIconFN;

			spSkillCopy->pUIIcon = new CN3UIIcon;
			spSkillCopy->pUIIcon->Init(this);
			spSkillCopy->pUIIcon->SetTex(spSkill->szIconFN);
			spSkillCopy->pUIIcon->SetUVRect(0,0,1,1);
			spSkillCopy->pUIIcon->SetUIType(UI_TYPE_ICON);

			bitMask = UISTYLE_ICON_SKILL;
			if (!CGameProcedure::s_pProcMain->m_pMagicSkillMng->CheckValidSkillMagic(spSkillCopy->pSkill))
				bitMask |= UISTYLE_DISABLE_SKILL;
			spSkillCopy->pUIIcon->SetStyle(bitMask);

			spSkillCopy->pUIIcon->SetRegion(GetSampleRect());
			spSkillCopy->pUIIcon->SetMoveRect(GetSampleRect());

			// Save Select Info..
			CN3UIWndBase::m_sSkillSelectInfo.UIWnd = UIWND_SKILL_TREE;
			CN3UIWndBase::m_sSkillSelectInfo.pSkillDoneInfo = spSkillCopy;
			break;

		case UIMSG_ICON_DOWN:
			if ( GetState()  == UI_STATE_ICON_MOVING )
			{
				if(CN3UIWndBase::m_sSkillSelectInfo.pSkillDoneInfo && CN3UIWndBase::m_sSkillSelectInfo.pSkillDoneInfo->pUIIcon)
				{
					CN3UIWndBase::m_sSkillSelectInfo.pSkillDoneInfo->pUIIcon->SetRegion(GetSampleRect());
					CN3UIWndBase::m_sSkillSelectInfo.pSkillDoneInfo->pUIIcon->SetMoveRect(GetSampleRect());
				}
			}
			break;

		case UIMSG_ICON_UP:
			{
				CUIHotKeyDlg* pDlg = CGameProcedure::s_pProcMain->m_pUIHotKeyDlg;
				if ( !IsIn(ptCur.x, ptCur.y) && pDlg->IsIn(ptCur.x, ptCur.y) )
				{
					if (!pDlg->IsSelectedSkillInRealIconArea())
					{
						spSkill = CN3UIWndBase::m_sSkillSelectInfo.pSkillDoneInfo;
						if (spSkill)
						{
							if (spSkill->pUIIcon)
							{
								RemoveChild(spSkill->pUIIcon);
								spSkill->pUIIcon->Release();
								delete spSkill->pUIIcon;
								spSkill->pUIIcon = NULL;
							}
							delete spSkill;
							spSkill = NULL;
						}
					}
				}
				else
				{
					spSkill = CN3UIWndBase::m_sSkillSelectInfo.pSkillDoneInfo;
					if (spSkill)
					{
						if (spSkill->pUIIcon)
						{
							RemoveChild(spSkill->pUIIcon);
							spSkill->pUIIcon->Release();
							delete spSkill->pUIIcon;
							spSkill->pUIIcon = NULL;
						}
						delete spSkill;
						spSkill = NULL;
					}
				}

				CN3UIWndBase::m_sSkillSelectInfo.pSkillDoneInfo = NULL;
				SetState(UI_STATE_COMMON_NONE);
				pDlg->CloseIconRegistry();
			}
			break;

		case UIMSG_ICON_DBLCLK:
			SetState(UI_STATE_COMMON_NONE);
			break;
	}

	return false;
}

void CUISkillTreeDlg::PageLeft()
{
	if ( m_iCurSkillPage == 0 )
		return;

	SetPageInIconRegion(m_iCurKindOf, m_iCurSkillPage-1);
}

void CUISkillTreeDlg::PageRight()
{
	if ( m_iCurSkillPage == MAX_SKILL_PAGE_NUM - 1 )
		return;

	SetPageInIconRegion(m_iCurKindOf, m_iCurSkillPage+1);
}

void CUISkillTreeDlg::PointPushUpButton(int iValue)
{
	if (iValue == 9)
	{
		CLogWriter::Write("[SKILL] row 9 refused: this client has no tree 9");
		CGameProcedure::s_pProcMain->MsgOutput("Skill tree 9 is not supported by this client.", 0xffff3b3b);
		return;
	}
	if (iValue < 1 || iValue > 8)
	{
		CLogWriter::Write("[SKILL] row %d is not a valid skill point row", iValue);
		return;
	}

	int iCurKindOfBackup, iCurSkillPageBackup;
	iCurKindOfBackup	= m_iCurKindOf;
	iCurSkillPageBackup	= m_iCurSkillPage;

	int iSkillExtra;
	int iSkillPoint;
	std::string str;
	CN3UIString* pStrName, *pStrName2;
	pStrName = (CN3UIString* )GetChildByID("string_skillpoint"); __ASSERT(pStrName, "skill tree row string missing");
	if (pStrName == NULL)
	{
		CLogWriter::Write("[SKILL] row %d: the free point string is missing", iValue);
		return;
	}
	str = pStrName->GetString();
	iSkillExtra = atoi(str.c_str());

	CLogWriter::Write("[SKILL] click row=%d free=%d level=%d class=%d",
		iValue, iSkillExtra, CGameBase::s_pPlayer->m_InfoBase.iLevel, CGameBase::s_pPlayer->m_InfoBase.eClass);

	if ( iSkillExtra == 0 )
	{
		CLogWriter::Write("[SKILL] row %d refused: no free points", iValue);
		std::string szMsg;
		::_LoadStringFromResource(IDS_SKILL_POINT_EXTRA_NOT_EXIST, szMsg);
		CGameProcedure::s_pProcMain->MsgOutput(szMsg, 0xffff3b3b);	
		return;
	}

	if ((iValue == 1) ||(iValue == 2) || (iValue == 3) ||(iValue == 4))
	{
		CLogWriter::Write("[SKILL] row %d refused: this row is not used", iValue);
		std::string szMsg;
		::_LoadStringFromResource(IDS_SKILL_POINT_NOT_YET, szMsg);
		CGameProcedure::s_pProcMain->MsgOutput(szMsg, 0xffff3b3b);	
		return;
	}

	switch (iValue)
	{
		case 5:	case 6:	case 7: case 8:
			{
				switch ( CGameBase::s_pPlayer->m_InfoBase.eNation )
				{
					case NATION_KARUS:			
						switch ( CGameBase::s_pPlayer->m_InfoBase.eClass )
						{
							case CLASS_KARUS_WARRIOR:
							case CLASS_KARUS_ROGUE:
							case CLASS_KARUS_WIZARD:
							case CLASS_KARUS_PRIEST:
								{
									CLogWriter::Write("[SKILL] row %d refused: first class change needed", iValue);
									std::string szMsg;
									::_LoadStringFromResource(IDS_SKILL_POINT_BEFORE_CLASS_CHANGE, szMsg);
									CGameProcedure::s_pProcMain->MsgOutput(szMsg, 0xffff3b3b);	
									return;
								}
								break;
						}
						break;
				
					case NATION_ELMORAD:		
						switch ( CGameBase::s_pPlayer->m_InfoBase.eClass )
						{
							case CLASS_ELMORAD_WARRIOR:
							case CLASS_ELMORAD_ROGUE:
							case CLASS_ELMORAD_WIZARD:
							case CLASS_ELMORAD_PRIEST:
								{
									CLogWriter::Write("[SKILL] row %d refused: first class change needed", iValue);
									std::string szMsg;
									::_LoadStringFromResource(IDS_SKILL_POINT_BEFORE_CLASS_CHANGE, szMsg);
									CGameProcedure::s_pProcMain->MsgOutput(szMsg, 0xffff3b3b);	
									return;
								}
								break;
						}
						break;
				}
			}
		break;
	}

	if (iValue == 7 && (CGameBase::s_pPlayer->m_InfoBase.eClass % 2) != 0)
	{
		CLogWriter::Write("[SKILL] row 7 refused: third class change needed, class=%d", CGameBase::s_pPlayer->m_InfoBase.eClass);
		CGameProcedure::s_pProcMain->MsgOutput("The third class tree needs the Expert class change.", 0xffff3b3b);
		return;
	}

	if (iValue == 8)
	{
		switch ( CGameBase::s_pPlayer->m_InfoBase.eNation )
		{
			case NATION_KARUS:
				switch ( CGameBase::s_pPlayer->m_InfoBase.eClass )
				{
					case CLASS_KARUS_SORCERER:
					case CLASS_KARUS_HUNTER:
					case CLASS_KARUS_SHAMAN:
						{
							CLogWriter::Write("[SKILL] row %d refused: this class has no Master tree yet", iValue);
							std::string szMsg;
							::_LoadStringFromResource(IDS_SKILL_POINT_NOT_YET, szMsg);
							CGameProcedure::s_pProcMain->MsgOutput(szMsg, 0xffff3b3b);	
							return;
						}
						break;
				}
				break;

			case NATION_ELMORAD:
				switch ( CGameBase::s_pPlayer->m_InfoBase.eClass )
				{
					case CLASS_ELMORAD_MAGE:
					case CLASS_ELMORAD_RANGER:
					case CLASS_ELMORAD_CLERIC:
						{
							CLogWriter::Write("[SKILL] row %d refused: this class has no Master tree yet", iValue);
							std::string szMsg;
							::_LoadStringFromResource(IDS_SKILL_POINT_NOT_YET, szMsg);
							CGameProcedure::s_pProcMain->MsgOutput(szMsg, 0xffff3b3b);	
							return;
						}
						break;
				}
				break;
		}
	}

	// The + rows are global: the packet carries the tree number, so a row can
	// be used from any page. The page only changes which icons are visible.
	char szRow[16];
	snprintf(szRow, sizeof(szRow), "string_%d", iValue - 1);
	pStrName2 = (CN3UIString*)GetChildByID(szRow);
	__ASSERT(pStrName2, "skill tree row string missing");
	if (pStrName2 == NULL)
	{
		CLogWriter::Write("[SKILL] row %d: the point string %s is missing", iValue, szRow);
		return;
	}

	str = pStrName2->GetString();
	iSkillPoint = atoi(str.c_str());

	if ( iSkillPoint >= CGameBase::s_pPlayer->m_InfoBase.iLevel )
	{
		CLogWriter::Write("[SKILL] row %d refused: row points %d >= level %d", iValue, iSkillPoint, CGameBase::s_pPlayer->m_InfoBase.iLevel);
		std::string szMsg;
		::_LoadStringFromResource(IDS_SKILL_UP_INVALID, szMsg);
		CGameProcedure::s_pProcMain->MsgOutput(szMsg, 0xffff3b3b);	
		return;
	}

	if (iValue == 8)
	{
		int iMaxLevel = SKILL_MAX_LEVEL;
		int iLevel = CGameBase::s_pPlayer->m_InfoBase.iLevel;
		if (iLevel < iMaxLevel) iMaxLevel = iLevel;
		int iMasterCap = iMaxLevel - 60;
		if (iMasterCap < 0) iMasterCap = 0;

		if (iSkillPoint >= iMasterCap)
		{
			char szMsg[256];
			snprintf(szMsg, sizeof(szMsg), "Master skills are capped at %d points for level %d. You have %d. Use a skill reset to free the extra points.", iMasterCap, iLevel, iSkillPoint);
			CLogWriter::Write("[SKILL] row 8 refused: master cap=%d points=%d level=%d", iMasterCap, iSkillPoint, iLevel);
			CGameProcedure::s_pProcMain->MsgOutput(szMsg, 0xffff3b3b);
			return;
		}
	}

	uint8_t byBuff[4];
	int iOffset = 0;
	CAPISocket::MP_AddByte(byBuff, iOffset, WIZ_SKILLPT_CHANGE);
	CAPISocket::MP_AddByte(byBuff, iOffset, (uint8_t)iValue);
	CLogWriter::Write("[SKILL] send row=%d free=%d rowpoints=%d level=%d", iValue, iSkillExtra, iSkillPoint, CGameBase::s_pPlayer->m_InfoBase.iLevel);
	CGameProcedure::s_pSocket->Send(byBuff, iOffset);

	iSkillExtra--;
	pStrName->SetStringAsInt(iSkillExtra);
	m_iSkillInfo[0] = iSkillExtra;

	printf("Send to Server Skill point up index %d\n", iValue);

	iSkillPoint++;
	pStrName2->SetStringAsInt(iSkillPoint);
	switch(iValue)	
	{
		case 1:			
			m_iSkillInfo[1] = iSkillPoint;
			break;
		case 2:			
			m_iSkillInfo[2] = iSkillPoint;
			break;
		case 3:			
			m_iSkillInfo[3] = iSkillPoint;
			break;
		case 4:			
			m_iSkillInfo[4] = iSkillPoint;
			break;
		case 5:			
			m_iSkillInfo[5] = iSkillPoint;
			break;
		case 6:			
			m_iSkillInfo[6] = iSkillPoint;
			break;
		case 7:			
			m_iSkillInfo[7] = iSkillPoint;
			break;
		case 8:			
			m_iSkillInfo[8] = iSkillPoint;
			break;
	}

	CLogWriter::Write("[SKILL] local row=%d now=%d free=%d", iValue, iSkillPoint, iSkillExtra);

	switch(iValue)
	{
		case 5:
		case 6:
		case 7:
		case 8:
			InitIconUpdate();	
			break;
	}

	SetPageInIconRegion(iCurKindOfBackup, iCurSkillPageBackup);
}

void CUISkillTreeDlg::Render()
{
	if (!m_bVisible) return;
	__IconItemSkill* spSkill = NULL;

	TooltipRenderDisable();

	for(UIListReverseItor itor = m_Children.rbegin(); m_Children.rend() != itor; ++itor)
	{
		CN3UIBase* pChild = (*itor);
		if ( (GetState() == UI_STATE_ICON_MOVING) && (pChild->UIType() == UI_TYPE_ICON) && (CN3UIWndBase::m_sSkillSelectInfo.pSkillDoneInfo) &&
			(CN3UIWndBase::m_sSkillSelectInfo.pSkillDoneInfo->pUIIcon) &&
			((CN3UIIcon *)pChild == CN3UIWndBase::m_sSkillSelectInfo.pSkillDoneInfo->pUIIcon) )	
			continue;

		pChild->Render();
		if ((pChild->UIType() == UI_TYPE_ICON) && (pChild->GetStyle() & UISTYLE_ICON_HIGHLIGHT) && (GetState() == UI_STATE_COMMON_NONE) )
		{
			spSkill = GetHighlightIconItem( (CN3UIIcon* )pChild );
			TooltipRenderEnable(spSkill);
		}
	}

	CheckButtonTooltipRenderEnable();

	if ( (GetState() == UI_STATE_ICON_MOVING) && (CN3UIWndBase::m_sSkillSelectInfo.pSkillDoneInfo)
		&& (CN3UIWndBase::m_sSkillSelectInfo.pSkillDoneInfo->pUIIcon) ) 
		CN3UIWndBase::m_sSkillSelectInfo.pSkillDoneInfo->pUIIcon->Render();		
}

void CUISkillTreeDlg::CheckButtonTooltipRenderEnable()
{
#define IN_RECT(a, b)	 ((a.left < b.x) && (a.right > b.x) && (a.top < b.y) && (a.bottom > b.y))

	RECT rect[MAX_SKILL_KIND_OF]; 
	memset(rect, 0, sizeof(RECT)*MAX_SKILL_KIND_OF);

	// A missing button leaves its region empty, so that slot simply never shows a
	// tooltip instead of dereferencing a null pointer.
	auto clickRect = [this](const char* pszID) -> RECT {
		CN3UIButton* pBtn = (CN3UIButton*)GetChildByID(pszID);
		RECT rc = { 0, 0, 0, 0 };
		if (pBtn) rc = pBtn->GetClickRect();
		return rc;
	};

	rect[SKILL_DEF_BASIC]		= clickRect("btn_public");

	switch ( CGameBase::s_pPlayer->m_InfoBase.eNation )
	{
		case NATION_ELMORAD:
			rect[SKILL_DEF_SPECIAL0]	= clickRect("btn_blade0");
			rect[SKILL_DEF_SPECIAL1]	= clickRect("btn_blade1");
			rect[SKILL_DEF_SPECIAL2]	= clickRect("btn_blade2");
			break;
		case NATION_KARUS:
			rect[SKILL_DEF_SPECIAL0]	= clickRect("btn_berserker0");
			rect[SKILL_DEF_SPECIAL1]	= clickRect("btn_berserker1");
			rect[SKILL_DEF_SPECIAL2]	= clickRect("btn_berserker2");
			break;
	}

	POINT ptCur = CGameProcedure::s_pLocalInput->MouseGetPos();

	for( int i = 0; i < MAX_SKILL_KIND_OF; i++ )
	{
		if (IN_RECT(rect[i], ptCur))
			ButtonTooltipRender(i);
	}
}

void CUISkillTreeDlg::ButtonTooltipRender(int iIndex)
{
	std::string szStr;
	char pszDesc[256];		memset(pszDesc, 0, sizeof(char)*256);
	if (NULL == m_pStr_info) return;
	if (!m_pStr_info->IsVisible())	m_pStr_info->SetVisible(true);

	switch (iIndex)
	{
		case SKILL_DEF_BASIC:
			::_LoadStringFromResource(IDS_SKILL_INFO_BASE, szStr);
			snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());
			break;

		case SKILL_DEF_SPECIAL0:
			switch ( CGameBase::s_pPlayer->m_InfoBase.eClass )
			{
				case CLASS_ELMORAD_BLADE:
				case CLASS_ELMORAD_PROTECTOR:
				case CLASS_KARUS_BERSERKER:
				case CLASS_KARUS_GUARDIAN:
					::_LoadStringFromResource(IDS_SKILL_INFO_BLADE0, szStr);
					snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());
					break;
				case CLASS_ELMORAD_RANGER:
				case CLASS_ELMORAD_ASSASIN:
				case CLASS_KARUS_HUNTER:
				case CLASS_KARUS_PENETRATOR:
					::_LoadStringFromResource(IDS_SKILL_INFO_RANGER0, szStr);
					snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());
					break;
				case CLASS_ELMORAD_CLERIC:
				case CLASS_ELMORAD_DRUID:
				case CLASS_KARUS_SHAMAN:
				case CLASS_KARUS_DARKPRIEST:
					::_LoadStringFromResource(IDS_SKILL_INFO_CLERIC0, szStr);
					snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());
					break;
				case CLASS_ELMORAD_MAGE:
				case CLASS_ELMORAD_ENCHANTER:
				case CLASS_KARUS_SORCERER:
				case CLASS_KARUS_NECROMANCER:
					::_LoadStringFromResource(IDS_SKILL_INFO_MAGE0, szStr);
					snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());
					break;
			}
			break;

		case SKILL_DEF_SPECIAL1:
			switch ( CGameBase::s_pPlayer->m_InfoBase.eClass )
			{
				case CLASS_ELMORAD_BLADE:
				case CLASS_ELMORAD_PROTECTOR:
				case CLASS_KARUS_BERSERKER:
				case CLASS_KARUS_GUARDIAN:
					::_LoadStringFromResource(IDS_SKILL_INFO_BLADE1, szStr);
					snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());
					break;
				case CLASS_ELMORAD_RANGER:
				case CLASS_ELMORAD_ASSASIN:
				case CLASS_KARUS_HUNTER:
				case CLASS_KARUS_PENETRATOR:
					::_LoadStringFromResource(IDS_SKILL_INFO_RANGER1, szStr);
					snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());
					break;
				case CLASS_ELMORAD_CLERIC:
				case CLASS_ELMORAD_DRUID:
				case CLASS_KARUS_SHAMAN:
				case CLASS_KARUS_DARKPRIEST:
					::_LoadStringFromResource(IDS_SKILL_INFO_CLERIC1, szStr);
					snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());
					break;
				case CLASS_ELMORAD_MAGE:
				case CLASS_ELMORAD_ENCHANTER:
				case CLASS_KARUS_SORCERER:
				case CLASS_KARUS_NECROMANCER:
					::_LoadStringFromResource(IDS_SKILL_INFO_MAGE1, szStr);
					snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());
					break;
			}
			break;

		case SKILL_DEF_SPECIAL2:
			switch ( CGameBase::s_pPlayer->m_InfoBase.eClass )
			{
				case CLASS_ELMORAD_BLADE:
				case CLASS_ELMORAD_PROTECTOR:
				case CLASS_KARUS_BERSERKER:
				case CLASS_KARUS_GUARDIAN:
					::_LoadStringFromResource(IDS_SKILL_INFO_BLADE2, szStr);
					snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());
					break;
				case CLASS_ELMORAD_RANGER:
				case CLASS_ELMORAD_ASSASIN:
				case CLASS_KARUS_HUNTER:
				case CLASS_KARUS_PENETRATOR:
					::_LoadStringFromResource(IDS_SKILL_INFO_RANGER2, szStr);
					snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());
					break;
				case CLASS_ELMORAD_CLERIC:
				case CLASS_ELMORAD_DRUID:
				case CLASS_KARUS_SHAMAN:
				case CLASS_KARUS_DARKPRIEST:
					::_LoadStringFromResource(IDS_SKILL_INFO_CLERIC2, szStr);
					snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());
					break;
				case CLASS_ELMORAD_MAGE:
				case CLASS_ELMORAD_ENCHANTER:
				case CLASS_KARUS_SORCERER:
				case CLASS_KARUS_NECROMANCER:
					::_LoadStringFromResource(IDS_SKILL_INFO_MAGE2, szStr);
					snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());
					break;
			}
			break;

		case SKILL_DEF_SPECIAL3:
			switch ( CGameBase::s_pPlayer->m_InfoBase.eClass )
			{
				case CLASS_ELMORAD_BLADE:
				case CLASS_ELMORAD_PROTECTOR:
				case CLASS_KARUS_BERSERKER:
				case CLASS_KARUS_GUARDIAN:
					::_LoadStringFromResource(IDS_SKILL_INFO_BLADE3, szStr);
					snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());
					break;
				case CLASS_ELMORAD_RANGER:
				case CLASS_ELMORAD_ASSASIN:
				case CLASS_KARUS_HUNTER:
				case CLASS_KARUS_PENETRATOR:
					::_LoadStringFromResource(IDS_SKILL_INFO_RANGER3, szStr);
					snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());
					break;
				case CLASS_ELMORAD_CLERIC:
				case CLASS_ELMORAD_DRUID:
				case CLASS_KARUS_SHAMAN:
				case CLASS_KARUS_DARKPRIEST:
					::_LoadStringFromResource(IDS_SKILL_INFO_CLERIC3, szStr);
					snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());
					break;
				case CLASS_ELMORAD_MAGE:
				case CLASS_ELMORAD_ENCHANTER:
				case CLASS_KARUS_SORCERER:
				case CLASS_KARUS_NECROMANCER:
					::_LoadStringFromResource(IDS_SKILL_INFO_MAGE3, szStr);
					snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());
					break;
			}
			break;
	}

	m_pStr_info->SetString(pszDesc);
	m_pStr_info->Render();
}

void CUISkillTreeDlg::TooltipRenderEnable(__IconItemSkill* spSkill)
{
	if(NULL == spSkill || NULL == spSkill->pSkill) return;
	if(NULL == m_pStr_info || NULL == m_pStr_skill_mp || NULL == m_pStr_skill_item0 || NULL == m_pStr_skill_item1) return;

	std::string szStr;
	bool bFound = false;

	char pszDesc[256];
	if (!m_pStr_info->IsVisible())	m_pStr_info->SetVisible(true);
	sprintf(pszDesc, "%s", spSkill->pSkill->szDesc.c_str());	m_pStr_info->SetString(pszDesc);

	if ( (spSkill->pSkill->dw1stTableType != 1) && (spSkill->pSkill->dw1stTableType != 2) )
	{
		if (!m_pStr_skill_mp->IsVisible())	m_pStr_skill_mp->SetVisible(true);
		if (spSkill->pSkill->iExhaustMSP == 0)
		{
			::_LoadStringFromResource(IDS_SKILL_TOOLTIP_NO_MANA, szStr);
			sprintf(pszDesc, "%s", szStr.c_str());		
		}
		else
		{
			::_LoadStringFromResource(IDS_SKILL_TOOLTIP_USE_MANA, szStr);
			sprintf(pszDesc, szStr.c_str(), spSkill->pSkill->iExhaustMSP);		
		}
		m_pStr_skill_mp->SetString(pszDesc);
	}

	if (!m_pStr_skill_item0->IsVisible())	m_pStr_skill_item0->SetVisible(true);
	switch (spSkill->pSkill->iNeedSkill)
	{
		case 1055:
		case 2055:
			::_LoadStringFromResource(IDS_SKILL_TOOLTIP_NEED_ITEM_DUAL, szStr);
			snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());		
			bFound = true;
			break;

		case 1056:
		case 2056:
			::_LoadStringFromResource(IDS_SKILL_TOOLTIP_DOUBLE, szStr);
			snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());		
			bFound = true;
			break;
	}

	if (!bFound)
	{
		switch (spSkill->pSkill->dwNeedItem)
		{
			case 0:		::_LoadStringFromResource(IDS_SKILL_TOOLTIP_NEED_ITEM_ID1, szStr);	snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());	
				break;
			case 1:		::_LoadStringFromResource(IDS_SKILL_TOOLTIP_NEED_ITEM_ID2, szStr);	snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());	
				break;
			case 2:		::_LoadStringFromResource(IDS_SKILL_TOOLTIP_NEED_ITEM_ID3, szStr);	snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());	
				break;
			case 3:		::_LoadStringFromResource(IDS_SKILL_TOOLTIP_NEED_ITEM_ID4, szStr);	snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());	
				break;
			case 4:		::_LoadStringFromResource(IDS_SKILL_TOOLTIP_NEED_ITEM_ID5, szStr);	snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());	
				break;
			case 5:		::_LoadStringFromResource(IDS_SKILL_TOOLTIP_NEED_ITEM_ID6, szStr);	snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());	
				break;
			case 6:		::_LoadStringFromResource(IDS_SKILL_TOOLTIP_NEED_ITEM_ID7, szStr);	snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());	
				break;
			case 7:		::_LoadStringFromResource(IDS_SKILL_TOOLTIP_NEED_ITEM_ID8, szStr);	snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());	
				break;
			case 8:		::_LoadStringFromResource(IDS_SKILL_TOOLTIP_NEED_ITEM_ID9, szStr);	snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());	
				break;
			case 10:	::_LoadStringFromResource(IDS_SKILL_TOOLTIP_NEED_ITEM_ID10, szStr);	snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());	
				break;
			case 11:	::_LoadStringFromResource(IDS_SKILL_TOOLTIP_NEED_ITEM_ID11, szStr);	snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());	
				break;
			case 12:	::_LoadStringFromResource(IDS_SKILL_TOOLTIP_NEED_ITEM_ID12, szStr);	snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());	
				break;
			case 13:	::_LoadStringFromResource(IDS_SKILL_TOOLTIP_NEED_ITEM_ID13, szStr);	snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());	
				break;
			case 21:	::_LoadStringFromResource(IDS_SKILL_TOOLTIP_NEED_ITEM_ID14, szStr);	snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());	
				break;
			case 22:	::_LoadStringFromResource(IDS_SKILL_TOOLTIP_NEED_ITEM_ID15, szStr);	snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());	
				break;
			case 23:	::_LoadStringFromResource(IDS_SKILL_TOOLTIP_NEED_ITEM_ID16, szStr);	snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());	
				break;
			case 24:	::_LoadStringFromResource(IDS_SKILL_TOOLTIP_NEED_ITEM_ID17, szStr);	snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());	
				break;
			default:	sprintf(pszDesc, "");		
				break;
		}
	}
	m_pStr_skill_item0->SetString(pszDesc);

	if (!m_pStr_skill_item1->IsVisible())	m_pStr_skill_item1->SetVisible(true);
	if (spSkill->pSkill->dwExhaustItem == 0)
	{
		::_LoadStringFromResource(IDS_SKILL_TOOLTIP_USE_ITEM_NO, szStr);
		snprintf(pszDesc, sizeof(pszDesc), "%s", szStr.c_str());		
	}
	else
	{
		__TABLE_ITEM_BASIC*	pItem = NULL;
		pItem = CGameBase::s_pTbl_Items_Basic.Find(spSkill->pSkill->dwExhaustItem);
		if(pItem)
		{
			::_LoadStringFromResource(IDS_SKILL_TOOLTIP_USE_ITEM_EXIST, szStr);
			sprintf(pszDesc, szStr.c_str(), pItem->szName.c_str());		
		}
		else
		{
			__ASSERT(0, "NULL Item!!!");
		}
	}
	m_pStr_skill_item1->SetString(pszDesc);

	m_pStr_info->Render();
	m_pStr_skill_mp->Render();
	m_pStr_skill_item0->Render();
	m_pStr_skill_item1->Render();
}

void CUISkillTreeDlg::TooltipRenderDisable()
{
	if (m_pStr_info) m_pStr_info->SetVisible(false);
	if (m_pStr_skill_mp) m_pStr_skill_mp->SetVisible(false);
	if (m_pStr_skill_item0) m_pStr_skill_item0->SetVisible(false);
	if (m_pStr_skill_item1) m_pStr_skill_item1->SetVisible(false);
}

void CUISkillTreeDlg::InitIconWnd(e_UIWND eWnd)
{
	CN3UIWndBase::InitIconWnd(eWnd);

	m_pStr_info			= (CN3UIString* )GetChildByID("string_info");			
	__ASSERT(m_pStr_info, "m_pStr_info NULL UI Component!!");

	m_pStr_skill_mp		= (CN3UIString* )GetChildByID("string_skill_mp");		
	__ASSERT(m_pStr_skill_mp, "m_pStr_skill_mp NULL UI Component!!");

	m_pStr_skill_item0	= (CN3UIString* )GetChildByID("string_skill_item0");	
	__ASSERT(m_pStr_skill_item0, "m_pStr_skill_item0 NULL UI Component!!");

	m_pStr_skill_item1	= (CN3UIString* )GetChildByID("string_skill_item1");	
	__ASSERT(m_pStr_skill_item1, "m_pStr_skill_item1 NULL UI Component!!");
}

void CUISkillTreeDlg::InitIconUpdate()
{
	int j, k, iDivide;
	_TB_TABLE_UPC_SKILL* pUSkill = NULL;
	int iClass = (m_iViewClass != 0) ? m_iViewClass : CGameBase::s_pPlayer->m_InfoBase.eClass;
	if(m_iViewClass == 0) m_iViewClass = iClass;

	for(int i = 0; i < MAX_SKILL_KIND_OF; i++ )
	for( j = 0; j < MAX_SKILL_PAGE_NUM; j++ )
	for( k = 0; k < MAX_SKILL_IN_PAGE; k++ )
		if (m_pMySkillTree[i][j][k] != NULL)
		{
			__IconItemSkill* spSkill = m_pMySkillTree[i][j][k];
			RemoveChild(spSkill->pUIIcon);
			spSkill->pUIIcon->Release();
			delete spSkill->pUIIcon;
			spSkill->pUIIcon = NULL;
			delete spSkill;
			spSkill = NULL;
			m_pMySkillTree[i][j][k] = NULL;
		}

	EnsureTreeNameLabel();

	size_t iSkillIDFirst, iSkillIndexFirst, iSkillIndexLast, iModulo;
	iSkillIDFirst = iClass*1000+1;
	iSkillIndexLast = CGameBase::file_Tbl_Skill.GetSize();

	if (!CGameBase::file_Tbl_Skill.IDToIndex(iSkillIDFirst, &iSkillIndexFirst))
	{
		PageButtonInitialize();
		return;
	}

	if ( iClass != CLASS_ELMORAD_DRUID )
	{
		for(size_t i = iSkillIndexFirst; i < CGameBase::file_Tbl_Skill.GetSize(); i++ )
		{
			pUSkill = CGameBase::file_Tbl_Skill.GetIndexedData(i);
			iDivide = pUSkill->SkllNum / 1000;
			if ( iDivide != (iSkillIDFirst / 1000) )
			{
				iSkillIndexLast = i;
				break;
			}
		}
	}

	// Skills are normally numbered <class>*1000+n, but a few later skills keep
	// an outside id and name their class tree only in the Skill field (for
	// example 188566 in the Penetrator's 1st class tree). Scan for those too.
	std::vector<size_t> aSkillRows;
	for(size_t i = iSkillIndexFirst; i < iSkillIndexLast; i++ )
		aSkillRows.push_back(i);
	// Later skills can keep an outside id; 188566 is the only such row for this
	// class. Keep the scan narrow so other classes' trees do not change.
	if ( iClass == CLASS_KARUS_PENETRATOR )
	{
		for(size_t i = 0; i < CGameBase::file_Tbl_Skill.GetSize(); i++ )
		{
			_TB_TABLE_UPC_SKILL* pOther = CGameBase::file_Tbl_Skill.GetIndexedData(i);
			if ( pOther == NULL ) continue;
			if ( (int)(pOther->SkllNum / 1000) == iClass ) continue;
			if ( pOther->iNeedSkill / 10 != iClass ) continue;
			aSkillRows.push_back(i);
		}
	}

	for(size_t r = 0; r < aSkillRows.size(); r++ )
	{
		_TB_TABLE_UPC_SKILL* pUSkill = CGameBase::file_Tbl_Skill.GetIndexedData(aSkillRows[r]);
		if ( pUSkill == NULL ) continue;
		if ( pUSkill->SkllNum >= UIITEM_TYPE_SONGPYUN_ID_MIN) continue;

		// The tree category is in the Skill field (class*10 + category),
		// not in iNeedLevel (the points/level requirement).
		int iNeedClass = pUSkill->iNeedSkill / 10;
		if (iNeedClass != 0 && iNeedClass != iClass)
		{
			CLogWriter::Write("[SKILL] tree skip %d %s: class %d, view class %d", pUSkill->SkllNum, pUSkill->szEngName.c_str(), iNeedClass, iClass);
			continue;
		}

		iModulo = pUSkill->iNeedSkill % 10;
		int iOffset = -1;
		int iHave = 0;
		switch ( iModulo )
		{
			case 0: iOffset = 0; iHave = CGameBase::s_pPlayer->m_InfoBase.iLevel; break;
			case 5: iOffset = 1; iHave = m_iSkillInfo[5]; break;
			case 6: iOffset = 2; iHave = m_iSkillInfo[6]; break;
			case 7: iOffset = 3; iHave = m_iSkillInfo[7]; break;
			case 8: iOffset = 4; iHave = m_iSkillInfo[8]; break;
			case 9:
				CLogWriter::Write("[SKILL] tree skip %d %s: tree 9 is not supported", pUSkill->SkllNum, pUSkill->szEngName.c_str());
				continue;
			default:
				CLogWriter::Write("[SKILL] tree skip %d %s: unknown category %d", pUSkill->SkllNum, pUSkill->szEngName.c_str(), (int)iModulo);
				continue;
		}

		bool bCan = (pUSkill->iNeedLevel <= iHave);
		CLogWriter::Write("[SKILL] tree view=%d skill=%d %s need=%d tree=%d have=%d usable=%d",
			iClass, pUSkill->SkllNum, pUSkill->szEngName.c_str(), pUSkill->iNeedLevel, (int)iModulo, iHave, bCan ? 1 : 0);
		AddSkillToPage(pUSkill, iOffset, bCan);
	}

	PageButtonInitialize();
}

void CUISkillTreeDlg::PageButtonInitialize()
{
	SetPageInIconRegion(0, 0);		
	SetPageInCharRegion();		
	
	CN3UIString* pStrName = (CN3UIString* )GetChildByID("string_skillpoint"); 
	__ASSERT(pStrName, "skill tree row string missing");

	if(pStrName) pStrName->SetStringAsInt(m_iSkillInfo[0]);
	pStrName = (CN3UIString* )GetChildByID("string_0");
	__ASSERT(pStrName, "skill tree row string missing");

	if(pStrName) pStrName->SetStringAsInt(m_iSkillInfo[1]);
	pStrName = (CN3UIString* )GetChildByID("string_1"); 
	__ASSERT(pStrName, "skill tree row string missing");

	if(pStrName) pStrName->SetStringAsInt(m_iSkillInfo[2]);
	pStrName = (CN3UIString* )GetChildByID("string_2"); 
	__ASSERT(pStrName, "skill tree row string missing");

	if(pStrName) pStrName->SetStringAsInt(m_iSkillInfo[3]);
	pStrName = (CN3UIString* )GetChildByID("string_3"); 
	__ASSERT(pStrName, "skill tree row string missing");

	if(pStrName) pStrName->SetStringAsInt(m_iSkillInfo[4]);
	pStrName = (CN3UIString* )GetChildByID("string_4"); 
	__ASSERT(pStrName, "skill tree row string missing");

	if(pStrName) pStrName->SetStringAsInt(m_iSkillInfo[5]);
	pStrName = (CN3UIString* )GetChildByID("string_5");
	__ASSERT(pStrName, "skill tree row string missing");

	if(pStrName) pStrName->SetStringAsInt(m_iSkillInfo[6]);
	pStrName = (CN3UIString* )GetChildByID("string_6"); 
	__ASSERT(pStrName, "skill tree row string missing");

	if(pStrName) pStrName->SetStringAsInt(m_iSkillInfo[7]);
	pStrName = (CN3UIString*)GetChildByID("string_7"); 
	__ASSERT(pStrName, "skill tree row string missing");

	ButtonVisibleStateSet();
}

void CUISkillTreeDlg::SetViewClass(int iClass)
{
	if(iClass == 0) return;
	CLogWriter::Write("[SKILL] view class=%d player=%d", iClass, CGameBase::s_pPlayer->m_InfoBase.eClass);
	if(iClass == m_iViewClass) return;
	m_iViewClass = iClass;
	InitIconUpdate();
}

void CUISkillTreeDlg::ButtonVisibleStateSet()
{
// temp macro..
#define ASSET_0 {	\
	__ASSERT(pButton, "NULL UI Component!!");	if (!pButton) return;	pButton->SetVisible(false);	pButton->SetState(UI_STATE_BUTTON_NORMAL); \
}
#define ASSET_1 {	\
	__ASSERT(pButton, "NULL UI Component!!"); if (!pButton) return;	pButton->SetVisible(true);	if ( m_iCurKindOf == 1 )	pButton->SetState(UI_STATE_BUTTON_DOWN);	\
}
#define ASSET_2 {	\
	__ASSERT(pButton, "NULL UI Component!!"); if (!pButton) return;	pButton->SetVisible(true);	if ( m_iCurKindOf == 2 )	pButton->SetState(UI_STATE_BUTTON_DOWN);	\
}
#define ASSET_3 {	\
	__ASSERT(pButton, "NULL UI Component!!"); if (!pButton) return;	pButton->SetVisible(true);	if ( m_iCurKindOf == 3 )	pButton->SetState(UI_STATE_BUTTON_DOWN);	\
}
#define ASSET_4 {	\
	__ASSERT(pButton, "NULL UI Component!!"); if (!pButton) return;	pButton->SetVisible(true);	if ( m_iCurKindOf == 4 )	pButton->SetState(UI_STATE_BUTTON_DOWN);	\
}

	int iClass = (m_iViewClass != 0) ? m_iViewClass : CGameBase::s_pPlayer->m_InfoBase.eClass;
	CN3UIButton* pButton;
	pButton = (CN3UIButton* )GetChildByID("btn_public");	
	__ASSERT(pButton, "NULL UI Component!!");
	if (pButton) pButton->SetState(UI_STATE_BUTTON_NORMAL);

	// All Button Set Invisible..
	// Elmorad..
	switch ( CGameBase::s_pPlayer->m_InfoBase.eNation )
	{
		case NATION_ELMORAD:
			pButton = (CN3UIButton* )GetChildByID("btn_ranger0");	ASSET_0
			pButton = (CN3UIButton* )GetChildByID("btn_ranger1");	ASSET_0
			pButton = (CN3UIButton* )GetChildByID("btn_ranger2");	ASSET_0
			//pButton = (CN3UIButton* )GetChildByID("btn_ranger3");	ASSET_0
			pButton = (CN3UIButton* )GetChildByID("btn_blade0");	ASSET_0
			pButton = (CN3UIButton* )GetChildByID("btn_blade1");	ASSET_0
			pButton = (CN3UIButton* )GetChildByID("btn_blade2");	ASSET_0
			//pButton = (CN3UIButton* )GetChildByID("btn_blade3");	ASSET_0
			pButton = (CN3UIButton* )GetChildByID("btn_mage0");		ASSET_0
			pButton = (CN3UIButton* )GetChildByID("btn_mage1");		ASSET_0
			pButton = (CN3UIButton* )GetChildByID("btn_mage2");		ASSET_0
			//pButton = (CN3UIButton* )GetChildByID("btn_mage3");		ASSET_0
			pButton = (CN3UIButton* )GetChildByID("btn_cleric0");	ASSET_0
			pButton = (CN3UIButton* )GetChildByID("btn_cleric1");	ASSET_0
			pButton = (CN3UIButton* )GetChildByID("btn_cleric2");	ASSET_0
			//pButton = (CN3UIButton* )GetChildByID("btn_cleric3");	ASSET_0
			break;

	// Karus..
		case NATION_KARUS:
			pButton = (CN3UIButton* )GetChildByID("btn_hunter0");		ASSET_0
			pButton = (CN3UIButton* )GetChildByID("btn_hunter1");		ASSET_0
			pButton = (CN3UIButton* )GetChildByID("btn_hunter2");		ASSET_0
//			pButton = (CN3UIButton* )GetChildByID("btn_hunter3");		ASSET_0
			pButton = (CN3UIButton* )GetChildByID("btn_berserker0");	ASSET_0
			pButton = (CN3UIButton* )GetChildByID("btn_berserker1");	ASSET_0
			pButton = (CN3UIButton* )GetChildByID("btn_berserker2");	ASSET_0
//			pButton = (CN3UIButton* )GetChildByID("btn_berserker3");	ASSET_0
			pButton = (CN3UIButton* )GetChildByID("btn_sorcerer0");		ASSET_0
			pButton = (CN3UIButton* )GetChildByID("btn_sorcerer1");		ASSET_0
			pButton = (CN3UIButton* )GetChildByID("btn_sorcerer2");		ASSET_0
//			pButton = (CN3UIButton* )GetChildByID("btn_sorcerer3");		ASSET_0
			pButton = (CN3UIButton* )GetChildByID("btn_shaman0");		ASSET_0
			pButton = (CN3UIButton* )GetChildByID("btn_shaman1");		ASSET_0
			pButton = (CN3UIButton* )GetChildByID("btn_shaman2");		ASSET_0
//			pButton = (CN3UIButton* )GetChildByID("btn_shaman3");		ASSET_0	
			break;
	}

	if (m_iCurKindOf == 0)
	{
		pButton = (CN3UIButton* )GetChildByID("btn_public");
		if (pButton) pButton->SetState(UI_STATE_BUTTON_DOWN);
	}

	switch ( iClass )
	{
		case CLASS_KARUS_WARRIOR:
		case CLASS_KARUS_GUARDIAN:
		case CLASS_KARUS_BERSERKER:
			pButton = (CN3UIButton* )GetChildByID("btn_berserker0");	ASSET_1
			pButton = (CN3UIButton* )GetChildByID("btn_berserker1");	ASSET_2
			pButton = (CN3UIButton* )GetChildByID("btn_berserker2");	ASSET_3
			//pButton = (CN3UIButton* )GetChildByID("btn_berserker3");	ASSET_4
			break;

		// TODO: will need to add the "mastered" class to these as well...
		case CLASS_KARUS_ROGUE:
		case CLASS_KARUS_PENETRATOR:
		case CLASS_KARUS_HUNTER:
			pButton = (CN3UIButton* )GetChildByID("btn_hunter0");		ASSET_1
			pButton = (CN3UIButton* )GetChildByID("btn_hunter1");		ASSET_2
			pButton = (CN3UIButton* )GetChildByID("btn_hunter2");		ASSET_3
			//pButton = (CN3UIButton* )GetChildByID("btn_hunter3");		ASSET_4
			break;

		case CLASS_KARUS_PRIEST:
		case CLASS_KARUS_DARKPRIEST:
		case CLASS_KARUS_SHAMAN:
			pButton = (CN3UIButton* )GetChildByID("btn_shaman0");		ASSET_1
			pButton = (CN3UIButton* )GetChildByID("btn_shaman1");		ASSET_2
			pButton = (CN3UIButton* )GetChildByID("btn_shaman2");		ASSET_3
			//pButton = (CN3UIButton* )GetChildByID("btn_shaman3");		ASSET_4
			break;

		case CLASS_KARUS_WIZARD:
		case CLASS_KARUS_NECROMANCER:
		case CLASS_KARUS_SORCERER:
			pButton = (CN3UIButton* )GetChildByID("btn_sorcerer0");		ASSET_1
			pButton = (CN3UIButton* )GetChildByID("btn_sorcerer1");		ASSET_2
			pButton = (CN3UIButton* )GetChildByID("btn_sorcerer2");		ASSET_3
			//pButton = (CN3UIButton* )GetChildByID("btn_sorcerer3");		ASSET_4
			break;

		case CLASS_ELMORAD_WARRIOR:
		case CLASS_ELMORAD_PROTECTOR:
		case CLASS_ELMORAD_BLADE:
			pButton = (CN3UIButton* )GetChildByID("btn_blade0");	ASSET_1
			pButton = (CN3UIButton* )GetChildByID("btn_blade1");	ASSET_2
			pButton = (CN3UIButton* )GetChildByID("btn_blade2");	ASSET_3
			//pButton = (CN3UIButton* )GetChildByID("btn_blade3");	ASSET_4
			break;

		case CLASS_ELMORAD_ROGUE:
		case CLASS_ELMORAD_ASSASIN:
		case CLASS_ELMORAD_RANGER:
			pButton = (CN3UIButton* )GetChildByID("btn_ranger0");	ASSET_1
			pButton = (CN3UIButton* )GetChildByID("btn_ranger1");	ASSET_2
			pButton = (CN3UIButton* )GetChildByID("btn_ranger2");	ASSET_3
			//pButton = (CN3UIButton* )GetChildByID("btn_ranger3");	ASSET_4
			break;

		case CLASS_ELMORAD_PRIEST:
		case CLASS_ELMORAD_DRUID:
		case CLASS_ELMORAD_CLERIC:
			pButton = (CN3UIButton* )GetChildByID("btn_cleric0");	ASSET_1
			pButton = (CN3UIButton* )GetChildByID("btn_cleric1");	ASSET_2
			pButton = (CN3UIButton* )GetChildByID("btn_cleric2");	ASSET_3
			//pButton = (CN3UIButton* )GetChildByID("btn_cleric3");	ASSET_4
			break;

		case CLASS_ELMORAD_WIZARD:
		case CLASS_ELMORAD_ENCHANTER:
		case CLASS_ELMORAD_MAGE:
			pButton = (CN3UIButton* )GetChildByID("btn_mage0");		ASSET_1
			pButton = (CN3UIButton* )GetChildByID("btn_mage1");		ASSET_2
			pButton = (CN3UIButton* )GetChildByID("btn_mage2");		ASSET_3
			//pButton = (CN3UIButton* )GetChildByID("btn_mage3");		ASSET_4
			break;
	}
}

void CUISkillTreeDlg::AddSkillToPage(_TB_TABLE_UPC_SKILL* pUSkill, int iOffset, bool bHasLevelToUse)
{
	int i, j;
	bool bFound = false;
	bool bDuplicate = false;

	for( i = 0; i < MAX_SKILL_PAGE_NUM; i++ )
		for ( j = 0; j < MAX_SKILL_IN_PAGE; j++ )
		{
			if ( m_pMySkillTree[iOffset][i][j] != NULL )
			{
				if ( m_pMySkillTree[iOffset][i][j]->pSkill->SkllNum == pUSkill->SkllNum)
				{
					bDuplicate = true;
					goto stop;
				}
			}
		}

	for( i = 0; i < MAX_SKILL_PAGE_NUM; i++ )
		for ( j = 0; j < MAX_SKILL_IN_PAGE; j++ )
		{
			if ( m_pMySkillTree[iOffset][i][j] == NULL )
			{
				bFound = true;
				goto stop;
			}
		}

stop:
	if ( bDuplicate )
		return;
	if ( !bFound )
	{
		CLogWriter::Write("[SKILL] tree full: %d %s not placed on tree %d", pUSkill->SkllNum, pUSkill->szEngName.c_str(), iOffset);
		return;
	}

	__IconItemSkill* spSkill = new __IconItemSkill();
	spSkill->pSkill = pUSkill;

	std::vector<char> buffer(256, NULL);
	if(bHasLevelToUse)
	{
		// The icon belongs to the tree the skill sits in, which is the Skill
		// field. It equals SkllNum/100 for normal ids and keeps an outside-id
		// skill (188566) on its real tree icon.
		int iIconClass = (pUSkill->iNeedSkill / 10 != 0) ? pUSkill->iNeedSkill : (int)(pUSkill->SkllNum / 100);
		sprintf(&buffer[0], "UI\\skillicon_%.2d_%d.dxt", pUSkill->SkllNum % 100, iIconClass);
	}
	else
		sprintf(&buffer[0], "UI\\skillicon_enigma.dxt");

	// Not every skill id has an icon file. Show the enigma tile instead of a
	// blank slot, so a usable skill is still visible.
	if (::GetFileAttributesA((CN3Base::PathGet() + &buffer[0]).c_str()) == INVALID_FILE_ATTRIBUTES)
		sprintf(&buffer[0], "UI\\skillicon_enigma.dxt");

	spSkill->szIconFN = &buffer[0];
	
	spSkill->pUIIcon = new CN3UIIcon;
	spSkill->pUIIcon->Init(this);
	spSkill->pUIIcon->SetTex(spSkill->szIconFN);
	spSkill->pUIIcon->SetUVRect(0,0,1,1);
	spSkill->pUIIcon->SetUIType(UI_TYPE_ICON);
	spSkill->pUIIcon->SetStyle(UISTYLE_ICON_SKILL);

	CN3UIArea* pArea = NULL;
	pArea = CN3UIWndBase::GetChildAreaByiOrder(UI_AREA_TYPE_SKILL_TREE, j);
	if ( pArea )
	{
		spSkill->pUIIcon->SetRegion(pArea->GetRegion());
		spSkill->pUIIcon->SetMoveRect(pArea->GetRegion());
	}

	m_pMySkillTree[iOffset][i][j] = spSkill;
}

bool CUISkillTreeDlg::CheckSkillCanBeUse(_TB_TABLE_UPC_SKILL* pUSkill)
{
	if (pUSkill == NULL) return false;

	int iViewClass = (m_iViewClass != 0) ? m_iViewClass : CGameBase::s_pPlayer->m_InfoBase.eClass;
	int iSkillClass = pUSkill->iNeedSkill / 10;
	if (iSkillClass != 0 && iSkillClass != iViewClass)
	{
		CLogWriter::Write("[SKILL] use %d %s refused: belongs to class %d, view class %d", pUSkill->SkllNum, pUSkill->szEngName.c_str(), iSkillClass, iViewClass);
		CGameProcedure::s_pProcMain->MsgOutput("This skill belongs to another class tree.", 0xffff3b3b);
		return false;
	}

	int iModulo = pUSkill->iNeedSkill % 10;
	int iHave = 0;
	switch (iModulo)
	{
		case 0: iHave = CGameBase::s_pPlayer->m_InfoBase.iLevel; break;
		case 5: iHave = m_iSkillInfo[5]; break;
		case 6: iHave = m_iSkillInfo[6]; break;
		case 7: iHave = m_iSkillInfo[7]; break;
		case 8: iHave = m_iSkillInfo[8]; break;
		case 9:
			CLogWriter::Write("[SKILL] use %d %s refused: tree 9 is not supported", pUSkill->SkllNum, pUSkill->szEngName.c_str());
			CGameProcedure::s_pProcMain->MsgOutput("This skill tree is not supported by this client.", 0xffff3b3b);
			return false;
		default:
			CLogWriter::Write("[SKILL] use %d %s refused: unknown category %d", pUSkill->SkllNum, pUSkill->szEngName.c_str(), iModulo);
			return false;
	}

	if (pUSkill->iNeedLevel > iHave)
	{
		char szMsg[256];
		snprintf(szMsg, sizeof(szMsg), "%s needs %d points in this tree; you have %d.", pUSkill->szEngName.c_str(), pUSkill->iNeedLevel, iHave);
		CLogWriter::Write("[SKILL] use %d %s refused: needs %d points in tree %d, has %d", pUSkill->SkllNum, pUSkill->szEngName.c_str(), pUSkill->iNeedLevel, iModulo, iHave);
		CGameProcedure::s_pProcMain->MsgOutput(szMsg, 0xffff3b3b);
		return false;
	}

	return true;
}

void CUISkillTreeDlg::Open()
{
	SetVisible(true);
	this->SetPos(CN3Base::s_CameraData.vp.Width, 10);
	m_fMoveDelta = 0;
	m_bOpenningNow = true;
	m_bClosingNow = false;

	m_iRBtnDownOffs = -1;

	CLogWriter::Write("[SKILL] open free=%d c1=%d c2=%d c3=%d c4=%d c5=%d c6=%d c7=%d master=%d level=%d class=%d",
		m_iSkillInfo[0], m_iSkillInfo[1], m_iSkillInfo[2], m_iSkillInfo[3],
		m_iSkillInfo[4], m_iSkillInfo[5], m_iSkillInfo[6], m_iSkillInfo[7],
		m_iSkillInfo[8], CGameBase::s_pPlayer->m_InfoBase.iLevel, CGameBase::s_pPlayer->m_InfoBase.eClass);
	UpdateTreeNameLabel();
}

void CUISkillTreeDlg::Close()
{
	__IconItemSkill* spSkill = NULL;
	spSkill = CN3UIWndBase::m_sSkillSelectInfo.pSkillDoneInfo;
	if (spSkill)
	{
		if (spSkill->pUIIcon)
		{
			RemoveChild(spSkill->pUIIcon);
			spSkill->pUIIcon->Release();
			delete spSkill->pUIIcon;
			spSkill->pUIIcon = NULL;
		}
		delete spSkill;
		spSkill = NULL;
	}
	CN3UIWndBase::m_sSkillSelectInfo.pSkillDoneInfo = NULL;
	SetState(UI_STATE_COMMON_NONE);
	CN3UIWndBase::AllHighLightIconFree();

	RECT rc = this->GetRegion();
	this->SetPos(CN3Base::s_CameraData.vp.Width - (rc.right - rc.left), 10);
	m_fMoveDelta = 0;
	m_bOpenningNow = false;
	m_bClosingNow = true;

	if(m_pSnd_CloseUI) m_pSnd_CloseUI->Play();

	m_iRBtnDownOffs = -1;
}

__IconItemSkill* CUISkillTreeDlg::GetHighlightIconItem(CN3UIIcon* pUIIcon)
{
	for( int k = 0; k < MAX_SKILL_IN_PAGE; k++ )
	{
		if ((m_pMySkillTree[m_iCurKindOf][m_iCurSkillPage][k] != NULL) &&  (m_pMySkillTree[m_iCurKindOf][m_iCurSkillPage][k]->pUIIcon == pUIIcon))
			return m_pMySkillTree[m_iCurKindOf][m_iCurSkillPage][k];
	}

	return NULL;
}

int CUISkillTreeDlg::GetSkilliOrder(__IconItemSkill* spSkill)
{
	for( int k = 0; k < MAX_SKILL_IN_PAGE; k++ )
	{
		if ( m_pMySkillTree[m_iCurKindOf][m_iCurSkillPage][k] == spSkill )
			return k;
	}

	return -1;
}

RECT CUISkillTreeDlg::GetSampleRect()
{
	RECT rect;
	CN3UIArea* pArea;
	POINT ptCur = CGameProcedure::s_pLocalInput->MouseGetPos();
	pArea = CN3UIWndBase::GetChildAreaByiOrder(UI_AREA_TYPE_SKILL_TREE, 0);
	if (pArea == NULL)
	{
		RECT rc = { 0, 0, 1, 1 };
		return rc;
	}
	rect = pArea->GetRegion();

	float fWidth = (float)(rect.right - rect.left);
	float fHeight = (float)(rect.bottom - rect.top);
	fWidth *= 0.5f; fHeight *= 0.5f;
	rect.left = ptCur.x - (int)fWidth;  rect.right  = ptCur.x + (int)fWidth;
	rect.top  = ptCur.y - (int)fHeight; rect.bottom = ptCur.y + (int)fHeight;
	return rect;
}

void CUISkillTreeDlg::EnsureTreeNameLabel()
{
	if (m_pStr_tree_name != NULL)
		return;

	CN3UIString* pSample = (CN3UIString*)GetChildByID("string_page");
	if (pSample == NULL)
		pSample = (CN3UIString*)GetChildByID("string_skill_point");
	if (pSample == NULL)
		return;

	m_pStr_tree_name = new CN3UIString;
	m_pStr_tree_name->Init(this);
	m_pStr_tree_name->SetFont(pSample->GetFontName(), pSample->GetFontHeight(), FALSE, FALSE);
	m_pStr_tree_name->SetColor(0xffffff00);
	// The top bar is free left of the close button (close is at x=335).
	RECT rc = { 10, 20, 320, 44 };
	m_pStr_tree_name->SetRegion(rc);
	m_pStr_tree_name->SetString("");
	m_pStr_tree_name->SetVisible(true);
	AddChild(m_pStr_tree_name);

	CN3UIBase* pDeadRow = GetChildBaseByName("btn_8");
	if (pDeadRow != NULL) pDeadRow->SetVisible(false);
	pDeadRow = GetChildBaseByName("string_8");
	if (pDeadRow != NULL) pDeadRow->SetVisible(false);
}

void CUISkillTreeDlg::UpdateTreeNameLabel()
{
	EnsureTreeNameLabel();
	if (m_pStr_tree_name == NULL)
		return;

	int iClass = (m_iViewClass != 0) ? m_iViewClass : CGameBase::s_pPlayer->m_InfoBase.eClass;
	std::string szName;

	if (m_iCurKindOf == 0)
		szName = "Public Skills";
	else if (m_iCurKindOf >= 1 && m_iCurKindOf <= 3)
	{
		const char* pszTier = (m_iCurKindOf == 1) ? "1st Class" : ((m_iCurKindOf == 2) ? "2nd Class" : "3rd Class");
		szName = std::string(GetClassName(GetTierClass(iClass, m_iCurKindOf))) + " - " + pszTier;
	}
	else
		szName = "Master Skills";

	m_pStr_tree_name->SetString(szName);
	m_pStr_tree_name->SetVisible(true);
}

void CUISkillTreeDlg::SetPageInIconRegion(int iKindOf, int iPageNum)	
{
	if ( iKindOf < 0 || iPageNum < 0
		|| (iKindOf >= MAX_SKILL_KIND_OF) || (iPageNum >= MAX_SKILL_PAGE_NUM) )
		return;

	m_iCurKindOf		= iKindOf;
	m_iCurSkillPage		= iPageNum;

	int i, j, k;

	for( i = 0; i < MAX_SKILL_KIND_OF; i++ )
	{
		if ( i != iKindOf )
		{
			for( j = 0; j < MAX_SKILL_PAGE_NUM; j++ )
				for( k = 0; k < MAX_SKILL_IN_PAGE; k++ )
				{
					if ( m_pMySkillTree[i][j][k] != NULL )
						m_pMySkillTree[i][j][k]->pUIIcon->SetVisible(false);
				}
		}
		else
		{
			for( j = 0; j < MAX_SKILL_PAGE_NUM; j++ )
			{
				if( j != iPageNum )
				{
					for( k = 0; k < MAX_SKILL_IN_PAGE; k++ )
					{
						if ( m_pMySkillTree[i][j][k] != NULL )
							m_pMySkillTree[i][j][k]->pUIIcon->SetVisible(false);
					}
				}
				else
				{
					for( k = 0; k < MAX_SKILL_IN_PAGE; k++ )
					{
						if ( m_pMySkillTree[i][j][k] != NULL )
							m_pMySkillTree[i][j][k]->pUIIcon->SetVisible(true);
					}
				}
			}
		}
	}

	CN3UIString* pStrName;
	std::string str; 
	char	cstr[4];

	for( k = 0; k < MAX_SKILL_IN_PAGE; k++ )
	{
		if ( m_pMySkillTree[m_iCurKindOf][m_iCurSkillPage][k] != NULL )
		{
			str = "string_list_";
			sprintf(cstr, "%d", k);	str += cstr;
			pStrName = (CN3UIString* )GetChildByID(str);	 
			__ASSERT(pStrName, "skill tree row string missing");

			if(pStrName)
			{
				pStrName->SetString(m_pMySkillTree[m_iCurKindOf][m_iCurSkillPage][k]->pSkill->szName);
				pStrName->SetVisible(true);
			}
		}
		else
		{
			str = "string_list_";
			sprintf(cstr, "%d", k);	str += cstr;
			pStrName = (CN3UIString* )GetChildByID(str);	
			__ASSERT(pStrName, "skill tree row string missing");

			if(pStrName) pStrName->SetVisible(false);
		}
	}

	ButtonVisibleStateSet();

	CN3UIString* pStr = (CN3UIString*)GetChildByID("string_page");
	__ASSERT(pStr, "NULL UI Component!!");

	sprintf(cstr, "%d", iPageNum+1);
	if(pStr) pStr->SetString(cstr);

	UpdateTreeNameLabel();
}

void CUISkillTreeDlg::AllClearImageByName(const std::string& szFN, bool bTrueOrNot)
{
//	CN3UIImage* pImage;
	CN3UIBase* pBase;
	CN3UIButton* pButton;

	std::string str;
	char	cstr[4];

	for ( int i = 0; i < 4; i++ )
	{
		str = "img_";	str += szFN;	sprintf(cstr, "_%d", i);	
		str+= cstr;
		pBase = GetChildBaseByName(str);
		if (pBase) pBase->SetVisible(i < 3 ? bTrueOrNot : false);	
	}

	str = "img_";	str += szFN;
	pBase = GetChildBaseByName(str);
	if (pBase) pBase->SetVisible(bTrueOrNot);

	// The family name is a separate wide picture: img_hunterW (Karus) or img_rangerh (El Morad).
	str = "img_";	str += szFN;	str += "W";
	pBase = GetChildBaseByName(str);
	if (pBase) pBase->SetVisible(bTrueOrNot);

	str = "img_";	str += szFN;	str += "h";
	pBase = GetChildBaseByName(str);
	if (pBase) pBase->SetVisible(bTrueOrNot);

	for (int i = 0; i < 4; i++ )
	{
		str = "btn_";	str += szFN;	sprintf(cstr, "%d", i);
		str+= cstr;
		pButton = GetChildButtonByName(str);
		if (pButton) pButton->SetVisible(i < 3 ? bTrueOrNot : false);
	}
}

void CUISkillTreeDlg::SetPageInCharRegion()			
{
	
	AllClearImageByName("public", false);

	switch ( CGameBase::s_pPlayer->m_InfoBase.eNation )
	{
		
		case NATION_KARUS:	
			AllClearImageByName("hunter", false);  
			AllClearImageByName("berserker", false);
			AllClearImageByName("sorcerer", false);
			AllClearImageByName("shaman", false);
			AllClearImageByName("Shadow Knight",false);
			AllClearImageByName("Berserker Hero", false);
			AllClearImageByName("Elemental Lord", false);
			AllClearImageByName("Shadow Bane", false);
			
			switch ( CGameBase::s_pPlayer->m_InfoBase.eClass )
			{
				case CLASS_KARUS_WARRIOR:
				case CLASS_KARUS_ROGUE:
				case CLASS_KARUS_WIZARD:
				case CLASS_KARUS_PRIEST:
					AllClearImageByName("public", true);
					break;

				case CLASS_KARUS_BERSERKER:
					AllClearImageByName("berserker", true);
					break;

				case CLASS_KARUS_HUNTER:
					AllClearImageByName("hunter", true);
					break;

				case CLASS_KARUS_SORCERER:
					AllClearImageByName("sorcerer", true);
					break;

				case CLASS_KARUS_SHAMAN:
					AllClearImageByName("shaman", true);
					break;

				case CLASS_KARUS_GUARDIAN:
					AllClearImageByName("Berserker Hero", true);
					break;

				case CLASS_KARUS_PENETRATOR:
					AllClearImageByName("hunter", true);
					break;

				case CLASS_KARUS_NECROMANCER:
					AllClearImageByName("sorcerer", true);
					break;

				case CLASS_KARUS_DARKPRIEST:
					AllClearImageByName("shaman", true);
					break;
			}
			break;

		case NATION_ELMORAD:	
			AllClearImageByName("ranger", false);
			AllClearImageByName("blade", false);
			AllClearImageByName("mage", false);
			AllClearImageByName("cleric", false);
			AllClearImageByName("Blade Master", false);
			AllClearImageByName("Kasar Hood", false);
			AllClearImageByName("Arc Mage", false);
			AllClearImageByName("Paladin", false);

			switch ( CGameBase::s_pPlayer->m_InfoBase.eClass )
			{
				case CLASS_ELMORAD_WARRIOR:
				case CLASS_ELMORAD_ROGUE:
				case CLASS_ELMORAD_WIZARD:
				case CLASS_ELMORAD_PRIEST:
					AllClearImageByName("public", true);
					break;

				case CLASS_ELMORAD_RANGER:
					AllClearImageByName("ranger", true);
					break;

				case CLASS_ELMORAD_BLADE:
					AllClearImageByName("blade", true);
					break;

				case CLASS_ELMORAD_MAGE:
					AllClearImageByName("mage", true);
					break;

				case CLASS_ELMORAD_CLERIC:
					AllClearImageByName("cleric", true);
					break;

				case CLASS_ELMORAD_PROTECTOR:
					AllClearImageByName("Blade Master", true);
					break;

				case CLASS_ELMORAD_ASSASIN:
					AllClearImageByName("ranger", true);
					break;
					
				case CLASS_ELMORAD_ENCHANTER:
					AllClearImageByName("Arc Mage", true);
					break;

				case CLASS_ELMORAD_DRUID:
					AllClearImageByName("cleric", true);
					break;

			}
			break;
	}
	
}

CN3UIImage*	CUISkillTreeDlg::GetChildImageByName(const std::string& szFN)
{
	for(UIListItor itor = m_Children.begin(); m_Children.end() != itor; ++itor)
	{
		CN3UIBase* pChild = (CN3UIBase* )(*itor);
		if ( (pChild->UIType() == UI_TYPE_IMAGE) && (szFN.compare(pChild->m_szID) == 0) )
			return (CN3UIImage*)pChild;
	}

	return NULL;
}

CN3UIBase* CUISkillTreeDlg::GetChildBaseByName(const std::string &szFN)
{
	for(UIListItor itor = m_Children.begin(); m_Children.end() != itor; ++itor)
	{
		CN3UIBase* pChild = (CN3UIBase* )(*itor);
		if ( szFN.compare(pChild->m_szID) == 0 )
			return pChild;
	}

	return NULL;
}

CN3UIButton* CUISkillTreeDlg::GetChildButtonByName(const std::string& szFN)
{
	for(UIListItor itor = m_Children.begin(); m_Children.end() != itor; ++itor)
	{
		CN3UIBase* pChild = (CN3UIBase* )(*itor);
		if ( (pChild->UIType() == UI_TYPE_BUTTON) && (szFN.compare(pChild->m_szID) == 0) )
			return (CN3UIButton*)pChild;
	}

	return NULL;
}

bool CUISkillTreeDlg::OnKeyPress(int iKey)
{
	switch(iKey)
	{
	case SDL_SCANCODE_PAGEUP://DIK_PRIOR:
		PageLeft();
		return true;
	case SDL_SCANCODE_PAGEDOWN://DIK_NEXT:
		PageRight();
		return true;
	case SDL_SCANCODE_ESCAPE://DIK_ESCAPE:
		if(!m_bClosingNow) this->Close();
		return true;
	}

	return CN3UIBase::OnKeyPress(iKey);
}

void CUISkillTreeDlg::SetVisibleWithNoSound(bool bVisible, bool bWork, bool bReFocus)
{
	CN3UIBase::SetVisibleWithNoSound(bVisible, bWork, bReFocus);

	if(bReFocus)
	{
		if(bVisible)
			CGameProcedure::s_pUIMgr->SetVisibleFocusedUI(this);
		else
			CGameProcedure::s_pUIMgr->ReFocusUI();//this_ui
	}
}

void CUISkillTreeDlg::SetVisible(bool bVisible)
{
	CN3UIBase::SetVisible(bVisible);
	if(bVisible)
		CGameProcedure::s_pUIMgr->SetVisibleFocusedUI(this);
	else
		CGameProcedure::s_pUIMgr->ReFocusUI();//this_ui
}
