#include "GameProcCharacterSelect.h"
#include "resource.h"
#include "PacketDef.h"
#include "GameEng.h"
#include "LocalInput.h"
#include "APISocket.h"
#include "PlayerMySelf.h"

#include "UIManager.h"
#include "UICharacterSelect.h"
#include "UIMessageBox.h"
#include "UILoading.h"

#include "N3SndObjStream.h"
#include "N3Shape.h"
#include "N3Camera.h"
#include "N3Light.h"

#ifdef _DEBUG
#undef THIS_FILE
static char THIS_FILE[]=__FILE__;
#endif

CGameProcCharacterSelect::CGameProcCharacterSelect()
{
	m_pCamera = NULL;
	for ( int i = 0; i < 8; i++ ) m_pLights[i] = NULL;
	for ( int i = 0; i < MAX_AVAILABLE_CHARACTER; i++ )	{ m_pChrs[i] = NULL; }
	m_pActiveBg = NULL;

	m_eCurPos = POS_CENTER;
	m_eDestPos = POS_CENTER;
	m_eCurProcess = PROCESS_PRESELECT;
	m_fCurTheta = 0.0f;
	m_fFadeOut = 0.0f;
	m_bFadeOutRender = false;

	m_bReceivedCharacterSelect = false;
	m_bChrListReceived = false;
	m_pUICharacterSelect = NULL;

	m_pSnd_Rotate = NULL;
}

CGameProcCharacterSelect::~CGameProcCharacterSelect()
{
	delete m_pCamera;
	for ( int i = 0; i < 8; i++ ) delete m_pLights[i];
	for ( int i = 0; i < MAX_AVAILABLE_CHARACTER; i++ ) delete m_pChrs[i];
	delete m_pActiveBg;
	delete m_pUICharacterSelect;

	::ShowCursor(TRUE);
}

void CGameProcCharacterSelect::Release()
{
	CGameProcedure::Release();

	delete m_pCamera; m_pCamera = NULL;
	for ( int i = 0; i < 8; i++ ) { delete m_pLights[i]; m_pLights[i] = NULL; }
	for ( int i = 0; i < MAX_AVAILABLE_CHARACTER; i++ )
	{
		delete m_pChrs[i]; m_pChrs[i] = NULL;
		m_InfoChrs[i].clear();
	}

	delete m_pActiveBg; m_pActiveBg = NULL;
	delete m_pUICharacterSelect; m_pUICharacterSelect = NULL;
	CN3Base::s_SndMgr.ReleaseObj(&m_pSnd_Rotate);
	
	::ShowCursor(TRUE);
}

void CGameProcCharacterSelect::Init()
{
	m_pCamera = NULL;
	for ( int i = 0; i < 8; i++ ) m_pLights[i] = NULL;
	for ( int i = 0; i < MAX_AVAILABLE_CHARACTER; i++ )	{ m_pChrs[i] = NULL; }
	m_pActiveBg = NULL;

	m_eCurPos = POS_CENTER;
	m_eDestPos = POS_CENTER;
	m_eCurProcess = PROCESS_PRESELECT;
	m_fCurTheta = 0.0f;
	m_fFadeOut = 0.0f;
	m_bFadeOutRender = false;

	m_bReceivedCharacterSelect = false;
	m_bChrListReceived = false;
	m_pUICharacterSelect = NULL;

	m_pSnd_Rotate = NULL;

	CGameProcedure::Init();
//	CGameProcedure::s_pEng->BackupReleaseLighting();

	CN3Base::s_SndMgr.ReleaseObj(&m_pSnd_Rotate);
	m_pSnd_Rotate = CN3Base::s_SndMgr.CreateObj(ID_SOUND_CHR_SELECT_ROTATE);
	s_pUIMgr->EnableOperationSet(false);

	m_pCamera = new CN3Camera();
	for ( int i = 0; i < 8; i++ ) m_pLights[i] = new CN3Light();
	for ( int i = 0; i < MAX_AVAILABLE_CHARACTER; i++ )	m_pChrs[i] = NULL;

	m_eCurPos = POS_CENTER;
	m_eDestPos = POS_CENTER;
	m_eCurProcess = PROCESS_PRESELECT;
	m_fCurTheta = 0.0f;

	CGameProcedure::s_iChrSelectIndex = 0;

	e_Nation eNation = s_pPlayer->m_InfoBase.eNation;
	_TBL_TABLE_UI* pTbl = file_Tbl_UI.Find(eNation);

	m_pUICharacterSelect = new CUICharacterSelect();
	m_pUICharacterSelect->Init(s_pUIMgr);
	if(pTbl) m_pUICharacterSelect->LoadFromFile(pTbl->Co_CharacterSelect_us);
	m_pUICharacterSelect->SetPos(0,0);
	s_pUIMgr->SetFocusedUI((CN3UIBase*)m_pUICharacterSelect);

	switch ( eNation )
	{
		case NATION_KARUS:
			m_vEye.Set(0.0f, -0.2f, 7.4f); m_vAt.Set(0.0f, -0.4f, -0.0f); m_vUp.Set(0.0f, 1.0f,0.0f);
			break;

		case NATION_ELMORAD:
			m_vEye.Set(0.0f, -0.2f, 7.0f), m_vAt.Set(0.0f, -0.4f, -0.0f), m_vUp.Set(0.0f, 1.0f,0.0f);
			break;
	}

	m_vEyeBackup = m_vEye;

	m_pActiveBg = new CN3Shape;	
	memset(&m_lgt[0], 0, sizeof(D3DLIGHT9));	
	memset(&m_lgt[1], 0, sizeof(D3DLIGHT9));	
	memset(&m_lgt[2], 0, sizeof(D3DLIGHT9));	

	m_lgt[2].Type = m_lgt[1].Type = m_lgt[0].Type = D3DLIGHT_SPOT;
	m_lgt[2].Attenuation0 = m_lgt[1].Attenuation0 = m_lgt[0].Attenuation0 = 0.1f;
	m_lgt[2].Attenuation1 = m_lgt[1].Attenuation1 = m_lgt[0].Attenuation1 = 0.0f;
	m_lgt[2].Attenuation2 = m_lgt[1].Attenuation2 = m_lgt[0].Attenuation2 = 0.0f;
	m_lgt[2].Range = m_lgt[1].Range = m_lgt[0].Range = 6.0f;
	m_lgt[2].Diffuse.r = m_lgt[1].Diffuse.r = m_lgt[0].Diffuse.r = 255/255.0f; 
	m_lgt[2].Diffuse.g = m_lgt[1].Diffuse.g = m_lgt[0].Diffuse.g = 255/255.0f; 
	m_lgt[2].Diffuse.b = m_lgt[1].Diffuse.b = m_lgt[0].Diffuse.b = 255/255.0f;
	m_lgt[2].Falloff = m_lgt[1].Falloff = m_lgt[0].Falloff = 20.0f;


	__Vector3 vTemp; 
	switch ( s_pPlayer->m_InfoBase.eNation )
	{
		case NATION_KARUS:
			m_pActiveBg->LoadFromFile("ChrSelect\\ka_chairs.n3shape");
			//m_pActiveBg->LoadFromFile("Misc\\itembox.n3shape");

			// Light..
			m_pLights[0]->LoadFromFile("ChrSelect\\ka_light_0.n3light");	
			m_pLights[1]->LoadFromFile("ChrSelect\\ka_light_1.n3light");	
			m_pLights[2]->LoadFromFile("ChrSelect\\ka_light_2.n3light");	

			m_lgt[0].Position = m_vEye;	
			m_lgt[0].Position.y += 2.0f;	
			vTemp.Set(0.0f, 0.0f, 3.5f);	vTemp -= m_lgt[0].Position;
			m_lgt[0].Direction = vTemp;
			m_lgt[0].Phi   = 0.6f;

			m_lgt[1].Position = __Vector3(5.87f, 2.4f, 4.73f);	
			vTemp.Set(2.32f, 0.0f, 2.54f);	vTemp -= m_lgt[1].Position;
			m_lgt[1].Direction = vTemp;
			m_lgt[1].Phi   = 0.6f;

			m_lgt[2].Position = __Vector3(-5.87f, 2.4f, 4.73f);	
			vTemp.Set(-2.32f, 0.0f, 2.54f);	vTemp -= m_lgt[2].Position;
			m_lgt[2].Direction = vTemp;
			m_lgt[2].Phi   = 0.6f;
			break;

		case NATION_ELMORAD:
			m_pActiveBg->LoadFromFile("ChrSelect\\el_chairs.n3shape");

			// Light..
			m_pLights[0]->LoadFromFile("ChrSelect\\el_light_0.n3light");	
			m_pLights[1]->LoadFromFile("ChrSelect\\el_light_1.n3light");	
			m_pLights[2]->LoadFromFile("ChrSelect\\el_light_2.n3light");	

			m_lgt[0].Position = m_vEye;
			m_lgt[0].Position.y += 2.0f;
			vTemp.Set(0.0f, -0.1f, 3.0f);	vTemp -= m_lgt[0].Position;
			m_lgt[0].Direction = vTemp;
			m_lgt[0].Phi   = 0.45f;

			m_lgt[1].Position = __Vector3(5.6f, 2.4f, 4.68f);
			vTemp.Set(2.2f, -0.1f, 2.36f);	vTemp -= m_lgt[1].Position;
			m_lgt[1].Direction = vTemp;
			m_lgt[1].Phi   = 0.45f;

			m_lgt[2].Position = __Vector3(-5.6f, 2.4f, 4.68f);
			vTemp.Set(-2.4f, -0.1f, 2.23f);	vTemp -= m_lgt[2].Position;
			m_lgt[2].Direction = vTemp;
			m_lgt[2].Phi   = 0.45f;
			break;
	}

	this->MsgSend_RequestAllCharacterInfo();
}

