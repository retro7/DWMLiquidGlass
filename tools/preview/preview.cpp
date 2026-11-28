/**
 * FileName: preview.cpp
 *
 * DWMLiquidGlass - part of DWMLiquidGlass, distributed under the GNU LGPL version 3 or later.
 *
 * Renders the LiquidGlass brush in an ordinary window with the public Windows.UI.Composition
 * API, so the material can be looked at and tuned without loading anything into DWM. It uses the
 * same code as the extension (DWMBlurGlassExt/Backdrops/LiquidGlassBrush.hpp) and the same
 * settings file. Behind the glass: your desktop wallpaper (or --image), with a few title bars
 * and a large glass panel on top.
 *
 *   preview.exe [--config data\config.ini] [--image picture.png] [--shot out.png]
 *
 * --shot renders, saves a picture of the window and exits.
*/
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d3d11.h>
#include <d2d1_1.h>
#include <wincodec.h>
#include <dwrite.h>
#include <DispatcherQueue.h>
#include <string>

#include "winrt.h"
#include "winrt_impl.h"
#include "../../DWMBlurGlassExt/Backdrops/LiquidGlassBrush.hpp"

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "windowsapp.lib")
#pragma comment(lib, "CoreMessaging.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "ole32.lib")

namespace wuc = winrt::Windows::UI::Composition;
static const wchar_t* g_step = L"start";
using MDWMBlurGlass::ConfigData;

namespace
{
	wuc::Compositor g_compositor{ nullptr };
	wuc::CompositionGraphicsDevice g_graphics{ nullptr };
	wuc::Desktop::DesktopWindowTarget g_target{ nullptr };
	winrt::com_ptr<ID2D1Device> g_d2dDevice;
	wuc::CompositionSurfaceBrush g_lensMask{ nullptr };

	winrt::Windows::UI::Color ToColor(COLORREF c)
	{
		return { 255, GetRValue(c), GetGValue(c), GetBValue(c) };
	}
	float Alpha(COLORREF c) { return ((c >> 24) & 0xFF) / 255.f; }

