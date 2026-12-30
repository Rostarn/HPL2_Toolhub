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

#include "ProjectFullConversionPanel.h"
#include "ProjectInventoryDesigner.h"
#include "ProjectMainMenuDesigner.h"
#include "ProjectJournalDesigner.h"
#include "ToolhubTheme.h"
#include "../common/EditorAssetPacks.h"
#include "../common/EditorWorld.h"
#include "../../LuxBasePersonal.h"

#include "impl/tinyXML/tinyxml.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#ifndef WIN32
#include <sys/stat.h>
#endif

//--------------------------------------------------------------------

namespace
{
	static const float kFcHeaderH = 44.0f;
	static const float kFcNavW    = 206.0f;

	static tString FormatFloat2(float afVal)
	{
		char buf[48];
		snprintf(buf, sizeof(buf), "%.2f", afVal);
		return tString(buf);
	}

	static tString FormatFloat3(float afVal)
	{
		char buf[48];
		snprintf(buf, sizeof(buf), "%.3f", afVal);
		return tString(buf);
	}

	static tWString FormatFloatW(float afVal, int alDec = 2)
	{
		char buf[48];
		if(alDec == 3) snprintf(buf, sizeof(buf), "%.3f", afVal);
		else if(alDec == 1) snprintf(buf, sizeof(buf), "%.1f", afVal);
		else snprintf(buf, sizeof(buf), "%.2f", afVal);
		return cString::To16Char(buf);
	}

	static float ParseFloatBox(cWidgetTextBox* apBox, float afFallback)
	{
		if(apBox == NULL) return afFallback;
		tString s = cString::To8Char(apBox->GetText());
		if(s.empty()) return afFallback;
		return cString::ToFloat(s.c_str(), afFallback);
	}

	static TiXmlElement* EnsureXmlElem(TiXmlDocument& aDoc, const char* asTag)
	{
		TiXmlElement* pEl = aDoc.FirstChildElement(asTag);
		if(pEl == NULL)
		{
			pEl = new TiXmlElement(asTag);
			aDoc.LinkEndChild(pEl);
		}
		return pEl;
	}

	static tString ReadXmlAttr(TiXmlDocument& aDoc, const char* asElem, const char* asAttr, const char* asDefault)
	{
		TiXmlElement* pEl = aDoc.FirstChildElement(asElem);
		if(pEl)
		{
			const char* szVal = pEl->Attribute(asAttr);
			if(szVal != NULL) return tString(szVal);
		}
		return tString(asDefault);
	}

	static float ReadXmlFloat(TiXmlDocument& aDoc, const char* asElem, const char* asAttr, float afDefault)
	{
		tString s = ReadXmlAttr(aDoc, asElem, asAttr, "");
		if(s.empty()) return afDefault;
		return cString::ToFloat(s.c_str(), afDefault);
	}

	static bool ReadXmlBool(TiXmlDocument& aDoc, const char* asElem, const char* asAttr, bool abDefault)
	{
		tString s = cString::ToLowerCase(ReadXmlAttr(aDoc, asElem, asAttr, ""));
		if(s == "true" || s == "1") return true;
		if(s == "false" || s == "0") return false;
		return abDefault;
	}

	static cVector3f ReadXmlVec3(TiXmlDocument& aDoc, const char* asElem, const char* asAttr, const cVector3f& avDef)
	{
		tString s = ReadXmlAttr(aDoc, asElem, asAttr, "");
		if(s.empty()) return avDef;
		return cString::ToVector3f(s.c_str(), avDef);
	}

	static cColor ReadXmlColor(TiXmlDocument& aDoc, const char* asElem, const char* asAttr, const cColor& aDef)
	{
		tString s = ReadXmlAttr(aDoc, asElem, asAttr, "");
		if(s.empty()) return aDef;
		return cString::ToColor(s.c_str(), aDef);
	}

	static void WriteXmlFloat(TiXmlElement* apEl, const char* asAttr, float afVal, int alDec = 2)
	{
		if(apEl == NULL) return;
		char buf[48];
		if(alDec == 3) snprintf(buf, sizeof(buf), "%.3f", afVal);
		else if(alDec == 1) snprintf(buf, sizeof(buf), "%.1f", afVal);
		else snprintf(buf, sizeof(buf), "%.2f", afVal);
		apEl->SetAttribute(asAttr, buf);
	}

	static void WriteXmlVec3(TiXmlElement* apEl, const char* asAttr, const cVector3f& av)
	{
		if(apEl == NULL) return;
		char buf[96];
		snprintf(buf, sizeof(buf), "%.2f %.2f %.2f", av.x, av.y, av.z);
		apEl->SetAttribute(asAttr, buf);
	}

	static void WriteXmlColor(TiXmlElement* apEl, const char* asAttr, const cColor& aCol)
	{
		if(apEl == NULL) return;
		char buf[128];
		snprintf(buf, sizeof(buf), "%.2f %.2f %.2f %.2f", aCol.r, aCol.g, aCol.b, aCol.a);
		apEl->SetAttribute(asAttr, buf);
	}
}

//--------------------------------------------------------------------

cProjectFullConversionPanel::cProjectFullConversionPanel(cProjectOverviewWindow* apOwner, iEditorBase* apEditor, cGuiSet* apSet, iWidget* apParent)
{
	mpOwner = apOwner;
	mpEditor = apEditor;
	mpSet = apSet;
	mpParent = apParent;

	mpWhiteGfx = NULL;
	mpLanternIconGfx = NULL;
	mbVisible = false;
	mbHasFC = false;
	mbDirty = false;
	mbSyncing = false;
	mActiveSection = eFcSec_Core;
	mLanternColor = cColor(0.88f, 0.72f, 0.48f, 0.7f);

	mpActiveAuditionBtn = NULL;
	mbAuditionIsMusic = false;
	mbAuditionPaused = false;
	mpAuditionEntry = NULL;
	mlAuditionEntryId = -1;
	mfAuditionVolume = 0.75f;

	mpPickerTargetBox = NULL;
	mbPickerStoreRelToGame = false;
	mbPickerIsLanternEntity = false;

	mpRoot = NULL;
	mpHeaderBar = NULL; mpHeaderDivider = NULL;
	mpLblHeaderTitle = NULL; mpLblHeaderSub = NULL;
	mpBtnSaveFC = NULL; mpBtnReloadFC = NULL; mpBtnGenLaunchers = NULL;
	mpBtnPlayFullMenu = NULL; mpBtnPlayFcDev = NULL;

	mpUpgradeBackdrop = NULL; mpUpgradeCard = NULL; mpUpgradeAccent = NULL;
	mpLblUpgradeBadge = NULL; mpLblUpgradeTitle = NULL; mpLblUpgradeBody = NULL;
	mpBtnUpgradeStory = NULL; mpBtnCreateNewFC = NULL;

	mpNavRail = NULL; mpNavDivider = NULL; mpLblNavHeader = NULL; mpLblNavFooter = NULL;
	for(int i = 0; i < eFcSec_Count; ++i)
	{
		mvBtnNav[i] = NULL;
		mvNavAccent[i] = NULL;
		mvSecFrames[i] = NULL;
	}
	mpContentHost = NULL;

	mpCardCoreInfo = NULL; mpLblCoreInfoTitle = NULL;
	mpTxtFcGameName = NULL; mpTxtFcSaveFolder = NULL; mpTxtFcStartMap = NULL;
	mpTxtFcStartFolder = NULL; mpTxtFcStartPos = NULL; mpChkFcHardMode = NULL;
	mpBtnOpenFcLang = NULL; mpBtnOpenFcBaseLang = NULL;

	mpCardResources = NULL; mpLblResTitle = NULL; mpLstResDirs = NULL;
	mpTxtNewResDir = NULL; mpBtnAddResDir = NULL; mpBtnRemResDir = NULL; mpBtnSyncResDirs = NULL;

	mpCardPlayerPresets = NULL; mpLblPlayerPresetsTitle = NULL;
	for(int i = 0; i < 3; ++i) mvBtnPlayerPreset[i] = NULL;
	mpCmbCustomPresets = NULL; mpTxtCustomPresetName = NULL;
	mpBtnSaveCustomPreset = NULL; mpBtnLoadCustomPreset = NULL; mpBtnDelCustomPreset = NULL;

	mpCardLantern = NULL; mpLblLanternTitle = NULL;
	mpFrmLanternIconCard = NULL; mpFrmLanternIcon = NULL;
	mpTxtLanternEntity = NULL; mpBtnBrowseLanternEnt = NULL; mpBtnOpenLanternModel = NULL; mpLblLanternIconName = NULL;
	mpFrmLanternSwatchBorder = NULL; mpFrmLanternSwatch = NULL; mpBtnPickLanternCol = NULL;
	mpTxtLanternR = NULL; mpTxtLanternG = NULL; mpTxtLanternB = NULL;
	mpTxtLanternRadius = NULL; mpTxtLanternOilSpeed = NULL; mpTxtLanternFadeOil = NULL;
	mpChkLanternShadows = NULL;
	mpTxtLanternOffX = NULL; mpTxtLanternOffY = NULL; mpTxtLanternOffZ = NULL;
	mpTxtLanternGobo = NULL; mpBtnBrowseGobo = NULL;
	for(int i = 0; i < 4; ++i) mvBtnLanternPreset[i] = NULL;

	mpCardDarkness = NULL; mpLblDarknessTitle = NULL;
	mpTxtDarkMinLight = NULL; mpTxtDarkSanityLoss = NULL; mpTxtDarkRadiusAdd = NULL;
	mpTxtDarkLoopSnd = NULL; mpTxtLanternOnSnd = NULL; mpTxtLanternOffSnd = NULL;
	mpTxtLanternEmptySnd = NULL; mpTxtLanternDisSnd = NULL;

	mpCardPlayerBody = NULL; mpLblPlayerBodyTitle = NULL;
	mpTxtPlFov = NULL; mpTxtPlNearClip = NULL; mpTxtPlFarClip = NULL;
	mpTxtPlSizeX = NULL; mpTxtPlSizeY = NULL; mpTxtPlSizeZ = NULL;
	mpTxtPlCrouchY = NULL; mpTxtPlCamAddY = NULL; mpTxtPlMass = NULL; mpTxtPlGravityY = NULL;

	mpCardPlayerMove = NULL; mpLblPlayerMoveTitle = NULL;
	mpTxtPlFwdSpeed = NULL; mpTxtPlBackSpeed = NULL; mpTxtPlSideSpeed = NULL;
	mpTxtPlRunMul = NULL; mpTxtPlCrouchMul = NULL; mpTxtPlJumpForce = NULL; mpTxtPlMaxStep = NULL;
	mpTxtPlSanityRegain = NULL; mpTxtPlSanityFxStart = NULL; mpTxtPlSanityLow = NULL;
	mpTxtPlNearEnemyDrain = NULL; mpTxtPlFallMinSpeed = NULL; mpTxtPlFallMinDmg = NULL;

	mpCardCharSfx = NULL; mpLblCharSfxTitle = NULL;
	mpTxtPlayerAudioVol = NULL; mpBtnPlayerAudioStop = NULL;

	mpCardMainMenu = NULL; mpLblMainMenuTitle = NULL;
	mpTxtMenuBgMap = NULL; mpBtnBrowseMenuMap = NULL; mpBtnOpenMenuMap = NULL;
	mpTxtMenuMusic = NULL; mpBtnBrowseMenuMusic = NULL; mpBtnTestMenuMusic = NULL; mpBtnPauseMenuMusic = NULL;
	mpTxtMenuLogo = NULL; mpBtnBrowseMenuLogo = NULL;
	mpTxtMenuZoomSnd = NULL; mpBtnBrowseMenuZoom = NULL; mpBtnTestMenuZoom = NULL;
	mpTxtMenuAudioVol = NULL; mpBtnMenuAudioStop = NULL;
	mpTxtMenuBgFov = NULL; mpChkMenuCommentary = NULL;

	mpCardInventory = NULL; mpLblInventoryTitle = NULL;
	mpTxtInvFadeIn = NULL; mpTxtInvFadeOut = NULL; mpTxtInvDefFont = NULL; mpTxtInvHdrFont = NULL;
	mpTxtGrabForce = NULL; mpTxtGrabTorque = NULL; mpTxtGrabMinMass = NULL; mpTxtGrabMaxMass = NULL;
	mpBtnEditInvHps = NULL;
	mpBtnOpenInvDesigner = NULL;
	mlActiveUiStudioTab = 0;
	mpUiStudioBar = mpUiStudioBarDiv = NULL;
	for(int i = 0; i < 3; ++i) mvBtnUiStudioTab[i] = NULL;
	mpInvDesigner = NULL;
	mpMainMenuDesigner = NULL;
	mpJournalDesigner = NULL;
}

cProjectFullConversionPanel::~cProjectFullConversionPanel()
{
	StopAllAudition();
	DestroyLanternIconGfx();
	if(mpInvDesigner)      { hplDelete(mpInvDesigner);      mpInvDesigner = NULL; }
	if(mpMainMenuDesigner) { hplDelete(mpMainMenuDesigner); mpMainMenuDesigner = NULL; }
	if(mpJournalDesigner)  { hplDelete(mpJournalDesigner);  mpJournalDesigner = NULL; }
	if(mpWhiteGfx && mpSet && mpSet->GetGui())
	{
		mpSet->GetGui()->DestroyGfx(mpWhiteGfx);
		mpWhiteGfx = NULL;
	}
}

//--------------------------------------------------------------------
// Layout Creation (Modern Dark Studio Cards + HiDPI Icons)
//--------------------------------------------------------------------

