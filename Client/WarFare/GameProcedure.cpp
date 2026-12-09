#include "resource.h"

#include "GameDef.h"
#include "GameEng.h"
#include "packetdef.h"
#include "LocalInput.h"
#include "APISocket.h"
#include "UIMessageBox.h"
#include "UIMessageBoxManager.h"
#include "UIManager.h"

#include "N3FXMgr.h"
#include "PlayerMyself.h"
#include "GameProcedure.h"
#include "GameProcLogIn.h"
//#include "GameProcStart.h"
#include "GameProcNationSelect.h"
#include "GameProcCharacterCreate.h"
#include "GameProcCharacterSelect.h"
#include "GameProcMain.h"
#include "GameProcOption.h"

#include "UILoading.h"
#include "UINotice.h"
#include "UIHelp.h"
#include "UIHotKeyDlg.h"
#include "UIChat.h"
#include "UIVarious.h"
#include "UIPartyOrForce.h"
#include "UIMessageWnd.h"
#include "UIEndingDisplay.h"

#include "N3UIEdit.h"
#include "N3UIString.h"
#include "LogWriter.h"
#include <string.h>
#include <ctype.h>
#include <stdio.h>
#include "N3SndObjStream.h"
#include "N3FXBundle.h"

#include "BitmapFile.h"
#include "Jpeg.h"
#include "JpegFile.h"

#include "MagicSkillMng.h"
#include "GameCursor.h"

#include "shared/Compression.h"

#ifdef _DEBUG
#undef THIS_FILE
static char THIS_FILE[]=__FILE__;
#endif

CN3SndObjStream*	CGameProcedure::s_pSnd_BGM = NULL;			
CLocalInput*		CGameProcedure::s_pLocalInput = NULL;		
CAPISocket*			CGameProcedure::s_pSocket = NULL;			
CAPISocket*			CGameProcedure::s_pSocketSub = NULL;		
CGameEng*			CGameProcedure::s_pEng = NULL;				
CN3FXMgr*			CGameProcedure::s_pFX = NULL;

CUIManager*			CGameProcedure::s_pUIMgr = NULL;			
CUILoading*			CGameProcedure::s_pUILoading = NULL;		
CUIMessageBoxManager*	CGameProcedure::s_pMsgBoxMgr = NULL;		
//bool				CGameProcedure::s_bUseSpeedHack = false;

CGameProcedure*				CGameProcedure::s_pProcPrev = NULL;
CGameProcedure*				CGameProcedure::s_pProcActive = NULL;

CGameProcLogIn*				CGameProcedure::s_pProcLogIn = NULL;
CGameProcNationSelect*		CGameProcedure::s_pProcNationSelect = NULL;
CGameProcCharacterCreate*	CGameProcedure::s_pProcCharacterCreate = NULL;
CGameProcCharacterSelect*	CGameProcedure::s_pProcCharacterSelect = NULL;
CGameProcMain*				CGameProcedure::s_pProcMain = NULL;
CGameProcOption*			CGameProcedure::s_pProcOption = NULL;
CGameCursor*				CGameProcedure::s_pGameCursor = NULL;

SDL_Cursor*	CGameProcedure::s_hCursorNormal    = NULL;
SDL_Cursor*	CGameProcedure::s_hCursorNormal1   = NULL;
SDL_Cursor*	CGameProcedure::s_hCursorClick     = NULL;
SDL_Cursor*	CGameProcedure::s_hCursorClick1    = NULL;
SDL_Cursor*	CGameProcedure::s_hCursorAttack    = NULL;
SDL_Cursor*	CGameProcedure::s_hCursorPreRepair = NULL;
SDL_Cursor*	CGameProcedure::s_hCursorNowRepair = NULL;

e_LogInClassification CGameProcedure::s_eLogInClassification; 
std::string	CGameProcedure::s_szAccount = ""; 
std::string	CGameProcedure::s_szPassWord = ""; 
std::string	CGameProcedure::s_szServer = ""; 
bool CGameProcedure::m_bCursorLocked = false;
SDL_Cursor*	CGameProcedure::m_hPrevGameCursor = NULL;
HWND CGameProcedure::s_hWndSubSocket = NULL; 
int	CGameProcedure::s_iChrSelectIndex = 0;
bool CGameProcedure::s_bNeedReportConnectionClosed = false; 
bool CGameProcedure::s_bWindowed = false; 
bool CGameProcedure::s_bKeyPress = false;	
bool CGameProcedure::s_bKeyPressed = false;

// NOTE: adding boolean to check if window has focus or not
bool CGameProcedure::s_bIsWindowInFocus = true;
// NOTE: added a bool for whether window has mouse focus or not
bool CGameProcedure::s_bWindowHasMouseFocus = true;

namespace
{
    const int DEBUG_OVERLAY_LINES = 9;
    std::string s_szDebugLines[DEBUG_OVERLAY_LINES];
    std::string s_szDebugErrorFile;
    int s_iDebugLineCount = 0;
    int s_iDebugLastWidth = 0;
    bool s_bDebugOverlayDirty = false;
    volatile bool s_bDebugOverlayReady = false;
    CN3UIString* s_pDebugText[DEBUG_OVERLAY_LINES + 1] = { NULL };
    CN3UIString* s_pDebugShadow[DEBUG_OVERLAY_LINES + 1] = { NULL };
    CRITICAL_SECTION s_csDebugOverlay;
    volatile bool s_bDebugOverlayCs = false;

    bool DebugOverlayIsError(const char* pszLine)
    {
        if (NULL == pszLine || 0 == pszLine[0]) return false;

        std::string szLower(pszLine);
        for (size_t i = 0; i < szLower.size(); ++i)
            szLower[i] = (char)tolower((unsigned char)szLower[i]);
        const char* psz = szLower.c_str();

        // Log lines that report a zero count are not errors.
        if (strstr(psz, "0 failed") || strstr(psz, "failed=0") ||
            strstr(psz, "0 error") || strstr(psz, "no error")) return false;

        // Known, harmless fallback for characters without an animation set.
        if (strstr(psz, "no animation control")) return false;

        static const char* s_szKeys[] = {
            "can't", "cannot", "could not", "failed",
            "error", "invalid", "unknown item", "not installed",
            "null", "missing", "unreadable", "out of range",
            "overflow", "underflow", "exception", "unhandled",
            "mesh name len 0", "fall back", "assert"
        };
        for (int i = 0; i < (int)(sizeof(s_szKeys) / sizeof(s_szKeys[0])); ++i)
        {
            if (strstr(psz, s_szKeys[i])) return true;
        }
        return false;
    }

    void DebugOverlayAppendFile(const std::string& szLine)
    {
        if (s_szDebugErrorFile.empty()) return;
        SYSTEMTIME st;
        ::GetLocalTime(&st);
        FILE* fp = fopen(s_szDebugErrorFile.c_str(), "ab");
        if (NULL == fp) return;
        fprintf(fp, "[%02d:%02d:%02d] %s\r\n", st.wHour, st.wMinute, st.wSecond, szLine.c_str());
        fclose(fp);
    }

