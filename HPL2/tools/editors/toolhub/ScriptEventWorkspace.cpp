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
#include "LangEditor.h"
#include "LangEditorWindow.h"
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
	static const float kTopBarH = 72.0f;
	static const float kLeftW = 248.0f;
	static const float kRightW = 266.0f;
	static const float kPalCardH = 27.0f;
	static const float kPalCardGap = 3.0f;
	static const float kPreviewH = 216.0f;
	static const float kRulerH = 26.0f;
	static const float kLaneHeaderW = 130.0f;
	static const float kLaneGap = 2.0f;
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
	mbShowFullPalTags = false;
	mlSelectedPalIdx = 0;
	mlHoveredPalIdx = -1;
	mfPalListScrollY = 0.0f;
	mbUpdatingPalListScroll = false;
	for(int i = 0; i < 6; ++i) mpPalTrackIcons[i] = NULL;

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
	mlDragMarkerId = -1;
	mlRenamingMarkerId = -1;
	mlDragEnvPtIdx = -1;
	mlHoverEnvClipId = -1;
	mlHoverEnvPtIdx = -1;
	mbShowAutomation = true;
	mbEnvSnapEnabled = true;
	mbRippleEdit = false;
	mfMeterLevelL = 0.0f;
	mfMeterLevelR = 0.0f;
	mfMeterPeakHold = 0.0f;
	mfMeterPeakTimer = 0.0f;
	mfPreviewMasterVol = 0.55f;
	mbPreviewMuted = false;
	mbDragPreviewVol = false;
	mbDragEnvUnlocked = false;
	mfDragEnvPressX = 0.0f;
	mfDragEnvPressY = 0.0f;
	mlSelectedEnvClipId = -1;
	mlSelectedEnvPtIdx = -1;
	mbHasCopiedEnvValue = false;
	mfCopiedEnvValue = 1.0f;
	mfEnvToastTimer = 0.0f;

	mlLastClickedLane = -1;
	mlHoverResizeLane = -1;
	mlDragResizeLane = -1;
	mfDragResizeOrigH = kEventDefaultLaneH;
	mlRenamingLane = -1;
	mlColorPickLane = -1;
	mTrackPickerColor = cColor(0.30f, 0.62f, 0.92f, 1.0f);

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

	mpEnvCircleTex = NULL;
	mpEnvCircleGfx = NULL;
	mpEnvRingTex = NULL;
	mpEnvRingGfx = NULL;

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
	mpLive3DCamPathCallback = NULL;
	mfLive3DAmbientTime = 0.0f;
	mpBtnLive3D = NULL;
	mpBtnLantern = NULL;
	mpPillLoop = NULL;
	mpPillLive3D = NULL;
	mpPillLantern = NULL;
	mpPillShowAuto = NULL;
	mpPillEnvSnap = NULL;
	mpPillRipple = NULL;
	mpPillPreviewVol = NULL;
	mpBtnAddMarker = NULL;
	mpBtnStretch = NULL;
	mbCloseStretchDialogPending = false;
	mpStretchWindow = NULL;
	mpTxtStretchFactor = NULL;
	mpLblStretchInfo = NULL;
	for(int i = 0; i < 5; ++i) mvBtnStretchChip[i] = NULL;
	mpBtnStretchApply = NULL;
	mpBtnStretchCancel = NULL;
	mPickerColor = cColor(1, 0.85f, 0.65f, 1);

	mpRoot = NULL;
	mpTopBar = NULL; mpTopBarDiv = NULL; mpTopBarRowDiv = NULL;
	mpTopBarSep1 = NULL; mpTopBarSep2 = NULL; mpTopBarSep3 = NULL;
	mpLblSeq = NULL; mpCmbSeq = NULL;
	mpBtnNewSeq = NULL; mpCmbTemplate = NULL; mpBtnAddTemplate = NULL; mpBtnDelSeq = NULL;
	mpBtnPlayPause = NULL; mpBtnStop = NULL; mpBtnLoop = NULL; mpLblTimecode = NULL;
	mpBtnSplit = NULL; mpBtnSnap = NULL; mpBtnZoomOut = NULL; mpBtnZoomIn = NULL; mpBtnFit = NULL;
	mpBtnSyncLang = NULL; mpBtnCopyCall = NULL;

	mpLeftPanel = NULL; mpLeftDiv = NULL;
	mpLblPaletteTitle = NULL;
	mpCmbPalFilter = NULL;
	mpPillPalTagMode = NULL;
	mpPalListCanvas = NULL;
	mpPalListScroll = NULL;
	for(int i = 0; i < 7; ++i) mpBtnPalFilter[i] = NULL;
	mpLstPalette = NULL; mpBtnAddClip = NULL; mpBtnSaveSnippet = NULL;
	mpSeqSettingsFrame = NULL; mpLblSeqSetTitle = NULL;
	mpLblSeqName = NULL; mpTxtSeqName = NULL;
	mpLblSeqTrigger = NULL; mpCmbSeqTrigger = NULL;
	mpLblSeqArea = NULL; mpCmbSeqArea = NULL; mpChkSeqOnce = NULL; mpChkSeqReturnPlayer = NULL;

	mpPreviewCanvas = NULL; mpPreviewDiv = NULL; mpTimelineCanvas = NULL; mpTxtTrackRename = NULL; mpVScrollBar = NULL; mpHScrollBar = NULL;

	mpRightPanel = NULL; mpRightDiv = NULL;
	mpInspTitleAccent = NULL; mpInspTitleLine = NULL;
	mpInspSecBar1 = NULL; mpInspSecLbl1 = NULL; mpInspSecLine1 = NULL;
	mpInspSecBar2 = NULL; mpInspSecLbl2 = NULL; mpInspSecLine2 = NULL;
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
	mpBtnExportOverlayPack = NULL;
	mpBtnDupClip = NULL; mpBtnDelClip = NULL;
	mpHpsPreviewFrame = NULL; mpLblHpsPreviewTitle = NULL; mpLblHpsPreviewBody = NULL;
}

cScriptEventWorkspace::~cScriptEventWorkspace()
{
	StopAllPreviewAudio();
	DestroyLive3DPreviewResources();
	DestroyOverlayGfxCache();
	CloseTimeStretchDialog();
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

	if(pEng)
	{
		mpPalTrackIcons[0] = cToolhubTheme::LoadHiDpiIcon(pEng, "ui_node_fit",     cVector2f(14.0f, 14.0f)); // Camera
		mpPalTrackIcons[1] = cToolhubTheme::LoadHiDpiIcon(pEng, "ui_node_audio",   cVector2f(14.0f, 14.0f)); // Audio
		mpPalTrackIcons[2] = cToolhubTheme::LoadHiDpiIcon(pEng, "ui_node_message", cVector2f(14.0f, 14.0f)); // Subtitles
		mpPalTrackIcons[3] = cToolhubTheme::LoadHiDpiIcon(pEng, "ui_node_entity",  cVector2f(14.0f, 14.0f)); // World
		mpPalTrackIcons[4] = cToolhubTheme::LoadHiDpiIcon(pEng, "ui_node_flow",    cVector2f(14.0f, 14.0f)); // Overlays
		mpPalTrackIcons[5] = cToolhubTheme::LoadHiDpiIcon(pEng, "ui_star",         cVector2f(14.0f, 14.0f)); // Snippets
	}

	// ================================================================
	// Top Bar (Balanced 2-Row DAW Header: Clean Action Buttons + Unified Toggle Pills)
	// ================================================================
	mpTopBar = mpSet->CreateWidgetFrame(cVector3f(0, 0, 2.0f), cVector2f(800, kTopBarH), false, mpRoot);
	mpTopBar->SetDrawBackground(true);

	mpTopBarRowDiv = mpSet->CreateWidgetFrame(cVector3f(0, 36.0f, 2.2f), cVector2f(800, 1.0f), false, mpTopBar);
	mpTopBarRowDiv->SetDrawBackground(true);

	mpTopBarDiv = mpSet->CreateWidgetFrame(cVector3f(0, kTopBarH - 1.0f, 2.5f), cVector2f(800, 1.0f), false, mpTopBar);
	mpTopBarDiv->SetDrawBackground(true);

	mpTopBarSep1 = mpSet->CreateWidgetFrame(cVector3f(0, 8.0f, 2.2f), cVector2f(1.0f, 22.0f), false, mpTopBar);
	mpTopBarSep1->SetDrawBackground(true);
	mpTopBarSep2 = mpSet->CreateWidgetFrame(cVector3f(0, 42.0f, 2.2f), cVector2f(1.0f, 22.0f), false, mpTopBar);
	mpTopBarSep2->SetDrawBackground(true);
	mpTopBarSep3 = mpSet->CreateWidgetFrame(cVector3f(0, 42.0f, 2.2f), cVector2f(1.0f, 22.0f), false, mpTopBar);
	mpTopBarSep3->SetDrawBackground(true);

	const cColor colCyan   (0.14f, 0.78f, 0.88f, 1.0f);
	const cColor colAmber  (0.95f, 0.66f, 0.16f, 1.0f);
	const cColor colCrimson(0.90f, 0.28f, 0.34f, 1.0f);
	const cColor colEmerald(0.18f, 0.82f, 0.50f, 1.0f);

	// ---- Row 1: Sequence (Left) | Transport (Center) | Audio & Export (Right) ----
	float y1 = 6.0f;
	float x = 10.0f;
	mpLblSeq = mpSet->CreateWidgetLabel(cVector3f(x, y1 + 4.0f, 1.0f), cVector2f(40.0f, 16.0f), _W("Event:"), mpTopBar);
	x += 42.0f;

	mpCmbSeq = mpSet->CreateWidgetComboBox(cVector3f(x, y1, 1.0f), cVector2f(126.0f, 25.0f), _W(""), mpTopBar);
	mpCmbSeq->SetMaxShownItems(10);
	mpCmbSeq->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(SeqCombo_Changed));
	x += 132.0f;

	mpBtnNewSeq = mpSet->CreateWidgetButton(cVector3f(x, y1, 1.0f), cVector2f(82.0f, 25.0f), _W("New Event"), mpTopBar);
	mpBtnNewSeq->SetToolTip(_W("Create a new empty Event timeline"));
	mpBtnNewSeq->SetToolTipEnabled(true);
	mpBtnNewSeq->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnNewSeq_Pressed));
	x += 92.0f;

	mpCmbTemplate = mpSet->CreateWidgetComboBox(cVector3f(x, y1, 1.0f), cVector2f(124.0f, 25.0f), _W(""), mpTopBar);
	for(int i = 0; i < (int)eEventTemplate_LastEnum; ++i)
		mpCmbTemplate->AddItem(cString::To16Char(cScriptEventProject::GetTemplateName((eEventTemplate)i)));
	mpCmbTemplate->SetSelectedItem(0, false, false);
	x += 130.0f;

	mpBtnAddTemplate = mpSet->CreateWidgetButton(cVector3f(x, y1, 1.0f), cVector2f(94.0f, 25.0f), _W("Add Preset"), mpTopBar);
	SetBtnIcon(mpBtnAddTemplate, "ui_wand");
	mpBtnAddTemplate->SetToolTip(_W("Create a ready-to-edit event sequence from the selected horror template"));
	mpBtnAddTemplate->SetToolTipEnabled(true);
	mpBtnAddTemplate->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnAddTemplate_Pressed));
	x += 100.0f;

	mpBtnDelSeq = mpSet->CreateWidgetButton(cVector3f(x, y1, 1.0f), cVector2f(76.0f, 25.0f), _W("Delete"), mpTopBar);
	SetBtnIcon(mpBtnDelSeq, "ui_trash");
	mpBtnDelSeq->SetAccentColor(colCrimson);
	mpBtnDelSeq->SetToolTip(_W("Delete the current Event sequence"));
	mpBtnDelSeq->SetToolTipEnabled(true);
	mpBtnDelSeq->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnDelSeq_Pressed));

	// Transport Deck (positioned dynamically in UpdateInnerLayout)
	mpBtnPlayPause = mpSet->CreateWidgetButton(cVector3f(0, y1, 1.0f), cVector2f(64.0f, 25.0f), _W("Play"), mpTopBar);
	mpBtnPlayPause->SetAccentColor(colEmerald);
	mpBtnPlayPause->SetToolTip(_W("Play / Pause live timeline preview with audio (Space)"));
	mpBtnPlayPause->SetToolTipEnabled(true);
	mpBtnPlayPause->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnPlayPause_Pressed));

	mpBtnStop = mpSet->CreateWidgetButton(cVector3f(0, y1, 1.0f), cVector2f(58.0f, 25.0f), _W("Stop"), mpTopBar);
	mpBtnStop->SetToolTip(_W("Stop playback and rewind playhead to 0.00s (Home)"));
	mpBtnStop->SetToolTipEnabled(true);
	mpBtnStop->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnStop_Pressed));

	mpPillLoop = mpSet->CreateWidgetFrame(cVector3f(0, y1, 1.0f), cVector2f(68.0f, 25.0f), false, mpTopBar, false, false);
	mpPillLoop->SetDrawBackground(false);
	mpPillLoop->SetToolTip(_W("Loop sequence playback continuously (L)"));
	mpPillLoop->SetToolTipEnabled(true);
	mpPillLoop->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(PillLoop_OnDraw));
	mpPillLoop->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(PillLoop_OnMouseDown));
	mpPillLoop->AddCallback(eGuiMessage_MouseMove, this, kGuiCallback(PillLoop_OnMouseMove));

	mpLblTimecode = mpSet->CreateWidgetLabel(cVector3f(0, y1 + 5.0f, 1.0f), cVector2f(116.0f, 16.0f), _W("00:00.00 / 00:08.00"), mpTopBar);
	mpLblTimecode->SetDefaultFontSize(cVector2f(11.0f, 11.0f));

	// ---- Row 2: Editing Actions (Left) | Unified Toggle Pill Switches (Right) ----
	float y2 = 41.0f;
	float x2 = 10.0f;

	mpBtnSplit = mpSet->CreateWidgetButton(cVector3f(x2, y2, 1.0f), cVector2f(58.0f, 25.0f), _W("Split"), mpTopBar);
	mpBtnSplit->SetToolTip(_W("Split selected clip cleanly at the playhead (S)"));
	mpBtnSplit->SetToolTipEnabled(true);
	mpBtnSplit->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnSplit_Pressed));
	x2 += 64.0f;

	mpBtnSnap = mpSet->CreateWidgetButton(cVector3f(x2, y2, 1.0f), cVector2f(88.0f, 25.0f), _W("Snap: 0.25s"), mpTopBar);
	mpBtnSnap->SetToolTip(_W("Cycle snap grid: 0.25s -> 0.50s -> 1.00s -> 0.10s -> Off"));
	mpBtnSnap->SetToolTipEnabled(true);
	mpBtnSnap->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnSnap_Pressed));
	x2 += 96.0f;

	mpTopBarSep2->SetPosition(cVector3f(x2, y2 + 2.0f, 2.2f));
	x2 += 10.0f;

	mpBtnZoomOut = mpSet->CreateWidgetButton(cVector3f(x2, y2, 1.0f), cVector2f(64.0f, 25.0f), _W("Zoom -"), mpTopBar);
	mpBtnZoomOut->SetToolTip(_W("Zoom out timeline (Ctrl + Scroll Down)"));
	mpBtnZoomOut->SetToolTipEnabled(true);
	mpBtnZoomOut->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnZoomOut_Pressed));
	x2 += 70.0f;

	mpBtnZoomIn = mpSet->CreateWidgetButton(cVector3f(x2, y2, 1.0f), cVector2f(64.0f, 25.0f), _W("Zoom +"), mpTopBar);
	mpBtnZoomIn->SetToolTip(_W("Zoom in timeline (Ctrl + Scroll Up)"));
	mpBtnZoomIn->SetToolTipEnabled(true);
	mpBtnZoomIn->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnZoomIn_Pressed));
	x2 += 70.0f;

	mpBtnFit = mpSet->CreateWidgetButton(cVector3f(x2, y2, 1.0f), cVector2f(74.0f, 25.0f), _W("Fit View"), mpTopBar);
	mpBtnFit->SetToolTip(_W("Zoom & scroll to fit entire event sequence on screen (F)"));
	mpBtnFit->SetToolTipEnabled(true);
	mpBtnFit->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnFit_Pressed));
	x2 += 82.0f;

	mpTopBarSep3->SetPosition(cVector3f(x2, y2 + 2.0f, 2.2f));
	x2 += 10.0f;

	mpBtnAddMarker = mpSet->CreateWidgetButton(cVector3f(x2, y2, 1.0f), cVector2f(76.0f, 25.0f), _W("Add Cue"), mpTopBar);
	mpBtnAddMarker->SetToolTip(_W("Add a named Cue Marker at the playhead (M) - jump between cues with [ and ]"));
	mpBtnAddMarker->SetToolTipEnabled(true);
	mpBtnAddMarker->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnAddMarker_Pressed));
	x2 += 82.0f;

	mpBtnStretch = mpSet->CreateWidgetButton(cVector3f(x2, y2, 1.0f), cVector2f(96.0f, 25.0f), _W("Time Stretch"), mpTopBar);
	mpBtnStretch->SetToolTip(_W("Time-Stretch selected clips or entire sequence (Ctrl+T)"));
	mpBtnStretch->SetToolTipEnabled(true);
	mpBtnStretch->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnStretch_Pressed));

	// Right-Aligned Unified Toggle Pills on Row 2 (ALL 5 use the exact same sleek pill toggle design!)
	mpPillLive3D = mpSet->CreateWidgetFrame(cVector3f(0, y2, 1.0f), cVector2f(80.0f, 25.0f), false, mpTopBar, false, false);
	mpPillLive3D->SetDrawBackground(false);
	mpPillLive3D->SetToolTip(_W("Render live 3D footage of the open Level Editor map inside the Event Creator preview monitor"));
	mpPillLive3D->SetToolTipEnabled(true);
	mpPillLive3D->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(PillLive3D_OnDraw));
	mpPillLive3D->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(PillLive3D_OnMouseDown));
	mpPillLive3D->AddCallback(eGuiMessage_MouseMove, this, kGuiCallback(PillLive3D_OnMouseMove));

	mpPillLantern = mpSet->CreateWidgetFrame(cVector3f(0, y2, 1.0f), cVector2f(82.0f, 25.0f), false, mpTopBar, false, false);
	mpPillLantern->SetDrawBackground(false);
	mpPillLantern->SetToolTip(_W("Toggle a flickering Amnesia player lantern attached to the Live 3D preview camera (not saved to map)"));
	mpPillLantern->SetToolTipEnabled(true);
	mpPillLantern->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(PillLantern_OnDraw));
	mpPillLantern->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(PillLantern_OnMouseDown));
	mpPillLantern->AddCallback(eGuiMessage_MouseMove, this, kGuiCallback(PillLantern_OnMouseMove));

	mpPillShowAuto = mpSet->CreateWidgetFrame(cVector3f(0, y2, 1.0f), cVector2f(96.0f, 25.0f), false, mpTopBar, false, false);
	mpPillShowAuto->SetDrawBackground(false);
	mpPillShowAuto->SetToolTip(_W("Show Automation Curves (ON = green): toggle automation curves & points inside Audio, Dolly, and Camera/FX clips"));
	mpPillShowAuto->SetToolTipEnabled(true);
	mpPillShowAuto->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(PillAuto_OnDraw));
	mpPillShowAuto->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(PillAuto_OnMouseDown));
	mpPillShowAuto->AddCallback(eGuiMessage_MouseMove, this, kGuiCallback(PillAuto_OnMouseMove));

	mpPillEnvSnap = mpSet->CreateWidgetFrame(cVector3f(0, y2, 1.0f), cVector2f(92.0f, 25.0f), false, mpTopBar, false, false);
	mpPillEnvSnap->SetDrawBackground(false);
	mpPillEnvSnap->SetToolTip(_W("Automation Snap (ON = green): snap automation points to 5% value steps & grid time (hold Alt while dragging for freeform)"));
	mpPillEnvSnap->SetToolTipEnabled(true);
	mpPillEnvSnap->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(PillEnvSnap_OnDraw));
	mpPillEnvSnap->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(PillEnvSnap_OnMouseDown));
	mpPillEnvSnap->AddCallback(eGuiMessage_MouseMove, this, kGuiCallback(PillEnvSnap_OnMouseMove));

	mpPillRipple = mpSet->CreateWidgetFrame(cVector3f(0, y2, 1.0f), cVector2f(96.0f, 25.0f), false, mpTopBar, false, false);
	mpPillRipple->SetDrawBackground(false);
	mpPillRipple->SetToolTip(_W("Ripple Edit (R): deleting, moving, or resizing clips shifts downstream clips automatically"));
	mpPillRipple->SetToolTipEnabled(true);
	mpPillRipple->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(PillRipple_OnDraw));
	mpPillRipple->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(PillRipple_OnMouseDown));
	mpPillRipple->AddCallback(eGuiMessage_MouseMove, this, kGuiCallback(PillRipple_OnMouseMove));

	// Right-aligned Audio & Export controls on Row 1
	mpPillPreviewVol = mpSet->CreateWidgetFrame(cVector3f(0, y1, 1.0f), cVector2f(88.0f, 25.0f), false, mpTopBar, false, false);
	mpPillPreviewVol->SetDrawBackground(false);
	mpPillPreviewVol->SetToolTip(_W("Preview Master Volume (drag or scroll to adjust, right-click to mute; affects editor preview only, not exported .hps)"));
	mpPillPreviewVol->SetToolTipEnabled(true);
	mpPillPreviewVol->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(PillPreviewVol_OnDraw));
	mpPillPreviewVol->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(PillPreviewVol_OnMouseDown));
	mpPillPreviewVol->AddCallback(eGuiMessage_MouseMove, this, kGuiCallback(PillPreviewVol_OnMouseMove));
	mpPillPreviewVol->AddCallback(eGuiMessage_MouseUp, this, kGuiCallback(PillPreviewVol_OnMouseUp));

	mpBtnSyncLang = mpSet->CreateWidgetButton(cVector3f(0, y1, 1.0f), cVector2f(96.0f, 25.0f), _W("Sync Lang"), mpTopBar);
	SetBtnIcon(mpBtnSyncLang, "ui_sync");
	mpBtnSyncLang->SetToolTip(_W("Write all Event Creator subtitle & voice text entries into your story's extra_english.lang"));
	mpBtnSyncLang->SetToolTipEnabled(true);
	mpBtnSyncLang->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnSyncLang_Pressed));

	mpBtnCopyCall = mpSet->CreateWidgetButton(cVector3f(0, y1, 1.0f), cVector2f(96.0f, 25.0f), _W("Copy Call"), mpTopBar);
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

	// Full-Word Category Filter Dropdown (replaces cramped 7-button abbreviation strip!)
	mpCmbPalFilter = mpSet->CreateWidgetComboBox(cVector3f(10.0f, 28.0f, 1.0f), cVector2f(kLeftW - 20.0f, 22.0f), _W(""), mpLeftPanel);
	mpCmbPalFilter->AddItem(_W("All Categories"));
	mpCmbPalFilter->AddItem(_W("Camera"));
	mpCmbPalFilter->AddItem(_W("Audio"));
	mpCmbPalFilter->AddItem(_W("Subtitles"));
	mpCmbPalFilter->AddItem(_W("World"));
	mpCmbPalFilter->AddItem(_W("Overlays"));
	mpCmbPalFilter->AddItem(_W("Snippets"));
	mpCmbPalFilter->SetSelectedItem(0, false, false);
	mpCmbPalFilter->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(PaletteCatCombo_Changed));

	// Pill Toggle Switch: [CAM] Short Tag vs [Camera] Full Category Title
	mpPillPalTagMode = mpSet->CreateWidgetFrame(cVector3f(10.0f, 55.0f, 1.0f), cVector2f(kLeftW - 20.0f, 22.0f), false, mpLeftPanel);
	mpPillPalTagMode->SetDrawBackground(false);
	mpPillPalTagMode->SetToolTip(_W("Toggle between shortened tags [CAM] and full category titles [Camera]"));
	mpPillPalTagMode->SetToolTipEnabled(true);
	mpPillPalTagMode->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(PalTagPill_OnDraw));
	mpPillPalTagMode->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(PalTagPill_MouseDown));

	// Eye-Candy Custom Clip Top-Bar Card List + Scrollbar
	mpPalListCanvas = mpSet->CreateWidgetFrame(cVector3f(10.0f, 81.0f, 1.0f), cVector2f(kLeftW - 36.0f, 200.0f), true, mpLeftPanel);
	mpPalListCanvas->SetDrawBackground(true);
	mpPalListCanvas->SetClipActive(true);
	mpPalListCanvas->SetToolTip(_W("Drag any action directly onto the timeline, or double-click to insert at playhead"));
	mpPalListCanvas->SetToolTipEnabled(true);
	mpPalListCanvas->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(PalCardList_OnDraw));
	mpPalListCanvas->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(PalCardList_MouseDown));
	mpPalListCanvas->AddCallback(eGuiMessage_MouseMove, this, kGuiCallback(PalCardList_MouseMove));
	mpPalListCanvas->AddCallback(eGuiMessage_MouseUp, this, kGuiCallback(PalCardList_MouseUp));
	mpPalListCanvas->AddCallback(eGuiMessage_MouseDoubleClick, this, kGuiCallback(PalCardList_MouseDoubleClick));
	mpPalListCanvas->AddCallback(eGuiMessage_MouseLeave, this, kGuiCallback(PalCardList_MouseLeave));

	mpPalListScroll = mpSet->CreateWidgetSlider(eWidgetSliderOrientation_Vertical, cVector3f(kLeftW - 24.0f, 81.0f, 1.5f), cVector2f(14.0f, 200.0f), 100, mpLeftPanel);
	mpPalListScroll->SetButtonValueAdd(30);
	mpPalListScroll->SetBarClickValueAdd(120);
	mpPalListScroll->AddCallback(eGuiMessage_SliderMove, this, kGuiCallback(PalCardScroll_Move));

	mpBtnAddClip = mpSet->CreateWidgetButton(cVector3f(10, 286, 1), cVector2f(116, 25), _W("Add Clip"), mpLeftPanel);
	SetBtnIcon(mpBtnAddClip, "ui_insert");
	mpBtnAddClip->SetAccentColor(colEmerald);
	mpBtnAddClip->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnAddClip_Pressed));

	mpBtnSaveSnippet = mpSet->CreateWidgetButton(cVector3f(132, 286, 1), cVector2f(106, 25), _W("Save Snippet"), mpLeftPanel);
	mpBtnSaveSnippet->SetAccentColor(colAmber);
	mpBtnSaveSnippet->SetToolTip(_W("Save currently selected clips as a reusable Scare Snippet (Alt+P)"));
	mpBtnSaveSnippet->SetToolTipEnabled(true);
	mpBtnSaveSnippet->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnSaveSnippet_Pressed));

	LoadSnippetsLibrary();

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
	mpTimelineCanvas->AddCallback(eGuiMessage_MouseDoubleClick, this, kGuiCallback(Timeline_MouseDoubleClick));
	mpTimelineCanvas->AddCallback(eGuiMessage_MouseMove, this, kGuiCallback(Timeline_MouseMove));
	mpTimelineCanvas->AddCallback(eGuiMessage_MouseUp, this, kGuiCallback(Timeline_MouseUp));
	mpTimelineCanvas->AddCallback(eGuiMessage_KeyPress, this, kGuiCallback(Timeline_KeyPress));

	// Inline floating textbox for double-click track renaming directly on track headers
	mpTxtTrackRename = mpSet->CreateWidgetTextBox(cVector3f(10, 30, 6.0f), cVector2f(94, 20), _W(""), mpTimelineCanvas);
	mpTxtTrackRename->SetDefaultFontSize(cVector2f(10.5f, 10.5f));
	mpTxtTrackRename->SetVisible(false);
	mpTxtTrackRename->SetEnabled(false);
	mpTxtTrackRename->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(TrackRename_Enter));
	mpTxtTrackRename->AddCallback(eGuiMessage_LostFocus, this, kGuiCallback(TrackRename_LostFocus));
	mpTxtTrackRename->AddCallback(eGuiMessage_KeyPress, this, kGuiCallback(TrackRename_KeyPress));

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

	mpInspTitleAccent = mpSet->CreateWidgetFrame(cVector3f(10, 9, 1), cVector2f(3, 15), false, mpRightPanel);
	mpInspTitleAccent->SetDrawBackground(true);

	mpLblInspTitle = mpSet->CreateWidgetLabel(cVector3f(18, 8, 1), cVector2f(kRightW - 28, 18), _W("CLIP INSPECTOR"), mpRightPanel);
	mpLblInspTitle->SetDefaultFontSize(cVector2f(12.0f, 12.0f));

	mpInspTitleLine = mpSet->CreateWidgetFrame(cVector3f(10, 28, 1), cVector2f(kRightW - 20, 1), false, mpRightPanel);
	mpInspTitleLine->SetDrawBackground(true);

	mpInspSecBar1 = mpSet->CreateWidgetFrame(cVector3f(10, 36, 1), cVector2f(3, 12), false, mpRightPanel);
	mpInspSecBar1->SetDrawBackground(true);
	mpInspSecBar1->SetBackGroundColor(cColor(0.36f, 0.68f, 0.98f, 1.0f));
	mpInspSecLbl1 = mpSet->CreateWidgetLabel(cVector3f(17, 35, 1), cVector2f(kRightW - 28, 14), _W("CLIP TIMING"), mpRightPanel);
	mpInspSecLbl1->SetDefaultFontSize(cVector2f(10.0f, 10.0f));
	mpInspSecLbl1->SetDefaultFontColor(cColor(0.36f, 0.68f, 0.98f, 1.0f));
	mpInspSecLine1 = mpSet->CreateWidgetFrame(cVector3f(10, 50, 1), cVector2f(kRightW - 20, 1), false, mpRightPanel);
	mpInspSecLine1->SetDrawBackground(true);
	mpInspSecLine1->SetBackGroundColor(cColor(0.36f, 0.68f, 0.98f, 0.28f));

	mpInspSecBar2 = mpSet->CreateWidgetFrame(cVector3f(10, 120, 1), cVector2f(3, 12), false, mpRightPanel);
	mpInspSecBar2->SetDrawBackground(true);
	mpInspSecLbl2 = mpSet->CreateWidgetLabel(cVector3f(17, 119, 1), cVector2f(kRightW - 28, 14), _W("PARAMETERS"), mpRightPanel);
	mpInspSecLbl2->SetDefaultFontSize(cVector2f(10.0f, 10.0f));
	mpInspSecLine2 = mpSet->CreateWidgetFrame(cVector3f(10, 134, 1), cVector2f(kRightW - 20, 1), false, mpRightPanel);
	mpInspSecLine2->SetDrawBackground(true);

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

	mpLblClipDur = mpSet->CreateWidgetLabel(cVector3f(124, 0, 1), cVector2f(64, 16), _W("Duration:"), mpRightPanel);
	mpTxtClipDur = mpSet->CreateWidgetTextBox(cVector3f(188, 0, 1), cVector2f(kRightW - 198, 22), _W("2"), mpRightPanel);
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

	mpLblTextCat = mpSet->CreateWidgetLabel(cVector3f(10, 0, 1), cVector2f(76, 16), _W("Category:"), mpRightPanel);
	mpTxtTextCat = mpSet->CreateWidgetTextBox(cVector3f(88, 0, 1), cVector2f(kRightW - 98, 22), _W(""), mpRightPanel);
	mpTxtTextCat->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(Inspector_Changed));
	mpTxtTextCat->AddCallback(eGuiMessage_LostFocus, this, kGuiCallback(Inspector_Changed));

	mpLblTextEntry = mpSet->CreateWidgetLabel(cVector3f(10, 0, 1), cVector2f(76, 16), _W("Entry ID:"), mpRightPanel);
	mpTxtTextEntry = mpSet->CreateWidgetTextBox(cVector3f(88, 0, 1), cVector2f(kRightW - 98, 22), _W(""), mpRightPanel);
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

	mpBtnExportOverlayPack = mpSet->CreateWidgetButton(cVector3f(10, 0, 1), cVector2f(kRightW - 20, 24), _W("Export FC Overlay Assets (.tga + .cfg)"), mpRightPanel);
	mpBtnExportOverlayPack->SetDefaultFontSize(cVector2f(10.0f, 10.0f));
	mpBtnExportOverlayPack->SetToolTip(_W("Generate ready-to-use 1024x576 .tga overlay textures + insanity_events.cfg block for Full Conversions"));
	mpBtnExportOverlayPack->SetToolTipEnabled(true);
	mpBtnExportOverlayPack->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnExportOverlayPack_Pressed));

	mpBtnDupClip = mpSet->CreateWidgetButton(cVector3f(10, 0, 1), cVector2f(114, 24), _W("Duplicate"), mpRightPanel);
	SetBtnIcon(mpBtnDupClip, "ui_copy");
	mpBtnDupClip->SetAccentColor(colCyan);
	mpBtnDupClip->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnDupClip_Pressed));

	mpBtnDelClip = mpSet->CreateWidgetButton(cVector3f(130, 0, 1), cVector2f(kRightW - 140, 24), _W("Delete"), mpRightPanel);
	SetBtnIcon(mpBtnDelClip, "ui_trash");
	mpBtnDelClip->SetAccentColor(colCrimson);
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
	if(mpTopBarRowDiv) mpTopBarRowDiv->SetSize(cVector2f(vTot.x, 1.0f));
	mpTopBarDiv->SetSize(cVector2f(vTot.x, 1.0f));

	// ---- Row 1 Dynamic Spacing: Left Sequence | Center Transport | Right Audio & Export ----
	float y1 = 6.0f;
	float fLeftEnd = mpBtnDelSeq ? (mpBtnDelSeq->GetLocalPosition().x + mpBtnDelSeq->GetSize().x) : 580.0f;
	float fTransportW = 64.0f + 6.0f + 58.0f + 6.0f + 68.0f + 10.0f + 116.0f; // 328px
	float fMinRightVolX = fLeftEnd + 18.0f + fTransportW + 12.0f;
	float fCopyX = cMath::Max(vTot.x - 106.0f, fMinRightVolX + 198.0f);
	float fSyncX = fCopyX - 102.0f;
	float fVolX  = fSyncX - 96.0f;
	if(mpPillPreviewVol) mpPillPreviewVol->SetPosition(cVector3f(fVolX, y1, 1.0f));
	mpBtnCopyCall->SetPosition(cVector3f(fCopyX, y1, 1.0f));
	mpBtnSyncLang->SetPosition(cVector3f(fSyncX, y1, 1.0f));

	float fAvailMid = fVolX - fLeftEnd - 24.0f;
	float fTransX = fLeftEnd + 18.0f;
	if(fAvailMid > fTransportW)
		fTransX = fLeftEnd + 12.0f + floorf((fAvailMid - fTransportW) * 0.5f);
	if(mpTopBarSep1) mpTopBarSep1->SetPosition(cVector3f(fLeftEnd + 9.0f, y1 + 2.0f, 2.2f));
	if(mpBtnPlayPause) mpBtnPlayPause->SetPosition(cVector3f(fTransX, y1, 1.0f));
	if(mpBtnStop)      mpBtnStop->SetPosition(cVector3f(fTransX + 70.0f, y1, 1.0f));
	if(mpPillLoop)     mpPillLoop->SetPosition(cVector3f(fTransX + 134.0f, y1, 1.0f));
	if(mpLblTimecode)  mpLblTimecode->SetPosition(cVector3f(fTransX + 212.0f, y1 + 5.0f, 1.0f));

	// ---- Row 2 Dynamic Spacing: Left Edit Actions | Right-Aligned Unified Toggle Pills ----
	float y2 = 41.0f;
	float fMinRightStart = mpBtnStretch ? (mpBtnStretch->GetLocalPosition().x + mpBtnStretch->GetSize().x + 14.0f) : 600.0f;
	float fPillsW = 80.0f + 82.0f + 96.0f + 92.0f + 96.0f + 4.0f * 8.0f; // 478px
	float fPillX = cMath::Max(fMinRightStart, vTot.x - fPillsW - 10.0f);
	if(mpPillLive3D)   { mpPillLive3D->SetPosition(cVector3f(fPillX, y2, 1.0f));   fPillX += 88.0f; }
	if(mpPillLantern)  { mpPillLantern->SetPosition(cVector3f(fPillX, y2, 1.0f));  fPillX += 90.0f; }
	if(mpPillShowAuto) { mpPillShowAuto->SetPosition(cVector3f(fPillX, y2, 1.0f)); fPillX += 104.0f; }
	if(mpPillEnvSnap)  { mpPillEnvSnap->SetPosition(cVector3f(fPillX, y2, 1.0f));  fPillX += 100.0f; }
	if(mpPillRipple)   { mpPillRipple->SetPosition(cVector3f(fPillX, y2, 1.0f)); }

	float fBodyH = vTot.y - kTopBarH;
	float fCenterW = cMath::Max(200.0f, vTot.x - kLeftW - kRightW);

	mpLeftPanel->SetPosition(cVector3f(0, kTopBarH, 1.5f));
	mpLeftPanel->SetSize(cVector2f(kLeftW, fBodyH));
	mpLeftDiv->SetSize(cVector2f(1.0f, fBodyH));

	float fSeqSetH = 166.0f;
	float fPalListH = cMath::Max(80.0f, fBodyH - 81.0f - 36.0f - fSeqSetH - 14.0f);
	if(mpPalListCanvas)
		mpPalListCanvas->SetSize(cVector2f(kLeftW - 36.0f, fPalListH));
	if(mpPalListScroll)
	{
		mpPalListScroll->SetPosition(cVector3f(kLeftW - 24.0f, 81.0f, 1.5f));
		mpPalListScroll->SetSize(cVector2f(14.0f, fPalListH));
	}
	UpdatePalListScrollbar();
	mpBtnAddClip->SetPosition(cVector3f(10.0f, 81.0f + fPalListH + 6.0f, 1.0f));
	if(mpBtnSaveSnippet) mpBtnSaveSnippet->SetPosition(cVector3f(132.0f, 81.0f + fPalListH + 6.0f, 1.0f));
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
		CloseTimeStretchDialog();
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
	if(mpTopBarRowDiv) mpTopBarRowDiv->SetBackGroundColor(cColor(pal.mBorderSubtle.r, pal.mBorderSubtle.g, pal.mBorderSubtle.b, 0.55f));
	if(mpTopBarSep1)   mpTopBarSep1->SetBackGroundColor(pal.mBorderStrong);
	if(mpTopBarSep2)   mpTopBarSep2->SetBackGroundColor(pal.mBorderStrong);
	if(mpTopBarSep3)   mpTopBarSep3->SetBackGroundColor(pal.mBorderStrong);
	if(mpInspTitleAccent) mpInspTitleAccent->SetBackGroundColor(pal.mAccent);
	if(mpInspTitleLine)   mpInspTitleLine->SetBackGroundColor(cColor(pal.mAccent.r, pal.mAccent.g, pal.mAccent.b, 0.30f));
	mpLblSeq->SetDefaultFontColor(pal.mTextPrimary);
	mpLblTimecode->SetDefaultFontColor(pal.mAccent);

	mpLeftPanel->SetBackGroundColor(pal.mPanelSurface);
	mpLeftDiv->SetBackGroundColor(pal.mBorderSubtle);
	mpLblPaletteTitle->SetDefaultFontColor(pal.mAccent);
	if(mpPalListCanvas) mpPalListCanvas->SetBackGroundColor(pal.mInputWell);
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
	mlSelectedEnvClipId = -1;
	mlSelectedEnvPtIdx = -1;
	msetSelectedLanes.clear();
	CommitTrackRename(false);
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
	mlSelectedEnvClipId = -1;
	mlSelectedEnvPtIdx = -1;
	CommitTrackRename(false);
	UpdateTimelineScrollbars();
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
	mlSelectedEnvClipId = -1;
	mlSelectedEnvPtIdx = -1;
	CommitTrackRename(false);
	UpdateTimelineScrollbars();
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
		mpCmbSeq->SetText(_W("(No events - click + New)"));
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
	mvFilteredPaletteTypes.clear();

	if(mlPaletteTrackFilter == 5)
	{
		if(mpBtnAddClip) mpBtnAddClip->SetText(_W("Insert Snippet"));
		mlSelectedPalIdx = mvSnippets.empty() ? -1 : cMath::Clamp(mlSelectedPalIdx, 0, (int)mvSnippets.size() - 1);
		mfPalListScrollY = 0.0f;
		UpdatePalListScrollbar();
		return;
	}

	if(mpBtnAddClip) mpBtnAddClip->SetText(_W("Add Clip"));
	for(int i = 0; i < (int)eEventClip_LastEnum; ++i)
	{
		const cEventClipTypeMeta& meta = cScriptEventProject::GetClipMeta((eEventClipType)i);
		if(mlPaletteTrackFilter >= 0 && (int)meta.mTrack != mlPaletteTrackFilter)
			continue;
		mvFilteredPaletteTypes.push_back((eEventClipType)i);
	}
	mlSelectedPalIdx = mvFilteredPaletteTypes.empty() ? -1 : cMath::Clamp(mlSelectedPalIdx, 0, (int)mvFilteredPaletteTypes.size() - 1);
	mfPalListScrollY = 0.0f;
	UpdatePalListScrollbar();
}

