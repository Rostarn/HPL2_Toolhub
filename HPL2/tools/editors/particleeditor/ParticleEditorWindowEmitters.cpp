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

#include "ParticleEditorWindowEmitters.h"

#include "../common/EditorInput.h"
#include "../common/EntityWrapper.h"
#include "EntityWrapperParticleEmitter.h"
#include "ParticleEditorWorld.h"
#include "ParticleEditor.h"
#include "ParticleEditorWindowEmitterParams.h"
#include "../toolhub/ToolhubTheme.h"


//-------------------------------------------------------------

//////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////

//-------------------------------------------------------------

cParticleEditorWindowEmitters::cParticleEditorWindowEmitters(iEditorBase* apEditor) : iEditorWindow(apEditor, "Emitters window")
{
	mbEmittersUpdated = false;
	mpPillMute = NULL;
	mpPillSolo = NULL;
	mpDivider = NULL;
	mpWhiteGfx = NULL;
	mpCircleGfx = NULL;
}

//-------------------------------------------------------------

cParticleEditorWindowEmitters::~cParticleEditorWindowEmitters()
{
	if(mpSet && mpSet->GetGui())
	{
		if(mpWhiteGfx) mpSet->GetGui()->DestroyGfx(mpWhiteGfx);
		if(mpCircleGfx) mpSet->GetGui()->DestroyGfx(mpCircleGfx);
	}
	mpWhiteGfx = NULL;
	mpCircleGfx = NULL;
}

//-------------------------------------------------------------

//////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////

//-------------------------------------------------------------

void cParticleEditorWindowEmitters::SelectEntry(int alIdx)
{
	mpEnumEmitters->SetValue(alIdx);
	UpdateMuteSoloButtons();
}

//-------------------------------------------------------------

void cParticleEditorWindowEmitters::Reset()
{
	mpEnumEmitters->SetValue(-1);
	mpWEmitterParams->SetCurrentEmitter(NULL);
	UpdateMuteSoloButtons();
}

//-------------------------------------------------------------

void cParticleEditorWindowEmitters::UpdateLayoutForScreenSize()
{
	SetPosition(cVector3f(0, mpEditor->GetTopOffset() + 29.0f, 0.1f));
	if(mpWEmitterParams)
		mpWEmitterParams->UpdateLayoutForScreenSize();
}

//-------------------------------------------------------------

void cParticleEditorWindowEmitters::OnPresetLoaded()
{
	Update(0);
	mpEnumEmitters->SetValue(0);
	UpdateMuteSoloButtons();
	if(mpWEmitterParams)
		mpWEmitterParams->SetCurrentEmitter(!mvEmitters.empty() ? mvEmitters[0] : NULL);
	mpEditor->SetLayoutNeedsUpdate(true);
}

//-------------------------------------------------------------

//////////////////////////////////////////////////////////////
// PROTECTED METHODS
//////////////////////////////////////////////////////////////

//-------------------------------------------------------------

