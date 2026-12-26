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

#include "EditorWindowEntityEditBoxSound.h"
#include "EntityWrapperSound.h"

#include "EditorEditModeSelect.h"
#include "EditorHelper.h"
#include "EditorWorld.h"
#include "EditorAction.h"

#include <cstdio>

//----------------------------------------------------------------------------

tWString cEditorWindowEntityEditBoxSound::msLastPath = _W("");

namespace
{
	static bool IsValidAbsSoundFolder(const tWString& asDir)
	{
		if(asDir.empty() || asDir.find(_W("..")) != tWString::npos) return false;
#ifdef WIN32
		if(asDir.size() < 2 || asDir[1] != _W(':')) return false;
#else
		if(asDir[0] != _W('/')) return false;
#endif
		return cPlatform::FolderExists(asDir);
	}
}

//----------------------------------------------------------------------------
// CONSTRUCTORS
//----------------------------------------------------------------------------

cEditorWindowEntityEditBoxSound::cEditorWindowEntityEditBoxSound(cEditorEditModeSelect* apEditMode, cEntityWrapperSound* apSound)
	: cEditorWindowEntityEditBox(apEditMode, apSound)
{
	mpEntity = apSound;
	mpTabGeneral = NULL;
	mpTabSound = NULL;
	mpCheckBoxUseDefault = NULL;
	mpInpUseDefault = NULL;
	mpLblOverrideHint = NULL;
	mpInpDistance = NULL;
	mpDistSliderFrame = NULL;
	mpLblDistHelp = NULL;
	mpLblVolumeReadout = NULL;
	mpVolFaderFrame = NULL;
	mpInpVolume = NULL;
	mpInpSoundEntity = NULL;
	mpBtnPlayStop = NULL;
	mpBtnDesignSnt = NULL;
	mpBtnCopyDefaults = NULL;
	mpLblSoundMeta = NULL;
	mpWhiteGfx = NULL;
	mbDraggingVol = false;
	mfDragVolume = 1.0f;
	mlDraggingDistHandle = 0;
	mfDragMinDist = 1.0f;
	mfDragMaxDist = 5.0f;
	mfDragStartMinDist = 1.0f;
	mfDragStartMaxDist = 5.0f;
	mfDragRangeMax = 30.0f;
	mpPreviewSound = NULL;

	if(!IsValidAbsSoundFolder(msLastPath))
		msLastPath = cString::AddSlashAtEndW(mpEditor->GetMainLookUpDir(eDir_Sounds));
}

//----------------------------------------------------------------------------

cEditorWindowEntityEditBoxSound::~cEditorWindowEntityEditBoxSound()
{
	if(mlDraggingDistHandle != 0 && mpEntity)
	{
		mpEntity->SetMinDistance(mfDragStartMinDist);
		mpEntity->SetMaxDistance(mfDragStartMaxDist);
		mlDraggingDistHandle = 0;
	}
	mbDraggingVol = false;
	StopPreview();
	if(mpSet && mpSet->GetGui() && mpWhiteGfx)
	{
		mpSet->GetGui()->DestroyGfx(mpWhiteGfx);
		mpWhiteGfx = NULL;
	}
	if(mpInpSoundEntity)
	{
		tWString sParent = cString::GetFilePathW(mpInpSoundEntity->GetFullPath());
		if(IsValidAbsSoundFolder(sParent))
			msLastPath = cString::AddSlashAtEndW(sParent);
	}
}

//----------------------------------------------------------------------------
// PUBLIC METHODS
//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxSound::Create()
{
	mpWhiteGfx = mpSet->GetGui()->CreateGfxFilledRect(cColor(1, 1, 1, 1), eGuiMaterial_Alpha);

	mpTabGeneral = mpTabs->AddTab(_W("General"));
	mpTabSound = mpTabs->AddTab(_W("Sound"));

	////////////////////////////////////////
	// Properties in Tab 'General'
	AddPropertyName(mpTabGeneral);
	AddPropertyActive(mpTabGeneral);
	AddPropertyPosition(mpTabGeneral);

	cVector3f vPos = cVector3f(10, 10, 0.1f);
	mpInpName->SetPosition(vPos);
	vPos.y += mpInpName->GetSize().y + 5;
	mpInpActive->SetPosition(vPos);
	vPos.y += mpInpActive->GetSize().y + 5;
	mpInpPosition->SetPosition(vPos);
	vPos.y += mpInpPosition->GetSize().y + 5;

	////////////////////////////////////////
	// Properties in Tab 'Sound'
	AddPropertySetSound(mpTabSound);
}

