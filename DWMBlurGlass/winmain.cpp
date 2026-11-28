/**
 * FileName: winmain.cpp
 *
 * Copyright (C) 2024 Maplespe
 *
 * This file is part of MToolBox and DWMBlurGlass.
 * DWMBlurGlass is free software: you can redistribute it and/or modify it under the terms of the
 * GNU Lesser General Public License as published by the Free Software Foundation, either version 3
 * of the License, or any later version.
 *
 * DWMBlurGlass is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY;
 * without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public License along with Foobar.
 * If not, see <https://www.gnu.org/licenses/lgpl-3.0.html>.
 *
 * Modified for DWMLiquidGlass: the MiaoUI interface is replaced by SettingsWindow.cpp, and the
 * product names changed so it never collides with DWMBlurGlass.
*/
#include "framework.h"
#include "SettingsWindow.h"
#include "Helper/Helper.h"
#include "MHostHelper.h"
#include <Knownfolders.h>
#include <Shlobj.h>

int APIENTRY wWinMain(_In_ HINSTANCE hInstance,
	_In_opt_ HINSTANCE hPrevInstance,
	_In_ LPWSTR    lpCmdLine,
	_In_ int       nCmdShow)
{
	SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

	// started by the sign-in task: watch for dwm.exe and load the extension into it
	if (lpCmdLine && _wcsicmp(lpCmdLine, L"runhost") == 0)
	{
		HANDLE hObject = CreateMutexW(nullptr, FALSE, L"_DWMLiquidGlass_host_");
		if (GetLastError() == ERROR_ALREADY_EXISTS)
		{
			CloseHandle(hObject);
			return 0;
		}
		if (hObject)
			ReleaseMutex(hObject);
		MDWMBlurGlass::MHostStartProcess();
		return 0;
	}

#ifndef _DEBUG // debug builds may run unelevated, to work on the window (as in DWMBlurGlass)
	if (!MDWMBlurGlass::IsRunasAdmin())
	{
		MessageBoxW(nullptr, L"DWMLiquidGlass changes how Windows draws window frames and needs to run as administrator.",
		            L"DWMLiquidGlass", MB_ICONWARNING);
		return 0;
	}
#endif

	// The sign-in task runs this program with administrator rights, so it must not live in a
	// folder that the user (or anything the user runs) can change without them: kept from DWMBlurGlass.
	PWSTR shfolder = nullptr;
	if (SHGetKnownFolderPath(FOLDERID_Profile, 0, nullptr, &shfolder) == S_OK)
	{
		std::wstring path = shfolder;
		CoTaskMemFree(shfolder);
		std::wstring curpath = MDWMBlurGlass::Utils::GetCurrentDir();
		if (curpath.length() >= path.length() && _wcsnicmp(curpath.c_str(), path.c_str(), path.length()) == 0)
		{
			MessageBoxW(nullptr, (L"Please move DWMLiquidGlass out of your user folder, for example to C:\\Program Files\\DWMLiquidGlass.\n\nCurrent folder: " + curpath).c_str(),
			            L"DWMLiquidGlass", MB_ICONWARNING | MB_TOPMOST);
			return 0;
		}
	}

	HANDLE hObject = CreateMutexW(nullptr, FALSE, L"_DWMLiquidGlass_");
	if (GetLastError() == ERROR_ALREADY_EXISTS)
	{
		CloseHandle(hObject);
		if (HWND existing = FindWindowW(L"DWMLiquidGlassSettings", nullptr))
			SetForegroundWindow(existing);
		return 0;
	}
	if (hObject)
		ReleaseMutex(hObject);

	return MDWMBlurGlass::RunSettingsWindow(hInstance);
}