void cParticleEditorWindowEmitters::OnInitLayout()
{
	SetSize(cVector2f(512, 92));
	SetPosition(cVector3f(0, mpEditor->GetTopOffset() + 29.0f, 0.1f));

	mpWhiteGfx = mpSet->GetGui()->CreateGfxFilledRect(cColor(1, 1), eGuiMaterial_Alpha);
	cEngine* pEng = mpEditor ? mpEditor->GetEngine() : NULL;
	if(pEng)
		mpCircleGfx = cToolhubTheme::LoadHiDpiIcon(pEng, "ui_shape_circle", cVector2f(14.0f, 14.0f));

	auto SetIcon = [pEng](cWidgetButton* apBtn, const char* asName)
	{
		if(apBtn == NULL || pEng == NULL) return;
		if(cGuiGfxElement* pGfx = cToolhubTheme::LoadHiDpiIcon(pEng, asName, cVector2f(13.0f, 13.0f)))
			apBtn->SetImage(pGfx, true);
	};

	// Row 1: Full-width Active Emitter selector (Presets moved to its own Presets tab!)
	cVector3f vPos = cVector3f(10, 6, 0.1f);
	mpEnumEmitters = CreateInputEnum(vPos, _W("Active Emitter"), "InpEmitters", tWStringList(), NULL, 492);

	// Row 2 Left: Spacious One-Click Action Buttons (full words + semantic accents)
	float fBtnY = 55.0f;
	mpBNewEmitter = mpSet->CreateWidgetButton(cVector3f(10, fBtnY, 0.1f), cVector2f(114, 27), _W("Add Emitter"), mpBGFrame);
	mpBNewEmitter->SetAccentColor(cColor(0.18f, 0.82f, 0.50f, 1.0f));
	mpBNewEmitter->SetDefaultFontSize(cVector2f(11.5f));
	SetIcon(mpBNewEmitter, "ui_insert");
	mpBNewEmitter->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	mpBCopyEmitter = mpSet->CreateWidgetButton(cVector3f(130, fBtnY, 0.1f), cVector2f(102, 27), _W("Duplicate"), mpBGFrame);
	mpBCopyEmitter->SetDefaultFontSize(cVector2f(11.5f));
	SetIcon(mpBCopyEmitter, "ui_copy");
	mpBCopyEmitter->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	mpBDeleteEmitter = mpSet->CreateWidgetButton(cVector3f(238, fBtnY, 0.1f), cVector2f(84, 27), _W("Delete"), mpBGFrame);
	mpBDeleteEmitter->SetAccentColor(cColor(0.90f, 0.28f, 0.34f, 1.0f));
	mpBDeleteEmitter->SetDefaultFontSize(cVector2f(11.5f));
	SetIcon(mpBDeleteEmitter, "ui_trash");
	mpBDeleteEmitter->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	// Visual hairline divider separating One-Click Actions from Toggle Switches
	mpDivider = mpSet->CreateWidgetFrame(cVector3f(330, fBtnY + 3.0f, 0.1f), cVector2f(1.5f, 21.0f), false, mpBGFrame);
	mpDivider->SetDrawBackground(true);
	mpDivider->SetBackGroundColor(cColor(1.0f, 1.0f, 1.0f, 0.14f));

	// Row 2 Right: Distinct Glowing Pill Toggle Switches (Mute & Solo)
	mpPillMute = mpSet->CreateWidgetFrame(cVector3f(340, fBtnY, 0.1f), cVector2f(78, 27), false, mpBGFrame);
	mpPillMute->SetDrawBackground(false);
	mpPillMute->SetToolTip(_W("Mute Toggle: hide this emitter in preview (still saved to .ps file)"));
	mpPillMute->SetToolTipEnabled(true);
	mpPillMute->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(PillToggle_OnDraw));
	mpPillMute->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(PillToggle_OnMouseDown));

	mpPillSolo = mpSet->CreateWidgetFrame(cVector3f(424, fBtnY, 0.1f), cVector2f(78, 27), false, mpBGFrame);
	mpPillSolo->SetDrawBackground(false);
	mpPillSolo->SetToolTip(_W("Solo Toggle: isolate ONLY this emitter in preview"));
	mpPillSolo->SetToolTipEnabled(true);
	mpPillSolo->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(PillToggle_OnDraw));
	mpPillSolo->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(PillToggle_OnMouseDown));

	mpWEmitterParams = hplNew(cParticleEditorWindowEmitterParams,(mpEditor));
	mpWEmitterParams->Init();
	mpWEmitterParams->SetActive(true);
	mpWEmitterParams->SetEmittersWindow(this);
	mpEditor->AddWindow(mpWEmitterParams);
}

//-------------------------------------------------------------

void cParticleEditorWindowEmitters::UpdateMuteSoloButtons()
{
	cParticleEditorWorld* pWorld = (cParticleEditorWorld*)mpEditor->GetEditorWorld();
	int lIdx = mpEnumEmitters ? mpEnumEmitters->GetValue() : -1;
	bool bValid = (pWorld != NULL && lIdx >= 0 && lIdx < (int)mvEmitters.size());

	if(mpPillMute) mpPillMute->SetEnabled(bValid);
	if(mpPillSolo) mpPillSolo->SetEnabled(bValid);
}

//-------------------------------------------------------------