//----------------------------------------------------------------------------
// PROTECTED METHODS
//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxSound::StopPreview()
{
	if(mpPreviewSound)
	{
		mpPreviewSound->Stop(false);
		if(mpEditor && mpEditor->GetEditorWorld() && mpEditor->GetEditorWorld()->GetWorld())
			mpEditor->GetEditorWorld()->GetWorld()->DestroySoundEntity(mpPreviewSound);
		mpPreviewSound = NULL;
	}
	if(mpBtnPlayStop)
		mpBtnPlayStop->SetText(_W("Play Sound"));
}

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxSound::ApplyLivePreviewVolume()
{
	if(mpPreviewSound == NULL || mpEntity == NULL) return;

	float fEffVol = 1.0f;
	if(mbDraggingVol)
	{
		fEffVol = mfDragVolume;
	}
	else if(mpEntity->GetUseDefault())
	{
		fEffVol = mpEntity->GetSoundEntityData() ? mpEntity->GetSoundEntityData()->GetVolume() : 1.0f;
	}
	else
	{
		fEffVol = mpEntity->GetVolume();
	}
	fEffVol = cMath::Clamp(fEffVol, 0.0f, 2.0f);

	for(int i = 0; i < 3; ++i)
	{
		if(cSoundEntry* pEntry = mpPreviewSound->GetSoundEntry((eSoundEntityType)i, true))
			pEntry->SetVolumeMul(fEffVol);
	}
}

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxSound::UpdateSoundMetaAndStates()
{
	if(mpEntity == NULL) return;
	cSoundEntityData* pData = mpEntity->GetSoundEntityData();
	bool bUseDef = mpEntity->GetUseDefault();

	if(mpLblSoundMeta)
	{
		if(pData)
		{
			char szBuf[192];
			snprintf(szBuf, sizeof(szBuf), "Loop: %s | %s\n.snt Def: %.1f-%.1fm @ %d%%",
				pData->GetLoop() ? "Yes" : "No",
				pData->GetUse3D() ? "3D" : "2D",
				pData->GetMinDistance(),
				pData->GetMaxDistance(),
				(int)(pData->GetVolume() * 100.0f + 0.5f));
			mpLblSoundMeta->SetText(cString::To16Char(szBuf));
		}
		else
		{
			mpLblSoundMeta->SetText(_W("Pick a .snt sound file above"));
		}
	}

	if(mpBtnPlayStop) mpBtnPlayStop->SetEnabled(pData != NULL);
	if(mpBtnCopyDefaults) mpBtnCopyDefaults->SetEnabled(pData != NULL);

	if(mpLblOverrideHint)
	{
		mpLblOverrideHint->SetText(bUseDef
			? _W("Using .snt built-in Radius & Vol")
			: _W("Custom override active below:"));
	}

	// Visually enable/disable custom controls so it's 100% clear whether overrides are active!
	if(mpInpDistance && mpInpDistance->GetHandle())
		mpInpDistance->GetHandle()->SetEnabled(!bUseDef);
	if(mpInpVolume && mpInpVolume->GetHandle())
		mpInpVolume->GetHandle()->SetEnabled(!bUseDef);

	// Update live volume readout
	if(mpLblVolumeReadout)
	{
		float fShowVol = mbDraggingVol
						 ? mfDragVolume
						 : (bUseDef
							? (pData ? pData->GetVolume() : mpEntity->GetVolume())
							: mpEntity->GetVolume());
		char szV[64];
		snprintf(szV, sizeof(szV), "%sVolume: %d%% (%.2f)",
			(bUseDef && !mbDraggingVol) ? ".snt " : "Custom ",
			(int)(fShowVol * 100.0f + 0.5f), fShowVol);
		mpLblVolumeReadout->SetText(cString::To16Char(szV));
	}
}

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxSound::AddPropertySetSound(cWidgetTab* apParentTab)
{
	cVector3f vPos = cVector3f(10, 12, 0.1f);

	tWString sInitDir = IsValidAbsSoundFolder(msLastPath)
						? msLastPath
						: cString::AddSlashAtEndW(mpEditor->GetMainLookUpDir(eDir_Sounds));

	mpInpSoundEntity = CreateInputFile(vPos, _W("Sound Entity (.snt)"), "", apParentTab, 124.0f);
	mpInpSoundEntity->SetBrowserType(eEditorResourceType_Sound);
	mpInpSoundEntity->SetInitialPath(sInitDir);

	vPos.y += mpInpSoundEntity->GetSize().y + 6.0f;

	mpBtnPlayStop = mpSet->CreateWidgetButton(vPos, cVector2f(84.0f, 24.0f), _W("Play Sound"), apParentTab);
	mpBtnPlayStop->SetToolTip(_W("Audition this sound at its active Volume (drag the fader live while playing!)"));
	mpBtnPlayStop->SetToolTipEnabled(true);
	mpBtnPlayStop->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnPlayStop_Pressed));

	mpBtnDesignSnt = mpSet->CreateWidgetButton(vPos + cVector3f(88.0f, 0, 0), cVector2f(78.0f, 24.0f), _W("Edit .snt"), apParentTab);
	mpBtnDesignSnt->SetToolTip(_W("Open this .snt file in the Visual .snt Sound Designer"));
	mpBtnDesignSnt->SetToolTipEnabled(true);
	mpBtnDesignSnt->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnDesignSnt_Pressed));
	vPos.y += 28.0f;

	mpLblSoundMeta = mpSet->CreateWidgetLabel(vPos, cVector2f(168.0f, 28.0f), _W(""), apParentTab);
	mpLblSoundMeta->SetWordWrap(true);
	mpLblSoundMeta->SetDefaultFontSize(cVector2f(10.5f, 10.5f));
	vPos.y += 32.0f;

	mpInpUseDefault = CreateInputBool(vPos, _W("Use .snt File Defaults"), "", apParentTab);
	if(mpInpUseDefault->GetHandle())
	{
		mpInpUseDefault->GetHandle()->SetToolTip(_W("Checked: uses Distance & Volume from the .snt file. Unchecked: lets you customize them below."));
		mpInpUseDefault->GetHandle()->SetToolTipEnabled(true);
	}
	vPos.y += mpInpUseDefault->GetSize().y + 2.0f;

	mpLblOverrideHint = mpSet->CreateWidgetLabel(vPos, cVector2f(168.0f, 15.0f), _W(""), apParentTab);
	mpLblOverrideHint->SetDefaultFontSize(cVector2f(10.0f, 10.0f));
	vPos.y += 18.0f;

	// ---- Interactive DAW Volume Fader ----
	mpLblVolumeReadout = mpSet->CreateWidgetLabel(vPos, cVector2f(168.0f, 15.0f), _W("Volume: 100% (1.00)"), apParentTab);
	mpLblVolumeReadout->SetDefaultFontSize(cVector2f(11.0f, 11.0f));
	vPos.y += 17.0f;

	mpVolFaderFrame = mpSet->CreateWidgetFrame(cVector3f(vPos.x, vPos.y, 0.2f), cVector2f(166.0f, 22.0f), false, apParentTab);
	mpVolFaderFrame->SetDrawBackground(false);
	mpVolFaderFrame->SetToolTip(_W("Drag to adjust Volume live (0% - 100%). White tick = .snt file default."));
	mpVolFaderFrame->SetToolTipEnabled(true);
	mpVolFaderFrame->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(VolFader_OnDraw));
	mpVolFaderFrame->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(VolFader_MouseDown));
	mpVolFaderFrame->AddCallback(eGuiMessage_MouseMove, this, kGuiCallback(VolFader_MouseMove));
	mpVolFaderFrame->AddCallback(eGuiMessage_MouseUp, this, kGuiCallback(VolFader_MouseUp));
	vPos.y += 24.0f;

	mpInpVolume = CreateInputNumber(vPos, _W("Exact Volume (0-1)"), "", apParentTab, 54, 0.05f);
	mpInpVolume->SetLowerBound(true, 0.0f);
	mpInpVolume->SetUpperBound(true, 2.0f);
	vPos.y += mpInpVolume->GetSize().y + 8.0f;

	// ---- Falloff Distance (Min = Full Volume Cyan, Max = Silent Amber) ----
	tWStringList vMinMax;
	vMinMax.push_back(_W("Full (Min)"));
	vMinMax.push_back(_W("Fade (Max)"));
	mpInpDistance = CreateInputVec2(vPos, _W("3D Falloff Radius (m)"), "", apParentTab, 54, vMinMax, eEditorInputLayoutStyle_RowLabelOnTop, 0.5f);
	vPos.y += mpInpDistance->GetSize().y + 4.0f;

	mpDistSliderFrame = mpSet->CreateWidgetFrame(cVector3f(vPos.x, vPos.y, 0.2f), cVector2f(166.0f, 22.0f), false, apParentTab);
	mpDistSliderFrame->SetDrawBackground(false);
	mpDistSliderFrame->SetToolTip(_W("Drag Cyan handle (Min full volume) or Amber handle (Max fade-out, 0-30m)"));
	mpDistSliderFrame->SetToolTipEnabled(true);
	mpDistSliderFrame->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(DistSlider_OnDraw));
	mpDistSliderFrame->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(DistSlider_MouseDown));
	mpDistSliderFrame->AddCallback(eGuiMessage_MouseMove, this, kGuiCallback(DistSlider_MouseMove));
	mpDistSliderFrame->AddCallback(eGuiMessage_MouseUp, this, kGuiCallback(DistSlider_MouseUp));
	vPos.y += 24.0f;

	mpLblDistHelp = mpSet->CreateWidgetLabel(vPos, cVector2f(168.0f, 22.0f), _W("Cyan = 100% vol | Amber = silent"), apParentTab);
	mpLblDistHelp->SetWordWrap(true);
	mpLblDistHelp->SetDefaultFontSize(cVector2f(10.0f, 10.0f));
	vPos.y += 24.0f;

	mpBtnCopyDefaults = mpSet->CreateWidgetButton(vPos, cVector2f(166.0f, 22.0f), _W("Reset to .snt Defaults"), apParentTab);
	mpBtnCopyDefaults->SetToolTip(_W("Copy Min/Max Radius & Volume from the .snt file so you can tweak from its baseline"));
	mpBtnCopyDefaults->SetToolTipEnabled(true);
	mpBtnCopyDefaults->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnCopyDefaults_Pressed));
}

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxSound::OnUpdate(float afTimeStep)
{
	cEditorWindowEntityEditBox::OnUpdate(afTimeStep);

	if(mpPreviewSound && mpPreviewSound->IsStopped())
		StopPreview();

	mpInpSoundEntity->SetValue(cString::To16Char(mpEntity->GetSoundEntityFile()), false);
	mpInpUseDefault->SetValue(mpEntity->GetUseDefault(), false);
	if(mlDraggingDistHandle == 0)
		mpInpDistance->SetValue(cVector2f(mpEntity->GetMinDistance(), mpEntity->GetMaxDistance()), false);
	if(!mbDraggingVol)
		mpInpVolume->SetValue(mpEntity->GetVolume(), false);

	UpdateSoundMetaAndStates();
}

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxSound::BtnPlayStop_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpPreviewSound && !mpPreviewSound->IsStopped())
	{
		StopPreview();
		return true;
	}

	StopPreview();
	if(mpEntity == NULL || mpEditor == NULL || mpEditor->GetEditorWorld() == NULL)
		return true;

	tString sFile = mpEntity->GetSoundEntityFile();
	if(sFile.empty()) return true;

	cWorld* pWorld = mpEditor->GetEditorWorld()->GetWorld();
	if(pWorld == NULL) return true;

	mpPreviewSound = pWorld->CreateSoundEntity("", cString::GetFileName(sFile), false);
	if(mpPreviewSound == NULL)
		mpPreviewSound = pWorld->CreateSoundEntity("", sFile, false);
	if(mpPreviewSound)
	{
		mpPreviewSound->SetForcePlayAsGUISound(true);
		// Play at unit normal volume and control actual loudness live via SetVolumeMul()!
		mpPreviewSound->SetVolume(1.0f);
		mpPreviewSound->Play(false);
		ApplyLivePreviewVolume();
		if(mpBtnPlayStop)
			mpBtnPlayStop->SetText(_W("Stop Sound"));
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxSound, BtnPlayStop_Pressed);

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxSound::BtnCopyDefaults_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpEntity == NULL || mpEditor == NULL) return true;
	cSoundEntityData* pData = mpEntity->GetSoundEntityData();
	if(pData == NULL) return true;

	cEditorActionCompoundAction* pCompound = hplNew(cEditorActionCompoundAction, ("Reset Sound to .snt Defaults"));
	pCompound->AddAction(mpEntity->CreateSetPropertyActionBool(eSoundBool_UseDefault, false));
	pCompound->AddAction(mpEntity->CreateSetPropertyActionFloat(eSoundFloat_MinDist, pData->GetMinDistance()));
	pCompound->AddAction(mpEntity->CreateSetPropertyActionFloat(eSoundFloat_MaxDist, pData->GetMaxDistance()));
	pCompound->AddAction(mpEntity->CreateSetPropertyActionFloat(eSoundFloat_Volume, pData->GetVolume()));
	mpEditor->AddAction(pCompound);
	ApplyLivePreviewVolume();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxSound, BtnCopyDefaults_Pressed);

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxSound::UpdateFaderFromMouse(float afGlobalX, bool abCommitAction)
{
	if(mpVolFaderFrame == NULL || mpEntity == NULL) return;
	cVector3f vP = mpVolFaderFrame->GetGlobalPosition();
	cVector2f vS = mpVolFaderFrame->GetSize();
	float fPad = 5.0f;
	float fTrackW = cMath::Max(1.0f, vS.x - fPad * 2.0f);
	float fNorm = cMath::Clamp((afGlobalX - (vP.x + fPad)) / fTrackW, 0.0f, 1.0f);
	// Snap cleanly to 1% increments (0.01)
	mfDragVolume = floorf(fNorm * 100.0f + 0.5f) * 0.01f;

	if(mpInpVolume)
		mpInpVolume->SetValue(mfDragVolume, false);

	ApplyLivePreviewVolume();
	UpdateSoundMetaAndStates();

	if(abCommitAction && mpEditor)
	{
		if(mpEntity->GetUseDefault())
		{
			cEditorActionCompoundAction* pComp = hplNew(cEditorActionCompoundAction, ("Set Custom Sound Volume"));
			pComp->AddAction(mpEntity->CreateSetPropertyActionBool(eSoundBool_UseDefault, false));
			if(cSoundEntityData* pData = mpEntity->GetSoundEntityData())
			{
				if(cMath::Abs(mpEntity->GetMinDistance() - 1.0f) < 0.001f &&
				   cMath::Abs(mpEntity->GetMaxDistance() - 5.0f) < 0.001f)
				{
					pComp->AddAction(mpEntity->CreateSetPropertyActionFloat(eSoundFloat_MinDist, pData->GetMinDistance()));
					pComp->AddAction(mpEntity->CreateSetPropertyActionFloat(eSoundFloat_MaxDist, pData->GetMaxDistance()));
				}
			}
			pComp->AddAction(mpEntity->CreateSetPropertyActionFloat(eSoundFloat_Volume, mfDragVolume));
			mpEditor->AddAction(pComp);
		}
		else
		{
			mpEditor->AddAction(mpEntity->CreateSetPropertyActionFloat(eSoundFloat_Volume, mfDragVolume));
		}
	}
}