void CGameProcCharacterSelect::Tick()
{
	CGameProcedure::Tick();

	__Vector3 vDir = CN3Base::s_CameraData.vAt - CN3Base::s_CameraData.vEye; vDir.Normalize();
	__Vector3 vEye = CN3Base::s_CameraData.vEye; 
	__Vector3 vUp(0,1,0);
	CN3SndObj::SetListenerPos(&vEye);
	CN3SndObj::SetListenerOrientation(&vDir, &vUp);

	m_pActiveBg->Tick();

	if(s_pUIMgr->m_bDoneSomething == false && s_pUIMgr->EnableOperation())
	{
		s_pUIMgr->SetFocusedUI(m_pUICharacterSelect);
		int nMFlags = s_pLocalInput->MouseGetFlag();				
		if(nMFlags & MOUSE_LBCLICK)
		{
			if (m_eCurProcess == PROCESS_ROTATEING)
				goto NowRotating;

			D3DVIEWPORT9 vp;
			CN3Base::s_lpD3DDev->GetViewport(&vp);
			
			RECT rc = { (int)(vp.Width * 0.36f), (int)(vp.Height * 0.44f), (int)(vp.Width * 0.64f), (int)(vp.Height * 0.86f) };
			POINT pt = s_pLocalInput->MouseGetPos();

			if ( ::PtInRect(&rc, pt) )
			{
				CharacterSelectOrCreate();
			}
		}
	}

NowRotating:

	for(int i = 0; i < 8; i++) s_pEng->s_lpD3DDev->LightEnable(i, FALSE);
	
	for(int i = 0; i < 2; i++)
	{
		m_pLights[i]->Tick(m_pLights[i]->m_fFrmCur);
		m_pLights[i]->Apply();
	}
	
	CheckJobState();

	if (!IsUIKeyOperated())
	{
		if ( s_pLocalInput->IsKeyPress(SDL_SCANCODE_RETURN) )									 
			ProcessOnReturn();
	}
}

void CGameProcCharacterSelect::Render()
{
	D3DCOLOR crEnv = 0x00000000;
	s_pEng->Clear(crEnv);
	s_pEng->s_lpD3DDev->BeginScene();

	__Matrix44 mtxWorld;
	mtxWorld.Identity();
	CN3Base::s_lpD3DDev->SetTransform(D3DTS_WORLD, &mtxWorld); 

	m_pCamera->EyePosSet(m_vEye);
	m_pCamera->AtPosSet(m_vAt);
	m_pCamera->UpVectorSet(0,1,0);
	m_pCamera->m_Data.fNP = 0.1f;
	m_pCamera->m_Data.fFP = 100.0f;
	m_pCamera->m_Data.fFOV = 0.96f;

	m_pCamera->Tick();
	m_pCamera->Apply();

	m_pActiveBg->Render();

	if ( m_pChrs[0] )
	{
		m_pChrs[0]->m_nLOD = 0;
		m_pChrs[0]->Render();
	}
	if ( m_pChrs[1] )
	{
		m_pChrs[1]->m_nLOD = 0;
		m_pChrs[1]->Render();
	}
	if ( m_pChrs[2] )
	{
		m_pChrs[2]->m_nLOD = 0;
		m_pChrs[2]->Render();
	}

	CUIManager::RenderStateSet();
	m_pUICharacterSelect->Render();
	CUIManager::RenderStateRestore();

	CGameProcedure::Render();

	if (m_bFadeOutRender) FadeOutRender();

	s_pEng->s_lpD3DDev->EndScene();
	s_pEng->Present(CN3Base::s_hWndBase);
}