bool cParticleEditorWindowEmitters::PillToggle_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpWhiteGfx == NULL || apWidget == NULL) return true;
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	cParticleEditorWorld* pWorld = (cParticleEditorWorld*)mpEditor->GetEditorWorld();
	int lIdx = mpEnumEmitters ? mpEnumEmitters->GetValue() : -1;
	bool bValid = (pWorld != NULL && lIdx >= 0 && lIdx < (int)mvEmitters.size());

	bool bIsMute = (apWidget == mpPillMute);
	bool bOn = false;
	if(bValid)
	{
		int lID = mvEmitters[lIdx]->GetID();
		bOn = bIsMute ? pWorld->IsEmitterMuted(lID) : (pWorld->GetSoloEmitterID() == lID);
	}
	bool bHover = apWidget->GetMouseIsOver() && bValid;
	cColor colGlow = bIsMute ? cColor(0.96f, 0.64f, 0.16f, 1.0f) : cColor(0.18f, 0.84f, 0.68f, 1.0f);

	cVector3f vP = apWidget->GetGlobalPosition();
	cVector2f vS = apWidget->GetSize();
	float fZ = vP.z + 0.08f;

	// Outer capsule shell
	cColor colBG = bOn
		? cColor(colGlow.r * 0.24f + pal.mCardSurface.r * 0.76f,
				 colGlow.g * 0.24f + pal.mCardSurface.g * 0.76f,
				 colGlow.b * 0.24f + pal.mCardSurface.b * 0.76f, 1.0f)
		: (bHover ? pal.mCardSurface : pal.mHeaderBar);
	cColor colBorder = bOn ? colGlow : (bHover ? pal.mBorderStrong : pal.mBorderSubtle);

	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vP.x, vP.y, fZ), vS, colBG);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vP.x, vP.y, fZ + 0.02f), cVector2f(vS.x, 1.0f), colBorder);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vP.x, vP.y + vS.y - 1.0f, fZ + 0.02f), cVector2f(vS.x, 1.0f), colBorder);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vP.x, vP.y, fZ + 0.02f), cVector2f(1.0f, vS.y), colBorder);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vP.x + vS.x - 1.0f, vP.y, fZ + 0.02f), cVector2f(1.0f, vS.y), colBorder);

	// Mini sliding pill track on the left
	float fTrkW = 24.0f, fTrkH = 12.0f;
	float fTrkX = vP.x + 7.0f;
	float fTrkY = vP.y + (vS.y - fTrkH) * 0.5f;
	cColor colTrack = bOn ? colGlow : cColor(0.16f, 0.19f, 0.25f, 1.0f);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fTrkX, fTrkY, fZ + 0.03f), cVector2f(fTrkW, fTrkH), colTrack);

	// Sliding circular thumb
	float fThumbD = 10.0f;
	float fThumbX = bOn ? (fTrkX + fTrkW - fThumbD - 1.5f) : (fTrkX + 1.5f);
	float fThumbY = fTrkY + (fTrkH - fThumbD) * 0.5f;
	cGuiGfxElement* pDot = mpCircleGfx ? mpCircleGfx : mpWhiteGfx;
	mpSet->DrawGfx(pDot, cVector3f(fThumbX, fThumbY, fZ + 0.05f), cVector2f(fThumbD, fThumbD),
		bOn ? cColor(1, 1, 1, 1) : cColor(0.62f, 0.68f, 0.78f, 1.0f));

	// Label text
	iFontData* pFont = (mpSet->GetSkin() && mpSet->GetSkin()->GetFont(eGuiSkinFont_Default))
					 ? mpSet->GetSkin()->GetFont(eGuiSkinFont_Default)->mpFont : NULL;
	if(pFont)
	{
		tWString sTxt = bIsMute ? _W("Mute") : _W("Solo");
		cColor colTxt = bOn ? pal.mTextTitle : (bHover ? pal.mTextPrimary : pal.mTextMuted);
		mpSet->DrawFont(sTxt, pFont, cVector3f(fTrkX + fTrkW + 6.0f, vP.y + (vS.y - 11.5f) * 0.5f, fZ + 0.06f),
			cVector2f(11.5f, 11.5f), colTxt, eFontAlign_Left);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cParticleEditorWindowEmitters, PillToggle_OnDraw);

//-------------------------------------------------------------

bool cParticleEditorWindowEmitters::PillToggle_OnMouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if((aData.mlVal & eGuiMouseButton_Left) == 0) return false;
	cParticleEditorWorld* pWorld = (cParticleEditorWorld*)mpEditor->GetEditorWorld();
	int lEnumItem = mpEnumEmitters ? mpEnumEmitters->GetValue() : -1;
	if(pWorld == NULL || lEnumItem < 0 || lEnumItem >= (int)mvEmitters.size()) return true;

	int lID = mvEmitters[lEnumItem]->GetID();
	if(apWidget == mpPillMute)
		pWorld->SetEmitterMuted(lID, !pWorld->IsEmitterMuted(lID));
	else if(apWidget == mpPillSolo)
		pWorld->SetSoloEmitter(lID);

	Update(0);
	mpEnumEmitters->SetValue(lEnumItem);
	UpdateMuteSoloButtons();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cParticleEditorWindowEmitters, PillToggle_OnMouseDown);

