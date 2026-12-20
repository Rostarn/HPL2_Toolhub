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
	mpBMuteEmitter = NULL;
	mpBSoloEmitter = NULL;
	mpLblPresets = NULL;
	mpCmbPresets = NULL;
	mpBLoadPreset = NULL;
}

//-------------------------------------------------------------

cParticleEditorWindowEmitters::~cParticleEditorWindowEmitters()
{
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

//////////////////////////////////////////////////////////////
// PROTECTED METHODS
//////////////////////////////////////////////////////////////

//-------------------------------------------------------------

void cParticleEditorWindowEmitters::OnInitLayout()
{
	SetSize(cVector2f(512, 96));
	SetPosition(cVector3f(0, mpEditor->GetTopOffset() + 29.0f, 0.1f));

	cEngine* pEng = mpEditor ? mpEditor->GetEngine() : NULL;
	auto SetIcon = [pEng](cWidgetButton* apBtn, const char* asName)
	{
		if(apBtn == NULL || pEng == NULL) return;
		if(cGuiGfxElement* pGfx = cToolhubTheme::LoadHiDpiIcon(pEng, asName, cVector2f(13.0f, 13.0f)))
			apBtn->SetImage(pGfx, false);
	};

	// Left side: Emitter selector + Add/Copy/Del/Mute/Solo
	cVector3f vPos = cVector3f(10, 6, 0.1f);
	mpEnumEmitters = CreateInputEnum(vPos, _W("Emitters"), "InpEmitters", tWStringList(), NULL, 260);

	float fBtnY = 62.0f;
	mpBNewEmitter = mpSet->CreateWidgetButton(cVector3f(10, fBtnY, 0.1f), cVector2f(54, 25), _W("Add"), mpBGFrame);
	SetIcon(mpBNewEmitter, "ui_insert");
	mpBNewEmitter->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	mpBCopyEmitter = mpSet->CreateWidgetButton(cVector3f(67, fBtnY, 0.1f), cVector2f(58, 25), _W("Copy"), mpBGFrame);
	SetIcon(mpBCopyEmitter, "ui_copy");
	mpBCopyEmitter->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	mpBDeleteEmitter = mpSet->CreateWidgetButton(cVector3f(128, fBtnY, 0.1f), cVector2f(50, 25), _W("Del"), mpBGFrame);
	SetIcon(mpBDeleteEmitter, "ui_trash");
	mpBDeleteEmitter->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	mpBMuteEmitter = mpSet->CreateWidgetButton(cVector3f(182, fBtnY, 0.1f), cVector2f(44, 25), _W("Mute"), mpBGFrame, true);
	mpBMuteEmitter->SetToolTip(_W("Hide this emitter in preview (still saved to .ps file)"));
	mpBMuteEmitter->SetToolTipEnabled(true);
	mpBMuteEmitter->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	mpBSoloEmitter = mpSet->CreateWidgetButton(cVector3f(229, fBtnY, 0.1f), cVector2f(42, 25), _W("Solo"), mpBGFrame, true);
	mpBSoloEmitter->SetToolTip(_W("Isolate ONLY this emitter in preview"));
	mpBSoloEmitter->SetToolTipEnabled(true);
	mpBSoloEmitter->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	// Right side: Built-in Amnesia VFX Presets
	mpLblPresets = mpSet->CreateWidgetLabel(cVector3f(284, 8, 0.1f), cVector2f(218, 16), _W("Quick VFX Presets"), mpBGFrame);
	mpLblPresets->SetDefaultFontSize(cVector2f(11.5f, 11.5f));

	mpCmbPresets = mpSet->CreateWidgetComboBox(cVector3f(284, 27, 0.1f), cVector2f(218, 22), _W(""), mpBGFrame);
	for(int i = 0; i < cParticleEditorWorld::GetPresetCount(); ++i)
		mpCmbPresets->AddItem(cParticleEditorWorld::GetPresetName(i));
	if(cParticleEditorWorld::GetPresetCount() > 0)
		mpCmbPresets->SetSelectedItem(0, false, false);

	mpBLoadPreset = mpSet->CreateWidgetButton(cVector3f(284, fBtnY, 0.1f), cVector2f(218, 25), _W("Load Selected Preset"), mpBGFrame);
	SetIcon(mpBLoadPreset, "ui_wand");
	mpBLoadPreset->SetToolTip(_W("Replace current system with this ready-to-tweak Amnesia VFX preset"));
	mpBLoadPreset->SetToolTipEnabled(true);
	mpBLoadPreset->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	mpWEmitterParams = hplNew(cParticleEditorWindowEmitterParams,(mpEditor));
	mpWEmitterParams->Init();
	mpWEmitterParams->SetActive(true);
	mpEditor->AddWindow(mpWEmitterParams);
}

//-------------------------------------------------------------

void cParticleEditorWindowEmitters::UpdateMuteSoloButtons()
{
	cParticleEditorWorld* pWorld = (cParticleEditorWorld*)mpEditor->GetEditorWorld();
	int lIdx = mpEnumEmitters ? mpEnumEmitters->GetValue() : -1;
	bool bValid = (pWorld != NULL && lIdx >= 0 && lIdx < (int)mvEmitters.size());

	if(mpBMuteEmitter)
	{
		mpBMuteEmitter->SetEnabled(bValid);
		mpBMuteEmitter->SetPressed(bValid && pWorld->IsEmitterMuted(mvEmitters[lIdx]->GetID()), false);
	}
	if(mpBSoloEmitter)
	{
		mpBSoloEmitter->SetEnabled(bValid);
		mpBSoloEmitter->SetPressed(bValid && pWorld->GetSoloEmitterID() == mvEmitters[lIdx]->GetID(), false);
	}
}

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
	else if(apWidget==mpBMuteEmitter)
	{
		if(lEnumItem>=0 && lEnumItem<(int)mvEmitters.size())
		{
			int lID = mvEmitters[lEnumItem]->GetID();
			pWorld->SetEmitterMuted(lID, !pWorld->IsEmitterMuted(lID));
		}
	}
	else if(apWidget==mpBSoloEmitter)
	{
		if(lEnumItem>=0 && lEnumItem<(int)mvEmitters.size())
		{
			int lID = mvEmitters[lEnumItem]->GetID();
			pWorld->SetSoloEmitter(lID);
		}
	}
	else if(apWidget==mpBLoadPreset)
	{
		int lPreset = mpCmbPresets ? mpCmbPresets->GetSelectedItem() : 0;
		pWorld->LoadPreset(lPreset);
		lEnumItem = 0;
		((cParticleEditor*)mpEditor)->SyncViewportToolbar();
	}

	Update(0);
	mpEnumEmitters->SetValue(lEnumItem);
	UpdateMuteSoloButtons();

	return true;
}
kGuiCallbackDeclaredFuncEnd(cParticleEditorWindowEmitters,Button_OnPressed);
