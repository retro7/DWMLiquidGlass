#pragma once
#include "CanvasEffect.hpp"

namespace MDWMBlurGlassExt
{
	class ColorMatrixEffect : public CanvasEffect
	{
	public:
		ColorMatrixEffect() : CanvasEffect{ CLSID_D2D1ColorMatrix }
		{
			// DWMLiquidGlass: every property gets a value, so the count reported is complete
			SetColorMatrix(D2D1::Matrix5x4F(1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0));
			SetAlphaMode();
			SetClampOutput(false);
		}
		void SetClampOutput(bool clamp)
		{
			SetProperty(D2D1_COLORMATRIX_PROP_CLAMP_OUTPUT, BoxValue(clamp));
		}
		virtual ~ColorMatrixEffect() = default;

		void SetColorMatrix(const D2D1_MATRIX_5X4_F& colorMatrix)
		{
			SetProperty(D2D1_COLORMATRIX_PROP_COLOR_MATRIX, BoxValue(colorMatrix));
		}
		void SetAlphaMode(D2D1_COLORMATRIX_ALPHA_MODE alphaMode = D2D1_COLORMATRIX_ALPHA_MODE_PREMULTIPLIED)
		{
			SetProperty(D2D1_COLORMATRIX_PROP_ALPHA_MODE, BoxValue(alphaMode));
		}
	};
}