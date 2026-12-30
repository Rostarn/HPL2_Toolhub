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

#include "ProjectMainMenuDesigner.h"
#include "ProjectFullConversionPanel.h"
#include "ToolhubTheme.h"
#include "../common/EditorBaseClasses.h"
#include "impl/tinyXML/tinyxml.h"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace
{
	static const float kToolbarH = 38.0f;

	static int SnapIntMM(int v, int step, int lo, int hi)
	{
		if(step <= 1) return cMath::Clamp(v, lo, hi);
		int s = ((v + (v >= 0 ? step / 2 : -step / 2)) / step) * step;
		return cMath::Clamp(s, lo, hi);
	}

	static void CreateDirRecursiveMM(const tWString& asDir)
	{
		tWString sClean = cString::ReplaceCharToW(asDir, _W("\\"), _W("/"));
		tWString sCur;
		size_t pos = 0;
		if(!sClean.empty() && sClean[0] == _W('/')) { sCur = _W("/"); pos = 1; }
		while(pos < sClean.size())
		{
			size_t slash = sClean.find(_W('/'), pos);
			tWString part = (slash == tWString::npos) ? sClean.substr(pos) : sClean.substr(pos, slash - pos);
			if(!part.empty())
			{
				if(!sCur.empty() && sCur[sCur.size() - 1] != _W('/')) sCur += _W("/");
				sCur += part;
				if(!cPlatform::FolderExists(sCur)) cPlatform::CreateFolder(sCur);
			}
			if(slash == tWString::npos) break;
			pos = slash + 1;
		}
	}

	static void WriteVec2MM(TiXmlElement* apEl, const char* asAttr, const cVector2f& av)
	{
		if(apEl == NULL) return;
		char buf[64];
		snprintf(buf, sizeof(buf), "%.3f %.3f", av.x, av.y);
		apEl->SetAttribute(asAttr, buf);
	}

	static void WriteFloatMM(TiXmlElement* apEl, const char* asAttr, float af)
	{
		if(apEl == NULL) return;
		char buf[32];
		snprintf(buf, sizeof(buf), "%.2f", af);
		apEl->SetAttribute(asAttr, buf);
	}
}

//--------------------------------------------------------------------

void cProjectMainMenuDesigner::sMainMenuData::SetDefaults()
{
	msBGScene     = "menu_bg.map";
	msMenuLogo    = "menu_logo.tga";
	msTopMenuFont = "menu.fnt";
	msMusic       = "00_rainy_hall.ogg";
	msZoomSound   = "ui_zoom.snt";

	mvLogoRelPos       = cVector2f(0.05f, 0.05f);
	mvLogoRelSize      = cVector2f(0.25f, 0.25f);
	mvMenuRelPos       = cVector2f(0.50f, 0.48f);
	mvMenuRelPosInGame = cVector2f(0.50f, 0.42f);
	mvMenuFontRelSize  = cVector2f(0.045f, 0.045f);

	mfBgCamFov       = 70.0f;
	mfBgCamZoomedFov = 55.0f;
	mfFadeInTime     = 1.0f;
	mfFadeOutFast    = 0.5f;
	mfFadeOutSlow    = 2.0f;
	mfTopFadeIn      = 0.5f;
	mfTopFadeOut     = 0.5f;
}

//--------------------------------------------------------------------

cProjectMainMenuDesigner::cProjectMainMenuDesigner(cProjectFullConversionPanel* apFcOwner, cProjectOverviewWindow* apProjOwner,
												   iEditorBase* apEditor, cGuiSet* apSet, iWidget* apParent)
{
	mpFcOwner = apFcOwner;
	mpProjOwner = apProjOwner;
	mpEditor = apEditor;
	mpSet = apSet;
	mpParent = apParent;

	mpWhiteGfx = NULL;
	mpTexLogo = NULL;
	mpPreviewFont = NULL;
	mbHasFC = false;
	mbSyncing = false;

	mData.SetDefaults();
	mbInGamePauseMode = false;
	mbShowGuides = true;
	mSelectedEl = eMenuEl_Logo;
	mbDragging = false;
	mvDragGrabOffset = 0;

	mlActiveWheelDrag = -1;
	mfWheelDragStartX = 0.0f;
	mlWheelDragStartVal = 0;
	mlActiveBrowseTarget = 0;

	mpRoot = NULL;
	mpCanvasCard = mpCanvasToolbar = mpCanvasToolbarDiv = mpCanvasViewport = NULL;
	mpBtnModeTitle = mpBtnModePause = mpBtnReset = NULL;
	mpChkGuides = NULL;
	mpLblCanvasHint = NULL;

	mpInspectorCol = NULL;
	mpCardScene = mpCardLogo = mpCardButtons = NULL;
	mpLblCardScene = mpLblCardLogo = mpLblCardButtons = mpLblCamTip = NULL;
	mpTxtBgScene = mpTxtLogo = mpTxtFont = mpTxtMusic = mpTxtZoomSnd = NULL;
	mpBtnBrowseMap = mpBtnOpenMap = mpBtnSwapLogo = mpBtnStockLogo = NULL;
	mpBtnBrowseFont = mpBtnBrowseMusic = mpBtnTestMusic = mpBtnPauseMusic = mpBtnBrowseZoom = mpBtnTestZoom = NULL;
	mfPreviewVolume = 0.75f;
	mbModified = false;
	mbMusicPlaying = false;
	mbMusicPaused = false;
	mpZoomSndEntry = NULL;
	mlZoomSndId = -1;
}

cProjectMainMenuDesigner::~cProjectMainMenuDesigner()
{
	StopAllAuditionAudio();
	DestroyPreviewAssets();
	if(mpWhiteGfx && mpSet && mpSet->GetGui())
	{
		mpSet->GetGui()->DestroyGfx(mpWhiteGfx);
		mpWhiteGfx = NULL;
	}
}

//--------------------------------------------------------------------

