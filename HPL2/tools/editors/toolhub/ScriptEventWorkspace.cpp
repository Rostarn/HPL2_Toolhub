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

#include "ScriptEventWorkspace.h"
#include "ToolhubTheme.h"
#include "../common/EditorKeybindings.h"
#include "../common/EditorWorld.h"
#include "../common/EditorWindowViewport.h"
#include "../common/EntityWrapper.h"
#include "../common/EntityWrapperArea.h"
#include "../common/EntityWrapperEntity.h"
#include "../common/EntityWrapperLight.h"
#include "../common/EngineEntity.h"

#include <vorbis/vorbisfile.h>

#if USE_SDL2
#include "SDL2/SDL.h"
#endif

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace
{
	static const float kTopBarH = 36.0f;
	static const float kLeftW = 216.0f;
	static const float kRightW = 258.0f;
	static const float kPreviewH = 216.0f;
	static const float kRulerH = 26.0f;
	static const float kLaneHeaderW = 92.0f;
	static const float kLaneH = 48.0f;
	static const float kLaneGap = 2.0f;
	static const float kLaneStride = kLaneH + kLaneGap;
	static const float kVScrollW = 14.0f;
	static const float kHScrollH = 14.0f;
	static const int   kWaveformBins = 96;

	static tWString FormatFloatCompactW(float afVal)
	{
		char buf[48];
		snprintf(buf, sizeof(buf), "%.2f", afVal);
		tString s(buf);
		if(s.find('.') != tString::npos)
		{
			while(!s.empty() && s[s.size() - 1] == '0') s.erase(s.size() - 1);
			if(!s.empty() && s[s.size() - 1] == '.') s.erase(s.size() - 1);
		}
		if(s.empty() || s == "-0") s = "0";
		return cString::To16Char(s);
	}

	static tWString FormatTimecodeW(float afSec)
	{
		if(afSec < 0.0f) afSec = 0.0f;
		int lMins = (int)(afSec / 60.0f);
		float fRem = afSec - lMins * 60.0f;
		char buf[48];
		snprintf(buf, sizeof(buf), "%02d:%05.2f", lMins, fRem);
		return cString::To16Char(buf);
	}

	static tWString FitTextToWidth(iFontData* apFont, const tWString& asText, const cVector2f& avFontSize, float afMaxW)
	{
		if(apFont == NULL || afMaxW <= 12.0f) return _W("");
		if(apFont->GetLength(avFontSize, asText.c_str()) <= afMaxW)
			return asText;
		const tWString sEllip = _W("..");
		float fEllipW = apFont->GetLength(avFontSize, sEllip.c_str());
		tWString sOut = asText;
		while(!sOut.empty() && apFont->GetLength(avFontSize, sOut.c_str()) + fEllipW > afMaxW)
			sOut.erase(sOut.size() - 1);
		return sOut.empty() ? _W("") : (sOut + sEllip);
	}

	static cColor BlendCol(const cColor& a, const cColor& b, float t)
	{
		return cColor(
			a.r + (b.r - a.r) * t,
			a.g + (b.g - a.g) * t,
			a.b + (b.b - a.b) * t,
			a.a + (b.a - a.a) * t);
	}

	static tWString FindStoryLangPathFromScript(const tWString& asScriptPath)
	{
		if(asScriptPath.empty()) return _W("");
		tWString sNorm = cString::ReplaceCharToW(asScriptPath, _W("\\"), _W("/"));
		tWString sDir = cString::GetFilePathW(sNorm);
		// Walk up up to 3 parent folders looking for extra_english.lang or custom_story_settings.cfg
		for(int i = 0; i < 4 && !sDir.empty(); ++i)
		{
			tWString sSlash = cString::AddSlashAtEndW(sDir);
			if(cPlatform::FileExists(sSlash + _W("extra_english.lang")) ||
			   cPlatform::FileExists(sSlash + _W("custom_story_settings.cfg")))
			{
				return sSlash + _W("extra_english.lang");
			}
			while(sDir.size() > 1 && sDir[sDir.size() - 1] == L'/') sDir.erase(sDir.size() - 1);
			size_t lPos = sDir.find_last_of(L'/');
			if(lPos == tWString::npos || lPos == 0) break;
			sDir = sDir.substr(0, lPos);
		}
		return _W("");
	}
}

//--------------------------------------------------------------------
// Constructor / Destructor
//--------------------------------------------------------------------

cScriptEventWorkspace::cScriptEventWorkspace(cScriptEditorWindow* apOwner, iEditorBase* apEditor, cGuiSet* apSet, cWidgetFrame* apParent)
{
	mpOwner = apOwner;
	mpEditor = apEditor;
	mpSet = apSet;
	mpParent = apParent;

	mpWhiteGfx = NULL;
	mpUiFont = NULL;
	mpCodeFont = NULL;

	mbVisible = false;
	mbSyncingUI = false;
	mlActiveSeqIdx = -1;
	mlSelectedClipId = -1;
	mlPaletteTrackFilter = -1;

	mfPlayheadTime = 0.0f;
	mbPlaying = false;
	mbLoopPlayback = false;
	mbSnapEnabled = true;
	mlSnapPresetIdx = 0;
	mfSnapStep = 0.25f;
	mfPixelsPerSec = 90.0f;
	mfScrollTime = 0.0f;
	mfScrollLaneY = 0.0f;
	mfMagneticSnapLineTime = -1.0f;

	mDragMode = eDragMode_None;
	mlDragClipId = -1;
	mlDragEnvPtIdx = -1;
	mlHoverEnvClipId = -1;
	mlHoverEnvPtIdx = -1;
	mfDragStartMouseX = 0.0f;
	mfDragStartMouseY = 0.0f;
	mfDragOrigTime = 0.0f;
	mfDragOrigDuration = 0.0f;
	mlDragOrigLane = 0;
	mfDragOrigScrollTime = 0.0f;
	mfDragOrigScrollLaneY = 0.0f;
	mbDragChanged = false;

	mbPaletteDragPending = false;
	mbPaletteDragging = false;
	mPaletteDragType = eEventClip_PlaySound;
	mvPaletteDragStart = 0;
	mvPaletteDragCur = 0;

	mpModCallbackObj = NULL;
	mpModCallback = NULL;

	mbLive3DEnabled = true;
	mbLive3DLanternOn = false;
	mbSavedLevelFullbright = false;
	mpLive3DTex = NULL;
	mpLive3DDepth = NULL;
	mpLive3DFB = NULL;
	mpLive3DCam = NULL;
	mpLive3DViewport = NULL;
	mpLive3DGfx = NULL;
	mpLive3DWorld = NULL;
	mpLive3DLanternLight = NULL;
	mfLive3DAmbientTime = 0.0f;
	mpBtnLive3D = NULL;
	mpBtnLantern = NULL;
	mPickerColor = cColor(1, 0.85f, 0.65f, 1);

	mpRoot = NULL;
	mpTopBar = NULL; mpTopBarDiv = NULL;
	mpLblSeq = NULL; mpCmbSeq = NULL;
	mpBtnNewSeq = NULL; mpCmbTemplate = NULL; mpBtnAddTemplate = NULL; mpBtnDelSeq = NULL;
	mpBtnPlayPause = NULL; mpBtnStop = NULL; mpBtnLoop = NULL; mpLblTimecode = NULL;
	mpBtnSplit = NULL; mpBtnSnap = NULL; mpBtnZoomOut = NULL; mpBtnZoomIn = NULL; mpBtnFit = NULL;
	mpBtnSyncLang = NULL; mpBtnCopyCall = NULL;

	mpLeftPanel = NULL; mpLeftDiv = NULL;
	mpLblPaletteTitle = NULL;
	for(int i = 0; i < 5; ++i) mpBtnPalFilter[i] = NULL;
	mpLstPalette = NULL; mpBtnAddClip = NULL;
	mpSeqSettingsFrame = NULL; mpLblSeqSetTitle = NULL;
	mpLblSeqName = NULL; mpTxtSeqName = NULL;
	mpLblSeqTrigger = NULL; mpCmbSeqTrigger = NULL;
	mpLblSeqArea = NULL; mpCmbSeqArea = NULL; mpChkSeqOnce = NULL; mpChkSeqReturnPlayer = NULL;

	mpPreviewCanvas = NULL; mpPreviewDiv = NULL; mpTimelineCanvas = NULL; mpVScrollBar = NULL; mpHScrollBar = NULL;

	mpRightPanel = NULL; mpRightDiv = NULL;
	mpLblInspTitle = NULL; mpLblInspEmpty = NULL;
	mpLblClipLabel = NULL; mpTxtClipLabel = NULL;
	mpLblClipStart = NULL; mpTxtClipStart = NULL;
	mpLblClipDur = NULL; mpTxtClipDur = NULL;
	mpLblTarget = NULL; mpCmbTarget = NULL;
	mpLblFromArea = NULL; mpCmbFromArea = NULL;
	mpLblLookTarget = NULL; mpCmbLookTarget = NULL;
	mpLblFile = NULL; mpTxtFile = NULL; mpBtnBrowseFile = NULL; mpBtnTestSound = NULL;
	mpLblTextCat = NULL; mpTxtTextCat = NULL;
	mpLblTextEntry = NULL; mpTxtTextEntry = NULL;
	mpLblTextBody = NULL; mpTxtTextBody = NULL;
	mpLblVal1 = NULL; mpTxtVal1 = NULL;
	mpLblVal2 = NULL; mpTxtVal2 = NULL;
	mpLblVal3 = NULL; mpTxtVal3 = NULL;
	mpChkFlag1 = NULL; mpChkFlag2 = NULL;
	mpLblColor = NULL; mpFrmColorBorder = NULL; mpFrmColorSwatch = NULL; mpBtnPickColor = NULL;
	mpBtnDupClip = NULL; mpBtnDelClip = NULL;
	mpHpsPreviewFrame = NULL; mpLblHpsPreviewTitle = NULL; mpLblHpsPreviewBody = NULL;
}

cScriptEventWorkspace::~cScriptEventWorkspace()
{
	StopAllPreviewAudio();
	DestroyLive3DPreviewResources();
	if(mpRoot && mpSet)
	{
		mpSet->DestroyWidget(mpRoot, true);
		mpRoot = NULL;
	}
}

//--------------------------------------------------------------------
// Init & Layout
//--------------------------------------------------------------------

void cScriptEventWorkspace::Init(cGuiGfxElement* apWhiteGfx, iFontData* apUiFont, iFontData* apCodeFont)
{
	mpWhiteGfx = apWhiteGfx;
	mpUiFont = apUiFont;
	mpCodeFont = apCodeFont;

	mpRoot = mpSet->CreateWidgetFrame(cVector3f(0, 0, 1.5f), cVector2f(800, 500), false, mpParent);
	mpRoot->SetDrawBackground(true);
	mpRoot->SetVisible(false);
	mpRoot->SetEnabled(false);
	mpRoot->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(Root_OnDraw));

	cEngine* pEng = mpEditor ? mpEditor->GetEngine() : NULL;
	auto SetBtnIcon = [pEng](cWidgetButton* apBtn, const char* asIcon)
	{
		if(apBtn == NULL || pEng == NULL) return;
		if(cGuiGfxElement* pGfx = cToolhubTheme::LoadHiDpiIcon(pEng, asIcon, cVector2f(13.0f, 13.0f)))
			apBtn->SetImage(pGfx, false);
	};

	// ================================================================
	// Top Bar
	// ================================================================
	mpTopBar = mpSet->CreateWidgetFrame(cVector3f(0, 0, 2.0f), cVector2f(800, kTopBarH), false, mpRoot);
	mpTopBar->SetDrawBackground(true);

	mpTopBarDiv = mpSet->CreateWidgetFrame(cVector3f(0, kTopBarH - 1.0f, 2.5f), cVector2f(800, 1.0f), false, mpTopBar);
	mpTopBarDiv->SetDrawBackground(true);

	float x = 8.0f;
	mpLblSeq = mpSet->CreateWidgetLabel(cVector3f(x, 10.0f, 1.0f), cVector2f(42.0f, 16.0f), _W("Event:"), mpTopBar);
	x += 43.0f;

	mpCmbSeq = mpSet->CreateWidgetComboBox(cVector3f(x, 6.0f, 1.0f), cVector2f(130.0f, 24.0f), _W(""), mpTopBar);
	mpCmbSeq->SetMaxShownItems(10);
	mpCmbSeq->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(SeqCombo_Changed));
	x += 134.0f;

	mpBtnNewSeq = mpSet->CreateWidgetButton(cVector3f(x, 6.0f, 1.0f), cVector2f(50.0f, 24.0f), _W("+ New"), mpTopBar);
	mpBtnNewSeq->SetToolTip(_W("Create a new empty Event timeline"));
	mpBtnNewSeq->SetToolTipEnabled(true);
	mpBtnNewSeq->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnNewSeq_Pressed));
	x += 54.0f;

	mpCmbTemplate = mpSet->CreateWidgetComboBox(cVector3f(x, 6.0f, 1.0f), cVector2f(132.0f, 24.0f), _W(""), mpTopBar);
	for(int i = 0; i < (int)eEventTemplate_LastEnum; ++i)
		mpCmbTemplate->AddItem(cString::To16Char(cScriptEventProject::GetTemplateName((eEventTemplate)i)));
	mpCmbTemplate->SetSelectedItem(0, false, false);
	x += 136.0f;

	mpBtnAddTemplate = mpSet->CreateWidgetButton(cVector3f(x, 6.0f, 1.0f), cVector2f(78.0f, 24.0f), _W("+ Preset"), mpTopBar);
	SetBtnIcon(mpBtnAddTemplate, "ui_wand");
	mpBtnAddTemplate->SetToolTip(_W("Create a ready-to-edit event sequence from the selected horror template"));
	mpBtnAddTemplate->SetToolTipEnabled(true);
	mpBtnAddTemplate->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnAddTemplate_Pressed));
	x += 82.0f;

	mpBtnDelSeq = mpSet->CreateWidgetButton(cVector3f(x, 6.0f, 1.0f), cVector2f(36.0f, 24.0f), _W("Del"), mpTopBar);
	mpBtnDelSeq->SetToolTip(_W("Delete the current Event sequence"));
	mpBtnDelSeq->SetToolTipEnabled(true);
	mpBtnDelSeq->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnDelSeq_Pressed));
	x += 44.0f;

	mpBtnPlayPause = mpSet->CreateWidgetButton(cVector3f(x, 6.0f, 1.0f), cVector2f(54.0f, 24.0f), _W("Play"), mpTopBar);
	mpBtnPlayPause->SetToolTip(_W("Play / Pause live timeline preview with audio (Space)"));
	mpBtnPlayPause->SetToolTipEnabled(true);
	mpBtnPlayPause->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnPlayPause_Pressed));
	x += 57.0f;

	mpBtnStop = mpSet->CreateWidgetButton(cVector3f(x, 6.0f, 1.0f), cVector2f(44.0f, 24.0f), _W("Stop"), mpTopBar);
	mpBtnStop->SetToolTip(_W("Stop playback and rewind playhead to 0.00s (Home)"));
	mpBtnStop->SetToolTipEnabled(true);
	mpBtnStop->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnStop_Pressed));
	x += 47.0f;

	mpBtnLoop = mpSet->CreateWidgetButton(cVector3f(x, 6.0f, 1.0f), cVector2f(44.0f, 24.0f), _W("Loop"), mpTopBar, true);
	mpBtnLoop->SetPressed(false, false);
	mpBtnLoop->SetToolTip(_W("Loop sequence playback continuously (L)"));
	mpBtnLoop->SetToolTipEnabled(true);
	mpBtnLoop->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnLoop_Pressed));
	x += 50.0f;

	mpLblTimecode = mpSet->CreateWidgetLabel(cVector3f(x, 10.0f, 1.0f), cVector2f(106.0f, 16.0f), _W("00:00.00 / 00:08.00"), mpTopBar);
	mpLblTimecode->SetDefaultFontSize(cVector2f(11.0f, 11.0f));
	x += 110.0f;

	mpBtnSplit = mpSet->CreateWidgetButton(cVector3f(x, 6.0f, 1.0f), cVector2f(44.0f, 24.0f), _W("Split"), mpTopBar);
	mpBtnSplit->SetToolTip(_W("Split selected clip cleanly at the playhead (S)"));
	mpBtnSplit->SetToolTipEnabled(true);
	mpBtnSplit->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnSplit_Pressed));
	x += 48.0f;

	mpBtnSnap = mpSet->CreateWidgetButton(cVector3f(x, 6.0f, 1.0f), cVector2f(74.0f, 24.0f), _W("Snap 0.25"), mpTopBar);
	mpBtnSnap->SetToolTip(_W("Cycle snap grid: 0.25s -> 0.50s -> 1.00s -> 0.10s -> Off"));
	mpBtnSnap->SetToolTipEnabled(true);
	mpBtnSnap->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnSnap_Pressed));
	x += 78.0f;

	mpBtnZoomOut = mpSet->CreateWidgetButton(cVector3f(x, 6.0f, 1.0f), cVector2f(22.0f, 24.0f), _W("-"), mpTopBar);
	mpBtnZoomOut->SetToolTip(_W("Zoom out timeline (Ctrl + Scroll Down)"));
	mpBtnZoomOut->SetToolTipEnabled(true);
	mpBtnZoomOut->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnZoomOut_Pressed));
	x += 24.0f;

	mpBtnZoomIn = mpSet->CreateWidgetButton(cVector3f(x, 6.0f, 1.0f), cVector2f(22.0f, 24.0f), _W("+"), mpTopBar);
	mpBtnZoomIn->SetToolTip(_W("Zoom in timeline (Ctrl + Scroll Up)"));
	mpBtnZoomIn->SetToolTipEnabled(true);
	mpBtnZoomIn->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnZoomIn_Pressed));
	x += 24.0f;

	mpBtnFit = mpSet->CreateWidgetButton(cVector3f(x, 6.0f, 1.0f), cVector2f(32.0f, 24.0f), _W("Fit"), mpTopBar);
	mpBtnFit->SetToolTip(_W("Zoom & scroll to fit entire event sequence on screen (F)"));
	mpBtnFit->SetToolTipEnabled(true);
	mpBtnFit->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnFit_Pressed));
	x += 36.0f;

	mpBtnLive3D = mpSet->CreateWidgetButton(cVector3f(x, 6.0f, 1.0f), cVector2f(58.0f, 24.0f), _W("3D Live"), mpTopBar, true);
	mpBtnLive3D->SetPressed(mbLive3DEnabled, false);
	mpBtnLive3D->SetToolTip(_W("Render live 3D footage of the open Level Editor map inside the Event Creator preview monitor"));
	mpBtnLive3D->SetToolTipEnabled(true);
	mpBtnLive3D->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnLive3D_Pressed));
	x += 62.0f;

	mpBtnLantern = mpSet->CreateWidgetButton(cVector3f(x, 6.0f, 1.0f), cVector2f(58.0f, 24.0f), _W("Lantern"), mpTopBar, true);
	mpBtnLantern->SetPressed(mbLive3DLanternOn, false);
	mpBtnLantern->SetToolTip(_W("Toggle a flickering Amnesia player lantern attached to the Live 3D preview camera (not saved to map)"));
	mpBtnLantern->SetToolTipEnabled(true);
	mpBtnLantern->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnLantern_Pressed));

	// Right-aligned buttons (positioned dynamically in UpdateInnerLayout)
	mpBtnSyncLang = mpSet->CreateWidgetButton(cVector3f(0, 6.0f, 1.0f), cVector2f(92.0f, 24.0f), _W("Sync .lang"), mpTopBar);
	SetBtnIcon(mpBtnSyncLang, "ui_sync");
	mpBtnSyncLang->SetToolTip(_W("Write all Event Creator subtitle & voice text entries into your story's extra_english.lang"));
	mpBtnSyncLang->SetToolTipEnabled(true);
	mpBtnSyncLang->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnSyncLang_Pressed));

	mpBtnCopyCall = mpSet->CreateWidgetButton(cVector3f(0, 6.0f, 1.0f), cVector2f(88.0f, 24.0f), _W("Copy Call"), mpTopBar);
	SetBtnIcon(mpBtnCopyCall, "ui_copy");
	mpBtnCopyCall->SetToolTip(_W("Copy StartEvent_<Name>(); to clipboard so you can call it from anywhere in your .hps"));
	mpBtnCopyCall->SetToolTipEnabled(true);
	mpBtnCopyCall->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnCopyCall_Pressed));

	// ================================================================
	// Left Column: Event Action Palette & Sequence Trigger
	// ================================================================
	mpLeftPanel = mpSet->CreateWidgetFrame(cVector3f(0, kTopBarH, 1.5f), cVector2f(kLeftW, 400), false, mpRoot);
	mpLeftPanel->SetDrawBackground(true);

	mpLeftDiv = mpSet->CreateWidgetFrame(cVector3f(kLeftW - 1.0f, 0, 2.0f), cVector2f(1.0f, 400), false, mpLeftPanel);
	mpLeftDiv->SetDrawBackground(true);

	mpLblPaletteTitle = mpSet->CreateWidgetLabel(cVector3f(10, 8, 1), cVector2f(kLeftW - 20, 16), _W("EVENT ACTIONS"), mpLeftPanel);
	mpLblPaletteTitle->SetDefaultFontSize(cVector2f(12.0f, 12.0f));

	static const wchar_t* kFilterLbls[5] = { L"All", L"Cam", L"Sfx", L"Txt", L"Wld" };
	float fFiltW = (kLeftW - 20.0f - 8.0f) / 5.0f;
	for(int i = 0; i < 5; ++i)
	{
		mpBtnPalFilter[i] = mpSet->CreateWidgetButton(
			cVector3f(10.0f + i * (fFiltW + 2.0f), 28.0f, 1.0f),
			cVector2f(fFiltW, 20.0f),
			kFilterLbls[i],
			mpLeftPanel,
			true);
		mpBtnPalFilter[i]->SetDefaultFontSize(cVector2f(10.0f, 10.0f));
		mpBtnPalFilter[i]->SetUserValue(i - 1); // -1 = All, 0..3 = track
		mpBtnPalFilter[i]->SetPressed(i == 0, false);
		mpBtnPalFilter[i]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(PaletteFilter_Pressed));
	}

	mpLstPalette = mpSet->CreateWidgetListBox(cVector3f(10, 54, 1), cVector2f(kLeftW - 20, 200), mpLeftPanel);
	mpLstPalette->SetBackgroundZ(0.001f);
	mpLstPalette->SetDefaultFontSize(cVector2f(11.5f, 11.5f));
	mpLstPalette->SetToolTip(_W("Drag any action directly onto the timeline, or double-click to insert at playhead"));
	mpLstPalette->SetToolTipEnabled(true);
	mpLstPalette->AddCallback(eGuiMessage_SelectionDoubleClick, this, kGuiCallback(PaletteList_DoubleClick));
	mpLstPalette->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(PaletteList_MouseDown));
	mpLstPalette->AddCallback(eGuiMessage_MouseMove, this, kGuiCallback(PaletteList_MouseMove));
	mpLstPalette->AddCallback(eGuiMessage_MouseUp, this, kGuiCallback(PaletteList_MouseUp));

	mpBtnAddClip = mpSet->CreateWidgetButton(cVector3f(10, 260, 1), cVector2f(kLeftW - 20, 25), _W("+ Add at Playhead"), mpLeftPanel);
	SetBtnIcon(mpBtnAddClip, "ui_insert");
	mpBtnAddClip->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnAddClip_Pressed));

	// Sequence Trigger settings box at bottom of Left Column
	mpSeqSettingsFrame = mpSet->CreateWidgetFrame(cVector3f(8, 294, 1), cVector2f(kLeftW - 16, 152), true, mpLeftPanel);
	mpSeqSettingsFrame->SetDrawBackground(true);

	mpLblSeqSetTitle = mpSet->CreateWidgetLabel(cVector3f(8, 6, 1), cVector2f(kLeftW - 32, 16), _W("SEQUENCE TRIGGER"), mpSeqSettingsFrame);
	mpLblSeqSetTitle->SetDefaultFontSize(cVector2f(11.5f, 11.5f));

	mpLblSeqName = mpSet->CreateWidgetLabel(cVector3f(8, 28, 1), cVector2f(54, 16), _W("Name:"), mpSeqSettingsFrame);
	mpTxtSeqName = mpSet->CreateWidgetTextBox(cVector3f(62, 25, 1), cVector2f(kLeftW - 86, 22), _W(""), mpSeqSettingsFrame);
	mpTxtSeqName->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(SeqSettings_Changed));
	mpTxtSeqName->AddCallback(eGuiMessage_LostFocus, this, kGuiCallback(SeqSettings_Changed));

	mpLblSeqTrigger = mpSet->CreateWidgetLabel(cVector3f(8, 56, 1), cVector2f(54, 16), _W("Trigger:"), mpSeqSettingsFrame);
	mpCmbSeqTrigger = mpSet->CreateWidgetComboBox(cVector3f(62, 53, 1), cVector2f(kLeftW - 86, 22), _W(""), mpSeqSettingsFrame);
	mpCmbSeqTrigger->AddItem(_W("Manual Call"));
	mpCmbSeqTrigger->AddItem(_W("On Map Start"));
	mpCmbSeqTrigger->AddItem(_W("Collide Area"));
	mpCmbSeqTrigger->AddItem(_W("Pickup Item"));
	mpCmbSeqTrigger->AddItem(_W("Interact Entity"));
	mpCmbSeqTrigger->AddItem(_W("Look At Entity"));
	mpCmbSeqTrigger->SetMaxShownItems(6);
	mpCmbSeqTrigger->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(SeqSettings_Changed));

	mpLblSeqArea = mpSet->CreateWidgetLabel(cVector3f(8, 84, 1), cVector2f(54, 16), _W("Area:"), mpSeqSettingsFrame);
	mpCmbSeqArea = mpSet->CreateWidgetComboBox(cVector3f(62, 81, 1), cVector2f(kLeftW - 86, 22), _W(""), mpSeqSettingsFrame);
	mpCmbSeqArea->SetCanEdit(true);
	mpCmbSeqArea->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(SeqSettings_Changed));
	mpCmbSeqArea->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(SeqSettings_Changed));
	mpCmbSeqArea->AddCallback(eGuiMessage_LostFocus, this, kGuiCallback(SeqSettings_Changed));

	mpChkSeqOnce = mpSet->CreateWidgetCheckBox(cVector3f(8, 110, 1), cVector2f(kLeftW - 32, 20), _W("Trigger only once"), mpSeqSettingsFrame);
	mpChkSeqOnce->SetChecked(true, false);
	mpChkSeqOnce->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(SeqSettings_Changed));

	mpChkSeqReturnPlayer = mpSet->CreateWidgetCheckBox(cVector3f(8, 134, 1), cVector2f(kLeftW - 32, 20), _W("Return player at end"), mpSeqSettingsFrame);
	mpChkSeqReturnPlayer->SetChecked(false, false);
	mpChkSeqReturnPlayer->SetToolTip(_W("Saves player position when cutscene starts and returns them there when finished"));
	mpChkSeqReturnPlayer->SetToolTipEnabled(true);
	mpChkSeqReturnPlayer->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(SeqSettings_Changed));

	// ================================================================
	// Center: Live Preview Monitor + Multi-Track Timeline Canvas
	// ================================================================
	mpPreviewCanvas = mpSet->CreateWidgetFrame(cVector3f(kLeftW, kTopBarH, 1.5f), cVector2f(400, kPreviewH), false, mpRoot);
	mpPreviewCanvas->SetDrawBackground(true);
	mpPreviewCanvas->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(Preview_OnDraw));

	mpPreviewDiv = mpSet->CreateWidgetFrame(cVector3f(kLeftW, kTopBarH + kPreviewH, 2.0f), cVector2f(400, 1.0f), false, mpRoot);
	mpPreviewDiv->SetDrawBackground(true);

	mpTimelineCanvas = mpSet->CreateWidgetFrame(cVector3f(kLeftW, kTopBarH + kPreviewH + 1.0f, 1.5f), cVector2f(400, 300), false, mpRoot);
	mpTimelineCanvas->SetDrawBackground(true);
	mpTimelineCanvas->SetClipActive(true);
	mpTimelineCanvas->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(Timeline_OnDraw));
	mpTimelineCanvas->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(Timeline_MouseDown));
	mpTimelineCanvas->AddCallback(eGuiMessage_MouseMove, this, kGuiCallback(Timeline_MouseMove));
	mpTimelineCanvas->AddCallback(eGuiMessage_MouseUp, this, kGuiCallback(Timeline_MouseUp));
	mpTimelineCanvas->AddCallback(eGuiMessage_KeyPress, this, kGuiCallback(Timeline_KeyPress));

	mpVScrollBar = mpSet->CreateWidgetSlider(eWidgetSliderOrientation_Vertical, cVector3f(0, 0, 2.5f), cVector2f(kVScrollW, 300), 1000, mpRoot);
	mpVScrollBar->AddCallback(eGuiMessage_SliderMove, this, kGuiCallback(TimelineVScroll_Move));

	mpHScrollBar = mpSet->CreateWidgetSlider(eWidgetSliderOrientation_Horizontal, cVector3f(0, 0, 2.5f), cVector2f(300, kHScrollH), 1000, mpRoot);
	mpHScrollBar->AddCallback(eGuiMessage_SliderMove, this, kGuiCallback(TimelineHScroll_Move));

	// ================================================================
	// Right Column: Dynamic Clip Inspector
	// ================================================================
	mpRightPanel = mpSet->CreateWidgetFrame(cVector3f(0, kTopBarH, 1.5f), cVector2f(kRightW, 400), false, mpRoot);
	mpRightPanel->SetDrawBackground(true);

	mpRightDiv = mpSet->CreateWidgetFrame(cVector3f(0, 0, 2.0f), cVector2f(1.0f, 400), false, mpRightPanel);
	mpRightDiv->SetDrawBackground(true);

	mpLblInspTitle = mpSet->CreateWidgetLabel(cVector3f(10, 8, 1), cVector2f(kRightW - 20, 18), _W("CLIP INSPECTOR"), mpRightPanel);
	mpLblInspTitle->SetDefaultFontSize(cVector2f(12.0f, 12.0f));

	mpLblInspEmpty = mpSet->CreateWidgetLabel(cVector3f(12, 42, 1), cVector2f(kRightW - 24, 90),
		_W("Select a clip on the timeline to edit its timing & parameters, or click '+ Preset' above to load a horror template!"), mpRightPanel);
	mpLblInspEmpty->SetWordWrap(true);
	mpLblInspEmpty->SetDefaultFontSize(cVector2f(11.5f, 11.5f));

	// Core Inspector Fields (positioned dynamically in SyncClipInspectorUI)
	mpLblClipLabel = mpSet->CreateWidgetLabel(cVector3f(10, 0, 1), cVector2f(70, 16), _W("Label:"), mpRightPanel);
	mpTxtClipLabel = mpSet->CreateWidgetTextBox(cVector3f(82, 0, 1), cVector2f(kRightW - 92, 22), _W(""), mpRightPanel);
	mpTxtClipLabel->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(Inspector_Changed));
	mpTxtClipLabel->AddCallback(eGuiMessage_LostFocus, this, kGuiCallback(Inspector_Changed));

	mpLblClipStart = mpSet->CreateWidgetLabel(cVector3f(10, 0, 1), cVector2f(54, 16), _W("Start (s):"), mpRightPanel);
	mpTxtClipStart = mpSet->CreateWidgetTextBox(cVector3f(66, 0, 1), cVector2f(54, 22), _W("0"), mpRightPanel);
	mpTxtClipStart->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(Inspector_Changed));
	mpTxtClipStart->AddCallback(eGuiMessage_LostFocus, this, kGuiCallback(Inspector_Changed));

	mpLblClipDur = mpSet->CreateWidgetLabel(cVector3f(128, 0, 1), cVector2f(56, 16), _W("Dur (s):"), mpRightPanel);
	mpTxtClipDur = mpSet->CreateWidgetTextBox(cVector3f(184, 0, 1), cVector2f(kRightW - 194, 22), _W("2"), mpRightPanel);
	mpTxtClipDur->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(Inspector_Changed));
	mpTxtClipDur->AddCallback(eGuiMessage_LostFocus, this, kGuiCallback(Inspector_Changed));

	mpLblTarget = mpSet->CreateWidgetLabel(cVector3f(10, 0, 1), cVector2f(70, 16), _W("Target:"), mpRightPanel);
	mpCmbTarget = mpSet->CreateWidgetComboBox(cVector3f(82, 0, 1), cVector2f(kRightW - 92, 22), _W(""), mpRightPanel);
	mpCmbTarget->SetCanEdit(true);
	mpCmbTarget->SetMaxShownItems(10);
	mpCmbTarget->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(Inspector_Changed));
	mpCmbTarget->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(Inspector_Changed));
	mpCmbTarget->AddCallback(eGuiMessage_LostFocus, this, kGuiCallback(Inspector_Changed));

	mpLblFromArea = mpSet->CreateWidgetLabel(cVector3f(10, 0, 1), cVector2f(70, 16), _W("From Area:"), mpRightPanel);
	mpCmbFromArea = mpSet->CreateWidgetComboBox(cVector3f(82, 0, 1), cVector2f(kRightW - 92, 22), _W(""), mpRightPanel);
	mpCmbFromArea->SetCanEdit(true);
	mpCmbFromArea->SetMaxShownItems(10);
	mpCmbFromArea->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(Inspector_Changed));
	mpCmbFromArea->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(Inspector_Changed));
	mpCmbFromArea->AddCallback(eGuiMessage_LostFocus, this, kGuiCallback(Inspector_Changed));

	mpLblLookTarget = mpSet->CreateWidgetLabel(cVector3f(10, 0, 1), cVector2f(70, 16), _W("Look At:"), mpRightPanel);
	mpCmbLookTarget = mpSet->CreateWidgetComboBox(cVector3f(82, 0, 1), cVector2f(kRightW - 92, 22), _W(""), mpRightPanel);
	mpCmbLookTarget->SetCanEdit(true);
	mpCmbLookTarget->SetMaxShownItems(10);
	mpCmbLookTarget->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(Inspector_Changed));
	mpCmbLookTarget->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(Inspector_Changed));
	mpCmbLookTarget->AddCallback(eGuiMessage_LostFocus, this, kGuiCallback(Inspector_Changed));

	mpLblFile = mpSet->CreateWidgetLabel(cVector3f(10, 0, 1), cVector2f(kRightW - 20, 16), _W("File:"), mpRightPanel);
	mpTxtFile = mpSet->CreateWidgetTextBox(cVector3f(10, 0, 1), cVector2f(kRightW - 20, 22), _W(""), mpRightPanel);
	mpTxtFile->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(Inspector_Changed));
	mpTxtFile->AddCallback(eGuiMessage_LostFocus, this, kGuiCallback(Inspector_Changed));

	mpBtnBrowseFile = mpSet->CreateWidgetButton(cVector3f(10, 0, 1), cVector2f(114, 22), _W("Browse..."), mpRightPanel);
	mpBtnBrowseFile->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InspectorBrowse_Pressed));

	mpBtnTestSound = mpSet->CreateWidgetButton(cVector3f(130, 0, 1), cVector2f(kRightW - 140, 22), _W("Test Sound"), mpRightPanel);
	mpBtnTestSound->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InspectorTestSound_Pressed));

	mpLblTextCat = mpSet->CreateWidgetLabel(cVector3f(10, 0, 1), cVector2f(70, 16), _W("Lang Cat:"), mpRightPanel);
	mpTxtTextCat = mpSet->CreateWidgetTextBox(cVector3f(82, 0, 1), cVector2f(kRightW - 92, 22), _W(""), mpRightPanel);
	mpTxtTextCat->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(Inspector_Changed));
	mpTxtTextCat->AddCallback(eGuiMessage_LostFocus, this, kGuiCallback(Inspector_Changed));

	mpLblTextEntry = mpSet->CreateWidgetLabel(cVector3f(10, 0, 1), cVector2f(70, 16), _W("Lang Entry:"), mpRightPanel);
	mpTxtTextEntry = mpSet->CreateWidgetTextBox(cVector3f(82, 0, 1), cVector2f(kRightW - 92, 22), _W(""), mpRightPanel);
	mpTxtTextEntry->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(Inspector_Changed));
	mpTxtTextEntry->AddCallback(eGuiMessage_LostFocus, this, kGuiCallback(Inspector_Changed));

	mpLblTextBody = mpSet->CreateWidgetLabel(cVector3f(10, 0, 1), cVector2f(kRightW - 20, 16), _W("Subtitle Text:"), mpRightPanel);
	mpTxtTextBody = mpSet->CreateWidgetTextBox(cVector3f(10, 0, 1), cVector2f(kRightW - 20, 24), _W(""), mpRightPanel);
	mpTxtTextBody->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(Inspector_Changed));
	mpTxtTextBody->AddCallback(eGuiMessage_LostFocus, this, kGuiCallback(Inspector_Changed));

	mpLblVal1 = mpSet->CreateWidgetLabel(cVector3f(10, 0, 1), cVector2f(110, 16), _W("Value 1:"), mpRightPanel);
	mpTxtVal1 = mpSet->CreateWidgetTextBox(cVector3f(124, 0, 1), cVector2f(kRightW - 134, 22), _W("1"), mpRightPanel);
	mpTxtVal1->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(Inspector_Changed));
	mpTxtVal1->AddCallback(eGuiMessage_LostFocus, this, kGuiCallback(Inspector_Changed));

	mpLblVal2 = mpSet->CreateWidgetLabel(cVector3f(10, 0, 1), cVector2f(110, 16), _W("Value 2:"), mpRightPanel);
	mpTxtVal2 = mpSet->CreateWidgetTextBox(cVector3f(124, 0, 1), cVector2f(kRightW - 134, 22), _W("1"), mpRightPanel);
	mpTxtVal2->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(Inspector_Changed));
	mpTxtVal2->AddCallback(eGuiMessage_LostFocus, this, kGuiCallback(Inspector_Changed));

	mpLblVal3 = mpSet->CreateWidgetLabel(cVector3f(10, 0, 1), cVector2f(110, 16), _W("Value 3:"), mpRightPanel);
	mpTxtVal3 = mpSet->CreateWidgetTextBox(cVector3f(124, 0, 1), cVector2f(kRightW - 134, 22), _W("0.5"), mpRightPanel);
	mpTxtVal3->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(Inspector_Changed));
	mpTxtVal3->AddCallback(eGuiMessage_LostFocus, this, kGuiCallback(Inspector_Changed));

	mpChkFlag1 = mpSet->CreateWidgetCheckBox(cVector3f(10, 0, 1), cVector2f(kRightW - 20, 20), _W("Option 1"), mpRightPanel);
	mpChkFlag1->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(Inspector_Changed));

	mpChkFlag2 = mpSet->CreateWidgetCheckBox(cVector3f(10, 0, 1), cVector2f(kRightW - 20, 20), _W("Option 2"), mpRightPanel);
	mpChkFlag2->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(Inspector_Changed));

	mpLblColor = mpSet->CreateWidgetLabel(cVector3f(10, 0, 1), cVector2f(70, 16), _W("Light Color:"), mpRightPanel);
	mpFrmColorBorder = mpSet->CreateWidgetFrame(cVector3f(82, 0, 1), cVector2f(42, 24), false, mpRightPanel);
	mpFrmColorBorder->SetDrawBackground(true);
	mpFrmColorSwatch = mpSet->CreateWidgetFrame(cVector3f(2, 2, 1), cVector2f(38, 20), false, mpFrmColorBorder);
	mpFrmColorSwatch->SetDrawBackground(true);
	mpFrmColorSwatch->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(InspectorColor_Pick));
	mpBtnPickColor = mpSet->CreateWidgetButton(cVector3f(130, 0, 1), cVector2f(kRightW - 140, 24), _W("Pick Color..."), mpRightPanel);
	mpBtnPickColor->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InspectorColor_Pick));

	mpBtnDupClip = mpSet->CreateWidgetButton(cVector3f(10, 0, 1), cVector2f(114, 24), _W("Duplicate"), mpRightPanel);
	SetBtnIcon(mpBtnDupClip, "ui_copy");
	mpBtnDupClip->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnDupClip_Pressed));

	mpBtnDelClip = mpSet->CreateWidgetButton(cVector3f(130, 0, 1), cVector2f(kRightW - 140, 24), _W("Delete"), mpRightPanel);
	SetBtnIcon(mpBtnDelClip, "ui_trash");
	mpBtnDelClip->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnDelClip_Pressed));

	mpHpsPreviewFrame = mpSet->CreateWidgetFrame(cVector3f(10, 0, 1), cVector2f(kRightW - 20, 74), true, mpRightPanel);
	mpHpsPreviewFrame->SetDrawBackground(true);
	mpLblHpsPreviewTitle = mpSet->CreateWidgetLabel(cVector3f(6, 4, 1), cVector2f(kRightW - 32, 14), _W("GENERATED HPS"), mpHpsPreviewFrame);
	mpLblHpsPreviewTitle->SetDefaultFontSize(cVector2f(10.5f, 10.5f));
	mpLblHpsPreviewBody = mpSet->CreateWidgetLabel(cVector3f(6, 20, 1), cVector2f(kRightW - 32, 50), _W(""), mpHpsPreviewFrame);
	mpLblHpsPreviewBody->SetWordWrap(true);
	mpLblHpsPreviewBody->SetDefaultFontSize(cVector2f(10.5f, 10.5f));

	RebuildPaletteList();
	RebuildSequenceCombo();
	SyncSequenceSettingsUI();
	SyncClipInspectorUI();
	ApplyTheme();
}