void cScriptEventWorkspace::UpdatePalListScrollbar()
{
	if(mpPalListScroll == NULL || mpPalListCanvas == NULL) return;
	int lCount = (mlPaletteTrackFilter == 5) ? (int)mvSnippets.size() : (int)mvFilteredPaletteTypes.size();
	float fViewH = mpPalListCanvas->GetSize().y;
	float fTotalH = 6.0f + (float)lCount * (kPalCardH + kPalCardGap);
	float fMaxScroll = cMath::Max(0.0f, fTotalH - fViewH);
	mfPalListScrollY = cMath::Clamp(mfPalListScrollY, 0.0f, fMaxScroll);

	mbUpdatingPalListScroll = true;
	int lMax = (int)ceilf(fMaxScroll);
	mpPalListScroll->SetMaxValue(lMax);
	mpPalListScroll->SetBarValueSize(cMath::Max(20, (int)fViewH));
	mpPalListScroll->SetValue((int)mfPalListScrollY, false);
	mpPalListScroll->SetEnabled(lMax > 0);
	mbUpdatingPalListScroll = false;
}

int cScriptEventWorkspace::HitTestPalCardList(float afGlobalY) const
{
	if(mpPalListCanvas == NULL) return -1;
	int lCount = (mlPaletteTrackFilter == 5) ? (int)mvSnippets.size() : (int)mvFilteredPaletteTypes.size();
	if(lCount <= 0) return -1;
	float fLocalY = afGlobalY - mpPalListCanvas->GetGlobalPosition().y + mfPalListScrollY - 4.0f;
	if(fLocalY < 0.0f) return -1;
	int lIdx = (int)(fLocalY / (kPalCardH + kPalCardGap));
	if(lIdx < 0 || lIdx >= lCount) return -1;
	return lIdx;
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
		mpInspSecBar1, mpInspSecLbl1, mpInspSecLine1,
		mpInspSecBar2, mpInspSecLbl2, mpInspSecLine2,
		mpLblClipLabel, mpTxtClipLabel, mpLblClipStart, mpTxtClipStart, mpLblClipDur, mpTxtClipDur,
		mpLblTarget, mpCmbTarget, mpLblFromArea, mpCmbFromArea, mpLblLookTarget, mpCmbLookTarget,
		mpLblFile, mpTxtFile, mpBtnBrowseFile, mpBtnTestSound,
		mpLblTextCat, mpTxtTextCat, mpLblTextEntry, mpTxtTextEntry, mpLblTextBody, mpTxtTextBody,
		mpLblVal1, mpTxtVal1, mpLblVal2, mpTxtVal2, mpLblVal3, mpTxtVal3,
		mpChkFlag1, mpChkFlag2,
		mpLblColor, mpFrmColorBorder, mpBtnPickColor, mpBtnExportOverlayPack,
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
	cColor trCol = cScriptEventProject::GetTrackColor(meta.mTrack);
	mpLblInspTitle->SetText(_W("CLIP: ") + cString::To16Char(meta.mpLabel));
	mpLblInspTitle->SetDefaultFontColor(trCol);
	if(mpInspTitleAccent) mpInspTitleAccent->SetBackGroundColor(trCol);
	if(mpInspTitleLine)   mpInspTitleLine->SetBackGroundColor(cColor(trCol.r, trCol.g, trCol.b, 0.34f));

	auto ShowW = [](iWidget* apW, float ax, float ay)
	{
		if(apW == NULL) return;
		apW->SetPosition(cVector3f(ax, ay, 1.0f));
		apW->SetVisible(true);
		apW->SetEnabled(true);
	};

	float y = 36.0f;
	ShowW(mpInspSecBar1, 10.0f, y + 1.0f);
	ShowW(mpInspSecLbl1, 17.0f, y);
	ShowW(mpInspSecLine1, 10.0f, y + 15.0f);
	y += 20.0f;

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
		ShowW(mpTxtClipDur, 184.0f, y);
		mpTxtClipDur->SetSize(cVector2f(kRightW - 194.0f, 22.0f));
		mpTxtClipDur->SetText(FormatFloatCompactW(pClip->mfDuration));
	}
	y += 32.0f;

	// Track-colored Parameters Section Header!
	if(mpInspSecBar2)  mpInspSecBar2->SetBackGroundColor(trCol);
	if(mpInspSecLbl2)
	{
		mpInspSecLbl2->SetText(cString::To16Char(cString::ToUpperCase(tString(cScriptEventProject::GetTrackName(meta.mTrack))) + " PARAMETERS"));
		mpInspSecLbl2->SetDefaultFontColor(trCol);
	}
	if(mpInspSecLine2) mpInspSecLine2->SetBackGroundColor(cColor(trCol.r, trCol.g, trCol.b, 0.30f));
	ShowW(mpInspSecBar2, 10.0f, y + 1.0f);
	ShowW(mpInspSecLbl2, 17.0f, y);
	ShowW(mpInspSecLine2, 10.0f, y + 15.0f);
	y += 21.0f;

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
		mpLblTextCat->SetText(_W("Category:"));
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

		mpLblTextBody->SetText(_W("Subtitle Text:"));
		ShowW(mpLblTextBody, 10.0f, y);
		y += 16.0f;
		mpTxtTextBody->SetSize(cVector2f(kRightW - 20.0f, 24.0f));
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

	case eEventClip_PlayerMotion:
		ShowVal1(L"Walk Speed Mul:", pClip->mfVal1);
		ShowVal2(L"Run Speed Mul:", pClip->mfVal2);
		ShowFlag1(L"Force player crouching", pClip->mbFlag1);
		ShowFlag2(L"Auto-restore speed at end", pClip->mbFlag2);
		break;

	case eEventClip_PostFX:
		ShowVal1(L"Sepia Color (0-1):", pClip->mfVal1);
		ShowVal2(L"Radial Blur (0-0.3):", pClip->mfVal2);
		ShowVal3(L"Image Trail (0-2):", pClip->mfVal3);
		ShowFlag1(L"Auto-clear FX at clip end", pClip->mbFlag1);
		break;

	case eEventClip_MapFog:
		mpLblColor->SetText(_W("Fog Color:"));
		ShowW(mpLblColor, 10.0f, y + 4.0f);
		ShowW(mpFrmColorBorder, 84.0f, y);
		mpFrmColorSwatch->SetBackGroundColor(cColor(pClip->mColor.r, pClip->mColor.g, pClip->mColor.b, 1.0f));
		ShowW(mpBtnPickColor, 132.0f, y);
		y += 30.0f;
		ShowVal1(L"Start Dist:", pClip->mfVal1);
		ShowVal2(L"End Dist:", pClip->mfVal2);
		ShowVal3(L"Falloff Exp:", pClip->mfVal3);
		ShowFlag1(L"Enable map fog", pClip->mbFlag1);
		ShowFlag2(L"Disable fog at clip end", pClip->mbFlag2);
		break;

	case eEventClip_LanternControl:
		ShowFlag1(L"Lantern Lit (unchecked = snuff out)", pClip->mbFlag1);
		ShowFlag2(L"Lock lantern disabled during clip", pClip->mbFlag2);
		break;

	case eEventClip_AudioSlowMo:
		ShowVal1(L"Sound Speed (0.2-2):", pClip->mfVal1);
		ShowVal2(L"Master Vol (0-1):", pClip->mfVal2);
		ShowVal3(L"Fade Time (s):", pClip->mfVal3);
		ShowFlag1(L"Auto-restore 1.0 speed/vol at end", pClip->mbFlag1);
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

	case eEventClip_DoorMotion:
		ShowTarget(L"Swing Door:", "Entity");
		ShowVal1(L"Max Angle (deg):", pClip->mfVal1);
		ShowVal2(L"Push Force:", pClip->mfVal2);
		ShowVal3(L"Swing Dir (+1/-1):", pClip->mfVal3);
		ShowFlag1(L"Smooth ease curve (S-curve)", pClip->mbFlag1);
		ShowFlag2(L"Auto-latch shut when curve hits 0%", pClip->mbFlag2);
		break;

	case eEventClip_PropImpulse:
		ShowTarget(L"Prop Entity:", "Entity");
		ShowVal1(L"Impulse X:", pClip->mfVal1);
		ShowVal2(L"Impulse Y:", pClip->mfVal2);
		ShowVal3(L"Impulse Z:", pClip->mfVal3);
		break;

	case eEventClip_PropFade:
		ShowTarget(L"Prop Entity:", "Entity");
		ShowFlag1(L"Fade In (unchecked = Fade Out)", pClip->mbFlag1);
		ShowFlag2(L"Reverse fade at clip end", pClip->mbFlag2);
		break;

	case eEventClip_PropAnim:
		ShowTarget(L"Prop Entity:", "Entity");
		ShowFile(L"Animation Name:", false, false);
		ShowVal1(L"Blend Fade (s):", pClip->mfVal1);
		ShowFlag1(L"Loop animation", pClip->mbFlag1);
		break;

	case eEventClip_PropRotate:
	{
		ShowTarget(L"Prop Entity:", "Entity");
		mpLblLookTarget->SetText(_W("Spin Axis:"));
		ShowW(mpLblLookTarget, 10.0f, y + 3.0f);
		ShowW(mpCmbLookTarget, 82.0f, y);
		mpCmbLookTarget->SetSize(cVector2f(kRightW - 92.0f, 22.0f));
		mpCmbLookTarget->ClearItems();
		static const char* kAxes[3] = { "X", "Y", "Z" };
		int lSel = 1;
		for(int ai = 0; ai < 3; ++ai)
		{
			mpCmbLookTarget->AddItem(cString::To16Char(kAxes[ai]));
			if(pClip->msTextEntry == kAxes[ai]) lSel = ai;
		}
		mpCmbLookTarget->SetSelectedItem(lSel, false, false);
		y += 28.0f;
		ShowVal1(L"Acceleration:", pClip->mfVal1);
		ShowVal2(L"Goal Speed:", pClip->mfVal2);
		ShowFlag1(L"Stop rotation at clip end", pClip->mbFlag1);
		break;
	}

	case eEventClip_MoveObject:
		ShowTarget(L"MoveObject:", "Entity");
		ShowVal1(L"State (0=Close, 1=Open):", pClip->mfVal1);
		break;

	case eEventClip_EnemyPatrol:
		ShowTarget(L"Enemy:", "Entity");
		ShowFile(L"PathNodes (comma-sep):", false, false);
		ShowVal1(L"Wait per Node (s):", pClip->mfVal1);
		ShowFlag1(L"Clear existing patrol first", pClip->mbFlag1);
		ShowFlag2(L"Alert enemy to player pos", pClip->mbFlag2);
		break;

	case eEventClip_EnemyCue:
	{
		ShowTarget(L"Enemy:", "Entity");
		mpLblLookTarget->SetText(_W("Cue Action:"));
		ShowW(mpLblLookTarget, 10.0f, y + 3.0f);
		ShowW(mpCmbLookTarget, 82.0f, y);
		mpCmbLookTarget->SetSize(cVector2f(kRightW - 92.0f, 22.0f));
		mpCmbLookTarget->ClearItems();
		static const char* kECues[5] = { "TeleportToNode", "FadeToSmoke", "HuntPlayer", "AlertInvestigate", "DisableTriggers" };
		int lSel = 0;
		for(int ei = 0; ei < 5; ++ei)
		{
			mpCmbLookTarget->AddItem(cString::To16Char(kECues[ei]));
			if(pClip->msTextEntry == kECues[ei]) lSel = ei;
		}
		mpCmbLookTarget->SetSelectedItem(lSel, false, false);
		y += 28.0f;
		if(pClip->msTextEntry.empty() || pClip->msTextEntry == "TeleportToNode")
		{
			ShowFile(L"PathNode Name:", false, false);
			ShowFlag1(L"Activate enemy first", pClip->mbFlag1);
		}
		else if(pClip->msTextEntry == "FadeToSmoke")
			ShowFlag1(L"Play dissolve sound", pClip->mbFlag1);
		else if(pClip->msTextEntry == "DisableTriggers")
			ShowFlag1(L"Disable enemy triggers", pClip->mbFlag1);
		break;
	}

	case eEventClip_FadeLight:
		ShowTarget(L"Light:", "Light");
		mpLblColor->SetText(_W("Light Color:"));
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

	case eEventClip_MapFinale:
	{
		mpLblLookTarget->SetText(_W("Finale Mode:"));
		ShowW(mpLblLookTarget, 10.0f, y + 3.0f);
		ShowW(mpCmbLookTarget, 82.0f, y);
		mpCmbLookTarget->SetSize(cVector2f(kRightW - 92.0f, 22.0f));
		mpCmbLookTarget->ClearItems();
		static const char* kModes[3] = { "ChangeMap", "AutoSave", "StartCredits" };
		int lSel = 0;
		for(int mi = 0; mi < 3; ++mi)
		{
			mpCmbLookTarget->AddItem(cString::To16Char(kModes[mi]));
			if(pClip->msTextEntry == kModes[mi]) lSel = mi;
		}
		mpCmbLookTarget->SetSelectedItem(lSel, false, false);
		y += 28.0f;
		if(pClip->msTextEntry.empty() || pClip->msTextEntry == "ChangeMap")
		{
			ShowFile(L"Map (.map):", false, false);
			ShowTarget(L"StartArea:", "PlayerStart");
		}
		else if(pClip->msTextEntry == "StartCredits")
		{
			ShowFile(L"Music (.ogg):", true, true);
			mpLblTextCat->SetText(_W("Lang Cat:"));
			ShowW(mpLblTextCat, 10.0f, y + 3.0f);
			mpTxtTextCat->SetSize(cVector2f(kRightW - 92.0f, 22.0f));
			mpTxtTextCat->SetText(cString::To16Char(pClip->msTextCat));
			ShowW(mpTxtTextCat, 82.0f, y);
			y += 28.0f;
			mpLblTextBody->SetText(_W("Lang Entry:"));
			ShowW(mpLblTextBody, 10.0f, y + 3.0f);
			mpTxtTextBody->SetSize(cVector2f(kRightW - 92.0f, 22.0f));
			mpTxtTextBody->SetText(cString::To16Char(pClip->msTextBody));
			ShowW(mpTxtTextBody, 82.0f, y);
			y += 28.0f;
			ShowFlag1(L"Loop credits music", pClip->mbFlag1);
		}
		break;
	}

	case eEventClip_CustomHps:
		ShowFile(L"AngelScript Call:", false, false);
		break;

	case eEventClip_OverlayBlackBars:
		ShowVal1(L"Bar Height (%):", pClip->mfVal1);
		ShowVal2(L"Fade/Slide In (s):", pClip->mfVal2);
		ShowVal3(L"Fade/Slide Out (s):", pClip->mfVal3);
		ShowFlag1(L"Hide crosshair during bars", pClip->mbFlag1);
		ShowFlag2(L"Vanilla aspect fallback (1.18x)", pClip->mbFlag2);
		y += 4.0f;
		ShowW(mpBtnExportOverlayPack, 10.0f, y);
		y += 28.0f;
		break;

	case eEventClip_OverlayMask:
	{
		mpLblLookTarget->SetText(_W("Mask Style:"));
		ShowW(mpLblLookTarget, 10.0f, y + 3.0f);
		ShowW(mpCmbLookTarget, 82.0f, y);
		mpCmbLookTarget->SetSize(cVector2f(kRightW - 92.0f, 22.0f));
		mpCmbLookTarget->ClearItems();
		static const char* kMaskOpts[5] = { "DarkVignette", "Keyhole", "GasMask", "Binoculars", "CustomImage" };
		int lSelIdx = 0;
		for(int mi = 0; mi < 5; ++mi)
		{
			mpCmbLookTarget->AddItem(cString::To16Char(kMaskOpts[mi]));
			if(pClip->msTextEntry == kMaskOpts[mi]) lSelIdx = mi;
		}
		mpCmbLookTarget->SetSelectedItem(lSelIdx, false, false);
		y += 28.0f;

		if(pClip->msTextEntry == "CustomImage")
			ShowFile(L"Image (.png/.tga/.dds):", true, false);

		ShowVal1(L"Opacity (0-1):", pClip->mfVal1);
		ShowVal2(L"Fade In (s):", pClip->mfVal2);
		ShowVal3(L"Fade Out (s):", pClip->mfVal3);
		ShowFlag1(L"Vanilla RadialBlur boost", pClip->mbFlag1);
		ShowFlag2(L"Auto-clear overlay at end", pClip->mbFlag2);
		y += 4.0f;
		ShowW(mpBtnExportOverlayPack, 10.0f, y);
		y += 28.0f;
		break;
	}

	case eEventClip_OverlayBlood:
	{
		mpLblLookTarget->SetText(_W("Splatter:"));
		ShowW(mpLblLookTarget, 10.0f, y + 3.0f);
		ShowW(mpCmbLookTarget, 82.0f, y);
		mpCmbLookTarget->SetSize(cVector2f(kRightW - 92.0f, 22.0f));
		mpCmbLookTarget->ClearItems();
		static const char* kBloodOpts[3] = { "BloodSplat", "Claws", "Slash" };
		int lSelIdx = 0;
		for(int bi = 0; bi < 3; ++bi)
		{
			mpCmbLookTarget->AddItem(cString::To16Char(kBloodOpts[bi]));
			if(pClip->msTextEntry == kBloodOpts[bi]) lSelIdx = bi;
		}
		mpCmbLookTarget->SetSelectedItem(lSelIdx, false, false);
		y += 28.0f;

		ShowVal1(L"Damage (0=Visual):", pClip->mfVal1);
		ShowVal2(L"Flash Opacity:", pClip->mfVal2);
		ShowFlag1(L"Spin player head on hit", pClip->mbFlag1);
		ShowFlag2(L"Lethal (can kill player)", pClip->mbFlag2);
		break;
	}

	case eEventClip_OverlayFlash:
		ShowVal1(L"Fade In (s):", pClip->mfVal1);
		ShowVal2(L"Peak Hold (s):", pClip->mfVal2);
		ShowVal3(L"Fade Out (s):", pClip->mfVal3);
		ShowFlag1(L"Emotion Flash (.lang text+snd)", pClip->mbFlag1);
		if(pClip->mbFlag1)
		{
			ShowFile(L"Sound (.snt):", true, true);
			ShowLangFields();
		}
		else
		{
			mpLblColor->SetText(_W("Tint Color:"));
			ShowW(mpLblColor, 10.0f, y + 4.0f);
			ShowW(mpFrmColorBorder, 84.0f, y);
			mpFrmColorSwatch->SetBackGroundColor(cColor(pClip->mColor.r, pClip->mColor.g, pClip->mColor.b, 1.0f));
			ShowW(mpBtnPickColor, 132.0f, y);
			y += 30.0f;
		}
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
	if(IsLaneLocked(pClip->mlLane))
	{
		ShowToast("Track is locked (Alt+L to unlock)");
		SyncClipInspectorUI();
		return;
	}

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
	bool bFadeInChanged = (next.mType == eEventClip_PlaySound && cMath::Abs(next.mfVal1 - pClip->mfVal1) > 0.001f) ||
						  (next.mType == eEventClip_PlayMusic && cMath::Abs(next.mfVal3 - pClip->mfVal3) > 0.001f);
	bool bDurChanged = cScriptEventProject::GetClipMeta(next.mType).mbHasDuration &&
					   cMath::Abs(next.mfDuration - pClip->mfDuration) > 0.001f;
	float fOrigDurForEnv = pClip->mfDuration;
	std::vector<cAudioEnvPoint> vOrigEnvForDur = pClip->mvEnvPoints;
	bool bFileChanged = (next.msFile != pClip->msFile);
	bool bSubChanged = (next.mType == eEventClip_Subtitle || next.mType == eEventClip_VoiceLine ||
						(next.mType == eEventClip_OverlayFlash && next.mbFlag1)) &&
					   (next.msTextCat != pClip->msTextCat || next.msTextEntry != pClip->msTextEntry || next.msTextBody != pClip->msTextBody);
	*pClip = next;
	pClip->EnsureDefaultEnvelope();

	// Keep existing automation points anchored at their real timestamps when Duration is edited in Inspector!
	if(bDurChanged && pClip->HasAutomationCurve() && vOrigEnvForDur.size() >= 2)
	{
		bool bSmooth = pClip->UsesSmoothEnvelope();
		std::vector<cAudioEnvPoint> vRemapped;
		auto EvalOrig = [&](float u) -> float
		{
			u = cMath::Clamp(u, 0.0f, 1.0f);
			if(u <= vOrigEnvForDur.front().mfNormTime) return vOrigEnvForDur.front().mfValue;
			for(size_t i = 0; i + 1 < vOrigEnvForDur.size(); ++i)
			{
				const cAudioEnvPoint& a = vOrigEnvForDur[i];
				const cAudioEnvPoint& b = vOrigEnvForDur[i + 1];
				if(u <= b.mfNormTime || i + 2 == vOrigEnvForDur.size())
				{
					float span = b.mfNormTime - a.mfNormTime;
					float f = (span > 0.0001f) ? cMath::Clamp((u - a.mfNormTime) / span, 0.0f, 1.0f) : 1.0f;
					if(bSmooth) f = f * f * (3.0f - 2.0f * f);
					return a.mfValue + (b.mfValue - a.mfValue) * f;
				}
			}
			return vOrigEnvForDur.back().mfValue;
		};
		vRemapped.push_back(cAudioEnvPoint(0.0f, vOrigEnvForDur.front().mfValue));
		if(pClip->mfDuration > fOrigDurForEnv)
		{
			for(size_t i = 1; i < vOrigEnvForDur.size(); ++i)
			{
				float fSec = vOrigEnvForDur[i].mfNormTime * fOrigDurForEnv;
				float fNewN = cMath::Clamp(fSec / pClip->mfDuration, 0.001f, 0.999f);
				if(i + 1 == vOrigEnvForDur.size() && vRemapped.size() >= 2 &&
				   cMath::Abs(vOrigEnvForDur[i].mfValue - vRemapped.back().mfValue) < 0.001f)
					continue;
				vRemapped.push_back(cAudioEnvPoint(fNewN, vOrigEnvForDur[i].mfValue));
			}
			vRemapped.push_back(cAudioEnvPoint(1.0f, vOrigEnvForDur.back().mfValue));
		}
		else
		{
			for(size_t i = 1; i + 1 < vOrigEnvForDur.size(); ++i)
			{
				float fSec = vOrigEnvForDur[i].mfNormTime * fOrigDurForEnv;
				if(fSec < pClip->mfDuration - 0.02f)
					vRemapped.push_back(cAudioEnvPoint(cMath::Clamp(fSec / pClip->mfDuration, 0.001f, 0.995f), vOrigEnvForDur[i].mfValue));
			}
			vRemapped.push_back(cAudioEnvPoint(1.0f, EvalOrig(pClip->mfDuration / cMath::Max(0.01f, fOrigDurForEnv))));
		}
		if(vRemapped.size() >= 2) pClip->mvEnvPoints = vRemapped;
	}

	// Live-mirror subtitle edits straight into the Lang Editor tab!
	if(bSubChanged)
		PushSubtitlesToLangEditor(false, false);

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

	// If user manually typed a new Fade In / Fade Time in Inspector, reflect it directly on the automation envelope!
	if(bFadeInChanged && pClip->mvEnvPoints.size() >= 2)
	{
		float fDur = cMath::Max(0.25f, pClip->mfDuration);
		float fFadeSec = (pClip->mType == eEventClip_PlaySound) ? cMath::Max(0.0f, pClip->mfVal1) : cMath::Max(0.0f, pClip->mfVal3);
		float fPeak = 0.85f;
		for(size_t i = 0; i < pClip->mvEnvPoints.size(); ++i)
			if(pClip->mvEnvPoints[i].mfValue > fPeak) fPeak = pClip->mvEnvPoints[i].mfValue;
		if(fFadeSec > 0.02f)
		{
			float fInN = cMath::Clamp(fFadeSec / fDur, 0.02f, 0.48f);
			if(pClip->mvEnvPoints.size() >= 3)
				fInN = cMath::Min(fInN, cMath::Max(0.02f, pClip->mvEnvPoints[2].mfNormTime - 0.02f));
			pClip->mvEnvPoints[0].mfNormTime = 0.0f;
			pClip->mvEnvPoints[0].mfValue = 0.0f;
			pClip->mvEnvPoints[1].mfNormTime = fInN;
			pClip->mvEnvPoints[1].mfValue = fPeak;
		}
		else
		{
			pClip->mvEnvPoints[0].mfValue = pClip->mvEnvPoints[1].mfValue;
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

	// Snap to start or end edge of any other clip & Cue Markers on the timeline!
	if(const cScriptEventSequence* pSeq = GetActiveSequence())
	{
		for(size_t m = 0; m < pSeq->mvMarkers.size(); ++m)
		{
			TryAnchor(pSeq->mvMarkers[m].mfTime, 0.0f);
			if(afClipDur > 0.05f) TryAnchor(pSeq->mvMarkers[m].mfTime, afClipDur);
		}
		if(pSeq->mbLoopRegionEnabled)
		{
			TryAnchor(pSeq->mfLoopInTime, 0.0f);
			TryAnchor(pSeq->mfLoopOutTime, 0.0f);
			if(afClipDur > 0.05f)
			{
				TryAnchor(pSeq->mfLoopInTime, afClipDur);
				TryAnchor(pSeq->mfLoopOutTime, afClipDur);
			}
		}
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
	if(IsLaneLocked(pClip->mlLane))
	{
		ShowToast("Track is locked (Alt+L to unlock)");
		return;
	}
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

	// Split automation envelope smoothly at the cut point for ALL automated clip types!
	if(pClip->HasAutomationCurve() && pClip->mvEnvPoints.size() >= 2)
	{
		bool bSmooth = pClip->UsesSmoothEnvelope();
		float fCutVal = pClip->EvaluateEnvelope(fCutNorm, bSmooth);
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

	// Include any linked clip partners and filter out clips on locked tracks
	std::set<int> setExpanded;
	pSeq->CollectLinkedClipIds(setMove, setExpanded);
	setMove.clear();
	for(std::set<int>::const_iterator it = setExpanded.begin(); it != setExpanded.end(); ++it)
	{
		if(const cScriptEventClip* pC = pSeq->FindClip(*it))
		{
			if(!IsLaneLocked(pC->mlLane))
				setMove.insert(*it);
		}
	}
	if(setMove.empty())
	{
		ShowToast("Track is locked (Alt+L to unlock)");
		return;
	}

	// Verify all moved clips remain in valid bounds, unlocked lanes & don't overlap any unselected clip
	for(std::set<int>::iterator it = setMove.begin(); it != setMove.end(); ++it)
	{
		const cScriptEventClip* pC = pSeq->FindClip(*it);
		if(pC == NULL) continue;
		float fNewT = pC->mfStartTime + afDeltaSec;
		int lNewL = pC->mlLane + alDeltaLane;
		if(fNewT < -0.0001f || lNewL < 0 || lNewL >= kEventTimelineLaneCount) return;
		if(IsLaneLocked(lNewL)) return;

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

float cScriptEventWorkspace::GetLaneHeight(int alLane) const
{
	if(alLane < 0 || alLane >= kEventTimelineLaneCount) return kEventDefaultLaneH;
	const cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq == NULL) return kEventDefaultLaneH;
	if(pSeq->IsLaneHiddenByCollapse(alLane)) return 0.0f;
	return cMath::Clamp(pSeq->mvTracks[alLane].mfHeight, kEventMinLaneH, kEventMaxLaneH);
}

float cScriptEventWorkspace::GetLaneStride(int alLane) const
{
	float fH = GetLaneHeight(alLane);
	return (fH > 0.0f) ? (fH + kLaneGap) : 0.0f;
}

float cScriptEventWorkspace::GetTotalLanesHeight() const
{
	float fSum = 0.0f;
	for(int i = 0; i < kEventTimelineLaneCount; ++i)
		fSum += GetLaneStride(i);
	return fSum;
}

float cScriptEventWorkspace::LaneToCanvasY(int alLane) const
{
	int lClamped = cMath::Clamp(alLane, 0, kEventTimelineLaneCount - 1);
	float fAcc = 0.0f;
	for(int i = 0; i < lClamped; ++i)
		fAcc += GetLaneStride(i);
	return kRulerH + fAcc - mfScrollLaneY;
}

int cScriptEventWorkspace::CanvasYToLane(float afLocalY) const
{
	float fContentY = (afLocalY - kRulerH) + mfScrollLaneY;
	if(fContentY <= 0.0f) return 0;
	float fAcc = 0.0f;
	int lLastVisible = 0;
	for(int i = 0; i < kEventTimelineLaneCount; ++i)
	{
		float fSt = GetLaneStride(i);
		if(fSt <= 0.0f) continue;
		lLastVisible = i;
		if(fContentY < fAcc + fSt)
			return i;
		fAcc += fSt;
	}
	return lLastVisible;
}

int cScriptEventWorkspace::HitTestLaneDivider(const cVector2f& avLocal) const
{
	if(avLocal.x < 0.0f || avLocal.x > kLaneHeaderW + 10.0f || avLocal.y < kRulerH)
		return -1;

	float fAcc = kRulerH - mfScrollLaneY;
	for(int i = 0; i < kEventTimelineLaneCount; ++i)
	{
		float fSt = GetLaneStride(i);
		if(fSt <= 0.0f) continue;
		float fBottomY = fAcc + fSt - 1.0f;
		if(cMath::Abs(avLocal.y - fBottomY) <= 4.5f)
			return i;
		fAcc += fSt;
	}
	return -1;
}

void cScriptEventWorkspace::BeginTrackRename(int alLane)
{
	cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq == NULL || mpTxtTrackRename == NULL || alLane < 0 || alLane >= kEventTimelineLaneCount) return;
	if(pSeq->IsLaneHiddenByCollapse(alLane)) return;

	mDragMode = eDragMode_None;
	mlRenamingMarkerId = -1;
	mlRenamingLane = alLane;
	float fY = LaneToCanvasY(alLane);
	float fH = GetLaneHeight(alLane);
	bool bSub = (pSeq->mvTracks[alLane].mlParentLane >= 0);
	float fX = bSub ? 22.0f : 10.0f;
	float fBoxW = cMath::Max(48.0f, kLaneHeaderW - fX - 24.0f);
	float fBoxY = fY + cMath::Max(2.0f, (fH - 20.0f) * 0.5f);

	mpTxtTrackRename->SetPosition(cVector3f(fX, fBoxY, 6.0f));
	mpTxtTrackRename->SetSize(cVector2f(fBoxW, 20.0f));
	mpTxtTrackRename->SetText(cString::To16Char(pSeq->mvTracks[alLane].msName));
	mpTxtTrackRename->SetVisible(true);
	mpTxtTrackRename->SetEnabled(true);
	if(mpSet) mpSet->SetFocusedWidget(mpTxtTrackRename);
}

void cScriptEventWorkspace::BeginMarkerRename(int alMarkerId)
{
	cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq == NULL || mpTxtTrackRename == NULL) return;
	cEventCueMarker* pMk = pSeq->FindMarker(alMarkerId);
	if(pMk == NULL) return;

	mDragMode = eDragMode_None;
	mlRenamingLane = -1;
	mlRenamingMarkerId = alMarkerId;
	float fX = cMath::Clamp(TimeToCanvasX(pMk->mfTime), kLaneHeaderW + 2.0f, mpTimelineCanvas->GetSize().x - 104.0f);
	mpTxtTrackRename->SetPosition(cVector3f(fX, 3.0f, 6.0f));
	mpTxtTrackRename->SetSize(cVector2f(100.0f, 20.0f));
	mpTxtTrackRename->SetText(cString::To16Char(pMk->msLabel));
	mpTxtTrackRename->SetVisible(true);
	mpTxtTrackRename->SetEnabled(true);
	if(mpSet) mpSet->SetFocusedWidget(mpTxtTrackRename);
}

void cScriptEventWorkspace::CommitTrackRename(bool abSave)
{
	if(mlRenamingMarkerId >= 0 && mpTxtTrackRename != NULL)
	{
		int lMkId = mlRenamingMarkerId;
		mlRenamingMarkerId = -1;
		if(abSave)
		{
			if(cScriptEventSequence* pSeq = GetActiveSequence())
			{
				if(cEventCueMarker* pMk = pSeq->FindMarker(lMkId))
				{
					tString sNew = cString::To8Char(mpTxtTrackRename->GetText());
					while(!sNew.empty() && (sNew[0] == ' ' || sNew[0] == '\t')) sNew.erase(0, 1);
					while(!sNew.empty() && (sNew[sNew.size() - 1] == ' ' || sNew[sNew.size() - 1] == '\t')) sNew.erase(sNew.size() - 1);
					if(!sNew.empty() && sNew != pMk->msLabel)
					{
						PushUndo();
						pMk->msLabel = sNew;
						NotifyProjectModified();
					}
				}
			}
		}
		mpTxtTrackRename->SetVisible(false);
		mpTxtTrackRename->SetEnabled(false);
		FocusTimeline();
		return;
	}

	if(mlRenamingLane < 0 || mpTxtTrackRename == NULL) return;
	int lLane = mlRenamingLane;
	mlRenamingLane = -1;

	if(abSave)
	{
		if(cScriptEventSequence* pSeq = GetActiveSequence())
		{
			if(lLane >= 0 && lLane < kEventTimelineLaneCount)
			{
				tString sNew = cString::To8Char(mpTxtTrackRename->GetText());
				// Trim whitespace
				while(!sNew.empty() && (sNew[0] == ' ' || sNew[0] == '\t')) sNew.erase(0, 1);
				while(!sNew.empty() && (sNew[sNew.size() - 1] == ' ' || sNew[sNew.size() - 1] == '\t')) sNew.erase(sNew.size() - 1);
				if(sNew != pSeq->mvTracks[lLane].msName)
				{
					PushUndo();
					pSeq->mvTracks[lLane].msName = sNew;
					NotifyProjectModified();
				}
			}
		}
	}

	mpTxtTrackRename->SetVisible(false);
	mpTxtTrackRename->SetEnabled(false);
	FocusTimeline();
}

void cScriptEventWorkspace::OpenTrackColorPicker(int alLane)
{
	cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq == NULL || mpSet == NULL || alLane < 0 || alLane >= kEventTimelineLaneCount) return;

	mlColorPickLane = alLane;
	if(pSeq->mvTracks[alLane].mbHasColor)
		mTrackPickerColor = pSeq->mvTracks[alLane].mColor;
	else
		mTrackPickerColor = cColor(0.28f, 0.72f, 0.96f, 1.0f);
	mTrackPickerColor.a = 1.0f;

	cVector2f vScreen = mpSet->GetVirtualSize();
	cVector3f vPop(cMath::Min(kLeftW + kLaneHeaderW + 12.0f, cMath::Max(16.0f, vScreen.x - 420.0f)), 140.0f, 40.0f);
	mpSet->CreatePopUpColorPicker(&mTrackPickerColor, vPop, this, kGuiCallback(TrackColor_Callback));
}

void cScriptEventWorkspace::GroupSelectedLanes()
{
	cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq == NULL || msetSelectedLanes.size() < 2) return;
	PushUndo();
	int lLeader = pSeq->GroupLanes(msetSelectedLanes);
	if(lLeader >= 0)
	{
		UpdateTimelineScrollbars();
		NotifyProjectModified();
	}
}