void cProjectMainMenuDesigner::InitLayout()
{
	if(mpSet == NULL || mpParent == NULL) return;
	mpWhiteGfx = mpSet->GetGui()->CreateGfxFilledRect(cColor(1, 1, 1, 1), eGuiMaterial_Alpha);

	cEngine* pEng = mpEditor->GetEngine();
	auto SetBtnIcon = [pEng](cWidgetButton* apBtn, const char* asIcon, float afSz = 12.0f)
	{
		if(apBtn == NULL) return;
		if(cGuiGfxElement* pGfx = cToolhubTheme::LoadHiDpiIcon(pEng, asIcon, cVector2f(afSz, afSz)))
			apBtn->SetImage(pGfx, false);
	};

	auto MakeCard = [&](iWidget* apPar, const tWString& asTitle, cWidgetLabel*& apOutTitle) -> cWidgetFrame*
	{
		cWidgetFrame* pCard = mpSet->CreateWidgetFrame(cVector3f(0, 0, 1.0f), cVector2f(348, 150), true, apPar);
		pCard->SetDrawBackground(true);
		mvThemedCards.push_back(pCard);

		apOutTitle = mpSet->CreateWidgetLabel(cVector3f(12.0f, 7.0f, 1.0f), cVector2f(324.0f, 16.0f), asTitle, pCard);
		apOutTitle->SetDefaultFontSize(cVector2f(11.0f, 11.0f));
		mvThemedTitles.push_back(apOutTitle);

		cWidgetFrame* pDiv = mpSet->CreateWidgetFrame(cVector3f(12.0f, 25.0f, 1.0f), cVector2f(324.0f, 1.0f), false, pCard);
		pDiv->SetDrawBackground(true);
		mvThemedDividers.push_back(pDiv);
		return pCard;
	};

	auto MakeScrubWheel = [&](eWheelId aId, iWidget* apCard, float x, float y, float w, float h,
							  const tWString& asLbl, const tWString& asSuf, int alMin, int alMax, int alStep, const tWString& asTip)
	{
		sScrubWheel& wh = mvWheels[aId];
		wh.msLabel  = asLbl;
		wh.msSuffix = asSuf;
		wh.mlMin    = alMin;
		wh.mlMax    = alMax;
		wh.mlStep   = alStep;
		wh.mlValue  = alMin;
		wh.mfTickPhase = 0.0f;
		wh.mbHovered = false;

		wh.mpFrame = mpSet->CreateWidgetFrame(cVector3f(x, y, 1.2f), cVector2f(w, h), false, apCard);
		wh.mpFrame->SetDrawBackground(false);
		wh.mpFrame->SetUserValue((int)aId);
		wh.mpFrame->SetToolTip(asTip);
		wh.mpFrame->SetToolTipEnabled(true);
		wh.mpFrame->AddCallback(eGuiMessage_OnDraw,     this, kGuiCallback(Wheel_OnDraw));
		wh.mpFrame->AddCallback(eGuiMessage_MouseDown,  this, kGuiCallback(Wheel_MouseDown));
		wh.mpFrame->AddCallback(eGuiMessage_MouseMove,  this, kGuiCallback(Wheel_MouseMove));
		wh.mpFrame->AddCallback(eGuiMessage_MouseUp,    this, kGuiCallback(Wheel_MouseUp));
		wh.mpFrame->AddCallback(eGuiMessage_MouseEnter, this, kGuiCallback(Wheel_MouseEnter));
		wh.mpFrame->AddCallback(eGuiMessage_MouseLeave, this, kGuiCallback(Wheel_MouseLeave));
	};

	mpRoot = mpSet->CreateWidgetFrame(cVector3f(0, 0, 1.0f), cVector2f(800, 520), false, mpParent);
	mpRoot->SetDrawBackground(false);

	// ================================================================
	// LEFT: Interactive 16:9 Main Menu Canvas Card
	// ================================================================
	mpCanvasCard = mpSet->CreateWidgetFrame(cVector3f(12, 12, 1.0f), cVector2f(460, 480), true, mpRoot);
	mpCanvasCard->SetDrawBackground(true);
	mvThemedCards.push_back(mpCanvasCard);

	mpCanvasToolbar = mpSet->CreateWidgetFrame(cVector3f(0, 0, 2.0f), cVector2f(460, kToolbarH), false, mpCanvasCard);
	mpCanvasToolbar->SetDrawBackground(true);

	mpCanvasToolbarDiv = mpSet->CreateWidgetFrame(cVector3f(0, kToolbarH - 1.0f, 3.0f), cVector2f(460, 1.0f), false, mpCanvasToolbar);
	mpCanvasToolbarDiv->SetDrawBackground(true);
	mvThemedDividers.push_back(mpCanvasToolbarDiv);

	mpBtnModeTitle = mpSet->CreateWidgetButton(cVector3f(8.0f, 7.0f, 1.0f), cVector2f(96.0f, 23.0f), _W("Title Screen"), mpCanvasToolbar, true);
	mpBtnModeTitle->SetUserValue(0);
	mpBtnModeTitle->SetPressed(true, false);
	mpBtnModeTitle->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ModeBtn_Pressed));

	mpBtnModePause = mpSet->CreateWidgetButton(cVector3f(108.0f, 7.0f, 1.0f), cVector2f(104.0f, 23.0f), _W("In-Game Pause"), mpCanvasToolbar, true);
	mpBtnModePause->SetUserValue(1);
	mpBtnModePause->SetPressed(false, false);
	mpBtnModePause->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ModeBtn_Pressed));

	mpChkGuides = mpSet->CreateWidgetCheckBox(cVector3f(222.0f, 10.0f, 1.0f), cVector2f(78.0f, 18.0f), _W("Guides"), mpCanvasToolbar);
	mpChkGuides->SetChecked(true, false);
	mpChkGuides->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(GuidesChk_Changed));

	mpBtnReset = mpSet->CreateWidgetButton(cVector3f(380.0f, 7.0f, 1.0f), cVector2f(64.0f, 23.0f), _W("Reset"), mpCanvasToolbar);
	SetBtnIcon(mpBtnReset, "ui_reload", 11.0f);
	mpBtnReset->SetToolTip(_W("Reset Main Menu layout & timings to Amnesia defaults"));
	mpBtnReset->SetToolTipEnabled(true);
	mpBtnReset->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnReset_Pressed));

	mpCanvasViewport = mpSet->CreateWidgetFrame(cVector3f(1, kToolbarH, 1.0f), cVector2f(458, 410), false, mpCanvasCard);
	mpCanvasViewport->SetDrawBackground(true);
	mpCanvasViewport->AddCallback(eGuiMessage_OnDraw,    this, kGuiCallback(Canvas_OnDraw));
	mpCanvasViewport->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(Canvas_MouseDown));
	mpCanvasViewport->AddCallback(eGuiMessage_MouseMove, this, kGuiCallback(Canvas_MouseMove));
	mpCanvasViewport->AddCallback(eGuiMessage_MouseUp,   this, kGuiCallback(Canvas_MouseUp));

	mpLblCanvasHint = mpSet->CreateWidgetLabel(cVector3f(10.0f, 452.0f, 2.0f), cVector2f(440.0f, 16.0f),
		_W("Drag the Top Logo or Menu Buttons directly on the screen. Stock Amnesia draws menu text white & hover gold."),
		mpCanvasCard);
	mpLblCanvasHint->SetDefaultFontSize(cVector2f(9.6f, 9.6f));
	mvThemedMuted.push_back(mpLblCanvasHint);

	// ================================================================
	// RIGHT: 3 Studio Inspector Cards
	// ================================================================
	mpInspectorCol = mpSet->CreateWidgetFrame(cVector3f(480, 12, 1.0f), cVector2f(348, 480), false, mpRoot);
	mpInspectorCol->SetDrawBackground(false);

	// ---- Card 1: Background Scene & Camera ----
	mpCardScene = MakeCard(mpInspectorCol, _W("BACKGROUND MAP SCENE & CAMERA"), mpLblCardScene);

	cWidgetLabel* pL = mpSet->CreateWidgetLabel(cVector3f(12.0f, 34.0f, 1.0f), cVector2f(58.0f, 16.0f), _W("BG Map:"), mpCardScene);
	pL->SetDefaultFontSize(cVector2f(10.5f, 10.5f));
	mvThemedLabels.push_back(pL);

	mpTxtBgScene = mpSet->CreateWidgetTextBox(cVector3f(72.0f, 31.0f, 1.0f), cVector2f(142.0f, 22.0f), _W("menu_bg.map"), mpCardScene);
	mpTxtBgScene->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(Field_Changed));

	mpBtnBrowseMap = mpSet->CreateWidgetButton(cVector3f(218.0f, 31.0f, 1.0f), cVector2f(54.0f, 22.0f), _W("Pick..."), mpCardScene);
	mpBtnBrowseMap->SetUserValue(0);
	mpBtnBrowseMap->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BrowseBtn_Pressed));

	mpBtnOpenMap = mpSet->CreateWidgetButton(cVector3f(276.0f, 31.0f, 1.0f), cVector2f(60.0f, 22.0f), _W("Edit"), mpCardScene);
	SetBtnIcon(mpBtnOpenMap, "ui_open", 10.0f);
	mpBtnOpenMap->SetToolTip(_W("Open this background .map directly in the Level Editor tab to position 'CameraPos'"));
	mpBtnOpenMap->SetToolTipEnabled(true);
	mpBtnOpenMap->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnOpenMap_Pressed));

	MakeScrubWheel(eMW_CamFov,  mpCardScene,  12.0f, 59.0f, 158.0f, 38.0f, _W("Camera FOV"), _W(" deg"), 35, 115, 1, _W("Main menu 3D background camera FOV (BGCamera_FOV)"));
	MakeScrubWheel(eMW_ZoomFov, mpCardScene, 178.0f, 59.0f, 158.0f, 38.0f, _W("Zoom FOV"),   _W(" deg"), 20, 100, 1, _W("Camera FOV when clicking a sub-menu window (BGCamera_ZoomedFOV)"));

	mpLblCamTip = mpSet->CreateWidgetLabel(cVector3f(12.0f, 101.0f, 1.0f), cVector2f(324.0f, 16.0f),
		_W("Tip: Add a PlayerStart named 'CameraPos' inside the BG map."), mpCardScene);
	mpLblCamTip->SetDefaultFontSize(cVector2f(9.5f, 9.5f));
	mvThemedMuted.push_back(mpLblCamTip);

	// ---- Card 2: Top Logo Area ----
	mpCardLogo = MakeCard(mpInspectorCol, _W("TOP LOGO AREA  (512x128 / 512x256 REC.)"), mpLblCardLogo);

	mpTxtLogo = mpSet->CreateWidgetTextBox(cVector3f(12.0f, 32.0f, 1.0f), cVector2f(152.0f, 22.0f), _W("menu_logo.tga"), mpCardLogo);
	mpTxtLogo->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(Field_Changed));

	mpBtnSwapLogo = mpSet->CreateWidgetButton(cVector3f(168.0f, 32.0f, 1.0f), cVector2f(108.0f, 22.0f), _W("Swap .tga/.dds"), mpCardLogo);
	SetBtnIcon(mpBtnSwapLogo, "ui_open", 10.0f);
	mpBtnSwapLogo->SetUserValue(1);
	mpBtnSwapLogo->SetToolTip(_W("Pick a custom logo (.tga/.dds/.png) — recommended 512x128 or 512x256 with alpha transparency"));
	mpBtnSwapLogo->SetToolTipEnabled(true);
	mpBtnSwapLogo->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BrowseBtn_Pressed));

	mpBtnStockLogo = mpSet->CreateWidgetButton(cVector3f(280.0f, 32.0f, 1.0f), cVector2f(56.0f, 22.0f), _W("Stock"), mpCardLogo);
	mpBtnStockLogo->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnStockLogo_Pressed));

	MakeScrubWheel(eMW_LogoX, mpCardLogo,  12.0f, 60.0f, 104.0f, 38.0f, _W("Logo X"), _W("%"), 0, 100, 1, _W("Horizontal center of Top Logo (% of screen width; 50% = dead center)"));
	MakeScrubWheel(eMW_LogoY, mpCardLogo, 122.0f, 60.0f, 104.0f, 38.0f, _W("Logo Y"), _W("%"), 0, 100, 1, _W("Vertical center of Top Logo (% of screen height; 50% = dead center)"));
	MakeScrubWheel(eMW_LogoH, mpCardLogo, 232.0f, 60.0f, 104.0f, 38.0f, _W("Logo H"), _W("%"), 5, 50, 1, _W("Logo height (% of screen height; scales around center)"));

	// ---- Card 3: Menu Buttons, Fonts & Audio ----
	mpCardButtons = MakeCard(mpInspectorCol, _W("BUTTONS, FONT, MUSIC & FADES"), mpLblCardButtons);

	pL = mpSet->CreateWidgetLabel(cVector3f(12.0f, 34.0f, 1.0f), cVector2f(54.0f, 16.0f), _W("Font:"), mpCardButtons);
	pL->SetDefaultFontSize(cVector2f(10.5f, 10.5f));
	mvThemedLabels.push_back(pL);

	mpTxtFont = mpSet->CreateWidgetTextBox(cVector3f(68.0f, 31.0f, 1.0f), cVector2f(198.0f, 22.0f), _W("menu.fnt"), mpCardButtons);
	mpTxtFont->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(Field_Changed));

	mpBtnBrowseFont = mpSet->CreateWidgetButton(cVector3f(270.0f, 31.0f, 1.0f), cVector2f(66.0f, 22.0f), _W("Pick .fnt"), mpCardButtons);
	mpBtnBrowseFont->SetUserValue(2);
	mpBtnBrowseFont->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BrowseBtn_Pressed));

	MakeScrubWheel(eMW_MenuX,   mpCardButtons,  12.0f, 58.0f, 104.0f, 38.0f, _W("Btn X"),   _W("%"),  5, 95, 1, _W("Menu buttons horizontal center (% of screen width; 50% = center)"));
	MakeScrubWheel(eMW_MenuY,   mpCardButtons, 122.0f, 58.0f, 104.0f, 38.0f, _W("Btn Y"),   _W("%"),  5, 95, 1, _W("Menu buttons vertical center (% of screen height; 50% = center)"));
	MakeScrubWheel(eMW_FontPct, mpCardButtons, 232.0f, 58.0f, 104.0f, 38.0f, _W("Btn Sz"),  _W("%"),  2, 12, 1, _W("Button font size (% of screen height; default 5%)"));

	pL = mpSet->CreateWidgetLabel(cVector3f(12.0f, 105.0f, 1.0f), cVector2f(54.0f, 16.0f), _W("Music:"), mpCardButtons);
	pL->SetDefaultFontSize(cVector2f(10.5f, 10.5f));
	mvThemedLabels.push_back(pL);

	mpTxtMusic = mpSet->CreateWidgetTextBox(cVector3f(68.0f, 102.0f, 1.0f), cVector2f(130.0f, 22.0f), _W("00_rainy_hall.ogg"), mpCardButtons);
	mpTxtMusic->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(Field_Changed));

	mpBtnBrowseMusic = mpSet->CreateWidgetButton(cVector3f(201.0f, 102.0f, 1.0f), cVector2f(32.0f, 22.0f), _W("..."), mpCardButtons);
	mpBtnBrowseMusic->SetUserValue(3);
	mpBtnBrowseMusic->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BrowseBtn_Pressed));

	mpBtnTestMusic = mpSet->CreateWidgetButton(cVector3f(236.0f, 102.0f, 1.0f), cVector2f(48.0f, 22.0f), _W("Play"), mpCardButtons);
	mpBtnTestMusic->SetUserValue(0);
	mpBtnTestMusic->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(AudioTestBtn_Pressed));

	mpBtnPauseMusic = mpSet->CreateWidgetButton(cVector3f(287.0f, 102.0f, 1.0f), cVector2f(49.0f, 22.0f), _W("Pause"), mpCardButtons);
	mpBtnPauseMusic->SetEnabled(false);
	mpBtnPauseMusic->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(AudioPauseBtn_Pressed));

	pL = mpSet->CreateWidgetLabel(cVector3f(12.0f, 132.0f, 1.0f), cVector2f(54.0f, 16.0f), _W("Zoom:"), mpCardButtons);
	pL->SetDefaultFontSize(cVector2f(10.5f, 10.5f));
	mvThemedLabels.push_back(pL);

	mpTxtZoomSnd = mpSet->CreateWidgetTextBox(cVector3f(68.0f, 129.0f, 1.0f), cVector2f(130.0f, 22.0f), _W("ui_zoom.snt"), mpCardButtons);
	mpTxtZoomSnd->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(Field_Changed));

	mpBtnBrowseZoom = mpSet->CreateWidgetButton(cVector3f(201.0f, 129.0f, 1.0f), cVector2f(32.0f, 22.0f), _W("..."), mpCardButtons);
	mpBtnBrowseZoom->SetUserValue(4);
	mpBtnBrowseZoom->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BrowseBtn_Pressed));

	mpBtnTestZoom = mpSet->CreateWidgetButton(cVector3f(236.0f, 129.0f, 1.0f), cVector2f(100.0f, 22.0f), _W("Play"), mpCardButtons);
	mpBtnTestZoom->SetUserValue(1);
	mpBtnTestZoom->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(AudioTestBtn_Pressed));

	MakeScrubWheel(eMW_AudioVol, mpCardButtons,  12.0f, 158.0f, 104.0f, 38.0f, _W("Volume"),   _W("%"), 0, 100, 5, _W("Audio preview volume (0% - 100%)"));
	MakeScrubWheel(eMW_FadeIn,   mpCardButtons, 122.0f, 158.0f, 104.0f, 38.0f, _W("Fade In"),  _W(""),  1, 50,  1, _W("Main menu fade-in duration in tenths of a second (x0.1s)"));
	MakeScrubWheel(eMW_FadeOut,  mpCardButtons, 232.0f, 158.0f, 104.0f, 38.0f, _W("Fade Out"), _W(""),  1, 50,  1, _W("Main menu fade-out duration in tenths of a second (x0.1s)"));

	ApplyTheme();
	SyncInspectorFromData();
}