    void DebugOverlaySink(const char* pszLine)
    {
        if (!s_bDebugOverlayReady || !s_bDebugOverlayCs) return;
        if (!DebugOverlayIsError(pszLine)) return;

        // CN3UIString drops text with bytes >= 0x80. Replace them here so a
        // Korean path does not hide the whole line.
        std::string szText;
        for (const char* p = pszLine; *p && szText.size() < 180; ++p)
        {
            unsigned char c = (unsigned char)*p;
            if ('\r' == c || '\n' == c || '\t' == c) szText += ' ';
            else if (c < 0x20 || c >= 0x7f) szText += '?';
            else szText += (char)c;
        }
        if (szText.empty()) return;

        ::EnterCriticalSection(&s_csDebugOverlay);
        for (int i = 0; i < s_iDebugLineCount; ++i)
        {
            if (s_szDebugLines[i] == szText)
            {
                ::LeaveCriticalSection(&s_csDebugOverlay);
                return;
            }
        }
        if (s_iDebugLineCount < DEBUG_OVERLAY_LINES)
        {
            s_szDebugLines[s_iDebugLineCount++] = szText;
        }
        else
        {
            for (int i = 1; i < DEBUG_OVERLAY_LINES; ++i)
                s_szDebugLines[i - 1] = s_szDebugLines[i];
            s_szDebugLines[DEBUG_OVERLAY_LINES - 1] = szText;
        }
        DebugOverlayAppendFile(szText);
        s_bDebugOverlayDirty = true;
        ::LeaveCriticalSection(&s_csDebugOverlay);
    }

