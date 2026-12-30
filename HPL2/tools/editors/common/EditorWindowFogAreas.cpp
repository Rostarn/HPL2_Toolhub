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

#include "EditorWindowFogAreas.h"
#include "EditorEditModeFogAreas.h"

#include <cmath>

namespace
{
	struct sFogPreset
	{
		const wchar_t* mpName;
		cColor mColor;
		float mfStart;
		float mfEnd;
		float mfFalloff;
		cColor mAccent;
	};

	static const sFogPreset kFogPresets[6] = {
		{ L"Dungeon Mist", cColor(0.32f, 0.36f, 0.44f, 0.65f), 0.5f, 14.0f, 1.0f, cColor(0.36f, 0.68f, 0.98f, 1.0f) },
		{ L"Crypt Fog",    cColor(0.22f, 0.30f, 0.34f, 0.80f), 0.0f, 10.0f, 1.3f, cColor(0.18f, 0.84f, 0.78f, 1.0f) },
		{ L"Deep Abyss",   cColor(0.05f, 0.06f, 0.10f, 0.95f), 1.0f, 18.0f, 0.8f, cColor(0.56f, 0.44f, 0.96f, 1.0f) },
		{ L"Blood Haze",   cColor(0.42f, 0.08f, 0.10f, 0.72f), 0.0f, 12.0f, 1.1f, cColor(0.92f, 0.30f, 0.36f, 1.0f) },
		{ L"Toxic Vapor",  cColor(0.16f, 0.38f, 0.18f, 0.75f), 0.0f,  9.0f, 1.4f, cColor(0.24f, 0.84f, 0.44f, 1.0f) },
		{ L"Moonlit Dust", cColor(0.46f, 0.56f, 0.74f, 0.48f), 2.0f, 24.0f, 0.9f, cColor(0.96f, 0.72f, 0.24f, 1.0f) }
	};
}

//---------------------------------------------------------------------------

/////////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
/////////////////////////////////////////////////////////////////////////////

//---------------------------------------------------------------------------

cEditorWindowFogAreas::cEditorWindowFogAreas(cEditorEditModeFogAreas* apEditMode) : iEditModeObjectCreatorWindow(apEditMode)
{
	for(int i = 0; i < 6; ++i) mvPresetBtns[i] = NULL;
	mpInpColor = NULL;
	mpFogPreviewFrame = NULL;
	mpWhiteGfx = NULL;
	mpInpStart = NULL;
	mpInpEnd = NULL;
	mpInpFalloffExp = NULL;
	mpInpBacksideOutside = NULL;
	mpInpBacksideInside = NULL;
	mpLblFogHint = NULL;
}

cEditorWindowFogAreas::~cEditorWindowFogAreas()
{
	if(mpSet && mpSet->GetGui() && mpWhiteGfx)
	{
		mpSet->GetGui()->DestroyGfx(mpWhiteGfx);
		mpWhiteGfx = NULL;
	}
}

//---------------------------------------------------------------------------

/////////////////////////////////////////////////////////////////////////////
// PROTECTED METHODS
/////////////////////////////////////////////////////////////////////////////

//---------------------------------------------------------------------------