void cProjectMainMenuDesigner::SetBounds(const cVector3f& avPos, const cVector2f& avSize)
{
	if(mpRoot == NULL) return;
	mpRoot->SetPosition(avPos);
	mpRoot->SetSize(avSize);
	UpdateInnerLayout();
}

void cProjectMainMenuDesigner::SetVisible(bool abVisible)
{
	if(!abVisible)
		StopAllAuditionAudio();
	if(mpRoot)
	{
		mpRoot->SetVisible(abVisible);
		mpRoot->SetEnabled(abVisible);
	}
}

void cProjectMainMenuDesigner::ApplyTheme()
{
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	if(mpCanvasToolbar)  mpCanvasToolbar->SetBackGroundColor(pal.mHeaderBar);
	if(mpCanvasViewport) mpCanvasViewport->SetBackGroundColor(cColor(0.042f, 0.046f, 0.058f, 1.0f));
	for(size_t i = 0; i < mvThemedCards.size(); ++i)
		if(mvThemedCards[i]) mvThemedCards[i]->SetBackGroundColor(pal.mPanelSurface);
	for(size_t i = 0; i < mvThemedDividers.size(); ++i)
		if(mvThemedDividers[i]) mvThemedDividers[i]->SetBackGroundColor(pal.mBorderSubtle);
	for(size_t i = 0; i < mvThemedTitles.size(); ++i)
		if(mvThemedTitles[i]) mvThemedTitles[i]->SetDefaultFontColor(pal.mAccent);
	for(size_t i = 0; i < mvThemedLabels.size(); ++i)
		if(mvThemedLabels[i]) mvThemedLabels[i]->SetDefaultFontColor(pal.mTextPrimary);
	for(size_t i = 0; i < mvThemedMuted.size(); ++i)
		if(mvThemedMuted[i]) mvThemedMuted[i]->SetDefaultFontColor(pal.mTextMuted);
}

void cProjectMainMenuDesigner::UpdateInnerLayout()
{
	if(mpRoot == NULL) return;
	cVector2f vTot = mpRoot->GetSize();
	if(vTot.x < 620.0f) vTot.x = 620.0f;
	if(vTot.y < 420.0f) vTot.y = 420.0f;

	const float fPad = 12.0f, fGap = 12.0f, fInspW = 348.0f;
	float fCanvasW = cMath::Max(320.0f, vTot.x - fPad * 2.0f - fGap - fInspW);
	float fBodyH   = cMath::Max(430.0f, vTot.y - fPad * 2.0f);

	mpCanvasCard->SetPosition(cVector3f(fPad, fPad, 1.0f));
	mpCanvasCard->SetSize(cVector2f(fCanvasW, fBodyH));
	mpCanvasToolbar->SetSize(cVector2f(fCanvasW, kToolbarH));
	mpCanvasToolbarDiv->SetSize(cVector2f(fCanvasW, 1.0f));
	if(mpBtnReset) mpBtnReset->SetPosition(cVector3f(fCanvasW - 72.0f, 7.0f, 1.0f));

	float fHintH = 22.0f;
	mpCanvasViewport->SetPosition(cVector3f(1.0f, kToolbarH, 1.0f));
	mpCanvasViewport->SetSize(cVector2f(cMath::Max(100.0f, fCanvasW - 2.0f), cMath::Max(140.0f, fBodyH - kToolbarH - fHintH)));
	mpLblCanvasHint->SetPosition(cVector3f(10.0f, fBodyH - fHintH + 3.0f, 2.0f));
	mpLblCanvasHint->SetSize(cVector2f(fCanvasW - 20.0f, 16.0f));

	mpInspectorCol->SetPosition(cVector3f(fPad + fCanvasW + fGap, fPad, 1.0f));
	mpInspectorCol->SetSize(cVector2f(fInspW, fBodyH));

	float fC1H = 122.0f;
	float fC2H = 106.0f;
	float fC3H = cMath::Max(204.0f, fBodyH - fC1H - fC2H - 14.0f);

	mpCardScene->SetPosition(cVector3f(0, 0, 1.0f));
	mpCardScene->SetSize(cVector2f(fInspW, fC1H));
	mpCardLogo->SetPosition(cVector3f(0, fC1H + 7.0f, 1.0f));
	mpCardLogo->SetSize(cVector2f(fInspW, fC2H));
	mpCardButtons->SetPosition(cVector3f(0, fC1H + fC2H + 14.0f, 1.0f));
	mpCardButtons->SetSize(cVector2f(fInspW, fC3H));
}

//--------------------------------------------------------------------
// Bind Project & menu.cfg <Main> I/O
//--------------------------------------------------------------------

void cProjectMainMenuDesigner::BindProject(const cProjectStoryInfo& aInfo, bool abHasFC)
{
	mProject = aInfo;
	mbHasFC = abHasFC;
	if(mbHasFC && !mProject.msMenuCfgPath.empty())
	{
		LoadFromMenuCfg(mProject.msMenuCfgPath);
		ReloadPreviewAssets();
	}
}

void cProjectMainMenuDesigner::LoadFromMenuCfg(const tWString& asMenuCfgPath)
{
	mData.SetDefaults();
	TiXmlDocument doc;
	if(!asMenuCfgPath.empty() && doc.LoadFile(cString::To8Char(asMenuCfgPath).c_str()))
	{
		if(TiXmlElement* pMain = doc.FirstChildElement("Main"))
		{
			auto RStr = [&](const char* k, const tString& d) -> tString {
				const char* s = pMain->Attribute(k); return (s && s[0]) ? tString(s) : d;
			};
			auto RVec2 = [&](const char* k, const cVector2f& d) -> cVector2f {
				const char* s = pMain->Attribute(k); return (s && s[0]) ? cString::ToVector2f(s, d) : d;
			};
			auto RFlt = [&](const char* k, float d) -> float {
				const char* s = pMain->Attribute(k); return (s && s[0]) ? cString::ToFloat(s, d) : d;
			};

			mData.msBGScene     = RStr("BGScene",     mData.msBGScene);
			mData.msMenuLogo    = RStr("MenuLogo",    mData.msMenuLogo);
			mData.msTopMenuFont = RStr("TopMenuFont", mData.msTopMenuFont);
			mData.msMusic       = RStr("Music",       mData.msMusic);
			mData.msZoomSound   = RStr("ZoomSound",   mData.msZoomSound);

			mData.mvLogoRelPos       = RVec2("MainMenuLogoStartRelativePos",   mData.mvLogoRelPos);
			mData.mvLogoRelSize      = RVec2("MainMenuLogoRelativeSize",       mData.mvLogoRelSize);
			mData.mvMenuRelPos       = RVec2("TopMenuStartRelativePos",        mData.mvMenuRelPos);
			mData.mvMenuRelPosInGame = RVec2("TopMenuStartRelativePosInGame",  mData.mvMenuRelPosInGame);
			mData.mvMenuFontRelSize  = RVec2("TopMenuFontRelativeSize",        mData.mvMenuFontRelSize);

			mData.mfBgCamFov       = cMath::Clamp(RFlt("BGCamera_FOV",       mData.mfBgCamFov), 35.0f, 115.0f);
			mData.mfBgCamZoomedFov = cMath::Clamp(RFlt("BGCamera_ZoomedFOV", mData.mfBgCamZoomedFov), 20.0f, 100.0f);
			mData.mfFadeInTime     = cMath::Clamp(RFlt("MainFadeInTime",     mData.mfFadeInTime), 0.1f, 5.0f);
			mData.mfFadeOutFast    = cMath::Clamp(RFlt("MainFadeOutTimeFast",mData.mfFadeOutFast), 0.1f, 5.0f);
			mData.mfFadeOutSlow    = cMath::Clamp(RFlt("MainFadeOutTimeSlow",mData.mfFadeOutSlow), 0.1f, 5.0f);
			mData.mfTopFadeIn      = cMath::Clamp(RFlt("TopMenuFadeInTime",  mData.mfTopFadeIn), 0.1f, 5.0f);
			mData.mfTopFadeOut     = cMath::Clamp(RFlt("TopMenuFadeOutTime", mData.mfTopFadeOut), 0.1f, 5.0f);
		}
	}
	mbModified = false;
	SyncInspectorFromData();
}