    void DebugOverlayHeader(std::string& szOut)
    {
        SYSTEMTIME st;
        ::GetLocalTime(&st);
        char szHeader[160];
        sprintf(szHeader, "Knight Online client errors - %04d-%02d-%02d %02d:%02d:%02d\r\n\r\n",
            st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
        szOut += szHeader;
    }

    void DebugOverlayInit()
    {
        if (!s_bDebugOverlayCs)
        {
            ::InitializeCriticalSection(&s_csDebugOverlay);
            s_bDebugOverlayCs = true;
        }

        s_szDebugErrorFile = CN3Base::PathGet();
        if (!s_szDebugErrorFile.empty() &&
            s_szDebugErrorFile[s_szDebugErrorFile.size() - 1] != '\\' &&
            s_szDebugErrorFile[s_szDebugErrorFile.size() - 1] != '/')
            s_szDebugErrorFile += '\\';
        s_szDebugErrorFile += "debug_errors.txt";

        std::string szHeader;
        DebugOverlayHeader(szHeader);
        FILE* fp = fopen(s_szDebugErrorFile.c_str(), "wb");
        if (fp)
        {
            fputs(szHeader.c_str(), fp);
            fclose(fp);
        }

        s_bDebugOverlayReady = true;
        CLogWriter::SetSink(&DebugOverlaySink);
    }

    void DebugOverlayRelease()
    {
        CLogWriter::SetSink(NULL);
        s_bDebugOverlayReady = false;

        if (s_bDebugOverlayCs)
        {
            ::EnterCriticalSection(&s_csDebugOverlay);
            s_iDebugLineCount = 0;
            s_bDebugOverlayDirty = false;
            ::LeaveCriticalSection(&s_csDebugOverlay);
        }
        s_iDebugLastWidth = 0;

        for (int i = 0; i <= DEBUG_OVERLAY_LINES; ++i)
        {
            if (s_pDebugText[i]) { delete s_pDebugText[i]; s_pDebugText[i] = NULL; }
            if (s_pDebugShadow[i]) { delete s_pDebugShadow[i]; s_pDebugShadow[i] = NULL; }
        }
    }

    void DebugOverlayMakeLine(int i, D3DCOLOR crText)
    {
        s_pDebugShadow[i] = new CN3UIString();
        s_pDebugShadow[i]->Init(NULL);
        s_pDebugShadow[i]->SetStyle(UISTYLE_STRING_SINGLELINE | UISTYLE_STRING_ALIGNLEFT | UISTYLE_STRING_ALIGNTOP);
        s_pDebugShadow[i]->SetFont("Arial", 13, TRUE, FALSE);
        s_pDebugShadow[i]->SetColor(0xff000000);
        s_pDebugShadow[i]->SetVisible(false);

        s_pDebugText[i] = new CN3UIString();
        s_pDebugText[i]->Init(NULL);
        s_pDebugText[i]->SetStyle(UISTYLE_STRING_SINGLELINE | UISTYLE_STRING_ALIGNLEFT | UISTYLE_STRING_ALIGNTOP);
        s_pDebugText[i]->SetFont("Arial", 13, TRUE, FALSE);
        s_pDebugText[i]->SetColor(crText);
        s_pDebugText[i]->SetVisible(false);
    }

    void DebugOverlayRender()
    {
        if (!s_bDebugOverlayReady) return;

        if (NULL == s_pDebugText[0])
        {
            DebugOverlayMakeLine(0, 0xffffdd55);
            for (int i = 1; i <= DEBUG_OVERLAY_LINES; ++i)
                DebugOverlayMakeLine(i, 0xffff6060);
            CLogWriter::Write("debug overlay: %d message lines ready", DEBUG_OVERLAY_LINES);
            ::EnterCriticalSection(&s_csDebugOverlay);
            s_bDebugOverlayDirty = true;
            ::LeaveCriticalSection(&s_csDebugOverlay);
        }

        int iWidth = (int)CN3Base::s_CameraData.vp.Width;
        if (iWidth < 240) iWidth = 240;

        int iCount = 0;
        bool bDirty = false;
        std::string szLines[DEBUG_OVERLAY_LINES];
        ::EnterCriticalSection(&s_csDebugOverlay);
        iCount = s_iDebugLineCount;
        bDirty = s_bDebugOverlayDirty;
        if (bDirty)
        {
            for (int i = 0; i < iCount; ++i) szLines[i] = s_szDebugLines[i];
            s_bDebugOverlayDirty = false;
        }
        ::LeaveCriticalSection(&s_csDebugOverlay);

        if (iWidth != s_iDebugLastWidth)
        {
            s_iDebugLastWidth = iWidth;
            SIZE sizeText = { 0, 0 };
            int iLineHeight = 16;
            if (s_pDebugText[0]->GetTextExtent("Ag", 2, &sizeText) && sizeText.cy > 0)
                iLineHeight = (int)sizeText.cy + 2;
            for (int i = 0; i <= DEBUG_OVERLAY_LINES; ++i)
            {
                int y = 8 + i * iLineHeight;
                RECT rc = { 10, y, iWidth - 10, y + iLineHeight };
                RECT rcShadow = { 11, y + 1, iWidth - 9, y + iLineHeight + 1 };
                s_pDebugText[i]->SetRegion(rc);
                s_pDebugShadow[i]->SetRegion(rcShadow);
            }
        }

        if (bDirty)
        {
            for (int i = 0; i <= DEBUG_OVERLAY_LINES; ++i)
            {
                const char* psz = "";
                if (0 == i)
                {
                    if (iCount > 0) psz = "ERRORS  file: bin/Client/debug_errors.txt";
                }
                else if (i <= iCount)
                {
                    psz = szLines[i - 1].c_str();
                }
                s_pDebugText[i]->SetString(psz);
                s_pDebugShadow[i]->SetString(psz);
            }
        }

        for (int i = 0; i <= DEBUG_OVERLAY_LINES; ++i)
        {
            bool bShow = (0 == i ? iCount > 0 : i <= iCount);
            s_pDebugText[i]->SetVisible(bShow);
            s_pDebugShadow[i]->SetVisible(bShow);
            if (bShow)
            {
                s_pDebugShadow[i]->Render();
                s_pDebugText[i]->Render();
            }
        }
    }

    bool DebugOverlayCopy()
    {
        std::string szOut;
        int iCount = 0;

        ::EnterCriticalSection(&s_csDebugOverlay);
        iCount = s_iDebugLineCount;
        FILE* fp = fopen(s_szDebugErrorFile.c_str(), "rb");
        if (fp)
        {
            char szBuff[4096];
            size_t iRead = 0;
            while ((iRead = fread(szBuff, 1, sizeof(szBuff), fp)) > 0)
                szOut.append(szBuff, iRead);
            fclose(fp);
        }
        if (szOut.empty())
        {
            DebugOverlayHeader(szOut);
            if (iCount <= 0) szOut += "(no errors captured)\r\n";
            for (int i = 0; i < iCount; ++i)
            {
                szOut += "- ";
                szOut += s_szDebugLines[i];
                szOut += "\r\n";
            }
        }
        if (iCount <= 0) szOut += "No errors captured.\r\n";
        ::LeaveCriticalSection(&s_csDebugOverlay);

        szOut += "\r\nLog: ";
        szOut += CN3Base::PathGet();
        szOut += "KnightOnlineLog.txt\r\n";
        szOut += "File: ";
        szOut += s_szDebugErrorFile;
        szOut += "\r\n";

        bool bClipboard = false;
        if (::OpenClipboard(NULL))
        {
            ::EmptyClipboard();
            HGLOBAL hMem = ::GlobalAlloc(GMEM_MOVEABLE, szOut.size() + 1);
            if (hMem)
            {
                void* pMem = ::GlobalLock(hMem);
                if (pMem)
                {
                    memcpy(pMem, szOut.c_str(), szOut.size() + 1);
                    ::GlobalUnlock(hMem);
                    if (::SetClipboardData(CF_TEXT, hMem)) bClipboard = true;
                    else ::GlobalFree(hMem);
                }
                else
                {
                    ::GlobalFree(hMem);
                }
            }
            ::CloseClipboard();
        }

        CLogWriter::Write("debug overlay: clipboard copy %s", bClipboard ? "yes" : "no");
        return bClipboard;
    }
}

bool CGameProcedure::DebugCopyErrors()
{
    return DebugOverlayCopy();
}

CGameProcedure::CGameProcedure()
{
	m_bCursorLocked = false;
}

CGameProcedure::~CGameProcedure()
{
	m_bCursorLocked = false;
}

void CGameProcedure::Release()
{
	s_pUIMgr->SetFocusedUI(NULL);
}

void CGameProcedure::Init()
{
	s_pUIMgr->SetFocusedUI(NULL);
}

void CGameProcedure::StaticMemberInit(SDL_Window* pWindow)
{
	DebugOverlayInit();

#if _DEBUG 
	s_bWindowed = true;
#endif

#ifndef _DEBUG
	int iLangID = ::GetUserDefaultLangID();
	if(0x0404 == iLangID) 
	{
		s_bWindowed = true;		
		DEVMODE dm;
		dm.dmSize = sizeof(DEVMODE);
		dm.dmPelsWidth = CN3Base::s_Options.iViewWidth;
		dm.dmPelsHeight = CN3Base::s_Options.iViewHeight;
		dm.dmBitsPerPel = CN3Base::s_Options.iViewColorDepth;
		dm.dmFields = DM_BITSPERPEL | DM_PELSWIDTH | DM_PELSHEIGHT;
		::ChangeDisplaySettings(&dm, CDS_FULLSCREEN);
	}
#endif

	s_pEng = new CGameEng();
	if(false == s_pEng->Init(s_bWindowed, pWindow, CN3Base::s_Options.iViewWidth, CN3Base::s_Options.iViewHeight, CN3Base::s_Options.iViewColorDepth, TRUE)) exit(-1);	
	
	RECT rc;
	::GetClientRect(s_hWndBase, &rc);
	RECT rcTmp = rc; rcTmp.left = (rc.right - rc.left) / 2; rcTmp.bottom = rcTmp.top + 30;
	CN3UIEdit::CreateEditWindow(s_hWndBase, rcTmp);

	//s_hWndSubSocket = hWndSub;

	CGameBase::StaticMemberInit(); 
	s_pSocket = new CAPISocket();
	s_pSocketSub = new CAPISocket();

	SDL_Surface* pSurf0 = IMG_Load("Cursor\\cursor_normal.cur");//1
	SDL_Surface* pSurf1 = IMG_Load("Cursor\\cursor_normal1.cur");//2
	SDL_Surface* pSurf2 = IMG_Load("Cursor\\cursor_click.cur");//3
	SDL_Surface* pSurf3 = IMG_Load("Cursor\\cursor_click1.cur");//4
	SDL_Surface* pSurf4 = IMG_Load("Cursor\\cursor_attack.cur");//5
	SDL_Surface* pSurf5 = IMG_Load("Cursor\\repair0.cur");//6
	SDL_Surface* pSurf6 = IMG_Load("Cursor\\repair1.cur");//7
	SDL_Surface* pSurf7 = IMG_Load("Cursor\\WarFare.ico");//8

	// Cursor art is optional: a missing .cur must not abort startup.
	if(pSurf0 == NULL||pSurf1 == NULL||pSurf2 == NULL||pSurf3 == NULL||pSurf4 == NULL||pSurf5 == NULL||pSurf6 == NULL||pSurf7 == NULL) 
	{
		printf("WARNING: Unable to load cursor image (%s). Using default cursors.\n", IMG_GetError());
	}

	s_hCursorNormal    = pSurf0 ? SDL_CreateColorCursor(pSurf0, 0, 0) : NULL;
	s_hCursorNormal1   = pSurf1 ? SDL_CreateColorCursor(pSurf1, 0, 0) : NULL;
	s_hCursorClick     = pSurf2 ? SDL_CreateColorCursor(pSurf2, 0, 0) : NULL;
	s_hCursorClick1    = pSurf3 ? SDL_CreateColorCursor(pSurf3, 0, 0) : NULL;
	s_hCursorAttack    = pSurf4 ? SDL_CreateColorCursor(pSurf4, 0, 0) : NULL;
	s_hCursorPreRepair = pSurf5 ? SDL_CreateColorCursor(pSurf5, 0, 0) : NULL;
	s_hCursorNowRepair = pSurf6 ? SDL_CreateColorCursor(pSurf6, 0, 0) : NULL;

	if(s_hCursorNormal) SDL_SetCursor(s_hCursorNormal);
	if(pSurf7) SDL_SetWindowIcon(pWindow, pSurf7);

	if(pSurf0) SDL_FreeSurface(pSurf0);
	if(pSurf1) SDL_FreeSurface(pSurf1);
	if(pSurf2) SDL_FreeSurface(pSurf2);
	if(pSurf3) SDL_FreeSurface(pSurf3);
	if(pSurf4) SDL_FreeSurface(pSurf4);
	if(pSurf5) SDL_FreeSurface(pSurf5);
	if(pSurf6) SDL_FreeSurface(pSurf6);
	if(pSurf7) SDL_FreeSurface(pSurf7);

	s_pLocalInput = new CLocalInput();
	s_pLocalInput->Init(pWindow, FALSE); 

	if(CN3Base::s_Options.bSndEnable)
	{
			CN3Base::s_SndMgr.Init(s_hWndBase);
			CN3Base::s_SndMgr.SetDuplicated(CN3Base::s_Options.bSndDuplicated);
	}
	CN3FXBundle::SetEffectSndDistance(float(CN3Base::s_Options.iEffectSndDist));

	s_pFX = new CN3FXMgr();

	_TBL_TABLE_UI* pTblUI = file_Tbl_UI.Find(NATION_ELMORAD);
	if(pTblUI == NULL) 
	{
		printf("ERROR: UI table is NULL. (nation=%d, entries=%d, sizeof=%d, k1=%p, k2=%p)\n", (int)NATION_ELMORAD, (int)file_Tbl_UI.GetSize(), (int)sizeof(_TBL_TABLE_UI), (void*)file_Tbl_UI.Find(1), (void*)file_Tbl_UI.Find(2));
		// system("pause") waits for a keypress that a game window never delivers, so
		// a missing UI table froze the client with a black screen instead of
		// stopping. Nothing below can run without this table, so just exit.
		exit(-1);
	}

	s_pUIMgr = new CUIManager();
	s_pMsgBoxMgr = new CUIMessageBoxManager(); //MessageBox Manager

	CN3UIBase::EnableTooltip(pTblUI->Co_ToolTip_us);

	s_pProcLogIn			= new CGameProcLogIn();				
	s_pProcNationSelect		= new CGameProcNationSelect();		
	s_pProcCharacterSelect	= new CGameProcCharacterSelect();	
			s_pProcCharacterCreate	= new CGameProcCharacterCreate();	
	s_pProcMain				= new CGameProcMain();				
	s_pProcOption			= new CGameProcOption();					
}

void CGameProcedure::StaticMemberRelease()
{
	DebugOverlayRelease();

#ifndef _DEBUG
	int iLangID = ::GetUserDefaultLangID();
	if(0x0404 == iLangID) 
	{
		DEVMODE dm;
		::EnumDisplaySettings(NULL, ENUM_REGISTRY_SETTINGS, &dm);

		if(	dm.dmPelsWidth != CN3Base::s_Options.iViewWidth || 
			dm.dmPelsHeight != CN3Base::s_Options.iViewHeight || 
			dm.dmBitsPerPel != CN3Base::s_Options.iViewColorDepth)
		{
			dm.dmSize = sizeof(DEVMODE);
			dm.dmFields = DM_BITSPERPEL | DM_PELSWIDTH | DM_PELSHEIGHT;
			::ChangeDisplaySettings(&dm, CDS_FULLSCREEN);
		}
	}
#endif

	delete s_pSocket; s_pSocket = NULL; 
	delete s_pSocketSub; s_pSocketSub = NULL; 
	delete s_pFX; s_pFX = NULL;

	if(s_pPlayer)
	{
		int iRun = s_pPlayer->IsRunning(); 
		CGameProcedure::RegPutSetting("UserRun", &iRun, 4); 
	}
	
	if(s_pEng)
	{
		e_ViewPoint eVP = s_pEng->ViewPoint();
		CGameProcedure::RegPutSetting("CameraMode", &eVP, 4); 
	}

	if(s_pPlayer)
	{
		e_Nation eNation = s_pPlayer->m_InfoBase.eNation;
		_TBL_TABLE_UI* pTbl = file_Tbl_UI.Find(eNation);
		if(pTbl)
		{
			CUIEndingDisplay Credit;
			Credit.LoadFromFile(pTbl->Co_EndMessage_us);
			Credit.Render();
		}
	}

	if(s_pProcMain)
	{
		UIPostData_Write(UI_POST_WND_CHAT, s_pProcMain->m_pUIChatDlg);
		UIPostData_Write(UI_POST_WND_HOTKEY, s_pProcMain->m_pUIHotKeyDlg);
		UIPostData_Write(UI_POST_WND_HELP, s_pProcMain->m_pUIHelp);
		UIPostData_Write(UI_POST_WND_PARTY, s_pProcMain->m_pUIPartyOrForce);
		UIPostData_Write(UI_POST_WND_INFO, s_pProcMain->m_pUIMsgDlg);
	}

	delete s_pProcLogIn; s_pProcLogIn = NULL;
	delete s_pProcNationSelect; s_pProcNationSelect = NULL; 		
	delete s_pProcCharacterSelect; s_pProcCharacterSelect = NULL; 
	delete s_pProcCharacterCreate; s_pProcCharacterCreate = NULL; 	
	delete s_pProcMain; s_pProcMain = NULL; 						
	delete s_pProcOption; s_pProcOption = NULL; 					

	if(s_pUILoading) delete s_pUILoading; s_pUILoading = NULL;		
	if(s_pMsgBoxMgr) delete s_pMsgBoxMgr; s_pMsgBoxMgr = NULL;
	delete s_pUIMgr; s_pUIMgr = NULL;				

	/*delete s_pIME; s_pIME = NULL;*/
	delete s_pLocalInput; s_pLocalInput = NULL;
	delete s_pEng; s_pEng = NULL;

	if(s_pGameCursor) delete s_pGameCursor; s_pGameCursor = NULL;

	CGameBase::StaticMemberRelease();
}

void CGameProcedure::Tick()
{
	s_pLocalInput->Tick(); 
	if(s_pGameCursor) s_pGameCursor->Tick();

	ProcessUIKeyInput();

	uint32_t dwMouseFlags = s_pLocalInput->MouseGetFlag();
	POINT ptPrev = s_pLocalInput->MouseGetPosOld();
	POINT ptCur = s_pLocalInput->MouseGetPos();

	e_Nation eNation = (s_pPlayer ? s_pPlayer->m_InfoBase.eNation : NATION_ELMORAD);
	if(dwMouseFlags & MOUSE_LBCLICK) SDL_SetCursor(((NATION_ELMORAD == eNation) ? s_hCursorClick1 : s_hCursorClick));
	else if(dwMouseFlags & MOUSE_LBCLICKED) SDL_SetCursor(((NATION_ELMORAD == eNation) ? s_hCursorNormal1 : s_hCursorNormal));
	if(dwMouseFlags & MOUSE_RBCLICKED)
	{
		if(s_pPlayer && s_pPlayer->m_bAttackContinous && s_pProcActive == s_pProcMain)
			SDL_SetCursor(s_hCursorAttack);
		else
			SDL_SetCursor(((NATION_ELMORAD == eNation) ? s_hCursorNormal1 : s_hCursorNormal));
	}

	uint32_t dwRet = 0;
	dwRet = s_pMsgBoxMgr->MouseProcAndTick(dwMouseFlags, s_pLocalInput->MouseGetPos(), s_pLocalInput->MouseGetPosOld());

	if(0 == dwRet)
	{
		dwRet = s_pUIMgr->MouseProc(dwMouseFlags, ptCur, ptPrev);
		s_pUIMgr->Tick();
	}

	/*if((dwRet & UI_MOUSEPROC_CHILDDONESOMETHING) || (dwRet & UI_MOUSEPROC_DONESOMETHING))
		s_pLocalInput->MouseRemoveFlag(0xffMOUSE_LBCLICK | MOUSE_LBCLICKED | MOUSE_LBDBLCLK);*/

	s_pUIMgr->m_bDoneSomething = false;		
	if(dwRet != UI_MOUSEPROC_NONE)
		s_pUIMgr->m_bDoneSomething = true;		

	CN3Base::s_SndMgr.Tick(); // Sound Engine...

	if(s_pLocalInput->IsKeyPress(SDL_SCANCODE_KP_MINUS))
	{
		SYSTEMTIME st;
		::GetLocalTime(&st);
		char szFN[128] = "";
		sprintf(szFN, "%d_%d_%d_%d.%d.%d.ksc", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
		this->CaptureScreenAndSaveToFile(szFN);
	}

	while (s_pSocket && !s_pSocket->m_qRecvPkt.empty())
	{
		auto pkt = s_pSocket->m_qRecvPkt.front();

		if (!ProcessPacket(*pkt))
			CLogWriter::Write("Invalid Packet... (%d)", pkt->GetOpcode());

		delete pkt;
		s_pSocket->m_qRecvPkt.pop();
	}

	while (s_pSocketSub && !s_pSocketSub->m_qRecvPkt.empty())
	{
		auto pkt = s_pSocketSub->m_qRecvPkt.front();
		if (!ProcessPacket(*pkt))
			break;

		delete pkt;
		s_pSocketSub->m_qRecvPkt.pop();
	}
}

void CGameProcedure::Render()
{
	if(s_pUIMgr) s_pUIMgr->Render();
	s_pMsgBoxMgr->Render();
	if(s_pGameCursor) s_pGameCursor->Render();
	DebugOverlayRender();
}

void CGameProcedure::TickActive()
{
	if(s_pProcActive != s_pProcPrev)
	{
		if(s_pProcPrev) s_pProcPrev->Release();
		if(s_pProcActive) s_pProcActive->Init();

		s_pProcPrev = s_pProcActive;
	}

	if(s_pProcActive)	s_pProcActive->Tick();
}

void CGameProcedure::RenderActive()
{
//	if(s_pProcActive != s_pProcPrev) // ���ν����� �ٲ��..
//	{
//		if(s_pProcPrev) s_pProcPrev->Release();
//		if(s_pProcActive) s_pProcActive->Init();
//
//		s_pProcPrev = s_pProcActive;
//	}
//	else 
//	{
		if(s_pProcActive == s_pProcPrev) s_pProcActive->Render();
//	}
}

bool CGameProcedure::CaptureScreenAndSaveToFile(const std::string& szFN)
{
	/*if(szFN.empty()) return false;
	CJpegFile file;

	RECT wndRect;
	GetWindowRect(CN3Base::s_hWndBase, &wndRect);	
	HANDLE hDIB = file.CopyScreenToDIB(&wndRect);
	if(hDIB)
	{
		int nQuality = 90;
		char szBuf[256] = "";

		if(s_pPlayer->m_InfoBase.iAuthority == AUTHORITY_MANAGER)
			nQuality = 100;

		if(file.EncryptJPEG(hDIB, nQuality, szFN, szBuf) == TRUE)
		{
			printf("Screen Captue %s\n", szFN.c_str());
		}
		GlobalFree(hDIB);
	}*/
	
	return true;
/*
	int iW = CN3Base::s_CameraData.vp.Width;
	int iH = CN3Base::s_CameraData.vp.Height;

	bool bResult = false;
	LPDIRECT3DSURFACE8 lpDDSTmp = NULL;
	LPDIRECT3DSURFACE8 lpDDSBack = NULL;
	CN3Base::s_lpD3DDev->GetBackBuffer(0, D3DBACKBUFFER_TYPE_MONO, &lpDDSBack);
	if(lpDDSBack)
	{
		CN3Base::s_lpD3DDev->CreateImageSurface(iW, iH, D3DFMT_X8R8G8B8, &lpDDSTmp);
		if(lpDDSTmp)
		{
			HRESULT rval = D3DXLoadSurfaceFromSurface(lpDDSTmp, NULL, NULL, lpDDSBack, NULL, NULL, D3DX_FILTER_NONE, 0);
//			HRESULT rval = s_lpD3DDev->CopyRects(lpDDSBack, NULL, 0, lpDDSTmp, NULL);
//			char szErr[256];
//			::D3DXGetErrorString(rval, szErr, 256);

			if(D3D_OK == rval)
			{
				D3DLOCKED_RECT LR;
				if(D3D_OK == lpDDSTmp->LockRect(&LR, NULL, 0))
				{
//					std::vector<uint8_t> buff(iW * iH * 3, 0);
					CBitMapFile bmf;
					bmf.Create(iW, iH);

					for(int y = 0; y < iH; y++)
					{
						uint8_t* pPS = ((uint8_t*)LR.pBits) + LR.Pitch * y;
//						uint8_t* pPD = (uint8_t*)(&(buff[y * (iW * 3)]));
						uint8_t* pPD = (uint8_t*)(bmf.Pixels(0, y));

						for(int x = 0; x < iW; x++, pPS += 4, pPD +=3 )
						{
							pPD[0] = pPS[0];
							pPD[1] = pPS[1];
							pPD[2] = pPS[2];
						}
					}
					lpDDSTmp->UnlockRect();

//					CJpeg jpg;
//					jpg.SaveJPG(szFN.c_str(), iW, iH, &(buff[0]));
					bmf.SaveToFile(szFN.c_str());
				}
			}
			
			lpDDSTmp->Release();
			lpDDSTmp = NULL;
		}


		lpDDSBack->Release();
		lpDDSBack = NULL;
	}

	return bResult;
*/
}

// Name the screen a procedure switch lands on: a player reporting "the wrong
// screen keeps showing" can then be checked against what the client did.
static const char* ProcName(CGameProcedure* pProc)
{
	if(pProc == (CGameProcedure*)CGameProcedure::s_pProcLogIn) return "login";
	if(pProc == (CGameProcedure*)CGameProcedure::s_pProcNationSelect) return "nation-select";
	if(pProc == (CGameProcedure*)CGameProcedure::s_pProcCharacterSelect) return "character-select";
	if(pProc == (CGameProcedure*)CGameProcedure::s_pProcCharacterCreate) return "character-create";
	if(pProc == (CGameProcedure*)CGameProcedure::s_pProcMain) return "main";
	if(pProc == (CGameProcedure*)CGameProcedure::s_pProcOption) return "option";
	return "unknown";
}

void CGameProcedure::ProcActiveSet(CGameProcedure *pProc)
{
	if(NULL == pProc || s_pProcActive == pProc) return;

	if(s_pUIMgr) s_pUIMgr->EnableOperationSet(true); 
	CGameProcedure::MessageBoxClose(-1); 

	CGameProcedure* pPrev = s_pProcActive;
	s_pProcPrev = s_pProcActive; 
	s_pProcActive = pProc;

	CLogWriter::Write("Procedure: %s -> %s", ProcName(pPrev), ProcName(pProc));
}

void CGameProcedure::ReConnect()
{
	s_bNeedReportConnectionClosed = false; 
	CGameProcedure::s_pSocket->ReConnect();
	s_bNeedReportConnectionClosed = true; 
}

std::string CGameProcedure::MessageBoxPost(const std::string& szMsg, const std::string& szTitle, int iStyle, e_Behavior eBehavior)
{
	return s_pMsgBoxMgr->MessageBoxPost(szMsg, szTitle, iStyle, eBehavior);
}

void CGameProcedure::MessageBoxClose(const std::string& szMsg)
{
	s_pMsgBoxMgr->MessageBoxClose(szMsg);
}

void CGameProcedure::MessageBoxClose(int iMsgBoxIndex)
{
	if( iMsgBoxIndex == -1 )
		s_pMsgBoxMgr->MessageBoxCloseAll();
}


bool CGameProcedure::RegPutSetting( const char *ValueName, void *pValueData, long length )
{
	HKEY	hKey;

	if ( RegOpenKey( HKEY_CURRENT_USER, GetStrRegKeySetting().c_str(), &hKey ) != ERROR_SUCCESS ) 
	{
		if ( RegCreateKey( HKEY_CURRENT_USER, GetStrRegKeySetting().c_str(), &hKey ) != ERROR_SUCCESS )
		{
			__ASSERT(0, "Registry Create Failed!!!");
			return false;
		}
		if(RegOpenKey( HKEY_CURRENT_USER, GetStrRegKeySetting().c_str(), &hKey ) != ERROR_SUCCESS ) 
		{
			__ASSERT(0, "Registry Open Failed!!!");
			return false;
		}
	}

	// set the value
	if ( RegSetValueEx( hKey, ValueName, 0, REG_BINARY, (const uint8_t *)pValueData, length ) != ERROR_SUCCESS )
	{
		__ASSERT(0, "Registry Write Failed!!!");
		RegCloseKey( hKey );
		return false;
	}

	if ( RegCloseKey( hKey ) != ERROR_SUCCESS ) 
	{
		__ASSERT(0, "Registry Close Failed!!!");
		return false;
	}

	return true;
}

bool CGameProcedure::RegGetSetting( const char *ValueName, void *pValueData, long length)
{
	HKEY	hKey;
	DWORD	Type;
	DWORD	len;

	len = length;

	if ( RegOpenKey( HKEY_CURRENT_USER, GetStrRegKeySetting().c_str(), &hKey ) != ERROR_SUCCESS ) 
	{
//		__ASSERT(0, "Registry Open Failed!!!");
		return false;
	}

	// get the value
	if ( RegQueryValueEx( hKey, ValueName, NULL, &Type, (uint8_t *)pValueData, &len ) != ERROR_SUCCESS )
	{
//		__ASSERT(0, "Registry Query Failed!!!");
		RegCloseKey( hKey );
		return false;
	}

	if ( RegCloseKey( hKey ) != ERROR_SUCCESS ) 
	{
//		__ASSERT(0, "Registry Close Failed!!!");
		return false;
	}

	return true;
}

void CGameProcedure::UIPostData_Write(const std::string& szKey, CN3UIBase* pUI)
{
	if(szKey.empty() || NULL == pUI) return;

	__WndInfo WI;
	lstrcpyn(WI.szName, szKey.c_str(), 16);
	WI.bVisible = pUI->IsVisible();
	WI.ptPosition = pUI->GetPos();

	RegPutSetting(WI.szName, &WI, sizeof(__WndInfo) );
}

void CGameProcedure::UIPostData_Read(const std::string& szKey, CN3UIBase* pUI, int iDefaultX, int	 iDefaultY)
{
	if(szKey.empty() || NULL == pUI) return;

	__WndInfo WI;
	WI.ptPosition.x = iDefaultX;
	WI.ptPosition.y = iDefaultY;
	if(false == RegGetSetting(szKey.c_str(), &WI, sizeof(__WndInfo))) WI.bVisible = true; // �⺻ �����Ͱ� ������ ������ ���̰� �Ѵ�..

	RECT rc = pUI->GetRegion();

	if (WI.ptPosition.x < 0) WI.ptPosition.x = 0;
	if (WI.ptPosition.x + (rc.right - rc.left) > (int)s_CameraData.vp.Width)
		WI.ptPosition.x = s_CameraData.vp.Width - (rc.right - rc.left);
	if (WI.ptPosition.y < 0) WI.ptPosition.y = 0;
	if (WI.ptPosition.y + (rc.bottom - rc.top) >(int)s_CameraData.vp.Height)
		WI.ptPosition.y = s_CameraData.vp.Height - (rc.bottom - rc.top);

	pUI->SetVisible(WI.bVisible);
	if(0 == WI.ptPosition.x && 0 == WI.ptPosition.y)
		pUI->SetPos(iDefaultX, iDefaultY);
	else pUI->SetPos(WI.ptPosition.x, WI.ptPosition.y);
}

void CGameProcedure::SetGameCursor(SDL_Cursor* hCursor, bool bLocked)
{
	if(s_pGameCursor)
	{
		e_Cursor eCursor = CURSOR_KA_NORMAL;

		if(hCursor == s_hCursorNormal)
			eCursor = CURSOR_KA_NORMAL;
		else if(hCursor == s_hCursorNormal1)
			eCursor = CURSOR_EL_NORMAL;
		else if(hCursor == s_hCursorClick)
			eCursor = CURSOR_KA_CLICK;
		else if(hCursor == s_hCursorClick1)
			eCursor = CURSOR_EL_CLICK;
		else if(hCursor == s_hCursorAttack)
			eCursor = CURSOR_ATTACK;
		else if(hCursor == s_hCursorPreRepair)
			eCursor = CURSOR_PRE_REPAIR;
		else if(hCursor == s_hCursorNowRepair)
			eCursor = CURSOR_NOW_REPAIR;
		else if(hCursor == NULL)
			eCursor = CURSOR_UNKNOWN;

		SetGameCursor(eCursor, bLocked);

		if ((!m_bCursorLocked) && bLocked)
		{
			m_bCursorLocked = true;
		}
	}
	else
	{
		if ((m_bCursorLocked) && (!bLocked) ) 
			return;

		else if (((m_bCursorLocked) && bLocked) || ((!m_bCursorLocked) && !bLocked))
		{
			SDL_SetCursor(hCursor);
			return;
		}
		else if ((!m_bCursorLocked) && bLocked)
		{
			m_hPrevGameCursor = SDL_GetCursor();
			m_bCursorLocked = true;
			SDL_SetCursor(hCursor);
		}
	}
}

void CGameProcedure::SetGameCursor(e_Cursor eCursor, bool bLocked)
{
	if(s_pGameCursor == NULL) return;
	s_pGameCursor->SetGameCursor(eCursor, bLocked);
}

void CGameProcedure::RestoreGameCursor()
{
	if(s_pGameCursor)
	{
		if (m_bCursorLocked) 
			m_bCursorLocked = false;

		if(s_pGameCursor) s_pGameCursor->RestoreGameCursor();
	}
	else
	{
		if (m_bCursorLocked) 
			m_bCursorLocked = false;

		SDL_SetCursor(m_hPrevGameCursor);	
	}
}

std::string CGameProcedure::GetStrRegKeySetting()
{
	char szBuff[256];
	sprintf(szBuff, "Software\\KnightOnline\\%s_%s_%d", s_szAccount.c_str(), s_szServer.c_str(), s_iChrSelectIndex);
	return szBuff;
}

bool CGameProcedure::ProcessPacket(Packet& pkt)
{
	int iCmd = pkt.read<uint8_t>();
	switch ( iCmd )										
	{
		case WIZ_COMPRESS_PACKET:
			this->MsgRecv_CompressedPacket(pkt);
			return true;

		case WIZ_VERSION_CHECK: 
			this->MsgRecv_VersionCheck(pkt); 
			return true;

		case WIZ_LOGIN:
			this->MsgRecv_GameServerLogIn(pkt);
			return true;

		case WIZ_SERVER_CHANGE:			
		{
			int iLen = 0;
			std::string szName, szIP;
			iLen = pkt.read<int16_t>();
			/*pkt.readString(szName, iLen);*/
			iLen = pkt.read<int16_t>(); 
			pkt.readString(szIP, iLen);
			uint32_t dwPort = pkt.read<int16_t>();
			s_pPlayer->m_InfoExt.iZoneInit = pkt.read<uint8_t>();
			s_pPlayer->m_InfoExt.iZoneCur = pkt.read<uint8_t>();
			int iVictoryNation = pkt.read<uint8_t>();
			CGameProcedure::LoadingUIChange(iVictoryNation);
			s_bNeedReportConnectionClosed = false; 
			s_pSocket->Disconnect(); 
			Sleep(2000); 
			int iErr = s_pSocket->Connect(s_hWndBase, szIP.c_str(), dwPort);
			s_bNeedReportConnectionClosed = true; 

			if(iErr) this->ReportServerConnectionFailed("Current Zone", iErr, true); 
			else
			{
				this->MsgSend_VersionCheck(); 
			}
		}
		return true;

		case WIZ_SEL_CHAR:
		{
			this->MsgRecv_CharacterSelect(pkt);
		}
		return true;
	}

	return false;
}

void CGameProcedure::ReportServerConnectionFailed(const std::string& szServerName, int iErrCode, bool bNeedQuitGame)
{
	char szErr[256];
	std::string szFmt;
	::_LoadStringFromResource(IDS_FMT_CONNECT_ERROR, szFmt);
	sprintf(szErr, szFmt.c_str(), szServerName.c_str(), iErrCode);
	
	e_Behavior eBehavior = ((bNeedQuitGame) ? BEHAVIOR_EXIT : BEHAVIOR_NOTHING);
	CGameProcedure::MessageBoxPost(szErr, "", MB_OK, eBehavior);
	return;
}

void CGameProcedure::ReportServerConnectionClosed(bool bNeedQuitGame)
{
	if(!s_bNeedReportConnectionClosed) return;

	std::string szMsg;
	::_LoadStringFromResource(IDS_CONNECTION_CLOSED, szMsg);
	e_Behavior eBehavior = ((bNeedQuitGame) ? BEHAVIOR_EXIT : BEHAVIOR_NOTHING);
	CGameProcedure::MessageBoxPost(szMsg, "", MB_OK, eBehavior);

	if(s_pPlayer)
	{
		__Vector3 vPos = s_pPlayer->Position();
		CLogWriter::Write("Socket Closed... Zone(%d) Pos(%.1f, %.1f, %.1f) Exp(%d)", s_pPlayer->m_InfoExt.iZoneCur, vPos.x, vPos.y, vPos.z, s_pPlayer->m_InfoExt.iExp);
	}
	else
	{
		CLogWriter::Write("Socket Closed...");
	}

	if(s_pSocket) s_pSocket->Release();
}

void CGameProcedure::ReportDebugStringAndSendToServer(const std::string& szDebug)
{
	if(szDebug.empty()) return;

	CLogWriter::Write(szDebug.c_str());

	if(s_pSocket && s_pSocket->IsConnected())
	{
		int iLen = szDebug.size();
		std::vector<uint8_t> buffer;	
		buffer.assign(iLen + 4, 0x00);
		int iOffset=0;												
		s_pSocket->MP_AddByte(&(buffer[0]), iOffset, WIZ_DEBUG_STRING_PACKET);
		s_pSocket->MP_AddShort(&(buffer[0]), iOffset, iLen);
		s_pSocket->MP_AddString(&(buffer[0]), iOffset, szDebug);
		s_pSocket->Send(&(buffer[0]), iOffset);				
	}
}

void CGameProcedure::MsgSend_GameServerLogIn()
{
	uint8_t byBuff[128];										
	int iOffset = 0;										

	CAPISocket::MP_AddByte(byBuff, iOffset, WIZ_LOGIN);	
	CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)s_szAccount.size());	
	CAPISocket::MP_AddString(byBuff, iOffset, s_szAccount);			
	CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)s_szPassWord.size());	
	CAPISocket::MP_AddString(byBuff, iOffset, s_szPassWord);			
	s_pSocket->Send(byBuff, iOffset);								
}