void cEditorWindowFogAreas::OnInitLayout()
{
	mpBGFrame->SetSize(cVector2f(204, 620));
	mpBGFrame->SetClipActive(false);

	mpWhiteGfx = mpSet->GetGui()->CreateGfxFilledRect(cColor(1, 1, 1, 1), eGuiMaterial_Alpha);

	auto AddSectionHeader = [&](float& afY, const tWString& asTitle, const cColor& aAccent)
	{
		cWidgetFrame* pBar = mpSet->CreateWidgetFrame(cVector3f(10.0f, afY + 1.0f, 0.2f), cVector2f(3.0f, 13.0f), false, mpBGFrame);
		pBar->SetDrawBackground(true);
		pBar->SetBackGroundColor(aAccent);

		cWidgetLabel* pLbl = mpSet->CreateWidgetLabel(cVector3f(17.0f, afY, 0.2f), cVector2f(174.0f, 15.0f), asTitle, mpBGFrame);
		pLbl->SetDefaultFontSize(cVector2f(10.5f, 10.5f));
		pLbl->SetDefaultFontColor(aAccent);

		cWidgetFrame* pLine = mpSet->CreateWidgetFrame(cVector3f(10.0f, afY + 16.0f, 0.2f), cVector2f(184.0f, 1.0f), false, mpBGFrame);
		pLine->SetDrawBackground(true);
		pLine->SetBackGroundColor(cColor(aAccent.r, aAccent.g, aAccent.b, 0.28f));

		afY += 22.0f;
	};

	const cColor colCyan  (0.18f, 0.82f, 0.92f, 1.0f);
	const cColor colTeal  (0.18f, 0.84f, 0.62f, 1.0f);
	const cColor colAmber (0.96f, 0.68f, 0.20f, 1.0f);
	const cColor colViolet(0.68f, 0.50f, 0.98f, 1.0f);

	cVector3f vPos = cVector3f(10, 10, 0.1f);

	// ---- Section 1: Atmospheric Presets ----
	AddSectionHeader(vPos.y, _W("ATMOSPHERE PRESETS"), colCyan);

	for(int i = 0; i < 6; ++i)
	{
		float fX = 10.0f + (float)(i % 2) * 94.0f;
		float fY = vPos.y + (float)(i / 2) * 28.0f;
		mvPresetBtns[i] = mpSet->CreateWidgetButton(cVector3f(fX, fY, 0.2f), cVector2f(90.0f, 24.0f), kFogPresets[i].mpName, mpBGFrame);
		mvPresetBtns[i]->SetDefaultFontSize(cVector2f(10.2f, 10.2f));
		mvPresetBtns[i]->SetUserValue(i);
		mvPresetBtns[i]->SetAccentColor(kFogPresets[i].mAccent);
		mvPresetBtns[i]->SetToolTip(_W("Apply atmospheric Color, Start/End distance & Falloff curve for newly placed Fog Areas"));
		mvPresetBtns[i]->SetToolTipEnabled(true);
		mvPresetBtns[i]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(PresetBtn_Pressed));
	}
	vPos.y += 3 * 28.0f + 12.0f;

	// ---- Section 2: Color & Live Falloff Preview ----
	AddSectionHeader(vPos.y, _W("COLOR & DENSITY"), colTeal);

	mpInpColor = CreateInputColorFrame(vPos, _W("Fog Color (RGBA)"), "", mpBGFrame);
	mpInpColor->SetValue(cColor(0.32f, 0.36f, 0.44f, 0.65f), false);
	vPos.y += mpInpColor->GetSize().y + 10.0f;

	mpFogPreviewFrame = mpSet->CreateWidgetFrame(cVector3f(vPos.x, vPos.y, 0.2f), cVector2f(184.0f, 34.0f), false, mpBGFrame);
	mpFogPreviewFrame->SetDrawBackground(false);
	mpFogPreviewFrame->SetToolTip(_W("Live near-to-far fog density preview using Color, Alpha, Start/End & Falloff Exponent"));
	mpFogPreviewFrame->SetToolTipEnabled(true);
	mpFogPreviewFrame->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(FogPreview_OnDraw));
	vPos.y += 46.0f;

	// ---- Section 3: Distance & Falloff Curve ----
	AddSectionHeader(vPos.y, _W("DISTANCE & FALLOFF"), colAmber);

	mpInpStart = CreateInputNumber(vPos, _W("Start Dist (m)"), "", mpBGFrame, 88.0f, 0.5f);
	mpInpStart->SetLowerBound(true, 0.0f);
	mpInpStart->SetUpperBound(true, 100.0f);
	mpInpStart->SetValue(0.0f, false);

	mpInpEnd = CreateInputNumber(vPos + cVector3f(96.0f, 0, 0), _W("End Dist (m)"), "", mpBGFrame, 88.0f, 1.0f);
	mpInpEnd->SetLowerBound(true, 0.5f);
	mpInpEnd->SetUpperBound(true, 200.0f);
	mpInpEnd->SetValue(10.0f, false);
	vPos.y += mpInpStart->GetSize().y + 12.0f;

	mpInpFalloffExp = CreateInputNumber(vPos, _W("Falloff Exponent (0.1 - 5)"), "", mpBGFrame, 184.0f, 0.1f);
	mpInpFalloffExp->SetLowerBound(true, 0.1f);
	mpInpFalloffExp->SetUpperBound(true, 5.0f);
	mpInpFalloffExp->SetValue(1.0f, false);
	vPos.y += mpInpFalloffExp->GetSize().y + 16.0f;

	// ---- Section 4: Box Rendering ----
	AddSectionHeader(vPos.y, _W("BOX RENDERING"), colViolet);

	mpInpBacksideOutside = CreateInputBool(vPos, _W("Backside When Outside"), "", mpBGFrame);
	mpInpBacksideOutside->SetValue(false, false);
	vPos.y += mpInpBacksideOutside->GetSize().y + 8.0f;

	mpInpBacksideInside = CreateInputBool(vPos, _W("Backside When Inside"), "", mpBGFrame);
	mpInpBacksideInside->SetValue(true, false);
	vPos.y += mpInpBacksideInside->GetSize().y + 12.0f;

	mpLblFogHint = mpSet->CreateWidgetLabel(vPos, cVector2f(184.0f, 44.0f),
		_W("Tip: Color Alpha controls fog opacity. Lower Falloff (<1) thickens fog quickly; higher (>1) fades smoothly."), mpBGFrame);
	mpLblFogHint->SetWordWrap(true);
	mpLblFogHint->SetDefaultFontSize(cVector2f(10.0f, 10.0f));
	mpLblFogHint->SetDefaultFontColor(cColor(0.60f, 0.68f, 0.80f, 1.0f));
}