void cScriptEventWorkspace::SetBounds(const cVector3f& avPos, const cVector2f& avSize)
{
	if(mpRoot == NULL) return;
	mpRoot->SetPosition(avPos);
	mpRoot->SetSize(avSize);
	UpdateInnerLayout();
}

void cScriptEventWorkspace::UpdateInnerLayout()
{
	if(mpRoot == NULL) return;
	cVector2f vTot = mpRoot->GetSize();
	if(vTot.x < 640.0f) vTot.x = 640.0f;
	if(vTot.y < 320.0f) vTot.y = 320.0f;

	mpTopBar->SetSize(cVector2f(vTot.x, kTopBarH));
	mpTopBarDiv->SetSize(cVector2f(vTot.x, 1.0f));

	mpBtnCopyCall->SetPosition(cVector3f(vTot.x - 96.0f, 6.0f, 1.0f));
	mpBtnSyncLang->SetPosition(cVector3f(vTot.x - 194.0f, 6.0f, 1.0f));

	float fBodyH = vTot.y - kTopBarH;
	float fCenterW = cMath::Max(200.0f, vTot.x - kLeftW - kRightW);

	mpLeftPanel->SetPosition(cVector3f(0, kTopBarH, 1.5f));
	mpLeftPanel->SetSize(cVector2f(kLeftW, fBodyH));
	mpLeftDiv->SetSize(cVector2f(1.0f, fBodyH));

	float fSeqSetH = 166.0f;
	float fPalListH = cMath::Max(80.0f, fBodyH - 54.0f - 34.0f - fSeqSetH - 14.0f);
	mpLstPalette->SetSize(cVector2f(kLeftW - 20.0f, fPalListH));
	mpBtnAddClip->SetPosition(cVector3f(10.0f, 54.0f + fPalListH + 6.0f, 1.0f));
	mpSeqSettingsFrame->SetPosition(cVector3f(8.0f, fBodyH - fSeqSetH - 8.0f, 1.0f));
	mpSeqSettingsFrame->SetSize(cVector2f(kLeftW - 16.0f, fSeqSetH));

	float fPrevH = cMath::Clamp(fBodyH * 0.34f, 136.0f, kPreviewH);
	mpPreviewCanvas->SetPosition(cVector3f(kLeftW, kTopBarH, 1.5f));
	mpPreviewCanvas->SetSize(cVector2f(fCenterW, fPrevH));
	mpPreviewDiv->SetPosition(cVector3f(kLeftW, kTopBarH + fPrevH, 2.0f));
	mpPreviewDiv->SetSize(cVector2f(fCenterW, 1.0f));

	float fTimelineH = cMath::Max(120.0f, fBodyH - fPrevH - 1.0f - kHScrollH);
	float fTimelineW = cMath::Max(180.0f, fCenterW - kVScrollW);
	mpTimelineCanvas->SetPosition(cVector3f(kLeftW, kTopBarH + fPrevH + 1.0f, 1.5f));
	mpTimelineCanvas->SetSize(cVector2f(fTimelineW, fTimelineH));

	if(mpVScrollBar)
	{
		mpVScrollBar->SetPosition(cVector3f(kLeftW + fTimelineW, kTopBarH + fPrevH + 1.0f + kRulerH, 2.5f));
		mpVScrollBar->SetSize(cVector2f(kVScrollW, cMath::Max(40.0f, fTimelineH - kRulerH)));
	}
	if(mpHScrollBar)
	{
		mpHScrollBar->SetPosition(cVector3f(kLeftW + kLaneHeaderW, kTopBarH + fPrevH + 1.0f + fTimelineH, 2.5f));
		mpHScrollBar->SetSize(cVector2f(cMath::Max(60.0f, fTimelineW - kLaneHeaderW), kHScrollH));
	}
	UpdateTimelineScrollbars();

	mpRightPanel->SetPosition(cVector3f(kLeftW + fCenterW, kTopBarH, 1.5f));
	mpRightPanel->SetSize(cVector2f(kRightW, fBodyH));
	mpRightDiv->SetSize(cVector2f(1.0f, fBodyH));

	float fHpsH = 82.0f;
	mpHpsPreviewFrame->SetPosition(cVector3f(10.0f, fBodyH - fHpsH - 8.0f, 1.0f));
	mpHpsPreviewFrame->SetSize(cVector2f(kRightW - 20.0f, fHpsH));
	mpLblHpsPreviewBody->SetSize(cVector2f(kRightW - 32.0f, fHpsH - 24.0f));

	float fActionY = fBodyH - fHpsH - 38.0f;
	mpBtnDupClip->SetPosition(cVector3f(10.0f, fActionY, 1.0f));
	mpBtnDelClip->SetPosition(cVector3f(130.0f, fActionY, 1.0f));
}

void cScriptEventWorkspace::SetVisible(bool abVisible)
{
	mbVisible = abVisible;
	if(!abVisible)
	{
		StopPlayback();
		DeactivateLive3DPreview();
		mDragMode = eDragMode_None;
		mlDragClipId = -1;
		mlDragEnvPtIdx = -1;
		mbPaletteDragPending = false;
		mbPaletteDragging = false;
	}
	if(mpRoot)
	{
		mpRoot->SetVisible(abVisible);
		mpRoot->SetEnabled(abVisible);
	}
}

void cScriptEventWorkspace::ApplyTheme()
{
	if(mpRoot == NULL) return;
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();

	mpRoot->SetBackGroundColor(pal.mBackdrop);
	mpTopBar->SetBackGroundColor(pal.mHeaderBar);
	mpTopBarDiv->SetBackGroundColor(pal.mBorderSubtle);
	mpLblSeq->SetDefaultFontColor(pal.mTextPrimary);
	mpLblTimecode->SetDefaultFontColor(pal.mAccent);

	mpLeftPanel->SetBackGroundColor(pal.mPanelSurface);
	mpLeftDiv->SetBackGroundColor(pal.mBorderSubtle);
	mpLblPaletteTitle->SetDefaultFontColor(pal.mAccent);
	mpSeqSettingsFrame->SetBackGroundColor(pal.mInputWell);
	mpLblSeqSetTitle->SetDefaultFontColor(pal.mAccent);

	mpPreviewCanvas->SetBackGroundColor(cColor(0.04f, 0.045f, 0.06f, 1.0f));
	mpPreviewDiv->SetBackGroundColor(pal.mBorderStrong);
	mpTimelineCanvas->SetBackGroundColor(pal.mCodeBG);

	mpRightPanel->SetBackGroundColor(pal.mPanelSurface);
	mpRightDiv->SetBackGroundColor(pal.mBorderSubtle);
	mpLblInspTitle->SetDefaultFontColor(pal.mAccent);
	mpLblInspEmpty->SetDefaultFontColor(pal.mTextMuted);
	mpFrmColorBorder->SetBackGroundColor(pal.mAccent);

	mpHpsPreviewFrame->SetBackGroundColor(pal.mCodeBG);
	mpLblHpsPreviewTitle->SetDefaultFontColor(pal.mAccent);
	mpLblHpsPreviewBody->SetDefaultFontColor(pal.mTextPrimary);
}

void cScriptEventWorkspace::SetCodeFont(iFontData* apCodeFont)
{
	mpCodeFont = apCodeFont;
}

void cScriptEventWorkspace::SetMapObjects(const std::vector<cScriptMapObjectEntry>& avObjects)
{
	mvMapObjects = avObjects;
	SyncAllCameraPositionsFromMap();
	SyncSequenceSettingsUI();
	SyncClipInspectorUI();
}

bool cScriptEventWorkspace::LookupMapObjectPosition(const tString& asName, cVector3f& avOutPos) const
{
	if(asName.empty()) return false;
	for(size_t i = 0; i < mvMapObjects.size(); ++i)
	{
		if(mvMapObjects[i].msName == asName)
		{
			avOutPos = mvMapObjects[i].mvPosition;
			return true;
		}
	}
	return false;
}

void cScriptEventWorkspace::SyncAllCameraPositionsFromMap()
{
	if(mvMapObjects.empty()) return;
	for(int s = 0; s < mProject.GetSequenceCount(); ++s)
	{
		cScriptEventSequence* pSeq = mProject.GetSequence(s);
		if(pSeq == NULL) continue;
		for(size_t c = 0; c < pSeq->mvClips.size(); ++c)
		{
			cScriptEventClip& cl = pSeq->mvClips[c];
			if(cl.mType != eEventClip_CameraMove) continue;
			cVector3f vPos;
			if(!cl.msFile.empty() && cl.msFile != "<Current Player Pos>" && LookupMapObjectPosition(cl.msFile, vPos))
				cl.mFromPos = vPos;
			if(!cl.msTarget.empty() && LookupMapObjectPosition(cl.msTarget, vPos))
				cl.mToPos = vPos;
		}
	}
}

void cScriptEventWorkspace::RefreshAfterProjectLoad()
{
	StopPlayback();
	if(mProject.GetSequenceCount() > 0)
	{
		if(mlActiveSeqIdx < 0 || mlActiveSeqIdx >= mProject.GetSequenceCount())
			mlActiveSeqIdx = 0;
	}
	else
	{
		mlActiveSeqIdx = -1;
	}
	mlSelectedClipId = -1;
	msetSelectedClipIds.clear();
	mfPlayheadTime = 0.0f;
	mfScrollTime = 0.0f;
	mfScrollLaneY = 0.0f;
	UpdateTimelineScrollbars();
	RebuildSequenceCombo();
	SyncSequenceSettingsUI();
	SyncClipInspectorUI();
	UpdateTimecodeLabel();
}

void cScriptEventWorkspace::FocusTimeline()
{
	if(mpSet && mpTimelineCanvas && mbVisible)
		mpSet->SetFocusedWidget(mpTimelineCanvas);
}

void cScriptEventWorkspace::SetOnProjectModifiedCallback(void* apObj, tGuiCallbackFunc apCallback)
{
	mpModCallbackObj = apObj;
	mpModCallback = apCallback;
}

//--------------------------------------------------------------------
// Helpers
//--------------------------------------------------------------------

cScriptEventSequence* cScriptEventWorkspace::GetActiveSequence()
{
	return mProject.GetSequence(mlActiveSeqIdx);
}

const cScriptEventSequence* cScriptEventWorkspace::GetActiveSequence() const
{
	return mProject.GetSequence(mlActiveSeqIdx);
}

cScriptEventClip* cScriptEventWorkspace::GetSelectedClip()
{
	cScriptEventSequence* pSeq = GetActiveSequence();
	return pSeq ? pSeq->FindClip(mlSelectedClipId) : NULL;
}

const cScriptEventClip* cScriptEventWorkspace::GetSelectedClip() const
{
	const cScriptEventSequence* pSeq = GetActiveSequence();
	return pSeq ? pSeq->FindClip(mlSelectedClipId) : NULL;
}

void cScriptEventWorkspace::PushUndo()
{
	mvUndoStack.push_back(mProject.SerializeMetadataBlock());
	if(mvUndoStack.size() > 40)
		mvUndoStack.erase(mvUndoStack.begin());
	mvRedoStack.clear();
}

void cScriptEventWorkspace::Undo()
{
	if(mvUndoStack.empty()) return;
	StopPlayback();
	mDragMode = eDragMode_None;
	mlDragClipId = -1;
	mmapDragOrigClips.clear();
	mvRedoStack.push_back(mProject.SerializeMetadataBlock());
	tString sPrev = mvUndoStack.back();
	mvUndoStack.pop_back();
	mProject.DeserializeFromHpsText(sPrev);
	if(mlActiveSeqIdx >= mProject.GetSequenceCount())
		mlActiveSeqIdx = mProject.GetSequenceCount() - 1;
	// Prune stale clip selection IDs after state restore
	const cScriptEventSequence* pSeq = GetActiveSequence();
	for(std::set<int>::iterator it = msetSelectedClipIds.begin(); it != msetSelectedClipIds.end(); )
	{
		if(pSeq == NULL || pSeq->FindClip(*it) == NULL) msetSelectedClipIds.erase(it++);
		else ++it;
	}
	if(pSeq == NULL || pSeq->FindClip(mlSelectedClipId) == NULL)
		mlSelectedClipId = msetSelectedClipIds.empty() ? -1 : *msetSelectedClipIds.begin();
	RebuildSequenceCombo();
	SyncSequenceSettingsUI();
	SyncClipInspectorUI();
	NotifyProjectModified();
}

void cScriptEventWorkspace::Redo()
{
	if(mvRedoStack.empty()) return;
	StopPlayback();
	mDragMode = eDragMode_None;
	mlDragClipId = -1;
	mmapDragOrigClips.clear();
	mvUndoStack.push_back(mProject.SerializeMetadataBlock());
	tString sNext = mvRedoStack.back();
	mvRedoStack.pop_back();
	mProject.DeserializeFromHpsText(sNext);
	if(mlActiveSeqIdx >= mProject.GetSequenceCount())
		mlActiveSeqIdx = mProject.GetSequenceCount() - 1;
	const cScriptEventSequence* pSeq = GetActiveSequence();
	for(std::set<int>::iterator it = msetSelectedClipIds.begin(); it != msetSelectedClipIds.end(); )
	{
		if(pSeq == NULL || pSeq->FindClip(*it) == NULL) msetSelectedClipIds.erase(it++);
		else ++it;
	}
	if(pSeq == NULL || pSeq->FindClip(mlSelectedClipId) == NULL)
		mlSelectedClipId = msetSelectedClipIds.empty() ? -1 : *msetSelectedClipIds.begin();
	RebuildSequenceCombo();
	SyncSequenceSettingsUI();
	SyncClipInspectorUI();
	NotifyProjectModified();
}

void cScriptEventWorkspace::NotifyProjectModified()
{
	SyncAllCameraPositionsFromMap();
	UpdateTimelineScrollbars();
	UpdateTimecodeLabel();
	UpdateClipHpsPreview();
	if(mpModCallbackObj && mpModCallback)
		mpModCallback(mpModCallbackObj, mpRoot, cGuiMessageData());
}

//--------------------------------------------------------------------
// UI Population
//--------------------------------------------------------------------

void cScriptEventWorkspace::RebuildSequenceCombo()
{
	if(mpCmbSeq == NULL) return;
	mbSyncingUI = true;
	mpCmbSeq->ClearItems();
	for(int i = 0; i < mProject.GetSequenceCount(); ++i)
		mpCmbSeq->AddItem(cString::To16Char(mProject.GetSequence(i)->msName));

	if(mProject.GetSequenceCount() == 0)
	{
		mlActiveSeqIdx = -1;
		mpCmbSeq->SetText(_W("(No events — click + New)"));
	}
	else
	{
		mlActiveSeqIdx = cMath::Clamp(mlActiveSeqIdx, 0, mProject.GetSequenceCount() - 1);
		mpCmbSeq->SetSelectedItem(mlActiveSeqIdx, false, false);
	}
	mbSyncingUI = false;
}

void cScriptEventWorkspace::RebuildPaletteList()
{
	if(mpLstPalette == NULL) return;
	mpLstPalette->ClearItems();
	mvFilteredPaletteTypes.clear();

	static const wchar_t* kTrackTags[4] = { L"[Cam] ", L"[Sfx] ", L"[Txt] ", L"[Wld] " };
	for(int i = 0; i < (int)eEventClip_LastEnum; ++i)
	{
		const cEventClipTypeMeta& meta = cScriptEventProject::GetClipMeta((eEventClipType)i);
		if(mlPaletteTrackFilter >= 0 && (int)meta.mTrack != mlPaletteTrackFilter)
			continue;
		tWString sRow = tWString(kTrackTags[(int)meta.mTrack]) + cString::To16Char(meta.mpLabel);
		mpLstPalette->AddItem(sRow);
		mvFilteredPaletteTypes.push_back((eEventClipType)i);
	}
	if(!mvFilteredPaletteTypes.empty())
		mpLstPalette->SetSelectedItem(0, false, false);
}

void cScriptEventWorkspace::PopulateMapTargetCombo(cWidgetComboBox* apCombo, const tString& asCurrentVal, const tString& asPreferCategory)
{
	if(apCombo == NULL) return;
	apCombo->ClearItems();

	if(asPreferCategory == "AudioTarget")
		apCombo->AddItem(_W("Player"));
	else if(asPreferCategory == "PlayerStartOrCurrent")
		apCombo->AddItem(_W("<Current Player Pos>"));
	else if(asPreferCategory == "OptionalTarget")
		apCombo->AddItem(_W(""));

	std::vector<tString> vTop, vPrefer, vRest;
	for(size_t i = 0; i < mvMapObjects.size(); ++i)
	{
		const cScriptMapObjectEntry& e = mvMapObjects[i];
		if(asPreferCategory == "PlayerStart" || asPreferCategory == "PlayerStartOrCurrent")
		{
			if(e.msSubType == "PlayerStart")
				vTop.push_back(e.msName);
			else if(e.msCategory == "Area")
				vPrefer.push_back(e.msName);
			else
				vRest.push_back(e.msName);
		}
		else if(asPreferCategory == "OptionalTarget")
		{
			if(e.msCategory == "Entity" || e.msCategory == "Area")
				vPrefer.push_back(e.msName);
			else
				vRest.push_back(e.msName);
		}
		else if(!asPreferCategory.empty() && e.msCategory == asPreferCategory)
			vPrefer.push_back(e.msName);
		else
			vRest.push_back(e.msName);
	}
	for(size_t i = 0; i < vTop.size(); ++i)
		apCombo->AddItem(cString::To16Char(vTop[i]));
	for(size_t i = 0; i < vPrefer.size(); ++i)
		apCombo->AddItem(cString::To16Char(vPrefer[i]));
	for(size_t i = 0; i < vRest.size(); ++i)
		apCombo->AddItem(cString::To16Char(vRest[i]));

	apCombo->SetText(cString::To16Char(asCurrentVal));
}

void cScriptEventWorkspace::SyncSequenceSettingsUI()
{
	mbSyncingUI = true;
	const cScriptEventSequence* pSeq = GetActiveSequence();
	bool bHas = (pSeq != NULL);
	bool bNeedsTarget = bHas && (pSeq->mTriggerMode == eEventTrigger_CollideArea ||
								 pSeq->mTriggerMode == eEventTrigger_PickupItem ||
								 pSeq->mTriggerMode == eEventTrigger_InteractEntity ||
								 pSeq->mTriggerMode == eEventTrigger_LookAtEntity);
	bool bHasOnceFlag = bHas && (pSeq->mTriggerMode == eEventTrigger_CollideArea ||
								 pSeq->mTriggerMode == eEventTrigger_InteractEntity ||
								 pSeq->mTriggerMode == eEventTrigger_LookAtEntity);
	mpTxtSeqName->SetEnabled(bHas);
	mpCmbSeqTrigger->SetEnabled(bHas);
	mpCmbSeqArea->SetEnabled(bNeedsTarget);
	mpChkSeqOnce->SetEnabled(bHasOnceFlag);
	if(mpChkSeqReturnPlayer) mpChkSeqReturnPlayer->SetEnabled(bHas);
	mpBtnDelSeq->SetEnabled(bHas);
	mpBtnCopyCall->SetEnabled(bHas);

	if(bHas)
	{
		mpTxtSeqName->SetText(cString::To16Char(pSeq->msName));
		mpCmbSeqTrigger->SetSelectedItem((int)pSeq->mTriggerMode, false, false);
		tString sPrefCat = "Area";
		if(pSeq->mTriggerMode == eEventTrigger_PickupItem)        { mpLblSeqArea->SetText(_W("Item:"));   sPrefCat = "Entity"; }
		else if(pSeq->mTriggerMode == eEventTrigger_InteractEntity){ mpLblSeqArea->SetText(_W("Entity:")); sPrefCat = "Entity"; }
		else if(pSeq->mTriggerMode == eEventTrigger_LookAtEntity)  { mpLblSeqArea->SetText(_W("Target:")); sPrefCat = "Entity"; }
		else                                                       { mpLblSeqArea->SetText(_W("Area:"));   sPrefCat = "Area"; }
		PopulateMapTargetCombo(mpCmbSeqArea, pSeq->msTriggerArea, sPrefCat);
		mpChkSeqOnce->SetChecked(pSeq->mbTriggerOnce, false);
		if(mpChkSeqReturnPlayer) mpChkSeqReturnPlayer->SetChecked(pSeq->mbReturnPlayerAtEnd, false);
	}
	else
	{
		mpTxtSeqName->SetText(_W(""));
		mpCmbSeqTrigger->SetSelectedItem(0, false, false);
		mpCmbSeqArea->ClearItems();
		mpCmbSeqArea->SetText(_W(""));
		if(mpChkSeqReturnPlayer) mpChkSeqReturnPlayer->SetChecked(false, false);
	}
	mbSyncingUI = false;
	UpdateTimecodeLabel();
}

void cScriptEventWorkspace::UpdateTimecodeLabel()
{
	if(mpLblTimecode == NULL) return;
	const cScriptEventSequence* pSeq = GetActiveSequence();
	float fLen = pSeq ? pSeq->mfLength : 8.0f;
	mpLblTimecode->SetText(FormatTimecodeW(mfPlayheadTime) + _W(" / ") + FormatTimecodeW(fLen));
}

void cScriptEventWorkspace::UpdateClipHpsPreview()
{
	if(mpLblHpsPreviewBody == NULL) return;
	const cScriptEventClip* pClip = GetSelectedClip();
	if(pClip == NULL)
	{
		mpLblHpsPreviewBody->SetText(_W(""));
		return;
	}
	mpLblHpsPreviewBody->SetText(cString::To16Char(mProject.BuildClipPreviewHps(*pClip)));
}

