/**
 * FileName: LiquidGlassBrush.hpp
 *
 * DWMLiquidGlass - a modified version of DWMBlurGlass (Copyright (C) 2024 Maplespe).
 * This file is part of DWMLiquidGlass and is distributed under the terms of the GNU Lesser
 * General Public License version 3 or later. See <https://www.gnu.org/licenses/lgpl-3.0.html>.
 *
 * The Liquid Glass material of liquid-glass-windows, rebuilt from the effects that
 * Windows.UI.Composition provides. It cannot run custom shaders, so there is no per-pixel
 * refraction:
 *   - a blur of what is behind the window,
 *   - optionally, a lens along the top edge: in a band a few pixels wide, what is behind is only
 *     lightly blurred and squeezed towards the edge, as seen through the curved rim of a slab of
 *     glass (a 2D transform and a mask stand in for the refraction shader of liquid-glass-windows),
 *   - a saturation boost,
 *   - optionally, the brightness of that pulled towards the glass colour, keeping its hue (a
 *     luminosity blend, as in Windows' Acrylic),
 *   - the glass colour mixed over it in display space,
 *   - a hairline of light on the outermost pixels of the top edge, and optionally a soft sheen
 *     fading out below it.
 * The glass colours were measured against iOS 27 recordings; the default amounts were chosen in
 * tools/preview (see ConfigData in Common.h).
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
#include "../Effects/BlendEffect.hpp"
#include "../Effects/Transform2DEffect.hpp"
#include <algorithm>

namespace MDWMBlurGlassExt::LiquidGlassBrush
{
	// A 1 x 20 px picture of the light along the top edge: the hairline (strength), brightest on the
	// outermost row and gone within 3 px, and the sheen (sheen), a soft light that fades out over
	// 20 px and makes a flat strip read as a slab of glass. The last row is empty, because a border
	// effect inside the brush repeats it down the rest of the window. nullptr when both are <= 0.
	inline winrt::Windows::UI::Composition::CompositionSurfaceBrush CreateEdgeLight(
		const winrt::Windows::UI::Composition::Compositor& compositor,
		const winrt::Windows::UI::Composition::CompositionGraphicsDevice& graphicsDevice,
		float strength,
		float sheen = 0.f)
	{
		if (strength <= 0.f && sheen <= 0.f)
		{
			return nullptr;
		}
		constexpr int height = 20;
		auto surface
		{
			graphicsDevice.CreateDrawingSurface(
				{ 1.f, static_cast<float>(height) },
				winrt::Windows::Graphics::DirectX::DirectXPixelFormat::B8G8R8A8UIntNormalized,
				winrt::Windows::Graphics::DirectX::DirectXAlphaMode::Premultiplied
			)
		};
		auto drawingSurfaceInterop{ surface.as<ABI::Windows::UI::Composition::ICompositionDrawingSurfaceInterop>() };
		POINT offset{ 0, 0 };
		winrt::com_ptr<ID2D1DeviceContext> d2dContext{ nullptr };
		winrt::check_hresult(drawingSurfaceInterop->BeginDraw(nullptr, IID_PPV_ARGS(d2dContext.put()), &offset));
		d2dContext->Clear();
		constexpr float hairline[4]{ 1.f, 0.45f, 0.15f, 0.f };
		for (int row = 0; row < height; row++)
		{
			const float fade = 1.f - static_cast<float>(row) / (height - 1);
			const float alpha = (std::max)(row < 4 ? strength * hairline[row] : 0.f, sheen * fade * fade);
			winrt::com_ptr<ID2D1SolidColorBrush> brush{ nullptr };
			winrt::check_hresult(d2dContext->CreateSolidColorBrush(D2D1::ColorF(1.f, 1.f, 1.f, std::clamp(alpha, 0.f, 1.f)), brush.put()));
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

	// The mask of the lens band along the top edge, 1 px wide and width + 1 px high: opaque over
	// the outer 60 % of the band, fading out smoothly over the rest; the last row is empty, because
	// a border effect inside the brush repeats it down the window. nullptr when width < 1.
	inline winrt::Windows::UI::Composition::CompositionSurfaceBrush CreateLensMask(
		const winrt::Windows::UI::Composition::Compositor& compositor,
		const winrt::Windows::UI::Composition::CompositionGraphicsDevice& graphicsDevice,
		float width)
	{
		if (width < 1.f)
		{
			return nullptr;
		}
		const int rows = static_cast<int>(std::lround(width)) + 1;
		auto surface
		{
			graphicsDevice.CreateDrawingSurface(
				{ 1.f, static_cast<float>(rows) },
				winrt::Windows::Graphics::DirectX::DirectXPixelFormat::B8G8R8A8UIntNormalized,
				winrt::Windows::Graphics::DirectX::DirectXAlphaMode::Premultiplied
			)
		};
		auto drawingSurfaceInterop{ surface.as<ABI::Windows::UI::Composition::ICompositionDrawingSurfaceInterop>() };
		POINT offset{ 0, 0 };
		winrt::com_ptr<ID2D1DeviceContext> d2dContext{ nullptr };
		winrt::check_hresult(drawingSurfaceInterop->BeginDraw(nullptr, IID_PPV_ARGS(d2dContext.put()), &offset));
		d2dContext->Clear();
		for (int row = 0; row < rows - 1; row++)
		{
			const float t = static_cast<float>(row) / (rows - 1);
			const float a = std::clamp((t - 0.6f) / 0.4f, 0.f, 1.f);
			const float alpha = 1.f - a * a * (3.f - 2.f * a);
			winrt::com_ptr<ID2D1SolidColorBrush> brush{ nullptr };
			winrt::check_hresult(d2dContext->CreateSolidColorBrush(D2D1::ColorF(1.f, 1.f, 1.f, alpha), brush.put()));
			const float x = static_cast<float>(offset.x), y = static_cast<float>(offset.y + row);
			d2dContext->FillRectangle(D2D1::RectF(x, y, x + 1.f, y + 1.f), brush.get());
		}
		winrt::check_hresult(drawingSurfaceInterop->EndDraw());

		auto maskBrush{ compositor.CreateSurfaceBrush(surface) };
		maskBrush.Stretch(winrt::Windows::UI::Composition::CompositionStretch::None);
		maskBrush.HorizontalAlignmentRatio(0.f);
		maskBrush.VerticalAlignmentRatio(0.f);
		return maskBrush;
	}

	// glassColor: the glass colour (its alpha is ignored); glassAmount: how much of it covers the
	// backdrop (0..1); blurAmount: Gaussian standard deviation in pixels; luminosity: how far the
	// brightness of what is behind is pulled to that of the glass colour, keeping its hue (0 = off;
	// stops a white page behind dark glass, or a dark one behind light glass, turning the glass a
	// muddy grey, as Windows' Acrylic does); edgeLight: from CreateEdgeLight, may be nullptr;
	// lensMask: from CreateLensMask, may be nullptr; lens: how strongly the band squeezes what is
	// behind towards the edge (0 = off, 1 = content from three times further in); lensBlur: the blur
	// inside the band, lighter than the body so the bending can be seen.
	inline winrt::Windows::UI::Composition::CompositionBrush Create(
		const winrt::Windows::UI::Composition::Compositor& compositor,
		const winrt::Windows::UI::Color& glassColor,
		float glassAmount,
		float blurAmount,
		float saturation,
		const winrt::Windows::UI::Composition::CompositionSurfaceBrush& edgeLight,
		float luminosity = 0.f,
		const winrt::Windows::UI::Composition::CompositionSurfaceBrush& lensMask = nullptr,
		float lens = 0.f,
		float lensBlur = 2.f)
	{
		using namespace winrt::Windows::UI::Composition;
		using winrt::Windows::Graphics::Effects::IGraphicsEffectSource;

		// 1. what is behind the window, blurred
		// (an effect graph must be a tree: each use of the backdrop needs a source of its own)
		auto blurred = [&](float amount, const wchar_t* sourceName) -> IGraphicsEffectSource
		{
			CompositionEffectSourceParameter backdropParameter{ sourceName };
			if (amount <= 0.f)
			{
				return backdropParameter;
			}
			auto blurEffect{ winrt::make_self<GaussianBlurEffect>() };
			blurEffect->SetBorderMode(D2D1_BORDER_MODE_HARD);
			blurEffect->SetBlurAmount(amount);
			blurEffect->SetOptimizationMode(D2D1_GAUSSIANBLUR_OPTIMIZATION_SPEED);
			blurEffect->SetInput(backdropParameter);
			return *blurEffect;
		};
		IGraphicsEffectSource seen{ blurred(blurAmount, L"Backdrop") };

		// 2. a little more colourful (D2D's saturation effect stops at 1, a colour matrix does not)
		auto saturated = [&](const IGraphicsEffectSource& source) -> IGraphicsEffectSource
		{
			if (saturation == 1.f)
			{
				return source;
			}
			const float s = saturation, i = 1.f - s;
			const float lr = 0.2126f * i, lg = 0.7152f * i, lb = 0.0722f * i;
			auto saturationEffect{ winrt::make_self<ColorMatrixEffect>() };
			saturationEffect->SetColorMatrix(D2D1::Matrix5x4F(
				lr + s, lr, lr, 0.f,
				lg, lg + s, lg, 0.f,
				lb, lb, lb + s, 0.f,
				0.f, 0.f, 0.f, 1.f,
				0.f, 0.f, 0.f, 0.f));
			saturationEffect->SetInput(source);
			return *saturationEffect;
		};
		seen = saturated(seen);

		// 2b. the brightness of the glass colour, the hue of what is behind (Composition swaps
		// the names of D2D's Color and Luminosity blend modes: COLOR here keeps the background's
		// hue and saturation and takes the foreground's luminosity, as in AcrylicBackdrop.hpp)
		if (luminosity > 0.f)
		{
			auto luminosityColorEffect{ winrt::make_self<ColorSourceEffect>() };
			luminosityColorEffect->SetColor(D2D1_COLOR_F{ glassColor.R / 255.f, glassColor.G / 255.f, glassColor.B / 255.f, std::clamp(luminosity, 0.f, 1.f) });
			auto luminosityBlendEffect{ winrt::make_self<BlendEffect>() };
			luminosityBlendEffect->SetBlendMode(D2D1_BLEND_MODE_COLOR);
			luminosityBlendEffect->SetBackground(seen);
			luminosityBlendEffect->SetForeground(*luminosityColorEffect);
			seen = *luminosityBlendEffect;
		}

		// 2c. the lens along the top edge, where the glass is clearer and bends what is behind: a
		// lightly blurred copy, squeezed towards the edge (the transform scales it down about the
		// top edge, so the band shows what lies further in), saturated like the body but without
		// the brightness levelling of 2b, so it keeps its contrast, shown through the mask and laid
		// over the body. (Composition only takes a source, or the blur of one, as the input of a
		// 2D transform, hence the saturation after it.)
		const bool useLens{ lensMask && lens > 0.f };
		if (useLens)
		{
			auto lensTransform{ winrt::make_self<Transform2DEffect>() };
			lensTransform->SetTransformMatrix(D2D1::Matrix3x2F::Scale(1.f, 1.f / (1.f + 2.f * std::clamp(lens, 0.f, 1.f))));
			lensTransform->SetInput(blurred(lensBlur, L"LensBackdrop"));
			auto maskExtend{ winrt::make_self<BorderEffect>() };
			maskExtend->SetExtendX(D2D1_BORDER_EDGE_MODE_CLAMP);
			maskExtend->SetExtendY(D2D1_BORDER_EDGE_MODE_CLAMP);
			maskExtend->SetInput(CompositionEffectSourceParameter{ L"LensMask" });
			auto lensBand{ winrt::make_self<CompositeStepEffect>() };
			lensBand->SetCompositeMode(D2D1_COMPOSITE_MODE_DESTINATION_IN);
			lensBand->SetDestination(saturated(*lensTransform));
			lensBand->SetSource(*maskExtend);
			auto withLens{ winrt::make_self<CompositeStepEffect>() };
			withLens->SetCompositeMode(D2D1_COMPOSITE_MODE_SOURCE_OVER);
			withLens->SetDestination(seen);
			withLens->SetSource(*lensBand);
			seen = *withLens;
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
		if (useLens)
		{
			effectBrush.SetSourceParameter(L"LensBackdrop", compositor.CreateBackdropBrush());
			effectBrush.SetSourceParameter(L"LensMask", lensMask);
		}
		return effectBrush;
	}
}
