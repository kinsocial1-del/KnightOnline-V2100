#include "resource.h"

#include "GameProcMain.h"
#include "APISocket.h"
#include "PacketDef.h"
#include "PlayerMySelf.h"
#include "PlayerOtherMgr.h"

#include "N3FXMgr.h"

#include "UIStateBar.h"
#include "UIInventory.h"
#include "UIVarious.h"
#include "UIPartyOrForce.h"
#include "MagicSkillMng.h"
#include "N3SndObj.h"
#include "N3SndObjStream.h"
#include "N3ShapeExtra.h"

#ifdef _DEBUG
#undef THIS_FILE
static char THIS_FILE[]=__FILE__;
#endif

CMagicSkillMng::CMagicSkillMng()
{
	m_pGameProcMain = NULL;
	m_dwRegionMagicState = 0;
	m_dwCastingStateNonAction = 0;
	m_fCastTimeNonAction = 0.0f;
	m_dwNonActionMagicID = 0;
	m_iNonActionMagicTarget = -1;

	m_iMyRegionTargetFXID = 0;

	Init();
}

CMagicSkillMng::CMagicSkillMng(CGameProcMain* pGameProcMain)
{
	m_pGameProcMain = pGameProcMain;
	m_dwRegionMagicState = 0;
	m_dwCastingStateNonAction = 0;
	m_fCastTimeNonAction = 0.0f;
	m_dwNonActionMagicID = 0;
	m_iNonActionMagicTarget = -1;

	m_iMyRegionTargetFXID = 0;

	Init();
}

void CMagicSkillMng::Init()
{
	m_pTbl_Type_1 = new CN3TableBase<struct __TABLE_UPC_SKILL_TYPE_1>;
	m_pTbl_Type_1->LoadFromFile("Data\\Skill_Magic_1.tbl");

	m_pTbl_Type_2 = new CN3TableBase<struct __TABLE_UPC_SKILL_TYPE_2>;
	m_pTbl_Type_2->LoadFromFile("Data\\Skill_Magic_2.tbl");

	m_pTbl_Type_3 = new CN3TableBase<struct __TABLE_UPC_SKILL_TYPE_3>;
	m_pTbl_Type_3->LoadFromFile("Data\\Skill_Magic_3.tbl");

	m_pTbl_Type_4 = new CN3TableBase<struct __TABLE_UPC_SKILL_TYPE_4>;
	m_pTbl_Type_4->LoadFromFile("Data\\Skill_Magic_4.tbl");

	CLogWriter::Write("skill tables: type1=%d type2=%d type3=%d type4=%d rows",
		(int)m_pTbl_Type_1->GetSize(), (int)m_pTbl_Type_2->GetSize(),
		(int)m_pTbl_Type_3->GetSize(), (int)m_pTbl_Type_4->GetSize());

	//m_pTbl_Type_5 = new CN3TableBase<struct __TABLE_UPC_SKILL_TYPE_5>;
	//m_pTbl_Type_5->LoadFromFile("Data\\Skill_Magic_5.tbl");

	//m_pTbl_Type_6 = new CN3TableBase<struct __TABLE_UPC_SKILL_TYPE_6>;
	//m_pTbl_Type_6->LoadFromFile("Data\\Skill_Magic_6.tbl");

	//m_pTbl_Type_7 = new CN3TableBase<struct __TABLE_UPC_SKILL_TYPE_7>;
	//m_pTbl_Type_7->LoadFromFile("Data\\Skill_Magic_7.tbl");

	//m_pTbl_Type_8 = new CN3TableBase<struct __TABLE_UPC_SKILL_TYPE_8>;
	//m_pTbl_Type_8->LoadFromFile("Data\\Skill_Magic_8.tbl");

	//m_pTbl_Type_9 = new CN3TableBase<struct __TABLE_UPC_SKILL_TYPE_9>;
	//m_pTbl_Type_9->LoadFromFile("Data\\Skill_Magic_9.tbl");

	//m_pTbl_Type_10 = new CN3TableBase<struct __TABLE_UPC_SKILL_TYPE_10>;
	//m_pTbl_Type_10->LoadFromFile("Data\\Skill_Magic_10.tbl");

	m_MySelf.clear();

	m_iTarget = -1;
	m_vTargetPos.Set(0,0,0);

	m_iComboSkillID = 0;
	m_iCurrStep = 0;
	m_iNumStep = 0;
	
	m_RecastTimes.clear();
	m_fDelay = 0.0f;

	m_dwQueuedSkillID = 0;
	m_iQueuedTarget = -1;
	m_fQueuedTime = 0.0f;

	m_dwRegionMagicState = 0;

	InitType4();

	__InfoPlayerBase* pInfoBase = &(s_pPlayer->m_InfoBase);

	/*
		CLASS_KARUS_WARRIOR = 101, CLASS_KARUS_ROGUE, CLASS_KARUS_WIZARD, CLASS_KARUS_PRIEST,
		CLASS_KARUS_BERSERKER = 105, CLASS_KARUS_GUARDIAN, CLASS_KARUS_HUNTER = 107, CLASS_KARUS_PENETRATOR, 
		CLASS_KARUS_SORCERER = 109, CLASS_KARUS_NECROMANCER, CLASS_KARUS_SHAMAN = 111, CLASS_KARUS_DARKPRIEST, 
	
		CLASS_ELMORAD_WARRIOR = 201, CLASS_ELMORAD_ROGUE, CLASS_ELMORAD_WIZARD, CLASS_ELMORAD_PRIEST,
		CLASS_ELMORAD_BLADE = 205, CLASS_EL_PROTECTOR, CLASS_ELMORAD_RANGER = 207, CLASS_ELMORAD_ASSASIN, 
		CLASS_ELMORAD_MAGE = 209, CLASS_ELMORAD_ENCHANTER, CLASS_ELMORAD_CLERIC = 211, CLASS_ELMORAD_DRUID,
	*/

	m_iMyRegionTargetFXID = 0;
	/*
	if( pInfoBase->eClass==CLASS_KARUS_ROGUE || pInfoBase->eClass==CLASS_KARUS_HUNTER || pInfoBase->eClass==CLASS_KARUS_PENETRATOR )
	{
		m_iMyRegionTargetFXID = FXID_REGION_TARGET_KA_ROGUE;
	}
	else if( pInfoBase->eClass==CLASS_KARUS_WIZARD || pInfoBase->eClass==CLASS_KARUS_SORCERER || pInfoBase->eClass==CLASS_KARUS_NECROMANCER )
	{
		m_iMyRegionTargetFXID = FXID_REGION_TARGET_KA_WIZARD;
	}
	else if( pInfoBase->eClass==CLASS_KARUS_PRIEST || pInfoBase->eClass==CLASS_KARUS_SHAMAN || pInfoBase->eClass==CLASS_KARUS_DARKPRIEST )
	{
		m_iMyRegionTargetFXID = FXID_REGION_TARGET_KA_PRIEST;
	}
	else if( pInfoBase->eClass==CLASS_ELMORAD_ROGUE || pInfoBase->eClass==CLASS_ELMORAD_RANGER || pInfoBase->eClass==CLASS_ELMORAD_ASSASIN )
	{
		m_iMyRegionTargetFXID = FXID_REGION_TARGET_EL_ROGUE;
	}
	else if( pInfoBase->eClass==CLASS_ELMORAD_WIZARD || pInfoBase->eClass==CLASS_ELMORAD_MAGE || pInfoBase->eClass==CLASS_ELMORAD_ENCHANTER )
	{
		m_iMyRegionTargetFXID = FXID_REGION_TARGET_EL_WIZARD;
	}
	else if( pInfoBase->eClass==CLASS_ELMORAD_PRIEST || pInfoBase->eClass==CLASS_ELMORAD_CLERIC || pInfoBase->eClass==CLASS_ELMORAD_DRUID )
	{
		m_iMyRegionTargetFXID = FXID_REGION_TARGET_EL_PRIEST;
	}
	*/
}

CMagicSkillMng::~CMagicSkillMng()
{
	m_pGameProcMain = NULL;

	if(m_pTbl_Type_1) 
	{ 
		delete m_pTbl_Type_1; m_pTbl_Type_1 = NULL;
	}
	if(m_pTbl_Type_2) 
	{
		delete m_pTbl_Type_2; m_pTbl_Type_2 = NULL; 
	}
	if(m_pTbl_Type_3) 
	{ 
		delete m_pTbl_Type_3; m_pTbl_Type_3 = NULL; 
	}
	if(m_pTbl_Type_4) 
	{ 
		delete m_pTbl_Type_4; m_pTbl_Type_4 = NULL; 
	}
	//if (m_pTbl_Type_5) 
	//{ 
	//	delete m_pTbl_Type_5; m_pTbl_Type_5 = NULL;
	//}
	//if (m_pTbl_Type_6) 
	//{ 
	//	delete m_pTbl_Type_6; m_pTbl_Type_6 = NULL; 
	//}
	//if (m_pTbl_Type_7) 
	//{ 
	//	delete m_pTbl_Type_7; m_pTbl_Type_7 = NULL; 
	//}
	//if (m_pTbl_Type_8) 
	//{ 
	//	delete m_pTbl_Type_8; m_pTbl_Type_8 = NULL; 
	//}
	//if (m_pTbl_Type_9) 
	//{ 
	//	delete m_pTbl_Type_9; m_pTbl_Type_9 = NULL; 
	//}
	//if (m_pTbl_Type_10)
	//{ 
	//	delete m_pTbl_Type_10; m_pTbl_Type_10 = NULL; 
	//}
}


bool CMagicSkillMng::IsCasting()
{
	if(s_pPlayer->State() == PSA_SPELLMAGIC || m_iCurrStep != 0 || s_pPlayer->m_dwMagicID != 0xffffffff || s_pPlayer->m_bStun == true || m_fDelay > 0.0f ) 
		return true;	
	return false;
}

bool CMagicSkillMng::CheckValidSkillMagic(_TB_TABLE_UPC_SKILL* pSkill)
{
	if (pSkill == NULL) return false;
	__InfoPlayerBase* pInfoBase = &(s_pPlayer->m_InfoBase);
	__InfoPlayerMySelf* pInfoExt = &(s_pPlayer->m_InfoExt);

	e_Class_Represent Class = CGameProcedure::GetRepresentClass(pInfoBase->eClass);
	if(pInfoExt->iMSP < pSkill->iExhaustMSP)
	{
		if(Class==CLASS_REPRESENT_PRIEST || Class==CLASS_REPRESENT_WIZARD)
		{
			CLogWriter::Write("[SKILL] can-use %d %s refused: not enough MP", pSkill->SkllNum, pSkill->szEngName.c_str());
			return false;
		}
	}

	if(pSkill->dw1stTableType == 1 || pSkill->dw1stTableType == 2)
	{
		if(Class==CLASS_REPRESENT_WARRIOR || Class==CLASS_REPRESENT_ROGUE)
		{
			// The table already holds the real SP cost (MAGIC.Msp). Scaling it
			// by attack asked 2595 SP for a 150 SP skill and refused every
			// warrior skill, while the server would have cast it.
			int ExhaustSP = pSkill->iExhaustMSP;
			if(pInfoExt->iMSP < ExhaustSP)
			{
				CLogWriter::Write("[SKILL] can-use %d %s refused: not enough SP (need %d, have %d)", pSkill->SkllNum, pSkill->szEngName.c_str(), ExhaustSP, pInfoExt->iMSP);
				return false;
			}
		}
	}
	else if(pInfoExt->iMSP < pSkill->iExhaustMSP)
	{
		if(Class==CLASS_REPRESENT_WARRIOR || Class==CLASS_REPRESENT_ROGUE)
		{
			CLogWriter::Write("[SKILL] can-use %d %s refused: not enough SP (need %d, have %d)", pSkill->SkllNum, pSkill->szEngName.c_str(), pSkill->iExhaustMSP, pInfoExt->iMSP);
			return false;
		}
	}

	int LeftItem = s_pPlayer->ItemClass_LeftHand();
	int RightItem = s_pPlayer->ItemClass_RightHand();

	if(pSkill->iNeedSkill==1055 || pSkill->iNeedSkill==2055)
	{
		if((LeftItem != ITEM_CLASS_SWORD && LeftItem != ITEM_CLASS_AXE && LeftItem != ITEM_CLASS_MACE ) ||
			(RightItem != ITEM_CLASS_SWORD && RightItem != ITEM_CLASS_AXE && RightItem != ITEM_CLASS_MACE) )
		{
			CLogWriter::Write("[SKILL] can-use %d %s refused: needs sword, axe or mace in both hands", pSkill->SkllNum, pSkill->szEngName.c_str());
			return false;
		}
	}
	else if(pSkill->iNeedSkill==1056 || pSkill->iNeedSkill==2056)
	{
		if(	RightItem != ITEM_CLASS_SWORD_2H && RightItem != ITEM_CLASS_AXE_2H &&
			RightItem != ITEM_CLASS_MACE_2H && RightItem != ITEM_CLASS_POLEARM )
		{
			CLogWriter::Write("[SKILL] can-use %d %s refused: needs a 2-handed weapon", pSkill->SkllNum, pSkill->szEngName.c_str());
			return false;
		}
	}

	// MAGIC.HP values of 10000 and above mean "take a flat 10,000 HP"
	// (the server does exactly that for Sacrifice); comparing the raw 10001
	// against normal HP refused the skill for every character.
	int iNeedHP = pSkill->iExhaustHP;
	if(iNeedHP >= 10000) iNeedHP = 10001;
	if(pInfoBase->iHP < iNeedHP)
	{
		CLogWriter::Write("[SKILL] can-use %d %s refused: not enough HP (need %d, have %d)", pSkill->SkllNum, pSkill->szEngName.c_str(), iNeedHP, pInfoBase->iHP);
		return false;
	}

	int LeftItem1 = LeftItem/10;
	int RightItem1 = RightItem/10;
	
	// NOTE(srmeier): I'm not sure about this but "9" for the e_ItemClass is jewels and stuff...
	// - none of these type of items would be in the hands so... ?
	// - if dwNeedItem == 0 then some other check is needed so maybe dwNeedItem == 9 indicates that no item is needed
	if (pSkill->dwNeedItem != 9) 
	{

		if (pSkill->dwNeedItem != 0 && pSkill->dwNeedItem != LeftItem1 && pSkill->dwNeedItem != RightItem1
			// A long bow (item group 8) also counts as a bow (item group 7).
			&& !(pSkill->dwNeedItem == 7 && (LeftItem1 == 8 || RightItem1 == 8)))
		{
			CLogWriter::Write("[SKILL] can-use %d %s refused: needs item group %d, left %d right %d", pSkill->SkllNum, pSkill->szEngName.c_str(), pSkill->dwNeedItem, LeftItem1, RightItem1);
			return false;
		}
		if (pSkill->dwNeedItem == 0 && (pSkill->dw1stTableType == 1 || pSkill->dw2ndTableType == 1))
		{
			if (LeftItem != 11 && (LeftItem1 < 1 || LeftItem1>5) && RightItem1 != 11 && (RightItem1 < 1 || RightItem1>5))
			{
				CLogWriter::Write("[SKILL] can-use %d %s refused: needs a weapon in hand", pSkill->SkllNum, pSkill->szEngName.c_str());
				return false;
			}
		}
	}

	if(pSkill->dwExhaustItem>0)
	{
		int NumItem = m_pGameProcMain->m_pUIInventory->GetCountInInvByID(pSkill->dwExhaustItem);
		
		if(pSkill->dw1stTableType==2 || pSkill->dw2ndTableType==2)
		{
			__TABLE_UPC_SKILL_TYPE_2* pType2 = m_pTbl_Type_2->Find(pSkill->SkllNum);
			// Skill_Magic_2.tbl may not be installed; without it there is no
			// arrow requirement to check, but a null pType2 must not crash.
			// Keep this rule equal to CheckValidCondition, or the hotbar greys
			// a skill that the cast path allows.
			if(pType2 && NumItem < pType2->iNumArrow)
			{
				CLogWriter::Write("[SKILL] can-use %d %s refused: needs %d arrows, has %d", pSkill->SkllNum, pSkill->szEngName.c_str(), pType2->iNumArrow, NumItem);
				return false;
			}
		}
		else 
		{
			if(NumItem < 1)
			{
				CLogWriter::Write("[SKILL] can-use %d %s refused: needs item %d, has 0", pSkill->SkllNum, pSkill->szEngName.c_str(), pSkill->dwExhaustItem);
				return false;
			}
		}

		__TABLE_ITEM_BASIC* pItem = NULL;														
		__TABLE_ITEM_EXT* pItemExt = NULL;													

		pItem = s_pTbl_Items_Basic.Find(pSkill->dwExhaustItem/1000*1000);	
		if(pItem && pItem->byExtIndex >= 0 && pItem->byExtIndex < MAX_ITEM_EXTENSION) pItemExt = s_pTbl_Items_Exts[pItem->byExtIndex].Find(pSkill->dwExhaustItem%1000);
		if ( NULL == pItem || NULL == pItemExt )
		{
			__ASSERT(0, "NULL Item");
			CLogWriter::Write("[SKILL] can-use %d %s refused: unknown item %d", pSkill->SkllNum, pSkill->szEngName.c_str(), pSkill->dwExhaustItem);
			return false;
		}

		if (pItem->byAttachPoint == ITEM_LIMITED_EXHAUST)
		{
			switch ( pItem->byNeedRace )
			{
				case 0:
					break;

				default:
					if (pItem->byNeedRace != CGameBase::s_pPlayer->m_InfoBase.eRace)
					{
						CLogWriter::Write("[SKILL] can-use %d %s refused: item race %d, player race %d", pSkill->SkllNum, pSkill->szEngName.c_str(), pItem->byNeedRace, CGameBase::s_pPlayer->m_InfoBase.eRace);
						return false;
					}
					break;
			}

			if (pItem->byNeedClass != 0)
			{
				switch (pItem->byNeedClass)
				{
					case CLASS_KINDOF_WARRIOR:
						switch (CGameBase::s_pPlayer->m_InfoBase.eClass)
						{
							case CLASS_KARUS_WARRIOR:
							case CLASS_KARUS_BERSERKER:
							case CLASS_KARUS_GUARDIAN:
							case CLASS_ELMORAD_WARRIOR:
							case CLASS_ELMORAD_BLADE:
							case CLASS_ELMORAD_PROTECTOR:
								break;
							default:
								CLogWriter::Write("[SKILL] can-use %d %s refused: wrong class (player %d, item needs kind %d)", pSkill->SkllNum, pSkill->szEngName.c_str(), (int)CGameBase::s_pPlayer->m_InfoBase.eClass, (int)pItem->byNeedClass);
								return false;
						}
						break;
					case CLASS_KINDOF_ROGUE:
						switch (CGameBase::s_pPlayer->m_InfoBase.eClass)
						{
							case CLASS_KARUS_ROGUE:
							case CLASS_KARUS_HUNTER:
							case CLASS_KARUS_PENETRATOR:
							case CLASS_ELMORAD_ROGUE:
							case CLASS_ELMORAD_RANGER:
							case CLASS_ELMORAD_ASSASIN:
								break;
							default:
								CLogWriter::Write("[SKILL] can-use %d %s refused: wrong class (player %d, item needs kind %d)", pSkill->SkllNum, pSkill->szEngName.c_str(), (int)CGameBase::s_pPlayer->m_InfoBase.eClass, (int)pItem->byNeedClass);
								return false;
						}
						break;
					case CLASS_KINDOF_WIZARD:
						switch (CGameBase::s_pPlayer->m_InfoBase.eClass)
						{
							case CLASS_KARUS_WIZARD:
							case CLASS_KARUS_SORCERER:
							case CLASS_KARUS_NECROMANCER:
							case CLASS_ELMORAD_WIZARD:
							case CLASS_ELMORAD_MAGE:
							case CLASS_ELMORAD_ENCHANTER:
								break;
							default:
								CLogWriter::Write("[SKILL] can-use %d %s refused: wrong class (player %d, item needs kind %d)", pSkill->SkllNum, pSkill->szEngName.c_str(), (int)CGameBase::s_pPlayer->m_InfoBase.eClass, (int)pItem->byNeedClass);
								return false;
						}
						break;
					case CLASS_KINDOF_PRIEST:
						switch (CGameBase::s_pPlayer->m_InfoBase.eClass)
						{
							case CLASS_KARUS_PRIEST:
							case CLASS_KARUS_SHAMAN:
							case CLASS_KARUS_DARKPRIEST:
							case CLASS_ELMORAD_PRIEST:
							case CLASS_ELMORAD_CLERIC:
							case CLASS_ELMORAD_DRUID:
								break;
							default:
								CLogWriter::Write("[SKILL] can-use %d %s refused: wrong class (player %d, item needs kind %d)", pSkill->SkllNum, pSkill->szEngName.c_str(), (int)CGameBase::s_pPlayer->m_InfoBase.eClass, (int)pItem->byNeedClass);
								return false;
						}
						break;
					case CLASS_KINDOF_ATTACK_WARRIOR:
						switch (CGameBase::s_pPlayer->m_InfoBase.eClass)
						{
							case CLASS_KARUS_BERSERKER:
							case CLASS_ELMORAD_BLADE:
								break;
							default:
								CLogWriter::Write("[SKILL] can-use %d %s refused: wrong class (player %d, item needs kind %d)", pSkill->SkllNum, pSkill->szEngName.c_str(), (int)CGameBase::s_pPlayer->m_InfoBase.eClass, (int)pItem->byNeedClass);
								return false;
						}
						break;
					case CLASS_KINDOF_DEFEND_WARRIOR:
						switch (CGameBase::s_pPlayer->m_InfoBase.eClass)
						{
							case CLASS_KARUS_GUARDIAN:
							case CLASS_ELMORAD_PROTECTOR:
								break;
							default:
								CLogWriter::Write("[SKILL] can-use %d %s refused: wrong class (player %d, item needs kind %d)", pSkill->SkllNum, pSkill->szEngName.c_str(), (int)CGameBase::s_pPlayer->m_InfoBase.eClass, (int)pItem->byNeedClass);
								return false;
						}
						break;
					case CLASS_KINDOF_ARCHER:
						switch (CGameBase::s_pPlayer->m_InfoBase.eClass)
						{
							case CLASS_KARUS_HUNTER:
							case CLASS_ELMORAD_RANGER:
								break;
							default:
								CLogWriter::Write("[SKILL] can-use %d %s refused: wrong class (player %d, item needs kind %d)", pSkill->SkllNum, pSkill->szEngName.c_str(), (int)CGameBase::s_pPlayer->m_InfoBase.eClass, (int)pItem->byNeedClass);
								return false;
						}
						break;
					case CLASS_KINDOF_ASSASSIN:
						switch (CGameBase::s_pPlayer->m_InfoBase.eClass)
						{
							case CLASS_KARUS_PENETRATOR:
							case CLASS_ELMORAD_ASSASIN:
								break;
							default:
								CLogWriter::Write("[SKILL] can-use %d %s refused: wrong class (player %d, item needs kind %d)", pSkill->SkllNum, pSkill->szEngName.c_str(), (int)CGameBase::s_pPlayer->m_InfoBase.eClass, (int)pItem->byNeedClass);
								return false;
						}
						break;
					case CLASS_KINDOF_ATTACK_WIZARD:
						switch (CGameBase::s_pPlayer->m_InfoBase.eClass)
						{
							case CLASS_KARUS_SORCERER:
							case CLASS_ELMORAD_MAGE:
								break;
							default:
								CLogWriter::Write("[SKILL] can-use %d %s refused: wrong class (player %d, item needs kind %d)", pSkill->SkllNum, pSkill->szEngName.c_str(), (int)CGameBase::s_pPlayer->m_InfoBase.eClass, (int)pItem->byNeedClass);
								return false;
						}
						break;
					case CLASS_KINDOF_PET_WIZARD:
						switch (CGameBase::s_pPlayer->m_InfoBase.eClass)
						{
							case CLASS_KARUS_NECROMANCER:
							case CLASS_ELMORAD_ENCHANTER:
								break;
							default:
								CLogWriter::Write("[SKILL] can-use %d %s refused: wrong class (player %d, item needs kind %d)", pSkill->SkllNum, pSkill->szEngName.c_str(), (int)CGameBase::s_pPlayer->m_InfoBase.eClass, (int)pItem->byNeedClass);
								return false;
						}
						break;
					case CLASS_KINDOF_HEAL_PRIEST:
						switch (CGameBase::s_pPlayer->m_InfoBase.eClass)
						{
							case CLASS_KARUS_SHAMAN:
							case CLASS_ELMORAD_CLERIC:
								break;
							default:
								CLogWriter::Write("[SKILL] can-use %d %s refused: wrong class (player %d, item needs kind %d)", pSkill->SkllNum, pSkill->szEngName.c_str(), (int)CGameBase::s_pPlayer->m_InfoBase.eClass, (int)pItem->byNeedClass);
								return false;
						}
						break;
					case CLASS_KINDOF_CURSE_PRIEST:
						switch (CGameBase::s_pPlayer->m_InfoBase.eClass)
						{
							case CLASS_KARUS_DARKPRIEST:
							case CLASS_ELMORAD_DRUID:
								break;
							default:
								CLogWriter::Write("[SKILL] can-use %d %s refused: wrong class (player %d, item needs kind %d)", pSkill->SkllNum, pSkill->szEngName.c_str(), (int)CGameBase::s_pPlayer->m_InfoBase.eClass, (int)pItem->byNeedClass);
								return false;
						}
						break;
					default:
						if (CGameBase::s_pPlayer->m_InfoBase.eClass != pItem->byNeedClass)
							return false;
						break;
				}						
			}

			if ( CGameBase::s_pPlayer->m_InfoBase.iLevel < pItem->cNeedLevel+pItemExt->siNeedLevel )
			{
				CLogWriter::Write("[SKILL] can-use %d %s refused: item needs level %d, player %d", pSkill->SkllNum, pSkill->szEngName.c_str(), pItem->cNeedLevel+pItemExt->siNeedLevel, CGameBase::s_pPlayer->m_InfoBase.iLevel);
				return false;
			}

			int iNeedValue;
			iNeedValue = pItem->byNeedStrength;
			if (iNeedValue != 0)
				iNeedValue += pItemExt->siNeedStrength;

			if( iNeedValue > 0 && CGameBase::s_pPlayer->m_InfoExt.iStrength < iNeedValue )
				{
					CLogWriter::Write("[SKILL] can-use %d %s refused: item needs strength %d, player %d", pSkill->SkllNum, pSkill->szEngName.c_str(), iNeedValue, CGameBase::s_pPlayer->m_InfoExt.iStrength);
					return false;
				}

			iNeedValue = pItem->byNeedStamina;
			if (iNeedValue != 0)
				iNeedValue += pItemExt->siNeedStamina;

			if( iNeedValue > 0 && CGameBase::s_pPlayer->m_InfoExt.iStamina < iNeedValue )
				{
					CLogWriter::Write("[SKILL] can-use %d %s refused: item needs health %d, player %d", pSkill->SkllNum, pSkill->szEngName.c_str(), iNeedValue, CGameBase::s_pPlayer->m_InfoExt.iStamina);
					return false;
				}

			iNeedValue = pItem->byNeedDexterity;
			if (iNeedValue != 0)
				iNeedValue += pItemExt->siNeedDexterity;

			if( iNeedValue > 0 && CGameBase::s_pPlayer->m_InfoExt.iDexterity < iNeedValue )
				{
					CLogWriter::Write("[SKILL] can-use %d %s refused: item needs dexterity %d, player %d", pSkill->SkllNum, pSkill->szEngName.c_str(), iNeedValue, CGameBase::s_pPlayer->m_InfoExt.iDexterity);
					return false;
				}

			iNeedValue = pItem->byNeedInteli;
			if (iNeedValue != 0)
				iNeedValue += pItemExt->siNeedInteli;

			if( iNeedValue > 0 && CGameBase::s_pPlayer->m_InfoExt.iIntelligence < iNeedValue )
				{
					CLogWriter::Write("[SKILL] can-use %d %s refused: item needs intelligence %d, player %d", pSkill->SkllNum, pSkill->szEngName.c_str(), iNeedValue, CGameBase::s_pPlayer->m_InfoExt.iIntelligence);
					return false;
				}

			iNeedValue = pItem->byNeedMagicAttack;

			if( iNeedValue > 0 && CGameBase::s_pPlayer->m_InfoExt.iMagicAttak < iNeedValue )
				{
					CLogWriter::Write("[SKILL] can-use %d %s refused: item needs magic power %d, player %d", pSkill->SkllNum, pSkill->szEngName.c_str(), iNeedValue, CGameBase::s_pPlayer->m_InfoExt.iMagicAttak);
					return false;
				}
		}
	}

	return true;
}