bool cProjectMainMenuDesigner::SaveToMenuCfg(const tWString& asMenuCfgPath)
{
	if(asMenuCfgPath.empty()) return false;
	TiXmlDocument doc;
	if(cPlatform::FileExists(asMenuCfgPath) && !doc.LoadFile(cString::To8Char(asMenuCfgPath).c_str()))
		return false;

	TiXmlElement* pMain = doc.FirstChildElement("Main");
	if(pMain == NULL)
	{
		pMain = new TiXmlElement("Main");
		doc.LinkEndChild(pMain);
	}

	pMain->SetAttribute("BGScene",     mData.msBGScene.c_str());
	pMain->SetAttribute("MenuLogo",    mData.msMenuLogo.c_str());
	pMain->SetAttribute("TopMenuFont", mData.msTopMenuFont.c_str());
	pMain->SetAttribute("Music",       mData.msMusic.c_str());
	pMain->SetAttribute("ZoomSound",   mData.msZoomSound.c_str());

	WriteVec2MM(pMain, "MainMenuLogoStartRelativePos",   mData.mvLogoRelPos);
	WriteVec2MM(pMain, "MainMenuLogoRelativeSize",       mData.mvLogoRelSize);
	WriteVec2MM(pMain, "TopMenuStartRelativePos",        mData.mvMenuRelPos);
	WriteVec2MM(pMain, "TopMenuStartRelativePosInGame",  mData.mvMenuRelPosInGame);
	WriteVec2MM(pMain, "TopMenuFontRelativeSize",        mData.mvMenuFontRelSize);

	WriteFloatMM(pMain, "BGCamera_FOV",        mData.mfBgCamFov);
	WriteFloatMM(pMain, "BGCamera_ZoomedFOV",  mData.mfBgCamZoomedFov);
	WriteFloatMM(pMain, "MainFadeInTime",      mData.mfFadeInTime);
	WriteFloatMM(pMain, "MainFadeOutTimeFast", mData.mfFadeOutFast);
	WriteFloatMM(pMain, "MainFadeOutTimeSlow", mData.mfFadeOutSlow);
	WriteFloatMM(pMain, "TopMenuFadeInTime",   mData.mfTopFadeIn);
	WriteFloatMM(pMain, "TopMenuFadeOutTime",  mData.mfTopFadeOut);

	bool bSaved = doc.SaveFile(cString::To8Char(asMenuCfgPath).c_str());
	if(bSaved) mbModified = false;
	return bSaved;
}

//--------------------------------------------------------------------
// Image & Font Asset Loading
//--------------------------------------------------------------------

void cProjectMainMenuDesigner::DestroyPreviewAssets()
{
	if(mpTexLogo && mpSet && mpSet->GetGui())
	{
		mpSet->GetGui()->DestroyGfx(mpTexLogo);
		mpTexLogo = NULL;
	}
	if(mpPreviewFont && mpEditor && mpEditor->GetEngine() && mpEditor->GetEngine()->GetResources())
	{
		mpEditor->GetEngine()->GetResources()->GetFontManager()->Destroy(mpPreviewFont);
	}
	mpPreviewFont = NULL;
}

bool cProjectMainMenuDesigner::LoadImageAsRgba(const tWString& asSrcPath, int& alOutW, int& alOutH, std::vector<unsigned char>& avOutRgba)
{
	alOutW = alOutH = 0; avOutRgba.clear();
	if(asSrcPath.empty() || !cPlatform::FileExists(asSrcPath) || mpEditor == NULL || mpEditor->GetEngine() == NULL) return false;
	cBitmap* pBmp = mpEditor->GetEngine()->GetResources()->GetBitmapLoaderHandler()->LoadBitmap(asSrcPath, eBitmapLoadFlag_ForceNoCompression);
	if(pBmp == NULL) return false;
	int w = pBmp->GetWidth(), h = pBmp->GetHeight(), bpp = pBmp->GetBytesPerPixel();
	ePixelFormat fmt = pBmp->GetPixelFormat();
	cBitmapData* pData = pBmp->GetData(0, 0);
	if(w <= 0 || h <= 0 || pData == NULL || pData->mpData == NULL) { hplDelete(pBmp); return false; }

	avOutRgba.assign((size_t)w * (size_t)h * 4, 255);
	const unsigned char* src = pData->mpData;
	for(int i = 0; i < w * h; ++i)
	{
		const unsigned char* p = src + (size_t)i * (size_t)bpp;
		unsigned char r = 255, g = 255, b = 255, a = 255;
		if(fmt == ePixelFormat_BGRA || (bpp == 4 && fmt == ePixelFormat_BGR)) { b = p[0]; g = p[1]; r = p[2]; a = (bpp >= 4) ? p[3] : 255; }
		else if(fmt == ePixelFormat_BGR)  { b = p[0]; g = p[1]; r = p[2]; }
		else if(fmt == ePixelFormat_RGBA) { r = p[0]; g = p[1]; b = p[2]; a = p[3]; }
		else if(fmt == ePixelFormat_RGB)  { r = p[0]; g = p[1]; b = p[2]; }
		else if(bpp == 1) { r = g = b = p[0]; }
		else { r = p[0]; g = (bpp > 1) ? p[1] : r; b = (bpp > 2) ? p[2] : r; a = (bpp > 3) ? p[3] : 255; }
		avOutRgba[i * 4 + 0] = r; avOutRgba[i * 4 + 1] = g; avOutRgba[i * 4 + 2] = b; avOutRgba[i * 4 + 3] = a;
	}
	alOutW = w; alOutH = h;
	hplDelete(pBmp);
	return true;
}

bool cProjectMainMenuDesigner::SaveRgbaToTga(const tWString& asOutPath, int alW, int alH, const std::vector<unsigned char>& avRgba)
{
	if(alW <= 0 || alH <= 0 || avRgba.size() < (size_t)alW * (size_t)alH * 4) return false;
	FILE* f = cPlatform::OpenFile(asOutPath, _W("wb"));
	if(f == NULL) return false;
	unsigned char hdr[18]; memset(hdr, 0, sizeof(hdr));
	hdr[2] = 2; hdr[12] = (unsigned char)(alW & 0xFF); hdr[13] = (unsigned char)((alW >> 8) & 0xFF);
	hdr[14] = (unsigned char)(alH & 0xFF); hdr[15] = (unsigned char)((alH >> 8) & 0xFF);
	hdr[16] = 32; hdr[17] = 0x28;
	fwrite(hdr, 1, 18, f);
	std::vector<unsigned char> bgra((size_t)alW * (size_t)alH * 4);
	for(size_t i = 0; i < (size_t)alW * (size_t)alH; ++i)
	{
		bgra[i * 4 + 0] = avRgba[i * 4 + 2]; bgra[i * 4 + 1] = avRgba[i * 4 + 1];
		bgra[i * 4 + 2] = avRgba[i * 4 + 0]; bgra[i * 4 + 3] = avRgba[i * 4 + 3];
	}
	fwrite(&bgra[0], 1, bgra.size(), f);
	fclose(f);
	return true;
}

cGuiGfxElement* cProjectMainMenuDesigner::CreateGfxFromRgba(const std::vector<unsigned char>& avRgba, int alW, int alH)
{
	if(mpEditor == NULL || mpEditor->GetEngine() == NULL || mpSet == NULL || alW <= 0 || alH <= 0) return NULL;
	cBitmap* pBmp = hplNew(cBitmap, ());
	pBmp->CreateData(cVector3l(alW, alH, 1), ePixelFormat_RGBA, 0, 0);
	memcpy(pBmp->GetData(0, 0)->mpData, &avRgba[0], (size_t)alW * (size_t)alH * 4);
	iTexture* pTex = mpEditor->GetEngine()->GetGraphics()->GetLowLevel()->CreateTexture("ToolhubMMTex", eTextureType_Rect, eTextureUsage_Normal);
	if(pTex == NULL || !pTex->CreateFromBitmap(pBmp))
	{
		if(pTex) hplDelete(pTex);
		hplDelete(pBmp);
		return NULL;
	}
	pTex->SetWrapSTR(eTextureWrap_ClampToEdge);
	hplDelete(pBmp);
	return mpSet->GetGui()->CreateGfxTexture(pTex, true, eGuiMaterial_Alpha);
}

tWString cProjectMainMenuDesigner::ResolveAssetFile(const tString& asRelOrName, const tWString& asSubDirHint) const
{
	if(asRelOrName.empty() || mpEditor == NULL) return _W("");
	tWString sName = cString::ReplaceCharToW(cString::To16Char(asRelOrName), _W("\\"), _W("/"));
	tWString sGameDir = cString::AddSlashAtEndW(cString::ReplaceCharToW(mpEditor->GetWorkingDir(), _W("\\"), _W("/")));
	tWString sFcDir = (mbHasFC && !mProject.msRootDir.empty())
		? cString::AddSlashAtEndW(cString::ReplaceCharToW(mProject.msRootDir, _W("\\"), _W("/"))) : _W("");

	tWString cands[8];
	int n = 0;
	if(!sFcDir.empty())
	{
		cands[n++] = sFcDir + sName;
		if(!asSubDirHint.empty()) cands[n++] = sFcDir + asSubDirHint + sName;
		cands[n++] = sFcDir + _W("graphics/general/") + sName;
		cands[n++] = sFcDir + _W("graphics/") + sName;
	}
	cands[n++] = sGameDir + sName;
	if(!asSubDirHint.empty()) cands[n++] = sGameDir + asSubDirHint + sName;
	cands[n++] = sGameDir + _W("graphics/general/") + sName;
	cands[n++] = sGameDir + _W("graphics/") + sName;
	for(int i = 0; i < n; ++i)
		if(cPlatform::FileExists(cands[i])) return cands[i];
	return _W("");
}

void cProjectMainMenuDesigner::ReloadPreviewAssets()
{
	DestroyPreviewAssets();
	tWString sLogo = ResolveAssetFile(mData.msMenuLogo, _W("graphics/general/"));
	if(!sLogo.empty())
	{
		int w = 0, h = 0; std::vector<unsigned char> rgba;
		if(LoadImageAsRgba(sLogo, w, h, rgba))
			mpTexLogo = CreateGfxFromRgba(rgba, w, h);
	}
	if(mpEditor && mpEditor->GetEngine() && !mData.msTopMenuFont.empty())
	{
		mpPreviewFont = mpEditor->GetEngine()->GetResources()->GetFontManager()->CreateFontData(mData.msTopMenuFont);
	}
}

//--------------------------------------------------------------------
// Live Interactive 16:9 Canvas Drawing & Drag-and-Drop
//--------------------------------------------------------------------