void cScriptEventWorkspace::SyncClipInspectorUI()
{
	mbSyncingUI = true;

	const cScriptEventClip* pClip = GetSelectedClip();
	bool bHas = (pClip != NULL);

	mpLblInspEmpty->SetVisible(!bHas);

	// Hide all dynamic widgets first
	iWidget* vAll[] = {
		mpLblClipLabel, mpTxtClipLabel, mpLblClipStart, mpTxtClipStart, mpLblClipDur, mpTxtClipDur,
		mpLblTarget, mpCmbTarget, mpLblFromArea, mpCmbFromArea, mpLblLookTarget, mpCmbLookTarget,
		mpLblFile, mpTxtFile, mpBtnBrowseFile, mpBtnTestSound,
		mpLblTextCat, mpTxtTextCat, mpLblTextEntry, mpTxtTextEntry, mpLblTextBody, mpTxtTextBody,
		mpLblVal1, mpTxtVal1, mpLblVal2, mpTxtVal2, mpLblVal3, mpTxtVal3,
		mpChkFlag1, mpChkFlag2,
		mpLblColor, mpFrmColorBorder, mpBtnPickColor,
		mpBtnDupClip, mpBtnDelClip, mpHpsPreviewFrame
	};
	for(size_t i = 0; i < sizeof(vAll) / sizeof(vAll[0]); ++i)
	{
		if(vAll[i]) { vAll[i]->SetVisible(false); vAll[i]->SetEnabled(false); }
	}

	if(!bHas)
	{
		mpLblInspTitle->SetText(_W("CLIP INSPECTOR"));
		mbSyncingUI = false;
		return;
	}

	const cEventClipTypeMeta& meta = cScriptEventProject::GetClipMeta(pClip->mType);
	mpLblInspTitle->SetText(_W("CLIP: ") + cString::To16Char(meta.mpLabel));

	auto ShowW = [](iWidget* apW, float ax, float ay)
	{
		if(apW == NULL) return;
		apW->SetPosition(cVector3f(ax, ay, 1.0f));
		apW->SetVisible(true);
		apW->SetEnabled(true);
	};

	float y = 32.0f;

	// Label
	ShowW(mpLblClipLabel, 10.0f, y + 3.0f);
	ShowW(mpTxtClipLabel, 64.0f, y);
	mpTxtClipLabel->SetSize(cVector2f(kRightW - 74.0f, 22.0f));
	mpTxtClipLabel->SetText(cString::To16Char(pClip->msLabel));
	y += 28.0f;

	// Start & Duration
	ShowW(mpLblClipStart, 10.0f, y + 3.0f);
	ShowW(mpTxtClipStart, 64.0f, y);
	mpTxtClipStart->SetText(FormatFloatCompactW(pClip->mfStartTime));

	if(meta.mbHasDuration)
	{
		ShowW(mpLblClipDur, 126.0f, y + 3.0f);
		ShowW(mpTxtClipDur, 180.0f, y);
		mpTxtClipDur->SetSize(cVector2f(kRightW - 190.0f, 22.0f));
		mpTxtClipDur->SetText(FormatFloatCompactW(pClip->mfDuration));
	}
	y += 30.0f;

	auto ShowTarget = [&](const wchar_t* asLbl, const tString& asPrefCat)
	{
		mpLblTarget->SetText(asLbl);
		ShowW(mpLblTarget, 10.0f, y + 3.0f);
		ShowW(mpCmbTarget, 78.0f, y);
		mpCmbTarget->SetSize(cVector2f(kRightW - 88.0f, 22.0f));
		PopulateMapTargetCombo(mpCmbTarget, pClip->msTarget, asPrefCat);
		y += 28.0f;
	};

	auto ShowFile = [&](const wchar_t* asLbl, bool abBrowse, bool abTestAudio)
	{
		mpLblFile->SetText(asLbl);
		ShowW(mpLblFile, 10.0f, y);
		y += 16.0f;
		ShowW(mpTxtFile, 10.0f, y);
		mpTxtFile->SetText(cString::To16Char(pClip->msFile));
		y += 26.0f;
		if(abBrowse || abTestAudio)
		{
			if(abBrowse) ShowW(mpBtnBrowseFile, 10.0f, y);
			if(abTestAudio) ShowW(mpBtnTestSound, 130.0f, y);
			y += 28.0f;
		}
	};

	auto ShowVal1 = [&](const wchar_t* asLbl, float afV)
	{
		mpLblVal1->SetText(asLbl);
		ShowW(mpLblVal1, 10.0f, y + 3.0f);
		ShowW(mpTxtVal1, 132.0f, y);
		mpTxtVal1->SetSize(cVector2f(kRightW - 142.0f, 22.0f));
		mpTxtVal1->SetText(FormatFloatCompactW(afV));
		y += 26.0f;
	};

	auto ShowVal2 = [&](const wchar_t* asLbl, float afV)
	{
		mpLblVal2->SetText(asLbl);
		ShowW(mpLblVal2, 10.0f, y + 3.0f);
		ShowW(mpTxtVal2, 132.0f, y);
		mpTxtVal2->SetSize(cVector2f(kRightW - 142.0f, 22.0f));
		mpTxtVal2->SetText(FormatFloatCompactW(afV));
		y += 26.0f;
	};

	auto ShowVal3 = [&](const wchar_t* asLbl, float afV)
	{
		mpLblVal3->SetText(asLbl);
		ShowW(mpLblVal3, 10.0f, y + 3.0f);
		ShowW(mpTxtVal3, 132.0f, y);
		mpTxtVal3->SetSize(cVector2f(kRightW - 142.0f, 22.0f));
		mpTxtVal3->SetText(FormatFloatCompactW(afV));
		y += 26.0f;
	};

	auto ShowFlag1 = [&](const wchar_t* asLbl, bool abV)
	{
		mpChkFlag1->SetText(asLbl);
		mpChkFlag1->SetChecked(abV, false);
		ShowW(mpChkFlag1, 10.0f, y);
		y += 22.0f;
	};

	auto ShowFlag2 = [&](const wchar_t* asLbl, bool abV)
	{
		mpChkFlag2->SetText(asLbl);
		mpChkFlag2->SetChecked(abV, false);
		ShowW(mpChkFlag2, 10.0f, y);
		y += 22.0f;
	};

	auto ShowLangFields = [&]()
	{
		ShowW(mpLblTextCat, 10.0f, y + 3.0f);
		ShowW(mpTxtTextCat, 86.0f, y);
		mpTxtTextCat->SetSize(cVector2f(kRightW - 96.0f, 22.0f));
		mpTxtTextCat->SetText(cString::To16Char(pClip->msTextCat));
		y += 26.0f;

		ShowW(mpLblTextEntry, 10.0f, y + 3.0f);
		ShowW(mpTxtTextEntry, 86.0f, y);
		mpTxtTextEntry->SetSize(cVector2f(kRightW - 96.0f, 22.0f));
		mpTxtTextEntry->SetText(cString::To16Char(pClip->msTextEntry));
		y += 26.0f;

		ShowW(mpLblTextBody, 10.0f, y);
		y += 16.0f;
		ShowW(mpTxtTextBody, 10.0f, y);
		mpTxtTextBody->SetText(cString::To16Char(pClip->msTextBody));
		y += 28.0f;
	};

	switch(pClip->mType)
	{
	case eEventClip_LookAt:
		ShowTarget(L"Target:", "Entity");
		ShowVal1(L"Turn Speed Mul:", pClip->mfVal1);
		ShowVal2(L"Max Turn Speed:", pClip->mfVal2);
		ShowFlag1(L"Auto StopLookAt at clip end", pClip->mbFlag1);
		break;

	case eEventClip_CameraMove:
		mpLblFromArea->SetText(_W("From Area:"));
		ShowW(mpLblFromArea, 10.0f, y + 3.0f);
		ShowW(mpCmbFromArea, 78.0f, y);
		mpCmbFromArea->SetSize(cVector2f(kRightW - 88.0f, 22.0f));
		PopulateMapTargetCombo(mpCmbFromArea, pClip->msFile.empty() ? "<Current Player Pos>" : pClip->msFile, "PlayerStartOrCurrent");
		y += 28.0f;

		ShowTarget(L"To Area:", "PlayerStart");

		mpLblLookTarget->SetText(_W("Look At:"));
		ShowW(mpLblLookTarget, 10.0f, y + 3.0f);
		ShowW(mpCmbLookTarget, 78.0f, y);
		mpCmbLookTarget->SetSize(cVector2f(kRightW - 88.0f, 22.0f));
		PopulateMapTargetCombo(mpCmbLookTarget, pClip->msTextEntry, "OptionalTarget");
		y += 28.0f;

		ShowVal1(L"Look Speed:", pClip->mfVal1);
		ShowFlag1(L"Smooth Ease In / Out", pClip->mbFlag1);
		ShowFlag2(L"Snap yaw to From Area", pClip->mbFlag2);
		break;

	case eEventClip_CameraCut:
		ShowTarget(L"Cam Area:", "PlayerStart");
		mpLblLookTarget->SetText(_W("Look At:"));
		ShowW(mpLblLookTarget, 10.0f, y + 3.0f);
		ShowW(mpCmbLookTarget, 78.0f, y);
		mpCmbLookTarget->SetSize(cVector2f(kRightW - 88.0f, 22.0f));
		PopulateMapTargetCombo(mpCmbLookTarget, pClip->msTextEntry, "OptionalTarget");
		y += 28.0f;
		ShowVal1(L"Look Speed:", pClip->mfVal1);
		ShowFlag1(L"Auto StopLookAt at clip end", pClip->mbFlag1);
		break;

	case eEventClip_CameraRoll:
		ShowVal1(L"Roll Angle (deg):", pClip->mfVal1);
		ShowVal2(L"Speed Mul:", pClip->mfVal2);
		ShowVal3(L"Max Speed:", pClip->mfVal3);
		ShowFlag1(L"Auto straighten to 0 at end", pClip->mbFlag1);
		break;

	case eEventClip_HeadMove:
		ShowVal1(L"Height Offset Y:", pClip->mfVal1);
		ShowVal2(L"Side Offset X:", pClip->mfVal2);
		ShowVal3(L"Move Speed:", pClip->mfVal3);
		ShowFlag1(L"Auto return head at end", pClip->mbFlag1);
		break;

	case eEventClip_FreezePlayer:
		ShowFlag1(L"Auto unfreeze player at clip end", pClip->mbFlag1);
		break;

	case eEventClip_ScreenFade:
		ShowVal1(L"Fade Out Time (s):", pClip->mfVal1);
		ShowVal2(L"Fade In Time (s):", pClip->mfVal2);
		ShowFlag1(L"Auto Fade In at clip end", pClip->mbFlag1);
		break;

	case eEventClip_ScreenShake:
		ShowVal1(L"Shake Amount:", pClip->mfVal1);
		ShowVal2(L"Fade In (s):", pClip->mfVal2);
		ShowVal3(L"Fade Out (s):", pClip->mfVal3);
		break;

	case eEventClip_FlashbackFX:
		ShowVal1(L"Sepia Intensity:", pClip->mfVal1);
		ShowVal2(L"Radial Blur:", pClip->mfVal2);
		ShowVal3(L"Walk Speed Mul:", pClip->mfVal3);
		ShowFlag1(L"Auto revert FX at clip end", pClip->mbFlag1);
		break;

	case eEventClip_FadeFOV:
		ShowVal1(L"FOV Multiplier:", pClip->mfVal1);
		ShowVal2(L"Fade Speed:", pClip->mfVal2);
		ShowFlag1(L"Auto restore 1.0 FOV at end", pClip->mbFlag1);
		break;

	case eEventClip_TeleportPlayer:
		ShowTarget(L"StartArea:", "PlayerStart");
		break;

	case eEventClip_PlaySound:
	{
		float fPk = 1.0f, fIn = 0.0f, fOut = 0.0f;
		pClip->GetEnvelopeSummary(fPk, fIn, fOut);
		ShowTarget(L"At Entity:", "AudioTarget");
		ShowFile(L"Sound File (.snt):", true, true);
		ShowVal1(L"Fade In (s):", fIn);
		ShowFlag2(L"Stop sound at clip end", pClip->mbFlag2);
		break;
	}

	case eEventClip_PlayGuiSound:
	{
		float fPk = 0.9f, fIn = 0.0f, fOut = 0.0f;
		pClip->GetEnvelopeSummary(fPk, fIn, fOut);
		ShowFile(L"Sound File (.snt):", true, true);
		ShowVal1(L"Peak Volume (0..1):", fPk);
		break;
	}

	case eEventClip_PlayMusic:
	{
		float fPk = 0.8f, fIn = 0.0f, fOut = 0.0f;
		pClip->GetEnvelopeSummary(fPk, fIn, fOut);
		ShowFile(L"Music File (.ogg):", true, true);
		ShowVal1(L"Peak Volume (0..1):", fPk);
		ShowVal2(L"Priority (0..10):", pClip->mfVal2);
		ShowVal3(L"Fade Time (s):", fIn);
		ShowFlag1(L"Loop music", pClip->mbFlag1);
		ShowFlag2(L"Auto StopMusic at clip end", pClip->mbFlag2);
		break;
	}

	case eEventClip_VoiceLine:
		ShowFile(L"Voice Audio (.ogg):", true, true);
		ShowLangFields();
		ShowFlag1(L"Play as 3D positional voice", pClip->mbFlag1);
		if(pClip->mbFlag1) ShowTarget(L"Voice Entity:", "Entity");
		break;

	case eEventClip_Subtitle:
		ShowLangFields();
		break;

	case eEventClip_SetEntityActive:
		ShowTarget(L"Entity:", "Entity");
		ShowFlag1(L"Set Active (checked = show/spawn)", pClip->mbFlag1);
		break;

	case eEventClip_DoorSlam:
		ShowTarget(L"Swing Door:", "Entity");
		ShowFlag1(L"Lock door when slammed", pClip->mbFlag1);
		ShowVal1(L"Impulse X (opt):", pClip->mfVal1);
		ShowVal2(L"Impulse Z (opt):", pClip->mfVal2);
		break;

	case eEventClip_FadeLight:
		ShowTarget(L"Light:", "Light");
		ShowW(mpLblColor, 10.0f, y + 4.0f);
		ShowW(mpFrmColorBorder, 84.0f, y);
		mpFrmColorSwatch->SetBackGroundColor(cColor(pClip->mColor.r, pClip->mColor.g, pClip->mColor.b, 1.0f));
		ShowW(mpBtnPickColor, 132.0f, y);
		y += 30.0f;
		ShowVal1(L"Target Radius (-1=keep):", pClip->mfVal1);
		break;

	case eEventClip_ToggleLamp:
		ShowTarget(L"Lamp:", "Entity");
		ShowFlag1(L"Lit (checked = ON, unchecked = OFF)", pClip->mbFlag1);
		ShowFlag2(L"Play light/sound effects", pClip->mbFlag2);
		break;

	case eEventClip_Particle:
		ShowTarget(L"At Entity:", "Area");
		ShowFile(L"Particle (.ps):", true, false);
		break;

	case eEventClip_SanityHit:
		ShowVal1(L"Sanity Damage:", pClip->mfVal1);
		ShowFlag1(L"Show distortion effect", pClip->mbFlag1);
		break;

	case eEventClip_CustomHps:
		ShowFile(L"AngelScript Call:", false, false);
		break;

	default:
		break;
	}

	mpBtnDupClip->SetVisible(true); mpBtnDupClip->SetEnabled(true);
	mpBtnDelClip->SetVisible(true); mpBtnDelClip->SetEnabled(true);
	mpHpsPreviewFrame->SetVisible(true); mpHpsPreviewFrame->SetEnabled(true);
	UpdateClipHpsPreview();

	mbSyncingUI = false;
}

void cScriptEventWorkspace::CommitInspectorChanges(bool abPushUndo)
{
	if(mbSyncingUI) return;
	cScriptEventClip* pClip = GetSelectedClip();
	if(pClip == NULL) return;

	cScriptEventClip next = *pClip;
	next.msLabel = cString::To8Char(mpTxtClipLabel->GetText());
	next.mfStartTime = cMath::Max(0.0f, cString::ToFloat(cString::To8Char(mpTxtClipStart->GetText()).c_str(), next.mfStartTime));
	if(cScriptEventProject::GetClipMeta(next.mType).mbHasDuration)
		next.mfDuration = cMath::Max(0.1f, cString::ToFloat(cString::To8Char(mpTxtClipDur->GetText()).c_str(), next.mfDuration));

	if(mpCmbTarget->IsVisible())     next.msTarget    = cString::To8Char(mpCmbTarget->GetText());
	if(mpCmbFromArea->IsVisible())   next.msFile      = cString::To8Char(mpCmbFromArea->GetText());
	if(mpCmbLookTarget->IsVisible()) next.msTextEntry = cString::To8Char(mpCmbLookTarget->GetText());
	if(mpTxtFile->IsVisible())       next.msFile      = cString::To8Char(mpTxtFile->GetText());
	if(mpTxtTextCat->IsVisible())    next.msTextCat   = cString::To8Char(mpTxtTextCat->GetText());
	if(mpTxtTextEntry->IsVisible())  next.msTextEntry = cString::To8Char(mpTxtTextEntry->GetText());
	if(mpTxtTextBody->IsVisible()) next.msTextBody  = cString::To8Char(mpTxtTextBody->GetText());
	if(mpTxtVal1->IsVisible())     next.mfVal1      = cString::ToFloat(cString::To8Char(mpTxtVal1->GetText()).c_str(), next.mfVal1);
	if(mpTxtVal2->IsVisible())     next.mfVal2      = cString::ToFloat(cString::To8Char(mpTxtVal2->GetText()).c_str(), next.mfVal2);
	if(mpTxtVal3->IsVisible())     next.mfVal3      = cString::ToFloat(cString::To8Char(mpTxtVal3->GetText()).c_str(), next.mfVal3);
	if(mpChkFlag1->IsVisible())    next.mbFlag1     = mpChkFlag1->IsChecked();
	if(mpChkFlag2->IsVisible())    next.mbFlag2     = mpChkFlag2->IsChecked();

	bool bChanged =
		next.msLabel != pClip->msLabel ||
		cMath::Abs(next.mfStartTime - pClip->mfStartTime) > 0.0005f ||
		cMath::Abs(next.mfDuration - pClip->mfDuration) > 0.0005f ||
		next.msTarget != pClip->msTarget ||
		next.msFile != pClip->msFile ||
		next.msTextCat != pClip->msTextCat ||
		next.msTextEntry != pClip->msTextEntry ||
		next.msTextBody != pClip->msTextBody ||
		cMath::Abs(next.mfVal1 - pClip->mfVal1) > 0.0005f ||
		cMath::Abs(next.mfVal2 - pClip->mfVal2) > 0.0005f ||
		cMath::Abs(next.mfVal3 - pClip->mfVal3) > 0.0005f ||
		next.mbFlag1 != pClip->mbFlag1 ||
		next.mbFlag2 != pClip->mbFlag2;

	if(!bChanged) return;

	if(abPushUndo) PushUndo();
	bool bVolChanged = (next.mType == eEventClip_PlayGuiSound || next.mType == eEventClip_PlayMusic) &&
					   cMath::Abs(next.mfVal1 - pClip->mfVal1) > 0.001f;
	bool bFileChanged = (next.msFile != pClip->msFile);
	*pClip = next;
	pClip->EnsureDefaultEnvelope();

	// If user manually typed a new audio file, auto-size clip to its exact real audio duration!
	if(bFileChanged && pClip->IsAudioClip())
		SyncClipDurationToAudio(*pClip);

	// If user manually typed a new Peak Volume in Inspector, scale the automation envelope smoothly!
	if(bVolChanged && !pClip->mvEnvPoints.empty())
	{
		float fNewPeak = cMath::Clamp(pClip->mfVal1, 0.0f, 1.0f);
		float fOldPeak = 0.0f;
		for(size_t i = 0; i < pClip->mvEnvPoints.size(); ++i)
			if(pClip->mvEnvPoints[i].mfValue > fOldPeak) fOldPeak = pClip->mvEnvPoints[i].mfValue;
		for(size_t i = 0; i < pClip->mvEnvPoints.size(); ++i)
		{
			if(fOldPeak > 0.01f)
				pClip->mvEnvPoints[i].mfValue = cMath::Clamp(pClip->mvEnvPoints[i].mfValue * (fNewPeak / fOldPeak), 0.0f, 1.0f);
			else
				pClip->mvEnvPoints[i].mfValue = fNewPeak;
		}
	}

	if(cScriptEventSequence* pSeq = GetActiveSequence())
	{
		// Guarantee non-overlap if start time, duration, or audio length changed!
		float fEffDur = cScriptEventSequence::GetCollisionDuration(*pClip);
		if(pSeq->HasOverlap(pClip->mlLane, pClip->mfStartTime, fEffDur, pClip->mlId))
			pClip->mlLane = pSeq->FindFreeLane(pClip->mlLane, pClip->mfStartTime, fEffDur, pClip->mlId);
		pSeq->RecalcLength();
	}

	SyncClipInspectorUI();
	NotifyProjectModified();
}

//--------------------------------------------------------------------
// Timeline Geometry (50 Unified Equal-Height Playlist Lanes) & Hit Testing
//--------------------------------------------------------------------

float cScriptEventWorkspace::TimeToCanvasX(float afTime) const
{
	return kLaneHeaderW + (afTime - mfScrollTime) * mfPixelsPerSec;
}

float cScriptEventWorkspace::CanvasXToTime(float afX) const
{
	return cMath::Max(0.0f, mfScrollTime + (afX - kLaneHeaderW) / cMath::Max(4.0f, mfPixelsPerSec));
}

float cScriptEventWorkspace::SnapTime(float afTime) const
{
	if(!mbSnapEnabled || mfSnapStep <= 0.001f)
		return cMath::Max(0.0f, afTime);
	return cMath::Max(0.0f, (float)((int)(afTime / mfSnapStep + 0.5f)) * mfSnapStep);
}

bool cScriptEventWorkspace::IsClipSelected(int alClipId) const
{
	if(alClipId < 0) return false;
	return alClipId == mlSelectedClipId || msetSelectedClipIds.count(alClipId) > 0;
}

float cScriptEventWorkspace::ApplyMagneticSnap(float afTime, float afClipDur, const std::set<int>& asetIgnoreIds)
{
	mfMagneticSnapLineTime = -1.0f;
	float fBestDistPx = 8.0f; // 8px magnetic snap radius
	float fResult = afTime;

	auto TryAnchor = [&](float afTargetEdge, float afClipOffset)
	{
		float fCandStart = afTargetEdge - afClipOffset;
		if(fCandStart < 0.0f) return;
		float fDistPx = fabsf((fCandStart - afTime) * mfPixelsPerSec);
		if(fDistPx < fBestDistPx)
		{
			fBestDistPx = fDistPx;
			fResult = fCandStart;
			mfMagneticSnapLineTime = afTargetEdge;
		}
	};

	// Snap to Playhead (both start & end edge of clip!)
	TryAnchor(mfPlayheadTime, 0.0f);
	if(afClipDur > 0.05f) TryAnchor(mfPlayheadTime, afClipDur);

	// Snap to start or end edge of any other clip on the timeline!
	if(const cScriptEventSequence* pSeq = GetActiveSequence())
	{
		for(size_t i = 0; i < pSeq->mvClips.size(); ++i)
		{
			const cScriptEventClip& ex = pSeq->mvClips[i];
			if(asetIgnoreIds.count(ex.mlId) > 0) continue;
			float fExEnd = ex.mfStartTime + cScriptEventSequence::GetCollisionDuration(ex);
			TryAnchor(ex.mfStartTime, 0.0f);
			TryAnchor(fExEnd, 0.0f);
			if(afClipDur > 0.05f)
			{
				TryAnchor(ex.mfStartTime, afClipDur);
				TryAnchor(fExEnd, afClipDur);
			}
		}
	}

	if(mfMagneticSnapLineTime >= 0.0f)
		return fResult;
	return SnapTime(afTime);
}

void cScriptEventWorkspace::FitSequenceToView()
{
	if(mpTimelineCanvas == NULL) return;
	const cScriptEventSequence* pSeq = GetActiveSequence();
	float fLen = pSeq ? cMath::Max(4.0f, pSeq->mfLength) : 10.0f;
	float fTrackW = cMath::Max(120.0f, mpTimelineCanvas->GetSize().x - kLaneHeaderW - 24.0f);
	mfPixelsPerSec = cMath::Clamp(fTrackW / fLen, 8.0f, 260.0f);
	mfScrollTime = 0.0f;
	UpdateTimelineScrollbars();
}

void cScriptEventWorkspace::SplitSelectedClipAtPlayhead()
{
	cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq == NULL) return;

	cScriptEventClip* pClip = GetSelectedClip();
	if(pClip == NULL)
	{
		// Fallback: find the first duration clip intersecting the playhead
		for(size_t i = 0; i < pSeq->mvClips.size(); ++i)
		{
			cScriptEventClip& c = pSeq->mvClips[i];
			if(cScriptEventProject::GetClipMeta(c.mType).mbHasDuration &&
			   mfPlayheadTime > c.mfStartTime + 0.25f &&
			   mfPlayheadTime < c.mfStartTime + c.mfDuration - 0.25f)
			{
				pClip = &c;
				break;
			}
		}
	}
	if(pClip == NULL) return;
	if(!cScriptEventProject::GetClipMeta(pClip->mType).mbHasDuration) return;

	float fCut = mfPlayheadTime;
	if(fCut <= pClip->mfStartTime + 0.25f || fCut >= pClip->mfStartTime + pClip->mfDuration - 0.25f)
		return;

	PushUndo();
	int lOrigId = pClip->mlId;
	cScriptEventClip rightClip = *pClip;
	float fOrigDur = pClip->mfDuration;
	float fLeftDur = fCut - pClip->mfStartTime;
	float fRightDur = fOrigDur - fLeftDur;
	float fCutNorm = cMath::Clamp(fLeftDur / cMath::Max(0.1f, fOrigDur), 0.02f, 0.98f);

	// Split audio automation envelope smoothly at the cut point!
	if(pClip->IsAudioClip() && pClip->mvEnvPoints.size() >= 2)
	{
		float fCutVal = pClip->EvaluateEnvelope(fCutNorm);
		std::vector<cAudioEnvPoint> vLeft, vRight;
		for(size_t i = 0; i < pClip->mvEnvPoints.size(); ++i)
		{
			const cAudioEnvPoint& pt = pClip->mvEnvPoints[i];
			if(pt.mfNormTime < fCutNorm - 0.005f)
				vLeft.push_back(cAudioEnvPoint(pt.mfNormTime / fCutNorm, pt.mfValue));
		}
		vLeft.push_back(cAudioEnvPoint(1.0f, fCutVal));

		vRight.push_back(cAudioEnvPoint(0.0f, fCutVal));
		for(size_t i = 0; i < pClip->mvEnvPoints.size(); ++i)
		{
			const cAudioEnvPoint& pt = pClip->mvEnvPoints[i];
			if(pt.mfNormTime > fCutNorm + 0.005f)
				vRight.push_back(cAudioEnvPoint((pt.mfNormTime - fCutNorm) / (1.0f - fCutNorm), pt.mfValue));
		}
		if(vLeft.size() >= 2) pClip->mvEnvPoints = vLeft;
		if(vRight.size() >= 2) rightClip.mvEnvPoints = vRight;
	}

	pClip->mfDuration = fLeftDur;

	rightClip.mlId = pSeq->mlNextClipId++;
	rightClip.mfStartTime = fCut;
	rightClip.mfDuration = fRightDur;
	pSeq->mvClips.push_back(rightClip);
	pSeq->RecalcLength();

	mlSelectedClipId = rightClip.mlId;
	msetSelectedClipIds.clear();
	msetSelectedClipIds.insert(rightClip.mlId);
	(void)lOrigId;
	SyncClipInspectorUI();
	NotifyProjectModified();
}

void cScriptEventWorkspace::NudgeSelectedClips(float afDeltaSec, int alDeltaLane)
{
	cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq == NULL) return;

	std::set<int> setMove = msetSelectedClipIds;
	if(mlSelectedClipId >= 0) setMove.insert(mlSelectedClipId);
	if(setMove.empty()) return;

	// Verify all moved clips remain in valid bounds & don't overlap any unselected clip
	for(std::set<int>::iterator it = setMove.begin(); it != setMove.end(); ++it)
	{
		const cScriptEventClip* pC = pSeq->FindClip(*it);
		if(pC == NULL) continue;
		float fNewT = pC->mfStartTime + afDeltaSec;
		int lNewL = pC->mlLane + alDeltaLane;
		if(fNewT < -0.0001f || lNewL < 0 || lNewL >= kEventTimelineLaneCount) return;

		float fA0 = cMath::Max(0.0f, fNewT);
		float fA1 = fA0 + cScriptEventSequence::GetCollisionDuration(*pC);
		for(size_t j = 0; j < pSeq->mvClips.size(); ++j)
		{
			const cScriptEventClip& ex = pSeq->mvClips[j];
			if(setMove.count(ex.mlId) > 0 || ex.mlLane != lNewL) continue;
			float fB0 = ex.mfStartTime;
			float fB1 = fB0 + cScriptEventSequence::GetCollisionDuration(ex);
			if(fA0 < fB1 - 0.005f && fA1 > fB0 + 0.005f) return;
		}
	}

	PushUndo();
	for(std::set<int>::iterator it = setMove.begin(); it != setMove.end(); ++it)
	{
		if(cScriptEventClip* pC = pSeq->FindClip(*it))
		{
			pC->mfStartTime = cMath::Max(0.0f, pC->mfStartTime + afDeltaSec);
			pC->mlLane = cMath::Clamp(pC->mlLane + alDeltaLane, 0, kEventTimelineLaneCount - 1);
		}
	}
	pSeq->RecalcLength();
	SyncClipInspectorUI();
	NotifyProjectModified();
}

float cScriptEventWorkspace::LaneToCanvasY(int alLane) const
{
	return kRulerH + (float)alLane * kLaneStride - mfScrollLaneY;
}

int cScriptEventWorkspace::CanvasYToLane(float afLocalY) const
{
	float fContentY = (afLocalY - kRulerH) + mfScrollLaneY;
	int lLane = (int)floorf(fContentY / kLaneStride);
	return cMath::Clamp(lLane, 0, kEventTimelineLaneCount - 1);
}

void cScriptEventWorkspace::UpdateTimelineScrollbars()
{
	if(mpTimelineCanvas == NULL) return;
	cVector2f vSz = mpTimelineCanvas->GetSize();

	if(mpVScrollBar)
	{
		float fViewH = cMath::Max(40.0f, vSz.y - kRulerH);
		float fTotalH = (float)kEventTimelineLaneCount * kLaneStride;
		float fMaxScroll = cMath::Max(0.0f, fTotalH - fViewH);
		mfScrollLaneY = cMath::Clamp(mfScrollLaneY, 0.0f, fMaxScroll);

		int lMaxVal = (int)ceilf(fMaxScroll);
		mpVScrollBar->SetMaxValue(lMaxVal);
		mpVScrollBar->SetBarValueSize(cMath::Max(24, (int)fViewH));
		mpVScrollBar->SetValue((int)mfScrollLaneY, false);
		mpVScrollBar->SetEnabled(lMaxVal > 0);
	}

	if(mpHScrollBar)
	{
		float fTrackW = cMath::Max(60.0f, vSz.x - kLaneHeaderW);
		float fViewSec = fTrackW / cMath::Max(4.0f, mfPixelsPerSec);
		const cScriptEventSequence* pSeq = GetActiveSequence();
		float fSeqLen = pSeq ? pSeq->mfLength : 12.0f;
		float fTotalSec = cMath::Max(fSeqLen + 12.0f, cMath::Max(mfScrollTime + fViewSec, 30.0f));
		float fMaxScrollSec = cMath::Max(0.0f, fTotalSec - fViewSec);
		mfScrollTime = cMath::Clamp(mfScrollTime, 0.0f, fMaxScrollSec);

		int lMaxVal = (int)ceilf(fMaxScrollSec * 10.0f);
		mpHScrollBar->SetMaxValue(lMaxVal);
		mpHScrollBar->SetBarValueSize(cMath::Max(10, (int)(fViewSec * 10.0f)));
		mpHScrollBar->SetValue((int)(mfScrollTime * 10.0f + 0.5f), false);
		mpHScrollBar->SetEnabled(lMaxVal > 0);
	}
}

bool cScriptEventWorkspace::SyncClipDurationToAudio(cScriptEventClip& aClip, const tWString& asPickedFullPath)
{
	if(!aClip.IsAudioClip()) return false;
	const sAudioWaveformData* pWave = GetOrLoadWaveform(aClip.msFile);
	float fDur = (pWave && pWave->mfNaturalDuration > 0.05f) ? pWave->mfNaturalDuration : 0.0f;
	if(fDur <= 0.05f && !asPickedFullPath.empty())
		fDur = ProbeAudioDurationSeconds(asPickedFullPath);
	if(fDur > 0.05f)
	{
		aClip.mfDuration = cMath::Max(0.25f, fDur);
		return true;
	}
	return false;
}

void cScriptEventWorkspace::ComputeClipRects(std::vector<sClipDrawRect>& avOut) const
{
	avOut.clear();
	const cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq == NULL || mpTimelineCanvas == NULL) return;

	float fCanvasH = mpTimelineCanvas->GetSize().y;
	for(size_t i = 0; i < pSeq->mvClips.size(); ++i)
	{
		const cScriptEventClip& cl = pSeq->mvClips[i];
		const cEventClipTypeMeta& meta = cScriptEventProject::GetClipMeta(cl.mType);

		float fY = LaneToCanvasY(cl.mlLane) + 2.0f;
		float fH = kLaneH - 4.0f;
		if(fY + fH <= kRulerH || fY >= fCanvasH) continue;

		float fX = TimeToCanvasX(cl.mfStartTime);
		float fW = meta.mbHasDuration
			? cMath::Max(22.0f, cl.mfDuration * mfPixelsPerSec)
			: cMath::Max(32.0f, 0.65f * mfPixelsPerSec);

		sClipDrawRect r;
		r.mlClipId = cl.mlId;
		r.mfX = fX;
		r.mfY = fY;
		r.mfW = fW;
		r.mfH = fH;
		r.mbCanResize = meta.mbHasDuration;
		avOut.push_back(r);
	}
}

void cScriptEventWorkspace::GetAudioWaveArea(const sClipDrawRect& aRect, float& afOutTop, float& afOutH) const
{
	float fHdrH = (aRect.mfH >= 34.0f) ? 14.0f : 4.0f;
	afOutTop = aRect.mfY + fHdrH;
	afOutH = cMath::Max(12.0f, aRect.mfH - fHdrH - 3.0f);
}

cVector2f cScriptEventWorkspace::EnvPointToCanvas(const sClipDrawRect& aRect, const cAudioEnvPoint& aPt) const
{
	float fWTop, fWH;
	GetAudioWaveArea(aRect, fWTop, fWH);
	float fPadX = 6.0f;
	float fUsableW = cMath::Max(8.0f, aRect.mfW - fPadX * 2.0f);
	float fX = aRect.mfX + fPadX + cMath::Clamp(aPt.mfNormTime, 0.0f, 1.0f) * fUsableW;
	float fY = fWTop + (1.0f - cMath::Clamp(aPt.mfValue, 0.0f, 1.0f)) * (fWH - 4.0f) + 2.0f;
	return cVector2f(fX, fY);
}

bool cScriptEventWorkspace::HitTestEnvelopePoint(const cVector2f& avLocal, int& alOutClipId, int& alOutPtIdx) const
{
	alOutClipId = -1;
	alOutPtIdx = -1;
	const cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq == NULL || avLocal.x < kLaneHeaderW || avLocal.y < kRulerH) return false;

	std::vector<sClipDrawRect> vRects;
	ComputeClipRects(vRects);

	float fBestDistSq = 10.0f * 10.0f; // Generous 10px grab radius
	for(int i = (int)vRects.size() - 1; i >= 0; --i)
	{
		const sClipDrawRect& r = vRects[i];
		const cScriptEventClip* pClip = pSeq->FindClip(r.mlClipId);
		if(pClip == NULL || !pClip->IsAudioClip() || pClip->mvEnvPoints.empty()) continue;

		// Quick bounding reject with margin
		if(avLocal.x < r.mfX - 10.0f || avLocal.x > r.mfX + r.mfW + 10.0f ||
		   avLocal.y < r.mfY - 10.0f || avLocal.y > r.mfY + r.mfH + 10.0f)
			continue;

		for(size_t p = 0; p < pClip->mvEnvPoints.size(); ++p)
		{
			cVector2f vPt = EnvPointToCanvas(r, pClip->mvEnvPoints[p]);
			if(vPt.x < kLaneHeaderW) continue;
			float dx = avLocal.x - vPt.x;
			float dy = avLocal.y - vPt.y;
			float d2 = dx * dx + dy * dy;
			if(d2 <= fBestDistSq)
			{
				fBestDistSq = d2;
				alOutClipId = pClip->mlId;
				alOutPtIdx = (int)p;
			}
		}
	}
	return alOutClipId >= 0;
}

