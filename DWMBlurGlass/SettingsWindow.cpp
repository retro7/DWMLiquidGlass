/**
 * FileName: SettingsWindow.cpp
 *
 * DWMLiquidGlass - a modified version of DWMBlurGlass (Copyright (C) 2024 Maplespe).
 * This file is part of DWMLiquidGlass and is distributed under the terms of the GNU Lesser
 * General Public License version 3 or later, like DWMBlurGlass.
 * See <https://www.gnu.org/licenses/lgpl-3.0.html>.
 *
 * The settings window: status (symbols, installed, running), install / uninstall, and the
 * Liquid Glass values. Drawn with Direct2D and DirectWrite in the style of Windows 11 (light or
 * dark, the accent colour, cards), with its own buttons and sliders: a click on a slider moves it
 * there and it follows the mouse while dragged; the wheel and the arrow keys step it. Changes are
 * saved and sent to DWM a moment after the last one, as Windows' own settings do.
*/
#include "framework.h"
#include "SettingsWindow.h"
#include "MHostHelper.h"
#include "Helper/Helper.h"
#include "Common.h"
#include "VersionHelper.h"
#include <commctrl.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <windowsx.h>
#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <thread>
#include <vector>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

using Microsoft::WRL::ComPtr;

namespace MDWMBlurGlass
{
	namespace
	{
		constexpr UINT WM_APP_REFRESH = WM_APP + 1;
		constexpr UINT WM_APP_STATUS = WM_APP + 2; // lParam: StatusInfo* from the checking thread
		constexpr UINT_PTR TIMER_APPLY = 1, TIMER_FEEDBACK = 2;
		constexpr float kWidth = 760.f;   // client width, DIPs

		// One slider per Liquid Glass value. `get` / `set` map the config to the slider value.
		struct SliderDef
		{
			const wchar_t* label;
			int lo, hi;
			const wchar_t* unit;
			int column;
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
			{ L"Frost (blur)", 0, 40, L"px", 0,
				[](const ConfigData& c) { return (int)std::lround(c.customBlurAmount); },
				[](ConfigData& c, int v) { c.customBlurAmount = (float)v; } },
			{ L"Saturation", 100, 200, L"%", 0,
				[](const ConfigData& c) { return (int)std::lround(c.lgSaturation * 100); },
				[](ConfigData& c, int v) { c.lgSaturation = v / 100.f; } },
			{ L"Even brightness (no muddy grey)", 0, 100, L"%", 0,
				[](const ConfigData& c) { return (int)std::lround(c.lgLuminosity * 100); },
				[](ConfigData& c, int v) { c.lgLuminosity = v / 100.f; } },
			{ L"Edge light", 0, 100, L"%", 0,
				[](const ConfigData& c) { return (int)std::lround(c.lgEdgeLight * 100); },
				[](ConfigData& c, int v) { c.lgEdgeLight = v / 100.f; } },
			{ L"Sheen from the top edge", 0, 50, L"%", 0,
				[](const ConfigData& c) { return (int)std::lround(c.lgSheen * 100); },
				[](ConfigData& c, int v) { c.lgSheen = v / 100.f; } },
			{ L"Dark glass: colour over the backdrop", 10, 95, L"%", 1,
				[](const ConfigData& c) { return AlphaPercent(c.activeBlendColorDark); },
				[](ConfigData& c, int v) { c.activeBlendColorDark = WithAlphaPercent(c.activeBlendColorDark, v);
				                           c.inactiveBlendColorDark = WithAlphaPercent(c.inactiveBlendColorDark, v); } },
			{ L"Light glass: colour over the backdrop", 10, 95, L"%", 1,
				[](const ConfigData& c) { return AlphaPercent(c.activeBlendColor); },
				[](ConfigData& c, int v) { c.activeBlendColor = WithAlphaPercent(c.activeBlendColor, v);
				                           c.inactiveBlendColor = WithAlphaPercent(c.inactiveBlendColor, v); } },
			{ L"Lens at the top edge", 0, 100, L"%", 1,
				[](const ConfigData& c) { return (int)std::lround(c.lgLens * 100); },
				[](ConfigData& c, int v) { c.lgLens = v / 100.f; } },
			{ L"Lens width", 2, 20, L"px", 1,
				[](const ConfigData& c) { return (int)std::lround(c.lgLensWidth); },
				[](ConfigData& c, int v) { c.lgLensWidth = (float)v; } },
		};
		constexpr int kSliderCount = (int)std::size(kSliders);

		// ---------------------------------------------------------------- colours (Windows 11)

		D2D1_COLOR_F Rgb(UINT32 rgb, float a = 1.f)
		{
			return D2D1::ColorF(((rgb >> 16) & 0xFF) / 255.f, ((rgb >> 8) & 0xFF) / 255.f, (rgb & 0xFF) / 255.f, a);
		}
		D2D1_COLOR_F Mix(const D2D1_COLOR_F& a, const D2D1_COLOR_F& b, float t)
		{
			return D2D1::ColorF(a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t);
		}

		struct Theme
		{
			bool dark = false;
			D2D1_COLOR_F background, card, cardStroke, text, text2, textDisabled;
			D2D1_COLOR_F control, controlHover, controlPressed, controlStroke, controlStrokeBottom;
			D2D1_COLOR_F track, thumb, thumbStroke;
			D2D1_COLOR_F accent, accentHover, accentPressed, accentDisabled, onAccent;
			D2D1_COLOR_F success, caution, critical, neutral;
		};

		bool SystemUsesDarkMode()
		{
			// DWMLG_THEME=dark or light overrides the system setting (to check both looks)
			wchar_t forced[16]{};
			if (GetEnvironmentVariableW(L"DWMLG_THEME", forced, 16))
				return _wcsicmp(forced, L"dark") == 0;
			DWORD value = 1, size = sizeof value;
			RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme",
			             RRF_RT_REG_DWORD, nullptr, &value, &size);
			return value == 0;
		}

