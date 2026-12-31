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

#ifndef HPL2_TOOLHUB_APP_H
#define HPL2_TOOLHUB_APP_H

#include "../common/StdAfx.h"
using namespace hpl;

#include "../common/EditorBaseClasses.h"
#include "ToolhubTheme.h"

class cToolhubSettingsWindow;

//--------------------------------------------------------------------

enum eToolhubTab
{
	eToolhubTab_Level = 0,
	eToolhubTab_Model,
	eToolhubTab_Material,
	eToolhubTab_Particle,
	eToolhubTab_Script,
	eToolhubTab_Lang,
	eToolhubTab_Project,

	eToolhubTab_LastEnum
};

//--------------------------------------------------------------------

struct cToolhubTabBarWidgets
{
	cWidgetFrame* mpBarFrame;
	cWidgetFrame* mpBottomBorder;
	cWidgetFrame* mpBrandAccent;
	cWidgetLabel* mpBrandLabel;
	cWidgetFrame* mpBrandSep;
	cWidgetButton* mvTabButtons[eToolhubTab_LastEnum];
	cWidgetFrame* mvTabIndicators[eToolhubTab_LastEnum];
	cWidgetFrame* mvTabGlows[eToolhubTab_LastEnum];
	cWidgetFrame* mvTabStatusDots[eToolhubTab_LastEnum];
	cWidgetLabel* mpHintLabel;
	cWidgetLabel* mpScaleLabel;
	cWidgetComboBox* mpScaleCombo;
	cWidgetButton* mpMusicButton;
	cWidgetButton* mpSettingsButton;
	cWidgetButton* mpReloadButton;
	cWidgetButton* mpQuitButton;

	cToolhubTabBarWidgets()
	{
		mpBarFrame = NULL;
		mpBottomBorder = NULL;
		mpBrandAccent = NULL;
		mpBrandLabel = NULL;
		mpBrandSep = NULL;
		mpHintLabel = NULL;
		mpScaleLabel = NULL;
		mpScaleCombo = NULL;
		mpMusicButton = NULL;
		mpSettingsButton = NULL;
		mpReloadButton = NULL;
		mpQuitButton = NULL;
		for(int i=0; i<eToolhubTab_LastEnum; ++i)
		{
			mvTabButtons[i] = NULL;
			mvTabIndicators[i] = NULL;
			mvTabGlows[i] = NULL;
			mvTabStatusDots[i] = NULL;
		}
	}
};

//--------------------------------------------------------------------

class cToolhubApp : public iUpdateable, public iToolhubHost
{
public:
	cToolhubApp();
	~cToolhubApp();

	bool Init(const tString& asCommandLine);
	void Run();

	void RequestSwitchTab(eToolhubTab aTab);
	void SwitchToTab(eToolhubTab aTab);

	// Studio preferences & Settings dialog API
	cEngine* GetEngine() const { return mpEngine; }
	iEditorBase* GetLevelEditor() const { return mvEditors[eToolhubTab_Level]; }
	iEditorBase* GetOrInitLevelEditor() { return EnsureBackgroundEditor(eToolhubTab_Level); }
	void OpenSettingsWindow();
	void RequestCloseSettings();

	int GetThemeIndex() const { return mlThemeIndex; }
	void SetThemeIndex(int alIndex);
	eToolhubTheme GetTheme() const { return (mlThemeIndex >= 0 && mlThemeIndex < eToolhubTheme_LastEnum) ? (eToolhubTheme)mlThemeIndex : eToolhubTheme_Custom; }
	void SetTheme(eToolhubTheme aTheme) { SetThemeIndex((int)aTheme); }
	void SetCustomThemeSlotColor(eToolhubCustomSlot aSlot, const cColor& aColor);

	const tWString& GetThemesDir() const { return msThemesDir; }
	bool SaveCurrentThemeAs(const tWString& asName);
	bool ExportCurrentTheme(const tWString& asFilePath, const tWString& asName);
	bool ImportThemeFile(const tWString& asFilePath, tWString* apOutName = NULL);

	int GetCurrentUiScaleIndex() const { return GetUiScaleIndex(mfUiScale); }
	void RequestUiScaleByIndex(int alIdx);

	const tString& GetScriptFontFile() const { return msScriptFontFile; }
	void SetScriptFontFile(const tString& asFontFile);

	float GetScriptFontSize() const { return mfScriptFontSize; }
	void SetScriptFontSize(float afSize);

	int GetScriptTabSize() const { return mlScriptTabSize; }
	void SetScriptTabSize(int alSpaces);

	bool GetScriptShowLineNumbers() const { return mbScriptShowLineNumbers; }
	void SetScriptShowLineNumbers(bool abShow);

