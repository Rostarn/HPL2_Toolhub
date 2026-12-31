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

#include "ToolhubSettingsWindow.h"
#include "ToolhubApp.h"
#include "ToolhubUiSounds.h"
#include "../common/EditorAssetPacks.h"
#include "../common/EditorKeybindings.h"

namespace
{
	static const int kMinFontSize = 11;
	static const int kMaxFontSize = 22;
	static const int kFpsPresets[] = { 0, 30, 60, 90, 120, 144 };
	static const int kFpsPresetCount = 6;

	struct cDevResPreset { int mlW; int mlH; const wchar_t* mpLabel; };
	static const cDevResPreset kDevResPresets[] = {
		{ 800,  600,  L"800 x 600" },
		{ 1024, 768,  L"1024 x 768" },
		{ 1280, 720,  L"1280 x 720 (HD)" },
		{ 1280, 800,  L"1280 x 800" },
		{ 1366, 768,  L"1366 x 768" },
		{ 1600, 900,  L"1600 x 900" },
		{ 1920, 1080, L"1920 x 1080 (FHD)" },
		{ 2560, 1440, L"2560 x 1440 (QHD)" }
	};
	static const int kDevResPresetCount = 8;
	static const int kAutosaveIntervals[] = { 1, 2, 3, 5, 10, 15, 30 };
	static const int kAutosaveIntervalCount = 7;
	static const int kAutosaveMaxCounts[] = { 3, 5, 10, 20 };
	static const int kAutosaveMaxCountNum = 4;
	static int glLastSettingsTab = 0;
}

//--------------------------------------------------------------------

cToolhubSettingsWindow::cToolhubSettingsWindow(cToolhubApp* apApp, cGuiSet* apSet)
{
	mpApp = apApp;
	mpSet = apSet;
	mbSyncing = false;

	mpWindow = NULL;
	mpTabBarFrame = NULL;
	for(int i = 0; i < 6; ++i)
	{
		mpTabBtns[i] = NULL;
		mpTabPages[i] = NULL;
	}
	mlActiveTab = cMath::Clamp(glLastSettingsTab, 0, 5);

	mpLblSecDisplay = NULL;
	mpDivDisplay = NULL;
	mpLblScaleHint = NULL;
	mpLblPerfHint = NULL;
	mpLblSecWorkflow = NULL;
	mpDivWorkflow = NULL;

	mpLblSecAppearance = NULL;
	mpDivAppearance = NULL;
	mpBtnDarkMode = NULL;
	mpBtnLightMode = NULL;
	mpCmbTheme = NULL;
	for(int i = 0; i < 6; ++i)
	{
		mvSwatches[i] = NULL;
		mvSwatchLabels[i] = NULL;
	}
	mpLblSwatchHint = NULL;
	mpTxtThemeName = NULL;
	mpBtnSaveTheme = NULL;
	mpBtnExportTheme = NULL;
	mpBtnImportTheme = NULL;
	mpCmbScale = NULL;
	mlEditingSlot = -1;
	mPickerColor = cColor(1, 1);

	mpLblSecScript = NULL;
	mpDivScript = NULL;
	mpCmbScriptFont = NULL;
	mpPreviewFrame = NULL;
	mpLblPreview1 = NULL;
	mpLblPreview2 = NULL;
	mpCmbFontSize = NULL;
	mpCmbTabSize = NULL;
	mpChkLineNumbers = NULL;
	mpChkAutoSync = NULL;

	mpLblSecPerf = NULL;
	mpDivPerf = NULL;
	mpCmbMaxFPS = NULL;
	mpChkVsync = NULL;
	mpCmbDevRes = NULL;

	mpLblSecPacks = NULL;
	mpDivPacks = NULL;
	mpLblAmfpStatus = NULL;
	mpLblSecCustomPack = NULL;
	mpDivCustomPack = NULL;
	mpLblCustomPackStatus = NULL;
	mpLblSecCompat = NULL;
	mpDivCompat = NULL;
	mpPackInfoFrame = NULL;
	mpLblPackInfo = NULL;
	mpChkAmfpEnable = NULL;
	mpTxtAmfpPath = NULL;
	mpBtnAmfpAuto = NULL;
	mpBtnAmfpBrowse = NULL;
	mpChkCustomPackEnable = NULL;
	mpTxtCustomPackPath = NULL;
	mpBtnCustomPackBrowse = NULL;
	mpChkHideIncompat = NULL;
	mpBtnConvertAmfp = NULL;
	mpBtnScanAmfp = NULL;
	mpBtnClearConverted = NULL;

	mpLblSecKeybinds = NULL;
	mpDivKeybinds = NULL;
	mpCmbKeyCat = NULL;
	mpTxtKeySearch = NULL;
	mpLstKeybinds = NULL;
	mpKeyCaptureFrame = NULL;
	mpLblKeySelTitle = NULL;
	mpLblKeySelInfo = NULL;
	mpBtnKeyRebind = NULL;
	mpBtnKeyResetOne = NULL;
	mpBtnKeyUnbind = NULL;
	mpBtnKeyResetAll = NULL;
	mpBtnKeyExport = NULL;
	mpBtnKeyImport = NULL;
	mbCapturingKey = false;
	mlCaptureAction = -1;

	mpLblSecAutosave = NULL;
	mpDivAutosave = NULL;
	mpChkAutosaveEnable = NULL;
	mpCmbAutosaveInterval = NULL;
	mpCmbAutosaveMode = NULL;
	mpLblAutosaveModeHint = NULL;
	mpCmbAutosaveMaxBackups = NULL;
	mpCmbAutosaveLocation = NULL;
	mpTxtAutosaveCustomDir = NULL;
	mpBtnAutosaveCustomBrowse = NULL;
	mpChkAutosaveNotify = NULL;
	mpLblSecRecovery = NULL;
	mpDivRecovery = NULL;
	mpAutosaveStatusFrame = NULL;
	mpLblAutosaveStatus = NULL;
	mpLblAutosaveDir = NULL;
	mpBtnAutosaveNow = NULL;
	mpBtnAutosaveOpenDir = NULL;

	mpLblSecUiSounds = NULL;
	mpDivUiSounds = NULL;
	mpChkUiSoundsEnable = NULL;
	mpTxtUiSoundsVol = NULL;
	mpLblUiSoundsHint = NULL;
	mpLblSecUiSoundEvents = NULL;
	mpDivUiSoundEvents = NULL;
	for(int i = 0; i < eGuiUiSound_LastEnum; ++i)
	{
		mvTxtUiSoundFile[i] = NULL;
		mvTxtUiSoundVol[i] = NULL;
		mvBtnUiSoundBrowse[i] = NULL;
		mvBtnUiSoundPlay[i] = NULL;
		mvBtnUiSoundReset[i] = NULL;
	}
	mlBrowsingUiSoundIdx = -1;

	mpDivFooter = NULL;
	mpBtnReset = NULL;
	mpLblFooterStatus = NULL;
	mpBtnClose = NULL;

	BuildUI();
	RefreshFromApp();
}

cToolhubSettingsWindow::~cToolhubSettingsWindow()
{
	Close();
}

//--------------------------------------------------------------------

void cToolhubSettingsWindow::Close()
{
	CancelKeyCapture();
	cToolhubUiSounds::Get().StopPreview();
	if(mpApp)
		mpApp->SavePreferencesNow();
	if(mpWindow && mpSet)
	{
		mpSet->DestroyWidget(mpWindow, true);
		mpWindow = NULL;
	}
}

void cToolhubSettingsWindow::Update(float afTimeStep)
{
	if(mpWindow == NULL) return;
	if(mlActiveTab == 4)
	{
		static float sfAutosaveUiAcc = 0.0f;
		sfAutosaveUiAcc += afTimeStep;
		if(sfAutosaveUiAcc >= 0.5f)
		{
			sfAutosaveUiAcc = 0.0f;
			UpdateAutosaveStatusUI();
		}
	}
	else if(mlActiveTab == 5)
	{
		UpdateUiSoundsUI();
	}
}

//--------------------------------------------------------------------

