/**
 * FileName: DefFunctionList.h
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
#include "../framework.h"

namespace MDWMBlurGlassExt
{
	using namespace MDWMBlurGlass;

	constexpr auto g_hookFunList = std::to_array<std::pair<MHostModuleType, LPCSTR>>
	({
		{ dwmcore, "CRenderingTechnique::ExecuteBlur" },
		{ dwmcore, "CD2DContext::FillEffect" },
		{ dwmcore, "CCustomBlur::BuildEffect" },
		{ dwmcore, "CCustomBlur::DetermineOutputScale" },
		{ dwmcore, "CCustomBlur::Draw" },
		{ dwmcore, "CDrawingContext::DrawVisualTree" },
		{ dwmcore, "CRenderData::DrawImageResource_FillMode" },
		{ dwmcore, "CFilterEffect::CalcInversedWorldInputBoundsFromVisibleWorldOutputBoundsRecursive" },
		{ dwmcore, "CArrayBasedCoverageSet::AddAntiOccluderRect" },
		{ dwmcore, "CArrayBasedCoverageSet::IsCovered" },

		{ dwmcore, "CBrushRenderingGraph::RenderSubgraphs" },
		{ dwmcore, "CWindowNode::RenderImage" },
		{ dwmcore, "CWindowNode::GetHwnd" },

		{ dwmcore, "CChannel::DuplicateSharedResource" },
		{ dwmcore, "CChannel::MatrixTransformUpdate" },
		{ dwmcore, "CVisual::GetVisualTree" },
		{ dwmcore, "CVisual::GetBounds" },
		{ dwmcore, "CVisual::GetHwnd" },
		{ dwmcore, "CVisual::GetTopLevelWindow" },
		{ dwmcore, "CVisual::GetWindowBackgroundTreatmentInternal" },
		{ dwmcore, "CArrayBasedCoverageSet::Add" },
		{ dwmcore, "CZOrderedRect::UpdateDeviceRect" },
		{ dwmcore, "CResource::GetOwningProcessId" },
		{ dwmcore, "COcclusionContext::PostSubgraph" },
		{ dwmcore, "CDrawingContext::IsOccluded" },
		{ dwmcore, "CDrawingContext::GetCurrentVisual" },
		{ dwmcore, "CDrawingContext::GetClipBoundsWorld" },
		{ dwmcore, "CCustomBlur::Reset" },
		{ dwmcore, "GetCurrentFrameId" },
		{ dwmcore, "CBlurRenderingGraph::DeterminePreScale" },

		{ dwmcore, "CCommonRegistryData::m_backdropBlurCachingThrottleQPCTimeDelta" },

		{ udwm, "CDesktopManager::s_pDesktopManagerInstance" },
		{ udwm, "CDesktopManager::s_csDwmInstance" },
		{ udwm, "CDesktopManager::MonitorDpiFromPoint"},


		{ udwm, "CSolidColorLegacyMilBrushProxy::Update" },
		{ udwm, "CWindowList::GetExtendedFrameBounds" },
		{ udwm, "CWindowList::UpdateAccentBlurRect" },
		{ udwm, "CWindowList::GetSyncedWindowDataByHwnd" },
		{ udwm, "CWindowList::StyleChange" },
		{ udwm, "CWindowList::CloakChange" },
		{ udwm, "CWindowList::CheckForMaximizedChange" },
		{ udwm, "CWindowList::GetWindowListForDesktop" },
		{ udwm, "CWindowList::GetShellWindowForDesktop" },
		{ udwm, "ResourceHelper::CreateGeometryFromHRGN" },
		{ udwm, "?CreateRectangleGeometry@ResourceHelper@@SAJPEBUtagRECT@@PEAPEAVCRectangleGeometryProxy@@@Z" },
		{ udwm, "ResourceHelper::CreateCombinedGeometry" },
		{ udwm, "HrgnFromRects" },

		{ udwm, "CAccent::UpdateAccentPolicy" },
		{ udwm, "CAccent::UpdateAccentBlurRect" },
		{ udwm, "CAccent::s_IsPolicyActive" },

		{ udwm, "CTopLevelWindow::TreatAsActiveWindow" },
		{ udwm, "CTopLevelWindow::s_ChooseWindowFrameFromStyle" },
		{ udwm, "CTopLevelWindow::ValidateVisual" },
		{ udwm, "CTopLevelWindow::UpdateWindowVisuals" },
		{ udwm, "CTopLevelWindow::UpdateNCAreaButton" },
		{ udwm, "CTopLevelWindow::GetActualWindowRect" },
		{ udwm, "CTopLevelWindow::GetBorderMargins" },
		{ udwm, "CTopLevelWindow::UpdateText" },
		{ udwm, "CTopLevelWindow::InitializeVisualTreeClone" },
		{ udwm, "CTopLevelWindow::UpdateNCAreaBackground" },
		{ udwm, "CTopLevelWindow::OnAccentPolicyUpdated" },
		{ udwm, "CTopLevelWindow::OnClipUpdated" },
		{ udwm, "CTopLevelWindow::~CTopLevelWindow" },
		{ udwm, "CTopLevelWindow::UpdateClientBlur" },
		{ udwm, "CTopLevelWindow::UpdateAccent" },
		{ udwm, "CTopLevelWindow::CalculateBackgroundType" },
		{ udwm, "CTopLevelWindow::UpdateSystemBackdropVisual" },
		{ udwm, "CTopLevelWindow::CloneVisualTree" },
		{ udwm, "CTopLevelWindow::SetDirtyFlags" },
		{ udwm, "CTopLevelWindow::OnSystemBackdropUpdated" },
		{ udwm, "CTopLevelWindow::OnClipUpdated" },
		{ udwm, "CTopLevelWindow::OnBlurBehindUpdated" },
		{ udwm, "CTopLevelWindow::OnAccentPolicyUpdated" },
		{ udwm, "CTopLevelWindow::GetSolidColorCaptionColor" },
		{ udwm, "CTopLevelWindow::GetWindowColorizationColor" },
		{ udwm, "CTopLevelWindow::GetCurrentDefaultColorizationFlags" },
		{ udwm, "CTopLevelWindow::IsTrullyMinimized" },

		{ udwm, "CGlassColorizationParameters::AdjustWindowColorization" },

		{ udwm, "CText::SetColor" },
		{ udwm, "CText::SetText" },
		{ udwm, "CText::SetSize" },
		{ udwm, "CText::ValidateResources" },

		{ udwm, "CWindowList::BlurBehindChange" },
		{ udwm, "CWindowList::GetSyncedWindowData" },

		{ udwm, "CButton::UpdateLayout" },
		{ udwm, "CButton::RedrawVisual"},
		{ udwm, "CButton::~CButton" },

		{ udwm, "VisualCollection::Remove" },
		{ udwm, "VisualCollection::RemoveAll" },
		{ udwm, "VisualCollection::InsertRelative" },

		{ udwm, "CDesktopManager::HandleInteropDeviceLost" },

		{ udwm, "CVisualProxy::SetClip" },
		{ udwm, "CVisualProxy::SetSize" },

		{ udwm, "CVisual::Create" },
		{ udwm, "CVisual::SetInsetFromParent" },
		{ udwm, "CVisual::SetInsetFromParentRight" },
		{ udwm, "CVisual::SetInsetFromParentLeft" },
		{ udwm, "CVisual::SetSize" },
		{ udwm, "CVisual::SetOffset" },
		{ udwm, "CVisual::InitializeVisualTreeClone" },
		{ udwm, "CVisual::Unhide" },
		{ udwm, "CVisual::Hide" },
		{ udwm, "CVisual::ConnectToParent" },
		{ udwm, "CVisual::SetOpacity" },
		{ udwm, "CVisual::UpdateOpacity" },
		{ udwm, "CVisual::SetScale" },
		{ udwm, "CVisual::SendSetOpacity" },
		{ udwm, "CVisual::RenderRecursive" },
		{ udwm, "CVisual::SetDirtyChildren" },
		{ udwm, "CVisual::CreateFromSharedHandle" },
		{ udwm, "CVisual::InitializeFromSharedHandle" },
		{ udwm, "CVisual::MoveToFront" },
		{ udwm, "CVisual::Initialize" },
		{ udwm, "CVisual::WrapExistingResource" },

		{ udwm, "CContainerVisual" },
		{ udwm, "CContainerVisual::Create" },

		{ udwm, "CRenderDataVisual::AddInstruction" },
		{ udwm, "CRenderDataVisual::ClearInstructions" },
		{ udwm, "CDrawGeometryInstruction::Create" },
		{ udwm, "CCanvasVisual::Create" },

		{ udwm, "CWindowData::IsImmersiveWindow" },
		{ udwm, "CWindowData::IsWindowVisibleAndUncloaked" },

		{ udwm, "CMatrixTransformProxy::Update" },
		{ udwm, "CRgnGeometryProxy::Update" },

		// DWMLiquidGlass: replacements found in uDWM.dll 10.0.26300
		{ udwm, "CTopLevelWindow::GetFrameMaximizedClipMargins" },	// GetBorderMargins is gone
		{ udwm, "CContainerVisual::SetDirtyChildren" },
		// CVisual::SetSize has two overloads on 26300, (int, int) and (const SIZE*); the name alone
		// matches whichever the symbol enumeration lists last, so ask for the one we call by its
		// decorated name
		{ udwm, "?SetSize@CVisual@@UEAAXPEBUtagSIZE@@@Z" },
	});

	// DWMLiquidGlass: the functions above that are not needed on every build of Windows. A function
	// listed here is needed on builds minBuild <= build < maxBuild, and not even then if its
	// alternative was found. Every function not listed is needed on every build. Used to decide
	// whether a build of Windows is supported (the host refuses to install, the extension to start).
	struct HookFunctionNeed
	{
		LPCSTR name;
		ULONG minBuild;
		ULONG maxBuild;
		LPCSTR alternative;
	};
	constexpr ULONG g_anyBuild = 0xFFFFFFFF;
	constexpr HookFunctionNeed g_hookFunNeeds[] =
	{
		// used only on Windows 10 (CCustomBlur is CBlurRenderingGraph on Windows 11)
		{ "CCustomBlur::BuildEffect", 0, 22000, nullptr },
		{ "CCustomBlur::DetermineOutputScale", 0, 22000, nullptr },
		{ "CCustomBlur::Draw", 0, 22000, nullptr },
		{ "CCustomBlur::Reset", 0, 22000, nullptr },
		{ "CArrayBasedCoverageSet::AddAntiOccluderRect", 0, 22000, nullptr },
		{ "CArrayBasedCoverageSet::Add", 0, 22000, nullptr },
		{ "CWindowList::GetExtendedFrameBounds", 0, 22000, nullptr },
		{ "CDesktopManager::HandleInteropDeviceLost", 0, 22000, nullptr },
		{ "CVisual::WrapExistingResource", 0, 19041, nullptr },
		// used only before Windows 11 22H2
		{ "CTopLevelWindow::SetDirtyFlags", 0, 22621, nullptr },
		{ "CTopLevelWindow::GetWindowColorizationColor", 0, 22621, nullptr },
		{ "CText::SetColor", 0, 22621, nullptr },
		{ "CText::SetText", 0, 22621, nullptr },
		{ "CText::SetSize", 0, 22621, nullptr },
		{ "CText::ValidateResources", 0, 22621, nullptr },
		// CVisual::SetDirtyChildren moved to CContainerVisual in 24H2; DWMBlurGlass looks it up
		// under the bare name "CContainerVisual", which 26300's symbols no longer have
		{ "CVisual::SetDirtyChildren", 0, 26020, nullptr },
		{ "CContainerVisual", 26020, g_anyBuild, "CContainerVisual::SetDirtyChildren" },
		{ "CContainerVisual::SetDirtyChildren", 26020, g_anyBuild, "CContainerVisual" },
		// either gives the margins of a maximized window that lie outside the monitor
		{ "CTopLevelWindow::GetBorderMargins", 0, g_anyBuild, "CTopLevelWindow::GetFrameMaximizedClipMargins" },
		{ "CTopLevelWindow::GetFrameMaximizedClipMargins", 0, g_anyBuild, "CTopLevelWindow::GetBorderMargins" },
		// never called through the symbol (implemented with GetActualWindowRect), or preferred
		// over a name-only match when present
		{ "CTopLevelWindow::IsTrullyMinimized", 0, 0, nullptr },
		{ "?SetSize@CVisual@@UEAAXPEBUtagSIZE@@@Z", 0, 0, nullptr },
	};

	// isFound(name) tells whether a function of the list was found in this build's symbols
	template <typename IsFound>
	bool IsHookFunctionNeeded(LPCSTR name, ULONG build, IsFound&& isFound)
	{
		for (const auto& need : g_hookFunNeeds)
		{
			if (strcmp(need.name, name) != 0)
				continue;
			if (build < need.minBuild || build >= need.maxBuild)
				return false;
			return !(need.alternative && isFound(need.alternative));
		}
		return true;
	}
}