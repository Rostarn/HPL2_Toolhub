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

#include "EditorWindowSounds.h"
#include "EditorEditModeSounds.h"
#include "EditorWorld.h"

#include <cstdio>

//---------------------------------------------------------------------------
// CONSTRUCTORS
//---------------------------------------------------------------------------

cEditorWindowSounds::cEditorWindowSounds(cEditorEditModeSounds* apEditMode)
	: iEditModeObjectCreatorWindow(apEditMode)
{
	mpInpSound = NULL;
	mpBtnPreview = NULL;
	mpBtnDesignSnt = NULL;
	mpLblSoundMeta = NULL;
	mpInpUseDefault = NULL;
	mpLblOverrideHint = NULL;
	mpLblVolumeReadout = NULL;
	mpVolFaderFrame = NULL;
	mpInpVolume = NULL;
	mpInpMinDist = NULL;
	mpInpMaxDist = NULL;
	mpLblDistHelp = NULL;
	mpLblRecent = NULL;
	mpLstRecent = NULL;
	mbSyncingRecent = false;
	mpWhiteGfx = NULL;
	mbDraggingVol = false;
	mfSntDefaultVolume = -1.0f;
	mpPreviewSound = NULL;
}

cEditorWindowSounds::~cEditorWindowSounds()
{
	StopPreview();
	if(mpSet && mpSet->GetGui() && mpWhiteGfx)
	{
		mpSet->GetGui()->DestroyGfx(mpWhiteGfx);
		mpWhiteGfx = NULL;
	}
}

//---------------------------------------------------------------------------
// PROTECTED METHODS
//---------------------------------------------------------------------------

void cEditorWindowSounds::StopPreview()
{
	if(mpPreviewSound)
	{
		mpPreviewSound->Stop(false);
		if(mpEditor && mpEditor->GetEditorWorld() && mpEditor->GetEditorWorld()->GetWorld())
			mpEditor->GetEditorWorld()->GetWorld()->DestroySoundEntity(mpPreviewSound);
		mpPreviewSound = NULL;
	}
	if(mpBtnPreview)
		mpBtnPreview->SetText(_W("Play Preview"));
}

//---------------------------------------------------------------------------

void cEditorWindowSounds::ApplyLivePreviewVolume()
{
	if(mpPreviewSound == NULL) return;
	float fEffVol = GetUseDefault()
					? (mfSntDefaultVolume >= 0.0f ? mfSntDefaultVolume : 1.0f)
					: GetVolume();
	fEffVol = cMath::Clamp(fEffVol, 0.0f, 2.0f);

	for(int i = 0; i < 3; ++i)
	{
		if(cSoundEntry* pEntry = mpPreviewSound->GetSoundEntry((eSoundEntityType)i, true))
			pEntry->SetVolumeMul(fEffVol);
	}
}

//---------------------------------------------------------------------------

void cEditorWindowSounds::UpdateOverrideStates()
{
	bool bUseDef = GetUseDefault();
	if(mpLblOverrideHint)
	{
		mpLblOverrideHint->SetText(bUseDef
			? _W("Using .snt built-in Radius & Vol")
			: _W("Custom override active below:"));
		mpLblOverrideHint->SetDefaultFontColor(bUseDef
			? cColor(0.55f, 0.72f, 0.96f, 1.0f)
			: cColor(0.24f, 0.86f, 0.58f, 1.0f));
	}
	if(mpInpMinDist && mpInpMinDist->GetHandle())
		mpInpMinDist->GetHandle()->SetEnabled(!bUseDef);
	if(mpInpMaxDist && mpInpMaxDist->GetHandle())
		mpInpMaxDist->GetHandle()->SetEnabled(!bUseDef);
	if(mpInpVolume && mpInpVolume->GetHandle())
		mpInpVolume->GetHandle()->SetEnabled(!bUseDef);

	if(mpLblVolumeReadout)
	{
		float fShow = bUseDef
					  ? (mfSntDefaultVolume >= 0.0f ? mfSntDefaultVolume : GetVolume())
					  : GetVolume();
		char szV[64];
		snprintf(szV, sizeof(szV), "%sVolume: %d%% (%.2f)",
			bUseDef ? ".snt " : "Custom ",
			(int)(fShow * 100.0f + 0.5f), fShow);
		mpLblVolumeReadout->SetText(cString::To16Char(szV));
		mpLblVolumeReadout->SetDefaultFontColor(bUseDef
			? cColor(0.76f, 0.82f, 0.92f, 1.0f)
			: cColor(0.32f, 0.92f, 0.65f, 1.0f));
	}
}