void CGameProcCharacterSelect::AddChr(e_ChrPos eCP, __CharacterSelectInfo* pInfo)
{
	int	iPosIndex = 0;
	switch( eCP )
	{
		case POS_CENTER:
			iPosIndex = 0;
			break;

		case POS_LEFT:
			iPosIndex = 1;
			break;

		case POS_RIGHT:
			iPosIndex = 2;
			break;
	}

	if(NULL == m_pChrs[iPosIndex])
		m_pChrs[iPosIndex] = new CN3Chr();
	else
		m_pChrs[iPosIndex]->Release();

	__TABLE_PLAYER_LOOKS* pLooks = s_pTbl_UPC_Looks.Find(pInfo->eRace);	// User Player Character Skin
	// A slot that reports a race the looks table does not know cannot be built. Log
	// it and skip the slot: trapping the player on an error box here leaves the whole
	// character select screen unusable.
	if(NULL == pLooks)
	{
		CLogWriter::Write("CharacterSelect: no looks entry for race %d, skipping character '%s'",
			(int)pInfo->eRace, pInfo->szID.c_str());
		delete m_pChrs[iPosIndex]; m_pChrs[iPosIndex] = NULL;
		return;
	}

	m_pChrs[iPosIndex]->PartAlloc(PART_POS_COUNT);
	m_pChrs[iPosIndex]->PlugAlloc(PLUG_POS_COUNT);
	std::string szJointFN, szAniFN, szPlug0FN, szPlug1FN;

	switch ( pInfo->eRace )
	{
		case RACE_ELMORAD_BABARIAN:
			szJointFN	= "ChrSelect\\upc_el_ba_wa.n3joint"; 
			szAniFN		= "ChrSelect\\upc_el_ba_wa.n3anim";
			szPlug0FN	= "ChrSelect\\wea_el_great_sword.n3cplug";
			szPlug1FN	= "";
			break;
		case RACE_ELMORAD_WOMEN:
			switch ( pInfo->eClass )
			{
				case CLASS_ELMORAD_WARRIOR:
				case CLASS_ELMORAD_BLADE:
				case CLASS_ELMORAD_PROTECTOR:
					szJointFN	= "ChrSelect\\upc_el_rf_wa.n3joint";
					szAniFN		= "ChrSelect\\upc_el_rf_wa.n3anim"; 
					szPlug0FN	= "ChrSelect\\wea_el_long_sword_left.n3cplug"; 
					szPlug1FN	= "";
					break;
				case CLASS_ELMORAD_ROGUE:
				case CLASS_ELMORAD_RANGER:
				case CLASS_ELMORAD_ASSASIN:
					szJointFN	= "ChrSelect\\upc_el_rf_rog.n3joint"; 
					szAniFN		= "ChrSelect\\upc_el_rf_wa.n3anim"; 
					szPlug0FN	= "ChrSelect\\wea_el_rf_rog_bow.n3cplug";
					szPlug1FN	= "ChrSelect\\wea_el_quiver.n3cplug";
					break;
				case CLASS_ELMORAD_WIZARD:
				case CLASS_ELMORAD_MAGE:
				case CLASS_ELMORAD_ENCHANTER:
					szJointFN	= "ChrSelect\\upc_el_rf_wiz.n3joint"; 
					szAniFN		= "ChrSelect\\upc_el_rf_wa.n3anim";
					szPlug0FN	= "ChrSelect\\upc_el_rf_wiz.n3cplug";
					szPlug1FN	= "";
					break;
				case CLASS_ELMORAD_PRIEST:	
				case CLASS_ELMORAD_CLERIC:
				case CLASS_ELMORAD_DRUID:
					szJointFN	= "ChrSelect\\upc_el_rf_pri.n3joint";
					szAniFN		= "ChrSelect\\upc_el_rf_wa.n3anim";
					szPlug0FN	= "ChrSelect\\wea_el_wand.n3cplug";
					szPlug1FN	= "";
					break;
			}
			break;
		case RACE_ELMORAD_MAN:
			switch ( pInfo->eClass )
			{
				case CLASS_ELMORAD_WARRIOR:
				case CLASS_ELMORAD_BLADE:
				case CLASS_ELMORAD_PROTECTOR:
					szJointFN	= "ChrSelect\\upc_el_rm_wa.n3joint";
					szAniFN		= "ChrSelect\\upc_el_rm_wa.n3anim";
					szPlug0FN	= "ChrSelect\\wea_el_long_sword.n3cplug";
					break;
				case CLASS_ELMORAD_ROGUE:
				case CLASS_ELMORAD_RANGER:
				case CLASS_ELMORAD_ASSASIN:
					szJointFN	= "ChrSelect\\upc_el_rm_rog.n3joint";
					szAniFN		= "ChrSelect\\upc_el_rm_rog.n3anim";
					szPlug0FN	= "ChrSelect\\upc_el_rm_rog_bow.n3cplug";
					szPlug1FN	= "ChrSelect\\wea_el_quiver.n3cplug";
					break;
				case CLASS_ELMORAD_WIZARD:
				case CLASS_ELMORAD_MAGE:
				case CLASS_ELMORAD_ENCHANTER:
					szJointFN	= "ChrSelect\\upc_el_rm_ma.n3joint";
					szAniFN		= "ChrSelect\\upc_el_rm_rog.n3anim";
					szPlug0FN	= "ChrSelect\\upc_el_rm_wiz.n3cplug";
					szPlug1FN	= "";
					break;
				case CLASS_ELMORAD_PRIEST:
				case CLASS_ELMORAD_CLERIC:
				case CLASS_ELMORAD_DRUID:
					szJointFN	= "ChrSelect\\upc_el_rm_pri.n3joint";
					szAniFN		= "ChrSelect\\upc_el_rm_rog.n3anim";
					szPlug0FN	= "ChrSelect\\wea_el_wand.n3cplug";
					szPlug1FN	= "";
					break;
			}
			break;
		case RACE_KARUS_ARKTUAREK:
			szJointFN	= "ChrSelect\\upc_ka_at_wa.n3joint";
			szAniFN		= "ChrSelect\\upc_ka_at_wa.n3anim";
			szPlug0FN	= "ChrSelect\\wea_ka_great_axe.n3cplug";
			szPlug1FN	= "";
			break;
		case RACE_KARUS_TUAREK:
			switch( pInfo->eClass )
			{
				case CLASS_KARUS_ROGUE:
				case CLASS_KARUS_HUNTER:
				case CLASS_KARUS_PENETRATOR:
					szJointFN	= "ChrSelect\\upc_ka_tu_rog.n3joint";
					szAniFN		= "ChrSelect\\upc_ka_at_wa.n3anim";
					szPlug0FN	= "ChrSelect\\wea_ka_bow.n3cplug";
					szPlug1FN	= "ChrSelect\\wea_ka_quiver.n3cplug";
					break;
				case CLASS_KARUS_PRIEST:
				case CLASS_KARUS_SHAMAN:
				case CLASS_KARUS_DARKPRIEST:
					szJointFN	= "ChrSelect\\upc_ka_tu_pri.n3joint";
					szAniFN		= "ChrSelect\\upc_ka_at_wa.n3anim";
					szPlug0FN	= "ChrSelect\\wea_ka_mace.n3cplug";
					szPlug1FN	= "";
					break;
			}
			break;
		case RACE_KARUS_WRINKLETUAREK:	
			szJointFN	= "ChrSelect\\upc_ka_wt_ma.n3joint";
			szAniFN		= "ChrSelect\\upc_ka_at_wa.n3anim";
			szPlug0FN	= "ChrSelect\\wea_ka_staff.n3cplug";
			szPlug1FN	= "";
			break;
		case RACE_KARUS_PURITUAREK:
			szJointFN	= "ChrSelect\\upc_el_rf_pri.n3joint"; 
			szAniFN		= "ChrSelect\\upc_el_rf_wa.n3anim";
			szPlug0FN	= "ChrSelect\\wea_ka_mace.n3cplug";
			szPlug1FN	= "";
			break;
		default:
			return;
	}

	m_pChrs[iPosIndex]->JointSet(szJointFN); 
	m_pChrs[iPosIndex]->AniCtrlSet(szAniFN);
	// Record what the animation loader actually got.  The ChrSelect .n3anim files
	// shipped encrypted (see tools/tbl/gen_chrselect_anim.py), so if one is still
	// unreadable this line says so instead of leaving a silent T-pose.
	if(CN3AnimControl* pAniCtrl = m_pChrs[iPosIndex]->AniCtrl())
	{
		if(pAniCtrl->Count() > 0)
		{
			__AnimData* pAni = pAniCtrl->DataGet(0);
			CLogWriter::Write("CharacterSelect: slot %d anim '%s' %d clip(s), first '%s' %.0f..%.0f @ %.0ffps",
				iPosIndex, szAniFN.c_str(), pAniCtrl->Count(), pAni->szName.c_str(),
				pAni->fFrmStart, pAni->fFrmEnd, pAni->fFrmPerSec);
		}
		else
			CLogWriter::Write("CharacterSelect: slot %d anim '%s' has no clips", iPosIndex, szAniFN.c_str());
	}
	else
		CLogWriter::Write("CharacterSelect: slot %d anim '%s' did not load", iPosIndex, szAniFN.c_str());
	m_pChrs[iPosIndex]->PlugSet(0, szPlug0FN);
	m_pChrs[iPosIndex]->PlugSet(1, szPlug1FN);

	this->AddChrPart(iPosIndex, pLooks, PART_POS_UPPER, pInfo->dwItemUpper, pInfo->iItemUpperDurability);
	// The item table is keyed by the base id: the low three digits are the upgrade
	// suffix, so an equipped +N robe has to be looked up without them or the robe
	// test below never matches and the lower body is drawn under the robe.
	__TABLE_ITEM_BASIC* pItemUpper = this->s_pTbl_Items_Basic.Find(pInfo->dwItemUpper / 1000 * 1000);
	if(pItemUpper && pItemUpper->byIsRobeType) m_pChrs[iPosIndex]->PartSet(PART_POS_LOWER, ""); 
	else this->AddChrPart(iPosIndex, pLooks, PART_POS_LOWER, pInfo->dwItemLower, pInfo->iItemLowerDurability);
	this->AddChrPart(iPosIndex, pLooks, PART_POS_HANDS, pInfo->dwItemGloves, pInfo->iItemGlovesDurability);
	this->AddChrPart(iPosIndex, pLooks, PART_POS_FEET, pInfo->dwItemShoes, pInfo->iItemShoesDurability);

	if(!pLooks->szPartFNs[PART_POS_FACE].empty())
	{
		char szBuff[256] = "", szDir[128] = "", szFName[128] = "", szExt[16] = "";
		::_splitpath(pLooks->szPartFNs[PART_POS_FACE].c_str(), NULL, szDir, szFName, szExt);
		sprintf(szBuff, "%s%s%.2d%s", szDir, szFName, pInfo->iFace, szExt);
		m_pChrs[iPosIndex]->PartSet(PART_POS_FACE, szBuff);
	}

	// Same base-id rule: looking up the full id left this NULL for every upgraded
	// piece, so the character showed plain hair instead of its equipped hat.
	__TABLE_ITEM_BASIC* pItemHelmet = this->s_pTbl_Items_Basic.Find(pInfo->dwItemHelmet / 1000 * 1000);
	if(pItemHelmet && pItemHelmet->dwIDResrc)
	{
		this->AddChrPart(iPosIndex, pLooks, PART_POS_HAIR_HELMET, pInfo->dwItemHelmet, pInfo->iItemHelmetDurability);
	}
	else if(!pLooks->szPartFNs[PART_POS_HAIR_HELMET].empty())
	{
		char szBuff[256] = "", szDir[128] = "", szFName[128] = "", szExt[16] = "";
		::_splitpath(pLooks->szPartFNs[PART_POS_HAIR_HELMET].c_str(), NULL, szDir, szFName, szExt);
		sprintf(szBuff, "%s%s%.2d%s", szDir, szFName, pInfo->iHair, szExt);
		m_pChrs[iPosIndex]->PartSet(PART_POS_HAIR_HELMET, szBuff);
	}
	else 
	{
		m_pChrs[iPosIndex]->PartSet(PART_POS_HAIR_HELMET, "");
	}


	__Quaternion qt;

	switch ( s_pPlayer->m_InfoBase.eNation )
	{
		case NATION_KARUS:
			switch ( iPosIndex )
			{
				case 0:
					m_pChrs[0]->PosSet(0.0f, -1.16f, 2.72f);		// ok..
					qt.RotationAxis(0.0f, 1.0f, 0.0f, D3DXToRadian(0.0f));
					m_pChrs[0]->RotSet(qt);
					break;

				case 1:
					m_pChrs[1]->PosSet(1.86f, -1.16f, 2.1f);		// ok..		
					qt.RotationAxis(0.0f, 1.0f, 0.0f, D3DXToRadian(42.0f));
					m_pChrs[1]->RotSet(qt);
					break;

				case 2:
					m_pChrs[2]->PosSet(-1.9f, -1.16f, 2.1f);		// ok..
					qt.RotationAxis(0.0f, 1.0f, 0.0f, D3DXToRadian(-42.0f));
					m_pChrs[2]->RotSet(qt);
					break;
			};
			break;

		case NATION_ELMORAD:
			switch ( iPosIndex )
			{
				case 0:
					m_pChrs[0]->PosSet(0.0f, -1.20f, 2.74f);		// ok..
					qt.RotationAxis(0.0f, 1.0f, 0.0f, D3DXToRadian(0.0f));
					m_pChrs[0]->RotSet(qt);
					break;

				case 1:
					m_pChrs[1]->PosSet(1.86f, -1.20f, 2.0f);		// ok
					qt.RotationAxis(0.0f, 1.0f, 0.0f, D3DXToRadian(42.0f));
					m_pChrs[1]->RotSet(qt);
					break;

				case 2:
					m_pChrs[2]->PosSet(-1.9f, -1.20f, 2.0f);		// ok
					qt.RotationAxis(0.0f, 1.0f, 0.0f, D3DXToRadian(-46.0f));
					m_pChrs[2]->RotSet(qt);
					break;
			};
			break;
	}

	for(int i = 0; i < 3; i++ )
	{
		if ( m_pChrs[i] )
		{
			m_pChrs[i]->AniCurSet(SELECT_ANIM_PRE_SELECT, true, 0);
			m_pChrs[i]->Tick();
		}
	}
}