void cToolhubSettingsWindow::BuildUI()
{
	if(mpSet == NULL) return;

	const float fWinW = 688.0f;
	const float fWinH = 524.0f;
	const float fOuterPad = 12.0f;
	const float fTabBarY = 30.0f;
	const float fTabBarH = 34.0f;
	const float fPageY = 70.0f;
	const float fPageW = fWinW - fOuterPad * 2.0f;
	const float fPageH = fWinH - fPageY - 54.0f;

	const float fPadX = 14.0f;
	const float fInnerW = fPageW - fPadX * 2.0f;
	const float fLabelW = 114.0f;
	const float fCtrlX = fPadX + fLabelW + 8.0f;
	const float fCtrlW = fPageW - fCtrlX - fPadX;

	mpWindow = mpSet->CreateWidgetWindow(
		eWidgetWindowButtonFlag_ButtonClose,
		cVector3f(100, 100, 12.0f),
		cVector2f(fWinW, fWinH),
		_W("Toolhub Settings"),
		NULL,
		"ToolhubSettingsWindow");
	mpWindow->AddCallback(eGuiMessage_WindowClose, this, kGuiCallback(Window_Close));

	CenterOnScreen();

	cEngine* pEng = mpApp ? mpApp->GetEngine() : NULL;
	auto SetBtnIcon = [pEng](cWidgetButton* apBtn, const char* asIconName)
	{
		if(apBtn == NULL || pEng == NULL) return;
		if(cGuiGfxElement* pGfx = cToolhubTheme::LoadHiDpiIcon(pEng, asIconName, cVector2f(14.0f, 14.0f)))
			apBtn->SetImage(pGfx, false);
	};

	// ================================================================
	// Top Tab Bar: Display | Themes | Asset Packs | Keybindings | Autosave | UI Sounds
	// ================================================================
	mpTabBarFrame = mpSet->CreateWidgetFrame(cVector3f(fOuterPad, fTabBarY, 1.0f), cVector2f(fPageW, fTabBarH), false, mpWindow);
	mpTabBarFrame->SetDrawBackground(true);

	static const wchar_t* kTabLabels[6] = {
		L"Display",
		L"Themes",
		L"Asset Packs",
		L"Keybindings",
		L"Autosave",
		L"UI Sounds"
	};
	static const char* kTabIcons[6] = {
		"ui_settings",
		"ui_wand",
		"ui_import",
		"ui_check",
		"ui_save",
		"ui_node_audio"
	};

	float fTabGap = 5.0f;
	float fTabBtnW = (fPageW - 12.0f - fTabGap * 5.0f) / 6.0f;
	for(int i = 0; i < 6; ++i)
	{
		mpTabBtns[i] = mpSet->CreateWidgetButton(
			cVector3f(6.0f + i * (fTabBtnW + fTabGap), 4.0f, 1.0f),
			cVector2f(fTabBtnW, 26.0f),
			kTabLabels[i],
			mpTabBarFrame,
			true);
		SetBtnIcon(mpTabBtns[i], kTabIcons[i]);
		mpTabBtns[i]->SetUserValue(i);
		mpTabBtns[i]->SetPressed(i == mlActiveTab, false);
		mpTabBtns[i]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(TabButton_Pressed));

		mpTabPages[i] = mpSet->CreateWidgetFrame(
			cVector3f(fOuterPad, fPageY, 1.0f),
			cVector2f(fPageW, fPageH),
			true,
			mpWindow);
		mpTabPages[i]->SetDrawBackground(true);
	}

	// ================================================================
	// TAB 0: DISPLAY, SCALING & PERFORMANCE
	// ================================================================
	{
		cWidgetFrame* pP = mpTabPages[0];
		float fY = 14.0f;

		mpLblSecDisplay = mpSet->CreateWidgetLabel(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 18.0f), _W("DISPLAY & UI SCALING"), pP);
		mpLblSecDisplay->SetDefaultFontSize(cVector2f(12.5f, 12.5f));
		fY += 20.0f;

		mpDivDisplay = mpSet->CreateWidgetFrame(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 1.0f), false, pP);
		mpDivDisplay->SetDrawBackground(true);
		fY += 12.0f;

		mpSet->CreateWidgetLabel(cVector3f(fPadX, fY + 4.0f, 1.0f), cVector2f(fLabelW, 18.0f), _W("UI Scale:"), pP);
		mpCmbScale = mpSet->CreateWidgetComboBox(cVector3f(fCtrlX, fY, 1.0f), cVector2f(128.0f, 24.0f), _W(""), pP);
		mpCmbScale->AddItem(_W("1x"));
		mpCmbScale->AddItem(_W("1.25x"));
		mpCmbScale->AddItem(_W("1.5x"));
		mpCmbScale->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(ScaleCombo_Changed));

		mpLblScaleHint = mpSet->CreateWidgetLabel(cVector3f(fCtrlX + 138.0f, fY + 5.0f, 1.0f), cVector2f(fCtrlW - 138.0f, 16.0f), _W("Scales toolbars, lists & menus"), pP);
		mpLblScaleHint->SetDefaultFontSize(cVector2f(11.5f, 11.5f));
		fY += 42.0f;

		// Performance & Dev Mode section
		mpLblSecPerf = mpSet->CreateWidgetLabel(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 18.0f), _W("PERFORMANCE & DEV LAUNCHER"), pP);
		mpLblSecPerf->SetDefaultFontSize(cVector2f(12.5f, 12.5f));
		fY += 20.0f;

		mpDivPerf = mpSet->CreateWidgetFrame(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 1.0f), false, pP);
		mpDivPerf->SetDrawBackground(true);
		fY += 12.0f;

		mpSet->CreateWidgetLabel(cVector3f(fPadX, fY + 4.0f, 1.0f), cVector2f(fLabelW, 18.0f), _W("FPS Limit:"), pP);
		mpCmbMaxFPS = mpSet->CreateWidgetComboBox(cVector3f(fCtrlX, fY, 1.0f), cVector2f(132.0f, 24.0f), _W(""), pP);
		mpCmbMaxFPS->AddItem(_W("Unlimited"));
		mpCmbMaxFPS->AddItem(_W("30 FPS"));
		mpCmbMaxFPS->AddItem(_W("60 FPS"));
		mpCmbMaxFPS->AddItem(_W("90 FPS"));
		mpCmbMaxFPS->AddItem(_W("120 FPS"));
		mpCmbMaxFPS->AddItem(_W("144 FPS"));
		mpCmbMaxFPS->SetToolTip(_W("Cap editor framerate to keep GPU usage low and prevent coil whine"));
		mpCmbMaxFPS->SetToolTipEnabled(true);
		mpCmbMaxFPS->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(MaxFPSCombo_Changed));

		mpChkVsync = mpSet->CreateWidgetCheckBox(cVector3f(fCtrlX + 148.0f, fY + 3.0f, 1.0f), cVector2f(fCtrlW - 148.0f, 20.0f), _W("Enable VSync"), pP);
		mpChkVsync->SetToolTip(_W("Synchronize frame swaps with your monitor refresh rate"));
		mpChkVsync->SetToolTipEnabled(true);
		mpChkVsync->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(Vsync_Changed));
		fY += 32.0f;

		mpSet->CreateWidgetLabel(cVector3f(fPadX, fY + 4.0f, 1.0f), cVector2f(fLabelW, 18.0f), _W("Dev Resolution:"), pP);
		mpCmbDevRes = mpSet->CreateWidgetComboBox(cVector3f(fCtrlX, fY, 1.0f), cVector2f(fCtrlW, 24.0f), _W(""), pP);
		for(int i = 0; i < kDevResPresetCount; ++i)
			mpCmbDevRes->AddItem(kDevResPresets[i].mpLabel);
		mpCmbDevRes->SetMaxShownItems(8);
		mpCmbDevRes->SetToolTip(_W("Windowed resolution used when launching maps in Amnesia Dev Mode from Project Overview"));
		mpCmbDevRes->SetToolTipEnabled(true);
		mpCmbDevRes->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(DevResCombo_Changed));
		fY += 28.0f;

		mpLblPerfHint = mpSet->CreateWidgetLabel(cVector3f(fCtrlX, fY, 1.0f), cVector2f(fCtrlW, 20.0f), _W("FPS limiter lowers GPU heat & coil whine while keeping mouse input snappy."), pP);
		mpLblPerfHint->SetDefaultFontSize(cVector2f(11.0f, 11.0f));
		fY += 32.0f;

		// Workflow section
		mpLblSecWorkflow = mpSet->CreateWidgetLabel(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 18.0f), _W("EDITOR WORKFLOW"), pP);
		mpLblSecWorkflow->SetDefaultFontSize(cVector2f(12.5f, 12.5f));
		fY += 20.0f;

		mpDivWorkflow = mpSet->CreateWidgetFrame(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 1.0f), false, pP);
		mpDivWorkflow->SetDrawBackground(true);
		fY += 12.0f;

		mpChkAutoSync = mpSet->CreateWidgetCheckBox(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 20.0f), _W("Auto-open matching .hps when loading a .map in Level Editor"), pP);
		mpChkAutoSync->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(AutoSync_Changed));
		fY += 28.0f;

		mpChkLineNumbers = mpSet->CreateWidgetCheckBox(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 20.0f), _W("Show line numbers in Script Editor"), pP);
		mpChkLineNumbers->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(LineNumbers_Changed));
	}

	// ================================================================
	// TAB 1: THEME, COLORS & SCRIPT STYLE
	// ================================================================
	{
		cWidgetFrame* pP = mpTabPages[1];
		float fY = 14.0f;

		mpLblSecAppearance = mpSet->CreateWidgetLabel(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 18.0f), _W("APPEARANCE & THEME"), pP);
		mpLblSecAppearance->SetDefaultFontSize(cVector2f(12.5f, 12.5f));
		fY += 20.0f;

		mpDivAppearance = mpSet->CreateWidgetFrame(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 1.0f), false, pP);
		mpDivAppearance->SetDrawBackground(true);
		fY += 12.0f;

		// Quick Mode row: Dark Mode / Light Mode
		mpSet->CreateWidgetLabel(cVector3f(fPadX, fY + 4.0f, 1.0f), cVector2f(fLabelW, 18.0f), _W("Mode:"), pP);

		float fHalfBtnW = (fCtrlW - 8.0f) * 0.5f;
		mpBtnDarkMode = mpSet->CreateWidgetButton(cVector3f(fCtrlX, fY, 1.0f), cVector2f(fHalfBtnW, 24.0f), _W("Dark Mode"), pP, true);
		SetBtnIcon(mpBtnDarkMode, "ui_moon");
		mpBtnDarkMode->SetUserValue(0);
		mpBtnDarkMode->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ModeButton_Pressed));

		mpBtnLightMode = mpSet->CreateWidgetButton(cVector3f(fCtrlX + fHalfBtnW + 8.0f, fY, 1.0f), cVector2f(fHalfBtnW, 24.0f), _W("Light Mode"), pP, true);
		SetBtnIcon(mpBtnLightMode, "ui_sun");
		mpBtnLightMode->SetUserValue(1);
		mpBtnLightMode->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ModeButton_Pressed));
		fY += 32.0f;

		// Color Theme selector
		mpSet->CreateWidgetLabel(cVector3f(fPadX, fY + 4.0f, 1.0f), cVector2f(fLabelW, 18.0f), _W("Color Theme:"), pP);
		mpCmbTheme = mpSet->CreateWidgetComboBox(cVector3f(fCtrlX, fY, 1.0f), cVector2f(fCtrlW, 24.0f), _W(""), pP);
		mpCmbTheme->SetMaxShownItems(10);
		mpCmbTheme->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(ThemeCombo_Changed));
		RebuildThemeCombo();
		fY += 30.0f;

		// Interactive Theme Palette Swatches
		mpSet->CreateWidgetLabel(cVector3f(fPadX, fY + 3.0f, 1.0f), cVector2f(fLabelW, 16.0f), _W("Theme Colors:"), pP);
		mpLblSwatchHint = mpSet->CreateWidgetLabel(cVector3f(fPadX, fY + 20.0f, 1.0f), cVector2f(fLabelW, 14.0f), _W("(Click to edit)"), pP);
		mpLblSwatchHint->SetDefaultFontSize(cVector2f(11.0f, 11.0f));

		float fSwatchGap = 6.0f;
		float fSwatchW = (fCtrlW - fSwatchGap * 5.0f) / 6.0f;
		for(int i = 0; i < 6; ++i)
		{
			float fSX = fCtrlX + i * (fSwatchW + fSwatchGap);
			mvSwatches[i] = mpSet->CreateWidgetFrame(
				cVector3f(fSX, fY + 1.0f, 1.0f),
				cVector2f(fSwatchW, 22.0f),
				true,
				pP);
			mvSwatches[i]->SetDrawBackground(true);
			mvSwatches[i]->SetUserValue(i);
			mvSwatches[i]->SetToolTip(tWString(_W("Click to change ")) + cToolhubTheme::GetCustomSlotLabel((eToolhubCustomSlot)i) + _W(" color"));
			mvSwatches[i]->SetToolTipEnabled(true);
			mvSwatches[i]->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(Swatch_MouseDown));

			mvSwatchLabels[i] = mpSet->CreateWidgetLabel(
				cVector3f(fSX - 2.0f, fY + 25.0f, 1.0f),
				cVector2f(fSwatchW + 4.0f, 14.0f),
				cToolhubTheme::GetCustomSlotLabel((eToolhubCustomSlot)i),
				pP);
			mvSwatchLabels[i]->SetDefaultFontSize(cVector2f(10.5f, 10.5f));
			mvSwatchLabels[i]->SetTextAlign(eFontAlign_Center);
		}
		fY += 46.0f;

		// Save / Export / Import Theme row
		mpSet->CreateWidgetLabel(cVector3f(fPadX, fY + 4.0f, 1.0f), cVector2f(fLabelW, 18.0f), _W("Save / Share:"), pP);
		float fBtnSaveW = 70.0f;
		float fBtnExpW = 84.0f;
		float fBtnImpW = 84.0f;
		float fNameW = fCtrlW - (fBtnSaveW + fBtnExpW + fBtnImpW + 15.0f);
		if(fNameW < 80.0f) fNameW = 80.0f;

		mpTxtThemeName = mpSet->CreateWidgetTextBox(cVector3f(fCtrlX, fY, 1.0f), cVector2f(fNameW, 24.0f), _W("My Theme"), pP);
		mpTxtThemeName->SetCallbackOnLostFocus(false);

		float fBtnX = fCtrlX + fNameW + 5.0f;
		mpBtnSaveTheme = mpSet->CreateWidgetButton(cVector3f(fBtnX, fY, 1.0f), cVector2f(fBtnSaveW, 24.0f), _W("Save"), pP);
		SetBtnIcon(mpBtnSaveTheme, "ui_save");
		mpBtnSaveTheme->SetToolTip(_W("Save theme to your Toolhub Themes list"));
		mpBtnSaveTheme->SetToolTipEnabled(true);
		mpBtnSaveTheme->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(SaveThemeButton_Pressed));
		fBtnX += fBtnSaveW + 5.0f;

		mpBtnExportTheme = mpSet->CreateWidgetButton(cVector3f(fBtnX, fY, 1.0f), cVector2f(fBtnExpW, 24.0f), _W("Export"), pP);
		SetBtnIcon(mpBtnExportTheme, "ui_export");
		mpBtnExportTheme->SetToolTip(_W("Export a shareable .ththeme file for others"));
		mpBtnExportTheme->SetToolTipEnabled(true);
		mpBtnExportTheme->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ExportThemeButton_Pressed));
		fBtnX += fBtnExpW + 5.0f;

		mpBtnImportTheme = mpSet->CreateWidgetButton(cVector3f(fBtnX, fY, 1.0f), cVector2f(fBtnImpW, 24.0f), _W("Import"), pP);
		SetBtnIcon(mpBtnImportTheme, "ui_import");
		mpBtnImportTheme->SetToolTip(_W("Import a .ththeme file shared by someone else"));
		mpBtnImportTheme->SetToolTipEnabled(true);
		mpBtnImportTheme->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ImportThemeButton_Pressed));
		fY += 36.0f;

		// Script Editor Typography section
		mpLblSecScript = mpSet->CreateWidgetLabel(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 18.0f), _W("SCRIPT EDITOR FONT & STYLE"), pP);
		mpLblSecScript->SetDefaultFontSize(cVector2f(12.5f, 12.5f));
		fY += 20.0f;

		mpDivScript = mpSet->CreateWidgetFrame(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 1.0f), false, pP);
		mpDivScript->SetDrawBackground(true);
		fY += 12.0f;

		mpSet->CreateWidgetLabel(cVector3f(fPadX, fY + 4.0f, 1.0f), cVector2f(fLabelW, 18.0f), _W("Code Font:"), pP);
		mpCmbScriptFont = mpSet->CreateWidgetComboBox(cVector3f(fCtrlX, fY, 1.0f), cVector2f(fCtrlW, 24.0f), _W(""), pP);
		for(int i = 0; i < cToolhubTheme::GetScriptFontCount(); ++i)
		{
			mpCmbScriptFont->AddItem(cToolhubTheme::GetScriptFontLabel(i));
		}
		mpCmbScriptFont->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(ScriptFontCombo_Changed));
		fY += 30.0f;

		mpPreviewFrame = mpSet->CreateWidgetFrame(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 48.0f), true, pP);
		mpPreviewFrame->SetDrawBackground(true);

		mpLblPreview1 = mpSet->CreateWidgetLabel(cVector3f(10.0f, 6.0f, 1.0f), cVector2f(fInnerW - 20.0f, 18.0f),
			_W("void OnStart() { AddTimer(\"intro\", 1.5f, \"OnIntro\"); }"), mpPreviewFrame);
		mpLblPreview2 = mpSet->CreateWidgetLabel(cVector3f(10.0f, 25.0f, 1.0f), cVector2f(fInnerW - 20.0f, 18.0f),
			_W("SetSwingDoorLocked(\"mansion_door_1\", false, true); // 0123456789"), mpPreviewFrame);
		fY += 56.0f;

		mpSet->CreateWidgetLabel(cVector3f(fPadX, fY + 4.0f, 1.0f), cVector2f(78.0f, 18.0f), _W("Font Size:"), pP);
		mpCmbFontSize = mpSet->CreateWidgetComboBox(cVector3f(fPadX + 82.0f, fY, 1.0f), cVector2f(108.0f, 24.0f), _W(""), pP);
		for(int sz = kMinFontSize; sz <= kMaxFontSize; ++sz)
		{
			mpCmbFontSize->AddItem(cString::ToStringW(sz) + _W(" px"));
		}
		mpCmbFontSize->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(ScriptFontSizeCombo_Changed));

		mpSet->CreateWidgetLabel(cVector3f(fPadX + 216.0f, fY + 4.0f, 1.0f), cVector2f(78.0f, 18.0f), _W("Tab Width:"), pP);
		mpCmbTabSize = mpSet->CreateWidgetComboBox(cVector3f(fPadX + 298.0f, fY, 1.0f), cVector2f(fPageW - fPadX - (fPadX + 298.0f), 24.0f), _W(""), pP);
		mpCmbTabSize->AddItem(_W("2 spaces"));
		mpCmbTabSize->AddItem(_W("4 spaces"));
		mpCmbTabSize->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(ScriptTabSizeCombo_Changed));
	}

	// ================================================================
	// TAB 2: ASSET PACKS (A MACHINE FOR PIGS / CUSTOM PACKS)
	// ================================================================
	{
		cWidgetFrame* pP = mpTabPages[2];
		float fY = 14.0f;

		mpLblSecPacks = mpSet->CreateWidgetLabel(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 18.0f), _W("A MACHINE FOR PIGS (AMFP) ASSET BRIDGE"), pP);
		mpLblSecPacks->SetDefaultFontSize(cVector2f(12.5f, 12.5f));
		fY += 20.0f;

		mpDivPacks = mpSet->CreateWidgetFrame(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 1.0f), false, pP);
		mpDivPacks->SetDrawBackground(true);
		fY += 12.0f;

		// AMFP row
		mpChkAmfpEnable = mpSet->CreateWidgetCheckBox(cVector3f(fPadX, fY + 3.0f, 1.0f), cVector2f(fLabelW + 4.0f, 20.0f), _W("AMFP Assets:"), pP);
		mpChkAmfpEnable->SetToolTip(_W("Mount Amnesia: A Machine for Pigs assets non-destructively (never modifies your TDD install)"));
		mpChkAmfpEnable->SetToolTipEnabled(true);
		mpChkAmfpEnable->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(AmfpEnable_Changed));

		float fBtnAutoW = 54.0f;
		float fBtnBrwW = 68.0f;
		float fPathW = fCtrlW - fBtnAutoW - fBtnBrwW - 10.0f;
		mpTxtAmfpPath = mpSet->CreateWidgetTextBox(cVector3f(fCtrlX, fY, 1.0f), cVector2f(fPathW, 24.0f), _W(""), pP);
		mpTxtAmfpPath->SetToolTip(_W("Path to your Amnesia: A Machine for Pigs folder (paste or click Auto / Browse)"));
		mpTxtAmfpPath->SetToolTipEnabled(true);
		mpTxtAmfpPath->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(AmfpPath_Commit));

		mpBtnAmfpAuto = mpSet->CreateWidgetButton(cVector3f(fCtrlX + fPathW + 5.0f, fY, 1.0f), cVector2f(fBtnAutoW, 24.0f), _W("Auto"), pP);
		mpBtnAmfpAuto->SetToolTip(_W("Auto-detect A Machine for Pigs in Steam, GOG, Heroic & sibling folders"));
		mpBtnAmfpAuto->SetToolTipEnabled(true);
		mpBtnAmfpAuto->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(AmfpAutoDetect_Pressed));

		mpBtnAmfpBrowse = mpSet->CreateWidgetButton(cVector3f(fCtrlX + fPathW + fBtnAutoW + 10.0f, fY, 1.0f), cVector2f(fBtnBrwW, 24.0f), _W("Browse"), pP);
		mpBtnAmfpBrowse->SetToolTip(_W("Pick resources.cfg or any file inside your AMFP game folder"));
		mpBtnAmfpBrowse->SetToolTipEnabled(true);
		mpBtnAmfpBrowse->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(AmfpBrowse_Pressed));
		fY += 28.0f;

		mpLblAmfpStatus = mpSet->CreateWidgetLabel(cVector3f(fCtrlX, fY, 1.0f), cVector2f(fCtrlW, 18.0f), _W(""), pP);
		mpLblAmfpStatus->SetDefaultFontSize(cVector2f(11.5f, 11.5f));
		fY += 28.0f;

		// Custom Pack section
		mpLblSecCustomPack = mpSet->CreateWidgetLabel(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 18.0f), _W("EXTRA / COMMUNITY ASSET PACK"), pP);
		mpLblSecCustomPack->SetDefaultFontSize(cVector2f(12.5f, 12.5f));
		fY += 20.0f;

		mpDivCustomPack = mpSet->CreateWidgetFrame(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 1.0f), false, pP);
		mpDivCustomPack->SetDrawBackground(true);
		fY += 12.0f;

		mpChkCustomPackEnable = mpSet->CreateWidgetCheckBox(cVector3f(fPadX, fY + 3.0f, 1.0f), cVector2f(fLabelW + 4.0f, 20.0f), _W("Extra Pack:"), pP);
		mpChkCustomPackEnable->SetToolTip(_W("Mount an additional asset pack folder (e.g. Justine or custom community assets)"));
		mpChkCustomPackEnable->SetToolTipEnabled(true);
		mpChkCustomPackEnable->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(CustomPackEnable_Changed));

		float fCustomPathW = fCtrlW - fBtnBrwW - 5.0f;
		mpTxtCustomPackPath = mpSet->CreateWidgetTextBox(cVector3f(fCtrlX, fY, 1.0f), cVector2f(fCustomPathW, 24.0f), _W(""), pP);
		mpTxtCustomPackPath->SetToolTip(_W("Path to an extra asset pack folder containing static_objects/, entities/, textures/, sounds/"));
		mpTxtCustomPackPath->SetToolTipEnabled(true);
		mpTxtCustomPackPath->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(CustomPackPath_Commit));

		mpBtnCustomPackBrowse = mpSet->CreateWidgetButton(cVector3f(fCtrlX + fCustomPathW + 5.0f, fY, 1.0f), cVector2f(fBtnBrwW, 24.0f), _W("Browse"), pP);
		mpBtnCustomPackBrowse->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(CustomPackBrowse_Pressed));
		fY += 28.0f;

		mpLblCustomPackStatus = mpSet->CreateWidgetLabel(cVector3f(fCtrlX, fY, 1.0f), cVector2f(fCtrlW, 18.0f), _W(""), pP);
		mpLblCustomPackStatus->SetDefaultFontSize(cVector2f(11.5f, 11.5f));
		fY += 28.0f;

		// Compatibility & Entity Converter section
		mpLblSecCompat = mpSet->CreateWidgetLabel(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 18.0f), _W("COMPATIBILITY & ENTITY CONVERTER"), pP);
		mpLblSecCompat->SetDefaultFontSize(cVector2f(12.5f, 12.5f));
		fY += 20.0f;

		mpDivCompat = mpSet->CreateWidgetFrame(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 1.0f), false, pP);
		mpDivCompat->SetDrawBackground(true);
		fY += 10.0f;

		mpChkHideIncompat = mpSet->CreateWidgetCheckBox(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 20.0f),
			_W("Hide unconverted AMFP-only entity classes incompatible with TDD (e.g. ManPig AI)"), pP);
		mpChkHideIncompat->SetToolTip(_W("Recommended: hides raw AMFP-only entity classes; use Convert below to make them work in TDD!"));
		mpChkHideIncompat->SetToolTipEnabled(true);
		mpChkHideIncompat->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(HideIncompat_Changed));
		fY += 26.0f;

		// Converter action row
		float fBtnConvW = 224.0f;
		float fBtnScanW = 122.0f;
		float fBtnClrW  = fInnerW - fBtnConvW - fBtnScanW - 12.0f;
		mpBtnConvertAmfp = mpSet->CreateWidgetButton(cVector3f(fPadX, fY, 1.0f), cVector2f(fBtnConvW, 26.0f), _W("Convert AMFP Entities for TDD"), pP);
		SetBtnIcon(mpBtnConvertAmfp, "ui_wand");
		mpBtnConvertAmfp->SetToolTip(_W("Non-destructively converts Enemy_ManPig -> Enemy_Grunt & AMFP props -> Object/StaticProp into toolhub_amfp_converted/"));
		mpBtnConvertAmfp->SetToolTipEnabled(true);
		mpBtnConvertAmfp->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ConvertAmfp_Pressed));

		mpBtnScanAmfp = mpSet->CreateWidgetButton(cVector3f(fPadX + fBtnConvW + 6.0f, fY, 1.0f), cVector2f(fBtnScanW, 26.0f), _W("Scan Assets"), pP);
		SetBtnIcon(mpBtnScanAmfp, "ui_search");
		mpBtnScanAmfp->SetToolTip(_W("Count mounted AMFP static objects, entities, sounds, particles & convertible classes"));
		mpBtnScanAmfp->SetToolTipEnabled(true);
		mpBtnScanAmfp->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ScanAmfp_Pressed));

		mpBtnClearConverted = mpSet->CreateWidgetButton(cVector3f(fPadX + fBtnConvW + fBtnScanW + 12.0f, fY, 1.0f), cVector2f(fBtnClrW, 26.0f), _W("Clear Converted"), pP);
		SetBtnIcon(mpBtnClearConverted, "ui_trash");
		mpBtnClearConverted->SetToolTip(_W("Remove all generated files in toolhub_amfp_converted/"));
		mpBtnClearConverted->SetToolTipEnabled(true);
		mpBtnClearConverted->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ClearConverted_Pressed));
		fY += 32.0f;

		mpPackInfoFrame = mpSet->CreateWidgetFrame(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 66.0f), true, pP);
		mpPackInfoFrame->SetDrawBackground(true);
		mpLblPackInfo = mpSet->CreateWidgetLabel(cVector3f(10.0f, 8.0f, 1.0f), cVector2f(fInnerW - 20.0f, 52.0f),
			_W("Non-destructive bridge: TDD & AMFP folders are never altered. Convert makes AMFP ManPigs & props work in TDD under [AMFP Converted], and 'Bundle AMFP' in Project Overview packages only used assets!"),
			mpPackInfoFrame);
		mpLblPackInfo->SetWordWrap(true);
		mpLblPackInfo->SetDefaultFontSize(cVector2f(11.5f, 11.5f));
	}

	// ================================================================
	// TAB 3: KEYBINDINGS (Live Rebinding across all editors!)
	// ================================================================
	{
		cWidgetFrame* pP = mpTabPages[3];
		float fY = 12.0f;

		mpLblSecKeybinds = mpSet->CreateWidgetLabel(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 18.0f), _W("KEYBOARD SHORTCUTS (APPLY INSTANTLY)"), pP);
		mpLblSecKeybinds->SetDefaultFontSize(cVector2f(12.5f));
		fY += 20.0f;
		mpDivKeybinds = mpSet->CreateWidgetFrame(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 1.0f), false, pP);
		mpDivKeybinds->SetDrawBackground(true);
		fY += 10.0f;

		// Category filter + live search + Export / Import
		float fCatW = 140.0f;
		float fExpW = 68.0f;
		float fImpW = 68.0f;
		mpCmbKeyCat = mpSet->CreateWidgetComboBox(cVector3f(fPadX, fY, 1.0f), cVector2f(fCatW, 23.0f), _W(""), pP);
		mpCmbKeyCat->AddItem(_W("All Categories"));
		for(int i = 0; i < (int)eKeybindCat_LastEnum; ++i)
			mpCmbKeyCat->AddItem(cString::To16Char(cEditorKeybindings::GetCategoryName((eKeybindCategory)i)));
		mpCmbKeyCat->SetSelectedItem(0, false, false);
		mpCmbKeyCat->SetMaxShownItems(6);
		mpCmbKeyCat->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(KeyCat_Changed));

		cWidgetLabel* pLblSrch = mpSet->CreateWidgetLabel(cVector3f(fPadX + fCatW + 8.0f, fY + 4.0f, 1.0f), cVector2f(46.0f, 16.0f), _W("Search:"), pP);
		pLblSrch->SetDefaultFontSize(cVector2f(11.5f));
		float fSrchX = fPadX + fCatW + 56.0f;
		float fSrchW = fInnerW - (fCatW + 56.0f) - fExpW - fImpW - 14.0f;
		mpTxtKeySearch = mpSet->CreateWidgetTextBox(cVector3f(fSrchX, fY, 1.0f), cVector2f(fSrchW, 23.0f), _W(""), pP);
		mpTxtKeySearch->SetCallbackOnLostFocus(false);
		mpTxtKeySearch->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(KeySearch_Changed));

		mpBtnKeyExport = mpSet->CreateWidgetButton(cVector3f(fPadX + fInnerW - fExpW - fImpW - 6.0f, fY, 1.0f), cVector2f(fExpW, 23.0f), _W("Export"), pP);
		SetBtnIcon(mpBtnKeyExport, "ui_export");
		mpBtnKeyExport->SetToolTip(_W("Export your current keybindings to a shareable .cfg file"));
		mpBtnKeyExport->SetToolTipEnabled(true);
		mpBtnKeyExport->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(KeyExport_Pressed));

		mpBtnKeyImport = mpSet->CreateWidgetButton(cVector3f(fPadX + fInnerW - fImpW, fY, 1.0f), cVector2f(fImpW, 23.0f), _W("Import"), pP);
		SetBtnIcon(mpBtnKeyImport, "ui_import");
		mpBtnKeyImport->SetToolTip(_W("Import a keybindings .cfg file and apply shortcuts immediately"));
		mpBtnKeyImport->SetToolTipEnabled(true);
		mpBtnKeyImport->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(KeyImport_Pressed));
		fY += 30.0f;

		// Scrollable multi-column shortcut table
		float fListH = fPageH - fY - 102.0f;
		mpLstKeybinds = mpSet->CreateWidgetMultiPropertyListBox(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, fListH), pP);
		mpLstKeybinds->SetBackgroundZ(0.001f);
		mpLstKeybinds->SetDefaultFontSize(cVector2f(11.5f));
		mpLstKeybinds->AddColumn("Category", 0, eFontAlign_Left);
		mpLstKeybinds->SetColumnWidth(0, 118.0f);
		mpLstKeybinds->AddColumn("Action", 1, eFontAlign_Left);
		mpLstKeybinds->SetColumnWidth(1, 218.0f);
		mpLstKeybinds->AddColumn("Shortcut", 2, eFontAlign_Left);
		mpLstKeybinds->SetColumnWidth(2, 114.0f);
		mpLstKeybinds->AddColumn("Default", 3, eFontAlign_Left);
		mpLstKeybinds->SetColumnWidth(3, fInnerW - 118.0f - 218.0f - 114.0f - 18.0f);
		mpLstKeybinds->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(KeyList_SelectionChange));
		mpLstKeybinds->AddCallback(eGuiMessage_SelectionDoubleClick, this, kGuiCallback(KeyList_DoubleClick));
		fY += fListH + 8.0f;

		// Live Key-Capture & Action Bar Card
		mpKeyCaptureFrame = mpSet->CreateWidgetFrame(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 84.0f), true, pP);
		mpKeyCaptureFrame->SetDrawBackground(true);
		mpKeyCaptureFrame->AddCallback(eGuiMessage_KeyPress, this, kGuiCallback(KeyCapture_KeyPress));
		mpKeyCaptureFrame->AddCallback(eGuiMessage_LostFocus, this, kGuiCallback(KeyCapture_LostFocus));

		mpLblKeySelTitle = mpSet->CreateWidgetLabel(cVector3f(10.0f, 8.0f, 1.0f), cVector2f(fInnerW - 20.0f, 18.0f), _W("Select an action above to rebind"), mpKeyCaptureFrame);
		mpLblKeySelTitle->SetDefaultFontSize(cVector2f(12.0f));

		mpLblKeySelInfo = mpSet->CreateWidgetLabel(cVector3f(10.0f, 28.0f, 1.0f), cVector2f(fInnerW - 20.0f, 16.0f), _W("Double-click any row or click 'Rebind Key' below"), mpKeyCaptureFrame);
		mpLblKeySelInfo->SetDefaultFontSize(cVector2f(11.0f));

		float fBX = 10.0f;
		float fBY = 50.0f;
		mpBtnKeyRebind = mpSet->CreateWidgetButton(cVector3f(fBX, fBY, 1.0f), cVector2f(118.0f, 25.0f), _W("Rebind Key..."), mpKeyCaptureFrame);
		SetBtnIcon(mpBtnKeyRebind, "ui_wand");
		mpBtnKeyRebind->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(KeyRebind_Pressed));
		fBX += 124.0f;

		mpBtnKeyResetOne = mpSet->CreateWidgetButton(cVector3f(fBX, fBY, 1.0f), cVector2f(96.0f, 25.0f), _W("Reset Key"), mpKeyCaptureFrame);
		SetBtnIcon(mpBtnKeyResetOne, "ui_reset");
		mpBtnKeyResetOne->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(KeyResetOne_Pressed));
		fBX += 102.0f;

		mpBtnKeyUnbind = mpSet->CreateWidgetButton(cVector3f(fBX, fBY, 1.0f), cVector2f(78.0f, 25.0f), _W("Unbind"), mpKeyCaptureFrame);
		mpBtnKeyUnbind->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(KeyUnbind_Pressed));

		mpBtnKeyResetAll = mpSet->CreateWidgetButton(cVector3f(fInnerW - 146.0f, fBY, 1.0f), cVector2f(136.0f, 25.0f), _W("Reset All Keys"), mpKeyCaptureFrame);
		SetBtnIcon(mpBtnKeyResetAll, "ui_reset");
		mpBtnKeyResetAll->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(KeyResetAll_Pressed));
	}

	// ================================================================
	// TAB 4: AUTOSAVE & CRASH RECOVERY
	// ================================================================
	{
		cWidgetFrame* pP = mpTabPages[4];
		float fY = 14.0f;

		mpLblSecAutosave = mpSet->CreateWidgetLabel(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 18.0f), _W("AUTOMATIC BACKUPS"), pP);
		mpLblSecAutosave->SetDefaultFontSize(cVector2f(12.5f, 12.5f));
		fY += 20.0f;

		mpDivAutosave = mpSet->CreateWidgetFrame(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 1.0f), false, pP);
		mpDivAutosave->SetDrawBackground(true);
		fY += 12.0f;

		mpChkAutosaveEnable = mpSet->CreateWidgetCheckBox(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 20.0f),
			_W("Enable automatic background backups for modified tabs (skips untouched files)"), pP);
		mpChkAutosaveEnable->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(AutosaveEnable_Changed));
		fY += 30.0f;

		mpSet->CreateWidgetLabel(cVector3f(fPadX, fY + 4.0f, 1.0f), cVector2f(fLabelW, 18.0f), _W("Interval:"), pP);
		mpCmbAutosaveInterval = mpSet->CreateWidgetComboBox(cVector3f(fCtrlX, fY, 1.0f), cVector2f(184.0f, 24.0f), _W(""), pP);
		mpCmbAutosaveInterval->AddItem(_W("Every 1 minute"));
		mpCmbAutosaveInterval->AddItem(_W("Every 2 minutes"));
		mpCmbAutosaveInterval->AddItem(_W("Every 3 minutes"));
		mpCmbAutosaveInterval->AddItem(_W("Every 5 minutes (Default)"));
		mpCmbAutosaveInterval->AddItem(_W("Every 10 minutes"));
		mpCmbAutosaveInterval->AddItem(_W("Every 15 minutes"));
		mpCmbAutosaveInterval->AddItem(_W("Every 30 minutes"));
		mpCmbAutosaveInterval->SetMaxShownItems(7);
		mpCmbAutosaveInterval->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(AutosaveInterval_Changed));

		mpSet->CreateWidgetLabel(cVector3f(fCtrlX + 194.0f, fY + 4.0f, 1.0f), cVector2f(78.0f, 18.0f), _W("Keep Last:"), pP);
		mpCmbAutosaveMaxBackups = mpSet->CreateWidgetComboBox(cVector3f(fCtrlX + 276.0f, fY, 1.0f), cVector2f(fCtrlW - 276.0f, 24.0f), _W(""), pP);
		mpCmbAutosaveMaxBackups->AddItem(_W("3 backups"));
		mpCmbAutosaveMaxBackups->AddItem(_W("5 backups"));
		mpCmbAutosaveMaxBackups->AddItem(_W("10 backups"));
		mpCmbAutosaveMaxBackups->AddItem(_W("20 backups"));
		mpCmbAutosaveMaxBackups->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(AutosaveMaxBackups_Changed));
		fY += 32.0f;

		mpSet->CreateWidgetLabel(cVector3f(fPadX, fY + 4.0f, 1.0f), cVector2f(fLabelW, 18.0f), _W("Save Mode:"), pP);
		mpCmbAutosaveMode = mpSet->CreateWidgetComboBox(cVector3f(fCtrlX, fY, 1.0f), cVector2f(fCtrlW, 24.0f), _W(""), pP);
		mpCmbAutosaveMode->AddItem(_W("Safe Recovery Backups Only (Recommended)"));
		mpCmbAutosaveMode->AddItem(_W("Save Active File + Rotating Backups"));
		mpCmbAutosaveMode->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(AutosaveMode_Changed));
		fY += 28.0f;

		mpLblAutosaveModeHint = mpSet->CreateWidgetLabel(cVector3f(fCtrlX, fY, 1.0f), cVector2f(fCtrlW, 18.0f), _W(""), pP);
		mpLblAutosaveModeHint->SetDefaultFontSize(cVector2f(11.0f, 11.0f));
		fY += 24.0f;

		mpSet->CreateWidgetLabel(cVector3f(fPadX, fY + 4.0f, 1.0f), cVector2f(fLabelW, 18.0f), _W("Backup Folder:"), pP);
		mpCmbAutosaveLocation = mpSet->CreateWidgetComboBox(cVector3f(fCtrlX, fY, 1.0f), cVector2f(fCtrlW, 24.0f), _W(""), pP);
		mpCmbAutosaveLocation->AddItem(_W("Next to project file (_autosave/ subfolder)"));
		mpCmbAutosaveLocation->AddItem(_W("Central Toolhub autosaves folder"));
		mpCmbAutosaveLocation->AddItem(_W("Custom folder (choose path below)"));
		mpCmbAutosaveLocation->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(AutosaveLocation_Changed));
		fY += 30.0f;

		mpSet->CreateWidgetLabel(cVector3f(fPadX, fY + 4.0f, 1.0f), cVector2f(fLabelW, 18.0f), _W("Custom Folder:"), pP);
		mpTxtAutosaveCustomDir = mpSet->CreateWidgetTextBox(cVector3f(fCtrlX, fY, 1.0f), cVector2f(fCtrlW - 92.0f, 24.0f), _W(""), pP);
		mpTxtAutosaveCustomDir->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(AutosaveCustomDir_Commit));
		mpBtnAutosaveCustomBrowse = mpSet->CreateWidgetButton(cVector3f(fCtrlX + fCtrlW - 86.0f, fY, 1.0f), cVector2f(86.0f, 24.0f), _W("Browse..."), pP);
		mpBtnAutosaveCustomBrowse->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(AutosaveCustomBrowse_Pressed));
		fY += 30.0f;

		mpChkAutosaveNotify = mpSet->CreateWidgetCheckBox(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 20.0f),
			_W("Show brief \"Autosaved HH:MM\" notice in the top bar"), pP);
		mpChkAutosaveNotify->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(AutosaveNotify_Changed));
		fY += 30.0f;

		// Recovery & Live Status section
		mpLblSecRecovery = mpSet->CreateWidgetLabel(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 18.0f), _W("CRASH RECOVERY & STATUS"), pP);
		mpLblSecRecovery->SetDefaultFontSize(cVector2f(12.5f, 12.5f));
		fY += 20.0f;

		mpDivRecovery = mpSet->CreateWidgetFrame(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 1.0f), false, pP);
		mpDivRecovery->SetDrawBackground(true);
		fY += 10.0f;

		mpAutosaveStatusFrame = mpSet->CreateWidgetFrame(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 54.0f), true, pP);
		mpAutosaveStatusFrame->SetDrawBackground(true);

		mpLblAutosaveStatus = mpSet->CreateWidgetLabel(cVector3f(10.0f, 7.0f, 1.0f), cVector2f(fInnerW - 20.0f, 18.0f), _W(""), mpAutosaveStatusFrame);
		mpLblAutosaveStatus->SetDefaultFontSize(cVector2f(11.5f, 11.5f));
		mpLblAutosaveStatus->SetClipActive(true);

		mpLblAutosaveDir = mpSet->CreateWidgetLabel(cVector3f(10.0f, 29.0f, 1.0f), cVector2f(fInnerW - 20.0f, 18.0f), _W(""), mpAutosaveStatusFrame);
		mpLblAutosaveDir->SetDefaultFontSize(cVector2f(11.0f, 11.0f));
		mpLblAutosaveDir->SetClipActive(true);
		fY += 64.0f;

		mpBtnAutosaveNow = mpSet->CreateWidgetButton(cVector3f(fPadX, fY, 1.0f), cVector2f(174.0f, 28.0f), _W("Save Backup Now"), pP);
		mpBtnAutosaveNow->SetAccentColor(cColor(0.18f, 0.82f, 0.50f, 1.0f));
		SetBtnIcon(mpBtnAutosaveNow, "ui_save");
		mpBtnAutosaveNow->SetToolTip(_W("Immediately create recovery backups for all tabs with unsaved edits"));
		mpBtnAutosaveNow->SetToolTipEnabled(true);
		mpBtnAutosaveNow->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(AutosaveNow_Pressed));

		mpBtnAutosaveOpenDir = mpSet->CreateWidgetButton(cVector3f(fPadX + 184.0f, fY, 1.0f), cVector2f(188.0f, 28.0f), _W("Open Autosaves Folder"), pP);
		SetBtnIcon(mpBtnAutosaveOpenDir, "ui_export");
		mpBtnAutosaveOpenDir->SetToolTip(_W("Open the active autosaves directory in your file manager"));
		mpBtnAutosaveOpenDir->SetToolTipEnabled(true);
		mpBtnAutosaveOpenDir->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(AutosaveOpenDir_Pressed));
	}

	// ================================================================
	// TAB 5: TACTILE UI FEEDBACK SOUNDS
	// ================================================================
	{
		cWidgetFrame* pP = mpTabPages[5];
		float fY = 14.0f;

		mpLblSecUiSounds = mpSet->CreateWidgetLabel(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 18.0f), _W("TACTILE UI FEEDBACK SOUNDS"), pP);
		mpLblSecUiSounds->SetDefaultFontSize(cVector2f(12.5f, 12.5f));
		fY += 20.0f;

		mpDivUiSounds = mpSet->CreateWidgetFrame(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 1.0f), false, pP);
		mpDivUiSounds->SetDrawBackground(true);
		fY += 12.0f;

		mpChkUiSoundsEnable = mpSet->CreateWidgetCheckBox(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 20.0f),
			_W("Enable tactile UI feedback sounds (clicks, scrub wheels, placing, deleting, rotating & saves)"), pP);
		mpChkUiSoundsEnable->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(UiSoundEnable_Changed));
		fY += 28.0f;

		mpLblUiSoundsHint = mpSet->CreateWidgetLabel(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 18.0f),
			_W("Each sound clip has its own individual Volume (%) scrub wheel below (45% is subtle ear-candy)."), pP);
		mpLblUiSoundsHint->SetDefaultFontSize(cVector2f(10.8f, 10.8f));
		fY += 28.0f;

		mpLblSecUiSoundEvents = mpSet->CreateWidgetLabel(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 18.0f), _W("SOUND CLIPS & INDIVIDUAL VOLUME KNOBS (.OGG / .WAV / .SNT)"), pP);
		mpLblSecUiSoundEvents->SetDefaultFontSize(cVector2f(12.0f, 12.0f));
		fY += 18.0f;

		mpDivUiSoundEvents = mpSet->CreateWidgetFrame(cVector3f(fPadX, fY, 1.0f), cVector2f(fInnerW, 1.0f), false, pP);
		mpDivUiSoundEvents->SetDrawBackground(true);
		fY += 12.0f;

		const float fSndLabelW = 122.0f;
		const float fSndCtrlX = fPadX + fSndLabelW + 4.0f;
		const float fVolW = 68.0f;
		const float fBrowseW = 58.0f;
		const float fPlayW = 48.0f;
		const float fResetW = 48.0f;
		const float fBoxW = fPageW - fSndCtrlX - fPadX - (fVolW + fBrowseW + fPlayW + fResetW + 18.0f);

		for(int i = 0; i < eGuiUiSound_LastEnum; ++i)
		{
			eGuiUiSound s = (eGuiUiSound)i;
			mpSet->CreateWidgetLabel(cVector3f(fPadX, fY + 8.0f, 1.0f), cVector2f(fSndLabelW, 18.0f), cToolhubUiSounds::GetSoundLabel(s), pP);

			mvTxtUiSoundFile[i] = mpSet->CreateWidgetTextBox(cVector3f(fSndCtrlX, fY + 5.0f, 1.0f), cVector2f(fBoxW, 24.0f), _W(""), pP);
			mvTxtUiSoundFile[i]->SetUserValue(i);
			mvTxtUiSoundFile[i]->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(UiSoundPath_Commit));

			float fBX = fSndCtrlX + fBoxW + 5.0f;
			mvTxtUiSoundVol[i] = mpSet->CreateWidgetTextBox(cVector3f(fBX, fY, 1.0f), cVector2f(fVolW, 20.0f), _W("45"), pP, eWidgetTextBoxInputType_Numeric, 5.0f, true);
			mvTxtUiSoundVol[i]->SetLowerBound(true, 0.0f);
			mvTxtUiSoundVol[i]->SetUpperBound(true, 100.0f);
			mvTxtUiSoundVol[i]->SetDecimals(0);
			mvTxtUiSoundVol[i]->SetUserValue(i);
			mvTxtUiSoundVol[i]->SetToolTip(_W("Volume (%) for this sound effect"));
			mvTxtUiSoundVol[i]->SetToolTipEnabled(true);
			mvTxtUiSoundVol[i]->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(UiSoundItemVol_Changed));
			fBX += fVolW + 5.0f;

			mvBtnUiSoundBrowse[i] = mpSet->CreateWidgetButton(cVector3f(fBX, fY + 5.0f, 1.0f), cVector2f(fBrowseW, 24.0f), _W("Browse"), pP);
			mvBtnUiSoundBrowse[i]->SetUserValue(i);
			mvBtnUiSoundBrowse[i]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(UiSoundBrowse_Pressed));
			fBX += fBrowseW + 4.0f;

			mvBtnUiSoundPlay[i] = mpSet->CreateWidgetButton(cVector3f(fBX, fY + 5.0f, 1.0f), cVector2f(fPlayW, 24.0f), _W("Play"), pP);
			mvBtnUiSoundPlay[i]->SetUserValue(i);
			mvBtnUiSoundPlay[i]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(UiSoundPlay_Pressed));
			fBX += fPlayW + 4.0f;

			mvBtnUiSoundReset[i] = mpSet->CreateWidgetButton(cVector3f(fBX, fY + 5.0f, 1.0f), cVector2f(fResetW, 24.0f), _W("Reset"), pP);
			mvBtnUiSoundReset[i]->SetUserValue(i);
			mvBtnUiSoundReset[i]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(UiSoundReset_Pressed));

			fY += 42.0f;
		}
	}

	// ================================================================
	// Footer (Shared across all tabs)
	// ================================================================
	mpDivFooter = mpSet->CreateWidgetFrame(cVector3f(fOuterPad, fWinH - 46.0f, 1.0f), cVector2f(fPageW, 1.0f), false, mpWindow);
	mpDivFooter->SetDrawBackground(true);

	mpBtnReset = mpSet->CreateWidgetButton(cVector3f(fOuterPad, fWinH - 36.0f, 1.0f), cVector2f(134.0f, 26.0f), _W("Reset Defaults"), mpWindow);
	SetBtnIcon(mpBtnReset, "ui_reset");
	mpBtnReset->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ResetButton_Pressed));

	mpLblFooterStatus = mpSet->CreateWidgetLabel(cVector3f(fOuterPad + 142.0f, fWinH - 31.0f, 1.0f), cVector2f(fPageW - 246.0f, 18.0f), _W(""), mpWindow);
	mpLblFooterStatus->SetDefaultFontSize(cVector2f(11.5f, 11.5f));
	mpLblFooterStatus->SetTextAlign(eFontAlign_Center);

	mpBtnClose = mpSet->CreateWidgetButton(cVector3f(fWinW - fOuterPad - 92.0f, fWinH - 36.0f, 1.0f), cVector2f(92.0f, 26.0f), _W("Close"), mpWindow);
	mpBtnClose->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(CloseButton_Pressed));

	SwitchTab(mlActiveTab);
}