int cScriptEventWorkspace::HitTestClip(const cVector2f& avLocal, bool& abOutResizeEdge) const
{
	abOutResizeEdge = false;
	if(avLocal.x < kLaneHeaderW || avLocal.y < kRulerH) return -1;

	std::vector<sClipDrawRect> vRects;
	ComputeClipRects(vRects);
	for(int i = (int)vRects.size() - 1; i >= 0; --i)
	{
		const sClipDrawRect& r = vRects[i];
		if(avLocal.x >= r.mfX && avLocal.x <= r.mfX + r.mfW &&
		   avLocal.y >= r.mfY && avLocal.y <= r.mfY + r.mfH)
		{
			if(r.mbCanResize && avLocal.x >= r.mfX + r.mfW - 8.0f)
				abOutResizeEdge = true;
			return r.mlClipId;
		}
	}
	return -1;
}

//--------------------------------------------------------------------
// Real Audio Waveform Decoder & Cache (.ogg / .wav / .snt)
//--------------------------------------------------------------------

bool cScriptEventWorkspace::DecodeOggWaveform(const tWString& asFullPath, sAudioWaveformData& aOut)
{
	FILE* fp = cPlatform::OpenFile(asFullPath, _W("rb"));
	if(fp == NULL) return false;

	OggVorbis_File vf;
	if(ov_open_callbacks(fp, &vf, NULL, 0, OV_CALLBACKS_DEFAULT) < 0)
	{
		fclose(fp);
		return false;
	}

	vorbis_info* vi = ov_info(&vf, -1);
	if(vi == NULL || vi->channels <= 0 || vi->rate <= 0)
	{
		ov_clear(&vf);
		return false;
	}

	int lChannels = vi->channels;
	ogg_int64_t lTotalFrames = ov_pcm_total(&vf, -1);
	double dDur = ov_time_total(&vf, -1);
	if(dDur > 0.0) aOut.mfNaturalDuration = (float)dDur;

	aOut.mvPeaks.assign(kWaveformBins, 0.0f);

	// Cap decode work on very long ambience tracks by seeking cleanly across bins when > 15s!
	if(lTotalFrames > 0 && aOut.mfNaturalDuration > 14.0f)
	{
		char pcmBuf[4096];
		int lSection = 0;
		for(int bin = 0; bin < kWaveformBins; ++bin)
		{
			ogg_int64_t lTarget = (lTotalFrames * bin) / kWaveformBins;
			if(ov_pcm_seek(&vf, lTarget) == 0)
			{
				float fPeak = 0.0f;
				int lReads = 0;
				while(lReads < 3)
				{
					long lBytes = ov_read(&vf, pcmBuf, sizeof(pcmBuf), 0, 2, 1, &lSection);
					if(lBytes <= 0) break;
					const short* pS = (const short*)pcmBuf;
					long lSamples = lBytes / 2;
					for(long s = 0; s < lSamples; ++s)
					{
						float v = fabsf((float)pS[s]) / 32768.0f;
						if(v > fPeak) fPeak = v;
					}
					++lReads;
				}
				aOut.mvPeaks[bin] = fPeak;
			}
		}
	}
	else
	{
		std::vector<float> vRawPeaks;
		vRawPeaks.reserve(512);
		char pcmBuf[4096];
		int lSection = 0;
		ogg_int64_t lCurFrame = 0;

		while(true)
		{
			long lBytes = ov_read(&vf, pcmBuf, sizeof(pcmBuf), 0, 2, 1, &lSection);
			if(lBytes <= 0) break;
			const short* pS = (const short*)pcmBuf;
			long lFrames = lBytes / (2 * lChannels);
			if(lTotalFrames > 0)
			{
				for(long f = 0; f < lFrames; ++f)
				{
					float fFrameMax = 0.0f;
					for(int ch = 0; ch < lChannels; ++ch)
					{
						float v = fabsf((float)pS[f * lChannels + ch]) / 32768.0f;
						if(v > fFrameMax) fFrameMax = v;
					}
					int lBin = (int)(((lCurFrame + f) * kWaveformBins) / lTotalFrames);
					if(lBin >= 0 && lBin < kWaveformBins && fFrameMax > aOut.mvPeaks[lBin])
						aOut.mvPeaks[lBin] = fFrameMax;
				}
			}
			else
			{
				float fChunkMax = 0.0f;
				long lSamples = lBytes / 2;
				for(long s = 0; s < lSamples; ++s)
				{
					float v = fabsf((float)pS[s]) / 32768.0f;
					if(v > fChunkMax) fChunkMax = v;
				}
				vRawPeaks.push_back(fChunkMax);
			}
			lCurFrame += lFrames;
		}

		if(lTotalFrames <= 0 && !vRawPeaks.empty())
		{
			aOut.mfNaturalDuration = (float)lCurFrame / (float)vi->rate;
			for(int b = 0; b < kWaveformBins; ++b)
			{
				size_t idx = (size_t)((b * (int)vRawPeaks.size()) / kWaveformBins);
				if(idx >= vRawPeaks.size()) idx = vRawPeaks.size() - 1;
				aOut.mvPeaks[b] = vRawPeaks[idx];
			}
		}
	}

	ov_clear(&vf);

	// Gentle normalization so quiet whispers/ambiences remain visible
	float fMaxPeak = 0.0f;
	for(int i = 0; i < kWaveformBins; ++i)
		if(aOut.mvPeaks[i] > fMaxPeak) fMaxPeak = aOut.mvPeaks[i];
	if(fMaxPeak > 0.001f)
	{
		float fScale = (fMaxPeak < 0.75f) ? (0.85f / fMaxPeak) : (1.0f / fMaxPeak);
		for(int i = 0; i < kWaveformBins; ++i)
			aOut.mvPeaks[i] = cMath::Clamp(aOut.mvPeaks[i] * fScale, 0.0f, 1.0f);
	}

	aOut.mbValid = (fMaxPeak > 0.0001f);
	return aOut.mbValid;
}

bool cScriptEventWorkspace::DecodeWavWaveform(const tWString& asFullPath, sAudioWaveformData& aOut)
{
	FILE* fp = cPlatform::OpenFile(asFullPath, _W("rb"));
	if(fp == NULL) return false;

	fseek(fp, 0, SEEK_END);
	long lFileSize = ftell(fp);
	fseek(fp, 0, SEEK_SET);
	if(lFileSize < 44)
	{
		fclose(fp);
		return false;
	}

	unsigned char hdr[12];
	if(fread(hdr, 1, 12, fp) != 12 || memcmp(hdr, "RIFF", 4) != 0 || memcmp(hdr + 8, "WAVE", 4) != 0)
	{
		fclose(fp);
		return false;
	}

	unsigned short uChannels = 1;
	unsigned int uSampleRate = 44100;
	unsigned short uBitsPerSample = 16;
	unsigned int uDataSize = 0;
	long lDataOffset = -1;

	while(!feof(fp))
	{
		long lPos = ftell(fp);
		if(lPos < 0 || lPos + 8 > lFileSize) break;

		unsigned char chHdr[8];
		if(fread(chHdr, 1, 8, fp) != 8) break;
		unsigned int uChunkSz = (unsigned int)chHdr[4] | ((unsigned int)chHdr[5] << 8) |
								((unsigned int)chHdr[6] << 16) | ((unsigned int)chHdr[7] << 24);
		long lRemaining = lFileSize - (lPos + 8);
		if((unsigned long long)uChunkSz > (unsigned long long)lRemaining)
		{
			if(memcmp(chHdr, "data", 4) == 0 && lRemaining > 0)
			{
				lDataOffset = ftell(fp);
				uDataSize = (unsigned int)lRemaining;
			}
			break;
		}
		long lPaddedSkip = (long)uChunkSz + (long)(uChunkSz & 1u);

		if(memcmp(chHdr, "fmt ", 4) == 0 && uChunkSz >= 16)
		{
			unsigned char fmt[16];
			if(fread(fmt, 1, 16, fp) != 16) break;
			uChannels      = (unsigned short)(fmt[2] | (fmt[3] << 8));
			uSampleRate    = (unsigned int)fmt[4] | ((unsigned int)fmt[5] << 8) | ((unsigned int)fmt[6] << 16) | ((unsigned int)fmt[7] << 24);
			uBitsPerSample = (unsigned short)(fmt[14] | (fmt[15] << 8));
			long lExtra = lPaddedSkip - 16;
			if(lExtra > 0 && fseek(fp, lExtra, SEEK_CUR) != 0) break;
		}
		else if(memcmp(chHdr, "data", 4) == 0)
		{
			lDataOffset = ftell(fp);
			uDataSize = uChunkSz;
			break;
		}
		else
		{
			if(lPaddedSkip <= 0 || fseek(fp, lPaddedSkip, SEEK_CUR) != 0) break;
		}
	}

	if(lDataOffset < 0 || uDataSize == 0 || uChannels == 0 || uSampleRate == 0 || (uBitsPerSample != 8 && uBitsPerSample != 16))
	{
		fclose(fp);
		return false;
	}

	unsigned int uBytesPerFrame = uChannels * (uBitsPerSample / 8);
	unsigned int uTotalFrames = uDataSize / (uBytesPerFrame > 0u ? uBytesPerFrame : 1u);
	aOut.mfNaturalDuration = (float)uTotalFrames / (float)uSampleRate;
	aOut.mvPeaks.assign(kWaveformBins, 0.0f);

	fseek(fp, lDataOffset, SEEK_SET);
	unsigned char buf[4096];
	unsigned int uCurFrame = 0;
	unsigned int uRemaining = uDataSize;
	while(uRemaining > 0)
	{
		size_t toRead = (std::min)((size_t)sizeof(buf), (size_t)uRemaining);
		toRead = (toRead / uBytesPerFrame) * uBytesPerFrame;
		if(toRead == 0) break;
		size_t got = fread(buf, 1, toRead, fp);
		if(got < uBytesPerFrame) break;
		uRemaining -= (unsigned int)got;
		unsigned int lFrames = (unsigned int)(got / uBytesPerFrame);

		for(unsigned int f = 0; f < lFrames; ++f)
		{
			float fPeak = 0.0f;
			for(unsigned short ch = 0; ch < uChannels; ++ch)
			{
				float v = 0.0f;
				if(uBitsPerSample == 16)
				{
					size_t off = (f * uChannels + ch) * 2;
					short s = (short)(buf[off] | (buf[off + 1] << 8));
					v = fabsf((float)s) / 32768.0f;
				}
				else
				{
					size_t off = f * uChannels + ch;
					v = fabsf(((float)buf[off] - 128.0f) / 128.0f);
				}
				if(v > fPeak) fPeak = v;
			}
			int lBin = (int)(((unsigned long long)(uCurFrame + f) * kWaveformBins) / (uTotalFrames > 0u ? uTotalFrames : 1u));
			if(lBin >= 0 && lBin < kWaveformBins && fPeak > aOut.mvPeaks[lBin])
				aOut.mvPeaks[lBin] = fPeak;
		}
		uCurFrame += lFrames;
	}
	fclose(fp);

	float fMaxPeak = 0.0f;
	for(int i = 0; i < kWaveformBins; ++i)
		if(aOut.mvPeaks[i] > fMaxPeak) fMaxPeak = aOut.mvPeaks[i];
	if(fMaxPeak > 0.001f)
	{
		float fScale = (fMaxPeak < 0.75f) ? (0.85f / fMaxPeak) : (1.0f / fMaxPeak);
		for(int i = 0; i < kWaveformBins; ++i)
			aOut.mvPeaks[i] = cMath::Clamp(aOut.mvPeaks[i] * fScale, 0.0f, 1.0f);
	}
	aOut.mbValid = (fMaxPeak > 0.0001f);
	return aOut.mbValid;
}

const cScriptEventWorkspace::sAudioWaveformData* cScriptEventWorkspace::GetOrLoadWaveform(const tString& asAudioFile)
{
	if(asAudioFile.empty()) return NULL;
	tString sKey = cString::ToLowerCase(asAudioFile);
	std::map<tString, sAudioWaveformData>::iterator it = mmapWaveformCache.find(sKey);
	if(it != mmapWaveformCache.end())
		return it->second.mbValid ? &it->second : NULL;

	sAudioWaveformData data;
	if(mpEditor && mpEditor->GetEngine() && mpEditor->GetEngine()->GetResources())
	{
		cResources* pRes = mpEditor->GetEngine()->GetResources();
		cFileSearcher* pFS = pRes->GetFileSearcher();
		tString sAudioRef = asAudioFile;
		tString sExt = cString::ToLowerCase(cString::GetFileExt(sAudioRef));

		// Resolve .snt sound entity -> underlying .ogg / .wav asset
		if(sExt == "snt" || sExt.empty())
		{
			cSoundEntityData* pSnt = pRes->GetSoundEntityManager()->CreateSoundEntity(sAudioRef);
			if(pSnt)
			{
				tString sMain = pSnt->GetRandomSoundName(eSoundEntityType_Main, false);
				if(!sMain.empty()) sAudioRef = sMain;
				pRes->GetSoundEntityManager()->Destroy(pSnt);
			}
		}

		tWString sFullPath;
		if(pFS)
		{
			sFullPath = pFS->GetFilePath(sAudioRef);
			if(sFullPath.empty() && cString::GetFileExt(sAudioRef).empty())
			{
				sFullPath = pFS->GetFilePath(sAudioRef + ".ogg");
				if(sFullPath.empty()) sFullPath = pFS->GetFilePath(sAudioRef + ".wav");
			}
		}
		if(sFullPath.empty())
		{
			tWString sDirect = cString::To16Char(sAudioRef);
			if(cPlatform::FileExists(sDirect)) sFullPath = sDirect;
		}

		if(!sFullPath.empty())
		{
			tString sPathExt = cString::ToLowerCase(cString::To8Char(cString::GetFileExtW(sFullPath)));
			if(sPathExt == "ogg")
				DecodeOggWaveform(sFullPath, data);
			else if(sPathExt == "wav")
				DecodeWavWaveform(sFullPath, data);
		}
	}

	mmapWaveformCache[sKey] = data;
	return mmapWaveformCache[sKey].mbValid ? &mmapWaveformCache[sKey] : NULL;
}

//--------------------------------------------------------------------
// Rendering: Live Storyboard Preview Monitor & Timeline Canvas
//--------------------------------------------------------------------

void cScriptEventWorkspace::DrawRectBorder(const cVector3f& avPos, const cVector2f& avSz, const cColor& aCol)
{
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(avPos.x, avPos.y, avPos.z), cVector2f(avSz.x, 1.0f), aCol);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(avPos.x, avPos.y + avSz.y - 1.0f, avPos.z), cVector2f(avSz.x, 1.0f), aCol);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(avPos.x, avPos.y, avPos.z), cVector2f(1.0f, avSz.y), aCol);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(avPos.x + avSz.x - 1.0f, avPos.y, avPos.z), cVector2f(1.0f, avSz.y), aCol);
}

void cScriptEventWorkspace::DrawLineSegment(const cVector2f& avA, const cVector2f& avB, float afZ, float afThickness, const cColor& aCol)
{
	float dx = avB.x - avA.x;
	float dy = avB.y - avA.y;
	float fDist = sqrtf(dx * dx + dy * dy);
	if(fDist < 0.5f) return;

	if(fabsf(dy) < 0.75f)
	{
		float x0 = cMath::Min(avA.x, avB.x);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(x0, avA.y - afThickness * 0.5f, afZ), cVector2f(fabsf(dx), afThickness), aCol);
		return;
	}

	int lSteps = cMath::Clamp((int)(fDist / 2.0f), 2, 140);
	float fHalf = afThickness * 0.5f;
	for(int i = 0; i <= lSteps; ++i)
	{
		float t = (float)i / (float)lSteps;
		float px = avA.x + dx * t;
		float py = avA.y + dy * t;
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(px - fHalf, py - fHalf, afZ), cVector2f(afThickness, afThickness), aCol);
	}
}

void cScriptEventWorkspace::DrawPreviewMonitor()
{
	if(mpPreviewCanvas == NULL || mpWhiteGfx == NULL) return;
	iFontData* pFont = mpUiFont ? mpUiFont : mpCodeFont;
	if(pFont == NULL) return;

	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	cVector3f vPos = mpPreviewCanvas->GetGlobalPosition();
	cVector2f vSz  = mpPreviewCanvas->GetSize();
	float fZ = vPos.z + 0.4f;

	// Compute live visual state at mfPlayheadTime!
	float fFadeBlack = 0.0f;
	float fSepia = 0.0f;
	float fSanityPulse = 0.0f;
	float fShake = 0.0f;
	float fFovMul = 1.0f;
	float fRollDeg = 0.0f;
	float fHeadY = 0.0f;
	bool bFrozen = false;
	bool bCamDollyActive = false;
	float fCamDollyT = 0.0f;
	tString sCamDollyLabel;
	tString sCamCutArea;
	tString sLookAtTarget;
	tString sActiveSubtitle;
	std::vector<tString> vActiveCues;
	cColor colLightPulse(0, 0, 0, 0);

	const cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq)
	{
		for(size_t i = 0; i < pSeq->mvClips.size(); ++i)
		{
			const cScriptEventClip& cl = pSeq->mvClips[i];
			float t = mfPlayheadTime;
			float tEnd = cl.mfStartTime + cMath::Max(0.35f, cl.mfDuration);
			bool bActive = (t >= cl.mfStartTime && t <= tEnd);
			bool bPulse  = (t >= cl.mfStartTime && t <= cl.mfStartTime + 0.9f);

			switch(cl.mType)
			{
			case eEventClip_CameraMove:
				if(bActive)
				{
					bCamDollyActive = true;
					float u = cMath::Clamp((t - cl.mfStartTime) / cMath::Max(0.1f, cl.mfDuration), 0.0f, 1.0f);
					fCamDollyT = cl.mbFlag1 ? (u * u * (3.0f - 2.0f * u)) : u;
					tString sFrom = (cl.msFile.empty() || cl.msFile == "<Current Player Pos>") ? "Player" : cl.msFile;
					sCamDollyLabel = sFrom + " -> " + cl.msTarget;
					if(!cl.msTextEntry.empty()) sLookAtTarget = cl.msTextEntry;
				}
				break;

			case eEventClip_CameraCut:
				if(bActive)
				{
					sCamCutArea = cl.msTarget;
					if(!cl.msTextEntry.empty()) sLookAtTarget = cl.msTextEntry;
				}
				break;

			case eEventClip_CameraRoll:
				if(bActive) fRollDeg = cl.mfVal1;
				break;

			case eEventClip_HeadMove:
				if(bActive) fHeadY = cl.mfVal1;
				break;

			case eEventClip_ScreenFade:
				if(t >= cl.mfStartTime)
				{
					float fOut = cMath::Max(0.05f, cl.mfVal1);
					float fIn  = cMath::Max(0.05f, cl.mfVal2);
					if(t < cl.mfStartTime + fOut)
						fFadeBlack = cMath::Max(fFadeBlack, (t - cl.mfStartTime) / fOut);
					else if(!cl.mbFlag1 || t <= tEnd)
						fFadeBlack = 1.0f;
					else if(t < tEnd + fIn)
						fFadeBlack = cMath::Max(fFadeBlack, 1.0f - (t - tEnd) / fIn);
				}
				break;

			case eEventClip_FlashbackFX:
				if(bActive)
				{
					float fFadeEdge = cMath::Min(0.8f, cMath::Max(0.15f, cl.mfDuration * 0.2f));
					float fIn = cMath::Clamp((t - cl.mfStartTime) / fFadeEdge, 0.0f, 1.0f);
					float fOut = cMath::Clamp((tEnd - t) / fFadeEdge, 0.0f, 1.0f);
					float fEnv = fIn * fOut;
					fSepia = cMath::Max(fSepia, cMath::Clamp(cl.mfVal1, 0.0f, 1.0f) * fEnv);
				}
				break;

			case eEventClip_ScreenShake:
				if(bActive)
					fShake = cMath::Max(fShake, cl.mfVal1);
				break;

			case eEventClip_FadeFOV:
				if(bActive)
					fFovMul = cMath::Clamp(cl.mfVal1, 0.45f, 1.4f);
				break;

			case eEventClip_FreezePlayer:
				if(bActive) bFrozen = true;
				break;

			case eEventClip_LookAt:
				if(bActive) sLookAtTarget = cl.msTarget;
				break;

			case eEventClip_Subtitle:
			case eEventClip_VoiceLine:
				if(bActive && !cl.msTextBody.empty())
					sActiveSubtitle = cl.msTextBody;
				if(cl.mType == eEventClip_VoiceLine && bActive)
					vActiveCues.push_back("VOICE: " + cl.msFile);
				break;

			case eEventClip_PlaySound:
			case eEventClip_PlayGuiSound:
				if(bPulse) vActiveCues.push_back("SFX: " + cl.msFile);
				break;

			case eEventClip_PlayMusic:
				if(bActive) vActiveCues.push_back("MUSIC: " + cl.msFile);
				break;

			case eEventClip_SetEntityActive:
				if(bPulse) vActiveCues.push_back((cl.mbFlag1 ? "SPAWN: " : "HIDE: ") + cl.msTarget);
				break;

			case eEventClip_DoorSlam:
				if(bPulse) vActiveCues.push_back("DOOR SLAM: " + cl.msTarget);
				break;

			case eEventClip_FadeLight:
				if(bActive)
				{
					colLightPulse = cl.mColor;
					colLightPulse.a = 0.25f;
					vActiveCues.push_back("LIGHT: " + cl.msTarget);
				}
				break;

			case eEventClip_ToggleLamp:
				if(bPulse) vActiveCues.push_back((cl.mbFlag1 ? "LAMP ON: " : "LAMP OFF: ") + cl.msTarget);
				break;

			case eEventClip_SanityHit:
				if(t >= cl.mfStartTime && t <= cl.mfStartTime + 1.4f)
				{
					float uS = (t - cl.mfStartTime) / 1.4f;
					float fEnv = (uS < 0.15f) ? (uS / 0.15f) : (1.0f - (uS - 0.15f) / 0.85f);
					fSanityPulse = cMath::Max(fSanityPulse, cMath::Clamp(fEnv, 0.0f, 1.0f));
				}
				if(bPulse) vActiveCues.push_back("SANITY -" + cString::ToString((int)cl.mfVal1));
				break;

			default:
				if(bPulse) vActiveCues.push_back(cl.msLabel);
				break;
			}
		}
	}

	// Centered 16:9 cinema viewport inside preview canvas
	float fPad = 8.0f;
	float fMonH = cMath::Max(60.0f, vSz.y - fPad * 2.0f);
	float fMonW = cMath::Min(vSz.x - fPad * 2.0f, fMonH * (16.0f / 9.0f));
	bool bDrawingLive3D = (mbLive3DEnabled && mpLive3DGfx != NULL && mpLive3DWorld != NULL);
	// In 3D mode, camera itself shakes in 3D space (no jagged 2D frame shake!)
	float fShakeX = (!bDrawingLive3D && fShake > 0.001f) ? sinf(mfPlayheadTime * 48.0f) * cMath::Min(9.0f, fShake * 65.0f) : 0.0f;
	float fShakeY = (!bDrawingLive3D && fShake > 0.001f) ? cosf(mfPlayheadTime * 61.0f) * cMath::Min(6.0f, fShake * 45.0f) : 0.0f;
	float fMonX = vPos.x + (vSz.x - fMonW) * 0.5f + fShakeX;
	float fMonY = vPos.y + (vSz.y - fMonH) * 0.5f + fShakeY;

	if(bDrawingLive3D)
	{
		// Clean, authentic in-game 3D footage of the currently open Level Editor map!
		mpSet->DrawGfx(mpLive3DGfx, cVector3f(fMonX, fMonY, fZ), cVector2f(fMonW, fMonH), cColor(1.0f, 1.0f, 1.0f, 1.0f));

		// Soft Amnesia-style 4-edge cinematic darkness vignette
		const float fVigH = fMonH * 0.14f;
		const float fVigW = fMonW * 0.08f;
		for(int s = 0; s < 3; ++s)
		{
			float k = (float)(3 - s) / 3.0f;
			float a = 0.12f * k;
			float bh = fVigH * (0.35f + 0.32f * s);
			float bw = fVigW * (0.35f + 0.32f * s);
			cColor colV(0.0f, 0.0f, 0.0f, a);
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fMonX, fMonY, fZ + 0.02f), cVector2f(fMonW, bh), colV);
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fMonX, fMonY + fMonH - bh, fZ + 0.02f), cVector2f(fMonW, bh), colV);
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fMonX, fMonY, fZ + 0.02f), cVector2f(bw, fMonH), colV);
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fMonX + fMonW - bw, fMonY, fZ + 0.02f), cVector2f(bw, fMonH), colV);
		}

		// FlashbackFX smooth amber sepia + soft nostalgic bloom border
		if(fSepia > 0.008f)
		{
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fMonX, fMonY, fZ + 0.04f), cVector2f(fMonW, fMonH),
				cColor(0.46f, 0.32f, 0.13f, cMath::Clamp(fSepia * 0.42f, 0.0f, 0.46f)));
			float fGlow = fMonH * 0.10f;
			cColor colDream(0.82f, 0.65f, 0.34f, cMath::Clamp(fSepia * 0.16f, 0.0f, 0.20f));
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fMonX, fMonY, fZ + 0.05f), cVector2f(fMonW, fGlow), colDream);
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fMonX, fMonY + fMonH - fGlow, fZ + 0.05f), cVector2f(fMonW, fGlow), colDream);
		}

		// SanityHit dark crimson/violet dread pulse
		if(fSanityPulse > 0.01f)
		{
			cColor colSan(0.36f, 0.04f, 0.10f, fSanityPulse * 0.34f);
			float fEdge = fMonH * 0.18f;
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fMonX, fMonY, fZ + 0.06f), cVector2f(fMonW, fEdge), colSan);
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fMonX, fMonY + fMonH - fEdge, fZ + 0.06f), cVector2f(fMonW, fEdge), colSan);
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fMonX, fMonY, fZ + 0.06f), cVector2f(fEdge, fMonH), colSan);
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fMonX + fMonW - fEdge, fMonY, fZ + 0.06f), cVector2f(fEdge, fMonH), colSan);
		}

		// Subtle in-game Amnesia center crosshair dot (hidden when player controls are frozen!)
		if(!bFrozen)
		{
			float fCX = fMonX + fMonW * 0.5f;
			float fCY = fMonY + fMonH * 0.5f;
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fCX - 1.5f, fCY - 1.5f, fZ + 0.15f), cVector2f(3.0f, 3.0f), cColor(0.95f, 0.94f, 0.88f, 0.38f));
		}

		// Fade-to-black curtain
		if(fFadeBlack > 0.005f)
		{
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fMonX, fMonY, fZ + 0.25f), cVector2f(fMonW, fMonH),
				cColor(0.0f, 0.0f, 0.0f, cMath::Clamp(fFadeBlack, 0.0f, 0.98f)));
		}

		// Unobtrusive LIVE 3D badge in top-right corner
		tWString sBadge = mbLive3DLanternOn ? _W("LIVE 3D | LANTERN") : _W("LIVE 3D");
		float fBadgeW = mbLive3DLanternOn ? 104.0f : 52.0f;
		float fBx = fMonX + fMonW - fBadgeW - 6.0f;
		float fBy = fMonY + 6.0f;
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fBx, fBy, fZ + 0.30f), cVector2f(fBadgeW, 15.0f), cColor(0.03f, 0.08f, 0.06f, 0.65f));
		DrawRectBorder(cVector3f(fBx, fBy, fZ + 0.32f), cVector2f(fBadgeW, 15.0f),
			mbLive3DLanternOn ? cColor(0.95f, 0.78f, 0.32f, 0.85f) : cColor(0.20f, 0.85f, 0.50f, 0.75f));
		mpSet->DrawFont(sBadge, pFont, cVector3f(fBx + fBadgeW * 0.5f, fBy + 2.0f, fZ + 0.35f),
			cVector2f(9.0f, 9.0f), mbLive3DLanternOn ? cColor(1.0f, 0.90f, 0.55f, 0.95f) : cColor(0.45f, 1.0f, 0.70f, 0.95f), eFontAlign_Center);

		// Authentic Amnesia-style bottom subtitle (soft drop shadow, warm off-white text)
		if(!sActiveSubtitle.empty())
		{
			float fSubY = fMonY + fMonH - 26.0f;
			tWString sSubFit = FitTextToWidth(pFont, cString::To16Char(sActiveSubtitle), cVector2f(12.5f, 12.5f), fMonW - 32.0f);
			mpSet->DrawFont(sSubFit, pFont, cVector3f(fMonX + fMonW * 0.5f + 1.0f, fSubY + 1.0f, fZ + 0.36f), cVector2f(12.5f, 12.5f),
				cColor(0.0f, 0.0f, 0.0f, 0.88f), eFontAlign_Center);
			mpSet->DrawFont(sSubFit, pFont, cVector3f(fMonX + fMonW * 0.5f, fSubY, fZ + 0.38f), cVector2f(12.5f, 12.5f),
				cColor(0.96f, 0.93f, 0.82f, 0.98f), eFontAlign_Center);
		}
		else if(pSeq == NULL)
		{
			mpSet->DrawFont(_W("EVENT CREATOR — Click '+ New' or '+ Preset' to direct a live 3D Amnesia sequence"), pFont,
				cVector3f(fMonX + fMonW * 0.5f, fMonY + fMonH - 22.0f, fZ + 0.38f), cVector2f(11.0f, 11.0f), cColor(0.85f, 0.88f, 0.92f, 0.85f), eFontAlign_Center);
		}

		// Crisp outer monitor frame
		DrawRectBorder(cVector3f(fMonX, fMonY, fZ + 0.40f), cVector2f(fMonW, fMonH),
			mbPlaying ? pal.mAccent : pal.mBorderStrong);
		return;
	}

	// Fallback stylized 2D stage backdrop when 3D Live is toggled off or no map is loaded
	{
		cColor colSky(0.08f, 0.095f, 0.13f, 1.0f);
		cColor colFloor(0.055f, 0.062f, 0.082f, 1.0f);
		if(colLightPulse.a > 0.01f)
		{
			colSky = BlendCol(colSky, colLightPulse, 0.35f);
			colFloor = BlendCol(colFloor, colLightPulse, 0.28f);
		}
		if(fSepia > 0.01f)
		{
			cColor sepTint(0.32f, 0.24f, 0.13f, 1.0f);
			colSky = BlendCol(colSky, sepTint, fSepia * 0.65f);
			colFloor = BlendCol(colFloor, sepTint * 0.65f, fSepia * 0.65f);
		}

		float fHorizonY = fMonY + fMonH * 0.54f - cMath::Clamp(fHeadY * 14.0f, -22.0f, 22.0f);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fMonX, fMonY, fZ), cVector2f(fMonW, cMath::Clamp(fHorizonY - fMonY, 2.0f, fMonH)), colSky);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fMonX, fHorizonY, fZ), cVector2f(fMonW, cMath::Max(0.0f, fMonY + fMonH - fHorizonY)), colFloor);

		// Horizon line (tilts live when Camera Roll is active!)
		cColor colGrid(0.35f, 0.42f, 0.55f, 0.28f);
		if(cMath::Abs(fRollDeg) > 0.5f)
		{
			float fRad = cMath::Clamp(fRollDeg, -60.0f, 60.0f) * 3.14159265f / 180.0f;
			float fDy = sinf(fRad) * (fMonW * 0.36f);
			DrawLineSegment(cVector2f(fMonX + 14.0f, fHorizonY - fDy), cVector2f(fMonX + fMonW - 14.0f, fHorizonY + fDy),
				fZ + 0.08f, 1.5f, cColor(0.28f, 0.80f, 0.98f, 0.55f));
		}
		else
		{
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fMonX, fHorizonY, fZ + 0.05f), cVector2f(fMonW, 1.0f), colGrid);
		}
	}

	// Live Camera Dolly motion rail in preview monitor!
	if(bCamDollyActive)
	{
		float fRailW = fMonW * 0.62f;
		float fRailX = fMonX + (fMonW - fRailW) * 0.5f;
		float fRailY = fMonY + fMonH * 0.30f;
		cColor colRail(0.22f, 0.72f, 0.96f, 0.85f);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fRailX, fRailY, fZ + 0.14f), cVector2f(fRailW, 2.0f), cColor(0.22f, 0.72f, 0.96f, 0.38f));
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fRailX, fRailY, fZ + 0.16f), cVector2f(fRailW * fCamDollyT, 2.0f), colRail);
		float fDotX = fRailX + fRailW * fCamDollyT;
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fDotX - 4.0f, fRailY - 3.0f, fZ + 0.18f), cVector2f(8.0f, 8.0f), cColor(0.96f, 0.99f, 1.0f, 1.0f));
		char dbuf[128];
		snprintf(dbuf, sizeof(dbuf), "DOLLY: %s (%d%%)", sCamDollyLabel.c_str(), (int)(fCamDollyT * 100.0f + 0.5f));
		mpSet->DrawFont(cString::To16Char(dbuf), pFont, cVector3f(fMonX + fMonW * 0.5f, fRailY - 16.0f, fZ + 0.20f),
			cVector2f(10.5f, 10.5f), colRail, eFontAlign_Center);
	}

	// Camera Cut viewfinder brackets
	if(!sCamCutArea.empty())
	{
		cColor colCut(0.26f, 0.82f, 0.98f, 0.70f);
		float bx0 = fMonX + 10.0f, by0 = fMonY + 26.0f, bx1 = fMonX + fMonW - 10.0f, by1 = fMonY + fMonH - 10.0f;
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(bx0, by0, fZ + 0.14f), cVector2f(14.0f, 2.0f), colCut);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(bx0, by0, fZ + 0.14f), cVector2f(2.0f, 14.0f), colCut);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(bx1 - 14.0f, by0, fZ + 0.14f), cVector2f(14.0f, 2.0f), colCut);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(bx1 - 2.0f, by0, fZ + 0.14f), cVector2f(2.0f, 14.0f), colCut);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(bx0, by1 - 2.0f, fZ + 0.14f), cVector2f(14.0f, 2.0f), colCut);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(bx0, by1 - 14.0f, fZ + 0.14f), cVector2f(2.0f, 14.0f), colCut);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(bx1 - 14.0f, by1 - 2.0f, fZ + 0.14f), cVector2f(14.0f, 2.0f), colCut);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(bx1 - 2.0f, by1 - 14.0f, fZ + 0.14f), cVector2f(2.0f, 14.0f), colCut);
	}
	float fZoomBoxScale = cMath::Clamp(fFovMul, 0.5f, 1.0f);
	if(cMath::Abs(fZoomBoxScale - 1.0f) > 0.02f)
	{
		float fZW = fMonW * fZoomBoxScale;
		float fZH = fMonH * fZoomBoxScale;
		DrawRectBorder(cVector3f(fMonX + (fMonW - fZW) * 0.5f, fMonY + (fMonH - fZH) * 0.5f, fZ + 0.12f),
			cVector2f(fZW, fZH), cColor(0.22f, 0.72f, 0.95f, 0.45f));
	}

	// Center crosshair / LookAt reticle
	float fCX = fMonX + fMonW * 0.5f;
	float fCY = fMonY + fMonH * 0.48f;
	if(!sLookAtTarget.empty())
	{
		cColor colLook(0.26f, 0.80f, 0.98f, 0.90f);
		DrawRectBorder(cVector3f(fCX - 12.0f, fCY - 12.0f, fZ + 0.15f), cVector2f(24.0f, 24.0f), colLook);
		mpSet->DrawFont(cString::To16Char("LOOK AT: " + sLookAtTarget), pFont,
			cVector3f(fCX, fCY + 16.0f, fZ + 0.2f), cVector2f(11.0f, 11.0f), colLook, eFontAlign_Center);
	}
	else
	{
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fCX - 3.0f, fCY, fZ + 0.15f), cVector2f(7.0f, 1.0f), cColor(1, 1, 1, 0.35f));
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fCX, fCY - 3.0f, fZ + 0.15f), cVector2f(1.0f, 7.0f), cColor(1, 1, 1, 0.35f));
	}

	// Fade-to-black curtain
	if(fFadeBlack > 0.005f)
	{
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fMonX, fMonY, fZ + 0.25f), cVector2f(fMonW, fMonH),
			cColor(0.0f, 0.0f, 0.0f, cMath::Clamp(fFadeBlack, 0.0f, 0.96f)));
	}

	// Active HUD status pills along top of preview
	float fPillX = fMonX + 6.0f;
	float fPillY = fMonY + 6.0f;
	auto DrawHudPill = [&](const tString& asTxt, const cColor& aCol)
	{
		tWString sW = cString::To16Char(asTxt);
		float fW = pFont->GetLength(cVector2f(10.5f, 10.5f), sW.c_str()) + 12.0f;
		if(fPillX + fW > fMonX + fMonW - 6.0f) return;
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fPillX, fPillY, fZ + 0.30f), cVector2f(fW, 17.0f), cColor(aCol.r * 0.25f, aCol.g * 0.25f, aCol.b * 0.25f, 0.88f));
		DrawRectBorder(cVector3f(fPillX, fPillY, fZ + 0.32f), cVector2f(fW, 17.0f), aCol);
		mpSet->DrawFont(sW, pFont, cVector3f(fPillX + 6.0f, fPillY + 3.0f, fZ + 0.35f), cVector2f(10.5f, 10.5f), cColor(0.95f, 0.97f, 1.0f, 1.0f), eFontAlign_Left);
		fPillX += fW + 5.0f;
	};

	if(bFrozen) DrawHudPill("PLAYER FROZEN", cColor(0.24f, 0.72f, 0.96f, 1.0f));
	if(!sCamCutArea.empty()) DrawHudPill("CAM CUT: " + sCamCutArea, cColor(0.24f, 0.80f, 0.98f, 1.0f));
	if(cMath::Abs(fRollDeg) > 0.5f) DrawHudPill("ROLL " + cString::ToString((int)fRollDeg) + " deg", cColor(0.24f, 0.72f, 0.96f, 1.0f));
	if(cMath::Abs(fHeadY) > 0.05f)
	{
		char hbuf[32];
		snprintf(hbuf, sizeof(hbuf), "HEAD Y %.1fm", fHeadY);
		DrawHudPill(hbuf, cColor(0.24f, 0.72f, 0.96f, 1.0f));
	}
	if(fSepia > 0.05f) DrawHudPill("FLASHBACK FX", cColor(0.92f, 0.72f, 0.30f, 1.0f));
	if(fFadeBlack > 0.05f) DrawHudPill("FADE", cColor(0.75f, 0.78f, 0.86f, 1.0f));
	if(fShake > 0.005f) DrawHudPill("SHAKE", cColor(0.94f, 0.42f, 0.36f, 1.0f));
	for(size_t i = 0; i < vActiveCues.size() && i < 3; ++i)
		DrawHudPill(vActiveCues[i], pal.mAccent);

	// Cinematic bottom subtitle bar
	if(!sActiveSubtitle.empty())
	{
		float fSubH = 26.0f;
		float fSubY = fMonY + fMonH - fSubH - 6.0f;
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fMonX + 12.0f, fSubY, fZ + 0.34f), cVector2f(fMonW - 24.0f, fSubH), cColor(0.0f, 0.0f, 0.0f, 0.74f));
		tWString sSubFit = FitTextToWidth(pFont, cString::To16Char(sActiveSubtitle), cVector2f(12.0f, 12.0f), fMonW - 36.0f);
		mpSet->DrawFont(sSubFit, pFont, cVector3f(fMonX + fMonW * 0.5f, fSubY + 6.0f, fZ + 0.38f), cVector2f(12.0f, 12.0f),
			cColor(0.97f, 0.94f, 0.84f, 1.0f), eFontAlign_Center);
	}
	else if(pSeq == NULL)
	{
		mpSet->DrawFont(_W("EVENT CREATOR PREVIEW — Click '+ New' or '+ Preset' to build an Amnesia sequence"), pFont,
			cVector3f(fMonX + fMonW * 0.5f, fMonY + fMonH - 22.0f, fZ + 0.38f), cVector2f(11.0f, 11.0f), pal.mTextMuted, eFontAlign_Center);
	}

	// Crisp outer monitor frame
	DrawRectBorder(cVector3f(fMonX, fMonY, fZ + 0.40f), cVector2f(fMonW, fMonH),
		mbPlaying ? pal.mAccent : pal.mBorderStrong);
}

