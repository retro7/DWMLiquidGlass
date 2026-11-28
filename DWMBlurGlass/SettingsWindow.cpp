/**
 * FileName: SettingsWindow.cpp
 *
 * DWMLiquidGlass - a modified version of DWMBlurGlass (Copyright (C) 2024 Maplespe).
 * This file is part of DWMLiquidGlass and is distributed under the terms of the GNU Lesser
 * General Public License version 3 or later, like DWMBlurGlass.
 * See <https://www.gnu.org/licenses/lgpl-3.0.html>.
 *
 * The settings window: status (symbols, installed, running), install / uninstall, and the
 * Liquid Glass values. Plain Win32 and common controls only.
*/
#include "framework.h"
#include "SettingsWindow.h"
#include "MHostHelper.h"
#include "Helper/Helper.h"
#include "Common.h"
#include "VersionHelper.h"
#include <commctrl.h>
#include <shellapi.h>
#include <algorithm>
#include <cmath>
#include <string>
#include <thread>
#include <vector>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

namespace MDWMBlurGlass
{
	namespace
	{
		enum : int
		{
			IDC_STATUS = 100,
			IDC_WARNING,
			IDC_DOWNLOAD,
			IDC_INSTALL,
			IDC_UNINSTALL,
			IDC_SLIDER0 = 200, // + index
			IDC_VALUE0 = 300,  // + index
			IDC_APPLY = 400,
			IDC_DEFAULTS,
			IDC_FOLDER
		};
		constexpr UINT WM_APP_REFRESH = WM_APP + 1;

		// One slider per Liquid Glass value. `get` / `set` map the config to the slider position.
		struct SliderDef
		{
			const wchar_t* label;
			int lo, hi;
			const wchar_t* unit;
			int (*get)(const ConfigData&);
			void (*set)(ConfigData&, int);
		};

		int AlphaPercent(COLORREF c) { return (int)std::lround(((c >> 24) & 0xFF) * 100.0 / 255.0); }
		COLORREF WithAlphaPercent(COLORREF c, int percent)
		{
			const DWORD a = (DWORD)std::lround(std::clamp(percent, 0, 100) * 255.0 / 100.0);
			return (c & 0x00FFFFFF) | (a << 24);
		}

		const SliderDef kSliders[] =
		{
			{ L"Frost (blur)", 0, 40, L"px",
				[](const ConfigData& c) { return (int)std::lround(c.customBlurAmount); },
				[](ConfigData& c, int v) { c.customBlurAmount = (float)v; } },
			{ L"Dark glass: colour over the backdrop", 10, 95, L"%",
				[](const ConfigData& c) { return AlphaPercent(c.activeBlendColorDark); },
				[](ConfigData& c, int v) { c.activeBlendColorDark = WithAlphaPercent(c.activeBlendColorDark, v);
				                           c.inactiveBlendColorDark = WithAlphaPercent(c.inactiveBlendColorDark, v); } },
			{ L"Light glass: colour over the backdrop", 10, 95, L"%",
				[](const ConfigData& c) { return AlphaPercent(c.activeBlendColor); },
				[](ConfigData& c, int v) { c.activeBlendColor = WithAlphaPercent(c.activeBlendColor, v);
				                           c.inactiveBlendColor = WithAlphaPercent(c.inactiveBlendColor, v); } },
			{ L"Saturation", 100, 200, L"%",
				[](const ConfigData& c) { return (int)std::lround(c.lgSaturation * 100); },
				[](ConfigData& c, int v) { c.lgSaturation = v / 100.f; } },
			{ L"Edge light", 0, 100, L"%",
				[](const ConfigData& c) { return (int)std::lround(c.lgEdgeLight * 100); },
				[](ConfigData& c, int v) { c.lgEdgeLight = v / 100.f; } },
			{ L"Even brightness (stops muddy grey)", 0, 100, L"%",
				[](const ConfigData& c) { return (int)std::lround(c.lgLuminosity * 100); },
				[](ConfigData& c, int v) { c.lgLuminosity = v / 100.f; } },
			{ L"Sheen from the top edge", 0, 50, L"%",
				[](const ConfigData& c) { return (int)std::lround(c.lgSheen * 100); },
				[](ConfigData& c, int v) { c.lgSheen = v / 100.f; } },
			{ L"Lens at the top edge (bends what is behind)", 0, 100, L"%",
				[](const ConfigData& c) { return (int)std::lround(c.lgLens * 100); },
				[](ConfigData& c, int v) { c.lgLens = v / 100.f; } },
			{ L"Lens width", 2, 20, L"px",
				[](const ConfigData& c) { return (int)std::lround(c.lgLensWidth); },
				[](ConfigData& c, int v) { c.lgLensWidth = (float)v; } },
		};
		constexpr int kSliderCount = (int)std::size(kSliders);

