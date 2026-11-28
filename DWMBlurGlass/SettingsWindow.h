/**
 * FileName: SettingsWindow.h
 *
 * DWMLiquidGlass - a modified version of DWMBlurGlass (Copyright (C) 2024 Maplespe).
 * This file is part of DWMLiquidGlass and is distributed under the terms of the GNU Lesser
 * General Public License version 3 or later, like DWMBlurGlass.
 * See <https://www.gnu.org/licenses/lgpl-3.0.html>.
 *
 * A small plain Win32 settings window. It replaces the MiaoUI interface of DWMBlurGlass, so
 * DWMLiquidGlass builds without that library.
*/
#pragma once
#include "framework.h"

namespace MDWMBlurGlass
{
	int RunSettingsWindow(HINSTANCE instance);
}