	// Draws an image file (or a plain gradient if it cannot be read) into a surface of `w` x `h`.
	wuc::CompositionSurfaceBrush ImageBrush(const std::wstring& path, int w, int h)
	{
		auto surface = g_graphics.CreateDrawingSurface({ (float)w, (float)h },
			winrt::Windows::Graphics::DirectX::DirectXPixelFormat::B8G8R8A8UIntNormalized,
			winrt::Windows::Graphics::DirectX::DirectXAlphaMode::Premultiplied);
		auto interop = surface.as<ABI::Windows::UI::Composition::ICompositionDrawingSurfaceInterop>();
		POINT off{};
		winrt::com_ptr<ID2D1DeviceContext> dc;
		winrt::check_hresult(interop->BeginDraw(nullptr, IID_PPV_ARGS(dc.put()), &off));
		dc->SetTransform(D2D1::Matrix3x2F::Translation((float)off.x, (float)off.y));
		dc->Clear(D2D1::ColorF(0.1f, 0.12f, 0.2f));

		bool drawn = false;
		winrt::com_ptr<IWICImagingFactory> wic;
		if (!path.empty() && SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(wic.put()))))
		{
			winrt::com_ptr<IWICBitmapDecoder> dec;
			winrt::com_ptr<IWICBitmapFrameDecode> frame;
			winrt::com_ptr<IWICFormatConverter> conv;
			if (SUCCEEDED(wic->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, dec.put())) &&
			    SUCCEEDED(dec->GetFrame(0, frame.put())) && SUCCEEDED(wic->CreateFormatConverter(conv.put())) &&
			    SUCCEEDED(conv->Initialize(frame.get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)))
			{
				winrt::com_ptr<ID2D1Bitmap1> bmp;
				if (SUCCEEDED(dc->CreateBitmapFromWicBitmap(conv.get(), nullptr, bmp.put())))
				{
					// cover the window, cropping the longer side, like a wallpaper
					auto s = bmp->GetSize();
					float k = std::max(w / s.width, h / s.height);
					float dw = s.width * k, dh = s.height * k;
					dc->DrawBitmap(bmp.get(), D2D1::RectF((w - dw) / 2, (h - dh) / 2, (w + dw) / 2, (h + dh) / 2), 1.f, D2D1_INTERPOLATION_MODE_HIGH_QUALITY_CUBIC);
					drawn = true;
				}
			}
		}
		if (!drawn)
		{
			winrt::com_ptr<ID2D1SolidColorBrush> b;
			for (int i = 0; i < 12; i++)
			{
				dc->CreateSolidColorBrush(D2D1::ColorF(0.5f + 0.5f * sinf(i * 1.3f), 0.5f + 0.5f * sinf(i * 1.3f + 2), 0.5f + 0.5f * sinf(i * 1.3f + 4)), b.put());
				dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(w * (0.1f + 0.075f * i), h * (0.3f + 0.4f * ((i * 7) % 5) / 5.f)), 90, 90), b.get());
				b = nullptr;
			}
		}
		winrt::check_hresult(interop->EndDraw());
		return g_compositor.CreateSurfaceBrush(surface);
	}

	wuc::SpriteVisual Sprite(const wuc::ContainerVisual& parent, float x, float y, float w, float h, const wuc::CompositionBrush& brush)
	{
		auto v = g_compositor.CreateSpriteVisual();
		v.Offset({ x, y, 0 });
		v.Size({ w, h });
		v.Brush(brush);
		parent.Children().InsertAtTop(v);
		return v;
	}

	// The title and the caption buttons, as Windows draws them on a title bar (Segoe UI 9 pt, the
	// minimize / maximize / close glyphs of Segoe Fluent Icons), on a transparent surface.
	wuc::CompositionSurfaceBrush TitleText(const wchar_t* title, float w, float h, bool dark, float scale)
	{
		static winrt::com_ptr<IDWriteFactory> dwrite;
		if (!dwrite)
			winrt::check_hresult(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(dwrite.put())));
		auto surface = g_graphics.CreateDrawingSurface({ w, h }, winrt::Windows::Graphics::DirectX::DirectXPixelFormat::B8G8R8A8UIntNormalized,
		                                               winrt::Windows::Graphics::DirectX::DirectXAlphaMode::Premultiplied);
		auto interop = surface.as<ABI::Windows::UI::Composition::ICompositionDrawingSurfaceInterop>();
		POINT o{};
		winrt::com_ptr<ID2D1DeviceContext> dc;
		winrt::check_hresult(interop->BeginDraw(nullptr, IID_PPV_ARGS(dc.put()), &o));
		dc->Clear();
		dc->SetDpi(96.f * scale, 96.f * scale);
		const float ox = o.x / scale, oy = o.y / scale, lw = w / scale, lh = h / scale;
		winrt::com_ptr<ID2D1SolidColorBrush> ink;
		winrt::check_hresult(dc->CreateSolidColorBrush(dark ? D2D1::ColorF(1, 1, 1, 1) : D2D1::ColorF(0, 0, 0, 1), ink.put()));
		winrt::com_ptr<IDWriteTextFormat> text, icons;
		winrt::check_hresult(dwrite->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 12.f, L"", text.put()));
		winrt::check_hresult(dwrite->CreateTextFormat(L"Segoe Fluent Icons", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 10.f, L"", icons.put()));
		text->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
		icons->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
		icons->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
		dc->DrawText(title, (UINT32)wcslen(title), text.get(), D2D1::RectF(ox + 12, oy, ox + lw - 150, oy + lh), ink.get());
		const wchar_t* glyphs[3]{ L"", L"", L"" };
		for (int i = 0; i < 3; i++)
		{
			const float right = ox + lw - 46.f * (2 - i);
			dc->DrawText(glyphs[i], 1, icons.get(), D2D1::RectF(right - 46.f, oy, right, oy + lh), ink.get());
		}
		winrt::check_hresult(interop->EndDraw());
		return g_compositor.CreateSurfaceBrush(surface);
	}

	// A window-like stack: glass title bar on top of an opaque client area.
	void FakeWindow(const wuc::ContainerVisual& root, float x, float y, float w, float h, bool dark, const ConfigData& cfg,
	                const wuc::CompositionSurfaceBrush& edge, float scale, const wchar_t* title)
	{
		const float titleHeight = 32 * scale;
		COLORREF c = dark ? cfg.activeBlendColorDark : cfg.activeBlendColor;
		auto glass = MDWMBlurGlassExt::LiquidGlassBrush::Create(g_compositor, ToColor(c), Alpha(c), cfg.customBlurAmount, cfg.lgSaturation, edge, cfg.lgLuminosity, g_lensMask, cfg.lgLens);
		auto frame = g_compositor.CreateContainerVisual();
		frame.Offset({ x, y, 0 });
		frame.Size({ w, h });
		auto clip = g_compositor.CreateRectangleClip(0, 0, w, h, { 8 * scale, 8 * scale }, { 8 * scale, 8 * scale }, { 0, 0 }, { 0, 0 });
		frame.Clip(clip);
		root.Children().InsertAtTop(frame);
		Sprite(frame, 0, 0, w, titleHeight, glass);
		Sprite(frame, 0, 0, w, titleHeight, TitleText(title, w, titleHeight, dark, scale));
		Sprite(frame, 0, titleHeight, w, h - titleHeight, g_compositor.CreateColorBrush(dark ? winrt::Windows::UI::Color{ 255, 32, 32, 32 } : winrt::Windows::UI::Color{ 255, 249, 249, 249 }));
	}

	LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
	{
		if (msg == WM_DESTROY) { PostQuitMessage(0); return 0; }
		return DefWindowProcW(hwnd, msg, wp, lp);
	}
}