void cScriptEventWorkspace::UngroupSelectedLanes()
{
	cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq == NULL || msetSelectedLanes.empty()) return;
	PushUndo();
	pSeq->UngroupLanes(msetSelectedLanes);
	UpdateTimelineScrollbars();
	NotifyProjectModified();
}

void cScriptEventWorkspace::ShowToast(const tString& asMsg, float afDuration)
{
	msEnvToastText = asMsg;
	mfEnvToastTimer = afDuration;
}

bool cScriptEventWorkspace::IsLaneAudible(int alLane) const
{
	const cScriptEventSequence* pSeq = GetActiveSequence();
	if(alLane < 0 || alLane >= kEventTimelineLaneCount) return false;
	if(pSeq && pSeq->IsLaneEffectivelyMuted(alLane, msetMutedLanes)) return false;
	if(!msetSoloLanes.empty())
	{
		if(msetSoloLanes.count(alLane) > 0) return true;
		if(pSeq)
		{
			int lPar = pSeq->mvTracks[alLane].mlParentLane;
			if(lPar >= 0 && msetSoloLanes.count(lPar) > 0) return true;
		}
		return false;
	}
	return true;
}

bool cScriptEventWorkspace::IsLaneLocked(int alLane) const
{
	const cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq == NULL || alLane < 0 || alLane >= kEventTimelineLaneCount) return false;
	if(pSeq->mvTracks[alLane].mbLocked) return true;
	int lPar = pSeq->mvTracks[alLane].mlParentLane;
	if(lPar >= 0 && lPar < kEventTimelineLaneCount && lPar != alLane && pSeq->mvTracks[lPar].mbLocked)
		return true;
	return false;
}

void cScriptEventWorkspace::ToggleSoloActiveLane()
{
	int lLane = mlLastClickedLane;
	if(lLane < 0)
	{
		if(const cScriptEventClip* pC = GetSelectedClip()) lLane = pC->mlLane;
	}
	if(lLane < 0 || lLane >= kEventTimelineLaneCount) return;
	if(msetSoloLanes.count(lLane) > 0) { msetSoloLanes.erase(lLane); ShowToast("Unsoloed Track " + cString::ToString(lLane + 1)); }
	else { msetSoloLanes.insert(lLane); ShowToast("Soloed Track " + cString::ToString(lLane + 1)); }
}

void cScriptEventWorkspace::ToggleLockActiveLane()
{
	cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq == NULL) return;
	int lLane = mlLastClickedLane;
	if(lLane < 0)
	{
		if(const cScriptEventClip* pC = GetSelectedClip()) lLane = pC->mlLane;
	}
	if(lLane < 0 || lLane >= kEventTimelineLaneCount) return;
	PushUndo();
	pSeq->mvTracks[lLane].mbLocked = !pSeq->mvTracks[lLane].mbLocked;
	ShowToast(pSeq->mvTracks[lLane].mbLocked ? ("Locked Track " + cString::ToString(lLane + 1)) : ("Unlocked Track " + cString::ToString(lLane + 1)));
	NotifyProjectModified();
}

void cScriptEventWorkspace::ToggleLinkSelectedClips()
{
	cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq == NULL) return;
	std::set<int> setIds = msetSelectedClipIds;
	if(mlSelectedClipId >= 0) setIds.insert(mlSelectedClipId);
	if(setIds.empty()) { ShowToast("Select 2+ clips (Shift+Click) to link"); return; }

	PushUndo();
	int lRes = pSeq->ToggleLinkClips(setIds);
	if(lRes > 0)
		ShowToast("Linked " + cString::ToString((int)setIds.size()) + " clips [L" + cString::ToString(lRes) + "]");
	else if(lRes == 0)
		ShowToast("Unlinked selected clips");
	else
		ShowToast("Select 2+ clips to link together");
	NotifyProjectModified();
}

void cScriptEventWorkspace::AddMarkerAtPlayhead()
{
	cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq == NULL)
	{
		mlActiveSeqIdx = mProject.AddSequence("NewEvent");
		RebuildSequenceCombo();
		SyncSequenceSettingsUI();
		pSeq = GetActiveSequence();
	}
	if(pSeq == NULL) return;
	PushUndo();
	float fT = SnapTime(mfPlayheadTime);
	cEventCueMarker* pMk = pSeq->AddMarker(fT);
	if(pMk)
		ShowToast("Added Marker '" + pMk->msLabel + "' @ " + cString::To8Char(FormatFloatCompactW(fT)) + "s");
	NotifyProjectModified();
}

void cScriptEventWorkspace::JumpToAdjacentMarker(int alDir)
{
	const cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq == NULL || pSeq->mvMarkers.empty()) { ShowToast("No Cue Markers yet (press M to add)"); return; }

	float fBest = -1.0f;
	for(size_t i = 0; i < pSeq->mvMarkers.size(); ++i)
	{
		float mt = pSeq->mvMarkers[i].mfTime;
		if(alDir > 0 && mt > mfPlayheadTime + 0.01f)
		{
			if(fBest < 0.0f || mt < fBest) fBest = mt;
		}
		else if(alDir < 0 && mt < mfPlayheadTime - 0.01f)
		{
			if(fBest < 0.0f || mt > fBest) fBest = mt;
		}
	}
	if(fBest >= 0.0f)
	{
		StopPlayback();
		mfPlayheadTime = fBest;
		UpdateTimecodeLabel();
	}
}

void cScriptEventWorkspace::SetLoopRegionBound(bool abIsOut)
{
	cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq == NULL) return;
	PushUndo();
	float fT = SnapTime(mfPlayheadTime);
	pSeq->mbLoopRegionEnabled = true;
	mbLoopPlayback = true;
	if(mpBtnLoop) mpBtnLoop->SetPressed(true, false);
	if(!abIsOut)
	{
		pSeq->mfLoopInTime = fT;
		if(pSeq->mfLoopOutTime <= pSeq->mfLoopInTime + 0.25f)
			pSeq->mfLoopOutTime = pSeq->mfLoopInTime + 2.0f;
		ShowToast("Loop In @ " + cString::To8Char(FormatFloatCompactW(fT)) + "s");
	}
	else
	{
		pSeq->mfLoopOutTime = cMath::Max(0.25f, fT);
		if(pSeq->mfLoopInTime >= pSeq->mfLoopOutTime - 0.25f)
			pSeq->mfLoopInTime = cMath::Max(0.0f, pSeq->mfLoopOutTime - 2.0f);
		ShowToast("Loop Out @ " + cString::To8Char(FormatFloatCompactW(pSeq->mfLoopOutTime)) + "s");
	}
	NotifyProjectModified();
}

int cScriptEventWorkspace::HitTestMarkerOnRuler(const cVector2f& avLocal) const
{
	if(avLocal.y > kRulerH + 2.0f || avLocal.x < kLaneHeaderW) return -1;
	const cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq == NULL) return -1;
	for(int i = (int)pSeq->mvMarkers.size() - 1; i >= 0; --i)
	{
		float fMX = TimeToCanvasX(pSeq->mvMarkers[i].mfTime);
		if(avLocal.x >= fMX - 6.0f && avLocal.x <= fMX + 58.0f && avLocal.y >= 10.0f && avLocal.y <= kRulerH + 1.0f)
			return pSeq->mvMarkers[i].mlId;
	}
	return -1;
}

int cScriptEventWorkspace::HitTestLoopHandleOnRuler(const cVector2f& avLocal) const
{
	if(avLocal.y > 12.0f || avLocal.x < kLaneHeaderW) return 0;
	const cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq == NULL || !pSeq->mbLoopRegionEnabled) return 0;
	float fInX = TimeToCanvasX(pSeq->mfLoopInTime);
	float fOutX = TimeToCanvasX(pSeq->mfLoopOutTime);
	if(fabsf(avLocal.x - fInX) <= 8.0f) return 1;
	if(fabsf(avLocal.x - fOutX) <= 8.0f) return 2;
	return 0;
}

void cScriptEventWorkspace::ApplyRippleShiftAfter(int alLane, float afAfterTime, float afDeltaSec, const std::set<int>& asetIgnoreIds)
{
	cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq == NULL || cMath::Abs(afDeltaSec) < 0.0005f) return;
	for(size_t i = 0; i < pSeq->mvClips.size(); ++i)
	{
		cScriptEventClip& cl = pSeq->mvClips[i];
		if(asetIgnoreIds.count(cl.mlId) > 0) continue;
		if(alLane >= 0 && cl.mlLane != alLane) continue;
		if(IsLaneLocked(cl.mlLane)) continue;
		if(cl.mfStartTime >= afAfterTime - 0.005f)
			cl.mfStartTime = cMath::Max(0.0f, cl.mfStartTime + afDeltaSec);
	}
	pSeq->ResolveAllOverlaps();
	pSeq->RecalcLength();
}

void cScriptEventWorkspace::ApplyTimeStretch(float afFactor)
{
	cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq == NULL || afFactor < 0.1f || afFactor > 10.0f || cMath::Abs(afFactor - 1.0f) < 0.001f) return;

	std::set<int> setTargets = msetSelectedClipIds;
	if(mlSelectedClipId >= 0) setTargets.insert(mlSelectedClipId);
	bool bWholeSeq = setTargets.empty();
	if(bWholeSeq)
	{
		for(size_t i = 0; i < pSeq->mvClips.size(); ++i)
			if(!IsLaneLocked(pSeq->mvClips[i].mlLane))
				setTargets.insert(pSeq->mvClips[i].mlId);
	}
	if(setTargets.empty()) return;

	float fAnchorT = 1e9f;
	for(std::set<int>::iterator it = setTargets.begin(); it != setTargets.end(); ++it)
	{
		if(const cScriptEventClip* pC = pSeq->FindClip(*it))
			if(!IsLaneLocked(pC->mlLane) && pC->mfStartTime < fAnchorT)
				fAnchorT = pC->mfStartTime;
	}
	if(fAnchorT > 1e8f) return;

	PushUndo();
	for(std::set<int>::iterator it = setTargets.begin(); it != setTargets.end(); ++it)
	{
		cScriptEventClip* pC = pSeq->FindClip(*it);
		if(pC == NULL || IsLaneLocked(pC->mlLane)) continue;
		pC->mfStartTime = cMath::Max(0.0f, fAnchorT + (pC->mfStartTime - fAnchorT) * afFactor);
		if(cScriptEventProject::GetClipMeta(pC->mType).mbHasDuration && !pC->IsAudioClip())
			pC->mfDuration = cMath::Max(0.25f, pC->mfDuration * afFactor);
	}
	// Resolve any accidental overlaps created by stretching non-contiguous clips
	for(std::set<int>::iterator it = setTargets.begin(); it != setTargets.end(); ++it)
	{
		cScriptEventClip* pC = pSeq->FindClip(*it);
		if(pC == NULL || IsLaneLocked(pC->mlLane)) continue;
		float fEffDur = cScriptEventSequence::GetCollisionDuration(*pC);
		if(pSeq->HasOverlap(pC->mlLane, pC->mfStartTime, fEffDur, pC->mlId))
			pC->mlLane = pSeq->FindFreeLane(pC->mlLane, pC->mfStartTime, fEffDur, pC->mlId);
	}
	if(bWholeSeq)
	{
		for(size_t m = 0; m < pSeq->mvMarkers.size(); ++m)
			pSeq->mvMarkers[m].mfTime = cMath::Max(0.0f, fAnchorT + (pSeq->mvMarkers[m].mfTime - fAnchorT) * afFactor);
	}
	pSeq->ResolveAllOverlaps();
	pSeq->RecalcLength();
	SyncClipInspectorUI();
	NotifyProjectModified();

	char buf[64];
	snprintf(buf, sizeof(buf), "Stretched %d clip(s) by %.2fx", (int)setTargets.size(), afFactor);
	ShowToast(buf);
}

void cScriptEventWorkspace::OpenTimeStretchDialog()
{
	if(mpSet == NULL) return;
	CloseTimeStretchDialog();

	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	cVector2f vScr = mpSet->GetVirtualSize();
	cVector2f vSz(356.0f, 178.0f);
	mpStretchWindow = mpSet->CreateWidgetWindow(eWidgetWindowButtonFlag_ButtonClose,
		cVector3f((vScr.x - vSz.x) * 0.5f, (vScr.y - vSz.y) * 0.5f, 80.0f), vSz, _W("Time-Stretch Timing"));
	mpStretchWindow->AddCallback(eGuiMessage_WindowClose, this, kGuiCallback(StretchModal_Close));

	std::set<int> setSel = msetSelectedClipIds;
	if(mlSelectedClipId >= 0) setSel.insert(mlSelectedClipId);
	tWString sScope = setSel.empty()
		? _W("Scale timing of ENTIRE active sequence (unlocked tracks):")
		: (_W("Scale timing of ") + cString::ToStringW((int)setSel.size()) + _W(" selected clip(s):"));

	mpLblStretchInfo = mpSet->CreateWidgetLabel(cVector3f(14, 34, 1), cVector2f(vSz.x - 28, 18), sScope, mpStretchWindow);
	mpLblStretchInfo->SetDefaultFontColor(pal.mTextPrimary);

	static const wchar_t* kChipLbls[5] = { L"0.75x", L"0.85x", L"1.15x", L"1.25x", L"1.50x" };
	for(int i = 0; i < 5; ++i)
	{
		mvBtnStretchChip[i] = mpSet->CreateWidgetButton(cVector3f(14.0f + i * 66.0f, 60.0f, 1.0f), cVector2f(62.0f, 25.0f), kChipLbls[i], mpStretchWindow);
		mvBtnStretchChip[i]->SetUserValue(i);
		mvBtnStretchChip[i]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(StretchModal_BtnPressed));
	}

	cWidgetLabel* pLblCust = mpSet->CreateWidgetLabel(cVector3f(14, 98, 1), cVector2f(130, 18), _W("Custom Speed Factor:"), mpStretchWindow);
	pLblCust->SetDefaultFontColor(pal.mTextMuted);
	mpTxtStretchFactor = mpSet->CreateWidgetTextBox(cVector3f(152, 94, 1), cVector2f(90, 24), _W("1.25"), mpStretchWindow, eWidgetTextBoxInputType_Numeric, 0.05f);

	mpBtnStretchCancel = mpSet->CreateWidgetButton(cVector3f(14, 136, 1), cVector2f(92, 26), _W("Cancel"), mpStretchWindow);
	mpBtnStretchCancel->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(StretchModal_BtnPressed));

	mpBtnStretchApply = mpSet->CreateWidgetButton(cVector3f(vSz.x - 126, 136, 1), cVector2f(112, 26), _W("Apply Stretch"), mpStretchWindow);
	mpBtnStretchApply->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(StretchModal_BtnPressed));

	mpSet->SetFocusedWidget(mpTxtStretchFactor);
}

void cScriptEventWorkspace::CloseTimeStretchDialog()
{
	mbCloseStretchDialogPending = false;
	if(mpStretchWindow && mpSet)
	{
		mpSet->DestroyWidget(mpStretchWindow, true);
		mpStretchWindow = NULL;
		mpTxtStretchFactor = NULL;
		mpLblStretchInfo = NULL;
		for(int i = 0; i < 5; ++i) mvBtnStretchChip[i] = NULL;
		mpBtnStretchApply = NULL;
		mpBtnStretchCancel = NULL;
	}
}

void cScriptEventWorkspace::LoadSnippetsLibrary()
{
	mvSnippets.clear();

	// 1. Built-in Horror Starter Snippets
	{
		cEventSnippet sn;
		sn.msName = "Lightning + Thunder";
		sn.mbBuiltIn = true;
		cScriptEventClip cLight; cLight.mType = eEventClip_FadeLight; cLight.mTrack = eEventTrack_WorldScares;
		cLight.mfStartTime = 0.0f; cLight.mfDuration = 0.35f; cLight.mlLane = 0; cLight.msLabel = "Lightning Flash";
		cLight.msTarget = "PointLight_1"; cLight.mColor = cColor(0.85f, 0.92f, 1.0f, 1.0f); cLight.mfVal1 = -1.0f;
		cScriptEventClip cSnd; cSnd.mType = eEventClip_PlayGuiSound; cSnd.mTrack = eEventTrack_AudioMusic;
		cSnd.mfStartTime = 0.15f; cSnd.mfDuration = 2.5f; cSnd.mlLane = 1; cSnd.msLabel = "Thunder Clap";
		cSnd.msFile = "general_thunder.snt"; cSnd.mfVal1 = 0.95f;
		cScriptEventClip cShk; cShk.mType = eEventClip_ScreenShake; cShk.mTrack = eEventTrack_CameraPlayer;
		cShk.mfStartTime = 0.15f; cShk.mfDuration = 1.2f; cShk.mlLane = 2; cShk.msLabel = "Thunder Rumble";
		cShk.mfVal1 = 0.06f; cShk.mfVal2 = 0.1f; cShk.mfVal3 = 0.5f;
		sn.mvClips.push_back(cLight); sn.mvClips.push_back(cSnd); sn.mvClips.push_back(cShk);
		mvSnippets.push_back(sn);
	}
	{
		cEventSnippet sn;
		sn.msName = "Sudden Scare Sting";
		sn.mbBuiltIn = true;
		cScriptEventClip cSnd; cSnd.mType = eEventClip_PlayGuiSound; cSnd.mTrack = eEventTrack_AudioMusic;
		cSnd.mfStartTime = 0.0f; cSnd.mfDuration = 2.0f; cSnd.mlLane = 0; cSnd.msLabel = "Scare Sting";
		cSnd.msFile = "react_scare.snt"; cSnd.mfVal1 = 1.0f;
		cScriptEventClip cFov; cFov.mType = eEventClip_FadeFOV; cFov.mTrack = eEventTrack_CameraPlayer;
		cFov.mfStartTime = 0.0f; cFov.mfDuration = 1.5f; cFov.mlLane = 1; cFov.msLabel = "Shock Zoom";
		cFov.mfVal1 = 0.72f; cFov.mfVal2 = 3.0f; cFov.mbFlag1 = true;
		cScriptEventClip cSan; cSan.mType = eEventClip_SanityHit; cSan.mTrack = eEventTrack_WorldScares;
		cSan.mfStartTime = 0.05f; cSan.mfDuration = 0.75f; cSan.mlLane = 2; cSan.msLabel = "Sanity Drop";
		cSan.mfVal1 = 18.0f; cSan.mbFlag1 = true;
		sn.mvClips.push_back(cSnd); sn.mvClips.push_back(cFov); sn.mvClips.push_back(cSan);
		mvSnippets.push_back(sn);
	}

	// 2. Load User-Saved Snippets from disk (<HomeDir>/toolhub_event_snippets.hps)
	if(mpEditor)
	{
		tWString sPath = mpEditor->GetHomeDir() + _W("toolhub_event_snippets.hps");
		if(cPlatform::FileExists(sPath))
		{
			FILE* fp = cPlatform::OpenFile(sPath, _W("rb"));
			if(fp)
			{
				fseek(fp, 0, SEEK_END);
				long lSz = ftell(fp);
				fseek(fp, 0, SEEK_SET);
				if(lSz > 0 && lSz < 4 * 1024 * 1024)
				{
					tString sBuf((size_t)lSz, '\0');
					size_t lRead = fread(&sBuf[0], 1, (size_t)lSz, fp);
					sBuf.resize(lRead);
					cScriptEventProject tmpProj;
					if(tmpProj.DeserializeFromHpsText(sBuf))
					{
						for(int i = 0; i < tmpProj.GetSequenceCount(); ++i)
						{
							const cScriptEventSequence* pS = tmpProj.GetSequence(i);
							if(pS && !pS->mvClips.empty())
							{
								cEventSnippet sn;
								sn.msName = pS->msName;
								sn.mbBuiltIn = false;
								sn.mvClips = pS->mvClips;
								mvSnippets.push_back(sn);
							}
						}
					}
				}
				fclose(fp);
			}
		}
	}
}

void cScriptEventWorkspace::SaveSnippetsLibrary()
{
	if(mpEditor == NULL) return;
	cScriptEventProject tmpProj;
	for(size_t i = 0; i < mvSnippets.size(); ++i)
	{
		if(mvSnippets[i].mbBuiltIn) continue;
		int lIdx = tmpProj.AddSequence(mvSnippets[i].msName);
		if(cScriptEventSequence* pS = tmpProj.GetSequence(lIdx))
			pS->mvClips = mvSnippets[i].mvClips;
	}
	tString sData = tmpProj.SerializeMetadataBlock();
	tWString sPath = mpEditor->GetHomeDir() + _W("toolhub_event_snippets.hps");
	FILE* fp = cPlatform::OpenFile(sPath, _W("wb"));
	if(fp)
	{
		fwrite(sData.data(), 1, sData.size(), fp);
		fclose(fp);
	}
}

void cScriptEventWorkspace::SaveSelectionAsSnippet()
{
	const cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq == NULL) return;
	std::set<int> setIds = msetSelectedClipIds;
	if(mlSelectedClipId >= 0) setIds.insert(mlSelectedClipId);
	if(setIds.empty()) { ShowToast("Select 1+ clips first to save as a Snippet"); return; }

	float fMinT = 1e9f;
	int lMinLane = kEventTimelineLaneCount;
	std::vector<cScriptEventClip> vRel;
	for(std::set<int>::iterator it = setIds.begin(); it != setIds.end(); ++it)
	{
		if(const cScriptEventClip* pC = pSeq->FindClip(*it))
		{
			if(pC->mfStartTime < fMinT) fMinT = pC->mfStartTime;
			if(pC->mlLane < lMinLane) lMinLane = pC->mlLane;
			vRel.push_back(*pC);
		}
	}
	if(vRel.empty()) return;
	for(size_t i = 0; i < vRel.size(); ++i)
	{
		vRel[i].mfStartTime = cMath::Max(0.0f, vRel[i].mfStartTime - fMinT);
		vRel[i].mlLane = cMath::Max(0, vRel[i].mlLane - lMinLane);
		vRel[i].mlLinkGroupId = 0;
	}

	cEventSnippet sn;
	sn.msName = pSeq->msName + "_Snip" + cString::ToString((int)mvSnippets.size() + 1);
	sn.mbBuiltIn = false;
	sn.mvClips = vRel;
	mvSnippets.push_back(sn);
	SaveSnippetsLibrary();

	// Switch palette to Snippets category so user sees it right away!
	mlPaletteTrackFilter = 5;
	if(mpCmbPalFilter) mpCmbPalFilter->SetSelectedItem(6, false, false);
	RebuildPaletteList();
	ShowToast("Saved Snippet '" + sn.msName + "' (" + cString::ToString((int)vRel.size()) + " clips)");
}

void cScriptEventWorkspace::InsertSnippetAtPlayhead(int alSnippetIdx)
{
	if(alSnippetIdx < 0 || alSnippetIdx >= (int)mvSnippets.size()) return;
	const cEventSnippet& sn = mvSnippets[alSnippetIdx];
	if(sn.mvClips.empty()) return;

	PushUndo();
	if(GetActiveSequence() == NULL)
	{
		mlActiveSeqIdx = mProject.AddSequence("NewEvent");
		RebuildSequenceCombo();
		SyncSequenceSettingsUI();
	}
	cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq == NULL) return;

	float fBaseT = SnapTime(mfPlayheadTime);
	std::set<int> setNew;
	int lLast = -1;
	for(size_t i = 0; i < sn.mvClips.size(); ++i)
	{
		cScriptEventClip cl = sn.mvClips[i];
		cl.mlId = pSeq->mlNextClipId++;
		cl.mfStartTime = cMath::Max(0.0f, fBaseT + cl.mfStartTime);
		float fEff = cScriptEventSequence::GetCollisionDuration(cl);
		cl.mlLane = pSeq->FindFreeLane(cl.mlLane, cl.mfStartTime, fEff, -1);
		cl.EnsureDefaultEnvelope();
		pSeq->mvClips.push_back(cl);
		setNew.insert(cl.mlId);
		lLast = cl.mlId;
	}
	pSeq->RecalcLength();
	msetSelectedClipIds = setNew;
	mlSelectedClipId = lLast;
	SyncClipInspectorUI();
	NotifyProjectModified();
	FocusTimeline();
	ShowToast("Inserted Snippet '" + sn.msName + "'");
}

void cScriptEventWorkspace::CopySelectedEnvPointValue()
{
	const cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq == NULL || mlSelectedEnvClipId < 0 || mlSelectedEnvPtIdx < 0) return;
	const cScriptEventClip* pClip = pSeq->FindClip(mlSelectedEnvClipId);
	if(pClip == NULL || !pClip->HasAutomationCurve() || mlSelectedEnvPtIdx >= (int)pClip->mvEnvPoints.size()) return;

	mfCopiedEnvValue = cMath::Clamp(pClip->mvEnvPoints[mlSelectedEnvPtIdx].mfValue, 0.0f, 1.0f);
	mbHasCopiedEnvValue = true;
	char buf[48];
	snprintf(buf, sizeof(buf), "Copied %d%%", (int)(mfCopiedEnvValue * 100.0f + 0.5f));
	msEnvToastText = buf;
	mfEnvToastTimer = 1.5f;
}

void cScriptEventWorkspace::PasteCopiedEnvPointValue()
{
	cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq == NULL || !mbHasCopiedEnvValue || mlSelectedEnvClipId < 0 || mlSelectedEnvPtIdx < 0) return;
	cScriptEventClip* pClip = pSeq->FindClip(mlSelectedEnvClipId);
	if(pClip == NULL || !pClip->HasAutomationCurve() || mlSelectedEnvPtIdx >= (int)pClip->mvEnvPoints.size()) return;
	if(IsLaneLocked(pClip->mlLane))
	{
		ShowToast("Track is locked (Alt+L to unlock)");
		return;
	}

	PushUndo();
	pClip->mvEnvPoints[mlSelectedEnvPtIdx].mfValue = cMath::Clamp(mfCopiedEnvValue, 0.0f, 1.0f);
	if(pClip->IsAudioClip())
	{
		float fPk = 1.0f, fIn = 0.0f, fOut = 0.0f;
		pClip->GetEnvelopeSummary(fPk, fIn, fOut);
		if(pClip->mType == eEventClip_PlayMusic || pClip->mType == eEventClip_PlayGuiSound)
			pClip->mfVal1 = fPk;
		if(pClip->mType == eEventClip_PlaySound)
			pClip->mfVal1 = fIn;
		if(pClip->mType == eEventClip_PlayMusic)
			pClip->mfVal3 = fIn;
	}

	char buf[48];
	snprintf(buf, sizeof(buf), "Pasted %d%%", (int)(mfCopiedEnvValue * 100.0f + 0.5f));
	msEnvToastText = buf;
	mfEnvToastTimer = 1.5f;
	SyncClipInspectorUI();
	NotifyProjectModified();
}