void CGameProcCharacterSelect::AddChrPart(int iPosIndex, const __TABLE_PLAYER_LOOKS* pLooks, e_PartPosition ePartPos, uint32_t dwItemID, int iItemDurability)
{
	if(NULL == m_pChrs[iPosIndex] || NULL == pLooks)
	{
		__ASSERT(0, "Invalid Chr Part");
		return;
	}

	__TABLE_ITEM_BASIC* pItem = s_pTbl_Items_Basic.Find(dwItemID/1000*1000);
	if(dwItemID && NULL == pItem)
	{
		// An id the item table does not describe cannot be turned into a part file
		// name. Clearing it lets the looks-table body part be used below: returning
		// early here left that limb of the model with no geometry at all.
		// pItem stays NULL, so MakeResrcFileNameForUPC below returns an empty name
		// and the looks-table body part is used.
		CLogWriter::Write("CharacterSelect: part %d item %u is missing from Item_Org, using the base body part",
			(int)ePartPos, dwItemID);
	}

	std::string szResrcFN;
	CN3CPart* pPart = NULL;
	e_PartPosition ePartPosTmp = PART_POS_UNKNOWN;
	e_PlugPosition ePlugPosTmp = PLUG_POS_UNKNOWN;

	// The looks table stores the face and hair part paths without their variation
	// index; the caller appends it (see AddChr). Build the same name here, or the
	// fallback asks for a file that does not exist and blanks the head.
	std::string szLooksFN = pLooks->szPartFNs[ePartPos];
	if((PART_POS_FACE == ePartPos || PART_POS_HAIR_HELMET == ePartPos) && false == szLooksFN.empty())
	{
		int iIndex = (PART_POS_FACE == ePartPos) ? m_InfoChrs[iPosIndex].iFace : m_InfoChrs[iPosIndex].iHair;
		char szDir[128] = "", szFName[128] = "", szExt[16] = "", szBuff[256] = "";
		::_splitpath(szLooksFN.c_str(), NULL, szDir, szFName, szExt);
		sprintf(szBuff, "%s%s%.2d%s", szDir, szFName, iIndex, szExt);
		szLooksFN = szBuff;
	}

	CGameProcedure::MakeResrcFileNameForUPC(pItem, &szResrcFN, NULL, ePartPosTmp, ePlugPosTmp, m_InfoChrs[iPosIndex].eRace);
	if(false == szResrcFN.empty())
	{
		pPart = m_pChrs[iPosIndex]->PartSet(ePartPos, szResrcFN);
		// An item whose mesh file is absent or empty loads without geometry and the
		// limb silently disappears. The character's own base part always exists, so
		// fall back to it rather than leaving a hole.
		if(NULL == pPart || NULL == pPart->Skin(0) || pPart->Skin(0)->VertexCount() <= 0)
		{
			if(false == szLooksFN.empty())
			{
				CLogWriter::Write("CharacterSelect: part %d '%s' has no mesh, using the base body part",
					(int)ePartPos, szResrcFN.c_str());
				pPart = m_pChrs[iPosIndex]->PartSet(ePartPos, szLooksFN);
			}
		}
	}
	else pPart = m_pChrs[iPosIndex]->PartSet(ePartPos, szLooksFN);
	if(pPart && pItem && pItem->siMaxDurability > 0)
	{
		int iPercentage = iItemDurability * 100 / pItem->siMaxDurability;
		if(iPercentage <= 30) pPart->TexOverlapSet("Misc\\Dust_Hard.dxt");
		else if(iPercentage <= 70) pPart->TexOverlapSet("Misc\\Dust_Soft.dxt");
		else pPart->TexOverlapSet("");
	}
}

void CGameProcCharacterSelect::MsgRecv_DeleteChr(Packet& pkt)
{
	uint8_t byResult, byIndex; 
	byResult = pkt.read<uint8_t>();
	byIndex  = pkt.read<uint8_t>();

	// The packet index is used on the three-slot arrays below.
	if (byIndex >= MAX_AVAILABLE_CHARACTER)
		return;
	
	if ( byResult == 0x01 )
	{
		if ( m_pChrs[byIndex] != NULL )
		{
			m_pChrs[byIndex]->Release();
			delete m_pChrs[byIndex];
			m_pChrs[byIndex] = NULL;
			m_InfoChrs[byIndex].clear();
		}

		if ( (m_pChrs[0] == NULL) && (m_pChrs[1] == NULL) && (m_pChrs[2] == NULL) )
			CGameProcedure::ProcActiveSet((CGameProcedure*)s_pProcNationSelect);
	}
}

