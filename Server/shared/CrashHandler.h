#pragma once

// In-process crash reporting for every Knight Online binary.
//
// The unhandled-exception filter writes a minidump (open it in Visual Studio or
// WinDbg) and a small text report. std::terminate, pure virtual calls and bad
// CRT parameters write the same report, so an abort is no longer silent.
//
// WER LocalDumps is a second, OS-level net for crashes that the in-process
// handler cannot catch (for example a crash inside the dump writer itself).
// tools/enable-wer-dumps.ps1 configures it.
//
// Dumps go to <exe folder>\CrashDumps. If that folder cannot be created, they
// go to %TEMP%\KnightOnline_CrashDumps.
//
// Set KO_CRASH_FULL_DUMP=1 before starting a server to include all process
// memory in the dump. The default is smaller and faster.

#ifndef KO_CRASH_HANDLER_H
#define KO_CRASH_HANDLER_H

#include <windows.h>
#include <dbghelp.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include <algorithm>
#include <signal.h>
#include <exception>

#pragma comment(lib, "dbghelp.lib")

namespace KoCrash
{
	static char s_szAppName[64] = "KnightOnline";
	static char s_szDumpDir[MAX_PATH] = { 0 };
	static volatile LONG s_lHandling = 0;

	inline void CopyText(char* pszDst, size_t iDstSize, const char* pszSrc)
	{
		if (NULL == pszDst || 0 == iDstSize) return;
		if (NULL == pszSrc) { pszDst[0] = 0; return; }
		_snprintf_s(pszDst, iDstSize, _TRUNCATE, "%s", pszSrc);
	}

	inline void InitPaths()
	{
		if (0 != s_szDumpDir[0]) return;

		char szExe[MAX_PATH] = { 0 };
		::GetModuleFileNameA(NULL, szExe, MAX_PATH);
		char* pSlash = strrchr(szExe, '\\');
		if (pSlash) *pSlash = 0;

		char szTry[MAX_PATH] = { 0 };
		_snprintf_s(szTry, sizeof(szTry), _TRUNCATE, "%s\\CrashDumps", szExe);
		if (!::CreateDirectoryA(szTry, NULL) && ERROR_ALREADY_EXISTS != ::GetLastError())
		{
			// The exe folder can be read-only, for example under Program Files.
			char szTemp[MAX_PATH] = { 0 };
			DWORD dwTemp = ::GetTempPathA(MAX_PATH, szTemp);
			if (dwTemp > 0 && dwTemp < MAX_PATH)
			{
				_snprintf_s(szTry, sizeof(szTry), _TRUNCATE, "%sKnightOnline_CrashDumps", szTemp);
				::CreateDirectoryA(szTry, NULL);
			}
		}
		CopyText(s_szDumpDir, sizeof(s_szDumpDir), szTry);
	}