void cScriptEventWorkspace::DrawTimelineCanvas()
{
	if(mpTimelineCanvas == NULL || mpWhiteGfx == NULL) return;
	iFontData* pFont = mpUiFont ? mpUiFont : mpCodeFont;
	if(pFont == NULL) return;

	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	cVector3f vPos = mpTimelineCanvas->GetGlobalPosition();
	cVector2f vSz  = mpTimelineCanvas->GetSize();
	float fZ = vPos.z + 0.3f;
	float fHeaderRight = vPos.x + kLaneHeaderW;
	float fCanvasRight = vPos.x + vSz.x;
	float fRulerBottom = vPos.y + kRulerH;
	float fCanvasBottom = vPos.y + vSz.y;

	const cScriptEventSequence* pSeq = GetActiveSequence();

	// Determine active drag highlight lane (if dragging a clip or dragging from palette)
	int lHighlightLane = -1;
	cColor colHighlight(pal.mAccent.r, pal.mAccent.g, pal.mAccent.b, 0.14f);
	if(mDragMode == eDragMode_MoveClip && pSeq)
	{
		if(const cScriptEventClip* pDrag = pSeq->FindClip(mlDragClipId))
		{
			lHighlightLane = pDrag->mlLane;
			cColor cT = cScriptEventProject::GetTrackColor(pDrag->mTrack);
			colHighlight = cColor(cT.r, cT.g, cT.b, 0.13f);
		}
	}
	else if(mbPaletteDragging &&
			mvPaletteDragCur.x >= fHeaderRight && mvPaletteDragCur.x <= fCanvasRight &&
			mvPaletteDragCur.y >= fRulerBottom && mvPaletteDragCur.y <= fCanvasBottom)
	{
		lHighlightLane = CanvasYToLane(mvPaletteDragCur.y - vPos.y);
		cColor cT = cScriptEventProject::GetTrackColor(cScriptEventProject::GetClipMeta(mPaletteDragType).mTrack);
		colHighlight = cColor(cT.r, cT.g, cT.b, 0.13f);
	}

	// Determine which lanes have clips (for subtle colored indicator bar on Track 1..50 headers)
	int vlLaneHasTrack[kEventTimelineLaneCount];
	for(int i = 0; i < kEventTimelineLaneCount; ++i) vlLaneHasTrack[i] = -1;
	if(pSeq)
	{
		for(size_t i = 0; i < pSeq->mvClips.size(); ++i)
		{
			int ln = cMath::Clamp(pSeq->mvClips[i].mlLane, 0, kEventTimelineLaneCount - 1);
			if(vlLaneHasTrack[ln] < 0)
				vlLaneHasTrack[ln] = (int)pSeq->mvClips[i].mTrack;
		}
	}

	// 1. 50 Uniform Equal-Height Playlist Lanes (only draw visible rows!)
	int lFirstLane = cMath::Clamp((int)floorf(mfScrollLaneY / kLaneStride), 0, kEventTimelineLaneCount - 1);
	int lLastLane  = cMath::Clamp((int)ceilf((mfScrollLaneY + (vSz.y - kRulerH)) / kLaneStride), 0, kEventTimelineLaneCount - 1);

	for(int lane = lFirstLane; lane <= lLastLane; ++lane)
	{
		float fLaneLocalY = LaneToCanvasY(lane);
		float fY = vPos.y + fLaneLocalY;
		if(fY + kLaneStride <= fRulerBottom || fY >= fCanvasBottom) continue;

		cColor colRow = (lane % 2 == 0) ? pal.mCodeBG : BlendCol(pal.mCodeBG, pal.mPanelSurface, 0.36f);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fHeaderRight, fY, fZ), cVector2f(vSz.x - kLaneHeaderW, kLaneStride), colRow);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(vPos.x, fY + kLaneStride - 1.0f, fZ + 0.04f), cVector2f(vSz.x, 1.0f), pal.mBorderSubtle);

		if(lane == lHighlightLane)
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fHeaderRight, fY, fZ + 0.03f), cVector2f(vSz.x - kLaneHeaderW, kLaneH), colHighlight);

		// Left lane header ("Track 1" .. "Track 50") + mini Mute [M] toggle badge
		bool bLaneMuted = (msetMutedLanes.count(lane) > 0);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(vPos.x, fY, fZ + 0.15f), cVector2f(kLaneHeaderW - 1.0f, kLaneStride - 1.0f), pal.mPanelSurface);
		if(vlLaneHasTrack[lane] >= 0)
		{
			cColor colBadge = cScriptEventProject::GetTrackColor((eEventTrack)vlLaneHasTrack[lane]);
			if(bLaneMuted) colBadge = cColor(0.45f, 0.46f, 0.50f, 0.7f);
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(vPos.x, fY, fZ + 0.20f), cVector2f(4.0f, kLaneStride - 1.0f), colBadge);
		}
		char lbuf[24];
		snprintf(lbuf, sizeof(lbuf), "Track %d", lane + 1);
		mpSet->DrawFont(cString::To16Char(lbuf), pFont,
			cVector3f(vPos.x + 9.0f, fY + (kLaneH - 11.0f) * 0.5f, fZ + 0.25f), cVector2f(10.5f, 10.5f),
			(vlLaneHasTrack[lane] >= 0 && !bLaneMuted) ? pal.mTextPrimary : pal.mTextMuted, eFontAlign_Left);

		if(vlLaneHasTrack[lane] >= 0 || bLaneMuted)
		{
			float fMX = fHeaderRight - 21.0f;
			float fMY = fY + (kLaneH - 16.0f) * 0.5f;
			cColor colMBg = bLaneMuted ? cColor(0.86f, 0.24f, 0.24f, 0.92f) : cColor(pal.mInputWell.r, pal.mInputWell.g, pal.mInputWell.b, 0.85f);
			cColor colMBrd = bLaneMuted ? cColor(1.0f, 0.50f, 0.50f, 1.0f) : pal.mBorderStrong;
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fMX, fMY, fZ + 0.22f), cVector2f(16.0f, 16.0f), colMBg);
			DrawRectBorder(cVector3f(fMX, fMY, fZ + 0.24f), cVector2f(16.0f, 16.0f), colMBrd);
			mpSet->DrawFont(_W("M"), pFont, cVector3f(fMX + 8.0f, fMY + 2.5f, fZ + 0.26f),
				cVector2f(10.0f, 10.0f), bLaneMuted ? cColor(1.0f, 1.0f, 1.0f, 1.0f) : pal.mTextMuted, eFontAlign_Center);
		}
	}

	// Vertical divider between lane headers and track area
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fHeaderRight - 1.0f, vPos.y, fZ + 0.58f), cVector2f(1.0f, vSz.y), pal.mBorderStrong);

	// 2. Adaptive Vertical Beat Grid (supports zooming from 8px/s up to 260px/s for long music tracks!)
	float fMajorStep = 1.0f;
	if(mfPixelsPerSec < 14.0f)       fMajorStep = 10.0f;
	else if(mfPixelsPerSec < 28.0f)  fMajorStep = 5.0f;
	else if(mfPixelsPerSec < 52.0f)  fMajorStep = 2.0f;
	else if(mfPixelsPerSec > 160.0f) fMajorStep = 0.5f;
	float fMinorStep = fMajorStep * 0.25f;

	float fVisStart = cMath::Max(0.0f, mfScrollTime);
	float fVisEnd = mfScrollTime + (vSz.x - kLaneHeaderW) / cMath::Max(4.0f, mfPixelsPerSec) + fMajorStep;
	float fFirstMinor = floorf(fVisStart / fMinorStep) * fMinorStep;

	cColor colMinorGrid(pal.mBorderSubtle.r, pal.mBorderSubtle.g, pal.mBorderSubtle.b, 0.30f);
	cColor colMajorGrid(pal.mBorderStrong.r, pal.mBorderStrong.g, pal.mBorderStrong.b, 0.50f);

	for(float t = fFirstMinor; t <= fVisEnd; t += fMinorStep)
	{
		float fX = vPos.x + TimeToCanvasX(t);
		if(fX < fHeaderRight || fX > fCanvasRight) continue;

		float fMod = fmodf(t + 0.001f, fMajorStep);
		bool bMajor = (fMod < 0.01f);
		if(bMajor)
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fX, fRulerBottom, fZ + 0.06f), cVector2f(1.0f, vSz.y - kRulerH), colMajorGrid);
		else
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fX, fRulerBottom, fZ + 0.04f), cVector2f(1.0f, vSz.y - kRulerH), colMinorGrid);
	}

	// 3. Draw Clip Cards (Category Color-Coded, with Real Waveforms & FL Studio Automation Curves on Audio Clips!)
	if(pSeq)
	{
		std::vector<sClipDrawRect> vRects;
		ComputeClipRects(vRects);

		for(size_t i = 0; i < vRects.size(); ++i)
		{
			const sClipDrawRect& r = vRects[i];
			const cScriptEventClip* pClip = pSeq->FindClip(r.mlClipId);
			if(pClip == NULL) continue;

			float fOrigX = vPos.x + r.mfX;
			float fDrawX = fOrigX;
			float fDrawY = vPos.y + r.mfY;
			float fDrawW = r.mfW;
			if(fDrawX + fDrawW <= fHeaderRight || fDrawX >= fCanvasRight) continue;
			if(fDrawX < fHeaderRight)
			{
				fDrawW -= (fHeaderRight - fDrawX);
				fDrawX = fHeaderRight;
			}
			if(fDrawX + fDrawW > fCanvasRight)
				fDrawW = fCanvasRight - fDrawX;

			bool bSel = IsClipSelected(pClip->mlId);
			bool bMuted = (msetMutedLanes.count(pClip->mlLane) > 0);
			cColor colTrack = cScriptEventProject::GetTrackColor(pClip->mTrack);
			if(bMuted) colTrack = BlendCol(colTrack, cColor(0.42f, 0.44f, 0.48f, 1.0f), 0.72f);
			cColor colFill = pal.mbLightMode
				? BlendCol(cColor(0.95f, 0.96f, 0.98f, 1.0f), colTrack, bSel ? 0.34f : 0.20f)
				: BlendCol(cColor(0.10f, 0.12f, 0.16f, 1.0f), colTrack, bSel ? 0.38f : 0.22f);
			if(bMuted) colFill.a = 0.65f;

			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fDrawX, fDrawY, fZ + 0.30f), cVector2f(fDrawW, r.mfH), colFill);
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fDrawX, fDrawY, fZ + 0.34f), cVector2f(4.0f, r.mfH), colTrack);

			if(pClip->IsAudioClip())
			{
				// Subtle header strip on audio clip so waveform & automation dots have clean space below
				float fWaveTopLocal, fWaveH;
				GetAudioWaveArea(r, fWaveTopLocal, fWaveH);
				float fWaveTop = vPos.y + fWaveTopLocal;
				float fHdrH = fWaveTop - fDrawY;
				if(fHdrH >= 12.0f)
				{
					cColor colHdr = BlendCol(colFill, colTrack, 0.28f);
					mpSet->DrawGfx(mpWhiteGfx, cVector3f(fDrawX + 4.0f, fDrawY, fZ + 0.32f), cVector2f(cMath::Max(0.0f, fDrawW - 4.0f), fHdrH), colHdr);
				}

				// Center zero-crossing hairline in waveform area
				float fMidY = fWaveTop + fWaveH * 0.5f;
				mpSet->DrawGfx(mpWhiteGfx, cVector3f(fDrawX + 4.0f, fMidY, fZ + 0.32f), cVector2f(cMath::Max(0.0f, fDrawW - 8.0f), 1.0f),
					cColor(colTrack.r, colTrack.g, colTrack.b, 0.24f));

				// Real audio waveform bars (modulated live by FL Studio automation envelope!)
				const sAudioWaveformData* pWave = GetOrLoadWaveform(pClip->msFile);
				float fBarStep = 3.0f;
				float fClipStartPx = fOrigX + 5.0f;
				float fClipUsableW = cMath::Max(6.0f, r.mfW - 10.0f);
				bool bLoop = (pClip->mType == eEventClip_PlayMusic && pClip->mbFlag1);

				for(float bx = cMath::Max(fClipStartPx, fHeaderRight + 2.0f); bx < cMath::Min(fOrigX + r.mfW - 5.0f, fCanvasRight - 1.0f); bx += fBarStep)
				{
					float u = cMath::Clamp((bx - fClipStartPx) / fClipUsableW, 0.0f, 1.0f);
					float fEnv = pClip->EvaluateEnvelope(u);

					float fRawAmp = 0.0f;
					bool bPastNaturalEnd = false;
					if(pWave && pWave->mbValid && !pWave->mvPeaks.empty())
					{
						float fSampleU = u;
						if(pWave->mfNaturalDuration > 0.05f)
						{
							float fLocalSec = u * pClip->mfDuration;
							if(bLoop)
								fSampleU = fmodf(fLocalSec, pWave->mfNaturalDuration) / pWave->mfNaturalDuration;
							else if(fLocalSec > pWave->mfNaturalDuration)
								bPastNaturalEnd = true;
							else
								fSampleU = fLocalSec / pWave->mfNaturalDuration;
						}
						if(!bPastNaturalEnd)
						{
							int lBin = cMath::Clamp((int)(fSampleU * (float)(pWave->mvPeaks.size() - 1)), 0, (int)pWave->mvPeaks.size() - 1);
							fRawAmp = pWave->mvPeaks[lBin];
						}
					}
					else
					{
						// Subtle fallback pulse when file hasn't been resolved yet
						fRawAmp = 0.18f + 0.14f * fabsf(sinf(u * 26.0f + pClip->mlId * 1.7f));
					}

					float fMaxHalfH = (fWaveH - 4.0f) * 0.48f;
					if(fRawAmp > 0.01f)
					{
						// Faint un-attenuated original waveform ghost
						float fGhostH = cMath::Max(2.0f, fRawAmp * fMaxHalfH * 2.0f);
						mpSet->DrawGfx(mpWhiteGfx, cVector3f(bx, fMidY - fGhostH * 0.5f, fZ + 0.33f),
							cVector2f(2.0f, fGhostH), cColor(colTrack.r, colTrack.g, colTrack.b, 0.16f));

						// Bright envelope-modulated active waveform!
						float fModH = cMath::Max(1.0f, fRawAmp * fEnv * fMaxHalfH * 2.0f);
						if(fEnv > 0.01f)
						{
							cColor colWave = BlendCol(colTrack, cColor(1.0f, 0.92f, 0.65f, 1.0f), bSel ? 0.45f : 0.25f);
							colWave.a = bSel ? 0.78f : 0.62f;
							mpSet->DrawGfx(mpWhiteGfx, cVector3f(bx, fMidY - fModH * 0.5f, fZ + 0.34f),
								cVector2f(2.0f, fModH), colWave);
						}
					}
				}

				// Natural audio end marker if user stretched a non-looping sound longer than its file length
				if(pWave && pWave->mbValid && pWave->mfNaturalDuration > 0.05f && !bLoop && pClip->mfDuration > pWave->mfNaturalDuration + 0.05f)
				{
					float fEndX = fOrigX + (pWave->mfNaturalDuration / pClip->mfDuration) * r.mfW;
					if(fEndX > fHeaderRight && fEndX < fCanvasRight)
					{
						mpSet->DrawGfx(mpWhiteGfx, cVector3f(fEndX, fWaveTop, fZ + 0.35f),
							cVector2f(1.0f, fWaveH), cColor(1.0f, 0.55f, 0.35f, 0.55f));
					}
				}

				// FL Studio-style Automation Curve & Draggable Control Dots
				if(pClip->mvEnvPoints.size() >= 2)
				{
					cColor colCurve = bSel ? cColor(0.98f, 0.98f, 1.0f, 0.95f) : cColor(1.0f, 0.92f, 0.62f, 0.85f);
					for(size_t p = 0; p + 1 < pClip->mvEnvPoints.size(); ++p)
					{
						cVector2f vA = EnvPointToCanvas(r, pClip->mvEnvPoints[p]);
						cVector2f vB = EnvPointToCanvas(r, pClip->mvEnvPoints[p + 1]);
						vA.x += vPos.x; vA.y += vPos.y;
						vB.x += vPos.x; vB.y += vPos.y;
						if(vB.x < fHeaderRight || vA.x > fCanvasRight) continue;
						// Clamp segment horizontally into visible viewport
						if(vA.x < fHeaderRight)
						{
							float k = (fHeaderRight - vA.x) / cMath::Max(0.01f, vB.x - vA.x);
							vA.y = vA.y + (vB.y - vA.y) * k;
							vA.x = fHeaderRight;
						}
						if(vB.x > fCanvasRight)
						{
							float k = (fCanvasRight - vA.x) / cMath::Max(0.01f, vB.x - vA.x);
							vB.y = vA.y + (vB.y - vA.y) * k;
							vB.x = fCanvasRight;
						}
						DrawLineSegment(vA, vB, fZ + 0.38f, bSel ? 2.0f : 1.5f, colCurve);
					}

					// Draw draggable control dots
					for(size_t p = 0; p < pClip->mvEnvPoints.size(); ++p)
					{
						cVector2f vPt = EnvPointToCanvas(r, pClip->mvEnvPoints[p]);
						vPt.x += vPos.x; vPt.y += vPos.y;
						if(vPt.x < fHeaderRight + 1.0f || vPt.x > fCanvasRight - 1.0f) continue;

						bool bDraggingThis = (mDragMode == eDragMode_MoveEnvPoint && mlDragClipId == pClip->mlId && mlDragEnvPtIdx == (int)p);
						bool bHoverThis = (mlHoverEnvClipId == pClip->mlId && mlHoverEnvPtIdx == (int)p);
						float fDotSz = (bDraggingThis || bHoverThis) ? 9.0f : (bSel ? 7.0f : 5.5f);
						float fHalf = fDotSz * 0.5f;

						cColor colOut(0.06f, 0.08f, 0.12f, 0.95f);
						cColor colIn = bDraggingThis ? cColor(0.28f, 0.92f, 1.0f, 1.0f)
									 : (bHoverThis ? cColor(1.0f, 0.98f, 0.72f, 1.0f)
												   : (bSel ? cColor(0.96f, 0.98f, 1.0f, 1.0f) : cColor(1.0f, 0.82f, 0.38f, 0.90f)));

						mpSet->DrawGfx(mpWhiteGfx, cVector3f(vPt.x - fHalf - 1.0f, vPt.y - fHalf - 1.0f, fZ + 0.42f),
							cVector2f(fDotSz + 2.0f, fDotSz + 2.0f), colOut);
						mpSet->DrawGfx(mpWhiteGfx, cVector3f(vPt.x - fHalf, vPt.y - fHalf, fZ + 0.44f),
							cVector2f(fDotSz, fDotSz), colIn);

						// Live floating FL Studio value readout while dragging this dot!
						if(bDraggingThis)
						{
							int lPct = (int)(pClip->mvEnvPoints[p].mfValue * 100.0f + 0.5f);
							float fSec = pClip->mvEnvPoints[p].mfNormTime * pClip->mfDuration;
							char tipBuf[64];
							snprintf(tipBuf, sizeof(tipBuf), "Vol %d%%  @ +%.2fs", lPct, fSec);
							tWString sTip = cString::To16Char(tipBuf);
							float fTipW = pFont->GetLength(cVector2f(10.5f, 10.5f), sTip.c_str()) + 12.0f;
							float fTipX = cMath::Clamp(vPt.x - fTipW * 0.5f, fHeaderRight + 4.0f, fCanvasRight - fTipW - 4.0f);
							float fTipY = cMath::Max(vPos.y + kRulerH + 2.0f, vPt.y - 24.0f);
							mpSet->DrawGfx(mpWhiteGfx, cVector3f(fTipX, fTipY, fZ + 0.62f), cVector2f(fTipW, 17.0f), cColor(0.06f, 0.08f, 0.12f, 0.94f));
							DrawRectBorder(cVector3f(fTipX, fTipY, fZ + 0.63f), cVector2f(fTipW, 17.0f), cColor(0.28f, 0.92f, 1.0f, 0.95f));
							mpSet->DrawFont(sTip, pFont, cVector3f(fTipX + 6.0f, fTipY + 3.0f, fZ + 0.65f),
								cVector2f(10.5f, 10.5f), cColor(0.96f, 0.98f, 1.0f, 1.0f), eFontAlign_Left);
						}
					}
				}
			}

			DrawRectBorder(cVector3f(fDrawX, fDrawY, fZ + 0.36f), cVector2f(fDrawW, r.mfH),
				bSel ? cColor(1.0f, 1.0f, 1.0f, 0.95f) : colTrack);

			// Right-edge resize grip indicator for duration clips
			if(r.mbCanResize && fDrawW > 18.0f)
			{
				mpSet->DrawGfx(mpWhiteGfx, cVector3f(fDrawX + fDrawW - 4.0f, fDrawY + 4.0f, fZ + 0.38f),
					cVector2f(2.0f, r.mfH - 8.0f), cColor(1.0f, 1.0f, 1.0f, bSel ? 0.85f : 0.40f));
			}

			// Label + detail text (sits in header strip for tall audio clips, centered for standard clips)
			tString sTitle = pClip->msLabel.empty() ? cScriptEventProject::GetClipMeta(pClip->mType).mpLabel : pClip->msLabel;
			if(pClip->IsAudioClip())
			{
				float fPk = 1.0f, fIn = 0.0f, fOut = 0.0f;
				pClip->GetEnvelopeSummary(fPk, fIn, fOut);
				char vbuf[48];
				snprintf(vbuf, sizeof(vbuf), " [%d%%]", (int)(fPk * 100.0f + 0.5f));
				if(fDrawW > 120.0f && !pClip->msFile.empty()) sTitle += " (" + pClip->msFile + ")";
				if(fDrawW > 90.0f) sTitle += vbuf;
			}
			else if(pClip->mType == eEventClip_CameraMove && fDrawW > 100.0f)
			{
				tString sFrom = (pClip->msFile.empty() || pClip->msFile == "<Current Player Pos>") ? "Player" : pClip->msFile;
				sTitle += " (" + sFrom + " -> " + pClip->msTarget + ")";
			}
			else if(fDrawW > 110.0f)
			{
				if(!pClip->msTextBody.empty()) sTitle += " — \"" + pClip->msTextBody + "\"";
				else if(!pClip->msFile.empty() && pClip->mType != eEventClip_CustomHps) sTitle += " (" + pClip->msFile + ")";
				else if(!pClip->msTarget.empty()) sTitle += " -> " + pClip->msTarget;
			}

			cVector2f vTxtSz = (pClip->IsAudioClip() && r.mfH >= 34.0f) ? cVector2f(10.0f, 10.0f) : cVector2f(11.0f, 11.0f);
			float fTxtY = (pClip->IsAudioClip() && r.mfH >= 34.0f) ? (fDrawY + 2.0f) : (fDrawY + (r.mfH - vTxtSz.y) * 0.5f);
			tWString sFit = FitTextToWidth(pFont, cString::To16Char(sTitle), vTxtSz, fDrawW - 14.0f);
			if(!sFit.empty())
			{
				cColor colTxt = pal.mbLightMode ? cColor(0.08f, 0.10f, 0.14f, 1.0f) : cColor(0.95f, 0.97f, 1.0f, 1.0f);
				mpSet->DrawFont(sFit, pFont, cVector3f(fDrawX + 7.0f, fTxtY, fZ + 0.40f),
					vTxtSz, colTxt, eFontAlign_Left);
			}
		}
	}

	// 4. Snapped Ghost Clip when dragging from Left Palette directly onto any of the 50 Lanes!
	if(mbPaletteDragging &&
	   mvPaletteDragCur.x >= fHeaderRight && mvPaletteDragCur.x <= fCanvasRight &&
	   mvPaletteDragCur.y >= fRulerBottom && mvPaletteDragCur.y <= fCanvasBottom)
	{
		const cEventClipTypeMeta& meta = cScriptEventProject::GetClipMeta(mPaletteDragType);
		int lLane = CanvasYToLane(mvPaletteDragCur.y - vPos.y);
		float fDropTime = SnapTime(CanvasXToTime(mvPaletteDragCur.x - vPos.x));

		// Estimate real duration for ghost preview (including real audio length for default files!)
		float fGhostDur = meta.mbHasDuration ? meta.mfDefaultDuration : 0.65f;
		tString sDefAudio;
		if(mPaletteDragType == eEventClip_PlaySound) sDefAudio = "scare_slam_door.snt";
		else if(mPaletteDragType == eEventClip_PlayGuiSound) sDefAudio = "react_scare.snt";
		else if(mPaletteDragType == eEventClip_PlayMusic) sDefAudio = "04_amb.ogg";
		else if(mPaletteDragType == eEventClip_VoiceLine) sDefAudio = "CH01L01_DanielsMind01_01.ogg";
		if(!sDefAudio.empty())
		{
			if(const sAudioWaveformData* pW = GetOrLoadWaveform(sDefAudio))
				if(pW->mfNaturalDuration > 0.05f) fGhostDur = pW->mfNaturalDuration;
		}

		bool bBlocked = (pSeq != NULL && pSeq->HasOverlap(lLane, fDropTime, fGhostDur, -1));

		float fGX = vPos.x + TimeToCanvasX(fDropTime);
		float fGW = meta.mbHasDuration ? cMath::Max(22.0f, fGhostDur * mfPixelsPerSec) : cMath::Max(32.0f, 0.65f * mfPixelsPerSec);
		float fGY = vPos.y + LaneToCanvasY(lLane) + 2.0f;
		float fGH = kLaneH - 4.0f;

		if(fGX < fHeaderRight) { fGW -= (fHeaderRight - fGX); fGX = fHeaderRight; }
		if(fGX + fGW > fCanvasRight) fGW = fCanvasRight - fGX;

		if(fGW > 8.0f)
		{
			cColor colTr = bBlocked ? cColor(0.95f, 0.24f, 0.24f, 1.0f) : cScriptEventProject::GetTrackColor(meta.mTrack);
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fGX, fGY, fZ + 0.50f), cVector2f(fGW, fGH), cColor(colTr.r, colTr.g, colTr.b, bBlocked ? 0.32f : 0.34f));
			DrawRectBorder(cVector3f(fGX, fGY, fZ + 0.52f), cVector2f(fGW, fGH), bBlocked ? cColor(1.0f, 0.35f, 0.35f, 0.96f) : cColor(1.0f, 1.0f, 1.0f, 0.92f));
			char gbuf[96];
			if(bBlocked)
				snprintf(gbuf, sizeof(gbuf), "Blocked (overlaps Track %d)", lLane + 1);
			else
				snprintf(gbuf, sizeof(gbuf), "+ %s (Track %d @ %.2fs)", meta.mpLabel, lLane + 1, fDropTime);
			tWString sGFit = FitTextToWidth(pFont, cString::To16Char(gbuf), cVector2f(10.5f, 10.5f), fGW - 10.0f);
			if(!sGFit.empty())
				mpSet->DrawFont(sGFit, pFont, cVector3f(fGX + 6.0f, fGY + (fGH - 10.5f) * 0.5f, fZ + 0.54f),
					cVector2f(10.5f, 10.5f), cColor(1.0f, 1.0f, 1.0f, 1.0f), eFontAlign_Left);
		}
	}

	// 5. Top Time Ruler (drawn ABOVE scrolled lanes/clips so scrolled rows clip cleanly beneath it!)
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vPos.x, vPos.y, fZ + 0.56f), cVector2f(vSz.x, kRulerH), pal.mHeaderBar);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vPos.x, fRulerBottom - 1.0f, fZ + 0.58f), cVector2f(vSz.x, 1.0f), pal.mBorderStrong);
	mpSet->DrawFont(_W("50 TRACKS"), pFont, cVector3f(vPos.x + 10.0f, vPos.y + 7.0f, fZ + 0.60f), cVector2f(10.0f, 10.0f), pal.mTextMuted, eFontAlign_Left);

	for(float t = fFirstMinor; t <= fVisEnd; t += fMinorStep)
	{
		float fX = vPos.x + TimeToCanvasX(t);
		if(fX < fHeaderRight || fX > fCanvasRight) continue;
		float fMod = fmodf(t + 0.001f, fMajorStep);
		bool bMajor = (fMod < 0.01f);
		if(bMajor)
		{
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fX, fRulerBottom - 10.0f, fZ + 0.59f), cVector2f(1.0f, 10.0f), pal.mTextMuted);
			char buf[24];
			if(fMajorStep >= 2.0f) snprintf(buf, sizeof(buf), "%ds", (int)(t + 0.5f));
			else snprintf(buf, sizeof(buf), "%.1fs", t);
			mpSet->DrawFont(cString::To16Char(buf), pFont, cVector3f(fX + 3.0f, vPos.y + 4.0f, fZ + 0.60f), cVector2f(10.0f, 10.0f), pal.mTextMuted, eFontAlign_Left);
		}
		else
		{
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fX, fRulerBottom - 5.0f, fZ + 0.59f), cVector2f(1.0f, 5.0f), pal.mBorderStrong);
		}
	}

	// 6. Magnetic Snap Guide Line & Live Floating Drag Timecode Badge!
	if((mDragMode == eDragMode_MoveClip || mDragMode == eDragMode_ResizeClip) && pSeq)
	{
		if(mfMagneticSnapLineTime >= 0.0f)
		{
			float fSnapX = vPos.x + TimeToCanvasX(mfMagneticSnapLineTime);
			if(fSnapX >= fHeaderRight && fSnapX <= fCanvasRight)
			{
				mpSet->DrawGfx(mpWhiteGfx, cVector3f(fSnapX, fRulerBottom, fZ + 0.63f),
					cVector2f(1.5f, vSz.y - kRulerH), cColor(0.28f, 0.94f, 1.0f, 0.85f));
			}
		}

		if(const cScriptEventClip* pDragClip = pSeq->FindClip(mlDragClipId))
		{
			float fDX = vPos.x + TimeToCanvasX(pDragClip->mfStartTime);
			float fDY = vPos.y + LaneToCanvasY(pDragClip->mlLane);
			char tipBuf[96];
			if(mDragMode == eDragMode_MoveClip && mmapDragOrigClips.size() > 1)
			{
				snprintf(tipBuf, sizeof(tipBuf), "%d clips  |  %.2fs  (Track %d)",
					(int)mmapDragOrigClips.size(), pDragClip->mfStartTime, pDragClip->mlLane + 1);
			}
			else
			{
				float fEndT = pDragClip->mfStartTime + pDragClip->mfDuration;
				snprintf(tipBuf, sizeof(tipBuf), "%.2fs -> %.2fs (%.2fs)  |  Tr %d",
					pDragClip->mfStartTime, fEndT, pDragClip->mfDuration, pDragClip->mlLane + 1);
			}
			tWString sTip = cString::To16Char(tipBuf);
			float fTipW = pFont->GetLength(cVector2f(10.5f, 10.5f), sTip.c_str()) + 14.0f;
			float fTipX = cMath::Clamp(fDX, fHeaderRight + 4.0f, fCanvasRight - fTipW - 4.0f);
			float fTipY = cMath::Clamp(fDY - 20.0f, fRulerBottom + 2.0f, fCanvasBottom - 20.0f);
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fTipX, fTipY, fZ + 0.68f), cVector2f(fTipW, 18.0f), cColor(0.06f, 0.08f, 0.12f, 0.94f));
			DrawRectBorder(cVector3f(fTipX, fTipY, fZ + 0.69f), cVector2f(fTipW, 18.0f), pal.mAccent);
			mpSet->DrawFont(sTip, pFont, cVector3f(fTipX + 7.0f, fTipY + 3.0f, fZ + 0.70f),
				cVector2f(10.5f, 10.5f), cColor(0.96f, 0.98f, 1.0f, 1.0f), eFontAlign_Left);
		}
	}

	// 7. Glowing Vertical Playhead Line + Ruler Handle
	float fPlayX = vPos.x + TimeToCanvasX(mfPlayheadTime);
	if(fPlayX >= fHeaderRight && fPlayX <= fCanvasRight)
	{
		cColor colPlay(1.0f, 0.32f, 0.28f, 0.95f);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fPlayX - 5.0f, vPos.y + 2.0f, fZ + 0.66f), cVector2f(11.0f, 12.0f), colPlay);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fPlayX - 3.0f, vPos.y + 14.0f, fZ + 0.66f), cVector2f(7.0f, 5.0f), colPlay);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fPlayX, vPos.y + 18.0f, fZ + 0.66f), cVector2f(2.0f, vSz.y - 18.0f), colPlay);
	}
}

