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
}

//--------------------------------------------------------------------

cToolhubSettingsWindow::cToolhubSettingsWindow(cToolhubApp* apApp, cGuiSet* apSet)
{
	mpApp = apApp;
	mpSet = apSet;
	mbSyncing = false;

	mpWindow = NULL;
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
	if(mpWindow && mpSet)
	{
		mpSet->DestroyWidget(mpWindow, true);
		mpWindow = NULL;
	}
}

//--------------------------------------------------------------------

void cToolhubSettingsWindow::BuildUI()
{
	if(mpSet == NULL) return;

	const float fWinW = 504.0f;
	const float fWinH = 600.0f;
	const float fPadX = 16.0f;
	const float fLabelW = 114.0f;
	const float fCtrlX = fPadX + fLabelW + 8.0f;
	const float fCtrlW = fWinW - fCtrlX - fPadX;

	mpWindow = mpSet->CreateWidgetWindow(
		eWidgetWindowButtonFlag_ButtonClose,
		cVector3f(100, 100, 12.0f),
		cVector2f(fWinW, fWinH),
		_W("Toolhub Settings"),
		NULL,
		"ToolhubSettingsWindow");
	mpWindow->AddCallback(eGuiMessage_WindowClose, this, kGuiCallback(Window_Close));

	CenterOnScreen();

	float fY = 34.0f;

	// ================================================================
	// Section 1: Appearance & Theme
	// ================================================================
	mpLblSecAppearance = mpSet->CreateWidgetLabel(cVector3f(fPadX, fY, 1.0f), cVector2f(fWinW - fPadX * 2, 18.0f), _W("APPEARANCE & THEME"), mpWindow);
	mpLblSecAppearance->SetDefaultFontSize(cVector2f(12.5f, 12.5f));
	fY += 20.0f;

	mpDivAppearance = mpSet->CreateWidgetFrame(cVector3f(fPadX, fY, 1.0f), cVector2f(fWinW - fPadX * 2, 1.0f), false, mpWindow);
	mpDivAppearance->SetDrawBackground(true);
	fY += 12.0f;

	cEngine* pEng = mpApp ? mpApp->GetEngine() : NULL;
	auto SetBtnIcon = [pEng](cWidgetButton* apBtn, const char* asIconName)
	{
		if(apBtn == NULL || pEng == NULL) return;
		if(cGuiGfxElement* pGfx = cToolhubTheme::LoadHiDpiIcon(pEng, asIconName, cVector2f(14.0f, 14.0f)))
			apBtn->SetImage(pGfx, false);
	};

	// Quick Mode row: Dark Mode / Light Mode
	mpSet->CreateWidgetLabel(cVector3f(fPadX, fY + 4.0f, 1.0f), cVector2f(fLabelW, 18.0f), _W("Mode:"), mpWindow);

	float fHalfBtnW = (fCtrlW - 8.0f) * 0.5f;
	mpBtnDarkMode = mpSet->CreateWidgetButton(cVector3f(fCtrlX, fY, 1.0f), cVector2f(fHalfBtnW, 24.0f), _W("Dark Mode"), mpWindow, true);
	SetBtnIcon(mpBtnDarkMode, "ui_moon");
	mpBtnDarkMode->SetUserValue(0);
	mpBtnDarkMode->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ModeButton_Pressed));

	mpBtnLightMode = mpSet->CreateWidgetButton(cVector3f(fCtrlX + fHalfBtnW + 8.0f, fY, 1.0f), cVector2f(fHalfBtnW, 24.0f), _W("Light Mode"), mpWindow, true);
	SetBtnIcon(mpBtnLightMode, "ui_sun");
	mpBtnLightMode->SetUserValue(1);
	mpBtnLightMode->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ModeButton_Pressed));
	fY += 32.0f;

	// Color Theme selector
	mpSet->CreateWidgetLabel(cVector3f(fPadX, fY + 4.0f, 1.0f), cVector2f(fLabelW, 18.0f), _W("Color Theme:"), mpWindow);
	mpCmbTheme = mpSet->CreateWidgetComboBox(cVector3f(fCtrlX, fY, 1.0f), cVector2f(fCtrlW, 24.0f), _W(""), mpWindow);
	mpCmbTheme->SetMaxShownItems(10);
	mpCmbTheme->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(ThemeCombo_Changed));
	RebuildThemeCombo();
	fY += 30.0f;

	// Interactive Theme Palette Swatches (click any swatch to build your own Custom Theme!)
	mpSet->CreateWidgetLabel(cVector3f(fPadX, fY + 3.0f, 1.0f), cVector2f(fLabelW, 16.0f), _W("Theme Colors:"), mpWindow);
	mpLblSwatchHint = mpSet->CreateWidgetLabel(cVector3f(fPadX, fY + 20.0f, 1.0f), cVector2f(fLabelW, 14.0f), _W("(Click to edit)"), mpWindow);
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
			mpWindow);
		mvSwatches[i]->SetDrawBackground(true);
		mvSwatches[i]->SetUserValue(i);
		mvSwatches[i]->SetToolTip(tWString(_W("Click to change ")) + cToolhubTheme::GetCustomSlotLabel((eToolhubCustomSlot)i) + _W(" color"));
		mvSwatches[i]->SetToolTipEnabled(true);
		mvSwatches[i]->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(Swatch_MouseDown));

		mvSwatchLabels[i] = mpSet->CreateWidgetLabel(
			cVector3f(fSX - 2.0f, fY + 25.0f, 1.0f),
			cVector2f(fSwatchW + 4.0f, 14.0f),
			cToolhubTheme::GetCustomSlotLabel((eToolhubCustomSlot)i),
			mpWindow);
		mvSwatchLabels[i]->SetDefaultFontSize(cVector2f(10.5f, 10.5f));
		mvSwatchLabels[i]->SetTextAlign(eFontAlign_Center);
	}
	fY += 46.0f;

	// Save / Export / Import Theme row
	mpSet->CreateWidgetLabel(cVector3f(fPadX, fY + 4.0f, 1.0f), cVector2f(fLabelW, 18.0f), _W("Save / Share:"), mpWindow);
	float fBtnSaveW = 68.0f;
	float fBtnExpW = 82.0f;
	float fBtnImpW = 82.0f;
	float fNameW = fCtrlW - (fBtnSaveW + fBtnExpW + fBtnImpW + 15.0f);
	if(fNameW < 80.0f) fNameW = 80.0f;

	mpTxtThemeName = mpSet->CreateWidgetTextBox(cVector3f(fCtrlX, fY, 1.0f), cVector2f(fNameW, 24.0f), _W("My Theme"), mpWindow);
	mpTxtThemeName->SetCallbackOnLostFocus(false);

	float fBtnX = fCtrlX + fNameW + 5.0f;
	mpBtnSaveTheme = mpSet->CreateWidgetButton(cVector3f(fBtnX, fY, 1.0f), cVector2f(fBtnSaveW, 24.0f), _W("Save"), mpWindow);
	SetBtnIcon(mpBtnSaveTheme, "ui_save");
	mpBtnSaveTheme->SetToolTip(_W("Save theme to your Toolhub Themes list"));
	mpBtnSaveTheme->SetToolTipEnabled(true);
	mpBtnSaveTheme->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(SaveThemeButton_Pressed));
	fBtnX += fBtnSaveW + 5.0f;

	mpBtnExportTheme = mpSet->CreateWidgetButton(cVector3f(fBtnX, fY, 1.0f), cVector2f(fBtnExpW, 24.0f), _W("Export"), mpWindow);
	SetBtnIcon(mpBtnExportTheme, "ui_export");
	mpBtnExportTheme->SetToolTip(_W("Export a shareable .ththeme file for others"));
	mpBtnExportTheme->SetToolTipEnabled(true);
	mpBtnExportTheme->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ExportThemeButton_Pressed));
	fBtnX += fBtnExpW + 5.0f;

	mpBtnImportTheme = mpSet->CreateWidgetButton(cVector3f(fBtnX, fY, 1.0f), cVector2f(fBtnImpW, 24.0f), _W("Import"), mpWindow);
	SetBtnIcon(mpBtnImportTheme, "ui_import");
	mpBtnImportTheme->SetToolTip(_W("Import a .ththeme file shared by someone else"));
	mpBtnImportTheme->SetToolTipEnabled(true);
	mpBtnImportTheme->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ImportThemeButton_Pressed));
	fY += 32.0f;

	// UI Scale selector
	mpSet->CreateWidgetLabel(cVector3f(fPadX, fY + 4.0f, 1.0f), cVector2f(fLabelW, 18.0f), _W("UI Scale:"), mpWindow);
	mpCmbScale = mpSet->CreateWidgetComboBox(cVector3f(fCtrlX, fY, 1.0f), cVector2f(120.0f, 24.0f), _W(""), mpWindow);
	mpCmbScale->AddItem(_W("1x"));
	mpCmbScale->AddItem(_W("1.25x"));
	mpCmbScale->AddItem(_W("1.5x"));
	mpCmbScale->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(ScaleCombo_Changed));
	fY += 38.0f;

	// ================================================================
	// Section 2: Script Editor
	// ================================================================
	mpLblSecScript = mpSet->CreateWidgetLabel(cVector3f(fPadX, fY, 1.0f), cVector2f(fWinW - fPadX * 2, 18.0f), _W("SCRIPT EDITOR"), mpWindow);
	mpLblSecScript->SetDefaultFontSize(cVector2f(12.5f, 12.5f));
	fY += 20.0f;

	mpDivScript = mpSet->CreateWidgetFrame(cVector3f(fPadX, fY, 1.0f), cVector2f(fWinW - fPadX * 2, 1.0f), false, mpWindow);
	mpDivScript->SetDrawBackground(true);
	fY += 12.0f;

	// Script Font selector
	mpSet->CreateWidgetLabel(cVector3f(fPadX, fY + 4.0f, 1.0f), cVector2f(fLabelW, 18.0f), _W("Code Font:"), mpWindow);
	mpCmbScriptFont = mpSet->CreateWidgetComboBox(cVector3f(fCtrlX, fY, 1.0f), cVector2f(fCtrlW, 24.0f), _W(""), mpWindow);
	for(int i = 0; i < cToolhubTheme::GetScriptFontCount(); ++i)
	{
		mpCmbScriptFont->AddItem(cToolhubTheme::GetScriptFontLabel(i));
	}
	mpCmbScriptFont->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(ScriptFontCombo_Changed));
	fY += 30.0f;

	// Live Font Preview Box
	mpPreviewFrame = mpSet->CreateWidgetFrame(cVector3f(fPadX, fY, 1.0f), cVector2f(fWinW - fPadX * 2, 48.0f), true, mpWindow);
	mpPreviewFrame->SetDrawBackground(true);

	mpLblPreview1 = mpSet->CreateWidgetLabel(cVector3f(10.0f, 6.0f, 1.0f), cVector2f(fWinW - fPadX * 2 - 20.0f, 18.0f),
		_W("void OnStart() { AddTimer(\"intro\", 1.5f, \"OnIntro\"); }"), mpPreviewFrame);
	mpLblPreview2 = mpSet->CreateWidgetLabel(cVector3f(10.0f, 25.0f, 1.0f), cVector2f(fWinW - fPadX * 2 - 20.0f, 18.0f),
		_W("SetSwingDoorLocked(\"mansion_door_1\", false, true); // 0123456789"), mpPreviewFrame);
	fY += 58.0f;

	// Font Size + Tab Width side-by-side
	mpSet->CreateWidgetLabel(cVector3f(fPadX, fY + 4.0f, 1.0f), cVector2f(78.0f, 18.0f), _W("Font Size:"), mpWindow);
	mpCmbFontSize = mpSet->CreateWidgetComboBox(cVector3f(fPadX + 82.0f, fY, 1.0f), cVector2f(100.0f, 24.0f), _W(""), mpWindow);
	for(int sz = kMinFontSize; sz <= kMaxFontSize; ++sz)
	{
		mpCmbFontSize->AddItem(cString::ToStringW(sz) + _W(" px"));
	}
	mpCmbFontSize->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(ScriptFontSizeCombo_Changed));

	mpSet->CreateWidgetLabel(cVector3f(fPadX + 210.0f, fY + 4.0f, 1.0f), cVector2f(78.0f, 18.0f), _W("Tab Width:"), mpWindow);
	mpCmbTabSize = mpSet->CreateWidgetComboBox(cVector3f(fPadX + 292.0f, fY, 1.0f), cVector2f(fWinW - fPadX - (fPadX + 292.0f), 24.0f), _W(""), mpWindow);
	mpCmbTabSize->AddItem(_W("2 spaces"));
	mpCmbTabSize->AddItem(_W("4 spaces"));
	mpCmbTabSize->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(ScriptTabSizeCombo_Changed));
	fY += 34.0f;

	// Checkboxes
	mpChkLineNumbers = mpSet->CreateWidgetCheckBox(cVector3f(fPadX, fY, 1.0f), cVector2f(fWinW - fPadX * 2, 20.0f), _W("Show line numbers in Script Editor"), mpWindow);
	mpChkLineNumbers->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(LineNumbers_Changed));
	fY += 26.0f;

	mpChkAutoSync = mpSet->CreateWidgetCheckBox(cVector3f(fPadX, fY, 1.0f), cVector2f(fWinW - fPadX * 2, 20.0f), _W("Auto-open matching .hps when loading a .map in Level Editor"), mpWindow);
	mpChkAutoSync->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(AutoSync_Changed));
	fY += 26.0f;

	// ================================================================
	// Section 3: Performance & Dev Mode
	// ================================================================
	mpLblSecPerf = mpSet->CreateWidgetLabel(cVector3f(fPadX, fY, 1.0f), cVector2f(fWinW - fPadX * 2, 18.0f), _W("PERFORMANCE & DEV MODE"), mpWindow);
	mpLblSecPerf->SetDefaultFontSize(cVector2f(12.5f, 12.5f));
	fY += 18.0f;

	mpDivPerf = mpSet->CreateWidgetFrame(cVector3f(fPadX, fY, 1.0f), cVector2f(fWinW - fPadX * 2, 1.0f), false, mpWindow);
	mpDivPerf->SetDrawBackground(true);
	fY += 10.0f;

	mpSet->CreateWidgetLabel(cVector3f(fPadX, fY + 4.0f, 1.0f), cVector2f(fLabelW, 18.0f), _W("FPS Limit:"), mpWindow);
	mpCmbMaxFPS = mpSet->CreateWidgetComboBox(cVector3f(fCtrlX, fY, 1.0f), cVector2f(126.0f, 24.0f), _W(""), mpWindow);
	mpCmbMaxFPS->AddItem(_W("Unlimited"));
	mpCmbMaxFPS->AddItem(_W("30 FPS"));
	mpCmbMaxFPS->AddItem(_W("60 FPS"));
	mpCmbMaxFPS->AddItem(_W("90 FPS"));
	mpCmbMaxFPS->AddItem(_W("120 FPS"));
	mpCmbMaxFPS->AddItem(_W("144 FPS"));
	mpCmbMaxFPS->SetToolTip(_W("Cap editor framerate to keep GPU usage low and prevent coil whine"));
	mpCmbMaxFPS->SetToolTipEnabled(true);
	mpCmbMaxFPS->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(MaxFPSCombo_Changed));

	mpChkVsync = mpSet->CreateWidgetCheckBox(cVector3f(fCtrlX + 144.0f, fY + 3.0f, 1.0f), cVector2f(fCtrlW - 144.0f, 20.0f), _W("Enable VSync"), mpWindow);
	mpChkVsync->SetToolTip(_W("Synchronize frame swaps with your monitor refresh rate"));
	mpChkVsync->SetToolTipEnabled(true);
	mpChkVsync->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(Vsync_Changed));
	fY += 30.0f;

	mpSet->CreateWidgetLabel(cVector3f(fPadX, fY + 4.0f, 1.0f), cVector2f(fLabelW, 18.0f), _W("Dev Resolution:"), mpWindow);
	mpCmbDevRes = mpSet->CreateWidgetComboBox(cVector3f(fCtrlX, fY, 1.0f), cVector2f(fCtrlW, 24.0f), _W(""), mpWindow);
	for(int i = 0; i < kDevResPresetCount; ++i)
		mpCmbDevRes->AddItem(kDevResPresets[i].mpLabel);
	mpCmbDevRes->SetMaxShownItems(8);
	mpCmbDevRes->SetToolTip(_W("Windowed resolution used when launching maps in Amnesia Dev Mode from Project Overview"));
	mpCmbDevRes->SetToolTipEnabled(true);
	mpCmbDevRes->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(DevResCombo_Changed));

	// ================================================================
	// Footer
	// ================================================================
	mpDivFooter = mpSet->CreateWidgetFrame(cVector3f(fPadX, fWinH - 46.0f, 1.0f), cVector2f(fWinW - fPadX * 2, 1.0f), false, mpWindow);
	mpDivFooter->SetDrawBackground(true);

	mpBtnReset = mpSet->CreateWidgetButton(cVector3f(fPadX, fWinH - 36.0f, 1.0f), cVector2f(134.0f, 26.0f), _W("Reset Defaults"), mpWindow);
	SetBtnIcon(mpBtnReset, "ui_reset");
	mpBtnReset->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ResetButton_Pressed));

	mpLblFooterStatus = mpSet->CreateWidgetLabel(cVector3f(fPadX + 142.0f, fWinH - 31.0f, 1.0f), cVector2f(fWinW - fPadX * 2 - 246.0f, 18.0f), _W(""), mpWindow);
	mpLblFooterStatus->SetDefaultFontSize(cVector2f(11.5f, 11.5f));
	mpLblFooterStatus->SetTextAlign(eFontAlign_Center);

	mpBtnClose = mpSet->CreateWidgetButton(cVector3f(fWinW - fPadX - 92.0f, fWinH - 36.0f, 1.0f), cVector2f(92.0f, 26.0f), _W("Close"), mpWindow);
	mpBtnClose->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(CloseButton_Pressed));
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

	mbSyncing = false;

	UpdateThemeVisuals();
	UpdateFontPreview();
}