void cScriptEventWorkspace::UpdateTimelineScrollbars()
{
	if(mpTimelineCanvas == NULL) return;
	cVector2f vSz = mpTimelineCanvas->GetSize();

	if(mpVScrollBar)
	{
		float fViewH = cMath::Max(40.0f, vSz.y - kRulerH);
		float fTotalH = GetTotalLanesHeight();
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
		if(pSeq->IsLaneHiddenByCollapse(cl.mlLane)) continue;
		const cEventClipTypeMeta& meta = cScriptEventProject::GetClipMeta(cl.mType);

		float fLaneH = GetLaneHeight(cl.mlLane);
		float fY = LaneToCanvasY(cl.mlLane) + 2.0f;
		float fH = cMath::Max(16.0f, fLaneH - 4.0f);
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
	// Map normalized time 1:1 to exact timeline width (zero horizontal padding!) so extending/retracting
	// a clip NEVER shifts interior automation points by even a single subpixel!
	float fUsableW = cMath::Max(1.0f, aRect.mfW);
	float fX = aRect.mfX + cMath::Clamp(aPt.mfNormTime, 0.0f, 1.0f) * fUsableW;
	float fY = fWTop + (1.0f - cMath::Clamp(aPt.mfValue, 0.0f, 1.0f)) * (fWH - 4.0f) + 2.0f;
	return cVector2f(fX, fY);
}

bool cScriptEventWorkspace::HitTestEnvelopePoint(const cVector2f& avLocal, int& alOutClipId, int& alOutPtIdx) const
{
	alOutClipId = -1;
	alOutPtIdx = -1;
	if(!mbShowAutomation) return false;
	const cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq == NULL || avLocal.x < kLaneHeaderW || avLocal.y < kRulerH) return false;

	std::vector<sClipDrawRect> vRects;
	ComputeClipRects(vRects);

	float fBestDistSq = 10.0f * 10.0f; // Generous 10px grab radius
	for(int i = (int)vRects.size() - 1; i >= 0; --i)
	{
		const sClipDrawRect& r = vRects[i];
		const cScriptEventClip* pClip = pSeq->FindClip(r.mlClipId);
		if(pClip == NULL || !pClip->HasAutomationCurve() || pClip->mvEnvPoints.empty()) continue;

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

//--------------------------------------------------------------------
// Procedural 2D Screen Overlay Graphics & Full Conversion Pack Exporter
//--------------------------------------------------------------------

static void GenerateProceduralOverlayRGBA(const tString& asStyle, int alW, int alH, std::vector<unsigned char>& avOutRGBA)
{
	avOutRGBA.assign((size_t)alW * (size_t)alH * 4, 0);
	auto PutPx = [&](int x, int y, float r, float g, float b, float a)
	{
		if(x < 0 || x >= alW || y < 0 || y >= alH) return;
		a = cMath::Clamp(a, 0.0f, 1.0f);
		size_t idx = ((size_t)y * (size_t)alW + (size_t)x) * 4;
		// Alpha-over blend onto existing pixel
		float dstA = avOutRGBA[idx + 3] / 255.0f;
		float outA = a + dstA * (1.0f - a);
		if(outA > 0.0001f)
		{
			float dr = avOutRGBA[idx + 0] / 255.0f;
			float dg = avOutRGBA[idx + 1] / 255.0f;
			float db = avOutRGBA[idx + 2] / 255.0f;
			float nr = (r * a + dr * dstA * (1.0f - a)) / outA;
			float ng = (g * a + dg * dstA * (1.0f - a)) / outA;
			float nb = (b * a + db * dstA * (1.0f - a)) / outA;
			avOutRGBA[idx + 0] = (unsigned char)(cMath::Clamp(nr, 0.0f, 1.0f) * 255.0f);
			avOutRGBA[idx + 1] = (unsigned char)(cMath::Clamp(ng, 0.0f, 1.0f) * 255.0f);
			avOutRGBA[idx + 2] = (unsigned char)(cMath::Clamp(nb, 0.0f, 1.0f) * 255.0f);
			avOutRGBA[idx + 3] = (unsigned char)(cMath::Clamp(outA, 0.0f, 1.0f) * 255.0f);
		}
	};

	float fAspect = (float)alW / (float)cMath::Max(1, alH);

	if(asStyle == "BlackBars")
	{
		int lBarH = (int)(alH * 0.14f);
		for(int y = 0; y < alH; ++y)
		{
			if(y < lBarH || y >= alH - lBarH)
			{
				for(int x = 0; x < alW; ++x)
					PutPx(x, y, 0.0f, 0.0f, 0.0f, 1.0f);
			}
		}
		return;
	}

	if(asStyle == "DarkVignette")
	{
		for(int y = 0; y < alH; ++y)
		{
			float ny = ((float)y / (float)(alH - 1)) * 2.0f - 1.0f;
			for(int x = 0; x < alW; ++x)
			{
				float nx = ((float)x / (float)(alW - 1)) * 2.0f - 1.0f;
				float d = sqrtf(nx * nx * 0.85f + ny * ny * 1.05f);
				float a = cMath::Clamp((d - 0.52f) / 0.68f, 0.0f, 1.0f);
				a = a * a * 0.94f;
				if(a > 0.002f) PutPx(x, y, 0.02f, 0.02f, 0.03f, a);
			}
		}
		return;
	}

	if(asStyle == "Keyhole")
	{
		for(int y = 0; y < alH; ++y)
		{
			float ny = ((float)y / (float)(alH - 1)) * 2.0f - 1.0f;
			for(int x = 0; x < alW; ++x)
			{
				float nx = (((float)x / (float)(alW - 1)) * 2.0f - 1.0f) * fAspect;
				// Upper circular bore centered at (0, -0.22), radius 0.34
				float dx = nx;
				float dy = ny + 0.22f;
				float dCircle = sqrtf(dx * dx + dy * dy) - 0.34f;
				// Lower tapered trapezoidal slot from y=-0.05 to y=+0.66
				float tSlot = cMath::Clamp((ny + 0.05f) / 0.71f, 0.0f, 1.0f);
				float fHalfSlotW = 0.12f + tSlot * 0.14f;
				float dSlotX = fabsf(nx) - fHalfSlotW;
				float dSlotY = cMath::Max(-0.05f - ny, ny - 0.66f);
				float dSlot = cMath::Max(dSlotX, dSlotY);

				float dHole = cMath::Min(dCircle, dSlot);
				float a = cMath::Clamp((dHole + 0.02f) / 0.07f, 0.0f, 1.0f);
				// Subtle dark optical inner rim shadow
				float rim = cMath::Clamp(1.0f - fabsf(dHole) / 0.12f, 0.0f, 1.0f) * 0.28f;
				PutPx(x, y, 0.01f, 0.01f, 0.015f, cMath::Max(a * 0.99f, rim));
			}
		}
		return;
	}

	if(asStyle == "GasMask" || asStyle == "Binoculars")
	{
		bool bGas = (asStyle == "GasMask");
		float fSep = bGas ? 0.50f : 0.44f;
		float fRadX = bGas ? 0.44f : 0.58f;
		float fRadY = bGas ? 0.50f : 0.58f;
		for(int y = 0; y < alH; ++y)
		{
			float ny = ((float)y / (float)(alH - 1)) * 2.0f - 1.0f;
			for(int x = 0; x < alW; ++x)
			{
				float nx = (((float)x / (float)(alW - 1)) * 2.0f - 1.0f) * fAspect;
				float dlx = (nx + fSep) / fRadX;
				float dly = (ny + (bGas ? 0.05f : 0.0f)) / fRadY;
				float drx = (nx - fSep) / fRadX;
				float dry = dly;
				float dL = sqrtf(dlx * dlx + dly * dly) - 1.0f;
				float dR = sqrtf(drx * drx + dry * dry) - 1.0f;
				float dLens = cMath::Min(dL, dR);

				float a = cMath::Clamp((dLens + 0.03f) / 0.09f, 0.0f, 1.0f);
				// Soft dirty glass condensation & vignette near lens rim for GasMask
				float grime = 0.0f;
				if(bGas && dLens < 0.04f)
				{
					float edge = cMath::Clamp((dLens + 0.30f) / 0.34f, 0.0f, 1.0f);
					float n = 0.5f + 0.5f * sinf(nx * 19.0f + ny * 13.0f) * cosf(nx * 7.0f - ny * 23.0f);
					grime = edge * edge * (0.28f + 0.16f * n);
				}
				float fCol = bGas ? 0.04f : 0.01f;
				PutPx(x, y, fCol, fCol * 1.15f, fCol * 0.9f, cMath::Clamp(a * 0.98f + grime, 0.0f, 0.99f));
			}
		}
		return;
	}

	if(asStyle == "BloodSplat")
	{
		// Crimson edge wash + organic deterministic blood droplets & drips
		for(int y = 0; y < alH; ++y)
		{
			float ny = ((float)y / (float)(alH - 1)) * 2.0f - 1.0f;
			for(int x = 0; x < alW; ++x)
			{
				float nx = ((float)x / (float)(alW - 1)) * 2.0f - 1.0f;
				float d = sqrtf(nx * nx + ny * ny);
				float edge = cMath::Clamp((d - 0.58f) / 0.65f, 0.0f, 1.0f);
				if(edge > 0.01f)
					PutPx(x, y, 0.42f, 0.015f, 0.02f, edge * edge * 0.58f);
			}
		}
		// Deterministic splatter clusters around outer perimeter
		struct sSplat { float x, y, r; };
		static const sSplat kSplats[] = {
			{ 0.12f, 0.18f, 0.075f }, { 0.19f, 0.24f, 0.040f }, { 0.08f, 0.34f, 0.055f },
			{ 0.84f, 0.15f, 0.085f }, { 0.77f, 0.22f, 0.042f }, { 0.91f, 0.31f, 0.060f },
			{ 0.14f, 0.78f, 0.090f }, { 0.23f, 0.84f, 0.048f }, { 0.07f, 0.66f, 0.044f },
			{ 0.82f, 0.76f, 0.088f }, { 0.74f, 0.83f, 0.045f }, { 0.90f, 0.64f, 0.052f },
			{ 0.34f, 0.12f, 0.036f }, { 0.65f, 0.11f, 0.042f }, { 0.48f, 0.88f, 0.055f },
			{ 0.29f, 0.71f, 0.028f }, { 0.71f, 0.62f, 0.030f }, { 0.61f, 0.28f, 0.024f }
		};
		for(size_t si = 0; si < sizeof(kSplats) / sizeof(kSplats[0]); ++si)
		{
			float cx = kSplats[si].x * alW;
			float cy = kSplats[si].y * alH;
			float rad = kSplats[si].r * alH;
			int x0 = cMath::Max(0, (int)(cx - rad * 1.4f));
			int x1 = cMath::Min(alW - 1, (int)(cx + rad * 1.4f));
			int y0 = cMath::Max(0, (int)(cy - rad * 1.4f));
			int y1 = cMath::Min(alH - 1, (int)(cy + rad * 2.2f));
			for(int y = y0; y <= y1; ++y)
			{
				for(int x = x0; x <= x1; ++x)
				{
					float dx = (float)x - cx;
					float dy = (float)y - cy;
					float ang = atan2f(dy, dx);
					float wob = 1.0f + 0.26f * sinf(ang * 5.0f + (float)si * 2.1f) + 0.14f * cosf(ang * 9.0f - (float)si);
					float rEff = rad * wob;
					float dist = sqrtf(dx * dx + dy * dy);
					float a = cMath::Clamp((rEff - dist) / cMath::Max(2.0f, rad * 0.22f), 0.0f, 1.0f);
					// Gravity drip below large splats
					if(dy > 0.0f && fabsf(dx) < rad * 0.18f && dy < rad * 1.9f)
					{
						float dripA = (1.0f - dy / (rad * 1.9f)) * (1.0f - fabsf(dx) / (rad * 0.18f));
						a = cMath::Max(a, dripA * 0.85f);
					}
					if(a > 0.02f)
						PutPx(x, y, 0.56f, 0.02f, 0.025f, a * 0.88f);
				}
			}
		}
		return;
	}

	if(asStyle == "Claws" || asStyle == "Slash")
	{
		int lCount = (asStyle == "Claws") ? 3 : 1;
		for(int c = 0; c < lCount; ++c)
		{
			float fOff = (lCount == 3) ? ((float)(c - 1) * 0.14f) : 0.0f;
			for(int y = 0; y < alH; ++y)
			{
				float v = (float)y / (float)(alH - 1);
				for(int x = 0; x < alW; ++x)
				{
					float u = (float)x / (float)(alW - 1);
					// Diagonal curved tear from top-right to bottom-left
					float curve = (0.82f - u * 0.64f) + 0.06f * sinf(u * 3.14159f) + fOff;
					float dist = fabsf(v - curve);
					// Taper ends at u < 0.12 and u > 0.88
					float lenEnv = cMath::Clamp((u - 0.10f) / 0.18f, 0.0f, 1.0f) * cMath::Clamp((0.90f - u) / 0.18f, 0.0f, 1.0f);
					float jagged = 0.026f * lenEnv * (0.75f + 0.25f * sinf(u * 47.0f + (float)c * 3.0f));
					if(dist < jagged && lenEnv > 0.01f)
					{
						float core = 1.0f - dist / cMath::Max(0.001f, jagged);
						PutPx(x, y, 0.72f * core + 0.22f, 0.02f, 0.03f, cMath::Clamp(core * 1.15f, 0.0f, 0.95f));
					}
				}
			}
		}
		return;
	}
}

static bool WriteRgbaToTga32(const tWString& asPath, int alW, int alH, const std::vector<unsigned char>& avRGBA)
{
	if(avRGBA.size() < (size_t)alW * (size_t)alH * 4) return false;
	FILE* fp = cPlatform::OpenFile(asPath, _W("wb"));
	if(fp == NULL) return false;

	unsigned char hdr[18];
	memset(hdr, 0, sizeof(hdr));
	hdr[2] = 2; // Uncompressed True-Color RGBA
	hdr[12] = (unsigned char)(alW & 0xFF);
	hdr[13] = (unsigned char)((alW >> 8) & 0xFF);
	hdr[14] = (unsigned char)(alH & 0xFF);
	hdr[15] = (unsigned char)((alH >> 8) & 0xFF);
	hdr[16] = 32;   // 32-bit BGRA
	hdr[17] = 0x28; // Top-left origin + 8 alpha bits
	fwrite(hdr, 1, 18, fp);

	std::vector<unsigned char> vRow((size_t)alW * 4);
	for(int y = 0; y < alH; ++y)
	{
		for(int x = 0; x < alW; ++x)
		{
			size_t s = ((size_t)y * (size_t)alW + (size_t)x) * 4;
			vRow[(size_t)x * 4 + 0] = avRGBA[s + 2]; // B
			vRow[(size_t)x * 4 + 1] = avRGBA[s + 1]; // G
			vRow[(size_t)x * 4 + 2] = avRGBA[s + 0]; // R
			vRow[(size_t)x * 4 + 3] = avRGBA[s + 3]; // A
		}
		fwrite(&vRow[0], 1, vRow.size(), fp);
	}
	fclose(fp);
	return true;
}

static bool WriteSilentWavFile(const tWString& asPath, int alSeconds)
{
	FILE* fp = cPlatform::OpenFile(asPath, _W("wb"));
	if(fp == NULL) return false;
	// Minimal 8kHz 8-bit mono silent WAV (8KB/sec!) so Amnesia SoundStream insanity events stay alive cleanly
	const unsigned int lRate = 8000;
	const unsigned int lDataBytes = lRate * (unsigned int)cMath::Max(1, alSeconds);
	const unsigned int lFileSize = 36 + lDataBytes;
	unsigned char hdr[44] = {
		'R','I','F','F',
		(unsigned char)(lFileSize & 0xFF), (unsigned char)((lFileSize >> 8) & 0xFF),
		(unsigned char)((lFileSize >> 16) & 0xFF), (unsigned char)((lFileSize >> 24) & 0xFF),
		'W','A','V','E', 'f','m','t',' ',
		16, 0, 0, 0,  1, 0,  1, 0,
		(unsigned char)(lRate & 0xFF), (unsigned char)((lRate >> 8) & 0xFF), 0, 0,
		(unsigned char)(lRate & 0xFF), (unsigned char)((lRate >> 8) & 0xFF), 0, 0,
		1, 0,  8, 0,
		'd','a','t','a',
		(unsigned char)(lDataBytes & 0xFF), (unsigned char)((lDataBytes >> 8) & 0xFF),
		(unsigned char)((lDataBytes >> 16) & 0xFF), (unsigned char)((lDataBytes >> 24) & 0xFF)
	};
	fwrite(hdr, 1, 44, fp);
	std::vector<unsigned char> vSilence(lDataBytes, 128); // 8-bit unsigned PCM silence = 128
	fwrite(&vSilence[0], 1, vSilence.size(), fp);
	fclose(fp);
	return true;
}

cGuiGfxElement* cScriptEventWorkspace::GetOrCreateOverlayGfx(const tString& asStyleKey, const tString& asCustomFile)
{
	if(mpEditor == NULL || mpEditor->GetEngine() == NULL) return NULL;
	cGraphics* pGfx = mpEditor->GetEngine()->GetGraphics();
	cGui* pGui = mpEditor->GetEngine()->GetGui();
	if(pGfx == NULL || pGui == NULL) return NULL;

	tString sCacheKey = (asStyleKey == "CustomImage") ? ("custom:" + asCustomFile) : ("proc:" + asStyleKey);
	std::map<tString, cGuiGfxElement*>::iterator it = mmapOverlayGfx.find(sCacheKey);
	if(it != mmapOverlayGfx.end()) return it->second;

	if(asStyleKey == "CustomImage")
	{
		if(asCustomFile.empty()) return NULL;
		cGuiGfxElement* pImg = pGui->CreateGfxTexture(asCustomFile, eGuiMaterial_Alpha, eTextureType_2D);
		if(pImg == NULL)
			pImg = pGui->CreateGfxTexture(asCustomFile, eGuiMaterial_Alpha, eTextureType_Rect);
		if(pImg == NULL && mpEditor->GetEngine()->GetResources())
		{
			tWString sFull = cString::To16Char(asCustomFile);
			if(cPlatform::FileExists(sFull))
			{
				if(cBitmap* pBmp = mpEditor->GetEngine()->GetResources()->GetBitmapLoaderHandler()->LoadBitmap(sFull, 0))
				{
					iTexture* pTex = pGfx->CreateTexture("ToolhubCustomOvl_" + cString::ToString((int)mmapOverlayTex.size()), eTextureType_2D, eTextureUsage_Normal);
					if(pTex && pTex->CreateFromBitmap(pBmp))
					{
						pImg = pGui->CreateGfxTexture(pTex, false, eGuiMaterial_Alpha, cColor(1, 1, 1, 1), false);
						mmapOverlayTex[sCacheKey] = pTex;
					}
					else if(pTex)
					{
						pGfx->DestroyTexture(pTex);
					}
					hplDelete(pBmp);
				}
			}
		}
		mmapOverlayGfx[sCacheKey] = pImg;
		return pImg;
	}

	const int lW = 512;
	const int lH = 288;
	std::vector<unsigned char> vRGBA;
	GenerateProceduralOverlayRGBA(asStyleKey, lW, lH, vRGBA);

	iTexture* pTex = pGfx->CreateTexture("ToolhubOvl_" + asStyleKey, eTextureType_2D, eTextureUsage_Normal);
	if(pTex == NULL) return NULL;
	pTex->SetWrapS(eTextureWrap_ClampToEdge);
	pTex->SetWrapT(eTextureWrap_ClampToEdge);
	pTex->CreateFromRawData(cVector3l(lW, lH, 1), ePixelFormat_RGBA, &vRGBA[0]);

	cGuiGfxElement* pElem = pGui->CreateGfxTexture(pTex, false, eGuiMaterial_Alpha, cColor(1, 1, 1, 1), false);
	mmapOverlayTex[sCacheKey] = pTex;
	mmapOverlayGfx[sCacheKey] = pElem;
	return pElem;
}

void cScriptEventWorkspace::EnsureEnvHandleGfx()
{
	if(mpEnvCircleGfx != NULL && mpEnvRingGfx != NULL) return;
	if(mpEditor == NULL || mpEditor->GetEngine() == NULL) return;
	cGraphics* pGfx = mpEditor->GetEngine()->GetGraphics();
	cGui* pGui = mpEditor->GetEngine()->GetGui();
	if(pGfx == NULL || pGui == NULL) return;

	const int lSz = 64;
	const float fHalf = (float)(lSz - 1) * 0.5f;
	std::vector<unsigned char> vCircle((size_t)lSz * (size_t)lSz * 4, 0);
	std::vector<unsigned char> vRing((size_t)lSz * (size_t)lSz * 4, 0);

	for(int y = 0; y < lSz; ++y)
	{
		for(int x = 0; x < lSz; ++x)
		{
			float dx = ((float)x - fHalf) / fHalf;
			float dy = ((float)y - fHalf) / fHalf;
			float r = sqrtf(dx * dx + dy * dy);
			size_t idx = ((size_t)y * (size_t)lSz + (size_t)x) * 4;

			// Anti-aliased solid circle (radius 0.90)
			float aC = cMath::Clamp((0.90f - r) / 0.09f, 0.0f, 1.0f);
			vCircle[idx + 0] = 255; vCircle[idx + 1] = 255; vCircle[idx + 2] = 255;
			vCircle[idx + 3] = (unsigned char)(aC * 255.0f);

			// Anti-aliased hollow ring (outer 0.92, inner 0.56)
			float aOut = cMath::Clamp((0.92f - r) / 0.08f, 0.0f, 1.0f);
			float aIn  = cMath::Clamp((r - 0.56f) / 0.08f, 0.0f, 1.0f);
			float aR   = aOut * aIn;
			vRing[idx + 0] = 255; vRing[idx + 1] = 255; vRing[idx + 2] = 255;
			vRing[idx + 3] = (unsigned char)(aR * 255.0f);
		}
	}

	if(mpEnvCircleGfx == NULL)
	{
		mpEnvCircleTex = pGfx->CreateTexture("ToolhubEnvCircle", eTextureType_2D, eTextureUsage_Normal);
		if(mpEnvCircleTex)
		{
			mpEnvCircleTex->SetWrapS(eTextureWrap_ClampToEdge);
			mpEnvCircleTex->SetWrapT(eTextureWrap_ClampToEdge);
			mpEnvCircleTex->CreateFromRawData(cVector3l(lSz, lSz, 1), ePixelFormat_RGBA, &vCircle[0]);
			mpEnvCircleGfx = pGui->CreateGfxTexture(mpEnvCircleTex, false, eGuiMaterial_Alpha, cColor(1, 1, 1, 1), false);
		}
	}
	if(mpEnvRingGfx == NULL)
	{
		mpEnvRingTex = pGfx->CreateTexture("ToolhubEnvRing", eTextureType_2D, eTextureUsage_Normal);
		if(mpEnvRingTex)
		{
			mpEnvRingTex->SetWrapS(eTextureWrap_ClampToEdge);
			mpEnvRingTex->SetWrapT(eTextureWrap_ClampToEdge);
			mpEnvRingTex->CreateFromRawData(cVector3l(lSz, lSz, 1), ePixelFormat_RGBA, &vRing[0]);
			mpEnvRingGfx = pGui->CreateGfxTexture(mpEnvRingTex, false, eGuiMaterial_Alpha, cColor(1, 1, 1, 1), false);
		}
	}
}

void cScriptEventWorkspace::DestroyOverlayGfxCache()
{
	if(mpEditor && mpEditor->GetEngine())
	{
		cGui* pGui = mpEditor->GetEngine()->GetGui();
		cGraphics* pGfx = mpEditor->GetEngine()->GetGraphics();
		if(pGui)
		{
			for(std::map<tString, cGuiGfxElement*>::iterator it = mmapOverlayGfx.begin(); it != mmapOverlayGfx.end(); ++it)
				if(it->second) pGui->DestroyGfx(it->second);
			if(mpEnvCircleGfx) { pGui->DestroyGfx(mpEnvCircleGfx); mpEnvCircleGfx = NULL; }
			if(mpEnvRingGfx)   { pGui->DestroyGfx(mpEnvRingGfx);   mpEnvRingGfx = NULL; }
		}
		if(pGfx)
		{
			for(std::map<tString, iTexture*>::iterator it = mmapOverlayTex.begin(); it != mmapOverlayTex.end(); ++it)
				if(it->second) pGfx->DestroyTexture(it->second);
			if(mpEnvCircleTex) { pGfx->DestroyTexture(mpEnvCircleTex); mpEnvCircleTex = NULL; }
			if(mpEnvRingTex)   { pGfx->DestroyTexture(mpEnvRingTex);   mpEnvRingTex = NULL; }
		}
	}
	mmapOverlayGfx.clear();
	mmapOverlayTex.clear();
}

void cScriptEventWorkspace::ExportFcOverlayPack()
{
	if(mpEditor == NULL) return;
	tWString sBaseDir = cString::AddSlashAtEndW(cString::ReplaceCharToW(mpEditor->GetWorkingDir(), _W("\\"), _W("/")));
	if(mpOwner && !mpOwner->GetFilePath().empty())
	{
		tWString sScriptDir = cString::GetFilePathW(mpOwner->GetFilePath());
		if(!sScriptDir.empty())
			sBaseDir = cString::AddSlashAtEndW(cString::ReplaceCharToW(sScriptDir, _W("\\"), _W("/")));
	}
	tWString sOutDir = sBaseDir + _W("toolhub_overlays/");
	if(!cPlatform::FolderExists(sOutDir))
		cPlatform::CreateFolder(sOutDir);

	static const char* kPresets[5] = { "BlackBars", "DarkVignette", "Keyhole", "GasMask", "Binoculars" };
	int lWritten = 0;
	tString sCfg = "<!-- Paste these <SoundStream> blocks inside your Full Conversion's config/insanity_events.cfg -->\n";
	sCfg += "<!-- Copy the .tga files & toolhub_overlay_silent.wav into your FC's graphics/ & sounds/ folders! -->\n\n";

	for(int i = 0; i < 5; ++i)
	{
		tString sName = kPresets[i];
		tString sFile = "toolhub_overlay_" + cString::ToLowerCase(sName) + ".tga";
		std::vector<unsigned char> vRGBA;
		GenerateProceduralOverlayRGBA(sName, 1024, 576, vRGBA);
		if(WriteRgbaToTga32(sOutDir + cString::To16Char(sFile), 1024, 576, vRGBA))
			++lWritten;

		sCfg += "<SoundStream Name=\"Toolhub_" + sName + "\" Set=\"ToolhubOverlays\" MinSanity=\"100\" MaxSanity=\"0\"\n";
		sCfg += "             File=\"toolhub_overlay_silent.wav\" Volume=\"0.0\" SoundDelayTime=\"0.01\"\n";
		sCfg += "             FadeScreen=\"true\" FadeColor=\"1 1 1 1\" FadeInTime=\"0.45\" FadeOutTime=\"0.45\"\n";
		sCfg += "             FadeImageFile=\"" + sFile + "\" DisablePlayer=\"false\" />\n\n";
	}

	// Include any custom image overlays used across ALL sequences in this project
	{
		std::set<tString> setDone;
		for(int s = 0; s < mProject.GetSequenceCount(); ++s)
		{
			const cScriptEventSequence* pSeq = mProject.GetSequence(s);
			if(pSeq == NULL) continue;
			for(size_t i = 0; i < pSeq->mvClips.size(); ++i)
			{
				const cScriptEventClip& cl = pSeq->mvClips[i];
				if(cl.mType == eEventClip_OverlayMask && cl.msTextEntry == "CustomImage" && !cl.msFile.empty())
				{
					tString sBase = cString::SetFileExt(cString::GetFileName(cl.msFile), "");
					tString sEv = "Toolhub_Custom_" + cScriptEventProject::SanitizeIdentifier(sBase);
					if(setDone.insert(sEv).second)
					{
						sCfg += "<SoundStream Name=\"" + sEv + "\" Set=\"ToolhubOverlays\" MinSanity=\"100\" MaxSanity=\"0\"\n";
						sCfg += "             File=\"toolhub_overlay_silent.wav\" Volume=\"0.0\" SoundDelayTime=\"0.01\"\n";
						sCfg += "             FadeScreen=\"true\" FadeColor=\"1 1 1 1\" FadeInTime=\"0.45\" FadeOutTime=\"0.45\"\n";
						sCfg += "             FadeImageFile=\"" + cString::GetFileName(cl.msFile) + "\" DisablePlayer=\"false\" />\n\n";
					}
				}
			}
		}
	}

	WriteSilentWavFile(sOutDir + _W("toolhub_overlay_silent.wav"), 30);

	FILE* fp = cPlatform::OpenFile(sOutDir + _W("toolhub_insanity_overlays.cfg"), _W("wb"));
	if(fp)
	{
		fwrite(sCfg.c_str(), 1, sCfg.size(), fp);
		fclose(fp);
	}

	ShowToast("Exported " + cString::ToString(lWritten) + " .tga overlays + .cfg to toolhub_overlays/!", 3.5f);
}

void cScriptEventWorkspace::DrawActiveOverlaysOnMonitor(float afMonX, float afMonY, float afMonW, float afMonH, float afZ, bool& abOutHideCrosshair)
{
	const cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq == NULL || mpWhiteGfx == NULL) return;

	const float t = mfPlayheadTime;
	for(size_t i = 0; i < pSeq->mvClips.size(); ++i)
	{
		const cScriptEventClip& cl = pSeq->mvClips[i];
		if(!IsLaneAudible(cl.mlLane)) continue;

		float fDur = cMath::Max(0.15f, cl.mfDuration);
		if(t < cl.mfStartTime || t > cl.mfStartTime + fDur) continue;
		float fLocalT = t - cl.mfStartTime;
		float u = cMath::Clamp(fLocalT / fDur, 0.0f, 1.0f);

		if(cl.mType == eEventClip_OverlayBlackBars)
		{
			if(cl.mbFlag1) abOutHideCrosshair = true;
			float fEnv = 1.0f;
			if(cl.mvEnvPoints.size() >= 2)
			{
				fEnv = cl.EvaluateEnvelope(u, true);
			}
			else
			{
				float fIn = cMath::Max(0.01f, cl.mfVal2);
				float fOut = cMath::Max(0.01f, cl.mfVal3);
				float aIn = cMath::Clamp(fLocalT / fIn, 0.0f, 1.0f);
				float aOut = cMath::Clamp((fDur - fLocalT) / fOut, 0.0f, 1.0f);
				fEnv = cMath::Min(aIn, aOut);
				fEnv = fEnv * fEnv * (3.0f - 2.0f * fEnv);
			}
			float fPct = cMath::Clamp(cl.mfVal1, 3.0f, 35.0f) * 0.01f;
			float fBarH = afMonH * fPct * fEnv;
			if(fBarH > 0.5f)
			{
				mpSet->DrawGfx(mpWhiteGfx, cVector3f(afMonX, afMonY, afZ + 0.04f), cVector2f(afMonW, fBarH), cColor(0.0f, 0.0f, 0.0f, 1.0f));
				mpSet->DrawGfx(mpWhiteGfx, cVector3f(afMonX, afMonY + afMonH - fBarH, afZ + 0.04f), cVector2f(afMonW, fBarH), cColor(0.0f, 0.0f, 0.0f, 1.0f));
			}
		}
		else if(cl.mType == eEventClip_OverlayMask)
		{
			float fEnv = 1.0f;
			if(cl.mvEnvPoints.size() >= 2)
			{
				fEnv = cl.EvaluateEnvelope(u, true);
			}
			else
			{
				float fIn = cMath::Max(0.01f, cl.mfVal2);
				float fOut = cMath::Max(0.01f, cl.mfVal3);
				float aIn = cMath::Clamp(fLocalT / fIn, 0.0f, 1.0f);
				float aOut = cMath::Clamp((fDur - fLocalT) / fOut, 0.0f, 1.0f);
				fEnv = cMath::Min(aIn, aOut);
			}
			float fAlpha = cMath::Clamp(cl.mfVal1 * fEnv, 0.0f, 1.0f);
			tString sStyle = cl.msTextEntry.empty() ? "DarkVignette" : cl.msTextEntry;
			if(fAlpha > 0.005f)
			{
				if(cGuiGfxElement* pGfx = GetOrCreateOverlayGfx(sStyle, cl.msFile))
				{
					mpSet->DrawGfx(pGfx, cVector3f(afMonX, afMonY, afZ + 0.02f), cVector2f(afMonW, afMonH),
						cColor(1.0f, 1.0f, 1.0f, fAlpha));
				}
			}
		}
		else if(cl.mType == eEventClip_OverlayBlood)
		{
			tString sStyle = cl.msTextEntry.empty() ? "BloodSplat" : cl.msTextEntry;
			float fIntensity = cMath::Clamp(cl.mfVal2, 0.1f, 1.0f);
			// Quick impact punch in, gradual horror fade out across clip duration
			float fIn = cMath::Clamp(fLocalT / 0.08f, 0.0f, 1.0f);
			float fOut = cMath::Clamp(1.0f - powf(u, 1.8f), 0.0f, 1.0f);
			float fAlpha = fIn * fOut * fIntensity;
			if(fAlpha > 0.005f)
			{
				if(cGuiGfxElement* pGfx = GetOrCreateOverlayGfx(sStyle))
					mpSet->DrawGfx(pGfx, cVector3f(afMonX, afMonY, afZ + 0.03f), cVector2f(afMonW, afMonH), cColor(1.0f, 1.0f, 1.0f, fAlpha));
				// Authentic Amnesia initial red hit flash (first 0.30s)
				float fFlashA = cMath::Clamp(1.0f - fLocalT / 0.30f, 0.0f, 1.0f) * 0.42f * fIntensity;
				if(fFlashA > 0.005f)
					mpSet->DrawGfx(mpWhiteGfx, cVector3f(afMonX, afMonY, afZ + 0.035f), cVector2f(afMonW, afMonH), cColor(0.68f, 0.02f, 0.03f, fFlashA));
			}
		}
		else if(cl.mType == eEventClip_OverlayFlash)
		{
			float fAlpha = 0.0f;
			if(cl.mvEnvPoints.size() >= 2)
			{
				fAlpha = cl.EvaluateEnvelope(u, true);
			}
			else
			{
				float fIn = cMath::Max(0.02f, cl.mfVal1);
				float fHold = cMath::Max(0.0f, cl.mfVal2);
				float fOut = cMath::Max(0.05f, cl.mfVal3);
				if(fLocalT < fIn) fAlpha = fLocalT / fIn;
				else if(fLocalT < fIn + fHold) fAlpha = 1.0f;
				else fAlpha = cMath::Clamp(1.0f - (fLocalT - fIn - fHold) / fOut, 0.0f, 1.0f);
			}
			if(fAlpha > 0.005f)
			{
				cColor colF = cl.mbFlag1 ? cColor(0.98f, 0.96f, 0.90f, fAlpha * 0.92f)
										 : cColor(cl.mColor.r, cl.mColor.g, cl.mColor.b, fAlpha * 0.95f);
				mpSet->DrawGfx(mpWhiteGfx, cVector3f(afMonX, afMonY, afZ + 0.06f), cVector2f(afMonW, afMonH), colF);
			}
		}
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
			if(!IsLaneAudible(cl.mlLane)) continue;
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

			case eEventClip_PlayerMotion:
				if(bActive)
				{
					if(cl.mbFlag1) fHeadY = cMath::Min(fHeadY, -0.55f);
					char pmbuf[48];
					snprintf(pmbuf, sizeof(pmbuf), "%s%.0f%% SPD", cl.mbFlag1 ? "CROUCH " : "", cl.mfVal1 * 100.0f);
					vActiveCues.push_back(pmbuf);
				}
				break;

			case eEventClip_PostFX:
				if(bActive)
				{
					float u = cMath::Clamp((t - cl.mfStartTime) / cMath::Max(0.1f, cl.mfDuration), 0.0f, 1.0f);
					float fEnv = (cl.mvEnvPoints.size() >= 2) ? cl.EvaluateEnvelope(u, true) : 1.0f;
					fSepia = cMath::Max(fSepia, cMath::Clamp(cl.mfVal1, 0.0f, 1.0f) * fEnv);
					if(cl.mfVal2 > 0.01f) vActiveCues.push_back("RADIAL BLUR");
					if(cl.mfVal3 > 0.05f) vActiveCues.push_back("IMAGE TRAIL");
				}
				break;

			case eEventClip_MapFog:
				if(bActive && cl.mbFlag1)
				{
					float u = cMath::Clamp((t - cl.mfStartTime) / cMath::Max(0.1f, cl.mfDuration), 0.0f, 1.0f);
					float fEnv = (cl.mvEnvPoints.size() >= 2) ? cl.EvaluateEnvelope(u, true) : 1.0f;
					colLightPulse = cl.mColor;
					colLightPulse.a = 0.28f * fEnv;
					vActiveCues.push_back("MAP FOG");
				}
				break;

			case eEventClip_LanternControl:
				if(bActive)
					vActiveCues.push_back(cl.mbFlag1 ? "LANTERN ON" : (cl.mbFlag2 ? "LANTERN LOCKED OFF" : "LANTERN OFF"));
				break;

			case eEventClip_AudioSlowMo:
				if(bActive)
				{
					char smbuf[48];
					snprintf(smbuf, sizeof(smbuf), "AUDIO %.0f%% SPD", cl.mfVal1 * 100.0f);
					vActiveCues.push_back(smbuf);
				}
				break;

			case eEventClip_ScreenFade:
				if(t >= cl.mfStartTime)
				{
					if(cl.mvEnvPoints.size() >= 2 && t <= tEnd)
					{
						float u = cMath::Clamp((t - cl.mfStartTime) / cMath::Max(0.1f, cl.mfDuration), 0.0f, 1.0f);
						fFadeBlack = cMath::Max(fFadeBlack, cl.EvaluateEnvelope(u, true));
					}
					else if(cl.mvEnvPoints.size() >= 2 && t > tEnd)
					{
						if(!cl.mbFlag1)
							fFadeBlack = cMath::Max(fFadeBlack, cl.mvEnvPoints.back().mfValue);
					}
					else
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
				}
				break;

			case eEventClip_FlashbackFX:
				if(bActive)
				{
					float u = cMath::Clamp((t - cl.mfStartTime) / cMath::Max(0.1f, cl.mfDuration), 0.0f, 1.0f);
					float fEnv = 1.0f;
					if(cl.mvEnvPoints.size() >= 2)
					{
						fEnv = cl.EvaluateEnvelope(u, true);
					}
					else
					{
						float fFadeEdge = cMath::Min(0.8f, cMath::Max(0.15f, cl.mfDuration * 0.2f));
						float fIn = cMath::Clamp((t - cl.mfStartTime) / fFadeEdge, 0.0f, 1.0f);
						float fOut = cMath::Clamp((tEnd - t) / fFadeEdge, 0.0f, 1.0f);
						fEnv = fIn * fOut;
					}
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

			case eEventClip_PropImpulse:
				if(bPulse) vActiveCues.push_back("FLING: " + cl.msTarget);
				break;

			case eEventClip_MoveObject:
				if(bPulse) vActiveCues.push_back("MOVE: " + cl.msTarget);
				break;

			case eEventClip_EnemyPatrol:
				if(bPulse) vActiveCues.push_back("PATROL: " + cl.msTarget);
				break;

			case eEventClip_PropFade:
				if(bActive) vActiveCues.push_back((cl.mbFlag1 ? "FADE IN: " : "FADE OUT: ") + cl.msTarget);
				break;

			case eEventClip_PropAnim:
				if(bActive) vActiveCues.push_back("ANIM: " + cl.msTarget + " (" + cl.msFile + ")");
				break;

			case eEventClip_PropRotate:
				if(bActive) vActiveCues.push_back("SPIN: " + cl.msTarget);
				break;

			case eEventClip_EnemyCue:
				if(bPulse) vActiveCues.push_back((cl.msTextEntry.empty() ? "ENEMY CUE: " : (cl.msTextEntry + ": ")) + cl.msTarget);
				break;

			case eEventClip_MapFinale:
				if(bPulse) vActiveCues.push_back(cl.msTextEntry.empty() ? "CHANGE MAP" : cl.msTextEntry);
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

		// Live 2D Screen Overlays (Black Bars, Masks, Blood/Claws, Screen Flash!)
		bool bOvlHideCross = false;
		DrawActiveOverlaysOnMonitor(fMonX, fMonY, fMonW, fMonH, fZ + 0.16f, bOvlHideCross);

		// Subtle in-game Amnesia center crosshair dot (hidden when player controls are frozen or Black Bars hide crosshair!)
		if(!bFrozen && !bOvlHideCross)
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

		// Authentic Amnesia-style bottom subtitle (smooth fade-in/out + soft drop shadow, warm off-white text)
		if(!sActiveSubtitle.empty())
		{
			float fSubAlpha = 1.0f;
			if(pSeq)
			{
				for(size_t i = 0; i < pSeq->mvClips.size(); ++i)
				{
					const cScriptEventClip& cl = pSeq->mvClips[i];
					if((cl.mType == eEventClip_Subtitle || cl.mType == eEventClip_VoiceLine) && cl.msTextBody == sActiveSubtitle)
					{
						float fSubDur = cMath::Max(0.35f, cl.mfDuration);
						float tEnd = cl.mfStartTime + fSubDur;
						if(mfPlayheadTime >= cl.mfStartTime && mfPlayheadTime <= tEnd)
						{
							float fFadeEdge = cMath::Min(0.30f, fSubDur * 0.25f);
							float fIn = cMath::Clamp((mfPlayheadTime - cl.mfStartTime) / cMath::Max(0.05f, fFadeEdge), 0.0f, 1.0f);
							float fOut = cMath::Clamp((tEnd - mfPlayheadTime) / cMath::Max(0.05f, fFadeEdge), 0.0f, 1.0f);
							fSubAlpha = cMath::Min(fIn, fOut);
							break;
						}
					}
				}
			}
			float fSubY = fMonY + fMonH - 26.0f;
			tWString sSubFit = FitTextToWidth(pFont, cString::To16Char(sActiveSubtitle), cVector2f(12.5f, 12.5f), fMonW - 44.0f);
			mpSet->DrawFont(sSubFit, pFont, cVector3f(fMonX + fMonW * 0.5f + 1.0f, fSubY + 1.0f, fZ + 0.36f), cVector2f(12.5f, 12.5f),
				cColor(0.0f, 0.0f, 0.0f, 0.88f * fSubAlpha), eFontAlign_Center);
			mpSet->DrawFont(sSubFit, pFont, cVector3f(fMonX + fMonW * 0.5f, fSubY, fZ + 0.38f), cVector2f(12.5f, 12.5f),
				cColor(0.96f, 0.93f, 0.82f, 0.98f * fSubAlpha), eFontAlign_Center);
		}
		else if(pSeq == NULL)
		{
			mpSet->DrawFont(_W("EVENT CREATOR - Click '+ New' or '+ Preset' to direct a live 3D Amnesia sequence"), pFont,
				cVector3f(fMonX + fMonW * 0.5f, fMonY + fMonH - 22.0f, fZ + 0.38f), cVector2f(11.0f, 11.0f), cColor(0.85f, 0.88f, 0.92f, 0.85f), eFontAlign_Center);
		}

		// Live Stereo Master Audio Peak Meter along Right Edge of Live 3D Preview (below LIVE 3D badge)!
		if(fMonH > 84.0f)
		{
			float fMW = 14.0f;
			float fMX = fMonX + fMonW - fMW - 6.0f;
			float fMY = fMonY + 25.0f;
			float fMH = fMonH - 31.0f;
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fMX, fMY, fZ + 0.33f), cVector2f(fMW, fMH), cColor(0.04f, 0.05f, 0.08f, 0.76f));
			DrawRectBorder(cVector3f(fMX, fMY, fZ + 0.34f), cVector2f(fMW, fMH), pal.mBorderStrong);

			const int lSegs = 16;
			float fSegStep = (fMH - 6.0f) / (float)lSegs;
			float fSegH = cMath::Max(2.0f, fSegStep - 2.0f);
			for(int ch = 0; ch < 2; ++ch)
			{
				float fLvl = (ch == 0) ? mfMeterLevelL : mfMeterLevelR;
				float fSX = fMX + 2.0f + (float)ch * 5.5f;
				for(int s = 0; s < lSegs; ++s)
				{
					float fNorm = (float)(s + 1) / (float)lSegs;
					float fSY = fMY + fMH - 3.0f - (float)(s + 1) * fSegStep;
					cColor colLed = (fNorm > 0.85f) ? cColor(0.98f, 0.24f, 0.24f, 1.0f)
								  : (fNorm > 0.62f) ? cColor(0.98f, 0.74f, 0.18f, 1.0f)
													: cColor(0.22f, 0.90f, 0.50f, 1.0f);
					bool bLit = (fLvl >= fNorm - 0.04f);
					if(!bLit) { colLed.r *= 0.22f; colLed.g *= 0.22f; colLed.b *= 0.22f; colLed.a = 0.55f; }
					mpSet->DrawGfx(mpWhiteGfx, cVector3f(fSX, fSY, fZ + 0.36f), cVector2f(4.5f, fSegH), colLed);
				}
			}
			if(mfMeterPeakHold > 0.03f)
			{
				float fPeakY = fMY + fMH - 3.0f - cMath::Clamp(mfMeterPeakHold, 0.0f, 1.0f) * (fMH - 6.0f);
				mpSet->DrawGfx(mpWhiteGfx, cVector3f(fMX + 2.0f, fPeakY, fZ + 0.38f), cVector2f(fMW - 4.0f, 2.0f), cColor(1.0f, 0.95f, 0.85f, 0.95f));
			}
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

	// Live 2D Screen Overlays on 2D stage preview too!
	{
		bool bOvlHideCross2D = false;
		DrawActiveOverlaysOnMonitor(fMonX, fMonY, fMonW, fMonH, fZ + 0.21f, bOvlHideCross2D);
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

	// Cinematic bottom Amnesia-style subtitle overlay (with smooth fade-in/out!)
	if(!sActiveSubtitle.empty())
	{
		float fSubAlpha = 1.0f;
		if(pSeq)
		{
			for(size_t i = 0; i < pSeq->mvClips.size(); ++i)
			{
				const cScriptEventClip& cl = pSeq->mvClips[i];
				if((cl.mType == eEventClip_Subtitle || cl.mType == eEventClip_VoiceLine) && cl.msTextBody == sActiveSubtitle)
				{
					float fSubDur = cMath::Max(0.35f, cl.mfDuration);
					float tEnd = cl.mfStartTime + fSubDur;
					if(mfPlayheadTime >= cl.mfStartTime && mfPlayheadTime <= tEnd)
					{
						float fFadeEdge = cMath::Min(0.30f, fSubDur * 0.25f);
						float fIn = cMath::Clamp((mfPlayheadTime - cl.mfStartTime) / cMath::Max(0.05f, fFadeEdge), 0.0f, 1.0f);
						float fOut = cMath::Clamp((tEnd - mfPlayheadTime) / cMath::Max(0.05f, fFadeEdge), 0.0f, 1.0f);
						fSubAlpha = cMath::Min(fIn, fOut);
						break;
					}
				}
			}
		}

		float fSubH = 28.0f;
		float fSubY = fMonY + fMonH - fSubH - 6.0f;
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fMonX + 12.0f, fSubY, fZ + 0.34f), cVector2f(fMonW - 42.0f, fSubH), cColor(0.0f, 0.0f, 0.0f, 0.78f * fSubAlpha));
		DrawRectBorder(cVector3f(fMonX + 12.0f, fSubY, fZ + 0.35f), cVector2f(fMonW - 42.0f, fSubH), cColor(0.95f, 0.88f, 0.65f, 0.32f * fSubAlpha));
		tWString sSubFit = FitTextToWidth(pFont, cString::To16Char(sActiveSubtitle), cVector2f(12.5f, 12.5f), fMonW - 58.0f);
		mpSet->DrawFont(sSubFit, pFont, cVector3f(fMonX + (fMonW - 18.0f) * 0.5f, fSubY + 6.5f, fZ + 0.38f), cVector2f(12.5f, 12.5f),
			cColor(0.98f, 0.94f, 0.82f, fSubAlpha), eFontAlign_Center);
	}
	else if(pSeq == NULL)
	{
		mpSet->DrawFont(_W("EVENT CREATOR PREVIEW - Click '+ New' or '+ Preset' to build an Amnesia sequence"), pFont,
			cVector3f(fMonX + fMonW * 0.5f, fMonY + fMonH - 22.0f, fZ + 0.38f), cVector2f(11.0f, 11.0f), pal.mTextMuted, eFontAlign_Center);
	}

	// Top-Right Top-Down Camera Path Radar Overlay (when sequence contains Camera Move / Cut waypoints!)
	if(pSeq && fMonW > 280.0f && fMonH > 110.0f)
	{
		std::vector<cVector3f> vPts;
		for(size_t i = 0; i < pSeq->mvClips.size(); ++i)
		{
			const cScriptEventClip& cl = pSeq->mvClips[i];
			if(cl.mType == eEventClip_CameraMove)
			{
				vPts.push_back(cl.mFromPos);
				vPts.push_back(cl.mToPos);
			}
			else if(cl.mType == eEventClip_CameraCut)
			{
				cVector3f vp;
				if(LookupMapObjectPosition(cl.msTarget, vp)) vPts.push_back(vp);
			}
		}
		if(vPts.size() >= 2)
		{
			float fRW = 104.0f, fRH = 68.0f;
			float fRX = fMonX + fMonW - fRW - 24.0f;
			float fRY = fMonY + 8.0f;
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fRX, fRY, fZ + 0.31f), cVector2f(fRW, fRH), cColor(0.04f, 0.06f, 0.10f, 0.80f));
			DrawRectBorder(cVector3f(fRX, fRY, fZ + 0.32f), cVector2f(fRW, fRH), cColor(0.24f, 0.78f, 0.96f, 0.65f));
			mpSet->DrawFont(_W("CAM PATH"), pFont, cVector3f(fRX + 5.0f, fRY + 3.0f, fZ + 0.35f), cVector2f(8.5f, 8.5f), cColor(0.45f, 0.88f, 1.0f, 0.90f), eFontAlign_Left);

			float minX = 1e9f, maxX = -1e9f, minZ = 1e9f, maxZ = -1e9f;
			for(size_t i = 0; i < vPts.size(); ++i)
			{
				if(vPts[i].x < minX) minX = vPts[i].x; if(vPts[i].x > maxX) maxX = vPts[i].x;
				if(vPts[i].z < minZ) minZ = vPts[i].z; if(vPts[i].z > maxZ) maxZ = vPts[i].z;
			}
			float spanX = cMath::Max(1.0f, maxX - minX);
			float spanZ = cMath::Max(1.0f, maxZ - minZ);
			auto MapXZ = [&](const cVector3f& p) -> cVector2f
			{
				float ux = (p.x - minX) / spanX;
				float uz = (p.z - minZ) / spanZ;
				return cVector2f(fRX + 10.0f + ux * (fRW - 20.0f), fRY + 16.0f + uz * (fRH - 24.0f));
			};
			for(size_t i = 0; i < pSeq->mvClips.size(); ++i)
			{
				const cScriptEventClip& cl = pSeq->mvClips[i];
				if(cl.mType != eEventClip_CameraMove) continue;
				cVector2f a = MapXZ(cl.mFromPos), b = MapXZ(cl.mToPos);
				DrawLineSegment(a, b, fZ + 0.34f, 1.6f, cColor(0.24f, 0.82f, 1.0f, 0.85f));
				mpSet->DrawGfx(mpWhiteGfx, cVector3f(a.x - 2.0f, a.y - 2.0f, fZ + 0.36f), cVector2f(4.0f, 4.0f), cColor(0.24f, 0.94f, 0.56f, 1.0f));
				mpSet->DrawGfx(mpWhiteGfx, cVector3f(b.x - 2.0f, b.y - 2.0f, fZ + 0.36f), cVector2f(4.0f, 4.0f), cColor(1.00f, 0.62f, 0.18f, 1.0f));
				if(mfPlayheadTime >= cl.mfStartTime && mfPlayheadTime <= cl.mfStartTime + cMath::Max(0.1f, cl.mfDuration))
				{
					float u = cMath::Clamp((mfPlayheadTime - cl.mfStartTime) / cMath::Max(0.1f, cl.mfDuration), 0.0f, 1.0f);
					float k = (cl.mvEnvPoints.size() >= 2) ? cl.EvaluateEnvelope(u, cl.mbFlag1) : (cl.mbFlag1 ? (u * u * (3.0f - 2.0f * u)) : u);
					cVector2f cur = a + (b - a) * k;
					mpSet->DrawGfx(mpWhiteGfx, cVector3f(cur.x - 3.0f, cur.y - 3.0f, fZ + 0.39f), cVector2f(6.0f, 6.0f), cColor(1.0f, 1.0f, 1.0f, 1.0f));
				}
			}
		}
	}

	// Live Stereo Master Audio Peak Meter along Right Edge of Preview Monitor!
	if(fMonH > 60.0f)
	{
		float fMW = 14.0f;
		float fMX = fMonX + fMonW - fMW - 4.0f;
		float fMY = fMonY + 6.0f;
		float fMH = fMonH - 12.0f;
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fMX, fMY, fZ + 0.33f), cVector2f(fMW, fMH), cColor(0.04f, 0.05f, 0.08f, 0.88f));
		DrawRectBorder(cVector3f(fMX, fMY, fZ + 0.34f), cVector2f(fMW, fMH), pal.mBorderStrong);

		const int lSegs = 16;
		float fSegStep = (fMH - 6.0f) / (float)lSegs;
		float fSegH = cMath::Max(2.0f, fSegStep - 2.0f);
		for(int ch = 0; ch < 2; ++ch)
		{
			float fLvl = (ch == 0) ? mfMeterLevelL : mfMeterLevelR;
			float fSX = fMX + 2.0f + (float)ch * 5.5f;
			for(int s = 0; s < lSegs; ++s)
			{
				float fNorm = (float)(s + 1) / (float)lSegs;
				float fSY = fMY + fMH - 3.0f - (float)(s + 1) * fSegStep;
				cColor colLed = (fNorm > 0.85f) ? cColor(0.98f, 0.24f, 0.24f, 1.0f)
							  : (fNorm > 0.62f) ? cColor(0.98f, 0.74f, 0.18f, 1.0f)
												: cColor(0.22f, 0.90f, 0.50f, 1.0f);
				bool bLit = (fLvl >= fNorm - 0.04f);
				if(!bLit) { colLed.r *= 0.22f; colLed.g *= 0.22f; colLed.b *= 0.22f; colLed.a = 0.6f; }
				mpSet->DrawGfx(mpWhiteGfx, cVector3f(fSX, fSY, fZ + 0.36f), cVector2f(4.5f, fSegH), colLed);
			}
		}
		if(mfMeterPeakHold > 0.03f)
		{
			float fPeakY = fMY + fMH - 3.0f - cMath::Clamp(mfMeterPeakHold, 0.0f, 1.0f) * (fMH - 6.0f);
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fMX + 2.0f, fPeakY, fZ + 0.38f), cVector2f(fMW - 4.0f, 2.0f), cColor(1.0f, 0.95f, 0.85f, 0.95f));
		}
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

	// 1. 50 Resizable, Renameable, Color-Customizable Playlist Tracks with Subtrack Grouping!
	// Precompute last visible child of each leader for clean tree connectors (├─ vs └─)
	int vlLastSubtrack[kEventTimelineLaneCount];
	for(int i = 0; i < kEventTimelineLaneCount; ++i) vlLastSubtrack[i] = -1;
	if(pSeq)
	{
		for(int i = 0; i < kEventTimelineLaneCount; ++i)
		{
			int lPar = pSeq->mvTracks[i].mlParentLane;
			if(lPar >= 0 && lPar < kEventTimelineLaneCount && lPar != i && !pSeq->IsLaneHiddenByCollapse(i))
				vlLastSubtrack[lPar] = i;
		}
	}

	for(int lane = 0; lane < kEventTimelineLaneCount; ++lane)
	{
		float fLaneH = GetLaneHeight(lane);
		float fLaneStride = GetLaneStride(lane);
		if(fLaneStride <= 0.0f) continue;

		float fLaneLocalY = LaneToCanvasY(lane);
		float fY = vPos.y + fLaneLocalY;
		if(fY + fLaneStride <= fRulerBottom || fY >= fCanvasBottom) continue;

		const cEventTrackInfo* pTr = pSeq ? &pSeq->mvTracks[lane] : NULL;
		bool bIsLeader = (pSeq != NULL && pSeq->IsLaneLeader(lane));
		int lParent = (pTr && pTr->mlParentLane >= 0 && pTr->mlParentLane < kEventTimelineLaneCount) ? pTr->mlParentLane : -1;
		bool bIsSubtrack = (lParent >= 0);
		bool bTrackSel = (msetSelectedLanes.count(lane) > 0);
		bool bLaneMutedDirect = (msetMutedLanes.count(lane) > 0);
		bool bLaneMuted = !IsLaneAudible(lane);
		bool bLaneSolo = (msetSoloLanes.count(lane) > 0);
		bool bLaneLocked = IsLaneLocked(lane);

		// Resolve track accent color: own custom color -> leader color (if subtrack) -> first clip track color
		bool bHasCustomCol = (pTr && pTr->mbHasColor);
		cColor colTrackAccent(0.32f, 0.36f, 0.44f, 0.7f);
		bool bHasAccent = false;
		if(bHasCustomCol)
		{
			colTrackAccent = pTr->mColor;
			bHasAccent = true;
		}
		else if(bIsSubtrack && pSeq && pSeq->mvTracks[lParent].mbHasColor)
		{
			colTrackAccent = pSeq->mvTracks[lParent].mColor;
			bHasAccent = true;
		}
		else if(vlLaneHasTrack[lane] >= 0)
		{
			colTrackAccent = cScriptEventProject::GetTrackColor((eEventTrack)vlLaneHasTrack[lane]);
			bHasAccent = true;
		}

		// Timeline lane background (subtle tint from track color / group leader color!)
		cColor colRow = (lane % 2 == 0) ? pal.mCodeBG : BlendCol(pal.mCodeBG, pal.mPanelSurface, 0.36f);
		if(bHasAccent && (bHasCustomCol || bIsSubtrack || bIsLeader))
			colRow = BlendCol(colRow, colTrackAccent, bIsLeader ? 0.11f : 0.06f);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fHeaderRight, fY, fZ), cVector2f(vSz.x - kLaneHeaderW, fLaneStride), colRow);

		// Bottom divider line (glows when hovering/dragging to resize track height!)
		bool bResizeHover = (mlHoverResizeLane == lane || (mDragMode == eDragMode_ResizeLane && mlDragResizeLane == lane));
		cColor colDiv = bResizeHover ? pal.mAccent : pal.mBorderSubtle;
		float fDivH = bResizeHover ? 2.0f : 1.0f;
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(vPos.x, fY + fLaneStride - fDivH, fZ + (bResizeHover ? 0.55f : 0.04f)),
			cVector2f(vSz.x, fDivH), colDiv);

		if(lane == lHighlightLane)
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fHeaderRight, fY, fZ + 0.03f), cVector2f(vSz.x - kLaneHeaderW, fLaneH), colHighlight);

		// Left Track Header background (tinted when selected or grouped!)
		cColor colHdrBg = pal.mPanelSurface;
		if(bHasAccent && (bHasCustomCol || bIsLeader || bIsSubtrack))
			colHdrBg = BlendCol(colHdrBg, colTrackAccent, bIsLeader ? 0.20f : 0.10f);
		if(bTrackSel)
			colHdrBg = BlendCol(colHdrBg, pal.mAccent, 0.24f);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(vPos.x, fY, fZ + 0.15f), cVector2f(kLaneHeaderW - 1.0f, fLaneStride - 1.0f), colHdrBg);

		if(bTrackSel)
			DrawRectBorder(cVector3f(vPos.x + 0.5f, fY + 0.5f, fZ + 0.27f), cVector2f(kLaneHeaderW - 2.0f, fLaneStride - 2.0f), pal.mAccent);

		// Left clickable Color Strip (7px wide; click to open Color Picker, right-click to clear!)
		cColor colStrip = bHasAccent ? colTrackAccent : cColor(pal.mBorderStrong.r, pal.mBorderStrong.g, pal.mBorderStrong.b, 0.55f);
		if(bLaneMuted) colStrip = cColor(0.45f, 0.46f, 0.50f, 0.70f);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(vPos.x, fY, fZ + 0.20f), cVector2f(7.0f, fLaneStride - 1.0f), colStrip);

		// Sub-track tree connector bracket (visually ties sub-tracks directly to their Group Leader!)
		float fTextStartX = vPos.x + 11.0f;
		if(bIsSubtrack)
		{
			cColor colTree = bHasAccent ? colTrackAccent : pal.mAccent;
			colTree.a = 0.85f;
			float fLineX = vPos.x + 13.0f;
			float fMidY = fY + fLaneH * 0.5f;
			bool bIsLastChild = (vlLastSubtrack[lParent] == lane);
			// Vertical spine from top of row to middle (or full row if more siblings below)
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fLineX, fY, fZ + 0.22f),
				cVector2f(2.0f, bIsLastChild ? (fLaneH * 0.5f + 1.0f) : fLaneStride), colTree);
			// Horizontal branch into sub-track label
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fLineX, fMidY, fZ + 0.22f), cVector2f(8.0f, 2.0f), colTree);
			fTextStartX = vPos.x + 24.0f;
		}
		else if(bIsLeader)
		{
			// Clickable Collapse Chevron [v] / [>] on Group Leader!
			float fChX = vPos.x + 10.0f;
			float fChY = fY + (fLaneH - 14.0f) * 0.5f;
			cColor colChBg = cColor(pal.mInputWell.r, pal.mInputWell.g, pal.mInputWell.b, 0.82f);
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fChX, fChY, fZ + 0.22f), cVector2f(14.0f, 14.0f), colChBg);
			DrawRectBorder(cVector3f(fChX, fChY, fZ + 0.23f), cVector2f(14.0f, 14.0f), colStrip);
			mpSet->DrawFont((pTr && pTr->mbCollapsed) ? _W(">") : _W("v"), pFont,
				cVector3f(fChX + 7.0f, fChY + 1.5f, fZ + 0.25f), cVector2f(9.5f, 9.5f), pal.mTextPrimary, eFontAlign_Center);
			fTextStartX = vPos.x + 27.0f;
		}

		// Track Label (custom name or "Track N", plus subtrack count badge on Group Leaders!)
		tString sTrackDisp;
		if(pTr && !pTr->msName.empty())
			sTrackDisp = pTr->msName;
		else
		{
			char lbuf[24];
			snprintf(lbuf, sizeof(lbuf), "Track %d", lane + 1);
			sTrackDisp = lbuf;
		}
		if(bIsLeader && pSeq)
		{
			int lSubs = pSeq->GetLaneSubtrackCount(lane);
			sTrackDisp += " [" + cString::ToString(lSubs) + "]";
		}

		float fMaxLblW = (fHeaderRight - 56.0f) - fTextStartX;
		if(mlRenamingLane != lane && fMaxLblW > 10.0f)
		{
			tWString sLblFit = FitTextToWidth(pFont, cString::To16Char(sTrackDisp), cVector2f(10.5f, 10.5f), fMaxLblW);
			cColor colName = ((vlLaneHasTrack[lane] >= 0 || bIsLeader || (pTr && !pTr->msName.empty())) && !bLaneMuted)
				? pal.mTextPrimary : pal.mTextMuted;
			mpSet->DrawFont(sLblFit, pFont,
				cVector3f(fTextStartX, fY + (fLaneH - 11.0f) * 0.5f, fZ + 0.25f), cVector2f(10.5f, 10.5f),
				colName, eFontAlign_Left);
		}

		// Mini [L] Lock, [S] Solo, and [M] Mute toggle badges on Track Header!
		if(vlLaneHasTrack[lane] >= 0 || bLaneMutedDirect || bLaneSolo || bLaneLocked || bIsLeader || bTrackSel)
		{
			float fBY = fY + (fLaneH - 15.0f) * 0.5f;
			// [L] Lock badge
			float fLX = fHeaderRight - 53.0f;
			cColor colLBg = bLaneLocked ? cColor(0.24f, 0.72f, 0.94f, 0.90f)
										: cColor(pal.mInputWell.r, pal.mInputWell.g, pal.mInputWell.b, 0.78f);
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fLX, fBY, fZ + 0.22f), cVector2f(15.0f, 15.0f), colLBg);
			DrawRectBorder(cVector3f(fLX, fBY, fZ + 0.24f), cVector2f(15.0f, 15.0f), bLaneLocked ? cColor(0.65f, 0.94f, 1.0f, 1.0f) : pal.mBorderStrong);
			mpSet->DrawFont(_W("L"), pFont, cVector3f(fLX + 7.5f, fBY + 2.0f, fZ + 0.26f),
				cVector2f(9.5f, 9.5f), bLaneLocked ? cColor(0.05f, 0.08f, 0.12f, 1.0f) : pal.mTextMuted, eFontAlign_Center);

			// [S] Solo badge
			float fSX = fHeaderRight - 36.0f;
			cColor colSBg = bLaneSolo ? cColor(0.95f, 0.74f, 0.18f, 0.95f)
									  : cColor(pal.mInputWell.r, pal.mInputWell.g, pal.mInputWell.b, 0.78f);
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fSX, fBY, fZ + 0.22f), cVector2f(15.0f, 15.0f), colSBg);
			DrawRectBorder(cVector3f(fSX, fBY, fZ + 0.24f), cVector2f(15.0f, 15.0f), bLaneSolo ? cColor(1.0f, 0.90f, 0.45f, 1.0f) : pal.mBorderStrong);
			mpSet->DrawFont(_W("S"), pFont, cVector3f(fSX + 7.5f, fBY + 2.0f, fZ + 0.26f),
				cVector2f(9.5f, 9.5f), bLaneSolo ? cColor(0.08f, 0.06f, 0.02f, 1.0f) : pal.mTextMuted, eFontAlign_Center);

			// [M] Mute badge
			float fMX = fHeaderRight - 19.0f;
			cColor colMBg = bLaneMutedDirect ? cColor(0.86f, 0.24f, 0.24f, 0.94f)
											 : (bLaneMuted ? cColor(0.55f, 0.22f, 0.22f, 0.45f)
														   : cColor(pal.mInputWell.r, pal.mInputWell.g, pal.mInputWell.b, 0.78f));
			cColor colMBrd = bLaneMutedDirect ? cColor(1.0f, 0.50f, 0.50f, 1.0f) : pal.mBorderStrong;
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fMX, fBY, fZ + 0.22f), cVector2f(15.0f, 15.0f), colMBg);
			DrawRectBorder(cVector3f(fMX, fBY, fZ + 0.24f), cVector2f(15.0f, 15.0f), colMBrd);
			mpSet->DrawFont(_W("M"), pFont, cVector3f(fMX + 7.5f, fBY + 2.0f, fZ + 0.26f),
				cVector2f(9.5f, 9.5f), bLaneMutedDirect ? cColor(1.0f, 1.0f, 1.0f, 1.0f) : pal.mTextMuted, eFontAlign_Center);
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
			bool bMuted = !IsLaneAudible(pClip->mlLane);
			cColor colTrack = cScriptEventProject::GetTrackColor(pClip->mTrack);
			if(bMuted) colTrack = BlendCol(colTrack, cColor(0.42f, 0.44f, 0.48f, 1.0f), 0.72f);
			cColor colFill = pal.mbLightMode
				? BlendCol(cColor(0.95f, 0.96f, 0.98f, 1.0f), colTrack, bSel ? 0.34f : 0.20f)
				: BlendCol(cColor(0.10f, 0.12f, 0.16f, 1.0f), colTrack, bSel ? 0.38f : 0.22f);
			if(bMuted) colFill.a = 0.65f;

			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fDrawX, fDrawY, fZ + 0.30f), cVector2f(fDrawW, r.mfH), colFill);
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fDrawX, fDrawY, fZ + 0.34f), cVector2f(4.0f, r.mfH), colTrack);

			bool bShowCurveHere = (mbShowAutomation && pClip->HasAutomationCurve());
			if(pClip->IsAudioClip() || bShowCurveHere)
			{
				// Subtle header strip on clips showing waveforms or automation curves
				float fWaveTopLocal, fWaveH;
				GetAudioWaveArea(r, fWaveTopLocal, fWaveH);
				float fWaveTop = vPos.y + fWaveTopLocal;
				float fHdrH = fWaveTop - fDrawY;
				if(fHdrH >= 12.0f)
				{
					cColor colHdr = BlendCol(colFill, colTrack, 0.28f);
					mpSet->DrawGfx(mpWhiteGfx, cVector3f(fDrawX + 4.0f, fDrawY, fZ + 0.32f), cVector2f(cMath::Max(0.0f, fDrawW - 4.0f), fHdrH), colHdr);
				}

				// Center 50% horizontal guide hairline
				float fMidY = fWaveTop + fWaveH * 0.5f;
				mpSet->DrawGfx(mpWhiteGfx, cVector3f(fDrawX + 4.0f, fMidY, fZ + 0.32f), cVector2f(cMath::Max(0.0f, fDrawW - 8.0f), 1.0f),
					cColor(colTrack.r, colTrack.g, colTrack.b, 0.24f));

				// Subtle 25% & 75% guides on tall clips when Automation is visible
				if(bShowCurveHere && fWaveH >= 38.0f)
				{
					cColor colQ(colTrack.r, colTrack.g, colTrack.b, 0.13f);
					mpSet->DrawGfx(mpWhiteGfx, cVector3f(fDrawX + 4.0f, fWaveTop + fWaveH * 0.25f, fZ + 0.32f), cVector2f(cMath::Max(0.0f, fDrawW - 8.0f), 1.0f), colQ);
					mpSet->DrawGfx(mpWhiteGfx, cVector3f(fDrawX + 4.0f, fWaveTop + fWaveH * 0.75f, fZ + 0.32f), cVector2f(cMath::Max(0.0f, fDrawW - 8.0f), 1.0f), colQ);
				}

				// Real audio waveform bars (Audio clips only!)
				if(pClip->IsAudioClip())
				{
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
							fRawAmp = 0.18f + 0.14f * fabsf(sinf(u * 26.0f + pClip->mlId * 1.7f));
						}

						float fMaxHalfH = (fWaveH - 4.0f) * 0.48f;
						if(fRawAmp > 0.01f)
						{
							float fGhostH = cMath::Max(2.0f, fRawAmp * fMaxHalfH * 2.0f);
							mpSet->DrawGfx(mpWhiteGfx, cVector3f(bx, fMidY - fGhostH * 0.5f, fZ + 0.33f),
								cVector2f(2.0f, fGhostH), cColor(colTrack.r, colTrack.g, colTrack.b, 0.16f));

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
				}

				// FL Studio-style Automation Curve & Draggable Control Dots (Audio + Camera/Dolly + FX!)
				if(bShowCurveHere && pClip->mvEnvPoints.size() >= 2)
				{
					bool bSmoothSegs = pClip->UsesSmoothEnvelope();
					cColor colCurve = pClip->IsAudioClip()
						? (bSel ? cColor(0.98f, 0.98f, 1.0f, 0.95f) : cColor(1.0f, 0.92f, 0.62f, 0.85f))
						: (bSel ? cColor(0.65f, 0.98f, 1.0f, 0.98f) : cColor(0.32f, 0.88f, 1.0f, 0.88f));

					// Draw curve segments (subdivide smooth camera S-curves so easing arcs look silky!)
					const int lSubDiv = bSmoothSegs ? 6 : 1;
					for(size_t p = 0; p + 1 < pClip->mvEnvPoints.size(); ++p)
					{
						const cAudioEnvPoint& p0 = pClip->mvEnvPoints[p];
						const cAudioEnvPoint& p1 = pClip->mvEnvPoints[p + 1];
						for(int s = 0; s < lSubDiv; ++s)
						{
							float fA = (float)s / (float)lSubDiv;
							float fB = (float)(s + 1) / (float)lSubDiv;
							float kA = bSmoothSegs ? (fA * fA * (3.0f - 2.0f * fA)) : fA;
							float kB = bSmoothSegs ? (fB * fB * (3.0f - 2.0f * fB)) : fB;
							cAudioEnvPoint ptA(p0.mfNormTime + (p1.mfNormTime - p0.mfNormTime) * fA, p0.mfValue + (p1.mfValue - p0.mfValue) * kA);
							cAudioEnvPoint ptB(p0.mfNormTime + (p1.mfNormTime - p0.mfNormTime) * fB, p0.mfValue + (p1.mfValue - p0.mfValue) * kB);

							cVector2f vA = EnvPointToCanvas(r, ptA);
							cVector2f vB = EnvPointToCanvas(r, ptB);
							vA.x += vPos.x; vA.y += vPos.y;
							vB.x += vPos.x; vB.y += vPos.y;
							if(vB.x < fHeaderRight || vA.x > fCanvasRight) continue;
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
					}

					// Draw crisp circular ring-with-dot draggable automation handles!
					EnsureEnvHandleGfx();
					const char* pParamName = pClip->GetAutomationParamLabel();
					for(size_t p = 0; p < pClip->mvEnvPoints.size(); ++p)
					{
						cVector2f vPt = EnvPointToCanvas(r, pClip->mvEnvPoints[p]);
						vPt.x += vPos.x; vPt.y += vPos.y;
						if(vPt.x < fHeaderRight + 1.0f || vPt.x > fCanvasRight - 1.0f) continue;

						bool bDraggingThis = (mDragMode == eDragMode_MoveEnvPoint && mbDragEnvUnlocked && mlDragClipId == pClip->mlId && mlDragEnvPtIdx == (int)p);
						bool bSelPtThis = (mlSelectedEnvClipId == pClip->mlId && mlSelectedEnvPtIdx == (int)p);
						bool bHoverThis = (mlHoverEnvClipId == pClip->mlId && mlHoverEnvPtIdx == (int)p);
						float fRingSz = (bDraggingThis || bSelPtThis || bHoverThis) ? 14.5f : (bSel ? 12.0f : 10.5f);
						float fHalf = fRingSz * 0.5f;

						cColor colBack(0.05f, 0.07f, 0.11f, 0.92f);
						cColor colRing = (bDraggingThis || bSelPtThis) ? cColor(0.28f, 0.94f, 1.0f, 1.0f)
									   : (bHoverThis ? cColor(1.0f, 0.98f, 0.72f, 1.0f)
													 : (bSel ? cColor(0.96f, 0.98f, 1.0f, 0.98f) : cColor(1.0f, 0.84f, 0.38f, 0.94f)));

						if(mpEnvCircleGfx && mpEnvRingGfx)
						{
							// Soft glowing outer halo when selected or actively dragged
							if(bSelPtThis || bDraggingThis)
							{
								float fHalo = fRingSz + 6.5f;
								mpSet->DrawGfx(mpEnvRingGfx, cVector3f(vPt.x - fHalo * 0.5f, vPt.y - fHalo * 0.5f, fZ + 0.41f),
									cVector2f(fHalo, fHalo), cColor(0.28f, 0.94f, 1.0f, 0.55f));
							}

							// Dark circular backing disk for crisp contrast on any clip color/waveform
							float fBgSz = fRingSz + 2.0f;
							mpSet->DrawGfx(mpEnvCircleGfx, cVector3f(vPt.x - fBgSz * 0.5f, vPt.y - fBgSz * 0.5f, fZ + 0.42f),
								cVector2f(fBgSz, fBgSz), colBack);

							// Crisp outer ring
							mpSet->DrawGfx(mpEnvRingGfx, cVector3f(vPt.x - fHalf, vPt.y - fHalf, fZ + 0.44f),
								cVector2f(fRingSz, fRingSz), colRing);

							// Crisp center dot inside the ring
							float fDotSz = fRingSz * 0.36f;
							mpSet->DrawGfx(mpEnvCircleGfx, cVector3f(vPt.x - fDotSz * 0.5f, vPt.y - fDotSz * 0.5f, fZ + 0.45f),
								cVector2f(fDotSz, fDotSz), colRing);
						}
						else
						{
							mpSet->DrawGfx(mpWhiteGfx, cVector3f(vPt.x - fHalf, vPt.y - fHalf, fZ + 0.44f),
								cVector2f(fRingSz, fRingSz), colRing);
						}

						// Live floating FL Studio value readout while dragging OR when selected!
						if(bDraggingThis || bSelPtThis)
						{
							int lPct = (int)(pClip->mvEnvPoints[p].mfValue * 100.0f + 0.5f);
							float fSec = pClip->mvEnvPoints[p].mfNormTime * pClip->mfDuration;
							char tipBuf[96];
							if(bSelPtThis && mfEnvToastTimer > 0.01f && !msEnvToastText.empty())
								snprintf(tipBuf, sizeof(tipBuf), "%s  (%s %d%%)", msEnvToastText.c_str(), pParamName, lPct);
							else if(bDraggingThis)
								snprintf(tipBuf, sizeof(tipBuf), "%s %d%%  @ +%.2fs%s", pParamName, lPct, fSec, mbEnvSnapEnabled ? " [SNAP]" : "");
							else if(mbHasCopiedEnvValue)
								snprintf(tipBuf, sizeof(tipBuf), "%s %d%%  [Ctrl+C | Ctrl+V: %d%%]", pParamName, lPct, (int)(mfCopiedEnvValue * 100.0f + 0.5f));
							else
								snprintf(tipBuf, sizeof(tipBuf), "%s %d%%  [Ctrl+C Copy]", pParamName, lPct);

							tWString sTip = cString::To16Char(tipBuf);
							float fTipW = pFont->GetLength(cVector2f(10.0f, 10.0f), sTip.c_str()) + 12.0f;
							float fTipX = cMath::Clamp(vPt.x - fTipW * 0.5f, fHeaderRight + 4.0f, fCanvasRight - fTipW - 4.0f);
							float fTipY = cMath::Max(vPos.y + kRulerH + 2.0f, vPt.y - 24.0f);
							mpSet->DrawGfx(mpWhiteGfx, cVector3f(fTipX, fTipY, fZ + 0.62f), cVector2f(fTipW, 17.0f), cColor(0.06f, 0.08f, 0.12f, 0.94f));
							DrawRectBorder(cVector3f(fTipX, fTipY, fZ + 0.63f), cVector2f(fTipW, 17.0f),
								(mfEnvToastTimer > 0.01f) ? cColor(0.30f, 0.96f, 0.60f, 0.98f) : cColor(0.28f, 0.92f, 1.0f, 0.95f));
							mpSet->DrawFont(sTip, pFont, cVector3f(fTipX + 6.0f, fTipY + 3.0f, fZ + 0.65f),
								cVector2f(10.0f, 10.0f), cColor(0.96f, 0.98f, 1.0f, 1.0f), eFontAlign_Left);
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
			if(pClip->mlLinkGroupId > 0)
				sTitle = "[L" + cString::ToString(pClip->mlLinkGroupId) + "] " + sTitle;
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
				if(!pClip->msTextBody.empty()) sTitle += " - \"" + pClip->msTextBody + "\"";
				else if(!pClip->msFile.empty() && pClip->mType != eEventClip_CustomHps) sTitle += " (" + pClip->msFile + ")";
				else if(!pClip->msTarget.empty()) sTitle += " -> " + pClip->msTarget;
			}

			bool bTopHeaderTitle = ((pClip->IsAudioClip() || bShowCurveHere) && r.mfH >= 34.0f);
			cVector2f vTxtSz = bTopHeaderTitle ? cVector2f(10.0f, 10.0f) : cVector2f(11.0f, 11.0f);
			float fTxtY = bTopHeaderTitle ? (fDrawY + 2.0f) : (fDrawY + (r.mfH - vTxtSz.y) * 0.5f);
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
		float fGH = cMath::Max(16.0f, GetLaneHeight(lLane) - 4.0f);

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

	// Track Group / Ungroup compact buttons right inside the top-left header corner!
	{
		bool bCanGrp = (msetSelectedLanes.size() >= 2);
		bool bCanUngrp = false;
		if(pSeq)
		{
			for(std::set<int>::const_iterator it = msetSelectedLanes.begin(); it != msetSelectedLanes.end(); ++it)
			{
				if(*it >= 0 && *it < kEventTimelineLaneCount && (pSeq->mvTracks[*it].mlParentLane >= 0 || pSeq->IsLaneLeader(*it)))
				{
					bCanUngrp = true;
					break;
				}
			}
		}

		cColor colGrpBg = bCanGrp ? BlendCol(pal.mPanelSurface, pal.mAccent, 0.34f) : pal.mInputWell;
		cColor colGrpBrd = bCanGrp ? pal.mAccent : pal.mBorderSubtle;
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(vPos.x + 5.0f, vPos.y + 4.0f, fZ + 0.59f), cVector2f(58.0f, 18.0f), colGrpBg);
		DrawRectBorder(cVector3f(vPos.x + 5.0f, vPos.y + 4.0f, fZ + 0.60f), cVector2f(58.0f, 18.0f), colGrpBrd);
		mpSet->DrawFont(_W("Group"), pFont, cVector3f(vPos.x + 34.0f, vPos.y + 7.0f, fZ + 0.61f),
			cVector2f(9.5f, 9.5f), bCanGrp ? pal.mTextPrimary : pal.mTextMuted, eFontAlign_Center);

		cColor colUngBg = bCanUngrp ? BlendCol(pal.mPanelSurface, cColor(0.95f, 0.52f, 0.24f, 1.0f), 0.30f) : pal.mInputWell;
		cColor colUngBrd = bCanUngrp ? cColor(0.95f, 0.58f, 0.26f, 0.95f) : pal.mBorderSubtle;
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(vPos.x + 67.0f, vPos.y + 4.0f, fZ + 0.59f), cVector2f(58.0f, 18.0f), colUngBg);
		DrawRectBorder(cVector3f(vPos.x + 67.0f, vPos.y + 4.0f, fZ + 0.60f), cVector2f(58.0f, 18.0f), colUngBrd);
		mpSet->DrawFont(_W("Ungrp"), pFont, cVector3f(vPos.x + 96.0f, vPos.y + 7.0f, fZ + 0.61f),
			cVector2f(9.5f, 9.5f), bCanUngrp ? pal.mTextPrimary : pal.mTextMuted, eFontAlign_Center);
	}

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

	// 5b. Loop Region In/Out Brackets & Shaded Highlight on Ruler + Lanes!
	if(pSeq && pSeq->mbLoopRegionEnabled && pSeq->mfLoopOutTime > pSeq->mfLoopInTime + 0.05f)
	{
		float fInX = vPos.x + TimeToCanvasX(pSeq->mfLoopInTime);
		float fOutX = vPos.x + TimeToCanvasX(pSeq->mfLoopOutTime);
		float fClIn = cMath::Clamp(fInX, fHeaderRight, fCanvasRight);
		float fClOut = cMath::Clamp(fOutX, fHeaderRight, fCanvasRight);
		if(fClOut > fClIn + 1.0f)
		{
			// Top 8px bright loop bar on ruler + subtle tinted region down timeline
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fClIn, vPos.y + 1.0f, fZ + 0.61f), cVector2f(fClOut - fClIn, 6.0f), cColor(0.22f, 0.88f, 0.62f, 0.72f));
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fClIn, fRulerBottom, fZ + 0.02f), cVector2f(fClOut - fClIn, vSz.y - kRulerH), cColor(0.22f, 0.88f, 0.62f, 0.06f));
		}
		if(fInX >= fHeaderRight && fInX <= fCanvasRight)
		{
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fInX - 3.0f, vPos.y + 1.0f, fZ + 0.62f), cVector2f(7.0f, 10.0f), cColor(0.22f, 0.94f, 0.54f, 0.96f));
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fInX, fRulerBottom, fZ + 0.07f), cVector2f(1.0f, vSz.y - kRulerH), cColor(0.22f, 0.94f, 0.54f, 0.40f));
		}
		if(fOutX >= fHeaderRight && fOutX <= fCanvasRight)
		{
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fOutX - 3.0f, vPos.y + 1.0f, fZ + 0.62f), cVector2f(7.0f, 10.0f), cColor(1.00f, 0.60f, 0.16f, 0.96f));
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fOutX, fRulerBottom, fZ + 0.07f), cVector2f(1.0f, vSz.y - kRulerH), cColor(1.00f, 0.60f, 0.16f, 0.40f));
		}
	}

	// 5c. Named Cue Markers on Ruler + Vertical Cue Lines!
	if(pSeq)
	{
		for(size_t m = 0; m < pSeq->mvMarkers.size(); ++m)
		{
			const cEventCueMarker& mk = pSeq->mvMarkers[m];
			float fMX = vPos.x + TimeToCanvasX(mk.mfTime);
			if(fMX < fHeaderRight - 2.0f || fMX > fCanvasRight) continue;

			// Vertical marker guide line
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fMX, fRulerBottom, fZ + 0.08f), cVector2f(1.0f, vSz.y - kRulerH),
				cColor(mk.mColor.r, mk.mColor.g, mk.mColor.b, 0.32f));

			// Colored flag pill on ruler
			tWString sMLbl = FitTextToWidth(pFont, cString::To16Char(mk.msLabel), cVector2f(9.5f, 9.5f), 58.0f);
			float fMW = cMath::Max(24.0f, pFont->GetLength(cVector2f(9.5f, 9.5f), sMLbl.c_str()) + 10.0f);
			if(fMX + fMW > fCanvasRight) fMW = cMath::Max(8.0f, fCanvasRight - fMX);
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fMX, vPos.y + 11.0f, fZ + 0.63f), cVector2f(fMW, 14.0f),
				cColor(mk.mColor.r * 0.25f, mk.mColor.g * 0.25f, mk.mColor.b * 0.25f, 0.92f));
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fMX, vPos.y + 11.0f, fZ + 0.64f), cVector2f(3.0f, 14.0f), mk.mColor);
			DrawRectBorder(cVector3f(fMX, vPos.y + 11.0f, fZ + 0.64f), cVector2f(fMW, 14.0f), mk.mColor);
			if(mlRenamingMarkerId != mk.mlId && fMW > 14.0f)
				mpSet->DrawFont(sMLbl, pFont, cVector3f(fMX + 5.0f, vPos.y + 13.0f, fZ + 0.65f), cVector2f(9.5f, 9.5f), cColor(0.98f, 0.98f, 1.0f, 1.0f), eFontAlign_Left);
		}
	}

	// Floating status toast (top-right of timeline ruler!)
	if(mfEnvToastTimer > 0.01f && !msEnvToastText.empty())
	{
		tWString sTW = cString::To16Char(msEnvToastText);
		float fTW = pFont->GetLength(cVector2f(10.5f, 10.5f), sTW.c_str()) + 16.0f;
		float fTX = fCanvasRight - fTW - 8.0f;
		float fTY = fRulerBottom + 6.0f;
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fTX, fTY, fZ + 0.72f), cVector2f(fTW, 20.0f), cColor(0.06f, 0.08f, 0.12f, 0.94f));
		DrawRectBorder(cVector3f(fTX, fTY, fZ + 0.73f), cVector2f(fTW, 20.0f), pal.mAccent);
		mpSet->DrawFont(sTW, pFont, cVector3f(fTX + 8.0f, fTY + 4.0f, fZ + 0.74f), cVector2f(10.5f, 10.5f), cColor(0.96f, 0.99f, 1.0f, 1.0f), eFontAlign_Left);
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
	if(pSeq->mbLoopRegionEnabled && pSeq->mfLoopOutTime > pSeq->mfLoopInTime + 0.05f)
	{
		if(mfPlayheadTime < pSeq->mfLoopInTime - 0.01f || mfPlayheadTime >= pSeq->mfLoopOutTime - 0.05f)
			mfPlayheadTime = pSeq->mfLoopInTime;
	}
	else if(mfPlayheadTime >= pSeq->mfLength - 0.05f)
	{
		mfPlayheadTime = 0.0f;
	}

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
			   IsLaneAudible(cl.mlLane) &&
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

	float fPeakVol = 0.55f, fIn = 0.0f, fOut = 0.0f;
	aClip.GetEnvelopeSummary(fPeakVol, fIn, fOut);
	float fMasterVol = mbPreviewMuted ? 0.0f : cMath::Clamp(mfPreviewMasterVol, 0.0f, 1.0f);
	if(fMasterVol <= 0.001f) return;
	// Soft headroom scaling for raw 2D GUI sounds so previewing doesn't blast ears at 0 dBFS
	float fTypeHeadroom = (aClip.mType == eEventClip_PlayGuiSound) ? 0.72f : 0.88f;
	float fBaseVol = abApplyEnvelope ? fTypeHeadroom : cMath::Clamp(fPeakVol * fTypeHeadroom * fMasterVol, 0.0f, 1.0f);
	if(!abApplyEnvelope && fBaseVol <= 0.001f) return;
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
			{
				float fSntVol = cMath::Clamp(pData->GetVolume(), 0.0f, 1.0f);
				float fPlayVol = cMath::Clamp(fSntVol * fBaseVol, 0.0f, 1.0f);
				// Prefer clean streaming Vorbis path (same path as Play Music), falling back to sample for .wav
				pEntry = pSH->PlayGuiStream(sMainSnd, false, fPlayVol);
				if(pEntry == NULL)
					pEntry = pSH->PlayGui(sMainSnd, false, fPlayVol);
			}
			pRes->GetSoundEntityManager()->Destroy(pData);
		}
		if(pEntry == NULL && sExt.empty())
		{
			pEntry = pSH->PlayGuiStream(aClip.msFile, false, fBaseVol);
			if(pEntry == NULL)
				pEntry = pSH->PlayGui(aClip.msFile, false, fBaseVol);
		}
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
			pEntry->SetVolumeMul(cMath::Clamp(aClip.EvaluateEnvelope(fInitNorm) * fMasterVol, 0.0f, 1.0f));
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

