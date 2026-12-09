#pragma once

#include <cstdarg>
#include <cstdio>

// Appends one diagnostic line to ./Logs/GameServer.log, the same file the
// client-facing ODBC errors are written to.
//
// The paths that disconnect a player used to leave no trace at all, so a silent
// drop could not be told apart from a protocol mismatch. They log here instead.
inline void LogServerEvent(const char * pszFormat, ...)
{
	char szBuffer[1024];
	va_list args;
	va_start(args, pszFormat);
	_vsnprintf(szBuffer, sizeof(szBuffer), pszFormat, args);
	va_end(args);

	printf("[LOG] %s\n", szBuffer);

	FILE * pFile = fopen("./Logs/GameServer.log", "a");
	if (pFile != nullptr)
	{
		fprintf(pFile, "[ LOG ] %s\n", szBuffer);
		fclose(pFile);
	}
}