static int Run(HINSTANCE inst);

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int)
{
	try
	{
		return Run(inst);
	}
	catch (const winrt::hresult_error& e)
	{
		wchar_t text[512];
		swprintf_s(text, L"preview failed: 0x%08X %ls (step: %ls)", (unsigned)e.code(), e.message().c_str(), g_step);
		if (FILE* f = _wfopen(L"preview_error.txt", L"wb")) { fputws(text, f); fclose(f); }
		OutputDebugStringW(text);
		return 2;
	}
}

static int Run(HINSTANCE inst)
{
	SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
	winrt::init_apartment(winrt::apartment_type::single_threaded);

	std::wstring configPath, imagePath, shotPath;
	for (int i = 1; i < __argc; i++)
	{
		std::wstring a = __wargv[i];
		auto next = [&] { return i + 1 < __argc ? std::wstring(__wargv[++i]) : std::wstring(); };
		if (a == L"--config") configPath = next();
		else if (a == L"--image") imagePath = next();
		else if (a == L"--shot") shotPath = next();
	}
	ConfigData cfg = configPath.empty() ? ConfigData{} : ConfigData::LoadFromFile(configPath);
	if (imagePath.empty())
	{
		wchar_t wall[MAX_PATH]{};
		if (SystemParametersInfoW(SPI_GETDESKWALLPAPER, MAX_PATH, wall, 0)) imagePath = wall;
	}

	g_step = L"dispatcher queue";
	DispatcherQueueOptions dqo{ sizeof dqo, DQTYPE_THREAD_CURRENT, DQTAT_COM_STA };
	winrt::com_ptr<ABI::Windows::System::IDispatcherQueueController> dqc;
	winrt::check_hresult(CreateDispatcherQueueController(dqo, dqc.put()));

	WNDCLASSW wc{};
	wc.lpfnWndProc = WndProc;
	wc.hInstance = inst;
	wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
	wc.lpszClassName = L"DWMLiquidGlassPreview";
	RegisterClassW(&wc);
	const UINT dpi = GetDpiForSystem();
	const float scale = dpi / 96.f;
	const int W = MulDiv(1100, dpi, 96), H = MulDiv(640, dpi, 96);
	RECT r{ 0, 0, W, H };
	AdjustWindowRectExForDpi(&r, WS_OVERLAPPEDWINDOW, FALSE, WS_EX_NOREDIRECTIONBITMAP, dpi);
	HWND hwnd = CreateWindowExW(WS_EX_NOREDIRECTIONBITMAP, wc.lpszClassName, L"DWMLiquidGlass preview (not DWM)", WS_OVERLAPPEDWINDOW,
	                            CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, nullptr, nullptr, inst, nullptr);

	g_step = L"compositor";
	g_compositor = wuc::Compositor();
	auto desktopInterop = g_compositor.as<ABI::Windows::UI::Composition::Desktop::ICompositorDesktopInterop>();
	winrt::check_hresult(desktopInterop->CreateDesktopWindowTarget(hwnd, FALSE,
		reinterpret_cast<ABI::Windows::UI::Composition::Desktop::IDesktopWindowTarget**>(winrt::put_abi(g_target))));

	g_step = L"graphics device";
	winrt::com_ptr<ID3D11Device> d3d;
	winrt::check_hresult(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION, d3d.put(), nullptr, nullptr));
	winrt::com_ptr<ID2D1Factory1> d2dFactory;
	winrt::check_hresult(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, d2dFactory.put()));
	winrt::check_hresult(d2dFactory->CreateDevice(d3d.as<IDXGIDevice>().get(), g_d2dDevice.put()));
	winrt::check_hresult(g_compositor.as<ABI::Windows::UI::Composition::ICompositorInterop>()->CreateGraphicsDevice(
		g_d2dDevice.get(), reinterpret_cast<ABI::Windows::UI::Composition::ICompositionGraphicsDevice**>(winrt::put_abi(g_graphics))));

	auto root = g_compositor.CreateContainerVisual();
	root.Size({ (float)W, (float)H });
	g_target.Root(root);
	g_step = L"background image";
	Sprite(root, 0, 0, (float)W, (float)H, ImageBrush(imagePath, W, H));

	g_step = L"edge light";
	auto edge = MDWMBlurGlassExt::LiquidGlassBrush::CreateEdgeLight(g_compositor, g_graphics, cfg.lgEdgeLight, cfg.lgSheen);
	g_lensMask = MDWMBlurGlassExt::LiquidGlassBrush::CreateLensMask(g_compositor, g_graphics, cfg.lgLensWidth);
	if (GetEnvironmentVariableW(L"LG_DIAG", nullptr, 0))
	{
		FILE* f = _wfopen(L"preview_diag.txt", L"wb");
		auto tryOne = [&](const wchar_t* what, auto&& fn) {
			try { fn(); fwprintf(f, L"ok    %ls\r\n", what); }
			catch (const winrt::hresult_error& e) { fwprintf(f, L"FAIL  %ls: 0x%08X %ls\r\n", what, (unsigned)e.code(), e.message().c_str()); }
		};
		auto col = winrt::Windows::UI::Color{ 255, 32, 32, 34 };
		tryOne(L"glass only", [&] { MDWMBlurGlassExt::LiquidGlassBrush::Create(g_compositor, col, 0.72f, 0.f, 1.f, nullptr); });
		tryOne(L"+ blur", [&] { MDWMBlurGlassExt::LiquidGlassBrush::Create(g_compositor, col, 0.72f, 3.f, 1.f, nullptr); });
		tryOne(L"+ saturation", [&] { MDWMBlurGlassExt::LiquidGlassBrush::Create(g_compositor, col, 0.72f, 3.f, 1.35f, nullptr); });
		tryOne(L"+ edge light", [&] { MDWMBlurGlassExt::LiquidGlassBrush::Create(g_compositor, col, 0.72f, 3.f, 1.35f, edge); });
		auto matrixBrush = [&](bool setMatrix, int alphaMode) {
			auto m{ winrt::make_self<MDWMBlurGlassExt::ColorMatrixEffect>() };
			m->SetInput(winrt::Windows::UI::Composition::CompositionEffectSourceParameter{ L"Backdrop" });
			if (setMatrix) m->SetColorMatrix(D2D1::Matrix5x4F(1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0));
			if (alphaMode >= 0) m->SetAlphaMode((D2D1_COLORMATRIX_ALPHA_MODE)alphaMode);
			auto b = g_compositor.CreateEffectFactory(m.as<winrt::Windows::Graphics::Effects::IGraphicsEffect>()).CreateBrush();
			b.SetSourceParameter(L"Backdrop", g_compositor.CreateBackdropBrush());
		};
		tryOne(L"matrix: no properties", [&] { matrixBrush(false, -1); });
		tryOne(L"matrix: matrix only", [&] { matrixBrush(true, -1); });
		tryOne(L"matrix: matrix + alpha 1", [&] { matrixBrush(true, 1); });
		tryOne(L"matrix: matrix + alpha 2", [&] { matrixBrush(true, 2); });
		tryOne(L"rounded clip", [&] { g_compositor.CreateRectangleClip(0, 0, 100, 100, { 8, 8 }, { 8, 8 }, { 0, 0 }, { 0, 0 }); });
		fclose(f);
		return 3;
	}
	g_step = L"title bars";
	FakeWindow(root, 40 * scale, 40 * scale, 480 * scale, 250 * scale, true, cfg, edge, scale, L"Quarterly report - Notes (dark)");
	FakeWindow(root, 580 * scale, 40 * scale, 480 * scale, 250 * scale, false, cfg, edge, scale, L"Character Map (light)");
	g_step = L"glass panels";
	// a large piece of glass, to judge the material itself
	COLORREF c = cfg.activeBlendColorDark;
	Sprite(root, 40 * scale, 340 * scale, 1020 * scale, 120 * scale,
	       MDWMBlurGlassExt::LiquidGlassBrush::Create(g_compositor, ToColor(c), Alpha(c), cfg.customBlurAmount, cfg.lgSaturation, edge, cfg.lgLuminosity, g_lensMask, cfg.lgLens));
	c = cfg.activeBlendColor;
	Sprite(root, 40 * scale, 490 * scale, 1020 * scale, 120 * scale,
	       MDWMBlurGlassExt::LiquidGlassBrush::Create(g_compositor, ToColor(c), Alpha(c), cfg.customBlurAmount, cfg.lgSaturation, edge, cfg.lgLuminosity, g_lensMask, cfg.lgLens));

	ShowWindow(hwnd, SW_SHOW);
	if (!shotPath.empty()) SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);

	const ULONGLONG start = GetTickCount64();
	MSG msg;
	for (;;)
	{
		while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
		{
			if (msg.message == WM_QUIT) return 0;
			TranslateMessage(&msg);
			DispatchMessageW(&msg);
		}
		if (!shotPath.empty() && GetTickCount64() - start > 1500)
		{
			// copy what is on screen inside the client area (composition content is not in GDI)
			RECT cr; GetClientRect(hwnd, &cr);
			POINT tl{ 0, 0 }; ClientToScreen(hwnd, &tl);
			HDC screen = GetDC(nullptr), mem = CreateCompatibleDC(screen);
			HBITMAP bmp = CreateCompatibleBitmap(screen, cr.right, cr.bottom);
			HGDIOBJ old = SelectObject(mem, bmp);
			BitBlt(mem, 0, 0, cr.right, cr.bottom, screen, tl.x, tl.y, SRCCOPY);
			SelectObject(mem, old);
			winrt::com_ptr<IWICImagingFactory> wic;
			winrt::check_hresult(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(wic.put())));
			winrt::com_ptr<IWICBitmap> wb;
			winrt::check_hresult(wic->CreateBitmapFromHBITMAP(bmp, nullptr, WICBitmapIgnoreAlpha, wb.put()));
			winrt::com_ptr<IWICStream> stream;
			winrt::check_hresult(wic->CreateStream(stream.put()));
			winrt::check_hresult(stream->InitializeFromFilename(shotPath.c_str(), GENERIC_WRITE));
			winrt::com_ptr<IWICBitmapEncoder> enc;
			winrt::check_hresult(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, enc.put()));
			winrt::check_hresult(enc->Initialize(stream.get(), WICBitmapEncoderNoCache));
			winrt::com_ptr<IWICBitmapFrameEncode> fe;
			winrt::check_hresult(enc->CreateNewFrame(fe.put(), nullptr));
			winrt::check_hresult(fe->Initialize(nullptr));
			winrt::check_hresult(fe->WriteSource(wb.get(), nullptr));
			winrt::check_hresult(fe->Commit());
			winrt::check_hresult(enc->Commit());
			DeleteObject(bmp); DeleteDC(mem); ReleaseDC(nullptr, screen);
			DestroyWindow(hwnd);
			shotPath.clear();
		}
		Sleep(10);
	}
}