//---------------------------------------------------------------------------

void cEditorWindowSounds::OnInitLayout()
{
	mpBGFrame->SetSize(cVector2f(204, 660));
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

	const cColor colBlue   (0.36f, 0.68f, 0.98f, 1.0f);
	const cColor colEmerald(0.20f, 0.84f, 0.56f, 1.0f);
	const cColor colCyan   (0.18f, 0.82f, 0.92f, 1.0f);
	const cColor colAmber  (0.96f, 0.68f, 0.20f, 1.0f);
	const cColor colViolet (0.68f, 0.50f, 0.98f, 1.0f);

	cVector3f vPos = cVector3f(10, 10, 0.1f);

	// ---- Section 1: Audio Source ----
	AddSectionHeader(vPos.y, _W("AUDIO SOURCE"), colBlue);

	mpInpSound = CreateInputFile(vPos, _W("Sound File (.snt)"), "", mpBGFrame, 134.0f);
	mpInpSound->SetBrowserType(eEditorResourceType_Sound);
	mpInpSound->SetInitialPath(cString::AddSlashAtEndW(mpEditor->GetMainLookUpDir(eDir_Sounds)));
	vPos.y += mpInpSound->GetSize().y + 10.0f;

	mpBtnPreview = mpSet->CreateWidgetButton(vPos, cVector2f(90.0f, 25.0f), _W("Play Preview"), mpBGFrame);
	mpBtnPreview->SetEnabled(false);
	mpBtnPreview->SetAccentColor(colEmerald);
	mpBtnPreview->SetToolTip(_W("Audition the selected .snt sound before placing it"));
	mpBtnPreview->SetToolTipEnabled(true);
	mpBtnPreview->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnPreview_Pressed));

	mpBtnDesignSnt = mpSet->CreateWidgetButton(vPos + cVector3f(94.0f, 0, 0), cVector2f(90.0f, 25.0f), _W("Design .snt"), mpBGFrame);
	mpBtnDesignSnt->SetAccentColor(colViolet);
	mpBtnDesignSnt->SetToolTip(_W("Open Visual .snt Sound Designer to create or edit .snt files"));
	mpBtnDesignSnt->SetToolTipEnabled(true);
	mpBtnDesignSnt->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnDesignSnt_Pressed));
	vPos.y += 32.0f;

	mpLblSoundMeta = mpSet->CreateWidgetLabel(vPos, cVector2f(184.0f, 30.0f), _W("Pick a .snt file to preview & place"), mpBGFrame);
	mpLblSoundMeta->SetWordWrap(true);
	mpLblSoundMeta->SetDefaultFontSize(cVector2f(10.5f, 10.5f));
	mpLblSoundMeta->SetDefaultFontColor(cColor(0.68f, 0.76f, 0.88f, 1.0f));
	vPos.y += 36.0f;

	// ---- Section 2: Volume & 3D Falloff ----
	AddSectionHeader(vPos.y, _W("VOLUME & 3D FALLOFF"), colEmerald);

	mpInpUseDefault = CreateInputBool(vPos, _W("Use .snt File Defaults"), "", mpBGFrame);
	mpInpUseDefault->SetValue(true, false);
	if(mpInpUseDefault->GetHandle())
	{
		mpInpUseDefault->GetHandle()->SetToolTip(_W("Checked: newly placed sounds use the .snt file's built-in Distance & Volume."));
		mpInpUseDefault->GetHandle()->SetToolTipEnabled(true);
	}
	vPos.y += mpInpUseDefault->GetSize().y + 4.0f;

	mpLblOverrideHint = mpSet->CreateWidgetLabel(vPos, cVector2f(184.0f, 15.0f), _W(""), mpBGFrame);
	mpLblOverrideHint->SetDefaultFontSize(cVector2f(10.0f, 10.0f));
	vPos.y += 20.0f;

	// Interactive DAW Volume Fader
	mpLblVolumeReadout = mpSet->CreateWidgetLabel(vPos, cVector2f(184.0f, 15.0f), _W(".snt Volume: 100% (1.00)"), mpBGFrame);
	mpLblVolumeReadout->SetDefaultFontSize(cVector2f(11.0f, 11.0f));
	vPos.y += 18.0f;

	mpVolFaderFrame = mpSet->CreateWidgetFrame(cVector3f(vPos.x, vPos.y, 0.2f), cVector2f(184.0f, 24.0f), false, mpBGFrame);
	mpVolFaderFrame->SetDrawBackground(false);
	mpVolFaderFrame->SetToolTip(_W("Drag to set custom Volume (auto-unchecks Use Defaults). White tick = .snt default."));
	mpVolFaderFrame->SetToolTipEnabled(true);
	mpVolFaderFrame->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(VolFader_OnDraw));
	mpVolFaderFrame->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(VolFader_MouseDown));
	mpVolFaderFrame->AddCallback(eGuiMessage_MouseMove, this, kGuiCallback(VolFader_MouseMove));
	mpVolFaderFrame->AddCallback(eGuiMessage_MouseUp, this, kGuiCallback(VolFader_MouseUp));
	vPos.y += 30.0f;

	mpInpVolume = CreateInputNumber(vPos, _W("Exact Volume (0 - 2)"), "", mpBGFrame, 184.0f, 0.05f);
	mpInpVolume->SetLowerBound(true, 0.0f);
	mpInpVolume->SetUpperBound(true, 2.0f);
	mpInpVolume->SetValue(1.0f, false);
	vPos.y += mpInpVolume->GetSize().y + 12.0f;

	// Clean side-by-side color-coded 3D radius scrub wheels (zero clipping!)
	mpInpMinDist = CreateInputNumber(vPos, _W("Full Vol (m)"), "", mpBGFrame, 88.0f, 0.5f);
	mpInpMinDist->SetLowerBound(true, 0.0f);
	mpInpMinDist->SetUpperBound(true, 100.0f);
	mpInpMinDist->SetValue(1.0f, false);
	if(mpInpMinDist->GetLabel()) mpInpMinDist->GetLabel()->SetDefaultFontColor(colCyan);

	mpInpMaxDist = CreateInputNumber(vPos + cVector3f(96.0f, 0.0f, 0.0f), _W("Fade Out (m)"), "", mpBGFrame, 88.0f, 0.5f);
	mpInpMaxDist->SetLowerBound(true, 0.5f);
	mpInpMaxDist->SetUpperBound(true, 150.0f);
	mpInpMaxDist->SetValue(5.0f, false);
	if(mpInpMaxDist->GetLabel()) mpInpMaxDist->GetLabel()->SetDefaultFontColor(colAmber);

	vPos.y += mpInpMinDist->GetSize().y + 6.0f;

	mpLblDistHelp = mpSet->CreateWidgetLabel(vPos, cVector2f(184.0f, 16.0f), _W("Cyan = 100% vol  |  Amber = silent"), mpBGFrame);
	mpLblDistHelp->SetDefaultFontSize(cVector2f(10.0f, 10.0f));
	mpLblDistHelp->SetDefaultFontColor(cColor(0.58f, 0.72f, 0.84f, 1.0f));
	vPos.y += 26.0f;

	// ---- Section 3: Recent Sounds ----
	AddSectionHeader(vPos.y, _W("RECENT SOUNDS"), colViolet);

	mpLblRecent = NULL;

	mpLstRecent = mpSet->CreateWidgetListBox(cVector3f(vPos.x, vPos.y, 1.0f), cVector2f(184.0f, 150.0f), mpBGFrame);
	mpLstRecent->SetBackgroundZ(0.001f);
	mpLstRecent->SetToolTip(_W("Click any recent sound to switch back to it immediately"));
	mpLstRecent->SetToolTipEnabled(true);
	mpLstRecent->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(RecentList_SelectionChange));

	UpdateOverrideStates();
}