void cScriptEventWorkspace::DrawPaletteDragOverlay()
{
	if(!mbPaletteDragging || mpWhiteGfx == NULL || mpRoot == NULL) return;
	iFontData* pFont = mpUiFont ? mpUiFont : mpCodeFont;
	if(pFont == NULL) return;

	// If cursor is already inside the timeline canvas, the snapped ghost clip inside the lane is shown!
	if(mpTimelineCanvas)
	{
		cVector3f vTPos = mpTimelineCanvas->GetGlobalPosition();
		cVector2f vTSz = mpTimelineCanvas->GetSize();
		if(mvPaletteDragCur.x >= vTPos.x + kLaneHeaderW && mvPaletteDragCur.x <= vTPos.x + vTSz.x &&
		   mvPaletteDragCur.y >= vTPos.y + kRulerH && mvPaletteDragCur.y <= vTPos.y + vTSz.y)
			return;
	}

	const cEventClipTypeMeta& meta = cScriptEventProject::GetClipMeta(mPaletteDragType);
	cColor colTr = cScriptEventProject::GetTrackColor(meta.mTrack);
	float fZ = mpRoot->GetGlobalPosition().z + 25.0f;
	float fW = 166.0f, fH = 34.0f;
	float fX = mvPaletteDragCur.x + 12.0f;
	float fY = mvPaletteDragCur.y - fH * 0.5f;

	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fX, fY, fZ), cVector2f(fW, fH), cColor(0.08f, 0.10f, 0.14f, 0.92f));
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fX, fY, fZ + 0.05f), cVector2f(4.0f, fH), colTr);
	DrawRectBorder(cVector3f(fX, fY, fZ + 0.08f), cVector2f(fW, fH), colTr);
	mpSet->DrawFont(cString::To16Char(meta.mpLabel), pFont, cVector3f(fX + 10.0f, fY + 5.0f, fZ + 0.12f),
		cVector2f(11.0f, 11.0f), cColor(0.96f, 0.98f, 1.0f, 1.0f), eFontAlign_Left);
	mpSet->DrawFont(_W("Drop onto timeline"), pFont, cVector3f(fX + 10.0f, fY + 19.0f, fZ + 0.12f),
		cVector2f(9.5f, 9.5f), colTr, eFontAlign_Left);
}

//--------------------------------------------------------------------
// Playback & Live Audio Engine
//--------------------------------------------------------------------

void cScriptEventWorkspace::StartPlayback()
{
	const cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq == NULL) return;

	StopAllPreviewAudio();
	if(mfPlayheadTime >= pSeq->mfLength - 0.05f)
		mfPlayheadTime = 0.0f;

	mbPlaying = true;
	msetTriggeredClipsInPlay.clear();
	// Mark clips strictly before current playhead as already passed — AND resume/seek any audio clip
	// currently spanning the playhead right at its exact mid-clip offset!
	for(size_t i = 0; i < pSeq->mvClips.size(); ++i)
	{
		const cScriptEventClip& cl = pSeq->mvClips[i];
		if(cl.mfStartTime < mfPlayheadTime - 0.02f)
		{
			msetTriggeredClipsInPlay.insert(cl.mlId);
			if(cl.IsAudioClip() &&
			   msetMutedLanes.count(cl.mlLane) == 0 &&
			   mfPlayheadTime < cl.mfStartTime + cl.mfDuration - 0.02f)
			{
				TriggerAudioForClip(cl, true, mfPlayheadTime - cl.mfStartTime);
			}
		}
	}
	if(mpBtnPlayPause) mpBtnPlayPause->SetText(_W("Pause"));
}

void cScriptEventWorkspace::PausePlayback()
{
	mbPlaying = false;
	StopAllPreviewAudio();
	if(mpBtnPlayPause) mpBtnPlayPause->SetText(_W("Play"));
}

void cScriptEventWorkspace::StopPlayback()
{
	mbPlaying = false;
	StopAllPreviewAudio();
	msetTriggeredClipsInPlay.clear();
	if(mpBtnPlayPause) mpBtnPlayPause->SetText(_W("Play"));
}

void cScriptEventWorkspace::RewindPlayback()
{
	StopPlayback();
	mfPlayheadTime = 0.0f;
	UpdateTimecodeLabel();
}

void cScriptEventWorkspace::StopAllPreviewAudio()
{
	if(mpEditor && mpEditor->GetEngine() && mpEditor->GetEngine()->GetSound())
	{
		cSoundHandler* pSH = mpEditor->GetEngine()->GetSound()->GetSoundHandler();
		for(size_t i = 0; i < mvActiveAudio.size(); ++i)
		{
			if(pSH && pSH->IsValid(mvActiveAudio[i].mpEntry, mvActiveAudio[i].mlId))
				mvActiveAudio[i].mpEntry->Stop();
		}
	}
	mvActiveAudio.clear();
}

void cScriptEventWorkspace::TriggerAudioForClip(const cScriptEventClip& aClip, bool abApplyEnvelope, float afSeekOffsetSec)
{
	if(mpEditor == NULL || mpEditor->GetEngine() == NULL || aClip.msFile.empty()) return;

	cSoundHandler* pSH = mpEditor->GetEngine()->GetSound()->GetSoundHandler();
	cResources* pRes = mpEditor->GetEngine()->GetResources();
	if(pSH == NULL || pRes == NULL) return;

	float fPeakVol = 0.9f, fIn = 0.0f, fOut = 0.0f;
	aClip.GetEnvelopeSummary(fPeakVol, fIn, fOut);
	float fBaseVol = abApplyEnvelope ? 1.0f : cMath::Clamp(fPeakVol, 0.05f, 1.0f);
	bool bLoop = (aClip.mType == eEventClip_PlayMusic && aClip.mbFlag1);

	tString sExt = cString::ToLowerCase(cString::GetFileExt(aClip.msFile));
	cSoundEntry* pEntry = NULL;

	if(sExt == "snt" || sExt.empty())
	{
		cSoundEntityData* pData = pRes->GetSoundEntityManager()->CreateSoundEntity(aClip.msFile);
		if(pData)
		{
			tString sMainSnd = pData->GetRandomSoundName(eSoundEntityType_Main, false);
			if(!sMainSnd.empty())
				pEntry = pSH->PlayGui(sMainSnd, false, cMath::Clamp(pData->GetVolume() * fBaseVol, 0.05f, 1.0f));
			pRes->GetSoundEntityManager()->Destroy(pData);
		}
		if(pEntry == NULL)
			pEntry = pSH->PlayGui(aClip.msFile, false, fBaseVol);
	}
	else if(sExt == "ogg" || sExt == "wav")
	{
		pEntry = pSH->PlayGuiStream(aClip.msFile, bLoop, fBaseVol);
		if(pEntry == NULL)
			pEntry = pSH->PlayGui(aClip.msFile, bLoop, fBaseVol);
	}

	if(pEntry)
	{
		// Mid-clip resume / seek directly to the playhead offset!
		if(afSeekOffsetSec > 0.01f && pEntry->GetChannel())
		{
			iSoundChannel* pCh = pEntry->GetChannel();
			double dTotal = pCh->GetTotalTime();
			if(dTotal > 0.05)
			{
				if(bLoop)
				{
					pCh->SetElapsedTime(fmod((double)afSeekOffsetSec, dTotal));
				}
				else if((double)afSeekOffsetSec < dTotal - 0.03)
				{
					pCh->SetElapsedTime((double)afSeekOffsetSec);
				}
				else
				{
					pEntry->Stop();
					return;
				}
			}
			else
			{
				pCh->SetElapsedTime((double)afSeekOffsetSec);
			}
		}

		if(abApplyEnvelope)
		{
			float fInitNorm = cMath::Clamp(afSeekOffsetSec / cMath::Max(0.1f, aClip.mfDuration), 0.0f, 1.0f);
			pEntry->SetVolumeMul(cMath::Clamp(aClip.EvaluateEnvelope(fInitNorm), 0.0f, 1.0f));
		}
		sActiveAudioHandle h;
		h.mpEntry = pEntry;
		h.mlId = pEntry->GetId();
		h.mlClipId = aClip.mlId;
		h.mfStartTime = aClip.mfStartTime;
		h.mfDuration = cMath::Max(0.1f, aClip.mfDuration);
		h.mbApplyEnvelope = abApplyEnvelope;
		mvActiveAudio.push_back(h);
	}
}

//--------------------------------------------------------------------
// Live 3D In-Game Scene Preview (Renders Open Level Editor Map!)
//--------------------------------------------------------------------

bool cScriptEventWorkspace::EnsureLive3DPreviewResources()
{
	if(mpLive3DViewport != NULL && mpLive3DGfx != NULL) return true;
	if(mpEditor == NULL || mpEditor->GetEngine() == NULL) return false;

	cEngine* pEng = mpEditor->GetEngine();
	cGraphics* pGfx = pEng->GetGraphics();
	cScene* pScene = pEng->GetScene();
	cGui* pGui = pEng->GetGui();
	if(pGfx == NULL || pScene == NULL || pGui == NULL) return false;

	// Crisp 16:9 Live 3D render target (960x540, clamped to screen dimensions & even pixels)
	cVector2l vPhysScreen = pGfx->GetLowLevel()->GetScreenSizeInt();
	int lW = cMath::Min(960, vPhysScreen.x);
	int lH = cMath::Min(540, vPhysScreen.y);
	if((float)lW / (float)cMath::Max(1, lH) > 16.0f / 9.0f) lW = (int)(lH * (16.0f / 9.0f));
	else lH = (int)(lW * (9.0f / 16.0f));
	lW = cMath::Max(320, lW & ~1);
	lH = cMath::Max(180, lH & ~1);

	mpLive3DTex = pGfx->CreateTexture("EventCreatorLive3DRT", eTextureType_Rect, eTextureUsage_RenderTarget);
	if(mpLive3DTex == NULL) return false;
	mpLive3DTex->SetWrapR(eTextureWrap_ClampToEdge);
	mpLive3DTex->SetWrapS(eTextureWrap_ClampToEdge);
	mpLive3DTex->CreateFromRawData(cVector3l(lW, lH, 0), ePixelFormat_RGBA, 0);

	mpLive3DDepth = pGfx->CreateDepthStencilBuffer(cVector2l(lW, lH), 24, 8, false);
	mpLive3DFB = pGfx->CreateFrameBuffer("EventCreatorLive3DFB");
	if(mpLive3DFB == NULL) { DestroyLive3DPreviewResources(); return false; }
	mpLive3DFB->SetTexture2D(0, mpLive3DTex);
	if(mpLive3DDepth) mpLive3DFB->SetDepthStencilBuffer(mpLive3DDepth);
	if(!mpLive3DFB->CompileAndValidate()) { DestroyLive3DPreviewResources(); return false; }

	mpLive3DCam = pScene->CreateCamera(eCameraMoveMode_Fly);
	if(mpLive3DCam == NULL) { DestroyLive3DPreviewResources(); return false; }
	mpLive3DCam->SetFOV(cMath::ToRad(70.0f));
	mpLive3DCam->SetAspect((float)lW / (float)lH);
	mpLive3DCam->SetNearClipPlane(0.05f);
	mpLive3DCam->SetFarClipPlane(1000.0f);

	mpLive3DViewport = pScene->CreateViewport(mpLive3DCam, NULL, true);
	if(mpLive3DViewport == NULL) { DestroyLive3DPreviewResources(); return false; }
	mpLive3DViewport->SetFrameBuffer(mpLive3DFB);
	mpLive3DViewport->SetRenderer(pGfx->GetRenderer(eRenderer_Main));
	mpLive3DViewport->SetPosition(cVector2l(0, 0));
	mpLive3DViewport->SetSize(cVector2l(lW, lH));
	mpLive3DViewport->SetActive(false);
	mpLive3DViewport->SetVisible(false);

	mpLive3DGfx = pGui->CreateGfxTexture(mpLive3DTex, false, eGuiMaterial_Diffuse, cColor(1, 1, 1, 1), true, cVector2f(0, 0), cVector2f(1, 1));
	return (mpLive3DGfx != NULL);
}

void cScriptEventWorkspace::RestoreLive3DWorldState()
{
	// Only touch engine pointers if mpLive3DWorld still matches the live Level Editor world
	iEditorBase* pLvlEd = (mpEditor && mpEditor->GetToolhubHost()) ? mpEditor->GetToolhubHost()->GetToolhubEditor(0) : NULL;
	iEditorWorld* pLvlEdWorld = pLvlEd ? pLvlEd->GetEditorWorld() : NULL;
	cWorld* pLvlWorld = pLvlEdWorld ? pLvlEdWorld->GetWorld() : NULL;
	bool bWorldAlive = (mpLive3DWorld != NULL && mpLive3DWorld == pLvlWorld);

	if(bWorldAlive)
	{
		for(std::map<iLight*, sSavedLightState>::iterator it = mmapSavedPreviewLights.begin(); it != mmapSavedPreviewLights.end(); ++it)
		{
			iLight* pL = it->first;
			if(pL)
			{
				pL->SetDiffuseColor(it->second.mColor);
				pL->SetRadius(it->second.mfRadius);
				pL->SetVisible(it->second.mbVisible);
			}
		}
		for(std::map<cMeshEntity*, sSavedEntityState>::iterator it = mmapSavedPreviewMeshes.begin(); it != mmapSavedPreviewMeshes.end(); ++it)
		{
			cMeshEntity* pM = it->first;
			if(pM)
			{
				pM->SetVisible(it->second.mbVisible);
				if(it->second.mbHasMatrix)
					pM->SetMatrix(it->second.mMatrix);
			}
		}
		if(mpLive3DLanternLight)
		{
			mpLive3DWorld->DestroyLight(mpLive3DLanternLight);
			mpLive3DLanternLight = NULL;
		}
		if(mbSavedLevelFullbright && pLvlEdWorld)
		{
			pLvlEdWorld->SetFullbrightMode(true);
		}
	}

	mmapSavedPreviewLights.clear();
	mmapSavedPreviewMeshes.clear();
	mpLive3DLanternLight = NULL;
	mbSavedLevelFullbright = false;
}

void cScriptEventWorkspace::DestroyLive3DPreviewResources()
{
	RestoreLive3DWorldState();
	if(mpEditor == NULL || mpEditor->GetEngine() == NULL) return;
	cEngine* pEng = mpEditor->GetEngine();

	if(mpLive3DViewport)
	{
		mpLive3DViewport->SetActive(false);
		mpLive3DViewport->SetVisible(false);
		mpLive3DViewport->SetWorld(NULL);
		mpLive3DViewport->SetFrameBuffer(NULL);
		pEng->GetScene()->DestroyViewport(mpLive3DViewport);
		mpLive3DViewport = NULL;
	}
	if(mpLive3DCam)
	{
		pEng->GetScene()->DestroyCamera(mpLive3DCam);
		mpLive3DCam = NULL;
	}
	if(mpLive3DGfx)
	{
		pEng->GetGui()->DestroyGfx(mpLive3DGfx);
		mpLive3DGfx = NULL;
	}
	if(mpLive3DFB)
	{
		if(pEng->GetGraphics() && pEng->GetGraphics()->GetLowLevel())
			pEng->GetGraphics()->GetLowLevel()->SetCurrentFrameBuffer(NULL);
		pEng->GetGraphics()->DestroyFrameBuffer(mpLive3DFB);
		mpLive3DFB = NULL;
	}
	if(mpLive3DDepth)
	{
		pEng->GetGraphics()->DestoroyDepthStencilBuffer(mpLive3DDepth);
		mpLive3DDepth = NULL;
	}
	if(mpLive3DTex)
	{
		pEng->GetGraphics()->DestroyTexture(mpLive3DTex);
		mpLive3DTex = NULL;
	}
	mpLive3DWorld = NULL;
}

void cScriptEventWorkspace::DeactivateLive3DPreview()
{
	RestoreLive3DWorldState();
	if(mpLive3DViewport)
	{
		mpLive3DViewport->SetActive(false);
		mpLive3DViewport->SetVisible(false);
	}
}

