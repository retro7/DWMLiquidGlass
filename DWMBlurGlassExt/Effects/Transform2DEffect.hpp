/**
 * FileName: Transform2DEffect.hpp
 *
 * DWMLiquidGlass - a modified version of DWMBlurGlass (Copyright (C) 2024 Maplespe).
 * This file is part of DWMLiquidGlass and is distributed under the terms of the GNU Lesser
 * General Public License version 3 or later. See <https://www.gnu.org/licenses/lgpl-3.0.html>.
 *
 * Direct2D's 2D affine transform effect, which Windows.UI.Composition supports: moves, scales or
 * skews its input. Used for the lens at the edge of the LiquidGlass material.
*/
#pragma once
#include "CanvasEffect.hpp"

namespace MDWMBlurGlassExt
{
	class Transform2DEffect : public CanvasEffect
	{
	public:
		Transform2DEffect() : CanvasEffect{ CLSID_D2D12DAffineTransform }
		{
			SetInterpolationMode();
			SetBorderMode();
			SetTransformMatrix();
			SetSharpness();
		}
		virtual ~Transform2DEffect() = default;

		void SetInterpolationMode(D2D1_2DAFFINETRANSFORM_INTERPOLATION_MODE mode = D2D1_2DAFFINETRANSFORM_INTERPOLATION_MODE_LINEAR)
		{
			SetProperty(D2D1_2DAFFINETRANSFORM_PROP_INTERPOLATION_MODE, BoxValue(mode));
		}
		void SetBorderMode(D2D1_BORDER_MODE mode = D2D1_BORDER_MODE_HARD)
		{
			SetProperty(D2D1_2DAFFINETRANSFORM_PROP_BORDER_MODE, BoxValue(mode));
		}
		void SetTransformMatrix(const D2D1_MATRIX_3X2_F& matrix = D2D1::Matrix3x2F::Identity())
		{
			SetProperty(D2D1_2DAFFINETRANSFORM_PROP_TRANSFORM_MATRIX, BoxValue(matrix));
		}
		void SetSharpness(float sharpness = 0.f)
		{
			SetProperty(D2D1_2DAFFINETRANSFORM_PROP_SHARPNESS, BoxValue(sharpness));
		}
	};
}