void cToolhubSettingsWindow::SwitchTab(int alTabIdx)
{
	if(alTabIdx < 0 || alTabIdx >= 6) return;
	CancelKeyCapture();
	mlActiveTab = alTabIdx;
	glLastSettingsTab = alTabIdx;

	for(int i = 0; i < 6; ++i)
	{
		if(mpTabBtns[i]) mpTabBtns[i]->SetPressed(i == mlActiveTab, false);
		if(mpTabPages[i])
		{
			mpTabPages[i]->SetVisible(i == mlActiveTab);
			mpTabPages[i]->SetEnabled(i == mlActiveTab);
		}
	}
	if(mlActiveTab == 3)
		RebuildKeybindList();
	else if(mlActiveTab == 4)
		UpdateAutosaveStatusUI();
	else if(mlActiveTab == 5)
		UpdateUiSoundsUI();
}

void cToolhubSettingsWindow::RebuildThemeCombo()
{
	if(mpCmbTheme == NULL) return;
	mpCmbTheme->ClearItems();
	int lCount = cToolhubTheme::GetTotalThemeCount();
	for(int i = 0; i < lCount; ++i)
	{
		mpCmbTheme->AddItem(cToolhubTheme::GetThemePaletteByIndex(i).msDisplayName);
	}
}