		D2D1_COLOR_F SystemAccent()
		{
			DWORD abgr = 0, size = sizeof abgr;
			if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\DWM", L"AccentColor", RRF_RT_REG_DWORD, nullptr, &abgr, &size) != ERROR_SUCCESS)
				return Rgb(0x0067C0);
			return D2D1::ColorF((abgr & 0xFF) / 255.f, ((abgr >> 8) & 0xFF) / 255.f, ((abgr >> 16) & 0xFF) / 255.f, 1.f);
		}

		Theme MakeTheme()
		{
			Theme t;
			t.dark = SystemUsesDarkMode();
			const D2D1_COLOR_F accent = SystemAccent();
			const auto white = D2D1::ColorF(1, 1, 1, 1), black = D2D1::ColorF(0, 0, 0, 1);
			if (!t.dark)
			{
				t.background = Rgb(0xF3F3F3); t.card = Rgb(0xFFFFFF); t.cardStroke = Rgb(0xE5E5E5);
				t.text = Rgb(0x1B1B1B); t.text2 = Rgb(0x5F5F5F); t.textDisabled = Rgb(0xA3A3A3);
				t.control = Rgb(0xFBFBFB); t.controlHover = Rgb(0xF6F6F6); t.controlPressed = Rgb(0xF0F0F0);
				t.controlStroke = Rgb(0xE5E5E5); t.controlStrokeBottom = Rgb(0xCCCCCC);
				t.track = Rgb(0xC2C2C2); t.thumb = Rgb(0xFFFFFF); t.thumbStroke = Rgb(0xDADADA);
				t.accent = Mix(accent, black, 0.15f); t.onAccent = white;
				t.accentDisabled = Rgb(0xC5C5C5);
				t.success = Rgb(0x0F7B0F); t.caution = Rgb(0x9D5D00); t.critical = Rgb(0xC42B1C); t.neutral = Rgb(0x5F5F5F);
			}
			else
			{
				t.background = Rgb(0x202020); t.card = Rgb(0x2B2B2B); t.cardStroke = Rgb(0x1D1D1D);
				t.text = Rgb(0xFFFFFF); t.text2 = Rgb(0xC8C8C8); t.textDisabled = Rgb(0x787878);
				t.control = Rgb(0x373737); t.controlHover = Rgb(0x3D3D3D); t.controlPressed = Rgb(0x323232);
				t.controlStroke = Rgb(0x424242); t.controlStrokeBottom = Rgb(0x3A3A3A);
				t.track = Rgb(0x6E6E6E); t.thumb = Rgb(0x454545); t.thumbStroke = Rgb(0x505050);
				t.accent = Mix(accent, white, 0.45f); t.onAccent = black;
				t.accentDisabled = Rgb(0x434343);
				t.success = Rgb(0x6CCB5F); t.caution = Rgb(0xFCE100); t.critical = Rgb(0xFF99A4); t.neutral = Rgb(0xC8C8C8);
			}
			t.accentHover = Mix(t.accent, t.background, 0.10f);
			t.accentPressed = Mix(t.accent, t.background, 0.20f);
			return t;
		}

		// ---------------------------------------------------------------- state

		enum class Kind { Button, Slider };
		enum class Style { Standard, Accent, Subtle };
		enum class Level { Success, Caution, Critical, Neutral };

		struct Control
		{
			Kind kind = Kind::Button;
			D2D1_RECT_F rect{};
			std::wstring text;
			Style style = Style::Standard;
			bool enabled = true;
			bool visible = true;
			std::function<void()> onClick;
			int slider = -1; // kSliders index
			int value = 0;
		};

		struct State
		{
			HWND hwnd = nullptr;
			UINT dpi = 96;
			ConfigData cfg{};
			bool busy = false;      // downloading symbols
			bool checking = false;  // the status check runs on its own thread
			size_t missing = 0;     // needed DWM functions missing, from the last check

			ComPtr<ID2D1Factory> d2d;
			ComPtr<ID2D1HwndRenderTarget> rt;
			ComPtr<ID2D1SolidColorBrush> brush;
			ComPtr<IDWriteFactory> dwrite;
			ComPtr<IDWriteTextFormat> fTitle, fSubtitle, fHeading, fBody, fSmall, fValue, fButton, fIcon, fIconLarge;
			Theme th;

			std::vector<Control> controls;
			int hover = -1, pressed = -1, focus = -1;
			bool focusVisible = false;

			// status card
			Level level = Level::Neutral;
			std::wstring statusTitle, statusDetail, warning, feedback;
			float statusHeight = 104.f;
			D2D1_RECT_F statusCard{}, lookCard{};
			float footerY = 0.f, clientHeight = 640.f;
			int idDownload = -1, idInstall = -1, idDefaults = -1, idFolder = -1;
		} g;

		std::wstring ConfigPath() { return Utils::GetCurrentDir() + L"\\data\\config.ini"; }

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

		bool RunningInDwm()
		{
			return FindWindowExW(HWND_MESSAGE, nullptr, DWMBlurGlassNotifyClassName, nullptr) != nullptr;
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

		void Message(const wchar_t* instruction, const std::wstring& content, PCWSTR icon)
		{
			TaskDialog(g.hwnd, nullptr, L"DWMLiquidGlass", instruction, content.c_str(), TDCBF_OK_BUTTON, icon, nullptr);
		}

		float ToDip(int px) { return px * 96.f / static_cast<float>(g.dpi); }
		void Redraw() { InvalidateRect(g.hwnd, nullptr, FALSE); }

		// ---------------------------------------------------------------- text

		ComPtr<IDWriteTextFormat> MakeFormat(const wchar_t* family, float size, DWRITE_FONT_WEIGHT weight)
		{
			ComPtr<IDWriteTextFormat> f;
			g.dwrite->CreateTextFormat(family, nullptr, weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size, L"", &f);
			if (f)
				f->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);
			return f;
		}