void CGameProcedure::MsgSend_VersionCheck() // virtual
{
	// Version Check
	int iOffset = 0;
	uint8_t byBuffs[4];
	CAPISocket::MP_AddByte(byBuffs, iOffset, WIZ_VERSION_CHECK);				
	s_pSocket->Send(byBuffs, iOffset);	

#ifdef _CRYPTION
	s_pSocket->m_bEnableSend = FALSE;
#endif
}

void CGameProcedure::MsgSend_CharacterSelect()
{
	uint8_t byBuff[64];
	int iOffset = 0;
	CAPISocket::MP_AddByte(byBuff, iOffset, WIZ_SEL_CHAR);				
	CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)s_szAccount.size());				
	CAPISocket::MP_AddString(byBuff, iOffset, s_szAccount);						
	CAPISocket::MP_AddShort(byBuff, iOffset, (int16_t)s_pPlayer->IDString().size());		
	CAPISocket::MP_AddString(byBuff, iOffset, s_pPlayer->IDString());			
	CAPISocket::MP_AddByte(byBuff, iOffset, s_pPlayer->m_InfoExt.iZoneInit);	
	CAPISocket::MP_AddByte(byBuff, iOffset, s_pPlayer->m_InfoExt.iZoneCur);		
	s_pSocket->Send(byBuff, iOffset);

	CLogWriter::Write("MsgSend_CharacterSelect - name(%s) zone(%d)",s_pPlayer->IDString().c_str(), s_pPlayer->m_InfoExt.iZoneCur);
}