void cToolhubSettingsWindow::SetFooterStatus(const tWString& asMsg, bool abIsError)
{
	if(mpLblFooterStatus == NULL) return;
	mpLblFooterStatus->SetText(asMsg);
	if(abIsError)
		mpLblFooterStatus->SetDefaultFontColor(cColor(0.90f, 0.25f, 0.25f, 1.0f));
	else
		mpLblFooterStatus->SetDefaultFontColor(cToolhubTheme::GetActivePalette().mAccent);
}

//--------------------------------------------------------------------

void cToolhubSettingsWindow::CenterOnScreen()
{
	if(mpWindow == NULL || mpSet == NULL) return;
	cVector2f vScreen = mpSet->GetVirtualSize();
	cVector2f vWin = mpWindow->GetSize();
	float fMaxX = cMath::Max(6.0f, vScreen.x - vWin.x - 6.0f);
	float fMaxY = cMath::Max(6.0f, vScreen.y - vWin.y - 6.0f);
	float fX = cMath::Clamp((vScreen.x - vWin.x) * 0.5f, 6.0f, fMaxX);
	float fY = cMath::Clamp((vScreen.y - vWin.y) * 0.5f, cMath::Min(38.0f, fMaxY), fMaxY);
	mpWindow->SetPosition(cVector3f(fX, fY, 12.0f));
}

//--------------------------------------------------------------------

void cToolhubSettingsWindow::RefreshFromApp()
{
	if(mpWindow == NULL || mpApp == NULL) return;

	mbSyncing = true;

	int lThemeIdx = mpApp->GetThemeIndex();
	const cToolhubThemePalette& pal = cToolhubTheme::GetThemePaletteByIndex(lThemeIdx);

	if(mpCmbTheme && mpCmbTheme->GetItemNum() != cToolhubTheme::GetTotalThemeCount())
		RebuildThemeCombo();

	if(mpBtnDarkMode)  mpBtnDarkMode->SetPressed(!pal.mbLightMode, false);
	if(mpBtnLightMode) mpBtnLightMode->SetPressed(pal.mbLightMode, false);
	if(mpCmbTheme)     mpCmbTheme->SetSelectedItem(lThemeIdx, false, false);
	if(mpCmbScale)     mpCmbScale->SetSelectedItem(mpApp->GetCurrentUiScaleIndex(), false, false);

	if(mpCmbScriptFont)
		mpCmbScriptFont->SetSelectedItem(cToolhubTheme::FindScriptFontIndex(mpApp->GetScriptFontFile()), false, false);

	if(mpCmbFontSize)
	{
		int lSizeIdx = cMath::Clamp((int)(mpApp->GetScriptFontSize() + 0.5f) - kMinFontSize, 0, kMaxFontSize - kMinFontSize);
		mpCmbFontSize->SetSelectedItem(lSizeIdx, false, false);
	}

	if(mpCmbTabSize)
		mpCmbTabSize->SetSelectedItem(mpApp->GetScriptTabSize() == 2 ? 0 : 1, false, false);

	if(mpChkLineNumbers)
		mpChkLineNumbers->SetChecked(mpApp->GetScriptShowLineNumbers(), false);

	if(mpChkAutoSync)
		mpChkAutoSync->SetChecked(mpApp->GetScriptAutoSyncMap(), false);

	if(mpCmbMaxFPS)
	{
		int lMax = mpApp->GetMaxFPS();
		int lIdx = 0;
		for(int i = 0; i < kFpsPresetCount; ++i)
		{
			if(kFpsPresets[i] == lMax) { lIdx = i; break; }
		}
		mpCmbMaxFPS->SetSelectedItem(lIdx, false, false);
	}

	if(mpChkVsync)
		mpChkVsync->SetChecked(mpApp->GetVsync(), false);

	if(mpCmbDevRes)
	{
		int lW = mpApp->GetDevModeWidth();
		int lH = mpApp->GetDevModeHeight();
		int lIdx = 2; // default 1280 x 720
		for(int i = 0; i < kDevResPresetCount; ++i)
		{
			if(kDevResPresets[i].mlW == lW && kDevResPresets[i].mlH == lH) { lIdx = i; break; }
		}
		mpCmbDevRes->SetSelectedItem(lIdx, false, false);
	}

	{
		cEditorAssetPacks& packs = cEditorAssetPacks::Get();
		if(mpChkAmfpEnable) mpChkAmfpEnable->SetChecked(packs.IsAmfpEnabled(), false);
		if(mpTxtAmfpPath) mpTxtAmfpPath->SetText(packs.GetAmfpDir());
		if(mpChkCustomPackEnable) mpChkCustomPackEnable->SetChecked(packs.IsCustomPackEnabled(), false);
		if(mpTxtCustomPackPath) mpTxtCustomPackPath->SetText(packs.GetCustomPackDir());
		if(mpChkHideIncompat) mpChkHideIncompat->SetChecked(packs.GetHideIncompatibleEntities(), false);
	}

	if(mpChkAutosaveEnable)
		mpChkAutosaveEnable->SetChecked(mpApp->GetAutosaveEnabled(), false);
	if(mpCmbAutosaveInterval)
	{
		int lCur = mpApp->GetAutosaveIntervalMin();
		int lIdx = 3; // 5 min default
		for(int i = 0; i < kAutosaveIntervalCount; ++i)
			if(kAutosaveIntervals[i] == lCur) { lIdx = i; break; }
		mpCmbAutosaveInterval->SetSelectedItem(lIdx, false, false);
	}
	if(mpCmbAutosaveMaxBackups)
	{
		int lCur = mpApp->GetAutosaveMaxBackups();
		int lIdx = 1; // 5 default
		for(int i = 0; i < kAutosaveMaxCountNum; ++i)
			if(kAutosaveMaxCounts[i] == lCur) { lIdx = i; break; }
		mpCmbAutosaveMaxBackups->SetSelectedItem(lIdx, false, false);
	}
	if(mpCmbAutosaveMode)
		mpCmbAutosaveMode->SetSelectedItem(mpApp->GetAutosaveMode() == 1 ? 1 : 0, false, false);
	if(mpCmbAutosaveLocation)
		mpCmbAutosaveLocation->SetSelectedItem(cMath::Clamp(mpApp->GetAutosaveLocationMode(), 0, 2), false, false);
	if(mpTxtAutosaveCustomDir)
		mpTxtAutosaveCustomDir->SetText(mpApp->GetAutosaveCustomDir());
	if(mpChkAutosaveNotify)
		mpChkAutosaveNotify->SetChecked(mpApp->GetAutosaveNotify(), false);

	{
		cToolhubUiSounds& uis = cToolhubUiSounds::Get();
		if(mpChkUiSoundsEnable) mpChkUiSoundsEnable->SetChecked(uis.IsEnabled(), false);
		if(mpTxtUiSoundsVol) mpTxtUiSoundsVol->SetNumericValue(floorf(uis.GetVolume() * 100.0f + 0.5f));
		for(int i = 0; i < eGuiUiSound_LastEnum; ++i)
		{
			if(mvTxtUiSoundFile[i])
				mvTxtUiSoundFile[i]->SetText(cString::To16Char(uis.GetSoundFile((eGuiUiSound)i)));
			if(mvTxtUiSoundVol[i])
				mvTxtUiSoundVol[i]->SetNumericValue(floorf(uis.GetSoundVolume((eGuiUiSound)i) * 100.0f + 0.5f));
		}
	}

	mbSyncing = false;

	UpdateThemeVisuals();
	UpdateFontPreview();
	UpdateAssetPackStatusUI();
	UpdateAutosaveStatusUI();
	UpdateUiSoundsUI();
	RebuildKeybindList();
	SwitchTab(mlActiveTab);
}