void cProjectFullConversionPanel::InitLayout()
{
	if(mpSet == NULL || mpParent == NULL) return;
	mpWhiteGfx = mpSet->GetGui()->CreateGfxFilledRect(cColor(1, 1, 1, 1), eGuiMaterial_Alpha);

	cEngine* pEng = mpEditor->GetEngine();
	auto SetBtnIcon = [pEng](cWidgetButton* apBtn, const char* asIcon, float afSz = 14.0f)
	{
		if(apBtn == NULL) return;
		if(cGuiGfxElement* pGfx = cToolhubTheme::LoadHiDpiIcon(pEng, asIcon, cVector2f(afSz, afSz)))
			apBtn->SetImage(pGfx, false);
	};

	auto MakeCard = [&](iWidget* apParentW, const tWString& asTitle, cWidgetLabel*& apOutTitle, const cColor& aAccent = cColor(0.36f, 0.68f, 0.98f, 1.0f)) -> cWidgetFrame*
	{
		cWidgetFrame* pCard = mpSet->CreateWidgetFrame(cVector3f(0, 0, 1.0f), cVector2f(440, 300), true, apParentW);
		pCard->SetDrawBackground(true);
		mvThemedCards.push_back(pCard);

		cWidgetFrame* pBar = mpSet->CreateWidgetFrame(cVector3f(0.0f, 0.0f, 1.2f), cVector2f(440.0f, 3.0f), false, pCard);
		pBar->SetDrawBackground(true);
		pBar->SetBackGroundColor(aAccent);

		apOutTitle = mpSet->CreateWidgetLabel(cVector3f(14.0f, 11.0f, 1.0f), cVector2f(390.0f, 18.0f), asTitle, pCard);
		apOutTitle->SetDefaultFontSize(cVector2f(12.2f, 12.2f));
		apOutTitle->SetDefaultFontColor(aAccent);

		cWidgetFrame* pDiv = mpSet->CreateWidgetFrame(cVector3f(14.0f, 33.0f, 1.0f), cVector2f(412.0f, 1.0f), false, pCard);
		pDiv->SetDrawBackground(true);
		mvThemedDividers.push_back(pDiv);
		return pCard;
	};

	auto AddField = [&](iWidget* apCard, float afY, const tWString& asLabel, const tWString& asDef, float afLblW = 148.0f, float afBoxW = 210.0f, float afX = 14.0f) -> cWidgetTextBox*
	{
		cWidgetLabel* pLbl = mpSet->CreateWidgetLabel(cVector3f(afX, afY + 3.0f, 1.0f), cVector2f(afLblW, 18.0f), asLabel, apCard);
		pLbl->SetDefaultFontSize(cVector2f(11.2f, 11.2f));
		mvThemedBodyLabels.push_back(pLbl);

		cWidgetTextBox* pTxt = mpSet->CreateWidgetTextBox(cVector3f(afX + afLblW + 4.0f, afY, 1.0f), cVector2f(afBoxW, 22.0f), asDef, apCard);
		pTxt->SetCallbackOnLostFocus(false);
		pTxt->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(Field_Changed));
		return pTxt;
	};

	auto AddWheelField = [&](iWidget* apCard, float afX, float afY, float afW, const tWString& asLabel,
							 const tWString& asDef, float afStep, float afMin, float afMax, int alDecimals = 2,
							 bool abHasMin = true, bool abHasMax = true) -> cWidgetTextBox*
	{
		cWidgetLabel* pLbl = mpSet->CreateWidgetLabel(cVector3f(afX, afY, 1.0f), cVector2f(afW, 15.0f), asLabel, apCard);
		pLbl->SetDefaultFontSize(cVector2f(10.8f, 10.8f));
		mvThemedMutedLabels.push_back(pLbl);

		cWidgetTextBox* pTxt = mpSet->CreateWidgetTextBox(cVector3f(afX, afY + 16.0f, 1.0f), cVector2f(afW, 22.0f), asDef, apCard,
														  eWidgetTextBoxInputType_Numeric, afStep, true);
		if(abHasMin) pTxt->SetLowerBound(true, afMin);
		if(abHasMax) pTxt->SetUpperBound(true, afMax);
		pTxt->SetDecimals(alDecimals);
		pTxt->SetCallbackOnLostFocus(false);
		pTxt->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(Field_Changed));
		pTxt->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(Field_Changed));
		return pTxt;
	};

	auto AddSoundPickerRow = [&](iWidget* apCard, float afX, float afY, const tWString& asLabel, const tWString& asDef,
								 cWidgetTextBox*& apOutBox, float afLblW = 122.0f, float afBoxW = 186.0f) -> cWidgetButton*
	{
		cWidgetLabel* pLbl = mpSet->CreateWidgetLabel(cVector3f(afX, afY + 3.0f, 1.0f), cVector2f(afLblW, 18.0f), asLabel, apCard);
		pLbl->SetDefaultFontSize(cVector2f(11.0f, 11.0f));
		mvThemedBodyLabels.push_back(pLbl);

		apOutBox = mpSet->CreateWidgetTextBox(cVector3f(afX + afLblW + 4.0f, afY, 1.0f), cVector2f(afBoxW, 22.0f), asDef, apCard);
		apOutBox->SetCallbackOnLostFocus(false);
		apOutBox->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(Field_Changed));

		cWidgetButton* pBr = mpSet->CreateWidgetButton(cVector3f(afX + afLblW + afBoxW + 8.0f, afY, 1.0f), cVector2f(28.0f, 22.0f), _W("..."), apCard);
		pBr->SetToolTip(_W("Browse for a .snt, .ogg, or .wav sound file"));
		pBr->SetToolTipEnabled(true);
		pBr->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(SoundBrowse_Pressed));
		mmapBrowseSndBtnToBox[pBr] = apOutBox;

		cWidgetButton* pPlay = mpSet->CreateWidgetButton(cVector3f(afX + afLblW + afBoxW + 40.0f, afY, 1.0f), cVector2f(48.0f, 22.0f), _W("Play"), apCard);
		pPlay->SetToolTip(_W("Play / Stop live audio preview inside Toolhub"));
		pPlay->SetToolTipEnabled(true);
		pPlay->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(SoundTest_Pressed));
		mmapTestBtnToBox[pPlay] = apOutBox;
		return pPlay;
	};

	mpRoot = mpSet->CreateWidgetFrame(cVector3f(0, 0, 1.0f), cVector2f(900, 560), false, mpParent);
	mpRoot->SetDrawBackground(true);

	// ================================================================
	// Top Action Strip (FC Status + Save / Launchers / Play FC)
	// ================================================================
	mpHeaderBar = mpSet->CreateWidgetFrame(cVector3f(0, 0, 2.0f), cVector2f(900, kFcHeaderH), false, mpRoot);
	mpHeaderBar->SetDrawBackground(true);

	mpHeaderDivider = mpSet->CreateWidgetFrame(cVector3f(0, kFcHeaderH - 1.0f, 3.0f), cVector2f(900, 1.0f), false, mpHeaderBar);
	mpHeaderDivider->SetDrawBackground(true);

	mpLblHeaderTitle = mpSet->CreateWidgetLabel(cVector3f(14.0f, 6.0f, 1.0f), cVector2f(360.0f, 18.0f), _W("FULL CONVERSION STUDIO"), mpHeaderBar);
	mpLblHeaderTitle->SetDefaultFontSize(cVector2f(13.0f, 13.0f));
	mvThemedTitles.push_back(mpLblHeaderTitle);

	mpLblHeaderSub = mpSet->CreateWidgetLabel(cVector3f(14.0f, 24.0f, 1.0f), cVector2f(420.0f, 16.0f), _W("Edit main_init.cfg, resources.cfg, game.cfg & menu.cfg visually"), mpHeaderBar);
	mpLblHeaderSub->SetDefaultFontSize(cVector2f(10.5f, 10.5f));
	mvThemedMutedLabels.push_back(mpLblHeaderSub);

	mpBtnSaveFC = mpSet->CreateWidgetButton(cVector3f(0, 9.0f, 1.0f), cVector2f(122.0f, 26.0f), _W("Save FC Configs"), mpHeaderBar);
	SetBtnIcon(mpBtnSaveFC, "ui_save");
	mpBtnSaveFC->SetToolTip(_W("Write all changes cleanly to main_init.cfg, resources.cfg, game.cfg & menu.cfg"));
	mpBtnSaveFC->SetToolTipEnabled(true);
	mpBtnSaveFC->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnSaveFC_Pressed));

	mpBtnReloadFC = mpSet->CreateWidgetButton(cVector3f(0, 9.0f, 1.0f), cVector2f(82.0f, 26.0f), _W("Reload"), mpHeaderBar);
	SetBtnIcon(mpBtnReloadFC, "ui_reload");
	mpBtnReloadFC->SetToolTip(_W("Reload FC .cfg files from disk (discards unsaved edits)"));
	mpBtnReloadFC->SetToolTipEnabled(true);
	mpBtnReloadFC->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnReloadFC_Pressed));

	mpBtnGenLaunchers = mpSet->CreateWidgetButton(cVector3f(0, 9.0f, 1.0f), cVector2f(134.0f, 26.0f), _W("Build Launchers"), mpHeaderBar);
	SetBtnIcon(mpBtnGenLaunchers, "ui_export");
	mpBtnGenLaunchers->SetToolTip(_W("Generate standalone Windows (.bat) and Linux (.sh) launchers for this Full Conversion"));
	mpBtnGenLaunchers->SetToolTipEnabled(true);
	mpBtnGenLaunchers->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnGenLaunchers_Pressed));

	mpBtnPlayFullMenu = mpSet->CreateWidgetButton(cVector3f(0, 9.0f, 1.0f), cVector2f(130.0f, 26.0f), _W("Play FC (Menu)"), mpHeaderBar);
	SetBtnIcon(mpBtnPlayFullMenu, "ui_star");
	mpBtnPlayFullMenu->SetToolTip(_W("Launch Amnesia with this Full Conversion's main_init.cfg to test your Main Menu, Logo, Music & Gameplay!"));
	mpBtnPlayFullMenu->SetToolTipEnabled(true);
	mpBtnPlayFullMenu->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnPlayFullMenu_Pressed));

	mpBtnPlayFcDev = mpSet->CreateWidgetButton(cVector3f(0, 9.0f, 1.0f), cVector2f(114.0f, 26.0f), _W("Play FC Dev"), mpHeaderBar);
	SetBtnIcon(mpBtnPlayFcDev, "ui_wand");
	mpBtnPlayFcDev->SetToolTip(_W("Boot straight into the StartMap with this FC's game.cfg, resources.cfg & F1 Debug Menu"));
	mpBtnPlayFcDev->SetToolTipEnabled(true);
	mpBtnPlayFcDev->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnPlayFcDev_Pressed));

	// ================================================================
	// Upgrade Card (shown when a Custom Story is selected instead of an FC)
	// ================================================================
	mpUpgradeBackdrop = mpSet->CreateWidgetFrame(cVector3f(0, kFcHeaderH, 1.5f), cVector2f(900, 500), false, mpRoot);
	mpUpgradeBackdrop->SetDrawBackground(true);

	mpUpgradeCard = mpSet->CreateWidgetFrame(cVector3f(140, 60, 2.0f), cVector2f(580, 290), true, mpUpgradeBackdrop);
	mpUpgradeCard->SetDrawBackground(true);
	mvThemedCards.push_back(mpUpgradeCard);

	mpUpgradeAccent = mpSet->CreateWidgetFrame(cVector3f(0, 0, 2.5f), cVector2f(580, 3.0f), false, mpUpgradeCard);
	mpUpgradeAccent->SetDrawBackground(true);

	mpLblUpgradeBadge = mpSet->CreateWidgetLabel(cVector3f(24.0f, 18.0f, 1.0f), cVector2f(320.0f, 16.0f), _W("FULL CONVERSION ENGINE STUDIO"), mpUpgradeCard);
	mpLblUpgradeBadge->SetDefaultFontSize(cVector2f(11.0f, 11.0f));
	mvThemedTitles.push_back(mpLblUpgradeBadge);

	mpLblUpgradeTitle = mpSet->CreateWidgetLabel(cVector3f(24.0f, 40.0f, 1.0f), cVector2f(532.0f, 26.0f), _W("Unlock Custom Lantern, Physics, Sounds & Main Menu"), mpUpgradeCard);
	mpLblUpgradeTitle->SetDefaultFontSize(cVector2f(15.5f, 15.5f));
	mvThemedBodyLabels.push_back(mpLblUpgradeTitle);

	mpLblUpgradeBody = mpSet->CreateWidgetLabel(cVector3f(24.0f, 76.0f, 1.0f), cVector2f(532.0f, 128.0f),
		_W("Standard Custom Stories run inside Amnesia's stock config files and cannot customize the Lantern, Player movement, Character sounds, Inventory, or Main Menu.\n\n"
		   "Upgrade this story to a standalone Full Conversion (non-destructive copy into its own top-level mod folder with main_init.cfg, resources.cfg, game.cfg, menu.cfg, and .bat/.sh launchers) or create a brand-new Full Conversion from scratch!"),
		mpUpgradeCard);
	mpLblUpgradeBody->SetWordWrap(true);
	mpLblUpgradeBody->SetDefaultFontSize(cVector2f(12.0f, 12.0f));
	mvThemedMutedLabels.push_back(mpLblUpgradeBody);

	mpBtnUpgradeStory = mpSet->CreateWidgetButton(cVector3f(24.0f, 224.0f, 1.0f), cVector2f(276.0f, 34.0f), _W("Upgrade Story to Full Conversion"), mpUpgradeCard);
	SetBtnIcon(mpBtnUpgradeStory, "ui_wand", 16.0f);
	mpBtnUpgradeStory->SetDefaultFontSize(cVector2f(12.0f, 12.0f));
	mpBtnUpgradeStory->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnUpgradeStory_Pressed));

	mpBtnCreateNewFC = mpSet->CreateWidgetButton(cVector3f(312.0f, 224.0f, 1.0f), cVector2f(244.0f, 34.0f), _W("New Full Conversion..."), mpUpgradeCard);
	SetBtnIcon(mpBtnCreateNewFC, "ui_folder_plus", 16.0f);
	mpBtnCreateNewFC->SetDefaultFontSize(cVector2f(12.0f, 12.0f));
	mpBtnCreateNewFC->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnCreateNewFC_Pressed));

	// ================================================================
	// Left Navigation Rail (5 Studio Categories with Icons)
	// ================================================================
	mpNavRail = mpSet->CreateWidgetFrame(cVector3f(0, kFcHeaderH, 1.5f), cVector2f(kFcNavW, 500), false, mpRoot);
	mpNavRail->SetDrawBackground(true);

	mpNavDivider = mpSet->CreateWidgetFrame(cVector3f(kFcNavW - 1.0f, 0, 2.0f), cVector2f(1.0f, 500), false, mpNavRail);
	mpNavDivider->SetDrawBackground(true);

	mpLblNavHeader = mpSet->CreateWidgetLabel(cVector3f(14.0f, 12.0f, 1.0f), cVector2f(kFcNavW - 24.0f, 16.0f), _W("MOD MODULES"), mpNavRail);
	mpLblNavHeader->SetDefaultFontSize(cVector2f(11.0f, 11.0f));
	mvThemedMutedLabels.push_back(mpLblNavHeader);

	static const wchar_t* kNavLabels[eFcSec_Count] = {
		L"  Core & Resources",
		L"  Player Settings",
		L"  Inventory & Main Menu",
		L"  Menu & UI Studio"
	};
	static const char* kNavIcons[eFcSec_Count] = {
		"ui_tab_project",
		"editmode_areas",
		"ui_star",
		"ui_wand"
	};

	for(int i = 0; i < eFcSec_Count; ++i)
	{
		float fY = 36.0f + (float)i * 44.0f;
		mvBtnNav[i] = mpSet->CreateWidgetButton(cVector3f(10.0f, fY, 1.0f), cVector2f(kFcNavW - 20.0f, 36.0f), kNavLabels[i], mpNavRail, true);
		mvBtnNav[i]->SetDefaultFontSize(cVector2f(12.0f, 12.0f));
		mvBtnNav[i]->SetUserValue(i);
		SetBtnIcon(mvBtnNav[i], kNavIcons[i], 15.0f);
		mvBtnNav[i]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(NavBtn_Pressed));

		mvNavAccent[i] = mpSet->CreateWidgetFrame(cVector3f(4.0f, fY + 4.0f, 2.0f), cVector2f(3.0f, 28.0f), false, mpNavRail);
		mvNavAccent[i]->SetDrawBackground(true);
		mvNavAccent[i]->SetVisible(i == 0);
	}

	mpLblNavFooter = mpSet->CreateWidgetLabel(cVector3f(14.0f, 300.0f, 1.0f), cVector2f(kFcNavW - 28.0f, 96.0f),
		_W("Tip: Every change patches your FC's XML configs cleanly without wiping untouched HPL2 engine settings."),
		mpNavRail);
	mpLblNavFooter->SetWordWrap(true);
	mpLblNavFooter->SetDefaultFontSize(cVector2f(10.5f, 10.5f));
	mvThemedMutedLabels.push_back(mpLblNavFooter);

	// ================================================================
	// Right Content Host + 4 Section Panels
	// ================================================================
	mpContentHost = mpSet->CreateWidgetFrame(cVector3f(kFcNavW, kFcHeaderH, 1.0f), cVector2f(700, 500), false, mpRoot);
	mpContentHost->SetDrawBackground(true);

	for(int i = 0; i < eFcSec_Count; ++i)
	{
		bool bScrollV = (i == eFcSec_Player || i == eFcSec_MenuInv);
		mvSecFrames[i] = mpSet->CreateWidgetFrame(cVector3f(0, 0, 1.0f), cVector2f(700, 500), false, mpContentHost, false, bScrollV);
		mvSecFrames[i]->SetDrawBackground(false);
		mvSecFrames[i]->SetVisible(i == 0);
		mvSecFrames[i]->SetEnabled(i == 0);
	}

	const cColor colSky   (0.36f, 0.68f, 0.98f, 1.0f);
	const cColor colCyan  (0.18f, 0.82f, 0.92f, 1.0f);
	const cColor colEmr   (0.18f, 0.84f, 0.56f, 1.0f);
	const cColor colAmber (0.96f, 0.68f, 0.20f, 1.0f);
	const cColor colViolet(0.68f, 0.50f, 0.98f, 1.0f);
	const cColor colRose  (0.94f, 0.42f, 0.60f, 1.0f);
	const cColor colCrim  (0.90f, 0.28f, 0.34f, 1.0f);

	// ================================================================
	// SECTION 0: Core & Resources (main_init.cfg + resources.cfg)
	// ================================================================
	{
		mpCardCoreInfo = MakeCard(mvSecFrames[eFcSec_Core], _W("MAIN INIT CONFIGURATION (main_init.cfg)"), mpLblCoreInfoTitle, colSky);
		mpTxtFcGameName    = AddField(mpCardCoreInfo, 44.0f,  _W("Game Window Title:"),   _W("My Full Conversion"), 142.0f, 224.0f);
		mpTxtFcSaveFolder  = AddField(mpCardCoreInfo, 76.0f,  _W("Isolated Save Folder:"), _W("MyFC_Saves"),        142.0f, 224.0f);
		mpTxtFcStartMap    = AddField(mpCardCoreInfo, 108.0f, _W("Start Map File:"),       _W("01_start.map"),      142.0f, 224.0f);
		mpTxtFcStartFolder = AddField(mpCardCoreInfo, 140.0f, _W("Start Map Folder:"),     _W("maps/"),             142.0f, 224.0f);
		mpTxtFcStartPos    = AddField(mpCardCoreInfo, 172.0f, _W("Start PlayerPos:"),      _W("PlayerStartArea_1"), 142.0f, 224.0f);

		mpChkFcHardMode = mpSet->CreateWidgetCheckBox(cVector3f(14.0f, 208.0f, 1.0f), cVector2f(280.0f, 20.0f), _W("Allow Hard Mode (Variables.AllowHardMode)"), mpCardCoreInfo);
		mpChkFcHardMode->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(Field_Changed));

		mpBtnOpenFcLang = mpSet->CreateWidgetButton(cVector3f(14.0f, 244.0f, 1.0f), cVector2f(174.0f, 28.0f), _W("Edit english.lang"), mpCardCoreInfo);
		SetBtnIcon(mpBtnOpenFcLang, "ui_lang");
		mpBtnOpenFcLang->SetToolTip(_W("Open this Full Conversion's main english.lang in the Lang Editor"));
		mpBtnOpenFcLang->SetToolTipEnabled(true);
		mpBtnOpenFcLang->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnOpenFcLang_Pressed));

		mpBtnOpenFcBaseLang = mpSet->CreateWidgetButton(cVector3f(194.0f, 244.0f, 1.0f), cVector2f(184.0f, 28.0f), _W("Edit base_english.lang"), mpCardCoreInfo);
		SetBtnIcon(mpBtnOpenFcBaseLang, "ui_code");
		mpBtnOpenFcBaseLang->SetToolTip(_W("Open base_english.lang (Main Menu buttons, HUD & Options text)"));
		mpBtnOpenFcBaseLang->SetToolTipEnabled(true);
		mpBtnOpenFcBaseLang->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnOpenFcBaseLang_Pressed));

		// Resources Card
		mpCardResources = MakeCard(mvSecFrames[eFcSec_Core], _W("RESOURCE SEARCH PATHS (resources.cfg)"), mpLblResTitle, colCyan);
		cWidgetLabel* pResHint = mpSet->CreateWidgetLabel(cVector3f(14.0f, 40.0f, 1.0f), cVector2f(380.0f, 30.0f),
			_W("Paths listed first override stock Amnesia assets automatically. Keep your FC folders at the top!"), mpCardResources);
		pResHint->SetWordWrap(true);
		pResHint->SetDefaultFontSize(cVector2f(10.5f, 10.5f));
		mvThemedMutedLabels.push_back(pResHint);

		mpLstResDirs = mpSet->CreateWidgetListBox(cVector3f(14.0f, 74.0f, 1.0f), cVector2f(380.0f, 210.0f), mpCardResources);
		mpLstResDirs->SetBackgroundZ(0.001f);

		mpTxtNewResDir = mpSet->CreateWidgetTextBox(cVector3f(14.0f, 292.0f, 1.0f), cVector2f(220.0f, 24.0f), _W("/custom_assets"), mpCardResources);
		mpTxtNewResDir->SetCallbackOnLostFocus(false);

		mpBtnAddResDir = mpSet->CreateWidgetButton(cVector3f(240.0f, 292.0f, 1.0f), cVector2f(74.0f, 24.0f), _W("+ Add"), mpCardResources);
		mpBtnAddResDir->SetAccentColor(colEmr);
		mpBtnAddResDir->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnAddResDir_Pressed));

		mpBtnRemResDir = mpSet->CreateWidgetButton(cVector3f(318.0f, 292.0f, 1.0f), cVector2f(76.0f, 24.0f), _W("Remove"), mpCardResources);
		mpBtnRemResDir->SetAccentColor(colCrim);
		SetBtnIcon(mpBtnRemResDir, "ui_trash", 12.0f);
		mpBtnRemResDir->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnRemResDir_Pressed));

		mpBtnSyncResDirs = mpSet->CreateWidgetButton(cVector3f(14.0f, 324.0f, 1.0f), cVector2f(380.0f, 26.0f), _W("Auto-Sync All FC Asset Folders to Top"), mpCardResources);
		SetBtnIcon(mpBtnSyncResDirs, "ui_sync");
		mpBtnSyncResDirs->SetToolTip(_W("Ensure your FC's maps, entities, static_objects, textures, sounds, music, particles & graphics are listed first"));
		mpBtnSyncResDirs->SetToolTipEnabled(true);
		mpBtnSyncResDirs->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnSyncResDirs_Pressed));
	}

	// ================================================================
	// SECTION 1: Unified Player Settings Studio
	// (Character Presets + Body/Physics + Movement/Sanity + Lantern/Item + Darkness + Character Sounds)
	// ================================================================
	{
		cWidgetFrame* pSecP = mvSecFrames[eFcSec_Player];

		// ---- Card 1 (Full-width): Character Presets & Custom Profiles ----
		mpCardPlayerPresets = MakeCard(pSecP, _W("CHARACTER PRESETS & CUSTOM PROFILES"), mpLblPlayerPresetsTitle, colSky);

		cWidgetLabel* pLblBuilt = mpSet->CreateWidgetLabel(cVector3f(14.0f, 44.0f, 1.0f), cVector2f(64.0f, 18.0f), _W("Built-in:"), mpCardPlayerPresets);
		pLblBuilt->SetDefaultFontSize(cVector2f(11.0f, 11.0f));
		mvThemedMutedLabels.push_back(pLblBuilt);

		mvBtnPlayerPreset[0] = mpSet->CreateWidgetButton(cVector3f(80.0f, 40.0f, 1.0f), cVector2f(124.0f, 26.0f), _W("Daniel (TDD)"), mpCardPlayerPresets);
		mvBtnPlayerPreset[0]->SetAccentColor(colSky);
		mvBtnPlayerPreset[0]->SetUserValue(0);
		mvBtnPlayerPreset[0]->SetToolTip(_W("Authentic Amnesia: The Dark Descent player physics, sanity, oil lantern & Daniel sounds"));
		mvBtnPlayerPreset[0]->SetToolTipEnabled(true);
		mvBtnPlayerPreset[0]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(PlayerPreset_Pressed));

		mvBtnPlayerPreset[1] = mpSet->CreateWidgetButton(cVector3f(210.0f, 40.0f, 1.0f), cVector2f(110.0f, 26.0f), _W("Justine"), mpCardPlayerPresets);
		mvBtnPlayerPreset[1]->SetAccentColor(colViolet);
		mvBtnPlayerPreset[1]->SetUserValue(1);
		mvBtnPlayerPreset[1]->SetToolTip(_W("Amnesia: Justine profile (nimbler movement, slightly shorter height & Justine voice/react sounds)"));
		mvBtnPlayerPreset[1]->SetToolTipEnabled(true);
		mvBtnPlayerPreset[1]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(PlayerPreset_Pressed));

		mvBtnPlayerPreset[2] = mpSet->CreateWidgetButton(cVector3f(326.0f, 40.0f, 1.0f), cVector2f(184.0f, 26.0f), _W("Oswald Mandus (AMFP)"), mpCardPlayerPresets);
		mvBtnPlayerPreset[2]->SetAccentColor(colAmber);
		mvBtnPlayerPreset[2]->SetUserValue(2);
		mvBtnPlayerPreset[2]->SetToolTip(_W("A Machine for Pigs profile (heavier stride, electric infinite-oil lantern & AMFP config values when AMFP is mounted)"));
		mvBtnPlayerPreset[2]->SetToolTipEnabled(true);
		mvBtnPlayerPreset[2]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(PlayerPreset_Pressed));

		// Row 2 inside Presets card: Custom Saved Profiles
		cWidgetLabel* pLblCust = mpSet->CreateWidgetLabel(cVector3f(14.0f, 76.0f, 1.0f), cVector2f(64.0f, 18.0f), _W("Custom:"), mpCardPlayerPresets);
		pLblCust->SetDefaultFontSize(cVector2f(11.0f, 11.0f));
		mvThemedMutedLabels.push_back(pLblCust);

		mpCmbCustomPresets = mpSet->CreateWidgetComboBox(cVector3f(80.0f, 72.0f, 1.0f), cVector2f(196.0f, 24.0f), _W(""), mpCardPlayerPresets);
		mpBtnLoadCustomPreset = mpSet->CreateWidgetButton(cVector3f(282.0f, 72.0f, 1.0f), cVector2f(64.0f, 24.0f), _W("Load"), mpCardPlayerPresets);
		mpBtnLoadCustomPreset->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnLoadCustomPreset_Pressed));

		mpBtnDelCustomPreset = mpSet->CreateWidgetButton(cVector3f(350.0f, 72.0f, 1.0f), cVector2f(68.0f, 24.0f), _W("Delete"), mpCardPlayerPresets);
		mpBtnDelCustomPreset->SetAccentColor(colCrim);
		mpBtnDelCustomPreset->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnDelCustomPreset_Pressed));

		mpTxtCustomPresetName = mpSet->CreateWidgetTextBox(cVector3f(436.0f, 72.0f, 1.0f), cVector2f(164.0f, 24.0f), _W("My Character"), mpCardPlayerPresets);
		mpTxtCustomPresetName->SetCallbackOnLostFocus(false);

		mpBtnSaveCustomPreset = mpSet->CreateWidgetButton(cVector3f(606.0f, 72.0f, 1.0f), cVector2f(116.0f, 24.0f), _W("Save Preset"), mpCardPlayerPresets);
		mpBtnSaveCustomPreset->SetAccentColor(colEmr);
		SetBtnIcon(mpBtnSaveCustomPreset, "ui_save", 12.0f);
		mpBtnSaveCustomPreset->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnSaveCustomPreset_Pressed));

		// ---- Card 2 (Row 2 Left): Camera, Body & Physics ----
		mpCardPlayerBody = MakeCard(pSecP, _W("CAMERA, BODY & PHYSICS (Player_Body)"), mpLblPlayerBodyTitle, colCyan);
		const float kC0 = 14.0f, kC1 = 226.0f, kCW = 200.0f;
		mpTxtPlFov      = AddWheelField(mpCardPlayerBody, kC0,  44.0f, kCW, _W("Camera FOV (deg)"),      _W("70.0"),  1.0f,   40.0f, 120.0f, 1);
		mpTxtPlMass     = AddWheelField(mpCardPlayerBody, kC1,  44.0f, kCW, _W("Body Mass (kg)"),        _W("70.0"),  5.0f,   20.0f, 200.0f, 1);
		mpTxtPlNearClip = AddWheelField(mpCardPlayerBody, kC0, 100.0f, kCW, _W("Near Clip Plane"),       _W("0.050"), 0.01f,  0.01f,   1.0f, 3);
		mpTxtPlFarClip  = AddWheelField(mpCardPlayerBody, kC1, 100.0f, kCW, _W("Far Clip Plane"),        _W("400.0"), 10.0f,  20.0f, 2000.0f, 1);
		mpTxtPlCrouchY  = AddWheelField(mpCardPlayerBody, kC0, 156.0f, kCW, _W("Crouch Height (m)"),     _W("1.10"),  0.05f,  0.40f,  2.00f, 2);
		mpTxtPlCamAddY  = AddWheelField(mpCardPlayerBody, kC1, 156.0f, kCW, _W("Camera Offset Y (m)"),   _W("-0.05"), 0.02f, -0.60f,  0.60f, 2);
		mpTxtPlGravityY = AddWheelField(mpCardPlayerBody, kC0, 212.0f, kCW, _W("Gravity Force Y"),       _W("-20.0"), 1.0f,  -45.0f,  -5.0f, 1);

		cWidgetLabel* pLblSz = mpSet->CreateWidgetLabel(cVector3f(kC0, 274.0f, 1.0f), cVector2f(380.0f, 16.0f), _W("STANDING BODY DIMENSIONS (WIDTH / HEIGHT / DEPTH)"), mpCardPlayerBody);
		pLblSz->SetDefaultFontSize(cVector2f(10.5f, 10.5f));
		pLblSz->SetDefaultFontColor(colCyan);
		mpTxtPlSizeX = AddWheelField(mpCardPlayerBody,  14.0f, 294.0f, 130.0f, _W("Width (m)"),  _W("0.80"), 0.05f, 0.20f, 2.00f, 2);
		mpTxtPlSizeY = AddWheelField(mpCardPlayerBody, 154.0f, 294.0f, 130.0f, _W("Height (m)"), _W("1.70"), 0.05f, 0.60f, 3.00f, 2);
		mpTxtPlSizeZ = AddWheelField(mpCardPlayerBody, 294.0f, 294.0f, 130.0f, _W("Depth (m)"),  _W("0.80"), 0.05f, 0.20f, 2.00f, 2);

		// ---- Card 3 (Row 2 Right): Movement, Sanity & Fall Damage ----
		mpCardPlayerMove = MakeCard(pSecP, _W("MOVEMENT, SANITY & FALL DAMAGE"), mpLblPlayerMoveTitle, colEmr);
		mpTxtPlFwdSpeed       = AddWheelField(mpCardPlayerMove, kC0,  44.0f, kCW, _W("Walk Forward Speed"),   _W("2.50"),  0.10f,  0.50f,  10.0f, 2);
		mpTxtPlBackSpeed      = AddWheelField(mpCardPlayerMove, kC1,  44.0f, kCW, _W("Walk Backward Speed"),  _W("2.00"),  0.10f,  0.50f,  10.0f, 2);
		mpTxtPlSideSpeed      = AddWheelField(mpCardPlayerMove, kC0, 100.0f, kCW, _W("Walk Strafe Speed"),    _W("2.25"),  0.10f,  0.50f,  10.0f, 2);
		mpTxtPlRunMul         = AddWheelField(mpCardPlayerMove, kC1, 100.0f, kCW, _W("Sprint Speed Mult"),    _W("1.70"),  0.05f,  1.00f,   3.5f, 2);
		mpTxtPlCrouchMul      = AddWheelField(mpCardPlayerMove, kC0, 156.0f, kCW, _W("Crouch Speed Mult"),    _W("0.65"),  0.05f,  0.20f,   1.5f, 2);
		mpTxtPlJumpForce      = AddWheelField(mpCardPlayerMove, kC1, 156.0f, kCW, _W("Jump Start Force"),     _W("280.0"), 10.0f,  50.0f, 600.0f, 1);
		mpTxtPlMaxStep        = AddWheelField(mpCardPlayerMove, kC0, 212.0f, kCW, _W("Max Stair Step (m)"),   _W("0.35"),  0.05f,  0.10f,   1.0f, 2);
		mpTxtPlSanityRegain   = AddWheelField(mpCardPlayerMove, kC1, 212.0f, kCW, _W("Sanity Regain / s"),    _W("0.50"),  0.05f,  0.00f,   5.0f, 2);
		mpTxtPlSanityFxStart  = AddWheelField(mpCardPlayerMove, kC0, 268.0f, kCW, _W("Sanity FX Threshold"),  _W("65.0"),  1.0f,   0.0f, 100.0f, 1);
		mpTxtPlSanityLow      = AddWheelField(mpCardPlayerMove, kC1, 268.0f, kCW, _W("Sanity Low Limit"),     _W("25.0"),  1.0f,   0.0f, 100.0f, 1);
		mpTxtPlNearEnemyDrain = AddWheelField(mpCardPlayerMove, kC0, 324.0f, kCW, _W("Near Enemy Drain"),     _W("2.00"),  0.10f,  0.00f,  10.0f, 2);
		mpTxtPlFallMinSpeed   = AddWheelField(mpCardPlayerMove, kC1, 324.0f, kCW, _W("Fall Dmg Min Speed"),   _W("10.0"),  0.5f,   2.0f,  30.0f, 1);
		mpTxtPlFallMinDmg     = AddWheelField(mpCardPlayerMove, kC0, 380.0f, kCW, _W("Fall Dmg Min Amount"),  _W("10.0"),  1.0f,   0.0f, 100.0f, 1);

		// ---- Card 4 (Row 3 Left): Handheld Lantern & Item Model ----
		mpCardLantern = MakeCard(pSecP, _W("HANDHELD LANTERN & ITEM MODEL (Player_Lantern)"), mpLblLanternTitle, colAmber);

		// Live Inventory Icon Preview + Entity Selector + Open in Model Editor
		mpFrmLanternIconCard = mpSet->CreateWidgetFrame(cVector3f(14.0f, 40.0f, 1.0f), cVector2f(412.0f, 84.0f), true, mpCardLantern);
		mpFrmLanternIconCard->SetDrawBackground(true);

		mpFrmLanternIcon = mpSet->CreateWidgetFrame(cVector3f(8.0f, 8.0f, 1.2f), cVector2f(68.0f, 68.0f), true, mpFrmLanternIconCard);
		mpFrmLanternIcon->SetDrawBackground(true);
		mpFrmLanternIcon->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(LanternIcon_OnDraw));

		cWidgetLabel* pLblEnt = mpSet->CreateWidgetLabel(cVector3f(84.0f, 6.0f, 1.0f), cVector2f(260.0f, 15.0f), _W("Lantern / Hand Item Entity (.ent):"), mpFrmLanternIconCard);
		pLblEnt->SetDefaultFontSize(cVector2f(10.8f, 10.8f));
		mvThemedMutedLabels.push_back(pLblEnt);

		mpTxtLanternEntity = mpSet->CreateWidgetTextBox(cVector3f(84.0f, 23.0f, 1.0f), cVector2f(250.0f, 22.0f), _W("entities/item/lantern/lantern.ent"), mpFrmLanternIconCard);
		mpTxtLanternEntity->SetCallbackOnLostFocus(false);
		mpTxtLanternEntity->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(Field_Changed));

		mpBtnBrowseLanternEnt = mpSet->CreateWidgetButton(cVector3f(338.0f, 23.0f, 1.0f), cVector2f(66.0f, 22.0f), _W("Browse"), mpFrmLanternIconCard);
		mpBtnBrowseLanternEnt->SetToolTip(_W("Pick a lantern or custom item .ent file to preview its Inventory Icon and edit in Model Editor"));
		mpBtnBrowseLanternEnt->SetToolTipEnabled(true);
		mpBtnBrowseLanternEnt->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnBrowseLanternEnt_Pressed));

		mpBtnOpenLanternModel = mpSet->CreateWidgetButton(cVector3f(84.0f, 51.0f, 1.0f), cVector2f(178.0f, 25.0f), _W("Open in Model Editor"), mpFrmLanternIconCard);
		mpBtnOpenLanternModel->SetAccentColor(colCyan);
		SetBtnIcon(mpBtnOpenLanternModel, "ui_open", 12.0f);
		mpBtnOpenLanternModel->SetToolTip(_W("Open this lantern/item .ent in the Model Editor (warns if another model is currently open)"));
		mpBtnOpenLanternModel->SetToolTipEnabled(true);
		mpBtnOpenLanternModel->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnOpenLanternModel_Pressed));

		mpLblLanternIconName = mpSet->CreateWidgetLabel(cVector3f(268.0f, 56.0f, 1.0f), cVector2f(138.0f, 16.0f), _W("Icon: lantern.tga"), mpFrmLanternIconCard);
		mpLblLanternIconName->SetDefaultFontSize(cVector2f(10.0f, 10.0f));
		mvThemedMutedLabels.push_back(mpLblLanternIconName);

		// Lantern Color Swatch + R/G/B Wheels
		mpFrmLanternSwatchBorder = mpSet->CreateWidgetFrame(cVector3f(14.0f, 146.0f, 1.0f), cVector2f(42.0f, 33.0f), true, mpCardLantern);
		mpFrmLanternSwatchBorder->SetDrawBackground(true);
		mpFrmLanternSwatch = mpSet->CreateWidgetFrame(cVector3f(2.0f, 2.0f, 1.2f), cVector2f(38.0f, 29.0f), false, mpFrmLanternSwatchBorder);
		mpFrmLanternSwatch->SetDrawBackground(true);

		mpBtnPickLanternCol = mpSet->CreateWidgetButton(cVector3f(62.0f, 146.0f, 1.0f), cVector2f(82.0f, 33.0f), _W("Pick Color"), mpCardLantern);
		mpBtnPickLanternCol->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnPickLanternCol_Pressed));

		mpTxtLanternR = AddWheelField(mpCardLantern, 152.0f, 130.0f, 88.0f, _W("Red (0..1)"),   _W("0.88"), 0.02f, 0.0f, 1.0f, 2);
		mpTxtLanternG = AddWheelField(mpCardLantern, 245.0f, 130.0f, 88.0f, _W("Green (0..1)"), _W("0.72"), 0.02f, 0.0f, 1.0f, 2);
		mpTxtLanternB = AddWheelField(mpCardLantern, 338.0f, 130.0f, 88.0f, _W("Blue (0..1)"),  _W("0.48"), 0.02f, 0.0f, 1.0f, 2);

		mpTxtLanternRadius   = AddWheelField(mpCardLantern,  14.0f, 186.0f, 130.0f, _W("Light Radius (m)"),     _W("11.00"), 0.50f,  0.0f, 30.0f, 2);
		mpTxtLanternOilSpeed = AddWheelField(mpCardLantern, 154.0f, 186.0f, 130.0f, _W("Oil Drain/s (0=Inf)"),  _W("0.200"), 0.02f,  0.0f,  2.0f, 3);
		mpTxtLanternFadeOil  = AddWheelField(mpCardLantern, 294.0f, 186.0f, 130.0f, _W("Low-Oil Fade At"),      _W("15.0"),  1.0f,   0.0f, 100.0f, 1);

		mpTxtLanternOffX = AddWheelField(mpCardLantern,  14.0f, 242.0f, 130.0f, _W("Light Offset X"), _W("0.30"),  0.05f, -2.0f, 2.0f, 2);
		mpTxtLanternOffY = AddWheelField(mpCardLantern, 154.0f, 242.0f, 130.0f, _W("Light Offset Y"), _W("-0.30"), 0.05f, -2.0f, 2.0f, 2);
		mpTxtLanternOffZ = AddWheelField(mpCardLantern, 294.0f, 242.0f, 130.0f, _W("Light Offset Z"), _W("-0.10"), 0.05f, -2.0f, 2.0f, 2);

		mpTxtLanternGobo = AddField(mpCardLantern, 300.0f, _W("Gobo Texture:"), _W(""), 96.0f, 160.0f, 14.0f);
		mpBtnBrowseGobo = mpSet->CreateWidgetButton(cVector3f(278.0f, 300.0f, 1.0f), cVector2f(28.0f, 22.0f), _W("..."), mpCardLantern);
		mpBtnBrowseGobo->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(AssetBrowse_Pressed));
		mmapAssetBrowseBtn[mpBtnBrowseGobo] = std::make_pair(mpTxtLanternGobo, 3);

		mpChkLanternShadows = mpSet->CreateWidgetCheckBox(cVector3f(314.0f, 302.0f, 1.0f), cVector2f(114.0f, 20.0f), _W("Cast Shadows"), mpCardLantern);
		mpChkLanternShadows->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(Field_Changed));

		cWidgetLabel* pLblLP = mpSet->CreateWidgetLabel(cVector3f(14.0f, 336.0f, 1.0f), cVector2f(240.0f, 16.0f), _W("QUICK LANTERN LIGHT PRESETS"), mpCardLantern);
		pLblLP->SetDefaultFontSize(cVector2f(10.5f, 10.5f));
		pLblLP->SetDefaultFontColor(colAmber);

		static const wchar_t* kLPreNames[4] = { L"Classic Oil", L"Modern Flashlight", L"Warm Candle", L"Blood Moon" };
		static const cColor kLPreCols[4] = { colAmber, colCyan, cColor(1.0f, 0.56f, 0.20f, 1.0f), colCrim };
		for(int i = 0; i < 4; ++i)
		{
			float px = 14.0f + (float)(i % 2) * 208.0f;
			float py = 356.0f + (float)(i / 2) * 34.0f;
			mvBtnLanternPreset[i] = mpSet->CreateWidgetButton(cVector3f(px, py, 1.0f), cVector2f(200.0f, 28.0f), kLPreNames[i], mpCardLantern);
			mvBtnLanternPreset[i]->SetAccentColor(kLPreCols[i]);
			SetBtnIcon(mvBtnLanternPreset[i], "ui_wand", 13.0f);
			mvBtnLanternPreset[i]->SetUserValue(i);
			mvBtnLanternPreset[i]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(LanternPreset_Pressed));
		}

		// ---- Card 5 (Row 3 Right): Darkness & Lantern Audio ----
		mpCardDarkness = MakeCard(pSecP, _W("DARKNESS & LANTERN AUDIO (Player_Darkness)"), mpLblDarknessTitle, colViolet);
		mpTxtDarkMinLight   = AddWheelField(mpCardDarkness,  14.0f, 44.0f, 130.0f, _W("Dark Threshold"),     _W("0.15"),  0.02f, 0.0f,  1.0f, 2);
		mpTxtDarkSanityLoss = AddWheelField(mpCardDarkness, 154.0f, 44.0f, 130.0f, _W("Dark Sanity Loss/s"), _W("0.35"),  0.05f, 0.0f,  5.0f, 2);
		mpTxtDarkRadiusAdd  = AddWheelField(mpCardDarkness, 294.0f, 44.0f, 130.0f, _W("Dark Vision Radius"), _W("10.0"),  0.50f, 0.0f, 30.0f, 1);

		AddSoundPickerRow(mpCardDarkness, 14.0f, 114.0f, _W("Turn On Sound:"),     _W("ui_lantern_on.snt"),       mpTxtLanternOnSnd,    122.0f, 198.0f);
		AddSoundPickerRow(mpCardDarkness, 14.0f, 150.0f, _W("Turn Off Sound:"),    _W("ui_lantern_off.snt"),      mpTxtLanternOffSnd,   122.0f, 198.0f);
		AddSoundPickerRow(mpCardDarkness, 14.0f, 186.0f, _W("Out Of Oil Sound:"),  _W("ui_lantern_out.snt"),      mpTxtLanternEmptySnd, 122.0f, 198.0f);
		AddSoundPickerRow(mpCardDarkness, 14.0f, 222.0f, _W("Disabled Sound:"),    _W("ui_lantern_disabled.snt"), mpTxtLanternDisSnd,   122.0f, 198.0f);
		AddSoundPickerRow(mpCardDarkness, 14.0f, 258.0f, _W("Darkness Ambience:"), _W("player_darkness.snt"),     mpTxtDarkLoopSnd,     122.0f, 198.0f);

		// ---- Card 6 (Row 4 Full-width): Character, Horror & Death Sounds ----
		mpCardCharSfx = MakeCard(pSecP, _W("CHARACTER, HORROR & DEATH SOUNDS"), mpLblCharSfxTitle, colRose);

		mpTxtPlayerAudioVol = AddWheelField(mpCardCharSfx, 14.0f, 40.0f, 142.0f, _W("Preview Volume (%)"), _W("75"), 5.0f, 0.0f, 100.0f, 0);
		mpTxtPlayerAudioVol->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(AudioVol_Changed));
		mpTxtPlayerAudioVol->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(AudioVol_Changed));

		mpBtnPlayerAudioStop = mpSet->CreateWidgetButton(cVector3f(166.0f, 56.0f, 1.0f), cVector2f(108.0f, 33.0f), _W("Stop Audio"), mpCardCharSfx);
		mpBtnPlayerAudioStop->SetEnabled(false);
		mpBtnPlayerAudioStop->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(AudioStop_Pressed));

		struct sSndDef { const char* sec; const char* key; const wchar_t* lbl; const wchar_t* def; bool rightCol; };
		static const sSndDef kDefs[] = {
			{ "Player_Movement_Normal", "JumpSound",                     L"Jump Sound:",        L"player_jump",                false },
			{ "Player_Movement_Normal", "CrouchSound",                   L"Crouch Sound:",      L"player_crouch",              false },
			{ "Player_Movement_Normal", "StandSound",                    L"Stand Up Sound:",    L"player_stand",               false },
			{ "Player_General",         "FallDamageSound_Min",           L"Fall Damage Light:", L"player_falldamage_min",      false },
			{ "Player_General",         "FallDamageSound_Med",           L"Fall Damage Med:",   L"player_falldamage_med",      false },
			{ "Player_General",         "FallDamageSound_Max",           L"Fall Damage Heavy:", L"player_falldamage_max",      false },
			{ "Player_General",         "TerrorSound",                   L"Enemy Terror:",      L"ui_terror_meter.ogg",        true  },
			{ "Player_General",         "SanityGain_Sound",              L"Sanity Gain:",       L"ui_sanity_gain.snt",         true  },
			{ "Player_General",         "Death_StartSound",              L"Death Start:",       L"player_bodyfall.snt",        true  },
			{ "Player_General",         "Death_AwakenSound",             L"Death Respawn:",     L"react_breath.snt",           true  },
			{ "Player_General",         "InsanityCollapse_StartSound",   L"Collapse Fall:",     L"player_bodyfall.snt",        true  },
			{ "Player_General",         "InsanityCollapse_AwakenSound",  L"Collapse Wake:",     L"react_breath.snt",           true  },
			{ "Player_General",         "InsanityCollapse_SleepLoopSound", L"Collapse Loop:",   L"insanity_ear_ring.snt",      true  }
		};

		float fLeftY = 102.0f, fRightY = 102.0f;
		for(size_t i = 0; i < sizeof(kDefs) / sizeof(kDefs[0]); ++i)
		{
			float fColX = kDefs[i].rightCol ? 448.0f : 14.0f;
			float& rY = kDefs[i].rightCol ? fRightY : fLeftY;

			sSoundRow row;
			row.msSection = kDefs[i].sec;
			row.msKey = kDefs[i].key;
			row.msLabel = kDefs[i].lbl;

			row.mpLbl = mpSet->CreateWidgetLabel(cVector3f(fColX, rY + 3.0f, 1.0f), cVector2f(122.0f, 18.0f), row.msLabel, mpCardCharSfx);
			row.mpLbl->SetDefaultFontSize(cVector2f(11.0f, 11.0f));
			mvThemedBodyLabels.push_back(row.mpLbl);

			row.mpTxt = mpSet->CreateWidgetTextBox(cVector3f(fColX + 126.0f, rY, 1.0f), cVector2f(198.0f, 22.0f), kDefs[i].def, mpCardCharSfx);
			row.mpTxt->SetCallbackOnLostFocus(false);
			row.mpTxt->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(Field_Changed));

			row.mpBtnBrowse = mpSet->CreateWidgetButton(cVector3f(fColX + 328.0f, rY, 1.0f), cVector2f(28.0f, 22.0f), _W("..."), mpCardCharSfx);
			row.mpBtnBrowse->SetToolTip(_W("Browse for a .snt, .ogg, or .wav audio file"));
			row.mpBtnBrowse->SetToolTipEnabled(true);
			row.mpBtnBrowse->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(SoundBrowse_Pressed));
			mmapBrowseSndBtnToBox[row.mpBtnBrowse] = row.mpTxt;

			row.mpBtnTest = mpSet->CreateWidgetButton(cVector3f(fColX + 360.0f, rY, 1.0f), cVector2f(48.0f, 22.0f), _W("Play"), mpCardCharSfx);
			row.mpBtnTest->SetToolTip(_W("Play / Stop live audio preview inside Toolhub"));
			row.mpBtnTest->SetToolTipEnabled(true);
			row.mpBtnTest->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(SoundTest_Pressed));
			mmapTestBtnToBox[row.mpBtnTest] = row.mpTxt;

			mvSoundRows.push_back(row);
			rY += 32.0f;
		}
	}

	// ================================================================
	// SECTION 2: Inventory & Main Menu (menu.cfg + game.cfg + inventory.hps)
	// ================================================================
	{
		mpCardMainMenu = MakeCard(mvSecFrames[eFcSec_MenuInv], _W("MAIN MENU & BRANDING (menu.cfg)"), mpLblMainMenuTitle, colCyan);

		mpTxtMenuBgMap = AddField(mpCardMainMenu, 44.0f, _W("3D Menu Map (.map):"), _W("menu_bg.map"), 126.0f, 182.0f);
		mpBtnBrowseMenuMap = mpSet->CreateWidgetButton(cVector3f(330.0f, 44.0f, 1.0f), cVector2f(28.0f, 22.0f), _W("..."), mpCardMainMenu);
		mpBtnBrowseMenuMap->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(AssetBrowse_Pressed));
		mmapAssetBrowseBtn[mpBtnBrowseMenuMap] = std::make_pair(mpTxtMenuBgMap, 0);

		mpBtnOpenMenuMap = mpSet->CreateWidgetButton(cVector3f(362.0f, 44.0f, 1.0f), cVector2f(54.0f, 22.0f), _W("Edit"), mpCardMainMenu);
		mpBtnOpenMenuMap->SetToolTip(_W("Open the Main Menu 3D background map in Level Editor"));
		mpBtnOpenMenuMap->SetToolTipEnabled(true);
		mpBtnOpenMenuMap->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnOpenMenuMap_Pressed));

		mpTxtMenuMusic = AddField(mpCardMainMenu, 78.0f, _W("Menu Music (.ogg):"), _W("music_menu.ogg"), 126.0f, 146.0f);
		mpBtnBrowseMenuMusic = mpSet->CreateWidgetButton(cVector3f(294.0f, 78.0f, 1.0f), cVector2f(28.0f, 22.0f), _W("..."), mpCardMainMenu);
		mpBtnBrowseMenuMusic->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(AssetBrowse_Pressed));
		mmapAssetBrowseBtn[mpBtnBrowseMenuMusic] = std::make_pair(mpTxtMenuMusic, 1);

		mpBtnTestMenuMusic = mpSet->CreateWidgetButton(cVector3f(326.0f, 78.0f, 1.0f), cVector2f(44.0f, 22.0f), _W("Play"), mpCardMainMenu);
		mpBtnTestMenuMusic->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(SoundTest_Pressed));
		mmapTestBtnToBox[mpBtnTestMenuMusic] = mpTxtMenuMusic;

		mpBtnPauseMenuMusic = mpSet->CreateWidgetButton(cVector3f(374.0f, 78.0f, 1.0f), cVector2f(50.0f, 22.0f), _W("Pause"), mpCardMainMenu);
		mpBtnPauseMenuMusic->SetEnabled(false);
		mpBtnPauseMenuMusic->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(AudioPause_Pressed));

		mpTxtMenuZoomSnd = AddField(mpCardMainMenu, 112.0f, _W("Menu Zoom Sound:"), _W("ui_zoom.snt"), 126.0f, 182.0f);
		mpBtnBrowseMenuZoom = mpSet->CreateWidgetButton(cVector3f(330.0f, 112.0f, 1.0f), cVector2f(28.0f, 22.0f), _W("..."), mpCardMainMenu);
		mpBtnBrowseMenuZoom->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(SoundBrowse_Pressed));
		mmapBrowseSndBtnToBox[mpBtnBrowseMenuZoom] = mpTxtMenuZoomSnd;

		mpBtnTestMenuZoom = mpSet->CreateWidgetButton(cVector3f(362.0f, 112.0f, 1.0f), cVector2f(54.0f, 22.0f), _W("Play"), mpCardMainMenu);
		mpBtnTestMenuZoom->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(SoundTest_Pressed));
		mmapTestBtnToBox[mpBtnTestMenuZoom] = mpTxtMenuZoomSnd;

		// Volume & Stop controls right beside Music & Sound!
		mpTxtMenuAudioVol = AddWheelField(mpCardMainMenu, 14.0f, 148.0f, 160.0f, _W("Preview Volume (%)"), _W("75"), 5.0f, 0.0f, 100.0f, 0);
		mpTxtMenuAudioVol->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(AudioVol_Changed));
		mpTxtMenuAudioVol->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(AudioVol_Changed));

		mpBtnMenuAudioStop = mpSet->CreateWidgetButton(cVector3f(184.0f, 164.0f, 1.0f), cVector2f(108.0f, 33.0f), _W("Stop Audio"), mpCardMainMenu);
		mpBtnMenuAudioStop->SetEnabled(false);
		mpBtnMenuAudioStop->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(AudioStop_Pressed));

		mpTxtMenuLogo = AddField(mpCardMainMenu, 212.0f, _W("Menu Logo (.tga):"), _W("menu_logo.tga"), 126.0f, 212.0f);
		mpBtnBrowseMenuLogo = mpSet->CreateWidgetButton(cVector3f(362.0f, 212.0f, 1.0f), cVector2f(54.0f, 22.0f), _W("Pick..."), mpCardMainMenu);
		mpBtnBrowseMenuLogo->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(AssetBrowse_Pressed));
		mmapAssetBrowseBtn[mpBtnBrowseMenuLogo] = std::make_pair(mpTxtMenuLogo, 2);

		mpTxtMenuBgFov = AddWheelField(mpCardMainMenu, 14.0f, 248.0f, 180.0f, _W("BG Camera FOV (deg)"), _W("70.0"), 1.0f, 30.0f, 115.0f, 1);

		mpChkMenuCommentary = mpSet->CreateWidgetCheckBox(cVector3f(14.0f, 310.0f, 1.0f), cVector2f(280.0f, 20.0f), _W("Show Developer Commentary Option"), mpCardMainMenu);
		mpChkMenuCommentary->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(Field_Changed));

		// Right Card: Inventory & Interaction
		mpCardInventory = MakeCard(mvSecFrames[eFcSec_MenuInv], _W("INVENTORY & INTERACTION (menu.cfg / game.cfg)"), mpLblInventoryTitle, colEmr);
		const float kIC0 = 14.0f, kIC1 = 224.0f, kICW = 198.0f;
		mpTxtInvFadeIn   = AddWheelField(mpCardInventory, kIC0,  44.0f, kICW, _W("Inventory Fade In (s)"),  _W("0.30"),    0.05f,   0.01f,   5.0f, 2);
		mpTxtInvFadeOut  = AddWheelField(mpCardInventory, kIC1,  44.0f, kICW, _W("Inventory Fade Out (s)"), _W("0.30"),    0.05f,   0.01f,   5.0f, 2);
		mpTxtGrabForce   = AddWheelField(mpCardInventory, kIC0, 100.0f, kICW, _W("Grab Max Force"),         _W("10000.0"), 250.0f, 100.0f, 50000.0f, 1);
		mpTxtGrabTorque  = AddWheelField(mpCardInventory, kIC1, 100.0f, kICW, _W("Grab Max Torque"),        _W("1000.0"),  50.0f,  50.0f, 10000.0f, 1);
		mpTxtGrabMinMass = AddWheelField(mpCardInventory, kIC0, 156.0f, kICW, _W("Slow Player Min Mass"),   _W("10.0"),    1.0f,   0.0f,   200.0f, 1);
		mpTxtGrabMaxMass = AddWheelField(mpCardInventory, kIC1, 156.0f, kICW, _W("Slow Player Max Mass"),   _W("40.0"),    1.0f,   0.0f,   200.0f, 1);

		mpTxtInvDefFont  = AddField(mpCardInventory, 222.0f, _W("Inventory Body Font:"),   _W("game_default.fnt"), 156.0f, 240.0f);
		mpTxtInvHdrFont  = AddField(mpCardInventory, 254.0f, _W("Inventory Header Font:"), _W("game_default.fnt"), 156.0f, 240.0f);

		mpBtnEditInvHps = mpSet->CreateWidgetButton(cVector3f(14.0f, 298.0f, 1.0f), cVector2f(404.0f, 28.0f), _W("Edit inventory.hps (Item Combine Scripts)"), mpCardInventory);
		SetBtnIcon(mpBtnEditInvHps, "ui_code");
		mpBtnEditInvHps->SetToolTip(_W("Open or generate maps/inventory.hps in the Script Editor for custom item combinations"));
		mpBtnEditInvHps->SetToolTipEnabled(true);
		mpBtnEditInvHps->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnEditInvHps_Pressed));

		mpBtnOpenInvDesigner = mpSet->CreateWidgetButton(cVector3f(14.0f, 334.0f, 1.0f), cVector2f(404.0f, 28.0f), _W("Open Menu & UI Studio (Inventory / Main Menu / Journal) ->"), mpCardInventory);
		mpBtnOpenInvDesigner->SetAccentColor(colCyan);
		SetBtnIcon(mpBtnOpenInvDesigner, "ui_wand");
		mpBtnOpenInvDesigner->SetToolTip(_W("Open the visual Menu & UI Studio: Inventory Designer, Main Menu Designer, and Journal & Unique Notes Studio!"));
		mpBtnOpenInvDesigner->SetToolTipEnabled(true);
		mpBtnOpenInvDesigner->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnOpenInvDesigner_Pressed));
	}

	// ================================================================
	// SECTION 5: Unified Menu & UI Studio (Inventory | Main Menu | Journal & Notes)
	// ================================================================
	mpUiStudioBar = mpSet->CreateWidgetFrame(cVector3f(0, 0, 2.0f), cVector2f(700.0f, 36.0f), false, mvSecFrames[eFcSec_InvDesigner]);
	mpUiStudioBar->SetDrawBackground(true);

	mpUiStudioBarDiv = mpSet->CreateWidgetFrame(cVector3f(0, 35.0f, 2.5f), cVector2f(700.0f, 1.0f), false, mpUiStudioBar);
	mpUiStudioBarDiv->SetDrawBackground(true);

	static const wchar_t* kUiTabLabels[3] = { L"  Inventory Designer", L"  Main Menu Studio", L"  Journal & Notes Studio" };
	static const char* kUiTabIcons[3] = { "ui_wand", "ui_star", "ui_code" };
	static const float kUiTabW[3] = { 164.0f, 158.0f, 184.0f };
	float fTabX = 12.0f;
	for(int i = 0; i < 3; ++i)
	{
		mvBtnUiStudioTab[i] = mpSet->CreateWidgetButton(cVector3f(fTabX, 5.0f, 1.0f), cVector2f(kUiTabW[i], 25.0f), kUiTabLabels[i], mpUiStudioBar, true);
		mvBtnUiStudioTab[i]->SetDefaultFontSize(cVector2f(11.2f, 11.2f));
		mvBtnUiStudioTab[i]->SetUserValue(i);
		SetBtnIcon(mvBtnUiStudioTab[i], kUiTabIcons[i], 13.0f);
		mvBtnUiStudioTab[i]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(UiStudioTabBtn_Pressed));
		fTabX += kUiTabW[i] + 6.0f;
	}

	mpInvDesigner = hplNew(cProjectInventoryDesigner, (this, mpOwner, mpEditor, mpSet, mvSecFrames[eFcSec_InvDesigner]));
	mpInvDesigner->InitLayout();

	mpMainMenuDesigner = hplNew(cProjectMainMenuDesigner, (this, mpOwner, mpEditor, mpSet, mvSecFrames[eFcSec_InvDesigner]));
	mpMainMenuDesigner->InitLayout();

	mpJournalDesigner = hplNew(cProjectJournalDesigner, (this, mpOwner, mpEditor, mpSet, mvSecFrames[eFcSec_InvDesigner]));
	mpJournalDesigner->InitLayout();

	SelectUiStudioTab(0);
	RefreshCustomPlayerPresetsList();
	ApplyTheme();
	SelectSection(eFcSec_Core);
	SetVisible(false);
}

