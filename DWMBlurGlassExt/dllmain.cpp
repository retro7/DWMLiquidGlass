// dllmain.cpp : 定义 DLL 应用程序的入口点。
// Modified for DWMLiquidGlass: the start-up thread unloads the DLL with FreeLibraryAndExitThread.
#include "framework.h"
#include "DWMBlurGlass.h"
#include <minidumpapiset.h>

static DWORD WINAPI StartupThread(LPVOID param)
{
	const auto hModule = static_cast<HMODULE>(param);
	if (!MDWMBlurGlassExt::Startup())
	{
		MDWMBlurGlassExt::CloseNotifyThread();
		// DWMLiquidGlass: this thread runs the DLL's own code, so unload the DLL and end the
		// thread in one call. DWMBlurGlass called FreeLibrary and went on, which returns into the
		// unloaded DLL and takes DWM down whenever Startup refuses (for example on a build of
		// Windows it does not support).
		FreeLibraryAndExitThread(hModule, 0);
	}
	MDWMBlurGlassExt::CreateNotifyThread();
	return 0;
}

BOOL APIENTRY DllMain( HMODULE hModule,
                       DWORD  ul_reason_for_call,
                       LPVOID lpReserved
                     )
{
    if(ul_reason_for_call == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(hModule);

        if (HANDLE thread = CreateThread(nullptr, 0, StartupThread, hModule, 0, nullptr))
            CloseHandle(thread);
    }
    else if(ul_reason_for_call == DLL_PROCESS_DETACH)
    {
        MDWMBlurGlassExt::Shutdown();
        MDWMBlurGlassExt::CloseNotifyThread();
    }
    return TRUE;
}