void cProjectMainMenuDesigner::ComputeViewportRect(cVector2f& avOutOrigin, cVector2f& avOutSize) const
{
	if(mpCanvasViewport == NULL) { avOutOrigin = 0; avOutSize = cVector2f(640, 360); return; }
	cVector3f gp = mpCanvasViewport->GetGlobalPosition();
	cVector2f gs = mpCanvasViewport->GetSize();
	float pad = 12.0f;
	float aw = cMath::Max(120.0f, gs.x - pad * 2.0f);
	float ah = cMath::Max(80.0f,  gs.y - pad * 2.0f);
	float aspect = 16.0f / 9.0f;
	float dw = aw, dh = dw / aspect;
	if(dh > ah) { dh = ah; dw = dh * aspect; }
	avOutSize   = cVector2f(dw, dh);
	avOutOrigin = cVector2f(gp.x + (gs.x - dw) * 0.5f, gp.y + (gs.y - dh) * 0.5f);
}

void cProjectMainMenuDesigner::GetLogoRelDims(float& afOutRelW, float& afOutRelH) const
{
	afOutRelH = cMath::Clamp(mData.mvLogoRelSize.y, 0.05f, 0.55f);
	float aspect = 3.2f;
	if(mpTexLogo && mpTexLogo->GetImageSize().y > 2.0f)
		aspect = mpTexLogo->GetImageSize().x / mpTexLogo->GetImageSize().y;
	afOutRelW = cMath::Min(0.92f, afOutRelH * aspect / (16.0f / 9.0f));
}

float cProjectMainMenuDesigner::GetButtonsRelHeight() const
{
	float fRelFontH = cMath::Clamp(mData.mvMenuFontRelSize.y, 0.02f, 0.12f);
	int nItems = mbInGamePauseMode ? 4 : 6;
	return (float)nItems * (fRelFontH * 1.28f);
}

void cProjectMainMenuDesigner::GetLogoRect(const cVector2f& avOrig, const cVector2f& avSz, cVector2f& avPos, cVector2f& avBoxSz) const
{
	float fRelW = 0.3f, fRelH = 0.2f;
	GetLogoRelDims(fRelW, fRelH);
	float lw = fRelW * avSz.x;
	float lh = fRelH * avSz.y;
	avPos   = cVector2f(avOrig.x + mData.mvLogoRelPos.x * avSz.x, avOrig.y + mData.mvLogoRelPos.y * avSz.y);
	avBoxSz = cVector2f(lw, lh);
}

void cProjectMainMenuDesigner::GetButtonsRect(const cVector2f& avOrig, const cVector2f& avSz, cVector2f& avPos, cVector2f& avBoxSz) const
{
	const cVector2f& rel = mbInGamePauseMode ? mData.mvMenuRelPosInGame : mData.mvMenuRelPos;
	float fH = cMath::Clamp(mData.mvMenuFontRelSize.y, 0.02f, 0.12f) * avSz.y;
	int nItems = mbInGamePauseMode ? 4 : 6;
	float bw = cMath::Max(120.0f, fH * 7.8f);
	float bh = (float)nItems * (fH * 1.28f);
	avPos   = cVector2f(avOrig.x + rel.x * avSz.x - bw * 0.5f, avOrig.y + rel.y * avSz.y);
	avBoxSz = cVector2f(bw, bh);
}

void cProjectMainMenuDesigner::DrawWireRect(const cVector2f& avPos, const cVector2f& avSize, float afZ, float afThick, const cColor& aCol)
{
	if(mpWhiteGfx == NULL || mpSet == NULL || afThick <= 0.05f) return;
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(avPos.x, avPos.y, afZ), cVector2f(avSize.x, afThick), aCol);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(avPos.x, avPos.y + avSize.y - afThick, afZ), cVector2f(avSize.x, afThick), aCol);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(avPos.x, avPos.y, afZ), cVector2f(afThick, avSize.y), aCol);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(avPos.x + avSize.x - afThick, avPos.y, afZ), cVector2f(afThick, avSize.y), aCol);
}

bool cProjectMainMenuDesigner::Canvas_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	SyncAudioButtonsUI();
	if(mpWhiteGfx == NULL || mpSet == NULL) return true;
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	iFontData* pGuiFont = mpSet->GetSkin()->GetFont(eGuiSkinFont_Default)->mpFont;
	iFontData* pMenuFnt = mpPreviewFont ? mpPreviewFont : pGuiFont;

	cVector2f vOrig, vSz;
	ComputeViewportRect(vOrig, vSz);
	float fZ = mpCanvasViewport->GetGlobalPosition().z + 0.5f;

	// Atmospheric 16:9 Main Menu / In-Game Pause backdrop
	cColor bgCol = mbInGamePauseMode ? cColor(0.05f, 0.055f, 0.072f, 1.0f) : cColor(0.065f, 0.078f, 0.102f, 1.0f);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vOrig.x, vOrig.y, fZ), vSz, bgCol);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vOrig.x, vOrig.y, fZ + 0.01f), cVector2f(vSz.x, vSz.y * 0.20f), cColor(0.01f, 0.015f, 0.025f, 0.55f));
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vOrig.x, vOrig.y + vSz.y * 0.78f, fZ + 0.01f), cVector2f(vSz.x, vSz.y * 0.22f), cColor(0.01f, 0.012f, 0.020f, 0.65f));
	DrawWireRect(vOrig, vSz, fZ + 0.03f, 1.0f, pal.mBorderStrong);

	// 3D Scene / Camera Info pill at bottom-left
	if(pGuiFont)
	{
		tWString sSceneBadge = mbInGamePauseMode
			? _W("IN-GAME PAUSE BACKDROP  (Blurred Live Gameplay)")
			: (_W("3D BG SCENE: ") + cString::To16Char(mData.msBGScene) + _W("   |   FOV: ") + cString::ToStringW((int)mData.mfBgCamFov) + _W(" deg"));
		mpSet->DrawFont(sSceneBadge, pGuiFont, cVector3f(vOrig.x + 10.0f, vOrig.y + vSz.y - 18.0f, fZ + 0.08f),
						cVector2f(10.0f, 10.0f), cColor(0.75f, 0.80f, 0.88f, 0.55f), eFontAlign_Left);
	}

	// Optional Rule-of-Thirds & Center Guides (both horizontal & vertical 50% center!)
	if(mbShowGuides)
	{
		cColor gCol(1.0f, 1.0f, 1.0f, 0.08f);
		cColor cCol(pal.mAccent.r, pal.mAccent.g, pal.mAccent.b, 0.22f);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(vOrig.x + vSz.x * 0.5f, vOrig.y, fZ + 0.04f), cVector2f(1.0f, vSz.y), cCol);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(vOrig.x, vOrig.y + vSz.y * 0.5f, fZ + 0.04f), cVector2f(vSz.x, 1.0f), cCol);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(vOrig.x + vSz.x * 0.333f, vOrig.y, fZ + 0.04f), cVector2f(1.0f, vSz.y), gCol);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(vOrig.x + vSz.x * 0.667f, vOrig.y, fZ + 0.04f), cVector2f(1.0f, vSz.y), gCol);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(vOrig.x, vOrig.y + vSz.y * 0.333f, fZ + 0.04f), cVector2f(vSz.x, 1.0f), gCol);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(vOrig.x, vOrig.y + vSz.y * 0.667f, fZ + 0.04f), cVector2f(vSz.x, 1.0f), gCol);
	}

	// 1. Top Logo Area (hidden in In-Game Pause mode, just like Amnesia!)
	if(!mbInGamePauseMode)
	{
		cVector2f lp, ls;
		GetLogoRect(vOrig, vSz, lp, ls);
		if(mpTexLogo)
		{
			mpSet->DrawGfx(mpTexLogo, cVector3f(lp.x, lp.y, fZ + 0.20f), ls, cColor(1, 1));
		}
		else
		{
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(lp.x, lp.y, fZ + 0.18f), ls, cColor(0.14f, 0.16f, 0.22f, 0.72f));
			if(pGuiFont)
				mpSet->DrawFont(_W("MENU LOGO AREA"), pGuiFont, cVector3f(lp.x + ls.x * 0.5f, lp.y + ls.y * 0.42f, fZ + 0.22f),
								cVector2f(12.0f, 12.0f), cColor(0.85f, 0.88f, 0.94f, 0.85f), eFontAlign_Center);
		}
		bool bSel = (mSelectedEl == eMenuEl_Logo);
		DrawWireRect(lp - cVector2f(3, 3), ls + cVector2f(6, 6), fZ + 0.30f, bSel ? 1.8f : 1.0f,
					 bSel ? pal.mAccent : cColor(1, 1, 1, 0.24f));
		if(bSel && pGuiFont)
		{
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(lp.x - 3, lp.y - 19, fZ + 0.32f), cVector2f(66.0f, 16.0f), pal.mAccent);
			mpSet->DrawFont(_W("Top Logo"), pGuiFont, cVector3f(lp.x + 2, lp.y - 17, fZ + 0.34f), cVector2f(10, 10), cColor(0.05f, 0.06f, 0.08f, 1.0f), eFontAlign_Left);
		}
	}

	// 2. Menu Buttons Block (with authentic Amnesia hover-gold top item!)
	{
		cVector2f bp, bs;
		GetButtonsRect(vOrig, vSz, bp, bs);
		float fH = cMath::Max(10.0f, cMath::Clamp(mData.mvMenuFontRelSize.y, 0.02f, 0.12f) * vSz.y);
		static const wchar_t* kTitleItems[6] = { L"Continue", L"New Game", L"Load Game", L"Custom Story", L"Options", L"Exit" };
		static const wchar_t* kPauseItems[4] = { L"Back to Game", L"Load Game", L"Options", L"Save and Exit" };
		const wchar_t** items = mbInGamePauseMode ? kPauseItems : kTitleItems;
		int nItems = mbInGamePauseMode ? 4 : 6;

		if(pMenuFnt)
		{
			float cy = bp.y;
			for(int i = 0; i < nItems; ++i)
			{
				cColor col = (i == 0) ? cColor(232.0f / 255.0f, 201.0f / 255.0f, 28.0f / 255.0f, 1.0f) : cColor(0.96f, 0.96f, 0.96f, 0.94f);
				mpSet->DrawFont(items[i], pMenuFnt, cVector3f(bp.x + bs.x * 0.5f, cy, fZ + 0.25f),
								cVector2f(fH * 0.82f, fH), col, eFontAlign_Center);
				cy += fH * 1.28f;
			}
		}

		bool bSel = (mSelectedEl == eMenuEl_Buttons);
		DrawWireRect(bp - cVector2f(4, 4), bs + cVector2f(8, 8), fZ + 0.30f, bSel ? 1.8f : 1.0f,
					 bSel ? pal.mAccent : cColor(1, 1, 1, 0.22f));
		if(bSel && pGuiFont)
		{
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(bp.x - 4, bp.y - 20, fZ + 0.32f), cVector2f(90.0f, 16.0f), pal.mAccent);
			mpSet->DrawFont(_W("Menu Buttons"), pGuiFont, cVector3f(bp.x + 1, bp.y - 18, fZ + 0.34f), cVector2f(10, 10), cColor(0.05f, 0.06f, 0.08f, 1.0f), eFontAlign_Left);
		}
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectMainMenuDesigner, Canvas_OnDraw);