void cProjectFullConversionPanel::Update(float afTimeStep)
{
	SyncAuditionButtonsUI();
}

void cProjectFullConversionPanel::SetBounds(const cVector3f& avPos, const cVector2f& avSize)
{
	if(mpRoot == NULL) return;
	mpRoot->SetPosition(avPos);
	mpRoot->SetSize(avSize);
	UpdateInnerLayout();
}

void cProjectFullConversionPanel::SetVisible(bool abVisible)
{
	if(!abVisible)
		StopAllAudition();
	mbVisible = abVisible;
	if(mpRoot)
	{
		mpRoot->SetVisible(abVisible);
		mpRoot->SetEnabled(abVisible);
	}
}

void cProjectFullConversionPanel::ApplyTheme()
{
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	if(mpRoot)            mpRoot->SetBackGroundColor(pal.mBackdrop);
	if(mpHeaderBar)       mpHeaderBar->SetBackGroundColor(pal.mPanelSurface);
	if(mpHeaderDivider)   mpHeaderDivider->SetBackGroundColor(pal.mBorderSubtle);
	if(mpUpgradeBackdrop) mpUpgradeBackdrop->SetBackGroundColor(pal.mBackdrop);
	if(mpUpgradeAccent)   mpUpgradeAccent->SetBackGroundColor(pal.mAccent);
	if(mpNavRail)         mpNavRail->SetBackGroundColor(pal.mPanelSurface);
	if(mpNavDivider)      mpNavDivider->SetBackGroundColor(pal.mBorderSubtle);
	if(mpContentHost)     mpContentHost->SetBackGroundColor(pal.mBackdrop);
	if(mpFrmLanternSwatchBorder) mpFrmLanternSwatchBorder->SetBackGroundColor(pal.mBorderStrong);
	if(mpFrmLanternIconCard)     mpFrmLanternIconCard->SetBackGroundColor(pal.mCardSurface);
	if(mpFrmLanternIcon)         mpFrmLanternIcon->SetBackGroundColor(pal.mInputWell);

	for(size_t i = 0; i < mvThemedCards.size(); ++i)
		if(mvThemedCards[i]) mvThemedCards[i]->SetBackGroundColor(pal.mPanelSurface);
	for(size_t i = 0; i < mvThemedDividers.size(); ++i)
		if(mvThemedDividers[i]) mvThemedDividers[i]->SetBackGroundColor(pal.mBorderSubtle);
	for(size_t i = 0; i < mvThemedTitles.size(); ++i)
		if(mvThemedTitles[i]) mvThemedTitles[i]->SetDefaultFontColor(pal.mAccent);
	for(size_t i = 0; i < mvThemedMutedLabels.size(); ++i)
		if(mvThemedMutedLabels[i]) mvThemedMutedLabels[i]->SetDefaultFontColor(pal.mTextMuted);
	for(size_t i = 0; i < mvThemedBodyLabels.size(); ++i)
		if(mvThemedBodyLabels[i]) mvThemedBodyLabels[i]->SetDefaultFontColor(pal.mTextPrimary);
	for(int i = 0; i < eFcSec_Count; ++i)
		if(mvNavAccent[i]) mvNavAccent[i]->SetBackGroundColor(pal.mAccent);

	UpdateLanternColorPreview();
	if(mpUiStudioBar)      mpUiStudioBar->SetBackGroundColor(pal.mHeaderBar);
	if(mpUiStudioBarDiv)   mpUiStudioBarDiv->SetBackGroundColor(pal.mBorderSubtle);
	if(mpInvDesigner)      mpInvDesigner->ApplyTheme();
	if(mpMainMenuDesigner) mpMainMenuDesigner->ApplyTheme();
	if(mpJournalDesigner)  mpJournalDesigner->ApplyTheme();
}

