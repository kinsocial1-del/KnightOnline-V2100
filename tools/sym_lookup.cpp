/*
 * Resolve an RVA inside a PE module to the function name and source line that
 * its PDB describes. Used to turn a Windows Error Reporting fault offset (which
 * has no symbol) into a place in the code.
 *
 * Usage: sym_lookup.exe <path-to-exe> <hex-rva>
 */
#include <windows.h>
#include <dbghelp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#pragma comment(lib, "dbghelp.lib")

int main(int argc, char ** argv)
{
	if (argc < 3)
	{
		printf("usage: sym_lookup <exe> <hex-rva>\n");
		return 1;
	}

	const char * exe = argv[1];
	DWORD64 rva = _strtoui64(argv[2], NULL, 16);
	HANDLE hProc = GetCurrentProcess();

	/* Look for the PDB next to the image first. */
	char dir[MAX_PATH];
	strncpy_s(dir, sizeof(dir), exe, _TRUNCATE);
	char * slash = strrchr(dir, '\\');
	if (slash != NULL)
		*slash = 0;

	SymSetOptions(SYMOPT_UNDNAME | SYMOPT_LOAD_LINES);
	if (!SymInitialize(hProc, dir, FALSE))
	{
		printf("SymInitialize failed: %lu\n", GetLastError());
		return 2;
	}

	/* The default image base of these binaries; the fault offset is an RVA. */
	DWORD64 base = 0x400000;
	if (!SymLoadModuleEx(hProc, NULL, exe, NULL, base, 0, NULL, 0))
	{
		printf("SymLoadModuleEx failed: %lu\n", GetLastError());
		return 3;
	}

	IMAGEHLP_MODULE64 mi;
	memset(&mi, 0, sizeof(mi));
	mi.SizeOfStruct = sizeof(mi);
	if (SymGetModuleInfo64(hProc, base, &mi))
		printf("module %s base %I64x size %I64x symType %d\n",
			mi.ImageName, mi.BaseOfImage, mi.ImageSize, (int)mi.SymType);

	char buffer[sizeof(SYMBOL_INFO) + 1024];
	SYMBOL_INFO * sym = (SYMBOL_INFO *)buffer;
	memset(buffer, 0, sizeof(buffer));
	sym->SizeOfStruct = sizeof(SYMBOL_INFO);
	sym->MaxNameLen = 1024;

	DWORD64 displacement = 0;
	if (SymFromAddr(hProc, base + rva, &displacement, sym))
		printf("%s + 0x%I64x\n", sym->Name, displacement);
	else
		printf("SymFromAddr failed: %lu\n", GetLastError());

	IMAGEHLP_LINE64 line;
	memset(&line, 0, sizeof(line));
	line.SizeOfStruct = sizeof(line);
	DWORD lineDisplacement = 0;
	if (SymGetLineFromAddr64(hProc, base + rva, &lineDisplacement, &line))
		printf("  at %s:%lu\n", line.FileName, line.LineNumber);

	SymCleanup(hProc);
	return 0;
}