#include "N3WorldManager.h"

bool CMagicSkillMng::CheckValidCondition(int iTargetID, _TB_TABLE_UPC_SKILL* pSkill)
{
	__InfoPlayerBase* pInfoBase = &(s_pPlayer->m_InfoBase);
	__InfoPlayerMySelf* pInfoExt = &(s_pPlayer->m_InfoExt);

	e_Class_Represent Class = CGameProcedure::GetRepresentClass(pInfoBase->eClass);

	CLogWriter::Write("[SKILL] condition %d %s: class=%d needSkill=%d needLevel=%d msp=%d hp=%d needItem=%d exhaustItem=%d target=%d",
		pSkill->SkllNum, pSkill->szEngName.c_str(), pInfoBase->eClass, pSkill->iNeedSkill, pSkill->iNeedLevel,
		pSkill->iExhaustMSP, pSkill->iExhaustHP, pSkill->dwNeedItem, pSkill->dwExhaustItem, iTargetID);

	if (pSkill->iNeedSkill != 0)
	{
		if (Class == CLASS_REPRESENT_WARRIOR)
		{
			int NeedSkill = pSkill->iNeedSkill / 10;
			if (NeedSkill != CLASS_KARUS_WARRIOR && NeedSkill != CLASS_KARUS_BERSERKER && NeedSkill != CLASS_KARUS_GUARDIAN && NeedSkill != CLASS_ELMORAD_WARRIOR && NeedSkill != CLASS_ELMORAD_BLADE && NeedSkill != CLASS_ELMORAD_PROTECTOR)
			{
				CLogWriter::Write("[SKILL] condition %d %s refused: skill is for class %d, player class %d", pSkill->SkllNum, pSkill->szEngName.c_str(), NeedSkill, pInfoBase->eClass);
				std::string buff;
				::_LoadStringFromResource(IDS_SKILL_FAIL_DIFFURENTCLASS, buff);
				m_pGameProcMain->MsgOutput(buff, 0xffffff00);
				return false;
			}
		}
		else if (Class == CLASS_REPRESENT_ROGUE)
		{
			int NeedSkill = pSkill->iNeedSkill / 10;
			if (NeedSkill != CLASS_KARUS_ROGUE && NeedSkill != CLASS_KARUS_HUNTER && NeedSkill != CLASS_KARUS_PENETRATOR && NeedSkill != CLASS_ELMORAD_ROGUE && NeedSkill != CLASS_ELMORAD_RANGER && NeedSkill != CLASS_ELMORAD_ASSASIN)
			{
				CLogWriter::Write("[SKILL] condition %d %s refused: skill is for class %d, player class %d", pSkill->SkllNum, pSkill->szEngName.c_str(), NeedSkill, pInfoBase->eClass);
				std::string buff;
				::_LoadStringFromResource(IDS_SKILL_FAIL_DIFFURENTCLASS, buff);
				m_pGameProcMain->MsgOutput(buff, 0xffffff00);
				return false;
			}
		}
		else if (Class == CLASS_REPRESENT_WIZARD)
		{
			int NeedSkill = pSkill->iNeedSkill / 10;
			if (NeedSkill != CLASS_KARUS_WIZARD && NeedSkill != CLASS_KARUS_SORCERER && NeedSkill != CLASS_KARUS_NECROMANCER && NeedSkill != CLASS_ELMORAD_WIZARD && NeedSkill != CLASS_ELMORAD_MAGE && NeedSkill != CLASS_ELMORAD_ENCHANTER)
			{
				CLogWriter::Write("[SKILL] condition %d %s refused: skill is for class %d, player class %d", pSkill->SkllNum, pSkill->szEngName.c_str(), NeedSkill, pInfoBase->eClass);
				std::string buff;
				::_LoadStringFromResource(IDS_SKILL_FAIL_DIFFURENTCLASS, buff);
				m_pGameProcMain->MsgOutput(buff, 0xffffff00);
				return false;
			}
		}
		else if (Class == CLASS_REPRESENT_PRIEST)
		{
			int NeedSkill = pSkill->iNeedSkill / 10;
			if (NeedSkill != CLASS_KARUS_PRIEST && NeedSkill != CLASS_KARUS_DARKPRIEST && NeedSkill != CLASS_KARUS_SHAMAN && NeedSkill != CLASS_ELMORAD_PRIEST && NeedSkill != CLASS_ELMORAD_CLERIC && NeedSkill != CLASS_ELMORAD_DRUID)
			{
				CLogWriter::Write("[SKILL] condition %d %s refused: skill is for class %d, player class %d", pSkill->SkllNum, pSkill->szEngName.c_str(), NeedSkill, pInfoBase->eClass);
				std::string buff;
				::_LoadStringFromResource(IDS_SKILL_FAIL_DIFFURENTCLASS, buff);
				m_pGameProcMain->MsgOutput(buff, 0xffffff00);
				return false;
			}
		}
	}

	if (pInfoExt->iMSP < pSkill->iExhaustMSP)
	{
		if (Class == CLASS_REPRESENT_PRIEST || Class == CLASS_REPRESENT_WIZARD)
		{
			CLogWriter::Write("[SKILL] condition %d %s refused: needs %d MP, has %d", pSkill->SkllNum, pSkill->szEngName.c_str(), pSkill->iExhaustMSP, pInfoExt->iMSP);
			std::string buff;
			::_LoadStringFromResource(IDS_MSG_CASTING_FAIL_LACK_MP, buff);
			m_pGameProcMain->MsgOutput(buff, 0xffffff00);
			return false;
		}
	}

	if (pSkill->dw1stTableType == 1 || pSkill->dw1stTableType == 2)
	{
		if (Class == CLASS_REPRESENT_WARRIOR || Class == CLASS_REPRESENT_ROGUE)
		{
			// Same rule as above and as the server: the cost is the table's
			// own Msp value, not attack-scaled.
			int ExhaustSP = pSkill->iExhaustMSP;
			if (pInfoExt->iMSP < ExhaustSP)
			{
				CLogWriter::Write("[SKILL] condition %d %s refused: needs %d SP, has %d", pSkill->SkllNum, pSkill->szEngName.c_str(), ExhaustSP, pInfoExt->iMSP);
				std::string buff;
				::_LoadStringFromResource(IDS_SKILL_FAIL_LACK_SP, buff);
				m_pGameProcMain->MsgOutput(buff, 0xffffff00);
				return false;
			}
		}
	}
	else if (pInfoExt->iMSP < pSkill->iExhaustMSP)
	{
		if (Class == CLASS_REPRESENT_WARRIOR || Class == CLASS_REPRESENT_ROGUE)
		{
			CLogWriter::Write("[SKILL] condition %d %s refused: needs %d SP, has %d", pSkill->SkllNum, pSkill->szEngName.c_str(), pSkill->iExhaustMSP, pInfoExt->iMSP);
			std::string buff;
			::_LoadStringFromResource(IDS_SKILL_FAIL_LACK_SP, buff);
			m_pGameProcMain->MsgOutput(buff, 0xffffff00);
			return false;
		}
	}

	int LeftItem = s_pPlayer->ItemClass_LeftHand();
	int RightItem = s_pPlayer->ItemClass_RightHand();

	if (pSkill->iNeedSkill == 1055 || pSkill->iNeedSkill == 2055)
	{
		if ((LeftItem != ITEM_CLASS_SWORD && LeftItem != ITEM_CLASS_AXE && LeftItem != ITEM_CLASS_MACE) || (RightItem != ITEM_CLASS_SWORD && RightItem != ITEM_CLASS_AXE && RightItem != ITEM_CLASS_MACE))
		{
			CLogWriter::Write("[SKILL] condition %d %s refused: needs a sword, axe or mace in both hands (left %d, right %d)", pSkill->SkllNum, pSkill->szEngName.c_str(), LeftItem, RightItem);
			std::string buff;
			::_LoadStringFromResource(IDS_SKILL_FAIL_INVALID_ITEM, buff);
			m_pGameProcMain->MsgOutput(buff, 0xffffff00);
			return false;
		}
	}
	else if (pSkill->iNeedSkill == 1056 || pSkill->iNeedSkill == 2056)
	{
		if (RightItem != ITEM_CLASS_SWORD_2H && RightItem != ITEM_CLASS_AXE_2H && RightItem != ITEM_CLASS_MACE_2H && RightItem != ITEM_CLASS_POLEARM)
		{
			CLogWriter::Write("[SKILL] condition %d %s refused: needs a two-handed weapon, right hand is %d", pSkill->SkllNum, pSkill->szEngName.c_str(), RightItem);
			std::string buff;
			::_LoadStringFromResource(IDS_SKILL_FAIL_INVALID_ITEM, buff);
			m_pGameProcMain->MsgOutput(buff, 0xffffff00);
			return false;
		}
	}

	// Same rule as the server: a value of 10000 or more means a flat 10,000 HP.
	int iNeedHP = pSkill->iExhaustHP;
	if(iNeedHP >= 10000) iNeedHP = 10001;
	if (pInfoBase->iHP < iNeedHP)
	{
		CLogWriter::Write("[SKILL] condition %d %s refused: needs %d HP, has %d", pSkill->SkllNum, pSkill->szEngName.c_str(), iNeedHP, pInfoBase->iHP);
		std::string buff;
		::_LoadStringFromResource(IDS_SKILL_FAIL_LACK_HP, buff);
		m_pGameProcMain->MsgOutput(buff, 0xffffff00);
		return false;
	}

	// The server refuses a >= 10,000 HP skill when the caster is the target;
	// say so instead of sending a cast that does nothing.
	if (pSkill->iExhaustHP >= 10000 && (iTargetID == s_pPlayer->IDNumber() || iTargetID == -1))
	{
		CLogWriter::Write("[SKILL] condition %d %s refused: this skill needs another target, not yourself", pSkill->SkllNum, pSkill->szEngName.c_str());
		return false;
	}

	int LeftItem1 = LeftItem / 10;
	int RightItem1 = RightItem / 10;

	// NOTE(srmeier): I'm not sure about this but "9" for the e_ItemClass is jewels and stuff...
	// - none of these type of items would be in the hands so... ?
	// - if dwNeedItem == 0 then some other check is needed so maybe dwNeedItem == 9 indicates that no item is needed
	if (pSkill->dwNeedItem != 9) 
	{

		if (pSkill->dwNeedItem != 0 && pSkill->dwNeedItem != LeftItem1 && pSkill->dwNeedItem != RightItem1
			// A long bow (item group 8) also counts as a bow (item group 7).
			&& !(pSkill->dwNeedItem == 7 && (LeftItem1 == 8 || RightItem1 == 8)))
		{
			CLogWriter::Write("[SKILL] condition %d %s refused: needs item group %d, left %d right %d", pSkill->SkllNum, pSkill->szEngName.c_str(), pSkill->dwNeedItem, LeftItem1, RightItem1);
			std::string buff;
			::_LoadStringFromResource(IDS_SKILL_FAIL_INVALID_ITEM, buff);
			m_pGameProcMain->MsgOutput(buff, 0xffffff00);
			return false;
		}
		if (pSkill->dwNeedItem == 0 && (pSkill->dw1stTableType == 1 || pSkill->dw2ndTableType == 1))
		{
			if (LeftItem != 11 && (LeftItem1 < 1 || LeftItem1>5) && RightItem1 != 11 && (RightItem1 < 1 || RightItem1>5))
			{
				CLogWriter::Write("[SKILL] condition %d %s refused: needs a weapon in hand, left %d right %d", pSkill->SkllNum, pSkill->szEngName.c_str(), LeftItem, RightItem);
				std::string buff;
				::_LoadStringFromResource(IDS_SKILL_FAIL_INVALID_ITEM, buff);
				m_pGameProcMain->MsgOutput(buff, 0xffffff00);
				return false;
			}
		}

	}

	if (pSkill->dwExhaustItem > 0)
	{
		int NumItem = m_pGameProcMain->m_pUIInventory->GetCountInInvByID(pSkill->dwExhaustItem);
		if (pSkill->dw1stTableType == 2 || pSkill->dw2ndTableType == 2)
		{
			__TABLE_UPC_SKILL_TYPE_2* pType2 = m_pTbl_Type_2->Find(pSkill->SkllNum);
			// Skill_Magic_2.tbl may not be installed; without it there is no
			// arrow requirement to check, but a null pType2 must not crash.
			if (pType2 != NULL && NumItem < pType2->iNumArrow)
			{
				CLogWriter::Write("[SKILL] condition %d %s refused: needs %d arrows (%d), has %d", pSkill->SkllNum, pSkill->szEngName.c_str(), pType2->iNumArrow, pSkill->dwExhaustItem, NumItem);
				std::string szMsg; ::_LoadStringFromResource(IDS_SKILL_FAIL_LACK_ITEM, szMsg);
				m_pGameProcMain->MsgOutput(szMsg, 0xffffff00);
				return false;
			}
		}
		else
		{
			if (NumItem < 1)
			{
				CLogWriter::Write("[SKILL] condition %d %s refused: needs item %d, has 0", pSkill->SkllNum, pSkill->szEngName.c_str(), pSkill->dwExhaustItem);
				std::string szMsg; ::_LoadStringFromResource(IDS_SKILL_FAIL_LACK_ITEM, szMsg);
				m_pGameProcMain->MsgOutput(szMsg, 0xffffff00);
				return false;
			}
		}

		__TABLE_ITEM_BASIC* pItem = NULL;		
		__TABLE_ITEM_EXT* pItemExt = NULL;

		pItem = s_pTbl_Items_Basic.Find(pSkill->dwExhaustItem / 1000 * 1000);
		if (pItem && pItem->byExtIndex >= 0 && pItem->byExtIndex < MAX_ITEM_EXTENSION) pItemExt = s_pTbl_Items_Exts[pItem->byExtIndex].Find(pSkill->dwExhaustItem % 1000);
		if (NULL == pItem || NULL == pItemExt)
		{
			__ASSERT(0, "NULL Item");
			CLogWriter::Write("[SKILL] condition %d %s refused: item %d is not in Item_Org", pSkill->SkllNum, pSkill->szEngName.c_str(), pSkill->dwExhaustItem);
			return false;
		}

		if (pItem->byAttachPoint == ITEM_LIMITED_EXHAUST)
		{
			switch (pItem->byNeedRace)
			{
			case 0:
				break;

			default:
				if (pItem->byNeedRace != CGameBase::s_pPlayer->m_InfoBase.eRace)
					{
						CLogWriter::Write("[SKILL] condition %d %s refused: item race %d, player race %d", pSkill->SkllNum, pSkill->szEngName.c_str(), (int)pItem->byNeedRace, (int)CGameBase::s_pPlayer->m_InfoBase.eRace);
						return false;
					}
				break;
			}

			if (pItem->byNeedClass != 0)
			{
				switch (pItem->byNeedClass)
				{
				case CLASS_KINDOF_WARRIOR:
					switch (CGameBase::s_pPlayer->m_InfoBase.eClass)
					{
					case CLASS_KARUS_WARRIOR:
					case CLASS_KARUS_BERSERKER:
					case CLASS_KARUS_GUARDIAN:
					case CLASS_ELMORAD_WARRIOR:
					case CLASS_ELMORAD_BLADE:
					case CLASS_ELMORAD_PROTECTOR:
						break;
					default:
						{
							CLogWriter::Write("[SKILL] condition %d %s refused: wrong class (player %d, item needs kind %d)", pSkill->SkllNum, pSkill->szEngName.c_str(), (int)CGameBase::s_pPlayer->m_InfoBase.eClass, (int)pItem->byNeedClass);
							return false;
						}
					}
					break;

				case CLASS_KINDOF_ROGUE:
					switch (CGameBase::s_pPlayer->m_InfoBase.eClass)
					{
					case CLASS_KARUS_ROGUE:
					case CLASS_KARUS_HUNTER:
					case CLASS_KARUS_PENETRATOR:
					case CLASS_ELMORAD_ROGUE:
					case CLASS_ELMORAD_RANGER:
					case CLASS_ELMORAD_ASSASIN:
						break;
					default:
						{
							CLogWriter::Write("[SKILL] condition %d %s refused: wrong class (player %d, item needs kind %d)", pSkill->SkllNum, pSkill->szEngName.c_str(), (int)CGameBase::s_pPlayer->m_InfoBase.eClass, (int)pItem->byNeedClass);
							return false;
						}
					}
					break;

				case CLASS_KINDOF_WIZARD:
					switch (CGameBase::s_pPlayer->m_InfoBase.eClass)
					{
					case CLASS_KARUS_WIZARD:
					case CLASS_KARUS_SORCERER:
					case CLASS_KARUS_NECROMANCER:
					case CLASS_ELMORAD_WIZARD:
					case CLASS_ELMORAD_MAGE:
					case CLASS_ELMORAD_ENCHANTER:
						break;
					default:
						{
							CLogWriter::Write("[SKILL] condition %d %s refused: wrong class (player %d, item needs kind %d)", pSkill->SkllNum, pSkill->szEngName.c_str(), (int)CGameBase::s_pPlayer->m_InfoBase.eClass, (int)pItem->byNeedClass);
							return false;
						}
					}
					break;

				case CLASS_KINDOF_PRIEST:
					switch (CGameBase::s_pPlayer->m_InfoBase.eClass)
					{
					case CLASS_KARUS_PRIEST:
					case CLASS_KARUS_SHAMAN:
					case CLASS_KARUS_DARKPRIEST:
					case CLASS_ELMORAD_PRIEST:
					case CLASS_ELMORAD_CLERIC:
					case CLASS_ELMORAD_DRUID:
						break;
					default:
						{
							CLogWriter::Write("[SKILL] condition %d %s refused: wrong class (player %d, item needs kind %d)", pSkill->SkllNum, pSkill->szEngName.c_str(), (int)CGameBase::s_pPlayer->m_InfoBase.eClass, (int)pItem->byNeedClass);
							return false;
						}
					}
					break;

				case CLASS_KINDOF_ATTACK_WARRIOR:
					switch (CGameBase::s_pPlayer->m_InfoBase.eClass)
					{
					case CLASS_KARUS_BERSERKER:
					case CLASS_ELMORAD_BLADE:
						break;
					default:
						{
							CLogWriter::Write("[SKILL] condition %d %s refused: wrong class (player %d, item needs kind %d)", pSkill->SkllNum, pSkill->szEngName.c_str(), (int)CGameBase::s_pPlayer->m_InfoBase.eClass, (int)pItem->byNeedClass);
							return false;
						}
					}
					break;

				case CLASS_KINDOF_DEFEND_WARRIOR:
					switch (CGameBase::s_pPlayer->m_InfoBase.eClass)
					{
					case CLASS_KARUS_GUARDIAN:
					case CLASS_ELMORAD_PROTECTOR:
						break;
					default:
						{
							CLogWriter::Write("[SKILL] condition %d %s refused: wrong class (player %d, item needs kind %d)", pSkill->SkllNum, pSkill->szEngName.c_str(), (int)CGameBase::s_pPlayer->m_InfoBase.eClass, (int)pItem->byNeedClass);
							return false;
						}
					}
					break;

				case CLASS_KINDOF_ARCHER:
					switch (CGameBase::s_pPlayer->m_InfoBase.eClass)
					{
					case CLASS_KARUS_HUNTER:
					case CLASS_ELMORAD_RANGER:
						break;
					default:
						{
							CLogWriter::Write("[SKILL] condition %d %s refused: wrong class (player %d, item needs kind %d)", pSkill->SkllNum, pSkill->szEngName.c_str(), (int)CGameBase::s_pPlayer->m_InfoBase.eClass, (int)pItem->byNeedClass);
							return false;
						}
					}
					break;

				case CLASS_KINDOF_ASSASSIN:
					switch (CGameBase::s_pPlayer->m_InfoBase.eClass)
					{
					case CLASS_KARUS_PENETRATOR:
					case CLASS_ELMORAD_ASSASIN:
						break;
					default:
						{
							CLogWriter::Write("[SKILL] condition %d %s refused: wrong class (player %d, item needs kind %d)", pSkill->SkllNum, pSkill->szEngName.c_str(), (int)CGameBase::s_pPlayer->m_InfoBase.eClass, (int)pItem->byNeedClass);
							return false;
						}
					}
					break;

				case CLASS_KINDOF_ATTACK_WIZARD:
					switch (CGameBase::s_pPlayer->m_InfoBase.eClass)
					{
					case CLASS_KARUS_SORCERER:
					case CLASS_ELMORAD_MAGE:
						break;
					default:
						{
							CLogWriter::Write("[SKILL] condition %d %s refused: wrong class (player %d, item needs kind %d)", pSkill->SkllNum, pSkill->szEngName.c_str(), (int)CGameBase::s_pPlayer->m_InfoBase.eClass, (int)pItem->byNeedClass);
							return false;
						}
					}
					break;

				case CLASS_KINDOF_PET_WIZARD:
					switch (CGameBase::s_pPlayer->m_InfoBase.eClass)
					{
					case CLASS_KARUS_NECROMANCER:
					case CLASS_ELMORAD_ENCHANTER:
						break;
					default:
						{
							CLogWriter::Write("[SKILL] condition %d %s refused: wrong class (player %d, item needs kind %d)", pSkill->SkllNum, pSkill->szEngName.c_str(), (int)CGameBase::s_pPlayer->m_InfoBase.eClass, (int)pItem->byNeedClass);
							return false;
						}
					}
					break;

				case CLASS_KINDOF_HEAL_PRIEST:
					switch (CGameBase::s_pPlayer->m_InfoBase.eClass)
					{
					case CLASS_KARUS_SHAMAN:
					case CLASS_ELMORAD_CLERIC:
						break;
					default:
						{
							CLogWriter::Write("[SKILL] condition %d %s refused: wrong class (player %d, item needs kind %d)", pSkill->SkllNum, pSkill->szEngName.c_str(), (int)CGameBase::s_pPlayer->m_InfoBase.eClass, (int)pItem->byNeedClass);
							return false;
						}
					}
					break;

				case CLASS_KINDOF_CURSE_PRIEST:
					switch (CGameBase::s_pPlayer->m_InfoBase.eClass)
					{
					case CLASS_KARUS_DARKPRIEST:
					case CLASS_ELMORAD_DRUID:
						break;
					default:
						{
							CLogWriter::Write("[SKILL] condition %d %s refused: wrong class (player %d, item needs kind %d)", pSkill->SkllNum, pSkill->szEngName.c_str(), (int)CGameBase::s_pPlayer->m_InfoBase.eClass, (int)pItem->byNeedClass);
							return false;
						}
					}
					break;

				default:
					if (CGameBase::s_pPlayer->m_InfoBase.eClass != pItem->byNeedClass)
					{
						CLogWriter::Write("[SKILL] condition %d %s refused: wrong class (player %d, item needs %d)", pSkill->SkllNum, pSkill->szEngName.c_str(), (int)CGameBase::s_pPlayer->m_InfoBase.eClass, (int)pItem->byNeedClass);
						return false;
					}
					break;
				}
			}

			if (CGameBase::s_pPlayer->m_InfoBase.iLevel < pItem->cNeedLevel + pItemExt->siNeedLevel)
			{
				CLogWriter::Write("[SKILL] condition %d %s refused: item needs level %d, player %d", pSkill->SkllNum, pSkill->szEngName.c_str(), pItem->cNeedLevel + pItemExt->siNeedLevel, CGameBase::s_pPlayer->m_InfoBase.iLevel);
				return false;
			}

			int iNeedValue;
			iNeedValue = pItem->byNeedStrength;
			if (iNeedValue != 0)
				iNeedValue += pItemExt->siNeedStrength;

			if (iNeedValue > 0 && CGameBase::s_pPlayer->m_InfoExt.iStrength < iNeedValue)
				{
					CLogWriter::Write("[SKILL] condition %d %s refused: item needs strength %d, player %d", pSkill->SkllNum, pSkill->szEngName.c_str(), iNeedValue, CGameBase::s_pPlayer->m_InfoExt.iStrength);
					return false;
				}

			iNeedValue = pItem->byNeedStamina;
			if (iNeedValue != 0)
				iNeedValue += pItemExt->siNeedStamina;

			if (iNeedValue > 0 && CGameBase::s_pPlayer->m_InfoExt.iStamina < iNeedValue)
				{
					CLogWriter::Write("[SKILL] condition %d %s refused: item needs health %d, player %d", pSkill->SkllNum, pSkill->szEngName.c_str(), iNeedValue, CGameBase::s_pPlayer->m_InfoExt.iStamina);
					return false;
				}

			iNeedValue = pItem->byNeedDexterity;
			if (iNeedValue != 0)
				iNeedValue += pItemExt->siNeedDexterity;

			if (iNeedValue > 0 && CGameBase::s_pPlayer->m_InfoExt.iDexterity < iNeedValue)
				{
					CLogWriter::Write("[SKILL] condition %d %s refused: item needs dexterity %d, player %d", pSkill->SkllNum, pSkill->szEngName.c_str(), iNeedValue, CGameBase::s_pPlayer->m_InfoExt.iDexterity);
					return false;
				}

			iNeedValue = pItem->byNeedInteli;
			if (iNeedValue != 0)
				iNeedValue += pItemExt->siNeedInteli;

			if (iNeedValue > 0 && CGameBase::s_pPlayer->m_InfoExt.iIntelligence < iNeedValue)
				{
					CLogWriter::Write("[SKILL] condition %d %s refused: item needs intelligence %d, player %d", pSkill->SkllNum, pSkill->szEngName.c_str(), iNeedValue, CGameBase::s_pPlayer->m_InfoExt.iIntelligence);
					return false;
				}

			iNeedValue = pItem->byNeedMagicAttack;

			if (iNeedValue > 0 && CGameBase::s_pPlayer->m_InfoExt.iMagicAttak < iNeedValue)
				{
					CLogWriter::Write("[SKILL] condition %d %s refused: item needs magic power %d, player %d", pSkill->SkllNum, pSkill->szEngName.c_str(), iNeedValue, CGameBase::s_pPlayer->m_InfoExt.iMagicAttak);
					return false;
				}
		}
	}

	if ((pSkill->dw1stTableType == 3 || pSkill->dw2ndTableType == 3) && pSkill->iTarget == SKILLMAGIC_TARGET_SELF)
	{
		__TABLE_UPC_SKILL_TYPE_3* pType3 = m_pTbl_Type_3->Find(pSkill->SkllNum);
		if (!pType3)
		{
			CLogWriter::Write("[SKILL] condition %d %s refused: no type-3 skill row", pSkill->SkllNum, pSkill->szEngName.c_str());
			return false;
		}

		int key = 0;
		if (pType3->iStartDamage > 0 || (pType3->iStartDamage == 0 && pType3->iDuraDamage > 0)) key = DDTYPE_TYPE3_DUR_OUR;
		else 
			key = DDTYPE_TYPE3_DUR_ENEMY;

		key += pType3->iDDType;

		if (key == DDTYPE_TYPE3_DUR_OUR)
		{
			std::multimap<int, uint32_t>::iterator it, itend;
			itend = m_ListBuffTypeID.end();
			it = m_ListBuffTypeID.find(key);
			if (it != itend)
			{
				CLogWriter::Write("[SKILL] condition %d %s refused: that buff is already active", pSkill->SkllNum, pSkill->szEngName.c_str());
				return false;
			}
		}
	}

	if ((pSkill->dw1stTableType == 4 || pSkill->dw2ndTableType == 4) && ((pSkill->iTarget == SKILLMAGIC_TARGET_SELF) || (iTargetID == s_pPlayer->IDNumber())))
	{
		__TABLE_UPC_SKILL_TYPE_4* pType4 = m_pTbl_Type_4->Find(pSkill->SkllNum);
		if (!pType4)
		{
			CLogWriter::Write("[SKILL] condition %d %s refused: no type-4 skill row", pSkill->SkllNum, pSkill->szEngName.c_str());
			return false;
		}

		switch (pType4->iBuffType)
		{
		case BUFFTYPE_MAXHP:
			if (m_iMaxHP != 0) 
				{
				CLogWriter::Write("[SKILL] condition %d %s refused: that buff type is already active", pSkill->SkllNum, pSkill->szEngName.c_str());
				return false;
			}
			break;

		case BUFFTYPE_AC:
			if (m_iAC != 0) 
				{
				CLogWriter::Write("[SKILL] condition %d %s refused: that buff type is already active", pSkill->SkllNum, pSkill->szEngName.c_str());
				return false;
			}
			break;

		case BUFFTYPE_ATTACK:
			if (m_iAttack != 0) 
				{
				CLogWriter::Write("[SKILL] condition %d %s refused: that buff type is already active", pSkill->SkllNum, pSkill->szEngName.c_str());
				return false;
			}
			break;

		case BUFFTYPE_ATTACKSPEED:
			if (m_fAttackSpeed != 1.0f) 
				{
				CLogWriter::Write("[SKILL] condition %d %s refused: that buff type is already active", pSkill->SkllNum, pSkill->szEngName.c_str());
				return false;
			}
			break;

		case BUFFTYPE_SPEED:
			if (m_fSpeed != 1.0f) 
				{
				CLogWriter::Write("[SKILL] condition %d %s refused: that buff type is already active", pSkill->SkllNum, pSkill->szEngName.c_str());
				return false;
			}
			break;

		case BUFFTYPE_ABILITY:
			if (m_iStr != 0 || m_iSta != 0 || m_iDex != 0 || m_iInt != 0 || m_iMAP != 0) 
				{
				CLogWriter::Write("[SKILL] condition %d %s refused: that buff type is already active", pSkill->SkllNum, pSkill->szEngName.c_str());
				return false;
			}
			break;

		case BUFFTYPE_RESIST:
			if (m_iFireR != 0 || m_iColdR != 0 || m_iLightningR != 0 || m_iMagicR != 0 || m_iDeseaseR != 0 || m_iPoisonR != 0)
				{
				CLogWriter::Write("[SKILL] condition %d %s refused: that buff type is already active", pSkill->SkllNum, pSkill->szEngName.c_str());
				return false;
			}
			break;
		}
	}

	CPlayerBase* pTarget = m_pGameProcMain->CharacterGetByID(iTargetID, false);
	if (pTarget == NULL) return true;

	__Vector3 vNormal, vMyPos, vGap, vDir, vSkillPos;

	vMyPos = s_pPlayer->Position();
	vMyPos.y += s_pPlayer->Height() / 2;

	vDir = (pTarget->Position() + pTarget->Height() / 2) - vMyPos;
	vGap = vDir;
	vDir.Normalize();


	bool bColShape = ACT_WORLD->CheckCollisionWithShape(vMyPos, vDir, vGap.Magnitude(), &vSkillPos, &vNormal);

	switch (pSkill->iTarget)
	{
	case SKILLMAGIC_TARGET_SELF:
	{
		break;
	}
	case SKILLMAGIC_TARGET_FRIEND_WITHME:
	{
		//			if(pTarget->m_InfoBase.eNation==pInfoBase->eNation)
		//			{
		//				if(bColShape)
		//				{
		//					std::string szMsg; ::_LoadStringFromResource(IDS_SKILL_FAIL_OBJECT_BLOCK, szMsg);
		//					m_pGameProcMain->MsgOutput(szMsg, 0xffffff00);
		//					return false;
		//				}
		//			}
		break;
	}
	case SKILLMAGIC_TARGET_FRIEND_ONLY:
	{
		//			if(pTarget->m_InfoBase.eNation==pInfoBase->eNation)
		//			{
		//				if(bColShape)
		//				{
		//					std::string szMsg; ::_LoadStringFromResource(IDS_SKILL_FAIL_OBJECT_BLOCK, szMsg);
		//					m_pGameProcMain->MsgOutput(szMsg, 0xffffff00);
		//					return false;
		//				}
		//			}
		break;
	}
	case SKILLMAGIC_TARGET_PARTY:
	{
		//			__InfoPartyOrForce* pInfo = (__InfoPartyOrForce*)m_pGameProcMain->m_pUIPartyOrForce->MemberInfoGetSelected();
		//			if(!pInfo && iTargetID==-1)
		//				return true;

		//			int iMemberIndex  = -1;
		//			if( m_pGameProcMain->m_pUIPartyOrForce->MemberInfoGetByID(pTarget->IDNumber(), iMemberIndex) )
		//			{
		//				if(bColShape)
		//				{
		//					std::string szMsg; ::_LoadStringFromResource(IDS_SKILL_FAIL_OBJECT_BLOCK, szMsg);
		//					m_pGameProcMain->MsgOutput(szMsg, 0xffffff00);
		//					return false;
		//				}
		//			}
		break;
	}
	case SKILLMAGIC_TARGET_NPC_ONLY:
	{
		if (bColShape)
		{
			std::string szMsg; ::_LoadStringFromResource(IDS_SKILL_FAIL_OBJECT_BLOCK, szMsg);
			m_pGameProcMain->MsgOutput(szMsg, 0xffffff00);
			return false;
		}
		break;
	}
	case SKILLMAGIC_TARGET_PARTY_ALL:
	{
		break;
	}
	case SKILLMAGIC_TARGET_ENEMY_ONLY:
	{
		if (pTarget->m_InfoBase.eNation != pInfoBase->eNation)
		{
			if (bColShape)
			{
				std::string szMsg; ::_LoadStringFromResource(IDS_SKILL_FAIL_OBJECT_BLOCK, szMsg);
				m_pGameProcMain->MsgOutput(szMsg, 0xffffff00);
				return false;
			}
		}
		break;
	}
	case SKILLMAGIC_TARGET_ALL:
	{
		if (bColShape)
		{
			std::string szMsg; ::_LoadStringFromResource(IDS_SKILL_FAIL_OBJECT_BLOCK, szMsg);
			m_pGameProcMain->MsgOutput(szMsg, 0xffffff00);
			return false;
		}
		break;
	}
	case SKILLMAGIC_TARGET_AREA:
	case SKILLMAGIC_TARGET_AREA_ENEMY:
	case SKILLMAGIC_TARGET_AREA_FRIEND:
	case SKILLMAGIC_TARGET_AREA_ALL:
	{
		break;
	}
	case SKILLMAGIC_TARGET_DEAD_FRIEND_ONLY:
	{
		if (pTarget->m_InfoBase.eNation == pInfoBase->eNation && pTarget->IsDead())
		{
			if (bColShape)
			{
				std::string szMsg; ::_LoadStringFromResource(IDS_SKILL_FAIL_OBJECT_BLOCK, szMsg);
				m_pGameProcMain->MsgOutput(szMsg, 0xffffff00);
				return false;
			}
		}
		break;
	}
	default:
		break;
	}
	return true;
}