bool cEditorWindowEntityEditBoxSound::VolFader_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpVolFaderFrame == NULL || mpWhiteGfx == NULL || mpEntity == NULL) return true;
	cVector3f vP = mpVolFaderFrame->GetGlobalPosition();
	cVector2f vS = mpVolFaderFrame->GetSize();
	float fZ = vP.z + 0.2f;

	bool bUseDef = mpEntity->GetUseDefault();
	bool bShowDefaultStyle = bUseDef && !mbDraggingVol;
	cSoundEntityData* pData = mpEntity->GetSoundEntityData();
	float fDefVol = pData ? cMath::Clamp(pData->GetVolume(), 0.0f, 1.0f) : -1.0f;
	float fVol = mbDraggingVol
				 ? mfDragVolume
				 : (bUseDef
					? (pData ? pData->GetVolume() : mpEntity->GetVolume())
					: mpEntity->GetVolume());
	float fClamped = cMath::Clamp(fVol, 0.0f, 1.0f);

	float fPad = 5.0f;
	float fTrackX = vP.x + fPad;
	float fTrackW = vS.x - fPad * 2.0f;
	float fTrackH = 7.0f;
	float fTrackY = vP.y + (vS.y - fTrackH) * 0.5f;

	// Track border & groove
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fTrackX - 1.0f, fTrackY - 1.0f, fZ),
		cVector2f(fTrackW + 2.0f, fTrackH + 2.0f), cColor(0.28f, 0.32f, 0.40f, bShowDefaultStyle ? 0.45f : 0.90f));
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fTrackX, fTrackY, fZ + 0.04f),
		cVector2f(fTrackW, fTrackH), cColor(0.09f, 0.11f, 0.15f, 1.0f));

	// Subtle quarter tick marks (25%, 50%, 75%)
	for(int t = 1; t <= 3; ++t)
	{
		float fTX = fTrackX + fTrackW * (0.25f * (float)t);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fTX, fTrackY - 2.0f, fZ + 0.06f),
			cVector2f(1.0f, fTrackH + 4.0f), cColor(0.45f, 0.50f, 0.60f, 0.35f));
	}

	// Color-coded volume fill bar
	float fFillW = fTrackW * fClamped;
	cColor colFill = bShowDefaultStyle ? cColor(0.32f, 0.52f, 0.82f, 0.65f)
				   : ((fClamped < 0.68f) ? cColor(0.16f, 0.78f, 0.52f, 1.0f)
				   : ((fClamped < 0.88f) ? cColor(0.96f, 0.68f, 0.16f, 1.0f)
										 : cColor(0.92f, 0.30f, 0.34f, 1.0f)));
	if(fFillW > 0.5f)
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fTrackX, fTrackY, fZ + 0.10f), cVector2f(fFillW, fTrackH), colFill);

	// Crisp white notch showing the .snt file's built-in default volume!
	if(fDefVol >= 0.0f)
	{
		float fDefX = fTrackX + fTrackW * fDefVol;
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fDefX - 1.0f, fTrackY - 3.0f, fZ + 0.14f),
			cVector2f(2.0f, fTrackH + 6.0f), cColor(1.0f, 1.0f, 1.0f, 0.85f));
	}

	// Draggable mixer handle
	float fThumbX = fTrackX + fFillW - 4.0f;
	float fThumbY = vP.y + 2.0f;
	float fThumbH = vS.y - 4.0f;
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fThumbX - 1.0f, fThumbY - 1.0f, fZ + 0.18f),
		cVector2f(10.0f, fThumbH + 2.0f), cColor(0.05f, 0.07f, 0.10f, 0.95f));
	cColor colThumb = bShowDefaultStyle ? cColor(0.55f, 0.60f, 0.70f, 0.85f)
					: (mbDraggingVol ? cColor(1.0f, 1.0f, 1.0f, 1.0f) : cColor(0.88f, 0.92f, 0.98f, 1.0f));
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fThumbX, fThumbY, fZ + 0.22f),
		cVector2f(8.0f, fThumbH), colThumb);

	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxSound, VolFader_OnDraw);

