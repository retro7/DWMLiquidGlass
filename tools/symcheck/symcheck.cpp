// DWMLiquidGlass - part of DWMLiquidGlass, distributed under the GNU LGPL version 3 or later.
//
// symcheck: lists the symbols of dwmcore.dll / uDWM.dll that match a pattern, using the PDBs that
// DWMLiquidGlass downloaded into data\symbols. Read-only; used to find DWM functions that were
// renamed or moved in a new build of Windows.
//
//   symcheck.exe <data\symbols folder> <dll name> <pattern> [<pattern> ...]
//   e.g. symcheck.exe C:\...\data\symbols uDWM.dll *GetBorderMargins* *CText::*
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dbghelp.h>
#include <psapi.h>
#include <cstdio>
#include <string>

#pragma comment(lib, "dbghelp.lib")
#pragma comment(lib, "psapi.lib")

static BOOL CALLBACK Print(PSYMBOL_INFOW info, ULONG, PVOID base)
{
	wchar_t undecorated[1024]{};
	UnDecorateSymbolNameW(info->Name, undecorated, 1024, UNDNAME_COMPLETE);
	wprintf(L"  +0x%06llX  %ls\n", info->Address - (ULONG64)base, undecorated[0] ? undecorated : info->Name);
	return TRUE;
}

int wmain(int argc, wchar_t** argv)
{
	if (argc < 4)
	{
		fwprintf(stderr, L"usage: symcheck <symbols folder> <dll> <pattern>...\n");
		return 2;
	}
	std::wstring path = std::wstring(L"SRV*") + argv[1];
	SymSetOptions(SYMOPT_DEFERRED_LOADS | SYMOPT_UNDNAME);
	if (!SymInitializeW(GetCurrentProcess(), path.c_str(), FALSE))
		return 1;
	wchar_t dll[MAX_PATH];
	GetSystemDirectoryW(dll, MAX_PATH);
	wcscat_s(dll, L"\\");
	wcscat_s(dll, argv[2]);
	HMODULE module = LoadLibraryExW(dll, nullptr, DONT_RESOLVE_DLL_REFERENCES);
	MODULEINFO mi{};
	if (!module || !GetModuleInformation(GetCurrentProcess(), module, &mi, sizeof mi))
		return 1;
	DWORD64 base = SymLoadModuleExW(GetCurrentProcess(), nullptr, dll, nullptr, (DWORD64)mi.lpBaseOfDll, mi.SizeOfImage, nullptr, 0);
	if (!base)
	{
		fwprintf(stderr, L"could not load symbols for %ls (%lu)\n", dll, GetLastError());
		return 1;
	}
	for (int i = 3; i < argc; i++)
	{
		wprintf(L"%ls!%ls\n", argv[2], argv[i]);
		SymEnumSymbolsW(GetCurrentProcess(), base, argv[i], Print, (PVOID)base);
	}
	return 0;
}