//---------------------------------------------------------------------------

void cEditorWindowSounds::OnSetActive(bool abX)
{
	iEditModeObjectCreatorWindow::OnSetActive(abX);
	if(!abX)
		StopPreview();
}

//---------------------------------------------------------------------------

void cEditorWindowSounds::OnUpdate(float afTimeStep)
{
	if(mpPreviewSound && mpPreviewSound->IsStopped())
	{
		StopPreview();
	}
}

//---------------------------------------------------------------------------

void cEditorWindowSounds::RefreshSoundMetaAndDefaults(const tWString& asFullPath)
{
	StopPreview();
	mfSntDefaultVolume = -1.0f;
	if(asFullPath.empty())
	{
		if(mpBtnPreview) mpBtnPreview->SetEnabled(false);
		if(mpLblSoundMeta) mpLblSoundMeta->SetText(_W("Pick a .snt file to preview & place"));
		UpdateOverrideStates();
		return;
	}

	if(mpBtnPreview) mpBtnPreview->SetEnabled(true);

	cResources* pRes = (mpEditor && mpEditor->GetEngine()) ? mpEditor->GetEngine()->GetResources() : NULL;
	if(pRes == NULL) return;

	tWString sDir = cString::GetFilePathW(asFullPath);
	if(!sDir.empty())
		pRes->AddResourceDir(sDir, false, "*.snt");

	tString sFileName = cString::To8Char(cString::GetFileNameW(asFullPath));
	cSoundEntityData* pData = pRes->GetSoundEntityManager()->CreateSoundEntity(sFileName);
	if(pData)
	{
		mfSntDefaultVolume = pData->GetVolume();
		if(mpInpMinDist)
			mpInpMinDist->SetValue(pData->GetMinDistance(), false);
		if(mpInpMaxDist)
			mpInpMaxDist->SetValue(pData->GetMaxDistance(), false);
		if(mpInpVolume)
			mpInpVolume->SetValue(pData->GetVolume(), false);

		if(mpLblSoundMeta)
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
		pRes->GetSoundEntityManager()->Destroy(pData);
	}
	else if(mpLblSoundMeta)
	{
		mpLblSoundMeta->SetText(cString::GetFileNameW(asFullPath));
	}

	UpdateOverrideStates();
}