int	CGameProcCharacterSelect::MsgRecv_VersionCheck(Packet& pkt) // virtual
{
	int iVersion = CGameProcedure::MsgRecv_VersionCheck(pkt);
	if(iVersion == CURRENT_VERSION)
	{
		this->MsgSend_CharacterSelect();
	}

	return iVersion;
}


bool CGameProcCharacterSelect::MsgRecv_CharacterSelect(Packet& pkt) // virtual
{
	bool bSuccess = CGameProcedure::MsgRecv_CharacterSelect(pkt);

	if(bSuccess) this->CharacterSelect();
	else this->CharacterSelectFailed();

	return bSuccess;
}

void CGameProcCharacterSelect::ProcessOnReturn()
{
	if(!m_bReceivedCharacterSelect) return;
	if ( m_eCurProcess != PROCESS_ROTATEING )
	{
		int iIndex = 0;
		switch ( m_eCurPos )
		{
			case POS_CENTER:
				iIndex = 0;
				break;

			case POS_LEFT:
				iIndex = 1;
				break;

			case POS_RIGHT:
				iIndex = 2;
				break;
		}

		// Light..
		switch ( s_pPlayer->m_InfoBase.eNation )
		{
			case NATION_KARUS:
				m_lgt[iIndex].Theta = KARUS_THETA_MAX;

				s_pEng->s_lpD3DDev->LightEnable(iIndex+4, TRUE);
				s_pEng->s_lpD3DDev->SetLight(iIndex+4, &m_lgt[iIndex]);
				break;

			case NATION_ELMORAD:
				m_lgt[iIndex].Theta = ELMORAD_THERA_MAX;

				s_pEng->s_lpD3DDev->LightEnable(iIndex+4, TRUE);
				s_pEng->s_lpD3DDev->SetLight(iIndex+4, &m_lgt[iIndex]);
				break;
		}

		s_SndMgr.ReleaseStreamObj(&(CGameProcedure::s_pSnd_BGM));
		CGameProcedure::ProcActiveSet((CGameProcedure*)s_pProcMain);
		//CGameProcedure::s_pEng->RestoreLighting();
		// LoadingUIChange() leaves s_pUILoading NULL when the victory nation did not
		// change, and this used to dereference it anyway.
		if(this->s_pUILoading) this->s_pUILoading->Render("Loading data...", 0);
	}
}

bool CGameProcCharacterSelect::CheckRotateLeft()
{
	__Matrix44 mtxrot; mtxrot.Identity();
	__Vector3 vOffs, v1, v2, v3;
	__Vector3 vEyeTemp;
	bool	bReturn = false; 

	vEyeTemp = m_vEye;
	mtxrot.RotationY(0.01f);
	vOffs = vEyeTemp - m_vAt;	
	vOffs *= mtxrot;
	vEyeTemp = vOffs + m_vAt;

	v1 = m_vEyeBackup - m_vAt;
	v2 = vEyeTemp - m_vAt;
	v1.Normalize(); v2.Normalize();

	switch ( s_pPlayer->m_InfoBase.eNation )
	{
		case NATION_KARUS:
			if ( v1.Dot(v2) < 0.75f )
			{
				bReturn = true;
				m_eCurProcess = PROCESS_PRESELECT;
			}
			break;

		case NATION_ELMORAD:
			if ( v1.Dot(v2) < 0.74f )
			{
				bReturn = true;
				m_eCurProcess = PROCESS_PRESELECT;
			}
			break;
	}

	return bReturn;
}

bool CGameProcCharacterSelect::CheckRotateCenterToRight()
{
	if ( m_vEye.x <= 0.0f )
	{
		m_vEye = m_vEyeBackup;
		m_eCurProcess = PROCESS_PRESELECT;
		return true;
	}
	else
		return false;
}

bool CGameProcCharacterSelect::CheckRotateCenterToLeft()
{
	if ( m_vEye.x >= 0.0f )
	{
		m_vEye = m_vEyeBackup;
		m_eCurProcess = PROCESS_PRESELECT;
		return true;
	}
	else
		return false;}


bool CGameProcCharacterSelect::CheckRotateRight()
{
	__Matrix44 mtxrot; mtxrot.Identity();
	__Vector3 vOffs, v1, v2, v3;
	__Vector3 vEyeTemp;
	bool	bReturn = false; 

	vEyeTemp = m_vEye;
	mtxrot.RotationY(-0.01f);
	vOffs = vEyeTemp - m_vAt;	
	vOffs *= mtxrot;
	vEyeTemp = vOffs + m_vAt;

	v1 = m_vEyeBackup - m_vAt;
	v2 = vEyeTemp - m_vAt;
	v1.Normalize(); v2.Normalize();

	switch ( s_pPlayer->m_InfoBase.eNation )
	{
		case NATION_KARUS:
			if ( v1.Dot(v2) < 0.77f )
			{
				bReturn = true;
				m_eCurProcess = PROCESS_PRESELECT;
			}
			break;

		case NATION_ELMORAD:
			if ( v1.Dot(v2) < 0.73f )
			{
				bReturn = true;
				m_eCurProcess = PROCESS_PRESELECT;
			}
			break;
	}

	return bReturn;
}

void CGameProcCharacterSelect::DoJobLeft()
{
	if ( m_eCurPos != POS_LEFT )
	{
		if ( m_eCurProcess == PROCESS_ROTATEING )
			return;
		else
			m_eCurProcess = PROCESS_ROTATEING;
	}

	switch ( m_eCurPos )
	{
		case POS_CENTER:
			m_eDestPos = POS_LEFT;
			CGameProcedure::s_iChrSelectIndex = 1;
			break;

		case POS_RIGHT:
			m_eDestPos = POS_CENTER;
			CGameProcedure::s_iChrSelectIndex = 0;
			break;
	}

	if ( (m_eCurPos != POS_LEFT) && m_pSnd_Rotate) m_pSnd_Rotate->Play();
}


void CGameProcCharacterSelect::DojobRight()
{
	if ( m_eCurPos != POS_RIGHT )
	{
		if ( m_eCurProcess == PROCESS_ROTATEING )
			return;
		else
			m_eCurProcess = PROCESS_ROTATEING;
	}

	switch ( m_eCurPos )
	{
		case POS_CENTER:
			m_eDestPos = POS_RIGHT;
			CGameProcedure::s_iChrSelectIndex = 2;
			break;

		case POS_LEFT:
			m_eDestPos = POS_CENTER;
			CGameProcedure::s_iChrSelectIndex = 0;
			break;
	}

	if ( (m_eCurPos != POS_RIGHT) && m_pSnd_Rotate) m_pSnd_Rotate->Play();
}

void CGameProcCharacterSelect::MsgSend_DeleteChr(const std::string& szKey)
{
	if(szKey.empty() || szKey.size() >= 32) return;
	if ( m_eCurProcess != PROCESS_PRESELECT )
		return;

	int iIndex = -1;
	switch ( m_eCurPos )
	{
		case POS_CENTER: iIndex = 0; break;
		case POS_LEFT: iIndex = 1; break;
		case POS_RIGHT: iIndex = 2; break;
		default: return;
	}

	uint8_t byBuff[64];
	int iOffset = 0;
	CAPISocket::MP_AddByte(byBuff, iOffset, WIZ_DEL_CHAR);
	CAPISocket::MP_AddByte(byBuff, iOffset, (uint8_t)iIndex);				
	CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)m_InfoChrs[iIndex].szID.size());		
	CAPISocket::MP_AddString(byBuff, iOffset, m_InfoChrs[iIndex].szID); 
	CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)szKey.size());				
	CAPISocket::MP_AddString(byBuff, iOffset, szKey);					
	
	s_pSocket->Send(byBuff, iOffset);								
}