//-------------------------------------------------------------

void cParticleEditorWindowEmitters::OnUpdate(float afTimeStep)
{
	cParticleEditorWorld* pWorld = (cParticleEditorWorld*)mpEditor->GetEditorWorld();
	if(pWorld->GetEmittersUpdated()==false) return;

	pWorld->SetEmittersUpdated(false);

	int lSelectedItem = mpEnumEmitters->GetValue();

	mvEmitters.clear();
	mpEnumEmitters->ClearValues();
	tEntityWrapperMap& mapEmitters = mpEditor->GetEditorWorld()->GetEntities();

	tEntityWrapperMapIt itEmitters = mapEmitters.begin();
	for(;itEmitters!=mapEmitters.end();++itEmitters)
	{
		iEntityWrapper* pEmitter = itEmitters->second;
		tWString sDisplay = cString::To16Char(pEmitter->GetName());
		if(pWorld->GetSoloEmitterID() == pEmitter->GetID())
			sDisplay += _W("  [SOLO]");
		else if(pWorld->IsEmitterMuted(pEmitter->GetID()))
			sDisplay += _W("  [MUTED]");

		mpEnumEmitters->AddValue(sDisplay);
		mvEmitters.push_back((cEntityWrapperParticleEmitter*)pEmitter);
	}

	if(lSelectedItem < 0 && !mvEmitters.empty()) lSelectedItem = 0;
	if(lSelectedItem >= (int)mvEmitters.size()) lSelectedItem = (int)mvEmitters.size() - 1;
	mpEnumEmitters->SetValue(lSelectedItem);
	UpdateMuteSoloButtons();
}

//-------------------------------------------------------------

bool cParticleEditorWindowEmitters::WindowSpecificInputCallback(iEditorInput* apInput)
{
	if(apInput==mpEnumEmitters)
	{
		int lIdx = mpEnumEmitters->GetValue();
		cEntityWrapperParticleEmitter* pEmitter = NULL;
		if(lIdx>=0 && lIdx<(int)mvEmitters.size()) pEmitter = mvEmitters[lIdx];
		mpWEmitterParams->SetCurrentEmitter(pEmitter);
		UpdateMuteSoloButtons();
		mpEditor->SetLayoutNeedsUpdate(true);
	}
	return true;
}

//-------------------------------------------------------------

bool cParticleEditorWindowEmitters::Button_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	cParticleEditorWorld* pWorld = (cParticleEditorWorld*)mpEditor->GetEditorWorld();
	int lEnumItem = mpEnumEmitters->GetValue();

	if(apWidget==mpBNewEmitter)
	{
		lEnumItem = mpEnumEmitters->GetNumValues();
		pWorld->AddEmitter();
	}
	else if(apWidget==mpBCopyEmitter)
	{
		if(lEnumItem>=0 && lEnumItem<(int)mvEmitters.size())
		{
			iEntityWrapperData* pCopyData = mvEmitters[lEnumItem]->CreateCopyData();
			pWorld->AddEmitter(pCopyData);
			lEnumItem = mpEnumEmitters->GetNumValues();
		}
	}
	else if(apWidget==mpBDeleteEmitter)
	{
		if(mpEnumEmitters->GetNumValues()==1)
			mpEditor->ShowMessageBox(_W("Warning!"), _W("Particle System must have at least one emitter"), _W("OK"),_W(""), NULL, NULL);
		else
		{
			if(lEnumItem>=0 && lEnumItem<(int)mvEmitters.size())
			{
				iEntityWrapper* pEmitter = mvEmitters[lEnumItem];
				pWorld->RemoveEmitter(pEmitter);
				if(lEnumItem!=0)
					--lEnumItem;
			}
		}
	}

	Update(0);
	mpEnumEmitters->SetValue(lEnumItem);
	UpdateMuteSoloButtons();

	return true;
}
kGuiCallbackDeclaredFuncEnd(cParticleEditorWindowEmitters,Button_OnPressed);