	bool GetScriptAutoSyncMap() const { return mbScriptAutoSyncMap; }
	void SetScriptAutoSyncMap(bool abAutoSync);

	int GetMaxFPS() const { return mlMaxFPS; }
	void SetMaxFPS(int alMaxFPS);

	bool GetVsync() const { return mbVsync; }
	void SetVsync(bool abVsync);

	int GetDevModeWidth() const { return mlDevModeWidth; }
	int GetDevModeHeight() const { return mlDevModeHeight; }
	void SetDevModeResolution(int alWidth, int alHeight);

	// Configurable Autosave & Crash Recovery
	bool GetAutosaveEnabled() const { return mbAutosaveEnabled; }
	void SetAutosaveEnabled(bool abX);
	int GetAutosaveIntervalMin() const { return mlAutosaveIntervalMin; }
	void SetAutosaveIntervalMin(int alMinutes);
	int GetAutosaveMode() const { return mlAutosaveMode; }
	void SetAutosaveMode(int alMode);
	int GetAutosaveMaxBackups() const { return mlAutosaveMaxBackups; }
	void SetAutosaveMaxBackups(int alMax);
	int GetAutosaveLocationMode() const { return mlAutosaveLocationMode; }
	void SetAutosaveLocationMode(int alLocMode);
	const tWString& GetAutosaveCustomDir() const { return msAutosaveCustomDir; }
	void SetAutosaveCustomDir(const tWString& asDir);
	bool GetAutosaveNotify() const { return mbAutosaveNotify; }
	void SetAutosaveNotify(bool abX);
	const tWString& GetAutosaveDir() const { return msAutosaveDir; }
	tWString GetAutosaveStatusSummary() const;
	int TriggerAutosaveNow(bool abForceAllDirty = true);
	void OpenAutosavesFolder();

	// Asset Packs (AMFP / Custom)
	void ApplyAssetPacksLive();
	void SavePreferencesNow() { SaveConfig(); }

	void ResetPreferencesToDefaults();

	// iUpdateable overrides
	void Update(float afTimeStep);
	void OnDraw(float afFrameTime) {}
	void OnStart() {}
	void OnQuit();
	void OnExit() {}

	void AppGotInputFocus();
	void AppGotMouseFocus();
	void AppLostMouseFocus();

	// iToolhubHost overrides
	void OnEditorSkinCreated(cGuiSkin* apSkin);
	void OnEditorPostInitLayout(iEditorBase* apEditor);
	void OnEditorResized(iEditorBase* apEditor);
	void OnEditorRequestExit(iEditorBase* apEditor);
	void OnEditorFileChanged(iEditorBase* apEditor, const tWString& asFilename);
	iEditorBase* GetToolhubEditor(int alTabIdx);
	void SwitchToToolhubTab(int alTabIdx) { RequestSwitchTab((eToolhubTab)alTabIdx); }
	void OpenFileInToolhub(const tWString& asFilename);
	void FocusEntityInLevelEditor(const tString& asEntityName);
	tString GetToolhubVersion() const;
	void GetDevModeResolution(int& alWidth, int& alHeight) const;
	bool LaunchMapInDevMode(const tWString& asMapFullPath, tWString* apOutError = NULL);
	tString GetOpenScriptText();
	bool UpsertScriptManagedBlock(const tString& asTag, const tString& asCode,
								  const tString& asHookFunc = "", const tString& asHookCallLine = "");
	cGuiGfxElement* LoadEditorIcon(const tString& asLegacyTga, const cVector2f& avDisplaySize, const cVector3f& avOffset=0);

	static const float kfTabBarHeight;

protected:
	void ParseCommandLine(const tString& asCommandLine);
	void LoadConfig();
	void SaveConfig();
	void InitEngine();

	iEditorBase* CreateAndInitEditor(eToolhubTab aTab);
	iEditorBase* EnsureBackgroundEditor(eToolhubTab aTab);
	int GetEditorTabIndex(iEditorBase* apEditor) const;
	void LayoutTabBar(int alTabIdx);
	void ApplyThemeToTabBar(int alTabIdx);
	void ApplyThemeToAllEditors();
	void ApplyScriptPreferencesToEditor();
	void ApplyPerformanceSettings();
	void ProcessPendingOpenFile();
	void ProcessPendingFocusEntity();
	void CloseSettingsWindowNow();
	void UpdateTabBarState(float afTimeStep = 0.0f);
	bool HasTabOpenFile(int alTabIdx) const;
	void ApplyScreenLayoutToAllEditors();
	void ReloadSharedAssets();
	int GetUiScaleIndex(float afScale) const;