bool CMagicSkillMng::MsgSend_MagicProcess(int iTargetID, _TB_TABLE_UPC_SKILL* pSkill)
{
	if(!pSkill)
	{
		CLogWriter::Write("[SKILL] refused: no skill table row (target=%d)", iTargetID);
		return false;
	}

	// One recast entry per skill, shared by animated and non-action skills.
	// A single global timer blocked every other skill for the whole cooldown
	// of the skill that was just cast.
	std::map<uint32_t, float>::iterator itRecast = m_RecastTimes.find(pSkill->SkllNum);
	bool bOnRecast = (itRecast != m_RecastTimes.end() && itRecast->second > 0.0f);

	CLogWriter::Write("[SKILL] press %d %s target=%d dead=%d recast=%.1f casting=%d",
		pSkill->SkllNum, pSkill->szEngName.c_str(), iTargetID,
		s_pPlayer->IsDead() ? 1 : 0, bOnRecast ? itRecast->second : 0.0f, IsCasting() ? 1 : 0);

	if(s_pPlayer->IsDead())
	{
		CLogWriter::Write("[SKILL] refused %d %s: player is dead", pSkill->SkllNum, pSkill->szEngName.c_str());
		return false;
	}

	if(pSkill->iSelfAnimID1 >= 0)
	{
		if(bOnRecast)
		{
			CLogWriter::Write("[SKILL] refused %d %s: still cooling down, %.1f s left", pSkill->SkllNum, pSkill->szEngName.c_str(), itRecast->second);
			return false;
		}
		if(IsCasting())
		{
			// The icon is grey only for its own recast, so a press during the
			// ~1.2 s combo must not be lost. Keep one press and send it when
			// the animation ends.
			if(m_iCurrStep > 0 && (int)pSkill->SkllNum != m_iComboSkillID && m_dwQueuedSkillID == 0)
			{
				m_dwQueuedSkillID = pSkill->SkllNum;
				m_iQueuedTarget = iTargetID;
				m_fQueuedTime = 0.0f;
				CLogWriter::Write("[SKILL] queued %d %s: another skill is playing, it will send after the animation", pSkill->SkllNum, pSkill->szEngName.c_str());
			}
			else
			{
				CLogWriter::Write("[SKILL] refused %d %s: another skill is casting", pSkill->SkllNum, pSkill->szEngName.c_str());
			}
			return false;
		}
	}
	else
	{
		if( m_dwCastingStateNonAction != 0 || bOnRecast )
		{
			CLogWriter::Write("[SKILL] refused %d %s: non-action cast busy or cooling down", pSkill->SkllNum, pSkill->szEngName.c_str());
			return false;
		}
	}
	
	CLogWriter::Write("[SKILL] send %d %s target=%d", pSkill->SkllNum, pSkill->szEngName.c_str(), iTargetID);

	if(!CheckValidCondition(iTargetID, pSkill)) 
	{
		CLogWriter::Write("[SKILL] send %d %s refused by the local condition check", pSkill->SkllNum, pSkill->szEngName.c_str());
		return false;
	}

	__InfoPlayerBase* pInfoBase = &(s_pPlayer->m_InfoBase);
	__InfoPlayerMySelf* pInfoExt = &(s_pPlayer->m_InfoExt);
	CPlayerBase* pTarget = m_pGameProcMain->CharacterGetByID(iTargetID, false);

	CGameProcedure::s_pFX->Stop(s_pPlayer->IDNumber(), s_pPlayer->IDNumber(), m_iMyRegionTargetFXID, m_iMyRegionTargetFXID, true);
	m_dwRegionMagicState = 0;	
	if(m_iMyRegionTargetFXID == 0)
	{
		if(pInfoBase->eNation == NATION_KARUS)
		{
			m_iMyRegionTargetFXID = FXID_REGION_TARGET_KA_WIZARD;
		}
		else if(pInfoBase->eNation == NATION_ELMORAD)
		{
			m_iMyRegionTargetFXID = FXID_REGION_TARGET_EL_WIZARD;
		}
	}

	float fDist = s_pPlayer->Radius() + 1.0f;
	if(pTarget) fDist += pTarget->Radius();

	switch(pSkill->iTarget)
	{
	case SKILLMAGIC_TARGET_SELF:
		{
			StartSkillMagicAtTargetPacket(pSkill, (int16_t)s_pPlayer->IDNumber());
			return true;
		}
	case SKILLMAGIC_TARGET_FRIEND_WITHME:
		{
			if(!pTarget)
			{
				StartSkillMagicAtTargetPacket(pSkill, (int16_t)s_pPlayer->IDNumber());
				return true;
			}
			else if(pTarget->m_InfoBase.eNation==pInfoBase->eNation)
			{
				if( !CheckValidDistance(pSkill, pTarget->Position(), fDist) ) return false;
				StartSkillMagicAtTargetPacket(pSkill, (int16_t)pTarget->IDNumber());
				return true;
			}
			break;
		}
	case SKILLMAGIC_TARGET_FRIEND_ONLY:
		{
			if(pTarget && pTarget->m_InfoBase.eNation==pInfoBase->eNation)
			{
				if( !CheckValidDistance(pSkill, pTarget->Position(), fDist) ) return false;
				StartSkillMagicAtTargetPacket(pSkill, (int16_t)pTarget->IDNumber());
				return true;
			}
			break;
		}
	case SKILLMAGIC_TARGET_PARTY:
		{
			__InfoPartyOrForce* pInfo = (__InfoPartyOrForce*)m_pGameProcMain->m_pUIPartyOrForce->MemberInfoGetSelected();
			if(!pInfo && iTargetID==-1) pTarget = (CPlayerBase*)s_pPlayer;

			int iMemberIndex  = -1;
			if(pTarget && 
				( m_pGameProcMain->m_pUIPartyOrForce->MemberInfoGetByID(pTarget->IDNumber(), iMemberIndex) ||
				pTarget->IDNumber() == s_pPlayer->IDNumber() ) )
			{
				if( !CheckValidDistance(pSkill, pTarget->Position(), fDist) ) return false;
				StartSkillMagicAtTargetPacket(pSkill, (int16_t)pTarget->IDNumber());
				return true;
			}
			else if(pInfo)	//°Å¸®¿¡ »ó°ü¾øÀÌ ÆÄÆ¼¿øµé¿¡°Ô ¾µ¶§...
			{
				StartSkillMagicAtTargetPacket(pSkill, (int16_t)pInfo->iID);
				return true;
			}
			break;
		}
	case SKILLMAGIC_TARGET_NPC_ONLY:
		{
			if(pTarget && s_pOPMgr->NPCGetByID(pTarget->IDNumber(), true))
			{
				if( !CheckValidDistance(pSkill, pTarget->Position(), fDist) ) return false;
				StartSkillMagicAtTargetPacket(pSkill, (int16_t)pTarget->IDNumber());
				return true;
			}
			break;
		}
	case SKILLMAGIC_TARGET_PARTY_ALL:
		{
			StartSkillMagicAtPosPacket(pSkill, s_pPlayer->Position());
			return true;
		}
	case SKILLMAGIC_TARGET_ENEMY_ONLY:
		{
			if(pTarget && pTarget->m_InfoBase.eNation!=pInfoBase->eNation)
			{
				if( !CheckValidDistance(pSkill, pTarget->Position(), fDist) ) return false;
				StartSkillMagicAtTargetPacket(pSkill, (int16_t)pTarget->IDNumber());
				return true;
			}
			break;
		}
	case SKILLMAGIC_TARGET_ALL:
		{
			if(pTarget)
			{
				if( !CheckValidDistance(pSkill, pTarget->Position(), fDist) ) return false;
				StartSkillMagicAtTargetPacket(pSkill, (int16_t)pTarget->IDNumber());
				return true;
			}
			break;
		}
	case SKILLMAGIC_TARGET_AREA:
		{
			StartSkillMagicAtPosPacket(pSkill, s_pPlayer->Position());
			return true;
		}
	case SKILLMAGIC_TARGET_AREA_ENEMY:
	case SKILLMAGIC_TARGET_AREA_FRIEND:
	case SKILLMAGIC_TARGET_AREA_ALL:
		{
			m_dwRegionMagicState = 1;
			m_dwRegionSkill = (*pSkill);
			CGameProcedure::s_pFX->TriggerBundle(s_pPlayer->IDNumber(), 0, m_iMyRegionTargetFXID, m_pGameProcMain->m_vMouseSkillPos, m_iMyRegionTargetFXID);
			return true;
		}
	case SKILLMAGIC_TARGET_DEAD_FRIEND_ONLY:
		{
			if(pTarget && pTarget->m_InfoBase.eNation==pInfoBase->eNation && pTarget->IsDead())
			{
				if( !CheckValidDistance(pSkill, pTarget->Position(), fDist) ) return false;
				StartSkillMagicAtTargetPacket(pSkill, (int16_t)pTarget->IDNumber());
				return true;
			}
			break;
		}
	default:
		break;
	}

	CLogWriter::Write("[SKILL] refused %d %s target=%d: no valid target for target type %d (target found=%d)",
		pSkill->SkllNum, pSkill->szEngName.c_str(), iTargetID, pSkill->iTarget, pTarget ? 1 : 0);
	return false;
}


