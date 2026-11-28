/**
 * FileName: MHostHelper.h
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
#pragma once
#include "framework.h"
#include "Common.h"

namespace MDWMBlurGlass
{
	bool MHostGetSymbolState();

	bool MHostDownloadSymbol();

	void MHostStartProcess();

	void RunMHostProcess();

	void StopMHostProcess();

	bool LoadDWMExtensionBase(std::wstring& err, DWORD pid);
	bool IsUpstreamDWMBlurGlassLoaded();
	std::pair<size_t, size_t> MHostSymbolCoverage();
	std::vector<std::string> MHostMissingFunctions(bool neededOnly = true, bool reload = true);

	void MHostNotify(MHostNotifyType type, LPARAM param = 0);
}