bool cEditorWindowEntityEditBoxSound::VolFader_MouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if((aData.mlVal & eGuiMouseButton_Left) == 0 || mpEntity == NULL) return false;
	mbDraggingVol = true;
	UpdateFaderFromMouse(aData.mvPos.x, false);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxSound, VolFader_MouseDown);

bool cEditorWindowEntityEditBoxSound::VolFader_MouseMove(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbDraggingVol)
	{
		if((aData.mlVal & eGuiMouseButton_Left) == 0)
		{
			mbDraggingVol = false;
			UpdateFaderFromMouse(aData.mvPos.x, true);
			return true;
		}
		UpdateFaderFromMouse(aData.mvPos.x, false);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxSound, VolFader_MouseMove);

bool cEditorWindowEntityEditBoxSound::VolFader_MouseUp(iWidget* apWidget, const cGuiMessageData& aData)
{
	if((aData.mlVal & eGuiMouseButton_Left) == 0) return false;
	if(mbDraggingVol)
	{
		mbDraggingVol = false;
		UpdateFaderFromMouse(aData.mvPos.x, true);
		return true;
	}
	return false;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxSound, VolFader_MouseUp);

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxSound::UpdateDistSliderFromMouse(float afGlobalX, bool abCommitAction)
{
	if(mpDistSliderFrame == NULL || mpEntity == NULL || mlDraggingDistHandle == 0) return;
	cVector3f vP = mpDistSliderFrame->GetGlobalPosition();
	cVector2f vS = mpDistSliderFrame->GetSize();
	float fPad = 6.0f;
	float fTrackW = cMath::Max(1.0f, vS.x - fPad * 2.0f);
	float fRangeMax = cMath::Max(30.0f, mfDragRangeMax);
	float fNorm = cMath::Clamp((afGlobalX - (vP.x + fPad)) / fTrackW, 0.0f, 1.0f);
	float fVal = floorf(fNorm * fRangeMax * 4.0f + 0.5f) * 0.25f;

	if(mlDraggingDistHandle == 1)
	{
		mfDragMinDist = fVal;
		if(mfDragMaxDist < mfDragMinDist) mfDragMaxDist = mfDragMinDist;
	}
	else if(mlDraggingDistHandle == 2)
	{
		mfDragMaxDist = fVal;
		if(mfDragMinDist > mfDragMaxDist) mfDragMinDist = mfDragMaxDist;
	}

	mpEntity->SetMinDistance(mfDragMinDist);
	mpEntity->SetMaxDistance(mfDragMaxDist);
	if(mpInpDistance)
		mpInpDistance->SetValue(cVector2f(mfDragMinDist, mfDragMaxDist), false);

	if(abCommitAction && mpEditor)
	{
		// Restore original pre-drag distances so Undo records the true prior state!
		mpEntity->SetMinDistance(mfDragStartMinDist);
		mpEntity->SetMaxDistance(mfDragStartMaxDist);

		cEditorActionCompoundAction* pComp = hplNew(cEditorActionCompoundAction, ("Set Sound Falloff Range"));
		if(mpEntity->GetUseDefault())
		{
			pComp->AddAction(mpEntity->CreateSetPropertyActionBool(eSoundBool_UseDefault, false));
			if(cSoundEntityData* pData = mpEntity->GetSoundEntityData())
			{
				if(cMath::Abs(mpEntity->GetVolume() - 1.0f) < 0.001f)
					pComp->AddAction(mpEntity->CreateSetPropertyActionFloat(eSoundFloat_Volume, pData->GetVolume()));
			}
		}
		pComp->AddAction(mpEntity->CreateSetPropertyActionFloat(eSoundFloat_MinDist, mfDragMinDist));
		pComp->AddAction(mpEntity->CreateSetPropertyActionFloat(eSoundFloat_MaxDist, mfDragMaxDist));
		mpEditor->AddAction(pComp);
	}
}

