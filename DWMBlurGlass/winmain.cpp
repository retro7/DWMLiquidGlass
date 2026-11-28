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
#define _CRT_SECURE_NO_WARNINGS
#include "framework.h"
#include "SettingsWindow.h"
#include "Helper/Helper.h"
#include "MHostHelper.h"
#include "VersionHelper.h"
#include <Knownfolders.h>
#include <Shlobj.h>

int APIENTRY wWinMain(_In_ HINSTANCE hInstance,
	_In_opt_ HINSTANCE hPrevInstance,
	_In_ LPWSTR    lpCmdLine,
	_In_ int       nCmdShow)
{
	SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

	// DWMLiquidGlass: the Task Scheduler (install / uninstall) is a COM API. MiaoUI, which
	// DWMBlurGlass's interface used, initialised COM; the Win32 settings window and the command
	// line do not, so do it here for every mode. Released when the process ends.
	CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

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

	// command line, for scripts and testing (no window):
	//   --status <file>     write the state (symbols, installed, running) to a text file
	//   --download-symbols  download DWM's symbols for this build of Windows
	//   --install           install the sign-in task and load the extension into DWM now
	//   --uninstall         unload the extension and remove the sign-in task
	// exit code 0 = done, 1 = failed; messages go to data\cli.log
	if (lpCmdLine && *lpCmdLine)
	{
		using namespace MDWMBlurGlass;
		std::wstring cmd = lpCmdLine;
		cmd.erase(0, cmd.find_first_not_of(L" \t"));
		cmd.erase(cmd.find_last_not_of(L" \t") + 1);
		const std::wstring dir = Utils::GetCurrentDir();
		CreateDirectoryW((dir + L"\\data").c_str(), nullptr);
		FILE* log = _wfopen((dir + L"\\data\\cli.log").c_str(), L"a, ccs=UTF-8");
		auto say = [&](const std::wstring& s) { if (log) { fwprintf(log, L"%ls\n", s.c_str()); fflush(log); } };
		auto done = [&](bool ok) { say(ok ? L"ok" : L"FAILED"); if (log) fclose(log); return ok ? 0 : 1; };
		say(L"> " + cmd);
		if (cmd.rfind(L"--status", 0) == 0)
		{
			std::wstring out = cmd.size() > 9 ? cmd.substr(9) : dir + L"\\data\\status.txt";
			if (!out.empty() && out.front() == L'"') out = out.substr(1, out.find(L'"', 1) - 1);
			const bool symbols = MHostGetSymbolState();
			auto [found, total] = symbols ? MHostSymbolCoverage() : std::pair<size_t, size_t>{ 0, 0 };
			const bool running = FindWindowExW(HWND_MESSAGE, nullptr, DWMBlurGlassNotifyClassName, nullptr) != nullptr;
			std::wstring s = L"build=" + std::to_wstring(os::buildNumber) +
				L"\nsymbols=" + (symbols ? L"yes" : L"no") +
				L"\nfunctions_found=" + std::to_wstring(found) + L"\nfunctions_total=" + std::to_wstring(total) +
				L"\ninstalled=" + (IsInstallTasks() ? L"yes" : L"no") +
				L"\nrunning_in_dwm=" + (running ? L"yes" : L"no") +
				L"\ndwmblurglass_loaded=" + (IsUpstreamDWMBlurGlassLoaded() ? L"yes" : L"no") + L"\n";
			if (symbols)
			{
				// missing = needed on this build and not found; not_needed = not found, but used only
				// on other builds or replaced (g_hookFunNeeds)
				const auto needed = MHostMissingFunctions();
				for (const auto& name : needed)
					s += L"missing=" + std::wstring(name.begin(), name.end()) + L"\n";
				for (const auto& name : MHostMissingFunctions(false))
					if (std::ranges::find(needed, name) == needed.end())
						s += L"not_needed=" + std::wstring(name.begin(), name.end()) + L"\n";
			}
			if (FILE* f = _wfopen(out.c_str(), L"w, ccs=UTF-8")) { fputws(s.c_str(), f); fclose(f); }
			say(s);
			return done(true);
		}
		if (cmd == L"--download-symbols")
			return done(MHostDownloadSymbol());
		if (cmd == L"--install")
		{
			if (IsUpstreamDWMBlurGlassLoaded())
			{
				say(L"DWMBlurGlass is loaded in DWM; not installing");
				return done(false);
			}
			if (!MHostGetSymbolState())
			{
				say(L"symbols missing; run --download-symbols first");
				return done(false);
			}
			// a DWM function this build needs and the symbols do not have means a Windows build the
			// code does not know yet (the extension would refuse to start anyway)
			const auto missing = MHostMissingFunctions();
			if (!missing.empty())
			{
				say(std::to_wstring(missing.size()) + L" DWM functions this build needs are missing; not installing");
				for (const auto& name : missing)
					say(L"  missing " + std::wstring(name.begin(), name.end()));
				return done(false);
			}
			const std::wstring cfgPath = dir + L"\\data\\config.ini";
			if (GetFileAttributesW(cfgPath.c_str()) == INVALID_FILE_ATTRIBUTES)
				ConfigData::SaveToFile(cfgPath, ConfigData{});
			std::wstring err;
			if (!InstallScheduledTasks(err))
			{
				say(L"InstallScheduledTasks: " + err);
				return done(false);
			}
			RunMHostProcess();
			return done(true);
		}
		if (cmd == L"--refresh")
		{
			// the extension inside DWM reloads data\config.ini
			MHostNotify(MHostNotifyType::Refresh);
			return done(FindWindowExW(HWND_MESSAGE, nullptr, DWMBlurGlassNotifyClassName, nullptr) != nullptr);
		}
		if (cmd == L"--uninstall")
		{
			std::wstring err;
			StopMHostProcess();
			const bool ok = DeleteScheduledTasks(err);
			if (!ok) say(L"DeleteScheduledTasks: " + err);
			return done(ok);
		}
		say(L"unknown command");
		return done(false);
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