	// Keep the newest dumps for this application. The file name contains the
	// timestamp, so a name sort is a time sort. The report with the same name is
	// removed too.
	inline void PruneDumps(int iKeep)
	{
		if (iKeep < 1 || 0 == s_szDumpDir[0]) return;

		char szPattern[MAX_PATH] = { 0 };
		_snprintf_s(szPattern, sizeof(szPattern), _TRUNCATE, "%s\\%s_*.dmp", s_szDumpDir, s_szAppName);

		WIN32_FIND_DATAA fd;
		HANDLE hFind = ::FindFirstFileA(szPattern, &fd);
		if (INVALID_HANDLE_VALUE == hFind) return;

		std::vector<std::string> names;
		do
		{
			if (0 == (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
				names.push_back(fd.cFileName);
		} while (::FindNextFileA(hFind, &fd));
		::FindClose(hFind);

		if ((int)names.size() <= iKeep) return;
		std::sort(names.begin(), names.end());

		int iRemove = (int)names.size() - iKeep;
		for (int i = 0; i < iRemove; ++i)
		{
			char szPath[MAX_PATH] = { 0 };
			_snprintf_s(szPath, sizeof(szPath), _TRUNCATE, "%s\\%s", s_szDumpDir, names[i].c_str());
			::DeleteFileA(szPath);

			char* pDot = strrchr(szPath, '.');
			if (pDot)
			{
				strcpy_s(pDot, sizeof(szPath) - (pDot - szPath), ".txt");
				::DeleteFileA(szPath);
			}
		}
	}

	inline void WriteReport(const char* pszDumpPath, EXCEPTION_POINTERS* pInfo,
		const char* pszReason, BOOL bDumpOk, DWORD dwDumpError)
	{
		char szReport[MAX_PATH] = { 0 };
		CopyText(szReport, sizeof(szReport), pszDumpPath);
		char* pDot = strrchr(szReport, '.');
		if (pDot) *pDot = 0;
		strcat_s(szReport, sizeof(szReport), ".txt");

		char szText[4096] = { 0 };
		int iLen = 0;

		SYSTEMTIME st;
		::GetLocalTime(&st);

		iLen += _snprintf_s(szText + iLen, sizeof(szText) - iLen, _TRUNCATE,
			"Knight Online crash report\r\n"
			"--------------------------\r\n"
			"Application : %s\r\n"
			"Time        : %04d-%02d-%02d %02d:%02d:%02d\r\n"
			"Process ID  : %lu\r\n"
			"Thread ID   : %lu\r\n"
			"Reason      : %s\r\n",
			s_szAppName,
			st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
			(unsigned long)::GetCurrentProcessId(), (unsigned long)::GetCurrentThreadId(),
			pszReason ? pszReason : "unknown");

		if (pInfo && pInfo->ExceptionRecord)
		{
			EXCEPTION_RECORD* pRecord = pInfo->ExceptionRecord;
			void* pFault = pRecord->ExceptionAddress;
			HMODULE hMod = NULL;
			::GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
				GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)pFault, &hMod);
			char szMod[MAX_PATH] = { 0 };
			if (hMod) ::GetModuleFileNameA(hMod, szMod, MAX_PATH);

			iLen += _snprintf_s(szText + iLen, sizeof(szText) - iLen, _TRUNCATE,
				"Exception   : 0x%08X\r\n"
				"Address     : %p\r\n"
				"Module      : %s\r\n"
				"Module base : %p\r\n"
				"Offset      : 0x%08I64X\r\n",
				pRecord->ExceptionCode, pFault, szMod[0] ? szMod : "(unknown)",
				(void*)hMod,
				hMod ? (unsigned __int64)((uintptr_t)pFault - (uintptr_t)hMod) : 0);

			if (EXCEPTION_ACCESS_VIOLATION == pRecord->ExceptionCode &&
				pRecord->NumberParameters >= 2)
			{
				const char* pszAccess = "read";
				if (1 == pRecord->ExceptionInformation[0]) pszAccess = "write";
				else if (8 == pRecord->ExceptionInformation[0]) pszAccess = "execute";
				iLen += _snprintf_s(szText + iLen, sizeof(szText) - iLen, _TRUNCATE,
					"Access      : %s of %p\r\n", pszAccess,
					(void*)pRecord->ExceptionInformation[1]);
			}
		}
		else
		{
			iLen += _snprintf_s(szText + iLen, sizeof(szText) - iLen, _TRUNCATE,
				"Exception   : none (abort or terminate path)\r\n");
		}

		if (pInfo && pInfo->ContextRecord)
		{
#ifdef _M_X64
			iLen += _snprintf_s(szText + iLen, sizeof(szText) - iLen, _TRUNCATE,
				"Registers   : RIP=%p RSP=%p RBP=%p RAX=%p RBX=%p RCX=%p RDX=%p\r\n",
				(void*)pInfo->ContextRecord->Rip, (void*)pInfo->ContextRecord->Rsp,
				(void*)pInfo->ContextRecord->Rbp, (void*)pInfo->ContextRecord->Rax,
				(void*)pInfo->ContextRecord->Rbx, (void*)pInfo->ContextRecord->Rcx,
				(void*)pInfo->ContextRecord->Rdx);
#else
			iLen += _snprintf_s(szText + iLen, sizeof(szText) - iLen, _TRUNCATE,
				"Registers   : EIP=%p ESP=%p EBP=%p EAX=%p EBX=%p ECX=%p EDX=%p\r\n",
				(void*)pInfo->ContextRecord->Eip, (void*)pInfo->ContextRecord->Esp,
				(void*)pInfo->ContextRecord->Ebp, (void*)pInfo->ContextRecord->Eax,
				(void*)pInfo->ContextRecord->Ebx, (void*)pInfo->ContextRecord->Ecx,
				(void*)pInfo->ContextRecord->Edx);
#endif
		}

		if (bDumpOk)
		{
			iLen += _snprintf_s(szText + iLen, sizeof(szText) - iLen, _TRUNCATE,
				"Dump        : %s\r\n"
				"Dump write  : ok\r\n"
				"\r\n"
				"Open the .dmp in Visual Studio (File > Open > File) or run:\r\n"
				"  windbg -z \"%s\" -c \"!analyze -v; kb\"\r\n"
				"Keep the matching .pdb file next to the exe so the stack has names.\r\n",
				pszDumpPath, pszDumpPath);
		}
		else
		{
			iLen += _snprintf_s(szText + iLen, sizeof(szText) - iLen, _TRUNCATE,
				"Dump        : %s\r\n"
				"Dump write  : failed, error %lu\r\n"
				"\r\n"
				"The OS dump policy (WER LocalDumps) may still write a dump.\r\n",
				pszDumpPath, (unsigned long)dwDumpError);
		}

		HANDLE hReport = ::CreateFileA(szReport, GENERIC_WRITE, FILE_SHARE_READ, NULL,
			CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
		if (INVALID_HANDLE_VALUE == hReport) return;
		DWORD dwWritten = 0;
		::WriteFile(hReport, szText, (DWORD)strlen(szText), &dwWritten, NULL);
		::CloseHandle(hReport);
	}

	inline bool WriteDump(EXCEPTION_POINTERS* pInfo, const char* pszReason)
	{
		// One dump per process. A fault inside the dump writer must not recurse.
		if (0 != ::InterlockedCompareExchange(&s_lHandling, 1, 0)) return false;

		InitPaths();
		if (0 == s_szDumpDir[0]) return false;

		SYSTEMTIME st;
		::GetLocalTime(&st);

		char szDump[MAX_PATH] = { 0 };
		_snprintf_s(szDump, sizeof(szDump), _TRUNCATE,
			"%s\\%s_%04d%02d%02d_%02d%02d%02d_%lu.dmp",
			s_szDumpDir, s_szAppName,
			st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
			(unsigned long)::GetCurrentProcessId());

		MINIDUMP_TYPE eType = (MINIDUMP_TYPE)(MiniDumpWithDataSegs |
			MiniDumpWithHandleData | MiniDumpWithThreadInfo |
			MiniDumpWithIndirectlyReferencedMemory | MiniDumpWithUnloadedModules);

		char szFull[8] = { 0 };
		if (::GetEnvironmentVariableA("KO_CRASH_FULL_DUMP", szFull, sizeof(szFull)) > 0 &&
			('1' == szFull[0] || 'y' == szFull[0] || 'Y' == szFull[0]))
			eType = (MINIDUMP_TYPE)(eType | MiniDumpWithFullMemory);

		HANDLE hDump = ::CreateFileA(szDump, GENERIC_WRITE, FILE_SHARE_READ, NULL,
			CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);

		BOOL bOk = FALSE;
		DWORD dwError = 0;
		if (INVALID_HANDLE_VALUE == hDump)
		{
			dwError = ::GetLastError();
		}
		else
		{
			MINIDUMP_EXCEPTION_INFORMATION mei;
			MINIDUMP_EXCEPTION_INFORMATION* pMei = NULL;
			if (pInfo && pInfo->ExceptionRecord && pInfo->ContextRecord)
			{
				mei.ThreadId = ::GetCurrentThreadId();
				mei.ExceptionPointers = pInfo;
				mei.ClientPointers = FALSE;
				pMei = &mei;
			}

			bOk = ::MiniDumpWriteDump(::GetCurrentProcess(), ::GetCurrentProcessId(),
				hDump, eType, pMei, NULL, NULL);
			if (!bOk) dwError = ::GetLastError();
			::CloseHandle(hDump);
		}

		WriteReport(szDump, pInfo, pszReason, bOk, dwError);
		return TRUE == bOk;
	}

	inline LONG WINAPI OnUnhandledException(EXCEPTION_POINTERS* pInfo)
	{
		// The in-process dump is complete, so do not ask WER for a second one.
		// If it failed, continue to WER as the fallback.
		return WriteDump(pInfo, "unhandled exception")
			? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH;
	}

	inline void __cdecl OnAbortSignal(int)
	{
		WriteDump(NULL, "SIGABRT (abort)");
	}

	inline void __cdecl OnTerminate()
	{
		WriteDump(NULL, "std::terminate");
		::TerminateProcess(::GetCurrentProcess(), 3);
	}

	inline void __cdecl OnPureCall()
	{
		WriteDump(NULL, "pure virtual function call");
		::TerminateProcess(::GetCurrentProcess(), 4);
	}

	inline void __cdecl OnInvalidParameter(const wchar_t* pszExpression,
		const wchar_t* pszFunction, const wchar_t* pszFile, unsigned int uLine, uintptr_t)
	{
		char szReason[512] = { 0 };
		char szFunction[128] = { 0 };
		char szFile[256] = { 0 };
		if (pszFunction) ::WideCharToMultiByte(CP_ACP, 0, pszFunction, -1, szFunction, sizeof(szFunction) - 1, NULL, NULL);
		if (pszFile) ::WideCharToMultiByte(CP_ACP, 0, pszFile, -1, szFile, sizeof(szFile) - 1, NULL, NULL);
		_snprintf_s(szReason, sizeof(szReason), _TRUNCATE,
			"invalid CRT parameter (function %s, file %s, line %u)",
			szFunction[0] ? szFunction : "?", szFile[0] ? szFile : "?", uLine);
		(void)pszExpression;
		WriteDump(NULL, szReason);
		::TerminateProcess(::GetCurrentProcess(), 5);
	}

	inline void Install(const char* pszAppName)
	{
		CopyText(s_szAppName, sizeof(s_szAppName), pszAppName ? pszAppName : "app");
		InitPaths();
		PruneDumps(20);

		::SetUnhandledExceptionFilter(OnUnhandledException);
		std::set_terminate(OnTerminate);
		signal(SIGABRT, OnAbortSignal);
#ifdef _M_IX86
		_set_purecall_handler(OnPureCall);
#endif
		_set_invalid_parameter_handler(OnInvalidParameter);

		// A small marker proves that the handler was installed and says where
		// the dumps will appear. It is not a log file.
		if (0 != s_szDumpDir[0])
		{
			char szMarker[MAX_PATH] = { 0 };
			_snprintf_s(szMarker, sizeof(szMarker), _TRUNCATE, "%s\\enabled.txt", s_szDumpDir);
			HANDLE hMarker = ::CreateFileA(szMarker, FILE_APPEND_DATA,
				FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS,
				FILE_ATTRIBUTE_NORMAL, NULL);
			if (INVALID_HANDLE_VALUE != hMarker)
			{
				SYSTEMTIME st;
				::GetLocalTime(&st);
				char szLine[512] = { 0 };
				_snprintf_s(szLine, sizeof(szLine), _TRUNCATE,
					"[%04d-%02d-%02d %02d:%02d:%02d] %s: crash handler installed, dumps in %s\r\n",
					st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
					s_szAppName, s_szDumpDir);
				DWORD dwWritten = 0;
				::WriteFile(hMarker, szLine, (DWORD)strlen(szLine), &dwWritten, NULL);
				::CloseHandle(hMarker);
			}
		}
	}
}

#endif // KO_CRASH_HANDLER_H