bool cEditorWindowEntityEditBoxSound::DistSlider_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpDistSliderFrame == NULL || mpWhiteGfx == NULL || mpEntity == NULL) return true;
	cVector3f vP = mpDistSliderFrame->GetGlobalPosition();
	cVector2f vS = mpDistSliderFrame->GetSize();
	float fZ = vP.z + 0.2f;

	bool bUseDef = mpEntity->GetUseDefault();
	cSoundEntityData* pData = mpEntity->GetSoundEntityData();
	float fMinD = (mlDraggingDistHandle != 0) ? mfDragMinDist : (bUseDef && pData ? pData->GetMinDistance() : mpEntity->GetMinDistance());
	float fMaxD = (mlDraggingDistHandle != 0) ? mfDragMaxDist : (bUseDef && pData ? pData->GetMaxDistance() : mpEntity->GetMaxDistance());
	float fRangeMax = (mlDraggingDistHandle != 0) ? cMath::Max(30.0f, mfDragRangeMax) : cMath::Max(30.0f, fMaxD);

	float fPad = 6.0f;
	float fTrackX = vP.x + fPad;
	float fTrackW = cMath::Max(10.0f, vS.x - fPad * 2.0f);
	float fTrackH = 7.0f;
	float fTrackY = vP.y + (vS.y - fTrackH) * 0.5f;

	bool bModern = (mpSet && mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme());
	cColor colWell = bModern ? mpSet->GetSkin()->GetThemeColors().mInputWell : cColor(0.25f, 0.25f, 0.28f, 1.0f);
	cColor colBorder = bModern ? mpSet->GetSkin()->GetThemeColors().mBorderStrong : cColor(0.45f, 0.45f, 0.5f, 1.0f);

	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fTrackX - 1.0f, fTrackY - 1.0f, fZ), cVector2f(fTrackW + 2.0f, fTrackH + 2.0f), colBorder);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fTrackX, fTrackY, fZ + 0.04f), cVector2f(fTrackW, fTrackH), colWell);

	float fMinX = fTrackX + fTrackW * cMath::Clamp(fMinD / fRangeMax, 0.0f, 1.0f);
	float fMaxX = fTrackX + fTrackW * cMath::Clamp(fMaxD / fRangeMax, 0.0f, 1.0f);

	// Cyan full-volume zone (0 -> Min)
	if(fMinX > fTrackX + 0.5f)
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fTrackX, fTrackY, fZ + 0.08f), cVector2f(fMinX - fTrackX, fTrackH), cColor(0.20f, 0.86f, 0.98f, 0.90f));
	// Amber fade-out zone (Min -> Max)
	if(fMaxX > fMinX + 0.5f)
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fMinX, fTrackY, fZ + 0.08f), cVector2f(fMaxX - fMinX, fTrackH), cColor(0.98f, 0.62f, 0.16f, 0.85f));

	// Two draggable thumbs: Cyan (Min) and Amber (Max)
	auto DrawThumb = [&](float fx, const cColor& col, bool abActive)
	{
		float fTH = vS.y - 4.0f;
		float fTY = vP.y + 2.0f;
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fx - 5.0f, fTY - 1.0f, fZ + 0.16f), cVector2f(10.0f, fTH + 2.0f), cColor(0.04f, 0.06f, 0.09f, 0.95f));
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fx - 4.0f, fTY, fZ + 0.20f), cVector2f(8.0f, fTH), abActive ? cColor(1,1,1,1) : col);
	};
	DrawThumb(fMinX, cColor(0.24f, 0.90f, 1.0f, 1.0f), mlDraggingDistHandle == 1);
	DrawThumb(fMaxX, cColor(1.00f, 0.64f, 0.18f, 1.0f), mlDraggingDistHandle == 2);

	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxSound, DistSlider_OnDraw);

