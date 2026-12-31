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

#ifndef HPL2_TOOLHUB_SETTINGS_WINDOW_H
#define HPL2_TOOLHUB_SETTINGS_WINDOW_H

#include "../common/StdAfx.h"
using namespace hpl;

#include "ToolhubTheme.h"

class cToolhubApp;

//--------------------------------------------------------------------

class cToolhubSettingsWindow
{
public:
	cToolhubSettingsWindow(cToolhubApp* apApp, cGuiSet* apSet);
	~cToolhubSettingsWindow();

	bool IsOpen() const { return mpWindow != NULL; }
	bool IsCapturingKey() const { return mpWindow != NULL && mbCapturingKey; }
	cGuiSet* GetSet() const { return mpSet; }

	void Close();
	void RefreshFromApp();
	void CenterOnScreen();
	void Update(float afTimeStep);

protected:
	void BuildUI();
	void SwitchTab(int alTabIdx);
	void RebuildThemeCombo();
	void UpdateThemeVisuals();
	void UpdateFontPreview();
	void UpdateAssetPackStatusUI();
	void UpdateAutosaveStatusUI();
	void UpdateUiSoundsUI();
	void RebuildKeybindList();
	void UpdateSelectedKeybindUI();
	void StartKeyCapture();
	void CancelKeyCapture();
	void SetFooterStatus(const tWString& asMsg, bool abIsError = false);

	bool Window_Close(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Window_Close);

	bool TabButton_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(TabButton_Pressed);