void cProjectFullConversionPanel::UpdateInnerLayout()
{
	if(mpRoot == NULL) return;
	cVector2f vTot = mpRoot->GetSize();
	if(vTot.x < 640.0f) vTot.x = 640.0f;
	if(vTot.y < 320.0f) vTot.y = 320.0f;

	// Header Bar & right-aligned action buttons
	mpHeaderBar->SetSize(cVector2f(vTot.x, kFcHeaderH));
	mpHeaderDivider->SetSize(cVector2f(vTot.x, 1.0f));

	float fRightX = vTot.x - 12.0f;
	auto PlaceRight = [&](cWidgetButton* apBtn, float afW)
	{
		if(apBtn == NULL) return;
		fRightX -= afW;
		apBtn->SetPosition(cVector3f(fRightX, 9.0f, 1.0f));
		apBtn->SetSize(cVector2f(afW, 26.0f));
		fRightX -= 6.0f;
	};
	PlaceRight(mpBtnPlayFcDev,    110.0f);
	PlaceRight(mpBtnPlayFullMenu, 126.0f);
	PlaceRight(mpBtnGenLaunchers, 128.0f);
	PlaceRight(mpBtnReloadFC,     78.0f);
	PlaceRight(mpBtnSaveFC,       124.0f);

	float fBodyH = cMath::Max(200.0f, vTot.y - kFcHeaderH);

	// Upgrade backdrop + centered card
	mpUpgradeBackdrop->SetPosition(cVector3f(0, kFcHeaderH, 1.5f));
	mpUpgradeBackdrop->SetSize(cVector2f(vTot.x, fBodyH));
	if(mpUpgradeCard)
	{
		float fCW = cMath::Min(600.0f, vTot.x - 40.0f);
		float fCH = 286.0f;
		mpUpgradeCard->SetPosition(cVector3f(floorf((vTot.x - fCW) * 0.5f), cMath::Max(24.0f, floorf((fBodyH - fCH) * 0.42f)), 2.0f));
		mpUpgradeCard->SetSize(cVector2f(fCW, fCH));
		if(mpUpgradeAccent) mpUpgradeAccent->SetSize(cVector2f(fCW, 3.0f));
	}

	// Nav Rail & Content Host
	mpNavRail->SetPosition(cVector3f(0, kFcHeaderH, 1.5f));
	mpNavRail->SetSize(cVector2f(kFcNavW, fBodyH));
	mpNavDivider->SetSize(cVector2f(1.0f, fBodyH));
	if(mpLblNavFooter)
		mpLblNavFooter->SetPosition(cVector3f(14.0f, cMath::Max(260.0f, fBodyH - 96.0f), 1.0f));

	float fContW = cMath::Max(440.0f, vTot.x - kFcNavW);
	mpContentHost->SetPosition(cVector3f(kFcNavW, kFcHeaderH, 1.0f));
	mpContentHost->SetSize(cVector2f(fContW, fBodyH));

	const float fPad = 14.0f;
	const float fGap = 14.0f;
	float fCardW = floorf(cMath::Max(390.0f, (fContW - fPad * 2.0f - fGap) * 0.5f));
	float fCardH = cMath::Max(360.0f, fBodyH - fPad * 2.0f);
	float fRightCardX = fPad + fCardW + fGap;

	for(int i = 0; i < eFcSec_Count; ++i)
		if(mvSecFrames[i]) mvSecFrames[i]->SetSize(cVector2f(fContW, fBodyH));

	auto SizeCardPair = [&](cWidgetFrame* apL, cWidgetFrame* apR)
	{
		if(apL) { apL->SetPosition(cVector3f(fPad, fPad, 1.0f)); apL->SetSize(cVector2f(fCardW, fCardH)); }
		if(apR) { apR->SetPosition(cVector3f(fRightCardX, fPad, 1.0f)); apR->SetSize(cVector2f(cMath::Max(390.0f, fContW - fRightCardX - fPad), fCardH)); }
	};

	SizeCardPair(mpCardCoreInfo, mpCardResources);
	SizeCardPair(mpCardMainMenu, mpCardInventory);

	// Unified scrollable Player Settings layout (zero overlapping cards, generous breathing room!)
	{
		const float fScrollPadR = 24.0f;
		float fFullW = cMath::Max(880.0f, fContW - fPad - fScrollPadR);
		float fHalfW = floorf((fFullW - fGap) * 0.5f);
		float fRX = fPad + fHalfW + fGap;

		float fY = fPad;
		if(mpCardPlayerPresets)
		{
			mpCardPlayerPresets->SetPosition(cVector3f(fPad, fY, 1.0f));
			mpCardPlayerPresets->SetSize(cVector2f(fFullW, 108.0f));
		}
		fY += 120.0f;

		if(mpCardPlayerBody)
		{
			mpCardPlayerBody->SetPosition(cVector3f(fPad, fY, 1.0f));
			mpCardPlayerBody->SetSize(cVector2f(fHalfW, 446.0f));
		}
		if(mpCardPlayerMove)
		{
			mpCardPlayerMove->SetPosition(cVector3f(fRX, fY, 1.0f));
			mpCardPlayerMove->SetSize(cVector2f(fHalfW, 446.0f));
		}
		fY += 460.0f;

		if(mpCardLantern)
		{
			mpCardLantern->SetPosition(cVector3f(fPad, fY, 1.0f));
			mpCardLantern->SetSize(cVector2f(fHalfW, 434.0f));
		}
		if(mpCardDarkness)
		{
			mpCardDarkness->SetPosition(cVector3f(fRX, fY, 1.0f));
			mpCardDarkness->SetSize(cVector2f(fHalfW, 434.0f));
		}
		fY += 448.0f;

		if(mpCardCharSfx)
		{
			mpCardCharSfx->SetPosition(cVector3f(fPad, fY, 1.0f));
			mpCardCharSfx->SetSize(cVector2f(fFullW, 336.0f));
		}
	}

	// Keep each card's top 3px accent strip stretched cleanly across its width
	for(size_t i = 0; i < mvThemedCards.size(); ++i)
	{
		cWidgetFrame* pCard = mvThemedCards[i];
		if(pCard == NULL) continue;
		tWidgetList& lst = pCard->GetChildren();
		if(!lst.empty())
		{
			iWidget* pFirst = lst.front();
			if(pFirst && pFirst->GetType() == eWidgetType_Frame && pFirst->GetSize().y <= 4.0f)
				pFirst->SetSize(cVector2f(pCard->GetSize().x, pFirst->GetSize().y));
		}
	}

	const float fUiBarH = 36.0f;
	if(mpUiStudioBar)    mpUiStudioBar->SetSize(cVector2f(fContW, fUiBarH));
	if(mpUiStudioBarDiv) mpUiStudioBarDiv->SetSize(cVector2f(fContW, 1.0f));
	cVector3f vSubPos(0, fUiBarH, 1.0f);
	cVector2f vSubSz(fContW, cMath::Max(200.0f, fBodyH - fUiBarH));
	if(mpInvDesigner)      mpInvDesigner->SetBounds(vSubPos, vSubSz);
	if(mpMainMenuDesigner) mpMainMenuDesigner->SetBounds(vSubPos, vSubSz);
	if(mpJournalDesigner)  mpJournalDesigner->SetBounds(vSubPos, vSubSz);

	for(size_t i = 0; i < mvThemedDividers.size(); ++i)
	{
		if(mvThemedDividers[i] && mvThemedDividers[i]->GetParent())
		{
			float fPW = mvThemedDividers[i]->GetParent()->GetSize().x;
			mvThemedDividers[i]->SetSize(cVector2f(cMath::Max(120.0f, fPW - 28.0f), 1.0f));
		}
	}

	// Stretch resource list & buttons cleanly inside mpCardResources
	if(mpCardResources && mpLstResDirs)
	{
		float fRW = mpCardResources->GetSize().x - 28.0f;
		float fRH = cMath::Max(110.0f, fCardH - 160.0f);
		mpLstResDirs->SetSize(cVector2f(fRW, fRH));
		float fRowY = 74.0f + fRH + 8.0f;
		mpTxtNewResDir->SetPosition(cVector3f(14.0f, fRowY, 1.0f));
		mpTxtNewResDir->SetSize(cVector2f(cMath::Max(100.0f, fRW - 162.0f), 24.0f));
		mpBtnAddResDir->SetPosition(cVector3f(14.0f + fRW - 156.0f, fRowY, 1.0f));
		mpBtnRemResDir->SetPosition(cVector3f(14.0f + fRW - 76.0f, fRowY, 1.0f));
		mpBtnSyncResDirs->SetPosition(cVector3f(14.0f, fRowY + 32.0f, 1.0f));
		mpBtnSyncResDirs->SetSize(cVector2f(fRW, 26.0f));
	}
}

void cProjectFullConversionPanel::SelectSection(eFcSection aSec)
{
	if(mActiveSection != aSec)
		StopAllAudition();
	mActiveSection = aSec;
	for(int i = 0; i < eFcSec_Count; ++i)
	{
		bool bOn = (i == (int)aSec);
		if(mvBtnNav[i])    mvBtnNav[i]->SetPressed(bOn, false);
		if(mvNavAccent[i]) mvNavAccent[i]->SetVisible(bOn);
		if(mvSecFrames[i])
		{
			mvSecFrames[i]->SetVisible(bOn);
			mvSecFrames[i]->SetEnabled(bOn);
		}
	}
}

void cProjectFullConversionPanel::MarkDirty(bool abDirty)
{
	mbDirty = abDirty;
	if(mpBtnSaveFC)
		mpBtnSaveFC->SetText(mbDirty ? _W("Save FC Configs *") : _W("Save FC Configs"));
}

//--------------------------------------------------------------------
// Bind Project & Read/Write Full Conversion Configs
//--------------------------------------------------------------------

void cProjectFullConversionPanel::BindProject(const cProjectStoryInfo* apProject)
{
	mbHasFC = (apProject != NULL && apProject->mbIsFullConversion);
	if(apProject) mBoundProject = *apProject;
	else mBoundProject = cProjectStoryInfo();

	bool bShowStudio = mbHasFC;
	if(mpUpgradeBackdrop)
	{
		mpUpgradeBackdrop->SetVisible(!bShowStudio);
		mpUpgradeBackdrop->SetEnabled(!bShowStudio);
	}
	if(mpNavRail)
	{
		mpNavRail->SetVisible(bShowStudio);
		mpNavRail->SetEnabled(bShowStudio);
	}
	if(mpContentHost)
	{
		mpContentHost->SetVisible(bShowStudio);
		mpContentHost->SetEnabled(bShowStudio);
	}

	auto SetHdrBtn = [&](cWidgetButton* pB) { if(pB) { pB->SetVisible(bShowStudio); pB->SetEnabled(bShowStudio); } };
	SetHdrBtn(mpBtnSaveFC);
	SetHdrBtn(mpBtnReloadFC);
	SetHdrBtn(mpBtnGenLaunchers);
	SetHdrBtn(mpBtnPlayFullMenu);
	SetHdrBtn(mpBtnPlayFcDev);

	if(bShowStudio)
	{
		if(mpLblHeaderTitle)
			mpLblHeaderTitle->SetText(_W("FULL CONVERSION STUDIO  |  ") + mBoundProject.msDisplayName);
		if(mpLblHeaderSub)
			mpLblHeaderSub->SetText(mBoundProject.msFolderName + _W("/config/main_init.cfg  |  game.cfg  |  menu.cfg  |  resources.cfg"));
		if(mpInvDesigner)      mpInvDesigner->BindProject(mBoundProject, true);
		if(mpMainMenuDesigner) mpMainMenuDesigner->BindProject(mBoundProject, true);
		if(mpJournalDesigner)  mpJournalDesigner->BindProject(mBoundProject, true);
		if(mvBtnPlayerPreset[2])
			mvBtnPlayerPreset[2]->SetEnabled(cEditorAssetPacks::Get().IsAmfpActive());
		ReloadConfigsFromDisk();
		RefreshLanternIconPreview();
	}
	else
	{
		if(mpInvDesigner)      mpInvDesigner->BindProject(mBoundProject, false);
		if(mpMainMenuDesigner) mpMainMenuDesigner->BindProject(mBoundProject, false);
		if(mpJournalDesigner)  mpJournalDesigner->BindProject(mBoundProject, false);
		if(mpLblHeaderTitle) mpLblHeaderTitle->SetText(_W("FULL CONVERSION STUDIO"));
		if(mpLblHeaderSub)
		{
			if(apProject && !apProject->msFolderName.empty())
				mpLblHeaderSub->SetText(_W("Active project '") + apProject->msDisplayName + _W("' is a Custom Story - upgrade below to unlock Full Conversion settings"));
			else
				mpLblHeaderSub->SetText(_W("Create or select a Full Conversion project to customize Lantern, Physics, Audio & Main Menu"));
		}
		if(mpBtnUpgradeStory)
		{
			bool bHasCS = (apProject != NULL && !apProject->msFolderName.empty());
			mpBtnUpgradeStory->SetEnabled(bHasCS);
			mpBtnUpgradeStory->SetText(bHasCS
				? (_W("Upgrade '") + apProject->msFolderName + _W("' -> FC"))
				: _W("Select a Custom Story First"));
		}
		MarkDirty(false);
	}
}

void cProjectFullConversionPanel::ReloadConfigsFromDisk()
{
	if(!mbHasFC) return;
	mbSyncing = true;
	LoadCoreAndResources(mBoundProject);
	LoadGameCfg(mBoundProject);
	LoadMenuCfg(mBoundProject);
	mbSyncing = false;
	MarkDirty(false);
}

void cProjectFullConversionPanel::LoadCoreAndResources(const cProjectStoryInfo& aInfo)
{
	TiXmlDocument docInit;
	if(!aInfo.msMainInitPath.empty())
		docInit.LoadFile(cString::To8Char(aInfo.msMainInitPath).c_str());

	tString sGameName   = ReadXmlAttr(docInit, "Variables",   "GameName",       cString::To8Char(aInfo.msDisplayName).c_str());
	tString sSaveFolder = ReadXmlAttr(docInit, "Directories", "MainSaveFolder", cString::To8Char(aInfo.msFolderName).c_str());
	tString sStartMap   = ReadXmlAttr(docInit, "StartMap",    "File",           cString::To8Char(aInfo.msStartMap).c_str());
	tString sStartDir   = ReadXmlAttr(docInit, "StartMap",    "Folder",         cString::To8Char(aInfo.msFolderName + _W("/maps/")).c_str());
	tString sStartPos   = ReadXmlAttr(docInit, "StartMap",    "Pos",            "PlayerStartArea_1");
	bool bHardMode      = ReadXmlBool(docInit, "Variables",   "AllowHardMode",  false);

	if(mpTxtFcGameName)    mpTxtFcGameName->SetText(cString::To16Char(sGameName));
	if(mpTxtFcSaveFolder)  mpTxtFcSaveFolder->SetText(cString::To16Char(sSaveFolder));
	if(mpTxtFcStartMap)    mpTxtFcStartMap->SetText(cString::To16Char(sStartMap));
	if(mpTxtFcStartFolder) mpTxtFcStartFolder->SetText(cString::To16Char(sStartDir));
	if(mpTxtFcStartPos)    mpTxtFcStartPos->SetText(cString::To16Char(sStartPos));
	if(mpChkFcHardMode)    mpChkFcHardMode->SetChecked(bHardMode, false);

	// Load resources.cfg
	mvResourcePaths.clear();
	if(mpLstResDirs) mpLstResDirs->ClearItems();
	TiXmlDocument docRes;
	if(!aInfo.msResourcesCfgPath.empty() && docRes.LoadFile(cString::To8Char(aInfo.msResourcesCfgPath).c_str()))
	{
		if(TiXmlElement* pRoot = docRes.FirstChildElement("Resources"))
		{
			for(TiXmlElement* pDir = pRoot->FirstChildElement("Directory"); pDir; pDir = pDir->NextSiblingElement("Directory"))
			{
				const char* szP = pDir->Attribute("Path");
				if(szP && szP[0])
				{
					mvResourcePaths.push_back(szP);
					if(mpLstResDirs) mpLstResDirs->AddItem(cString::To16Char(szP));
				}
			}
		}
	}
}

void cProjectFullConversionPanel::LoadGameCfg(const cProjectStoryInfo& aInfo)
{
	TiXmlDocument doc;
	if(!aInfo.msGameCfgPath.empty())
		doc.LoadFile(cString::To8Char(aInfo.msGameCfgPath).c_str());

	// Lantern & Darkness
	mLanternColor = ReadXmlColor(doc, "Player_Lantern", "Color", cColor(0.88f, 0.72f, 0.48f, 0.7f));
	if(mpTxtLanternR)        mpTxtLanternR->SetText(FormatFloatW(mLanternColor.r, 2));
	if(mpTxtLanternG)        mpTxtLanternG->SetText(FormatFloatW(mLanternColor.g, 2));
	if(mpTxtLanternB)        mpTxtLanternB->SetText(FormatFloatW(mLanternColor.b, 2));
	UpdateLanternColorPreview();

	if(mpTxtLanternRadius)   mpTxtLanternRadius->SetText(FormatFloatW(ReadXmlFloat(doc, "Player_Lantern", "Radius", 11.0f), 2));
	if(mpTxtLanternOilSpeed) mpTxtLanternOilSpeed->SetText(FormatFloatW(ReadXmlFloat(doc, "Player_Lantern", "LowerOilSpeed", 0.20f), 3));
	if(mpTxtLanternFadeOil)  mpTxtLanternFadeOil->SetText(FormatFloatW(ReadXmlFloat(doc, "Player_Lantern", "FadeLightOilAmount", 15.0f), 1));
	if(mpChkLanternShadows)  mpChkLanternShadows->SetChecked(ReadXmlBool(doc, "Player_Lantern", "CastShadows", false), false);

	cVector3f vOff = ReadXmlVec3(doc, "Player_Lantern", "LocalOffset", cVector3f(0.3f, -0.3f, -0.1f));
	if(mpTxtLanternOffX) mpTxtLanternOffX->SetText(FormatFloatW(vOff.x, 2));
	if(mpTxtLanternOffY) mpTxtLanternOffY->SetText(FormatFloatW(vOff.y, 2));
	if(mpTxtLanternOffZ) mpTxtLanternOffZ->SetText(FormatFloatW(vOff.z, 2));
	if(mpTxtLanternGobo) mpTxtLanternGobo->SetText(cString::To16Char(ReadXmlAttr(doc, "Player_Lantern", "Gobo", "")));

	if(mpTxtLanternOnSnd)    mpTxtLanternOnSnd->SetText(cString::To16Char(ReadXmlAttr(doc, "Player_Lantern", "TurnOnSound", "ui_lantern_on.snt")));
	if(mpTxtLanternOffSnd)   mpTxtLanternOffSnd->SetText(cString::To16Char(ReadXmlAttr(doc, "Player_Lantern", "TurnOffSound", "ui_lantern_off.snt")));
	if(mpTxtLanternEmptySnd) mpTxtLanternEmptySnd->SetText(cString::To16Char(ReadXmlAttr(doc, "Player_Lantern", "OutOfOilSound", "ui_lantern_out.snt")));
	if(mpTxtLanternDisSnd)   mpTxtLanternDisSnd->SetText(cString::To16Char(ReadXmlAttr(doc, "Player_Lantern", "DisabledSound", "ui_lantern_disabled.snt")));

	if(mpTxtDarkMinLight)    mpTxtDarkMinLight->SetText(FormatFloatW(ReadXmlFloat(doc, "Player_Darkness", "MinLightLevel", 0.15f), 2));
	if(mpTxtDarkSanityLoss)  mpTxtDarkSanityLoss->SetText(FormatFloatW(ReadXmlFloat(doc, "Player_Darkness", "SanityLossPerSecond", 0.35f), 2));
	if(mpTxtDarkRadiusAdd)   mpTxtDarkRadiusAdd->SetText(FormatFloatW(ReadXmlFloat(doc, "Player_Darkness", "RadiusAdd", 10.0f), 1));
	if(mpTxtDarkLoopSnd)     mpTxtDarkLoopSnd->SetText(cString::To16Char(ReadXmlAttr(doc, "Player_Darkness", "LoopSoundFile", "player_darkness.snt")));

	// Player Body & Movement
	if(mpTxtPlFov)      mpTxtPlFov->SetText(FormatFloatW(ReadXmlFloat(doc, "Player_General", "FOV", 70.0f), 1));
	if(mpTxtPlNearClip) mpTxtPlNearClip->SetText(FormatFloatW(ReadXmlFloat(doc, "Player_General", "NearClipPlane", 0.05f), 3));
	if(mpTxtPlFarClip)  mpTxtPlFarClip->SetText(FormatFloatW(ReadXmlFloat(doc, "Player_General", "FarClipPlane", 400.0f), 1));

	cVector3f vSz = ReadXmlVec3(doc, "Player_Body", "Size", cVector3f(0.8f, 1.7f, 0.8f));
	cVector3f vCr = ReadXmlVec3(doc, "Player_Body", "CrouchSize", cVector3f(0.8f, 1.1f, 0.8f));
	cVector3f vCa = ReadXmlVec3(doc, "Player_Body", "CameraPosAdd", cVector3f(0.0f, -0.05f, 0.0f));
	cVector3f vGr = ReadXmlVec3(doc, "Player_Body", "GravityForce", cVector3f(0.0f, -20.0f, 0.0f));
	if(mpTxtPlSizeX)    mpTxtPlSizeX->SetText(FormatFloatW(vSz.x, 2));
	if(mpTxtPlSizeY)    mpTxtPlSizeY->SetText(FormatFloatW(vSz.y, 2));
	if(mpTxtPlSizeZ)    mpTxtPlSizeZ->SetText(FormatFloatW(vSz.z, 2));
	if(mpTxtPlCrouchY)  mpTxtPlCrouchY->SetText(FormatFloatW(vCr.y, 2));
	if(mpTxtPlCamAddY)  mpTxtPlCamAddY->SetText(FormatFloatW(vCa.y, 2));
	if(mpTxtPlMass)     mpTxtPlMass->SetText(FormatFloatW(ReadXmlFloat(doc, "Player_Body", "Mass", 70.0f), 1));
	if(mpTxtPlGravityY) mpTxtPlGravityY->SetText(FormatFloatW(vGr.y, 1));

	if(mpTxtPlFwdSpeed)       mpTxtPlFwdSpeed->SetText(FormatFloatW(ReadXmlFloat(doc, "Player_Movement_Normal", "MaxForwardSpeed", 2.5f), 2));
	if(mpTxtPlBackSpeed)      mpTxtPlBackSpeed->SetText(FormatFloatW(ReadXmlFloat(doc, "Player_Movement_Normal", "MaxBackwardSpeed", 2.0f), 2));
	if(mpTxtPlSideSpeed)      mpTxtPlSideSpeed->SetText(FormatFloatW(ReadXmlFloat(doc, "Player_Movement_Normal", "MaxSidwaySpeed", 2.25f), 2));
	if(mpTxtPlRunMul)         mpTxtPlRunMul->SetText(FormatFloatW(ReadXmlFloat(doc, "Player_Movement_Normal", "RunForwardMul", 1.7f), 2));
	if(mpTxtPlCrouchMul)      mpTxtPlCrouchMul->SetText(FormatFloatW(ReadXmlFloat(doc, "Player_Movement_Normal", "CrouchForwardMul", 0.65f), 2));
	if(mpTxtPlJumpForce)      mpTxtPlJumpForce->SetText(FormatFloatW(ReadXmlFloat(doc, "Player_Movement_Normal", "JumpStartForce", 280.0f), 1));
	if(mpTxtPlMaxStep)        mpTxtPlMaxStep->SetText(FormatFloatW(ReadXmlFloat(doc, "Player_Body", "MaxStepSize", 0.35f), 2));
	if(mpTxtPlSanityRegain)   mpTxtPlSanityRegain->SetText(FormatFloatW(ReadXmlFloat(doc, "Player_Sanity", "SanityRegainSpeed", 0.5f), 2));
	if(mpTxtPlSanityFxStart)  mpTxtPlSanityFxStart->SetText(FormatFloatW(ReadXmlFloat(doc, "Player_Sanity", "SanityEffectsStart", 65.0f), 1));
	if(mpTxtPlSanityLow)      mpTxtPlSanityLow->SetText(FormatFloatW(ReadXmlFloat(doc, "Player_Sanity", "SanityLowLimit", 25.0f), 1));
	if(mpTxtPlNearEnemyDrain) mpTxtPlNearEnemyDrain->SetText(FormatFloatW(ReadXmlFloat(doc, "Player_Sanity", "NearEnemyDecrease", 2.0f), 2));
	if(mpTxtPlFallMinSpeed)   mpTxtPlFallMinSpeed->SetText(FormatFloatW(ReadXmlFloat(doc, "Player_General", "FallDamageSpeed_Min", 10.0f), 1));
	if(mpTxtPlFallMinDmg)     mpTxtPlFallMinDmg->SetText(FormatFloatW(ReadXmlFloat(doc, "Player_General", "FallDamage_Min", 10.0f), 1));

	// Sound Bank Rows
	for(size_t i = 0; i < mvSoundRows.size(); ++i)
	{
		sSoundRow& r = mvSoundRows[i];
		tString sVal = ReadXmlAttr(doc, r.msSection.c_str(), r.msKey.c_str(), "");
		if(r.mpTxt) r.mpTxt->SetText(cString::To16Char(sVal));
	}

	// Grab / Interaction
	if(mpTxtGrabForce)   mpTxtGrabForce->SetText(FormatFloatW(ReadXmlFloat(doc, "Player_Interaction", "GrabMaxForce", 10000.0f), 1));
	if(mpTxtGrabTorque)  mpTxtGrabTorque->SetText(FormatFloatW(ReadXmlFloat(doc, "Player_Interaction", "GrabMaxTorque", 1000.0f), 1));
	if(mpTxtGrabMinMass) mpTxtGrabMinMass->SetText(FormatFloatW(ReadXmlFloat(doc, "Player_Interaction", "GrabMinSlowPlayerMass", 10.0f), 1));
	if(mpTxtGrabMaxMass) mpTxtGrabMaxMass->SetText(FormatFloatW(ReadXmlFloat(doc, "Player_Interaction", "GrabMaxSlowPlayerMass", 40.0f), 1));
}