bool CMagicSkillMng::CheckValidDistance(_TB_TABLE_UPC_SKILL* pSkill, __Vector3 vTargetPos, float fTargetRadius)
{
	float fDist = (vTargetPos - s_pPlayer->Position()).Magnitude();
	float fAllowed = (float)pSkill->iValidDist;

	if(pSkill->iValidDist > 0 && fDist <= (pSkill->iValidDist+fTargetRadius + 1.0f)) return true;

	//type1
	if(pSkill->dw1stTableType==1 || pSkill->dw2ndTableType==1)
	{
		__IconItemSkill* pItemIcon = m_pGameProcMain->m_pUIInventory->m_pMySlot[ITEM_SLOT_HAND_RIGHT];
		if(pItemIcon)
		{
			float fValidDist = (pItemIcon->pItemBasic->siAttackRange/10.0f) + fTargetRadius + 1.0f;
			fAllowed = fValidDist;
			if(fValidDist >= fDist) return true;
		}
	}

	if(pSkill->dw1stTableType==2 || pSkill->dw2ndTableType==2)
	{
		__IconItemSkill* pItemIcon1 = m_pGameProcMain->m_pUIInventory->m_pMySlot[ITEM_SLOT_HAND_LEFT];
		__IconItemSkill* pItemIcon2 = m_pGameProcMain->m_pUIInventory->m_pMySlot[ITEM_SLOT_HAND_RIGHT];
		float ItemDistance = 0.0f;

		if(pItemIcon2) ItemDistance = pItemIcon2->pItemBasic->siAttackRange/10.0f;
		if(pItemIcon1) ItemDistance = pItemIcon1->pItemBasic->siAttackRange/10.0f;

		float fValidDist = ItemDistance + fTargetRadius + 1.0f;
		__TABLE_UPC_SKILL_TYPE_2* pType2 = m_pTbl_Type_2->Find(pSkill->SkllNum);
		if (pType2 != NULL)
		{
			fValidDist *= (float)pType2->iAddDist;
			fValidDist /= 100.0f;
		}

		fAllowed = fValidDist;
		if(fValidDist >= fDist) return true;
	}

	char szBuff[80];
	std::string szFmt;
	::_LoadStringFromResource(IDS_SKILL_FAIL_SOFAR, szFmt);
	sprintf(szBuff, szFmt.c_str(), pSkill->szName.c_str());
	m_pGameProcMain->MsgOutput(szBuff, 0xffffff00);

	CLogWriter::Write("[SKILL] refused %d %s: target out of range (distance %.1f m, allowed %.1f)",
		pSkill->SkllNum, pSkill->szEngName.c_str(), fDist, fAllowed);
	return false;
}

void CMagicSkillMng::StartSkillMagicAtPosPacket(_TB_TABLE_UPC_SKILL* pSkill, __Vector3 vPos)
{
	if(!pSkill) return;
	int SourceID = s_pPlayer->IDNumber();

	if(pSkill->iSelfAnimID1<0)
	{
		m_dwCastingStateNonAction = 1;
		m_fCastTimeNonAction = (float)pSkill->iCastTime / 10.0f;
		m_dwNonActionMagicID = pSkill->SkllNum;
		m_iNonActionMagicTarget = -1;

		int spart1 = pSkill->iSelfPart1 % 1000;
		int spart2 = pSkill->iSelfPart1 / 1000;
		spart2 = abs(spart2);

		CGameProcedure::s_pFX->TriggerBundle(SourceID, spart1, pSkill->iSelfFX1, SourceID, spart1, -1);
		if(spart2!=0) CGameProcedure::s_pFX->TriggerBundle(SourceID, spart2, pSkill->iSelfFX1, SourceID, spart2, -2);
		return;
	}
	m_pGameProcMain->CommandSitDown(false, false);

	if(pSkill->iCastTime==0)
	{
		SetRecast(pSkill);
		char szBuff[80];
		std::string szFmt;
		::_LoadStringFromResource(IDS_SKILL_USE, szFmt);
		sprintf(szBuff, szFmt.c_str(), pSkill->szName.c_str());
		m_pGameProcMain->MsgOutput(szBuff, 0xffffff00);

		uint8_t byBuff[32];
		int iOffset=0;
		CAPISocket::MP_AddByte(byBuff, iOffset, (uint8_t)WIZ_MAGIC_PROCESS);
		CAPISocket::MP_AddByte(byBuff, iOffset, (uint8_t)N3_SP_MAGIC_EFFECTING);
		CAPISocket::MP_AddDword(byBuff, iOffset, (int)pSkill->SkllNum);
		CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)SourceID);
		CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)-1);

		CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)vPos.x);
		CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)vPos.y);
		CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)vPos.z);
		
		CAPISocket::MP_AddShort(byBuff, iOffset, 0); 
		CAPISocket::MP_AddShort(byBuff, iOffset, 0);
		CAPISocket::MP_AddShort(byBuff, iOffset, 0);
		
		CGameProcedure::s_pSocket->Send(byBuff, iOffset);
		return;
	}


	s_pPlayer->m_dwMagicID = pSkill->SkllNum;
	s_pPlayer->m_fCastingTime = 0.0f;
	m_iTarget = -1;
	m_vTargetPos = vPos;
		
	int spart1 = pSkill->iSelfPart1 % 1000;
	int spart2 = pSkill->iSelfPart1 / 1000;
	spart2 = abs(spart2);

	CGameProcedure::s_pFX->TriggerBundle(SourceID, spart1, pSkill->iSelfFX1, SourceID, spart1, -1);
	if(spart2!=0) CGameProcedure::s_pFX->TriggerBundle(SourceID, spart2, pSkill->iSelfFX1, SourceID, spart2, -2);

	s_pPlayer->m_iIDTarget = -1;			
	s_pPlayer->m_iSkillStep = 1;
	//s_pPlayer->ActionMove(PSM_STOP);
	m_pGameProcMain->CommandMove(MD_STOP, true);

	s_pPlayer->m_iMagicAni = pSkill->iSelfAnimID1;
	if(pSkill->dw1stTableType==2 || pSkill->dw2ndTableType==2)
	{
		int LeftItem = s_pPlayer->ItemClass_LeftHand();
		int RightItem = s_pPlayer->ItemClass_RightHand();
		if(RightItem == ITEM_CLASS_BOW_CROSS || LeftItem==ITEM_CLASS_BOW_CROSS)
		{
			s_pPlayer->m_iMagicAni = ANI_SHOOT_QUARREL_A;
		}
	}
	s_pPlayer->m_fCastFreezeTime = 10.0f;
	s_pPlayer->Action(PSA_SPELLMAGIC, false, NULL);

	uint8_t byBuff[32];
	int iOffset=0;
	CAPISocket::MP_AddByte(byBuff, iOffset, (uint8_t)WIZ_MAGIC_PROCESS);
	CAPISocket::MP_AddByte(byBuff, iOffset, (uint8_t)N3_SP_MAGIC_CASTING);
	CAPISocket::MP_AddDword(byBuff, iOffset, (int)pSkill->SkllNum);
	CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)SourceID);
	CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)-1);

	CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)vPos.x);
	CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)vPos.y);
	CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)vPos.z);
	
	CAPISocket::MP_AddShort(byBuff, iOffset, 0);
	CAPISocket::MP_AddShort(byBuff, iOffset, 0);
	CAPISocket::MP_AddShort(byBuff, iOffset, 0);
	
	CGameProcedure::s_pSocket->Send(byBuff, iOffset); // º¸³½´Ù..


	if(pSkill->iTarget == SKILLMAGIC_TARGET_ENEMY_ONLY) m_pGameProcMain->PlayBGM_Battle();
}

