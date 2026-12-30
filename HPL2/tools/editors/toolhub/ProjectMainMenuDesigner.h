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

#ifndef HPL2_TOOLHUB_PROJECT_MAIN_MENU_DESIGNER_H
#define HPL2_TOOLHUB_PROJECT_MAIN_MENU_DESIGNER_H

#include "ProjectOverviewWindow.h"
#include <vector>

class cProjectFullConversionPanel;

//--------------------------------------------------------------------

class cProjectMainMenuDesigner
{
public:
	cProjectMainMenuDesigner(cProjectFullConversionPanel* apFcOwner, cProjectOverviewWindow* apProjOwner,
							 iEditorBase* apEditor, cGuiSet* apSet, iWidget* apParent);
	~cProjectMainMenuDesigner();

	void InitLayout();
	void SetBounds(const cVector3f& avPos, const cVector2f& avSize);
	void SetVisible(bool abVisible);
	void ApplyTheme();

	void BindProject(const cProjectStoryInfo& aInfo, bool abHasFC);
	void LoadFromMenuCfg(const tWString& asMenuCfgPath);
	bool SaveToMenuCfg(const tWString& asMenuCfgPath);
	bool IsModified() const { return mbModified; }
	void StopAllAuditionAudio();
	void ReloadPreviewAssets();

protected:
	enum eMenuElem
	{
		eMenuEl_Logo = 0,
		eMenuEl_Buttons,
		eMenuEl_Count
	};

	enum eWheelId
	{
		eMW_CamFov = 0,
		eMW_ZoomFov,
		eMW_LogoX,
		eMW_LogoY,
		eMW_LogoH,
		eMW_MenuX,
		eMW_MenuY,
		eMW_FontPct,
		eMW_FadeIn,
		eMW_FadeOut,
		eMW_AudioVol,
		eMW_Count
	};

	struct sScrubWheel
	{
		cWidgetFrame* mpFrame;
		tWString msLabel;
		tWString msSuffix;
		int mlMin;
		int mlMax;
		int mlStep;
		int mlValue;
		float mfTickPhase;
		bool mbHovered;
		sScrubWheel() : mpFrame(NULL), mlMin(0), mlMax(100), mlStep(1), mlValue(0), mfTickPhase(0.0f), mbHovered(false) {}
	};

	struct sMainMenuData
	{
		tString msBGScene;
		tString msMenuLogo;
		tString msTopMenuFont;
		tString msMusic;
		tString msZoomSound;

		cVector2f mvLogoRelPos;
		cVector2f mvLogoRelSize;
		cVector2f mvMenuRelPos;
		cVector2f mvMenuRelPosInGame;
		cVector2f mvMenuFontRelSize;

		float mfBgCamFov;
		float mfBgCamZoomedFov;
		float mfFadeInTime;
		float mfFadeOutFast;
		float mfFadeOutSlow;
		float mfTopFadeIn;
		float mfTopFadeOut;

		void SetDefaults();
	};

	void UpdateInnerLayout();
	void DestroyPreviewAssets();
	bool LoadImageAsRgba(const tWString& asSrcPath, int& alOutW, int& alOutH, std::vector<unsigned char>& avOutRgba);
	bool SaveRgbaToTga(const tWString& asOutPath, int alW, int alH, const std::vector<unsigned char>& avRgba);
	cGuiGfxElement* CreateGfxFromRgba(const std::vector<unsigned char>& avRgba, int alW, int alH);
	tWString ResolveAssetFile(const tString& asRelOrName, const tWString& asSubDirHint) const;

	void ComputeViewportRect(cVector2f& avOutOrigin, cVector2f& avOutSize) const;
	void GetLogoRelDims(float& afOutRelW, float& afOutRelH) const;
	float GetButtonsRelHeight() const;
	void GetLogoRect(const cVector2f& avOrig, const cVector2f& avSz, cVector2f& avPos, cVector2f& avBoxSz) const;
	void GetButtonsRect(const cVector2f& avOrig, const cVector2f& avSz, cVector2f& avPos, cVector2f& avBoxSz) const;
	void DrawWireRect(const cVector2f& avPos, const cVector2f& avSize, float afZ, float afThick, const cColor& aCol);

	void SyncInspectorFromData();
	void SyncWheelsFromData();
	void ApplyWheelValueToData(eWheelId aId, int alVal);
	void AuditionAudio(const tString& asFile, bool abIsMusic);
	void SyncAudioButtonsUI();
	void NotifyDirty();