void cProjectFullConversionPanel::LoadMenuCfg(const cProjectStoryInfo& aInfo)
{
	TiXmlDocument doc;
	if(!aInfo.msMenuCfgPath.empty())
		doc.LoadFile(cString::To8Char(aInfo.msMenuCfgPath).c_str());

	if(mpTxtMenuBgMap)      mpTxtMenuBgMap->SetText(cString::To16Char(ReadXmlAttr(doc, "Main", "BGScene", "menu_bg.map")));
	if(mpTxtMenuMusic)      mpTxtMenuMusic->SetText(cString::To16Char(ReadXmlAttr(doc, "Main", "Music", "music_menu.ogg")));
	if(mpTxtMenuLogo)       mpTxtMenuLogo->SetText(cString::To16Char(ReadXmlAttr(doc, "Main", "MenuLogo", "menu_logo.tga")));
	if(mpTxtMenuZoomSnd)    mpTxtMenuZoomSnd->SetText(cString::To16Char(ReadXmlAttr(doc, "Main", "ZoomSound", "ui_zoom.snt")));
	if(mpTxtMenuBgFov)      mpTxtMenuBgFov->SetText(FormatFloatW(ReadXmlFloat(doc, "Main", "BGCamera_FOV", 70.0f), 1));
	if(mpChkMenuCommentary) mpChkMenuCommentary->SetChecked(ReadXmlBool(doc, "Options", "ShowCommentary", false), false);

	if(mpTxtInvFadeIn)  mpTxtInvFadeIn->SetText(FormatFloatW(ReadXmlFloat(doc, "Inventory", "FadeInTime", 0.30f), 2));
	if(mpTxtInvFadeOut) mpTxtInvFadeOut->SetText(FormatFloatW(ReadXmlFloat(doc, "Inventory", "FadeOutTime", 0.30f), 2));
	if(mpTxtInvDefFont) mpTxtInvDefFont->SetText(cString::To16Char(ReadXmlAttr(doc, "Inventory", "DefaultFont", "game_default.fnt")));
	if(mpTxtInvHdrFont) mpTxtInvHdrFont->SetText(cString::To16Char(ReadXmlAttr(doc, "Inventory", "HeaderFont", "game_default.fnt")));
	if(mpInvDesigner)      mpInvDesigner->LoadFromMenuCfg(aInfo.msMenuCfgPath);
	if(mpMainMenuDesigner) mpMainMenuDesigner->LoadFromMenuCfg(aInfo.msMenuCfgPath);
	if(mpJournalDesigner)  mpJournalDesigner->LoadFromMenuCfg(aInfo.msMenuCfgPath);
}

bool cProjectFullConversionPanel::SaveAllConfigs()
{
	if(!mbHasFC) return false;
	bool bOk1 = SaveCoreAndResources(mBoundProject);
	bool bOk2 = SaveGameCfg(mBoundProject);
	bool bOk3 = SaveMenuCfg(mBoundProject);
	if(bOk1 && bOk2 && bOk3)
	{
		MarkDirty(false);
		if(mpOwner) mpOwner->NotifyExternalStatus(_W("Saved Full Conversion configs (main_init.cfg, resources.cfg, game.cfg, menu.cfg)"), false, true);
		return true;
	}
	if(mpOwner) mpOwner->NotifyExternalStatus(_W("Warning: One or more Full Conversion .cfg files failed to save"), true, false);
	return false;
}

bool cProjectFullConversionPanel::SaveCoreAndResources(const cProjectStoryInfo& aInfo)
{
	bool bOk = true;
	if(!aInfo.msMainInitPath.empty())
	{
		TiXmlDocument doc;
		if(cPlatform::FileExists(aInfo.msMainInitPath) && !doc.LoadFile(cString::To8Char(aInfo.msMainInitPath).c_str()))
			return false;

		TiXmlElement* pVars = EnsureXmlElem(doc, "Variables");
		if(mpTxtFcGameName) pVars->SetAttribute("GameName", cString::To8Char(mpTxtFcGameName->GetText()).c_str());
		pVars->SetAttribute("AllowHardMode", (mpChkFcHardMode && mpChkFcHardMode->IsChecked()) ? "true" : "false");

		TiXmlElement* pDirs = EnsureXmlElem(doc, "Directories");
		if(mpTxtFcSaveFolder) pDirs->SetAttribute("MainSaveFolder", cString::To8Char(mpTxtFcSaveFolder->GetText()).c_str());

		TiXmlElement* pStart = EnsureXmlElem(doc, "StartMap");
		tString sMapFile = mpTxtFcStartMap ? cString::To8Char(mpTxtFcStartMap->GetText()) : "";
		tString sF = mpTxtFcStartFolder ? cString::To8Char(mpTxtFcStartFolder->GetText()) : "";
		if(!sF.empty() && sF[sF.size() - 1] != '/') sF += "/";
		pStart->SetAttribute("File", sMapFile.c_str());
		pStart->SetAttribute("Folder", sF.c_str());
		if(mpTxtFcStartPos) pStart->SetAttribute("Pos", cString::To8Char(mpTxtFcStartPos->GetText()).c_str());

		mBoundProject.msStartMap = cString::To16Char(sMapFile);
		bOk = bOk && doc.SaveFile(cString::To8Char(aInfo.msMainInitPath).c_str());
	}

	if(!aInfo.msResourcesCfgPath.empty() && !mvResourcePaths.empty())
	{
		TiXmlDocument docRes;
		TiXmlElement* pRoot = new TiXmlElement("Resources");
		docRes.LinkEndChild(pRoot);
		for(size_t i = 0; i < mvResourcePaths.size(); ++i)
		{
			TiXmlElement* pD = new TiXmlElement("Directory");
			pD->SetAttribute("Path", mvResourcePaths[i].c_str());
			pD->SetAttribute("AddSubDirs", "true");
			pRoot->LinkEndChild(pD);
		}
		bOk = bOk && docRes.SaveFile(cString::To8Char(aInfo.msResourcesCfgPath).c_str());
	}
	return bOk;
}

bool cProjectFullConversionPanel::SaveGameCfg(const cProjectStoryInfo& aInfo)
{
	if(aInfo.msGameCfgPath.empty()) return false;
	TiXmlDocument doc;
	if(cPlatform::FileExists(aInfo.msGameCfgPath) && !doc.LoadFile(cString::To8Char(aInfo.msGameCfgPath).c_str()))
		return false;

	// Lantern
	mLanternColor.r = cMath::Clamp(ParseFloatBox(mpTxtLanternR, mLanternColor.r), 0.0f, 2.0f);
	mLanternColor.g = cMath::Clamp(ParseFloatBox(mpTxtLanternG, mLanternColor.g), 0.0f, 2.0f);
	mLanternColor.b = cMath::Clamp(ParseFloatBox(mpTxtLanternB, mLanternColor.b), 0.0f, 2.0f);
	if(mLanternColor.a <= 0.05f) mLanternColor.a = 0.7f;

	TiXmlElement* pLan = EnsureXmlElem(doc, "Player_Lantern");
	WriteXmlColor(pLan, "Color", mLanternColor);
	WriteXmlFloat(pLan, "Radius", ParseFloatBox(mpTxtLanternRadius, 11.0f), 2);
	WriteXmlFloat(pLan, "LowerOilSpeed", cMath::Max(0.0f, ParseFloatBox(mpTxtLanternOilSpeed, 0.2f)), 3);
	WriteXmlFloat(pLan, "FadeLightOilAmount", cMath::Max(0.0f, ParseFloatBox(mpTxtLanternFadeOil, 15.0f)), 1);
	pLan->SetAttribute("CastShadows", (mpChkLanternShadows && mpChkLanternShadows->IsChecked()) ? "true" : "false");
	WriteXmlVec3(pLan, "LocalOffset", cVector3f(
		ParseFloatBox(mpTxtLanternOffX, 0.3f),
		ParseFloatBox(mpTxtLanternOffY, -0.3f),
		ParseFloatBox(mpTxtLanternOffZ, -0.1f)));
	pLan->SetAttribute("Gobo", cString::To8Char(mpTxtLanternGobo->GetText()).c_str());
	pLan->SetAttribute("TurnOnSound", cString::To8Char(mpTxtLanternOnSnd->GetText()).c_str());
	pLan->SetAttribute("TurnOffSound", cString::To8Char(mpTxtLanternOffSnd->GetText()).c_str());
	pLan->SetAttribute("OutOfOilSound", cString::To8Char(mpTxtLanternEmptySnd->GetText()).c_str());
	pLan->SetAttribute("DisabledSound", cString::To8Char(mpTxtLanternDisSnd->GetText()).c_str());

	// Darkness
	TiXmlElement* pDark = EnsureXmlElem(doc, "Player_Darkness");
	WriteXmlFloat(pDark, "MinLightLevel", ParseFloatBox(mpTxtDarkMinLight, 0.15f), 2);
	WriteXmlFloat(pDark, "SanityLossPerSecond", ParseFloatBox(mpTxtDarkSanityLoss, 0.35f), 2);
	WriteXmlFloat(pDark, "RadiusAdd", ParseFloatBox(mpTxtDarkRadiusAdd, 10.0f), 1);
	pDark->SetAttribute("LoopSoundFile", cString::To8Char(mpTxtDarkLoopSnd->GetText()).c_str());

	// Player General & Body
	TiXmlElement* pGen = EnsureXmlElem(doc, "Player_General");
	WriteXmlFloat(pGen, "FOV", cMath::Clamp(ParseFloatBox(mpTxtPlFov, 70.0f), 40.0f, 120.0f), 1);
	WriteXmlFloat(pGen, "NearClipPlane", cMath::Clamp(ParseFloatBox(mpTxtPlNearClip, 0.05f), 0.01f, 1.0f), 3);
	WriteXmlFloat(pGen, "FarClipPlane", cMath::Max(20.0f, ParseFloatBox(mpTxtPlFarClip, 400.0f)), 1);
	WriteXmlFloat(pGen, "FallDamageSpeed_Min", ParseFloatBox(mpTxtPlFallMinSpeed, 10.0f), 1);
	WriteXmlFloat(pGen, "FallDamage_Min", ParseFloatBox(mpTxtPlFallMinDmg, 10.0f), 1);

	TiXmlElement* pBody = EnsureXmlElem(doc, "Player_Body");
	float fSX = ParseFloatBox(mpTxtPlSizeX, 0.8f);
	float fSY = ParseFloatBox(mpTxtPlSizeY, 1.7f);
	float fSZ = ParseFloatBox(mpTxtPlSizeZ, 0.8f);
	WriteXmlVec3(pBody, "Size", cVector3f(fSX, fSY, fSZ));
	WriteXmlVec3(pBody, "CrouchSize", cVector3f(fSX, ParseFloatBox(mpTxtPlCrouchY, 1.1f), fSZ));
	WriteXmlVec3(pBody, "CameraPosAdd", cVector3f(0.0f, ParseFloatBox(mpTxtPlCamAddY, -0.05f), 0.0f));
	WriteXmlFloat(pBody, "Mass", ParseFloatBox(mpTxtPlMass, 70.0f), 1);
	WriteXmlVec3(pBody, "GravityForce", cVector3f(0.0f, ParseFloatBox(mpTxtPlGravityY, -20.0f), 0.0f));
	WriteXmlFloat(pBody, "MaxStepSize", ParseFloatBox(mpTxtPlMaxStep, 0.35f), 2);

	// Movement
	TiXmlElement* pMove = EnsureXmlElem(doc, "Player_Movement_Normal");
	WriteXmlFloat(pMove, "MaxForwardSpeed", ParseFloatBox(mpTxtPlFwdSpeed, 2.5f), 2);
	WriteXmlFloat(pMove, "MaxBackwardSpeed", ParseFloatBox(mpTxtPlBackSpeed, 2.0f), 2);
	WriteXmlFloat(pMove, "MaxSidwaySpeed", ParseFloatBox(mpTxtPlSideSpeed, 2.25f), 2);
	WriteXmlFloat(pMove, "RunForwardMul", ParseFloatBox(mpTxtPlRunMul, 1.7f), 2);
	WriteXmlFloat(pMove, "CrouchForwardMul", ParseFloatBox(mpTxtPlCrouchMul, 0.65f), 2);
	WriteXmlFloat(pMove, "JumpStartForce", ParseFloatBox(mpTxtPlJumpForce, 280.0f), 1);

	// Sanity
	TiXmlElement* pSan = EnsureXmlElem(doc, "Player_Sanity");
	WriteXmlFloat(pSan, "SanityRegainSpeed", ParseFloatBox(mpTxtPlSanityRegain, 0.5f), 2);
	WriteXmlFloat(pSan, "SanityEffectsStart", ParseFloatBox(mpTxtPlSanityFxStart, 65.0f), 1);
	WriteXmlFloat(pSan, "SanityLowLimit", ParseFloatBox(mpTxtPlSanityLow, 25.0f), 1);
	WriteXmlFloat(pSan, "NearEnemyDecrease", ParseFloatBox(mpTxtPlNearEnemyDrain, 2.0f), 2);

	// Character & Horror Sound Bank
	for(size_t i = 0; i < mvSoundRows.size(); ++i)
	{
		const sSoundRow& r = mvSoundRows[i];
		if(r.mpTxt)
		{
			TiXmlElement* pSec = EnsureXmlElem(doc, r.msSection.c_str());
			pSec->SetAttribute(r.msKey.c_str(), cString::To8Char(r.mpTxt->GetText()).c_str());
		}
	}

	// Grab / Interaction
	TiXmlElement* pInt = EnsureXmlElem(doc, "Player_Interaction");
	WriteXmlFloat(pInt, "GrabMaxForce", ParseFloatBox(mpTxtGrabForce, 10000.0f), 1);
	WriteXmlFloat(pInt, "GrabMaxTorque", ParseFloatBox(mpTxtGrabTorque, 1000.0f), 1);
	WriteXmlFloat(pInt, "GrabMinSlowPlayerMass", ParseFloatBox(mpTxtGrabMinMass, 10.0f), 1);
	WriteXmlFloat(pInt, "GrabMaxSlowPlayerMass", ParseFloatBox(mpTxtGrabMaxMass, 40.0f), 1);

	return doc.SaveFile(cString::To8Char(aInfo.msGameCfgPath).c_str());
}

bool cProjectFullConversionPanel::SaveMenuCfg(const cProjectStoryInfo& aInfo)
{
	if(aInfo.msMenuCfgPath.empty()) return false;
	TiXmlDocument doc;
	if(cPlatform::FileExists(aInfo.msMenuCfgPath) && !doc.LoadFile(cString::To8Char(aInfo.msMenuCfgPath).c_str()))
		return false;

	bool bMMDirty = (mpMainMenuDesigner != NULL && mpMainMenuDesigner->IsModified());
	bool bInvDirty = (mpInvDesigner != NULL && mpInvDesigner->IsModified());
	bool bJrnDirty = (mpJournalDesigner != NULL && mpJournalDesigner->IsModified());

	// Write Section 2 basic fields only when MainMenuDesigner wasn't modified (prevents overwrite race!)
	if(!bMMDirty)
	{
		TiXmlElement* pMain = EnsureXmlElem(doc, "Main");
		if(mpTxtMenuBgMap)   pMain->SetAttribute("BGScene", cString::To8Char(mpTxtMenuBgMap->GetText()).c_str());
		if(mpTxtMenuMusic)   pMain->SetAttribute("Music", cString::To8Char(mpTxtMenuMusic->GetText()).c_str());
		if(mpTxtMenuLogo)    pMain->SetAttribute("MenuLogo", cString::To8Char(mpTxtMenuLogo->GetText()).c_str());
		if(mpTxtMenuZoomSnd) pMain->SetAttribute("ZoomSound", cString::To8Char(mpTxtMenuZoomSnd->GetText()).c_str());
		WriteXmlFloat(pMain, "BGCamera_FOV", cMath::Clamp(ParseFloatBox(mpTxtMenuBgFov, 70.0f), 30.0f, 110.0f), 1);
	}

	TiXmlElement* pOpt = EnsureXmlElem(doc, "Options");
	pOpt->SetAttribute("ShowCommentary", (mpChkMenuCommentary && mpChkMenuCommentary->IsChecked()) ? "true" : "false");

	TiXmlElement* pInv = EnsureXmlElem(doc, "Inventory");
	WriteXmlFloat(pInv, "FadeInTime", cMath::Max(0.01f, ParseFloatBox(mpTxtInvFadeIn, 0.30f)), 2);
	WriteXmlFloat(pInv, "FadeOutTime", cMath::Max(0.01f, ParseFloatBox(mpTxtInvFadeOut, 0.30f)), 2);
	if(mpTxtInvDefFont) pInv->SetAttribute("DefaultFont", cString::To8Char(mpTxtInvDefFont->GetText()).c_str());
	if(mpTxtInvHdrFont) pInv->SetAttribute("HeaderFont", cString::To8Char(mpTxtInvHdrFont->GetText()).c_str());

	bool bSaved = doc.SaveFile(cString::To8Char(aInfo.msMenuCfgPath).c_str());
	if(bSaved && bMMDirty)
		bSaved = mpMainMenuDesigner->SaveToMenuCfg(aInfo.msMenuCfgPath);
	if(bSaved && bInvDirty)
		bSaved = mpInvDesigner->SaveToMenuCfg(aInfo.msMenuCfgPath);
	if(bSaved && bJrnDirty)
		bSaved = mpJournalDesigner->SaveToMenuCfg(aInfo.msMenuCfgPath);

	// Keep Section 2 textboxes & MainMenuDesigner cleanly in sync after save!
	if(bSaved && mpMainMenuDesigner)
	{
		if(bMMDirty) LoadMenuCfg(aInfo);
		else         mpMainMenuDesigner->LoadFromMenuCfg(aInfo.msMenuCfgPath);
	}
	return bSaved;
}

//--------------------------------------------------------------------
// Standalone Launchers & Starter inventory.hps
//--------------------------------------------------------------------

bool cProjectFullConversionPanel::GenerateLaunchersForFC(const tWString& asGameDir, const cProjectStoryInfo& aInfo)
{
	if(asGameDir.empty() || aInfo.msFolderName.empty()) return false;
	tWString sDir = cString::AddSlashAtEndW(cString::ReplaceCharToW(asGameDir, _W("\\"), _W("/")));
	tString sFc = cString::To8Char(aInfo.msFolderName);

	// 1. Windows .bat launcher
	tWString sBatPath = sDir + _W("Launch_") + aInfo.msFolderName + _W(".bat");
	bool bBatOk = false;
	if(FILE* fp = cPlatform::OpenFile(sBatPath, _W("wb")))
	{
		fprintf(fp, "@echo off\r\n");
		fprintf(fp, "cd /d \"%%~dp0\"\r\n");
		fprintf(fp, "if exist \"Amnesia.exe\" (\r\n");
		fprintf(fp, "    start \"\" \"Amnesia.exe\" %s/config/main_init.cfg\r\n", sFc.c_str());
		fprintf(fp, ") else if exist \"Amnesia_NoSteam.exe\" (\r\n");
		fprintf(fp, "    start \"\" \"Amnesia_NoSteam.exe\" %s/config/main_init.cfg\r\n", sFc.c_str());
		fprintf(fp, ") else (\r\n");
		fprintf(fp, "    echo Could not find Amnesia.exe in this folder!\r\n");
		fprintf(fp, "    pause\r\n");
		fprintf(fp, ")\r\n");
		fclose(fp);
		bBatOk = true;
	}

	// 2. Linux .sh launcher
	tWString sShPath = sDir + _W("launch_") + aInfo.msFolderName + _W(".sh");
	bool bShOk = false;
	if(FILE* fp = cPlatform::OpenFile(sShPath, _W("wb")))
	{
		fprintf(fp, "#!/usr/bin/env bash\n");
		fprintf(fp, "cd \"$(dirname \"$0\")\"\n");
		fprintf(fp, "if [ -x ./Amnesia.bin.x86_64 ]; then\n");
		fprintf(fp, "    LD_LIBRARY_PATH=\"./libs64:${LD_LIBRARY_PATH:-}\" ./Amnesia.bin.x86_64 %s/config/main_init.cfg \"$@\"\n", sFc.c_str());
		fprintf(fp, "elif [ -x ./Amnesia.bin64 ]; then\n");
		fprintf(fp, "    LD_LIBRARY_PATH=\"./libs64:${LD_LIBRARY_PATH:-}\" ./Amnesia.bin64 %s/config/main_init.cfg \"$@\"\n", sFc.c_str());
		fprintf(fp, "elif [ -x ./Amnesia.bin.x86 ]; then\n");
		fprintf(fp, "    LD_LIBRARY_PATH=\"./libs:${LD_LIBRARY_PATH:-}\" ./Amnesia.bin.x86 %s/config/main_init.cfg \"$@\"\n", sFc.c_str());
		fprintf(fp, "else\n");
		fprintf(fp, "    echo \"Could not find Amnesia binary in $(pwd)\"\n");
		fprintf(fp, "    exit 1\n");
		fprintf(fp, "fi\n");
		fclose(fp);
#ifndef WIN32
		chmod(cString::To8Char(sShPath).c_str(), 0755);
#endif
		bShOk = true;
	}
	return bBatOk && bShOk;
}