		struct State
		{
			HWND hwnd = nullptr;
			HFONT font = nullptr, bold = nullptr;
			UINT dpi = 96;
			ConfigData cfg{};
			bool busy = false;
		} g;

		std::wstring ConfigPath() { return Utils::GetCurrentDir() + L"\\data\\config.ini"; }

		int Px(int dip) { return MulDiv(dip, (int)g.dpi, 96); }

		void LoadConfig()
		{
			CreateDirectoryW((Utils::GetCurrentDir() + L"\\data").c_str(), nullptr);
			g.cfg = GetFileAttributesW(ConfigPath().c_str()) != INVALID_FILE_ATTRIBUTES ? ConfigData::LoadFromFile(ConfigPath()) : ConfigData{};
			// this program only offers the Liquid Glass material
			g.cfg.blurmethod = blurMethod::CustomBlur;
			g.cfg.effectType = effectType::LiquidGlass;
		}

		void SaveConfig()
		{
			CreateDirectoryW((Utils::GetCurrentDir() + L"\\data").c_str(), nullptr);
			ConfigData::SaveToFile(ConfigPath(), g.cfg);
		}

		// Tells the extension inside DWM to reload the config, and DWM to redraw the frames.
		void ApplyToDwm()
		{
			MHostNotify(MHostNotifyType::Refresh);
			if (IsInstallTasks())
			{
				PostMessageW(FindWindowW(L"Dwm", nullptr), WM_THEMECHANGED, 0, 0);
				InvalidateRect(nullptr, nullptr, FALSE);
			}
		}

		bool RunningInDwm()
		{
			return FindWindowExW(HWND_MESSAGE, nullptr, DWMBlurGlassNotifyClassName, nullptr) != nullptr;
		}

		void SetText(int id, const std::wstring& text) { SetDlgItemTextW(g.hwnd, id, text.c_str()); }

		void UpdateValueLabels()
		{
			for (int i = 0; i < kSliderCount; i++)
			{
				const int v = (int)SendDlgItemMessageW(g.hwnd, IDC_SLIDER0 + i, TBM_GETPOS, 0, 0);
				SetText(IDC_VALUE0 + i, std::to_wstring(v) + L" " + kSliders[i].unit);
			}
		}

		void ConfigToSliders()
		{
			for (int i = 0; i < kSliderCount; i++)
				SendDlgItemMessageW(g.hwnd, IDC_SLIDER0 + i, TBM_SETPOS, TRUE, std::clamp(kSliders[i].get(g.cfg), kSliders[i].lo, kSliders[i].hi));
			UpdateValueLabels();
		}

		void SlidersToConfig()
		{
			for (int i = 0; i < kSliderCount; i++)
				kSliders[i].set(g.cfg, (int)SendDlgItemMessageW(g.hwnd, IDC_SLIDER0 + i, TBM_GETPOS, 0, 0));
		}

		void RefreshStatus()
		{
			const bool symbols = MHostGetSymbolState();
			std::wstring line1 = L"Windows build " + std::to_wstring(os::buildNumber) + L"  ·  DWM symbols: ";
			size_t missing = 0;
			if (symbols)
			{
				// only the functions this build of Windows needs count: some are used only on
				// older builds, or were replaced
				missing = MHostMissingFunctions().size();
				const size_t unused = MHostMissingFunctions(false).size() - missing;
				line1 += missing ? std::to_wstring(missing) + L" needed DWM functions missing" : std::wstring(L"all needed DWM functions found");
				if (unused)
					line1 += L" (" + std::to_wstring(unused) + L" others are only for older builds)";
			}
			else
				line1 += L"not downloaded";
			const bool installed = IsInstallTasks();
			std::wstring line2 = std::wstring(L"Installed: ") + (installed ? L"yes, starts at sign-in" : L"no") +
				L"  ·  running inside DWM: " + (RunningInDwm() ? L"yes" : L"no");
			SetText(IDC_STATUS, line1 + L"\r\n" + line2);

			std::wstring warning;
			if (IsUpstreamDWMBlurGlassLoaded())
				warning = L"DWMBlurGlass is running inside DWM. Uninstall it and sign out and back in first: both change the same parts of DWM.";
			else if (!symbols)
				warning = L"Download the DWM symbols first (from Microsoft's symbol server).";
			else if (missing)
				warning = std::to_wstring(missing) + L" DWM functions this build needs are missing: this build of Windows is not supported yet.";
			SetText(IDC_WARNING, warning);

			EnableWindow(GetDlgItem(g.hwnd, IDC_DOWNLOAD), !g.busy);
			EnableWindow(GetDlgItem(g.hwnd, IDC_INSTALL), !g.busy && !installed && symbols && !missing && !IsUpstreamDWMBlurGlassLoaded());
			EnableWindow(GetDlgItem(g.hwnd, IDC_UNINSTALL), !g.busy && installed);
		}