void CGameProcedure::MsgRecv_CompressedPacket(Packet& pkt)
{
	uint16_t compressedLength = pkt.read<uint16_t>();
	uint16_t originalLength = pkt.read<uint16_t>();
	uint32_t crc = pkt.read<uint32_t>();

	if(pkt.rpos() > pkt.size() || (pkt.size() - pkt.rpos()) < compressedLength)
	{
		CLogWriter::Write("MsgRecv_CompressedPacket - short packet: need %d compressed bytes, have %d",
			(int)compressedLength, (int)(pkt.rpos() > pkt.size() ? 0 : pkt.size() - pkt.rpos()));
		return;
	}

	uint8_t * decompressedBuffer = Compression::DecompressWithCRC32(pkt.contents() + pkt.rpos(), compressedLength, originalLength, crc);
	if (decompressedBuffer == NULL)
		return;

	Packet decompressedPkt;
	decompressedPkt.append(decompressedBuffer, originalLength);
	delete[] decompressedBuffer;

	ProcessPacket(decompressedPkt);
}

int CGameProcedure::MsgRecv_VersionCheck(Packet& pkt) // virtual
{
	int iVersion = pkt.read<int16_t>();
#ifdef _CRYPTION
	uint64_t iPublicKey = pkt.read<uint64_t>();
	CAPISocket::InitCrypt(iPublicKey);
	s_pSocket->m_bEnableSend = TRUE;
#endif

	if(iVersion != CURRENT_VERSION)
	{
		char szErr[256];

		int iLangID = ::GetUserDefaultLangID();
		if(0x0404 == iLangID)// Taiwan Language
		{
			std::string szFmt;
			::_LoadStringFromResource(IDS_VERSION_CONFIRM_TW, szFmt);
			CGameProcedure::MessageBoxPost(szFmt, "", MB_OK, BEHAVIOR_EXIT);
		}
		else
		{
			std::string szFmt;
			::_LoadStringFromResource(IDS_VERSION_CONFIRM, szFmt);
			sprintf(szErr, szFmt.c_str(), CURRENT_VERSION / 1000.0f, iVersion / 1000.0f);
			CGameProcedure::MessageBoxPost(szErr, "", MB_OK, BEHAVIOR_EXIT);
		}
	}
	return iVersion;
}