//---------------------------------------------------------------------------

void cEditorWindowSounds::PushRecentSound(const tWString& asFullPath)
{
	if(asFullPath.empty()) return;
	for(size_t i = 0; i < mvRecentPaths.size(); ++i)
	{
		if(mvRecentPaths[i] == asFullPath)
		{
			mvRecentPaths.erase(mvRecentPaths.begin() + i);
			break;
		}
	}
	mvRecentPaths.insert(mvRecentPaths.begin(), asFullPath);
	if(mvRecentPaths.size() > 12)
		mvRecentPaths.resize(12);
	RebuildRecentList();
}

void cEditorWindowSounds::RebuildRecentList()
{
	if(mpLstRecent == NULL) return;
	mbSyncingRecent = true;
	mpLstRecent->ClearItems();
	for(size_t i = 0; i < mvRecentPaths.size(); ++i)
		mpLstRecent->AddItem(cString::GetFileNameW(mvRecentPaths[i]));
	if(!mvRecentPaths.empty())
		mpLstRecent->SetSelectedItem(0, false, false);
	mbSyncingRecent = false;
}

//---------------------------------------------------------------------------

void cEditorWindowSounds::UpdateFaderFromMouse(float afGlobalX)
{
	if(mpVolFaderFrame == NULL || mpInpVolume == NULL) return;
	cVector3f vP = mpVolFaderFrame->GetGlobalPosition();
	cVector2f vS = mpVolFaderFrame->GetSize();
	float fPad = 5.0f;
	float fTrackW = cMath::Max(1.0f, vS.x - fPad * 2.0f);
	float fNorm = cMath::Clamp((afGlobalX - (vP.x + fPad)) / fTrackW, 0.0f, 1.0f);
	float fVol = floorf(fNorm * 100.0f + 0.5f) * 0.01f;

	if(mpInpUseDefault && mpInpUseDefault->GetValue())
		mpInpUseDefault->SetValue(false, false);

	mpInpVolume->SetValue(fVol, false);
	ApplyLivePreviewVolume();
	UpdateOverrideStates();
}