void CMagicSkillMng::StartSkillMagicAtTargetPacket(_TB_TABLE_UPC_SKILL* pSkill, int16_t TargetID)
{
	if(!pSkill) return;
	int SourceID = s_pPlayer->IDNumber();
	if(pSkill->iSelfAnimID1<0)
	{
		m_dwCastingStateNonAction = 1;
		m_fCastTimeNonAction = (float)(pSkill->iCastTime) / 10.0f;
		m_dwNonActionMagicID = pSkill->SkllNum;
		m_iNonActionMagicTarget = TargetID;

		int spart1 = pSkill->iSelfPart1 % 1000;
		int spart2 = pSkill->iSelfPart1 / 1000;
		spart2 = abs(spart2);

		CGameProcedure::s_pFX->TriggerBundle(SourceID, spart1, pSkill->iSelfFX1, SourceID, spart1, -1);
		if(spart2!=0) CGameProcedure::s_pFX->TriggerBundle(SourceID, spart2, pSkill->iSelfFX1, SourceID, spart2, -2);
		return;
	}

	m_pGameProcMain->CommandSitDown(false, false); 
	
	if((pSkill->dw1stTableType==1 || pSkill->dw2ndTableType==1) && pSkill->iCastTime==0)
	{
		CPlayerBase* pTarget = m_pGameProcMain->CharacterGetByID(TargetID, true);
		if(!pTarget) 
			return;

		__TABLE_UPC_SKILL_TYPE_1* pType1 = m_pTbl_Type_1->Find(pSkill->SkllNum);
		if(!pType1) 
			return;

//		D3DCOLOR crTrace = TraceColorGet(pSkill); // ½ºÅ³ÀÇ Á¾·ù¿¡ µû¶ó °Ë±âÀÇ »öÀ» Á¤ÇÑ´Ù..
//		s_pPlayer->PlugTraceColorRemake(crTrace); // °Ë±â »ö Àû¿ë..

		s_pPlayer->RotateTo(pTarget);
		s_pPlayer->m_iSkillStep = 1;
		m_iCurrStep = 1;

		// The server table stores 0 in ComboCount for a single-hit skill. The
		// old loop then queued no animation and ProcessCombo could never reach
		// m_iCurrStep == m_iNumStep, so the player stayed in the skill state
		// and basic attacks were blocked too. Treat 0 as one hit.
		int iCombo = pType1->iNumCombo;
		if(iCombo <= 0) iCombo = 1;
		if(iCombo > 3) iCombo = 3; // iAct has three entries
		m_iNumStep = iCombo;
		m_fComboTime = 0.0f;
		m_iTarget = TargetID;
		m_iComboSkillID = pSkill->SkllNum;
		// Start the cooldown now: this is where the server starts its own.
		SetRecast(pSkill);

		for(int i=0;i<iCombo;i++)
		{
			bool bImmediately = ((0 == i) ? true : false);
			s_pPlayer->AnimationAdd((e_Ani)pType1->iAct[i], bImmediately);
		}			
		
		char szBuff[80];
		std::string szFmt;
		::_LoadStringFromResource(IDS_SKILL_USE, szFmt);
		sprintf(szBuff, szFmt.c_str(), pSkill->szName.c_str());
		m_pGameProcMain->MsgOutput(szBuff, 0xffffff00);
		
		uint8_t byBuff[32];
		int iOffset=0;
		CAPISocket::MP_AddByte(byBuff, iOffset, (uint8_t)WIZ_MAGIC_PROCESS);
		CAPISocket::MP_AddByte(byBuff, iOffset, (uint8_t)N3_SP_MAGIC_EFFECTING);
		CAPISocket::MP_AddDword(byBuff, iOffset, (int)pSkill->SkllNum);
		CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)SourceID);
		CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)TargetID);

		CAPISocket::MP_AddShort(byBuff, iOffset, 1);
		CAPISocket::MP_AddShort(byBuff, iOffset, 1);
		CAPISocket::MP_AddShort(byBuff, iOffset, 0);
		
		CAPISocket::MP_AddShort(byBuff, iOffset, 0);
		CAPISocket::MP_AddShort(byBuff, iOffset, 0);
		CAPISocket::MP_AddShort(byBuff, iOffset, 0);
		
		CGameProcedure::s_pSocket->Send(byBuff, iOffset);
		return;
	}

	if(pSkill->iCastTime==0)
	{
		SetRecast(pSkill);
		char szBuff[80];
		std::string szFmt;
		::_LoadStringFromResource(IDS_SKILL_USE, szFmt);
		sprintf(szBuff, szFmt.c_str(), pSkill->szName.c_str());
		m_pGameProcMain->MsgOutput(szBuff, 0xffffff00);

		uint8_t byBuff[32];
		int iOffset=0;
		CAPISocket::MP_AddByte(byBuff, iOffset, (uint8_t)WIZ_MAGIC_PROCESS);
		CAPISocket::MP_AddByte(byBuff, iOffset, (uint8_t)N3_SP_MAGIC_EFFECTING);
		CAPISocket::MP_AddDword(byBuff, iOffset, (int)pSkill->SkllNum);
		CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)SourceID);
		CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)TargetID);

		CAPISocket::MP_AddShort(byBuff, iOffset, 0);
		CAPISocket::MP_AddShort(byBuff, iOffset, 0);
		CAPISocket::MP_AddShort(byBuff, iOffset, 0);
		
		CAPISocket::MP_AddShort(byBuff, iOffset, 0);
		CAPISocket::MP_AddShort(byBuff, iOffset, 0);
		CAPISocket::MP_AddShort(byBuff, iOffset, 0);
		
		CGameProcedure::s_pSocket->Send(byBuff, iOffset);
		return;
	}

	s_pPlayer->m_dwMagicID = pSkill->SkllNum;
	s_pPlayer->m_fCastingTime = 0.0f;
	m_iTarget = TargetID;
	
	CPlayerBase* pTargetPlayer = m_pGameProcMain->CharacterGetByID(TargetID, false);
			
	int spart1 = pSkill->iSelfPart1 % 1000;
	int spart2 = pSkill->iSelfPart1 / 1000;
	spart2 = abs(spart2);

	CGameProcedure::s_pFX->TriggerBundle(SourceID, spart1, pSkill->iSelfFX1, SourceID, spart1, -1);
	if(spart2!=0) CGameProcedure::s_pFX->TriggerBundle(SourceID, spart2, pSkill->iSelfFX1, SourceID, spart2, -2);

	s_pPlayer->m_iIDTarget = TargetID;			
	s_pPlayer->m_iSkillStep = 1;
	//s_pPlayer->ActionMove(PSM_STOP);
	m_pGameProcMain->CommandMove(MD_STOP, true);

	s_pPlayer->m_iMagicAni = pSkill->iSelfAnimID1;
	if(pSkill->dw1stTableType==2 || pSkill->dw2ndTableType==2)
	{
		int LeftItem = s_pPlayer->ItemClass_LeftHand();
		int RightItem = s_pPlayer->ItemClass_RightHand();
		if(RightItem == ITEM_CLASS_BOW_CROSS || LeftItem==ITEM_CLASS_BOW_CROSS)
		{
			s_pPlayer->m_iMagicAni = ANI_SHOOT_QUARREL_A;
		}
	}
	s_pPlayer->m_fCastFreezeTime = 10.0f;
	s_pPlayer->Action(PSA_SPELLMAGIC, false, pTargetPlayer);

	uint8_t byBuff[32];
	int iOffset=0;
	CAPISocket::MP_AddByte(byBuff, iOffset, (uint8_t)WIZ_MAGIC_PROCESS);
	CAPISocket::MP_AddByte(byBuff, iOffset, (uint8_t)N3_SP_MAGIC_CASTING);
	CAPISocket::MP_AddDword(byBuff, iOffset, (int)pSkill->SkllNum);
	CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)SourceID);
	CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)TargetID);

	CAPISocket::MP_AddShort(byBuff, iOffset, 0);
	CAPISocket::MP_AddShort(byBuff, iOffset, 0);
	CAPISocket::MP_AddShort(byBuff, iOffset, 0);
	
	CAPISocket::MP_AddShort(byBuff, iOffset, 0);
	CAPISocket::MP_AddShort(byBuff, iOffset, 0);
	CAPISocket::MP_AddShort(byBuff, iOffset, 0);
	
	CGameProcedure::s_pSocket->Send(byBuff, iOffset);
	
	if(pSkill->iTarget == SKILLMAGIC_TARGET_ENEMY_ONLY) m_pGameProcMain->PlayBGM_Battle();
}


void CMagicSkillMng::Tick()
{
	m_fDelay -= CN3Base::s_fSecPerFrm;
	if(m_fDelay < 0.0f) m_fDelay = 0.0f;

	for(std::map<uint32_t, float>::iterator it = m_RecastTimes.begin(); it != m_RecastTimes.end(); )
	{
		it->second -= CN3Base::s_fSecPerFrm;
		if(it->second <= 0.0f) it = m_RecastTimes.erase(it);
		else ++it;
	}

	if(	m_iCurrStep!=0 )
	{
		m_fComboTime += CN3Base::s_fSecPerFrm;
		ProcessCombo();
	}
	ProcessCasting();

	if(m_dwQueuedSkillID != 0)
	{
		m_fQueuedTime += CN3Base::s_fSecPerFrm;
		if(m_fQueuedTime > 1.5f)
		{
			m_dwQueuedSkillID = 0;	// stale press, drop it
		}
		else if(!IsCasting())
		{
			_TB_TABLE_UPC_SKILL* pQueued = file_Tbl_Skill.Find(m_dwQueuedSkillID);
			int iTarget = m_iQueuedTarget;
			m_dwQueuedSkillID = 0;
			if(pQueued) MsgSend_MagicProcess(iTarget, pQueued);
		}
	}

	//TRACE("skillmagic tick state : %d time %.2f\n", s_pPlayer->State(), CN3Base::TimeGet());

	if(m_dwRegionMagicState==2)
	{
		m_dwRegionMagicState = 0;
		CGameProcedure::s_pFX->Stop(s_pPlayer->IDNumber(), s_pPlayer->IDNumber(), m_iMyRegionTargetFXID, m_iMyRegionTargetFXID, true);
//		if( !CheckValidDistance(&m_dwRegionSkill, m_pGameProcMain->m_vMouseLBClickedPos, 0) ) return;
//		StartSkillMagicAtPosPacket(&m_dwRegionSkill, m_pGameProcMain->m_vMouseLBClickedPos);		
		if( !CheckValidDistance(&m_dwRegionSkill, m_pGameProcMain->m_vMouseSkillPos, 0) ) return;
		StartSkillMagicAtPosPacket(&m_dwRegionSkill, m_pGameProcMain->m_vMouseSkillPos);		
	}

	if( m_dwCastingStateNonAction == 1)
	{
		m_fCastTimeNonAction -= CN3Base::s_fSecPerFrm;
		if(m_fCastTimeNonAction<0.0f)
		{
			_TB_TABLE_UPC_SKILL* pSkill = file_Tbl_Skill.Find(m_dwNonActionMagicID);
			if(!pSkill) 
			{
				m_dwCastingStateNonAction = 0;
				m_fCastTimeNonAction = 0.0f;
				m_dwNonActionMagicID = 0;
				m_iNonActionMagicTarget = -1;
				return;
			}

			uint8_t byBuff[32];
			int iOffset=0;
			CAPISocket::MP_AddByte(byBuff, iOffset, (uint8_t)WIZ_MAGIC_PROCESS);
			CAPISocket::MP_AddByte(byBuff, iOffset, (uint8_t)N3_SP_MAGIC_EFFECTING);
			CAPISocket::MP_AddDword(byBuff, iOffset, (int)m_dwNonActionMagicID);
			CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)s_pPlayer->IDNumber());
			CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)m_iNonActionMagicTarget);

			CAPISocket::MP_AddShort(byBuff, iOffset, 0);	//targetpos...
			CAPISocket::MP_AddShort(byBuff, iOffset, 0);
			CAPISocket::MP_AddShort(byBuff, iOffset, 0);
			
			CAPISocket::MP_AddShort(byBuff, iOffset, 0);
			CAPISocket::MP_AddShort(byBuff, iOffset, 0);
			CAPISocket::MP_AddShort(byBuff, iOffset, 0);
			
			CGameProcedure::s_pSocket->Send(byBuff, iOffset); 

			m_dwCastingStateNonAction = 0;
			m_fCastTimeNonAction = 0.0f;
			m_dwNonActionMagicID = 0;
			m_iNonActionMagicTarget = -1;

			SetRecast(pSkill);

			char szBuff[80];
			std::string szFmt;
			::_LoadStringFromResource(IDS_SKILL_USE, szFmt);
			sprintf(szBuff, szFmt.c_str(), pSkill->szName.c_str());
			m_pGameProcMain->MsgOutput(szBuff, 0xffffff00);
		}
	}
//	if(s_pPlayer->State()==PSA_SPELLMAGIC) 
}

void CMagicSkillMng::SuccessCast(_TB_TABLE_UPC_SKILL* pSkill, CPlayerBase* pTarget)
{
	s_pPlayer->m_dwMagicID = 0xffffffff;
	s_pPlayer->m_fCastingTime = 0.0f;

	uint8_t byBuff[32];
	int iOffset=0;
	CAPISocket::MP_AddByte(byBuff, iOffset, (uint8_t)WIZ_MAGIC_PROCESS);

	int idx = 0;
	if(pSkill->iFlyingFX==0) 
		CAPISocket::MP_AddByte(byBuff, iOffset, (uint8_t)N3_SP_MAGIC_EFFECTING);
	else
	{
		CAPISocket::MP_AddByte(byBuff, iOffset, (uint8_t)N3_SP_MAGIC_FLYING);
		if(pSkill->dw1stTableType==2 || pSkill->dw2ndTableType==2)
		{
			int iNumArrow = 1;
			__TABLE_UPC_SKILL_TYPE_2* pType2 = m_pTbl_Type_2->Find(pSkill->SkllNum);
			if(pType2) iNumArrow = pType2->iNumArrow;

			idx = AddIdx(pSkill->SkllNum, iNumArrow);
		}
		else idx = AddIdx(pSkill->SkllNum);
	}

	if(pSkill->dw1stTableType==1 || pSkill->dw2ndTableType==1)
	{		
		__TABLE_UPC_SKILL_TYPE_1* pType1 = m_pTbl_Type_1->Find(pSkill->SkllNum);
		if(!pType1) return;

		// The cast is complete and the effecting packet goes out below, so the
		// cooldown starts here, like the server's m_CoolDownList insert.
		SetRecast(pSkill);

		s_pPlayer->RotateTo(pTarget);
		s_pPlayer->m_iSkillStep = 1;
		m_iCurrStep = 1;

		// Same clamp as the instant combo path: 0 means one hit and iAct
		// has three entries. Without it a 0 never reaches iNumStep and the
		// player stays in the skill state, which blocks every skill.
		int iCombo = pType1->iNumCombo;
		if(iCombo <= 0) iCombo = 1;
		if(iCombo > 3) iCombo = 3;
		m_iNumStep = iCombo;
		m_fComboTime = 0.0f;
		m_iComboSkillID = pSkill->SkllNum;

		for(int i=0;i<iCombo;i++)
		{
			bool bImmediately = ((0 == i) ? true : false);
			s_pPlayer->AnimationAdd((const e_Ani)pType1->iAct[i], bImmediately);				
		}			
		
		char szBuff[80];
		std::string szFmt;
		::_LoadStringFromResource(IDS_SKILL_USE, szFmt);
		sprintf(szBuff, szFmt.c_str(), pSkill->szName.c_str());
		m_pGameProcMain->MsgOutput(szBuff, 0xffffff00);
		
		// Reuse the buffer that already holds WIZ_MAGIC_PROCESS and
		// N3_SP_MAGIC_EFFECTING. A second local buffer without the header
		// produced a packet the server cannot parse.
		CAPISocket::MP_AddDword(byBuff, iOffset, (int)pSkill->SkllNum);
		CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)s_pPlayer->IDNumber());
		CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)m_iTarget);

		CAPISocket::MP_AddShort(byBuff, iOffset, 1);
		CAPISocket::MP_AddShort(byBuff, iOffset, 1);
		CAPISocket::MP_AddShort(byBuff, iOffset, 0);
		
		CAPISocket::MP_AddShort(byBuff, iOffset, 0);
		CAPISocket::MP_AddShort(byBuff, iOffset, 0);
		CAPISocket::MP_AddShort(byBuff, iOffset, 0);
		
		CGameProcedure::s_pSocket->Send(byBuff, iOffset);			
	}
	else
	{
		char szBuff[80];
		std::string szFmt;
		::_LoadStringFromResource(IDS_SKILL_USE, szFmt);
		sprintf(szBuff, szFmt.c_str(), pSkill->szName.c_str());
		m_pGameProcMain->MsgOutput(szBuff, 0xffffff00);
		SetRecast(pSkill);
		m_fDelay = 0.3f;
		s_pPlayer->m_iSkillStep = 0;

		CAPISocket::MP_AddDword(byBuff, iOffset, (int)pSkill->SkllNum);
		CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)s_pPlayer->IDNumber());
		CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)m_iTarget);

		CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)m_vTargetPos.x);
		CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)m_vTargetPos.y);
		CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)m_vTargetPos.z);

		CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)idx);
		CAPISocket::MP_AddShort(byBuff, iOffset, 0);
		CAPISocket::MP_AddShort(byBuff, iOffset, 0);

		CGameProcedure::s_pSocket->Send(byBuff, iOffset);

		if(pSkill->iFlyingFX!=0)
		{
			int SourceID = s_pPlayer->IDNumber();
			
			s_pPlayer->m_iMagicAni = pSkill->iSelfAnimID2;
			if(pSkill->dw1stTableType==2 || pSkill->dw2ndTableType==2)
			{
				m_fDelay = 0.1f;
				int LeftItem = s_pPlayer->ItemClass_LeftHand();
				int RightItem = s_pPlayer->ItemClass_RightHand();
				if(RightItem == ITEM_CLASS_BOW_CROSS || LeftItem==ITEM_CLASS_BOW_CROSS)
				{
					s_pPlayer->m_iMagicAni = ANI_SHOOT_QUARREL_B;
				}
			}
			s_pPlayer->m_fCastFreezeTime = 0.0f;
			s_pPlayer->Action(PSA_SPELLMAGIC, false);
			//s_pPlayer->Action(PSA_BASIC, false);
			s_pPlayer->m_iSkillStep = 0;

			CGameProcedure::s_pFX->Stop(SourceID, SourceID, pSkill->iSelfFX1, -1, true);
			CGameProcedure::s_pFX->Stop(SourceID, SourceID, pSkill->iSelfFX1, -2, true);

			if(pSkill->dw1stTableType==2 || pSkill->dw2ndTableType==2)
			{
				int16_t Data[6] = { (int16_t)m_vTargetPos.x, (int16_t)m_vTargetPos.y, (int16_t)m_vTargetPos.z, (int16_t)idx, 0, 0 };
				FlyingType2(pSkill, SourceID, m_iTarget, Data);
				return;
			}

			CPlayerBase* pTarget = m_pGameProcMain->CharacterGetByID(m_iTarget, false);
			int spart1 = pSkill->iSelfPart1 % 1000;
			if(!pTarget)
			{
				__Vector3 vTargetPos = s_pPlayer->Position() + s_pPlayer->Direction();
				CGameProcedure::s_pFX->TriggerBundle(SourceID, spart1, pSkill->iFlyingFX, m_vTargetPos, idx, FX_BUNDLE_MOVE_DIR_FIXEDTARGET);
			}
			else
			{
				CGameProcedure::s_pFX->TriggerBundle(SourceID, spart1, pSkill->iFlyingFX, m_iTarget, 0, idx, FX_BUNDLE_MOVE_DIR_FLEXABLETARGET);
			}
		}
		else
		{
			if(pSkill->iSelfAnimID2>=0)
			{
				s_pPlayer->m_iMagicAni = pSkill->iSelfAnimID2;
				s_pPlayer->m_fCastFreezeTime = 0.0f;
				s_pPlayer->Action(PSA_SPELLMAGIC, false);
				//s_pPlayer->Action(PSA_BASIC, false);				
			}
			s_pPlayer->m_iSkillStep = 0;
		}

		if(pSkill->iSelfFX2>0)
			CGameProcedure::s_pFX->TriggerBundle(s_pPlayer->IDNumber(), pSkill->iSelfPart2, pSkill->iSelfFX2, s_pPlayer->IDNumber(), pSkill->iSelfPart2, -3);
	}
}

