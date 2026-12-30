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

#ifndef HPL2_TOOLHUB_PROJECT_FULL_CONVERSION_PANEL_H
#define HPL2_TOOLHUB_PROJECT_FULL_CONVERSION_PANEL_H

#include "ProjectOverviewWindow.h"
#include <map>
#include <utility>
#include <vector>

class cProjectInventoryDesigner;
class cProjectMainMenuDesigner;
class cProjectJournalDesigner;

//--------------------------------------------------------------------

class cProjectFullConversionPanel
{
public:
	cProjectFullConversionPanel(cProjectOverviewWindow* apOwner, iEditorBase* apEditor, cGuiSet* apSet, iWidget* apParent);
	~cProjectFullConversionPanel();

	void InitLayout();
	void SetBounds(const cVector3f& avPos, const cVector2f& avSize);
	void SetVisible(bool abVisible);
	bool IsVisible() const { return mbVisible; }
	void ApplyTheme();
	void Update(float afTimeStep);

	// Bind active project (either a Full Conversion or a Custom Story to show Upgrade card)
	void BindProject(const cProjectStoryInfo* apProject);
	void ReloadConfigsFromDisk();
	bool SaveAllConfigs();
	void StopAllAudition();
	void NotifyChildDirty() { MarkDirty(true); }

	// Shared FC helpers callable from ProjectOverviewWindow too
	static bool GenerateLaunchersForFC(const tWString& asGameDir, const cProjectStoryInfo& aInfo);
	static bool EnsureInventoryHps(const cProjectStoryInfo& aInfo, tWString& asOutPath);

protected:
	enum eFcSection
	{
		eFcSec_Core = 0,
		eFcSec_Player,
		eFcSec_MenuInv,
		eFcSec_InvDesigner,
		eFcSec_Count
	};

	void SelectSection(eFcSection aSec);
	void UpdateInnerLayout();
	void LoadCoreAndResources(const cProjectStoryInfo& aInfo);
	void LoadGameCfg(const cProjectStoryInfo& aInfo);
	void LoadMenuCfg(const cProjectStoryInfo& aInfo);

	bool SaveCoreAndResources(const cProjectStoryInfo& aInfo);
	bool SaveGameCfg(const cProjectStoryInfo& aInfo);
	bool SaveMenuCfg(const cProjectStoryInfo& aInfo);

	void UpdateLanternColorPreview();
	void RefreshLanternIconPreview();
	void DestroyLanternIconGfx();
	tWString ResolveEntityOrIconPath(const tString& asName, const tWString& asSubHint) const;
	tWString GetPlayerPresetsDir() const;
	void RefreshCustomPlayerPresetsList();
	bool SaveCustomPlayerPreset(const tWString& asName);
	bool LoadCustomPlayerPreset(const tWString& asName);
	void AuditionAudioForButton(iWidget* apBtn, const tString& asSoundName, bool abForceMusic);
	void SyncAuditionButtonsUI();
	void SetAuditionVolumePct(float afPct);
	void OpenFilePickerForTextBox(cWidgetTextBox* apTarget, const tWString& asSubDir,
								  const tWString& asCatName, const tWString& asFilterList,
								  bool abStoreRelativeToGame = false);
	void MarkDirty(bool abDirty = true);