bool cProjectMainMenuDesigner::Canvas_MouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal != eGuiMouseButton_Left) return true;
	cVector2f vOrig, vSz;
	ComputeViewportRect(vOrig, vSz);
	cVector2f m = aData.mvPos;

	if(!mbInGamePauseMode)
	{
		cVector2f lp, ls; GetLogoRect(vOrig, vSz, lp, ls);
		if(m.x >= lp.x - 6 && m.x <= lp.x + ls.x + 6 && m.y >= lp.y - 6 && m.y <= lp.y + ls.y + 6)
		{
			mSelectedEl = eMenuEl_Logo;
			mbDragging = true;
			mvDragGrabOffset = m - (lp + ls * 0.5f);
			if(mpSet) mpSet->SetAttentionWidget(mpCanvasViewport);
			return true;
		}
	}
	cVector2f bp, bs; GetButtonsRect(vOrig, vSz, bp, bs);
	if(m.x >= bp.x - 6 && m.x <= bp.x + bs.x + 6 && m.y >= bp.y - 6 && m.y <= bp.y + bs.y + 6)
	{
		mSelectedEl = eMenuEl_Buttons;
		mbDragging = true;
		mvDragGrabOffset = m - (bp + bs * 0.5f);
		if(mpSet) mpSet->SetAttentionWidget(mpCanvasViewport);
		return true;
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectMainMenuDesigner, Canvas_MouseDown);

bool cProjectMainMenuDesigner::Canvas_MouseMove(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(!mbDragging) return true;
	cVector2f vOrig, vSz;
	ComputeViewportRect(vOrig, vSz);
	if(vSz.x < 10.0f || vSz.y < 10.0f) return true;

	auto SnapCenterPct = [](float fVal) -> float
	{
		int pct = (int)floorf(fVal * 100.0f + 0.5f);
		if(pct >= 49 && pct <= 51) pct = 50; // Magnetic center snap!
		return (float)pct * 0.01f;
	};

	if(mSelectedEl == eMenuEl_Logo && !mbInGamePauseMode)
	{
		float fRelW = 0.3f, fRelH = 0.2f;
		GetLogoRelDims(fRelW, fRelH);
		float cx = SnapCenterPct(cMath::Clamp((aData.mvPos.x - mvDragGrabOffset.x - vOrig.x) / vSz.x, fRelW * 0.5f, 1.0f - fRelW * 0.5f));
		float cy = SnapCenterPct(cMath::Clamp((aData.mvPos.y - mvDragGrabOffset.y - vOrig.y) / vSz.y, fRelH * 0.5f, 1.0f - fRelH * 0.5f));
		mData.mvLogoRelPos = cVector2f(cMath::Max(0.0f, cx - fRelW * 0.5f), cMath::Max(0.0f, cy - fRelH * 0.5f));
		SyncWheelsFromData();
		NotifyDirty();
	}
	else if(mSelectedEl == eMenuEl_Buttons)
	{
		float fStackH = GetButtonsRelHeight();
		float cx = SnapCenterPct(cMath::Clamp((aData.mvPos.x - mvDragGrabOffset.x - vOrig.x) / vSz.x, 0.05f, 0.95f));
		float cy = SnapCenterPct(cMath::Clamp((aData.mvPos.y - mvDragGrabOffset.y - vOrig.y) / vSz.y, fStackH * 0.5f, 1.0f - fStackH * 0.5f));
		cVector2f topCenter(cx, cMath::Max(0.0f, cy - fStackH * 0.5f));
		if(mbInGamePauseMode) mData.mvMenuRelPosInGame = topCenter;
		else                  mData.mvMenuRelPos       = topCenter;
		SyncWheelsFromData();
		NotifyDirty();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectMainMenuDesigner, Canvas_MouseMove);

bool cProjectMainMenuDesigner::Canvas_MouseUp(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbDragging)
	{
		mbDragging = false;
		if(mpSet && mpSet->GetAttentionWidget() == mpCanvasViewport)
			mpSet->SetAttentionWidget(NULL);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectMainMenuDesigner, Canvas_MouseUp);

//--------------------------------------------------------------------
// Knurled Drag-Scrub Wheels
//--------------------------------------------------------------------

void cProjectMainMenuDesigner::SyncWheelsFromData()
{
	const cVector2f& mPos = mbInGamePauseMode ? mData.mvMenuRelPosInGame : mData.mvMenuRelPos;
	float fLogoW = 0.3f, fLogoH = 0.2f;
	GetLogoRelDims(fLogoW, fLogoH);
	float fLogoCX = mData.mvLogoRelPos.x + fLogoW * 0.5f;
	float fLogoCY = mData.mvLogoRelPos.y + fLogoH * 0.5f;
	float fBtnCY  = mPos.y + GetButtonsRelHeight() * 0.5f;

	mvWheels[eMW_CamFov].mlValue   = SnapIntMM((int)(mData.mfBgCamFov + 0.5f), 1, 35, 115);
	mvWheels[eMW_ZoomFov].mlValue  = SnapIntMM((int)(mData.mfBgCamZoomedFov + 0.5f), 1, 20, 100);
	mvWheels[eMW_LogoX].mlValue    = SnapIntMM((int)floorf(fLogoCX * 100.0f + 0.5f), 1, 0, 100);
	mvWheels[eMW_LogoY].mlValue    = SnapIntMM((int)floorf(fLogoCY * 100.0f + 0.5f), 1, 0, 100);
	mvWheels[eMW_LogoH].mlValue    = SnapIntMM((int)floorf(mData.mvLogoRelSize.y * 100.0f + 0.5f), 1, 5, 50);
	mvWheels[eMW_MenuX].mlValue    = SnapIntMM((int)floorf(mPos.x * 100.0f + 0.5f), 1, 5, 95);
	mvWheels[eMW_MenuY].mlValue    = SnapIntMM((int)floorf(fBtnCY * 100.0f + 0.5f), 1, 5, 95);
	mvWheels[eMW_FontPct].mlValue  = SnapIntMM((int)floorf(mData.mvMenuFontRelSize.y * 100.0f + 0.5f), 1, 2, 12);
	mvWheels[eMW_FadeIn].mlValue   = SnapIntMM((int)(mData.mfFadeInTime * 10.0f + 0.5f), 1, 1, 50);
	mvWheels[eMW_FadeOut].mlValue  = SnapIntMM((int)(mData.mfFadeOutFast * 10.0f + 0.5f), 1, 1, 50);
	mvWheels[eMW_AudioVol].mlValue = SnapIntMM((int)(mfPreviewVolume * 100.0f + 0.5f), 5, 0, 100);
}

void cProjectMainMenuDesigner::ApplyWheelValueToData(eWheelId aId, int alVal)
{
	sScrubWheel& wh = mvWheels[aId];
	int sn = SnapIntMM(alVal, wh.mlStep, wh.mlMin, wh.mlMax);
	if(sn == wh.mlValue) return;
	wh.mlValue = sn;
	cGui::TriggerUiSound(eGuiUiSound_WheelTick);

	cVector2f& mPos = mbInGamePauseMode ? mData.mvMenuRelPosInGame : mData.mvMenuRelPos;
	float fLogoW = 0.3f, fLogoH = 0.2f;
	GetLogoRelDims(fLogoW, fLogoH);

	switch(aId)
	{
	case eMW_CamFov:  mData.mfBgCamFov = (float)sn; break;
	case eMW_ZoomFov: mData.mfBgCamZoomedFov = (float)sn; break;
	case eMW_LogoX:   mData.mvLogoRelPos.x = cMath::Clamp((float)sn * 0.01f - fLogoW * 0.5f, 0.0f, cMath::Max(0.0f, 1.0f - fLogoW)); break;
	case eMW_LogoY:   mData.mvLogoRelPos.y = cMath::Clamp((float)sn * 0.01f - fLogoH * 0.5f, 0.0f, cMath::Max(0.0f, 1.0f - fLogoH)); break;
	case eMW_LogoH:
	{
		float oldCX = mData.mvLogoRelPos.x + fLogoW * 0.5f;
		float oldCY = mData.mvLogoRelPos.y + fLogoH * 0.5f;
		mData.mvLogoRelSize = cVector2f((float)sn * 0.01f, (float)sn * 0.01f);
		float newW = 0.3f, newH = 0.2f;
		GetLogoRelDims(newW, newH);
		mData.mvLogoRelPos.x = cMath::Clamp(oldCX - newW * 0.5f, 0.0f, cMath::Max(0.0f, 1.0f - newW));
		mData.mvLogoRelPos.y = cMath::Clamp(oldCY - newH * 0.5f, 0.0f, cMath::Max(0.0f, 1.0f - newH));
		break;
	}
	case eMW_MenuX:   mPos.x = (float)sn * 0.01f; break;
	case eMW_MenuY:   mPos.y = cMath::Clamp((float)sn * 0.01f - GetButtonsRelHeight() * 0.5f, 0.0f, cMath::Max(0.0f, 1.0f - GetButtonsRelHeight())); break;
	case eMW_FontPct:
	{
		float oldCY = mPos.y + GetButtonsRelHeight() * 0.5f;
		// Match Amnesia's 4:3 -> 16:9 aspect compensation (x = y * 0.75) so in-game button text isn't stretched 1.33x!
		mData.mvMenuFontRelSize = cVector2f((float)sn * 0.0075f, (float)sn * 0.01f);
		mPos.y = cMath::Clamp(oldCY - GetButtonsRelHeight() * 0.5f, 0.0f, cMath::Max(0.0f, 1.0f - GetButtonsRelHeight()));
		break;
	}
	case eMW_FadeIn:  mData.mfFadeInTime = (float)sn * 0.1f; mData.mfTopFadeIn = cMath::Max(0.2f, mData.mfFadeInTime * 0.5f); break;
	case eMW_FadeOut: mData.mfFadeOutFast = (float)sn * 0.1f; mData.mfFadeOutSlow = mData.mfFadeOutFast * 2.5f; mData.mfTopFadeOut = mData.mfFadeOutFast; break;
	case eMW_AudioVol:
	{
		mfPreviewVolume = (float)sn * 0.01f;
		if(mpEditor && mpEditor->GetEngine() && mpEditor->GetEngine()->GetSound())
		{
			cMusicHandler* pMus = mpEditor->GetEngine()->GetSound()->GetMusicHandler();
			if(pMus && pMus->GetCurrentSong())
			{
				pMus->GetCurrentSong()->mfMaxVolume = mfPreviewVolume;
				pMus->GetCurrentSong()->mfVolume = mfPreviewVolume;
				if(pMus->GetCurrentSong()->mpStream)
					pMus->GetCurrentSong()->mpStream->SetVolume(mfPreviewVolume);
			}
			cSoundHandler* pSH = mpEditor->GetEngine()->GetSound()->GetSoundHandler();
			if(pSH && mpZoomSndEntry && pSH->IsValid(mpZoomSndEntry, mlZoomSndId))
				mpZoomSndEntry->SetDefaultVolume(mfPreviewVolume);
		}
		return;
	}
	default: break;
	}
	NotifyDirty();
}

bool cProjectMainMenuDesigner::Wheel_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == NULL || mpWhiteGfx == NULL || mpSet == NULL) return true;
	int id = apWidget->GetUserValue();
	if(id < 0 || id >= eMW_Count) return true;
	const sScrubWheel& wh = mvWheels[id];
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	iFontData* pFont = mpSet->GetSkin()->GetFont(eGuiSkinFont_Default)->mpFont;

	cVector3f p = apWidget->GetGlobalPosition();
	cVector2f s = apWidget->GetSize();
	float z = p.z + 0.2f;
	bool bAct = (mlActiveWheelDrag == id);

	cColor bg = bAct ? cColor(pal.mAccent.r * 0.20f + 0.06f, pal.mAccent.g * 0.20f + 0.07f, pal.mAccent.b * 0.20f + 0.10f, 1.0f)
					 : (wh.mbHovered ? cColor(0.11f, 0.13f, 0.17f, 1.0f) : pal.mInputWell);
	cColor rim = bAct ? pal.mAccent : (wh.mbHovered ? pal.mAccentBright : pal.mBorderStrong);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(p.x, p.y, z), s, bg);
	DrawWireRect(cVector2f(p.x, p.y), s, z + 0.08f, bAct ? 1.5f : 1.0f, rim);

	if(pFont)
	{
		mpSet->DrawFont(wh.msLabel, pFont, cVector3f(p.x + 6.0f, p.y + 4.0f, z + 0.10f),
						cVector2f(10.0f, 10.0f), pal.mTextMuted, eFontAlign_Left);
		mpSet->DrawFont(cString::ToStringW(wh.mlValue) + wh.msSuffix, pFont, cVector3f(p.x + s.x - 6.0f, p.y + 4.0f, z + 0.10f),
						cVector2f(11.0f, 11.0f), bAct ? pal.mAccentBright : pal.mTextPrimary, eFontAlign_Right);
	}

	float trackY = p.y + s.y - 16.0f, trackH = 12.0f;
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(p.x + 4.0f, trackY, z + 0.04f), cVector2f(s.x - 8.0f, trackH), cColor(0.03f, 0.04f, 0.05f, 0.90f));
	float stepPx = 7.0f;
	float phase = fmodf(wh.mfTickPhase, stepPx);
	if(phase < 0.0f) phase += stepPx;
	for(float tx = p.x + 6.0f + phase; tx < p.x + s.x - 6.0f; tx += stepPx)
	{
		float dC = fabsf((tx - (p.x + s.x * 0.5f)) / cMath::Max(1.0f, s.x * 0.5f));
		float bright = cMath::Clamp(1.0f - dC * 0.72f, 0.25f, 1.0f);
		cColor tc = bAct ? cColor(pal.mAccent.r, pal.mAccent.g, pal.mAccent.b, 0.95f * bright) : cColor(0.66f, 0.72f, 0.82f, 0.62f * bright);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(tx, trackY + 2.0f, z + 0.06f), cVector2f(2.0f, trackH - 4.0f), tc);
	}
	float frac = (wh.mlMax > wh.mlMin) ? ((float)(wh.mlValue - wh.mlMin) / (float)(wh.mlMax - wh.mlMin)) : 0.0f;
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(p.x + 4.0f, p.y + s.y - 3.0f, z + 0.09f), cVector2f((s.x - 8.0f) * cMath::Clamp(frac, 0.0f, 1.0f), 2.5f), pal.mAccent);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectMainMenuDesigner, Wheel_OnDraw);