void CGameProcCharacterSelect::CheckJobState()
{
	switch ( m_eCurProcess )
	{
		case PROCESS_ROTATEING:
			if ( m_eDestPos == m_eCurPos )
				return;

			switch ( m_eCurPos )
			{
				case POS_CENTER:
					switch ( m_eDestPos )
					{
						case POS_LEFT:
							// Check..
							if ( !CheckRotateLeft() )
								RotateLeft();
							else
								m_eCurPos = m_eDestPos;
							break;

						case POS_RIGHT:
							// Check..
							if ( !CheckRotateRight() )
								RotateRight();
							else
								m_eCurPos = m_eDestPos;
							break;
					}
					break;

				case POS_LEFT:
					if ( m_eDestPos == POS_CENTER )
					{
						// Check..
						if ( !CheckRotateCenterToRight() )
							RotateRight();
						else
							m_eCurPos = m_eDestPos;
					}
					break;

				case POS_RIGHT:
					if ( m_eDestPos == POS_CENTER )
					{
						// Check..
						if ( !CheckRotateCenterToLeft() )
							RotateLeft();
						else
							m_eCurPos = m_eDestPos;
					}
					break;
			}
			break;

		case PROCESS_PRESELECT:
			DoProcPreselect();
			break;

		case PROCESS_SELECTED:
			DoSelectedChrProc();
			break;
	}
}

void CGameProcCharacterSelect::RotateLeft()
{
	__Matrix44 mtxrot; mtxrot.Identity();
	__Vector3 vOffs;

	mtxrot.RotationY(CN3Base::s_fSecPerFrm*1.2f);
	vOffs = m_vEye - m_vAt;	
	vOffs *= mtxrot;
	m_vEye = vOffs + m_vAt;
}

void CGameProcCharacterSelect::RotateRight()
{
	__Matrix44 mtxrot; mtxrot.Identity();
	__Vector3 vOffs;

	mtxrot.RotationY(-CN3Base::s_fSecPerFrm*1.2f);
	vOffs = m_vEye - m_vAt;	
	vOffs *= mtxrot;
	m_vEye = vOffs + m_vAt;
}

void CGameProcCharacterSelect::CharacterSelect()
{
	int iIndex = 0;
	switch ( m_eCurPos )
	{
		case POS_CENTER:
			iIndex = 0;
			break;

		case POS_LEFT:
			iIndex = 1;
			break;

		case POS_RIGHT:
			iIndex = 2;
			break;
	}

	if ( m_eCurProcess == PROCESS_PRESELECT )
	{
		if ( m_pChrs[iIndex] )
		{
			m_eCurProcess = PROCESS_SELECTED;
			m_pChrs[iIndex]->AniCurSet(SELECT_ANIM_SELECTED, true, 0.6f);
			m_pChrs[iIndex]->Tick();

			switch ( s_pPlayer->m_InfoBase.eNation )
			{
				case NATION_KARUS:
					m_fCurTheta = KARUS_THETA_MAX;
					break;

				case NATION_ELMORAD:
					m_fCurTheta = ELMORAD_THERA_MAX;
					break;
			}

			m_lgt[iIndex].Theta = m_fCurTheta;	
			s_pEng->s_lpD3DDev->LightEnable(iIndex+4, TRUE);
			s_pEng->s_lpD3DDev->SetLight(iIndex+4, &m_lgt[iIndex]);
		}
	}

	m_bReceivedCharacterSelect = true; 
	s_pUIMgr->EnableOperationSet(false); 
}

void CGameProcCharacterSelect::CharacterSelectFailed()
{
	m_bReceivedCharacterSelect = false;
	std::string szErr; ::_LoadStringFromResource(IDS_ERR_CHARACTER_SELECT, szErr);
	CGameProcedure::MessageBoxPost(szErr, "", MB_OK, BEHAVIOR_EXIT);
	s_pUIMgr->EnableOperationSet(true);
}

void CGameProcCharacterSelect::DoSelectedChrProc()
{
	int iIndex = 0;
	switch ( m_eCurPos )
	{
		case POS_CENTER:
			iIndex = 0;
			break;

		case POS_LEFT:
			iIndex = 1;
			break;

		case POS_RIGHT:
			iIndex = 2;
			break;
	}

	// Light..
	switch ( s_pPlayer->m_InfoBase.eNation )
	{
		case NATION_KARUS:
			s_pEng->s_lpD3DDev->LightEnable(iIndex+4, TRUE);
			s_pEng->s_lpD3DDev->SetLight(iIndex+4, &m_lgt[iIndex]);
			break;

		case NATION_ELMORAD:
			s_pEng->s_lpD3DDev->LightEnable(iIndex+4, TRUE);
			s_pEng->s_lpD3DDev->SetLight(iIndex+4, &m_lgt[iIndex]);
			break;
	}

	if ( !m_pChrs[iIndex]->IsAnimEnd() )
	{
		m_pChrs[iIndex]->AniCurSet(SELECT_ANIM_SELECTED, true, 0.6f);
		m_pChrs[iIndex]->Tick();
		m_bFadeOutRender = true;
		FadeOutProcess();
	}
	else
	{
		s_SndMgr.ReleaseStreamObj(&(CGameProcedure::s_pSnd_BGM));
		CGameProcedure::ProcActiveSet((CGameProcedure*)s_pProcMain);
//		CGameProcedure::s_pEng->RestoreLighting();
	}
}

void CGameProcCharacterSelect::FadeOutProcess()
{
	m_fFadeOut += (30.0f/CN3Base::s_fFrmPerSec)*1.5f;

	if ( m_fFadeOut > 255 )
		m_fFadeOut = 255;
}

void CGameProcCharacterSelect::FadeOutRender()
{
    __VertexTransformedColor pVertices[4];

	pVertices[0].Set( 0.0f, 0.0f, 0.000002f, 0.99f, D3DCOLOR_ARGB((uint8_t)m_fFadeOut,0x00,0x00,0x00) );
	pVertices[1].Set( (float)s_CameraData.vp.Width, 0.0f, 0.000002f, 0.99f, D3DCOLOR_ARGB((uint8_t)m_fFadeOut,0x00,0x00,0x00) );
	pVertices[2].Set( (float)s_CameraData.vp.Width, (float)s_CameraData.vp.Height, 0.000002f, 0.99f, 	D3DCOLOR_ARGB((uint8_t)m_fFadeOut,0x00,0x00,0x00) );
	pVertices[3].Set( 0.0f, (float)s_CameraData.vp.Height, 0.000002f, 0.99f, D3DCOLOR_ARGB((uint8_t)m_fFadeOut,0x00,0x00,0x00) );

	DWORD dwUsefog = TRUE;
	CN3Base::s_lpD3DDev->GetRenderState( D3DRS_FOGENABLE , &dwUsefog );

	DWORD dwUseLighting=TRUE;
	CN3Base::s_lpD3DDev->GetRenderState( D3DRS_LIGHTING, &dwUseLighting );

	DWORD dwUseColorVertex=FALSE;
	CN3Base::s_lpD3DDev->GetRenderState( D3DRS_COLORVERTEX , &dwUseColorVertex );

	DWORD  bUseAlphaBlend=TRUE;
	CN3Base::s_lpD3DDev->GetRenderState( D3DRS_ALPHABLENDENABLE,	&bUseAlphaBlend );

	int	bLight[8];
	for ( int i = 0; i < 8; i++ )	CN3Base::s_lpD3DDev->GetLightEnable(i, &bLight[i]);

	if (bUseAlphaBlend == FALSE) CN3Base::s_lpD3DDev->SetRenderState( D3DRS_ALPHABLENDENABLE,	TRUE );
	if (dwUseLighting) CN3Base::s_lpD3DDev->SetRenderState( D3DRS_LIGHTING, FALSE );
	if (dwUsefog) CN3Base::s_lpD3DDev->SetRenderState( D3DRS_FOGENABLE, FALSE );
	// set render states
	if (dwUseColorVertex == FALSE) CN3Base::s_lpD3DDev->SetRenderState( D3DRS_COLORVERTEX, TRUE );
	for ( int i = 0; i < 8; i++ )	CN3Base::s_lpD3DDev->LightEnable(i, FALSE);

	DWORD dwTexStageCO, dwTexStageCARG1, dwTexStageAO, dwTexStageAARG1, dwRSSB, dwRSDB;

	s_pEng->s_lpD3DDev->GetTextureStageState(0, D3DTSS_COLOROP, &dwTexStageCO);
	s_pEng->s_lpD3DDev->GetTextureStageState(0, D3DTSS_COLORARG1, &dwTexStageCARG1);
	s_pEng->s_lpD3DDev->GetTextureStageState(0, D3DTSS_ALPHAOP, &dwTexStageAO);
	s_pEng->s_lpD3DDev->GetTextureStageState(0, D3DTSS_ALPHAARG1, &dwTexStageAARG1);
	CN3Base::s_lpD3DDev->GetRenderState( D3DRS_SRCBLEND, &dwRSSB );
	CN3Base::s_lpD3DDev->GetRenderState( D3DRS_DESTBLEND, &dwRSDB );

	s_pEng->s_lpD3DDev->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
	s_pEng->s_lpD3DDev->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
	s_pEng->s_lpD3DDev->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	s_pEng->s_lpD3DDev->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
	CN3Base::s_lpD3DDev->SetRenderState( D3DRS_SRCBLEND,				D3DBLEND_SRCALPHA );
	CN3Base::s_lpD3DDev->SetRenderState( D3DRS_DESTBLEND,				D3DBLEND_INVSRCALPHA );

	CN3Base::s_lpD3DDev->SetTexture(0, NULL);

	CN3Base::s_lpD3DDev->SetFVF(FVF_TRANSFORMEDCOLOR);
	CN3Base::s_lpD3DDev->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, pVertices, sizeof(__VertexTransformedColor));

	s_pEng->s_lpD3DDev->SetTextureStageState(0, D3DTSS_COLOROP, dwTexStageCO);
	s_pEng->s_lpD3DDev->SetTextureStageState(0, D3DTSS_COLORARG1, dwTexStageCARG1);
	s_pEng->s_lpD3DDev->SetTextureStageState(0, D3DTSS_ALPHAOP, dwTexStageAO);
	s_pEng->s_lpD3DDev->SetTextureStageState(0, D3DTSS_ALPHAARG1, dwTexStageAARG1);
	CN3Base::s_lpD3DDev->SetRenderState( D3DRS_SRCBLEND, dwRSSB );
	CN3Base::s_lpD3DDev->SetRenderState( D3DRS_DESTBLEND, dwRSDB );

	CN3Base::s_lpD3DDev->SetRenderState(D3DRS_COLORVERTEX, dwUseColorVertex);
	CN3Base::s_lpD3DDev->SetRenderState( D3DRS_ALPHABLENDENABLE,		bUseAlphaBlend );
	CN3Base::s_lpD3DDev->SetRenderState( D3DRS_LIGHTING, dwUseLighting );
	CN3Base::s_lpD3DDev->SetRenderState( D3DRS_FOGENABLE , dwUsefog );
	for ( int i = 0; i < 8; i++ )	CN3Base::s_lpD3DDev->LightEnable(i, bLight[i]);
}