//--------------------------------------------------------------------

void cToolhubSettingsWindow::UpdateThemeVisuals()
{
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();

	if(mpTabBarFrame)       mpTabBarFrame->SetBackGroundColor(pal.mHeaderBar);
	for(int i = 0; i < 6; ++i)
		if(mpTabPages[i])   mpTabPages[i]->SetBackGroundColor(pal.mPanelSurface);

	if(mpLblSecUiSounds)      mpLblSecUiSounds->SetDefaultFontColor(pal.mAccent);
	if(mpDivUiSounds)         mpDivUiSounds->SetBackGroundColor(pal.mBorderSubtle);
	if(mpLblUiSoundsHint)     mpLblUiSoundsHint->SetDefaultFontColor(pal.mTextMuted);
	if(mpLblSecUiSoundEvents) mpLblSecUiSoundEvents->SetDefaultFontColor(pal.mAccent);
	if(mpDivUiSoundEvents)    mpDivUiSoundEvents->SetBackGroundColor(pal.mBorderSubtle);

	if(mpLblSecAutosave)    mpLblSecAutosave->SetDefaultFontColor(pal.mAccent);
	if(mpDivAutosave)       mpDivAutosave->SetBackGroundColor(pal.mBorderSubtle);
	if(mpLblAutosaveModeHint) mpLblAutosaveModeHint->SetDefaultFontColor(pal.mTextMuted);
	if(mpLblSecRecovery)    mpLblSecRecovery->SetDefaultFontColor(pal.mAccent);
	if(mpDivRecovery)       mpDivRecovery->SetBackGroundColor(pal.mBorderSubtle);
	if(mpAutosaveStatusFrame) mpAutosaveStatusFrame->SetBackGroundColor(pal.mInputWell);
	if(mpLblAutosaveStatus) mpLblAutosaveStatus->SetDefaultFontColor(pal.mTextPrimary);
	if(mpLblAutosaveDir)    mpLblAutosaveDir->SetDefaultFontColor(pal.mTextMuted);

	if(mpLblSecKeybinds)    mpLblSecKeybinds->SetDefaultFontColor(pal.mAccent);
	if(mpDivKeybinds)       mpDivKeybinds->SetBackGroundColor(pal.mBorderSubtle);
	if(mpKeyCaptureFrame)   mpKeyCaptureFrame->SetBackGroundColor(pal.mInputWell);
	if(mpLblKeySelTitle)    mpLblKeySelTitle->SetDefaultFontColor(pal.mTextPrimary);
	if(mpLblKeySelInfo)     mpLblKeySelInfo->SetDefaultFontColor(pal.mTextMuted);

	if(mpLblSecDisplay)     mpLblSecDisplay->SetDefaultFontColor(pal.mAccent);
	if(mpDivDisplay)        mpDivDisplay->SetBackGroundColor(pal.mBorderSubtle);
	if(mpLblScaleHint)      mpLblScaleHint->SetDefaultFontColor(pal.mTextMuted);
	if(mpLblPerfHint)       mpLblPerfHint->SetDefaultFontColor(pal.mTextMuted);
	if(mpLblSecWorkflow)    mpLblSecWorkflow->SetDefaultFontColor(pal.mAccent);
	if(mpDivWorkflow)       mpDivWorkflow->SetBackGroundColor(pal.mBorderSubtle);

	if(mpLblSecAppearance)  mpLblSecAppearance->SetDefaultFontColor(pal.mAccent);
	if(mpDivAppearance)     mpDivAppearance->SetBackGroundColor(pal.mBorderSubtle);
	if(mpLblSwatchHint)     mpLblSwatchHint->SetDefaultFontColor(pal.mTextMuted);
	if(mpLblSecScript)      mpLblSecScript->SetDefaultFontColor(pal.mAccent);
	if(mpDivScript)         mpDivScript->SetBackGroundColor(pal.mBorderSubtle);
	if(mpLblSecPerf)        mpLblSecPerf->SetDefaultFontColor(pal.mAccent);
	if(mpDivPerf)           mpDivPerf->SetBackGroundColor(pal.mBorderSubtle);

	if(mpLblSecPacks)       mpLblSecPacks->SetDefaultFontColor(pal.mAccent);
	if(mpDivPacks)          mpDivPacks->SetBackGroundColor(pal.mBorderSubtle);
	if(mpLblSecCustomPack)  mpLblSecCustomPack->SetDefaultFontColor(pal.mAccent);
	if(mpDivCustomPack)     mpDivCustomPack->SetBackGroundColor(pal.mBorderSubtle);
	if(mpLblSecCompat)      mpLblSecCompat->SetDefaultFontColor(pal.mAccent);
	if(mpDivCompat)         mpDivCompat->SetBackGroundColor(pal.mBorderSubtle);
	if(mpPackInfoFrame)     mpPackInfoFrame->SetBackGroundColor(pal.mInputWell);
	if(mpLblPackInfo)       mpLblPackInfo->SetDefaultFontColor(pal.mTextMuted);

	if(mpDivFooter)         mpDivFooter->SetBackGroundColor(pal.mBorderSubtle);

	int lCurThemeIdx = mpApp ? mpApp->GetThemeIndex() : cToolhubTheme::GetActiveThemeIndex();
	for(int i = 0; i < 6; ++i)
	{
		if(mvSwatches[i])
			mvSwatches[i]->SetBackGroundColor(cToolhubTheme::GetThemeSlotColorByIndex(lCurThemeIdx, (eToolhubCustomSlot)i));
		if(mvSwatchLabels[i])
			mvSwatchLabels[i]->SetDefaultFontColor(pal.mTextMuted);
	}

	if(mpPreviewFrame) mpPreviewFrame->SetBackGroundColor(pal.mCodeBG);
	UpdateAssetPackStatusUI();
	UpdateAutosaveStatusUI();
}

void cToolhubSettingsWindow::UpdateAutosaveStatusUI()
{
	if(mpApp == NULL) return;
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	bool bEnabled = mpApp->GetAutosaveEnabled();

	if(mpCmbAutosaveInterval)   mpCmbAutosaveInterval->SetEnabled(bEnabled);
	if(mpCmbAutosaveMode)       mpCmbAutosaveMode->SetEnabled(bEnabled);
	if(mpCmbAutosaveMaxBackups) mpCmbAutosaveMaxBackups->SetEnabled(bEnabled);
	if(mpCmbAutosaveLocation)   mpCmbAutosaveLocation->SetEnabled(bEnabled);
	bool bCustomDir = bEnabled && (mpApp->GetAutosaveLocationMode() == 2);
	if(mpTxtAutosaveCustomDir)    mpTxtAutosaveCustomDir->SetEnabled(bCustomDir);
	if(mpBtnAutosaveCustomBrowse) mpBtnAutosaveCustomBrowse->SetEnabled(bCustomDir);
	if(mpChkAutosaveNotify)     mpChkAutosaveNotify->SetEnabled(bEnabled);

	if(mpLblAutosaveModeHint)
	{
		if(mpApp->GetAutosaveMode() == 0)
			mpLblAutosaveModeHint->SetText(_W("Never overwrites your real file; keeps rotating recovery copies safely."));
		else
			mpLblAutosaveModeHint->SetText(_W("Updates saved files directly + keeps backups (vanilla assets stay protected)."));
	}

	if(mpLblAutosaveStatus)
	{
		mpLblAutosaveStatus->SetText(mpApp->GetAutosaveStatusSummary());
		cColor colOk = pal.mbLightMode ? cColor(0.08f, 0.50f, 0.24f, 1.0f) : cColor(0.24f, 0.84f, 0.52f, 1.0f);
		mpLblAutosaveStatus->SetDefaultFontColor(bEnabled ? colOk : pal.mTextMuted);
	}
	if(mpLblAutosaveDir)
	{
		int lLoc = mpApp->GetAutosaveLocationMode();
		bool bUseCustom = (lLoc == 2 && !mpApp->GetAutosaveCustomDir().empty());
		tWString sDir = bUseCustom ? mpApp->GetAutosaveCustomDir() : mpApp->GetAutosaveDir();
		if(sDir.size() > 62) sDir = _W("...") + sDir.substr(sDir.size() - 59);
		if(lLoc == 0)
			mpLblAutosaveDir->SetText(_W("Next to file (_autosave/), untitled -> ") + sDir);
		else if(bUseCustom)
			mpLblAutosaveDir->SetText(_W("Custom folder: ") + sDir);
		else
			mpLblAutosaveDir->SetText(_W("Central folder: ") + sDir);
	}
}

void cToolhubSettingsWindow::UpdateUiSoundsUI()
{
	cToolhubUiSounds& uis = cToolhubUiSounds::Get();
	bool bEn = uis.IsEnabled();
	if(mpTxtUiSoundsVol) mpTxtUiSoundsVol->SetEnabled(bEn);
	for(int i = 0; i < eGuiUiSound_LastEnum; ++i)
	{
		if(mvTxtUiSoundFile[i]) mvTxtUiSoundFile[i]->SetEnabled(bEn);
		if(mvTxtUiSoundVol[i]) mvTxtUiSoundVol[i]->SetEnabled(bEn);
		if(mvBtnUiSoundBrowse[i]) mvBtnUiSoundBrowse[i]->SetEnabled(bEn);
		if(mvBtnUiSoundReset[i]) mvBtnUiSoundReset[i]->SetEnabled(bEn);
		if(mvBtnUiSoundPlay[i])
		{
			bool bPlaying = uis.IsPreviewPlaying((eGuiUiSound)i);
			mvBtnUiSoundPlay[i]->SetText(bPlaying ? _W("Stop") : _W("Play"));
			mvBtnUiSoundPlay[i]->SetAccentColor(bPlaying ? cColor(0.92f, 0.34f, 0.34f, 1.0f) : cColor(0, 0, 0, 0));
		}
	}
}

void cToolhubSettingsWindow::UpdateAssetPackStatusUI()
{
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	cColor colOk = pal.mbLightMode ? cColor(0.08f, 0.50f, 0.24f, 1.0f) : cColor(0.24f, 0.78f, 0.46f, 1.0f);
	cColor colWarn = pal.mbLightMode ? cColor(0.74f, 0.40f, 0.06f, 1.0f) : cColor(0.92f, 0.65f, 0.22f, 1.0f);
	cEditorAssetPacks& packs = cEditorAssetPacks::Get();

	if(mpLblAmfpStatus)
	{
		if(packs.IsAmfpActive())
		{
			tWString sMsg = _W("Status: Active & mounted in Level Editor");
			if(packs.HasConvertedEntities())
				sMsg += _W(" (+ [AMFP Converted] entities ready!)");
			mpLblAmfpStatus->SetText(sMsg);
			mpLblAmfpStatus->SetDefaultFontColor(colOk);
		}
		else if(packs.IsAmfpEnabled())
		{
			mpLblAmfpStatus->SetText(_W("Status: Enabled, but folder not found - click Auto or Browse"));
			mpLblAmfpStatus->SetDefaultFontColor(colWarn);
		}
		else if(!packs.GetAmfpDir().empty())
		{
			mpLblAmfpStatus->SetText(_W("Status: Configured (currently unchecked / hidden)"));
			mpLblAmfpStatus->SetDefaultFontColor(pal.mTextMuted);
		}
		else
		{
			mpLblAmfpStatus->SetText(_W("Status: Not configured - click Auto to scan Steam / GOG / Heroic"));
			mpLblAmfpStatus->SetDefaultFontColor(pal.mTextMuted);
		}
	}

	if(mpBtnConvertAmfp) mpBtnConvertAmfp->SetEnabled(packs.IsAmfpActive());
	if(mpBtnScanAmfp)    mpBtnScanAmfp->SetEnabled(packs.IsAmfpActive());
	if(mpBtnClearConverted) mpBtnClearConverted->SetEnabled(packs.HasConvertedEntities());

	if(mpLblCustomPackStatus)
	{
		if(packs.IsCustomPackActive())
		{
			mpLblCustomPackStatus->SetText(_W("Status: Active & mounted under [Pack] filter"));
			mpLblCustomPackStatus->SetDefaultFontColor(colOk);
		}
		else if(packs.IsCustomPackEnabled())
		{
			mpLblCustomPackStatus->SetText(_W("Status: Enabled, but path missing static_objects/ or entities/"));
			mpLblCustomPackStatus->SetDefaultFontColor(colWarn);
		}
		else
		{
			mpLblCustomPackStatus->SetText(_W("Status: Optional - mount Justine or any community asset pack"));
			mpLblCustomPackStatus->SetDefaultFontColor(pal.mTextMuted);
		}
	}
}

void cToolhubSettingsWindow::UpdateFontPreview()
{
	if(mpApp == NULL || mpLblPreview1 == NULL || mpLblPreview2 == NULL) return;

	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	cFontManager* pFontMgr = mpApp->GetEngine()->GetResources()->GetFontManager();
	iFontData* pFont = pFontMgr ? pFontMgr->CreateFontData(mpApp->GetScriptFontFile()) : NULL;

	float fPrevSize = cMath::Clamp(mpApp->GetScriptFontSize(), 11.0f, 15.0f);
	if(pFont)
	{
		mpLblPreview1->SetDefaultFontType(pFont);
		mpLblPreview2->SetDefaultFontType(pFont);
	}
	mpLblPreview1->SetDefaultFontSize(cVector2f(fPrevSize, fPrevSize));
	mpLblPreview2->SetDefaultFontSize(cVector2f(fPrevSize, fPrevSize));
	float fCodeLum = pal.mCodeBG.r * 0.299f + pal.mCodeBG.g * 0.587f + pal.mCodeBG.b * 0.114f;
	bool bLightCode = (fCodeLum > 0.52f);
	mpLblPreview1->SetDefaultFontColor(bLightCode ? cColor(0.098f, 0.345f, 0.800f, 1.0f) : cColor(0.376f, 0.647f, 0.980f, 1.0f));
	mpLblPreview2->SetDefaultFontColor(bLightCode ? cColor(0.086f, 0.518f, 0.247f, 1.0f) : cColor(0.525f, 0.937f, 0.675f, 1.0f));
}