	bool ModeButton_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ModeButton_Pressed);

	bool ThemeCombo_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ThemeCombo_Changed);

	bool ScaleCombo_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ScaleCombo_Changed);

	bool ScriptFontCombo_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ScriptFontCombo_Changed);

	bool ScriptFontSizeCombo_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ScriptFontSizeCombo_Changed);

	bool ScriptTabSizeCombo_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ScriptTabSizeCombo_Changed);

	bool LineNumbers_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(LineNumbers_Changed);

	bool AutoSync_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AutoSync_Changed);

	bool MaxFPSCombo_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(MaxFPSCombo_Changed);

	bool Vsync_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Vsync_Changed);

	bool DevResCombo_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(DevResCombo_Changed);

	bool AutosaveEnable_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AutosaveEnable_Changed);
	bool AutosaveInterval_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AutosaveInterval_Changed);
	bool AutosaveMode_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AutosaveMode_Changed);
	bool AutosaveMaxBackups_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AutosaveMaxBackups_Changed);
	bool AutosaveLocation_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AutosaveLocation_Changed);
	bool AutosaveCustomDir_Commit(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AutosaveCustomDir_Commit);
	bool AutosaveCustomBrowse_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AutosaveCustomBrowse_Pressed);
	bool AutosaveCustomBrowse_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AutosaveCustomBrowse_Callback);
	bool AutosaveNotify_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AutosaveNotify_Changed);
	bool AutosaveNow_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AutosaveNow_Pressed);
	bool AutosaveOpenDir_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AutosaveOpenDir_Pressed);

	bool UiSoundEnable_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(UiSoundEnable_Changed);
	bool UiSoundVol_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(UiSoundVol_Changed);
	bool UiSoundItemVol_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(UiSoundItemVol_Changed);
	bool UiSoundPath_Commit(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(UiSoundPath_Commit);
	bool UiSoundBrowse_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(UiSoundBrowse_Pressed);
	bool UiSoundBrowse_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(UiSoundBrowse_Callback);
	bool UiSoundPlay_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(UiSoundPlay_Pressed);
	bool UiSoundReset_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(UiSoundReset_Pressed);

	bool AmfpEnable_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AmfpEnable_Changed);
	bool AmfpPath_Commit(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AmfpPath_Commit);
	bool AmfpAutoDetect_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AmfpAutoDetect_Pressed);
	bool AmfpBrowse_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AmfpBrowse_Pressed);
	bool AmfpBrowse_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AmfpBrowse_Callback);

	bool CustomPackEnable_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(CustomPackEnable_Changed);
	bool CustomPackPath_Commit(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(CustomPackPath_Commit);
	bool CustomPackBrowse_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(CustomPackBrowse_Pressed);
	bool CustomPackBrowse_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(CustomPackBrowse_Callback);

	bool HideIncompat_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(HideIncompat_Changed);

	bool ConvertAmfp_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ConvertAmfp_Pressed);

	bool ScanAmfp_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ScanAmfp_Pressed);

	bool ClearConverted_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ClearConverted_Pressed);

	bool KeyCat_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(KeyCat_Changed);

	bool KeySearch_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(KeySearch_Changed);

	bool KeyList_SelectionChange(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(KeyList_SelectionChange);

	bool KeyList_DoubleClick(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(KeyList_DoubleClick);

	bool KeyRebind_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(KeyRebind_Pressed);

	bool KeyResetOne_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(KeyResetOne_Pressed);

	bool KeyUnbind_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(KeyUnbind_Pressed);

	bool KeyResetAll_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(KeyResetAll_Pressed);

	bool KeyExport_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(KeyExport_Pressed);

	bool KeyExport_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(KeyExport_Callback);

	bool KeyImport_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(KeyImport_Pressed);

	bool KeyImport_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(KeyImport_Callback);

	bool KeyCapture_KeyPress(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(KeyCapture_KeyPress);

	bool KeyCapture_LostFocus(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(KeyCapture_LostFocus);

	bool Swatch_MouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Swatch_MouseDown);

	bool SwatchPicker_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(SwatchPicker_Callback);

	bool SaveThemeButton_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(SaveThemeButton_Pressed);

	bool ExportThemeButton_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ExportThemeButton_Pressed);

	bool ImportThemeButton_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ImportThemeButton_Pressed);

	bool ExportPicker_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ExportPicker_Callback);

	bool ImportPicker_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ImportPicker_Callback);

	bool ResetButton_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ResetButton_Pressed);

	bool CloseButton_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(CloseButton_Pressed);

	cToolhubApp* mpApp;
	cGuiSet* mpSet;
	bool mbSyncing;

	cWidgetWindow* mpWindow;
	cWidgetFrame* mpTabBarFrame;
	cWidgetButton* mpTabBtns[6];
	cWidgetFrame* mpTabPages[6];
	int mlActiveTab;

	cWidgetLabel* mpLblSecDisplay;
	cWidgetFrame* mpDivDisplay;
	cWidgetLabel* mpLblScaleHint;
	cWidgetLabel* mpLblPerfHint;
	cWidgetLabel* mpLblSecWorkflow;
	cWidgetFrame* mpDivWorkflow;

	cWidgetLabel* mpLblSecAppearance;
	cWidgetFrame* mpDivAppearance;
	cWidgetButton* mpBtnDarkMode;
	cWidgetButton* mpBtnLightMode;
	cWidgetComboBox* mpCmbTheme;
	cWidgetFrame* mvSwatches[6];
	cWidgetLabel* mvSwatchLabels[6];
	cWidgetLabel* mpLblSwatchHint;
	cWidgetTextBox* mpTxtThemeName;
	cWidgetButton* mpBtnSaveTheme;
	cWidgetButton* mpBtnExportTheme;
	cWidgetButton* mpBtnImportTheme;
	cWidgetComboBox* mpCmbScale;
	int mlEditingSlot;
	cColor mPickerColor;
	tWString msPickerExportFile;
	tWStringVec mvPickerImportFiles;

	cWidgetLabel* mpLblSecScript;
	cWidgetFrame* mpDivScript;
	cWidgetComboBox* mpCmbScriptFont;
	cWidgetFrame* mpPreviewFrame;
	cWidgetLabel* mpLblPreview1;
	cWidgetLabel* mpLblPreview2;
	cWidgetComboBox* mpCmbFontSize;
	cWidgetComboBox* mpCmbTabSize;
	cWidgetCheckBox* mpChkLineNumbers;
	cWidgetCheckBox* mpChkAutoSync;

	cWidgetLabel* mpLblSecPerf;
	cWidgetFrame* mpDivPerf;
	cWidgetComboBox* mpCmbMaxFPS;
	cWidgetCheckBox* mpChkVsync;
	cWidgetComboBox* mpCmbDevRes;

	cWidgetLabel* mpLblSecPacks;
	cWidgetFrame* mpDivPacks;
	cWidgetLabel* mpLblAmfpStatus;
	cWidgetLabel* mpLblSecCustomPack;
	cWidgetFrame* mpDivCustomPack;
	cWidgetLabel* mpLblCustomPackStatus;
	cWidgetLabel* mpLblSecCompat;
	cWidgetFrame* mpDivCompat;
	cWidgetFrame* mpPackInfoFrame;
	cWidgetLabel* mpLblPackInfo;
	cWidgetCheckBox* mpChkAmfpEnable;
	cWidgetTextBox* mpTxtAmfpPath;
	cWidgetButton* mpBtnAmfpAuto;
	cWidgetButton* mpBtnAmfpBrowse;
	cWidgetCheckBox* mpChkCustomPackEnable;
	cWidgetTextBox* mpTxtCustomPackPath;
	cWidgetButton* mpBtnCustomPackBrowse;
	cWidgetCheckBox* mpChkHideIncompat;
	cWidgetButton* mpBtnConvertAmfp;
	cWidgetButton* mpBtnScanAmfp;
	cWidgetButton* mpBtnClearConverted;
	tWStringVec mvPickerPackFiles;

	// Tab 3: Keybindings
	cWidgetLabel* mpLblSecKeybinds;
	cWidgetFrame* mpDivKeybinds;
	cWidgetComboBox* mpCmbKeyCat;
	cWidgetTextBox* mpTxtKeySearch;
	cWidgetMultiPropertyListBox* mpLstKeybinds;
	cWidgetFrame* mpKeyCaptureFrame;
	cWidgetLabel* mpLblKeySelTitle;
	cWidgetLabel* mpLblKeySelInfo;
	cWidgetButton* mpBtnKeyRebind;
	cWidgetButton* mpBtnKeyResetOne;
	cWidgetButton* mpBtnKeyUnbind;
	cWidgetButton* mpBtnKeyResetAll;
	cWidgetButton* mpBtnKeyExport;
	cWidgetButton* mpBtnKeyImport;
	tWString msPickerKeyExportFile;
	tWStringVec mvPickerKeyImportFiles;
	std::vector<int> mvFilteredKeyActions;
	bool mbCapturingKey;
	int mlCaptureAction;

	// Tab 4: Autosave & Crash Recovery
	cWidgetLabel* mpLblSecAutosave;
	cWidgetFrame* mpDivAutosave;
	cWidgetCheckBox* mpChkAutosaveEnable;
	cWidgetComboBox* mpCmbAutosaveInterval;
	cWidgetComboBox* mpCmbAutosaveMode;
	cWidgetLabel* mpLblAutosaveModeHint;
	cWidgetComboBox* mpCmbAutosaveMaxBackups;
	cWidgetComboBox* mpCmbAutosaveLocation;
	cWidgetTextBox* mpTxtAutosaveCustomDir;
	cWidgetButton* mpBtnAutosaveCustomBrowse;
	tWStringVec mvPickerAutosaveDir;
	cWidgetCheckBox* mpChkAutosaveNotify;
	cWidgetLabel* mpLblSecRecovery;
	cWidgetFrame* mpDivRecovery;
	cWidgetFrame* mpAutosaveStatusFrame;
	cWidgetLabel* mpLblAutosaveStatus;
	cWidgetLabel* mpLblAutosaveDir;
	cWidgetButton* mpBtnAutosaveNow;
	cWidgetButton* mpBtnAutosaveOpenDir;

	// Tab 5: UI Feedback Sounds
	cWidgetLabel* mpLblSecUiSounds;
	cWidgetFrame* mpDivUiSounds;
	cWidgetCheckBox* mpChkUiSoundsEnable;
	cWidgetTextBox* mpTxtUiSoundsVol;
	cWidgetLabel* mpLblUiSoundsHint;
	cWidgetLabel* mpLblSecUiSoundEvents;
	cWidgetFrame* mpDivUiSoundEvents;
	cWidgetTextBox* mvTxtUiSoundFile[eGuiUiSound_LastEnum];
	cWidgetTextBox* mvTxtUiSoundVol[eGuiUiSound_LastEnum];
	cWidgetButton* mvBtnUiSoundBrowse[eGuiUiSound_LastEnum];
	cWidgetButton* mvBtnUiSoundPlay[eGuiUiSound_LastEnum];
	cWidgetButton* mvBtnUiSoundReset[eGuiUiSound_LastEnum];
	int mlBrowsingUiSoundIdx;
	tWStringVec mvPickerUiSoundFiles;

	cWidgetFrame* mpDivFooter;
	cWidgetButton* mpBtnReset;
	cWidgetLabel* mpLblFooterStatus;
	cWidgetButton* mpBtnClose;
};

//--------------------------------------------------------------------

#endif // HPL2_TOOLHUB_SETTINGS_WINDOW_H
