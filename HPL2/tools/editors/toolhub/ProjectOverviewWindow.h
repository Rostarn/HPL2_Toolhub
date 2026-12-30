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

#ifndef HPL2_TOOLHUB_PROJECT_OVERVIEW_WINDOW_H
#define HPL2_TOOLHUB_PROJECT_OVERVIEW_WINDOW_H

#include "../common/EditorWindow.h"
#include <vector>

//--------------------------------------------------------------------

struct cProjectStoryInfo
{
	tWString msFolderName;
	tWString msRootDir;
	tWString msDisplayName;
	tWString msAuthor;
	tWString msMapsFolder;
	tWString msStartMap;
	tWString msStartPos;
	tWString msImgFile;
	tWString msExtraLangPrefix;
	tWString msDescription;
	bool mbHasConfig;

	// Full Conversion metadata (when mbIsFullConversion == true)
	bool mbIsFullConversion;
	tWString msMainInitPath;
	tWString msGameCfgPath;
	tWString msMenuCfgPath;
	tWString msResourcesCfgPath;
	tWString msLangDir;
	tWString msPersonalSaveFolder;

	cProjectStoryInfo() : mbHasConfig(false), mbIsFullConversion(false) {}
};

class cProjectFullConversionPanel;

struct cProjectMapEntry
{
	tWString msFileName;     // e.g. "01_entrance.map"
	tWString msFullPath;
	tWString msHpsPath;
	tWString msCachePath;
	bool mbHasHps;
	bool mbHasCache;
	bool mbIsStartMap;
	unsigned long mlFileSize;
};

struct cProjectAssetEntry
{
	tWString msRelPath;
	tWString msFullPath;
	tString msCategory;      // Entity, Material, Particle, Model, Texture, Audio, Script, Other
	tString msExt;
};

struct cProjectHealthIssue
{
	tWString msSummary;
	tWString msTargetFile;
	tString msFocusEntity;
	bool mbIsError;
};

//--------------------------------------------------------------------

class cProjectOverviewWindow : public iEditorWindow
{
public:
	cProjectOverviewWindow(iEditorBase* apEditor);
	~cProjectOverviewWindow();

	void OnResizeLayout(const cVector2f& avSize);
	void ApplyTheme();

	void RefreshAll();
	void SelectStoryByFolder(const tWString& asFolderName);
	tWString GetActiveStoryFolder() const;
	bool LaunchMapByFullPath(const tWString& asMapFullPath, tWString* apOutError = NULL);

	// Full Conversion Studio integration helpers
	void NotifyExternalStatus(const tWString& asMsg, bool abIsError = false, bool abIsSuccess = false);
	void OpenNewProjectDialog(bool abDefaultFullConversion = false);
	bool UpgradeSelectedStoryToFullConversion();
	bool LaunchActiveFullConversion(bool abDevSkipMenu);

protected:
	void OnInit();
	void OnInitLayout();
	void OnUpdate(float afTimeStep);
	void OnSetActive(bool abX);
	void OnChangeSize();

	// Layout & visual helpers
	void UpdateLayout();
	void SetStatus(const tWString& asMsg, bool abIsError = false, bool abIsSuccess = false);

	// Story scanning & I/O
	void ScanCustomStories();
	void LoadSelectedStoryDetails();
	void ScanStoryMaps();
	void ScanStoryAssets();
	void ScanAssetsRecursive(const tWString& asBaseDir, const tWString& asRelPrefix, int alDepth);

	void PopulateMapList();
	void UpdateSelectedMapInspector();
	void UpdateStoryHealth();
	void PopulateAssetList();

	bool WriteStarterMapFile(const tWString& asMapPath, const tString& asStartPosName);
	bool WriteStarterHpsFile(const tWString& asHpsPath, const tString& asMapFileName);
	bool WriteStoryConfig(const cProjectStoryInfo& aInfo);
	bool ReadExtraLangDescription(const tWString& asStoryDir, tWString& asOutDesc);
	bool WriteExtraLangDescription(const tWString& asStoryDir, const tWString& asDesc);
	bool InspectMapXml(const tWString& asMapPath, int& alEntities, int& alStatics, int& alLights, int& alAreas, tStringVec& avStartAreas);
	int CountFileLines(const tWString& asPath);
	bool LaunchMapInDevMode(const cProjectStoryInfo& aStory, const tWString& asMapFileName, const tWString& asMapFullPath);
	void RunDeepStoryValidation();
	bool ExportStoryToZip(const cProjectStoryInfo& aStory, const tWString& asZipOutPath, int& alOutFileCount, unsigned long long& alOutBytes);