	bool TabButton_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(TabButton_Pressed);

	bool ScaleCombo_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ScaleCombo_Changed);

	bool SettingsButton_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(SettingsButton_Pressed);

	bool MusicButton_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(MusicButton_Pressed);

	bool ReloadButton_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ReloadButton_Pressed);

	bool QuitButton_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(QuitButton_Pressed);

	bool ExitConfirm_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ExitConfirm_Callback);

	// Autosave & Crash Recovery internals
	struct sAutosaveRecoveryEntry
	{
		int mlTabIdx;
		tWString msSourcePath;
		tWString msBackupPath;
		tWString msTimestamp;
	};

	void UpdateAutosave(float afTimeStep);
	void PruneOldAutosaves(const tWString& asDir, const tWString& asBaseName, const tWString& asExt);
	void WriteAutosaveSessionManifest(bool abCleanExit);
	void MarkAutosaveSessionClean();
	void CheckCrashRecoveryOnStartup();
	void ShowRecoveryDialog();
	void CloseRecoveryWindowNow();
	void RecoverAutosaveEntry(int alEntryIdx);

	bool RecoveryWindow_Close(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(RecoveryWindow_Close);
	bool RecoveryRecover_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(RecoveryRecover_Pressed);
	bool RecoveryOpenDir_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(RecoveryOpenDir_Pressed);
	bool RecoveryDismiss_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(RecoveryDismiss_Pressed);

	cEngine* mpEngine;
	cConfigFile* mpConfig;

	tWString msHomeDir;
	tWString msThemesDir;
	tWString msAutosaveDir;
	tWString msUserResourceDir;
	tString msGameDir;
	tString msInitialFile;
	eToolhubTab mInitialTab;

	int mlScreenWidth;
	int mlScreenHeight;
	bool mbFullscreen;
	int mlTexQuality;
	bool mbCliSizeOverride;
	float mfUiScale;
	float mfPendingUiScale;
	bool mbCliScaleOverride;
	bool mbUpdatingScaleCombo;

	iEditorBase* mvEditors[eToolhubTab_LastEnum];
	cToolhubTabBarWidgets mvTabBars[eToolhubTab_LastEnum];

	eToolhubTab mActiveTab;
	eToolhubTab mPendingTab;
	iEditorBase* mpActiveEditor;
	bool mbExitDialogOpen;
	tWString msLastLevelMapPath;
	tWString msLastCustomStory;
	tWString msPendingOpenFile;
	tString msPendingFocusEntity;

	// Persisted studio preferences
	int mlThemeIndex;
	int mlPendingThemeIndex;
	bool mbForceReapplyTheme;
	tString msScriptFontFile;
	float mfScriptFontSize;
	int mlScriptTabSize;
	bool mbScriptShowLineNumbers;
	bool mbScriptAutoSyncMap;
	int mlMaxFPS;
	bool mbVsync;
	int mlDevModeWidth;
	int mlDevModeHeight;

	cToolhubSettingsWindow* mpSettingsWindow;
	bool mbPendingCloseSettings;

	// Live animated save/dirty status glow state for top tab bar
	float mfTabGlowTime;
	bool mvTabWasDirty[eToolhubTab_LastEnum];
	float mvTabSaveFlash[eToolhubTab_LastEnum];

	// Configurable Autosave & Crash Recovery state
	bool mbAutosaveEnabled;
	int mlAutosaveIntervalMin;     // 1, 2, 3, 5, 10, 15, 30
	int mlAutosaveMode;            // 0 = Safe Backups Only, 1 = Save Active File + Backups
	int mlAutosaveMaxBackups;      // 3, 5, 10, 20
	int mlAutosaveLocationMode;    // 0 = Next to file (_autosave/), 1 = Central Toolhub folder, 2 = Custom folder
	tWString msAutosaveCustomDir;
	bool mbAutosaveNotify;
	float mfAutosaveTimer;
	float mfAutosaveIdleDelay;
	float mfAutosaveNoticeTimer;
	tWString msAutosaveNotice;
	tWString msLastAutosaveSummary;
	unsigned int mvLastAutosaveRev[eToolhubTab_LastEnum];
	bool mvLastAutosaveHadDirty[eToolhubTab_LastEnum];
	std::vector<sAutosaveRecoveryEntry> mvSessionAutosaves;
	std::vector<sAutosaveRecoveryEntry> mvPendingRecovery;

	cWidgetWindow* mpRecoveryWindow;
	cGuiSet* mpRecoverySet;
	cWidgetListBox* mpRecoveryList;
	bool mbPendingCloseRecovery;
};

#endif // HPL2_TOOLHUB_APP_H