bool cProjectMainMenuDesigner::Wheel_MouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == NULL) return true;
	int id = apWidget->GetUserValue();
	if(id < 0 || id >= eMW_Count) return true;
	if(aData.mlVal == eGuiMouseButton_WheelUp)   { mvWheels[id].mfTickPhase += 5.0f; ApplyWheelValueToData((eWheelId)id, mvWheels[id].mlValue + mvWheels[id].mlStep); return true; }
	if(aData.mlVal == eGuiMouseButton_WheelDown) { mvWheels[id].mfTickPhase -= 5.0f; ApplyWheelValueToData((eWheelId)id, mvWheels[id].mlValue - mvWheels[id].mlStep); return true; }
	if(aData.mlVal == eGuiMouseButton_Left)
	{
		mlActiveWheelDrag = id; mfWheelDragStartX = aData.mvPos.x; mlWheelDragStartVal = mvWheels[id].mlValue;
		if(mpSet) mpSet->SetAttentionWidget(apWidget);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectMainMenuDesigner, Wheel_MouseDown);

bool cProjectMainMenuDesigner::Wheel_MouseMove(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mlActiveWheelDrag < 0 || mlActiveWheelDrag >= eMW_Count) return true;
	float dx = aData.mvPos.x - mfWheelDragStartX;
	sScrubWheel& wh = mvWheels[mlActiveWheelDrag];
	wh.mfTickPhase = dx * 0.65f;
	int steps = (int)floorf(dx / 8.0f + (dx >= 0.0f ? 0.5f : -0.5f));
	ApplyWheelValueToData((eWheelId)mlActiveWheelDrag, mlWheelDragStartVal + steps * wh.mlStep);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectMainMenuDesigner, Wheel_MouseMove);

bool cProjectMainMenuDesigner::Wheel_MouseUp(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mlActiveWheelDrag >= 0)
	{
		mlActiveWheelDrag = -1;
		if(mpSet && mpSet->GetAttentionWidget() == apWidget) mpSet->SetAttentionWidget(NULL);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectMainMenuDesigner, Wheel_MouseUp);

bool cProjectMainMenuDesigner::Wheel_MouseEnter(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget) { int id = apWidget->GetUserValue(); if(id >= 0 && id < eMW_Count) mvWheels[id].mbHovered = true; }
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectMainMenuDesigner, Wheel_MouseEnter);

bool cProjectMainMenuDesigner::Wheel_MouseLeave(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget) { int id = apWidget->GetUserValue(); if(id >= 0 && id < eMW_Count) mvWheels[id].mbHovered = false; }
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectMainMenuDesigner, Wheel_MouseLeave);

//--------------------------------------------------------------------
// Inspector Sync & Callbacks
//--------------------------------------------------------------------

void cProjectMainMenuDesigner::SyncInspectorFromData()
{
	mbSyncing = true;
	if(mpTxtBgScene) mpTxtBgScene->SetText(cString::To16Char(mData.msBGScene));
	if(mpTxtLogo)    mpTxtLogo->SetText(cString::To16Char(mData.msMenuLogo));
	if(mpTxtFont)    mpTxtFont->SetText(cString::To16Char(mData.msTopMenuFont));
	if(mpTxtMusic)   mpTxtMusic->SetText(cString::To16Char(mData.msMusic));
	if(mpTxtZoomSnd) mpTxtZoomSnd->SetText(cString::To16Char(mData.msZoomSound));
	if(mpBtnModeTitle) mpBtnModeTitle->SetPressed(!mbInGamePauseMode, false);
	if(mpBtnModePause) mpBtnModePause->SetPressed(mbInGamePauseMode, false);
	SyncWheelsFromData();
	mbSyncing = false;
}

void cProjectMainMenuDesigner::NotifyDirty()
{
	mbModified = true;
	if(mpFcOwner) mpFcOwner->NotifyChildDirty();
}

bool cProjectMainMenuDesigner::ModeBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == NULL) return true;
	mbInGamePauseMode = (apWidget->GetUserValue() == 1);
	if(mbInGamePauseMode) mSelectedEl = eMenuEl_Buttons;
	SyncInspectorFromData();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectMainMenuDesigner, ModeBtn_Pressed);

bool cProjectMainMenuDesigner::GuidesChk_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpChkGuides) mbShowGuides = mpChkGuides->IsChecked();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectMainMenuDesigner, GuidesChk_Changed);

bool cProjectMainMenuDesigner::BtnReset_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	mData.SetDefaults();
	ReloadPreviewAssets();
	SyncInspectorFromData();
	NotifyDirty();
	if(mpProjOwner) mpProjOwner->NotifyExternalStatus(_W("Reset Main Menu layout & settings to defaults (Save FC Configs to write menu.cfg)"), false, true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectMainMenuDesigner, BtnReset_Pressed);

bool cProjectMainMenuDesigner::Field_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing) return true;
	if(mpTxtBgScene) mData.msBGScene     = cString::To8Char(mpTxtBgScene->GetText());
	if(mpTxtLogo)    mData.msMenuLogo    = cString::To8Char(mpTxtLogo->GetText());
	if(mpTxtFont)    mData.msTopMenuFont = cString::To8Char(mpTxtFont->GetText());
	if(mpTxtMusic)   mData.msMusic       = cString::To8Char(mpTxtMusic->GetText());
	if(mpTxtZoomSnd) mData.msZoomSound   = cString::To8Char(mpTxtZoomSnd->GetText());
	if(apWidget == mpTxtLogo || apWidget == mpTxtFont) ReloadPreviewAssets();
	NotifyDirty();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectMainMenuDesigner, Field_Changed);