	// New Story / Full Conversion modal dialog & scaffolding
	void OpenNewStoryDialog();
	void CloseNewStoryDialog();
	void SwitchSubTab(int alTabIdx);
	bool ScaffoldFullConversion(const tWString& asFolderName, const tWString& asTitle, const tWString& asAuthor,
								const tString& asFirstMapStem, const cProjectStoryInfo* apUpgradeFromStory = NULL);
	bool LaunchAmnesiaWithInitCfg(const tString& asInitCfgRelPath, const tWString& asStatusLabel);

	// Callbacks - Sub-Tab Bar
	bool SubTab_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(SubTab_Pressed);
	bool NewProjectType_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(NewProjectType_Changed);

	// Callbacks - Top Bar
	bool StoryCombo_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(StoryCombo_Changed);

	bool BtnNewStory_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnNewStory_Pressed);

	bool BtnRefresh_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnRefresh_Pressed);

	bool BtnCleanCache_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnCleanCache_Pressed);

	bool BtnOpenFolder_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnOpenFolder_Pressed);

	bool BtnPlayStoryDev_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnPlayStoryDev_Pressed);

	bool BtnExportZip_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnExportZip_Pressed);

	bool BtnBundlePacks_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnBundlePacks_Pressed);

	bool BtnDeepValidate_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnDeepValidate_Pressed);

	bool HealthIssueList_DoubleClick(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(HealthIssueList_DoubleClick);

	bool BtnPlayMapDev_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnPlayMapDev_Pressed);

	// Callbacks - Left Column (Maps & Scripts)
	bool MapSearch_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(MapSearch_Changed);

	bool BtnCreateMap_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnCreateMap_Pressed);

	bool MapNameInput_Enter(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(MapNameInput_Enter);

	bool MapList_SelectionChange(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(MapList_SelectionChange);

	bool MapList_DoubleClick(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(MapList_DoubleClick);

	bool BtnOpenMap_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnOpenMap_Pressed);

	bool BtnEditHps_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnEditHps_Pressed);

	bool BtnSetStartMap_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnSetStartMap_Pressed);

	bool BtnCreateHps_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnCreateHps_Pressed);

	bool BtnDuplicateMap_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnDuplicateMap_Pressed);

	bool BtnDeleteMap_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnDeleteMap_Pressed);

	bool DeleteMapConfirm_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(DeleteMapConfirm_Callback);

	// Callbacks - Middle Column (Story Settings & Lang)
	bool BtnSaveSettings_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnSaveSettings_Pressed);

	bool BtnEditLang_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnEditLang_Pressed);

	bool BtnUseDetectedStartPos_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnUseDetectedStartPos_Pressed);

	// Callbacks - Right Column (Assets)
	bool AssetFilter_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AssetFilter_Changed);

	bool AssetList_DoubleClick(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AssetList_DoubleClick);

	bool BtnOpenAsset_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnOpenAsset_Pressed);

	bool BtnCreateAssetDirs_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnCreateAssetDirs_Pressed);

	// Callbacks - New Story Modal
	bool NewStoryCreate_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(NewStoryCreate_Pressed);

	bool NewStoryCancel_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(NewStoryCancel_Pressed);

	bool NewStoryWindow_Close(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(NewStoryWindow_Close);

	////////////////////////////////////////////////////////////////
	// Data
	tWString msCustomStoriesRoot;
	std::vector<cProjectStoryInfo> mvStories;
	int mlSelectedStory;
	bool mbSyncingStoryCombo;

	std::vector<cProjectMapEntry> mvMaps;
	std::vector<int> mvFilteredMapIndices;
	int mlPendingDeleteMapIdx;
	tString msDetectedStartPos;

	std::vector<cProjectAssetEntry> mvAssets;
	std::vector<int> mvFilteredAssetIndices;
	std::vector<cProjectHealthIssue> mvHealthIssues;

	// Widgets - Top Action Bar
	cWidgetFrame* mpTopBar;
	cWidgetFrame* mpTopBarDivider;
	cWidgetLabel* mpLblStory;
	cWidgetComboBox* mpCmbStory;
	cWidgetButton* mpBtnNewStory;
	cWidgetButton* mpBtnRefresh;
	cWidgetButton* mpBtnCleanCache;
	cWidgetButton* mpBtnOpenFolder;
	cWidgetButton* mpBtnPlayStoryDev;
	cWidgetButton* mpBtnExportZip;
	cWidgetButton* mpBtnBundlePacks;
	cWidgetLabel* mpLblStoryPath;

	// Widgets - Sub-Tab Bar (Overview | Full Conversion Settings)
	cWidgetFrame* mpSubTabBar;
	cWidgetFrame* mpSubTabDivider;
	cWidgetButton* mpBtnSubTabOverview;
	cWidgetButton* mpBtnSubTabFC;
	cWidgetFrame* mpSubTabAccentOverview;
	cWidgetFrame* mpSubTabAccentFC;
	cWidgetLabel* mpLblProjectTypeBadge;
	int mlActiveSubTab;
	cProjectFullConversionPanel* mpFcPanel;

	// Widgets - Left Column (Maps & Scripts)
	cWidgetFrame* mpLeftPanel;
	cWidgetLabel* mpLblMapsHeader;
	cWidgetLabel* mpLblMapsCount;
	cWidgetFrame* mpLeftDivider;
	cWidgetTextBox* mpTxtNewMapName;
	cWidgetButton* mpBtnCreateMap;
	cWidgetTextBox* mpTxtMapSearch;
	cWidgetListBox* mpLstMaps;
	cWidgetButton* mpBtnPlayMapDev;
	cWidgetButton* mpBtnOpenMap;
	cWidgetButton* mpBtnEditHps;
	cWidgetButton* mpBtnSetStartMap;
	cWidgetButton* mpBtnCreateHps;
	cWidgetButton* mpBtnDuplicateMap;
	cWidgetButton* mpBtnDeleteMap;
	cWidgetFrame* mpInspectorFrame;
	cWidgetLabel* mpLblInspectorTitle;
	cWidgetLabel* mpLblInspectorBody;

	// Widgets - Middle Column (Story Settings & Health)
	cWidgetFrame* mpMidPanel;
	cWidgetLabel* mpLblSettingsHeader;
	cWidgetFrame* mpMidDivider;
	cWidgetLabel* mpLblSetName;
	cWidgetTextBox* mpTxtSetName;
	cWidgetLabel* mpLblSetAuthor;
	cWidgetTextBox* mpTxtSetAuthor;
	cWidgetLabel* mpLblSetMapsDir;
	cWidgetTextBox* mpTxtSetMapsDir;
	cWidgetLabel* mpLblSetStartMap;
	cWidgetTextBox* mpTxtSetStartMap;
	cWidgetLabel* mpLblSetStartPos;
	cWidgetTextBox* mpTxtSetStartPos;
	cWidgetButton* mpBtnPickStartPos;
	cWidgetLabel* mpLblSetImg;
	cWidgetTextBox* mpTxtSetImg;
	cWidgetLabel* mpLblSetDesc;
	cWidgetTextBox* mpTxtSetDesc;
	cWidgetButton* mpBtnSaveSettings;
	cWidgetButton* mpBtnEditLang;
	cWidgetFrame* mpHealthFrame;
	cWidgetLabel* mpLblHealthTitle;
	cWidgetButton* mpBtnDeepValidate;
	cWidgetLabel* mpLblHealthBody;
	cWidgetListBox* mpLstHealthIssues;

	// Widgets - Right Column (Story Assets)
	cWidgetFrame* mpRightPanel;
	cWidgetLabel* mpLblAssetsHeader;
	cWidgetLabel* mpLblAssetsCount;
	cWidgetFrame* mpRightDivider;
	cWidgetComboBox* mpCmbAssetCategory;
	cWidgetTextBox* mpTxtAssetSearch;
	cWidgetListBox* mpLstAssets;
	cWidgetButton* mpBtnOpenAsset;
	cWidgetButton* mpBtnCreateAssetDirs;

	// Widgets - Bottom Status Bar
	cWidgetFrame* mpStatusBar;
	cWidgetFrame* mpStatusDivider;
	cWidgetLabel* mpLblStatus;

	// Widgets - New Project Modal
	cWidgetWindow* mpNewStoryWin;
	cWidgetButton* mpBtnTypeCS;
	cWidgetButton* mpBtnTypeFC;
	cWidgetLabel* mpLblNewProjectHint;
	cWidgetTextBox* mpTxtNewStoryFolder;
	cWidgetTextBox* mpTxtNewStoryTitle;
	cWidgetTextBox* mpTxtNewStoryAuthor;
	cWidgetTextBox* mpTxtNewStoryFirstMap;
	cWidgetButton* mpBtnNewStoryOk;
	cWidgetButton* mpBtnNewStoryCancel;
	bool mbNewProjectIsFC;
	bool mbPendingCloseNewStory;
};

//--------------------------------------------------------------------

#endif // HPL2_TOOLHUB_PROJECT_OVERVIEW_WINDOW_H