bool cEditorWindowEntityEditBoxSound::DistSlider_MouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpDistSliderFrame == NULL || mpEntity == NULL) return false;
	if((aData.mlVal & eGuiMouseButton_Left) == 0) return false;

	cVector3f vP = mpDistSliderFrame->GetGlobalPosition();
	cVector2f vS = mpDistSliderFrame->GetSize();
	float fPad = 6.0f;
	float fTrackW = cMath::Max(1.0f, vS.x - fPad * 2.0f);

	bool bUseDef = mpEntity->GetUseDefault();
	cSoundEntityData* pData = mpEntity->GetSoundEntityData();
	mfDragStartMinDist = mpEntity->GetMinDistance();
	mfDragStartMaxDist = mpEntity->GetMaxDistance();
	mfDragMinDist = (bUseDef && pData) ? pData->GetMinDistance() : mfDragStartMinDist;
	mfDragMaxDist = (bUseDef && pData) ? pData->GetMaxDistance() : mfDragStartMaxDist;
	mfDragRangeMax = cMath::Max(30.0f, mfDragMaxDist);

	float fMinX = vP.x + fPad + fTrackW * cMath::Clamp(mfDragMinDist / mfDragRangeMax, 0.0f, 1.0f);
	float fMaxX = vP.x + fPad + fTrackW * cMath::Clamp(mfDragMaxDist / mfDragRangeMax, 0.0f, 1.0f);

	mlDraggingDistHandle = (fabsf(aData.mvPos.x - fMinX) <= fabsf(aData.mvPos.x - fMaxX)) ? 1 : 2;
	UpdateDistSliderFromMouse(aData.mvPos.x, false);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxSound, DistSlider_MouseDown);

