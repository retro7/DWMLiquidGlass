/**
 * FileName: LiquidGlassBrush.hpp
 *
 * DWMLiquidGlass - a modified version of DWMBlurGlass (Copyright (C) 2024 Maplespe).
 * This file is part of DWMLiquidGlass and is distributed under the terms of the GNU Lesser
 * General Public License version 3 or later. See <https://www.gnu.org/licenses/lgpl-3.0.html>.
 *
 * The Liquid Glass material of liquid-glass-windows, rebuilt from the effects that
 * Windows.UI.Composition provides. It cannot run custom shaders, so there is no refraction;
 * what is kept is what was measured against iOS 27 recordings (glass slider near More Clear):
 *   - a light blur of what is behind the window,
 *   - a saturation boost,
 *   - the glass colour mixed over it in display space (dark glass: a 0.124 grey over 72 %),
 *   - a hairline of light on the outermost pixel of the top edge, gone within about 2 pt.
 * Measurements: https://github.com/retro7/liquid-glass-windows/blob/main/docs/FIDELITY.md
 *
 * Header-only, with no dependency on DWM itself, so tools/preview can render exactly the same
 * effect graph in an ordinary window.
*/
#pragma once
#include "../Effects/GaussianBlurEffect.hpp"
#include "../Effects/ColorSourceEffect.hpp"
#include "../Effects/ColorMatrixEffect.hpp"
#include "../Effects/CompositeEffect.hpp"
#include "../Effects/BorderEffect.hpp"
#include <algorithm>

namespace MDWMBlurGlassExt::LiquidGlassBrush
{
	// A 1 x 4 px picture of the edge light, brightest on the outermost row. Stretched across the
	// window by a border effect inside the brush. Returns nullptr when strength <= 0.
	inline winrt::Windows::UI::Composition::CompositionSurfaceBrush CreateEdgeLight(
		const winrt::Windows::UI::Composition::Compositor& compositor,
		const winrt::Windows::UI::Composition::CompositionGraphicsDevice& graphicsDevice,
		float strength)
	{
		if (strength <= 0.f)
		{
			return nullptr;
		}
		auto surface
		{
			graphicsDevice.CreateDrawingSurface(
				{ 1.f, 4.f },
				winrt::Windows::Graphics::DirectX::DirectXPixelFormat::B8G8R8A8UIntNormalized,
				winrt::Windows::Graphics::DirectX::DirectXAlphaMode::Premultiplied
			)
		};
		auto drawingSurfaceInterop{ surface.as<ABI::Windows::UI::Composition::ICompositionDrawingSurfaceInterop>() };
		POINT offset{ 0, 0 };
		winrt::com_ptr<ID2D1DeviceContext> d2dContext{ nullptr };
		winrt::check_hresult(drawingSurfaceInterop->BeginDraw(nullptr, IID_PPV_ARGS(d2dContext.put()), &offset));
		d2dContext->Clear();
		constexpr float rows[4]{ 1.f, 0.45f, 0.15f, 0.f };
		for (int row = 0; row < 4; row++)
		{
			winrt::com_ptr<ID2D1SolidColorBrush> brush{ nullptr };
			winrt::check_hresult(d2dContext->CreateSolidColorBrush(D2D1::ColorF(1.f, 1.f, 1.f, std::clamp(strength * rows[row], 0.f, 1.f)), brush.put()));
			const float x = static_cast<float>(offset.x), y = static_cast<float>(offset.y + row);
			d2dContext->FillRectangle(D2D1::RectF(x, y, x + 1.f, y + 1.f), brush.get());
		}
		winrt::check_hresult(drawingSurfaceInterop->EndDraw());

		auto edgeLightBrush{ compositor.CreateSurfaceBrush(surface) };
		edgeLightBrush.Stretch(winrt::Windows::UI::Composition::CompositionStretch::None);
		edgeLightBrush.HorizontalAlignmentRatio(0.f);
		edgeLightBrush.VerticalAlignmentRatio(0.f);
		return edgeLightBrush;
	}