int CGameProcedure::MsgRecv_GameServerLogIn(Packet& pkt) 
{
	int iNation = pkt.read<uint8_t>();
	return iNation;
}

bool CGameProcedure::MsgRecv_CharacterSelect(Packet& pkt) // virtual
{
	int iResult = pkt.read<uint8_t>();
	if(1 == iResult) 
	{
		int iZoneCur = pkt.read<uint8_t>();
		float fX = (pkt.read<uint16_t>())/10.0f;
		float fZ = (pkt.read<uint16_t>())/10.0f;
		float fY = (pkt.read<int16_t>())/10.0f;

		int iVictoryNation = pkt.read<uint8_t>();
		CGameProcedure::LoadingUIChange(iVictoryNation);

		// The server sends the ZONE_INFO id (21 = Moradon). The x10 mapping
		// belonged to the older 1.264-era zone numbering, but the shipped
		// Zones.tbl is keyed by the plain id, so scaling it made InitZone look up
		// zone 210 and fail with "can't find zone data". Only scale it when the
		// table does not know the plain id.
		int iZoneWire = iZoneCur;
		if(CGameBase::file_Tbl_Zones.Find(iZoneCur) == NULL
			&& CGameBase::file_Tbl_Zones.Find(10*iZoneCur) != NULL)
		{
			iZoneCur = 10*iZoneCur;
		}
		s_pPlayer->m_InfoExt.iZoneCur = iZoneCur;
		s_pPlayer->PositionSet(__Vector3(fX, fY, fZ), true);

		CLogWriter::Write("MsgRecv_CharacterSelect - name(%s) zone(%d -> %d)", s_pPlayer->m_InfoBase.szID.c_str(), iZoneWire, iZoneCur);
		return true;
	}
	else 
	{
		CLogWriter::Write("MsgRecv_CharacterSelect - failed(%d)", iResult);
		return false;
	}
}