void cScriptEventWorkspace::UpdateLive3DPreview(float afTimeStep)
{
	if(!mbVisible || !mbLive3DEnabled || mpEditor == NULL || mpEditor->GetToolhubHost() == NULL)
	{
		DeactivateLive3DPreview();
		return;
	}

	iEditorBase* pLvlEd = mpEditor->GetToolhubHost()->GetToolhubEditor(0); // eToolhubTab_Level
	iEditorWorld* pLvlEdWorld = pLvlEd ? pLvlEd->GetEditorWorld() : NULL;
	cWorld* pLvlWorld = pLvlEdWorld ? pLvlEdWorld->GetWorld() : NULL;
	if(pLvlWorld == NULL)
	{
		mmapSavedPreviewLights.clear();
		mmapSavedPreviewMeshes.clear();
		mpLive3DLanternLight = NULL;
		mbSavedLevelFullbright = false;
		mpLive3DWorld = NULL;
		DeactivateLive3DPreview();
		return;
	}

	if(!EnsureLive3DPreviewResources()) return;

	if(mpLive3DWorld != pLvlWorld)
	{
		// World changed (new/loaded map) — drop stale pointers and bind new world
		mmapSavedPreviewLights.clear();
		mmapSavedPreviewMeshes.clear();
		mpLive3DLanternLight = NULL;
		mbSavedLevelFullbright = false;
		mpLive3DViewport->SetWorld(pLvlWorld);
		mpLive3DWorld = pLvlWorld;
	}

	// Temporarily bypass Level Editor Fullbright mode while Live 3D is active so you see
	// authentic dark Amnesia shadows, fog, and moody lighting (restored when leaving tab!)
	if(pLvlEdWorld->GetFullbrightMode())
	{
		mbSavedLevelFullbright = true;
		pLvlEdWorld->SetFullbrightMode(false);
	}

	mpLive3DViewport->SetActive(true);
	mpLive3DViewport->SetVisible(true);
	mfLive3DAmbientTime += cMath::Clamp(afTimeStep, 0.0f, 0.1f);

	// Helper math for silky shortest-arc camera interpolation
	auto Smooth01 = [](float x) -> float
	{
		x = cMath::Clamp(x, 0.0f, 1.0f);
		return x * x * (3.0f - 2.0f * x);
	};
	auto WrapAngle = [](float a) -> float
	{
		while(a >  kPif) a -= k2Pif;
		while(a < -kPif) a += k2Pif;
		return a;
	};
	auto LerpAngle = [&WrapAngle](float a, float b, float t) -> float
	{
		float d = WrapAngle(b - a);
		return a + d * cMath::Clamp(t, 0.0f, 1.0f);
	};
	auto ComputeAimAngles = [](const cVector3f& avCamPos, const cVector3f& avTargetPos, float& afOutYaw, float& afOutPitch) -> bool
	{
		cVector3f vDir = avTargetPos - avCamPos;
		if(vDir.Length() < 0.02f) return false;
		vDir.Normalize();
		afOutYaw   = atan2f(-vDir.x, -vDir.z);
		afOutPitch = asinf(cMath::Clamp(vDir.y, -0.95f, 0.95f));
		return true;
	};

	auto LookupEntityPose = [pLvlEdWorld](const tString& asName, cVector3f& avOutPos, float& afOutYaw, bool* abOutIsPlayerStart = NULL) -> bool
	{
		if(asName.empty() || pLvlEdWorld == NULL) return false;
		iEntityWrapper* pEnt = pLvlEdWorld->GetEntityByName(asName);
		if(pEnt == NULL) return false;
		avOutPos = pEnt->GetPosition();
		afOutYaw = pEnt->GetRotation().y + kPif; // PlayerStart arrow (+Z at rotY=0) -> camera faces -Z at yaw=0
		if(abOutIsPlayerStart)
		{
			*abOutIsPlayerStart = (pEnt->GetTypeID() == eEditorEntityType_Area &&
				static_cast<cEntityWrapperArea*>(pEnt)->GetAreaType() == "PlayerStart");
		}
		return true;
	};

	auto LookupTargetAimPos = [pLvlEdWorld](const tString& asName, cVector3f& avOutPos) -> bool
	{
		if(asName.empty() || pLvlEdWorld == NULL) return false;
		iEntityWrapper* pEnt = pLvlEdWorld->GetEntityByName(asName);
		if(pEnt == NULL) return false;
		if(pEnt->GetEngineEntity() && pEnt->GetEngineEntity()->GetMeshEntity())
		{
			cBoundingVolume* pBV = pEnt->GetEngineEntity()->GetMeshEntity()->GetBoundingVolume();
			if(pBV)
			{
				avOutPos = pBV->GetWorldCenter();
				return true;
			}
		}
		avOutPos = pEnt->GetPosition() + cVector3f(0.0f, 1.0f, 0.0f);
		return true;
	};

	// Reset previously preview-modified lights/meshes to their saved baseline before re-evaluating at mfPlayheadTime
	for(std::map<iLight*, sSavedLightState>::iterator it = mmapSavedPreviewLights.begin(); it != mmapSavedPreviewLights.end(); ++it)
	{
		if(it->first)
		{
			it->first->SetDiffuseColor(it->second.mColor);
			it->first->SetRadius(it->second.mfRadius);
			it->first->SetVisible(it->second.mbVisible);
		}
	}
	for(std::map<cMeshEntity*, sSavedEntityState>::iterator it = mmapSavedPreviewMeshes.begin(); it != mmapSavedPreviewMeshes.end(); ++it)
	{
		if(it->first)
		{
			it->first->SetVisible(it->second.mbVisible);
			if(it->second.mbHasMatrix)
				it->first->SetMatrix(it->second.mMatrix);
		}
	}

	auto SnapshotLight = [this](iLight* apLight) -> const sSavedLightState&
	{
		std::map<iLight*, sSavedLightState>::iterator it = mmapSavedPreviewLights.find(apLight);
		if(it == mmapSavedPreviewLights.end())
		{
			sSavedLightState st;
			st.mColor = apLight->GetDiffuseColor();
			st.mfRadius = apLight->GetRadius();
			st.mbVisible = apLight->IsVisible();
			it = mmapSavedPreviewLights.insert(std::make_pair(apLight, st)).first;
		}
		return it->second;
	};
	auto SnapshotMesh = [this](cMeshEntity* apMesh) -> const sSavedEntityState&
	{
		std::map<cMeshEntity*, sSavedEntityState>::iterator it = mmapSavedPreviewMeshes.find(apMesh);
		if(it == mmapSavedPreviewMeshes.end())
		{
			sSavedEntityState st;
			st.mbVisible = apMesh->IsVisible();
			st.mMatrix = apMesh->GetLocalMatrix();
			st.mbHasMatrix = true;
			it = mmapSavedPreviewMeshes.insert(std::make_pair(apMesh, st)).first;
		}
		return it->second;
	};

	// 1. Default camera pose: first PlayerStart area in map (eye height +1.55m),
	//    or fallback to Level Editor's active Perspective camera!
	cVector3f vCamPos(0.0f, 1.55f, 3.0f);
	float fCamYaw = 0.0f;
	float fCamPitch = 0.0f;
	float fCamRoll = 0.0f;
	float fFovMul = 1.0f;
	float fHeadY = 0.0f;
	float fShake = 0.0f;
	bool bHasDefaultPose = false;

	const tEntityWrapperMap& mapEnts = pLvlEdWorld->GetEntities();
	cEntityWrapperArea* pBestStart = NULL;
	for(tEntityWrapperMapConstIt it = mapEnts.begin(); it != mapEnts.end(); ++it)
	{
		iEntityWrapper* pEnt = it->second;
		if(pEnt && pEnt->GetTypeID() == eEditorEntityType_Area)
		{
			cEntityWrapperArea* pArea = static_cast<cEntityWrapperArea*>(pEnt);
			if(pArea->GetAreaType() == "PlayerStart")
			{
				if(pBestStart == NULL) pBestStart = pArea;
				if(cString::ToLowerCase(pArea->GetName()) == "playerstartarea_1")
				{
					pBestStart = pArea;
					break;
				}
			}
		}
	}
	if(pBestStart)
	{
		vCamPos = pBestStart->GetPosition() + cVector3f(0.0f, 1.55f, 0.0f);
		fCamYaw = pBestStart->GetRotation().y + kPif;
		fCamPitch = 0.0f;
		bHasDefaultPose = true;
	}
	if(!bHasDefaultPose && pLvlEd->GetFocusedViewport() && pLvlEd->GetFocusedViewport()->GetCamera())
	{
		cCamera* pSrcCam = pLvlEd->GetFocusedViewport()->GetCamera();
		vCamPos = pSrcCam->GetPosition();
		fCamYaw = pSrcCam->GetYaw();
		fCamPitch = pSrcCam->GetPitch();
	}

	// 2. Evaluate all Camera / FX / World clips chronologically up to mfPlayheadTime!
	const cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq)
	{
		std::vector<const cScriptEventClip*> vOrdered;
		vOrdered.reserve(pSeq->mvClips.size());
		for(size_t i = 0; i < pSeq->mvClips.size(); ++i)
			vOrdered.push_back(&pSeq->mvClips[i]);
		std::sort(vOrdered.begin(), vOrdered.end(), [](const cScriptEventClip* a, const cScriptEventClip* b)
		{
			if(a->mfStartTime != b->mfStartTime) return a->mfStartTime < b->mfStartTime;
			return a->mlId < b->mlId;
		});

		const float t = mfPlayheadTime;
		const cVector3f vEyeOff(0.0f, 1.55f, 0.0f);

		for(size_t i = 0; i < vOrdered.size(); ++i)
		{
			const cScriptEventClip& cl = *vOrdered[i];
			float fDur = cMath::Max(0.1f, cl.mfDuration);
			float tEnd = cl.mfStartTime + fDur;
			bool bActive = (t >= cl.mfStartTime && t <= tEnd);

			if(cl.mType == eEventClip_TeleportPlayer && t >= cl.mfStartTime)
			{
				cVector3f vP;
				float fY = 0.0f;
				if(LookupEntityPose(cl.msTarget, vP, fY))
				{
					vCamPos = vP + vEyeOff;
					fCamYaw = fY;
					fCamPitch = 0.0f;
				}
			}
			else if(cl.mType == eEventClip_CameraCut && t >= cl.mfStartTime)
			{
				cVector3f vP;
				float fY = 0.0f;
				if(LookupEntityPose(cl.msTarget, vP, fY))
				{
					vCamPos = vP + vEyeOff;
					fCamYaw = fY;
					fCamPitch = 0.0f;
				}
				if(!cl.msTextEntry.empty())
				{
					cVector3f vAim;
					float fTY = fCamYaw, fTP = fCamPitch;
					if(LookupTargetAimPos(cl.msTextEntry, vAim) && ComputeAimAngles(vCamPos, vAim, fTY, fTP))
					{
						float fElapsed = cMath::Max(0.0f, t - cl.mfStartTime);
						float fRate = cMath::Clamp(cl.mfVal1, 0.5f, 12.0f) * 0.9f;
						float fA = 1.0f - expf(-fRate * fElapsed);
						fCamYaw   = LerpAngle(fCamYaw, fTY, fA);
						fCamPitch = fCamPitch + (fTP - fCamPitch) * fA;
					}
				}
			}
			else if(cl.mType == eEventClip_CameraMove && t >= cl.mfStartTime)
			{
				cVector3f vFrom = vCamPos - vEyeOff;
				float fFromYaw = fCamYaw;
				float fFromPitch = fCamPitch;
				bool bFromIsPS = false;
				if(!cl.msFile.empty() && cl.msFile != "<Current Player Pos>")
				{
					cVector3f vFP;
					float fFY = fFromYaw;
					if(LookupEntityPose(cl.msFile, vFP, fFY, &bFromIsPS))
					{
						vFrom = vFP;
						if(cl.mbFlag2) { fFromYaw = fFY; fFromPitch = 0.0f; }
					}
				}

				cVector3f vTo = cl.mToPos;
				float fToYaw = fFromYaw;
				bool bToIsPS = false;
				LookupEntityPose(cl.msTarget, vTo, fToYaw, &bToIsPS);

				float u = cMath::Clamp((t - cl.mfStartTime) / fDur, 0.0f, 1.0f);
				float sT = cl.mbFlag1 ? Smooth01(u) : u;
				vCamPos = vFrom + (vTo - vFrom) * sT + vEyeOff;

				if(!cl.msTextEntry.empty())
				{
					// Smoothly pan onto the LookAt target and keep tracking it smoothly throughout the dolly!
					cVector3f vAim;
					float fTY = fFromYaw, fTP = fFromPitch;
					if(LookupTargetAimPos(cl.msTextEntry, vAim) && ComputeAimAngles(vCamPos, vAim, fTY, fTP))
					{
						float fElapsed = cMath::Max(0.0f, t - cl.mfStartTime);
						float fRate = cMath::Clamp(cl.mfVal1, 0.5f, 12.0f) * 0.85f;
						float fA = 1.0f - expf(-fRate * fElapsed);
						fCamYaw   = LerpAngle(fFromYaw, fTY, fA);
						fCamPitch = fFromPitch + (fTP - fFromPitch) * fA;
					}
				}
				else
				{
					// Smooth cinematic pan between From Area's facing angle and To Area's facing angle!
					float fYawDiff = cMath::Abs(WrapAngle(fToYaw - fFromYaw));
					if(bToIsPS && fYawDiff > 0.04f)
					{
						fCamYaw = LerpAngle(fFromYaw, fToYaw, sT);
						fCamPitch = fFromPitch * (1.0f - sT);
					}
					else
					{
						cVector3f vMove = vTo - vFrom;
						if(vMove.Length() > 0.08f)
						{
							vMove.Normalize();
							float fMoveYaw = atan2f(-vMove.x, -vMove.z);
							float fMovePitch = asinf(cMath::Clamp(vMove.y, -0.75f, 0.75f));
							// Smoothly turn along the dolly path instead of snapping!
							float fBlend = Smooth01(cMath::Clamp((t - cl.mfStartTime) / cMath::Min(0.85f, fDur * 0.45f), 0.0f, 1.0f));
							fCamYaw = LerpAngle(fFromYaw, fMoveYaw, fBlend);
							fCamPitch = fFromPitch + (fMovePitch - fFromPitch) * fBlend;
						}
						else
						{
							fCamYaw = LerpAngle(fFromYaw, fToYaw, sT);
						}
					}
				}
			}
			else if(cl.mType == eEventClip_LookAt && t >= cl.mfStartTime && !cl.msTarget.empty())
			{
				// Authentic smooth exponential StartPlayerLookAt turn (never instant snap!)
				cVector3f vAim;
				float fTY = fCamYaw, fTP = fCamPitch;
				if(LookupTargetAimPos(cl.msTarget, vAim) && ComputeAimAngles(vCamPos + cVector3f(0.0f, fHeadY, 0.0f), vAim, fTY, fTP))
				{
					float fElapsed = cMath::Min(t - cl.mfStartTime, fDur);
					float fRate = cMath::Clamp(cl.mfVal1, 0.35f, 12.0f) * 0.95f;
					float fA = 1.0f - expf(-fRate * cMath::Max(0.0f, fElapsed));
					fCamYaw   = LerpAngle(fCamYaw, fTY, fA);
					fCamPitch = fCamPitch + (fTP - fCamPitch) * fA;
				}
			}
			else if(cl.mType == eEventClip_CameraRoll && t >= cl.mfStartTime)
			{
				float fTargetRoll = cMath::ToRad(cl.mfVal1);
				float fRampIn = cMath::Clamp(18.0f / cMath::Max(1.0f, cl.mfVal2 * 9.0f), 0.15f, cMath::Min(1.2f, fDur * 0.45f));
				float fInA = Smooth01((t - cl.mfStartTime) / fRampIn);
				if(t <= tEnd)
				{
					fCamRoll = fCamRoll + (fTargetRoll - fCamRoll) * fInA;
				}
				else if(cl.mbFlag1) // Auto straighten back to 0 smoothly after clip end
				{
					float fOutA = Smooth01((t - tEnd) / 0.65f);
					fCamRoll = fTargetRoll * (1.0f - fOutA);
				}
				else
				{
					fCamRoll = fTargetRoll;
				}
			}
			else if(cl.mType == eEventClip_HeadMove && t >= cl.mfStartTime)
			{
				float fRampIn = cMath::Clamp(0.45f / cMath::Max(0.2f, cl.mfVal2 * 0.5f), 0.15f, cMath::Min(1.0f, fDur * 0.45f));
				float fInA = Smooth01((t - cl.mfStartTime) / fRampIn);
				if(t <= tEnd)
				{
					fHeadY = fHeadY + (cl.mfVal1 - fHeadY) * fInA;
				}
				else if(cl.mbFlag1)
				{
					float fOutA = Smooth01((t - tEnd) / 0.55f);
					fHeadY = cl.mfVal1 * (1.0f - fOutA);
				}
				else
				{
					fHeadY = cl.mfVal1;
				}
			}
			else if(cl.mType == eEventClip_FadeFOV && t >= cl.mfStartTime)
			{
				float fTargetFov = cMath::Clamp(cl.mfVal1, 0.45f, 1.45f);
				float fRampIn = cMath::Clamp(0.55f / cMath::Max(0.2f, cl.mfVal2), 0.15f, cMath::Min(1.4f, fDur * 0.5f));
				float fInA = Smooth01((t - cl.mfStartTime) / fRampIn);
				if(t <= tEnd)
				{
					fFovMul = fFovMul + (fTargetFov - fFovMul) * fInA;
				}
				else if(cl.mbFlag1)
				{
					float fOutA = Smooth01((t - tEnd) / 0.65f);
					fFovMul = fTargetFov + (1.0f - fTargetFov) * fOutA;
				}
				else
				{
					fFovMul = fTargetFov;
				}
			}
			else if(cl.mType == eEventClip_ScreenShake && bActive)
			{
				float fFadeIn  = cMath::Max(0.05f, cl.mfVal2);
				float fFadeOut = cMath::Max(0.05f, cl.mfVal3);
				float fEnvIn  = cMath::Clamp((t - cl.mfStartTime) / fFadeIn, 0.0f, 1.0f);
				float fEnvOut = cMath::Clamp((tEnd - t) / fFadeOut, 0.0f, 1.0f);
				fShake = cMath::Max(fShake, cl.mfVal1 * fEnvIn * fEnvOut);
			}
			else if(cl.mType == eEventClip_SanityHit && t >= cl.mfStartTime && t <= cl.mfStartTime + 1.25f)
			{
				float uS = (t - cl.mfStartTime) / 1.25f;
				float fEnv = sinf(uS * kPif);
				fCamRoll  += sinf(uS * k2Pif * 1.5f) * 0.11f * fEnv;
				fCamPitch -= 0.06f * fEnv;
				fFovMul   *= (1.0f - 0.08f * fEnv);
			}
			// --- Real-Time Non-Destructive World FX Simulation ---
			else if(cl.mType == eEventClip_FadeLight && t >= cl.mfStartTime && !cl.msTarget.empty())
			{
				iEntityWrapper* pEnt = pLvlEdWorld->GetEntityByName(cl.msTarget);
				if(pEnt && pEnt->GetTypeID() == eEditorEntityType_Light && pEnt->GetEngineEntity())
				{
					iLight* pEngLight = static_cast<iLight*>(pEnt->GetEngineEntity()->GetEntity());
					if(pEngLight)
					{
						const sSavedLightState& base = SnapshotLight(pEngLight);
						float u = Smooth01((t - cl.mfStartTime) / fDur);
						cColor cur = pEngLight->GetDiffuseColor();
						cColor dst = cl.mColor;
						cColor col(
							cur.r + (dst.r - cur.r) * u,
							cur.g + (dst.g - cur.g) * u,
							cur.b + (dst.b - cur.b) * u,
							cur.a + (dst.a - cur.a) * u);
						pEngLight->SetDiffuseColor(col);
						if(cl.mfVal1 > 0.05f)
							pEngLight->SetRadius(base.mfRadius + (cl.mfVal1 - base.mfRadius) * u);
						pEngLight->SetVisible(true);
					}
				}
			}
			else if(cl.mType == eEventClip_ToggleLamp && t >= cl.mfStartTime && !cl.msTarget.empty())
			{
				iEntityWrapper* pEnt = pLvlEdWorld->GetEntityByName(cl.msTarget);
				if(pEnt && pEnt->GetTypeID() == eEditorEntityType_Entity)
				{
					cEntityWrapperEntity* pLamp = static_cast<cEntityWrapperEntity*>(pEnt);
					float fFadeT = cl.mbFlag2 ? Smooth01((t - cl.mfStartTime) / 0.45f) : 1.0f;
					float fLitMul = cl.mbFlag1 ? fFadeT : (1.0f - fFadeT);
					const std::vector<iLight*>& vLampLights = pLamp->GetAttachedLights();
					for(size_t li = 0; li < vLampLights.size(); ++li)
					{
						if(vLampLights[li] == NULL) continue;
						const sSavedLightState& base = SnapshotLight(vLampLights[li]);
						vLampLights[li]->SetDiffuseColor(cColor(base.mColor.r * fLitMul, base.mColor.g * fLitMul, base.mColor.b * fLitMul, base.mColor.a * fLitMul));
						vLampLights[li]->SetVisible(fLitMul > 0.01f);
					}
					// Also toggle the lamp's ConnectedLight (if any)!
					if(cEditorVarInstance* pConn = pLamp->GetVar(_W("ConnectedLight")))
					{
						tString sConn = cString::To8Char(pConn->GetValue());
						if(!sConn.empty())
						{
							iEntityWrapper* pConnEnt = pLvlEdWorld->GetEntityByName(sConn);
							if(pConnEnt && pConnEnt->GetTypeID() == eEditorEntityType_Light && pConnEnt->GetEngineEntity())
							{
								iLight* pCL = static_cast<iLight*>(pConnEnt->GetEngineEntity()->GetEntity());
								if(pCL)
								{
									const sSavedLightState& base = SnapshotLight(pCL);
									cColor lampCol = pLamp->GetPrimaryLampLightColor();
									float fAmt = 0.7f;
									if(cEditorVarInstance* pAmt = pLamp->GetVar(_W("ConnectionLightAmount")))
										fAmt = cString::ToFloat(cString::To8Char(pAmt->GetValue()).c_str(), 0.7f);
									cColor targetOn(base.mColor.r + lampCol.r * fAmt, base.mColor.g + lampCol.g * fAmt, base.mColor.b + lampCol.b * fAmt, base.mColor.a);
									cColor cNow(
										base.mColor.r + (targetOn.r - base.mColor.r) * fLitMul,
										base.mColor.g + (targetOn.g - base.mColor.g) * fLitMul,
										base.mColor.b + (targetOn.b - base.mColor.b) * fLitMul,
										base.mColor.a);
									pCL->SetDiffuseColor(cNow);
								}
							}
						}
					}
				}
			}
			else if(cl.mType == eEventClip_SetEntityActive && t >= cl.mfStartTime && !cl.msTarget.empty())
			{
				iEntityWrapper* pEnt = pLvlEdWorld->GetEntityByName(cl.msTarget);
				if(pEnt && pEnt->GetEngineEntity())
				{
					if(cMeshEntity* pMesh = pEnt->GetEngineEntity()->GetMeshEntity())
					{
						SnapshotMesh(pMesh);
						pMesh->SetVisible(cl.mbFlag1);
					}
					if(pEnt->GetTypeID() == eEditorEntityType_Entity)
					{
						const std::vector<iLight*>& vL = static_cast<cEntityWrapperEntity*>(pEnt)->GetAttachedLights();
						for(size_t li = 0; li < vL.size(); ++li)
						{
							if(vL[li] == NULL) continue;
							SnapshotLight(vL[li]);
							vL[li]->SetVisible(cl.mbFlag1);
						}
					}
				}
			}
			else if(cl.mType == eEventClip_DoorSlam && t >= cl.mfStartTime && t <= cl.mfStartTime + 0.55f && !cl.msTarget.empty())
			{
				iEntityWrapper* pEnt = pLvlEdWorld->GetEntityByName(cl.msTarget);
				if(pEnt && pEnt->GetEngineEntity() && pEnt->GetEngineEntity()->GetMeshEntity())
				{
					cMeshEntity* pMesh = pEnt->GetEngineEntity()->GetMeshEntity();
					const sSavedEntityState& base = SnapshotMesh(pMesh);
					float uD = (t - cl.mfStartTime) / 0.55f;
					float fJolt = sinf(uD * k2Pif * 2.5f) * (1.0f - uD) * 0.14f;
					cMatrixf mSlam = cMath::MatrixMul(base.mMatrix, cMath::MatrixRotateY(fJolt));
					pMesh->SetMatrix(mSlam);
				}
			}
		}
	}

	// Organic subtle first-person Amnesia breathing / idle sway during playback
	if(mbPlaying)
	{
		float fBreathT = mfPlayheadTime;
		vCamPos.y += sinf(fBreathT * 1.85f) * 0.014f;
		fCamYaw   += sinf(fBreathT * 0.92f) * 0.0045f;
		fCamRoll  += cosf(fBreathT * 1.15f) * 0.0035f;
	}

	// Apply live HeadMove & smooth 3D ScreenShake offsets
	vCamPos.y += fHeadY;
	if(fShake > 0.001f)
	{
		float fAmp = cMath::Min(0.18f, fShake * 1.35f);
		float sTime = mfPlayheadTime;
		vCamPos.x += sinf(sTime * 41.0f) * fAmp * 0.25f;
		vCamPos.y += cosf(sTime * 53.0f) * fAmp * 0.22f;
		fCamYaw   += sinf(sTime * 43.0f) * fAmp * 0.42f;
		fCamPitch += cosf(sTime * 57.0f) * fAmp * 0.34f;
		fCamRoll  += sinf(sTime * 37.0f) * fAmp * 0.28f;
	}

	mpLive3DCam->SetPosition(vCamPos);
	mpLive3DCam->SetYaw(fCamYaw);
	mpLive3DCam->SetPitch(fCamPitch);
	mpLive3DCam->SetRoll(fCamRoll);
	mpLive3DCam->SetFOV(cMath::ToRad(cMath::Clamp(70.0f * fFovMul, 30.0f, 110.0f)));

	// Optional flickering Amnesia player lantern attached right to the Live 3D camera!
	if(mbLive3DLanternOn)
	{
		if(mpLive3DLanternLight == NULL)
		{
			mpLive3DLanternLight = pLvlWorld->CreateLightPoint("ToolhubEventPreviewLantern", "", false);
			if(mpLive3DLanternLight)
			{
				mpLive3DLanternLight->SetCastShadows(false);
				mpLive3DLanternLight->SetVisible(true);
			}
		}
		if(mpLive3DLanternLight)
		{
			float fFlicker = 0.94f + 0.04f * sinf(mfLive3DAmbientTime * 11.3f) + 0.02f * cosf(mfLive3DAmbientTime * 23.7f);
			cVector3f vFwd(-sinf(fCamYaw) * cosf(fCamPitch), sinf(fCamPitch), -cosf(fCamYaw) * cosf(fCamPitch));
			cVector3f vRight(cosf(fCamYaw), 0.0f, -sinf(fCamYaw));
			cVector3f vLanternPos = vCamPos + vFwd * 0.32f + vRight * 0.22f - cVector3f(0.0f, 0.14f, 0.0f);
			mpLive3DLanternLight->SetPosition(vLanternPos);
			mpLive3DLanternLight->SetRadius(9.0f * (0.97f + 0.03f * fFlicker));
			mpLive3DLanternLight->SetDiffuseColor(cColor(0.96f * fFlicker, 0.78f * fFlicker, 0.48f * fFlicker, 0.65f));
			mpLive3DLanternLight->SetVisible(true);
		}
	}
	else if(mpLive3DLanternLight)
	{
		pLvlWorld->DestroyLight(mpLive3DLanternLight);
		mpLive3DLanternLight = NULL;
	}
}

float cScriptEventWorkspace::ProbeAudioDurationSeconds(const tWString& asFilePath)
{
	if(mpEditor == NULL || mpEditor->GetEngine() == NULL || asFilePath.empty()) return 0.0f;
	cSoundManager* pSndMgr = mpEditor->GetEngine()->GetResources()->GetSoundManager();
	if(pSndMgr == NULL) return 0.0f;

	tString sName = cString::To8Char(cString::GetFileNameW(asFilePath));
	iSoundData* pData = pSndMgr->CreateSoundData(sName, true);
	if(pData == NULL) pData = pSndMgr->CreateSoundData(cString::To8Char(asFilePath), true);
	if(pData == NULL) return 0.0f;

	float fDur = 0.0f;
	iSoundChannel* pCh = pData->CreateChannel(0);
	if(pCh)
	{
		fDur = (float)pCh->GetTotalTime();
		hplDelete(pCh);
	}
	pSndMgr->Destroy(pData);
	return fDur;
}

void cScriptEventWorkspace::Update(float afTimeStep)
{
	if(!mbVisible)
	{
		DeactivateLive3DPreview();
		return;
	}

	// Keep Live 3D In-Game Preview camera synced both while scrubbing AND playing!
	UpdateLive3DPreview(afTimeStep);

	if(!mbPlaying) return;

	const cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq == NULL) { StopPlayback(); return; }

	float fPrev = mfPlayheadTime;
	mfPlayheadTime += afTimeStep;

	// Trigger any newly reached audio clips (respecting muted tracks!)
	for(size_t i = 0; i < pSeq->mvClips.size(); ++i)
	{
		const cScriptEventClip& cl = pSeq->mvClips[i];
		if(msetTriggeredClipsInPlay.count(cl.mlId) > 0) continue;
		if(cl.mfStartTime >= fPrev - 0.01f && cl.mfStartTime <= mfPlayheadTime)
		{
			msetTriggeredClipsInPlay.insert(cl.mlId);
			if(cl.IsAudioClip() && msetMutedLanes.count(cl.mlLane) == 0)
				TriggerAudioForClip(cl, true);
		}
	}

	// Modulate live audio volume from FL Studio automation curves, respect muted tracks, & trim at clip end!
	if(mpEditor && mpEditor->GetEngine() && mpEditor->GetEngine()->GetSound())
	{
		cSoundHandler* pSH = mpEditor->GetEngine()->GetSound()->GetSoundHandler();
		for(int i = (int)mvActiveAudio.size() - 1; i >= 0; --i)
		{
			sActiveAudioHandle& h = mvActiveAudio[i];
			if(pSH == NULL || !pSH->IsValid(h.mpEntry, h.mlId))
			{
				mvActiveAudio.erase(mvActiveAudio.begin() + i);
				continue;
			}
			if(!h.mbApplyEnvelope) continue;

			const cScriptEventClip* pClip = pSeq->FindClip(h.mlClipId);
			if(pClip == NULL || mfPlayheadTime >= h.mfStartTime + h.mfDuration || msetMutedLanes.count(pClip->mlLane) > 0)
			{
				h.mpEntry->Stop();
				mvActiveAudio.erase(mvActiveAudio.begin() + i);
				continue;
			}
			float fNorm = cMath::Clamp((mfPlayheadTime - h.mfStartTime) / cMath::Max(0.05f, h.mfDuration), 0.0f, 1.0f);
			h.mpEntry->SetVolumeMul(cMath::Clamp(pClip->EvaluateEnvelope(fNorm), 0.0f, 1.0f));
		}
	}

	// Playhead Auto-Follow during playback!
	if(mpTimelineCanvas)
	{
		float fTrackW = mpTimelineCanvas->GetSize().x - kLaneHeaderW;
		float fPlayCanvasX = TimeToCanvasX(mfPlayheadTime);
		if(fPlayCanvasX > mpTimelineCanvas->GetSize().x - 36.0f && fTrackW > 80.0f)
		{
			mfScrollTime = cMath::Max(0.0f, mfPlayheadTime - (fTrackW * 0.22f) / cMath::Max(4.0f, mfPixelsPerSec));
			UpdateTimelineScrollbars();
		}
	}

	if(mfPlayheadTime >= pSeq->mfLength)
	{
		if(mbLoopPlayback && pSeq->mfLength > 0.1f)
		{
			StopAllPreviewAudio();
			msetTriggeredClipsInPlay.clear();
			mfPlayheadTime = 0.0f;
			mfScrollTime = 0.0f;
			UpdateTimelineScrollbars();
		}
		else
		{
			mfPlayheadTime = pSeq->mfLength;
			PausePlayback();
		}
	}
	UpdateTimecodeLabel();
}

//--------------------------------------------------------------------
// Callbacks - Top Bar
//--------------------------------------------------------------------

bool cScriptEventWorkspace::SeqCombo_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncingUI) return true;
	StopPlayback();
	mlActiveSeqIdx = mpCmbSeq->GetSelectedItem();
	mlSelectedClipId = -1;
	msetSelectedClipIds.clear();
	mfPlayheadTime = 0.0f;
	mfScrollTime = 0.0f;
	mfScrollLaneY = 0.0f;
	UpdateTimelineScrollbars();
	SyncSequenceSettingsUI();
	SyncClipInspectorUI();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, SeqCombo_Changed);

bool cScriptEventWorkspace::BtnNewSeq_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	StopPlayback();
	PushUndo();
	mlActiveSeqIdx = mProject.AddSequence("NewEvent");
	mlSelectedClipId = -1;
	msetSelectedClipIds.clear();
	mfPlayheadTime = 0.0f;
	mfScrollTime = 0.0f;
	mfScrollLaneY = 0.0f;
	UpdateTimelineScrollbars();
	RebuildSequenceCombo();
	SyncSequenceSettingsUI();
	SyncClipInspectorUI();
	NotifyProjectModified();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, BtnNewSeq_Pressed);

bool cScriptEventWorkspace::BtnAddTemplate_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	StopPlayback();
	PushUndo();
	int lTpl = mpCmbTemplate ? mpCmbTemplate->GetSelectedItem() : 0;
	if(lTpl < 0 || lTpl >= (int)eEventTemplate_LastEnum) lTpl = 0;
	mlActiveSeqIdx = mProject.AddSequenceFromTemplate((eEventTemplate)lTpl);
	cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq)
	{
		for(size_t i = 0; i < pSeq->mvClips.size(); ++i)
			if(pSeq->mvClips[i].IsAudioClip())
				SyncClipDurationToAudio(pSeq->mvClips[i]);
		pSeq->ResolveAllOverlaps();
		pSeq->RecalcLength();
	}
	mlSelectedClipId = (pSeq && !pSeq->mvClips.empty()) ? pSeq->mvClips[0].mlId : -1;
	msetSelectedClipIds.clear();
	if(mlSelectedClipId >= 0) msetSelectedClipIds.insert(mlSelectedClipId);
	mfPlayheadTime = 0.0f;
	mfScrollTime = 0.0f;
	mfScrollLaneY = 0.0f;
	UpdateTimelineScrollbars();
	RebuildSequenceCombo();
	SyncSequenceSettingsUI();
	SyncClipInspectorUI();
	NotifyProjectModified();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, BtnAddTemplate_Pressed);

bool cScriptEventWorkspace::BtnDelSeq_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(GetActiveSequence() == NULL) return true;
	StopPlayback();
	PushUndo();
	mProject.RemoveSequence(mlActiveSeqIdx);
	if(mlActiveSeqIdx >= mProject.GetSequenceCount())
		mlActiveSeqIdx = mProject.GetSequenceCount() - 1;
	mlSelectedClipId = -1;
	msetSelectedClipIds.clear();
	mfPlayheadTime = 0.0f;
	RebuildSequenceCombo();
	SyncSequenceSettingsUI();
	SyncClipInspectorUI();
	NotifyProjectModified();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, BtnDelSeq_Pressed);

bool cScriptEventWorkspace::BtnPlayPause_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbPlaying) PausePlayback();
	else StartPlayback();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, BtnPlayPause_Pressed);

bool cScriptEventWorkspace::BtnStop_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	RewindPlayback();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, BtnStop_Pressed);

bool cScriptEventWorkspace::BtnLoop_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	mbLoopPlayback = mpBtnLoop ? mpBtnLoop->IsPressed() : !mbLoopPlayback;
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, BtnLoop_Pressed);

bool cScriptEventWorkspace::BtnSplit_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	SplitSelectedClipAtPlayhead();
	FocusTimeline();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, BtnSplit_Pressed);

bool cScriptEventWorkspace::BtnSnap_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	mlSnapPresetIdx = (mlSnapPresetIdx + 1) % 5;
	switch(mlSnapPresetIdx)
	{
	case 0: mbSnapEnabled = true;  mfSnapStep = 0.25f; mpBtnSnap->SetText(_W("Snap 0.25")); break;
	case 1: mbSnapEnabled = true;  mfSnapStep = 0.50f; mpBtnSnap->SetText(_W("Snap 0.50")); break;
	case 2: mbSnapEnabled = true;  mfSnapStep = 1.00f; mpBtnSnap->SetText(_W("Snap 1.00")); break;
	case 3: mbSnapEnabled = true;  mfSnapStep = 0.10f; mpBtnSnap->SetText(_W("Snap 0.10")); break;
	default: mbSnapEnabled = false; mfSnapStep = 0.0f; mpBtnSnap->SetText(_W("Snap Off"));  break;
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, BtnSnap_Pressed);

bool cScriptEventWorkspace::BtnZoomOut_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	mfPixelsPerSec = cMath::Clamp(mfPixelsPerSec * 0.76f, 8.0f, 260.0f);
	UpdateTimelineScrollbars();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, BtnZoomOut_Pressed);

bool cScriptEventWorkspace::BtnZoomIn_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	mfPixelsPerSec = cMath::Clamp(mfPixelsPerSec * 1.30f, 8.0f, 260.0f);
	UpdateTimelineScrollbars();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, BtnZoomIn_Pressed);

bool cScriptEventWorkspace::BtnFit_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	FitSequenceToView();
	FocusTimeline();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, BtnFit_Pressed);

bool cScriptEventWorkspace::BtnLive3D_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	mbLive3DEnabled = mpBtnLive3D ? mpBtnLive3D->IsPressed() : !mbLive3DEnabled;
	if(!mbLive3DEnabled)
		DeactivateLive3DPreview();
	FocusTimeline();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, BtnLive3D_Pressed);

bool cScriptEventWorkspace::BtnLantern_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	mbLive3DLanternOn = mpBtnLantern ? mpBtnLantern->IsPressed() : !mbLive3DLanternOn;
	FocusTimeline();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, BtnLantern_Pressed);

bool cScriptEventWorkspace::BtnSyncLang_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	tWString sLangPath = FindStoryLangPathFromScript(mpOwner ? mpOwner->GetFilePath() : _W(""));
	if(sLangPath.empty())
	{
		if(mpEditor)
			mpEditor->ShowMessageBox(_W("Sync .lang"), _W("Save your .hps inside a Custom Story folder first so Toolhub can locate extra_english.lang!"), _W("OK"), _W(""), NULL, NULL);
		return true;
	}
	int lCount = 0;
	if(mProject.SyncSubtitlesToLangFile(sLangPath, lCount))
	{
		if(mpEditor)
			mpEditor->ShowMessageBox(_W("Subtitles Synced"),
				_W("Synced ") + cString::ToStringW(lCount) + _W(" subtitle/voice entry(s) into ") + cString::GetFileNameW(sLangPath) + _W("!"),
				_W("OK"), _W(""), NULL, NULL);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, BtnSyncLang_Pressed);

bool cScriptEventWorkspace::BtnCopyCall_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	const cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq == NULL) return true;
	tString sCall = "StartEvent_" + cScriptEventProject::SanitizeIdentifier(pSeq->msName) + "();";
#if USE_SDL2
	SDL_SetClipboardText(sCall.c_str());
#endif
	if(mpEditor)
		mpEditor->ShowMessageBox(_W("Copied Event Call"), _W("Copied to clipboard:\n") + cString::To16Char(sCall), _W("OK"), _W(""), NULL, NULL);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, BtnCopyCall_Pressed);

//--------------------------------------------------------------------
// Callbacks - Palette & Sequence Settings
//--------------------------------------------------------------------

bool cScriptEventWorkspace::PaletteFilter_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == NULL) return true;
	mlPaletteTrackFilter = apWidget->GetUserValue();
	for(int i = 0; i < 5; ++i)
		if(mpBtnPalFilter[i]) mpBtnPalFilter[i]->SetPressed(mpBtnPalFilter[i]->GetUserValue() == mlPaletteTrackFilter, false);
	RebuildPaletteList();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PaletteFilter_Pressed);

bool cScriptEventWorkspace::PaletteList_DoubleClick(iWidget* apWidget, const cGuiMessageData& aData)
{
	mbPaletteDragPending = false;
	mbPaletteDragging = false;
	return BtnAddClip_Pressed(apWidget, aData);
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PaletteList_DoubleClick);

bool cScriptEventWorkspace::PaletteList_MouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(!(aData.mlVal & eGuiMouseButton_Left) || mpLstPalette == NULL) return false;
	int lSel = mpLstPalette->GetSelectedItem();
	if(lSel >= 0 && lSel < (int)mvFilteredPaletteTypes.size())
	{
		mPaletteDragType = mvFilteredPaletteTypes[lSel];
		mvPaletteDragStart = cVector2f(aData.mvPos.x, aData.mvPos.y);
		mvPaletteDragCur = mvPaletteDragStart;
		mbPaletteDragPending = true;
		mbPaletteDragging = false;
	}
	return false;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PaletteList_MouseDown);

bool cScriptEventWorkspace::PaletteList_MouseMove(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(!mbPaletteDragPending && !mbPaletteDragging) return false;
	mvPaletteDragCur = cVector2f(aData.mvPos.x, aData.mvPos.y);
	if(!mbPaletteDragging)
	{
		float dx = mvPaletteDragCur.x - mvPaletteDragStart.x;
		float dy = mvPaletteDragCur.y - mvPaletteDragStart.y;
		if(dx * dx + dy * dy >= 49.0f) // 7px threshold so clicks & double-clicks stay crisp
			mbPaletteDragging = true;
	}
	return mbPaletteDragging;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PaletteList_MouseMove);

bool cScriptEventWorkspace::PaletteList_MouseUp(iWidget* apWidget, const cGuiMessageData& aData)
{
	bool bWasDragging = mbPaletteDragging;
	mbPaletteDragPending = false;
	mbPaletteDragging = false;
	if(!bWasDragging || mpTimelineCanvas == NULL) return false;

	mvPaletteDragCur = cVector2f(aData.mvPos.x, aData.mvPos.y);
	cVector3f vTPos = mpTimelineCanvas->GetGlobalPosition();
	cVector2f vTSz  = mpTimelineCanvas->GetSize();

	if(mvPaletteDragCur.x >= vTPos.x + kLaneHeaderW && mvPaletteDragCur.x <= vTPos.x + vTSz.x &&
	   mvPaletteDragCur.y >= vTPos.y + kRulerH && mvPaletteDragCur.y <= vTPos.y + vTSz.y)
	{
		float fDropTime = SnapTime(CanvasXToTime(mvPaletteDragCur.x - vTPos.x));
		int lLane = CanvasYToLane(mvPaletteDragCur.y - vTPos.y);

		// Compute real duration first so we block overlapping drops accurately!
		const cEventClipTypeMeta& meta = cScriptEventProject::GetClipMeta(mPaletteDragType);
		float fCheckDur = meta.mbHasDuration ? meta.mfDefaultDuration : 0.65f;
		tString sDefAudio;
		if(mPaletteDragType == eEventClip_PlaySound) sDefAudio = "scare_slam_door.snt";
		else if(mPaletteDragType == eEventClip_PlayGuiSound) sDefAudio = "react_scare.snt";
		else if(mPaletteDragType == eEventClip_PlayMusic) sDefAudio = "04_amb.ogg";
		else if(mPaletteDragType == eEventClip_VoiceLine) sDefAudio = "CH01L01_DanielsMind01_01.ogg";
		if(!sDefAudio.empty())
		{
			if(const sAudioWaveformData* pW = GetOrLoadWaveform(sDefAudio))
				if(pW->mfNaturalDuration > 0.05f) fCheckDur = pW->mfNaturalDuration;
		}

		if(const cScriptEventSequence* pExisting = GetActiveSequence())
		{
			if(pExisting->HasOverlap(lLane, fDropTime, fCheckDur, -1))
				return true; // Never allow dropping directly on top of another clip!
		}

		PushUndo();
		if(GetActiveSequence() == NULL)
		{
			mlActiveSeqIdx = mProject.AddSequence("NewEvent");
			RebuildSequenceCombo();
			SyncSequenceSettingsUI();
		}

		cScriptEventClip* pClip = mProject.AddClip(mlActiveSeqIdx, mPaletteDragType, fDropTime, lLane);
		if(pClip)
		{
			if(pClip->IsAudioClip())
				SyncClipDurationToAudio(*pClip);
			if(cScriptEventSequence* pSeq = GetActiveSequence())
			{
				float fEffDur = cScriptEventSequence::GetCollisionDuration(*pClip);
				if(pSeq->HasOverlap(pClip->mlLane, pClip->mfStartTime, fEffDur, pClip->mlId))
					pClip->mlLane = pSeq->FindFreeLane(pClip->mlLane, pClip->mfStartTime, fEffDur, pClip->mlId);
				pSeq->RecalcLength();
			}
			mlSelectedClipId = pClip->mlId;
			msetSelectedClipIds.clear();
			msetSelectedClipIds.insert(pClip->mlId);
			SyncClipInspectorUI();
			NotifyProjectModified();
			FocusTimeline();
		}
		return true;
	}
	return false;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PaletteList_MouseUp);