bool cProjectFullConversionPanel::EnsureInventoryHps(const cProjectStoryInfo& aInfo, tWString& asOutPath)
{
	tWString sMapsDir = cString::AddSlashAtEndW(aInfo.msRootDir) + cString::AddSlashAtEndW(aInfo.msMapsFolder);
	asOutPath = sMapsDir + _W("inventory.hps");
	if(cPlatform::FileExists(asOutPath)) return true;

	if(FILE* fp = cPlatform::OpenFile(asOutPath, _W("wb")))
	{
		fprintf(fp, "// ==========================================================\n");
		fprintf(fp, "// Global Inventory Item Combinations (Full Conversion)\n");
		fprintf(fp, "// ==========================================================\n\n");
		fprintf(fp, "void OnGameStart()\n");
		fprintf(fp, "{\n");
		fprintf(fp, "    // Register global item combinations across all maps:\n");
		fprintf(fp, "    // AddCombineCallback(\"\", \"item_a\", \"item_b\", \"Combine_Example\", true);\n");
		fprintf(fp, "}\n\n");
		fprintf(fp, "void Combine_Example(string &in asItemA, string &in asItemB)\n");
		fprintf(fp, "{\n");
		fprintf(fp, "    PlayGuiSound(\"12_make_drill.snt\", 0.8f);\n");
		fprintf(fp, "    RemoveItem(asItemA);\n");
		fprintf(fp, "    RemoveItem(asItemB);\n");
		fprintf(fp, "    // GiveItem(\"crafted_item\", \"Puzzle\", \"Crafted\", \"crafted.tga\", 0);\n");
		fprintf(fp, "}\n");
		fclose(fp);
		return true;
	}
	return false;
}

//--------------------------------------------------------------------
// Helpers: Lantern Swatch, Sound Audition & File Picker
//--------------------------------------------------------------------

void cProjectFullConversionPanel::UpdateLanternColorPreview()
{
	if(mpFrmLanternSwatch)
		mpFrmLanternSwatch->SetBackGroundColor(cColor(cMath::Clamp(mLanternColor.r, 0.0f, 1.0f),
													  cMath::Clamp(mLanternColor.g, 0.0f, 1.0f),
													  cMath::Clamp(mLanternColor.b, 0.0f, 1.0f), 1.0f));
}

void cProjectFullConversionPanel::DestroyLanternIconGfx()
{
	if(mpLanternIconGfx && mpSet && mpSet->GetGui())
	{
		mpSet->GetGui()->DestroyGfx(mpLanternIconGfx);
	}
	mpLanternIconGfx = NULL;
}

tWString cProjectFullConversionPanel::ResolveEntityOrIconPath(const tString& asName, const tWString& asSubHint) const
{
	if(asName.empty() || mpEditor == NULL) return _W("");
	tWString sNorm = cString::ReplaceCharToW(cString::To16Char(asName), _W("\\"), _W("/"));
	if(cPlatform::FileExists(sNorm)) return sNorm;

	tWString sFc = (mbHasFC && !mBoundProject.msRootDir.empty())
		? cString::AddSlashAtEndW(cString::ReplaceCharToW(mBoundProject.msRootDir, _W("\\"), _W("/"))) : _W("");
	tWString sGame = cString::AddSlashAtEndW(cString::ReplaceCharToW(mpEditor->GetWorkingDir(), _W("\\"), _W("/")));

	tWString cands[10];
	int n = 0;
	if(!sFc.empty())
	{
		cands[n++] = sFc + sNorm;
		if(!asSubHint.empty()) cands[n++] = sFc + asSubHint + sNorm;
		cands[n++] = sFc + _W("graphics/item/") + sNorm;
		cands[n++] = sFc + _W("entities/item/lantern/") + sNorm;
	}
	cands[n++] = sGame + sNorm;
	if(!asSubHint.empty()) cands[n++] = sGame + asSubHint + sNorm;
	cands[n++] = sGame + _W("graphics/item/") + sNorm;
	cands[n++] = sGame + _W("entities/item/lantern/") + sNorm;
	for(int i = 0; i < n; ++i)
		if(cPlatform::FileExists(cands[i])) return cands[i];

	if(mpEditor->GetEngine() && mpEditor->GetEngine()->GetResources())
	{
		tWString sFound = mpEditor->GetEngine()->GetResources()->GetFileSearcher()->GetFilePath(cString::To8Char(cString::GetFileNameW(sNorm)));
		if(!sFound.empty() && cPlatform::FileExists(sFound)) return sFound;
	}
	return _W("");
}

void cProjectFullConversionPanel::RefreshLanternIconPreview()
{
	DestroyLanternIconGfx();
	if(mpTxtLanternEntity == NULL || mpEditor == NULL || mpEditor->GetEngine() == NULL) return;

	tString sEntName = cString::To8Char(mpTxtLanternEntity->GetText());
	tWString sEntFull = ResolveEntityOrIconPath(sEntName, _W("entities/item/"));
	tString sIconFile;

	// Parse ImageFile from the .ent's UserDefinedVariables XML
	if(!sEntFull.empty())
	{
		TiXmlDocument doc;
		if(doc.LoadFile(cString::To8Char(sEntFull).c_str()))
		{
			TiXmlElement* pRoot = doc.FirstChildElement("Entity");
			TiXmlElement* pVars = pRoot ? pRoot->FirstChildElement("UserDefinedVariables") : doc.FirstChildElement("UserDefinedVariables");
			if(pVars)
			{
				for(TiXmlElement* pV = pVars->FirstChildElement("Var"); pV; pV = pV->NextSiblingElement("Var"))
				{
					const char* szN = pV->Attribute("Name");
					const char* szVal = pV->Attribute("Value");
					if(szN && szVal && szVal[0] && cString::ToLowerCase(tString(szN)) == "imagefile")
					{
						sIconFile = szVal;
						break;
					}
				}
			}
		}
	}

	if(sIconFile.empty())
	{
		// Fallback to conventional lantern icon
		tString sLow = cString::ToLowerCase(sEntName);
		if(sLow.find("lantern") != tString::npos)
			sIconFile = "lantern.tga";
	}

	tWString sIconFull = ResolveEntityOrIconPath(sIconFile, _W("graphics/item/"));
	if(!sIconFull.empty())
	{
		cResources* pRes = mpEditor->GetEngine()->GetResources();
		cBitmap* pBmp = pRes->GetBitmapLoaderHandler()->LoadBitmap(sIconFull, 0);
		if(pBmp)
		{
			iLowLevelGraphics* pLLG = mpEditor->GetEngine()->GetGraphics()->GetLowLevel();
			iTexture* pTex = pLLG ? pLLG->CreateTexture("FC_ItemIconPreview", eTextureType_Rect, eTextureUsage_Normal) : NULL;
			if(pTex && pTex->CreateFromBitmap(pBmp))
			{
				pTex->SetWrapS(eTextureWrap_ClampToEdge);
				pTex->SetWrapT(eTextureWrap_ClampToEdge);
				mpLanternIconGfx = mpSet->GetGui()->CreateGfxTexture(pTex, true, eGuiMaterial_Alpha);
			}
			else if(pTex)
			{
				hplDelete(pTex);
			}
			hplDelete(pBmp);
		}
	}

	if(mpLblLanternIconName)
	{
		if(!sIconFile.empty())
			mpLblLanternIconName->SetText(_W("Icon: ") + cString::GetFileNameW(cString::To16Char(sIconFile)));
		else
			mpLblLanternIconName->SetText(_W("Icon: (none in .ent)"));
	}
}

bool cProjectFullConversionPanel::LanternIcon_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == NULL || mpSet == NULL || mpWhiteGfx == NULL) return true;
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	cVector3f p = apWidget->GetGlobalPosition();
	cVector2f s = apWidget->GetSize();
	float z = p.z + 0.15f;

	if(mpLanternIconGfx)
	{
		cVector2f isz = mpLanternIconGfx->GetImageSize();
		float pad = 5.0f;
		float maxW = cMath::Max(8.0f, s.x - pad * 2.0f);
		float maxH = cMath::Max(8.0f, s.y - pad * 2.0f);
		float dw = maxW, dh = maxH;
		if(isz.x > 1.0f && isz.y > 1.0f)
		{
			float sc = cMath::Min(maxW / isz.x, maxH / isz.y);
			dw = isz.x * sc;
			dh = isz.y * sc;
		}
		mpSet->DrawGfx(mpLanternIconGfx, cVector3f(p.x + (s.x - dw) * 0.5f, p.y + (s.y - dh) * 0.5f, z + 0.05f), cVector2f(dw, dh), cColor(1, 1));
	}
	else if(mpSet->GetSkin() && mpSet->GetSkin()->GetFont(eGuiSkinFont_Default))
	{
		iFontData* pF = mpSet->GetSkin()->GetFont(eGuiSkinFont_Default)->mpFont;
		if(pF)
			mpSet->DrawFont(_W("NO ICON"), pF, cVector3f(p.x + s.x * 0.5f, p.y + s.y * 0.5f - 5.0f, z + 0.05f),
							cVector2f(9.5f, 9.5f), pal.mTextMuted, eFontAlign_Center);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, LanternIcon_OnDraw);

tWString cProjectFullConversionPanel::GetPlayerPresetsDir() const
{
	tWString sPersonal = cPlatform::GetSystemSpecialPath(eSystemPath_Personal);
	sPersonal = cString::AddSlashAtEndW(cString::ReplaceCharToW(sPersonal, _W("\\"), _W("/")));
	tWString sDir = sPersonal + PERSONAL_RELATIVEROOT + _W("HPL2/ToolhubPlayerPresets/");
	iEditorBase::EnsureDirectoryTree(sDir);
	return sDir;
}

void cProjectFullConversionPanel::RefreshCustomPlayerPresetsList()
{
	mvCustomPresetNames.clear();
	if(mpCmbCustomPresets) mpCmbCustomPresets->ClearItems();

	tWString sDir = GetPlayerPresetsDir();
	tWStringList lstFiles;
	cPlatform::FindFilesInDir(lstFiles, sDir, _W("*.xml"), false);
	for(tWStringListIt it = lstFiles.begin(); it != lstFiles.end(); ++it)
	{
		tWString sStem = cString::SetFileExtW(*it, _W(""));
		if(!sStem.empty())
		{
			mvCustomPresetNames.push_back(sStem);
			if(mpCmbCustomPresets) mpCmbCustomPresets->AddItem(sStem);
		}
	}
	if(mpCmbCustomPresets && !mvCustomPresetNames.empty())
		mpCmbCustomPresets->SetSelectedItem(0, false, false);
}

bool cProjectFullConversionPanel::SaveCustomPlayerPreset(const tWString& asName)
{
	tWString sClean = asName;
	for(size_t i = 0; i < sClean.size(); ++i)
	{
		wchar_t c = sClean[i];
		if(c == L'/' || c == L'\\' || c == L':' || c == L'*' || c == L'?' || c == L'"' || c == L'<' || c == L'>' || c == L'|')
			sClean[i] = L'_';
	}
	if(sClean.empty()) return false;

	TiXmlDocument doc;
	TiXmlElement* pRoot = new TiXmlElement("PlayerPreset");
	doc.LinkEndChild(pRoot);
	auto Put = [&](const char* k, cWidgetTextBox* pBox) { if(pBox) pRoot->SetAttribute(k, cString::To8Char(pBox->GetText()).c_str()); };
	Put("FOV", mpTxtPlFov); Put("NearClip", mpTxtPlNearClip); Put("FarClip", mpTxtPlFarClip);
	Put("SizeX", mpTxtPlSizeX); Put("SizeY", mpTxtPlSizeY); Put("SizeZ", mpTxtPlSizeZ);
	Put("CrouchY", mpTxtPlCrouchY); Put("CamAddY", mpTxtPlCamAddY); Put("Mass", mpTxtPlMass); Put("GravityY", mpTxtPlGravityY);
	Put("FwdSpeed", mpTxtPlFwdSpeed); Put("BackSpeed", mpTxtPlBackSpeed); Put("SideSpeed", mpTxtPlSideSpeed);
	Put("RunMul", mpTxtPlRunMul); Put("CrouchMul", mpTxtPlCrouchMul); Put("JumpForce", mpTxtPlJumpForce); Put("MaxStep", mpTxtPlMaxStep);
	Put("SanityRegain", mpTxtPlSanityRegain); Put("SanityFx", mpTxtPlSanityFxStart); Put("SanityLow", mpTxtPlSanityLow);
	Put("NearEnemyDrain", mpTxtPlNearEnemyDrain); Put("FallMinSpeed", mpTxtPlFallMinSpeed); Put("FallMinDmg", mpTxtPlFallMinDmg);
	Put("LanternR", mpTxtLanternR); Put("LanternG", mpTxtLanternG); Put("LanternB", mpTxtLanternB);
	Put("LanternRadius", mpTxtLanternRadius); Put("LanternOil", mpTxtLanternOilSpeed); Put("LanternFade", mpTxtLanternFadeOil);
	Put("LanternEntity", mpTxtLanternEntity);
	pRoot->SetAttribute("LanternShadows", (mpChkLanternShadows && mpChkLanternShadows->IsChecked()) ? "true" : "false");
	Put("DarkMinLight", mpTxtDarkMinLight); Put("DarkSanityLoss", mpTxtDarkSanityLoss); Put("DarkRadiusAdd", mpTxtDarkRadiusAdd);
	Put("LanternOnSnd", mpTxtLanternOnSnd); Put("LanternOffSnd", mpTxtLanternOffSnd);
	Put("LanternEmptySnd", mpTxtLanternEmptySnd); Put("LanternDisSnd", mpTxtLanternDisSnd); Put("DarkLoopSnd", mpTxtDarkLoopSnd);

	TiXmlElement* pSnds = new TiXmlElement("Sounds");
	pRoot->LinkEndChild(pSnds);
	for(size_t i = 0; i < mvSoundRows.size(); ++i)
		if(mvSoundRows[i].mpTxt) pSnds->SetAttribute(mvSoundRows[i].msKey.c_str(), cString::To8Char(mvSoundRows[i].mpTxt->GetText()).c_str());

	tWString sPath = GetPlayerPresetsDir() + sClean + _W(".xml");
	bool bOk = doc.SaveFile(cString::To8Char(sPath).c_str());
	if(bOk) RefreshCustomPlayerPresetsList();
	return bOk;
}

bool cProjectFullConversionPanel::LoadCustomPlayerPreset(const tWString& asName)
{
	if(asName.empty()) return false;
	tWString sPath = GetPlayerPresetsDir() + asName + _W(".xml");
	TiXmlDocument doc;
	if(!doc.LoadFile(cString::To8Char(sPath).c_str())) return false;
	TiXmlElement* pRoot = doc.FirstChildElement("PlayerPreset");
	if(pRoot == NULL) return false;

	mbSyncing = true;
	auto Get = [&](const char* k, cWidgetTextBox* pBox)
	{
		if(pBox) { const char* v = pRoot->Attribute(k); if(v) pBox->SetText(cString::To16Char(v)); }
	};
	Get("FOV", mpTxtPlFov); Get("NearClip", mpTxtPlNearClip); Get("FarClip", mpTxtPlFarClip);
	Get("SizeX", mpTxtPlSizeX); Get("SizeY", mpTxtPlSizeY); Get("SizeZ", mpTxtPlSizeZ);
	Get("CrouchY", mpTxtPlCrouchY); Get("CamAddY", mpTxtPlCamAddY); Get("Mass", mpTxtPlMass); Get("GravityY", mpTxtPlGravityY);
	Get("FwdSpeed", mpTxtPlFwdSpeed); Get("BackSpeed", mpTxtPlBackSpeed); Get("SideSpeed", mpTxtPlSideSpeed);
	Get("RunMul", mpTxtPlRunMul); Get("CrouchMul", mpTxtPlCrouchMul); Get("JumpForce", mpTxtPlJumpForce); Get("MaxStep", mpTxtPlMaxStep);
	Get("SanityRegain", mpTxtPlSanityRegain); Get("SanityFx", mpTxtPlSanityFxStart); Get("SanityLow", mpTxtPlSanityLow);
	Get("NearEnemyDrain", mpTxtPlNearEnemyDrain); Get("FallMinSpeed", mpTxtPlFallMinSpeed); Get("FallMinDmg", mpTxtPlFallMinDmg);
	Get("LanternR", mpTxtLanternR); Get("LanternG", mpTxtLanternG); Get("LanternB", mpTxtLanternB);
	Get("LanternRadius", mpTxtLanternRadius); Get("LanternOil", mpTxtLanternOilSpeed); Get("LanternFade", mpTxtLanternFadeOil);
	Get("LanternEntity", mpTxtLanternEntity);
	if(mpChkLanternShadows && pRoot->Attribute("LanternShadows"))
		mpChkLanternShadows->SetChecked(tString(pRoot->Attribute("LanternShadows")) == "true", false);
	Get("DarkMinLight", mpTxtDarkMinLight); Get("DarkSanityLoss", mpTxtDarkSanityLoss); Get("DarkRadiusAdd", mpTxtDarkRadiusAdd);
	Get("LanternOnSnd", mpTxtLanternOnSnd); Get("LanternOffSnd", mpTxtLanternOffSnd);
	Get("LanternEmptySnd", mpTxtLanternEmptySnd); Get("LanternDisSnd", mpTxtLanternDisSnd); Get("DarkLoopSnd", mpTxtDarkLoopSnd);

	if(TiXmlElement* pSnds = pRoot->FirstChildElement("Sounds"))
	{
		for(size_t i = 0; i < mvSoundRows.size(); ++i)
		{
			const char* v = pSnds->Attribute(mvSoundRows[i].msKey.c_str());
			if(v && mvSoundRows[i].mpTxt) mvSoundRows[i].mpTxt->SetText(cString::To16Char(v));
		}
	}
	mLanternColor.r = cMath::Clamp(ParseFloatBox(mpTxtLanternR, 0.88f), 0.0f, 1.0f);
	mLanternColor.g = cMath::Clamp(ParseFloatBox(mpTxtLanternG, 0.72f), 0.0f, 1.0f);
	mLanternColor.b = cMath::Clamp(ParseFloatBox(mpTxtLanternB, 0.48f), 0.0f, 1.0f);
	mbSyncing = false;

	UpdateLanternColorPreview();
	RefreshLanternIconPreview();
	MarkDirty(true);
	return true;
}

void cProjectFullConversionPanel::StopAllAudition()
{
	if(mpEditor && mpEditor->GetEngine() && mpEditor->GetEngine()->GetSound())
	{
		cSound* pSnd = mpEditor->GetEngine()->GetSound();
		if(mbAuditionIsMusic && pSnd->GetMusicHandler())
		{
			if(mbAuditionPaused) pSnd->GetMusicHandler()->Resume();
			pSnd->GetMusicHandler()->Stop(0.15f);
		}
		if(mpAuditionEntry && pSnd->GetSoundHandler() && pSnd->GetSoundHandler()->IsValid(mpAuditionEntry, mlAuditionEntryId))
			mpAuditionEntry->Stop();
	}
	if(mpMainMenuDesigner)
		mpMainMenuDesigner->StopAllAuditionAudio();
	mpActiveAuditionBtn = NULL;
	mbAuditionIsMusic = false;
	mbAuditionPaused = false;
	mpAuditionEntry = NULL;
	mlAuditionEntryId = -1;
	SyncAuditionButtonsUI();
}

void cProjectFullConversionPanel::SyncAuditionButtonsUI()
{
	if(mpActiveAuditionBtn && mpEditor && mpEditor->GetEngine() && mpEditor->GetEngine()->GetSound())
	{
		cSound* pSnd = mpEditor->GetEngine()->GetSound();
		if(mbAuditionIsMusic)
		{
			if(pSnd->GetMusicHandler() == NULL || pSnd->GetMusicHandler()->GetCurrentSong() == NULL)
			{
				mpActiveAuditionBtn = NULL;
				mbAuditionIsMusic = false;
				mbAuditionPaused = false;
			}
		}
		else
		{
			if(mpAuditionEntry == NULL || pSnd->GetSoundHandler() == NULL || !pSnd->GetSoundHandler()->IsValid(mpAuditionEntry, mlAuditionEntryId))
			{
				mpActiveAuditionBtn = NULL;
				mpAuditionEntry = NULL;
				mlAuditionEntryId = -1;
			}
		}
	}

	const cColor colStop(0.92f, 0.34f, 0.34f, 1.0f);
	const cColor colNone(0, 0, 0, 0);
	for(std::map<iWidget*, cWidgetTextBox*>::iterator it = mmapTestBtnToBox.begin(); it != mmapTestBtnToBox.end(); ++it)
	{
		cWidgetButton* pBtn = static_cast<cWidgetButton*>(it->first);
		if(pBtn == NULL) continue;
		bool bPlaying = (it->first == mpActiveAuditionBtn);
		tWString sWant = bPlaying ? _W("Stop") : _W("Play");
		if(pBtn->GetText() != sWant) pBtn->SetText(sWant);
		pBtn->SetAccentColor(bPlaying ? colStop : colNone);
	}

	bool bAnyPlaying = (mpActiveAuditionBtn != NULL);
	if(mpBtnPauseMenuMusic)
	{
		mpBtnPauseMenuMusic->SetEnabled(bAnyPlaying && mbAuditionIsMusic);
		tWString sP = mbAuditionPaused ? _W("Resume") : _W("Pause");
		if(mpBtnPauseMenuMusic->GetText() != sP) mpBtnPauseMenuMusic->SetText(sP);
	}
	if(mpBtnMenuAudioStop)
	{
		mpBtnMenuAudioStop->SetEnabled(bAnyPlaying);
		mpBtnMenuAudioStop->SetAccentColor(bAnyPlaying ? colStop : colNone);
	}
	if(mpBtnPlayerAudioStop)
	{
		mpBtnPlayerAudioStop->SetEnabled(bAnyPlaying);
		mpBtnPlayerAudioStop->SetAccentColor(bAnyPlaying ? colStop : colNone);
	}
}

void cProjectFullConversionPanel::SetAuditionVolumePct(float afPct)
{
	mfAuditionVolume = cMath::Clamp(afPct / 100.0f, 0.0f, 1.0f);
	mbSyncing = true;
	tWString sV = cString::ToStringW((int)floorf(mfAuditionVolume * 100.0f + 0.5f));
	if(mpTxtPlayerAudioVol && mpTxtPlayerAudioVol->GetText() != sV) mpTxtPlayerAudioVol->SetText(sV);
	if(mpTxtMenuAudioVol && mpTxtMenuAudioVol->GetText() != sV) mpTxtMenuAudioVol->SetText(sV);
	mbSyncing = false;

	if(mpEditor && mpEditor->GetEngine() && mpEditor->GetEngine()->GetSound())
	{
		cSound* pSnd = mpEditor->GetEngine()->GetSound();
		if(mbAuditionIsMusic && pSnd->GetMusicHandler() && pSnd->GetMusicHandler()->GetCurrentSong())
		{
			pSnd->GetMusicHandler()->GetCurrentSong()->mfMaxVolume = mfAuditionVolume;
			pSnd->GetMusicHandler()->GetCurrentSong()->mfVolume = mfAuditionVolume;
			if(pSnd->GetMusicHandler()->GetCurrentSong()->mpStream)
				pSnd->GetMusicHandler()->GetCurrentSong()->mpStream->SetVolume(mfAuditionVolume);
		}
		if(mpAuditionEntry && pSnd->GetSoundHandler() && pSnd->GetSoundHandler()->IsValid(mpAuditionEntry, mlAuditionEntryId))
			mpAuditionEntry->SetDefaultVolume(mfAuditionVolume);
	}
}