bool cEditorWindowSounds::VolFader_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpVolFaderFrame == NULL || mpWhiteGfx == NULL) return true;
	cVector3f vP = mpVolFaderFrame->GetGlobalPosition();
	cVector2f vS = mpVolFaderFrame->GetSize();
	float fZ = vP.z + 0.2f;

	bool bUseDef = GetUseDefault();
	float fVol = bUseDef
				 ? (mfSntDefaultVolume >= 0.0f ? mfSntDefaultVolume : GetVolume())
				 : GetVolume();
	float fClamped = cMath::Clamp(fVol, 0.0f, 1.0f);

	float fPad = 5.0f;
	float fTrackX = vP.x + fPad;
	float fTrackW = vS.x - fPad * 2.0f;
	float fTrackH = 7.0f;
	float fTrackY = vP.y + (vS.y - fTrackH) * 0.5f;

	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fTrackX - 1.0f, fTrackY - 1.0f, fZ),
		cVector2f(fTrackW + 2.0f, fTrackH + 2.0f), cColor(0.28f, 0.32f, 0.40f, bUseDef ? 0.45f : 0.90f));
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fTrackX, fTrackY, fZ + 0.04f),
		cVector2f(fTrackW, fTrackH), cColor(0.09f, 0.11f, 0.15f, 1.0f));

	for(int t = 1; t <= 3; ++t)
	{
		float fTX = fTrackX + fTrackW * (0.25f * (float)t);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fTX, fTrackY - 2.0f, fZ + 0.06f),
			cVector2f(1.0f, fTrackH + 4.0f), cColor(0.45f, 0.50f, 0.60f, 0.35f));
	}

	float fFillW = fTrackW * fClamped;
	cColor colFill = bUseDef ? cColor(0.32f, 0.52f, 0.82f, 0.65f)
				   : ((fClamped < 0.68f) ? cColor(0.16f, 0.78f, 0.52f, 1.0f)
				   : ((fClamped < 0.88f) ? cColor(0.96f, 0.68f, 0.16f, 1.0f)
										 : cColor(0.92f, 0.30f, 0.34f, 1.0f)));
	if(fFillW > 0.5f)
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fTrackX, fTrackY, fZ + 0.10f), cVector2f(fFillW, fTrackH), colFill);

	if(mfSntDefaultVolume >= 0.0f)
	{
		float fDefX = fTrackX + fTrackW * cMath::Clamp(mfSntDefaultVolume, 0.0f, 1.0f);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fDefX - 1.0f, fTrackY - 3.0f, fZ + 0.14f),
			cVector2f(2.0f, fTrackH + 6.0f), cColor(1.0f, 1.0f, 1.0f, 0.85f));
	}

	float fThumbX = fTrackX + fFillW - 4.0f;
	float fThumbY = vP.y + 2.0f;
	float fThumbH = vS.y - 4.0f;
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fThumbX - 1.0f, fThumbY - 1.0f, fZ + 0.18f),
		cVector2f(10.0f, fThumbH + 2.0f), cColor(0.05f, 0.07f, 0.10f, 0.95f));
	cColor colThumb = bUseDef ? cColor(0.55f, 0.60f, 0.70f, 0.85f)
					: (mbDraggingVol ? cColor(1.0f, 1.0f, 1.0f, 1.0f) : cColor(0.88f, 0.92f, 0.98f, 1.0f));
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fThumbX, fThumbY, fZ + 0.22f),
		cVector2f(8.0f, fThumbH), colThumb);

	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSounds, VolFader_OnDraw);

bool cEditorWindowSounds::VolFader_MouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if((aData.mlVal & eGuiMouseButton_Left) == 0) return false;
	mbDraggingVol = true;
	UpdateFaderFromMouse(aData.mvPos.x);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSounds, VolFader_MouseDown);