//--------------------------------------------------------------------
// Callbacks
//--------------------------------------------------------------------

bool cToolhubSettingsWindow::Window_Close(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpApp) mpApp->RequestCloseSettings();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, Window_Close);

bool cToolhubSettingsWindow::TabButton_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == NULL) return true;
	SwitchTab(apWidget->GetUserValue());
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, TabButton_Pressed);

bool cToolhubSettingsWindow::ModeButton_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing || mpApp == NULL) return true;
	int lMode = apWidget->GetUserValue();
	if(lMode == 0)
	{
		if(cToolhubTheme::GetActivePalette().mbLightMode)
			mpApp->SetTheme(eToolhubTheme_ObsidianDark);
		else
			RefreshFromApp();
	}
	else
	{
		if(!cToolhubTheme::GetActivePalette().mbLightMode)
			mpApp->SetTheme(eToolhubTheme_StudioLight);
		else
			RefreshFromApp();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, ModeButton_Pressed);

bool cToolhubSettingsWindow::ThemeCombo_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing || mpApp == NULL) return true;
	int lIdx = aData.mlVal;
	if(lIdx >= 0 && lIdx < cToolhubTheme::GetTotalThemeCount())
	{
		mpApp->SetThemeIndex(lIdx);
		if(mpTxtThemeName && lIdx >= cToolhubTheme::GetBuiltInThemeCount())
		{
			mpTxtThemeName->SetText(cToolhubTheme::GetThemePaletteByIndex(lIdx).msDisplayName);
		}
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, ThemeCombo_Changed);

bool cToolhubSettingsWindow::ScaleCombo_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing || mpApp == NULL) return true;
	mpApp->RequestUiScaleByIndex(aData.mlVal);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, ScaleCombo_Changed);

bool cToolhubSettingsWindow::ScriptFontCombo_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing || mpApp == NULL) return true;
	int lIdx = aData.mlVal;
	if(lIdx >= 0 && lIdx < cToolhubTheme::GetScriptFontCount())
	{
		mpApp->SetScriptFontFile(cToolhubTheme::GetScriptFontFile(lIdx));
		UpdateFontPreview();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, ScriptFontCombo_Changed);

bool cToolhubSettingsWindow::ScriptFontSizeCombo_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing || mpApp == NULL) return true;
	int lSize = kMinFontSize + aData.mlVal;
	mpApp->SetScriptFontSize((float)lSize);
	UpdateFontPreview();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, ScriptFontSizeCombo_Changed);

bool cToolhubSettingsWindow::ScriptTabSizeCombo_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing || mpApp == NULL) return true;
	mpApp->SetScriptTabSize(aData.mlVal == 0 ? 2 : 4);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, ScriptTabSizeCombo_Changed);

bool cToolhubSettingsWindow::LineNumbers_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing || mpApp == NULL) return true;
	mpApp->SetScriptShowLineNumbers(mpChkLineNumbers->IsChecked());
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, LineNumbers_Changed);

bool cToolhubSettingsWindow::AutoSync_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing || mpApp == NULL) return true;
	mpApp->SetScriptAutoSyncMap(mpChkAutoSync->IsChecked());
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, AutoSync_Changed);

bool cToolhubSettingsWindow::MaxFPSCombo_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing || mpApp == NULL) return true;
	int lIdx = aData.mlVal;
	if(lIdx >= 0 && lIdx < kFpsPresetCount)
	{
		mpApp->SetMaxFPS(kFpsPresets[lIdx]);
		if(kFpsPresets[lIdx] > 0)
			SetFooterStatus(_W("FPS cap set to ") + cString::ToStringW(kFpsPresets[lIdx]) + _W(" FPS"));
		else
			SetFooterStatus(_W("FPS cap set to Unlimited"));
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, MaxFPSCombo_Changed);

bool cToolhubSettingsWindow::Vsync_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing || mpApp == NULL) return true;
	bool bOn = mpChkVsync->IsChecked();
	mpApp->SetVsync(bOn);
	SetFooterStatus(bOn ? _W("VSync enabled") : _W("VSync disabled"));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, Vsync_Changed);

bool cToolhubSettingsWindow::DevResCombo_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing || mpApp == NULL) return true;
	int lIdx = aData.mlVal;
	if(lIdx >= 0 && lIdx < kDevResPresetCount)
	{
		mpApp->SetDevModeResolution(kDevResPresets[lIdx].mlW, kDevResPresets[lIdx].mlH);
		SetFooterStatus(_W("Dev Mode resolution: ") + tWString(kDevResPresets[lIdx].mpLabel));
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, DevResCombo_Changed);

bool cToolhubSettingsWindow::AutosaveEnable_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing || mpApp == NULL) return true;
	bool bOn = mpChkAutosaveEnable->IsChecked();
	mpApp->SetAutosaveEnabled(bOn);
	mpApp->SavePreferencesNow();
	UpdateAutosaveStatusUI();
	SetFooterStatus(bOn ? _W("Autosave enabled") : _W("Autosave paused"));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, AutosaveEnable_Changed);

bool cToolhubSettingsWindow::AutosaveInterval_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing || mpApp == NULL) return true;
	int lIdx = aData.mlVal;
	if(lIdx >= 0 && lIdx < kAutosaveIntervalCount)
	{
		mpApp->SetAutosaveIntervalMin(kAutosaveIntervals[lIdx]);
		mpApp->SavePreferencesNow();
		UpdateAutosaveStatusUI();
		SetFooterStatus(_W("Autosave interval: ") + cString::ToStringW(kAutosaveIntervals[lIdx]) + _W(" min"));
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, AutosaveInterval_Changed);

bool cToolhubSettingsWindow::AutosaveMode_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing || mpApp == NULL) return true;
	mpApp->SetAutosaveMode(aData.mlVal == 1 ? 1 : 0);
	mpApp->SavePreferencesNow();
	UpdateAutosaveStatusUI();
	SetFooterStatus(aData.mlVal == 1 ? _W("Mode: Save Active File + Backups") : _W("Mode: Safe Recovery Backups Only"));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, AutosaveMode_Changed);

bool cToolhubSettingsWindow::AutosaveMaxBackups_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing || mpApp == NULL) return true;
	int lIdx = aData.mlVal;
	if(lIdx >= 0 && lIdx < kAutosaveMaxCountNum)
	{
		mpApp->SetAutosaveMaxBackups(kAutosaveMaxCounts[lIdx]);
		mpApp->SavePreferencesNow();
		SetFooterStatus(_W("Keeping up to ") + cString::ToStringW(kAutosaveMaxCounts[lIdx]) + _W(" backups per file"));
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, AutosaveMaxBackups_Changed);

bool cToolhubSettingsWindow::AutosaveLocation_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing || mpApp == NULL) return true;
	int lMode = cMath::Clamp((int)aData.mlVal, 0, 2);
	mpApp->SetAutosaveLocationMode(lMode);
	mpApp->SavePreferencesNow();
	UpdateAutosaveStatusUI();
	if(lMode == 0) SetFooterStatus(_W("Backups saved to _autosave/ next to file"));
	else if(lMode == 1) SetFooterStatus(_W("Backups saved to central Toolhub folder"));
	else SetFooterStatus(_W("Backups saved to custom folder"));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, AutosaveLocation_Changed);

bool cToolhubSettingsWindow::AutosaveCustomDir_Commit(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing || mpApp == NULL || mpTxtAutosaveCustomDir == NULL) return true;
	mpApp->SetAutosaveCustomDir(mpTxtAutosaveCustomDir->GetText());
	mpApp->SavePreferencesNow();
	UpdateAutosaveStatusUI();
	SetFooterStatus(_W("Custom autosave folder updated"));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, AutosaveCustomDir_Commit);

bool cToolhubSettingsWindow::AutosaveCustomBrowse_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpSet == NULL || mpApp == NULL) return true;
	mvPickerAutosaveDir.clear();
	tWString sStart = !mpApp->GetAutosaveCustomDir().empty() ? mpApp->GetAutosaveCustomDir() : mpApp->GetAutosaveDir();
	cGuiPopUpFilePicker* pPicker = mpSet->CreatePopUpLoadFilePicker(mvPickerAutosaveDir, false, sStart, true, this, kGuiCallback(AutosaveCustomBrowse_Callback));
	pPicker->AddCategory(_W("All Files"), _W("*.*"));
	pPicker->SetFolderSelectMode(true, _W("Select Autosave Folder"));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, AutosaveCustomBrowse_Pressed);

bool cToolhubSettingsWindow::AutosaveCustomBrowse_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal == 1 && !mvPickerAutosaveDir.empty() && mpApp)
	{
		tWString sPicked = mvPickerAutosaveDir.front();
		if(!cPlatform::FolderExists(sPicked))
			sPicked = cString::GetFilePathW(sPicked);
		mpApp->SetAutosaveCustomDir(sPicked);
		mpApp->SetAutosaveLocationMode(2);
		mpApp->SavePreferencesNow();
		RefreshFromApp();
		SetFooterStatus(_W("Custom autosave folder set!"));
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, AutosaveCustomBrowse_Callback);

bool cToolhubSettingsWindow::AutosaveNotify_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing || mpApp == NULL) return true;
	mpApp->SetAutosaveNotify(mpChkAutosaveNotify->IsChecked());
	mpApp->SavePreferencesNow();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, AutosaveNotify_Changed);

bool cToolhubSettingsWindow::AutosaveNow_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpApp == NULL) return true;
	int lSaved = mpApp->TriggerAutosaveNow(true);
	UpdateAutosaveStatusUI();
	if(lSaved > 0)
		SetFooterStatus(_W("Backed up ") + cString::ToStringW(lSaved) + (lSaved == 1 ? _W(" modified tab!") : _W(" modified tabs!")));
	else
		SetFooterStatus(_W("No unsaved changes to back up right now."));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, AutosaveNow_Pressed);

bool cToolhubSettingsWindow::AutosaveOpenDir_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpApp) mpApp->OpenAutosavesFolder();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, AutosaveOpenDir_Pressed);

bool cToolhubSettingsWindow::UiSoundEnable_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing || mpApp == NULL) return true;
	bool bOn = mpChkUiSoundsEnable->IsChecked();
	cToolhubUiSounds::Get().SetEnabled(bOn);
	mpApp->SavePreferencesNow();
	UpdateUiSoundsUI();
	SetFooterStatus(bOn ? _W("UI feedback sounds enabled") : _W("UI feedback sounds muted"));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, UiSoundEnable_Changed);

bool cToolhubSettingsWindow::UiSoundVol_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing || mpApp == NULL || mpTxtUiSoundsVol == NULL) return true;
	float fPct = cMath::Clamp(mpTxtUiSoundsVol->GetNumericValue(), 0.0f, 100.0f);
	cToolhubUiSounds::Get().SetVolume(fPct / 100.0f);
	SetFooterStatus(_W("Master UI sound volume: ") + cString::ToStringW((int)(fPct + 0.5f)) + _W("% (saved on close)"));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, UiSoundVol_Changed);

bool cToolhubSettingsWindow::UiSoundItemVol_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing || apWidget == NULL) return true;
	int lIdx = apWidget->GetUserValue();
	if(lIdx >= 0 && lIdx < eGuiUiSound_LastEnum && mvTxtUiSoundVol[lIdx])
	{
		float fPct = cMath::Clamp(mvTxtUiSoundVol[lIdx]->GetNumericValue(), 0.0f, 100.0f);
		cToolhubUiSounds::Get().SetSoundVolume((eGuiUiSound)lIdx, fPct / 100.0f);
		SetFooterStatus(tWString(cToolhubUiSounds::GetSoundLabel((eGuiUiSound)lIdx)) + _W(" ") + cString::ToStringW((int)(fPct + 0.5f)) + _W("%"));
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, UiSoundItemVol_Changed);

bool cToolhubSettingsWindow::UiSoundPath_Commit(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing || mpApp == NULL || apWidget == NULL) return true;
	int lIdx = apWidget->GetUserValue();
	if(lIdx >= 0 && lIdx < eGuiUiSound_LastEnum && mvTxtUiSoundFile[lIdx])
	{
		cToolhubUiSounds::Get().SetSoundFile((eGuiUiSound)lIdx, cString::To8Char(mvTxtUiSoundFile[lIdx]->GetText()));
		mpApp->SavePreferencesNow();
		SetFooterStatus(_W("Updated custom UI sound"));
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, UiSoundPath_Commit);

bool cToolhubSettingsWindow::UiSoundBrowse_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpSet == NULL || apWidget == NULL) return true;
	mlBrowsingUiSoundIdx = apWidget->GetUserValue();
	mvPickerUiSoundFiles.clear();
	cGuiPopUpFilePicker* pPicker = mpSet->CreatePopUpLoadFilePicker(mvPickerUiSoundFiles, false, _W(""), false, this, kGuiCallback(UiSoundBrowse_Callback));
	pPicker->AddCategory(_W("Audio Files"), _W("*.wav"));
	pPicker->AddFilter(0, _W("*.ogg"));
	pPicker->AddFilter(0, _W("*.snt"));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, UiSoundBrowse_Pressed);

bool cToolhubSettingsWindow::UiSoundBrowse_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal == 1 && !mvPickerUiSoundFiles.empty() && mlBrowsingUiSoundIdx >= 0 && mlBrowsingUiSoundIdx < eGuiUiSound_LastEnum)
	{
		tWString sPicked = mvPickerUiSoundFiles.front();
		cToolhubUiSounds::Get().SetSoundFile((eGuiUiSound)mlBrowsingUiSoundIdx, cString::To8Char(sPicked));
		if(mvTxtUiSoundFile[mlBrowsingUiSoundIdx])
			mvTxtUiSoundFile[mlBrowsingUiSoundIdx]->SetText(sPicked);
		if(mpApp) mpApp->SavePreferencesNow();
		SetFooterStatus(_W("Custom UI sound assigned!"));
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, UiSoundBrowse_Callback);

bool cToolhubSettingsWindow::UiSoundPlay_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == NULL) return true;
	int lIdx = apWidget->GetUserValue();
	if(lIdx >= 0 && lIdx < eGuiUiSound_LastEnum)
	{
		cToolhubUiSounds& uis = cToolhubUiSounds::Get();
		if(uis.IsPreviewPlaying((eGuiUiSound)lIdx))
			uis.StopPreview();
		else
			uis.Play((eGuiUiSound)lIdx, true);
		UpdateUiSoundsUI();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, UiSoundPlay_Pressed);

bool cToolhubSettingsWindow::UiSoundReset_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == NULL) return true;
	int lIdx = apWidget->GetUserValue();
	if(lIdx >= 0 && lIdx < eGuiUiSound_LastEnum)
	{
		const char* sDef = cToolhubUiSounds::GetDefaultSoundFile((eGuiUiSound)lIdx);
		cToolhubUiSounds::Get().SetSoundFile((eGuiUiSound)lIdx, sDef);
		cToolhubUiSounds::Get().SetSoundVolume((eGuiUiSound)lIdx, 0.45f);
		if(mvTxtUiSoundFile[lIdx]) mvTxtUiSoundFile[lIdx]->SetText(cString::To16Char(sDef));
		if(mvTxtUiSoundVol[lIdx]) mvTxtUiSoundVol[lIdx]->SetNumericValue(45.0f);
		if(mpApp) mpApp->SavePreferencesNow();
		SetFooterStatus(_W("Reset UI sound & volume to default"));
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, UiSoundReset_Pressed);

