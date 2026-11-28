/**
 * FileName: DWMBlurGlass.cpp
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
*/
#include "DefFunctionList.h"
#include "DWMBlurGlass.h"
#include "Section/OcclusionCulling.h"
#include "HookDef.h"
#include <mutex>
#include <minidumpapiset.h>

namespace MDWMBlurGlassExt
{
	using namespace MDWMBlurGlass;
	using namespace DWM;

	namespace CommonDef
	{
		ConfigData g_configData;
		CWindowList* g_windowList = nullptr;
		thread_local HWND g_window = nullptr;
		COLORREF g_accentColor = 0;
		IWICImagingFactory2* g_wicImageFactory = nullptr;
	}

	using namespace CommonDef;

	bool g_startup = false;

	decltype(CreateRoundRectRgn)* g_funCreateRoundRgn = nullptr;
	LPTOP_LEVEL_EXCEPTION_FILTER g_oldExceptionFilter = nullptr;

	MinHook g_funHrgnFromRects
	{
		"HrgnFromRects", HrgnFromRects
	};

	LONG NTAPI TopLevelExceptionFilter(EXCEPTION_POINTERS* exceptionInfo)
	{
		LONG result{ g_oldExceptionFilter ? g_oldExceptionFilter(exceptionInfo) : EXCEPTION_CONTINUE_SEARCH };
		[exceptionInfo]()
			{
				CreateDirectoryW((Utils::GetCurrentDir() + L"\\data\\dumps").c_str(), nullptr);

				std::time_t tt{ std::chrono::system_clock::to_time_t(std::chrono::system_clock::now()) };
				tm _tm{};
				WCHAR time[MAX_PATH + 1];
				localtime_s(&_tm, &tt);
				std::wcsftime(time, MAX_PATH, L"%Y-%m-%d-%H-%M-%S", &_tm);

				wil::unique_hfile fileHandle
				{
					CreateFile2(
						(Utils::GetCurrentDir() +
							std::wstring{L"\\data\\dumps\\minidump-"} + time + L".dmp"
						).c_str(),
						GENERIC_READ | GENERIC_WRITE,
						FILE_SHARE_READ,
						CREATE_ALWAYS,
						nullptr
					)
				};
				RETURN_LAST_ERROR_IF(!fileHandle.is_valid());

				MINIDUMP_EXCEPTION_INFORMATION minidumpExceptionInfo{ GetCurrentThreadId(), exceptionInfo, FALSE };
				RETURN_IF_WIN32_BOOL_FALSE(
					MiniDumpWriteDump(
						GetCurrentProcess(),
						GetCurrentProcessId(),
						fileHandle.get(),
						static_cast<MINIDUMP_TYPE>(
							MINIDUMP_TYPE::MiniDumpNormal |
							MINIDUMP_TYPE::MiniDumpWithThreadInfo |
							MINIDUMP_TYPE::MiniDumpWithUnloadedModules |
							MINIDUMP_TYPE::MiniDumpWithProcessThreadData
							),
						&minidumpExceptionInfo,
						nullptr,
						nullptr
					)
				);

				return S_OK;
			} ();

		return result;
	}

	// DWMLiquidGlass: why the extension did not start, in data\extension.log (best effort: DWM runs
	// under its own account, which may not be allowed to write there) and the debugger output
	static void LogStartup(const std::wstring& text)
	{
		OutputDebugStringW((L"DWMLiquidGlass: " + text + L"\n").c_str());
		const std::wstring path = Utils::GetCurrentDir() + L"\\data\\extension.log";
		HANDLE file = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (file == INVALID_HANDLE_VALUE)
			return;
		SYSTEMTIME st{};
		GetLocalTime(&st);
		wchar_t stamp[64];
		swprintf_s(stamp, L"%04u-%02u-%02u %02u:%02u:%02u  build %lu.%lu  ", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute,
		           st.wSecond, os::buildNumber, os::GetUBR());
		const std::wstring line = stamp + text + L"\r\n";
		const int bytes = WideCharToMultiByte(CP_UTF8, 0, line.c_str(), (int)line.size(), nullptr, 0, nullptr, nullptr);
		std::string utf8(bytes, '\0');
		WideCharToMultiByte(CP_UTF8, 0, line.c_str(), (int)line.size(), utf8.data(), bytes, nullptr, nullptr);
		DWORD written = 0;
		WriteFile(file, utf8.data(), (DWORD)utf8.size(), &written, nullptr);
		CloseHandle(file);
	}