bool cEditorWindowSounds::VolFader_MouseMove(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbDraggingVol)
		UpdateFaderFromMouse(aData.mvPos.x);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSounds, VolFader_MouseMove);

bool cEditorWindowSounds::VolFader_MouseUp(iWidget* apWidget, const cGuiMessageData& aData)
{
	mbDraggingVol = false;
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSounds, VolFader_MouseUp);

//---------------------------------------------------------------------------

bool cEditorWindowSounds::WindowSpecificInputCallback(iEditorInput* apInput)
{
	if(apInput == mpInpSound)
	{
		tWString sFull = mpInpSound->GetFullPath();
		RefreshSoundMetaAndDefaults(sFull);
		PushRecentSound(sFull);
		return true;
	}
	if(apInput == mpInpUseDefault || apInput == mpInpVolume)
	{
		UpdateOverrideStates();
		ApplyLivePreviewVolume();
		return true;
	}
	if(apInput == mpInpMinDist && mpInpMinDist && mpInpMaxDist)
	{
		if(mpInpMinDist->GetValue() > mpInpMaxDist->GetValue())
			mpInpMaxDist->SetValue(mpInpMinDist->GetValue(), false);
		return true;
	}
	if(apInput == mpInpMaxDist && mpInpMinDist && mpInpMaxDist)
	{
		if(mpInpMaxDist->GetValue() < mpInpMinDist->GetValue())
			mpInpMinDist->SetValue(mpInpMaxDist->GetValue(), false);
		return true;
	}
	return iEditModeObjectCreatorWindow::WindowSpecificInputCallback(apInput);
}

//---------------------------------------------------------------------------

bool cEditorWindowSounds::BtnPreview_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpPreviewSound && !mpPreviewSound->IsStopped())
	{
		StopPreview();
		return true;
	}

	StopPreview();
	tWString sFull = mpInpSound ? mpInpSound->GetFullPath() : _W("");
	if(sFull.empty() || mpEditor == NULL || mpEditor->GetEditorWorld() == NULL)
		return true;

	cWorld* pWorld = mpEditor->GetEditorWorld()->GetWorld();
	if(pWorld == NULL) return true;

	tWString sDir = cString::GetFilePathW(sFull);
	if(!sDir.empty())
		mpEditor->GetEngine()->GetResources()->AddResourceDir(sDir, false, "*.snt");

	mpPreviewSound = pWorld->CreateSoundEntity("", cString::To8Char(cString::GetFileNameW(sFull)), false);
	if(mpPreviewSound)
	{
		mpPreviewSound->SetForcePlayAsGUISound(true);
		mpPreviewSound->SetVolume(1.0f);
		mpPreviewSound->Play(false);
		ApplyLivePreviewVolume();
		if(mpBtnPreview)
			mpBtnPreview->SetText(_W("Stop Preview"));
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSounds, BtnPreview_Pressed);

//---------------------------------------------------------------------------

bool cEditorWindowSounds::BtnDesignSnt_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	StopPreview();
	tWString sFull = mpInpSound ? mpInpSound->GetFullPath() : _W("");
	if(mpEditor)
		mpEditor->ShowSoundDesigner(sFull, this, kGuiCallback(Designer_OnSaved));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSounds, BtnDesignSnt_Pressed);

bool cEditorWindowSounds::Designer_OnSaved(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpInpSound && !mpInpSound->GetFullPath().empty())
		RefreshSoundMetaAndDefaults(mpInpSound->GetFullPath());
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSounds, Designer_OnSaved);

//---------------------------------------------------------------------------

bool cEditorWindowSounds::RecentList_SelectionChange(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncingRecent || mpLstRecent == NULL || mpInpSound == NULL) return true;
	int lSel = mpLstRecent->GetSelectedItem();
	if(lSel < 0 || lSel >= (int)mvRecentPaths.size()) return true;

	tWString sChosen = mvRecentPaths[lSel];
	mpInpSound->SetValue(sChosen, false, true);
	RefreshSoundMetaAndDefaults(sChosen);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSounds, RecentList_SelectionChange);

//---------------------------------------------------------------------------
