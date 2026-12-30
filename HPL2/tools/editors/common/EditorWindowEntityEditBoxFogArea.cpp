/*
 * Copyright © 2009-2020 Frictional Games
 * 
 * This file is part of Amnesia: The Dark Descent.
 * 
 * Amnesia: The Dark Descent is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version. 

 * Amnesia: The Dark Descent is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 * 
 * You should have received a copy of the GNU General Public License
 * along with Amnesia: The Dark Descent.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "EditorWindowEntityEditBoxFogArea.h"
#include "EditorHelper.h"
#include "EntityWrapperFogArea.h"
#include "EditorInput.h"
#include "EditorAction.h"

#include <cmath>

namespace
{
	struct sEditFogPreset
	{
		const wchar_t* mpName;
		cColor mColor;
		float mfStart;
		float mfEnd;
		float mfFalloff;
		cColor mAccent;
	};

	static const sEditFogPreset kEditFogPresets[6] = {
		{ L"Dungeon Mist", cColor(0.32f, 0.36f, 0.44f, 0.65f), 0.5f, 14.0f, 1.0f, cColor(0.36f, 0.68f, 0.98f, 1.0f) },
		{ L"Crypt Fog",    cColor(0.22f, 0.30f, 0.34f, 0.80f), 0.0f, 10.0f, 1.3f, cColor(0.18f, 0.84f, 0.78f, 1.0f) },
		{ L"Deep Abyss",   cColor(0.05f, 0.06f, 0.10f, 0.95f), 1.0f, 18.0f, 0.8f, cColor(0.56f, 0.44f, 0.96f, 1.0f) },
		{ L"Blood Haze",   cColor(0.42f, 0.08f, 0.10f, 0.72f), 0.0f, 12.0f, 1.1f, cColor(0.92f, 0.30f, 0.36f, 1.0f) },
		{ L"Toxic Vapor",  cColor(0.16f, 0.38f, 0.18f, 0.75f), 0.0f,  9.0f, 1.4f, cColor(0.24f, 0.84f, 0.44f, 1.0f) },
		{ L"Moonlit Dust", cColor(0.46f, 0.56f, 0.74f, 0.48f), 2.0f, 24.0f, 0.9f, cColor(0.96f, 0.72f, 0.24f, 1.0f) }
	};
}

//------------------------------------------------------------

cEditorWindowEntityEditFogArea::cEditorWindowEntityEditFogArea(cEditorEditModeSelect* apEditMode, cEntityWrapperFogArea* apArea) : cEditorWindowEntityEditBox(apEditMode,apArea)
{
	mpFogArea = apArea;
	for(int i = 0; i < 6; ++i) mvPresetBtns[i] = NULL;
	mpFogPreviewFrame = NULL;
	mpWhiteGfx = NULL;
}

//------------------------------------------------------------

cEditorWindowEntityEditFogArea::~cEditorWindowEntityEditFogArea()
{
	if(mpSet && mpSet->GetGui() && mpWhiteGfx)
	{
		mpSet->GetGui()->DestroyGfx(mpWhiteGfx);
		mpWhiteGfx = NULL;
	}
}

//------------------------------------------------------------

void cEditorWindowEntityEditFogArea::Create()
{
	cWidgetTab* pTabGeneral = mpTabs->AddTab(_W("General"));
	cWidgetTab* pTab = mpTabs->AddTab(_W("Fog"));

	mpWhiteGfx = mpSet->GetGui()->CreateGfxFilledRect(cColor(1, 1, 1, 1), eGuiMaterial_Alpha);

	auto AddSectionHeader = [&](iWidget* apPar, float& afY, const tWString& asTitle, const cColor& aAccent)
	{
		cWidgetFrame* pBar = mpSet->CreateWidgetFrame(cVector3f(10.0f, afY + 1.0f, 0.2f), cVector2f(3.0f, 13.0f), false, apPar);
		pBar->SetDrawBackground(true);
		pBar->SetBackGroundColor(aAccent);

		cWidgetLabel* pLbl = mpSet->CreateWidgetLabel(cVector3f(17.0f, afY, 0.2f), cVector2f(166.0f, 15.0f), asTitle, apPar);
		pLbl->SetDefaultFontSize(cVector2f(10.5f, 10.5f));
		pLbl->SetDefaultFontColor(aAccent);

		cWidgetFrame* pLine = mpSet->CreateWidgetFrame(cVector3f(10.0f, afY + 16.0f, 0.2f), cVector2f(174.0f, 1.0f), false, apPar);
		pLine->SetDrawBackground(true);
		pLine->SetBackGroundColor(cColor(aAccent.r, aAccent.g, aAccent.b, 0.28f));

		afY += 22.0f;
	};

	const cColor colBlue  (0.36f, 0.68f, 0.98f, 1.0f);
	const cColor colCyan  (0.18f, 0.82f, 0.92f, 1.0f);
	const cColor colTeal  (0.18f, 0.84f, 0.62f, 1.0f);
	const cColor colAmber (0.96f, 0.68f, 0.20f, 1.0f);
	const cColor colViolet(0.68f, 0.50f, 0.98f, 1.0f);

	// ---- Tab 1: General ----
	AddPropertyName(pTabGeneral);
	AddPropertyActive(pTabGeneral);
	AddPropertyPosition(pTabGeneral);
	AddPropertyRotation(pTabGeneral);
	AddPropertyScale(pTabGeneral);
	mpInpScale->SetLabel(_W("Size"));

	cVector3f vPos = cVector3f(10, 10, 0.1f);
	AddSectionHeader(pTabGeneral, vPos.y, _W("IDENTITY"), colBlue);
	mpInpName->SetPosition(vPos);
	vPos.y += mpInpName->GetSize().y + 6.0f;
	mpInpActive->SetPosition(vPos);
	vPos.y += mpInpActive->GetSize().y + 14.0f;

	AddSectionHeader(pTabGeneral, vPos.y, _W("TRANSFORM"), colAmber);
	mpInpPosition->SetPosition(vPos);
	vPos.y += mpInpPosition->GetSize().y + 8.0f;
	mpInpRotation->SetPosition(vPos);
	vPos.y += mpInpRotation->GetSize().y + 8.0f;
	mpInpScale->SetPosition(vPos);

	// ---- Tab 2: Fog (Full Presets + Live Preview + Bounded Scrub Wheels!) ----
	vPos = cVector3f(10, 10, 0.1f);
	AddSectionHeader(pTab, vPos.y, _W("ATMOSPHERE PRESETS"), colCyan);

	for(int i = 0; i < 6; ++i)
	{
		float fX = 8.0f + (float)(i % 2) * 84.0f;
		float fY = vPos.y + (float)(i / 2) * 28.0f;
		mvPresetBtns[i] = mpSet->CreateWidgetButton(cVector3f(fX, fY, 0.2f), cVector2f(80.0f, 24.0f), kEditFogPresets[i].mpName, pTab);
		mvPresetBtns[i]->SetDefaultFontSize(cVector2f(10.0f, 10.0f));
		mvPresetBtns[i]->SetUserValue(i);
		mvPresetBtns[i]->SetAccentColor(kEditFogPresets[i].mAccent);
		mvPresetBtns[i]->SetToolTip(_W("Apply atmospheric Color, Start/End & Falloff preset directly to this placed Fog Area"));
		mvPresetBtns[i]->SetToolTipEnabled(true);
		mvPresetBtns[i]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(PresetBtn_Pressed));
	}
	vPos.y += 3 * 28.0f + 12.0f;

	AddSectionHeader(pTab, vPos.y, _W("COLOR & DENSITY"), colTeal);
	mpInpColor = CreateInputColorFrame(vPos, _W("Fog Color (RGBA)"), "", pTab);
	vPos.y += mpInpColor->GetSize().y + 8.0f;

	mpFogPreviewFrame = mpSet->CreateWidgetFrame(cVector3f(8.0f, vPos.y, 0.2f), cVector2f(164.0f, 32.0f), false, pTab);
	mpFogPreviewFrame->SetDrawBackground(false);
	mpFogPreviewFrame->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(FogPreview_OnDraw));
	vPos.y += 42.0f;

	AddSectionHeader(pTab, vPos.y, _W("DISTANCE & FALLOFF"), colAmber);
	mpInpStart = CreateInputNumber(cVector3f(8.0f, vPos.y, 0.1f), _W("Start Dist (m)"), "", pTab, 78.0f, 0.5f);
	mpInpStart->SetLowerBound(true, 0.0f);
	mpInpStart->SetUpperBound(true, 100.0f);

	mpInpEnd = CreateInputNumber(cVector3f(92.0f, vPos.y, 0.1f), _W("End Dist (m)"), "", pTab, 78.0f, 1.0f);
	mpInpEnd->SetLowerBound(true, 0.5f);
	mpInpEnd->SetUpperBound(true, 200.0f);
	vPos.y += mpInpStart->GetSize().y + 10.0f;

	mpInpFalloffExp = CreateInputNumber(cVector3f(8.0f, vPos.y, 0.1f), _W("Falloff Exponent (0.1 - 5)"), "", pTab, 162.0f, 0.1f);
	mpInpFalloffExp->SetLowerBound(true, 0.1f);
	mpInpFalloffExp->SetUpperBound(true, 5.0f);
	vPos.y += mpInpFalloffExp->GetSize().y + 14.0f;

	AddSectionHeader(pTab, vPos.y, _W("BOX RENDERING"), colViolet);
	mpInpShowBacksideWhenInside = CreateInputBool(vPos, _W("Backside When Inside"), "", pTab);
	vPos.y += mpInpShowBacksideWhenInside->GetSize().y + 6.0f;
	mpInpShowBacksideWhenOutside = CreateInputBool(vPos, _W("Backside When Outside"), "", pTab);
}

//------------------------------------------------------------

void cEditorWindowEntityEditFogArea::OnUpdate(float afTimeStep)
{
	cEditorWindowEntityEditBox::OnUpdate(afTimeStep);
	mpInpColor->SetValue(mpFogArea->GetColor(), false);
	mpInpStart->SetValue(mpFogArea->GetStart(), false);
	mpInpEnd->SetValue(mpFogArea->GetEnd(), false);
	mpInpFalloffExp->SetValue(mpFogArea->GetFalloffExp(), false);
	mpInpShowBacksideWhenInside->SetValue(mpFogArea->GetShownBacksideWhenInside(), false);
	mpInpShowBacksideWhenOutside->SetValue(mpFogArea->GetShownBacksideWhenOutside(), false);
}

//------------------------------------------------------------

bool cEditorWindowEntityEditFogArea::WindowSpecificInputCallback(iEditorInput* apInput)
{
	if(cEditorWindowEntityEditBox::WindowSpecificInputCallback(apInput))
		return true;

	iEditorAction* pAction = NULL;
	int lID = mpEntity->GetID();
	iEditorWorld* pWorld = mpEditor->GetEditorWorld();

	tString strFilename;

	/////////////////////////////////////////////////////
	if(apInput==mpInpColor)
	{
		pAction = mpEntity->CreateSetPropertyActionColor(eFogAreaCol_Color, mpInpColor->GetValue());
	}
	else if(apInput==mpInpStart)
	{
		float fStart = mpInpStart->GetValue();
		if(mpFogArea && fStart >= mpFogArea->GetEnd() - 0.5f)
			fStart = cMath::Max(0.0f, mpFogArea->GetEnd() - 0.5f);
		pAction = mpEntity->CreateSetPropertyActionFloat(eFogAreaFloat_Start, fStart);
	}
	else if(apInput==mpInpEnd)
	{
		float fEnd = mpInpEnd->GetValue();
		if(mpFogArea && fEnd <= mpFogArea->GetStart() + 0.5f)
			fEnd = mpFogArea->GetStart() + 0.5f;
		pAction = mpEntity->CreateSetPropertyActionFloat(eFogAreaFloat_End, fEnd);
	}
	else if(apInput==mpInpFalloffExp)
	{
		pAction = mpEntity->CreateSetPropertyActionFloat(eFogAreaFloat_FalloffExp, mpInpFalloffExp->GetValue());
	}
	else if(apInput==mpInpShowBacksideWhenInside)
	{
		pAction = mpEntity->CreateSetPropertyActionBool(eFogAreaBool_ShownBacksideWhenInside, mpInpShowBacksideWhenInside->GetValue());
	}
	else if(apInput==mpInpShowBacksideWhenOutside)
	{
		pAction = mpEntity->CreateSetPropertyActionBool(eFogAreaBool_ShownBacksideWhenOutside, mpInpShowBacksideWhenOutside->GetValue());
	}
	else
		return false;
	
	mpEditor->AddAction(pAction);

	return true;
}

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditFogArea::PresetBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == NULL || mpEntity == NULL) return true;
	int lIdx = apWidget->GetUserValue();
	if(lIdx < 0 || lIdx >= 6) return true;

	const sEditFogPreset& pr = kEditFogPresets[lIdx];
	cEditorActionCompoundAction* pComp = hplNew(cEditorActionCompoundAction, ("Apply Fog Area Preset"));
	pComp->AddAction(mpEntity->CreateSetPropertyActionColor(eFogAreaCol_Color, pr.mColor));
	pComp->AddAction(mpEntity->CreateSetPropertyActionFloat(eFogAreaFloat_Start, pr.mfStart));
	pComp->AddAction(mpEntity->CreateSetPropertyActionFloat(eFogAreaFloat_End, pr.mfEnd));
	pComp->AddAction(mpEntity->CreateSetPropertyActionFloat(eFogAreaFloat_FalloffExp, pr.mfFalloff));
	mpEditor->AddAction(pComp);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditFogArea, PresetBtn_Pressed);

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditFogArea::FogPreview_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpFogPreviewFrame == NULL || mpWhiteGfx == NULL || mpFogArea == NULL) return true;
	cVector3f vP = mpFogPreviewFrame->GetGlobalPosition();
	cVector2f vS = mpFogPreviewFrame->GetSize();
	float fZ = vP.z + 0.2f;

	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vP.x, vP.y, fZ), vS, cColor(0.06f, 0.07f, 0.10f, 1.0f));
	for(int gx = 0; gx < (int)vS.x; gx += 12)
	{
		for(int gy = 0; gy < (int)vS.y; gy += 12)
		{
			if(((gx / 12) + (gy / 12)) % 2 == 0)
			{
				float fw = cMath::Min(12.0f, vS.x - (float)gx);
				float fh = cMath::Min(12.0f, vS.y - (float)gy);
				mpSet->DrawGfx(mpWhiteGfx, cVector3f(vP.x + (float)gx, vP.y + (float)gy, fZ + 0.02f),
					cVector2f(fw, fh), cColor(0.11f, 0.13f, 0.17f, 1.0f));
			}
		}
	}

	cColor col = mpFogArea->GetColor();
	float fStart = mpFogArea->GetStart();
	float fEnd = cMath::Max(fStart + 0.5f, mpFogArea->GetEnd());
	float fExp = cMath::Clamp(mpFogArea->GetFalloffExp(), 0.1f, 5.0f);
	float fMaxDist = fEnd * 1.15f;

	const int lSlices = 34;
	float fSliceW = (vS.x - 2.0f) / (float)lSlices;
	for(int i = 0; i < lSlices; ++i)
	{
		float fDist = ((float)i + 0.5f) / (float)lSlices * fMaxDist;
		float fT = cMath::Clamp((fDist - fStart) / cMath::Max(0.1f, fEnd - fStart), 0.0f, 1.0f);
		float fFogAmt = powf(fT, fExp) * cMath::Clamp(col.a, 0.0f, 1.0f);
		mpSet->DrawGfx(mpWhiteGfx,
			cVector3f(vP.x + 1.0f + (float)i * fSliceW, vP.y + 1.0f, fZ + 0.06f),
			cVector2f(fSliceW + 0.6f, vS.y - 2.0f), cColor(col.r, col.g, col.b, fFogAmt));
	}

	cColor rimCol(0.32f, 0.38f, 0.48f, 0.90f);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vP.x, vP.y, fZ + 0.12f), cVector2f(vS.x, 1.0f), rimCol);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vP.x, vP.y + vS.y - 1.0f, fZ + 0.12f), cVector2f(vS.x, 1.0f), rimCol);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vP.x, vP.y, fZ + 0.12f), cVector2f(1.0f, vS.y), rimCol);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vP.x + vS.x - 1.0f, vP.y, fZ + 0.12f), cVector2f(1.0f, vS.y), rimCol);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditFogArea, FogPreview_OnDraw);

//----------------------------------------------------------------------------