class cEventCamPath3DCallback : public iRendererCallback
{
public:
	cEventCamPath3DCallback(cScriptEventWorkspace* apWS) : mpWS(apWS) {}

	void OnPostSolidDraw(cRendererCallbackFunctions* apFunctions)
	{
		if(mpWS == NULL || apFunctions == NULL || mpWS->mbPlaying) return;
		const cScriptEventSequence* pSeq = mpWS->GetActiveSequence();
		if(pSeq == NULL) return;

		iLowLevelGraphics* pGfx = apFunctions->GetLowLevelGfx();
		if(pGfx == NULL) return;

		// Gather all CameraMove clips in chronological order
		std::vector<const cScriptEventClip*> vCams;
		for(size_t i = 0; i < pSeq->mvClips.size(); ++i)
		{
			if(pSeq->mvClips[i].mType == eEventClip_CameraMove)
				vCams.push_back(&pSeq->mvClips[i]);
		}
		if(vCams.empty()) return;

		std::sort(vCams.begin(), vCams.end(), [](const cScriptEventClip* a, const cScriptEventClip* b)
		{
			if(a->mfStartTime != b->mfStartTime) return a->mfStartTime < b->mfStartTime;
			return a->mlId < b->mlId;
		});

		apFunctions->SetDepthTest(true);
		apFunctions->SetDepthWrite(false);
		apFunctions->SetBlendMode(eMaterialBlendMode_None);
		apFunctions->SetProgram(NULL);
		apFunctions->SetTextureRange(NULL, 0);
		apFunctions->SetMatrix(NULL);

		const cVector3f vEye(0.0f, 1.55f, 0.0f);
		cVector3f vLastEnd(0.0f, 0.0f, 0.0f);
		bool bHasLast = false;

		for(size_t i = 0; i < vCams.size(); ++i)
		{
			const cScriptEventClip& cl = *vCams[i];
			cVector3f vFrom = bHasLast ? vLastEnd : cl.mFromPos;
			if(!cl.msFile.empty() && cl.msFile != "<Current Player Pos>")
			{
				cVector3f vP;
				if(mpWS->LookupMapObjectPosition(cl.msFile, vP)) vFrom = vP;
			}
			cVector3f vTo = cl.mToPos;
			if(!cl.msTarget.empty())
			{
				cVector3f vP;
				if(mpWS->LookupMapObjectPosition(cl.msTarget, vP)) vTo = vP;
			}

			cVector3f vA = vFrom + vEye;
			cVector3f vB = vTo + vEye;
			bool bActive = (mpWS->mfPlayheadTime >= cl.mfStartTime && mpWS->mfPlayheadTime <= cl.mfStartTime + cMath::Max(0.1f, cl.mfDuration));
			cColor colLine = bActive ? cColor(0.32f, 0.96f, 1.0f, 1.0f) : cColor(0.18f, 0.65f, 0.85f, 1.0f);

			// Draw 3D segmented trajectory spline & drop-to-floor ticks
			const int lSteps = 12;
			cVector3f vPrev = vA;
			for(int s = 1; s <= lSteps; ++s)
			{
				float u = (float)s / (float)lSteps;
				cVector3f vCur = vA + (vB - vA) * u;
				pGfx->DrawLine(vPrev, vCur, colLine);
				vPrev = vCur;
			}

			// Start (green) & End (amber) waypoint spheres + floor vertical posts
			pGfx->DrawSphere(vA, 0.14f, cColor(0.30f, 0.95f, 0.55f, 1.0f));
			pGfx->DrawLine(vFrom, vA, cColor(0.25f, 0.70f, 0.42f, 1.0f));
			pGfx->DrawSphere(vB, 0.14f, cColor(0.98f, 0.72f, 0.22f, 1.0f));
			pGfx->DrawLine(vTo, vB, cColor(0.75f, 0.55f, 0.20f, 1.0f));

			vLastEnd = vTo;
			bHasLast = true;
		}
	}