void CGameProcCharacterSelect::DoProcPreselect()
{
	D3DVIEWPORT9 vp;
	CN3Base::s_lpD3DDev->GetViewport(&vp);
	
	float left, right, top, bottom;
	left = vp.Width * 0.36f;
	right = vp.Width * 0.64f;
	top = vp.Height * 0.44f;
	bottom = vp.Height * 0.86f;

	POINT pt = s_pLocalInput->MouseGetPos(); 

	int	iPosIndex = 0;
	switch( m_eCurPos )
	{
		case POS_CENTER:
			iPosIndex = 0;
			break;

		case POS_LEFT:
			iPosIndex = 1;
			break;

		case POS_RIGHT:
			iPosIndex = 2;
			break;
	}

	if ( (pt.x > left) && (pt.x < right) && (pt.y < bottom) && (pt.y > top) )
	{
		// Doing..
		if ( m_pChrs[iPosIndex] )
		{
			m_pChrs[iPosIndex]->AniCurSet(SELECT_ANIM_PRE_SELECT, true);
			m_pChrs[iPosIndex]->Tick();
		}

		IncreseLightFactor();

		m_pUICharacterSelect->DisplayChrInfo(&m_InfoChrs[iPosIndex]);
	}
	else
	{
		// Doing..
		if ( m_pChrs[iPosIndex] )
		{
			m_pChrs[iPosIndex]->AniCurSet(SELECT_ANIM_DUMMY, true);
			m_pChrs[iPosIndex]->Tick();
		}

		DecreseLightFactor();

		m_pUICharacterSelect->DontDisplayInfo();
	}

	// Light..
	for( int i = 0; i < 3; i++ ) m_lgt[i].Theta   = 0.0f;
	m_lgt[iPosIndex].Theta = m_fCurTheta;	

	switch ( s_pPlayer->m_InfoBase.eNation )
	{
		case NATION_KARUS:
			if ( m_lgt[iPosIndex].Theta != 0.0f ) 
			{
				s_pEng->s_lpD3DDev->LightEnable(iPosIndex+4, TRUE);
				s_pEng->s_lpD3DDev->SetLight(iPosIndex+4, &m_lgt[iPosIndex]);
			}
			else
				s_pEng->s_lpD3DDev->LightEnable(iPosIndex+4, FALSE);
			break;

		case NATION_ELMORAD:
			if ( m_lgt[iPosIndex].Theta != 0.0f ) 
			{
				s_pEng->s_lpD3DDev->LightEnable(iPosIndex+4, TRUE);
				s_pEng->s_lpD3DDev->SetLight(iPosIndex+4, &m_lgt[iPosIndex]);
			}
			else
				s_pEng->s_lpD3DDev->LightEnable(iPosIndex+4, FALSE);
			break;
	}
}

void CGameProcCharacterSelect::IncreseLightFactor()
{
	switch ( s_pPlayer->m_InfoBase.eNation )
	{
		case NATION_KARUS:
			m_fCurTheta += KARUS_INCRESE_OFFSET;
			if ( m_fCurTheta > KARUS_THETA_MAX )
				m_fCurTheta = KARUS_THETA_MAX;
			break;

		case NATION_ELMORAD:
			m_fCurTheta += ELMORAD_INCRESE_OFFSET;
			if ( m_fCurTheta > ELMORAD_THERA_MAX )
				m_fCurTheta = ELMORAD_THERA_MAX;
			break;
	}
}

void CGameProcCharacterSelect::DecreseLightFactor()
{
	switch ( s_pPlayer->m_InfoBase.eNation )
	{
		case NATION_KARUS:
			m_fCurTheta -= KARUS_INCRESE_OFFSET;
			if ( m_fCurTheta < 0.0f )
				m_fCurTheta = 0.0f;
			break;

		case NATION_ELMORAD:
			m_fCurTheta -= ELMORAD_INCRESE_OFFSET;
			if ( m_fCurTheta < 0.0f )
				m_fCurTheta = 0.0f;
			break;
	}
}

