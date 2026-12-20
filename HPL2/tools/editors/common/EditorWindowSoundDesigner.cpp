/*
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

#include "EditorWindowSoundDesigner.h"
#include "EditorBaseClasses.h"

#include <cstdio>

//--------------------------------------------------------------------

namespace
{
	static const wchar_t* kSntPresetNames[] = {
		L"3D Ambient Loop",
		L"3D One-Shot SFX",
		L"2D Scare / GUI",
		L"Random Creak / Drip",
		L"Streaming Drone / Music"
	};
	static const int kSntPresetCount = 5;
}

//--------------------------------------------------------------------

cEditorWindowSoundDesigner::cEditorWindowSoundDesigner(iEditorBase* apEditor,
													   const tWString& asInitialSntFile,
													   void* apOnSavedObj,
													   tGuiCallbackFunc apOnSavedCb)
	: iEditorWindowPopUp(apEditor, "SoundDesigner", true, true, true, cVector2f(660, 514))
{
	msCurrentSntPath = asInitialSntFile;
	msLastAudioDir = cString::AddSlashAtEndW(apEditor->GetMainLookUpDir(eDir_Sounds));
	if(!asInitialSntFile.empty())
	{
		tWString sPar = cString::GetFilePathW(asInitialSntFile);
		if(!sPar.empty() && cPlatform::FolderExists(sPar))
			msLastAudioDir = cString::AddSlashAtEndW(sPar);
	}

	mpOnSavedObj = apOnSavedObj;
	mpOnSavedCb = apOnSavedCb;

	mpPreviewEntry = NULL;
	mlPreviewEntryId = -1;
	mlClipTargetSlot = 0;

	mpWhiteGfx = NULL;
	mbDraggingVol = false;

	mpBtnNew = mpBtnOpen = mpBtnSave = mpBtnSaveAs = NULL;
	mpCmbPreset = NULL;
	mpBtnApplyPreset = NULL;
	mpLstMainClips = NULL;
	mpBtnAddMain = mpBtnRemMain = mpBtnPlayStop = NULL;
	mpTxtStartClip = mpTxtStopClip = NULL;
	mpBtnBrowseStart = mpBtnClearStart = mpBtnBrowseStop = mpBtnClearStop = NULL;
	mpLblVolReadout = NULL;
	mpVolFaderFrame = NULL;
	mpInpVolume = NULL;
	mpInpDistance = NULL;
	mpInpUse3D = mpInpLoop = mpInpStream = mpInpFadeStart = mpInpFadeStop = mpInpBlockable = NULL;
	mpInpBlockMul = mpInpRandom = mpInpInterval = mpInpPriority = NULL;
	mpLblStatus = NULL;

	ResetToDefaults();
}

cEditorWindowSoundDesigner::~cEditorWindowSoundDesigner()
{
	StopPreview();
	if(mpSet && mpSet->GetGui() && mpWhiteGfx)
	{
		mpSet->GetGui()->DestroyGfx(mpWhiteGfx);
		mpWhiteGfx = NULL;
	}
}

//--------------------------------------------------------------------

void cEditorWindowSoundDesigner::ResetToDefaults()
{
	mvMainClips.clear();
	msStartClip.clear();
	msStopClip.clear();
	mfVolume = 0.70f;
	mfMinDist = 1.5f;
	mfMaxDist = 14.0f;
	mbUse3D = true;
	mbLoop = false;
	mbStream = false;
	mbFadeStart = false;
	mbFadeStop = false;
	mbBlockable = false;
	mfBlockVolMul = 0.6f;
	mfRandom = 1.0f;
	mfInterval = 0.0f;
	mlPriority = 0;
}

//--------------------------------------------------------------------

void cEditorWindowSoundDesigner::OnInitLayout()
{
	iEditorWindowPopUp::OnInitLayout();
	mpWindow->SetText(_W("Visual .snt Sound Designer"));

	mpWhiteGfx = mpSet->GetGui()->CreateGfxFilledRect(cColor(1, 1, 1, 1), eGuiMaterial_Alpha);

	const float fPad = 12.0f;
	const float fWinW = mvSize.x;
	const float fWinH = mvSize.y;

	// ---- Top Action & Preset Bar ----
	float fX = fPad;
	const float fBarY = 30.0f;
	mpBtnNew = mpSet->CreateWidgetButton(cVector3f(fX, fBarY, 0.1f), cVector2f(54, 24), _W("New"), mpWindow);
	mpBtnNew->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnNew_Pressed));
	fX += 58.0f;

	mpBtnOpen = mpSet->CreateWidgetButton(cVector3f(fX, fBarY, 0.1f), cVector2f(78, 24), _W("Open .snt"), mpWindow);
	mpBtnOpen->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnOpen_Pressed));
	fX += 82.0f;

	mpBtnSave = mpSet->CreateWidgetButton(cVector3f(fX, fBarY, 0.1f), cVector2f(62, 24), _W("Save"), mpWindow);
	mpBtnSave->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnSave_Pressed));
	fX += 66.0f;

	mpBtnSaveAs = mpSet->CreateWidgetButton(cVector3f(fX, fBarY, 0.1f), cVector2f(76, 24), _W("Save As..."), mpWindow);
	mpBtnSaveAs->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnSaveAs_Pressed));
	fX += 88.0f;

	cWidgetLabel* pLblPre = mpSet->CreateWidgetLabel(cVector3f(fX, fBarY + 5.0f, 0.1f), cVector2f(48, 16), _W("Preset:"), mpWindow);
	pLblPre->SetDefaultFontSize(cVector2f(11.0f, 11.0f));
	fX += 48.0f;

	mpCmbPreset = mpSet->CreateWidgetComboBox(cVector3f(fX, fBarY, 0.1f), cVector2f(178, 24), _W(""), mpWindow);
	for(int i = 0; i < kSntPresetCount; ++i)
		mpCmbPreset->AddItem(kSntPresetNames[i]);
	mpCmbPreset->SetSelectedItem(0, false, false);
	fX += 182.0f;

	mpBtnApplyPreset = mpSet->CreateWidgetButton(cVector3f(fX, fBarY, 0.1f), cVector2f(fWinW - fX - fPad, 24), _W("Apply"), mpWindow);
	mpBtnApplyPreset->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnApplyPreset_Pressed));

	// ---- Left Column: Audio Clips (Main Variations + Start/Stop) ----
	const float fColY = 64.0f;
	const float fLeftW = 296.0f;
	const float fColH = fWinH - fColY - 34.0f;

	cWidgetGroup* pGrpClips = mpSet->CreateWidgetGroup(cVector3f(fPad, fColY, 0.1f), cVector2f(fLeftW, fColH), _W("Audio Clips (.ogg / .wav)"), mpWindow);

	cWidgetLabel* pLblMain = mpSet->CreateWidgetLabel(cVector3f(10, 14, 0.1f), cVector2f(fLeftW - 20, 16), _W("Main Sounds (randomly picked if >1):"), pGrpClips);
	pLblMain->SetDefaultFontSize(cVector2f(11.0f, 11.0f));

	mpLstMainClips = mpSet->CreateWidgetListBox(cVector3f(10, 34, 1.0f), cVector2f(fLeftW - 20, 168), pGrpClips);
	mpLstMainClips->SetBackgroundZ(0.001f);
	mpLstMainClips->AddCallback(eGuiMessage_SelectionDoubleClick, this, kGuiCallback(MainList_DblClick));

	mpBtnAddMain = mpSet->CreateWidgetButton(cVector3f(10, 208, 0.1f), cVector2f(100, 24), _W("+ Add Clip"), pGrpClips);
	mpBtnAddMain->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnAddMain_Pressed));

	mpBtnRemMain = mpSet->CreateWidgetButton(cVector3f(114, 208, 0.1f), cVector2f(72, 24), _W("Remove"), pGrpClips);
	mpBtnRemMain->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnRemMain_Pressed));

	mpBtnPlayStop = mpSet->CreateWidgetButton(cVector3f(190, 208, 0.1f), cVector2f(fLeftW - 200, 24), _W("Play Clip"), pGrpClips);
	mpBtnPlayStop->SetToolTip(_W("Audition selected Main clip live at the configured Volume"));
	mpBtnPlayStop->SetToolTipEnabled(true);
	mpBtnPlayStop->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnPlayStop_Pressed));

	// Start / Stop optional loop transitions
	cWidgetLabel* pLblStart = mpSet->CreateWidgetLabel(cVector3f(10, 248, 0.1f), cVector2f(fLeftW - 20, 15), _W("Optional Start Clip (intro before loop):"), pGrpClips);
	pLblStart->SetDefaultFontSize(cVector2f(10.5f, 10.5f));
	mpTxtStartClip = mpSet->CreateWidgetTextBox(cVector3f(10, 266, 0.1f), cVector2f(fLeftW - 86, 22), _W(""), pGrpClips);
	mpTxtStartClip->SetCanEdit(false);
	mpBtnBrowseStart = mpSet->CreateWidgetButton(cVector3f(fLeftW - 72, 266, 0.1f), cVector2f(32, 22), _W("..."), pGrpClips);
	mpBtnBrowseStart->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnBrowseStart_Pressed));
	mpBtnClearStart = mpSet->CreateWidgetButton(cVector3f(fLeftW - 36, 266, 0.1f), cVector2f(26, 22), _W("X"), pGrpClips);
	mpBtnClearStart->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnClearStart_Pressed));

	cWidgetLabel* pLblStop = mpSet->CreateWidgetLabel(cVector3f(10, 300, 0.1f), cVector2f(fLeftW - 20, 15), _W("Optional Stop Clip (outro tail):"), pGrpClips);
	pLblStop->SetDefaultFontSize(cVector2f(10.5f, 10.5f));
	mpTxtStopClip = mpSet->CreateWidgetTextBox(cVector3f(10, 318, 0.1f), cVector2f(fLeftW - 86, 22), _W(""), pGrpClips);
	mpTxtStopClip->SetCanEdit(false);
	mpBtnBrowseStop = mpSet->CreateWidgetButton(cVector3f(fLeftW - 72, 318, 0.1f), cVector2f(32, 22), _W("..."), pGrpClips);
	mpBtnBrowseStop->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnBrowseStop_Pressed));
	mpBtnClearStop = mpSet->CreateWidgetButton(cVector3f(fLeftW - 36, 318, 0.1f), cVector2f(26, 22), _W("X"), pGrpClips);
	mpBtnClearStop->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnClearStop_Pressed));

	cWidgetLabel* pLblTip = mpSet->CreateWidgetLabel(cVector3f(10, 354, 0.1f), cVector2f(fLeftW - 20, 48),
		_W("Tip: Save your .snt in the same folder as your .ogg clips (e.g. custom_stories/MyStory/sounds/) so Amnesia finds them!"), pGrpClips);
	pLblTip->SetWordWrap(true);
	pLblTip->SetDefaultFontSize(cVector2f(10.0f, 10.0f));

	// ---- Right Column: .snt Properties & Live Volume Fader ----
	const float fRightX = fPad + fLeftW + 10.0f;
	const float fRightW = fWinW - fRightX - fPad;
	cWidgetGroup* pGrpProps = mpSet->CreateWidgetGroup(cVector3f(fRightX, fColY, 0.1f), cVector2f(fRightW, fColH), _W("Sound Properties"), mpWindow);

	float fPY = 14.0f;
	mpLblVolReadout = mpSet->CreateWidgetLabel(cVector3f(10, fPY, 0.1f), cVector2f(180, 16), _W("Volume: 70% (0.70)"), pGrpProps);
	mpLblVolReadout->SetDefaultFontSize(cVector2f(11.0f, 11.0f));
	fPY += 18.0f;

	mpVolFaderFrame = mpSet->CreateWidgetFrame(cVector3f(10, fPY, 0.2f), cVector2f(fRightW - 86, 22), false, pGrpProps);
	mpVolFaderFrame->SetDrawBackground(false);
	mpVolFaderFrame->SetToolTip(_W("Drag to set .snt Volume live while auditioning"));
	mpVolFaderFrame->SetToolTipEnabled(true);
	mpVolFaderFrame->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(VolFader_OnDraw));
	mpVolFaderFrame->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(VolFader_MouseDown));
	mpVolFaderFrame->AddCallback(eGuiMessage_MouseMove, this, kGuiCallback(VolFader_MouseMove));
	mpVolFaderFrame->AddCallback(eGuiMessage_MouseUp, this, kGuiCallback(VolFader_MouseUp));

	mpInpVolume = CreateInputNumber(cVector3f(fRightW - 70, fPY - 2, 0.1f), _W(""), "", pGrpProps, 58, 0.05f);
	mpInpVolume->SetLowerBound(true, 0.0f);
	mpInpVolume->SetUpperBound(true, 2.0f);
	fPY += 32.0f;

	tWStringList vMinMax;
	vMinMax.push_back(_W("Full (Min)"));
	vMinMax.push_back(_W("Fade (Max)"));
	mpInpDistance = CreateInputVec2(cVector3f(10, fPY, 0.1f), _W("3D Falloff Distance (m)"), "", pGrpProps, 64, vMinMax, eEditorInputLayoutStyle_RowLabelOnTop, 0.5f);
	fPY += mpInpDistance->GetSize().y + 12.0f;

	// Two columns of clear boolean flags
	float fCol2X = fRightW * 0.50f;
	mpInpUse3D = CreateInputBool(cVector3f(10, fPY, 0.1f), _W("3D Positional"), "", pGrpProps);
	mpInpLoop  = CreateInputBool(cVector3f(fCol2X, fPY, 0.1f), _W("Looping"), "", pGrpProps);
	fPY += 24.0f;

	mpInpStream    = CreateInputBool(cVector3f(10, fPY, 0.1f), _W("Stream (Long Audio)"), "", pGrpProps);
	mpInpBlockable = CreateInputBool(cVector3f(fCol2X, fPY, 0.1f), _W("Wall Occlusion"), "", pGrpProps);
	fPY += 24.0f;

	mpInpFadeStart = CreateInputBool(cVector3f(10, fPY, 0.1f), _W("Fade In on Start"), "", pGrpProps);
	mpInpFadeStop  = CreateInputBool(cVector3f(fCol2X, fPY, 0.1f), _W("Fade Out on Stop"), "", pGrpProps);
	fPY += 30.0f;

	// Numeric tuning grid
	mpInpBlockMul = CreateInputNumber(cVector3f(10, fPY, 0.1f), _W("Wall Muffle (0-1)"), "", pGrpProps, 64, 0.05f);
	mpInpBlockMul->SetLowerBound(true, 0.0f);
	mpInpBlockMul->SetUpperBound(true, 1.0f);
	mpInpPriority = CreateInputNumber(cVector3f(fCol2X, fPY, 0.1f), _W("Priority (0-10)"), "", pGrpProps, 64, 1.0f);
	mpInpPriority->SetLowerBound(true, 0.0f);
	mpInpPriority->SetUpperBound(true, 10.0f);
	fPY += mpInpBlockMul->GetSize().y + 10.0f;

	mpInpRandom = CreateInputNumber(cVector3f(10, fPY, 0.1f), _W("Random Chance (0-1)"), "", pGrpProps, 64, 0.05f);
	mpInpRandom->SetLowerBound(true, 0.0f);
	mpInpRandom->SetUpperBound(true, 1.0f);
	mpInpInterval = CreateInputNumber(cVector3f(fCol2X, fPY, 0.1f), _W("Interval (sec)"), "", pGrpProps, 64, 0.5f);
	mpInpInterval->SetLowerBound(true, 0.0f);

	// ---- Bottom Status Bar ----
	mpLblStatus = mpSet->CreateWidgetLabel(cVector3f(fPad, fWinH - 24.0f, 0.1f), cVector2f(fWinW - fPad * 2.0f, 16.0f),
		_W("Ready — add .ogg/.wav clips on the left, adjust Volume & Distance, then Save .snt"), mpWindow);
	mpLblStatus->SetDefaultFontSize(cVector2f(11.0f, 11.0f));

	if(!msCurrentSntPath.empty() && cPlatform::FileExists(msCurrentSntPath))
		LoadSntFile(msCurrentSntPath);
	else
		SyncUiFromData();
}

//--------------------------------------------------------------------

void cEditorWindowSoundDesigner::OnSetActive(bool abX)
{
	iEditorWindowPopUp::OnSetActive(abX);
	if(!abX)
		StopPreview();
}

void cEditorWindowSoundDesigner::OnUpdate(float afTimeStep)
{
	if(mpPreviewEntry && mpEditor && mpEditor->GetEngine())
	{
		cSoundHandler* pSH = mpEditor->GetEngine()->GetSound()->GetSoundHandler();
		if(!pSH->IsValid(mpPreviewEntry, mlPreviewEntryId))
		{
			mpPreviewEntry = NULL;
			mlPreviewEntryId = -1;
			if(mpBtnPlayStop) mpBtnPlayStop->SetText(_W("Play Clip"));
		}
	}
}

//--------------------------------------------------------------------

void cEditorWindowSoundDesigner::SetStatus(const tWString& asMsg, bool abError)
{
	if(mpLblStatus == NULL) return;
	mpLblStatus->SetText(asMsg);
	mpLblStatus->SetDefaultFontColor(abError ? cColor(0.96f, 0.36f, 0.38f, 1.0f) : cColor(0.45f, 0.88f, 0.65f, 1.0f));
}

void cEditorWindowSoundDesigner::UpdateVolumeLabel()
{
	if(mpLblVolReadout == NULL) return;
	char szBuf[64];
	snprintf(szBuf, sizeof(szBuf), "Volume: %d%% (%.2f)", (int)(mfVolume * 100.0f + 0.5f), mfVolume);
	mpLblVolReadout->SetText(cString::To16Char(szBuf));
}

void cEditorWindowSoundDesigner::RebuildMainList()
{
	if(mpLstMainClips == NULL) return;
	int lPrev = mpLstMainClips->GetSelectedItem();
	mpLstMainClips->ClearItems();
	for(size_t i = 0; i < mvMainClips.size(); ++i)
		mpLstMainClips->AddItem(cString::To16Char(mvMainClips[i]));
	if(!mvMainClips.empty())
		mpLstMainClips->SetSelectedItem(cMath::Clamp(lPrev >= 0 ? lPrev : 0, 0, (int)mvMainClips.size() - 1), false, false);
}

void cEditorWindowSoundDesigner::SyncUiFromData()
{
	RebuildMainList();
	if(mpTxtStartClip) mpTxtStartClip->SetText(cString::To16Char(msStartClip));
	if(mpTxtStopClip)  mpTxtStopClip->SetText(cString::To16Char(msStopClip));

	if(mpInpVolume)    mpInpVolume->SetValue(mfVolume, false);
	if(mpInpDistance)  mpInpDistance->SetValue(cVector2f(mfMinDist, mfMaxDist), false);
	if(mpInpUse3D)     mpInpUse3D->SetValue(mbUse3D, false);
	if(mpInpLoop)      mpInpLoop->SetValue(mbLoop, false);
	if(mpInpStream)    mpInpStream->SetValue(mbStream, false);
	if(mpInpFadeStart) mpInpFadeStart->SetValue(mbFadeStart, false);
	if(mpInpFadeStop)  mpInpFadeStop->SetValue(mbFadeStop, false);
	if(mpInpBlockable) mpInpBlockable->SetValue(mbBlockable, false);
	if(mpInpBlockMul)  mpInpBlockMul->SetValue(mfBlockVolMul, false);
	if(mpInpRandom)    mpInpRandom->SetValue(mfRandom, false);
	if(mpInpInterval)  mpInpInterval->SetValue(mfInterval, false);
	if(mpInpPriority)  mpInpPriority->SetValue((float)mlPriority, false);

	UpdateVolumeLabel();

	tWString sTitle = _W("Visual .snt Sound Designer");
	if(!msCurrentSntPath.empty())
		sTitle += _W(" — ") + cString::GetFileNameW(msCurrentSntPath);
	if(mpWindow) mpWindow->SetText(sTitle);
}

//--------------------------------------------------------------------

void cEditorWindowSoundDesigner::StopPreview()
{
	if(mpPreviewEntry && mpEditor && mpEditor->GetEngine())
	{
		cSoundHandler* pSH = mpEditor->GetEngine()->GetSound()->GetSoundHandler();
		if(pSH->IsValid(mpPreviewEntry, mlPreviewEntryId))
			mpPreviewEntry->Stop();
	}
	mpPreviewEntry = NULL;
	mlPreviewEntryId = -1;
	if(mpBtnPlayStop) mpBtnPlayStop->SetText(_W("Play Clip"));
}

void cEditorWindowSoundDesigner::ApplyLiveVolume()
{
	if(mpPreviewEntry && mpEditor && mpEditor->GetEngine())
	{
		cSoundHandler* pSH = mpEditor->GetEngine()->GetSound()->GetSoundHandler();
		if(pSH->IsValid(mpPreviewEntry, mlPreviewEntryId))
			mpPreviewEntry->SetVolumeMul(cMath::Clamp(mfVolume, 0.0f, 2.0f));
	}
}

void cEditorWindowSoundDesigner::PlayPreviewSound(const tString& asClipFile)
{
	StopPreview();
	if(asClipFile.empty() || mpEditor == NULL || mpEditor->GetEngine() == NULL) return;

	if(!msLastAudioDir.empty() && cPlatform::FolderExists(msLastAudioDir))
		mpEditor->GetEngine()->GetResources()->AddResourceDir(msLastAudioDir, false);
	if(!msCurrentSntPath.empty())
	{
		tWString sSntDir = cString::GetFilePathW(msCurrentSntPath);
		if(!sSntDir.empty() && cPlatform::FolderExists(sSntDir))
			mpEditor->GetEngine()->GetResources()->AddResourceDir(sSntDir, false);
	}

	cSoundHandler* pSH = mpEditor->GetEngine()->GetSound()->GetSoundHandler();
	mpPreviewEntry = pSH->PlayGui(asClipFile, mbLoop, 1.0f);
	if(mpPreviewEntry)
	{
		mlPreviewEntryId = mpPreviewEntry->GetId();
		ApplyLiveVolume();
		if(mpBtnPlayStop) mpBtnPlayStop->SetText(_W("Stop Clip"));
	}
	else
	{
		SetStatus(_W("Could not locate audio clip '") + cString::To16Char(asClipFile) + _W("' in resource paths"), true);
	}
}

//--------------------------------------------------------------------

bool cEditorWindowSoundDesigner::LoadSntFile(const tWString& asFile)
{
	if(asFile.empty() || !cPlatform::FileExists(asFile)) return false;

	iXmlDocument* pDoc = mpEditor->GetEngine()->GetResources()->GetLowLevel()->CreateXmlDocument();
	if(!pDoc->CreateFromFile(asFile))
	{
		hplDelete(pDoc);
		SetStatus(_W("Failed to read .snt XML file"), true);
		return false;
	}

	ResetToDefaults();
	msCurrentSntPath = asFile;
	tWString sDir = cString::GetFilePathW(asFile);
	if(!sDir.empty() && cPlatform::FolderExists(sDir))
		msLastAudioDir = cString::AddSlashAtEndW(sDir);

	if(cXmlElement* pSounds = pDoc->GetFirstElement("SOUNDS"))
	{
		if(cXmlElement* pMain = pSounds->GetFirstElement("Main"))
		{
			cXmlNodeListIterator it = pMain->GetChildIterator();
			while(it.HasNext())
			{
				cXmlElement* pC = it.Next()->ToElement();
				tString sF = pC->GetAttributeString("File");
				if(!sF.empty()) mvMainClips.push_back(sF);
			}
		}
		if(cXmlElement* pStart = pSounds->GetFirstElement("Start"))
		{
			if(cXmlElement* pC = pStart->GetFirstElement("Sound"))
				msStartClip = pC->GetAttributeString("File");
		}
		if(cXmlElement* pStop = pSounds->GetFirstElement("Stop"))
		{
			if(cXmlElement* pC = pStop->GetFirstElement("Sound"))
				msStopClip = pC->GetAttributeString("File");
		}
	}

	if(cXmlElement* pProp = pDoc->GetFirstElement("PROPERTIES"))
	{
		mfVolume      = pProp->GetAttributeFloat("Volume", 0.7f);
		mfMinDist     = pProp->GetAttributeFloat("MinDistance", 1.5f);
		mfMaxDist     = pProp->GetAttributeFloat("MaxDistance", 14.0f);
		mbUse3D       = pProp->GetAttributeBool("Use3D", true);
		mbLoop        = pProp->GetAttributeBool("Loop", false);
		mbStream      = pProp->GetAttributeBool("Stream", false);
		mbFadeStart   = pProp->GetAttributeBool("FadeStart", false);
		mbFadeStop    = pProp->GetAttributeBool("FadeStop", false);
		mbBlockable   = pProp->GetAttributeBool("Blockable", false);
		mfBlockVolMul = pProp->GetAttributeFloat("BlockVolumeMul", 0.6f);
		mfRandom      = pProp->GetAttributeFloat("Random", 1.0f);
		mfInterval    = pProp->GetAttributeFloat("Interval", 0.0f);
		mlPriority    = pProp->GetAttributeInt("Priority", 0);
	}

	hplDelete(pDoc);
	SyncUiFromData();
	SetStatus(_W("Loaded ") + cString::GetFileNameW(asFile));
	return true;
}

bool cEditorWindowSoundDesigner::SaveSntFile(const tWString& asFile)
{
	if(asFile.empty()) return false;
	if(mvMainClips.empty())
	{
		SetStatus(_W("Add at least one Main .ogg/.wav clip before saving!"), true);
		return false;
	}

	tWString sFinalPath = asFile;
	if(cString::ToLowerCaseW(cString::GetFileExtW(sFinalPath)) != _W("snt"))
		sFinalPath = cString::SetFileExtW(sFinalPath, _W("snt"));

	iXmlDocument* pDoc = mpEditor->GetEngine()->GetResources()->GetLowLevel()->CreateXmlDocument("SOUNDENTITY");
	cXmlElement* pSounds = pDoc->CreateChildElement("SOUNDS");

	cXmlElement* pMain = pSounds->CreateChildElement("Main");
	for(size_t i = 0; i < mvMainClips.size(); ++i)
	{
		cXmlElement* pS = pMain->CreateChildElement("Sound");
		pS->SetAttributeString("File", mvMainClips[i]);
	}
	if(!msStartClip.empty())
	{
		cXmlElement* pStart = pSounds->CreateChildElement("Start");
		pStart->CreateChildElement("Sound")->SetAttributeString("File", msStartClip);
	}
	if(!msStopClip.empty())
	{
		cXmlElement* pStop = pSounds->CreateChildElement("Stop");
		pStop->CreateChildElement("Sound")->SetAttributeString("File", msStopClip);
	}

	cXmlElement* pProp = pDoc->CreateChildElement("PROPERTIES");
	pProp->SetAttributeFloat("Volume", mfVolume);
	pProp->SetAttributeFloat("MinDistance", mfMinDist);
	pProp->SetAttributeFloat("MaxDistance", mfMaxDist);
	pProp->SetAttributeFloat("Random", mfRandom);
	pProp->SetAttributeFloat("Interval", mfInterval);
	pProp->SetAttributeBool("FadeEnd", mbFadeStop);
	pProp->SetAttributeBool("FadeStop", mbFadeStop);
	pProp->SetAttributeBool("FadeStart", mbFadeStart);
	pProp->SetAttributeBool("Stream", mbStream);
	pProp->SetAttributeBool("Loop", mbLoop);
	pProp->SetAttributeBool("Use3D", mbUse3D);
	pProp->SetAttributeBool("Blockable", mbBlockable);
	pProp->SetAttributeFloat("BlockVolumeMul", mfBlockVolMul);
	pProp->SetAttributeInt("Priority", mlPriority);

	bool bOk = pDoc->SaveToFile(sFinalPath);
	hplDelete(pDoc);

	if(!bOk)
	{
		SetStatus(_W("Failed to save ") + sFinalPath, true);
		return false;
	}

	msCurrentSntPath = sFinalPath;
	tWString sDir = cString::GetFilePathW(sFinalPath);
	if(!sDir.empty() && cPlatform::FolderExists(sDir))
	{
		msLastAudioDir = cString::AddSlashAtEndW(sDir);
		mpEditor->GetEngine()->GetResources()->AddResourceDir(msLastAudioDir, false);
	}

	// Update any already-cached cSoundEntityData in-place so existing Sound entities & inspectors reflect changes live!
	if(cSoundEntityManager* pMgr = mpEditor->GetEngine()->GetResources()->GetSoundEntityManager())
	{
		pMgr->DestroyUnused(0);
		if(iResourceBase* pExisting = pMgr->GetResource(sFinalPath))
		{
			cSoundEntityData* pData = static_cast<cSoundEntityData*>(pExisting);
			pData->SetVolume(mfVolume);
			pData->SetMinDistance(mfMinDist);
			pData->SetMaxDistance(mfMaxDist);
			pData->SetRandom(mfRandom);
			pData->SetInterval(mfInterval);
			pData->SetFadeStart(mbFadeStart);
			pData->SetFadeStop(mbFadeStop);
			pData->SetStream(mbStream);
			pData->SetLoop(mbLoop);
			pData->SetUse3D(mbUse3D);
			pData->SetBlockable(mbBlockable);
			pData->SetBlockVolumeMul(mfBlockVolMul);
			pData->SetPriority(mlPriority);
		}
	}

	SyncUiFromData();
	SetStatus(_W("Saved ") + cString::GetFileNameW(sFinalPath) + _W(" successfully!"));

	if(mpOnSavedObj && mpOnSavedCb)
		mpOnSavedCb(mpOnSavedObj, mpWindow, cGuiMessageData(1));

	return true;
}

//--------------------------------------------------------------------

void cEditorWindowSoundDesigner::ApplyPreset(int alIdx)
{
	switch(alIdx)
	{
	case 0: // 3D Ambient Loop
		mfVolume = 0.55f; mfMinDist = 2.0f; mfMaxDist = 16.0f;
		mbUse3D = true; mbLoop = true; mbStream = true;
		mbFadeStart = true; mbFadeStop = true; mbBlockable = false;
		mfRandom = 1.0f; mfInterval = 0.0f; mlPriority = 0;
		break;
	case 1: // 3D One-Shot SFX
		mfVolume = 0.80f; mfMinDist = 1.5f; mfMaxDist = 14.0f;
		mbUse3D = true; mbLoop = false; mbStream = false;
		mbFadeStart = false; mbFadeStop = false; mbBlockable = true; mfBlockVolMul = 0.55f;
		mfRandom = 1.0f; mfInterval = 0.0f; mlPriority = 1;
		break;
	case 2: // 2D Scare / GUI
		mfVolume = 0.85f; mfMinDist = 1.0f; mfMaxDist = 10.0f;
		mbUse3D = false; mbLoop = false; mbStream = false;
		mbFadeStart = false; mbFadeStop = false; mbBlockable = false;
		mfRandom = 1.0f; mfInterval = 0.0f; mlPriority = 3;
		break;
	case 3: // Random Creak / Drip
		mfVolume = 0.65f; mfMinDist = 1.5f; mfMaxDist = 12.0f;
		mbUse3D = true; mbLoop = true; mbStream = false;
		mbFadeStart = false; mbFadeStop = false; mbBlockable = true; mfBlockVolMul = 0.6f;
		mfRandom = 0.5f; mfInterval = 6.0f; mlPriority = 0;
		break;
	case 4: // Streaming Drone / Music
		mfVolume = 0.50f; mfMinDist = 5.0f; mfMaxDist = 35.0f;
		mbUse3D = false; mbLoop = true; mbStream = true;
		mbFadeStart = true; mbFadeStop = true; mbBlockable = false;
		mfRandom = 1.0f; mfInterval = 0.0f; mlPriority = 2;
		break;
	}
	SyncUiFromData();
	ApplyLiveVolume();
	SetStatus(_W("Applied preset: ") + tWString(kSntPresetNames[alIdx]));
}

//--------------------------------------------------------------------
// Callbacks
//--------------------------------------------------------------------

bool cEditorWindowSoundDesigner::BtnNew_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	StopPreview();
	msCurrentSntPath.clear();
	ResetToDefaults();
	SyncUiFromData();
	SetStatus(_W("Started new .snt sound entity"));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundDesigner, BtnNew_Pressed);

bool cEditorWindowSoundDesigner::BtnOpen_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	mvPickerFiles.clear();
	cGuiPopUpFilePicker* pPicker = mpSet->CreatePopUpLoadFilePicker(mvPickerFiles, false, msLastAudioDir, false, this, kGuiCallback(PickerOpenSnt_Callback));
	if(pPicker)
		pPicker->AddCategory(_W("Sound Entities (.snt)"), _W("*.snt"));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundDesigner, BtnOpen_Pressed);

bool cEditorWindowSoundDesigner::BtnSave_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(msCurrentSntPath.empty())
		return BtnSaveAs_Pressed(apWidget, aData);
	SaveSntFile(msCurrentSntPath);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundDesigner, BtnSave_Pressed);

bool cEditorWindowSoundDesigner::BtnSaveAs_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	tWString sDefaultName = msCurrentSntPath.empty() ? _W("custom_sound.snt") : cString::GetFileNameW(msCurrentSntPath);
	if(msCurrentSntPath.empty() && !mvMainClips.empty())
		sDefaultName = cString::SetFileExtW(cString::To16Char(mvMainClips[0]), _W("snt"));
	msPickerSaveFile = sDefaultName;
	mpSet->CreatePopUpSaveFilePicker(msPickerSaveFile, _W("Sound Entity (.snt)"), _W("*.snt"), msLastAudioDir, false, this, kGuiCallback(PickerSaveSnt_Callback));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundDesigner, BtnSaveAs_Pressed);

bool cEditorWindowSoundDesigner::BtnApplyPreset_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpCmbPreset)
	{
		int lSel = mpCmbPreset->GetSelectedItem();
		if(lSel >= 0 && lSel < kSntPresetCount)
			ApplyPreset(lSel);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundDesigner, BtnApplyPreset_Pressed);

bool cEditorWindowSoundDesigner::BtnAddMain_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	mlClipTargetSlot = 0;
	mvPickerFiles.clear();
	cGuiPopUpFilePicker* pPicker = mpSet->CreatePopUpLoadFilePicker(mvPickerFiles, false, msLastAudioDir, false, this, kGuiCallback(PickerAudioClip_Callback));
	if(pPicker)
	{
		int lCat = pPicker->AddCategory(_W("Audio Clips (.ogg, .wav)"), _W("*.ogg"));
		pPicker->AddFilter(lCat, _W("*.wav"));
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundDesigner, BtnAddMain_Pressed);

bool cEditorWindowSoundDesigner::BtnRemMain_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpLstMainClips == NULL) return true;
	int lSel = mpLstMainClips->GetSelectedItem();
	if(lSel >= 0 && lSel < (int)mvMainClips.size())
	{
		mvMainClips.erase(mvMainClips.begin() + lSel);
		RebuildMainList();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundDesigner, BtnRemMain_Pressed);

bool cEditorWindowSoundDesigner::BtnPlayStop_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpPreviewEntry != NULL)
	{
		StopPreview();
		return true;
	}
	if(mvMainClips.empty())
	{
		SetStatus(_W("Add a Main audio clip first to audition!"), true);
		return true;
	}
	int lSel = mpLstMainClips ? mpLstMainClips->GetSelectedItem() : 0;
	if(lSel < 0 || lSel >= (int)mvMainClips.size()) lSel = 0;
	PlayPreviewSound(mvMainClips[lSel]);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundDesigner, BtnPlayStop_Pressed);

bool cEditorWindowSoundDesigner::MainList_DblClick(iWidget* apWidget, const cGuiMessageData& aData)
{
	int lSel = mpLstMainClips ? mpLstMainClips->GetSelectedItem() : -1;
	if(lSel >= 0 && lSel < (int)mvMainClips.size())
		PlayPreviewSound(mvMainClips[lSel]);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundDesigner, MainList_DblClick);

bool cEditorWindowSoundDesigner::BtnBrowseStart_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	mlClipTargetSlot = 1;
	mvPickerFiles.clear();
	cGuiPopUpFilePicker* pPicker = mpSet->CreatePopUpLoadFilePicker(mvPickerFiles, false, msLastAudioDir, false, this, kGuiCallback(PickerAudioClip_Callback));
	if(pPicker)
	{
		int lCat = pPicker->AddCategory(_W("Audio Clips (.ogg, .wav)"), _W("*.ogg"));
		pPicker->AddFilter(lCat, _W("*.wav"));
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundDesigner, BtnBrowseStart_Pressed);

bool cEditorWindowSoundDesigner::BtnClearStart_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	msStartClip.clear();
	if(mpTxtStartClip) mpTxtStartClip->SetText(_W(""));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundDesigner, BtnClearStart_Pressed);

bool cEditorWindowSoundDesigner::BtnBrowseStop_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	mlClipTargetSlot = 2;
	mvPickerFiles.clear();
	cGuiPopUpFilePicker* pPicker = mpSet->CreatePopUpLoadFilePicker(mvPickerFiles, false, msLastAudioDir, false, this, kGuiCallback(PickerAudioClip_Callback));
	if(pPicker)
	{
		int lCat = pPicker->AddCategory(_W("Audio Clips (.ogg, .wav)"), _W("*.ogg"));
		pPicker->AddFilter(lCat, _W("*.wav"));
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundDesigner, BtnBrowseStop_Pressed);

bool cEditorWindowSoundDesigner::BtnClearStop_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	msStopClip.clear();
	if(mpTxtStopClip) mpTxtStopClip->SetText(_W(""));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundDesigner, BtnClearStop_Pressed);

bool cEditorWindowSoundDesigner::PickerOpenSnt_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal == 1 && !mvPickerFiles.empty())
		LoadSntFile(mvPickerFiles[0]);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundDesigner, PickerOpenSnt_Callback);

bool cEditorWindowSoundDesigner::PickerSaveSnt_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal == 1 && !msPickerSaveFile.empty())
		SaveSntFile(msPickerSaveFile);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundDesigner, PickerSaveSnt_Callback);

bool cEditorWindowSoundDesigner::PickerAudioClip_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal != 1 || mvPickerFiles.empty()) return true;

	tWString sFull = mvPickerFiles[0];
	tWString sDir = cString::GetFilePathW(sFull);
	if(!sDir.empty() && cPlatform::FolderExists(sDir))
	{
		msLastAudioDir = cString::AddSlashAtEndW(sDir);
		mpEditor->GetEngine()->GetResources()->AddResourceDir(msLastAudioDir, false);
	}
	// HPL2 .snt stores just the clip filename (resolved via resource dirs!)
	tString sClipName = cString::To8Char(cString::GetFileNameW(sFull));

	if(mlClipTargetSlot == 0)
	{
		mvMainClips.push_back(sClipName);
		RebuildMainList();
		if(mpLstMainClips) mpLstMainClips->SetSelectedItem((int)mvMainClips.size() - 1, false, true);
		PlayPreviewSound(sClipName);
	}
	else if(mlClipTargetSlot == 1)
	{
		msStartClip = sClipName;
		if(mpTxtStartClip) mpTxtStartClip->SetText(cString::To16Char(msStartClip));
	}
	else if(mlClipTargetSlot == 2)
	{
		msStopClip = sClipName;
		if(mpTxtStopClip) mpTxtStopClip->SetText(cString::To16Char(msStopClip));
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundDesigner, PickerAudioClip_Callback);

void cEditorWindowSoundDesigner::UpdateFaderFromMouse(float afGlobalX)
{
	if(mpVolFaderFrame == NULL) return;
	cVector3f vP = mpVolFaderFrame->GetGlobalPosition();
	cVector2f vS = mpVolFaderFrame->GetSize();
	float fPad = 5.0f;
	float fTrackW = cMath::Max(1.0f, vS.x - fPad * 2.0f);
	float fNorm = cMath::Clamp((afGlobalX - (vP.x + fPad)) / fTrackW, 0.0f, 1.0f);
	mfVolume = floorf(fNorm * 100.0f + 0.5f) * 0.01f;
	if(mpInpVolume) mpInpVolume->SetValue(mfVolume, false);
	UpdateVolumeLabel();
	ApplyLiveVolume();
}

bool cEditorWindowSoundDesigner::VolFader_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpVolFaderFrame == NULL || mpWhiteGfx == NULL) return true;
	cVector3f vP = mpVolFaderFrame->GetGlobalPosition();
	cVector2f vS = mpVolFaderFrame->GetSize();
	float fZ = vP.z + 0.2f;

	float fClamped = cMath::Clamp(mfVolume, 0.0f, 1.0f);
	float fPad = 5.0f;
	float fTrackX = vP.x + fPad;
	float fTrackW = vS.x - fPad * 2.0f;
	float fTrackH = 7.0f;
	float fTrackY = vP.y + (vS.y - fTrackH) * 0.5f;

	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fTrackX - 1.0f, fTrackY - 1.0f, fZ), cVector2f(fTrackW + 2.0f, fTrackH + 2.0f), cColor(0.28f, 0.32f, 0.40f, 0.90f));
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fTrackX, fTrackY, fZ + 0.04f), cVector2f(fTrackW, fTrackH), cColor(0.09f, 0.11f, 0.15f, 1.0f));

	for(int t = 1; t <= 3; ++t)
	{
		float fTX = fTrackX + fTrackW * (0.25f * (float)t);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fTX, fTrackY - 2.0f, fZ + 0.06f), cVector2f(1.0f, fTrackH + 4.0f), cColor(0.45f, 0.50f, 0.60f, 0.35f));
	}

	float fFillW = fTrackW * fClamped;
	cColor colFill = (fClamped < 0.68f) ? cColor(0.16f, 0.78f, 0.52f, 1.0f)
				   : (fClamped < 0.88f) ? cColor(0.96f, 0.68f, 0.16f, 1.0f)
										: cColor(0.92f, 0.30f, 0.34f, 1.0f);
	if(fFillW > 0.5f)
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fTrackX, fTrackY, fZ + 0.10f), cVector2f(fFillW, fTrackH), colFill);

	float fThumbX = fTrackX + fFillW - 4.0f;
	float fThumbY = vP.y + 2.0f;
	float fThumbH = vS.y - 4.0f;
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fThumbX - 1.0f, fThumbY - 1.0f, fZ + 0.18f), cVector2f(10.0f, fThumbH + 2.0f), cColor(0.05f, 0.07f, 0.10f, 0.95f));
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fThumbX, fThumbY, fZ + 0.22f), cVector2f(8.0f, fThumbH),
		mbDraggingVol ? cColor(1.0f, 1.0f, 1.0f, 1.0f) : cColor(0.88f, 0.92f, 0.98f, 1.0f));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundDesigner, VolFader_OnDraw);

bool cEditorWindowSoundDesigner::VolFader_MouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if((aData.mlVal & eGuiMouseButton_Left) == 0) return false;
	mbDraggingVol = true;
	UpdateFaderFromMouse(aData.mvPos.x);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundDesigner, VolFader_MouseDown);

bool cEditorWindowSoundDesigner::VolFader_MouseMove(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbDraggingVol) UpdateFaderFromMouse(aData.mvPos.x);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundDesigner, VolFader_MouseMove);

bool cEditorWindowSoundDesigner::VolFader_MouseUp(iWidget* apWidget, const cGuiMessageData& aData)
{
	mbDraggingVol = false;
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundDesigner, VolFader_MouseUp);

bool cEditorWindowSoundDesigner::WindowSpecificInputCallback(iEditorInput* apInput)
{
	if(apInput == mpInpVolume)
	{
		mfVolume = mpInpVolume->GetValue();
		UpdateVolumeLabel();
		ApplyLiveVolume();
	}
	else if(apInput == mpInpDistance)
	{
		cVector2f v = mpInpDistance->GetValue();
		mfMinDist = v.x;
		mfMaxDist = v.y;
	}
	else if(apInput == mpInpUse3D)     mbUse3D = mpInpUse3D->GetValue();
	else if(apInput == mpInpLoop)      mbLoop = mpInpLoop->GetValue();
	else if(apInput == mpInpStream)    mbStream = mpInpStream->GetValue();
	else if(apInput == mpInpFadeStart) mbFadeStart = mpInpFadeStart->GetValue();
	else if(apInput == mpInpFadeStop)  mbFadeStop = mpInpFadeStop->GetValue();
	else if(apInput == mpInpBlockable) mbBlockable = mpInpBlockable->GetValue();
	else if(apInput == mpInpBlockMul)  mfBlockVolMul = mpInpBlockMul->GetValue();
	else if(apInput == mpInpRandom)    mfRandom = mpInpRandom->GetValue();
	else if(apInput == mpInpInterval)  mfInterval = mpInpInterval->GetValue();
	else if(apInput == mpInpPriority)  mlPriority = (int)mpInpPriority->GetValue();
	return true;
}

//--------------------------------------------------------------------