//--------------------------------------------------------------------

void cToolhubSettingsWindow::UpdateThemeVisuals()
{
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();

	if(mpLblSecAppearance) mpLblSecAppearance->SetDefaultFontColor(pal.mAccent);
	if(mpDivAppearance)    mpDivAppearance->SetBackGroundColor(pal.mBorderSubtle);
	if(mpLblSwatchHint)    mpLblSwatchHint->SetDefaultFontColor(pal.mTextMuted);
	if(mpLblSecScript)     mpLblSecScript->SetDefaultFontColor(pal.mAccent);
	if(mpDivScript)        mpDivScript->SetBackGroundColor(pal.mBorderSubtle);
	if(mpLblSecPerf)       mpLblSecPerf->SetDefaultFontColor(pal.mAccent);
	if(mpDivPerf)          mpDivPerf->SetBackGroundColor(pal.mBorderSubtle);
	if(mpDivFooter)        mpDivFooter->SetBackGroundColor(pal.mBorderSubtle);

	int lCurThemeIdx = mpApp ? mpApp->GetThemeIndex() : cToolhubTheme::GetActiveThemeIndex();
	for(int i = 0; i < 6; ++i)
	{
		if(mvSwatches[i])
			mvSwatches[i]->SetBackGroundColor(cToolhubTheme::GetThemeSlotColorByIndex(lCurThemeIdx, (eToolhubCustomSlot)i));
		if(mvSwatchLabels[i])
			mvSwatchLabels[i]->SetDefaultFontColor(pal.mTextMuted);
	}

	if(mpPreviewFrame) mpPreviewFrame->SetBackGroundColor(pal.mCodeBG);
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