bool cProjectMainMenuDesigner::BrowseBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == NULL || mpSet == NULL || mpEditor == NULL) return true;
	mlActiveBrowseTarget = apWidget->GetUserValue();
	mvPickerFiles.clear();

	tWString sRoot = (mbHasFC && !mProject.msRootDir.empty()) ? cString::AddSlashAtEndW(mProject.msRootDir) : cString::AddSlashAtEndW(mpEditor->GetWorkingDir());
	tWString sStart = sRoot;
	if(mlActiveBrowseTarget == 0 && cPlatform::FolderExists(sRoot + _W("maps/")))     sStart = sRoot + _W("maps/");
	if(mlActiveBrowseTarget == 1 && cPlatform::FolderExists(sRoot + _W("graphics/"))) sStart = sRoot + _W("graphics/");
	if(mlActiveBrowseTarget == 2 && cPlatform::FolderExists(sRoot + _W("fonts/")))    sStart = sRoot + _W("fonts/");
	if(mlActiveBrowseTarget == 3 && cPlatform::FolderExists(sRoot + _W("music/")))    sStart = sRoot + _W("music/");
	if(mlActiveBrowseTarget == 4 && cPlatform::FolderExists(sRoot + _W("sounds/")))   sStart = sRoot + _W("sounds/");

	cGuiPopUpFilePicker* pPick = mpSet->CreatePopUpLoadFilePicker(mvPickerFiles, false, sStart, false, this, kGuiCallback(FilePicker_Callback));
	if(pPick)
	{
		if(mlActiveBrowseTarget == 0)      pPick->AddCategory(_W("HPL2 Maps (*.map)"), _W("*.map"));
		else if(mlActiveBrowseTarget == 1) { pPick->AddCategory(_W("Logo TGA / DDS (512x128 rec.)"), _W("*.tga;*.dds")); pPick->AddCategory(_W("All Images"), _W("*.tga;*.dds;*.png;*.bmp")); }
		else if(mlActiveBrowseTarget == 2) pPick->AddCategory(_W("HPL2 Fonts (*.fnt)"), _W("*.fnt"));
		else if(mlActiveBrowseTarget == 3) pPick->AddCategory(_W("Music (*.ogg)"), _W("*.ogg"));
		else if(mlActiveBrowseTarget == 4) pPick->AddCategory(_W("Sound Entities (*.snt)"), _W("*.snt"));
		pPick->AddCategory(_W("All Files"), _W("*.*"));
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectMainMenuDesigner, BrowseBtn_Pressed);

bool cProjectMainMenuDesigner::FilePicker_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal != 1 || mvPickerFiles.empty()) return true;
	tWString sPicked = mvPickerFiles[0];
	tString sFile = cString::To8Char(cString::GetFileNameW(sPicked));

	if(mlActiveBrowseTarget == 1 && mbHasFC && !mProject.msRootDir.empty())
	{
		// Convert picked logo (.tga/.dds/.png/.bmp) cleanly into FC graphics/general/menu_logo.tga!
		int w = 0, h = 0; std::vector<unsigned char> rgba;
		if(LoadImageAsRgba(sPicked, w, h, rgba))
		{
			tWString sGenDir = cString::AddSlashAtEndW(cString::ReplaceCharToW(mProject.msRootDir, _W("\\"), _W("/"))) + _W("graphics/general/");
			CreateDirRecursiveMM(sGenDir);
			SaveRgbaToTga(sGenDir + _W("menu_logo.tga"), w, h, rgba);
			mData.msMenuLogo = "menu_logo.tga";
		}
		else mData.msMenuLogo = sFile;
	}
	else if(mlActiveBrowseTarget == 0) mData.msBGScene     = sFile;
	else if(mlActiveBrowseTarget == 2) mData.msTopMenuFont = sFile;
	else if(mlActiveBrowseTarget == 3) mData.msMusic       = sFile;
	else if(mlActiveBrowseTarget == 4) mData.msZoomSound   = sFile;

	ReloadPreviewAssets();
	SyncInspectorFromData();
	NotifyDirty();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectMainMenuDesigner, FilePicker_Callback);

bool cProjectMainMenuDesigner::BtnOpenMap_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpEditor == NULL || mpEditor->GetToolhubHost() == NULL || mData.msBGScene.empty()) return true;
	tWString sMap = ResolveAssetFile(mData.msBGScene, _W("maps/"));
	if(sMap.empty()) sMap = ResolveAssetFile(mData.msBGScene, _W("maps/main_menu/"));
	if(!sMap.empty())
	{
		mpEditor->GetToolhubHost()->OpenFileInToolhub(sMap);
		if(mpProjOwner) mpProjOwner->NotifyExternalStatus(_W("Opened menu BG map in Level Editor: ") + cString::GetFileNameW(sMap), false, true);
	}
	else if(mpProjOwner)
		mpProjOwner->NotifyExternalStatus(_W("Could not locate BG map: ") + cString::To16Char(mData.msBGScene), true, false);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectMainMenuDesigner, BtnOpenMap_Pressed);

bool cProjectMainMenuDesigner::BtnStockLogo_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbHasFC && !mProject.msRootDir.empty())
	{
		tWString sCust = cString::AddSlashAtEndW(cString::ReplaceCharToW(mProject.msRootDir, _W("\\"), _W("/"))) + _W("graphics/general/menu_logo.tga");
		if(cPlatform::FileExists(sCust)) cPlatform::RemoveFile(sCust);
	}
	mData.msMenuLogo = "menu_logo.tga";
	ReloadPreviewAssets();
	SyncInspectorFromData();
	NotifyDirty();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectMainMenuDesigner, BtnStockLogo_Pressed);

void cProjectMainMenuDesigner::StopAllAuditionAudio()
{
	if(mpEditor && mpEditor->GetEngine() && mpEditor->GetEngine()->GetSound())
	{
		cSound* pSnd = mpEditor->GetEngine()->GetSound();
		if(mbMusicPlaying && pSnd->GetMusicHandler())
		{
			if(mbMusicPaused) pSnd->GetMusicHandler()->Resume();
			pSnd->GetMusicHandler()->Stop(0.15f);
		}
		if(mpZoomSndEntry && pSnd->GetSoundHandler() && pSnd->GetSoundHandler()->IsValid(mpZoomSndEntry, mlZoomSndId))
			mpZoomSndEntry->Stop();
	}
	mbMusicPlaying = false;
	mbMusicPaused = false;
	mpZoomSndEntry = NULL;
	mlZoomSndId = -1;
	SyncAudioButtonsUI();
}

void cProjectMainMenuDesigner::SyncAudioButtonsUI()
{
	if(mpEditor && mpEditor->GetEngine() && mpEditor->GetEngine()->GetSound())
	{
		cSound* pSnd = mpEditor->GetEngine()->GetSound();
		if(mbMusicPlaying && pSnd->GetMusicHandler() && pSnd->GetMusicHandler()->GetCurrentSong() == NULL)
		{
			mbMusicPlaying = false;
			mbMusicPaused = false;
		}
		if(mpZoomSndEntry && pSnd->GetSoundHandler() && !pSnd->GetSoundHandler()->IsValid(mpZoomSndEntry, mlZoomSndId))
		{
			mpZoomSndEntry = NULL;
			mlZoomSndId = -1;
		}
	}

	const cColor colStop(0.92f, 0.34f, 0.34f, 1.0f);
	const cColor colNone(0, 0, 0, 0);
	if(mpBtnTestMusic)
	{
		tWString sTxt = mbMusicPlaying ? _W("Stop") : _W("Play");
		if(mpBtnTestMusic->GetText() != sTxt) mpBtnTestMusic->SetText(sTxt);
		mpBtnTestMusic->SetAccentColor(mbMusicPlaying ? colStop : colNone);
	}
	if(mpBtnPauseMusic)
	{
		mpBtnPauseMusic->SetEnabled(mbMusicPlaying);
		tWString sPTxt = mbMusicPaused ? _W("Resume") : _W("Pause");
		if(mpBtnPauseMusic->GetText() != sPTxt) mpBtnPauseMusic->SetText(sPTxt);
	}
	if(mpBtnTestZoom)
	{
		bool bZoomPlaying = (mpZoomSndEntry != NULL);
		tWString sTxt = bZoomPlaying ? _W("Stop") : _W("Play");
		if(mpBtnTestZoom->GetText() != sTxt) mpBtnTestZoom->SetText(sTxt);
		mpBtnTestZoom->SetAccentColor(bZoomPlaying ? colStop : colNone);
	}
}

void cProjectMainMenuDesigner::AuditionAudio(const tString& asFile, bool abIsMusic)
{
	if(mpEditor == NULL || mpEditor->GetEngine() == NULL) return;
	cSound* pSnd = mpEditor->GetEngine()->GetSound();
	if(pSnd == NULL) return;

	if(abIsMusic)
	{
		cMusicHandler* pMus = pSnd->GetMusicHandler();
		if(mbMusicPlaying)
		{
			if(mbMusicPaused) pMus->Resume();
			pMus->Stop(0.20f);
			mbMusicPlaying = false;
			mbMusicPaused = false;
		}
		else if(!asFile.empty())
		{
			if(mbHasFC && cPlatform::FolderExists(mProject.msRootDir))
				mpEditor->GetEngine()->GetResources()->AddResourceDir(mProject.msRootDir, true);
			pMus->Resume();
			if(pMus->Play(asFile, mfPreviewVolume, 0.25f, false, false))
			{
				mbMusicPlaying = true;
				mbMusicPaused = false;
			}
		}
	}
	else
	{
		cSoundHandler* pSH = pSnd->GetSoundHandler();
		if(mpZoomSndEntry && pSH->IsValid(mpZoomSndEntry, mlZoomSndId))
		{
			mpZoomSndEntry->Stop();
			mpZoomSndEntry = NULL;
			mlZoomSndId = -1;
		}
		else if(!asFile.empty())
		{
			tString sExt = cString::ToLowerCase(cString::GetFileExt(asFile));
			if(sExt == "snt")
				mpZoomSndEntry = pSH->PlaySoundEntityGui(asFile, false, mfPreviewVolume, eSoundEntryType_Gui);
			else
				mpZoomSndEntry = pSH->PlayGui(asFile, false, mfPreviewVolume, cVector3f(0, 0, 1), eSoundEntryType_Gui);
			mlZoomSndId = mpZoomSndEntry ? mpZoomSndEntry->GetId() : -1;
		}
	}
	SyncAudioButtonsUI();
}

bool cProjectMainMenuDesigner::AudioTestBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == NULL) return true;
	if(apWidget->GetUserValue() == 0) AuditionAudio(mData.msMusic, true);
	else                              AuditionAudio(mData.msZoomSound, false);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectMainMenuDesigner, AudioTestBtn_Pressed);

bool cProjectMainMenuDesigner::AudioPauseBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(!mbMusicPlaying || mpEditor == NULL || mpEditor->GetEngine() == NULL || mpEditor->GetEngine()->GetSound() == NULL)
		return true;
	cMusicHandler* pMus = mpEditor->GetEngine()->GetSound()->GetMusicHandler();
	if(pMus)
	{
		if(mbMusicPaused) { pMus->Resume(); mbMusicPaused = false; }
		else              { pMus->Pause();  mbMusicPaused = true; }
	}
	SyncAudioButtonsUI();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectMainMenuDesigner, AudioPauseBtn_Pressed);