bool cToolhubSettingsWindow::Swatch_MouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if((aData.mlVal & eGuiMouseButton_Left) == 0 || mpApp == NULL || mpSet == NULL)
		return false;

	int lSlot = apWidget->GetUserValue();
	if(lSlot < 0 || lSlot >= eToolhubCustomSlot_LastEnum)
		return false;

	mlEditingSlot = lSlot;
	mPickerColor = cToolhubTheme::GetThemeSlotColorByIndex(mpApp->GetThemeIndex(), (eToolhubCustomSlot)lSlot);
	mPickerColor.a = 1.0f;

	cVector2f vScreen = mpSet->GetVirtualSize();
	cVector3f vPopPos = mpWindow->GetGlobalPosition() + cVector3f(40.0f, 36.0f, 40.0f);
	vPopPos.x = cMath::Clamp(vPopPos.x, 8.0f, cMath::Max(8.0f, vScreen.x - 438.0f));
	vPopPos.y = cMath::Clamp(vPopPos.y, 8.0f, cMath::Max(8.0f, vScreen.y - 388.0f));
	mpSet->CreatePopUpColorPicker(&mPickerColor, vPopPos, this, kGuiCallback(SwatchPicker_Callback));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, Swatch_MouseDown);

bool cToolhubSettingsWindow::SwatchPicker_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpApp && mlEditingSlot >= 0 && mlEditingSlot < eToolhubCustomSlot_LastEnum)
	{
		mPickerColor.a = 1.0f;
		mpApp->SetCustomThemeSlotColor((eToolhubCustomSlot)mlEditingSlot, mPickerColor);
	}
	mlEditingSlot = -1;
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, SwatchPicker_Callback);

bool cToolhubSettingsWindow::SaveThemeButton_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpApp == NULL) return true;
	tWString sName = mpTxtThemeName ? mpTxtThemeName->GetText() : _W("My Theme");
	if(sName.empty()) sName = _W("My Theme");

	if(mpApp->SaveCurrentThemeAs(sName))
	{
		RebuildThemeCombo();
		SetFooterStatus(_W("Saved '") + sName + _W("'"));
	}
	else
	{
		SetFooterStatus(_W("Failed to save theme"), true);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, SaveThemeButton_Pressed);

bool cToolhubSettingsWindow::ExportThemeButton_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpApp == NULL || mpSet == NULL) return true;
	tWString sName = mpTxtThemeName ? mpTxtThemeName->GetText() : _W("MyTheme");
	tWString sClean;
	for(size_t i = 0; i < sName.size(); ++i)
	{
		wchar_t c = sName[i];
		if(c == L':' || c == L'/' || c == L'\\' || c == L'*' || c == L'?' || c == L'"' || c == L'<' || c == L'>' || c == L'|')
			sClean.push_back(L'_');
		else
			sClean.push_back(c);
	}
	if(sClean.empty()) sClean = _W("MyTheme");
	if(cString::ToLowerCaseW(cString::GetFileExtW(sClean)) == _W("ththeme"))
		msPickerExportFile = sClean;
	else
		msPickerExportFile = sClean + _W(".ththeme");

	tWString sStartDir = mpApp->GetThemesDir();
	if(!cPlatform::FolderExists(sStartDir))
		cPlatform::CreateFolder(sStartDir);

	mpSet->CreatePopUpSaveFilePicker(msPickerExportFile, _W("Toolhub Themes"), _W("*.ththeme"), sStartDir, false, this, kGuiCallback(ExportPicker_Callback));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, ExportThemeButton_Pressed);

bool cToolhubSettingsWindow::ImportThemeButton_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpApp == NULL || mpSet == NULL) return true;
	mvPickerImportFiles.clear();

	tWString sStartDir = mpApp->GetThemesDir();
	if(!cPlatform::FolderExists(sStartDir))
		cPlatform::CreateFolder(sStartDir);

	cGuiPopUpFilePicker* pPicker = mpSet->CreatePopUpLoadFilePicker(mvPickerImportFiles, false, sStartDir, false, this, kGuiCallback(ImportPicker_Callback));
	pPicker->AddCategory(_W("Toolhub Themes"), _W("*.ththeme"));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, ImportThemeButton_Pressed);

bool cToolhubSettingsWindow::ExportPicker_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal == 1 && mpApp && !msPickerExportFile.empty())
	{
		tWString sName = mpTxtThemeName ? mpTxtThemeName->GetText() : _W("");
		if(mpApp->ExportCurrentTheme(msPickerExportFile, sName))
			SetFooterStatus(_W("Exported ") + cString::GetFileNameW(msPickerExportFile));
		else
			SetFooterStatus(_W("Export failed"), true);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, ExportPicker_Callback);

bool cToolhubSettingsWindow::ImportPicker_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal == 1 && mpApp && !mvPickerImportFiles.empty())
	{
		tWString sImportedName;
		if(mpApp->ImportThemeFile(mvPickerImportFiles.front(), &sImportedName))
		{
			RebuildThemeCombo();
			if(mpTxtThemeName && !sImportedName.empty())
				mpTxtThemeName->SetText(sImportedName);
			SetFooterStatus(_W("Imported '") + sImportedName + _W("'"));
		}
		else
		{
			SetFooterStatus(_W("Invalid .ththeme file"), true);
		}
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, ImportPicker_Callback);

bool cToolhubSettingsWindow::ResetButton_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpApp)
	{
		mpApp->ResetPreferencesToDefaults();
		RefreshFromApp();
		SetFooterStatus(_W("Restored default settings"));
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, ResetButton_Pressed);

bool cToolhubSettingsWindow::CloseButton_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpApp) mpApp->RequestCloseSettings();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, CloseButton_Pressed);

//--------------------------------------------------------------------
// Asset Packs (AMFP / Custom) Callbacks
//--------------------------------------------------------------------

static tWString ResolvePickedPackRoot(const tWString& asPickedPath)
{
	tWString sPath = cString::ReplaceCharToW(asPickedPath, _W("\\"), _W("/"));
	if(cPlatform::FileExists(sPath))
		sPath = cString::GetFilePathW(sPath);
	// Check if user picked inside a subfolder like static_objects/ or game/
	if(!cEditorAssetPacks::IsValidAssetPackRoot(sPath))
	{
		tWString sNested = cString::AddSlashAtEndW(sPath) + _W("game/");
		if(cEditorAssetPacks::IsValidAssetPackRoot(sNested))
			return sNested;
		tWString sTrim = sPath;
		while(sTrim.size() > 1 && sTrim[sTrim.size() - 1] == _W('/')) sTrim.erase(sTrim.size() - 1);
		tWString sParent = cString::GetFilePathW(sTrim);
		if(cEditorAssetPacks::IsValidAssetPackRoot(sParent))
			return cString::AddSlashAtEndW(sParent);
	}
	return cString::AddSlashAtEndW(sPath);
}

bool cToolhubSettingsWindow::AmfpEnable_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing || mpApp == NULL) return true;
	cEditorAssetPacks& packs = cEditorAssetPacks::Get();
	bool bEn = mpChkAmfpEnable ? mpChkAmfpEnable->IsChecked() : false;
	packs.SetAmfpEnabled(bEn);
	if(bEn && packs.GetAmfpDir().empty())
	{
		tWString sAuto = cEditorAssetPacks::AutoDetectAmfpPath(packs.GetTddWorkingDir());
		if(!sAuto.empty())
		{
			packs.SetAmfpDir(sAuto);
			if(mpTxtAmfpPath) mpTxtAmfpPath->SetText(sAuto);
		}
	}
	mpApp->ApplyAssetPacksLive();
	UpdateAssetPackStatusUI();
	if(bEn && packs.IsAmfpActive())
		SetFooterStatus(_W("AMFP assets enabled & loaded!"));
	else if(bEn)
		SetFooterStatus(_W("Set a valid AMFP folder path"), true);
	else
		SetFooterStatus(_W("AMFP assets hidden"));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, AmfpEnable_Changed);

bool cToolhubSettingsWindow::AmfpPath_Commit(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing || mpApp == NULL || mpTxtAmfpPath == NULL) return true;
	tWString sDir = ResolvePickedPackRoot(mpTxtAmfpPath->GetText());
	cEditorAssetPacks& packs = cEditorAssetPacks::Get();
	packs.SetAmfpDir(sDir);
	if(cEditorAssetPacks::IsValidAssetPackRoot(sDir, packs.GetTddWorkingDir()))
	{
		packs.SetAmfpEnabled(true);
		mbSyncing = true;
		mpTxtAmfpPath->SetText(packs.GetAmfpDir());
		if(mpChkAmfpEnable) mpChkAmfpEnable->SetChecked(true, false);
		mbSyncing = false;
		mpApp->ApplyAssetPacksLive();
		UpdateAssetPackStatusUI();
		SetFooterStatus(_W("AMFP linked & browsers refreshed!"));
	}
	else
	{
		UpdateAssetPackStatusUI();
		SetFooterStatus(_W("Folder missing static_objects/ or entities/"), true);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, AmfpPath_Commit);

bool cToolhubSettingsWindow::AmfpAutoDetect_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpApp == NULL) return true;
	cEditorAssetPacks& packs = cEditorAssetPacks::Get();
	tWString sFound = cEditorAssetPacks::AutoDetectAmfpPath(packs.GetTddWorkingDir());
	if(!sFound.empty())
	{
		packs.SetAmfpDir(sFound);
		packs.SetAmfpEnabled(true);
		mbSyncing = true;
		if(mpTxtAmfpPath) mpTxtAmfpPath->SetText(packs.GetAmfpDir());
		if(mpChkAmfpEnable) mpChkAmfpEnable->SetChecked(true, false);
		mbSyncing = false;
		mpApp->ApplyAssetPacksLive();
		UpdateAssetPackStatusUI();
		SetFooterStatus(_W("Auto-detected AMFP & refreshed browsers!"));
	}
	else
	{
		UpdateAssetPackStatusUI();
		SetFooterStatus(_W("AMFP not found automatically - click Browse"), true);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, AmfpAutoDetect_Pressed);

bool cToolhubSettingsWindow::AmfpBrowse_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpSet == NULL) return true;
	mvPickerPackFiles.clear();
	tWString sStart = cEditorAssetPacks::Get().GetAmfpDir();
	if(sStart.empty() || !cPlatform::FolderExists(sStart))
		sStart = cEditorAssetPacks::Get().GetTddWorkingDir();
	cGuiPopUpFilePicker* pPicker = mpSet->CreatePopUpLoadFilePicker(mvPickerPackFiles, true, sStart, false, this, kGuiCallback(AmfpBrowse_Callback));
	if(pPicker)
		pPicker->AddCategory(_W("AMFP Config (resources.cfg)"), _W("*.cfg"));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, AmfpBrowse_Pressed);

bool cToolhubSettingsWindow::AmfpBrowse_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal == 1 && !mvPickerPackFiles.empty() && mpApp)
	{
		tWString sRoot = ResolvePickedPackRoot(mvPickerPackFiles.front());
		cEditorAssetPacks& packs = cEditorAssetPacks::Get();
		if(cEditorAssetPacks::IsValidAssetPackRoot(sRoot, packs.GetTddWorkingDir()))
		{
			packs.SetAmfpDir(sRoot);
			packs.SetAmfpEnabled(true);
			mbSyncing = true;
			if(mpTxtAmfpPath) mpTxtAmfpPath->SetText(packs.GetAmfpDir());
			if(mpChkAmfpEnable) mpChkAmfpEnable->SetChecked(true, false);
			mbSyncing = false;
			mpApp->ApplyAssetPacksLive();
			UpdateAssetPackStatusUI();
			SetFooterStatus(_W("AMFP linked & browsers refreshed!"));
		}
		else
		{
			UpdateAssetPackStatusUI();
			SetFooterStatus(_W("Pick resources.cfg inside AMFP game folder"), true);
		}
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, AmfpBrowse_Callback);

bool cToolhubSettingsWindow::CustomPackEnable_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing || mpApp == NULL) return true;
	cEditorAssetPacks& packs = cEditorAssetPacks::Get();
	bool bEn = mpChkCustomPackEnable ? mpChkCustomPackEnable->IsChecked() : false;
	packs.SetCustomPackEnabled(bEn);
	mpApp->ApplyAssetPacksLive();
	UpdateAssetPackStatusUI();
	SetFooterStatus(bEn && packs.IsCustomPackActive() ? _W("Extra Pack enabled!") : _W("Extra Pack updated"));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, CustomPackEnable_Changed);

bool cToolhubSettingsWindow::CustomPackPath_Commit(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing || mpApp == NULL || mpTxtCustomPackPath == NULL) return true;
	tWString sDir = ResolvePickedPackRoot(mpTxtCustomPackPath->GetText());
	cEditorAssetPacks& packs = cEditorAssetPacks::Get();
	packs.SetCustomPackDir(sDir);
	if(cEditorAssetPacks::IsValidAssetPackRoot(sDir, packs.GetTddWorkingDir()))
	{
		packs.SetCustomPackEnabled(true);
		mbSyncing = true;
		mpTxtCustomPackPath->SetText(packs.GetCustomPackDir());
		if(mpChkCustomPackEnable) mpChkCustomPackEnable->SetChecked(true, false);
		mbSyncing = false;
		mpApp->ApplyAssetPacksLive();
		UpdateAssetPackStatusUI();
		SetFooterStatus(_W("Extra Pack linked & refreshed!"));
	}
	else
	{
		UpdateAssetPackStatusUI();
		SetFooterStatus(_W("Invalid asset pack folder"), true);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, CustomPackPath_Commit);

bool cToolhubSettingsWindow::CustomPackBrowse_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpSet == NULL) return true;
	mvPickerPackFiles.clear();
	tWString sStart = cEditorAssetPacks::Get().GetCustomPackDir();
	if(sStart.empty() || !cPlatform::FolderExists(sStart))
		sStart = cEditorAssetPacks::Get().GetTddWorkingDir();
	mpSet->CreatePopUpLoadFilePicker(mvPickerPackFiles, true, sStart, false, this, kGuiCallback(CustomPackBrowse_Callback));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, CustomPackBrowse_Pressed);

bool cToolhubSettingsWindow::CustomPackBrowse_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal == 1 && !mvPickerPackFiles.empty() && mpApp)
	{
		tWString sRoot = ResolvePickedPackRoot(mvPickerPackFiles.front());
		cEditorAssetPacks& packs = cEditorAssetPacks::Get();
		if(cEditorAssetPacks::IsValidAssetPackRoot(sRoot, packs.GetTddWorkingDir()))
		{
			packs.SetCustomPackDir(sRoot);
			packs.SetCustomPackEnabled(true);
			mbSyncing = true;
			if(mpTxtCustomPackPath) mpTxtCustomPackPath->SetText(packs.GetCustomPackDir());
			if(mpChkCustomPackEnable) mpChkCustomPackEnable->SetChecked(true, false);
			mbSyncing = false;
			mpApp->ApplyAssetPacksLive();
			UpdateAssetPackStatusUI();
			SetFooterStatus(_W("Extra Pack linked & refreshed!"));
		}
		else
		{
			UpdateAssetPackStatusUI();
			SetFooterStatus(_W("Folder missing static_objects/ or entities/"), true);
		}
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, CustomPackBrowse_Callback);

bool cToolhubSettingsWindow::HideIncompat_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing || mpApp == NULL) return true;
	bool bHide = mpChkHideIncompat ? mpChkHideIncompat->IsChecked() : true;
	cEditorAssetPacks::Get().SetHideIncompatibleEntities(bHide);
	mpApp->ApplyAssetPacksLive();
	SetFooterStatus(bHide ? _W("Hiding raw AMFP-only entity classes") : _W("Showing all raw AMFP entities"));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, HideIncompat_Changed);

bool cToolhubSettingsWindow::ConvertAmfp_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpApp == NULL) return true;
	cEditorAssetPacks& packs = cEditorAssetPacks::Get();
	if(!packs.IsAmfpActive())
	{
		SetFooterStatus(_W("Enable a valid AMFP folder first"), true);
		return true;
	}

	iEditorBase* pLvlEd = mpApp->GetOrInitLevelEditor();
	sAmfpConvertReport rep;
	if(packs.ConvertIncompatibleAmfpEntities(pLvlEd, rep))
	{
		mpApp->ApplyAssetPacksLive();
		UpdateAssetPackStatusUI();
		if(mpLblPackInfo)
		{
			mpLblPackInfo->SetText(rep.msSummary + _W("\nConverted entities now appear under [AMFP Converted] in the Entity Browser and bundle automatically via 'Bundle AMFP'!"));
		}
		SetFooterStatus(rep.msSummary);
	}
	else
	{
		SetFooterStatus(rep.msSummary.empty() ? _W("Conversion failed") : rep.msSummary, true);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, ConvertAmfp_Pressed);