	void OnPostTranslucentDraw(cRendererCallbackFunctions* apFunctions) {}

private:
	cScriptEventWorkspace* mpWS;
};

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

	if(mpLive3DCamPathCallback == NULL)
		mpLive3DCamPathCallback = hplNew(cEventCamPath3DCallback, (this));
	mpLive3DViewport->AddRendererCallback(mpLive3DCamPathCallback);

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
		for(std::map<cSubMeshEntity*, cMatrixf>::iterator it = mmapSavedPreviewSubMeshes.begin(); it != mmapSavedPreviewSubMeshes.end(); ++it)
		{
			if(it->first)
				it->first->SetMatrix(it->second);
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
	mmapSavedPreviewSubMeshes.clear();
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
		if(mpLive3DCamPathCallback)
			mpLive3DViewport->RemoveRendererCallback(mpLive3DCamPathCallback);
		mpLive3DViewport->SetActive(false);
		mpLive3DViewport->SetVisible(false);
		mpLive3DViewport->SetWorld(NULL);
		mpLive3DViewport->SetFrameBuffer(NULL);
		pEng->GetScene()->DestroyViewport(mpLive3DViewport);
		mpLive3DViewport = NULL;
	}
	if(mpLive3DCamPathCallback)
	{
		hplDelete(mpLive3DCamPathCallback);
		mpLive3DCamPathCallback = NULL;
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
	mmapDoorHingeCache.clear();
}

cScriptEventWorkspace::sDoorHingeInfo cScriptEventWorkspace::GetDoorHingeInfo(iEntityWrapper* apEnt, cMeshEntity* apMesh)
{
	sDoorHingeInfo info;
	if(apEnt == NULL || mpEditor == NULL || mpEditor->GetEngine() == NULL) return info;

	tString sFile;
	if(apEnt->GetTypeID() == eEditorEntityType_Entity)
		sFile = static_cast<cEntityWrapperEntity*>(apEnt)->GetFilename();

	if(!sFile.empty())
	{
		std::map<tString, sDoorHingeInfo>::const_iterator it = mmapDoorHingeCache.find(sFile);
		if(it != mmapDoorHingeCache.end()) return it->second;

		cResources* pRes = mpEditor->GetEngine()->GetResources();
		iXmlDocument* pDoc = pRes ? pRes->LoadXmlDocument(sFile) : NULL;
		if(pDoc == NULL && pRes)
		{
			tString sFull = cString::To8Char(cString::AddSlashAtEndW(mpEditor->GetWorkingDir())) + sFile;
			pDoc = pRes->LoadXmlDocument(sFull);
		}

		if(pDoc)
		{
			cXmlElement* pMD = pDoc->GetFirstElement("ModelData");
			cXmlElement* pMeshEl = pMD ? pMD->GetFirstElement("Mesh") : NULL;
			cXmlElement* pBodies = pMD ? pMD->GetFirstElement("Bodies") : NULL;
			cXmlElement* pJoints = pMD ? pMD->GetFirstElement("Joints") : NULL;

			// Map SubMesh ID -> Name and Body ID -> Child IDs (exact same hierarchy walk as EngineEntity.cpp!)
			std::map<int, tString> mapSubIdToName;
			if(pMeshEl)
			{
				cXmlNodeListIterator sit = pMeshEl->GetChildIterator();
				while(sit.HasNext())
				{
					cXmlElement* pSE = sit.Next()->ToElement();
					if(pSE && pSE->GetValue() == "SubMesh")
					{
						int lId = pSE->GetAttributeInt("ID", -1);
						tString sN = pSE->GetAttributeString("Name", "");
						if(lId >= 0 && !sN.empty()) mapSubIdToName[lId] = sN;
					}
				}
			}

			std::map<int, std::vector<int> > mapChildren;
			if(pBodies)
			{
				cXmlNodeListIterator bit = pBodies->GetChildIterator();
				while(bit.HasNext())
				{
					cXmlElement* pBE = bit.Next()->ToElement();
					if(pBE && pBE->GetValue() == "Body")
					{
						int lBodyId = pBE->GetAttributeInt("ID", -1);
						cXmlElement* pCh = pBE->GetFirstElement("Children");
						if(lBodyId >= 0 && pCh)
						{
							cXmlNodeListIterator cit = pCh->GetChildIterator();
							while(cit.HasNext())
							{
								cXmlElement* pCE = cit.Next()->ToElement();
								if(pCE)
								{
									int lCid = pCE->GetAttributeInt("ID", -1);
									if(lCid >= 0) mapChildren[lBodyId].push_back(lCid);
								}
							}
						}
					}
				}
			}

			if(pJoints)
			{
				cXmlNodeListIterator jit = pJoints->GetChildIterator();
				while(jit.HasNext())
				{
					cXmlElement* pJE = jit.Next()->ToElement();
					if(pJE && cString::ToLowerCase(pJE->GetValue()) == "jointhinge")
					{
						sDoorSingleHinge sh;
						sh.mvLocalPivot = pJE->GetAttributeVector3f("WorldPos", cVector3f(0.0f));
						cVector3f vPin = pJE->GetAttributeVector3f("PinDir", cVector3f(0.0f));
						if(vPin.SqrLength() < 0.0001f)
						{
							cVector3f vRot = pJE->GetAttributeVector3f("Rotation", cVector3f(0.0f));
							cMatrixf mtxO = cMath::MatrixRotate(vRot, eEulerRotationOrder_XYZ).GetTranspose();
							vPin = mtxO.GetUp();
						}
						if(vPin.SqrLength() < 0.0001f) vPin = cVector3f(0.0f, 1.0f, 0.0f);
						else vPin.Normalize();
						sh.mvPinDir = vPin;

						float fMinA = pJE->GetAttributeFloat("MinAngle", 0.0f);
						float fMaxA = pJE->GetAttributeFloat("MaxAngle", 90.0f);
						sh.mfNaturalSign = (fabsf(fMinA) > fabsf(fMaxA)) ? -1.0f : 1.0f;

						int lChildBodyId = pJE->GetAttributeInt("ConnectedChildBodyID", -1);
						if(lChildBodyId >= 0)
						{
							std::set<int> setVis;
							std::vector<int> vStack;
							vStack.push_back(lChildBodyId);
							while(!vStack.empty())
							{
								int cur = vStack.back(); vStack.pop_back();
								if(!setVis.insert(cur).second) continue;
								std::map<int, tString>::const_iterator sit = mapSubIdToName.find(cur);
								if(sit != mapSubIdToName.end()) sh.mvSubMeshNames.push_back(sit->second);
								std::map<int, std::vector<int> >::const_iterator cit = mapChildren.find(cur);
								if(cit != mapChildren.end())
								{
									for(size_t k = 0; k < cit->second.size(); ++k)
										vStack.push_back(cit->second[k]);
								}
							}
						}

						if(info.mvHinges.empty())
						{
							info.mvFallbackPivot = sh.mvLocalPivot;
							info.mvFallbackPinDir = sh.mvPinDir;
							info.mfFallbackSign = sh.mfNaturalSign;
						}
						info.mvHinges.push_back(sh);
						info.mbValid = true;
					}
				}
			}
			pRes->DestroyXmlDocument(pDoc);
		}

		if(!info.mbValid && apMesh && apMesh->GetMesh())
		{
			// Fallback: compute local-space bounding box across submeshes (independent of world rotation/scale)
			cVector3f vLo(1e9f), vHi(-1e9f);
			bool bGotBV = false;
			for(int si = 0; si < apMesh->GetSubMeshEntityNum(); ++si)
			{
				cSubMesh* pSub = apMesh->GetSubMeshEntity(si)->GetSubMesh();
				if(pSub && pSub->GetVertexBuffer())
				{
					cBoundingVolume bv;
					bv.AddArrayPoints(pSub->GetVertexBuffer()->GetFloatArray(eVertexBufferElement_Position),
									  pSub->GetVertexBuffer()->GetVertexNum());
					bv.CreateFromPoints(pSub->GetVertexBuffer()->GetElementNum(eVertexBufferElement_Position));
					cVector3f mn = bv.GetMin(), mx = bv.GetMax();
					if(!bGotBV) { vLo = mn; vHi = mx; bGotBV = true; }
					else
					{
						vLo.x = cMath::Min(vLo.x, mn.x); vLo.y = cMath::Min(vLo.y, mn.y); vLo.z = cMath::Min(vLo.z, mn.z);
						vHi.x = cMath::Max(vHi.x, mx.x); vHi.y = cMath::Max(vHi.y, mx.y); vHi.z = cMath::Max(vHi.z, mx.z);
					}
				}
			}
			if(bGotBV)
			{
				cVector3f vSz = vHi - vLo;
				if(vSz.x >= vSz.z) info.mvFallbackPivot = cVector3f(vLo.x, 0.0f, (vLo.z + vHi.z) * 0.5f);
				else               info.mvFallbackPivot = cVector3f((vLo.x + vHi.x) * 0.5f, 0.0f, vLo.z);
				info.mbValid = true;
			}
		}

		mmapDoorHingeCache[sFile] = info;
	}
	return info;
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
		mmapSavedPreviewSubMeshes.clear();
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
		mmapSavedPreviewSubMeshes.clear();
		mmapDoorHingeCache.clear();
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
	for(std::map<cSubMeshEntity*, cMatrixf>::iterator it = mmapSavedPreviewSubMeshes.begin(); it != mmapSavedPreviewSubMeshes.end(); ++it)
	{
		if(it->first)
			it->first->SetMatrix(it->second);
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
	auto SnapshotSubMesh = [this](cSubMeshEntity* apSub) -> const cMatrixf&
	{
		std::map<cSubMeshEntity*, cMatrixf>::iterator it = mmapSavedPreviewSubMeshes.find(apSub);
		if(it == mmapSavedPreviewSubMeshes.end())
			it = mmapSavedPreviewSubMeshes.insert(std::make_pair(apSub, apSub->GetLocalMatrix())).first;
		return it->second;
	};
	auto ApplyDoorHingeAngle = [&](iEntityWrapper* apEnt, cMeshEntity* apMesh, float afAngleRad, float afDirSign)
	{
		sDoorHingeInfo hingeInfo = GetDoorHingeInfo(apEnt, apMesh);
		bool bRotatedSubMeshes = false;
		for(size_t h = 0; h < hingeInfo.mvHinges.size(); ++h)
		{
			const sDoorSingleHinge& sh = hingeInfo.mvHinges[h];
			if(sh.mvSubMeshNames.empty()) continue;
			float fAng = afAngleRad * afDirSign * sh.mfNaturalSign;
			cQuaternion qRot;
			qRot.FromAngleAxis(-fAng, sh.mvPinDir); // Exact Amnesia cLuxProp_SwingDoor sign convention
			cMatrixf mRot = cMath::MatrixQuaternion(qRot);
			for(size_t s = 0; s < sh.mvSubMeshNames.size(); ++s)
			{
				for(int idx = 0; idx < apMesh->GetSubMeshEntityNum(); ++idx)
				{
					cSubMeshEntity* pSub = apMesh->GetSubMeshEntity(idx);
					if(pSub && pSub->GetSubMesh() && pSub->GetSubMesh()->GetName() == sh.mvSubMeshNames[s])
					{
						const cMatrixf& mtxBase = SnapshotSubMesh(pSub);
						cMatrixf mtxLoc = mtxBase;
						mtxLoc.SetTranslation(mtxBase.GetTranslation() - sh.mvLocalPivot);
						mtxLoc = cMath::MatrixMul(mRot, mtxLoc);
						mtxLoc.SetTranslation(mtxLoc.GetTranslation() + sh.mvLocalPivot);
						pSub->SetMatrix(mtxLoc);
						bRotatedSubMeshes = true;
						break;
					}
				}
			}
		}
		if(!bRotatedSubMeshes)
		{
			const sSavedEntityState& base = SnapshotMesh(apMesh);
			float fAng = afAngleRad * afDirSign * hingeInfo.mfFallbackSign;
			cQuaternion qRot;
			qRot.FromAngleAxis(-fAng, hingeInfo.mvFallbackPinDir);
			cMatrixf mRot = cMath::MatrixQuaternion(qRot);
			cMatrixf mLocal = cMath::MatrixMul(cMath::MatrixTranslate(hingeInfo.mvFallbackPivot),
							  cMath::MatrixMul(mRot, cMath::MatrixTranslate(hingeInfo.mvFallbackPivot * -1.0f)));
			apMesh->SetMatrix(cMath::MatrixMul(base.mMatrix, mLocal));
		}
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
			if(!IsLaneAudible(cl.mlLane)) continue;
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
				float sT = (cl.mvEnvPoints.size() >= 2)
					? cl.EvaluateEnvelope(u, cl.mbFlag1)
					: (cl.mbFlag1 ? Smooth01(u) : u);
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
				// Smooth StartPlayerLookAt turn (follows custom LookAt automation curve when present!)
				cVector3f vAim;
				float fTY = fCamYaw, fTP = fCamPitch;
				if(LookupTargetAimPos(cl.msTarget, vAim) && ComputeAimAngles(vCamPos + cVector3f(0.0f, fHeadY, 0.0f), vAim, fTY, fTP))
				{
					float fA = 1.0f;
					if(cl.mvEnvPoints.size() >= 2)
					{
						float u = cMath::Clamp((t - cl.mfStartTime) / fDur, 0.0f, 1.0f);
						fA = cl.EvaluateEnvelope(u, true);
					}
					else
					{
						float fElapsed = cMath::Min(t - cl.mfStartTime, fDur);
						float fRate = cMath::Clamp(cl.mfVal1, 0.35f, 12.0f) * 0.95f;
						fA = 1.0f - expf(-fRate * cMath::Max(0.0f, fElapsed));
					}
					fCamYaw   = LerpAngle(fCamYaw, fTY, fA);
					fCamPitch = fCamPitch + (fTP - fCamPitch) * fA;
				}
			}
			else if(cl.mType == eEventClip_CameraRoll && t >= cl.mfStartTime)
			{
				float fTargetRoll = cMath::ToRad(cl.mfVal1);
				if(t <= tEnd)
				{
					float u = cMath::Clamp((t - cl.mfStartTime) / fDur, 0.0f, 1.0f);
					if(cl.mvEnvPoints.size() >= 2)
						fCamRoll = fTargetRoll * cl.EvaluateEnvelope(u, true);
					else
					{
						float fRampIn = cMath::Clamp(18.0f / cMath::Max(1.0f, cl.mfVal2 * 9.0f), 0.15f, cMath::Min(1.2f, fDur * 0.45f));
						float fInA = Smooth01((t - cl.mfStartTime) / fRampIn);
						fCamRoll = fCamRoll + (fTargetRoll - fCamRoll) * fInA;
					}
				}
				else if(cl.mbFlag1)
				{
					float fEndVal = (cl.mvEnvPoints.size() >= 2) ? (fTargetRoll * cl.mvEnvPoints.back().mfValue) : fTargetRoll;
					float fOutA = Smooth01((t - tEnd) / 0.65f);
					fCamRoll = fEndVal * (1.0f - fOutA);
				}
				else
				{
					fCamRoll = (cl.mvEnvPoints.size() >= 2) ? (fTargetRoll * cl.mvEnvPoints.back().mfValue) : fTargetRoll;
				}
			}
			else if(cl.mType == eEventClip_HeadMove && t >= cl.mfStartTime)
			{
				if(t <= tEnd)
				{
					float u = cMath::Clamp((t - cl.mfStartTime) / fDur, 0.0f, 1.0f);
					if(cl.mvEnvPoints.size() >= 2)
						fHeadY = cl.mfVal1 * cl.EvaluateEnvelope(u, true);
					else
					{
						float fRampIn = cMath::Clamp(0.45f / cMath::Max(0.2f, cl.mfVal2 * 0.5f), 0.15f, cMath::Min(1.0f, fDur * 0.45f));
						float fInA = Smooth01((t - cl.mfStartTime) / fRampIn);
						fHeadY = fHeadY + (cl.mfVal1 - fHeadY) * fInA;
					}
				}
				else if(cl.mbFlag1)
				{
					float fEndVal = (cl.mvEnvPoints.size() >= 2) ? (cl.mfVal1 * cl.mvEnvPoints.back().mfValue) : cl.mfVal1;
					float fOutA = Smooth01((t - tEnd) / 0.55f);
					fHeadY = fEndVal * (1.0f - fOutA);
				}
				else
				{
					fHeadY = (cl.mvEnvPoints.size() >= 2) ? (cl.mfVal1 * cl.mvEnvPoints.back().mfValue) : cl.mfVal1;
				}
			}
			else if(cl.mType == eEventClip_FadeFOV && t >= cl.mfStartTime)
			{
				float fTargetFov = cMath::Clamp(cl.mfVal1, 0.45f, 1.45f);
				if(t <= tEnd)
				{
					float u = cMath::Clamp((t - cl.mfStartTime) / fDur, 0.0f, 1.0f);
					if(cl.mvEnvPoints.size() >= 2)
						fFovMul = 1.0f + (fTargetFov - 1.0f) * cl.EvaluateEnvelope(u, true);
					else
					{
						float fRampIn = cMath::Clamp(0.55f / cMath::Max(0.2f, cl.mfVal2), 0.15f, cMath::Min(1.4f, fDur * 0.5f));
						float fInA = Smooth01((t - cl.mfStartTime) / fRampIn);
						fFovMul = fFovMul + (fTargetFov - fFovMul) * fInA;
					}
				}
				else if(cl.mbFlag1)
				{
					float fEndFov = (cl.mvEnvPoints.size() >= 2) ? (1.0f + (fTargetFov - 1.0f) * cl.mvEnvPoints.back().mfValue) : fTargetFov;
					float fOutA = Smooth01((t - tEnd) / 0.65f);
					fFovMul = fEndFov + (1.0f - fEndFov) * fOutA;
				}
				else
				{
					fFovMul = (cl.mvEnvPoints.size() >= 2) ? (1.0f + (fTargetFov - 1.0f) * cl.mvEnvPoints.back().mfValue) : fTargetFov;
				}
			}
			else if(cl.mType == eEventClip_ScreenShake && bActive)
			{
				float u = cMath::Clamp((t - cl.mfStartTime) / fDur, 0.0f, 1.0f);
				if(cl.mvEnvPoints.size() >= 2)
				{
					fShake = cMath::Max(fShake, cl.mfVal1 * cl.EvaluateEnvelope(u, true));
				}
				else
				{
					float fFadeIn  = cMath::Max(0.05f, cl.mfVal2);
					float fFadeOut = cMath::Max(0.05f, cl.mfVal3);
					float fEnvIn  = cMath::Clamp((t - cl.mfStartTime) / fFadeIn, 0.0f, 1.0f);
					float fEnvOut = cMath::Clamp((tEnd - t) / fFadeOut, 0.0f, 1.0f);
					fShake = cMath::Max(fShake, cl.mfVal1 * fEnvIn * fEnvOut);
				}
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
						float uRaw = cMath::Clamp((t - cl.mfStartTime) / fDur, 0.0f, 1.0f);
						float u = (cl.mvEnvPoints.size() >= 2) ? cl.EvaluateEnvelope(uRaw, true) : Smooth01(uRaw);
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
					float uD = (t - cl.mfStartTime) / 0.55f;
					float fJolt = sinf(uD * k2Pif * 2.5f) * (1.0f - uD) * 0.14f;
					ApplyDoorHingeAngle(pEnt, pMesh, fJolt, 1.0f);
				}
			}
			else if(cl.mType == eEventClip_DoorMotion && t >= cl.mfStartTime && !cl.msTarget.empty())
			{
				// Real-time smooth automation-curve SwingDoor preview pivoting ONLY the door leaf on its TRUE .ent JointHinge!
				iEntityWrapper* pEnt = pLvlEdWorld->GetEntityByName(cl.msTarget);
				if(pEnt && pEnt->GetEngineEntity() && pEnt->GetEngineEntity()->GetMeshEntity())
				{
					cMeshEntity* pMesh = pEnt->GetEngineEntity()->GetMeshEntity();
					float u = cMath::Clamp((t - cl.mfStartTime) / fDur, 0.0f, 1.0f);
					float fOpen = (cl.mvEnvPoints.size() >= 2)
						? cl.EvaluateEnvelope(u, cl.UsesSmoothEnvelope())
						: (cl.mbFlag1 ? Smooth01(u) : u);
					float fDir = (cl.mfVal3 < 0.0f) ? -1.0f : 1.0f;
					float fMaxRad = cMath::ToRad(cMath::Clamp(cl.mfVal1, 5.0f, 140.0f));
					ApplyDoorHingeAngle(pEnt, pMesh, fOpen * fMaxRad, fDir);
				}
			}
			else if(cl.mType == eEventClip_PlayerMotion && t >= cl.mfStartTime)
			{
				// Smooth crouch height drop in Live 3D preview when Force Crouch is active!
				if(cl.mbFlag1)
				{
					float fCrouchDrop = -0.58f;
					float fEndAmt = (cl.mvEnvPoints.size() >= 2) ? cl.mvEnvPoints.back().mfValue : 1.0f;
					if(t <= tEnd)
					{
						float u = cMath::Clamp((t - cl.mfStartTime) / fDur, 0.0f, 1.0f);
						float fAmt = (cl.mvEnvPoints.size() >= 2)
							? cl.EvaluateEnvelope(u, true)
							: Smooth01(cMath::Clamp((t - cl.mfStartTime) / cMath::Min(0.45f, fDur * 0.4f), 0.0f, 1.0f));
						fHeadY += fCrouchDrop * fAmt;
					}
					else if(cl.mbFlag2)
					{
						float fOutA = Smooth01((t - tEnd) / 0.45f);
						fHeadY += fCrouchDrop * fEndAmt * (1.0f - fOutA);
					}
					else
					{
						fHeadY += fCrouchDrop * fEndAmt;
					}
				}
			}
			else if(cl.mType == eEventClip_MoveObject && t >= cl.mfStartTime && !cl.msTarget.empty())
			{
				// Non-destructive MoveObject state visual preview (slides smoothly along Y axis by target state)
				iEntityWrapper* pEnt = pLvlEdWorld->GetEntityByName(cl.msTarget);
				if(pEnt && pEnt->GetEngineEntity() && pEnt->GetEngineEntity()->GetMeshEntity())
				{
					cMeshEntity* pMesh = pEnt->GetEngineEntity()->GetMeshEntity();
					const sSavedEntityState& base = SnapshotMesh(pMesh);
					float u = cMath::Clamp((t - cl.mfStartTime) / fDur, 0.0f, 1.0f);
					float sM = (cl.mvEnvPoints.size() >= 2) ? cl.EvaluateEnvelope(u, true) : Smooth01(u);
					cMatrixf mMoved = base.mMatrix;
					mMoved.SetTranslation(base.mMatrix.GetTranslation() + cVector3f(0.0f, cl.mfVal1 * sM * 0.65f, 0.0f));
					pMesh->SetMatrix(mMoved);
				}
			}
			else if(cl.mType == eEventClip_PropImpulse && t >= cl.mfStartTime && t <= cl.mfStartTime + 0.65f && !cl.msTarget.empty())
			{
				// Subtle non-destructive kick impulse preview on the target prop
				iEntityWrapper* pEnt = pLvlEdWorld->GetEntityByName(cl.msTarget);
				if(pEnt && pEnt->GetEngineEntity() && pEnt->GetEngineEntity()->GetMeshEntity())
				{
					cMeshEntity* pMesh = pEnt->GetEngineEntity()->GetMeshEntity();
					const sSavedEntityState& base = SnapshotMesh(pMesh);
					float uP = (t - cl.mfStartTime) / 0.65f;
					cVector3f vDir(cl.mfVal1, cl.mfVal2, cl.mfVal3);
					float fLen = vDir.Length();
					if(fLen > 0.01f) vDir = vDir * (cMath::Min(0.65f, fLen * 0.04f) / fLen);
					cMatrixf mKick = base.mMatrix;
					mKick.SetTranslation(base.mMatrix.GetTranslation() + vDir * sinf(uP * kPif));
					pMesh->SetMatrix(mKick);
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
	if(mbCloseStretchDialogPending)
		CloseTimeStretchDialog();

	if(!mbVisible)
	{
		DeactivateLive3DPreview();
		return;
	}

	if(mfEnvToastTimer > 0.0f)
		mfEnvToastTimer = cMath::Max(0.0f, mfEnvToastTimer - afTimeStep);

	// Keep Live 3D In-Game Preview camera synced both while scrubbing AND playing!
	UpdateLive3DPreview(afTimeStep);

	if(!mbPlaying)
	{
		// Keep any active one-shot Test preview sounds responsive to the Master Preview Volume / Mute control
		if(!mvActiveAudio.empty() && mpEditor && mpEditor->GetEngine() && mpEditor->GetEngine()->GetSound())
		{
			cSoundHandler* pSH = mpEditor->GetEngine()->GetSound()->GetSoundHandler();
			float fMasterVol = mbPreviewMuted ? 0.0f : cMath::Clamp(mfPreviewMasterVol, 0.0f, 1.0f);
			for(int i = (int)mvActiveAudio.size() - 1; i >= 0; --i)
			{
				sActiveAudioHandle& h = mvActiveAudio[i];
				if(pSH == NULL || !pSH->IsValid(h.mpEntry, h.mlId))
				{
					mvActiveAudio.erase(mvActiveAudio.begin() + i);
					continue;
				}
				if(mbPreviewMuted || fMasterVol <= 0.001f)
					h.mpEntry->SetVolumeMul(0.0f);
			}
		}
		mfMeterLevelL = cMath::Max(0.0f, mfMeterLevelL - afTimeStep * 3.2f);
		mfMeterLevelR = cMath::Max(0.0f, mfMeterLevelR - afTimeStep * 3.2f);
		if(mfMeterPeakTimer > 0.0f) mfMeterPeakTimer -= afTimeStep;
		else mfMeterPeakHold = cMath::Max(0.0f, mfMeterPeakHold - afTimeStep * 1.4f);
		return;
	}

	const cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq == NULL) { StopPlayback(); return; }

	float fPrev = mfPlayheadTime;
	mfPlayheadTime += afTimeStep;

	// Trigger any newly reached audio clips (respecting Solo & Mute!)
	for(size_t i = 0; i < pSeq->mvClips.size(); ++i)
	{
		const cScriptEventClip& cl = pSeq->mvClips[i];
		if(msetTriggeredClipsInPlay.count(cl.mlId) > 0) continue;
		if(cl.mfStartTime >= fPrev - 0.01f && cl.mfStartTime <= mfPlayheadTime)
		{
			msetTriggeredClipsInPlay.insert(cl.mlId);
			if(cl.IsAudioClip() && IsLaneAudible(cl.mlLane))
				TriggerAudioForClip(cl, true);
		}
	}

	// Modulate live audio volume from FL Studio automation curves & compute real Master Peak Meter!
	float fTargetMeter = 0.0f;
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
			if(pClip == NULL || mfPlayheadTime >= h.mfStartTime + h.mfDuration || !IsLaneAudible(pClip->mlLane))
			{
				h.mpEntry->Stop();
				mvActiveAudio.erase(mvActiveAudio.begin() + i);
				continue;
			}
			float fNorm = cMath::Clamp((mfPlayheadTime - h.mfStartTime) / cMath::Max(0.05f, h.mfDuration), 0.0f, 1.0f);
			float fEnvGain = cMath::Clamp(pClip->EvaluateEnvelope(fNorm), 0.0f, 1.0f);
			float fMasterVol = mbPreviewMuted ? 0.0f : cMath::Clamp(mfPreviewMasterVol, 0.0f, 1.0f);
			float fGain = cMath::Clamp(fEnvGain * fMasterVol, 0.0f, 1.0f);
			h.mpEntry->SetVolumeMul(fGain);

			float fWavePeak = 0.65f;
			if(const sAudioWaveformData* pW = GetOrLoadWaveform(pClip->msFile))
			{
				if(pW->mbValid && !pW->mvPeaks.empty())
				{
					int lBin = cMath::Clamp((int)(fNorm * (float)pW->mvPeaks.size()), 0, (int)pW->mvPeaks.size() - 1);
					fWavePeak = pW->mvPeaks[lBin];
				}
			}
			fTargetMeter += fWavePeak * fGain;
		}
	}
	fTargetMeter = cMath::Clamp(fTargetMeter, 0.0f, 1.0f);
	float fJitter = 0.94f + 0.06f * sinf(mfPlayheadTime * 27.0f);
	mfMeterLevelL = mfMeterLevelL * 0.55f + fTargetMeter * 0.45f;
	mfMeterLevelR = mfMeterLevelR * 0.55f + (fTargetMeter * fJitter) * 0.45f;
	float fCurPeak = cMath::Max(mfMeterLevelL, mfMeterLevelR);
	if(fCurPeak >= mfMeterPeakHold) { mfMeterPeakHold = fCurPeak; mfMeterPeakTimer = 0.75f; }
	else if(mfMeterPeakTimer > 0.0f) mfMeterPeakTimer -= afTimeStep;
	else mfMeterPeakHold = cMath::Max(fCurPeak, mfMeterPeakHold - afTimeStep * 0.9f);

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

	// Loop Region In/Out playback wrapping (only when Loop toggle is ON!)
	float fEffLoopOut = cMath::Min(pSeq->mfLoopOutTime, pSeq->mfLength);
	if(mbLoopPlayback && pSeq->mbLoopRegionEnabled && fEffLoopOut > pSeq->mfLoopInTime + 0.1f && mfPlayheadTime >= fEffLoopOut)
	{
		StopAllPreviewAudio();
		msetTriggeredClipsInPlay.clear();
		mfPlayheadTime = pSeq->mfLoopInTime;
		for(size_t i = 0; i < pSeq->mvClips.size(); ++i)
		{
			const cScriptEventClip& cl = pSeq->mvClips[i];
			float fEnd = cl.mfStartTime + cMath::Max(0.1f, cl.mfDuration);
			if(cl.IsAudioClip() && IsLaneAudible(cl.mlLane) && cl.mfStartTime <= mfPlayheadTime && fEnd > mfPlayheadTime + 0.05f)
			{
				msetTriggeredClipsInPlay.insert(cl.mlId);
				TriggerAudioForClip(cl, true, mfPlayheadTime - cl.mfStartTime);
			}
		}
		UpdateTimecodeLabel();
		return;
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
	mlSelectedEnvClipId = -1;
	mlSelectedEnvPtIdx = -1;
	msetSelectedLanes.clear();
	CommitTrackRename(false);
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
	mlSelectedEnvClipId = -1;
	mlSelectedEnvPtIdx = -1;
	msetSelectedLanes.clear();
	CommitTrackRename(false);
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
	mlSelectedEnvClipId = -1;
	mlSelectedEnvPtIdx = -1;
	msetSelectedLanes.clear();
	CommitTrackRename(false);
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
	case 0: mbSnapEnabled = true;  mfSnapStep = 0.25f; mpBtnSnap->SetText(_W("Snap: 0.25s")); break;
	case 1: mbSnapEnabled = true;  mfSnapStep = 0.50f; mpBtnSnap->SetText(_W("Snap: 0.50s")); break;
	case 2: mbSnapEnabled = true;  mfSnapStep = 1.00f; mpBtnSnap->SetText(_W("Snap: 1.00s")); break;
	case 3: mbSnapEnabled = true;  mfSnapStep = 0.10f; mpBtnSnap->SetText(_W("Snap: 0.10s")); break;
	default: mbSnapEnabled = false; mfSnapStep = 0.0f; mpBtnSnap->SetText(_W("Snap: Off"));   break;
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

static void DrawToolbarPillSwitch(cGuiSet* apSet, cGuiGfxElement* apRect, iFontData* apFont,
								  cWidgetFrame* apFrame, const tWString& asLabel, bool abOn,
								  const cColor& aOnAccent = cColor(0.24f, 0.88f, 0.56f, 1.0f))
{
	if(apSet == NULL || apRect == NULL || apFrame == NULL) return;
	cVector3f vPos = apFrame->GetGlobalPosition();
	cVector2f vSz  = apFrame->GetSize();
	float fZ = vPos.z + 0.1f;

	float fX = vPos.x;
	float fY = vPos.y + 2.0f;
	float fW = vSz.x;
	float fH = vSz.y - 4.0f;

	cColor colTrack  = abOn
		? cColor(aOnAccent.r * 0.44f, aOnAccent.g * 0.44f, aOnAccent.b * 0.44f, 0.96f)
		: cColor(0.13f, 0.15f, 0.20f, 0.96f);
	cColor colBorder = abOn
		? cColor(aOnAccent.r, aOnAccent.g, aOnAccent.b, 0.96f)
		: cColor(0.30f, 0.34f, 0.42f, 0.85f);
	cColor colKnob   = abOn
		? cColor(0.95f, 0.98f, 1.0f, 1.0f)
		: cColor(0.54f, 0.58f, 0.66f, 0.95f);
	cColor colText   = abOn
		? cColor(0.96f, 0.99f, 1.0f, 1.0f)
		: cColor(0.64f, 0.68f, 0.76f, 0.95f);

	apSet->DrawGfx(apRect, cVector3f(fX + 2.0f, fY, fZ), cVector2f(fW - 4.0f, fH), colTrack);
	apSet->DrawGfx(apRect, cVector3f(fX, fY + 2.0f, fZ), cVector2f(fW, fH - 4.0f), colTrack);

	apSet->DrawGfx(apRect, cVector3f(fX + 2.0f, fY, fZ + 0.02f), cVector2f(fW - 4.0f, 1.0f), colBorder);
	apSet->DrawGfx(apRect, cVector3f(fX + 2.0f, fY + fH - 1.0f, fZ + 0.02f), cVector2f(fW - 4.0f, 1.0f), colBorder);
	apSet->DrawGfx(apRect, cVector3f(fX, fY + 2.0f, fZ + 0.02f), cVector2f(1.0f, fH - 4.0f), colBorder);
	apSet->DrawGfx(apRect, cVector3f(fX + fW - 1.0f, fY + 2.0f, fZ + 0.02f), cVector2f(1.0f, fH - 4.0f), colBorder);

	float fKnobSz = fH - 6.0f;
	float fKnobX = abOn ? (fX + fW - fKnobSz - 3.5f) : (fX + 3.5f);
	float fKnobY = fY + 3.0f;
	apSet->DrawGfx(apRect, cVector3f(fKnobX + 1.0f, fKnobY, fZ + 0.05f), cVector2f(fKnobSz - 2.0f, fKnobSz), colKnob);
	apSet->DrawGfx(apRect, cVector3f(fKnobX, fKnobY + 1.0f, fZ + 0.05f), cVector2f(fKnobSz, fKnobSz - 2.0f), colKnob);

	if(apFont)
	{
		float fTextCenterX = abOn ? (fX + (fW - fKnobSz - 3.5f) * 0.5f + 1.0f)
								  : (fX + fKnobSz + 3.5f + (fW - fKnobSz - 3.5f) * 0.5f - 1.0f);
		apSet->DrawFont(asLabel, apFont, cVector3f(fTextCenterX, fY + 4.5f, fZ + 0.08f),
			cVector2f(9.6f, 9.6f), colText, eFontAlign_Center);
	}
}

bool cScriptEventWorkspace::PillLoop_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	DrawToolbarPillSwitch(mpSet, mpWhiteGfx, mpUiFont ? mpUiFont : mpCodeFont, mpPillLoop, _W("Loop"), mbLoopPlayback, cColor(0.18f, 0.80f, 0.94f, 1.0f));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PillLoop_OnDraw);