//---------------------------------------------------------------------------

bool cEditorWindowFogAreas::WindowSpecificInputCallback(iEditorInput* apInput)
{
	if(apInput == mpInpStart && mpInpStart && mpInpEnd)
	{
		if(mpInpStart->GetValue() > mpInpEnd->GetValue() - 0.5f)
			mpInpEnd->SetValue(mpInpStart->GetValue() + 0.5f, false);
		return true;
	}
	if(apInput == mpInpEnd && mpInpStart && mpInpEnd)
	{
		if(mpInpEnd->GetValue() < mpInpStart->GetValue() + 0.5f)
			mpInpStart->SetValue(cMath::Max(0.0f, mpInpEnd->GetValue() - 0.5f), false);
		return true;
	}
	return iEditModeObjectCreatorWindow::WindowSpecificInputCallback(apInput);
}

//---------------------------------------------------------------------------

bool cEditorWindowFogAreas::PresetBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == NULL) return true;
	int lIdx = apWidget->GetUserValue();
	if(lIdx < 0 || lIdx >= 6) return true;

	const sFogPreset& pr = kFogPresets[lIdx];
	if(mpInpColor)      mpInpColor->SetValue(pr.mColor, false);
	if(mpInpStart)      mpInpStart->SetValue(pr.mfStart, false);
	if(mpInpEnd)        mpInpEnd->SetValue(pr.mfEnd, false);
	if(mpInpFalloffExp) mpInpFalloffExp->SetValue(pr.mfFalloff, false);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowFogAreas, PresetBtn_Pressed);

//---------------------------------------------------------------------------

bool cEditorWindowFogAreas::FogPreview_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpFogPreviewFrame == NULL || mpWhiteGfx == NULL) return true;
	cVector3f vP = mpFogPreviewFrame->GetGlobalPosition();
	cVector2f vS = mpFogPreviewFrame->GetSize();
	float fZ = vP.z + 0.2f;

	// Dark dungeon backdrop with subtle depth checker grid so alpha fog reads clearly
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

	// Render 36 horizontal slices showing real fog accumulation from 0 -> End distance
	cColor col = GetFogAreaColor();
	float fStart = GetStart();
	float fEnd = cMath::Max(fStart + 0.5f, GetEnd());
	float fExp = cMath::Clamp(GetFalloffExp(), 0.1f, 5.0f);
	float fMaxDist = fEnd * 1.15f;

	const int lSlices = 36;
	float fSliceW = (vS.x - 2.0f) / (float)lSlices;
	for(int i = 0; i < lSlices; ++i)
	{
		float fDist = ((float)i + 0.5f) / (float)lSlices * fMaxDist;
		float fT = cMath::Clamp((fDist - fStart) / cMath::Max(0.1f, fEnd - fStart), 0.0f, 1.0f);
		float fFogAmt = powf(fT, fExp) * cMath::Clamp(col.a, 0.0f, 1.0f);
		cColor sliceCol(col.r, col.g, col.b, fFogAmt);
		mpSet->DrawGfx(mpWhiteGfx,
			cVector3f(vP.x + 1.0f + (float)i * fSliceW, vP.y + 1.0f, fZ + 0.06f),
			cVector2f(fSliceW + 0.6f, vS.y - 2.0f), sliceCol);
	}

	// Crisp border + Start/End labels
	cColor rimCol(0.32f, 0.38f, 0.48f, 0.90f);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vP.x, vP.y, fZ + 0.12f), cVector2f(vS.x, 1.0f), rimCol);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vP.x, vP.y + vS.y - 1.0f, fZ + 0.12f), cVector2f(vS.x, 1.0f), rimCol);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vP.x, vP.y, fZ + 0.12f), cVector2f(1.0f, vS.y), rimCol);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vP.x + vS.x - 1.0f, vP.y, fZ + 0.12f), cVector2f(1.0f, vS.y), rimCol);

	iFontData* pFont = mpSet->GetSkin()->GetFont(eGuiSkinFont_Default)->mpFont;
	if(pFont)
	{
		mpSet->DrawFont(_W("Near"), pFont, cVector3f(vP.x + 5.0f, vP.y + vS.y - 13.0f, fZ + 0.15f),
			cVector2f(9.0f, 9.0f), cColor(0.92f, 0.95f, 1.0f, 0.85f), eFontAlign_Left);
		mpSet->DrawFont(_W("Far (End)"), pFont, cVector3f(vP.x + vS.x - 5.0f, vP.y + vS.y - 13.0f, fZ + 0.15f),
			cVector2f(9.0f, 9.0f), cColor(0.92f, 0.95f, 1.0f, 0.85f), eFontAlign_Right);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowFogAreas, FogPreview_OnDraw);

//---------------------------------------------------------------------------