void CGameProcedure::ProcessUIKeyInput(bool bEnable)
{
	s_bKeyPressed	= false;
	if(!bEnable)
	{
		if(s_bKeyPress)
		{
			for(int i = 0; i < NUMDIKEYS; i++)
			{
				if(s_pLocalInput->IsKeyPressed(i))
				{
					if(!s_bKeyPressed) s_bKeyPress = false;
					break;
				}
			}
		}
		return;
	}

	CN3UIBase* pMsgBox = s_pMsgBoxMgr->GetFocusMsgBox();
	CN3UIBase* pUIFocus = s_pUIMgr->GetFocusedUI();

	if(pMsgBox && pMsgBox->IsVisible())
	{
		for(int i = 0; i < NUMDIKEYS; i++)
		{
			if(s_pLocalInput->IsKeyPress(i))
				s_bKeyPress |= pMsgBox->OnKeyPress(i);
			if(s_pLocalInput->IsKeyPressed(i))
				s_bKeyPressed |= pMsgBox->OnKeyPressed(i);
		}
	}
	else if(pUIFocus && pUIFocus->IsVisible())
	{
		for(int i = 0; i < NUMDIKEYS; i++)
		{
			if(s_pLocalInput->IsKeyPress(i))
			{
				if(pUIFocus->m_pChildUI && pUIFocus->m_pChildUI->IsVisible())
					s_bKeyPress |= pUIFocus->m_pChildUI->OnKeyPress(i);
				else
					s_bKeyPress |= pUIFocus->OnKeyPress(i);
			}
			if(s_pLocalInput->IsKeyPressed(i))
			{
				if(pUIFocus->m_pChildUI && pUIFocus->m_pChildUI->IsVisible())
					s_bKeyPressed |= pUIFocus->m_pChildUI->OnKeyPressed(i);
				else
					s_bKeyPressed |= pUIFocus->OnKeyPressed(i);
			}
		}
	}

	if(s_bKeyPress)
	{
		for(int i = 0; i < NUMDIKEYS; i++)
		{
			if(s_pLocalInput->IsKeyPressed(i))
			{
				if(!s_bKeyPressed) s_bKeyPress = false;
				break;
			}
		}
	}
}