bool cScriptEventWorkspace::PillLoop_OnMouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if((aData.mlVal & eGuiMouseButton_Left) == 0) return true;
	mbLoopPlayback = !mbLoopPlayback;
	FocusTimeline();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PillLoop_OnMouseDown);

bool cScriptEventWorkspace::PillLoop_OnMouseMove(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpSet) mpSet->SetSystemCursorOverride((int)iLowLevelGraphics::eSystemCursor_Hand);
	return false;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PillLoop_OnMouseMove);

bool cScriptEventWorkspace::PillLive3D_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	DrawToolbarPillSwitch(mpSet, mpWhiteGfx, mpUiFont ? mpUiFont : mpCodeFont, mpPillLive3D, _W("Live 3D"), mbLive3DEnabled, cColor(0.18f, 0.86f, 0.56f, 1.0f));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PillLive3D_OnDraw);

bool cScriptEventWorkspace::PillLive3D_OnMouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if((aData.mlVal & eGuiMouseButton_Left) == 0) return true;
	mbLive3DEnabled = !mbLive3DEnabled;
	if(!mbLive3DEnabled) DeactivateLive3DPreview();
	FocusTimeline();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PillLive3D_OnMouseDown);

bool cScriptEventWorkspace::PillLive3D_OnMouseMove(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpSet) mpSet->SetSystemCursorOverride((int)iLowLevelGraphics::eSystemCursor_Hand);
	return false;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PillLive3D_OnMouseMove);

bool cScriptEventWorkspace::PillLantern_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	DrawToolbarPillSwitch(mpSet, mpWhiteGfx, mpUiFont ? mpUiFont : mpCodeFont, mpPillLantern, _W("Lantern"), mbLive3DLanternOn, cColor(0.98f, 0.72f, 0.22f, 1.0f));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PillLantern_OnDraw);

bool cScriptEventWorkspace::PillLantern_OnMouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if((aData.mlVal & eGuiMouseButton_Left) == 0) return true;
	mbLive3DLanternOn = !mbLive3DLanternOn;
	FocusTimeline();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PillLantern_OnMouseDown);

bool cScriptEventWorkspace::PillLantern_OnMouseMove(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpSet) mpSet->SetSystemCursorOverride((int)iLowLevelGraphics::eSystemCursor_Hand);
	return false;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PillLantern_OnMouseMove);

bool cScriptEventWorkspace::PillAuto_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	DrawToolbarPillSwitch(mpSet, mpWhiteGfx, mpUiFont ? mpUiFont : mpCodeFont, mpPillShowAuto, _W("Automation"), mbShowAutomation, cColor(0.24f, 0.88f, 0.56f, 1.0f));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PillAuto_OnDraw);

bool cScriptEventWorkspace::PillAuto_OnMouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if((aData.mlVal & eGuiMouseButton_Left) == 0) return true;
	mbShowAutomation = !mbShowAutomation;
	if(!mbShowAutomation)
	{
		mlSelectedEnvClipId = -1;
		mlSelectedEnvPtIdx = -1;
		mlHoverEnvClipId = -1;
		mlHoverEnvPtIdx = -1;
	}
	FocusTimeline();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PillAuto_OnMouseDown);

bool cScriptEventWorkspace::PillAuto_OnMouseMove(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpSet) mpSet->SetSystemCursorOverride((int)iLowLevelGraphics::eSystemCursor_Hand);
	return false;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PillAuto_OnMouseMove);

bool cScriptEventWorkspace::PillEnvSnap_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	DrawToolbarPillSwitch(mpSet, mpWhiteGfx, mpUiFont ? mpUiFont : mpCodeFont, mpPillEnvSnap, _W("Auto Snap"), mbEnvSnapEnabled);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PillEnvSnap_OnDraw);

bool cScriptEventWorkspace::PillEnvSnap_OnMouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if((aData.mlVal & eGuiMouseButton_Left) == 0) return true;
	mbEnvSnapEnabled = !mbEnvSnapEnabled;
	FocusTimeline();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PillEnvSnap_OnMouseDown);

bool cScriptEventWorkspace::PillEnvSnap_OnMouseMove(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpSet) mpSet->SetSystemCursorOverride((int)iLowLevelGraphics::eSystemCursor_Hand);
	return false;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PillEnvSnap_OnMouseMove);

bool cScriptEventWorkspace::PillRipple_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	DrawToolbarPillSwitch(mpSet, mpWhiteGfx, mpUiFont ? mpUiFont : mpCodeFont, mpPillRipple, _W("Ripple Edit"), mbRippleEdit, cColor(0.98f, 0.58f, 0.18f, 1.0f));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PillRipple_OnDraw);

bool cScriptEventWorkspace::PillRipple_OnMouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(!(aData.mlVal & eGuiMouseButton_Left)) return true;
	mbRippleEdit = !mbRippleEdit;
	ShowToast(mbRippleEdit ? "Ripple Edit ON (downstream clips shift)" : "Ripple Edit OFF");
	FocusTimeline();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PillRipple_OnMouseDown);

bool cScriptEventWorkspace::PillRipple_OnMouseMove(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpSet) mpSet->SetSystemCursorOverride((int)iLowLevelGraphics::eSystemCursor_Hand);
	return false;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PillRipple_OnMouseMove);

bool cScriptEventWorkspace::PillPreviewVol_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpSet == NULL || mpWhiteGfx == NULL || mpPillPreviewVol == NULL) return true;
	cVector3f vP = mpPillPreviewVol->GetGlobalPosition();
	cVector2f vS = mpPillPreviewVol->GetSize();
	float fZ = vP.z + 0.5f;
	float fVal = mbPreviewMuted ? 0.0f : cMath::Clamp(mfPreviewMasterVol, 0.0f, 1.0f);

	// Track background & border
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vP.x, vP.y + 2.0f, fZ), cVector2f(vS.x, vS.y - 4.0f), cColor(0.08f, 0.11f, 0.15f, 0.96f));
	cColor colFill = mbPreviewMuted ? cColor(0.55f, 0.22f, 0.24f, 0.85f)
		: (fVal > 0.80f ? cColor(0.92f, 0.60f, 0.18f, 0.85f) : cColor(0.18f, 0.68f, 0.62f, 0.85f));
	float fFillW = (vS.x - 4.0f) * fVal;
	if(fFillW > 1.0f)
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(vP.x + 2.0f, vP.y + 4.0f, fZ + 0.04f), cVector2f(fFillW, vS.y - 8.0f), colFill);
	DrawRectBorder(cVector3f(vP.x, vP.y + 2.0f, fZ + 0.06f), cVector2f(vS.x, vS.y - 4.0f),
		mbPreviewMuted ? cColor(0.78f, 0.30f, 0.32f, 0.95f) : cColor(0.28f, 0.42f, 0.56f, 0.90f));

	iFontData* pFont = mpUiFont ? mpUiFont : mpCodeFont;
	if(pFont)
	{
		char buf[32];
		if(mbPreviewMuted)
			snprintf(buf, sizeof(buf), "Vol MUTE");
		else
			snprintf(buf, sizeof(buf), "Vol %d%%", (int)(fVal * 100.0f + 0.5f));
		mpSet->DrawFont(cString::To16Char(buf), pFont, cVector3f(vP.x + vS.x * 0.5f, vP.y + 6.0f, fZ + 0.10f),
			cVector2f(9.5f, 9.5f), cColor(0.95f, 0.98f, 1.0f, 1.0f), eFontAlign_Center);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PillPreviewVol_OnDraw);

bool cScriptEventWorkspace::PillPreviewVol_OnMouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpPillPreviewVol == NULL) return true;
	if(aData.mlVal & eGuiMouseButton_Right)
	{
		mbPreviewMuted = !mbPreviewMuted;
		return true;
	}
	if(aData.mlVal & eGuiMouseButton_WheelUp)
	{
		mbPreviewMuted = false;
		mfPreviewMasterVol = cMath::Clamp(mfPreviewMasterVol + 0.05f, 0.0f, 1.0f);
		return true;
	}
	if(aData.mlVal & eGuiMouseButton_WheelDown)
	{
		mbPreviewMuted = false;
		mfPreviewMasterVol = cMath::Clamp(mfPreviewMasterVol - 0.05f, 0.0f, 1.0f);
		return true;
	}
	if(aData.mlVal & eGuiMouseButton_Left)
	{
		mbDragPreviewVol = true;
		mbPreviewMuted = false;
		cVector3f vP = mpPillPreviewVol->GetGlobalPosition();
		float fW = cMath::Max(10.0f, mpPillPreviewVol->GetSize().x - 4.0f);
		mfPreviewMasterVol = cMath::Clamp((aData.mvPos.x - (vP.x + 2.0f)) / fW, 0.0f, 1.0f);
		if(mpSet) mpSet->SetAttentionWidget(mpPillPreviewVol);
		return true;
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PillPreviewVol_OnMouseDown);

bool cScriptEventWorkspace::PillPreviewVol_OnMouseMove(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpSet) mpSet->SetSystemCursorOverride((int)iLowLevelGraphics::eSystemCursor_Hand);
	if(mbDragPreviewVol && mpPillPreviewVol)
	{
		cVector3f vP = mpPillPreviewVol->GetGlobalPosition();
		float fW = cMath::Max(10.0f, mpPillPreviewVol->GetSize().x - 4.0f);
		mfPreviewMasterVol = cMath::Clamp((aData.mvPos.x - (vP.x + 2.0f)) / fW, 0.0f, 1.0f);
		return true;
	}
	return false;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PillPreviewVol_OnMouseMove);

bool cScriptEventWorkspace::PillPreviewVol_OnMouseUp(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbDragPreviewVol)
	{
		mbDragPreviewVol = false;
		if(mpSet && mpSet->GetAttentionWidget() == mpPillPreviewVol)
			mpSet->SetAttentionWidget(NULL);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PillPreviewVol_OnMouseUp);

bool cScriptEventWorkspace::BtnAddMarker_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	AddMarkerAtPlayhead();
	FocusTimeline();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, BtnAddMarker_Pressed);

bool cScriptEventWorkspace::BtnStretch_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	OpenTimeStretchDialog();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, BtnStretch_Pressed);

bool cScriptEventWorkspace::BtnSaveSnippet_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	SaveSelectionAsSnippet();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, BtnSaveSnippet_Pressed);

bool cScriptEventWorkspace::StretchModal_BtnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	auto DeferClose = [this]()
	{
		if(mpStretchWindow) { mpStretchWindow->SetVisible(false); mpStretchWindow->SetEnabled(false); }
		mbCloseStretchDialogPending = true;
		FocusTimeline();
	};
	static const float kChips[5] = { 0.75f, 0.85f, 1.15f, 1.25f, 1.50f };
	for(int i = 0; i < 5; ++i)
	{
		if(apWidget == mvBtnStretchChip[i])
		{
			ApplyTimeStretch(kChips[i]);
			DeferClose();
			return true;
		}
	}
	if(apWidget == mpBtnStretchApply)
	{
		float fFac = mpTxtStretchFactor ? cString::ToFloat(cString::To8Char(mpTxtStretchFactor->GetText()).c_str(), 1.0f) : 1.0f;
		ApplyTimeStretch(fFac);
		DeferClose();
	}
	else if(apWidget == mpBtnStretchCancel)
	{
		DeferClose();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, StretchModal_BtnPressed);

bool cScriptEventWorkspace::StretchModal_Close(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpStretchWindow) { mpStretchWindow->SetVisible(false); mpStretchWindow->SetEnabled(false); }
	mbCloseStretchDialogPending = true;
	FocusTimeline();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, StretchModal_Close);

int cScriptEventWorkspace::PushSubtitlesToLangEditor(bool abWriteDiskFile, bool abShowPopup)
{
	// Collect all Subtitle & VoiceLine entries across all sequences
	std::vector<std::pair<tString, std::pair<tString, tString> > > vSubs;
	for(int s = 0; s < mProject.GetSequenceCount(); ++s)
	{
		const cScriptEventSequence* pSeq = mProject.GetSequence(s);
		if(pSeq == NULL) continue;
		for(size_t c = 0; c < pSeq->mvClips.size(); ++c)
		{
			const cScriptEventClip& cl = pSeq->mvClips[c];
			bool bIsLangClip = (cl.mType == eEventClip_Subtitle || cl.mType == eEventClip_VoiceLine ||
								(cl.mType == eEventClip_OverlayFlash && cl.mbFlag1));
			if(!bIsLangClip) continue;
			if(cl.msTextCat.empty() || cl.msTextEntry.empty()) continue;
			vSubs.push_back(std::make_pair(cl.msTextCat, std::make_pair(cl.msTextEntry, cl.msTextBody)));
		}
	}

	tWString sLangPath = FindStoryLangPathFromScript(mpOwner ? mpOwner->GetFilePath() : _W(""));
	int lDiskCount = 0;
	bool bWroteDisk = false;
	if(abWriteDiskFile && !sLangPath.empty() && !vSubs.empty())
	{
		bWroteDisk = mProject.SyncSubtitlesToLangFile(sLangPath, lDiskCount);
	}

	// Push live straight into the Lang Editor tab (index 5 = eToolhubTab_Lang) if initialized!
	int lLiveCount = 0;
	if(mpEditor && mpEditor->GetToolhubHost() && !vSubs.empty())
	{
		iEditorBase* pLangEdBase = mpEditor->GetToolhubHost()->GetToolhubEditor(5); // eToolhubTab_Lang
		if(pLangEdBase)
		{
			cLangEditor* pLangEd = static_cast<cLangEditor*>(pLangEdBase);
			if(pLangEd && pLangEd->GetLangWindow())
			{
				lLiveCount = pLangEd->GetLangWindow()->SyncEntriesFromEventCreator(vSubs, sLangPath, bWroteDisk);
			}
		}
	}

	int lTotal = cMath::Max(lDiskCount, lLiveCount);
	if(abShowPopup && mpEditor)
	{
		if(sLangPath.empty() && lLiveCount == 0)
		{
			mpEditor->ShowMessageBox(_W("Sync .lang"),
				_W("Save your .hps inside a Custom Story folder (or open the Lang Editor tab) so Toolhub can sync your subtitles!"),
				_W("OK"), _W(""), NULL, NULL);
		}
		else if(vSubs.empty())
		{
			mpEditor->ShowMessageBox(_W("Sync .lang"),
				_W("No Subtitle or Voice clips with Category & Entry names found in this script yet."),
				_W("OK"), _W(""), NULL, NULL);
		}
		else
		{
			tWString sMsg = _W("Synced ") + cString::ToStringW(lTotal) + _W(" subtitle/voice entry(s)");
			if(bWroteDisk) sMsg += _W(" to ") + cString::GetFileNameW(sLangPath);
			if(lLiveCount > 0) sMsg += _W(" and live-updated the Lang Editor tab!");
			else sMsg += _W("!");
			mpEditor->ShowMessageBox(_W("Subtitles Synced"), sMsg, _W("OK"), _W(""), NULL, NULL);
		}
	}
	return lTotal;
}

bool cScriptEventWorkspace::BtnSyncLang_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	PushSubtitlesToLangEditor(true, true);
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
	if(mpCmbPalFilter) mpCmbPalFilter->SetSelectedItem(mlPaletteTrackFilter + 1, false, false);
	RebuildPaletteList();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PaletteFilter_Pressed);

bool cScriptEventWorkspace::PaletteCatCombo_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpCmbPalFilter == NULL) return true;
	int lSel = mpCmbPalFilter->GetSelectedItem();
	mlPaletteTrackFilter = lSel - 1; // 0->-1 (All), 1..5->0..4 (tracks), 6->5 (Snippets)
	RebuildPaletteList();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PaletteCatCombo_Changed);

bool cScriptEventWorkspace::PalTagPill_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpPillPalTagMode == NULL || mpWhiteGfx == NULL) return true;
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	iFontData* pFont = mpUiFont ? mpUiFont : mpCodeFont;
	cVector3f vP = mpPillPalTagMode->GetGlobalPosition();
	cVector2f vS = mpPillPalTagMode->GetSize();
	float fZ = vP.z + 0.3f;

	if(pFont)
		mpSet->DrawFont(_W("Tag Style:"), pFont, cVector3f(vP.x + 2.0f, vP.y + 4.0f, fZ),
						cVector2f(10.5f, 10.5f), pal.mTextMuted, eFontAlign_Left);

	float fPillW = cMath::Min(146.0f, vS.x - 66.0f);
	float fPillH = 20.0f;
	float fPillX = vP.x + vS.x - fPillW;
	float fPillY = vP.y + 1.0f;

	cColor trackCol = mbShowFullPalTags ? cColor(0.14f, 0.56f, 0.42f, 0.95f) : cColor(0.16f, 0.21f, 0.30f, 0.95f);
	cColor rimCol   = mbShowFullPalTags ? cColor(0.24f, 0.88f, 0.62f, 0.95f) : pal.mBorderStrong;
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fPillX + 2.0f, fPillY, fZ), cVector2f(fPillW - 4.0f, fPillH), trackCol);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fPillX, fPillY + 2.0f, fZ), cVector2f(fPillW, fPillH - 4.0f), trackCol);
	DrawRectBorder(cVector3f(fPillX, fPillY, fZ + 0.04f), cVector2f(fPillW, fPillH), rimCol);

	float fKnobSz = 14.0f;
	float fKnobX = mbShowFullPalTags ? (fPillX + fPillW - fKnobSz - 3.0f) : (fPillX + 3.0f);
	float fKnobY = fPillY + 3.0f;
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fKnobX + 1.0f, fKnobY, fZ + 0.06f), cVector2f(fKnobSz - 2.0f, fKnobSz), cColor(0.95f, 0.97f, 1.0f, 1.0f));
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fKnobX, fKnobY + 1.0f, fZ + 0.06f), cVector2f(fKnobSz, fKnobSz - 2.0f), cColor(0.95f, 0.97f, 1.0f, 1.0f));

	if(pFont)
	{
		tWString sTxt = mbShowFullPalTags ? _W("Full Category") : _W("Short [CAM]");
		float fTxtX = mbShowFullPalTags ? (fPillX + 9.0f) : (fPillX + 22.0f);
		mpSet->DrawFont(sTxt, pFont, cVector3f(fTxtX, fPillY + 4.0f, fZ + 0.08f),
						cVector2f(10.0f, 10.0f), cColor(0.95f, 0.97f, 1.0f, 1.0f), eFontAlign_Left);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PalTagPill_OnDraw);

bool cScriptEventWorkspace::PalTagPill_MouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if((aData.mlVal & eGuiMouseButton_Left) == 0) return false;
	mbShowFullPalTags = !mbShowFullPalTags;
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PalTagPill_MouseDown);

bool cScriptEventWorkspace::PalCardList_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpPalListCanvas == NULL || mpWhiteGfx == NULL) return true;
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	iFontData* pFont = mpUiFont ? mpUiFont : mpCodeFont;
	cVector3f vP = mpPalListCanvas->GetGlobalPosition();
	cVector2f vS = mpPalListCanvas->GetSize();
	float fZ = vP.z + 0.2f;

	int lCount = (mlPaletteTrackFilter == 5) ? (int)mvSnippets.size() : (int)mvFilteredPaletteTypes.size();
	float fStep = kPalCardH + kPalCardGap;
	int lFirst = cMath::Max(0, (int)((mfPalListScrollY - 6.0f) / fStep));
	int lLast  = cMath::Min(lCount - 1, (int)((mfPalListScrollY + vS.y + 8.0f) / fStep));

	static const wchar_t* kShortTrackTags[5] = { L"[CAM] ", L"[AUD] ", L"[SUB] ", L"[WLD] ", L"[OVL] " };
	static const wchar_t* kFullTrackTags[5]  = { L"[Camera] ", L"[Audio] ", L"[Subtitles] ", L"[World] ", L"[Overlays] " };

	for(int i = lFirst; i <= lLast; ++i)
	{
		float fY = vP.y + 4.0f + (float)i * fStep - mfPalListScrollY;
		if(fY + kPalCardH < vP.y || fY > vP.y + vS.y) continue;

		float fX = vP.x + 4.0f;
		float fW = vS.x - 8.0f;
		bool bSel = (i == mlSelectedPalIdx);
		bool bHov = (i == mlHoveredPalIdx);

		cColor trCol;
		cGuiGfxElement* pIcon = NULL;
		tWString sTag;
		tWString sTitle;

		if(mlPaletteTrackFilter == 5)
		{
			const cEventSnippet& sn = mvSnippets[i];
			trCol = sn.mbBuiltIn ? cColor(0.95f, 0.72f, 0.20f, 1.0f) : cColor(0.24f, 0.84f, 0.62f, 1.0f);
			pIcon = mpPalTrackIcons[5];
			sTag = mbShowFullPalTags
				? (sn.mbBuiltIn ? _W("[Preset] ") : _W("[Snippet] "))
				: (sn.mbBuiltIn ? _W("[PRE] ") : _W("[SNP] "));
			sTitle = cString::To16Char(sn.msName + " (" + cString::ToString((int)sn.mvClips.size()) + ")");
		}
		else
		{
			const cEventClipTypeMeta& meta = cScriptEventProject::GetClipMeta(mvFilteredPaletteTypes[i]);
			int lTr = cMath::Clamp((int)meta.mTrack, 0, 4);
			trCol = cScriptEventProject::GetTrackColor(meta.mTrack);
			pIcon = mpPalTrackIcons[lTr];
			sTag = mbShowFullPalTags ? kFullTrackTags[lTr] : kShortTrackTags[lTr];
			sTitle = cString::To16Char(meta.mpLabel);
		}

		// Miniature Timeline Clip Top-Bar Card!
		float fTint = bSel ? 0.42f : (bHov ? 0.29f : 0.18f);
		cColor bgCol(
			pal.mCardSurface.r * (1.0f - fTint) + trCol.r * fTint,
			pal.mCardSurface.g * (1.0f - fTint) + trCol.g * fTint,
			pal.mCardSurface.b * (1.0f - fTint) + trCol.b * fTint,
			1.0f);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fX, fY, fZ), cVector2f(fW, kPalCardH), bgCol);

		// Top specular sheen
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fX + 4.0f, fY + 1.0f, fZ + 0.03f),
			cVector2f(fW - 6.0f, 1.0f), cColor(1.0f, 1.0f, 1.0f, bSel ? 0.24f : 0.10f));

		// Vibrant 4px left category accent bar
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fX, fY, fZ + 0.04f), cVector2f(4.0f, kPalCardH), trCol);

		// Crisp border
		cColor rimCol = bSel
			? cColor(trCol.r, trCol.g, trCol.b, 0.96f)
			: (bHov ? cColor(trCol.r, trCol.g, trCol.b, 0.62f)
					: cColor(trCol.r, trCol.g, trCol.b, 0.24f));
		DrawRectBorder(cVector3f(fX, fY, fZ + 0.05f), cVector2f(fW, kPalCardH), rimCol);

		// Tiny track icon
		float fCurX = fX + 8.0f;
		if(pIcon)
		{
			mpSet->DrawGfx(pIcon, cVector3f(fCurX, fY + (kPalCardH - 13.0f) * 0.5f, fZ + 0.08f),
				cVector2f(13.0f, 13.0f), cColor(1.0f, 1.0f, 1.0f, bSel ? 1.0f : 0.92f));
			fCurX += 17.0f;
		}

		// Category Tag + Clip Title
		if(pFont)
		{
			cVector2f vTagFont(9.5f, 9.5f);
			cVector2f vTitleFont(10.6f, 10.6f);
			float fTagW = pFont->GetLength(vTagFont, sTag.c_str());

			cColor tagCol(
				cMath::Min(1.0f, trCol.r * 0.55f + 0.45f),
				cMath::Min(1.0f, trCol.g * 0.55f + 0.45f),
				cMath::Min(1.0f, trCol.b * 0.55f + 0.45f),
				1.0f);
			mpSet->DrawFont(sTag, pFont, cVector3f(fCurX, fY + (kPalCardH - vTagFont.y) * 0.5f, fZ + 0.10f),
				vTagFont, tagCol, eFontAlign_Left);
			fCurX += fTagW + 1.0f;

			float fAvailW = (fX + fW - 5.0f) - fCurX;
			tWString sFit = FitTextToWidth(pFont, sTitle, vTitleFont, fAvailW);
			cColor titleCol = bSel ? cColor(1.0f, 1.0f, 1.0f, 1.0f) : pal.mTextPrimary;
			mpSet->DrawFont(sFit, pFont, cVector3f(fCurX, fY + (kPalCardH - vTitleFont.y) * 0.5f, fZ + 0.10f),
				vTitleFont, titleCol, eFontAlign_Left);
		}
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PalCardList_OnDraw);

bool cScriptEventWorkspace::PalCardList_MouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal & eGuiMouseButton_WheelUp)
	{
		mfPalListScrollY -= 42.0f;
		UpdatePalListScrollbar();
		return true;
	}
	if(aData.mlVal & eGuiMouseButton_WheelDown)
	{
		mfPalListScrollY += 42.0f;
		UpdatePalListScrollbar();
		return true;
	}
	if((aData.mlVal & eGuiMouseButton_Left) == 0) return false;

	int lHit = HitTestPalCardList(aData.mvPos.y);
	if(lHit >= 0)
	{
		mlSelectedPalIdx = lHit;
		if(mlPaletteTrackFilter != 5 && lHit < (int)mvFilteredPaletteTypes.size())
		{
			mPaletteDragType = mvFilteredPaletteTypes[lHit];
			mvPaletteDragStart = cVector2f(aData.mvPos.x, aData.mvPos.y);
			mvPaletteDragCur = mvPaletteDragStart;
			mbPaletteDragPending = true;
			mbPaletteDragging = false;
			if(mpSet && mpPalListCanvas) mpSet->SetAttentionWidget(mpPalListCanvas);
		}
		return true;
	}
	return false;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PalCardList_MouseDown);

bool cScriptEventWorkspace::PalCardList_MouseMove(iWidget* apWidget, const cGuiMessageData& aData)
{
	mlHoveredPalIdx = HitTestPalCardList(aData.mvPos.y);
	if(mbPaletteDragPending || mbPaletteDragging)
		return PaletteList_MouseMove(apWidget, aData);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PalCardList_MouseMove);

bool cScriptEventWorkspace::PalCardList_MouseUp(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpSet && mpPalListCanvas && mpSet->GetAttentionWidget() == mpPalListCanvas)
		mpSet->SetAttentionWidget(NULL);
	if(mbPaletteDragPending || mbPaletteDragging)
		return PaletteList_MouseUp(apWidget, aData);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PalCardList_MouseUp);