void CMagicSkillMng::FailCast(_TB_TABLE_UPC_SKILL* pSkill)
{
	CLogWriter::Write("[SKILL] failcast %d %s", pSkill->SkllNum, pSkill->szEngName.c_str());
	s_pPlayer->m_dwMagicID = 0xffffffff;
	s_pPlayer->m_fCastingTime = 0.0f;
	s_pPlayer->m_iSkillStep = 0;

	uint8_t byBuff[32];
	int iOffset=0;
	CAPISocket::MP_AddByte(byBuff, iOffset, (uint8_t)WIZ_MAGIC_PROCESS);
	CAPISocket::MP_AddByte(byBuff, iOffset, (uint8_t)N3_SP_MAGIC_FAIL);
	CAPISocket::MP_AddDword(byBuff, iOffset, (int)pSkill->SkllNum);
	CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)s_pPlayer->IDNumber());
	CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)s_pPlayer->IDNumber());

	CAPISocket::MP_AddShort(byBuff, iOffset, 0);
	CAPISocket::MP_AddShort(byBuff, iOffset, 0);
	CAPISocket::MP_AddShort(byBuff, iOffset, 0);

	CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)SKILLMAGIC_FAIL_CASTING);
	CAPISocket::MP_AddShort(byBuff, iOffset, 0);
	CAPISocket::MP_AddShort(byBuff, iOffset, 0);

	CGameProcedure::s_pSocket->Send(byBuff, iOffset);	
}

void CMagicSkillMng::ProcessCasting()
{
	if(s_pPlayer->m_dwMagicID != 0xffffffff)
	{
		_TB_TABLE_UPC_SKILL* pSkill = file_Tbl_Skill.Find(s_pPlayer->m_dwMagicID);

		CPlayerBase* pTarget = m_pGameProcMain->CharacterGetByID(m_iTarget, true);
		if(pTarget) s_pPlayer->RotateTo(pTarget);

		if(pSkill)
		{
			float fCastingTime = ((float)pSkill->iCastTime) / 10.0f * s_pPlayer->m_fAttackDelta;
			bool bSuccess = false;
			if( s_pPlayer->m_fCastingTime >= fCastingTime && s_pPlayer->State() == PSA_SPELLMAGIC && s_pPlayer->StateMove() == PSM_STOP)
			{
				SuccessCast(pSkill, pTarget);
				bSuccess = true;
			}
			
			if(bSuccess == false && (s_pPlayer->State()!=PSA_SPELLMAGIC || s_pPlayer->StateMove()!=PSM_STOP))
			{
				FailCast(pSkill);
			}
		}
		else s_pPlayer->m_dwMagicID = 0xffffffff;
	}	
}

void CMagicSkillMng::SetRecast(_TB_TABLE_UPC_SKILL* pSkill)
{
	if(!pSkill) return;
	float fRecast = pSkill->fReCastTime / 10.0f;
	if(fRecast > 0.0f) m_RecastTimes[pSkill->SkllNum] = fRecast;
	else m_RecastTimes.erase(pSkill->SkllNum);
}

bool CMagicSkillMng::IsOnCooldown(uint32_t dwSkillID) const
{
	std::map<uint32_t, float>::const_iterator it = m_RecastTimes.find(dwSkillID);
	return (it != m_RecastTimes.end() && it->second > 0.0f);
}

float CMagicSkillMng::GetRecastRemaining(uint32_t dwSkillID) const
{
	std::map<uint32_t, float>::const_iterator it = m_RecastTimes.find(dwSkillID);
	if(it == m_RecastTimes.end() || it->second <= 0.0f) return 0.0f;
	return it->second;
}

bool CMagicSkillMng::IsSkillReady(_TB_TABLE_UPC_SKILL* pSkill)
{
	if(!pSkill) return false;
	if(IsOnCooldown(pSkill->SkllNum)) return false;

	// Only the skill that is being cast is grey. A cast or combo must not
	// darken every other hotkey: each icon shows its own recast.
	if(m_iCurrStep > 0 && m_iComboSkillID == (int)pSkill->SkllNum) return false;
	if(s_pPlayer && s_pPlayer->m_dwMagicID == pSkill->SkllNum) return false;
	if(m_dwCastingStateNonAction != 0 && m_dwNonActionMagicID == pSkill->SkllNum) return false;
	return true;
}

void CMagicSkillMng::ProcessCombo()
{
	if(m_fComboTime > (s_pPlayer->m_fAttackDelta * 1.2f)) //s_pPlayer->IsAnimationChange())
	{
		if(m_iCurrStep==m_iNumStep)
		{
			m_iCurrStep = -1;
			s_pPlayer->m_iSkillStep = -1;
			m_iNumStep = 0;			
		}	
		m_iCurrStep++;
		s_pPlayer->m_iSkillStep++;
		m_fComboTime = 0.0f;
	}
}

void CMagicSkillMng::MobCasting(_TB_TABLE_UPC_SKILL* pSkill, int iSourceID)
{
	if(!pSkill) 
		return;

	uint8_t byBuff[32];
	int iOffset=0;
	CAPISocket::MP_AddByte(byBuff, iOffset, (uint8_t)WIZ_MAGIC_PROCESS);

	int idx = 0;
	if(pSkill->iFlyingFX==0) 
		CAPISocket::MP_AddByte(byBuff, iOffset, (uint8_t)N3_SP_MAGIC_EFFECTING);
	else
	{
		CAPISocket::MP_AddByte(byBuff, iOffset, (uint8_t)N3_SP_MAGIC_FLYING);
		if(pSkill->dw1stTableType==2 || pSkill->dw2ndTableType==2)
		{
			int iNumArrow = 1;
			__TABLE_UPC_SKILL_TYPE_2* pType2 = m_pTbl_Type_2->Find(pSkill->SkllNum);
			if(pType2) iNumArrow = pType2->iNumArrow;

			idx = AddIdx(pSkill->SkllNum, iNumArrow);
		}
		else idx = AddIdx(pSkill->SkllNum);
	}

	CAPISocket::MP_AddDword(byBuff, iOffset, (int)pSkill->SkllNum);
	CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)iSourceID);
	CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)s_pPlayer->IDNumber());

	CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)m_vTargetPos.x);
	CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)m_vTargetPos.y);
	CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)m_vTargetPos.z);

	CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)idx);
	CAPISocket::MP_AddShort(byBuff, iOffset, 0);
	CAPISocket::MP_AddShort(byBuff, iOffset, 0);

	CGameProcedure::s_pSocket->Send(byBuff, iOffset);
}


void CMagicSkillMng::MsgRecv_Casting(Packet& pkt)
{
	uint32_t dwMagicID = pkt.read<uint32_t>();
	int	iSourceID = pkt.read<int16_t>();
	int	iTargetID = pkt.read<int16_t>();

	int16_t Data[6];
	for(int i=0;i<6;i++)
	{
		Data[i] = pkt.read<int16_t>();
	}

	//if(iSourceID<0) return;
	if(iSourceID<0 || iSourceID==s_pPlayer->IDNumber()) return;
	
	CPlayerBase* pPlayer = m_pGameProcMain->CharacterGetByID(iSourceID, true);
	if(!pPlayer) return;

	_TB_TABLE_UPC_SKILL* pSkill = file_Tbl_Skill.Find(dwMagicID);
	if(!pSkill) return;

	if( s_pOPMgr->NPCGetByID(iSourceID, true) )
	{
		pPlayer->RotateTo((CPlayerBase*)s_pPlayer);
		pPlayer->m_iIDTarget = iTargetID;
		pPlayer->ActionMove(PSM_STOP);
		pPlayer->m_iMagicAni = pSkill->iSelfAnimID1;
		pPlayer->Action(PSA_ATTACK, false, (CPlayerBase*)s_pPlayer);

		if(iTargetID==s_pPlayer->IDNumber()) 
			MobCasting(pSkill, iSourceID);
		return;
	}

	CPlayerBase* pTargetPlayer = m_pGameProcMain->CharacterGetByID(iTargetID, false);
		
	int spart1 = pSkill->iSelfPart1 % 1000;
	int spart2 = pSkill->iSelfPart1 / 1000;
	spart2 = abs(spart2);

	CGameProcedure::s_pFX->TriggerBundle(iSourceID, spart1, pSkill->iSelfFX1, iSourceID, spart1, -1);
	if(spart2!=0) CGameProcedure::s_pFX->TriggerBundle(iSourceID, spart2, pSkill->iSelfFX1, iSourceID, spart2, -2);

	pPlayer->m_iIDTarget = iTargetID;			
	pPlayer->m_iSkillStep = 1;
	pPlayer->ActionMove(PSM_STOP);
	pPlayer->m_iMagicAni = pSkill->iSelfAnimID1;
	if(pSkill->dw1stTableType==2 || pSkill->dw2ndTableType==2)
	{
		int LeftItem = pPlayer->ItemClass_LeftHand();
		int RightItem = pPlayer->ItemClass_RightHand();
		if(RightItem == ITEM_CLASS_BOW_CROSS || LeftItem==ITEM_CLASS_BOW_CROSS)
		{
			pPlayer->m_iMagicAni = ANI_SHOOT_QUARREL_A;
		}
	}
	pPlayer->m_fCastFreezeTime = 10.0f;
	pPlayer->Action(PSA_SPELLMAGIC, false, pTargetPlayer);

	CLogWriter::Write("send casting : %.4f", CN3Base::TimeGet());
	printf("recv casting : %.4f\n", CN3Base::TimeGet());

	if(pSkill->iTarget == SKILLMAGIC_TARGET_ENEMY_ONLY) m_pGameProcMain->PlayBGM_Battle();
}

void CMagicSkillMng::MsgRecv_Flying(Packet& pkt)
{
	uint32_t dwMagicID = pkt.read<uint32_t>();
	int	iSourceID = pkt.read<int16_t>();
	int	iTargetID = pkt.read<int16_t>();

	int16_t Data[6];
	for(int i=0;i<6;i++)
	{
		Data[i] = pkt.read<int16_t>();
	}

	//if(iSourceID<0) return;
	if(iSourceID<0 || iSourceID==s_pPlayer->IDNumber()) return;

	CPlayerBase* pPlayer = m_pGameProcMain->CharacterGetByID(iSourceID, true);
	if(!pPlayer) return;

	_TB_TABLE_UPC_SKILL* pSkill = file_Tbl_Skill.Find(dwMagicID);
	if(!pSkill) return;

	//TRACE("recv flying : %.4f\n", CN3Base::TimeGet());

	if(pPlayer && pPlayer->State()==PSA_SPELLMAGIC)
	{
		pPlayer->m_iMagicAni = pSkill->iSelfAnimID2;
		if(pSkill->dw1stTableType==2 || pSkill->dw2ndTableType==2)
		{
			int LeftItem = pPlayer->ItemClass_LeftHand();
			int RightItem = pPlayer->ItemClass_RightHand();
			if(RightItem == ITEM_CLASS_BOW_CROSS || LeftItem==ITEM_CLASS_BOW_CROSS)
			{
				pPlayer->m_iMagicAni = ANI_SHOOT_QUARREL_B;
			}
		}
		pPlayer->m_fCastFreezeTime = 0.0f;
		pPlayer->Action(PSA_SPELLMAGIC, false);
		pPlayer->m_iSkillStep = 0;
	}

	CGameProcedure::s_pFX->Stop(iSourceID, iSourceID, pSkill->iSelfFX1, -1, true);
	CGameProcedure::s_pFX->Stop(iSourceID, iSourceID, pSkill->iSelfFX1, -2, true);

	if(pSkill->dw1stTableType==2 || pSkill->dw2ndTableType==2)//È­»ì½î±â..
	{
		FlyingType2(pSkill, iSourceID, iTargetID, Data);
		return;
	}

	CPlayerBase* pTarget = m_pGameProcMain->CharacterGetByID(iTargetID, false);
	int spart1 = pSkill->iSelfPart1 % 1000;
	if(!pTarget)
	{
		if(pPlayer)
		{
			__Vector3 vTargetPos = pPlayer->Position() + pPlayer->Direction();
			CGameProcedure::s_pFX->TriggerBundle(iSourceID, spart1, pSkill->iFlyingFX, vTargetPos, Data[3], FX_BUNDLE_MOVE_DIR_FIXEDTARGET);
		}
	}
	else
	{
		CGameProcedure::s_pFX->TriggerBundle(iSourceID, spart1, pSkill->iFlyingFX, iTargetID,0/*pSkill->iTargetPart*/, Data[3], FX_BUNDLE_MOVE_DIR_FLEXABLETARGET);
	}
}

void CMagicSkillMng::MsgRecv_Effecting(Packet& pkt)
{
	uint32_t dwMagicID = pkt.read<uint32_t>();
	int	iSourceID = pkt.read<int16_t>();
	int	iTargetID = pkt.read<int16_t>();

	int16_t Data[6];
	for(int i=0;i<6;i++)
	{
		Data[i] = pkt.read<int16_t>();
	}

	CPlayerBase* pPlayer = m_pGameProcMain->CharacterGetByID(iSourceID, false);
	if(!pPlayer) return;

	_TB_TABLE_UPC_SKILL* pSkill = file_Tbl_Skill.Find(dwMagicID);
	if(!pSkill) return;

	if(pPlayer && iSourceID!=s_pPlayer->IDNumber() && pPlayer->State()==PSA_SPELLMAGIC)
	{
		pPlayer->m_iMagicAni = pSkill->iSelfAnimID2;	
		pPlayer->m_fCastFreezeTime = 0.0f;
		pPlayer->Action(PSA_SPELLMAGIC, false);
		pPlayer->m_iSkillStep = 0;
	}

	CGameProcedure::s_pFX->Stop(iSourceID, iSourceID, pSkill->iSelfFX1, -1, true);
	CGameProcedure::s_pFX->Stop(iSourceID, iSourceID, pSkill->iSelfFX1, -2, true);

	if(pSkill->dw1stTableType==1 || pSkill->dw2ndTableType==1)
	{
		if(!EffectingType1(dwMagicID, iSourceID, iTargetID, Data)) return;
	}

	if(pSkill->dw1stTableType==4 || pSkill->dw2ndTableType==4)
	{
		if(iTargetID==s_pPlayer->IDNumber()) EffectingType4(dwMagicID);
	}

	if(pSkill->dw1stTableType==3 || pSkill->dw2ndTableType==3)
	{
		if(iTargetID==s_pPlayer->IDNumber()) EffectingType3(dwMagicID);
	}

	if(pSkill->iFlyingFX!=0 && 
		(pSkill->iTarget < SKILLMAGIC_TARGET_AREA_ENEMY || pSkill->iTarget > SKILLMAGIC_TARGET_AREA) ) 
		return;	
	
	if(iTargetID==-1)
	{
		__Vector3 vTargetPos(Data[0],Data[1],Data[2]);
		CGameProcedure::s_pFX->TriggerBundle(iSourceID, 0, pSkill->iTargetFX, vTargetPos);
	}
	else
		CGameProcedure::s_pFX->TriggerBundle(iSourceID, 0, pSkill->iTargetFX, iTargetID, pSkill->iTargetPart);
}