bool cScriptEventWorkspace::Root_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	DrawPaletteDragOverlay();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, Root_OnDraw);

bool cScriptEventWorkspace::BtnAddClip_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	int lSel = mpLstPalette ? mpLstPalette->GetSelectedItem() : -1;
	if(lSel < 0 || lSel >= (int)mvFilteredPaletteTypes.size()) return true;

	PushUndo();
	if(GetActiveSequence() == NULL)
	{
		mlActiveSeqIdx = mProject.AddSequence("NewEvent");
		RebuildSequenceCombo();
		SyncSequenceSettingsUI();
	}

	cScriptEventClip* pClip = mProject.AddClip(mlActiveSeqIdx, mvFilteredPaletteTypes[lSel], SnapTime(mfPlayheadTime));
	if(pClip)
	{
		if(pClip->IsAudioClip())
			SyncClipDurationToAudio(*pClip);
		if(cScriptEventSequence* pSeq = GetActiveSequence())
		{
			float fEffDur = cScriptEventSequence::GetCollisionDuration(*pClip);
			if(pSeq->HasOverlap(pClip->mlLane, pClip->mfStartTime, fEffDur, pClip->mlId))
				pClip->mlLane = pSeq->FindFreeLane(pClip->mlLane, pClip->mfStartTime, fEffDur, pClip->mlId);
			pSeq->RecalcLength();
		}
		mlSelectedClipId = pClip->mlId;
		msetSelectedClipIds.clear();
		msetSelectedClipIds.insert(pClip->mlId);
		SyncClipInspectorUI();
		NotifyProjectModified();
		FocusTimeline();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, BtnAddClip_Pressed);

bool cScriptEventWorkspace::SeqSettings_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncingUI) return true;
	cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq == NULL) return true;

	tString sNewName = mProject.MakeUniqueSequenceName(cString::To8Char(mpTxtSeqName->GetText()), mlActiveSeqIdx);
	int lTrig = mpCmbSeqTrigger->GetSelectedItem();
	eEventTriggerMode newTrig = (lTrig >= 0 && lTrig < (int)eEventTrigger_LastEnum) ? (eEventTriggerMode)lTrig : pSeq->mTriggerMode;
	tString sNewArea = cString::To8Char(mpCmbSeqArea->GetText());
	bool bNewOnce = mpChkSeqOnce->IsChecked();
	bool bNewReturn = mpChkSeqReturnPlayer ? mpChkSeqReturnPlayer->IsChecked() : pSeq->mbReturnPlayerAtEnd;

	if(sNewName == pSeq->msName && newTrig == pSeq->mTriggerMode &&
	   sNewArea == pSeq->msTriggerArea && bNewOnce == pSeq->mbTriggerOnce &&
	   bNewReturn == pSeq->mbReturnPlayerAtEnd)
		return true;

	PushUndo();
	pSeq->msName = sNewName;
	pSeq->mTriggerMode = newTrig;
	pSeq->msTriggerArea = sNewArea;
	pSeq->mbTriggerOnce = bNewOnce;
	pSeq->mbReturnPlayerAtEnd = bNewReturn;

	RebuildSequenceCombo();
	SyncSequenceSettingsUI();
	NotifyProjectModified();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, SeqSettings_Changed);

//--------------------------------------------------------------------
// Callbacks - Preview & Timeline Interaction
//--------------------------------------------------------------------

bool cScriptEventWorkspace::Preview_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	DrawPreviewMonitor();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, Preview_OnDraw);

bool cScriptEventWorkspace::Timeline_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	DrawTimelineCanvas();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, Timeline_OnDraw);

bool cScriptEventWorkspace::Timeline_MouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpTimelineCanvas == NULL) return true;
	FocusTimeline();

	cVector3f vPos = mpTimelineCanvas->GetGlobalPosition();
	cVector2f vLocal(aData.mvPos.x - vPos.x, aData.mvPos.y - vPos.y);

	// Standard video-editor scroll controls:
	//   Wheel           -> scroll timeline Left / Right
	//   Ctrl + Wheel    -> zoom In / Out around cursor
	//   Shift + Wheel   -> scroll Tracks Up / Down (also scrolling over Track 1-50 headers)
	bool bCtrlHeld = false;
	bool bShiftHeld = false;
	if(mpEditor && mpEditor->GetEngine() && mpEditor->GetEngine()->GetInput())
	{
		iKeyboard* pKB = mpEditor->GetEngine()->GetInput()->GetKeyboard();
		if(pKB)
		{
			bCtrlHeld  = pKB->KeyIsDown(eKey_LeftCtrl)  || pKB->KeyIsDown(eKey_RightCtrl);
			bShiftHeld = pKB->KeyIsDown(eKey_LeftShift) || pKB->KeyIsDown(eKey_RightShift);
		}
	}

	if(aData.mlVal & eGuiMouseButton_WheelUp)
	{
		if(bCtrlHeld)
		{
			float fTimeAtMouse = CanvasXToTime(vLocal.x);
			mfPixelsPerSec = cMath::Clamp(mfPixelsPerSec * 1.18f, 8.0f, 260.0f);
			mfScrollTime = cMath::Max(0.0f, fTimeAtMouse - (vLocal.x - kLaneHeaderW) / mfPixelsPerSec);
		}
		else if(bShiftHeld || vLocal.x < kLaneHeaderW)
		{
			mfScrollLaneY = cMath::Max(0.0f, mfScrollLaneY - kLaneStride * 1.5f);
		}
		else
		{
			float fStepSec = cMath::Max(0.25f, 85.0f / cMath::Max(8.0f, mfPixelsPerSec));
			mfScrollTime = cMath::Max(0.0f, mfScrollTime - fStepSec);
		}
		UpdateTimelineScrollbars();
		return true;
	}
	if(aData.mlVal & eGuiMouseButton_WheelDown)
	{
		if(bCtrlHeld)
		{
			float fTimeAtMouse = CanvasXToTime(vLocal.x);
			mfPixelsPerSec = cMath::Clamp(mfPixelsPerSec * 0.84f, 8.0f, 260.0f);
			mfScrollTime = cMath::Max(0.0f, fTimeAtMouse - (vLocal.x - kLaneHeaderW) / mfPixelsPerSec);
		}
		else if(bShiftHeld || vLocal.x < kLaneHeaderW)
		{
			mfScrollLaneY += kLaneStride * 1.5f;
		}
		else
		{
			float fStepSec = cMath::Max(0.25f, 85.0f / cMath::Max(8.0f, mfPixelsPerSec));
			mfScrollTime += fStepSec;
		}
		UpdateTimelineScrollbars();
		return true;
	}

	// Middle mouse 2D pan (both horizontal time & vertical tracks!)
	if(aData.mlVal & eGuiMouseButton_Middle)
	{
		mDragMode = eDragMode_PanTimeline;
		mfDragStartMouseX = vLocal.x;
		mfDragStartMouseY = vLocal.y;
		mfDragOrigScrollTime = mfScrollTime;
		mfDragOrigScrollLaneY = mfScrollLaneY;
		return true;
	}

	// Right click inside an audio clip -> delete interior automation dot OR add new FL Studio dot!
	if(aData.mlVal & eGuiMouseButton_Right)
	{
		cScriptEventSequence* pSeq = GetActiveSequence();
		if(pSeq == NULL) return true;

		int lEnvClipId = -1, lEnvPtIdx = -1;
		if(HitTestEnvelopePoint(vLocal, lEnvClipId, lEnvPtIdx))
		{
			cScriptEventClip* pClip = pSeq->FindClip(lEnvClipId);
			if(pClip && pClip->IsAudioClip() && lEnvPtIdx > 0 && lEnvPtIdx < (int)pClip->mvEnvPoints.size() - 1 && pClip->mvEnvPoints.size() > 2)
			{
				PushUndo();
				pClip->mvEnvPoints.erase(pClip->mvEnvPoints.begin() + lEnvPtIdx);
				mlSelectedClipId = pClip->mlId;
				SyncClipInspectorUI();
				NotifyProjectModified();
				return true;
			}
		}

		bool bRes = false;
		int lHitId = HitTestClip(vLocal, bRes);
		if(lHitId >= 0)
		{
			cScriptEventClip* pClip = pSeq->FindClip(lHitId);
			if(pClip && pClip->IsAudioClip())
			{
				std::vector<sClipDrawRect> vRects;
				ComputeClipRects(vRects);
				for(size_t i = 0; i < vRects.size(); ++i)
				{
					if(vRects[i].mlClipId != lHitId) continue;
					const sClipDrawRect& r = vRects[i];
					float fWTop, fWH;
					GetAudioWaveArea(r, fWTop, fWH);
					float fPadX = 6.0f;
					float fUsableW = cMath::Max(8.0f, r.mfW - fPadX * 2.0f);
					float fNormT = cMath::Clamp((vLocal.x - (r.mfX + fPadX)) / fUsableW, 0.02f, 0.98f);
					float fNormV = cMath::Clamp(1.0f - (vLocal.y - (fWTop + 2.0f)) / cMath::Max(6.0f, fWH - 4.0f), 0.0f, 1.0f);

					PushUndo();
					pClip->EnsureDefaultEnvelope();
					pClip->mvEnvPoints.push_back(cAudioEnvPoint(fNormT, fNormV));
					std::sort(pClip->mvEnvPoints.begin(), pClip->mvEnvPoints.end(), [](const cAudioEnvPoint& a, const cAudioEnvPoint& b)
					{
						return a.mfNormTime < b.mfNormTime;
					});
					mlSelectedClipId = pClip->mlId;
					SyncClipInspectorUI();
					NotifyProjectModified();
					return true;
				}
			}
		}
		return true;
	}

	if(!(aData.mlVal & eGuiMouseButton_Left)) return true;

	// Click on left Track header [M] mute badge -> toggle track mute!
	if(vLocal.x < kLaneHeaderW && vLocal.y > kRulerH)
	{
		if(vLocal.x >= kLaneHeaderW - 24.0f)
		{
			int lLane = CanvasYToLane(vLocal.y);
			if(msetMutedLanes.count(lLane) > 0) msetMutedLanes.erase(lLane);
			else msetMutedLanes.insert(lLane);
		}
		return true;
	}

	// Click on ruler -> scrub playhead
	if(vLocal.y <= kRulerH && vLocal.x >= kLaneHeaderW)
	{
		StopPlayback();
		mDragMode = eDragMode_ScrubRuler;
		mfPlayheadTime = cMath::Max(0.0f, CanvasXToTime(vLocal.x));
		UpdateTimecodeLabel();
		return true;
	}

	// 1. Check FL Studio automation dots first (highest priority so grabbing dots is effortless!)
	int lEnvClipId = -1, lEnvPtIdx = -1;
	if(HitTestEnvelopePoint(vLocal, lEnvClipId, lEnvPtIdx))
	{
		mlSelectedClipId = lEnvClipId;
		msetSelectedClipIds.clear();
		msetSelectedClipIds.insert(lEnvClipId);
		SyncClipInspectorUI();
		mDragMode = eDragMode_MoveEnvPoint;
		mlDragClipId = lEnvClipId;
		mlDragEnvPtIdx = lEnvPtIdx;
		mbDragChanged = false;
		return true;
	}

	// 2. Click on a clip body or right-edge resize grip? (Shift+Click toggles Multi-Select!)
	bool bResize = false;
	int lHitId = HitTestClip(vLocal, bResize);
	if(lHitId >= 0)
	{
		if(bShiftHeld && !bResize)
		{
			if(msetSelectedClipIds.count(lHitId) > 0)
			{
				msetSelectedClipIds.erase(lHitId);
				if(mlSelectedClipId == lHitId)
					mlSelectedClipId = msetSelectedClipIds.empty() ? -1 : *msetSelectedClipIds.begin();
			}
			else
			{
				if(mlSelectedClipId >= 0) msetSelectedClipIds.insert(mlSelectedClipId);
				msetSelectedClipIds.insert(lHitId);
				mlSelectedClipId = lHitId;
			}
			SyncClipInspectorUI();
			return true;
		}

		// If clicking a clip that's NOT in the current multi-selection, switch selection to just this clip
		if(!IsClipSelected(lHitId) || bResize)
		{
			msetSelectedClipIds.clear();
			msetSelectedClipIds.insert(lHitId);
		}
		mlSelectedClipId = lHitId;
		SyncClipInspectorUI();

		if(cScriptEventClip* pClip = GetSelectedClip())
		{
			mDragMode = bResize ? eDragMode_ResizeClip : eDragMode_MoveClip;
			mlDragClipId = lHitId;
			mfDragStartMouseX = vLocal.x;
			mfDragStartMouseY = vLocal.y;
			mfDragOrigTime = pClip->mfStartTime;
			mfDragOrigDuration = pClip->mfDuration;
			mlDragOrigLane = pClip->mlLane;
			mbDragChanged = false;
			mfMagneticSnapLineTime = -1.0f;

			mmapDragOrigClips.clear();
			if(const cScriptEventSequence* pSeq = GetActiveSequence())
			{
				for(std::set<int>::iterator it = msetSelectedClipIds.begin(); it != msetSelectedClipIds.end(); ++it)
				{
					if(const cScriptEventClip* pSel = pSeq->FindClip(*it))
						mmapDragOrigClips[*it] = std::make_pair(pSel->mfStartTime, pSel->mlLane);
				}
			}
			if(mmapDragOrigClips.empty())
				mmapDragOrigClips[lHitId] = std::make_pair(pClip->mfStartTime, pClip->mlLane);
		}
		return true;
	}

	// 3. Click on empty timeline space -> scrub playhead & clear selection
	if(vLocal.x >= kLaneHeaderW)
	{
		StopPlayback();
		mlSelectedClipId = -1;
		msetSelectedClipIds.clear();
		SyncClipInspectorUI();
		mDragMode = eDragMode_ScrubRuler;
		mfPlayheadTime = SnapTime(CanvasXToTime(vLocal.x));
		UpdateTimecodeLabel();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, Timeline_MouseDown);

bool cScriptEventWorkspace::Timeline_MouseMove(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpTimelineCanvas == NULL) return false;
	cVector3f vPos = mpTimelineCanvas->GetGlobalPosition();
	cVector2f vLocal(aData.mvPos.x - vPos.x, aData.mvPos.y - vPos.y);

	// Track hover over automation dots for crisp visual feedback even when not dragging
	if(mDragMode == eDragMode_None)
	{
		HitTestEnvelopePoint(vLocal, mlHoverEnvClipId, mlHoverEnvPtIdx);
		return false;
	}

	if(mDragMode == eDragMode_PanTimeline)
	{
		float fDeltaSec = (vLocal.x - mfDragStartMouseX) / cMath::Max(4.0f, mfPixelsPerSec);
		mfScrollTime = cMath::Max(0.0f, mfDragOrigScrollTime - fDeltaSec);
		mfScrollLaneY = mfDragOrigScrollLaneY - (vLocal.y - mfDragStartMouseY);
		UpdateTimelineScrollbars();
		return true;
	}
	if(mDragMode == eDragMode_ScrubRuler)
	{
		mfPlayheadTime = cMath::Max(0.0f, CanvasXToTime(vLocal.x));
		UpdateTimecodeLabel();
		return true;
	}

	cScriptEventSequence* pSeq = GetActiveSequence();
	cScriptEventClip* pClip = pSeq ? pSeq->FindClip(mlDragClipId) : NULL;
	if(pClip == NULL) return false;

	if(mDragMode == eDragMode_MoveEnvPoint)
	{
		if(mlDragEnvPtIdx < 0 || mlDragEnvPtIdx >= (int)pClip->mvEnvPoints.size()) return false;
		std::vector<sClipDrawRect> vRects;
		ComputeClipRects(vRects);
		for(size_t i = 0; i < vRects.size(); ++i)
		{
			if(vRects[i].mlClipId != pClip->mlId) continue;
			const sClipDrawRect& r = vRects[i];
			float fWTop, fWH;
			GetAudioWaveArea(r, fWTop, fWH);
			float fPadX = 6.0f;
			float fUsableW = cMath::Max(8.0f, r.mfW - fPadX * 2.0f);

			float fNewV = cMath::Clamp(1.0f - (vLocal.y - (fWTop + 2.0f)) / cMath::Max(6.0f, fWH - 4.0f), 0.0f, 1.0f);
			float fNewT = pClip->mvEnvPoints[mlDragEnvPtIdx].mfNormTime;
			if(mlDragEnvPtIdx == 0)
				fNewT = 0.0f;
			else if(mlDragEnvPtIdx == (int)pClip->mvEnvPoints.size() - 1)
				fNewT = 1.0f;
			else
			{
				float fMinT = pClip->mvEnvPoints[mlDragEnvPtIdx - 1].mfNormTime + 0.015f;
				float fMaxT = pClip->mvEnvPoints[mlDragEnvPtIdx + 1].mfNormTime - 0.015f;
				float fRawT = (vLocal.x - (r.mfX + fPadX)) / fUsableW;
				fNewT = cMath::Clamp(fRawT, fMinT, cMath::Max(fMinT, fMaxT));
			}

			cAudioEnvPoint& pt = pClip->mvEnvPoints[mlDragEnvPtIdx];
			if(cMath::Abs(fNewT - pt.mfNormTime) > 0.0005f || cMath::Abs(fNewV - pt.mfValue) > 0.0005f)
			{
				if(!mbDragChanged) { PushUndo(); mbDragChanged = true; }
				pt.mfNormTime = fNewT;
				pt.mfValue = fNewV;
				float fPk = 1.0f, fIn = 0.0f, fOut = 0.0f;
				pClip->GetEnvelopeSummary(fPk, fIn, fOut);
				if(pClip->mType == eEventClip_PlayMusic || pClip->mType == eEventClip_PlayGuiSound)
					pClip->mfVal1 = fPk;
				if(pClip->mType == eEventClip_PlaySound)
					pClip->mfVal1 = fIn;
				if(pClip->mType == eEventClip_PlayMusic)
					pClip->mfVal3 = fIn;
				UpdateClipHpsPreview();
			}
			break;
		}
		return true;
	}

	float fDeltaSec = (vLocal.x - mfDragStartMouseX) / cMath::Max(4.0f, mfPixelsPerSec);
	if(mDragMode == eDragMode_MoveClip)
	{
		std::set<int> setDraggedIds;
		for(std::map<int, std::pair<float, int> >::const_iterator it = mmapDragOrigClips.begin(); it != mmapDragOrigClips.end(); ++it)
			setDraggedIds.insert(it->first);

		float fLeadEffDur = cScriptEventSequence::GetCollisionDuration(*pClip);
		float fTargetLeadStart = ApplyMagneticSnap(cMath::Max(0.0f, mfDragOrigTime + fDeltaSec), fLeadEffDur, setDraggedIds);
		float fMoveDT = fTargetLeadStart - mfDragOrigTime;
		int lMoveDL = CanvasYToLane(vLocal.y) - mlDragOrigLane;

		// Clamp group delta so NO clip goes below t=0 or outside lanes 0..49
		for(std::map<int, std::pair<float, int> >::const_iterator it = mmapDragOrigClips.begin(); it != mmapDragOrigClips.end(); ++it)
		{
			if(it->second.first + fMoveDT < 0.0f) fMoveDT = -it->second.first;
			if(it->second.second + lMoveDL < 0) lMoveDL = -it->second.second;
			if(it->second.second + lMoveDL >= kEventTimelineLaneCount) lMoveDL = (kEventTimelineLaneCount - 1) - it->second.second;
		}

		auto CanPlaceGroup = [&](float afDT, int alDL) -> bool
		{
			for(std::map<int, std::pair<float, int> >::const_iterator it = mmapDragOrigClips.begin(); it != mmapDragOrigClips.end(); ++it)
			{
				const cScriptEventClip* pC = pSeq->FindClip(it->first);
				if(pC == NULL) continue;
				float fA0 = cMath::Max(0.0f, it->second.first + afDT);
				float fA1 = fA0 + cScriptEventSequence::GetCollisionDuration(*pC);
				int lL = cMath::Clamp(it->second.second + alDL, 0, kEventTimelineLaneCount - 1);
				for(size_t j = 0; j < pSeq->mvClips.size(); ++j)
				{
					const cScriptEventClip& ex = pSeq->mvClips[j];
					if(setDraggedIds.count(ex.mlId) > 0 || ex.mlLane != lL) continue;
					float fB0 = ex.mfStartTime;
					float fB1 = fB0 + cScriptEventSequence::GetCollisionDuration(ex);
					if(fA0 < fB1 - 0.005f && fA1 > fB0 + 0.005f) return false;
				}
			}
			return true;
		};

		// Strict non-overlap group check with smooth axis sliding!
		float fCurDT = pClip->mfStartTime - mfDragOrigTime;
		int lCurDL = pClip->mlLane - mlDragOrigLane;
		float fApplyDT = fCurDT;
		int lApplyDL = lCurDL;

		if(CanPlaceGroup(fMoveDT, lMoveDL))
		{
			fApplyDT = fMoveDT;
			lApplyDL = lMoveDL;
		}
		else if(CanPlaceGroup(fMoveDT, lCurDL))
		{
			fApplyDT = fMoveDT;
		}
		else if(CanPlaceGroup(fCurDT, lMoveDL))
		{
			lApplyDL = lMoveDL;
		}

		if(cMath::Abs(fApplyDT - fCurDT) > 0.001f || lApplyDL != lCurDL)
		{
			if(!mbDragChanged) { PushUndo(); mbDragChanged = true; }
			for(std::map<int, std::pair<float, int> >::const_iterator it = mmapDragOrigClips.begin(); it != mmapDragOrigClips.end(); ++it)
			{
				if(cScriptEventClip* pC = pSeq->FindClip(it->first))
				{
					pC->mfStartTime = cMath::Max(0.0f, it->second.first + fApplyDT);
					pC->mlLane = cMath::Clamp(it->second.second + lApplyDL, 0, kEventTimelineLaneCount - 1);
				}
			}
			pSeq->RecalcLength();
			mbSyncingUI = true;
			if(mpTxtClipStart) mpTxtClipStart->SetText(FormatFloatCompactW(pClip->mfStartTime));
			mbSyncingUI = false;
			UpdateTimecodeLabel();
		}
		return true;
	}
	if(mDragMode == eDragMode_ResizeClip)
	{
		std::set<int> setIgn;
		setIgn.insert(pClip->mlId);
		float fRawEnd = cMath::Max(pClip->mfStartTime + 0.25f, pClip->mfStartTime + mfDragOrigDuration + fDeltaSec);
		float fSnappedEnd = ApplyMagneticSnap(fRawEnd, 0.0f, setIgn);
		float fDesiredDur = cMath::Max(0.25f, fSnappedEnd - pClip->mfStartTime);
		float fNewDur = pSeq->ClampDurationToAvoidOverlap(pClip->mlLane, pClip->mfStartTime, fDesiredDur, pClip->mlId);
		if(cMath::Abs(fNewDur - pClip->mfDuration) > 0.001f)
		{
			if(!mbDragChanged) { PushUndo(); mbDragChanged = true; }
			pClip->mfDuration = fNewDur;
			pSeq->RecalcLength();
			mbSyncingUI = true;
			if(mpTxtClipDur) mpTxtClipDur->SetText(FormatFloatCompactW(pClip->mfDuration));
			mbSyncingUI = false;
			UpdateTimecodeLabel();
		}
		return true;
	}
	return false;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, Timeline_MouseMove);

bool cScriptEventWorkspace::TimelineVScroll_Move(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpVScrollBar == NULL) return true;
	mfScrollLaneY = (float)mpVScrollBar->GetValue();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, TimelineVScroll_Move);

bool cScriptEventWorkspace::TimelineHScroll_Move(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpHScrollBar == NULL) return true;
	mfScrollTime = (float)mpHScrollBar->GetValue() / 10.0f;
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, TimelineHScroll_Move);

bool cScriptEventWorkspace::Timeline_MouseUp(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mDragMode == eDragMode_None) return false;
	bool bWasEnv = (mDragMode == eDragMode_MoveEnvPoint);
	bool bNotify = mbDragChanged;
	mDragMode = eDragMode_None;
	mlDragClipId = -1;
	mlDragEnvPtIdx = -1;
	mfMagneticSnapLineTime = -1.0f;
	mmapDragOrigClips.clear();
	mbDragChanged = false;
	if(bNotify)
	{
		if(bWasEnv) SyncClipInspectorUI();
		NotifyProjectModified();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, Timeline_MouseUp);

bool cScriptEventWorkspace::Timeline_KeyPress(iWidget* apWidget, const cGuiMessageData& aData)
{
	iWidget* pFoc = mpSet ? mpSet->GetFocusedWidget() : NULL;
	if(pFoc && pFoc != apWidget && pFoc->GetType() == eWidgetType_TextBox)
		return false;

	const cKeyPress& kp = aData.mKeyPress;
	bool bCtrl = (kp.mlModifier & eKeyModifier_Ctrl) != 0;
	const cEditorKeybindings& kb = cEditorKeybindings::Get();

	if(kb.Matches(eKeyAct_Event_PlayPause, kp))
	{
		if(mbPlaying) PausePlayback();
		else StartPlayback();
		return true;
	}
	if(kb.Matches(eKeyAct_Event_Rewind, kp))
	{
		RewindPlayback();
		return true;
	}
	if(kb.Matches(eKeyAct_Event_Delete, kp) || kp.mKey == eKey_BackSpace)
	{
		return BtnDelClip_Pressed(apWidget, aData);
	}
	if(bCtrl && kp.mKey == eKey_A)
	{
		if(const cScriptEventSequence* pSeq = GetActiveSequence())
		{
			msetSelectedClipIds.clear();
			for(size_t i = 0; i < pSeq->mvClips.size(); ++i)
				msetSelectedClipIds.insert(pSeq->mvClips[i].mlId);
			if(!pSeq->mvClips.empty() && mlSelectedClipId < 0)
				mlSelectedClipId = pSeq->mvClips[0].mlId;
			SyncClipInspectorUI();
		}
		return true;
	}
	if(kb.Matches(eKeyAct_Event_Duplicate, kp))
	{
		return BtnDupClip_Pressed(apWidget, aData);
	}
	if(kb.Matches(eKeyAct_Event_Undo, kp))
	{
		Undo();
		return true;
	}
	if(kb.Matches(eKeyAct_Event_Redo, kp))
	{
		Redo();
		return true;
	}
	if(kb.Matches(eKeyAct_Event_Split, kp))
	{
		SplitSelectedClipAtPlayhead();
		return true;
	}
	if(kb.Matches(eKeyAct_Event_Fit, kp))
	{
		FitSequenceToView();
		return true;
	}
	if(kb.Matches(eKeyAct_Event_Loop, kp))
	{
		mbLoopPlayback = !mbLoopPlayback;
		if(mpBtnLoop) mpBtnLoop->SetPressed(mbLoopPlayback, false);
		return true;
	}
	if(kp.mKey == eKey_Left)
	{
		NudgeSelectedClips(-(mbSnapEnabled ? mfSnapStep : 0.05f), 0);
		return true;
	}
	if(kp.mKey == eKey_Right)
	{
		NudgeSelectedClips(mbSnapEnabled ? mfSnapStep : 0.05f, 0);
		return true;
	}
	if(kp.mKey == eKey_Up)
	{
		NudgeSelectedClips(0.0f, -1);
		return true;
	}
	if(kp.mKey == eKey_Down)
	{
		NudgeSelectedClips(0.0f, 1);
		return true;
	}
	return false;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, Timeline_KeyPress);

//--------------------------------------------------------------------
// Callbacks - Clip Inspector
//--------------------------------------------------------------------

bool cScriptEventWorkspace::Inspector_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncingUI) return true;
	CommitInspectorChanges(true);
	// Refresh layout if VoiceLine 3D checkbox toggled target visibility
	if(apWidget == mpChkFlag1)
		SyncClipInspectorUI();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, Inspector_Changed);

bool cScriptEventWorkspace::InspectorBrowse_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	const cScriptEventClip* pClip = GetSelectedClip();
	if(pClip == NULL || mpSet == NULL) return true;

	mvPickerFiles.clear();
	tWString sWorkDir = cString::AddSlashAtEndW(cString::ReplaceCharToW(mpEditor->GetWorkingDir(), _W("\\"), _W("/")));
	tWString sStart = sWorkDir;
	tWString sCat = _W("All Files");
	tWString sFilter = _W("*.*");

	if(pClip->mType == eEventClip_PlaySound || pClip->mType == eEventClip_PlayGuiSound)
	{
		sStart = sWorkDir + _W("sounds/");
		sCat = _W("Sound Entities (*.snt)");
		sFilter = _W("*.snt");
	}
	else if(pClip->mType == eEventClip_PlayMusic || pClip->mType == eEventClip_VoiceLine)
	{
		sStart = (pClip->mType == eEventClip_PlayMusic) ? (sWorkDir + _W("music/")) : (sWorkDir + _W("sounds/"));
		sCat = _W("Audio (*.ogg;*.wav)");
		sFilter = _W("*.ogg;*.wav");
	}
	else if(pClip->mType == eEventClip_Particle)
	{
		sStart = sWorkDir + _W("particles/");
		sCat = _W("Particles (*.ps)");
		sFilter = _W("*.ps");
	}

	if(!cPlatform::FolderExists(sStart)) sStart = sWorkDir;
	cGuiPopUpFilePicker* pPicker = mpSet->CreatePopUpLoadFilePicker(mvPickerFiles, false, sStart, false, this, kGuiCallback(InspectorBrowse_Callback));
	if(pPicker) pPicker->AddCategory(sCat, sFilter);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, InspectorBrowse_Pressed);

bool cScriptEventWorkspace::InspectorBrowse_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal != 1 || mvPickerFiles.empty()) return true;
	cScriptEventClip* pClip = GetSelectedClip();
	if(pClip == NULL) return true;

	PushUndo();
	tWString sPicked = mvPickerFiles[0];
	pClip->msFile = cString::To8Char(cString::GetFileNameW(sPicked));

	// Auto-measure exact real audio duration & pre-decode waveform for EVERY audio clip (no artificial cap!)
	if(pClip->IsAudioClip())
		SyncClipDurationToAudio(*pClip, sPicked);

	if(cScriptEventSequence* pSeq = GetActiveSequence())
	{
		float fEffDur = cScriptEventSequence::GetCollisionDuration(*pClip);
		if(pSeq->HasOverlap(pClip->mlLane, pClip->mfStartTime, fEffDur, pClip->mlId))
			pClip->mlLane = pSeq->FindFreeLane(pClip->mlLane, pClip->mfStartTime, fEffDur, pClip->mlId);
		pSeq->RecalcLength();
	}

	SyncClipInspectorUI();
	NotifyProjectModified();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, InspectorBrowse_Callback);

bool cScriptEventWorkspace::InspectorTestSound_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	CommitInspectorChanges(false);
	const cScriptEventClip* pClip = GetSelectedClip();
	if(pClip == NULL) return true;
	StopAllPreviewAudio();
	TriggerAudioForClip(*pClip, false);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, InspectorTestSound_Pressed);

bool cScriptEventWorkspace::InspectorColor_Pick(iWidget* apWidget, const cGuiMessageData& aData)
{
	cScriptEventClip* pClip = GetSelectedClip();
	if(pClip == NULL || mpSet == NULL) return true;

	mPickerColor = pClip->mColor;
	mPickerColor.a = 1.0f;
	cVector2f vScreen = mpSet->GetVirtualSize();
	cVector3f vPop(cMath::Max(16.0f, vScreen.x - 680.0f), 120.0f, 40.0f);
	mpSet->CreatePopUpColorPicker(&mPickerColor, vPop, this, kGuiCallback(InspectorColor_Callback));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, InspectorColor_Pick);

bool cScriptEventWorkspace::InspectorColor_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	cScriptEventClip* pClip = GetSelectedClip();
	if(pClip == NULL) return true;
	PushUndo();
	pClip->mColor = mPickerColor;
	pClip->mColor.a = 1.0f;
	if(mpFrmColorSwatch)
		mpFrmColorSwatch->SetBackGroundColor(pClip->mColor);
	NotifyProjectModified();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, InspectorColor_Callback);

bool cScriptEventWorkspace::BtnDupClip_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	std::set<int> setIds = msetSelectedClipIds;
	if(mlSelectedClipId >= 0) setIds.insert(mlSelectedClipId);
	if(setIds.empty()) return true;

	PushUndo();
	std::set<int> setNewIds;
	int lLastNew = -1;
	for(std::set<int>::iterator it = setIds.begin(); it != setIds.end(); ++it)
	{
		if(cScriptEventClip* pDup = mProject.DuplicateClip(mlActiveSeqIdx, *it))
		{
			setNewIds.insert(pDup->mlId);
			lLastNew = pDup->mlId;
		}
	}
	if(lLastNew >= 0)
	{
		msetSelectedClipIds = setNewIds;
		mlSelectedClipId = lLastNew;
		SyncClipInspectorUI();
		NotifyProjectModified();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, BtnDupClip_Pressed);

bool cScriptEventWorkspace::BtnDelClip_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	std::set<int> setIds = msetSelectedClipIds;
	if(mlSelectedClipId >= 0) setIds.insert(mlSelectedClipId);
	if(setIds.empty()) return true;

	StopAllPreviewAudio();
	PushUndo();
	for(std::set<int>::iterator it = setIds.begin(); it != setIds.end(); ++it)
		mProject.RemoveClip(mlActiveSeqIdx, *it);
	mlSelectedClipId = -1;
	msetSelectedClipIds.clear();
	SyncClipInspectorUI();
	NotifyProjectModified();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, BtnDelClip_Pressed);