		void CreateTextFormats()
		{
			g.fTitle = MakeFormat(L"Segoe UI Variable Display", 24.f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
			g.fSubtitle = MakeFormat(L"Segoe UI Variable Text", 13.f, DWRITE_FONT_WEIGHT_NORMAL);
			g.fHeading = MakeFormat(L"Segoe UI Variable Text", 15.f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
			g.fBody = MakeFormat(L"Segoe UI Variable Text", 14.f, DWRITE_FONT_WEIGHT_NORMAL);
			g.fSmall = MakeFormat(L"Segoe UI Variable Text", 12.f, DWRITE_FONT_WEIGHT_NORMAL);
			g.fValue = MakeFormat(L"Segoe UI Variable Text", 13.f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
			g.fValue->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
			g.fButton = MakeFormat(L"Segoe UI Variable Text", 14.f, DWRITE_FONT_WEIGHT_NORMAL);
			g.fButton->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
			g.fButton->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
			g.fButton->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
			g.fIcon = MakeFormat(L"Segoe Fluent Icons", 16.f, DWRITE_FONT_WEIGHT_NORMAL);
			g.fIcon->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
			g.fIcon->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
			g.fIconLarge = MakeFormat(L"Segoe Fluent Icons", 20.f, DWRITE_FONT_WEIGHT_NORMAL);
			g.fIconLarge->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
			g.fIconLarge->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
		}

		float TextWidth(IDWriteTextFormat* format, const std::wstring& text)
		{
			ComPtr<IDWriteTextLayout> layout;
			if (FAILED(g.dwrite->CreateTextLayout(text.c_str(), (UINT32)text.size(), format, 2000.f, 100.f, &layout)))
				return 0.f;
			DWRITE_TEXT_METRICS m{};
			layout->GetMetrics(&m);
			return m.widthIncludingTrailingWhitespace;
		}

		float TextHeight(IDWriteTextFormat* format, const std::wstring& text, float width)
		{
			ComPtr<IDWriteTextLayout> layout;
			if (text.empty() || FAILED(g.dwrite->CreateTextLayout(text.c_str(), (UINT32)text.size(), format, width, 1000.f, &layout)))
				return 0.f;
			DWRITE_TEXT_METRICS m{};
			layout->GetMetrics(&m);
			return m.height;
		}

		// ---------------------------------------------------------------- status

		// What the status card shows. Checking walks DWM's symbols (seconds), so it runs on a thread
		// of its own and the window opens at once.
		struct StatusInfo
		{
			bool symbols = false, installed = false, running = false, upstream = false;
			size_t missing = 0, unused = 0;
		};

		StatusInfo CheckStatus()
		{
			StatusInfo s;
			s.symbols = MHostGetSymbolState();
			if (s.symbols)
			{
				// only the functions this build of Windows needs count: some are used only on
				// older builds, or were replaced
				const size_t all = MHostMissingFunctions(false).size();
				s.missing = MHostMissingFunctions(true, false).size();
				s.unused = all - s.missing;
			}
			s.installed = IsInstallTasks();
			s.running = RunningInDwm();
			s.upstream = IsUpstreamDWMBlurGlassLoaded();
			return s;
		}

		void UpdateButtons(const StatusInfo* s)
		{
			auto& download = g.controls[g.idDownload];
			auto& install = g.controls[g.idInstall];
			const bool idle = !g.busy && !g.checking;
			download.text = g.busy ? L"Downloading\u2026" : s && s->symbols ? L"Update symbols" : L"Download symbols";
			download.style = s && !s->symbols ? Style::Accent : Style::Standard;
			download.enabled = idle;
			install.text = s && s->installed ? L"Uninstall" : L"Install";
			install.style = s && s->installed ? Style::Standard : Style::Accent;
			install.enabled = idle && s && (s->installed || (s->symbols && !s->missing && !s->upstream));
		}

		void ApplyStatus(const StatusInfo& s)
		{
			g.missing = s.missing;
			std::wstring detail = L"Windows build " + std::to_wstring(os::buildNumber) + L"  \u00B7  ";
			if (!s.symbols)
				detail += L"DWM symbols not downloaded";
			else if (s.missing)
				detail += std::to_wstring(s.missing) + L" needed DWM functions missing";
			else
				detail += L"DWM symbols found";

			g.warning.clear();
			if (s.upstream)
			{
				g.level = Level::Critical;
				g.statusTitle = L"DWMBlurGlass is running inside DWM";
				g.warning = L"Uninstall DWMBlurGlass and sign out and back in first: both change the same parts of DWM.";
			}
			else if (!s.symbols)
			{
				g.level = Level::Caution;
				g.statusTitle = L"Download the DWM symbols first";
				g.warning = L"They come from Microsoft's symbol server and tell DWMLiquidGlass where DWM's functions are.";
			}
			else if (s.missing)
			{
				g.level = Level::Critical;
				g.statusTitle = L"This build of Windows is not supported yet";
				g.warning = std::to_wstring(s.missing) + L" DWM functions this build needs were not found in its symbols.";
			}
			else if (s.running)
			{
				g.level = Level::Success;
				g.statusTitle = L"Running inside DWM";
			}
			else if (s.installed)
			{
				g.level = Level::Caution;
				g.statusTitle = L"Installed, not running";
				g.warning = L"It starts when you sign in. Uninstall and install again to start it now.";
			}
			else
			{
				g.level = Level::Neutral;
				g.statusTitle = L"Not installed";
			}
			g.statusDetail = detail + (s.installed ? L"  \u00B7  starts at sign-in" : L"");
			UpdateButtons(&s);
		}

		void ShowChecking()
		{
			g.level = Level::Neutral;
			g.statusTitle = L"Checking\u2026";
			g.statusDetail = L"Windows build " + std::to_wstring(os::buildNumber) + L"  \u00B7  reading DWM's symbols";
			g.warning.clear();
			UpdateButtons(nullptr);
		}

		void Layout();

		void RefreshStatusAsync()
		{
			if (g.checking)
				return;
			g.checking = true;
			ShowChecking();
			Layout();
			InvalidateRect(g.hwnd, nullptr, FALSE);
			std::thread([hwnd = g.hwnd]
			{
				// the Task Scheduler (IsInstallTasks) is a COM API
				const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
				auto status = new StatusInfo(CheckStatus());
				if (SUCCEEDED(com))
					CoUninitialize();
				if (!PostMessageW(hwnd, WM_APP_STATUS, 0, reinterpret_cast<LPARAM>(status)))
					delete status;
			}).detach();
		}

		// ---------------------------------------------------------------- layout

		void Layout()
		{
			const float m = 24.f;
			const float cardW = kWidth - 2 * m;

			// status card: the text on the left, the buttons on the right
			auto& download = g.controls[g.idDownload];
			auto& install = g.controls[g.idInstall];
			const float bw1 = (std::max)(96.f, TextWidth(g.fButton.Get(), download.text) + 28.f);
			const float bw2 = (std::max)(96.f, TextWidth(g.fButton.Get(), L"Uninstall") + 28.f);
			const float textW = cardW - 20 - 52 - bw1 - bw2 - 8 - 20 - 16;
			const float textH = TextHeight(g.fSmall.Get(), g.statusDetail, textW) +
			                    (g.warning.empty() ? 0.f : 6.f + TextHeight(g.fSmall.Get(), g.warning, textW));
			g.statusHeight = (std::max)(88.f, 20 + 22 + 4 + textH + 20);
			g.statusCard = D2D1::RectF(m, 92, m + cardW, 92 + g.statusHeight);
			const float by = g.statusCard.top + (g.statusHeight - 32) / 2;
			install.rect = D2D1::RectF(g.statusCard.right - 20 - bw2, by, g.statusCard.right - 20, by + 32);
			download.rect = D2D1::RectF(install.rect.left - 8 - bw1, by, install.rect.left - 8, by + 32);

			// look card: two columns of sliders
			const float top = g.statusCard.bottom + 16;
			const float rowH = 60.f;
			const int rows = 5;
			g.lookCard = D2D1::RectF(m, top, m + cardW, top + 68 + rows * rowH + 8);
			auto& defaults = g.controls[g.idDefaults];
			const float dw = TextWidth(g.fButton.Get(), defaults.text) + 24.f;
			defaults.rect = D2D1::RectF(g.lookCard.right - 16 - dw, top + 12, g.lookCard.right - 16, top + 44);
			const float colW = (cardW - 40 - 40) / 2;
			int rowInColumn[2]{};
			for (auto& c : g.controls)
			{
				if (c.kind != Kind::Slider)
					continue;
				const int col = kSliders[c.slider].column;
				const float x = g.lookCard.left + 20 + col * (colW + 40);
				const float y = top + 68 + rowInColumn[col]++ * rowH;
				c.rect = D2D1::RectF(x, y, x + colW, y + 52);
			}

			// footer
			g.footerY = g.lookCard.bottom + 16;
			auto& folder = g.controls[g.idFolder];
			const float fw = TextWidth(g.fButton.Get(), folder.text) + 28.f;
			folder.rect = D2D1::RectF(kWidth - m - fw, g.footerY, kWidth - m, g.footerY + 32);
			g.clientHeight = g.footerY + 40 + 16;
		}

		// sizes the window to the layout (the status card grows with its text)
		void FitWindow()
		{
			if (!g.hwnd)
				return;
			const DWORD style = (DWORD)GetWindowLongPtrW(g.hwnd, GWL_STYLE);
			RECT r{ 0, 0, MulDiv((int)kWidth, g.dpi, 96), MulDiv((int)std::ceil(g.clientHeight), g.dpi, 96) };
			AdjustWindowRectExForDpi(&r, style, FALSE, 0, g.dpi);
			RECT current{};
			GetWindowRect(g.hwnd, &current);
			if (current.bottom - current.top != r.bottom - r.top || current.right - current.left != r.right - r.left)
				SetWindowPos(g.hwnd, nullptr, 0, 0, r.right - r.left, r.bottom - r.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
		}

		// the area of a slider the thumb moves along
		void SliderTrack(const Control& c, float& x0, float& x1, float& cy)
		{
			x0 = c.rect.left + 10;
			x1 = c.rect.right - 10;
			cy = c.rect.top + 36;
		}

		float SliderX(const Control& c)
		{
			float x0, x1, cy;
			SliderTrack(c, x0, x1, cy);
			const auto& d = kSliders[c.slider];
			return x0 + (x1 - x0) * (c.value - d.lo) / static_cast<float>(d.hi - d.lo);
		}

		// ---------------------------------------------------------------- values

		void ScheduleApply()
		{
			// saved and sent to DWM shortly after the last change, not on every step
			SetTimer(g.hwnd, TIMER_APPLY, 350, nullptr);
		}

		void SetSliderValue(int index, int value)
		{
			auto& c = g.controls[index];
			const auto& d = kSliders[c.slider];
			value = std::clamp(value, d.lo, d.hi);
			if (value == c.value)
				return;
			c.value = value;
			d.set(g.cfg, value);
			ScheduleApply();
			Redraw();
		}

		void SetSliderFromX(int index, float x)
		{
			const auto& c = g.controls[index];
			float x0, x1, cy;
			SliderTrack(c, x0, x1, cy);
			const auto& d = kSliders[c.slider];
			const float t = std::clamp((x - x0) / (x1 - x0), 0.f, 1.f);
			SetSliderValue(index, d.lo + (int)std::lround(t * (d.hi - d.lo)));
		}

		void ConfigToSliders()
		{
			for (auto& c : g.controls)
				if (c.kind == Kind::Slider)
					c.value = std::clamp(kSliders[c.slider].get(g.cfg), kSliders[c.slider].lo, kSliders[c.slider].hi);
		}

		// ---------------------------------------------------------------- actions

		void OnInstall()
		{
			if (IsInstallTasks())
			{
				std::wstring err;
				StopMHostProcess();
				if (!DeleteScheduledTasks(err))
					Message(L"Uninstalling failed", err, TD_ERROR_ICON);
				Sleep(500);
				RefreshStatusAsync();
				return;
			}
			if (IsUpstreamDWMBlurGlassLoaded())
			{
				RefreshStatusAsync();
				return;
			}
			// the names, from the table the last status check loaded (no new walk of the symbols)
			const auto missing = g.missing ? MHostMissingFunctions(true, false) : std::vector<std::string>{};
			if (!missing.empty())
			{
				std::wstring text = std::to_wstring(missing.size()) + L" of the DWM functions DWMLiquidGlass needs on this build of "
					L"Windows (" + std::to_wstring(os::buildNumber) + L") were not found in its symbols, for example:\n\n";
				for (size_t i = 0; i < missing.size() && i < 8; i++)
					text += L"   " + std::wstring(missing[i].begin(), missing[i].end()) + L"\n";
				text += L"\nIt would not start inside DWM, so it was not installed.";
				Message(L"This build of Windows is not supported yet", text, TD_WARNING_ICON);
				return;
			}
			KillTimer(g.hwnd, TIMER_APPLY);
			SaveConfig(); // DWM reads it as soon as the extension loads
			std::wstring err;
			if (!InstallScheduledTasks(err))
			{
				Message(L"Installing failed", err, TD_ERROR_ICON);
				return;
			}
			if (MHostGetSymbolState())
				RunMHostProcess();
			Sleep(800);
			RefreshStatusAsync();
		}

		void OnDownload()
		{
			g.busy = true;
			UpdateButtons(nullptr);
			Layout();
			Redraw();
			std::thread([hwnd = g.hwnd]
			{
				const bool ok = MHostDownloadSymbol();
				PostMessageW(hwnd, WM_APP_REFRESH, ok ? 1 : 0, 0);
			}).detach();
		}

		void OnDefaults()
		{
			g.cfg = ConfigData{};
			ConfigToSliders();
			ScheduleApply();
			Redraw();
		}

		void CreateControls()
		{
			g.controls.clear();
			auto add = [](Control c) { g.controls.push_back(std::move(c)); return (int)g.controls.size() - 1; };
			g.idDownload = add({ Kind::Button, {}, L"Download symbols", Style::Standard, true, true, OnDownload });
			g.idInstall = add({ Kind::Button, {}, L"Install", Style::Accent, true, true, OnInstall });
			g.idDefaults = add({ Kind::Button, {}, L"Defaults", Style::Subtle, true, true, OnDefaults });
			for (int i = 0; i < kSliderCount; i++)
			{
				Control c;
				c.kind = Kind::Slider;
				c.slider = i;
				add(c);
			}
			g.idFolder = add({ Kind::Button, {}, L"Open folder", Style::Standard, true, true,
				[] { ShellExecuteW(g.hwnd, L"open", Utils::GetCurrentDir().c_str(), nullptr, nullptr, SW_SHOWNORMAL); } });
		}

		// ---------------------------------------------------------------- drawing

		void Fill(const D2D1_RECT_F& r, float radius, const D2D1_COLOR_F& color)
		{
			g.brush->SetColor(color);
			g.rt->FillRoundedRectangle(D2D1::RoundedRect(r, radius, radius), g.brush.Get());
		}

		void Stroke(const D2D1_RECT_F& r, float radius, const D2D1_COLOR_F& color, float width = 1.f)
		{
			g.brush->SetColor(color);
			const float h = width / 2;
			g.rt->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(r.left + h, r.top + h, r.right - h, r.bottom - h), radius, radius), g.brush.Get(), width);
		}

		void Text(const std::wstring& text, IDWriteTextFormat* format, const D2D1_RECT_F& r, const D2D1_COLOR_F& color)
		{
			g.brush->SetColor(color);
			g.rt->DrawText(text.c_str(), (UINT32)text.size(), format, r, g.brush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
		}

		void DrawFocus(const D2D1_RECT_F& r, float radius)
		{
			Stroke(D2D1::RectF(r.left - 3, r.top - 3, r.right + 3, r.bottom + 3), radius + 3, g.th.text, 2.f);
		}

		void DrawButton(int index)
		{
			const auto& c = g.controls[index];
			if (!c.visible)
				return;
			const bool hot = g.hover == index && c.enabled, down = g.pressed == index && hot;
			D2D1_COLOR_F fill, text;
			if (c.style == Style::Accent)
			{
				fill = !c.enabled ? g.th.accentDisabled : down ? g.th.accentPressed : hot ? g.th.accentHover : g.th.accent;
				text = !c.enabled && !g.th.dark ? D2D1::ColorF(1, 1, 1, 1) : !c.enabled ? g.th.textDisabled : g.th.onAccent;
				Fill(c.rect, 4, fill);
			}
			else if (c.style == Style::Standard)
			{
				fill = down ? g.th.controlPressed : hot ? g.th.controlHover : g.th.control;
				text = !c.enabled ? g.th.textDisabled : down ? g.th.text2 : g.th.text;
				Fill(c.rect, 4, fill);
				Stroke(c.rect, 4, g.th.controlStroke);
				if (!down)
				{
					// the slightly darker bottom edge of a Windows 11 button
					g.brush->SetColor(g.th.controlStrokeBottom);
					g.rt->DrawLine(D2D1::Point2F(c.rect.left + 4, c.rect.bottom - 0.5f), D2D1::Point2F(c.rect.right - 4, c.rect.bottom - 0.5f), g.brush.Get(), 1.f);
				}
			}
			else
			{
				if (hot)
					Fill(c.rect, 4, down ? g.th.controlPressed : g.th.controlHover);
				text = !c.enabled ? g.th.textDisabled : down ? g.th.text2 : g.th.text;
			}
			Text(c.text, g.fButton.Get(), c.rect, text);
			if (g.focus == index && g.focusVisible)
				DrawFocus(c.rect, 4);
		}

		void DrawSlider(int index)
		{
			const auto& c = g.controls[index];
			const auto& d = kSliders[c.slider];
			Text(d.label, g.fBody.Get(), D2D1::RectF(c.rect.left, c.rect.top, c.rect.right - 70, c.rect.top + 22), g.th.text);
			Text(std::to_wstring(c.value) + L" " + d.unit, g.fValue.Get(), D2D1::RectF(c.rect.right - 70, c.rect.top + 1, c.rect.right, c.rect.top + 22), g.th.text2);

			float x0, x1, cy;
			SliderTrack(c, x0, x1, cy);
			const float x = SliderX(c);
			Fill(D2D1::RectF(x0, cy - 2, x1, cy + 2), 2, g.th.track);
			Fill(D2D1::RectF(x0, cy - 2, x, cy + 2), 2, g.th.accent);

			const bool hot = g.hover == index, down = g.pressed == index;
			g.brush->SetColor(g.th.thumb);
			g.rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x, cy), 10, 10), g.brush.Get());
			g.brush->SetColor(g.th.thumbStroke);
			g.rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(x, cy), 10, 10), g.brush.Get(), 1.f);
			const float inner = down ? 5.f : hot ? 7.f : 6.f;
			g.brush->SetColor(g.th.accent);
			g.rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x, cy), inner, inner), g.brush.Get());
			if (g.focus == index && g.focusVisible)
				DrawFocus(D2D1::RectF(x0 - 10, cy - 12, x1 + 10, cy + 12), 12);
		}

		void DrawCard(const D2D1_RECT_F& r)
		{
			Fill(r, 8, g.th.card);
			Stroke(r, 8, g.th.cardStroke);
		}

		void DrawLogo(float x, float y, float size)
		{
			// a small slab of glass: the accent colour, lighter towards the top, a bright top edge
			ComPtr<ID2D1GradientStopCollection> stops;
			const D2D1_GRADIENT_STOP gs[2]{ { 0.f, Mix(g.th.accent, D2D1::ColorF(1, 1, 1, 1), 0.55f) }, { 1.f, g.th.accent } };
			g.rt->CreateGradientStopCollection(gs, 2, &stops);
			ComPtr<ID2D1LinearGradientBrush> gradient;
			g.rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(x, y), D2D1::Point2F(x, y + size)), stops.Get(), &gradient);
			const auto rr = D2D1::RoundedRect(D2D1::RectF(x, y, x + size, y + size), size * 0.28f, size * 0.28f);
			if (gradient)
				g.rt->FillRoundedRectangle(rr, gradient.Get());
			g.brush->SetColor(D2D1::ColorF(1, 1, 1, 0.85f));
			g.rt->DrawLine(D2D1::Point2F(x + size * 0.25f, y + 2.5f), D2D1::Point2F(x + size * 0.75f, y + 2.5f), g.brush.Get(), 1.5f);
			g.brush->SetColor(D2D1::ColorF(1, 1, 1, 0.35f));
			g.rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x + size * 0.2f, y + size * 0.42f, x + size * 0.8f, y + size * 0.58f), 3, 3), g.brush.Get());
		}

		void Paint()
		{
			if (!g.rt)
			{
				RECT rc;
				GetClientRect(g.hwnd, &rc);
				if (FAILED(g.d2d->CreateHwndRenderTarget(D2D1::RenderTargetProperties(), D2D1::HwndRenderTargetProperties(g.hwnd, D2D1::SizeU(rc.right, rc.bottom)), &g.rt)))
					return;
				g.rt->SetDpi((float)g.dpi, (float)g.dpi);
				g.rt->CreateSolidColorBrush(D2D1::ColorF(0, 0, 0, 1), &g.brush);
			}
			g.rt->BeginDraw();
			g.rt->Clear(g.th.background);

			// header
			DrawLogo(24, 22, 40);
			Text(L"DWMLiquidGlass", g.fTitle.Get(), D2D1::RectF(76, 16, kWidth - 24, 50), g.th.text);
			Text(L"Liquid Glass title bars and frames for Windows  ·  a modified DWMBlurGlass by Maplespe (LGPL-3.0)", g.fSubtitle.Get(),
			     D2D1::RectF(76, 50, kWidth - 24, 70), g.th.text2);

			// status card
			DrawCard(g.statusCard);
			const D2D1_COLOR_F levelColor = g.level == Level::Success ? g.th.success : g.level == Level::Caution ? g.th.caution :
			                                g.level == Level::Critical ? g.th.critical : g.th.neutral;
			const float iconY = g.statusCard.top + 20;
			g.brush->SetColor(levelColor);
			g.rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(g.statusCard.left + 36, iconY + 16), 16, 16), g.brush.Get());
			const wchar_t* glyph = g.level == Level::Success ? L"" : g.level == Level::Neutral ? L"" : g.level == Level::Caution ? L"" : L"";
			Text(glyph, g.fIcon.Get(), D2D1::RectF(g.statusCard.left + 20, iconY, g.statusCard.left + 52, iconY + 32), g.th.dark ? D2D1::ColorF(0, 0, 0, 1) : D2D1::ColorF(1, 1, 1, 1));
			const float tx = g.statusCard.left + 72, tw = g.controls[g.idDownload].rect.left - 16 - tx;
			Text(g.statusTitle, g.fHeading.Get(), D2D1::RectF(tx, iconY - 2, tx + tw, iconY + 22), g.th.text);
			const float detailH = TextHeight(g.fSmall.Get(), g.statusDetail, tw);
			Text(g.statusDetail, g.fSmall.Get(), D2D1::RectF(tx, iconY + 24, tx + tw, iconY + 24 + detailH + 2), g.th.text2);
			if (!g.warning.empty())
			{
				const D2D1_COLOR_F warn = g.level == Level::Critical ? g.th.critical : g.th.text2;
				Text(g.warning, g.fSmall.Get(), D2D1::RectF(tx, iconY + 30 + detailH, tx + tw, g.statusCard.bottom - 8), warn);
			}
			DrawButton(g.idDownload);
			DrawButton(g.idInstall);

			// look card
			DrawCard(g.lookCard);
			Text(L"Look", g.fHeading.Get(), D2D1::RectF(g.lookCard.left + 20, g.lookCard.top + 14, g.lookCard.left + 300, g.lookCard.top + 36), g.th.text);
			Text(L"Changes apply as you move the sliders \u2014 this window's own title bar shows them.", g.fSmall.Get(),
			     D2D1::RectF(g.lookCard.left + 20, g.lookCard.top + 36, g.controls[g.idDefaults].rect.left - 8, g.lookCard.top + 54), g.th.text2);
			if (!g.feedback.empty())
			{
				const auto& d = g.controls[g.idDefaults].rect;
				Text(g.feedback, g.fValue.Get(), D2D1::RectF(d.left - 200, d.top + 7, d.left - 10, d.bottom), g.th.success);
			}
			DrawButton(g.idDefaults);
			for (int i = 0; i < (int)g.controls.size(); i++)
				if (g.controls[i].kind == Kind::Slider)
					DrawSlider(i);

			// footer
			Text(L"Only title bars and frames that Windows draws change (File Explorer, Notepad, Control Panel…). "
			     L"Apps that draw their own title bar keep theirs.", g.fSmall.Get(),
			     D2D1::RectF(24, g.footerY, g.controls[g.idFolder].rect.left - 24, g.footerY + 36), g.th.text2);
			DrawButton(g.idFolder);

			if (g.rt->EndDraw() == D2DERR_RECREATE_TARGET)
			{
				g.rt.Reset();
				g.brush.Reset();
				Redraw();
			}
		}

		// ---------------------------------------------------------------- input

		int HitTest(float x, float y)
		{
			for (int i = 0; i < (int)g.controls.size(); i++)
			{
				const auto& c = g.controls[i];
				if (!c.visible)
					continue;
				D2D1_RECT_F r = c.rect;
				if (c.kind == Kind::Slider)
				{
					// the track and the thumb, generously
					float x0, x1, cy;
					SliderTrack(c, x0, x1, cy);
					r = D2D1::RectF(x0 - 12, cy - 14, x1 + 12, cy + 14);
				}
				if (x >= r.left && x < r.right && y >= r.top && y < r.bottom)
					return i;
			}
			return -1;
		}

		void MoveFocus(bool forward)
		{
			const int n = (int)g.controls.size();
			int i = g.focus;
			for (int step = 0; step < n; step++)
			{
				i = forward ? (i + 1) % n : (i - 1 + n) % n;
				if (i < 0) i += n;
				if (g.controls[i].visible && g.controls[i].enabled)
				{
					g.focus = i;
					break;
				}
			}
			g.focusVisible = true;
			Redraw();
		}

		void Click(int index)
		{
			if (index < 0 || !g.controls[index].enabled || g.controls[index].kind != Kind::Button)
				return;
			if (auto action = g.controls[index].onClick)
				action();
		}

		void ApplyTheme()
		{
			g.th = MakeTheme();
			const BOOL dark = g.th.dark;
			DwmSetWindowAttribute(g.hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof dark);
			Redraw();
		}

		LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
		{
			switch (msg)
			{
			case WM_CREATE:
				g.hwnd = hwnd;
				g.dpi = GetDpiForWindow(hwnd);
				ApplyTheme();
				RefreshStatusAsync();
				return 0;
			case WM_ERASEBKGND:
				return 1;
			case WM_PAINT:
			{
				PAINTSTRUCT ps;
				BeginPaint(hwnd, &ps);
				Paint();
				EndPaint(hwnd, &ps);
				return 0;
			}
			case WM_SIZE:
				if (g.rt)
					g.rt->Resize(D2D1::SizeU(LOWORD(lp), HIWORD(lp)));
				Redraw();
				return 0;
			case WM_DPICHANGED:
			{
				g.dpi = HIWORD(wp);
				if (g.rt)
					g.rt->SetDpi((float)g.dpi, (float)g.dpi);
				const RECT* r = reinterpret_cast<const RECT*>(lp);
				SetWindowPos(hwnd, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
				return 0;
			}
			case WM_SETTINGCHANGE:
				if (lp && wcscmp(reinterpret_cast<LPCWSTR>(lp), L"ImmersiveColorSet") == 0)
					ApplyTheme();
				return 0;
			case WM_DWMCOLORIZATIONCOLORCHANGED:
				ApplyTheme();
				return 0;
			case WM_MOUSEMOVE:
			{
				const float x = ToDip(GET_X_LPARAM(lp)), y = ToDip(GET_Y_LPARAM(lp));
				if (g.pressed >= 0 && g.controls[g.pressed].kind == Kind::Slider)
				{
					SetSliderFromX(g.pressed, x);
					return 0;
				}
				const int hit = HitTest(x, y);
				if (hit != g.hover)
				{
					g.hover = hit;
					Redraw();
				}
				TRACKMOUSEEVENT tme{ sizeof tme, TME_LEAVE, hwnd, 0 };
				TrackMouseEvent(&tme);
				return 0;
			}
			case WM_MOUSELEAVE:
				if (g.hover >= 0 && g.pressed < 0)
				{
					g.hover = -1;
					Redraw();
				}
				return 0;
			case WM_LBUTTONDOWN:
			{
				const float x = ToDip(GET_X_LPARAM(lp)), y = ToDip(GET_Y_LPARAM(lp));
				const int hit = HitTest(x, y);
				if (hit < 0 || !g.controls[hit].enabled)
					return 0;
				g.pressed = hit;
				g.hover = hit;
				g.focus = hit;
				g.focusVisible = false;
				SetCapture(hwnd);
				if (g.controls[hit].kind == Kind::Slider)
					SetSliderFromX(hit, x); // a click moves the thumb there
				Redraw();
				return 0;
			}
			case WM_LBUTTONUP:
			{
				const int was = g.pressed;
				g.pressed = -1;
				ReleaseCapture();
				if (was >= 0 && g.controls[was].kind == Kind::Button)
				{
					const float x = ToDip(GET_X_LPARAM(lp)), y = ToDip(GET_Y_LPARAM(lp));
					if (HitTest(x, y) == was)
						Click(was);
				}
				Redraw();
				return 0;
			}
			case WM_CAPTURECHANGED:
				if (g.pressed >= 0 && reinterpret_cast<HWND>(lp) != hwnd)
				{
					g.pressed = -1;
					Redraw();
				}
				return 0;
			case WM_MOUSEWHEEL:
			{
				POINT pt{ GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
				ScreenToClient(hwnd, &pt);
				const int hit = HitTest(ToDip(pt.x), ToDip(pt.y));
				if (hit >= 0 && g.controls[hit].kind == Kind::Slider)
					SetSliderValue(hit, g.controls[hit].value + (GET_WHEEL_DELTA_WPARAM(wp) > 0 ? 1 : -1));
				return 0;
			}
			case WM_KEYDOWN:
			{
				if (wp == VK_TAB)
				{
					MoveFocus(GetKeyState(VK_SHIFT) >= 0);
					return 0;
				}
				if (g.focus < 0)
					return 0;
				auto& c = g.controls[g.focus];
				if (c.kind == Kind::Button && (wp == VK_SPACE || wp == VK_RETURN))
				{
					g.focusVisible = true;
					Click(g.focus);
					return 0;
				}
				if (c.kind == Kind::Slider)
				{
					const auto& d = kSliders[c.slider];
					const int page = (std::max)(1, (d.hi - d.lo) / 10);
					int v = c.value;
					switch (wp)
					{
					case VK_LEFT: case VK_DOWN: v -= 1; break;
					case VK_RIGHT: case VK_UP: v += 1; break;
					case VK_PRIOR: v += page; break;
					case VK_NEXT: v -= page; break;
					case VK_HOME: v = d.lo; break;
					case VK_END: v = d.hi; break;
					default: return 0;
					}
					g.focusVisible = true;
					SetSliderValue(g.focus, v);
				}
				return 0;
			}
			case WM_TIMER:
				if (wp == TIMER_APPLY)
				{
					KillTimer(hwnd, TIMER_APPLY);
					SaveConfig();
					if (RunningInDwm())
						ApplyToDwm();
					g.feedback = RunningInDwm() ? L"Saved and applied" : L"Saved";
					SetTimer(hwnd, TIMER_FEEDBACK, 2000, nullptr);
					Redraw();
				}
				else if (wp == TIMER_FEEDBACK)
				{
					KillTimer(hwnd, TIMER_FEEDBACK);
					g.feedback.clear();
					Redraw();
				}
				return 0;
			case WM_APP_REFRESH:
				g.busy = false;
				if (!wp)
					Message(L"The symbols could not be downloaded", L"Check the internet connection and try again.", TD_ERROR_ICON);
				else if (IsInstallTasks())
					RunMHostProcess();
				RefreshStatusAsync();
				return 0;
			case WM_APP_STATUS:
			{
				std::unique_ptr<StatusInfo> status{ reinterpret_cast<StatusInfo*>(lp) };
				g.checking = false;
				ApplyStatus(*status);
				Layout();
				FitWindow();
				Redraw();
				return 0;
			}
			case WM_CLOSE:
				// a change still waiting to be saved
				if (KillTimer(hwnd, TIMER_APPLY))
				{
					SaveConfig();
					if (RunningInDwm())
						ApplyToDwm();
				}
				DestroyWindow(hwnd);
				return 0;
			case WM_DESTROY:
				PostQuitMessage(0);
				return 0;
			}
			return DefWindowProcW(hwnd, msg, wp, lp);
		}
	}

	int RunSettingsWindow(HINSTANCE instance)
	{
		INITCOMMONCONTROLSEX icc{ sizeof icc, ICC_STANDARD_CLASSES };
		InitCommonControlsEx(&icc);
		if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, g.d2d.GetAddressOf())) ||
		    FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(g.dwrite.GetAddressOf()))))
			return 1;
		CreateTextFormats();
		CreateControls();
		LoadConfig();
		ConfigToSliders();
		ShowChecking();
		Layout();

		WNDCLASSEXW wc{ sizeof wc };
		wc.lpfnWndProc = WndProc;
		wc.hInstance = instance;
		wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
		wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(101));
		wc.lpszClassName = L"DWMLiquidGlassSettings";
		RegisterClassExW(&wc);

		const UINT dpi = GetDpiForSystem();
		const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
		RECT r{ 0, 0, MulDiv((int)kWidth, dpi, 96), MulDiv((int)std::ceil(g.clientHeight), dpi, 96) };
		AdjustWindowRectExForDpi(&r, style, FALSE, 0, dpi);
		HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"DWMLiquidGlass", style, CW_USEDEFAULT, CW_USEDEFAULT,
		                            r.right - r.left, r.bottom - r.top, nullptr, nullptr, instance, nullptr);
		if (!hwnd)
			return 1;
		// the window may be on a monitor with another DPI than the system's: size the client exactly
		if (const UINT windowDpi = GetDpiForWindow(hwnd); windowDpi != dpi)
		{
			RECT wr{ 0, 0, MulDiv((int)kWidth, windowDpi, 96), MulDiv((int)std::ceil(g.clientHeight), windowDpi, 96) };
			AdjustWindowRectExForDpi(&wr, style, FALSE, 0, windowDpi);
			SetWindowPos(hwnd, nullptr, 0, 0, wr.right - wr.left, wr.bottom - wr.top, SWP_NOMOVE | SWP_NOZORDER);
		}
		ShowWindow(hwnd, SW_SHOW);

		MSG msg;
		while (GetMessageW(&msg, nullptr, 0, 0))
		{
			TranslateMessage(&msg);
			DispatchMessageW(&msg);
		}
		return 0;
	}
}