	// Callbacks
	bool Canvas_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Canvas_OnDraw);
	bool Canvas_MouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Canvas_MouseDown);
	bool Canvas_MouseMove(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Canvas_MouseMove);
	bool Canvas_MouseUp(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Canvas_MouseUp);

	bool ModeBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ModeBtn_Pressed);
	bool GuidesChk_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(GuidesChk_Changed);
	bool BtnReset_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnReset_Pressed);

	bool Field_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Field_Changed);
	bool BrowseBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BrowseBtn_Pressed);
	bool FilePicker_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(FilePicker_Callback);
	bool BtnOpenMap_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnOpenMap_Pressed);
	bool BtnStockLogo_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnStockLogo_Pressed);
	bool AudioTestBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AudioTestBtn_Pressed);
	bool AudioPauseBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AudioPauseBtn_Pressed);

	bool Wheel_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Wheel_OnDraw);
	bool Wheel_MouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Wheel_MouseDown);
	bool Wheel_MouseMove(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Wheel_MouseMove);
	bool Wheel_MouseUp(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Wheel_MouseUp);
	bool Wheel_MouseEnter(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Wheel_MouseEnter);
	bool Wheel_MouseLeave(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Wheel_MouseLeave);

	////////////////////////////////////////////////////////////////
	cProjectFullConversionPanel* mpFcOwner;
	cProjectOverviewWindow* mpProjOwner;
	iEditorBase* mpEditor;
	cGuiSet* mpSet;
	iWidget* mpParent;

	cGuiGfxElement* mpWhiteGfx;
	cGuiGfxElement* mpTexLogo;
	iFontData* mpPreviewFont;
	cProjectStoryInfo mProject;
	bool mbHasFC;
	bool mbSyncing;

	sMainMenuData mData;
	bool mbInGamePauseMode;
	bool mbShowGuides;
	eMenuElem mSelectedEl;
	bool mbDragging;
	cVector2f mvDragGrabOffset;

	int mlActiveWheelDrag;
	float mfWheelDragStartX;
	int mlWheelDragStartVal;

	int mlActiveBrowseTarget; // 0=BGMap, 1=Logo, 2=Font, 3=Music, 4=ZoomSnd
	tWStringVec mvPickerFiles;

	// Widgets
	cWidgetFrame* mpRoot;

	cWidgetFrame* mpCanvasCard;
	cWidgetFrame* mpCanvasToolbar;
	cWidgetFrame* mpCanvasToolbarDiv;
	cWidgetButton* mpBtnModeTitle;
	cWidgetButton* mpBtnModePause;
	cWidgetCheckBox* mpChkGuides;
	cWidgetButton* mpBtnReset;
	cWidgetFrame* mpCanvasViewport;
	cWidgetLabel* mpLblCanvasHint;

	cWidgetFrame* mpInspectorCol;

	// Card 1: Background Scene & Camera
	cWidgetFrame* mpCardScene;
	cWidgetLabel* mpLblCardScene;
	cWidgetTextBox* mpTxtBgScene;
	cWidgetButton* mpBtnBrowseMap;
	cWidgetButton* mpBtnOpenMap;
	cWidgetLabel* mpLblCamTip;

	// Card 2: Top Logo Area
	cWidgetFrame* mpCardLogo;
	cWidgetLabel* mpLblCardLogo;
	cWidgetTextBox* mpTxtLogo;
	cWidgetButton* mpBtnSwapLogo;
	cWidgetButton* mpBtnStockLogo;

	// Card 3: Buttons, Font & Audio
	cWidgetFrame* mpCardButtons;
	cWidgetLabel* mpLblCardButtons;
	cWidgetTextBox* mpTxtFont;
	cWidgetButton* mpBtnBrowseFont;
	cWidgetTextBox* mpTxtMusic;
	cWidgetButton* mpBtnBrowseMusic;
	cWidgetButton* mpBtnTestMusic;
	cWidgetButton* mpBtnPauseMusic;
	cWidgetTextBox* mpTxtZoomSnd;
	cWidgetButton* mpBtnBrowseZoom;
	cWidgetButton* mpBtnTestZoom;

	bool mbModified;
	float mfPreviewVolume;
	bool mbMusicPlaying;
	bool mbMusicPaused;
	cSoundEntry* mpZoomSndEntry;
	int mlZoomSndId;

	sScrubWheel mvWheels[eMW_Count];

	std::vector<cWidgetFrame*> mvThemedCards;
	std::vector<cWidgetFrame*> mvThemedDividers;
	std::vector<cWidgetLabel*> mvThemedTitles;
	std::vector<cWidgetLabel*> mvThemedLabels;
	std::vector<cWidgetLabel*> mvThemedMuted;
};

//--------------------------------------------------------------------

#endif // HPL2_TOOLHUB_PROJECT_MAIN_MENU_DESIGNER_H