bool cEditorWindowEntityEditBoxSound::DistSlider_MouseMove(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mlDraggingDistHandle != 0)
	{
		if((aData.mlVal & eGuiMouseButton_Left) == 0)
		{
			UpdateDistSliderFromMouse(aData.mvPos.x, true);
			mlDraggingDistHandle = 0;
			return true;
		}
		UpdateDistSliderFromMouse(aData.mvPos.x, false);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxSound, DistSlider_MouseMove);

bool cEditorWindowEntityEditBoxSound::DistSlider_MouseUp(iWidget* apWidget, const cGuiMessageData& aData)
{
	if((aData.mlVal & eGuiMouseButton_Left) == 0) return false;
	if(mlDraggingDistHandle != 0)
	{
		UpdateDistSliderFromMouse(aData.mvPos.x, true);
		mlDraggingDistHandle = 0;
		return true;
	}
	return false;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxSound, DistSlider_MouseUp);

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxSound::BtnDesignSnt_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	StopPreview();
	tWString sFull = _W("");
	if(mpEntity && !mpEntity->GetSoundEntityFile().empty() && mpEditor && mpEditor->GetEngine())
	{
		sFull = mpEditor->GetEngine()->GetResources()->GetFileSearcher()->GetFilePath(mpEntity->GetSoundEntityFile());
		if(sFull.empty())
			sFull = cString::To16Char(mpEntity->GetSoundEntityFile());
	}
	if(mpEditor)
		mpEditor->ShowSoundDesigner(sFull, this, kGuiCallback(Designer_OnSaved));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxSound, BtnDesignSnt_Pressed);