bool CGameProcedure::IsUIKeyOperated()
{
	if (!s_bKeyPress && !s_bKeyPressed)
		return false;

	return true;
}

void CGameProcedure::LoadingUIChange(int iVictoryNation)
{
	if(s_pPlayer->m_InfoExt.iVictoryNation == iVictoryNation)
		return;

	s_pPlayer->m_InfoExt.iVictoryNation = iVictoryNation;

	std::string szLoading;
	if (s_pUILoading) delete s_pUILoading; s_pUILoading = NULL;

	s_pUILoading = new CUILoading();
	__ASSERT(s_pUILoading, "�ε�ȭ�� ���� ����");
	if(s_pUILoading == NULL) return;

	_TBL_TABLE_UI* pTblUI = file_Tbl_UI.Find(NATION_ELMORAD);
	__ASSERT(pTblUI, "�⺻ UI �� �����ϴ�.");
	if(pTblUI == NULL) return;

	switch(iVictoryNation)
	{
	case VICTORY_ABSENCE:
		szLoading = pTblUI->Co_Loading_us;
		break;
	case VICTORY_ELMORAD:
		szLoading = pTblUI->Co_Elmorad_loading_us;
		break;
	case VICTORY_KARUS:
		szLoading = pTblUI->Co_Karus_loading_us;
		break;
	default:
		szLoading = pTblUI->Co_Loading_us;
		break;
	}

	printf("Loading UIF : %s\n", szLoading.c_str());
	s_pUILoading->LoadFromFile(szLoading);
}