bool cToolhubSettingsWindow::ScanAmfp_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpApp == NULL) return true;
	cEditorAssetPacks& packs = cEditorAssetPacks::Get();
	if(!packs.IsAmfpActive())
	{
		SetFooterStatus(_W("Enable a valid AMFP folder first"), true);
		return true;
	}

	iEditorBase* pLvlEd = mpApp->GetOrInitLevelEditor();
	sAmfpScanStats st;
	packs.ScanAmfpStats(pLvlEd, st);
	char szBuf[256];
	snprintf(szBuf, sizeof(szBuf),
		"AMFP Scan: %d static objects | %d compatible entities | %d AMFP-only entities (%d converted) | %d sounds | %d particles",
		st.mlStaticObjects, st.mlCompatibleEntities, st.mlIncompatibleEntities,
		st.mlConvertedEntities, st.mlSounds, st.mlParticles);
	if(mpLblPackInfo)
		mpLblPackInfo->SetText(cString::To16Char(szBuf));
	SetFooterStatus(_W("AMFP scan complete - ") + cString::ToStringW(st.mlIncompatibleEntities) + _W(" convertible entities found"));
	UpdateAssetPackStatusUI();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, ScanAmfp_Pressed);

bool cToolhubSettingsWindow::ClearConverted_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpApp == NULL) return true;
	cEditorAssetPacks& packs = cEditorAssetPacks::Get();
	if(packs.ClearConvertedAmfpEntities())
	{
		mpApp->ApplyAssetPacksLive();
		UpdateAssetPackStatusUI();
		if(mpLblPackInfo)
			mpLblPackInfo->SetText(_W("Cleared toolhub_amfp_converted/. Click 'Convert AMFP Entities for TDD' anytime to regenerate them."));
		SetFooterStatus(_W("Cleared converted AMFP entities"));
	}
	else
	{
		SetFooterStatus(_W("Could not remove toolhub_amfp_converted/"), true);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, ClearConverted_Pressed);

//--------------------------------------------------------------------
// Tab 3: Keybindings Implementation
//--------------------------------------------------------------------

void cToolhubSettingsWindow::RebuildKeybindList()
{
	if(mpLstKeybinds == NULL) return;
	int lPrevAction = -1;
	int lPrevIdx = mpLstKeybinds->GetSelectedItem();
	if(lPrevIdx >= 0 && lPrevIdx < (int)mvFilteredKeyActions.size())
		lPrevAction = mvFilteredKeyActions[lPrevIdx];

	mpLstKeybinds->ClearItems();
	mvFilteredKeyActions.clear();

	int lCatFilter = mpCmbKeyCat ? (mpCmbKeyCat->GetSelectedItem() - 1) : -1;
	tString sQuery = mpTxtKeySearch ? cString::ToLowerCase(cString::To8Char(mpTxtKeySearch->GetText())) : "";

	cEditorKeybindings& kb = cEditorKeybindings::Get();
	int lRestoreIdx = -1;

	for(int i = 0; i < kb.GetActionCount(); ++i)
	{
		const cEditorKeyBinding& b = kb.GetBinding((eEditorKeyAction)i);
		if(lCatFilter >= 0 && (int)b.mCategory != lCatFilter)
			continue;

		tString sCombo = cEditorKeybindings::FormatKeyCombo(b.mlMods, b.mKey);
		tString sDef   = cEditorKeybindings::FormatKeyCombo(b.mlDefaultMods, b.mDefaultKey);
		tString sCat   = cEditorKeybindings::GetCategoryName(b.mCategory);
		if(!sQuery.empty())
		{
			tString sHay = cString::ToLowerCase(tString(b.mpDisplayName) + " " + sCat + " " + sCombo + " " + sDef);
			if(sHay.find(sQuery) == tString::npos)
				continue;
		}

		tString sShownCombo = sCombo;
		if(kb.IsModifiedFromDefault((eEditorKeyAction)i))
			sShownCombo += " *";

		if(i == lPrevAction)
			lRestoreIdx = (int)mvFilteredKeyActions.size();

		cWidgetItem* pItem = mpLstKeybinds->AddItem();
		pItem->AddProperty(cString::To16Char(sCat));
		pItem->AddProperty(cString::To16Char(b.mpDisplayName));
		pItem->AddProperty(cString::To16Char(sShownCombo));
		pItem->AddProperty(cString::To16Char(sDef));
		mvFilteredKeyActions.push_back(i);
	}

	if(!mvFilteredKeyActions.empty())
		mpLstKeybinds->SetSelectedItem(lRestoreIdx >= 0 ? lRestoreIdx : 0, false, false);

	UpdateSelectedKeybindUI();
}

void cToolhubSettingsWindow::UpdateSelectedKeybindUI()
{
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	int lSel = mpLstKeybinds ? mpLstKeybinds->GetSelectedItem() : -1;
	bool bHas = (lSel >= 0 && lSel < (int)mvFilteredKeyActions.size());

	if(mpBtnKeyRebind)   mpBtnKeyRebind->SetEnabled(bHas);
	if(mpBtnKeyResetOne) mpBtnKeyResetOne->SetEnabled(bHas);
	if(mpBtnKeyUnbind)   mpBtnKeyUnbind->SetEnabled(bHas);

	if(!bHas)
	{
		if(mpLblKeySelTitle) mpLblKeySelTitle->SetText(_W("No matching shortcut selected"));
		if(mpLblKeySelInfo)  mpLblKeySelInfo->SetText(_W("Clear the search filter to browse all ") + cString::ToStringW(cEditorKeybindings::Get().GetActionCount()) + _W(" shortcuts"));
		return;
	}

	eEditorKeyAction act = (eEditorKeyAction)mvFilteredKeyActions[lSel];
	const cEditorKeyBinding& b = cEditorKeybindings::Get().GetBinding(act);

	if(mbCapturingKey && mlCaptureAction == (int)act)
	{
		if(mpLblKeySelTitle)
		{
			mpLblKeySelTitle->SetText(_W("PRESS ANY KEY COMBO FOR: ") + cString::To16Char(b.mpDisplayName));
			mpLblKeySelTitle->SetDefaultFontColor(pal.mAccent);
		}
		if(mpLblKeySelInfo)
			mpLblKeySelInfo->SetText(_W("Hold Ctrl / Shift / Alt + any key to assign  |  Press Esc to cancel"));
		if(mpBtnKeyRebind) mpBtnKeyRebind->SetText(_W("Listening..."));
	}
	else
	{
		tString sCur = cEditorKeybindings::FormatKeyCombo(b.mlMods, b.mKey);
		tString sDef = cEditorKeybindings::FormatKeyCombo(b.mlDefaultMods, b.mDefaultKey);
		if(mpLblKeySelTitle)
		{
			mpLblKeySelTitle->SetText(cString::To16Char(tString(b.mpDisplayName) + "  [" + cEditorKeybindings::GetCategoryName(b.mCategory) + "]"));
			mpLblKeySelTitle->SetDefaultFontColor(pal.mTextPrimary);
		}
		if(mpLblKeySelInfo)
		{
			tString sInfo = "Current: " + sCur + "   |   Default: " + sDef;
			int lConf = cEditorKeybindings::Get().FindConflict(act, b.mlMods, b.mKey);
			if(lConf >= 0)
				sInfo += "   (Conflict with: " + tString(cEditorKeybindings::Get().GetBinding((eEditorKeyAction)lConf).mpDisplayName) + ")";
			mpLblKeySelInfo->SetText(cString::To16Char(sInfo));
		}
		if(mpBtnKeyRebind) mpBtnKeyRebind->SetText(_W("Rebind Key..."));
	}
}

void cToolhubSettingsWindow::StartKeyCapture()
{
	int lSel = mpLstKeybinds ? mpLstKeybinds->GetSelectedItem() : -1;
	if(lSel < 0 || lSel >= (int)mvFilteredKeyActions.size()) return;

	mbCapturingKey = true;
	mlCaptureAction = mvFilteredKeyActions[lSel];
	if(mpSet && mpKeyCaptureFrame)
		mpSet->SetFocusedWidget(mpKeyCaptureFrame);
	UpdateSelectedKeybindUI();
	SetFooterStatus(_W("Press any key combination to bind (Esc to cancel)..."));
}

void cToolhubSettingsWindow::CancelKeyCapture()
{
	if(!mbCapturingKey) return;
	mbCapturingKey = false;
	mlCaptureAction = -1;
	UpdateSelectedKeybindUI();
}

bool cToolhubSettingsWindow::KeyCat_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	CancelKeyCapture();
	RebuildKeybindList();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, KeyCat_Changed);

bool cToolhubSettingsWindow::KeySearch_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	CancelKeyCapture();
	RebuildKeybindList();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, KeySearch_Changed);

bool cToolhubSettingsWindow::KeyList_SelectionChange(iWidget* apWidget, const cGuiMessageData& aData)
{
	CancelKeyCapture();
	UpdateSelectedKeybindUI();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, KeyList_SelectionChange);

bool cToolhubSettingsWindow::KeyList_DoubleClick(iWidget* apWidget, const cGuiMessageData& aData)
{
	StartKeyCapture();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, KeyList_DoubleClick);

bool cToolhubSettingsWindow::KeyRebind_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbCapturingKey)
	{
		CancelKeyCapture();
		SetFooterStatus(_W("Key rebind cancelled"));
	}
	else
	{
		StartKeyCapture();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, KeyRebind_Pressed);

bool cToolhubSettingsWindow::KeyResetOne_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	CancelKeyCapture();
	int lSel = mpLstKeybinds ? mpLstKeybinds->GetSelectedItem() : -1;
	if(lSel < 0 || lSel >= (int)mvFilteredKeyActions.size()) return true;

	eEditorKeyAction act = (eEditorKeyAction)mvFilteredKeyActions[lSel];
	cEditorKeybindings::Get().ResetBinding(act);
	if(mpApp) mpApp->SavePreferencesNow();
	RebuildKeybindList();
	SetFooterStatus(_W("Reset '") + cString::To16Char(cEditorKeybindings::Get().GetBinding(act).mpDisplayName) + _W("' to default"));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, KeyResetOne_Pressed);

bool cToolhubSettingsWindow::KeyUnbind_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	CancelKeyCapture();
	int lSel = mpLstKeybinds ? mpLstKeybinds->GetSelectedItem() : -1;
	if(lSel < 0 || lSel >= (int)mvFilteredKeyActions.size()) return true;

	eEditorKeyAction act = (eEditorKeyAction)mvFilteredKeyActions[lSel];
	cEditorKeybindings::Get().SetBinding(act, eKeyModifier_None, eKey_None);
	if(mpApp) mpApp->SavePreferencesNow();
	RebuildKeybindList();
	SetFooterStatus(_W("Unbound '") + cString::To16Char(cEditorKeybindings::Get().GetBinding(act).mpDisplayName) + _W("'"));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, KeyUnbind_Pressed);

bool cToolhubSettingsWindow::KeyResetAll_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	CancelKeyCapture();
	cEditorKeybindings::Get().ResetAllToDefaults();
	if(mpApp) mpApp->SavePreferencesNow();
	RebuildKeybindList();
	SetFooterStatus(_W("All keyboard shortcuts reset to defaults"));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, KeyResetAll_Pressed);

bool cToolhubSettingsWindow::KeyExport_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	CancelKeyCapture();
	if(mpSet == NULL) return true;
	tWString sStartDir = mpApp ? mpApp->GetThemesDir() : cPlatform::GetWorkingDir();
	if(!sStartDir.empty())
		sStartDir = cString::GetFilePathW(cString::SubW(sStartDir, 0, (int)sStartDir.size() - 1));
	if(sStartDir.empty() || !cPlatform::FolderExists(sStartDir))
		sStartDir = cPlatform::GetWorkingDir();

	msPickerKeyExportFile = _W("MyKeybindings.cfg");
	mpSet->CreatePopUpSaveFilePicker(
		msPickerKeyExportFile,
		_W("Keybindings"), _W("*.cfg"),
		sStartDir, false,
		this, kGuiCallback(KeyExport_Callback));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, KeyExport_Pressed);

bool cToolhubSettingsWindow::KeyExport_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal == 1 && !msPickerKeyExportFile.empty())
	{
		if(cEditorKeybindings::Get().ExportToFile(msPickerKeyExportFile))
			SetFooterStatus(_W("Exported keybindings to ") + cString::GetFileNameW(msPickerKeyExportFile));
		else
			SetFooterStatus(_W("Failed to export keybindings file"), true);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, KeyExport_Callback);

bool cToolhubSettingsWindow::KeyImport_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	CancelKeyCapture();
	if(mpSet == NULL) return true;
	tWString sStartDir = mpApp ? mpApp->GetThemesDir() : cPlatform::GetWorkingDir();
	if(!sStartDir.empty())
		sStartDir = cString::GetFilePathW(cString::SubW(sStartDir, 0, (int)sStartDir.size() - 1));
	if(sStartDir.empty() || !cPlatform::FolderExists(sStartDir))
		sStartDir = cPlatform::GetWorkingDir();

	mvPickerKeyImportFiles.clear();
	cGuiPopUpFilePicker* pPicker = mpSet->CreatePopUpLoadFilePicker(
		mvPickerKeyImportFiles, false,
		sStartDir, true,
		this, kGuiCallback(KeyImport_Callback));
	if(pPicker) pPicker->AddCategory(_W("Keybindings"), _W("*.cfg"));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, KeyImport_Pressed);

bool cToolhubSettingsWindow::KeyImport_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal == 1 && !mvPickerKeyImportFiles.empty())
	{
		int lCount = 0;
		if(cEditorKeybindings::Get().ImportFromFile(mvPickerKeyImportFiles.front(), &lCount))
		{
			if(mpApp) mpApp->SavePreferencesNow();
			RebuildKeybindList();
			SetFooterStatus(_W("Imported ") + cString::ToStringW(lCount) + _W(" keybindings live!"));
		}
		else
		{
			SetFooterStatus(_W("Invalid or empty keybindings .cfg file"), true);
		}
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, KeyImport_Callback);

bool cToolhubSettingsWindow::KeyCapture_KeyPress(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(!mbCapturingKey || mlCaptureAction < 0 || mlCaptureAction >= (int)eKeyAct_LastEnum)
		return false;

	const cKeyPress& kp = aData.mKeyPress;
	if(cEditorKeybindings::IsModifierOnlyKey(kp.mKey))
		return true; // Wait for non-modifier key

	if(kp.mKey == eKey_Escape)
	{
		CancelKeyCapture();
		SetFooterStatus(_W("Key rebind cancelled"));
		return true;
	}

	eEditorKeyAction act = (eEditorKeyAction)mlCaptureAction;
	int lMods = kp.mlModifier & (eKeyModifier_Ctrl | eKeyModifier_Shift | eKeyModifier_Alt);
	int lConflict = cEditorKeybindings::Get().FindConflict(act, lMods, kp.mKey);

	cEditorKeybindings::Get().SetBinding(act, lMods, kp.mKey);
	if(mpApp) mpApp->SavePreferencesNow();

	mbCapturingKey = false;
	mlCaptureAction = -1;
	RebuildKeybindList();

	tWString sCombo = cEditorKeybindings::FormatKeyComboW(lMods, kp.mKey);
	tWString sActName = cString::To16Char(cEditorKeybindings::Get().GetBinding(act).mpDisplayName);
	if(lConflict >= 0)
	{
		tWString sOther = cString::To16Char(cEditorKeybindings::Get().GetBinding((eEditorKeyAction)lConflict).mpDisplayName);
		SetFooterStatus(_W("Bound ") + sCombo + _W(" (conflict: also used by ") + sOther + _W(")"), true);
	}
	else
	{
		SetFooterStatus(_W("Bound '") + sActName + _W("' -> ") + sCombo);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, KeyCapture_KeyPress);

bool cToolhubSettingsWindow::KeyCapture_LostFocus(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbCapturingKey)
	{
		CancelKeyCapture();
		SetFooterStatus(_W("Key rebind cancelled"));
	}
	return false;
}
kGuiCallbackDeclaredFuncEnd(cToolhubSettingsWindow, KeyCapture_LostFocus);