void cProjectFullConversionPanel::AuditionAudioForButton(iWidget* apBtn, const tString& asSoundName, bool abForceMusic)
{
	if(apBtn == NULL) return;
	if(apBtn == mpActiveAuditionBtn)
	{
		StopAllAudition();
		return;
	}

	StopAllAudition();
	if(asSoundName.empty() || mpEditor == NULL || mpEditor->GetEngine() == NULL) return;
	cSound* pSnd = mpEditor->GetEngine()->GetSound();
	cResources* pRes = mpEditor->GetEngine()->GetResources();
	if(pSnd == NULL || pRes == NULL) return;

	if(mbHasFC && cPlatform::FolderExists(mBoundProject.msRootDir))
		pRes->AddResourceDir(mBoundProject.msRootDir, true);

	tWString sGameDirW = cString::AddSlashAtEndW(cString::ReplaceCharToW(mpEditor->GetWorkingDir(), _W("\\"), _W("/")));
	tString sNormName = cString::ReplaceCharTo(asSoundName, "\\", "/");
	if(sNormName.find('/') != tString::npos)
	{
		tWString sSubDir = cString::GetFilePathW(sGameDirW + cString::To16Char(sNormName));
		if(cPlatform::FolderExists(sSubDir))
			pRes->AddResourceDir(sSubDir, false);
	}

	if(abForceMusic && pSnd->GetMusicHandler())
	{
		if(pSnd->GetMusicHandler()->Play(sNormName, mfAuditionVolume, 0.20f, false, false))
		{
			mpActiveAuditionBtn = apBtn;
			mbAuditionIsMusic = true;
			mbAuditionPaused = false;
			if(mpOwner) mpOwner->NotifyExternalStatus(_W("Playing music: ") + cString::To16Char(sNormName), false, true);
		}
		else if(mpOwner)
			mpOwner->NotifyExternalStatus(_W("Could not locate music '") + cString::To16Char(sNormName) + _W("'"), true, false);
		SyncAuditionButtonsUI();
		return;
	}

	cSoundHandler* pSH = pSnd->GetSoundHandler();
	tString sExt = cString::ToLowerCase(cString::GetFileExt(sNormName));
	cSoundEntry* pEntry = NULL;
	if(sExt == "snt" || sExt.empty())
	{
		tString sSnt = sExt.empty() ? (sNormName + ".snt") : sNormName;
		cSoundEntityData* pData = pRes->GetSoundEntityManager()->CreateSoundEntity(sSnt);
		if(pData)
		{
			tString sMain = pData->GetRandomSoundName(eSoundEntityType_Main, false);
			if(!sMain.empty())
			{
				// Prefer a sibling audio file in the same directory as the .snt (crucial for sounds/ptest/player/ overrides!)
				tString sPlayFile = sMain;
				if(sMain.find('/') == tString::npos && sMain.find('\\') == tString::npos)
				{
					tWString sSntDirW = cString::AddSlashAtEndW(cString::ReplaceCharToW(cString::GetFilePathW(pData->GetFullPath()), _W("\\"), _W("/")));
					tString sRelPrefix = cString::GetFilePath(sSnt);
					if(!sRelPrefix.empty() && sRelPrefix[sRelPrefix.size() - 1] != '/') sRelPrefix += "/";
					tWString sMainW = cString::To16Char(sMain);
					if(!sRelPrefix.empty() && (cPlatform::FileExists(sSntDirW + sMainW) ||
											   cPlatform::FileExists(sSntDirW + sMainW + _W(".ogg")) ||
											   cPlatform::FileExists(sSntDirW + sMainW + _W(".wav"))))
					{
						sPlayFile = sRelPrefix + sMain;
					}
				}
				pEntry = pSH->PlayGuiStream(sPlayFile, false, mfAuditionVolume);
				if(pEntry == NULL) pEntry = pSH->PlayGui(sPlayFile, false, mfAuditionVolume);
			}
			pRes->GetSoundEntityManager()->Destroy(pData);
		}
		if(pEntry == NULL)
		{
			pEntry = pSH->PlayGuiStream(sNormName, false, mfAuditionVolume);
			if(pEntry == NULL) pEntry = pSH->PlayGui(sNormName, false, mfAuditionVolume);
		}
	}
	else
	{
		pEntry = pSH->PlayGuiStream(sNormName, false, mfAuditionVolume);
		if(pEntry == NULL) pEntry = pSH->PlayGui(sNormName, false, mfAuditionVolume);
	}

	if(pEntry)
	{
		mpActiveAuditionBtn = apBtn;
		mbAuditionIsMusic = false;
		mpAuditionEntry = pEntry;
		mlAuditionEntryId = pEntry->GetId();
		if(mpOwner) mpOwner->NotifyExternalStatus(_W("Playing audio preview: ") + cString::To16Char(asSoundName), false, true);
	}
	else if(mpOwner)
	{
		mpOwner->NotifyExternalStatus(_W("Could not locate audio file '") + cString::To16Char(asSoundName) + _W("' in game or FC paths"), true, false);
	}
	SyncAuditionButtonsUI();
}

void cProjectFullConversionPanel::OpenFilePickerForTextBox(cWidgetTextBox* apTarget, const tWString& asSubDir,
														   const tWString& asCatName, const tWString& asFilterList,
														   bool abStoreRelativeToGame)
{
	if(apTarget == NULL || mpSet == NULL) return;
	mvPickerFiles.clear();
	mpPickerTargetBox = apTarget;
	mbPickerStoreRelToGame = abStoreRelativeToGame;

	tWString sStart = mbHasFC ? (cString::AddSlashAtEndW(mBoundProject.msRootDir) + asSubDir) : _W("");
	if(sStart.empty() || !cPlatform::FolderExists(sStart))
		sStart = cString::AddSlashAtEndW(mpEditor->GetWorkingDir()) + asSubDir;
	if(!cPlatform::FolderExists(sStart))
		sStart = cString::AddSlashAtEndW(mpEditor->GetWorkingDir());

	cGuiPopUpFilePicker* pPicker = mpSet->CreatePopUpLoadFilePicker(mvPickerFiles, false, sStart, false, this, kGuiCallback(FilePicker_Callback));
	if(pPicker)
	{
		pPicker->AddCategory(asCatName, asFilterList);
		pPicker->AddCategory(_W("All Files"), _W("*.*"));
	}
}

//--------------------------------------------------------------------
// Callbacks
//--------------------------------------------------------------------

bool cProjectFullConversionPanel::BtnSaveFC_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	SaveAllConfigs();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, BtnSaveFC_Pressed);

bool cProjectFullConversionPanel::BtnReloadFC_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	ReloadConfigsFromDisk();
	if(mpOwner) mpOwner->NotifyExternalStatus(_W("Reloaded Full Conversion configs from disk"), false, false);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, BtnReloadFC_Pressed);

bool cProjectFullConversionPanel::BtnGenLaunchers_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(!mbHasFC) return true;
	SaveAllConfigs();
	if(GenerateLaunchersForFC(mpEditor->GetWorkingDir(), mBoundProject))
	{
		if(mpOwner)
			mpOwner->NotifyExternalStatus(_W("Generated Launch_") + mBoundProject.msFolderName + _W(".bat & launch_") + mBoundProject.msFolderName + _W(".sh in game folder!"), false, true);
	}
	else if(mpOwner)
	{
		mpOwner->NotifyExternalStatus(_W("Failed to write launcher scripts (check game folder permissions)"), true, false);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, BtnGenLaunchers_Pressed);

bool cProjectFullConversionPanel::BtnPlayFullMenu_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(!mbHasFC || mpOwner == NULL) return true;
	SaveAllConfigs();
	mpOwner->LaunchActiveFullConversion(false);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, BtnPlayFullMenu_Pressed);

bool cProjectFullConversionPanel::BtnPlayFcDev_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(!mbHasFC || mpOwner == NULL) return true;
	SaveAllConfigs();
	mpOwner->LaunchActiveFullConversion(true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, BtnPlayFcDev_Pressed);

bool cProjectFullConversionPanel::BtnUpgradeStory_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpOwner) mpOwner->UpgradeSelectedStoryToFullConversion();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, BtnUpgradeStory_Pressed);

bool cProjectFullConversionPanel::BtnCreateNewFC_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpOwner) mpOwner->OpenNewProjectDialog(true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, BtnCreateNewFC_Pressed);

bool cProjectFullConversionPanel::NavBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget)
	{
		int lSec = apWidget->GetUserValue();
		if(lSec >= 0 && lSec < eFcSec_Count)
			SelectSection((eFcSection)lSec);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, NavBtn_Pressed);

bool cProjectFullConversionPanel::BtnAddResDir_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpTxtNewResDir == NULL || mpLstResDirs == NULL) return true;
	tString sPath = cString::To8Char(mpTxtNewResDir->GetText());
	if(sPath.empty()) return true;
	if(sPath[0] != '/') sPath = "/" + sPath;

	for(size_t i = 0; i < mvResourcePaths.size(); ++i)
		if(mvResourcePaths[i] == sPath) return true;

	mvResourcePaths.insert(mvResourcePaths.begin(), sPath);
	mpLstResDirs->ClearItems();
	for(size_t i = 0; i < mvResourcePaths.size(); ++i)
		mpLstResDirs->AddItem(cString::To16Char(mvResourcePaths[i]));
	MarkDirty(true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, BtnAddResDir_Pressed);

bool cProjectFullConversionPanel::BtnRemResDir_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpLstResDirs == NULL) return true;
	int lSel = mpLstResDirs->GetSelectedItem();
	if(lSel < 0 || lSel >= (int)mvResourcePaths.size()) return true;
	mvResourcePaths.erase(mvResourcePaths.begin() + lSel);
	mpLstResDirs->ClearItems();
	for(size_t i = 0; i < mvResourcePaths.size(); ++i)
		mpLstResDirs->AddItem(cString::To16Char(mvResourcePaths[i]));
	MarkDirty(true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, BtnRemResDir_Pressed);

bool cProjectFullConversionPanel::BtnSyncResDirs_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(!mbHasFC || mpLstResDirs == NULL) return true;
	tString sFc = "/" + cString::To8Char(mBoundProject.msFolderName);
	static const char* kSubs[] = { "", "/maps", "/entities", "/static_objects", "/textures", "/sounds", "/music", "/particles", "/graphics", "/fonts", "/gui" };
	std::vector<tString> vNew;
	for(size_t i = 0; i < sizeof(kSubs) / sizeof(kSubs[0]); ++i)
		vNew.push_back(sFc + kSubs[i]);
	for(size_t i = 0; i < mvResourcePaths.size(); ++i)
	{
		if(std::find(vNew.begin(), vNew.end(), mvResourcePaths[i]) == vNew.end())
			vNew.push_back(mvResourcePaths[i]);
	}
	mvResourcePaths = vNew;
	mpLstResDirs->ClearItems();
	for(size_t i = 0; i < mvResourcePaths.size(); ++i)
		mpLstResDirs->AddItem(cString::To16Char(mvResourcePaths[i]));
	MarkDirty(true);
	if(mpOwner) mpOwner->NotifyExternalStatus(_W("Synced FC asset folders to top of resources.cfg (click Save FC Configs to apply)"), false, true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, BtnSyncResDirs_Pressed);

bool cProjectFullConversionPanel::BtnOpenFcLang_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(!mbHasFC || mpEditor->GetToolhubHost() == NULL) return true;
	tWString sLang = cString::AddSlashAtEndW(mBoundProject.msLangDir) + _W("english.lang");
	if(cPlatform::FileExists(sLang))
		mpEditor->GetToolhubHost()->OpenFileInToolhub(sLang);
	else if(mpOwner)
		mpOwner->NotifyExternalStatus(_W("Could not find ") + sLang, true, false);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, BtnOpenFcLang_Pressed);

bool cProjectFullConversionPanel::BtnOpenFcBaseLang_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(!mbHasFC || mpEditor->GetToolhubHost() == NULL) return true;
	tWString sBase = cString::AddSlashAtEndW(mBoundProject.msRootDir) + _W("config/base_english.lang");
	if(cPlatform::FileExists(sBase))
		mpEditor->GetToolhubHost()->OpenFileInToolhub(sBase);
	else if(mpOwner)
		mpOwner->NotifyExternalStatus(_W("Could not find config/base_english.lang in this FC"), true, false);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, BtnOpenFcBaseLang_Pressed);

bool cProjectFullConversionPanel::BtnPickLanternCol_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpSet == NULL) return true;
	cVector2f vSc = mpSet->GetVirtualSize();
	mpSet->CreatePopUpColorPicker(&mLanternColor, cVector3f(cMath::Max(40.0f, vSc.x * 0.5f - 180.0f), 140.0f, 60.0f),
								  this, kGuiCallback(LanternCol_Picked));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, BtnPickLanternCol_Pressed);

bool cProjectFullConversionPanel::LanternCol_Picked(iWidget* apWidget, const cGuiMessageData& aData)
{
	mbSyncing = true;
	if(mpTxtLanternR) mpTxtLanternR->SetText(FormatFloatW(mLanternColor.r, 2));
	if(mpTxtLanternG) mpTxtLanternG->SetText(FormatFloatW(mLanternColor.g, 2));
	if(mpTxtLanternB) mpTxtLanternB->SetText(FormatFloatW(mLanternColor.b, 2));
	mbSyncing = false;
	UpdateLanternColorPreview();
	MarkDirty(true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, LanternCol_Picked);

bool cProjectFullConversionPanel::LanternPreset_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == NULL) return true;
	int idx = apWidget->GetUserValue();
	mbSyncing = true;
	if(idx == 0) // Classic Amnesia Oil
	{
		mLanternColor = cColor(0.88f, 0.72f, 0.48f, 0.70f);
		mpTxtLanternRadius->SetText(_W("11.00"));
		mpTxtLanternOilSpeed->SetText(_W("0.200"));
		mpTxtLanternFadeOil->SetText(_W("15.0"));
		mpChkLanternShadows->SetChecked(false, false);
	}
	else if(idx == 1) // Modern Flashlight (Bright & Infinite)
	{
		mLanternColor = cColor(0.95f, 0.98f, 1.00f, 0.85f);
		mpTxtLanternRadius->SetText(_W("18.00"));
		mpTxtLanternOilSpeed->SetText(_W("0.000"));
		mpTxtLanternFadeOil->SetText(_W("5.0"));
		mpChkLanternShadows->SetChecked(false, false);
	}
	else if(idx == 2) // Warm Candle Glow
	{
		mLanternColor = cColor(1.00f, 0.62f, 0.24f, 0.65f);
		mpTxtLanternRadius->SetText(_W("7.50"));
		mpTxtLanternOilSpeed->SetText(_W("0.120"));
		mpTxtLanternFadeOil->SetText(_W("20.0"));
		mpChkLanternShadows->SetChecked(false, false);
	}
	else if(idx == 3) // Blood Moon Horror
	{
		mLanternColor = cColor(0.96f, 0.22f, 0.18f, 0.72f);
		mpTxtLanternRadius->SetText(_W("9.50"));
		mpTxtLanternOilSpeed->SetText(_W("0.250"));
		mpTxtLanternFadeOil->SetText(_W("18.0"));
		mpChkLanternShadows->SetChecked(false, false);
	}
	mpTxtLanternR->SetText(FormatFloatW(mLanternColor.r, 2));
	mpTxtLanternG->SetText(FormatFloatW(mLanternColor.g, 2));
	mpTxtLanternB->SetText(FormatFloatW(mLanternColor.b, 2));
	mbSyncing = false;
	UpdateLanternColorPreview();
	MarkDirty(true);
	if(mpOwner) mpOwner->NotifyExternalStatus(_W("Applied Lantern preset (click Save FC Configs to write game.cfg)"), false, true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, LanternPreset_Pressed);