	// Callbacks - Header Actions
	bool BtnSaveFC_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnSaveFC_Pressed);
	bool BtnReloadFC_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnReloadFC_Pressed);
	bool BtnGenLaunchers_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnGenLaunchers_Pressed);
	bool BtnPlayFullMenu_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnPlayFullMenu_Pressed);
	bool BtnPlayFcDev_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnPlayFcDev_Pressed);

	// Callbacks - Upgrade Card (when a Custom Story is selected)
	bool BtnUpgradeStory_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnUpgradeStory_Pressed);
	bool BtnCreateNewFC_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnCreateNewFC_Pressed);

	// Callbacks - Left Navigation Rail
	bool NavBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(NavBtn_Pressed);

	// Callbacks - Core & Resources
	bool BtnAddResDir_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnAddResDir_Pressed);
	bool BtnRemResDir_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnRemResDir_Pressed);
	bool BtnSyncResDirs_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnSyncResDirs_Pressed);
	bool BtnOpenFcLang_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnOpenFcLang_Pressed);
	bool BtnOpenFcBaseLang_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnOpenFcBaseLang_Pressed);

	// Callbacks - Lantern & Darkness
	bool BtnPickLanternCol_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnPickLanternCol_Pressed);
	bool LanternCol_Picked(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(LanternCol_Picked);
	bool LanternPreset_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(LanternPreset_Pressed);

	// Callbacks - Player Presets, Lantern Entity & Audio Controls
	bool PlayerPreset_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PlayerPreset_Pressed);
	bool BtnSaveCustomPreset_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnSaveCustomPreset_Pressed);
	bool BtnLoadCustomPreset_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnLoadCustomPreset_Pressed);
	bool BtnDelCustomPreset_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnDelCustomPreset_Pressed);
	bool BtnBrowseLanternEnt_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnBrowseLanternEnt_Pressed);
	bool BtnOpenLanternModel_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnOpenLanternModel_Pressed);
	bool ModelBusy_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ModelBusy_Callback);
	bool LanternIcon_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(LanternIcon_OnDraw);

	bool AudioVol_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AudioVol_Changed);
	bool AudioPause_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AudioPause_Pressed);
	bool AudioStop_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AudioStop_Pressed);

	// Callbacks - Generic Sound Test / File Browse / Field Modified
	bool SoundTest_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(SoundTest_Pressed);
	bool SoundBrowse_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(SoundBrowse_Pressed);
	bool AssetBrowse_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AssetBrowse_Pressed);
	bool FilePicker_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(FilePicker_Callback);
	bool Field_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Field_Changed);

	// Callbacks - Inventory & Menu Quick Actions
	bool BtnEditInvHps_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnEditInvHps_Pressed);
	bool BtnOpenMenuMap_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnOpenMenuMap_Pressed);
	bool BtnOpenInvDesigner_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnOpenInvDesigner_Pressed);
	bool UiStudioTabBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(UiStudioTabBtn_Pressed);
	void SelectUiStudioTab(int alTabIdx);

	////////////////////////////////////////////////////////////////
	cProjectOverviewWindow* mpOwner;
	iEditorBase* mpEditor;
	cGuiSet* mpSet;
	iWidget* mpParent;

	cGuiGfxElement* mpWhiteGfx;
	cGuiGfxElement* mpLanternIconGfx;
	bool mbVisible;
	bool mbHasFC;
	bool mbDirty;
	bool mbSyncing;
	eFcSection mActiveSection;
	cProjectStoryInfo mBoundProject;
	cColor mLanternColor;

	// Live Audition state (dynamic Play <-> Stop + Pause + Volume)
	iWidget* mpActiveAuditionBtn;
	bool mbAuditionIsMusic;
	bool mbAuditionPaused;
	cSoundEntry* mpAuditionEntry;
	int mlAuditionEntryId;
	float mfAuditionVolume;

	// File picker state
	tWStringVec mvPickerFiles;
	cWidgetTextBox* mpPickerTargetBox;
	bool mbPickerStoreRelToGame;
	bool mbPickerIsLanternEntity;

	// Root & Header
	cWidgetFrame* mpRoot;
	cWidgetFrame* mpHeaderBar;
	cWidgetFrame* mpHeaderDivider;
	cWidgetLabel* mpLblHeaderTitle;
	cWidgetLabel* mpLblHeaderSub;
	cWidgetButton* mpBtnSaveFC;
	cWidgetButton* mpBtnReloadFC;
	cWidgetButton* mpBtnGenLaunchers;
	cWidgetButton* mpBtnPlayFullMenu;
	cWidgetButton* mpBtnPlayFcDev;

	// Upgrade Card (shown when a Custom Story or no project is selected)
	cWidgetFrame* mpUpgradeBackdrop;
	cWidgetFrame* mpUpgradeCard;
	cWidgetFrame* mpUpgradeAccent;
	cWidgetLabel* mpLblUpgradeBadge;
	cWidgetLabel* mpLblUpgradeTitle;
	cWidgetLabel* mpLblUpgradeBody;
	cWidgetButton* mpBtnUpgradeStory;
	cWidgetButton* mpBtnCreateNewFC;

	// Main FC Studio Body (Left Nav Rail + Right Content Area)
	cWidgetFrame* mpNavRail;
	cWidgetFrame* mpNavDivider;
	cWidgetLabel* mpLblNavHeader;
	cWidgetButton* mvBtnNav[eFcSec_Count];
	cWidgetFrame* mvNavAccent[eFcSec_Count];
	cWidgetLabel* mpLblNavFooter;

	cWidgetFrame* mpContentHost;
	cWidgetFrame* mvSecFrames[eFcSec_Count];

	// ---- Section 0: Core & Resources ----
	cWidgetFrame* mpCardCoreInfo;
	cWidgetLabel* mpLblCoreInfoTitle;
	cWidgetTextBox* mpTxtFcGameName;
	cWidgetTextBox* mpTxtFcSaveFolder;
	cWidgetTextBox* mpTxtFcStartMap;
	cWidgetTextBox* mpTxtFcStartFolder;
	cWidgetTextBox* mpTxtFcStartPos;
	cWidgetCheckBox* mpChkFcHardMode;
	cWidgetButton* mpBtnOpenFcLang;
	cWidgetButton* mpBtnOpenFcBaseLang;

	cWidgetFrame* mpCardResources;
	cWidgetLabel* mpLblResTitle;
	cWidgetListBox* mpLstResDirs;
	cWidgetTextBox* mpTxtNewResDir;
	cWidgetButton* mpBtnAddResDir;
	cWidgetButton* mpBtnRemResDir;
	cWidgetButton* mpBtnSyncResDirs;
	std::vector<tString> mvResourcePaths;

	// ---- Player Settings: Character Presets & Custom Profiles ----
	cWidgetFrame* mpCardPlayerPresets;
	cWidgetLabel* mpLblPlayerPresetsTitle;
	cWidgetButton* mvBtnPlayerPreset[3]; // Daniel, Justine, Oswald Mandus (AMFP)
	cWidgetComboBox* mpCmbCustomPresets;
	cWidgetTextBox* mpTxtCustomPresetName;
	cWidgetButton* mpBtnSaveCustomPreset;
	cWidgetButton* mpBtnLoadCustomPreset;
	cWidgetButton* mpBtnDelCustomPreset;
	tWStringVec mvCustomPresetNames;

	// ---- Player Settings: Lantern & Darkness ----
	cWidgetFrame* mpCardLantern;
	cWidgetLabel* mpLblLanternTitle;
	cWidgetFrame* mpFrmLanternIconCard;
	cWidgetFrame* mpFrmLanternIcon;
	cWidgetTextBox* mpTxtLanternEntity;
	cWidgetButton* mpBtnBrowseLanternEnt;
	cWidgetButton* mpBtnOpenLanternModel;
	cWidgetLabel* mpLblLanternIconName;
	cWidgetFrame* mpFrmLanternSwatchBorder;
	cWidgetFrame* mpFrmLanternSwatch;
	cWidgetButton* mpBtnPickLanternCol;
	cWidgetTextBox* mpTxtLanternR;
	cWidgetTextBox* mpTxtLanternG;
	cWidgetTextBox* mpTxtLanternB;
	cWidgetTextBox* mpTxtLanternRadius;
	cWidgetTextBox* mpTxtLanternOilSpeed;
	cWidgetTextBox* mpTxtLanternFadeOil;
	cWidgetCheckBox* mpChkLanternShadows;
	cWidgetTextBox* mpTxtLanternOffX;
	cWidgetTextBox* mpTxtLanternOffY;
	cWidgetTextBox* mpTxtLanternOffZ;
	cWidgetTextBox* mpTxtLanternGobo;
	cWidgetButton* mpBtnBrowseGobo;
	cWidgetButton* mvBtnLanternPreset[4];

	cWidgetFrame* mpCardDarkness;
	cWidgetLabel* mpLblDarknessTitle;
	cWidgetTextBox* mpTxtDarkMinLight;
	cWidgetTextBox* mpTxtDarkSanityLoss;
	cWidgetTextBox* mpTxtDarkRadiusAdd;
	cWidgetTextBox* mpTxtDarkLoopSnd;
	cWidgetTextBox* mpTxtLanternOnSnd;
	cWidgetTextBox* mpTxtLanternOffSnd;
	cWidgetTextBox* mpTxtLanternEmptySnd;
	cWidgetTextBox* mpTxtLanternDisSnd;

	// ---- Player Settings: Body & Movement ----
	cWidgetFrame* mpCardPlayerBody;
	cWidgetLabel* mpLblPlayerBodyTitle;
	cWidgetTextBox* mpTxtPlFov;
	cWidgetTextBox* mpTxtPlNearClip;
	cWidgetTextBox* mpTxtPlFarClip;
	cWidgetTextBox* mpTxtPlSizeX;
	cWidgetTextBox* mpTxtPlSizeY;
	cWidgetTextBox* mpTxtPlSizeZ;
	cWidgetTextBox* mpTxtPlCrouchY;
	cWidgetTextBox* mpTxtPlCamAddY;
	cWidgetTextBox* mpTxtPlMass;
	cWidgetTextBox* mpTxtPlGravityY;

	cWidgetFrame* mpCardPlayerMove;
	cWidgetLabel* mpLblPlayerMoveTitle;
	cWidgetTextBox* mpTxtPlFwdSpeed;
	cWidgetTextBox* mpTxtPlBackSpeed;
	cWidgetTextBox* mpTxtPlSideSpeed;
	cWidgetTextBox* mpTxtPlRunMul;
	cWidgetTextBox* mpTxtPlCrouchMul;
	cWidgetTextBox* mpTxtPlJumpForce;
	cWidgetTextBox* mpTxtPlMaxStep;
	cWidgetTextBox* mpTxtPlSanityRegain;
	cWidgetTextBox* mpTxtPlSanityFxStart;
	cWidgetTextBox* mpTxtPlSanityLow;
	cWidgetTextBox* mpTxtPlNearEnemyDrain;
	cWidgetTextBox* mpTxtPlFallMinSpeed;
	cWidgetTextBox* mpTxtPlFallMinDmg;

	// ---- Player Settings: Character, Horror & Death Sounds ----
	struct sSoundRow
	{
		tString msSection;
		tString msKey;
		tWString msLabel;
		cWidgetLabel* mpLbl;
		cWidgetTextBox* mpTxt;
		cWidgetButton* mpBtnBrowse;
		cWidgetButton* mpBtnTest;
	};
	cWidgetFrame* mpCardCharSfx;
	cWidgetLabel* mpLblCharSfxTitle;
	cWidgetTextBox* mpTxtPlayerAudioVol;
	cWidgetButton* mpBtnPlayerAudioStop;
	std::vector<sSoundRow> mvSoundRows;
	// Map button pointer -> textbox pointer for Lantern/Menu sound Browse/Test rows too
	std::map<iWidget*, cWidgetTextBox*> mmapTestBtnToBox;
	std::map<iWidget*, cWidgetTextBox*> mmapBrowseSndBtnToBox;
	std::map<iWidget*, std::pair<cWidgetTextBox*, int> > mmapAssetBrowseBtn; // (box, kind: 0=map, 1=music, 2=image, 3=gobo)

	// ---- Section 2: Inventory & Main Menu ----
	cWidgetFrame* mpCardMainMenu;
	cWidgetLabel* mpLblMainMenuTitle;
	cWidgetTextBox* mpTxtMenuBgMap;
	cWidgetButton* mpBtnBrowseMenuMap;
	cWidgetButton* mpBtnOpenMenuMap;
	cWidgetTextBox* mpTxtMenuMusic;
	cWidgetButton* mpBtnBrowseMenuMusic;
	cWidgetButton* mpBtnTestMenuMusic;
	cWidgetButton* mpBtnPauseMenuMusic;
	cWidgetTextBox* mpTxtMenuLogo;
	cWidgetButton* mpBtnBrowseMenuLogo;
	cWidgetTextBox* mpTxtMenuZoomSnd;
	cWidgetButton* mpBtnBrowseMenuZoom;
	cWidgetButton* mpBtnTestMenuZoom;
	cWidgetTextBox* mpTxtMenuAudioVol;
	cWidgetButton* mpBtnMenuAudioStop;
	cWidgetTextBox* mpTxtMenuBgFov;
	cWidgetCheckBox* mpChkMenuCommentary;

	cWidgetFrame* mpCardInventory;
	cWidgetLabel* mpLblInventoryTitle;
	cWidgetTextBox* mpTxtInvFadeIn;
	cWidgetTextBox* mpTxtInvFadeOut;
	cWidgetTextBox* mpTxtInvDefFont;
	cWidgetTextBox* mpTxtInvHdrFont;
	cWidgetTextBox* mpTxtGrabForce;
	cWidgetTextBox* mpTxtGrabTorque;
	cWidgetTextBox* mpTxtGrabMinMass;
	cWidgetTextBox* mpTxtGrabMaxMass;
	cWidgetButton* mpBtnEditInvHps;
	cWidgetButton* mpBtnOpenInvDesigner;

	// ---- Section 5: Unified Menu & UI Studio (Inventory | Main Menu | Journal & Notes) ----
	int mlActiveUiStudioTab; // 0=Inventory, 1=MainMenu, 2=Journal
	cWidgetFrame* mpUiStudioBar;
	cWidgetFrame* mpUiStudioBarDiv;
	cWidgetButton* mvBtnUiStudioTab[3];
	cProjectInventoryDesigner* mpInvDesigner;
	cProjectMainMenuDesigner* mpMainMenuDesigner;
	cProjectJournalDesigner* mpJournalDesigner;

	// Track all themed labels/cards for clean ApplyTheme() updates
	std::vector<cWidgetFrame*> mvThemedCards;
	std::vector<cWidgetFrame*> mvThemedDividers;
	std::vector<cWidgetLabel*> mvThemedTitles;
	std::vector<cWidgetLabel*> mvThemedMutedLabels;
	std::vector<cWidgetLabel*> mvThemedBodyLabels;
};

//--------------------------------------------------------------------

#endif // HPL2_TOOLHUB_PROJECT_FULL_CONVERSION_PANEL_H