bool cScriptEventWorkspace::PalCardList_MouseDoubleClick(iWidget* apWidget, const cGuiMessageData& aData)
{
	mbPaletteDragPending = false;
	mbPaletteDragging = false;
	int lHit = HitTestPalCardList(aData.mvPos.y);
	if(lHit >= 0)
	{
		mlSelectedPalIdx = lHit;
		return BtnAddClip_Pressed(apWidget, aData);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PalCardList_MouseDoubleClick);

bool cScriptEventWorkspace::PalCardList_MouseLeave(iWidget* apWidget, const cGuiMessageData& aData)
{
	mlHoveredPalIdx = -1;
	return false;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PalCardList_MouseLeave);

bool cScriptEventWorkspace::PalCardScroll_Move(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbUpdatingPalListScroll || mpPalListScroll == NULL) return true;
	mfPalListScrollY = (float)mpPalListScroll->GetValue();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, PalCardScroll_Move);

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
	if(mlPaletteTrackFilter == 5) return false; // Snippets use Double-Click or Add button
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
	int lSel = mlSelectedPalIdx;
	if(mlPaletteTrackFilter == 5)
	{
		InsertSnippetAtPlayhead(lSel);
		return true;
	}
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
			mfScrollLaneY = cMath::Max(0.0f, mfScrollLaneY - (kEventDefaultLaneH + kLaneGap) * 1.5f);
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
			mfScrollLaneY += (kEventDefaultLaneH + kLaneGap) * 1.5f;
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

	// Right click on ruler (Cue Markers / Loop Region), track header (Color), or automation curve!
	if(aData.mlVal & eGuiMouseButton_Right)
	{
		if(mlRenamingLane >= 0 || mlRenamingMarkerId >= 0) CommitTrackRename(true);
		cScriptEventSequence* pSeq = GetActiveSequence();
		if(pSeq == NULL) return true;

		// Right-click on Cue Marker -> delete marker; right-click on Loop Region bar -> clear Loop Region
		if(vLocal.y <= kRulerH && vLocal.x >= kLaneHeaderW)
		{
			int lHitMk = HitTestMarkerOnRuler(vLocal);
			if(lHitMk >= 0)
			{
				PushUndo();
				pSeq->RemoveMarker(lHitMk);
				NotifyProjectModified();
				ShowToast("Cue marker deleted");
				return true;
			}
			if(pSeq->mbLoopRegionEnabled && vLocal.y <= 11.0f)
			{
				PushUndo();
				pSeq->mbLoopRegionEnabled = false;
				NotifyProjectModified();
				ShowToast("Loop Region cleared");
				return true;
			}
			return true;
		}

		if(vLocal.x < kLaneHeaderW && vLocal.y > kRulerH)
		{
			int lLane = CanvasYToLane(vLocal.y);
			if(vLocal.x <= 9.0f)
			{
				// Right-click left color strip -> reset custom track color back to default!
				if(pSeq->mvTracks[lLane].mbHasColor)
				{
					PushUndo();
					pSeq->mvTracks[lLane].mbHasColor = false;
					NotifyProjectModified();
				}
			}
			else
			{
				OpenTrackColorPicker(lLane);
			}
			return true;
		}

		int lEnvClipId = -1, lEnvPtIdx = -1;
		if(mbShowAutomation && HitTestEnvelopePoint(vLocal, lEnvClipId, lEnvPtIdx))
		{
			cScriptEventClip* pClip = pSeq->FindClip(lEnvClipId);
			if(pClip && IsLaneLocked(pClip->mlLane))
			{
				ShowToast("Track is locked (Alt+L to unlock)");
				return true;
			}
			if(pClip && pClip->HasAutomationCurve() && lEnvPtIdx > 0 && lEnvPtIdx < (int)pClip->mvEnvPoints.size() - 1 && pClip->mvEnvPoints.size() > 2)
			{
				PushUndo();
				pClip->mvEnvPoints.erase(pClip->mvEnvPoints.begin() + lEnvPtIdx);
				if(mlSelectedEnvClipId == lEnvClipId)
				{
					mlSelectedEnvClipId = -1;
					mlSelectedEnvPtIdx = -1;
				}
				mlSelectedClipId = pClip->mlId;
				SyncClipInspectorUI();
				NotifyProjectModified();
				return true;
			}
		}

		bool bRes = false;
		int lHitId = HitTestClip(vLocal, bRes);
		if(mbShowAutomation && lHitId >= 0)
		{
			cScriptEventClip* pClip = pSeq->FindClip(lHitId);
			if(pClip && IsLaneLocked(pClip->mlLane))
			{
				ShowToast("Track is locked (Alt+L to unlock)");
				return true;
			}
			if(pClip && pClip->HasAutomationCurve())
			{
				std::vector<sClipDrawRect> vRects;
				ComputeClipRects(vRects);
				for(size_t i = 0; i < vRects.size(); ++i)
				{
					if(vRects[i].mlClipId != lHitId) continue;
					const sClipDrawRect& r = vRects[i];
					float fWTop, fWH;
					GetAudioWaveArea(r, fWTop, fWH);
					float fUsableW = cMath::Max(1.0f, r.mfW);
					float fNormT = cMath::Clamp((vLocal.x - r.mfX) / fUsableW, 0.01f, 0.99f);
					float fNormV = cMath::Clamp(1.0f - (vLocal.y - (fWTop + 2.0f)) / cMath::Max(6.0f, fWH - 4.0f), 0.0f, 1.0f);
					if(mbEnvSnapEnabled)
						fNormV = cMath::Clamp(floorf(fNormV * 20.0f + 0.5f) / 20.0f, 0.0f, 1.0f);

					PushUndo();
					pClip->EnsureDefaultEnvelope();
					pClip->mvEnvPoints.push_back(cAudioEnvPoint(fNormT, fNormV));
					std::sort(pClip->mvEnvPoints.begin(), pClip->mvEnvPoints.end(), [](const cAudioEnvPoint& a, const cAudioEnvPoint& b)
					{
						return a.mfNormTime < b.mfNormTime;
					});
					mlSelectedClipId = pClip->mlId;
					// Auto-select the newly inserted point!
					mlSelectedEnvClipId = pClip->mlId;
					mlSelectedEnvPtIdx = -1;
					for(size_t pi = 0; pi < pClip->mvEnvPoints.size(); ++pi)
					{
						if(cMath::Abs(pClip->mvEnvPoints[pi].mfNormTime - fNormT) < 0.001f)
						{
							mlSelectedEnvPtIdx = (int)pi;
							break;
						}
					}
					SyncClipInspectorUI();
					NotifyProjectModified();
					return true;
				}
			}
		}
		return true;
	}

	if(!(aData.mlVal & eGuiMouseButton_Left)) return true;

	if(mlRenamingLane >= 0 || mlRenamingMarkerId >= 0) CommitTrackRename(true);

	// Click on top-left Ruler Corner [Group] / [Ungrp] buttons!
	if(vLocal.x < kLaneHeaderW && vLocal.y <= kRulerH)
	{
		if(vLocal.x >= 4.0f && vLocal.x <= 63.0f)
			GroupSelectedLanes();
		else if(vLocal.x >= 66.0f && vLocal.x <= 126.0f)
			UngroupSelectedLanes();
		return true;
	}

	// Check drag on track bottom divider line to resize track height!
	int lDivLane = HitTestLaneDivider(vLocal);
	if(lDivLane >= 0)
	{
		mDragMode = eDragMode_ResizeLane;
		mlDragResizeLane = lDivLane;
		mfDragStartMouseY = vLocal.y;
		mfDragResizeOrigH = GetLaneHeight(lDivLane);
		mbDragChanged = false;
		return true;
	}

	// Click on left Track Header: Color Strip | Collapse Chevron | Select / Multi-Select | Lock [L] | Solo [S] | Mute [M]!
	if(vLocal.x < kLaneHeaderW && vLocal.y > kRulerH)
	{
		int lLane = CanvasYToLane(vLocal.y);
		cScriptEventSequence* pSeq = GetActiveSequence();

		// 1. Left 8px Color Strip -> open Track Color Picker!
		if(vLocal.x <= 8.5f)
		{
			OpenTrackColorPicker(lLane);
			return true;
		}
		// 2. [L] Lock badge -> toggle track lock!
		if(vLocal.x >= kLaneHeaderW - 55.0f && vLocal.x < kLaneHeaderW - 38.0f)
		{
			if(pSeq && lLane >= 0 && lLane < kEventTimelineLaneCount)
			{
				PushUndo();
				pSeq->mvTracks[lLane].mbLocked = !pSeq->mvTracks[lLane].mbLocked;
				NotifyProjectModified();
				ShowToast(pSeq->mvTracks[lLane].mbLocked
					? ("Track " + cString::ToString(lLane + 1) + " Locked")
					: ("Track " + cString::ToString(lLane + 1) + " Unlocked"));
			}
			return true;
		}
		// 3. [S] Solo badge -> toggle track solo!
		if(vLocal.x >= kLaneHeaderW - 38.0f && vLocal.x < kLaneHeaderW - 21.0f)
		{
			if(msetSoloLanes.count(lLane) > 0) msetSoloLanes.erase(lLane);
			else msetSoloLanes.insert(lLane);
			ShowToast(msetSoloLanes.count(lLane) > 0
				? ("Solo Track " + cString::ToString(lLane + 1))
				: ("Unsolo Track " + cString::ToString(lLane + 1)));
			return true;
		}
		// 4. [M] Mute badge -> toggle track mute!
		if(vLocal.x >= kLaneHeaderW - 21.0f)
		{
			if(msetMutedLanes.count(lLane) > 0) msetMutedLanes.erase(lLane);
			else msetMutedLanes.insert(lLane);
			return true;
		}
		// 5. Group Leader collapse chevron [v] / [>]!
		if(pSeq && pSeq->IsLaneLeader(lLane) && vLocal.x >= 9.0f && vLocal.x <= 25.0f)
		{
			PushUndo();
			pSeq->mvTracks[lLane].mbCollapsed = !pSeq->mvTracks[lLane].mbCollapsed;
			UpdateTimelineScrollbars();
			NotifyProjectModified();
			return true;
		}
		// 6. Select track (Shift+Click = range select, Ctrl+Click = toggle multi-select!)
		if(bShiftHeld && mlLastClickedLane >= 0)
		{
			int lA = cMath::Min(mlLastClickedLane, lLane);
			int lB = cMath::Max(mlLastClickedLane, lLane);
			if(!bCtrlHeld) msetSelectedLanes.clear();
			for(int k = lA; k <= lB; ++k)
			{
				if(pSeq == NULL || !pSeq->IsLaneHiddenByCollapse(k))
					msetSelectedLanes.insert(k);
			}
		}
		else if(bCtrlHeld)
		{
			if(msetSelectedLanes.count(lLane) > 0) msetSelectedLanes.erase(lLane);
			else msetSelectedLanes.insert(lLane);
			mlLastClickedLane = lLane;
		}
		else
		{
			msetSelectedLanes.clear();
			msetSelectedLanes.insert(lLane);
			mlLastClickedLane = lLane;
		}
		return true;
	}

	// Click on ruler -> Loop In/Out brackets, Cue Markers, or scrub playhead!
	if(vLocal.y <= kRulerH && vLocal.x >= kLaneHeaderW)
	{
		int lLoopH = HitTestLoopHandleOnRuler(vLocal);
		if(lLoopH == 1 || lLoopH == 2)
		{
			mDragMode = (lLoopH == 1) ? eDragMode_LoopIn : eDragMode_LoopOut;
			mfDragStartMouseX = vLocal.x;
			mbDragChanged = false;
			return true;
		}
		int lHitMk = HitTestMarkerOnRuler(vLocal);
		if(lHitMk >= 0)
		{
			mDragMode = eDragMode_MoveMarker;
			mlDragMarkerId = lHitMk;
			mfDragStartMouseX = vLocal.x;
			mbDragChanged = false;
			return true;
		}

		StopPlayback();
		mDragMode = eDragMode_ScrubRuler;
		mfPlayheadTime = cMath::Max(0.0f, CanvasXToTime(vLocal.x));
		UpdateTimecodeLabel();
		return true;
	}

	// 1. Check FL Studio automation dots first (selects cleanly; requires 4.5px drag before moving!)
	int lEnvClipId = -1, lEnvPtIdx = -1;
	if(HitTestEnvelopePoint(vLocal, lEnvClipId, lEnvPtIdx))
	{
		if(const cScriptEventSequence* pSeq = GetActiveSequence())
		{
			if(const cScriptEventClip* pEC = pSeq->FindClip(lEnvClipId))
			{
				if(IsLaneLocked(pEC->mlLane))
				{
					ShowToast("Track is locked (Alt+L to unlock)");
					return true;
				}
			}
		}
		mlSelectedClipId = lEnvClipId;
		msetSelectedClipIds.clear();
		msetSelectedClipIds.insert(lEnvClipId);
		mlSelectedEnvClipId = lEnvClipId;
		mlSelectedEnvPtIdx = lEnvPtIdx;
		SyncClipInspectorUI();
		mDragMode = eDragMode_MoveEnvPoint;
		mlDragClipId = lEnvClipId;
		mlDragEnvPtIdx = lEnvPtIdx;
		mbDragEnvUnlocked = false;
		mfDragEnvPressX = vLocal.x;
		mfDragEnvPressY = vLocal.y;
		mbDragChanged = false;
		return true;
	}

	// Clicking away from an automation dot clears automation point selection
	mlSelectedEnvClipId = -1;
	mlSelectedEnvPtIdx = -1;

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
			if(IsLaneLocked(pClip->mlLane))
			{
				ShowToast("Track is locked (Alt+L to unlock)");
				return true;
			}

			mDragMode = bResize ? eDragMode_ResizeClip : eDragMode_MoveClip;
			mlDragClipId = lHitId;
			mfDragStartMouseX = vLocal.x;
			mfDragStartMouseY = vLocal.y;
			mfDragOrigTime = pClip->mfStartTime;
			mfDragOrigDuration = pClip->mfDuration;
			mlDragOrigLane = pClip->mlLane;
			mvDragOrigEnvPoints = pClip->mvEnvPoints;
			mbDragChanged = false;
			mfMagneticSnapLineTime = -1.0f;

			mmapDragOrigClips.clear();
			mmapRippleOrigTimes.clear();
			if(const cScriptEventSequence* pSeq = GetActiveSequence())
			{
				// Expand move selection to include any linked clip partners (on unlocked tracks)
				std::set<int> setMoveIds;
				if(bResize) setMoveIds.insert(lHitId);
				else pSeq->CollectLinkedClipIds(msetSelectedClipIds, setMoveIds);
				for(std::set<int>::iterator it = setMoveIds.begin(); it != setMoveIds.end(); ++it)
				{
					if(const cScriptEventClip* pSel = pSeq->FindClip(*it))
					{
						if(!IsLaneLocked(pSel->mlLane))
							mmapDragOrigClips[*it] = std::make_pair(pSel->mfStartTime, pSel->mlLane);
					}
				}

				// Capture downstream unlocked clips when Ripple Edit Mode is ON!
				if(mbRippleEdit)
				{
					if(bResize)
					{
						float fTail = pClip->mfStartTime + pClip->mfDuration - 0.01f;
						for(size_t ci = 0; ci < pSeq->mvClips.size(); ++ci)
						{
							const cScriptEventClip& ex = pSeq->mvClips[ci];
							if(ex.mlId != pClip->mlId && ex.mlLane == pClip->mlLane && ex.mfStartTime >= fTail)
								mmapRippleOrigTimes[ex.mlId] = ex.mfStartTime;
						}
					}
					else
					{
						std::map<int, float> mapLaneAnchor;
						for(std::map<int, std::pair<float, int> >::const_iterator it = mmapDragOrigClips.begin(); it != mmapDragOrigClips.end(); ++it)
						{
							int lL = it->second.second;
							float fS = it->second.first;
							if(mapLaneAnchor.find(lL) == mapLaneAnchor.end() || fS < mapLaneAnchor[lL])
								mapLaneAnchor[lL] = fS;
						}
						for(size_t ci = 0; ci < pSeq->mvClips.size(); ++ci)
						{
							const cScriptEventClip& ex = pSeq->mvClips[ci];
							if(mmapDragOrigClips.count(ex.mlId) > 0 || IsLaneLocked(ex.mlLane)) continue;
							std::map<int, float>::const_iterator ait = mapLaneAnchor.find(ex.mlLane);
							if(ait != mapLaneAnchor.end() && ex.mfStartTime >= ait->second - 0.005f)
								mmapRippleOrigTimes[ex.mlId] = ex.mfStartTime;
						}
					}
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

	// Track hover & update native OS cursor shape (Move cursor ONLY while actively moving!)
	if(mDragMode == eDragMode_None)
	{
		mlHoverResizeLane = HitTestLaneDivider(vLocal);
		HitTestEnvelopePoint(vLocal, mlHoverEnvClipId, mlHoverEnvPtIdx);

		if(mpSet)
		{
			if(mlHoverResizeLane >= 0)
			{
				mpSet->SetSystemCursorOverride((int)iLowLevelGraphics::eSystemCursor_SizeNS);
			}
			else if(mlHoverEnvClipId >= 0)
			{
				mpSet->SetSystemCursorOverride((int)iLowLevelGraphics::eSystemCursor_Hand);
			}
			else if(vLocal.x < kLaneHeaderW)
			{
				if(vLocal.y <= kRulerH || vLocal.x <= 8.5f || vLocal.x >= kLaneHeaderW - 55.0f)
					mpSet->SetSystemCursorOverride((int)iLowLevelGraphics::eSystemCursor_Hand);
				else
				{
					int lLane = CanvasYToLane(vLocal.y);
					const cScriptEventSequence* pSeqH = GetActiveSequence();
					if(pSeqH && pSeqH->IsLaneLeader(lLane) && vLocal.x >= 9.0f && vLocal.x <= 25.0f)
						mpSet->SetSystemCursorOverride((int)iLowLevelGraphics::eSystemCursor_Hand);
				}
			}
			else if(vLocal.y <= kRulerH)
			{
				int lLH = HitTestLoopHandleOnRuler(vLocal);
				if(lLH == 1 || lLH == 2)
					mpSet->SetSystemCursorOverride((int)iLowLevelGraphics::eSystemCursor_SizeWE);
				else
					mpSet->SetSystemCursorOverride((int)iLowLevelGraphics::eSystemCursor_Hand);
			}
			else
			{
				bool bHoverResize = false;
				int lHoverClip = HitTestClip(vLocal, bHoverResize);
				if(lHoverClip >= 0 && bHoverResize)
				{
					mpSet->SetSystemCursorOverride((int)iLowLevelGraphics::eSystemCursor_SizeWE);
				}
			}
		}
		return false;
	}

	if(mpSet)
	{
		if(mDragMode == eDragMode_ResizeLane)        mpSet->SetSystemCursorOverride((int)iLowLevelGraphics::eSystemCursor_SizeNS);
		else if(mDragMode == eDragMode_ResizeClip || mDragMode == eDragMode_LoopIn || mDragMode == eDragMode_LoopOut)
			mpSet->SetSystemCursorOverride((int)iLowLevelGraphics::eSystemCursor_SizeWE);
		else if(mDragMode == eDragMode_ScrubRuler)   mpSet->SetSystemCursorOverride((int)iLowLevelGraphics::eSystemCursor_Hand);
		else if(mDragMode == eDragMode_MoveEnvPoint && !mbDragEnvUnlocked)
			mpSet->SetSystemCursorOverride((int)iLowLevelGraphics::eSystemCursor_Hand);
		else                                         mpSet->SetSystemCursorOverride((int)iLowLevelGraphics::eSystemCursor_Move);
	}

	if(mDragMode == eDragMode_MoveMarker)
	{
		if(cScriptEventSequence* pSeqM = GetActiveSequence())
		{
			if(cEventCueMarker* pMk = pSeqM->FindMarker(mlDragMarkerId))
			{
				float fNewT = SnapTime(cMath::Max(0.0f, CanvasXToTime(vLocal.x)));
				if(cMath::Abs(fNewT - pMk->mfTime) > 0.001f)
				{
					if(!mbDragChanged) { PushUndo(); mbDragChanged = true; }
					pMk->mfTime = fNewT;
				}
			}
		}
		return true;
	}
	if(mDragMode == eDragMode_LoopIn || mDragMode == eDragMode_LoopOut)
	{
		if(cScriptEventSequence* pSeqL = GetActiveSequence())
		{
			float fT = SnapTime(cMath::Max(0.0f, CanvasXToTime(vLocal.x)));
			if(mDragMode == eDragMode_LoopIn)
			{
				float fClamped = cMath::Min(fT, cMath::Max(0.0f, pSeqL->mfLoopOutTime - 0.25f));
				if(cMath::Abs(fClamped - pSeqL->mfLoopInTime) > 0.001f)
				{
					if(!mbDragChanged) { PushUndo(); mbDragChanged = true; }
					pSeqL->mfLoopInTime = fClamped;
				}
			}
			else
			{
				float fClamped = cMath::Max(fT, pSeqL->mfLoopInTime + 0.25f);
				if(cMath::Abs(fClamped - pSeqL->mfLoopOutTime) > 0.001f)
				{
					if(!mbDragChanged) { PushUndo(); mbDragChanged = true; }
					pSeqL->mfLoopOutTime = fClamped;
				}
			}
		}
		return true;
	}

	if(mDragMode == eDragMode_ResizeLane)
	{
		if(cScriptEventSequence* pSeq = GetActiveSequence())
		{
			if(mlDragResizeLane >= 0 && mlDragResizeLane < kEventTimelineLaneCount)
			{
				float fNewH = cMath::Clamp(mfDragResizeOrigH + (vLocal.y - mfDragStartMouseY), kEventMinLaneH, kEventMaxLaneH);
				if(cMath::Abs(fNewH - pSeq->mvTracks[mlDragResizeLane].mfHeight) > 0.25f)
				{
					if(!mbDragChanged) { PushUndo(); mbDragChanged = true; }
					pSeq->mvTracks[mlDragResizeLane].mfHeight = fNewH;
					UpdateTimelineScrollbars();
				}
			}
		}
		return true;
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

		// 4.5px click-drag deadzone: clicking a dot to select it NEVER accidentally nudges its value!
		if(!mbDragEnvUnlocked)
		{
			float fDx = vLocal.x - mfDragEnvPressX;
			float fDy = vLocal.y - mfDragEnvPressY;
			if(fDx * fDx + fDy * fDy < 4.5f * 4.5f)
				return true;
			mbDragEnvUnlocked = true;
		}

		bool bAltHeld = false;
		if(mpEditor && mpEditor->GetEngine() && mpEditor->GetEngine()->GetInput())
		{
			if(iKeyboard* pKB = mpEditor->GetEngine()->GetInput()->GetKeyboard())
				bAltHeld = pKB->KeyIsDown(eKey_LeftAlt) || pKB->KeyIsDown(eKey_RightAlt);
		}
		bool bSnapEnv = (mbEnvSnapEnabled && !bAltHeld);

		std::vector<sClipDrawRect> vRects;
		ComputeClipRects(vRects);
		for(size_t i = 0; i < vRects.size(); ++i)
		{
			if(vRects[i].mlClipId != pClip->mlId) continue;
			const sClipDrawRect& r = vRects[i];
			float fWTop, fWH;
			GetAudioWaveArea(r, fWTop, fWH);
			float fUsableW = cMath::Max(1.0f, r.mfW);

			float fNewV = cMath::Clamp(1.0f - (vLocal.y - (fWTop + 2.0f)) / cMath::Max(6.0f, fWH - 4.0f), 0.0f, 1.0f);
			if(bSnapEnv)
				fNewV = cMath::Clamp(floorf(fNewV * 20.0f + 0.5f) / 20.0f, 0.0f, 1.0f); // Crisp 5% value snaps!

			float fNewT = pClip->mvEnvPoints[mlDragEnvPtIdx].mfNormTime;
			if(mlDragEnvPtIdx == 0)
				fNewT = 0.0f;
			else if(mlDragEnvPtIdx == (int)pClip->mvEnvPoints.size() - 1)
				fNewT = 1.0f;
			else
			{
				float fPrevT = pClip->mvEnvPoints[mlDragEnvPtIdx - 1].mfNormTime;
				float fNextT = pClip->mvEnvPoints[mlDragEnvPtIdx + 1].mfNormTime;
				float fMargin = cMath::Min(0.015f, cMath::Max(0.0005f, (fNextT - fPrevT) * 0.45f));
				float fMinT = fPrevT + fMargin;
				float fMaxT = fNextT - fMargin;
				float fRawT = (vLocal.x - r.mfX) / fUsableW;
				if(bSnapEnv)
				{
					if(mbSnapEnabled && mfSnapStep > 0.01f && pClip->mfDuration > 0.1f)
					{
						float fAbsSec = pClip->mfStartTime + fRawT * pClip->mfDuration;
						float fSnappedSec = floorf(fAbsSec / mfSnapStep + 0.5f) * mfSnapStep;
						fRawT = (fSnappedSec - pClip->mfStartTime) / pClip->mfDuration;
					}
					else
					{
						fRawT = floorf(fRawT * 20.0f + 0.5f) / 20.0f;
					}
				}
				fNewT = cMath::Clamp(fRawT, fMinT, cMath::Max(fMinT, fMaxT));
			}

			cAudioEnvPoint& pt = pClip->mvEnvPoints[mlDragEnvPtIdx];
			if(cMath::Abs(fNewT - pt.mfNormTime) > 0.0005f || cMath::Abs(fNewV - pt.mfValue) > 0.0005f)
			{
				if(!mbDragChanged) { PushUndo(); mbDragChanged = true; }
				pt.mfNormTime = fNewT;
				pt.mfValue = fNewV;
				if(pClip->IsAudioClip())
				{
					float fPk = 1.0f, fIn = 0.0f, fOut = 0.0f;
					pClip->GetEnvelopeSummary(fPk, fIn, fOut);
					if(pClip->mType == eEventClip_PlayMusic || pClip->mType == eEventClip_PlayGuiSound)
						pClip->mfVal1 = fPk;
					if(pClip->mType == eEventClip_PlaySound)
						pClip->mfVal1 = fIn;
					if(pClip->mType == eEventClip_PlayMusic)
						pClip->mfVal3 = fIn;
				}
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
				if(IsLaneLocked(lL)) return false;
				for(size_t j = 0; j < pSeq->mvClips.size(); ++j)
				{
					const cScriptEventClip& ex = pSeq->mvClips[j];
					if(setDraggedIds.count(ex.mlId) > 0 || ex.mlLane != lL) continue;
					if(mbRippleEdit && alDL == 0 && mmapRippleOrigTimes.count(ex.mlId) > 0) continue;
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
			// Live NLE Ripple Shift for downstream clips on same lane!
			if(mbRippleEdit && !mmapRippleOrigTimes.empty())
			{
				float fRipDT = (lApplyDL == 0) ? fApplyDT : 0.0f;
				for(std::map<int, float>::const_iterator rit = mmapRippleOrigTimes.begin(); rit != mmapRippleOrigTimes.end(); ++rit)
				{
					if(cScriptEventClip* pRC = pSeq->FindClip(rit->first))
						pRC->mfStartTime = cMath::Max(0.0f, rit->second + fRipDT);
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
		if(mbRippleEdit)
		{
			for(std::map<int, float>::const_iterator rit = mmapRippleOrigTimes.begin(); rit != mmapRippleOrigTimes.end(); ++rit)
				setIgn.insert(rit->first);
		}
		float fRawEnd = cMath::Max(pClip->mfStartTime + 0.25f, pClip->mfStartTime + mfDragOrigDuration + fDeltaSec);
		float fSnappedEnd = ApplyMagneticSnap(fRawEnd, 0.0f, setIgn);
		float fDesiredDur = cMath::Max(0.25f, fSnappedEnd - pClip->mfStartTime);
		float fNewDur = mbRippleEdit
			? fDesiredDur
			: pSeq->ClampDurationToAvoidOverlap(pClip->mlLane, pClip->mfStartTime, fDesiredDur, pClip->mlId);
		if(cMath::Abs(fNewDur - pClip->mfDuration) > 0.001f)
		{
			if(!mbDragChanged) { PushUndo(); mbDragChanged = true; }
			pClip->mfDuration = fNewDur;

			// Anchor all existing automation points to their exact real-time timestamps so extending/retracting NEVER stretches them!
			if(pClip->HasAutomationCurve() && mvDragOrigEnvPoints.size() >= 2 && mfDragOrigDuration > 0.01f)
			{
				bool bSmooth = pClip->UsesSmoothEnvelope();
				auto EvalOrig = [&](float u) -> float
				{
					u = cMath::Clamp(u, 0.0f, 1.0f);
					if(u <= mvDragOrigEnvPoints.front().mfNormTime) return mvDragOrigEnvPoints.front().mfValue;
					for(size_t i = 0; i + 1 < mvDragOrigEnvPoints.size(); ++i)
					{
						const cAudioEnvPoint& a = mvDragOrigEnvPoints[i];
						const cAudioEnvPoint& b = mvDragOrigEnvPoints[i + 1];
						if(u <= b.mfNormTime || i + 2 == mvDragOrigEnvPoints.size())
						{
							float span = b.mfNormTime - a.mfNormTime;
							float f = (span > 0.0001f) ? cMath::Clamp((u - a.mfNormTime) / span, 0.0f, 1.0f) : 1.0f;
							if(bSmooth) f = f * f * (3.0f - 2.0f * f);
							return a.mfValue + (b.mfValue - a.mfValue) * f;
						}
					}
					return mvDragOrigEnvPoints.back().mfValue;
				};

				std::vector<cAudioEnvPoint> vRemapped;
				vRemapped.push_back(cAudioEnvPoint(0.0f, mvDragOrigEnvPoints.front().mfValue));
				if(fNewDur > mfDragOrigDuration + 0.0005f)
				{
					for(size_t i = 1; i < mvDragOrigEnvPoints.size(); ++i)
					{
						float fSec = mvDragOrigEnvPoints[i].mfNormTime * mfDragOrigDuration;
						float fNewN = cMath::Clamp(fSec / fNewDur, 0.001f, 0.999f);
						if(i + 1 == mvDragOrigEnvPoints.size() && vRemapped.size() >= 2 &&
						   cMath::Abs(mvDragOrigEnvPoints[i].mfValue - vRemapped.back().mfValue) < 0.001f)
							continue;
						vRemapped.push_back(cAudioEnvPoint(fNewN, mvDragOrigEnvPoints[i].mfValue));
					}
					vRemapped.push_back(cAudioEnvPoint(1.0f, mvDragOrigEnvPoints.back().mfValue));
				}
				else if(fNewDur < mfDragOrigDuration - 0.0005f)
				{
					for(size_t i = 1; i + 1 < mvDragOrigEnvPoints.size(); ++i)
					{
						float fSec = mvDragOrigEnvPoints[i].mfNormTime * mfDragOrigDuration;
						if(fSec < fNewDur - 0.02f)
							vRemapped.push_back(cAudioEnvPoint(cMath::Clamp(fSec / fNewDur, 0.001f, 0.995f), mvDragOrigEnvPoints[i].mfValue));
					}
					vRemapped.push_back(cAudioEnvPoint(1.0f, EvalOrig(fNewDur / mfDragOrigDuration)));
				}
				else
				{
					vRemapped = mvDragOrigEnvPoints;
				}
				if(vRemapped.size() >= 2)
					pClip->mvEnvPoints = vRemapped;
			}

			if(mbRippleEdit && !mmapRippleOrigTimes.empty())
			{
				float fDeltaDur = fNewDur - mfDragOrigDuration;
				for(std::map<int, float>::const_iterator rit = mmapRippleOrigTimes.begin(); rit != mmapRippleOrigTimes.end(); ++rit)
				{
					if(cScriptEventClip* pRC = pSeq->FindClip(rit->first))
						pRC->mfStartTime = cMath::Max(pClip->mfStartTime + fNewDur, rit->second + fDeltaDur);
				}
			}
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
	bool bRefreshInsp = (mDragMode == eDragMode_MoveEnvPoint || mDragMode == eDragMode_ResizeClip);
	bool bNotify = mbDragChanged;
	mDragMode = eDragMode_None;
	mlDragClipId = -1;
	mlDragMarkerId = -1;
	mlDragEnvPtIdx = -1;
	mlDragResizeLane = -1;
	mfMagneticSnapLineTime = -1.0f;
	mmapDragOrigClips.clear();
	mmapRippleOrigTimes.clear();
	mvDragOrigEnvPoints.clear();
	mbDragChanged = false;
	if(bNotify)
	{
		if(bRefreshInsp) SyncClipInspectorUI();
		NotifyProjectModified();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, Timeline_MouseUp);

bool cScriptEventWorkspace::Timeline_MouseDoubleClick(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpTimelineCanvas == NULL || !(aData.mlVal & eGuiMouseButton_Left)) return false;
	cVector3f vPos = mpTimelineCanvas->GetGlobalPosition();
	cVector2f vLocal(aData.mvPos.x - vPos.x, aData.mvPos.y - vPos.y);

	// Double-click Cue Marker on ruler -> inline Rename Marker!
	if(vLocal.y <= kRulerH && vLocal.x >= kLaneHeaderW)
	{
		int lHitMk = HitTestMarkerOnRuler(vLocal);
		if(lHitMk >= 0)
		{
			BeginMarkerRename(lHitMk);
			return true;
		}
	}

	// Double-click track bottom divider -> reset track height back to default 48px!
	int lDivLane = HitTestLaneDivider(vLocal);
	if(lDivLane >= 0)
	{
		if(cScriptEventSequence* pSeq = GetActiveSequence())
		{
			if(cMath::Abs(pSeq->mvTracks[lDivLane].mfHeight - kEventDefaultLaneH) > 0.25f)
			{
				PushUndo();
				pSeq->mvTracks[lDivLane].mfHeight = kEventDefaultLaneH;
				UpdateTimelineScrollbars();
				NotifyProjectModified();
			}
		}
		return true;
	}

	// Double-click track header -> inline Rename Track!
	if(vLocal.x > 8.5f && vLocal.x < kLaneHeaderW - 56.0f && vLocal.y > kRulerH)
	{
		int lLane = CanvasYToLane(vLocal.y);
		BeginTrackRename(lLane);
		return true;
	}

	return false;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, Timeline_MouseDoubleClick);

bool cScriptEventWorkspace::TrackRename_Enter(iWidget* apWidget, const cGuiMessageData& aData)
{
	CommitTrackRename(true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, TrackRename_Enter);

bool cScriptEventWorkspace::TrackRename_LostFocus(iWidget* apWidget, const cGuiMessageData& aData)
{
	CommitTrackRename(true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, TrackRename_LostFocus);

bool cScriptEventWorkspace::TrackRename_KeyPress(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mKeyPress.mKey == eKey_Escape)
	{
		CommitTrackRename(false);
		return true;
	}
	return false;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, TrackRename_KeyPress);

bool cScriptEventWorkspace::TrackColor_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq == NULL || mlColorPickLane < 0 || mlColorPickLane >= kEventTimelineLaneCount) return true;

	PushUndo();
	mTrackPickerColor.a = 1.0f;
	if(msetSelectedLanes.count(mlColorPickLane) > 0 && msetSelectedLanes.size() > 1)
	{
		for(std::set<int>::const_iterator it = msetSelectedLanes.begin(); it != msetSelectedLanes.end(); ++it)
		{
			if(*it >= 0 && *it < kEventTimelineLaneCount)
			{
				pSeq->mvTracks[*it].mbHasColor = true;
				pSeq->mvTracks[*it].mColor = mTrackPickerColor;
			}
		}
	}
	else
	{
		pSeq->mvTracks[mlColorPickLane].mbHasColor = true;
		pSeq->mvTracks[mlColorPickLane].mColor = mTrackPickerColor;
	}
	NotifyProjectModified();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, TrackColor_Callback);

bool cScriptEventWorkspace::Timeline_KeyPress(iWidget* apWidget, const cGuiMessageData& aData)
{
	iWidget* pFoc = mpSet ? mpSet->GetFocusedWidget() : NULL;
	if(pFoc && pFoc != apWidget && pFoc->GetType() == eWidgetType_TextBox)
		return false;

	const cKeyPress& kp = aData.mKeyPress;
	bool bCtrl  = (kp.mlModifier & eKeyModifier_Ctrl) != 0;
	bool bShift = (kp.mlModifier & eKeyModifier_Shift) != 0;
	const cEditorKeybindings& kb = cEditorKeybindings::Get();

	// Automation Clip Point Copy (Ctrl+C), Paste (Ctrl+V), Fine Adjust (Up/Down), & Delete!
	if(mlSelectedEnvClipId >= 0 && mlSelectedEnvPtIdx >= 0)
	{
		if(bCtrl && kp.mKey == eKey_C)
		{
			CopySelectedEnvPointValue();
			return true;
		}
		if(bCtrl && kp.mKey == eKey_V)
		{
			PasteCopiedEnvPointValue();
			return true;
		}
		if(kp.mKey == eKey_Up || kp.mKey == eKey_Down)
		{
			if(cScriptEventSequence* pSeq = GetActiveSequence())
			{
				if(cScriptEventClip* pClip = pSeq->FindClip(mlSelectedEnvClipId))
				{
					if(pClip->HasAutomationCurve() && mlSelectedEnvPtIdx < (int)pClip->mvEnvPoints.size())
					{
						float fStep = bShift ? 0.05f : 0.02f;
						float fDelta = (kp.mKey == eKey_Up) ? fStep : -fStep;
						PushUndo();
						pClip->mvEnvPoints[mlSelectedEnvPtIdx].mfValue =
							cMath::Clamp(pClip->mvEnvPoints[mlSelectedEnvPtIdx].mfValue + fDelta, 0.0f, 1.0f);
						if(pClip->IsAudioClip())
						{
							float fPk = 1.0f, fIn = 0.0f, fOut = 0.0f;
							pClip->GetEnvelopeSummary(fPk, fIn, fOut);
							if(pClip->mType == eEventClip_PlayMusic || pClip->mType == eEventClip_PlayGuiSound)
								pClip->mfVal1 = fPk;
						}
						SyncClipInspectorUI();
						NotifyProjectModified();
						return true;
					}
				}
			}
		}
		if(kb.Matches(eKeyAct_Event_Delete, kp) || kp.mKey == eKey_BackSpace)
		{
			if(cScriptEventSequence* pSeq = GetActiveSequence())
			{
				if(cScriptEventClip* pClip = pSeq->FindClip(mlSelectedEnvClipId))
				{
					if(IsLaneLocked(pClip->mlLane))
					{
						ShowToast("Track is locked (Alt+L to unlock)");
						return true;
					}
					if(pClip->HasAutomationCurve() && mlSelectedEnvPtIdx > 0 &&
					   mlSelectedEnvPtIdx < (int)pClip->mvEnvPoints.size() - 1 && pClip->mvEnvPoints.size() > 2)
					{
						PushUndo();
						pClip->mvEnvPoints.erase(pClip->mvEnvPoints.begin() + mlSelectedEnvPtIdx);
						mlSelectedEnvClipId = -1;
						mlSelectedEnvPtIdx = -1;
						SyncClipInspectorUI();
						NotifyProjectModified();
						return true;
					}
				}
			}
		}
	}

	// Ctrl+S saves script & syncs subtitles directly from Event Creator!
	if(bCtrl && kp.mKey == eKey_S)
	{
		if(mpOwner) mpOwner->TriggerSave();
		return true;
	}

	// Track Subtracking / Grouping shortcuts: Ctrl+G (Group) & Ctrl+Shift+G (Ungroup)!
	if(bCtrl && kp.mKey == eKey_G)
	{
		if(bShift) UngroupSelectedLanes();
		else       GroupSelectedLanes();
		return true;
	}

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
	if(kb.Matches(eKeyAct_Event_AddMarker, kp))
	{
		AddMarkerAtPlayhead();
		return true;
	}
	if(kb.Matches(eKeyAct_Event_PrevMarker, kp))
	{
		JumpToAdjacentMarker(-1);
		return true;
	}
	if(kb.Matches(eKeyAct_Event_NextMarker, kp))
	{
		JumpToAdjacentMarker(+1);
		return true;
	}
	if(kb.Matches(eKeyAct_Event_SetLoopIn, kp))
	{
		SetLoopRegionBound(false);
		return true;
	}
	if(kb.Matches(eKeyAct_Event_SetLoopOut, kp))
	{
		SetLoopRegionBound(true);
		return true;
	}
	if(kb.Matches(eKeyAct_Event_ToggleRipple, kp))
	{
		mbRippleEdit = !mbRippleEdit;
		ShowToast(mbRippleEdit ? "Ripple Edit Mode: ON" : "Ripple Edit Mode: OFF");
		return true;
	}
	if(kb.Matches(eKeyAct_Event_LinkClips, kp))
	{
		ToggleLinkSelectedClips();
		return true;
	}
	if(kb.Matches(eKeyAct_Event_SoloTrack, kp))
	{
		ToggleSoloActiveLane();
		return true;
	}
	if(kb.Matches(eKeyAct_Event_LockTrack, kp))
	{
		ToggleLockActiveLane();
		return true;
	}
	if(kb.Matches(eKeyAct_Event_TimeStretch, kp))
	{
		OpenTimeStretchDialog();
		return true;
	}
	if(kb.Matches(eKeyAct_Event_SaveSnippet, kp))
	{
		SaveSelectionAsSnippet();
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
	// Refresh layout when dynamic inspector fields depend on a flag or preset dropdown
	if(apWidget == mpChkFlag1 || apWidget == mpCmbLookTarget)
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

	if(pClip->mType == eEventClip_PlaySound || pClip->mType == eEventClip_PlayGuiSound || pClip->mType == eEventClip_OverlayFlash)
	{
		sStart = sWorkDir + _W("sounds/");
		sCat = _W("Sound Entities (*.snt)");
		sFilter = _W("*.snt");
	}
	else if(pClip->mType == eEventClip_PlayMusic || pClip->mType == eEventClip_VoiceLine || pClip->mType == eEventClip_MapFinale)
	{
		sStart = (pClip->mType == eEventClip_VoiceLine) ? (sWorkDir + _W("sounds/")) : (sWorkDir + _W("music/"));
		sCat = _W("Audio (*.ogg;*.wav)");
		sFilter = _W("*.ogg;*.wav");
	}
	else if(pClip->mType == eEventClip_Particle)
	{
		sStart = sWorkDir + _W("particles/");
		sCat = _W("Particles (*.ps)");
		sFilter = _W("*.ps");
	}
	else if(pClip->mType == eEventClip_OverlayMask)
	{
		sStart = sWorkDir + _W("graphics/");
		sCat = _W("Overlay Images (*.png;*.tga;*.dds)");
		sFilter = _W("*.png;*.tga;*.dds");
	}

	if(!cPlatform::FolderExists(sStart)) sStart = sWorkDir;
	cGuiPopUpFilePicker* pPicker = mpSet->CreatePopUpLoadFilePicker(mvPickerFiles, false, sStart, false, this, kGuiCallback(InspectorBrowse_Callback));
	if(pPicker)
	{
		if(pClip->mType == eEventClip_PlaySound || pClip->mType == eEventClip_PlayGuiSound || pClip->mType == eEventClip_OverlayFlash)
		{
			int lAllSnd = pPicker->AddCategory(_W("Sounds"), _W("*.snt"));
			pPicker->AddFilter(lAllSnd, _W("*.ogg"));
			pPicker->AddFilter(lAllSnd, _W("*.wav"));
			pPicker->AddCategory(_W("Sound Entities"), _W("*.snt"));
			pPicker->AddCategory(_W("All Files"), _W("*.*"));
		}
		else if(pClip->mType == eEventClip_PlayMusic || pClip->mType == eEventClip_VoiceLine || pClip->mType == eEventClip_MapFinale)
		{
			int lAud = pPicker->AddCategory(_W("Audio"), _W("*.ogg"));
			pPicker->AddFilter(lAud, _W("*.wav"));
			pPicker->AddCategory(_W("All Files"), _W("*.*"));
		}
		else if(pClip->mType == eEventClip_OverlayMask)
		{
			int lImg = pPicker->AddCategory(_W("Overlay Images"), _W("*.png"));
			pPicker->AddFilter(lImg, _W("*.tga"));
			pPicker->AddFilter(lImg, _W("*.dds"));
			pPicker->AddCategory(_W("All Files"), _W("*.*"));
		}
		else
		{
			pPicker->AddCategory(sCat, sFilter);
			pPicker->AddCategory(_W("All Files"), _W("*.*"));
		}
	}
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
	if(pClip->mType == eEventClip_OverlayMask)
		pClip->msFile = cString::To8Char(sPicked);
	else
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

bool cScriptEventWorkspace::BtnExportOverlayPack_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	ExportFcOverlayPack();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, BtnExportOverlayPack_Pressed);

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

	cScriptEventSequence* pSeq = GetActiveSequence();
	if(pSeq == NULL) return true;

	// Filter out clips on locked tracks and collect per-lane individual intervals for accurate multi-gap Ripple Delete!
	std::set<int> setDeleteIds;
	struct sRippleInterval { float mfStart; float mfEnd; };
	std::map<int, std::vector<sRippleInterval> > mapLaneGaps;

	for(std::set<int>::iterator it = setIds.begin(); it != setIds.end(); ++it)
	{
		const cScriptEventClip* pC = pSeq->FindClip(*it);
		if(pC == NULL || IsLaneLocked(pC->mlLane)) continue;
		setDeleteIds.insert(*it);

		if(mbRippleEdit)
		{
			sRippleInterval iv;
			iv.mfStart = pC->mfStartTime;
			iv.mfEnd   = iv.mfStart + cScriptEventSequence::GetCollisionDuration(*pC);
			mapLaneGaps[pC->mlLane].push_back(iv);
		}
	}

	if(setDeleteIds.empty())
	{
		ShowToast("Track is locked (Alt+L to unlock)");
		return true;
	}

	StopAllPreviewAudio();
	PushUndo();
	for(std::set<int>::iterator it = setDeleteIds.begin(); it != setDeleteIds.end(); ++it)
		mProject.RemoveClip(mlActiveSeqIdx, *it);

	// Ripple Delete: collapse each deleted clip's gap right-to-left so surviving clips in between stay intact!
	if(mbRippleEdit && !mapLaneGaps.empty())
	{
		std::set<int> emptyIgn;
		for(std::map<int, std::vector<sRippleInterval> >::iterator git = mapLaneGaps.begin(); git != mapLaneGaps.end(); ++git)
		{
			std::vector<sRippleInterval>& vGaps = git->second;
			std::sort(vGaps.begin(), vGaps.end(), [](const sRippleInterval& a, const sRippleInterval& b)
			{
				return a.mfStart > b.mfStart; // Right-to-left!
			});
			for(size_t k = 0; k < vGaps.size(); ++k)
			{
				float fSpan = vGaps[k].mfEnd - vGaps[k].mfStart;
				if(fSpan > 0.01f)
					ApplyRippleShiftAfter(git->first, vGaps[k].mfStart, -fSpan, emptyIgn);
			}
		}
		if(cScriptEventSequence* pSeqPost = GetActiveSequence())
			pSeqPost->RecalcLength();
	}

	mlSelectedClipId = -1;
	msetSelectedClipIds.clear();
	SyncClipInspectorUI();
	NotifyProjectModified();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEventWorkspace, BtnDelClip_Pressed);