void CMagicSkillMng::MsgRecv_Fail(Packet& pkt)
{
	uint32_t dwMagicID = pkt.read<uint32_t>();
	int	iSourceID = pkt.read<int16_t>();
	int	iTargetID = pkt.read<int16_t>();

	int16_t Data[6];
	for(int i=0;i<6;i++)
	{
		Data[i] = pkt.read<int16_t>();
	}
	CPlayerBase* pPlayer = m_pGameProcMain->CharacterGetByID(iSourceID, false);
	if(!pPlayer) return;

	_TB_TABLE_UPC_SKILL* pSkill = file_Tbl_Skill.Find(dwMagicID);
	if(!pSkill) return;

	CLogWriter::Write("[SKILL] fail packet skill=%u %s code=%d source=%d target=%d", dwMagicID, pSkill->szName.c_str(), Data[3], iSourceID, iTargetID);

	if(pPlayer && iSourceID != s_pPlayer->IDNumber() && pPlayer->State()==PSA_SPELLMAGIC) 
	{
		pPlayer->m_iMagicAni = pSkill->iSelfAnimID2;
		pPlayer->m_fCastFreezeTime = 0.0f;
		pPlayer->Action(PSA_SPELLMAGIC, false);
		pPlayer->m_iSkillStep = 0;

		CGameProcedure::s_pFX->Stop(iSourceID, iSourceID, pSkill->iSelfFX1, -1, true);
		CGameProcedure::s_pFX->Stop(iSourceID, iSourceID, pSkill->iSelfFX1, -2, true);
	}

	if(Data[3]==SKILLMAGIC_FAIL_ATTACKZERO)
	{
		CGameProcedure::s_pFX->Stop(iSourceID, iSourceID, pSkill->iSelfFX1, -1, true);
		CGameProcedure::s_pFX->Stop(iSourceID, iSourceID, pSkill->iSelfFX1, -2, true);
		
		if(pPlayer) pPlayer->m_iSkillStep = 0;

		if(iSourceID == s_pPlayer->IDNumber())
		{
			s_pPlayer->m_dwMagicID = 0xffffffff;
			m_pGameProcMain->CommandSitDown(false, false); 

			std::string szFmt;
			::_LoadStringFromResource(IDS_MSG_FMT_TARGET_ATTACK_FAILED, szFmt);

			char szBuff[256] = "";
			sprintf(szBuff, szFmt.c_str(), pSkill->szName.c_str());
			m_pGameProcMain->MsgOutput(szBuff, 0xffff3b3b);			
		}
		return;
	}

	if(Data[3]==SKILLMAGIC_FAIL_NOEFFECT)
	{
		CGameProcedure::s_pFX->Stop(iSourceID, iSourceID, pSkill->iSelfFX1, -1, true);
		CGameProcedure::s_pFX->Stop(iSourceID, iSourceID, pSkill->iSelfFX1, -2, true);
		
		if(pPlayer)
		{
			pPlayer->m_iSkillStep = 0;
			pPlayer->Action(PSA_BASIC, true);
		}

		if(iSourceID == s_pPlayer->IDNumber())
		{
			s_pPlayer->m_dwMagicID = 0xffffffff;
			m_pGameProcMain->CommandSitDown(false, false); 

			std::string szFmt;
			::_LoadStringFromResource(IDS_SKILL_FAIL_EFFECTING, szFmt);
			char szBuff[256] = "";
			sprintf(szBuff, szFmt.c_str(), pSkill->szName.c_str());
			m_pGameProcMain->MsgOutput(szBuff, 0xffff3b3b);			
		}
		return;
	}	

	if(Data[3]==SKILLMAGIC_FAIL_CASTING)
	{
		CGameProcedure::s_pFX->Stop(iSourceID, iSourceID, pSkill->iSelfFX1, -1, true);
		CGameProcedure::s_pFX->Stop(iSourceID, iSourceID, pSkill->iSelfFX1, -2, true);
		
		if(pPlayer)
		{
			pPlayer->m_iSkillStep = 0;
			pPlayer->Action(PSA_BASIC, true);
		}

		if(iSourceID == s_pPlayer->IDNumber())
		{
			s_pPlayer->m_dwMagicID = 0xffffffff;
			m_pGameProcMain->CommandSitDown(false, false);
	
			std::string buff = "IDS_SKILL_FAIL_CASTING";
			//::_LoadStringFromResource(IDS_SKILL_FAIL_CASTING, buff);
			m_pGameProcMain->MsgOutput(buff, 0xffff3b3b);
		}
		return;
	}

	if(Data[3]==SKILLMAGIC_FAIL_KILLFLYING)
	{
		if(iSourceID == s_pPlayer->IDNumber() ||
			((iTargetID==s_pPlayer->IDNumber() && s_pOPMgr->NPCGetByID(iSourceID, false)!=NULL)))
		{
			RemoveIdx(Data[4]);
		}
		else CGameProcedure::s_pFX->Stop(iSourceID, iTargetID, pSkill->iFlyingFX, Data[4]);

		if(iTargetID==s_pPlayer->IDNumber())
		{
			if(pSkill->dw1stTableType==2 || pSkill->dw2ndTableType==2)
			{
				StopCastingByRatio();
			}
			else if(pSkill->dw1stTableType==3 || pSkill->dw2ndTableType==3)
			{
				__TABLE_UPC_SKILL_TYPE_3* pType3 = m_pTbl_Type_3->Find(dwMagicID);

				if(pType3 != NULL && pType3->iAttribute==3)
				{
					StopCastingByRatio();
					StunMySelf(pType3);
				}
			}
		}

		CPlayerBase* pTarget = m_pGameProcMain->CharacterGetByID(iTargetID, false);
		if(pTarget)
		{
			CGameProcedure::s_pFX->TriggerBundle(iSourceID, pSkill->iTargetPart, pSkill->iTargetFX, iTargetID, pSkill->iTargetPart);		
		}
		else
		{
			__Vector3 TargetPos(Data[0], Data[1], Data[2]);
			CGameProcedure::s_pFX->TriggerBundle(iSourceID, 0, pSkill->iTargetFX, TargetPos);
		}		
		return;
	}

	if(Data[3]==SKILLMAGIC_FAIL_ENDCOMBO)
	{
		if(pPlayer) pPlayer->m_iSkillStep = 0;
		return;
	}
	//CGameProcedure::s_pFX->Stop(iSourceID, iTargetID, pSkill->iSelfFX, 0);
}

void CMagicSkillMng::MsgRecv_BuffType(Packet& pkt)
{
	int iBuffType = pkt.read<uint8_t>();
	__InfoPlayerBase* pInfoBase = &(s_pPlayer->m_InfoBase);
	__InfoPlayerMySelf* pInfoExt = &(s_pPlayer->m_InfoExt);

	std::multimap<int, uint32_t>::iterator it = m_ListBuffTypeID.find(iBuffType);
	if(it!= m_ListBuffTypeID.end())
	{
		_TB_TABLE_UPC_SKILL* pSkill = file_Tbl_Skill.Find(it->second);
		m_pGameProcMain->m_pUIStateBarAndMiniMap->DelMagic(pSkill);
		m_ListBuffTypeID.erase(it);
	}

	switch(iBuffType)
	{
	case BUFFTYPE_MAXHP:
		if(pInfoBase->iHP < pInfoBase->iHPMax)
		{
			pInfoBase->iHPMax -= m_iMaxHP;
			m_pGameProcMain->m_pUIVar->m_pPageState->UpdateHP(pInfoBase->iHP, pInfoBase->iHPMax);
		}
		m_iMaxHP = 0;
		break;
	case BUFFTYPE_AC:
		pInfoExt->iGuard_Delta -= m_iAC;
		m_pGameProcMain->m_pUIVar->m_pPageState->UpdateGuardPoint(pInfoExt->iGuard, pInfoExt->iGuard_Delta);
		m_iAC = 0;
		break;
	case BUFFTYPE_ATTACK:
		if(m_iAttack) pInfoExt->iAttack_Delta -= m_iAttack;
		m_pGameProcMain->m_pUIVar->m_pPageState->UpdateAttackPoint(pInfoExt->iAttack, pInfoExt->iAttack_Delta);
		m_iAttack = 0;
		break;
	case BUFFTYPE_ATTACKSPEED:
		s_pPlayer->m_fAttackDelta /= m_fAttackSpeed; 
		m_fAttackSpeed = 1.0f;
		break;
	case BUFFTYPE_SPEED:
		s_pPlayer->m_fMoveDelta /= m_fSpeed;
		m_fSpeed = 1.0f;
		break;
	case BUFFTYPE_ABILITY:
		pInfoExt->iStrength_Delta -= m_iStr;
		pInfoExt->iStamina_Delta -= m_iSta;
		pInfoExt->iDexterity_Delta -= m_iDex;
		pInfoExt->iIntelligence_Delta -= m_iInt;
		pInfoExt->iMagicAttak_Delta -= m_iMAP;

		m_pGameProcMain->m_pUIVar->m_pPageState->UpdateStrength(pInfoExt->iStrength, pInfoExt->iStrength_Delta);
		m_pGameProcMain->m_pUIVar->m_pPageState->UpdateStamina(pInfoExt->iStamina, pInfoExt->iStamina_Delta);
		m_pGameProcMain->m_pUIVar->m_pPageState->UpdateDexterity(pInfoExt->iDexterity, pInfoExt->iDexterity_Delta);
		m_pGameProcMain->m_pUIVar->m_pPageState->UpdateIntelligence(pInfoExt->iIntelligence, pInfoExt->iIntelligence_Delta);
		m_pGameProcMain->m_pUIVar->m_pPageState->UpdateMagicAttak(pInfoExt->iMagicAttak, pInfoExt->iMagicAttak_Delta);

		m_iStr = 0;
		m_iSta = 0;
		m_iDex = 0;
		m_iInt = 0;
		m_iMAP = 0;
		break;
	case BUFFTYPE_RESIST:
		pInfoExt->iRegistFire_Delta -= m_iFireR;
		pInfoExt->iRegistCold_Delta -= m_iColdR;
		pInfoExt->iRegistLight_Delta -= m_iLightningR;
		pInfoExt->iRegistMagic_Delta -= m_iMagicR;
		pInfoExt->iRegistCurse_Delta -= m_iDeseaseR;
		pInfoExt->iRegistPoison_Delta -= m_iPoisonR;

		m_pGameProcMain->m_pUIVar->m_pPageState->UpdateRegistFire(pInfoExt->iRegistFire, pInfoExt->iRegistFire_Delta);
		m_pGameProcMain->m_pUIVar->m_pPageState->UpdateRegistCold(pInfoExt->iRegistCold, pInfoExt->iRegistCold_Delta);
		m_pGameProcMain->m_pUIVar->m_pPageState->UpdateRegistLight(pInfoExt->iRegistLight, pInfoExt->iRegistLight_Delta);
		m_pGameProcMain->m_pUIVar->m_pPageState->UpdateRegistMagic(pInfoExt->iRegistMagic, pInfoExt->iRegistMagic_Delta);
		m_pGameProcMain->m_pUIVar->m_pPageState->UpdateRegistCurse(pInfoExt->iRegistCurse, pInfoExt->iRegistCurse_Delta);
		m_pGameProcMain->m_pUIVar->m_pPageState->UpdateRegistPoison(pInfoExt->iRegistPoison, pInfoExt->iRegistPoison_Delta);

		m_iFireR = 0;
		m_iColdR = 0;
		m_iLightningR = 0;
		m_iMagicR = 0;
		m_iDeseaseR = 0;
		m_iPoisonR = 0;
		break;
	}
}

void CMagicSkillMng::FlyingType2(_TB_TABLE_UPC_SKILL* pSkill, int iSourceID, int iTargetID, int16_t* pData)
{
	CPlayerBase* pPlayer = m_pGameProcMain->CharacterGetByID(iSourceID, true);
	if(!pPlayer) return;
	__TABLE_UPC_SKILL_TYPE_2* pType2 = m_pTbl_Type_2->Find(pSkill->SkllNum);
	if(!pType2) return;

	int LeftItem = pPlayer->ItemClass_LeftHand()/10;
	int RightItem = pPlayer->ItemClass_RightHand()/10;

	if(LeftItem == (ITEM_CLASS_BOW/10))
	{
		CN3Base::s_SndMgr.PlayOnceAndRelease(ID_SOUND_SKILL_THROW_ARROW, &(pPlayer->Position()));
	}
	else if(RightItem == (ITEM_CLASS_JAVELIN/10))
	{
	}
	
	int spart1 = pSkill->iSelfPart1 % 1000;

	__Vector3 vTargetPos(0,0,0);

	CPlayerBase* pTarget = m_pGameProcMain->CharacterGetByID(iTargetID, false);
	if(!pTarget)
	{
		vTargetPos = pPlayer->Position() + pPlayer->Direction();
		CGameProcedure::s_pFX->TriggerBundle(iSourceID, spart1, pSkill->iFlyingFX, vTargetPos+pPlayer->Position(), pData[3], pType2->iSuccessType);
		
		int NumArrow = (pType2->iNumArrow - 1) >>1;
		int idx = pData[3];
		
		__Vector3 vTargetPos2 = vTargetPos - pPlayer->Position();
		__Vector3 vTargetPos3;
		__Matrix44 mtx;
		for(int i=1;i<=NumArrow;i++)
		{
			float fAng = (__PI * (float)i) / 12.0f;
				
			mtx.Identity();
			mtx.RotationY(-fAng);
			vTargetPos3 = vTargetPos2*mtx;
			CGameProcedure::s_pFX->TriggerBundle(iSourceID, spart1, pSkill->iFlyingFX, vTargetPos3+pPlayer->Position(), idx++, pType2->iSuccessType);

			mtx.Identity();
			mtx.RotationY(fAng);
			vTargetPos3 = vTargetPos2*mtx;
			CGameProcedure::s_pFX->TriggerBundle(iSourceID, spart1, pSkill->iFlyingFX, vTargetPos3+pPlayer->Position(), idx++, pType2->iSuccessType);
		}
	}
	else
	{
		vTargetPos = pTarget->Center();

		if(pType2->iSuccessType == FX_BUNDLE_MOVE_DIR_FIXEDTARGET)
		{
			CGameProcedure::s_pFX->TriggerBundle(iSourceID, spart1, pSkill->iFlyingFX, vTargetPos, pData[3], FX_BUNDLE_MOVE_DIR_FIXEDTARGET);
					
			int NumArrow = (pType2->iNumArrow - 1) >>1;

			int idx = pData[3];

			__Vector3 vTargetPos2 = vTargetPos - pPlayer->Position();
			__Vector3 vTargetPos3;
			__Matrix44 mtx;
			for(int i=1;i<=NumArrow;i++)
			{
				float fAng = (__PI * (float)i) / 12.0f;
					
				mtx.Identity();
				mtx.RotationY(-fAng);
				vTargetPos3 = vTargetPos2*mtx;
				CGameProcedure::s_pFX->TriggerBundle(iSourceID, spart1, pSkill->iFlyingFX, vTargetPos3+pPlayer->Position(), idx++, FX_BUNDLE_MOVE_DIR_FIXEDTARGET);
				
				mtx.Identity();
				mtx.RotationY(fAng);
				vTargetPos3 = vTargetPos2*mtx;
				CGameProcedure::s_pFX->TriggerBundle(iSourceID, spart1, pSkill->iFlyingFX, vTargetPos3+pPlayer->Position(), idx++, FX_BUNDLE_MOVE_DIR_FIXEDTARGET);
			}
		}

		else 
		{
			CGameProcedure::s_pFX->TriggerBundle(iSourceID, spart1, pSkill->iFlyingFX, iTargetID, pSkill->iTargetPart, pData[3], pType2->iSuccessType);
					
			int NumArrow = (pType2->iNumArrow - 1) >>1;

			int idx = pData[3];

			__Vector3 vTargetPos2 = vTargetPos - pPlayer->Position();
			__Vector3 vTargetPos3;
			__Matrix44 mtx;
			for(int i=1;i<=NumArrow;i++)
			{
				float fAng = (__PI * (float)i) / 12.0f;
					
				mtx.Identity();
				mtx.RotationY(-fAng);
				vTargetPos3 = vTargetPos2*mtx;
				CGameProcedure::s_pFX->TriggerBundle(iSourceID, spart1, pSkill->iFlyingFX, vTargetPos3+pPlayer->Position(), idx++, pType2->iSuccessType);


				mtx.Identity();
				mtx.RotationY(fAng);
				vTargetPos3 = vTargetPos2*mtx;
				CGameProcedure::s_pFX->TriggerBundle(iSourceID, spart1, pSkill->iFlyingFX, vTargetPos3+pPlayer->Position(), idx++, pType2->iSuccessType);
			}
		}
	}

	//__TABLE_UPC_SKILL_TYPE_2* pType2 = m_pTbl_Type_2->Find(pSkill->dwID);
	//if(pType2)	CGameProcedure::s_pFX->Trigger(iSourceID, spart1, pSkill->iFlyingFX, iTargetID, 	pSkill->iTargetPart, pData[3], pType2->iSuccessType);
}

bool CMagicSkillMng::EffectingType1(uint32_t dwMagicID, int iSourceID, int iTargetID, int16_t* pData)
{
	CPlayerBase* pTarget = m_pGameProcMain->CharacterGetByID(iTargetID, false);
	if(pTarget)
	{
		if(iSourceID != s_pPlayer->IDNumber())
		{
			__TABLE_UPC_SKILL_TYPE_1* pType1 = m_pTbl_Type_1->Find(dwMagicID);
			if(pType1)
			{
				CPlayerBase* pPlayer = m_pGameProcMain->CharacterGetByID(iSourceID, true);
				__ASSERT(pPlayer, "NULL Player Pointer!!");
				if(pPlayer)
				{
//					__TABLE_UPC_SKILL* pSkill = file_Tbl_Skill.Find(dwMagicID);
//					D3DCOLOR crTrace = TraceColorGet(pSkill); // ½ºÅ³ÀÇ Á¾·ù¿¡ µû¶ó °Ë±âÀÇ »öÀ» Á¤ÇÑ´Ù..
//					pPlayer->PlugTraceColorRemake(crTrace); // °Ë±â »ö Àû¿ë..

					pPlayer->RotateTo(pTarget);
					pPlayer->m_iSkillStep = 1;

					// A combo count of 0 leaves other players with no animation at all;
					// the local paths already clamp this to 1..3.
					int iCombo = pType1->iNumCombo;
					if(iCombo < 1) iCombo = 1;
					if(iCombo > 3) iCombo = 3;
					for(int i=0;i<iCombo;i++)
					{
						bool bImmediately = ((0 == i) ? true : false);
						pPlayer->AnimationAdd((const e_Ani)pType1->iAct[i], bImmediately);
					}
				}
			}
		}
	}
	return true;
}
/*
bool CMagicSkillMng::EffectingType1(uint32_t dwMagicID, int iSourceID, int iTargetID, int16_t* pData)
{
	CPlayerBase* pTarget = m_pGameProcMain->CharacterGetByID(iTargetID, false);
	if(pTarget)
	{
		if(iSourceID == s_pPlayer->IDNumber()) // ³»°¡ ½ºÅ³À» ¾µ¶§..
		{
			__TABLE_UPC_SKILL_TYPE_1* pType1 = m_pTbl_Type_1->Find(dwMagicID);

			if(pType1 && pData[0] <= pType1->iNumCombo)
			{
				m_iTarget = iTargetID;
				m_iComboSkillID = dwMagicID;

				if(m_iActionState[pData[0]-1] != -1)
				{
					if(pData[0]!=pType1->iNumCombo)	
					{
						uint8_t byBuff[32];
						int iOffset=0;
						CAPISocket::MP_AddByte(byBuff, iOffset, (uint8_t)WIZ_MAGIC_PROCESS);
						CAPISocket::MP_AddByte(byBuff, iOffset, (uint8_t)N3_SP_MAGIC_EFFECTING);
						CAPISocket::MP_AddDword(byBuff, iOffset, (int)m_iComboSkillID);
						CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)iSourceID);
						CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)m_iTarget);

						CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)pData[0]);
						CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)pData[1]);
						CAPISocket::MP_AddShort(byBuff, iOffset, 0);
						
						CAPISocket::MP_AddShort(byBuff, iOffset, 0);
						CAPISocket::MP_AddShort(byBuff, iOffset, 0);
						CAPISocket::MP_AddShort(byBuff, iOffset, 0);
						
						CGameProcedure::s_pSocket->Send(byBuff, iOffset); // º¸³½´Ù..
						//m_iActionState[pData[0]-1] = -1;
					}					
				}
				m_iResult[pData[0]-1] = pData[1];
			}// end of if(pType1 && pData[0] <= pType1->iNumCombo)
		}
		else if(pData[0]==1) // ´Ù¸¥ À¯Àú°¡ ½ºÅ³À» ¾µ¶§
		{
			__TABLE_UPC_SKILL_TYPE_1* pType1 = m_pTbl_Type_1->Find(dwMagicID);
			if(pType1)
			{
				CPlayerBase* pPlayer = m_pGameProcMain->CharacterGetByID(iSourceID, true);
				__ASSERT(pPlayer, "NULL Player Pointer!!");
				if(pPlayer)
				{
					// °Ë±â »öÀ» ¹Ù²Ù¾î ÁØ´Ù..
//					__TABLE_UPC_SKILL* pSkill = file_Tbl_Skill.Find(dwMagicID);
//					D3DCOLOR crTrace = TraceColorGet(pSkill); // ½ºÅ³ÀÇ Á¾·ù¿¡ µû¶ó °Ë±âÀÇ »öÀ» Á¤ÇÑ´Ù..
//					pPlayer->PlugTraceColorRemake(crTrace); // °Ë±â »ö Àû¿ë..

					pPlayer->RotateTo(pTarget);
					pPlayer->m_iSkillStep = 1;

					for(int i=0;i<pType1->iNumCombo;i++)
					{
						bool bImmediately = ((0 == i) ? true : false); // Ã³À½°Ç ¹Ù·Î ³Ö´Â´Ù..
						pPlayer->AnimationAdd((const e_Ani)pType1->iAct[i], bImmediately);
					}
				}
			}
		}
	}
	if(pData[0]==1) return true;
	return false;	
}
*/