		void OnInstall()
		{
			if (IsUpstreamDWMBlurGlassLoaded())
			{
				RefreshStatus();
				return;
			}
			const auto missing = MHostMissingFunctions();
			if (!missing.empty())
			{
				std::wstring text = std::to_wstring(missing.size()) + L" of the DWM functions DWMLiquidGlass needs on this build of "
					L"Windows (" + std::to_wstring(os::buildNumber) + L") were not found in its symbols, for example:\n\n";
				for (size_t i = 0; i < missing.size() && i < 8; i++)
					text += L"   " + std::wstring(missing[i].begin(), missing[i].end()) + L"\n";
				text += L"\nThis version does not support this build of Windows yet, so it was not installed "
					L"(it would not start inside DWM).";
				MessageBoxW(g.hwnd, text.c_str(), L"DWMLiquidGlass", MB_ICONWARNING);
				return;
			}
			SlidersToConfig();
			SaveConfig(); // DWM reads it as soon as the extension loads
			std::wstring err;
			if (!InstallScheduledTasks(err))
			{
				MessageBoxW(g.hwnd, (L"Installing failed: " + err).c_str(), L"DWMLiquidGlass", MB_ICONERROR);
				return;
			}
			if (MHostGetSymbolState())
				RunMHostProcess();
			Sleep(800);
			RefreshStatus();
		}

		void OnUninstall()
		{
			std::wstring err;
			StopMHostProcess();
			if (!DeleteScheduledTasks(err))
				MessageBoxW(g.hwnd, (L"Uninstalling failed: " + err).c_str(), L"DWMLiquidGlass", MB_ICONERROR);
			Sleep(500);
			RefreshStatus();
		}

		void OnDownload()
		{
			g.busy = true;
			SetText(IDC_DOWNLOAD, L"Downloading...");
			RefreshStatus();
			std::thread([hwnd = g.hwnd]
			{
				const bool ok = MHostDownloadSymbol();
				PostMessageW(hwnd, WM_APP_REFRESH, ok ? 1 : 0, 0);
			}).detach();
		}

		HWND Make(const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h, int id, DWORD exStyle = 0)
		{
			HWND c = CreateWindowExW(exStyle, cls, text, WS_CHILD | WS_VISIBLE | style, Px(x), Px(y), Px(w), Px(h), g.hwnd,
			                         (HMENU)(INT_PTR)id, GetModuleHandleW(nullptr), nullptr);
			SendMessageW(c, WM_SETFONT, (WPARAM)g.font, TRUE);
			return c;
		}

		void CreateFonts()
		{
			if (g.font) DeleteObject(g.font);
			if (g.bold) DeleteObject(g.bold);
			NONCLIENTMETRICSW ncm{ sizeof ncm };
			SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof ncm, &ncm, 0, g.dpi);
			g.font = CreateFontIndirectW(&ncm.lfMessageFont);
			LOGFONTW lf = ncm.lfMessageFont;
			lf.lfWeight = FW_SEMIBOLD;
			lf.lfHeight = lf.lfHeight * 3 / 2;
			g.bold = CreateFontIndirectW(&lf);
		}

		void CreateControls()
		{
			int y = 14;
			HWND title = Make(L"STATIC", L"DWMLiquidGlass", 0, 16, y, 460, 30, -1);
			SendMessageW(title, WM_SETFONT, (WPARAM)g.bold, TRUE);
			y += 32;
			Make(L"STATIC", L"Liquid Glass title bars and frames for Windows. A modified version of DWMBlurGlass by Maplespe (LGPL-3.0).",
			     0, 16, y, 470, 34, -1);
			y += 42;

			Make(L"BUTTON", L"Status", BS_GROUPBOX, 10, y, 480, 128, -1);
			Make(L"STATIC", L"", 0, 22, y + 22, 456, 36, IDC_STATUS);
			Make(L"STATIC", L"", 0, 22, y + 60, 456, 30, IDC_WARNING);
			Make(L"BUTTON", L"Download symbols", WS_TABSTOP, 22, y + 92, 140, 28, IDC_DOWNLOAD);
			Make(L"BUTTON", L"Install", WS_TABSTOP, 172, y + 92, 100, 28, IDC_INSTALL);
			Make(L"BUTTON", L"Uninstall", WS_TABSTOP, 282, y + 92, 100, 28, IDC_UNINSTALL);
			y += 140;

			Make(L"BUTTON", L"Liquid Glass", BS_GROUPBOX, 10, y, 480, 34 + 46 * kSliderCount, -1);
			y += 24;
			for (int i = 0; i < kSliderCount; i++)
			{
				Make(L"STATIC", kSliders[i].label, 0, 22, y, 300, 18, -1);
				Make(L"STATIC", L"", SS_RIGHT, 398, y, 80, 18, IDC_VALUE0 + i);
				HWND s = Make(TRACKBAR_CLASSW, L"", WS_TABSTOP | TBS_HORZ | TBS_NOTICKS, 16, y + 18, 466, 26, IDC_SLIDER0 + i);
				SendMessageW(s, TBM_SETRANGE, TRUE, MAKELPARAM(kSliders[i].lo, kSliders[i].hi));
				y += 46;
			}
			y += 18;

			Make(L"BUTTON", L"Apply", WS_TABSTOP | BS_DEFPUSHBUTTON, 10, y, 110, 30, IDC_APPLY);
			Make(L"BUTTON", L"Defaults", WS_TABSTOP, 130, y, 140, 30, IDC_DEFAULTS);
			Make(L"BUTTON", L"Open folder", WS_TABSTOP, 280, y, 110, 30, IDC_FOLDER);
			y += 42;
			Make(L"STATIC", L"Only title bars and frames that Windows draws change (File Explorer, Notepad, Control Panel...). "
			                L"Apps that draw their own title bar keep theirs.", 0, 12, y, 476, 34, -1);
		}

		LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
		{
			switch (msg)
			{
			case WM_CREATE:
				g.hwnd = hwnd;
				g.dpi = GetDpiForWindow(hwnd);
				CreateFonts();
				CreateControls();
				LoadConfig();
				ConfigToSliders();
				RefreshStatus();
				return 0;
			case WM_HSCROLL:
				UpdateValueLabels();
				return 0;
			case WM_COMMAND:
				switch (LOWORD(wp))
				{
				case IDC_DOWNLOAD: OnDownload(); return 0;
				case IDC_INSTALL: OnInstall(); return 0;
				case IDC_UNINSTALL: OnUninstall(); return 0;
				case IDC_APPLY:
					SlidersToConfig();
					SaveConfig();
					ApplyToDwm();
					RefreshStatus();
					return 0;
				case IDC_DEFAULTS:
					g.cfg = ConfigData{};
					ConfigToSliders();
					return 0;
				case IDC_FOLDER:
					ShellExecuteW(hwnd, L"open", Utils::GetCurrentDir().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
					return 0;
				}
				break;
			case WM_APP_REFRESH:
				g.busy = false;
				SetText(IDC_DOWNLOAD, L"Download symbols");
				if (!wp)
					MessageBoxW(hwnd, L"The symbols could not be downloaded. Check the internet connection and try again.", L"DWMLiquidGlass", MB_ICONERROR);
				else if (IsInstallTasks())
					RunMHostProcess();
				RefreshStatus();
				return 0;
			case WM_CTLCOLORSTATIC:
				if ((HWND)lp == GetDlgItem(hwnd, IDC_WARNING))
				{
					SetTextColor((HDC)wp, RGB(196, 43, 28));
					SetBkMode((HDC)wp, TRANSPARENT);
					return (LRESULT)GetSysColorBrush(COLOR_WINDOW);
				}
				SetBkMode((HDC)wp, TRANSPARENT);
				return (LRESULT)GetSysColorBrush(COLOR_WINDOW);
			case WM_DESTROY:
				PostQuitMessage(0);
				return 0;
			}
			return DefWindowProcW(hwnd, msg, wp, lp);
		}
	}

	int RunSettingsWindow(HINSTANCE instance)
	{
		INITCOMMONCONTROLSEX icc{ sizeof icc, ICC_BAR_CLASSES | ICC_STANDARD_CLASSES };
		InitCommonControlsEx(&icc);

		WNDCLASSEXW wc{ sizeof wc };
		wc.lpfnWndProc = WndProc;
		wc.hInstance = instance;
		wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
		wc.hbrBackground = GetSysColorBrush(COLOR_WINDOW);
		wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(101));
		wc.lpszClassName = L"DWMLiquidGlassSettings";
		RegisterClassExW(&wc);

		const UINT dpi = GetDpiForSystem();
		RECT r{ 0, 0, MulDiv(500, dpi, 96), MulDiv(640 + 46 * (kSliderCount - 5), dpi, 96) }; // 640 fits five sliders
		AdjustWindowRectExForDpi(&r, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE, 0, dpi);
		HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"DWMLiquidGlass", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
		                            CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, nullptr, nullptr, instance, nullptr);
		if (!hwnd)
			return 1;
		ShowWindow(hwnd, SW_SHOW);

		MSG msg;
		while (GetMessageW(&msg, nullptr, 0, 0))
		{
			if (!IsDialogMessageW(hwnd, &msg))
			{
				TranslateMessage(&msg);
				DispatchMessageW(&msg);
			}
		}
		return 0;
	}
}
