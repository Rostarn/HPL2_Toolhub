/*
 * Copyright © 2009-2020 Frictional Games
 * Copyright © 2026 HPL2_Toolhub Contributors
 *
 * This file is part of HPL2_Toolhub (derived from Amnesia: The Dark Descent).
 *
 * HPL2_Toolhub is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * HPL2_Toolhub is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with HPL2_Toolhub.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "EditorWindowEntityEditBoxGroup.h"

#include "EditorEditModeSelect.h"
#include "EditorBaseClasses.h"
#include "EditorWorld.h"
#include "EditorAction.h"
#include "EditorSelection.h"
#include "EntityWrapper.h"
#include "EntityWrapperLight.h"

#include <cstdio>

//---------------------------------------------------------------------------
// CONSTRUCTORS
//---------------------------------------------------------------------------

cEditorWindowEntityEditBoxGroup::cEditorWindowEntityEditBoxGroup(cEditorEditModeSelect* apEditMode, const tEntityWrapperList& alstEntities)
	: cEditorWindowEntityEditBox(apEditMode, NULL)
{
	mlstEntities = alstEntities;
	for(tEntityWrapperList::const_iterator it = alstEntities.begin(); it != alstEntities.end(); ++it)
	{
		if(*it) mvEntityIDs.push_back((*it)->GetID());
	}

	mpTabGroup = NULL;
	mpLblSummary = NULL;
	mpBtnSnapFloor = NULL;
	mpBtnReplaceAsset = NULL;
	mpBtnAllActiveOn = NULL;
	mpBtnAllActiveOff = NULL;

	mpGroupLights = NULL;
	mpBtnBrightM20 = mpBtnBrightM10 = mpBtnBrightP10 = mpBtnBrightP20 = NULL;
	mpBtnRadM20 = mpBtnRadM10 = mpBtnRadP10 = mpBtnRadP20 = NULL;
	mpBtnWarmer = mpBtnCooler = NULL;
	mpInpSharedColor = NULL;
	mpBtnShadowsOn = mpBtnShadowsOff = NULL;
	mvButtonsBodyShape[0] = mvButtonsBodyShape[1] = NULL;
}

cEditorWindowEntityEditBoxGroup::~cEditorWindowEntityEditBoxGroup()
{
}

//---------------------------------------------------------------------------
// PUBLIC METHODS
//---------------------------------------------------------------------------

void cEditorWindowEntityEditBoxGroup::Create()
{
	mpTabGroup = mpTabs->AddTab(_W("Multi-Edit"));

	const float fX = 10.0f;
	const float fW = 166.0f;
	float fY = 10.0f;

	tEntityWrapperList lstLights;
	CollectLiveLights(lstLights);
	int lTotal = (int)mvEntityIDs.size();
	int lLightCount = (int)lstLights.size();

	char szSum[96];
	if(lLightCount > 0)
		snprintf(szSum, sizeof(szSum), "%d selected (%d %s)", lTotal, lLightCount, lLightCount == 1 ? "Light" : "Lights");
	else
		snprintf(szSum, sizeof(szSum), "%d objects selected", lTotal);

	mpLblSummary = mpSet->CreateWidgetLabel(cVector3f(fX, fY, 0.1f), cVector2f(fW, 18.0f), cString::To16Char(szSum), mpTabGroup);
	mpLblSummary->SetDefaultFontSize(cVector2f(11.5f, 11.5f));
	fY += 22.0f;

	// ---- Quick Multi-Object Tools ----
	mpBtnSnapFloor = mpSet->CreateWidgetButton(cVector3f(fX, fY, 0.1f), cVector2f(fW, 24.0f), _W("Snap to Floor (End)"), mpTabGroup);
	mpBtnSnapFloor->SetToolTip(_W("Drop all selected objects onto surfaces directly below them (Shortcut: End)"));
	mpBtnSnapFloor->SetToolTipEnabled(true);
	mpBtnSnapFloor->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));
	fY += 28.0f;

	if(mpEditor && mpEditor->SupportsReplaceAsset())
	{
		mpBtnReplaceAsset = mpSet->CreateWidgetButton(cVector3f(fX, fY, 0.1f), cVector2f(fW, 24.0f), _W("Find & Replace Asset..."), mpTabGroup);
		mpBtnReplaceAsset->SetToolTip(_W("Swap .dae Static Objects or .ent Entities in selection or entire map"));
		mpBtnReplaceAsset->SetToolTipEnabled(true);
		mpBtnReplaceAsset->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));
		fY += 28.0f;
	}

	float fHalfW = (fW - 4.0f) * 0.5f;
	mpBtnAllActiveOn = mpSet->CreateWidgetButton(cVector3f(fX, fY, 0.1f), cVector2f(fHalfW, 22.0f), _W("Active ON"), mpTabGroup);
	mpBtnAllActiveOn->SetToolTip(_W("Set Active = true on all selected objects"));
	mpBtnAllActiveOn->SetToolTipEnabled(true);
	mpBtnAllActiveOn->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	mpBtnAllActiveOff = mpSet->CreateWidgetButton(cVector3f(fX + fHalfW + 4.0f, fY, 0.1f), cVector2f(fHalfW, 22.0f), _W("Active OFF"), mpTabGroup);
	mpBtnAllActiveOff->SetToolTip(_W("Set Active = false on all selected objects"));
	mpBtnAllActiveOff->SetToolTipEnabled(true);
	mpBtnAllActiveOff->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));
	fY += 30.0f;

	// ---- Batch Light Tweak Section ----
	if(lLightCount > 0)
	{
		char szGrp[64];
		snprintf(szGrp, sizeof(szGrp), "Batch Lights (%d)", lLightCount);
		mpGroupLights = mpSet->CreateWidgetGroup(cVector3f(fX - 2.0f, fY, 0.1f), cVector2f(fW + 4.0f, 248.0f), cString::To16Char(szGrp), mpTabGroup);

		const float gx = 8.0f;
		const float gw = fW - 12.0f;
		const float qW = (gw - 9.0f) * 0.25f;
		float gy = 14.0f;

		// Brightness row
		cWidgetLabel* pLblBright = mpSet->CreateWidgetLabel(cVector3f(gx, gy, 0.1f), cVector2f(gw, 14.0f), _W("Brightness:"), mpGroupLights);
		pLblBright->SetDefaultFontSize(cVector2f(10.5f, 10.5f));
		gy += 16.0f;

		mpBtnBrightM20 = mpSet->CreateWidgetButton(cVector3f(gx, gy, 0.1f), cVector2f(qW, 22.0f), _W("-20%"), mpGroupLights);
		mpBtnBrightM10 = mpSet->CreateWidgetButton(cVector3f(gx + (qW + 3.0f) * 1, gy, 0.1f), cVector2f(qW, 22.0f), _W("-10%"), mpGroupLights);
		mpBtnBrightP10 = mpSet->CreateWidgetButton(cVector3f(gx + (qW + 3.0f) * 2, gy, 0.1f), cVector2f(qW, 22.0f), _W("+10%"), mpGroupLights);
		mpBtnBrightP20 = mpSet->CreateWidgetButton(cVector3f(gx + (qW + 3.0f) * 3, gy, 0.1f), cVector2f(qW, 22.0f), _W("+20%"), mpGroupLights);
		mpBtnBrightM20->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));
		mpBtnBrightM10->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));
		mpBtnBrightP10->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));
		mpBtnBrightP20->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));
		gy += 28.0f;

		// Radius row
		cWidgetLabel* pLblRad = mpSet->CreateWidgetLabel(cVector3f(gx, gy, 0.1f), cVector2f(gw, 14.0f), _W("Radius:"), mpGroupLights);
		pLblRad->SetDefaultFontSize(cVector2f(10.5f, 10.5f));
		gy += 16.0f;

		mpBtnRadM20 = mpSet->CreateWidgetButton(cVector3f(gx, gy, 0.1f), cVector2f(qW, 22.0f), _W("-20%"), mpGroupLights);
		mpBtnRadM10 = mpSet->CreateWidgetButton(cVector3f(gx + (qW + 3.0f) * 1, gy, 0.1f), cVector2f(qW, 22.0f), _W("-10%"), mpGroupLights);
		mpBtnRadP10 = mpSet->CreateWidgetButton(cVector3f(gx + (qW + 3.0f) * 2, gy, 0.1f), cVector2f(qW, 22.0f), _W("+10%"), mpGroupLights);
		mpBtnRadP20 = mpSet->CreateWidgetButton(cVector3f(gx + (qW + 3.0f) * 3, gy, 0.1f), cVector2f(qW, 22.0f), _W("+20%"), mpGroupLights);
		mpBtnRadM20->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));
		mpBtnRadM10->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));
		mpBtnRadP10->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));
		mpBtnRadP20->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));
		gy += 28.0f;

		// Color Temperature Tint row
		cWidgetLabel* pLblTint = mpSet->CreateWidgetLabel(cVector3f(gx, gy, 0.1f), cVector2f(gw, 14.0f), _W("Color Temp:"), mpGroupLights);
		pLblTint->SetDefaultFontSize(cVector2f(10.5f, 10.5f));
		gy += 16.0f;

		float hW = (gw - 4.0f) * 0.5f;
		mpBtnWarmer = mpSet->CreateWidgetButton(cVector3f(gx, gy, 0.1f), cVector2f(hW, 22.0f), _W("Warmer"), mpGroupLights);
		mpBtnWarmer->SetToolTip(_W("Shift all selected lights warmer (toward candlelight amber)"));
		mpBtnWarmer->SetToolTipEnabled(true);
		mpBtnWarmer->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

		mpBtnCooler = mpSet->CreateWidgetButton(cVector3f(gx + hW + 4.0f, gy, 0.1f), cVector2f(hW, 22.0f), _W("Cooler"), mpGroupLights);
		mpBtnCooler->SetToolTip(_W("Shift all selected lights cooler (toward moonlight blue)"));
		mpBtnCooler->SetToolTipEnabled(true);
		mpBtnCooler->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));
		gy += 28.0f;

		// Shared Color Picker
		cColor colFirst(1, 1, 1, 1);
		if(!lstLights.empty())
			lstLights.front()->GetProperty(eLightCol_Diffuse, colFirst);
		mpInpSharedColor = CreateInputColorFrame(cVector3f(gx, gy, 0.1f), _W("Set Shared Color"), "", mpGroupLights);
		mpInpSharedColor->SetValue(colFirst, false);
		gy += mpInpSharedColor->GetSize().y + 10.0f;

		// Cast Shadows row
		mpBtnShadowsOn = mpSet->CreateWidgetButton(cVector3f(gx, gy, 0.1f), cVector2f(hW, 22.0f), _W("Shadows ON"), mpGroupLights);
		mpBtnShadowsOn->SetToolTip(_W("Enable Cast Shadows on all selected lights"));
		mpBtnShadowsOn->SetToolTipEnabled(true);
		mpBtnShadowsOn->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

		mpBtnShadowsOff = mpSet->CreateWidgetButton(cVector3f(gx + hW + 4.0f, gy, 0.1f), cVector2f(hW, 22.0f), _W("Shadows OFF"), mpGroupLights);
		mpBtnShadowsOff->SetToolTip(_W("Disable Cast Shadows on all selected lights"));
		mpBtnShadowsOff->SetToolTipEnabled(true);
		mpBtnShadowsOff->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));
	}
}

//---------------------------------------------------------------------------
// PROTECTED METHODS
//---------------------------------------------------------------------------

void cEditorWindowEntityEditBoxGroup::CollectLiveLights(tEntityWrapperList& alstOut)
{
	alstOut.clear();
	if(mpEditor == NULL || mpEditor->GetEditorWorld() == NULL) return;

	iEditorWorld* pWorld = mpEditor->GetEditorWorld();
	for(size_t i = 0; i < mvEntityIDs.size(); ++i)
	{
		iEntityWrapper* pEnt = pWorld->GetEntity(mvEntityIDs[i]);
		if(pEnt && pEnt->GetTypeID() == eEditorEntityType_Light)
			alstOut.push_back(pEnt);
	}
}

//---------------------------------------------------------------------------

void cEditorWindowEntityEditBoxGroup::OnUpdate(float afTimeStep)
{
	cEditorWindowEntityEditBox::OnUpdate(afTimeStep);
}

//---------------------------------------------------------------------------

void cEditorWindowEntityEditBoxGroup::ApplyBrightnessScale(float afMul)
{
	tEntityWrapperList lstLights;
	CollectLiveLights(lstLights);
	if(lstLights.empty()) return;

	cEditorActionCompoundAction* pComp = hplNew(cEditorActionCompoundAction, ("Batch Light Brightness"));
	for(tEntityWrapperListIt it = lstLights.begin(); it != lstLights.end(); ++it)
	{
		cColor col(1, 1, 1, 1);
		if((*it)->GetProperty(eLightCol_Diffuse, col))
		{
			col.r = cMath::Clamp(col.r * afMul, 0.0f, 4.0f);
			col.g = cMath::Clamp(col.g * afMul, 0.0f, 4.0f);
			col.b = cMath::Clamp(col.b * afMul, 0.0f, 4.0f);
			iEditorAction* pAct = (*it)->CreateSetPropertyActionColor(eLightCol_Diffuse, col);
			if(pAct) pComp->AddAction(pAct);
		}
	}
	if(!pComp->IsEmpty())
		mpEditor->AddAction(pComp);
	else
		hplDelete(pComp);
}

//---------------------------------------------------------------------------

void cEditorWindowEntityEditBoxGroup::ApplyRadiusScale(float afMul)
{
	tEntityWrapperList lstLights;
	CollectLiveLights(lstLights);
	if(lstLights.empty()) return;

	cEditorActionCompoundAction* pComp = hplNew(cEditorActionCompoundAction, ("Batch Light Radius"));
	for(tEntityWrapperListIt it = lstLights.begin(); it != lstLights.end(); ++it)
	{
		float fRad = 1.0f;
		if((*it)->GetProperty(eLightFloat_Radius, fRad))
		{
			float fNewRad = cMath::Clamp(fRad * afMul, 0.1f, 150.0f);
			iEditorAction* pAct = (*it)->CreateSetPropertyActionFloat(eLightFloat_Radius, fNewRad);
			if(pAct) pComp->AddAction(pAct);
		}
	}
	if(!pComp->IsEmpty())
		mpEditor->AddAction(pComp);
	else
		hplDelete(pComp);
}

//---------------------------------------------------------------------------

void cEditorWindowEntityEditBoxGroup::ApplyTemperatureShift(bool abWarmer)
{
	tEntityWrapperList lstLights;
	CollectLiveLights(lstLights);
	if(lstLights.empty()) return;

	cEditorActionCompoundAction* pComp = hplNew(cEditorActionCompoundAction, (abWarmer ? "Batch Lights Warmer" : "Batch Lights Cooler"));
	for(tEntityWrapperListIt it = lstLights.begin(); it != lstLights.end(); ++it)
	{
		cColor col(1, 1, 1, 1);
		if((*it)->GetProperty(eLightCol_Diffuse, col))
		{
			float fLum = cMath::Max(0.05f, (col.r + col.g + col.b) / 3.0f);
			if(abWarmer)
			{
				col.r = cMath::Clamp(col.r * 1.12f + 0.02f * fLum, 0.0f, 4.0f);
				col.g = cMath::Clamp(col.g * 1.01f, 0.0f, 4.0f);
				col.b = cMath::Clamp(col.b * 0.86f, 0.0f, 4.0f);
			}
			else
			{
				col.r = cMath::Clamp(col.r * 0.88f, 0.0f, 4.0f);
				col.g = cMath::Clamp(col.g * 1.00f, 0.0f, 4.0f);
				col.b = cMath::Clamp(col.b * 1.14f + 0.02f * fLum, 0.0f, 4.0f);
			}
			iEditorAction* pAct = (*it)->CreateSetPropertyActionColor(eLightCol_Diffuse, col);
			if(pAct) pComp->AddAction(pAct);
		}
	}
	if(!pComp->IsEmpty())
		mpEditor->AddAction(pComp);
	else
		hplDelete(pComp);
}

//---------------------------------------------------------------------------

void cEditorWindowEntityEditBoxGroup::ApplyBatchShadows(bool abCast)
{
	tEntityWrapperList lstLights;
	CollectLiveLights(lstLights);
	if(lstLights.empty()) return;

	cEditorActionCompoundAction* pComp = hplNew(cEditorActionCompoundAction, (abCast ? "Batch Shadows ON" : "Batch Shadows OFF"));
	for(tEntityWrapperListIt it = lstLights.begin(); it != lstLights.end(); ++it)
	{
		iEditorAction* pAct = (*it)->CreateSetPropertyActionBool(eLightBool_CastShadows, abCast);
		if(pAct) pComp->AddAction(pAct);
	}
	if(!pComp->IsEmpty())
		mpEditor->AddAction(pComp);
	else
		hplDelete(pComp);
}

//---------------------------------------------------------------------------

void cEditorWindowEntityEditBoxGroup::ApplyBatchActive(bool abActive)
{
	if(mpEditor == NULL || mpEditor->GetEditorWorld() == NULL) return;
	iEditorWorld* pWorld = mpEditor->GetEditorWorld();

	cEditorActionCompoundAction* pComp = hplNew(cEditorActionCompoundAction, (abActive ? "Set Selection Active ON" : "Set Selection Active OFF"));
	for(size_t i = 0; i < mvEntityIDs.size(); ++i)
	{
		iEntityWrapper* pEnt = pWorld->GetEntity(mvEntityIDs[i]);
		if(pEnt)
		{
			iEditorAction* pAct = pEnt->CreateSetPropertyActionBool(eObjBool_Active, abActive);
			if(pAct) pComp->AddAction(pAct);
		}
	}
	if(!pComp->IsEmpty())
		mpEditor->AddAction(pComp);
	else
		hplDelete(pComp);
}

//---------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxGroup::WindowSpecificInputCallback(iEditorInput* apInput)
{
	if(apInput == mpInpSharedColor && mpInpSharedColor)
	{
		tEntityWrapperList lstLights;
		CollectLiveLights(lstLights);
		if(!lstLights.empty())
		{
			cColor col = mpInpSharedColor->GetValue();
			cEditorActionCompoundAction* pComp = hplNew(cEditorActionCompoundAction, ("Batch Light Color"));
			for(tEntityWrapperListIt it = lstLights.begin(); it != lstLights.end(); ++it)
			{
				iEditorAction* pAct = (*it)->CreateSetPropertyActionColor(eLightCol_Diffuse, col);
				if(pAct) pComp->AddAction(pAct);
			}
			if(!pComp->IsEmpty())
				mpEditor->AddAction(pComp);
			else
				hplDelete(pComp);
		}
		return true;
	}
	return cEditorWindowEntityEditBox::WindowSpecificInputCallback(apInput);
}

//---------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxGroup::Button_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == mpBtnSnapFloor && mpEditMode && mpEditor && mpEditor->GetSelection())
	{
		iEditorAction* pAct = mpEditMode->CreateSnapToSurfaceAction(mpEditor->GetSelection()->GetEntityIDs());
		if(pAct) mpEditor->AddAction(pAct);
	}
	else if(apWidget == mpBtnReplaceAsset && mpEditor)
	{
		mpEditor->ShowReplaceAssetWindow();
	}
	else if(apWidget == mpBtnAllActiveOn)
		ApplyBatchActive(true);
	else if(apWidget == mpBtnAllActiveOff)
		ApplyBatchActive(false);
	else if(apWidget == mpBtnBrightM20)
		ApplyBrightnessScale(0.80f);
	else if(apWidget == mpBtnBrightM10)
		ApplyBrightnessScale(0.90f);
	else if(apWidget == mpBtnBrightP10)
		ApplyBrightnessScale(1.10f);
	else if(apWidget == mpBtnBrightP20)
		ApplyBrightnessScale(1.20f);
	else if(apWidget == mpBtnRadM20)
		ApplyRadiusScale(0.80f);
	else if(apWidget == mpBtnRadM10)
		ApplyRadiusScale(0.90f);
	else if(apWidget == mpBtnRadP10)
		ApplyRadiusScale(1.10f);
	else if(apWidget == mpBtnRadP20)
		ApplyRadiusScale(1.20f);
	else if(apWidget == mpBtnWarmer)
		ApplyTemperatureShift(true);
	else if(apWidget == mpBtnCooler)
		ApplyTemperatureShift(false);
	else if(apWidget == mpBtnShadowsOn)
		ApplyBatchShadows(true);
	else if(apWidget == mpBtnShadowsOff)
		ApplyBatchShadows(false);

	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxGroup, Button_OnPressed);

//---------------------------------------------------------------------------
