#pragma once

#include <windows.h>
#include <cstdarg>
#include <cstdio>
#include <ctime>
#include <mutex>
#include <sys/stat.h>
#include <direct.h>

// One diagnostic log for the game server.
//
// Every line has a local timestamp, a severity and a thread id, for example:
//   [2026-12-09 08:12:03] [WARN] [TID:8124] [PACKET] unknown opcode 0x7F ...
//
// The file is ./Logs/GameServer.log. At 50 MB it becomes GameServer.log.1 and
// the five newest sessions are kept, so a long-running server cannot fill the
// disk with one file. The logger uses its own mutex; it is safe to call from
// the network, database and AI threads.
//
// This is the project's native equivalent of the suggested spdlog layer. The
// rest of the server still prints to the console; new and existing error paths
// should call LogServerEvent / LogServerWarn / LogServerError so their context
// reaches the file.

namespace ServerLog
{
	enum Level
	{
		Info = 0,
		Warn = 1,
		Error = 2,
		Critical = 3
	};

	inline const char* LevelName(Level eLevel)
	{
		switch (eLevel)
		{
		case Warn: return "WARN";
		case Error: return "ERROR";
		case Critical: return "CRIT";
		default: return "INFO";
		}
	}

	inline void RotateIfNeeded()
	{
		const __int64 MAX_SIZE = 50LL * 1024 * 1024;
		struct _stat64 st;
		if (_stat64("./Logs/GameServer.log", &st) != 0 || st.st_size <= MAX_SIZE)
			return;

		char szOld[MAX_PATH];
		char szNew[MAX_PATH];
		for (int i = 4; i >= 1; --i)
		{
			_snprintf_s(szOld, sizeof(szOld), _TRUNCATE, "./Logs/GameServer.log.%d", i);
			_snprintf_s(szNew, sizeof(szNew), _TRUNCATE, "./Logs/GameServer.log.%d", i + 1);
			::MoveFileExA(szOld, szNew, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
		}
		::MoveFileExA("./Logs/GameServer.log", "./Logs/GameServer.log.1",
			MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
	}

	inline void WriteV(Level eLevel, const char* pszFormat, va_list args)
	{
		if (NULL == pszFormat) return;

		char szBody[1024] = { 0 };
		_vsnprintf_s(szBody, sizeof(szBody), _TRUNCATE, pszFormat, args);

		// The caller may end with a newline; the line writer adds its own.
		size_t iLen = strlen(szBody);
		while (iLen > 0 && (szBody[iLen - 1] == '\n' || szBody[iLen - 1] == '\r'))
			szBody[--iLen] = 0;

		static std::mutex s_lock;
		std::lock_guard<std::mutex> guard(s_lock);

		_mkdir("./Logs");
		RotateIfNeeded();

		time_t now = time(NULL);
		struct tm tmNow;
		localtime_s(&tmNow, &now);

		char szLine[1200] = { 0 };
		_snprintf_s(szLine, sizeof(szLine), _TRUNCATE,
			"[%04d-%02d-%02d %02d:%02d:%02d] [%s] [TID:%lu] %s\n",
			tmNow.tm_year + 1900, tmNow.tm_mon + 1, tmNow.tm_mday,
			tmNow.tm_hour, tmNow.tm_min, tmNow.tm_sec,
			LevelName(eLevel), (unsigned long)::GetCurrentThreadId(), szBody);

		fputs(szLine, stdout);

		FILE* pFile = fopen("./Logs/GameServer.log", "a");
		if (pFile != nullptr)
		{
			fputs(szLine, pFile);
			fclose(pFile);
		}
	}

	inline void Write(Level eLevel, const char* pszFormat, ...)
	{
		va_list args;
		va_start(args, pszFormat);
		WriteV(eLevel, pszFormat, args);
		va_end(args);
	}
}

// The original entry point. Existing callers get the timestamped INFO format.
inline void LogServerEvent(const char* pszFormat, ...)
{
	va_list args;
	va_start(args, pszFormat);
	ServerLog::WriteV(ServerLog::Info, pszFormat, args);
	va_end(args);
}

inline void LogServerWarn(const char* pszFormat, ...)
{
	va_list args;
	va_start(args, pszFormat);
	ServerLog::WriteV(ServerLog::Warn, pszFormat, args);
	va_end(args);
}

inline void LogServerError(const char* pszFormat, ...)
{
	va_list args;
	va_start(args, pszFormat);
	ServerLog::WriteV(ServerLog::Error, pszFormat, args);
	va_end(args);
}