	// glassColor: the glass colour (its alpha is ignored); glassAmount: how much of it covers the
	// backdrop (0..1); blurAmount: Gaussian standard deviation in pixels; edgeLight: from
	// CreateEdgeLight, may be nullptr.
	inline winrt::Windows::UI::Composition::CompositionBrush Create(
		const winrt::Windows::UI::Composition::Compositor& compositor,
		const winrt::Windows::UI::Color& glassColor,
		float glassAmount,
		float blurAmount,
		float saturation,
		const winrt::Windows::UI::Composition::CompositionSurfaceBrush& edgeLight)
	{
		using namespace winrt::Windows::UI::Composition;
		using winrt::Windows::Graphics::Effects::IGraphicsEffectSource;

		// 1. what is behind the window, lightly blurred
		CompositionEffectSourceParameter backdropParameter{ L"Backdrop" };
		IGraphicsEffectSource seen{ backdropParameter };
		if (blurAmount > 0.f)
		{
			auto blurEffect{ winrt::make_self<GaussianBlurEffect>() };
			blurEffect->SetName(L"Blur");
			blurEffect->SetBorderMode(D2D1_BORDER_MODE_HARD);
			blurEffect->SetBlurAmount(blurAmount);
			blurEffect->SetOptimizationMode(D2D1_GAUSSIANBLUR_OPTIMIZATION_SPEED);
			blurEffect->SetInput(backdropParameter);
			seen = *blurEffect;
		}

		// 2. a little more colourful (D2D's saturation effect stops at 1, a colour matrix does not)
		if (saturation != 1.f)
		{
			const float s = saturation, i = 1.f - s;
			const float lr = 0.2126f * i, lg = 0.7152f * i, lb = 0.0722f * i;
			auto saturationEffect{ winrt::make_self<ColorMatrixEffect>() };
			saturationEffect->SetColorMatrix(D2D1::Matrix5x4F(
				lr + s, lr, lr, 0.f,
				lg, lg + s, lg, 0.f,
				lb, lb, lb + s, 0.f,
				0.f, 0.f, 0.f, 1.f,
				0.f, 0.f, 0.f, 0.f));
			saturationEffect->SetInput(seen);
			seen = *saturationEffect;
		}

		// 3. the glass colour over it: out = backdrop * (1 - amount) + colour * amount
		auto glassColorEffect{ winrt::make_self<ColorSourceEffect>() };
		glassColorEffect->SetName(L"GlassColor");
		glassColorEffect->SetColor(D2D1_COLOR_F{ glassColor.R / 255.f, glassColor.G / 255.f, glassColor.B / 255.f, std::clamp(glassAmount, 0.f, 1.f) });
		auto glassEffect{ winrt::make_self<CompositeStepEffect>() };
		glassEffect->SetCompositeMode(D2D1_COMPOSITE_MODE_SOURCE_OVER);
		glassEffect->SetDestination(seen);
		glassEffect->SetSource(*glassColorEffect);
		IGraphicsEffectSource result{ *glassEffect };

		// 4. the hairline of light along the top edge
		if (edgeLight)
		{
			auto edgeExtend{ winrt::make_self<BorderEffect>() };
			edgeExtend->SetExtendX(D2D1_BORDER_EDGE_MODE_CLAMP);
			edgeExtend->SetExtendY(D2D1_BORDER_EDGE_MODE_CLAMP);
			edgeExtend->SetInput(CompositionEffectSourceParameter{ L"EdgeLight" });
			auto edgeEffect{ winrt::make_self<CompositeStepEffect>() };
			edgeEffect->SetCompositeMode(D2D1_COMPOSITE_MODE_SOURCE_OVER);
			edgeEffect->SetDestination(result);
			edgeEffect->SetSource(*edgeExtend);
			result = *edgeEffect;
		}

		auto effectBrush{ compositor.CreateEffectFactory(result.as<winrt::Windows::Graphics::Effects::IGraphicsEffect>()).CreateBrush() };
		effectBrush.SetSourceParameter(L"Backdrop", compositor.CreateBackdropBrush());
		if (edgeLight)
		{
			effectBrush.SetSourceParameter(L"EdgeLight", edgeLight);
		}
		return effectBrush;
	}
}