void CGameProcCharacterSelect::MsgRecv_AllCharacterInfo(Packet& pkt)
{
	int iResult = pkt.read<uint8_t>();
	if(0x1 == iResult)
	{
		for(int i = 0; i < MAX_AVAILABLE_CHARACTER; i++)
		{
			int iIDLength = pkt.read<int16_t>();
			// A fixed width CHAR(21) column is the longest name that can arrive. A garbage
			// length here would make the string assign throw, and an uncaught exception
			// takes the whole client down, so clamp it before reading.
			if(iIDLength < 0 || iIDLength > 21) iIDLength = 0;

			pkt.readString(m_InfoChrs[i].szID, iIDLength);
			// A fixed width CHAR column can arrive padded with spaces, and a slot the
			// account has never used can arrive as NULs or other control bytes. Only a
			// slot with a printable name is a character; anything else has to stay
			// empty, otherwise it is added as a character that cannot be selected.
			bool bHasName = false;
			for(size_t c = 0; c < m_InfoChrs[i].szID.size(); c++)
			{
				// Anything above a space counts, including multi-byte name characters,
				// so a legitimate non-ASCII name is not mistaken for an empty slot.
				unsigned char chName = (unsigned char)m_InfoChrs[i].szID[c];
				if(chName > 0x20 && chName != 0x7f)
				{
					bHasName = true;
					break;
				}
			}
			if(false == bHasName) m_InfoChrs[i].szID.clear();

			m_InfoChrs[i].eRace			= (e_Race)(pkt.read<uint8_t>()); 
			m_InfoChrs[i].eClass		= (e_Class)(pkt.read<int16_t>());
			m_InfoChrs[i].iLevel		= pkt.read<uint8_t>();
			m_InfoChrs[i].iFace			= pkt.read<uint8_t>(); 
			m_InfoChrs[i].iHair			= pkt.read<uint8_t>(); 
			m_InfoChrs[i].iZone			= pkt.read<uint8_t>();

			m_InfoChrs[i].dwItemHelmet				= pkt.read<uint32_t>();
			m_InfoChrs[i].iItemHelmetDurability		= pkt.read<int16_t>(); 
			m_InfoChrs[i].dwItemUpper				= pkt.read<uint32_t>(); 
			m_InfoChrs[i].iItemUpperDurability		= pkt.read<int16_t>(); 
			m_InfoChrs[i].dwItemCloak				= pkt.read<uint32_t>(); 
			m_InfoChrs[i].iItemCloakDurability		= pkt.read<int16_t>(); 

			// NOTE(srmeier): this was added for 1298
			uint32_t dwRightHand = pkt.read<uint32_t>();
			int iItemRightHandDurability = pkt.read<int16_t>();
			uint32_t dwLeftHand = pkt.read<uint32_t>();
			int iItemLeftHandDurability = pkt.read<int16_t>();

			m_InfoChrs[i].dwItemLower				= pkt.read<uint32_t>();
			m_InfoChrs[i].iItemLowerDurability		= pkt.read<int16_t>();
			m_InfoChrs[i].dwItemGloves				= pkt.read<uint32_t>();
			m_InfoChrs[i].iItemGlovesDurability		= pkt.read<int16_t>();
			m_InfoChrs[i].dwItemShoes				= pkt.read<uint32_t>();
			m_InfoChrs[i].iItemShoesDurability	= pkt.read<int16_t>();

			// Log once every field has been read. Printing this line above, before the
			// reads, reported the *previous* slot's race (or -1 for the first slot) and
			// sent the search for "why is the model wrong" off in the wrong direction.
			if(m_InfoChrs[i].szID.size() > 0)
			{
				CLogWriter::Write("CharacterSelect: slot %d '%s' race %d class %d face %d hair %d zone %d items helm %u upper %u cloak %u rh %u lh %u lower %u gloves %u shoes %u",
					i, m_InfoChrs[i].szID.c_str(), (int)m_InfoChrs[i].eRace, (int)m_InfoChrs[i].eClass,
					m_InfoChrs[i].iFace, m_InfoChrs[i].iHair, m_InfoChrs[i].iZone,
					m_InfoChrs[i].dwItemHelmet, m_InfoChrs[i].dwItemUpper, m_InfoChrs[i].dwItemCloak,
					dwRightHand, dwLeftHand, m_InfoChrs[i].dwItemLower, m_InfoChrs[i].dwItemGloves,
					m_InfoChrs[i].dwItemShoes);
			}
		}

		// ĳ���� �߰�..
		if ( m_InfoChrs[0].szID.size() > 0 )		AddChr(POS_CENTER, &(m_InfoChrs[0]));
		if ( m_InfoChrs[1].szID.size() > 0 )		AddChr(POS_LEFT, &(m_InfoChrs[1]));
		if ( m_InfoChrs[2].szID.size() > 0 )		AddChr(POS_RIGHT, &(m_InfoChrs[2]));

		// Only now are the slots real. Until this arrives every slot looks empty, and
		// "empty slot" is the same condition that opens the character creation screen.
		m_bChrListReceived = true;
	}
	else
	{
		this->MsgSend_RequestAllCharacterInfo();
		return;
	}
}

void CGameProcCharacterSelect::MsgSend_RequestAllCharacterInfo()
{
	uint8_t byBuff[4];
	int iOffset = 0;
	CAPISocket::MP_AddByte(byBuff, iOffset, WIZ_ALLCHAR_INFO_REQ);
	s_pSocket->Send(byBuff, iOffset);
}

void CGameProcCharacterSelect::MsgSend_CharacterSelect() // virtual
{
	CGameProcedure::MsgSend_CharacterSelect();
	s_pUIMgr->EnableOperationSet(false); // UI 
}

bool CGameProcCharacterSelect::ProcessPacket(Packet& pkt)
{
	size_t rpos = pkt.rpos();
	if (CGameProcedure::ProcessPacket(pkt))
		return true;

	pkt.rpos(rpos);

	int iCmd = pkt.read<uint8_t>();
	switch ( iCmd )									
	{
		case WIZ_ALLCHAR_INFO_REQ:				
			this->MsgRecv_AllCharacterInfo(pkt);
			s_pUIMgr->EnableOperationSet(true);
			return true;
		case WIZ_DEL_CHAR:
			this->MsgRecv_DeleteChr(pkt);
			return true;
		case WIZ_MAGIC_PROCESS:
		case WIZ_ITEM_DROP:
			// The server sends its first buff and ground-item packets right after
			// the select reply, before this client activates the main procedure.
			// There is no player or zone state here, so drop them with one note
			// instead of reporting each one as an invalid packet.
			{
				static bool bLoggedEarlyGamePacket = false;
				if(!bLoggedEarlyGamePacket)
				{
					CLogWriter::Write("CharacterSelect: dropped early game packet %d, the main procedure was not active yet", iCmd);
					bLoggedEarlyGamePacket = true;
				}
			}
			return true;
	}
	
	return false;
}

void CGameProcCharacterSelect::CharacterSelectOrCreate()
{
	// The mouse path already skips this while the camera is turning; Enter does not.
	if(PROCESS_ROTATEING == m_eCurProcess) return;

	CGameProcedure::MessageBoxClose(-1);

	// Enter and a click in the middle of the screen both land here. A slot with a
	// character enters the game and an empty one opens the creation screen - but only
	// once the slot list has really arrived. Before that every slot looks empty, and
	// pressing Enter opened character creation instead of asking for the list again.
	if(false == m_bChrListReceived)
	{
		CLogWriter::Write("CharacterSelect: no character list yet, asking the server again");
		this->MsgSend_RequestAllCharacterInfo();
		return;
	}

	// Act on the slot the camera is on. DoJobLeft/DojobRight move the shared index to
	// the destination at once while m_eCurPos only follows when the rotation ends, so
	// the two disagree while the screen is turning and the action could target a slot
	// the player is not looking at.
	int iIndex = 0;
	switch(m_eCurPos)
	{
		case POS_LEFT:		iIndex = 1; break;
		case POS_RIGHT:	iIndex = 2; break;
		default:		iIndex = 0; break;
	}
	// WIZ_NEW_CHAR and the per-slot registry key read the shared index; keep it in
	// step with the slot this action is about.
	CGameProcedure::s_iChrSelectIndex = iIndex;

	if(m_InfoChrs[iIndex].szID.empty())
	{
		CLogWriter::Write("CharacterSelect: slot %d has no character, opening character creation", iIndex);
		CGameProcedure::ProcActiveSet((CGameProcedure*)s_pProcCharacterCreate);
	}
	else if(NULL == m_pChrs[iIndex])
	{
		// The server has a character here but its model could not be built (no looks
		// entry for the race). Entering would reach MsgRecv_MyInfo_All, which cannot set
		// the player up without that entry. Say so instead of opening creation.
		CLogWriter::Write("CharacterSelect: slot %d '%s' has no model, not entering with it", iIndex, m_InfoChrs[iIndex].szID.c_str());
	}
	else
	{
		s_pPlayer->m_InfoExt.iZoneInit = 0x01;
		s_pPlayer->m_InfoExt.iZoneCur = m_InfoChrs[iIndex].iZone;
		s_pPlayer->IDSet(-1, m_InfoChrs[iIndex].szID, 0xffffffff);
		CLogWriter::Write("CharacterSelect: entering with slot %d '%s' zone %d", iIndex, m_InfoChrs[iIndex].szID.c_str(), m_InfoChrs[iIndex].iZone);
		this->MsgSend_CharacterSelect();
	}
}