bool cEditorWindowEntityEditBoxSound::Designer_OnSaved(iWidget* apWidget, const cGuiMessageData& aData)
{
	UpdateSoundMetaAndStates();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxSound, Designer_OnSaved);

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxSound::WindowSpecificInputCallback(iEditorInput* apInput)
{
	if(cEditorWindowEntityEditBox::WindowSpecificInputCallback(apInput))
		return true;

	iEditorAction* pAction = NULL;

	if(apInput == mpInpSoundEntity)
	{
		StopPreview();
		tString sSoundEntFile = cString::To8Char(mpInpSoundEntity->GetValue());

		if(cEditorHelper::LoadResourceFile(eEditorResourceType_Sound, sSoundEntFile) == false)
		{
			sSoundEntFile = "";
		}

		// If this sound still had untouched empty-entity defaults (1m / 5m / 1.0), pre-fill custom fields from the new .snt
		// so unchecking "Use Default" later starts at the sound's real baseline instead of blasting at 100%!
		cSoundEntityData* pNewData = (!sSoundEntFile.empty() && mpEditor && mpEditor->GetEngine())
			? mpEditor->GetEngine()->GetResources()->GetSoundEntityManager()->CreateSoundEntity(cString::GetFileName(sSoundEntFile))
			: NULL;
		bool bUntouchedDefaults = (cMath::Abs(mpEntity->GetMinDistance() - 1.0f) < 0.001f &&
								   cMath::Abs(mpEntity->GetMaxDistance() - 5.0f) < 0.001f &&
								   cMath::Abs(mpEntity->GetVolume() - 1.0f) < 0.001f);
		if(pNewData && bUntouchedDefaults)
		{
			cEditorActionCompoundAction* pComp = hplNew(cEditorActionCompoundAction, ("Set Sound File"));
			pComp->AddAction(mpEntity->CreateSetPropertyActionString(eSoundStr_Filename, sSoundEntFile));
			pComp->AddAction(mpEntity->CreateSetPropertyActionFloat(eSoundFloat_MinDist, pNewData->GetMinDistance()));
			pComp->AddAction(mpEntity->CreateSetPropertyActionFloat(eSoundFloat_MaxDist, pNewData->GetMaxDistance()));
			pComp->AddAction(mpEntity->CreateSetPropertyActionFloat(eSoundFloat_Volume, pNewData->GetVolume()));
			pAction = pComp;
		}
		else
		{
			pAction = mpEntity->CreateSetPropertyActionString(eSoundStr_Filename, sSoundEntFile);
		}
		if(pNewData && mpEditor && mpEditor->GetEngine())
			mpEditor->GetEngine()->GetResources()->GetSoundEntityManager()->Destroy(pNewData);
	}
	else if(apInput == mpInpUseDefault)
	{
		bool bNewUseDef = mpInpUseDefault->GetValue();
		cSoundEntityData* pData = mpEntity->GetSoundEntityData();
		bool bUntouchedDefaults = (cMath::Abs(mpEntity->GetMinDistance() - 1.0f) < 0.001f &&
								   cMath::Abs(mpEntity->GetMaxDistance() - 5.0f) < 0.001f &&
								   cMath::Abs(mpEntity->GetVolume() - 1.0f) < 0.001f);
		if(!bNewUseDef && pData && bUntouchedDefaults)
		{
			// Smart transition: unchecking "Use Default" starts cleanly at the .snt's real Volume & Radius!
			cEditorActionCompoundAction* pComp = hplNew(cEditorActionCompoundAction, ("Customize Sound Properties"));
			pComp->AddAction(mpEntity->CreateSetPropertyActionBool(eSoundBool_UseDefault, false));
			pComp->AddAction(mpEntity->CreateSetPropertyActionFloat(eSoundFloat_MinDist, pData->GetMinDistance()));
			pComp->AddAction(mpEntity->CreateSetPropertyActionFloat(eSoundFloat_MaxDist, pData->GetMaxDistance()));
			pComp->AddAction(mpEntity->CreateSetPropertyActionFloat(eSoundFloat_Volume, pData->GetVolume()));
			pAction = pComp;
		}
		else
		{
			pAction = mpEntity->CreateSetPropertyActionBool(eSoundBool_UseDefault, bNewUseDef);
		}
	}
	else if(apInput == mpInpDistance)
	{
		int lTBIdx = mpInpDistance->GetModifiedTextBoxId();
		float fValue = mpInpDistance->GetValue().v[lTBIdx];
		int vProps[] = {
			eSoundFloat_MinDist,
			eSoundFloat_MaxDist
		};

		pAction = mpEntity->CreateSetPropertyActionFloat(vProps[lTBIdx], fValue);
	}
	else if(apInput == mpInpVolume)
	{
		pAction = mpEntity->CreateSetPropertyActionFloat(eSoundFloat_Volume, mpInpVolume->GetValue());
	}

	mpEditor->AddAction(pAction);
	ApplyLivePreviewVolume();
	UpdateSoundMetaAndStates();

	return true;
}

//----------------------------------------------------------------------------