void CMagicSkillMng::EffectingType3(uint32_t dwMagicID)
{
	__TABLE_UPC_SKILL_TYPE_3* pType3 = m_pTbl_Type_3->Find(dwMagicID);
	__ASSERT(pType3, "NULL type3 Pointer!!");
	if(!pType3) return;

	StunMySelf(pType3);

	int key = 0;
	if(pType3->iStartDamage>0 || (pType3->iStartDamage==0 && pType3->iDuraDamage>0) ) key = DDTYPE_TYPE3_DUR_OUR;
	else key = DDTYPE_TYPE3_DUR_ENEMY;

	if(key==DDTYPE_TYPE3_DUR_ENEMY && pType3->iAttribute==3) StopCastingByRatio();

	if(pType3->iDurationTime==0) return;
		
	_TB_TABLE_UPC_SKILL* pSkill = file_Tbl_Skill.Find(dwMagicID);
	m_pGameProcMain->m_pUIStateBarAndMiniMap->AddMagic(pSkill, (float)pType3->iDurationTime);
	m_ListBuffTypeID.insert(stlmultimapVAL_INT_DWORD(key, dwMagicID));
}

void CMagicSkillMng::EffectingType4(uint32_t dwMagicID)
{
	__TABLE_UPC_SKILL_TYPE_4* pType4 = m_pTbl_Type_4->Find(dwMagicID);
	__ASSERT(pType4, "NULL type4 Pointer!!");
	if(!pType4) return;

	__InfoPlayerBase* pInfoBase = &(s_pPlayer->m_InfoBase);
	__InfoPlayerMySelf* pInfoExt = &(s_pPlayer->m_InfoExt);

	std::multimap<int, uint32_t>::iterator it = m_ListBuffTypeID.find(pType4->iBuffType);
	if(it!= m_ListBuffTypeID.end())
	{
		_TB_TABLE_UPC_SKILL* pSkill = file_Tbl_Skill.Find(it->second);
		m_pGameProcMain->m_pUIStateBarAndMiniMap->DelMagic(pSkill);
		m_ListBuffTypeID.erase(it);
	}

	_TB_TABLE_UPC_SKILL* pSkill = file_Tbl_Skill.Find(dwMagicID);
	m_pGameProcMain->m_pUIStateBarAndMiniMap->AddMagic(pSkill, (float)pType4->iDuration);
	m_ListBuffTypeID.insert(stlmultimapVAL_INT_DWORD(pType4->iBuffType,dwMagicID));

	if(pType4)
	{
		switch(pType4->iBuffType)
		{
		case BUFFTYPE_MAXHP:
			pInfoBase->iHPMax -= m_iMaxHP;
									
			m_iMaxHP = pType4->iMaxHP;
			pInfoBase->iHPMax += m_iMaxHP;
			m_pGameProcMain->m_pUIVar->m_pPageState->UpdateHP(pInfoBase->iHP,pInfoBase->iHPMax);
			break;
		case BUFFTYPE_AC:
			pInfoExt->iGuard_Delta -= m_iAC;

			m_iAC = pType4->iAC;
			pInfoExt->iGuard_Delta += m_iAC;
			m_pGameProcMain->m_pUIVar->m_pPageState->UpdateGuardPoint(pInfoExt->iGuard, pInfoExt->iGuard_Delta);
			break;
		case BUFFTYPE_ATTACK:
			pInfoExt->iAttack_Delta -= m_iAttack;

			m_iAttack = (pInfoExt->iAttack * pType4->iAttack / 100) - pInfoExt->iAttack;
			pInfoExt->iAttack_Delta += m_iAttack;
			m_pGameProcMain->m_pUIVar->m_pPageState->UpdateAttackPoint(pInfoExt->iAttack, pInfoExt->iAttack_Delta);
			break;
		case BUFFTYPE_ATTACKSPEED:
			s_pPlayer->m_fAttackDelta /= m_fAttackSpeed; 

			m_fAttackSpeed = (float)pType4->iAttackSpeed / 100.0f;
			s_pPlayer->m_fAttackDelta *= m_fAttackSpeed; 
			break;
		case BUFFTYPE_SPEED:
			s_pPlayer->m_fMoveDelta /= m_fSpeed;

			m_fSpeed = (float)pType4->iMoveSpeed / 100.0f;
			s_pPlayer->m_fMoveDelta *= m_fSpeed; 
			break;
		case BUFFTYPE_ABILITY:
			pInfoExt->iStrength_Delta -= m_iStr;
			pInfoExt->iStamina_Delta -= m_iSta;
			pInfoExt->iDexterity_Delta -= m_iDex;
			pInfoExt->iIntelligence_Delta -= m_iInt;
			pInfoExt->iMagicAttak_Delta -= m_iMAP;

			m_iStr = pType4->iStr;
			m_iSta = pType4->iSta;
			m_iDex = pType4->iDex;
			m_iInt = pType4->iInt;
			m_iMAP = pType4->iMAP;
			pInfoExt->iStrength_Delta += m_iStr;
			pInfoExt->iStamina_Delta += m_iSta;
			pInfoExt->iDexterity_Delta += m_iDex;
			pInfoExt->iIntelligence_Delta += m_iInt;
			pInfoExt->iMagicAttak_Delta += m_iMAP;

			m_pGameProcMain->m_pUIVar->m_pPageState->UpdateStrength(pInfoExt->iStrength, pInfoExt->iStrength_Delta);
			m_pGameProcMain->m_pUIVar->m_pPageState->UpdateStamina(pInfoExt->iStamina, pInfoExt->iStamina_Delta);
			m_pGameProcMain->m_pUIVar->m_pPageState->UpdateDexterity(pInfoExt->iDexterity, pInfoExt->iDexterity_Delta);
			m_pGameProcMain->m_pUIVar->m_pPageState->UpdateIntelligence(pInfoExt->iIntelligence, pInfoExt->iIntelligence_Delta);
			m_pGameProcMain->m_pUIVar->m_pPageState->UpdateMagicAttak(pInfoExt->iMagicAttak, pInfoExt->iMagicAttak_Delta);
			break;
		case BUFFTYPE_RESIST:
			pInfoExt->iRegistFire_Delta -= m_iFireR;
			pInfoExt->iRegistCold_Delta -= m_iColdR;
			pInfoExt->iRegistLight_Delta -= m_iLightningR;
			pInfoExt->iRegistMagic_Delta -= m_iMagicR;
			pInfoExt->iRegistCurse_Delta -= m_iDeseaseR;
			pInfoExt->iRegistPoison_Delta -= m_iPoisonR;

			m_iFireR = pType4->iFireResist;
			m_iColdR = pType4->iColdResist;
			m_iLightningR = pType4->iLightningResist;
			m_iMagicR = pType4->iMagicResist;
			m_iDeseaseR = pType4->iDeseaseResist;
			m_iPoisonR = pType4->iPoisonResist;

			pInfoExt->iRegistFire_Delta += m_iFireR;
			pInfoExt->iRegistCold_Delta += m_iColdR;
			pInfoExt->iRegistLight_Delta += m_iLightningR;
			pInfoExt->iRegistMagic_Delta += m_iMagicR;
			pInfoExt->iRegistCurse_Delta += m_iDeseaseR;
			pInfoExt->iRegistPoison_Delta += m_iPoisonR;

			m_pGameProcMain->m_pUIVar->m_pPageState->UpdateRegistFire(pInfoExt->iRegistFire, pInfoExt->iRegistFire_Delta);
			m_pGameProcMain->m_pUIVar->m_pPageState->UpdateRegistCold(pInfoExt->iRegistCold, pInfoExt->iRegistCold_Delta);
			m_pGameProcMain->m_pUIVar->m_pPageState->UpdateRegistLight(pInfoExt->iRegistLight, pInfoExt->iRegistLight_Delta);
			m_pGameProcMain->m_pUIVar->m_pPageState->UpdateRegistMagic(pInfoExt->iRegistMagic, pInfoExt->iRegistMagic_Delta);
			m_pGameProcMain->m_pUIVar->m_pPageState->UpdateRegistCurse(pInfoExt->iRegistCurse, pInfoExt->iRegistCurse_Delta);
			m_pGameProcMain->m_pUIVar->m_pPageState->UpdateRegistPoison(pInfoExt->iRegistPoison, pInfoExt->iRegistPoison_Delta);
			break;
		}
	}
}


int CMagicSkillMng::AddIdx(uint32_t MagicID, int iNum)
{
	int idx = 0;
	std::map<int, uint32_t>::iterator it;
	
	if(iNum>1)
	{
		if(m_MySelf.size()!=0)
		{
			it = m_MySelf.end();
			it--;
			idx = it->first + 1;
		}
		else idx = 1;						

		for(int i=0;i<iNum;i++)
		{
			m_MySelf.insert(stlmapVAL_INT_DWORD(idx+i, MagicID));
		}
		return idx;
	}

	for(it = m_MySelf.begin(); it!=m_MySelf.end(); it++)
	{
		if(it->first==idx)
		{
			idx++;
			continue;
		}
		else
		{
			m_MySelf.insert(stlmapVAL_INT_DWORD(idx, MagicID));
			break;
		}
	}
	if(it==m_MySelf.end())
	{
		m_MySelf.insert(stlmapVAL_INT_DWORD(idx, MagicID));
	}

	return idx;
}

void CMagicSkillMng::InitType4()
{
	m_iBuffType = 0;
	
	m_fAttackSpeed = 1.0f;
	m_fSpeed = 1.0f;

	m_iAC = 0;
	m_iAttack = 0;
	m_iMaxHP = 0;
	m_iStr = 0;
	m_iSta = 0;
	m_iDex = 0;
	m_iInt = 0;
	m_iMAP = 0;
	m_iFireR = 0;
	m_iColdR = 0;
	m_iLightningR = 0;
	m_iMagicR = 0;
	m_iDeseaseR = 0;
	m_iPoisonR = 0;


	std::multimap<int, uint32_t>::iterator its, ite;
	its = m_ListBuffTypeID.begin();
	ite = m_ListBuffTypeID.end();

	for(;its != ite; its++)
	{
		_TB_TABLE_UPC_SKILL* pSkill = file_Tbl_Skill.Find((*its).second);
		m_pGameProcMain->m_pUIStateBarAndMiniMap->DelMagic(pSkill);		
	}
	m_ListBuffTypeID.clear();
}

void CMagicSkillMng::RemoveIdx(int idx)
{
	m_MySelf.erase(idx);
}

uint32_t CMagicSkillMng::GetMagicID(int idx)
{
	std::map<int, uint32_t>::iterator it = m_MySelf.find(idx);
	return it->second;
}

D3DCOLOR CMagicSkillMng::TraceColorGet(_TB_TABLE_UPC_SKILL* pSkill) // ½ºÅ³ÀÇ Á¾·ù¿¡ µû¶ó °Ë±âÀÇ »öÀ» Á¤ÇÑ´Ù..
{
	if(NULL == pSkill) return 0xff404040;
	
	D3DCOLOR crTrace = 0xffff4040;
	switch(pSkill->dwNeedItem)
	{
		case 1: crTrace = 0xff808080; // ITEM_CLASS_DAGGER = 11 //(dagger)
		case 2: crTrace = 0xff909090; // ITEM_CLASS_SWORD = 21, //(onehandsword)
		//case : crTrace = ; // ITEM_CLASS_SWORD_2H = 22, // 3 :(twohandsword)
		case 3: crTrace = 0xff7070ff; // ITEM_CLASS_AXE = 31, // (onehandaxe)
		//case : crTrace = ; // ITEM_CLASS_AXE_2H = 32, //(twohandaxe)
		case 4: crTrace = 0xffa07070; // ITEM_CLASS_MACE = 41, //(mace)
		//case : crTrace = ; // ITEM_CLASS_MACE_2H = 42, //(twohandmace)
		case 5: crTrace = 0xffff7070; // ITEM_CLASS_SPEAR = 51, //(spear)
		//case : crTrace = ; // ITEM_CLASS_POLEARM = 52, //(polearm)
		default: crTrace = 0xff4040ff;
	}
	return crTrace;
}

bool CMagicSkillMng::IsPositiveMagic(uint32_t dwMagicID)
{
	_TB_TABLE_UPC_SKILL* pSkill = CGameBase::file_Tbl_Skill.Find(dwMagicID);
	if(!pSkill) return true;

	if(pSkill->dw1stTableType==3 || pSkill->dw2ndTableType==3)
	{
		__TABLE_UPC_SKILL_TYPE_3* pType3 = m_pTbl_Type_3->Find(dwMagicID);
		if(!pType3) return true;

		int key = 0;
		if(pType3->iStartDamage>0 || (pType3->iStartDamage==0 && pType3->iDuraDamage>0) ) key = DDTYPE_TYPE3_DUR_OUR;
		else key = DDTYPE_TYPE3_DUR_ENEMY;

		key += pType3->iDDType;
		if(key==DDTYPE_TYPE3_DUR_OUR) return true;
		return false;
	}
	if(pSkill->dw1stTableType==4 || pSkill->dw2ndTableType==4)
	{
		__TABLE_UPC_SKILL_TYPE_4* pType4 = m_pTbl_Type_4->Find(dwMagicID);
		if(!pType4) return true;

		switch(pType4->iBuffType)
		{
		case BUFFTYPE_MAXHP:
			if(pType4->iMaxHP>0) 
				return true;
			break;

		case BUFFTYPE_AC:
			if(pType4->iAC>0) 
				return true;
			break;

		case BUFFTYPE_RESIZE:
			return true;
			break;

		case BUFFTYPE_ATTACK:
			if(pType4->iAttack>100) 
				return true;
			break;

		case BUFFTYPE_ATTACKSPEED:
			if(pType4->iAttackSpeed>100) 
				return true;
			break;

		case BUFFTYPE_SPEED:
			if(pType4->iMoveSpeed>100) 
				return true;
			break;

		case BUFFTYPE_ABILITY:
			if(pType4->iStr>0 || pType4->iSta>0 || pType4->iDex>0 || pType4->iInt>0 || pType4->iMAP>0) 
				return true;
			break;

		case BUFFTYPE_RESIST:
			if(pType4->iFireResist>0 || pType4->iColdResist>0 || pType4->iLightningResist>0 || pType4->iMagicResist>0 || pType4->iDeseaseResist>0 || pType4->iPoisonResist>0)
				return true;
			break;
		}		
	}
	return false;
}

void CMagicSkillMng::ClearDurationalMagic()
{
	__InfoPlayerBase* pInfoBase = &(s_pPlayer->m_InfoBase);
	__InfoPlayerMySelf* pInfoExt = &(s_pPlayer->m_InfoExt);

	if(pInfoBase->iHP < pInfoBase->iHPMax)
	{
		pInfoBase->iHPMax -= m_iMaxHP;
		m_pGameProcMain->m_pUIVar->m_pPageState->UpdateHP(pInfoBase->iHP, pInfoBase->iHPMax);
	}
	m_iMaxHP = 0;

	pInfoExt->iGuard_Delta -= m_iAC;
	m_pGameProcMain->m_pUIVar->m_pPageState->UpdateGuardPoint(pInfoExt->iGuard, pInfoExt->iGuard_Delta);
	m_iAC = 0;

	if(m_iAttack) pInfoExt->iAttack_Delta -= m_iAttack;
	m_pGameProcMain->m_pUIVar->m_pPageState->UpdateAttackPoint(pInfoExt->iAttack, pInfoExt->iAttack_Delta);
	m_iAttack = 0;
	
	s_pPlayer->m_fAttackDelta /= m_fAttackSpeed; 
	m_fAttackSpeed = 1.0f;
	
	s_pPlayer->m_fMoveDelta /= m_fSpeed;
	m_fSpeed = 1.0f;
	
	pInfoExt->iStrength_Delta -= m_iStr;
	pInfoExt->iStamina_Delta -= m_iSta;
	pInfoExt->iDexterity_Delta -= m_iDex;
	pInfoExt->iIntelligence_Delta -= m_iInt;
	pInfoExt->iMagicAttak_Delta -= m_iMAP;
	m_pGameProcMain->m_pUIVar->m_pPageState->UpdateStrength(pInfoExt->iStrength, pInfoExt->iStrength_Delta);
	m_pGameProcMain->m_pUIVar->m_pPageState->UpdateStamina(pInfoExt->iStamina, pInfoExt->iStamina_Delta);
	m_pGameProcMain->m_pUIVar->m_pPageState->UpdateDexterity(pInfoExt->iDexterity, pInfoExt->iDexterity_Delta);
	m_pGameProcMain->m_pUIVar->m_pPageState->UpdateIntelligence(pInfoExt->iIntelligence, pInfoExt->iIntelligence_Delta);
	m_pGameProcMain->m_pUIVar->m_pPageState->UpdateMagicAttak(pInfoExt->iMagicAttak, pInfoExt->iMagicAttak_Delta);
	m_iStr = 0;
	m_iSta = 0;
	m_iDex = 0;
	m_iInt = 0;
	m_iMAP = 0;	
	
	pInfoExt->iRegistFire_Delta -= m_iFireR;
	pInfoExt->iRegistCold_Delta -= m_iColdR;
	pInfoExt->iRegistLight_Delta -= m_iLightningR;
	pInfoExt->iRegistMagic_Delta -= m_iMagicR;
	pInfoExt->iRegistCurse_Delta -= m_iDeseaseR;
	pInfoExt->iRegistPoison_Delta -= m_iPoisonR;
	m_pGameProcMain->m_pUIVar->m_pPageState->UpdateRegistFire(pInfoExt->iRegistFire, pInfoExt->iRegistFire_Delta);
	m_pGameProcMain->m_pUIVar->m_pPageState->UpdateRegistCold(pInfoExt->iRegistCold, pInfoExt->iRegistCold_Delta);
	m_pGameProcMain->m_pUIVar->m_pPageState->UpdateRegistLight(pInfoExt->iRegistLight, pInfoExt->iRegistLight_Delta);
	m_pGameProcMain->m_pUIVar->m_pPageState->UpdateRegistMagic(pInfoExt->iRegistMagic, pInfoExt->iRegistMagic_Delta);
	m_pGameProcMain->m_pUIVar->m_pPageState->UpdateRegistCurse(pInfoExt->iRegistCurse, pInfoExt->iRegistCurse_Delta);
	m_pGameProcMain->m_pUIVar->m_pPageState->UpdateRegistPoison(pInfoExt->iRegistPoison, pInfoExt->iRegistPoison_Delta);
	m_iFireR = 0;
	m_iColdR = 0;
	m_iLightningR = 0;
	m_iMagicR = 0;
	m_iDeseaseR = 0;
	m_iPoisonR = 0;

	InitType4();
}

void CMagicSkillMng::StopCastingByRatio()
{
	m_pGameProcMain->CommandSitDown(false, false);
	if(IsCasting())
	{
		_TB_TABLE_UPC_SKILL* pSkill = file_Tbl_Skill.Find(s_pPlayer->m_dwMagicID);
		if(pSkill)
		{
			int SuccessValue = rand()%100;
			if(SuccessValue >= pSkill->iPercentSuccess)
			{
				FailCast(pSkill);
				//if(	s_pPlayer->Action(PSA_BASIC, false, NULL, true); // Ä³½ºÆÃ Ãë¼Ò, ±âº»µ¿ÀÛÀ¸·Î °­Á¦ ¼¼ÆÃ..
			}				
		}
	}
}

void CMagicSkillMng::StunMySelf(__TABLE_UPC_SKILL_TYPE_3* pType3)
{
	if(pType3->iAttribute!=3) return;

	int sample = rand()%101;

	__InfoPlayerMySelf* pInfoExt = &(s_pPlayer->m_InfoExt);

	float Regist = (float)(pInfoExt->iRegistLight + pInfoExt->iRegistLight_Delta);
	if(Regist>80.0f) Regist = 80.0f;

	float Prob = (30.0f+(40.0f-( 40.0f*(Regist/80.0f) )));

	if(sample < (int)Prob)
	{
		m_pGameProcMain->CommandSitDown(false, false);
		s_pPlayer->Stun(STUN_TIME);
	}
}