bool cProjectFullConversionPanel::PlayerPreset_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == NULL) return true;
	int idx = apWidget->GetUserValue();
	mbSyncing = true;

	auto SetSoundKey = [&](const char* asKey, const wchar_t* asVal)
	{
		for(size_t i = 0; i < mvSoundRows.size(); ++i)
			if(mvSoundRows[i].msKey == asKey && mvSoundRows[i].mpTxt)
				mvSoundRows[i].mpTxt->SetText(asVal);
	};

	if(idx == 0) // Daniel (TDD)
	{
		mpTxtPlFov->SetText(_W("70.0")); mpTxtPlSizeX->SetText(_W("0.80")); mpTxtPlSizeY->SetText(_W("1.70")); mpTxtPlSizeZ->SetText(_W("0.80"));
		mpTxtPlCrouchY->SetText(_W("1.10")); mpTxtPlCamAddY->SetText(_W("-0.05")); mpTxtPlMass->SetText(_W("70.0")); mpTxtPlGravityY->SetText(_W("-20.0"));
		mpTxtPlFwdSpeed->SetText(_W("2.50")); mpTxtPlBackSpeed->SetText(_W("2.00")); mpTxtPlSideSpeed->SetText(_W("2.25"));
		mpTxtPlRunMul->SetText(_W("1.70")); mpTxtPlCrouchMul->SetText(_W("0.65")); mpTxtPlJumpForce->SetText(_W("280.0")); mpTxtPlMaxStep->SetText(_W("0.35"));
		mpTxtPlSanityRegain->SetText(_W("0.50")); mpTxtPlSanityFxStart->SetText(_W("65.0")); mpTxtPlSanityLow->SetText(_W("25.0")); mpTxtPlNearEnemyDrain->SetText(_W("2.00"));
		mLanternColor = cColor(0.88f, 0.72f, 0.48f, 0.70f);
		mpTxtLanternRadius->SetText(_W("11.00")); mpTxtLanternOilSpeed->SetText(_W("0.200")); mpTxtLanternFadeOil->SetText(_W("15.0"));
		SetSoundKey("JumpSound", _W("player_jump")); SetSoundKey("CrouchSound", _W("player_crouch")); SetSoundKey("StandSound", _W("player_stand"));
		SetSoundKey("FallDamageSound_Min", _W("player_falldamage_min")); SetSoundKey("FallDamageSound_Med", _W("player_falldamage_med")); SetSoundKey("FallDamageSound_Max", _W("player_falldamage_max"));
		SetSoundKey("Death_StartSound", _W("player_bodyfall.snt")); SetSoundKey("Death_AwakenSound", _W("react_breath.snt"));
		SetSoundKey("InsanityCollapse_StartSound", _W("player_bodyfall.snt")); SetSoundKey("InsanityCollapse_AwakenSound", _W("react_breath.snt"));
		if(mpTxtDarkLoopSnd) mpTxtDarkLoopSnd->SetText(_W("player_darkness.snt"));
	}
	else if(idx == 1) // Justine (reads real config/ptest_game.cfg & sounds/ptest/player/!)
	{
		tWString sGameDir = mpEditor ? cString::AddSlashAtEndW(cString::ReplaceCharToW(mpEditor->GetWorkingDir(), _W("\\"), _W("/"))) : _W("");

		// 1. Load authentic Justine movement / body / sanity / lantern / sound settings from config/ptest_game.cfg
		tWString sPtestCfg = sGameDir + _W("config/ptest_game.cfg");
		if(!cPlatform::FileExists(sPtestCfg))
			sPtestCfg = sGameDir + _W("ptest/config/game.cfg");
		TiXmlDocument ptestDoc;
		bool bHasPtestCfg = (!sGameDir.empty() && cPlatform::FileExists(sPtestCfg) &&
							 ptestDoc.LoadFile(cString::To8Char(sPtestCfg).c_str()));

		float fFov    = bHasPtestCfg ? ReadXmlFloat(ptestDoc, "Player_General", "FOV", 70.0f) : 70.0f;
		cVector3f vSz = bHasPtestCfg ? ReadXmlVec3(ptestDoc, "Player_Body", "Size", cVector3f(0.75f, 1.65f, 0.75f)) : cVector3f(0.75f, 1.65f, 0.75f);
		cVector3f vCr = bHasPtestCfg ? ReadXmlVec3(ptestDoc, "Player_Body", "CrouchSize", cVector3f(0.75f, 1.05f, 0.75f)) : cVector3f(0.75f, 1.05f, 0.75f);
		cVector3f vCa = bHasPtestCfg ? ReadXmlVec3(ptestDoc, "Player_Body", "CameraPosAdd", cVector3f(0.0f, -0.06f, 0.0f)) : cVector3f(0.0f, -0.06f, 0.0f);
		float fMass   = bHasPtestCfg ? ReadXmlFloat(ptestDoc, "Player_Body", "Mass", 62.0f) : 62.0f;
		cVector3f vGr = bHasPtestCfg ? ReadXmlVec3(ptestDoc, "Player_Body", "GravityForce", cVector3f(0.0f, -20.0f, 0.0f)) : cVector3f(0.0f, -20.0f, 0.0f);
		float fStep   = bHasPtestCfg ? ReadXmlFloat(ptestDoc, "Player_Body", "MaxStepSize", 0.35f) : 0.35f;

		float fFwd    = bHasPtestCfg ? ReadXmlFloat(ptestDoc, "Player_Movement_Normal", "MaxForwardSpeed", 2.65f) : 2.65f;
		float fBack   = bHasPtestCfg ? ReadXmlFloat(ptestDoc, "Player_Movement_Normal", "MaxBackwardSpeed", 2.10f) : 2.10f;
		float fSide   = bHasPtestCfg ? ReadXmlFloat(ptestDoc, "Player_Movement_Normal", "MaxSidwaySpeed", 2.35f) : 2.35f;
		float fRun    = bHasPtestCfg ? ReadXmlFloat(ptestDoc, "Player_Movement_Normal", "RunForwardMul", 1.75f) : 1.75f;
		float fCrc    = bHasPtestCfg ? ReadXmlFloat(ptestDoc, "Player_Movement_Normal", "CrouchForwardMul", 0.68f) : 0.68f;
		float fJmp    = bHasPtestCfg ? ReadXmlFloat(ptestDoc, "Player_Movement_Normal", "JumpStartForce", 285.0f) : 285.0f;

		float fSanReg = bHasPtestCfg ? ReadXmlFloat(ptestDoc, "Player_Sanity", "SanityRegainSpeed", 0.45f) : 0.45f;
		float fSanFx  = bHasPtestCfg ? ReadXmlFloat(ptestDoc, "Player_Sanity", "SanityEffectsStart", 65.0f) : 65.0f;
		float fSanLow = bHasPtestCfg ? ReadXmlFloat(ptestDoc, "Player_Sanity", "SanityLowLimit", 25.0f) : 25.0f;
		float fSanEnm = bHasPtestCfg ? ReadXmlFloat(ptestDoc, "Player_Sanity", "NearEnemyDecrease", 2.20f) : 2.20f;

		mLanternColor = bHasPtestCfg ? ReadXmlColor(ptestDoc, "Player_Lantern", "Color", cColor(0.90f, 0.74f, 0.50f, 0.70f)) : cColor(0.90f, 0.74f, 0.50f, 0.70f);
		float fLanRad = bHasPtestCfg ? ReadXmlFloat(ptestDoc, "Player_Lantern", "Radius", 11.0f) : 11.0f;
		float fLanOil = bHasPtestCfg ? ReadXmlFloat(ptestDoc, "Player_Lantern", "LowerOilSpeed", 0.20f) : 0.20f;
		float fLanFad = bHasPtestCfg ? ReadXmlFloat(ptestDoc, "Player_Lantern", "FadeLightOilAmount", 15.0f) : 15.0f;

		mpTxtPlFov->SetText(FormatFloatW(fFov, 1));
		mpTxtPlSizeX->SetText(FormatFloatW(vSz.x, 2)); mpTxtPlSizeY->SetText(FormatFloatW(vSz.y, 2)); mpTxtPlSizeZ->SetText(FormatFloatW(vSz.z, 2));
		mpTxtPlCrouchY->SetText(FormatFloatW(vCr.y, 2)); mpTxtPlCamAddY->SetText(FormatFloatW(vCa.y, 2));
		mpTxtPlMass->SetText(FormatFloatW(fMass, 1)); mpTxtPlGravityY->SetText(FormatFloatW(vGr.y, 1)); mpTxtPlMaxStep->SetText(FormatFloatW(fStep, 2));
		mpTxtPlFwdSpeed->SetText(FormatFloatW(fFwd, 2)); mpTxtPlBackSpeed->SetText(FormatFloatW(fBack, 2)); mpTxtPlSideSpeed->SetText(FormatFloatW(fSide, 2));
		mpTxtPlRunMul->SetText(FormatFloatW(fRun, 2)); mpTxtPlCrouchMul->SetText(FormatFloatW(fCrc, 2)); mpTxtPlJumpForce->SetText(FormatFloatW(fJmp, 1));
		mpTxtPlSanityRegain->SetText(FormatFloatW(fSanReg, 2)); mpTxtPlSanityFxStart->SetText(FormatFloatW(fSanFx, 1));
		mpTxtPlSanityLow->SetText(FormatFloatW(fSanLow, 1)); mpTxtPlNearEnemyDrain->SetText(FormatFloatW(fSanEnm, 2));
		mpTxtLanternRadius->SetText(FormatFloatW(fLanRad, 2)); mpTxtLanternOilSpeed->SetText(FormatFloatW(fLanOil, 3)); mpTxtLanternFadeOil->SetText(FormatFloatW(fLanFad, 1));

		// 2. Scan real Justine sounds in sounds/ptest/player/ (and sounds/ptest/react/ / sounds/ptest/)
		struct sPtestSnd { tString msRelPath; tString msLowerName; bool mbIsSnt; };
		std::vector<sPtestSnd> vPtestSounds;

		auto ScanPtestSubdir = [&](const tString& asRelDir)
		{
			if(sGameDir.empty()) return;
			tWString sAbsDir = sGameDir + cString::To16Char(asRelDir);
			if(!cPlatform::FolderExists(sAbsDir)) return;
			if(mpEditor && mpEditor->GetEngine() && mpEditor->GetEngine()->GetResources())
				mpEditor->GetEngine()->GetResources()->AddResourceDir(sAbsDir, true);

			auto IsValidSntFile = [&](const tWString& asSntAbsPath) -> bool
			{
				TiXmlDocument sntDoc;
				if(!sntDoc.LoadFile(cString::To8Char(asSntAbsPath).c_str()))
					return false;
				TiXmlElement* pRoot = sntDoc.FirstChildElement("SOUNDENTITY");
				TiXmlElement* pSounds = pRoot ? pRoot->FirstChildElement("SOUNDS") : sntDoc.FirstChildElement("SOUNDS");
				TiXmlElement* pMain = pSounds ? pSounds->FirstChildElement("Main") : NULL;
				if(pMain == NULL) return false;

				cFileSearcher* pFS = (mpEditor && mpEditor->GetEngine() && mpEditor->GetEngine()->GetResources())
					? mpEditor->GetEngine()->GetResources()->GetFileSearcher() : NULL;

				for(TiXmlElement* pS = pMain->FirstChildElement("Sound"); pS; pS = pS->NextSiblingElement("Sound"))
				{
					const char* szFile = pS->Attribute("File");
					if(szFile == NULL || szFile[0] == '\0') continue;
					tString sRef = cString::ReplaceCharTo(tString(szFile), "\\", "/");
					tWString sRefW = cString::To16Char(sRef);
					if(cPlatform::FileExists(sAbsDir + sRefW) ||
					   cPlatform::FileExists(sAbsDir + sRefW + _W(".ogg")) ||
					   cPlatform::FileExists(sAbsDir + sRefW + _W(".wav")))
						return true;
					if(pFS)
					{
						if(!pFS->GetFilePath(sRef).empty() ||
						   !pFS->GetFilePath(sRef + ".ogg").empty() ||
						   !pFS->GetFilePath(sRef + ".wav").empty())
							return true;
					}
				}
				return false;
			};

			tWStringList lstSnt, lstOgg;
			cPlatform::FindFilesInDir(lstSnt, sAbsDir, _W("*.snt"), false);
			cPlatform::FindFilesInDir(lstOgg, sAbsDir, _W("*.ogg"), false);
			for(tWStringListIt it = lstSnt.begin(); it != lstSnt.end(); ++it)
			{
				// Skip orphaned/broken .snt files whose .ogg audio doesn't exist (e.g. player_female_breath.snt)
				if(!IsValidSntFile(sAbsDir + *it))
					continue;
				tString sF = cString::To8Char(*it);
				sPtestSnd e; e.msRelPath = asRelDir + sF; e.msLowerName = cString::ToLowerCase(sF); e.mbIsSnt = true;
				vPtestSounds.push_back(e);
			}
			for(tWStringListIt it = lstOgg.begin(); it != lstOgg.end(); ++it)
			{
				tString sF = cString::To8Char(*it);
				sPtestSnd e; e.msRelPath = asRelDir + sF; e.msLowerName = cString::ToLowerCase(sF); e.mbIsSnt = false;
				vPtestSounds.push_back(e);
			}
		};

		ScanPtestSubdir("sounds/ptest/player/");
		ScanPtestSubdir("sounds/ptest/react/");
		ScanPtestSubdir("sounds/ptest/");

		auto FindBestPtestSound = [&](const tString& asPreferredStem, const char* apKw1, const char* apKw2 = NULL, bool abSntOnly = true) -> tString
		{
			tString sPrefLow = cString::ToLowerCase(cString::SetFileExt(cString::GetFileName(asPreferredStem), ""));
			int lMaxPass = abSntOnly ? 1 : 2;
			// Pass 1: exact stem match (.snt only when abSntOnly=true so HPL2 CreateSoundEntity never plays silent .ogg!)
			if(!sPrefLow.empty())
			{
				for(int pass = 0; pass < lMaxPass; ++pass)
				{
					bool bWantSnt = (pass == 0);
					for(size_t i = 0; i < vPtestSounds.size(); ++i)
					{
						if(vPtestSounds[i].mbIsSnt != bWantSnt) continue;
						tString sStem = cString::SetFileExt(vPtestSounds[i].msLowerName, "");
						if(sStem == sPrefLow || sStem.find(sPrefLow) != tString::npos)
							return vPtestSounds[i].msRelPath;
					}
				}
			}
			// Pass 2: keyword match inside sounds/ptest/player/
			for(int pass = 0; pass < lMaxPass; ++pass)
			{
				bool bWantSnt = (pass == 0);
				for(size_t i = 0; i < vPtestSounds.size(); ++i)
				{
					if(vPtestSounds[i].mbIsSnt != bWantSnt) continue;
					if(apKw1 && apKw1[0] && vPtestSounds[i].msLowerName.find(apKw1) != tString::npos)
						return vPtestSounds[i].msRelPath;
					if(apKw2 && apKw2[0] && vPtestSounds[i].msLowerName.find(apKw2) != tString::npos)
						return vPtestSounds[i].msRelPath;
				}
			}
			return "";
		};

		int lMappedPtest = 0;
		auto ApplyJustineSound = [&](const char* asSec, const char* asKey, const char* asFallback, const char* apKw1, const char* apKw2 = NULL)
		{
			tString sCfgVal = bHasPtestCfg ? ReadXmlAttr(ptestDoc, asSec, asKey, asFallback) : tString(asFallback);
			tString sFound = FindBestPtestSound(sCfgVal, apKw1, apKw2);
			if(!sFound.empty())
			{
				SetSoundKey(asKey, cString::To16Char(sFound).c_str());
				++lMappedPtest;
			}
			else if(!sCfgVal.empty())
			{
				SetSoundKey(asKey, cString::To16Char(sCfgVal).c_str());
			}
		};

		ApplyJustineSound("Player_Movement_Normal", "JumpSound",                     "player_jump",           "jump");
		ApplyJustineSound("Player_Movement_Normal", "CrouchSound",                   "player_crouch",         "crouch");
		ApplyJustineSound("Player_Movement_Normal", "StandSound",                    "player_stand",          "stand");
		ApplyJustineSound("Player_General",         "FallDamageSound_Min",           "player_falldamage_min", "falldamage_min");
		ApplyJustineSound("Player_General",         "FallDamageSound_Med",           "player_falldamage_med", "falldamage_med");
		ApplyJustineSound("Player_General",         "FallDamageSound_Max",           "player_falldamage_max", "falldamage_max");
		ApplyJustineSound("Player_General",         "Death_StartSound",              "player_bodyfall.snt",   "bodyfall", "death");
		ApplyJustineSound("Player_General",         "Death_AwakenSound",             "react_pant.snt",        "pant", "breath");
		ApplyJustineSound("Player_General",         "InsanityCollapse_StartSound",   "player_bodyfall.snt",   "bodyfall");
		ApplyJustineSound("Player_General",         "InsanityCollapse_AwakenSound",  "react_sigh.snt",        "sigh", "breath");
		if(bHasPtestCfg)
		{
			tString sTerr = ReadXmlAttr(ptestDoc, "Player_General", "TerrorSound", "");
			if(!sTerr.empty()) SetSoundKey("TerrorSound", cString::To16Char(sTerr).c_str());
			tString sSanG = ReadXmlAttr(ptestDoc, "Player_General", "SanityGain_Sound", "");
			if(!sSanG.empty()) SetSoundKey("SanityGain_Sound", cString::To16Char(sSanG).c_str());
			tString sDarkL = ReadXmlAttr(ptestDoc, "Player_Darkness", "LoopSoundFile", "");
			tString sFoundDark = FindBestPtestSound(sDarkL, "darkness");
			if(!sFoundDark.empty() && mpTxtDarkLoopSnd) { mpTxtDarkLoopSnd->SetText(cString::To16Char(sFoundDark)); ++lMappedPtest; }
			else if(!sDarkL.empty() && mpTxtDarkLoopSnd) mpTxtDarkLoopSnd->SetText(cString::To16Char(sDarkL));
		}
		else
		{
			tString sFoundDark = FindBestPtestSound("player_darkness", "darkness");
			if(!sFoundDark.empty() && mpTxtDarkLoopSnd) { mpTxtDarkLoopSnd->SetText(cString::To16Char(sFoundDark)); ++lMappedPtest; }
		}

		mpTxtLanternR->SetText(FormatFloatW(mLanternColor.r, 2));
		mpTxtLanternG->SetText(FormatFloatW(mLanternColor.g, 2));
		mpTxtLanternB->SetText(FormatFloatW(mLanternColor.b, 2));
		mbSyncing = false;
		UpdateLanternColorPreview();
		MarkDirty(true);
		if(mpOwner)
		{
			tWString sMsg = _W("Applied Justine preset");
			if(lMappedPtest > 0)
				sMsg += _W(" with ") + cString::ToStringW(lMappedPtest) + _W(" authentic sounds from sounds/ptest/player/!");
			else
				sMsg += _W(" (no files found in sounds/ptest/player/ - using ptest_game.cfg defaults)");
			mpOwner->NotifyExternalStatus(sMsg, false, true);
		}
		return true;
	}
	else if(idx == 2) // Oswald Mandus (AMFP)
	{
		// Pull real AMFP game.cfg values if mounted, with authentic Mandus defaults!
		tWString sAmfpCfg = cString::AddSlashAtEndW(cEditorAssetPacks::Get().GetAmfpDir()) + _W("config/game.cfg");
		TiXmlDocument amfpDoc;
		bool bHasAmfpCfg = cPlatform::FileExists(sAmfpCfg) && amfpDoc.LoadFile(cString::To8Char(sAmfpCfg).c_str());

		float fFov  = bHasAmfpCfg ? ReadXmlFloat(amfpDoc, "Player_General", "FOV", 70.0f) : 70.0f;
		float fFwd  = bHasAmfpCfg ? ReadXmlFloat(amfpDoc, "Player_Movement_Normal", "MaxForwardSpeed", 2.40f) : 2.40f;
		float fBack = bHasAmfpCfg ? ReadXmlFloat(amfpDoc, "Player_Movement_Normal", "MaxBackwardSpeed", 1.90f) : 1.90f;
		float fSide = bHasAmfpCfg ? ReadXmlFloat(amfpDoc, "Player_Movement_Normal", "MaxSidwaySpeed", 2.10f) : 2.10f;
		float fRun  = bHasAmfpCfg ? ReadXmlFloat(amfpDoc, "Player_Movement_Normal", "RunForwardMul", 1.65f) : 1.65f;
		float fCrc  = bHasAmfpCfg ? ReadXmlFloat(amfpDoc, "Player_Movement_Normal", "CrouchForwardMul", 0.62f) : 0.62f;
		float fJmp  = bHasAmfpCfg ? ReadXmlFloat(amfpDoc, "Player_Movement_Normal", "JumpStartForce", 270.0f) : 270.0f;
		float fMass = bHasAmfpCfg ? ReadXmlFloat(amfpDoc, "Player_Body", "Mass", 78.0f) : 78.0f;
		cVector3f vSz = bHasAmfpCfg ? ReadXmlVec3(amfpDoc, "Player_Body", "Size", cVector3f(0.8f, 1.75f, 0.8f)) : cVector3f(0.8f, 1.75f, 0.8f);
		cColor lanCol = bHasAmfpCfg ? ReadXmlColor(amfpDoc, "Player_Lantern", "Color", cColor(0.92f, 0.86f, 0.72f, 0.75f)) : cColor(0.92f, 0.86f, 0.72f, 0.75f);
		float fLanRad = bHasAmfpCfg ? ReadXmlFloat(amfpDoc, "Player_Lantern", "Radius", 12.5f) : 12.5f;

		mpTxtPlFov->SetText(FormatFloatW(fFov, 1));
		mpTxtPlSizeX->SetText(FormatFloatW(vSz.x, 2)); mpTxtPlSizeY->SetText(FormatFloatW(vSz.y, 2)); mpTxtPlSizeZ->SetText(FormatFloatW(vSz.z, 2));
		mpTxtPlCrouchY->SetText(_W("1.15")); mpTxtPlCamAddY->SetText(_W("-0.04"));
		mpTxtPlMass->SetText(FormatFloatW(fMass, 1)); mpTxtPlGravityY->SetText(_W("-20.0"));
		mpTxtPlFwdSpeed->SetText(FormatFloatW(fFwd, 2)); mpTxtPlBackSpeed->SetText(FormatFloatW(fBack, 2)); mpTxtPlSideSpeed->SetText(FormatFloatW(fSide, 2));
		mpTxtPlRunMul->SetText(FormatFloatW(fRun, 2)); mpTxtPlCrouchMul->SetText(FormatFloatW(fCrc, 2)); mpTxtPlJumpForce->SetText(FormatFloatW(fJmp, 1));
		// AMFP electric lantern (infinite oil) & zero sanity drain
		mLanternColor = lanCol;
		mpTxtLanternRadius->SetText(FormatFloatW(fLanRad, 2));
		mpTxtLanternOilSpeed->SetText(_W("0.000"));
		mpTxtDarkSanityLoss->SetText(_W("0.00"));
		mpTxtPlNearEnemyDrain->SetText(_W("0.00"));
	}

	mpTxtLanternR->SetText(FormatFloatW(mLanternColor.r, 2));
	mpTxtLanternG->SetText(FormatFloatW(mLanternColor.g, 2));
	mpTxtLanternB->SetText(FormatFloatW(mLanternColor.b, 2));
	mbSyncing = false;
	UpdateLanternColorPreview();
	MarkDirty(true);

	static const wchar_t* kNames[3] = { L"Daniel (TDD)", L"Justine", L"Oswald Mandus (AMFP)" };
	if(mpOwner) mpOwner->NotifyExternalStatus(tWString(_W("Applied character preset: ")) + kNames[idx] + _W(" (Save FC Configs to write game.cfg)"), false, true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, PlayerPreset_Pressed);

bool cProjectFullConversionPanel::BtnSaveCustomPreset_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpTxtCustomPresetName == NULL) return true;
	tWString sName = mpTxtCustomPresetName->GetText();
	if(SaveCustomPlayerPreset(sName))
	{
		if(mpOwner) mpOwner->NotifyExternalStatus(_W("Saved custom player preset: ") + sName, false, true);
	}
	else if(mpOwner)
		mpOwner->NotifyExternalStatus(_W("Enter a valid preset name before saving"), true, false);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, BtnSaveCustomPreset_Pressed);

bool cProjectFullConversionPanel::BtnLoadCustomPreset_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpCmbCustomPresets == NULL) return true;
	int lSel = mpCmbCustomPresets->GetSelectedItem();
	if(lSel >= 0 && lSel < (int)mvCustomPresetNames.size())
	{
		if(LoadCustomPlayerPreset(mvCustomPresetNames[lSel]) && mpOwner)
			mpOwner->NotifyExternalStatus(_W("Loaded custom player preset: ") + mvCustomPresetNames[lSel], false, true);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, BtnLoadCustomPreset_Pressed);

bool cProjectFullConversionPanel::BtnDelCustomPreset_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpCmbCustomPresets == NULL) return true;
	int lSel = mpCmbCustomPresets->GetSelectedItem();
	if(lSel >= 0 && lSel < (int)mvCustomPresetNames.size())
	{
		tWString sPath = GetPlayerPresetsDir() + mvCustomPresetNames[lSel] + _W(".xml");
		cPlatform::RemoveFile(sPath);
		RefreshCustomPlayerPresetsList();
		if(mpOwner) mpOwner->NotifyExternalStatus(_W("Deleted custom player preset"), false, false);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, BtnDelCustomPreset_Pressed);

bool cProjectFullConversionPanel::BtnBrowseLanternEnt_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	mbPickerIsLanternEntity = true;
	OpenFilePickerForTextBox(mpTxtLanternEntity, _W("entities/item/"), _W("HPL2 Entities (*.ent)"), _W("*.ent"), true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, BtnBrowseLanternEnt_Pressed);

bool cProjectFullConversionPanel::BtnOpenLanternModel_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpEditor == NULL || mpEditor->GetToolhubHost() == NULL || mpTxtLanternEntity == NULL) return true;

	// Guard: warn if ANY model is currently open in the Model Editor tab!
	iEditorBase* pModEd = mpEditor->GetToolhubHost()->GetToolhubEditor(1); // eToolhubTab_Model
	if(pModEd != NULL)
	{
		bool bHasOpenModel = !pModEd->GetSaveFilename().empty() ||
							 pModEd->HasUnsavedChanges() ||
							 (pModEd->GetEditorWorld() && !pModEd->GetEditorWorld()->GetEntities().empty());
		if(bHasOpenModel)
		{
			mpEditor->ShowMessageBox(
				_W("Model Editor Has an Open Project"),
				_W("Please save your current project in the Model Editor before opening another model.\n\nSwitch to the Model Editor tab now?"),
				_W("Switch to Model Editor"), _W("Cancel"),
				this, kGuiCallback(ModelBusy_Callback));
			return true;
		}
	}

	tWString sEntFull = ResolveEntityOrIconPath(cString::To8Char(mpTxtLanternEntity->GetText()), _W("entities/item/"));
	if(!sEntFull.empty())
	{
		mpEditor->GetToolhubHost()->OpenFileInToolhub(sEntFull);
		if(mpOwner) mpOwner->NotifyExternalStatus(_W("Opened entity in Model Editor: ") + cString::GetFileNameW(sEntFull), false, true);
	}
	else if(mpOwner)
	{
		mpOwner->NotifyExternalStatus(_W("Could not locate entity file: ") + mpTxtLanternEntity->GetText(), true, false);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, BtnOpenLanternModel_Pressed);

bool cProjectFullConversionPanel::ModelBusy_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal == 0 && mpEditor && mpEditor->GetToolhubHost())
		mpEditor->GetToolhubHost()->SwitchToToolhubTab(1); // eToolhubTab_Model
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, ModelBusy_Callback);

bool cProjectFullConversionPanel::AudioVol_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing || apWidget == NULL) return true;
	cWidgetTextBox* pTB = static_cast<cWidgetTextBox*>(apWidget);
	SetAuditionVolumePct(pTB->GetNumericValue());
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, AudioVol_Changed);

bool cProjectFullConversionPanel::AudioPause_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(!mbAuditionIsMusic || mpEditor == NULL || mpEditor->GetEngine() == NULL || mpEditor->GetEngine()->GetSound() == NULL)
		return true;
	cMusicHandler* pMus = mpEditor->GetEngine()->GetSound()->GetMusicHandler();
	if(pMus)
	{
		if(mbAuditionPaused) { pMus->Resume(); mbAuditionPaused = false; }
		else                 { pMus->Pause();  mbAuditionPaused = true; }
	}
	SyncAuditionButtonsUI();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, AudioPause_Pressed);

bool cProjectFullConversionPanel::AudioStop_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	StopAllAudition();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, AudioStop_Pressed);

bool cProjectFullConversionPanel::SoundTest_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	std::map<iWidget*, cWidgetTextBox*>::iterator it = mmapTestBtnToBox.find(apWidget);
	if(it != mmapTestBtnToBox.end() && it->second)
	{
		bool bMusic = (apWidget == mpBtnTestMenuMusic);
		AuditionAudioForButton(apWidget, cString::To8Char(it->second->GetText()), bMusic);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, SoundTest_Pressed);

bool cProjectFullConversionPanel::SoundBrowse_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	std::map<iWidget*, cWidgetTextBox*>::iterator it = mmapBrowseSndBtnToBox.find(apWidget);
	if(it != mmapBrowseSndBtnToBox.end() && it->second)
		OpenFilePickerForTextBox(it->second, _W("sounds/"), _W("Sounds"), _W("*.snt;*.ogg;*.wav"), false);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, SoundBrowse_Pressed);

bool cProjectFullConversionPanel::AssetBrowse_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	std::map<iWidget*, std::pair<cWidgetTextBox*, int> >::iterator it = mmapAssetBrowseBtn.find(apWidget);
	if(it == mmapAssetBrowseBtn.end() || it->second.first == NULL) return true;
	int kind = it->second.second;
	if(kind == 0) OpenFilePickerForTextBox(it->second.first, _W("maps/"), _W("Maps"), _W("*.map"), false);
	else if(kind == 1) OpenFilePickerForTextBox(it->second.first, _W("music/"), _W("Music"), _W("*.ogg;*.wav"), false);
	else if(kind == 2) OpenFilePickerForTextBox(it->second.first, _W("graphics/"), _W("Images"), _W("*.tga;*.png;*.dds"), false);
	else OpenFilePickerForTextBox(it->second.first, _W("lights/"), _W("Gobo Textures"), _W("*.dds;*.tga;*.png"), false);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, AssetBrowse_Pressed);

bool cProjectFullConversionPanel::FilePicker_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal != 1 || mvPickerFiles.empty() || mpPickerTargetBox == NULL) { mbPickerIsLanternEntity = false; return true; }
	tWString sPicked = mvPickerFiles[0];
	tWString sName = mbPickerIsLanternEntity ? sPicked : cString::GetFileNameW(sPicked);
	if(mpEditor && mpEditor->GetEngine())
		mpEditor->GetEngine()->GetResources()->AddResourceDir(cString::GetFilePathW(sPicked), false);
	if(mbPickerIsLanternEntity && mpEditor)
	{
		tWString sRel = mpEditor->GetPathRelToWD(sPicked);
		if(!sRel.empty()) sName = cString::ReplaceCharToW(sRel, _W("\\"), _W("/"));
	}
	mpPickerTargetBox->SetText(sName);
	if(mbPickerIsLanternEntity)
		RefreshLanternIconPreview();
	else
		MarkDirty(true);
	mpPickerTargetBox = NULL;
	mbPickerIsLanternEntity = false;
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, FilePicker_Callback);

bool cProjectFullConversionPanel::Field_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing) return true;
	if(apWidget == mpTxtLanternEntity)
	{
		RefreshLanternIconPreview();
		return true;
	}
	if(apWidget == mpTxtPlayerAudioVol || apWidget == mpTxtMenuAudioVol)
		return true;
	if(apWidget == mpTxtLanternR || apWidget == mpTxtLanternG || apWidget == mpTxtLanternB)
	{
		mLanternColor.r = cMath::Clamp(ParseFloatBox(mpTxtLanternR, mLanternColor.r), 0.0f, 1.0f);
		mLanternColor.g = cMath::Clamp(ParseFloatBox(mpTxtLanternG, mLanternColor.g), 0.0f, 1.0f);
		mLanternColor.b = cMath::Clamp(ParseFloatBox(mpTxtLanternB, mLanternColor.b), 0.0f, 1.0f);
		UpdateLanternColorPreview();
	}
	MarkDirty(true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, Field_Changed);

bool cProjectFullConversionPanel::BtnEditInvHps_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(!mbHasFC || mpEditor->GetToolhubHost() == NULL) return true;
	tWString sInvPath;
	if(EnsureInventoryHps(mBoundProject, sInvPath))
	{
		mpEditor->GetToolhubHost()->OpenFileInToolhub(sInvPath);
		if(mpOwner) mpOwner->NotifyExternalStatus(_W("Opened maps/inventory.hps in Script Editor"), false, true);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, BtnEditInvHps_Pressed);

bool cProjectFullConversionPanel::BtnOpenMenuMap_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(!mbHasFC || mpEditor->GetToolhubHost() == NULL || mpTxtMenuBgMap == NULL) return true;
	tWString sMapName = mpTxtMenuBgMap->GetText();
	if(sMapName.empty()) return true;
	tWString sFcRoot = cString::AddSlashAtEndW(mBoundProject.msRootDir);
	tWString sGameRoot = cString::AddSlashAtEndW(mpEditor->GetWorkingDir());
	tWString cands[6] = {
		sFcRoot + _W("maps/main_menu/") + sMapName,
		sFcRoot + _W("maps/") + sMapName,
		sFcRoot + sMapName,
		sGameRoot + _W("maps/main_menu/") + sMapName,
		sGameRoot + _W("maps/") + sMapName,
		sGameRoot + sMapName
	};
	for(int i = 0; i < 6; ++i)
	{
		if(cPlatform::FileExists(cands[i]))
		{
			mpEditor->GetToolhubHost()->OpenFileInToolhub(cands[i]);
			return true;
		}
	}
	if(mpOwner)
		mpOwner->NotifyExternalStatus(_W("Menu background map not found: ") + sMapName, true, false);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, BtnOpenMenuMap_Pressed);

bool cProjectFullConversionPanel::BtnOpenInvDesigner_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	SelectSection(eFcSec_InvDesigner);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, BtnOpenInvDesigner_Pressed);

void cProjectFullConversionPanel::SelectUiStudioTab(int alTabIdx)
{
	mlActiveUiStudioTab = cMath::Clamp(alTabIdx, 0, 2);
	for(int i = 0; i < 3; ++i)
		if(mvBtnUiStudioTab[i]) mvBtnUiStudioTab[i]->SetPressed(i == mlActiveUiStudioTab, false);
	if(mpInvDesigner)      mpInvDesigner->SetVisible(mlActiveUiStudioTab == 0);
	if(mpMainMenuDesigner) mpMainMenuDesigner->SetVisible(mlActiveUiStudioTab == 1);
	if(mpJournalDesigner)  mpJournalDesigner->SetVisible(mlActiveUiStudioTab == 2);
}

bool cProjectFullConversionPanel::UiStudioTabBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == NULL) return true;
	SelectUiStudioTab(apWidget->GetUserValue());
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectFullConversionPanel, UiStudioTabBtn_Pressed);