	void ExtLog(const std::wstring& text)
	{
		LogStartup(text);
	}

	// DWMLiquidGlass: every error wil reports inside DWM (THROW_IF_FAILED, CATCH_RETURN, ...), each
	// place once and at most 60 in all, into data\extension.log, to see where the glass fails. A
	// release build has no file names, so a place is the return address (resolve it with the PDB).
	static void __stdcall LogWilFailure(wil::FailureInfo const& failure) noexcept try
	{
		static std::mutex lock;
		static std::vector<std::pair<void*, HRESULT>> seen;
		std::lock_guard guard(lock);
		const std::string file = failure.pszFile ? failure.pszFile : "?";
		const std::pair<void*, HRESULT> where{ failure.returnAddress, failure.hr };
		if (seen.size() >= 60 || std::find(seen.begin(), seen.end(), where) != seen.end())
			return;
		seen.push_back(where);
		HMODULE self = nullptr;
		GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
		                   reinterpret_cast<LPCWSTR>(&LogWilFailure), &self);
		wchar_t text[512];
		swprintf_s(text, L"error 0x%08X at %hs:%u (return address +0x%llX)%ls%ls", static_cast<unsigned>(failure.hr),
		           file.substr(file.find_last_of("\\/") + 1).c_str(), failure.uLineNumber,
		           static_cast<unsigned long long>(reinterpret_cast<ULONG_PTR>(failure.returnAddress) - reinterpret_cast<ULONG_PTR>(self)),
		           failure.pszMessage ? L": " : L"", failure.pszMessage ? failure.pszMessage : L"");
		LogStartup(text);
	}
	catch (...) {}

	// DWMLiquidGlass: true if the object's vtable lies inside the image of the named module. Reads
	// one pointer and calls nothing, so it is safe on a wrong pointer (inside the SEH guard below).
	static bool HasVtableIn(const void* object, HMODULE module)
	{
		if (!object || !module)
			return false;
		const auto image = reinterpret_cast<const BYTE*>(module);
		const auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(image);
		const auto nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(image + dos->e_lfanew);
		const auto vtable = *reinterpret_cast<const ULONG_PTR*>(object);
		return vtable >= reinterpret_cast<ULONG_PTR>(image) && vtable < reinterpret_cast<ULONG_PTR>(image) + nt->OptionalHeader.SizeOfImage;
	}

	// DWMLiquidGlass: checks, before anything is changed, that the structure offsets used for this
	// build (Common/DWMStruct.cpp) describe the DWM that is running: every window in the window
	// list must point back to its own data, and the objects the extension uses must be what they
	// should be (vtables in dcomp.dll, WindowsCodecs.dll, d2d1.dll, uDWM.dll). Only reads.
	// Returns 0 if all is well, otherwise the number of the first check that failed.
	static int CheckDwmLayoutUnguarded(int& windowsChecked)
	{
		const auto manager = CDesktopManager::s_pDesktopManagerInstance;
		const HMODULE udwm = GetModuleHandleW(L"uDWM.dll");
		if (!manager || !udwm)
			return 1;
		if (!manager->GetCompositor())
			return 2;
		if (!HasVtableIn(manager->GetDCompositionInteropDevice(), GetModuleHandleW(L"dcomp.dll")))
			return 3;
		if (!HasVtableIn(manager->GetWICFactory(), GetModuleHandleW(L"WindowsCodecs.dll")))
			return 4;
		if (!HasVtableIn(manager->GetD2DDevice(), GetModuleHandleW(L"d2d1.dll")))
			return 5;
		const auto windowList = manager->GetWindowList();
		if (!windowList)
			return 6;
		ULONG_PTR desktopID{ 0 };
		GetDesktopID(1, &desktopID);
		const auto head = windowList->GetWindowListForDesktop(desktopID);
		if (!head)
			return 7;
		int visited = 0;
		for (auto i = head->Blink; i && i != head && visited < 20000; i = i->Blink, visited++)
		{
			const auto data = reinterpret_cast<CWindowData*>(i);
			const auto window = data->GetWindow();
			if (!window || !IsWindow(data->GetHWND()))
				continue;
			if (window->GetData() != data)
				return 8;
			if (!HasVtableIn(window, udwm))
				return 9;
			if (const auto visual = window->GetVisual(); visual && !HasVtableIn(visual, udwm))
				return 10;
			if (const auto visual = window->GetLegacyVisual(); visual && !HasVtableIn(visual, udwm))
				return 11;
			if (const auto visual = window->GetClientAreaContainerParentVisual(); visual && !HasVtableIn(visual, udwm))
				return 12;
			windowsChecked++;
		}
		return windowsChecked ? 0 : 13;
	}

	static int CheckDwmLayout(int& windowsChecked)
	{
		__try
		{
			return CheckDwmLayoutUnguarded(windowsChecked);
		}
		__except (EXCEPTION_EXECUTE_HANDLER)
		{
			return -1; // a pointer read at a wrong offset
		}
	}

	bool Startup() try
	{
		using namespace CommonDef;

		if (g_startup) return true;

		// DWMLiquidGlass: never hook next to the original DWMBlurGlass (both patch the same
		// functions), and never hook without valid offsets for this build of DWM.
		if (FindWindowExW(HWND_MESSAGE, nullptr, MDWMBlurGlass::UpstreamDWMBlurGlassNotifyClassName, nullptr))
		{
			LogStartup(L"not started: DWMBlurGlass is loaded in DWM");
			return false;
		}
		if (!MHostLoadProcOffsetList())
		{
			LogStartup(L"not started: the DWM function offsets could not be read from DWMLiquidGlass.exe");
			return false;
		}
		// DWMLiquidGlass: every function this build of Windows needs must be known; calling a
		// missing one would jump to address 0
		{
			auto isFound = [](LPCSTR name) { return MHostGetProcAddress(name) != nullptr; };
			std::wstring missing;
			for (const auto& [type, name] : g_hookFunList)
				if (!isFound(name) && IsHookFunctionNeeded(name, os::buildNumber, isFound))
					missing += (missing.empty() ? L"" : L", ") + std::wstring(name, name + strlen(name));
			if (!missing.empty())
			{
				LogStartup(L"not started: DWM functions missing on this build: " + missing);
				return false;
			}
		}

		{
			auto instance = MHostGetProcAddress<CDesktopManager*>("CDesktopManager::s_pDesktopManagerInstance");
			auto lock = MHostGetProcAddress<CRITICAL_SECTION>("CDesktopManager::s_csDwmInstance");
			if (!instance || !*instance || !lock)
			{
				LogStartup(L"not started: the DWM desktop manager was not found");
				return false; // the symbols do not describe this DWM: change nothing
			}
			CDesktopManager::s_pDesktopManagerInstance = *instance;
			CDesktopManager::s_csDwmInstance = lock;
		}

		{
			int windowsChecked = 0;
			EnterCriticalSection(CDesktopManager::s_csDwmInstance);
			const int check = CheckDwmLayout(windowsChecked);
			LeaveCriticalSection(CDesktopManager::s_csDwmInstance);
			if (check != 0)
			{
				LogStartup(L"not started: DWM's structures do not match this version (layout check " + std::to_wstring(check) +
				           L" failed, " + std::to_wstring(windowsChecked) + L" windows checked)");
				CDesktopManager::s_pDesktopManagerInstance = nullptr;
				return false;
			}
			LogStartup(L"started (layout check passed, " + std::to_wstring(windowsChecked) + L" windows checked)");
			wil::SetResultLoggingCallback(LogWilFailure);
		}

		g_startup = true;

		g_oldExceptionFilter = SetUnhandledExceptionFilter(TopLevelExceptionFilter);

		if(os::buildNumber < 22000)
		{
			g_funHrgnFromRects.Attach();
		}

		g_CTopLevelWindow_ValidateVisual_HookDispatcher.enable_hook_routine<4, true>();

		TitleTextTweaker::Attach();

		HMODULE udwmModule = GetModuleHandleW(L"udwm.dll");
		if (os::buildNumber < 22000)
		{
			HMODULE hModule = GetModuleHandleW(L"gdi32.dll");
			g_funCreateRoundRgn = (decltype(g_funCreateRoundRgn))GetProcAddress(hModule, "CreateRoundRectRgn");
			WriteIAT(udwmModule, "gdi32.dll", { { "CreateRoundRectRgn", MyCreateRoundRectRgn } });
		}

		Refresh();
		return true;
	}
	catch(...)
	{
		return false;
	}

	void Shutdown()
	{
		if (!g_startup) return;

		if (os::buildNumber < 22000)
		{
			g_funHrgnFromRects.Detach();
		}

		CustomButton::Detach();
		OcclusionCulling::Detach();
		TitleTextTweaker::Detach();
		BlurRadiusTweaker::Detach();
		AccentBlur::Detach();
		CustomBackdrop::Detach();
		DwmAPIEffect::Detach();
		ScaleOptimizer::Detach();

		g_CTopLevelWindow_ValidateVisual_HookDispatcher.enable_hook_routine<4, false>();

		HMODULE udwmModule = GetModuleHandleW(L"udwm.dll");
		if(os::buildNumber < 22000)
			WriteIAT(udwmModule, "gdi32.dll", { { "CreateRoundRectRgn", g_funCreateRoundRgn } });

		// By using EnumWindows, all top-level windows are forced to trigger border recalculation (SWP_FRAMECHANGED), 
		// ensuring that when a window is woken up (SC_RESTORE), DWM is forced to completely rebuild visual nodes 
		// in the non-working area, preventing remnants and misalignments.
		EnumWindows([](HWND hwnd, LPARAM) -> BOOL {
			if (IsWindowVisible(hwnd) || IsIconic(hwnd)) {
				SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
					SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED | SWP_NOACTIVATE);
			}
			return TRUE;
			}, 0);

		if (g_oldExceptionFilter)
		{
			SetUnhandledExceptionFilter(g_oldExceptionFilter);
			g_oldExceptionFilter = nullptr;
		}
		g_startup = false;
		wil::SetResultLoggingCallback(nullptr);

		PostMessageW(FindWindowW(L"Dwm", nullptr), WM_THEMECHANGED, 0, 0);
	}

	void Refresh(bool reload)
	{
		if (!g_startup) return;

		static std::mutex lock;
		std::lock_guard _lock(lock);

		if (reload)
		{
			auto path = Utils::GetCurrentDir() + L"\\data\\config.ini";
			g_configData = ConfigData::LoadFromFile(path);
		}
		DwmAPIEffect::Refresh();
		CustomBackdrop::Refresh();
		AccentBlur::Refresh();
		BlurRadiusTweaker::Refresh();
		CustomButton::Refresh();
		ScaleOptimizer::Refresh();

		if (g_configData.useAccentColor)
			RefreshAccentColor(0);

		PostMessageW(FindWindowW(L"Dwm", nullptr), WM_THEMECHANGED, 0, 0);
	}

	void RefreshAccentColor(COLORREF color)
	{
		static COLORREF lastColor = 0;
		if(color == 0)
		{
			PostMessageW(FindWindowW(L"Dwm", nullptr), WM_THEMECHANGED, 0, 0);

			BOOL blend = TRUE;
			DwmGetColorizationColor(&color, &blend);
		}

		BYTE blue = GetRValue(color);
		BYTE green = GetGValue(color);
		BYTE red = GetBValue(color);
		color = RGB(red, green, blue);

		if(lastColor != color && g_configData.useAccentColor)
		{
			//CustomBackdrop::Refresh();
			//AccentBlur::Refresh();

			g_accentColor = color;
			lastColor = color;
		}
	}

	namespace Common
	{
		HRESULT CTopLevelWindow_ValidateVisual(CTopLevelWindow* This)
		{
			g_window = nullptr;
			return S_OK;
		}
	}

	HRGN __stdcall MyCreateRoundRectRgn(int x1, int y1, int x2, int y2, int w, int h)
	{
		if(g_configData.extendBorder)
		{
			w = h = g_configData.extendRound;
		}
		return g_funCreateRoundRgn(x1, y1, x2, y2, w, h);
	}


	DWORD64 __stdcall HrgnFromRects(const tagRECT* Src, unsigned int a2, HRGN* a3)
	{
		auto ret = g_funHrgnFromRects.call_org(Src, a2, a3);
		if (g_window && g_configData.extendBorder && ret == S_OK)
		{
			RECT rect;
			GetRgnBox(*a3, &rect);
			HRGN hRgn = MyCreateRoundRectRgn(rect.left, rect.top, rect.right, rect.bottom, 8, 8);
			CombineRgn(*a3, hRgn, nullptr, RGN_AND);
			DeleteObject(hRgn);
			return ret;
		}
		return ret;
	}

	//DWORD64 CWindowList_BlurBehindChange(
	//	CWindowList* This,
	//	IDwmWindow* a2,
	//	const DWM_BLURBEHIND* a3)
	//{
	//	auto ret = g_funCWindowList_BlurBehindChange.call_org(This, a2, a3);
	//	if(a3->hRgnBlur)
	//	{
	//		RECT rect;
	//		GetRgnBox(a3->hRgnBlur, &rect);
	//		if (rect.right - rect.left <= 1 || rect.bottom - rect.top <= 1)
	//			return ret;
	//	}

	//	CWindowData* windowData = nullptr;
	//	This->GetSyncedWindowData(a2, false, &windowData);

	//	if (!windowData)
	//		return ret;

	//	HWND hWnd = windowData->GetHWND();

	//	if (os::buildNumber >= 22621)
	//	{
	//		DWM_SYSTEMBACKDROP_TYPE type = a3->fEnable ? DWMSBT_TRANSIENTWINDOW : DWMSBT_NONE;
	//		DwmSetWindowAttribute(hWnd, DWMWA_SYSTEMBACKDROP_TYPE, &type, sizeof type);
	//	}
	//	else
	//	{
	//		/*
	//		struct WINDOWCOMPOSITIONATTRIBUTEDATA
	//		{
	//			DWORD dwAttribute;
	//			PVOID pvData;
	//			SIZE_T cbData;
	//		};
	//		static auto SetWindowCompositionAttribute = reinterpret_cast<BOOL(WINAPI*)(HWND, WINDOWCOMPOSITIONATTRIBUTEDATA*)>(
	//			GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetWindowCompositionAttribute"));
	//		ACCENT_POLICY policy = {};
	//		WINDOWCOMPOSITIONATTRIBUTEDATA data =
	//		{
	//			19,
	//			&policy,
	//			sizeof(policy)
	//		};
	//		policy.nAccentState = a3->fEnable ? 3 : 0;
	//		policy.nFlags = 0;
	//		SetWindowCompositionAttribute(hWnd, &data);*/
	//	}

	//	return ret;
	//}
}
