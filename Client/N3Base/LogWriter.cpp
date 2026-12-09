#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include "N3Base.h"
#include "LogWriter.h"

#ifdef _DEBUG
#undef THIS_FILE
static char THIS_FILE[]=__FILE__;
#endif


//HANDLE CLogWriter::s_hFile = NULL;
std::string CLogWriter::s_szFileName = "";
CLogWriterSink s_pfnSink = NULL;

namespace
{
	// One handle for the whole session. The old code opened and closed the file
	// on every line with dwShareMode == 0, so two threads logging at once made
	// one of them fail and fall back to CREATE_ALWAYS, which truncated the log
	// in the middle of a session - exactly how a crash report ended up without
	// the lines that led to it.
	HANDLE s_hFile = INVALID_HANDLE_VALUE;
	CRITICAL_SECTION s_cs;
	volatile LONG s_lLockState = 0;	// 0 = not built, 1 = building, 2 = ready

	void LockLog()
	{
		if(0 == ::InterlockedCompareExchange(&s_lLockState, 1, 0))
		{
			::InitializeCriticalSection(&s_cs);
			::InterlockedExchange(&s_lLockState, 2);
		}
		while(2 != ::InterlockedCompareExchange(&s_lLockState, 2, 2)) ::Sleep(0);
		::EnterCriticalSection(&s_cs);
	}
	void UnlockLog()	{ ::LeaveCriticalSection(&s_cs); }

	const DWORD MAX_LOG_SIZE = 8 * 1024 * 1024;	// rotate instead of deleting when it grows past this

	void WriteRaw(const char* pszText, int iLength)
	{
		if(INVALID_HANDLE_VALUE == s_hFile || NULL == pszText || iLength <= 0) return;
		DWORD dwRWC = 0;
		::SetFilePointer(s_hFile, 0, NULL, FILE_END);
		::WriteFile(s_hFile, pszText, (DWORD)iLength, &dwRWC, NULL);
	}
}

CLogWriter::CLogWriter()
{
}

CLogWriter::~CLogWriter()
{
}

void CLogWriter::SetSink(CLogWriterSink pfnSink)
{
	s_pfnSink = pfnSink;
}

void CLogWriter::Open(const std::string& szFN)
{
//	if(s_hFile || szFN.empty()) return;
	if(szFN.empty()) return;

	LockLog();

	s_szFileName = szFN;

	if(INVALID_HANDLE_VALUE != s_hFile)
	{
		::CloseHandle(s_hFile);
		s_hFile = INVALID_HANDLE_VALUE;
	}

	// Keep the previous session instead of throwing it away, so a crash report
	// survives the restart that follows it.
	WIN32_FILE_ATTRIBUTE_DATA fad = { 0 };
	if(::GetFileAttributesEx(s_szFileName.c_str(), GetFileExInfoStandard, &fad))
	{
		ULARGE_INTEGER size;
		size.HighPart = fad.nFileSizeHigh;
		size.LowPart = fad.nFileSizeLow;
		if(size.QuadPart > MAX_LOG_SIZE)
		{
			std::string szPrev = s_szFileName + ".prev.txt";
			::MoveFileEx(s_szFileName.c_str(), szPrev.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
		}
	}

	s_hFile = ::CreateFile(s_szFileName.c_str(), GENERIC_WRITE,
		FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
		OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);

	if(INVALID_HANDLE_VALUE == s_hFile) { UnlockLog(); return; }

	::SetFilePointer(s_hFile, 0, NULL, FILE_END);

	char szBuff[256];
	SYSTEMTIME time;
	GetLocalTime(&time);

	_snprintf_s(szBuff, sizeof(szBuff), _TRUNCATE, "---------------------------------------------------------------------------\r\n");
	WriteRaw(szBuff, (int)strlen(szBuff));

	_snprintf_s(szBuff, sizeof(szBuff), _TRUNCATE, "// Begin writing log... [%.2d/%.2d %.2d:%.2d]\r\n", time.wMonth, time.wDay, time.wHour, time.wMinute);
	WriteRaw(szBuff, (int)strlen(szBuff));

	UnlockLog();
}

void CLogWriter::Close()
{
	LockLog();

	if(INVALID_HANDLE_VALUE != s_hFile)
	{
		char szBuff[256];
		SYSTEMTIME time;
		GetLocalTime(&time);

		_snprintf_s(szBuff, sizeof(szBuff), _TRUNCATE, "// End writing log... [%.2d/%.2d %.2d:%.2d]\r\n", time.wMonth, time.wDay, time.wHour, time.wMinute);
		WriteRaw(szBuff, (int)strlen(szBuff));

		_snprintf_s(szBuff, sizeof(szBuff), _TRUNCATE, "---------------------------------------------------------------------------\r\n");
		WriteRaw(szBuff, (int)strlen(szBuff));

		::CloseHandle(s_hFile);
		s_hFile = INVALID_HANDLE_VALUE;
	}

	UnlockLog();
}

void CLogWriter::Write(const char *lpszFormat, ...)
{
	if(s_szFileName.empty() || NULL == lpszFormat) return;

	// One bounded buffer per call instead of two static 1 KB buffers joined
	// with lstrcat: the old code could overrun them with a long path.
	char szBody[1024] = { 0 };
	va_list argList;
	va_start(argList, lpszFormat);
	_vsnprintf_s(szBody, sizeof(szBody), _TRUNCATE, lpszFormat, argList);
	va_end(argList);

	// Send the formatted body to the in-game debug panel, if one is
	// registered. The sink must not call Write() again.
	CLogWriterSink pfnSink = s_pfnSink;
	if (pfnSink) pfnSink(szBody);

	SYSTEMTIME time;
	GetLocalTime(&time);

	char szLine[1152];
	_snprintf_s(szLine, sizeof(szLine), _TRUNCATE, "    [%.2d:%.2d:%.2d] %s\r\n", time.wHour, time.wMinute, time.wSecond, szBody);

	LockLog();
	WriteRaw(szLine, (int)strlen(szLine));
	UnlockLog();
}
