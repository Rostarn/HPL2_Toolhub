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

//--------------------------------------------------------------------

enum eToolhubTab
{
	eToolhubTab_Level = 0,
	eToolhubTab_Model,
	eToolhubTab_Material,
	eToolhubTab_Particle,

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
	cWidgetLabel* mpHintLabel;
	cWidgetLabel* mpScaleLabel;
	cWidgetComboBox* mpScaleCombo;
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
		mpReloadButton = NULL;
		mpQuitButton = NULL;
		for(int i=0; i<eToolhubTab_LastEnum; ++i)
		{
			mvTabButtons[i] = NULL;
			mvTabIndicators[i] = NULL;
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

	// iUpdateable overrides
	void Update(float afTimeStep);
	void OnDraw(float afFrameTime) {}
	void OnStart() {}
	void OnExit() {}

	void AppGotInputFocus();
	void AppGotMouseFocus();
	void AppLostMouseFocus();

	// iToolhubHost overrides
	void OnEditorSkinCreated(cGuiSkin* apSkin);
	void OnEditorPostInitLayout(iEditorBase* apEditor);
	void OnEditorResized(iEditorBase* apEditor);
	void OnEditorRequestExit(iEditorBase* apEditor);
	cGuiGfxElement* LoadEditorIcon(const tString& asLegacyTga, const cVector2f& avDisplaySize, const cVector3f& avOffset=0);

	static const float kfTabBarHeight;

protected:
	void ParseCommandLine(const tString& asCommandLine);
	void LoadConfig();
	void SaveConfig();
	void InitEngine();

	iEditorBase* CreateAndInitEditor(eToolhubTab aTab);
	int GetEditorTabIndex(iEditorBase* apEditor) const;
	void LayoutTabBar(int alTabIdx);
	void UpdateTabBarState();
	void ApplyScreenLayoutToAllEditors();
	void ReloadSharedAssets();
	int GetUiScaleIndex(float afScale) const;

	bool TabButton_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(TabButton_Pressed);

	bool ScaleCombo_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ScaleCombo_Changed);

	bool ReloadButton_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ReloadButton_Pressed);

	bool QuitButton_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(QuitButton_Pressed);

	bool ExitConfirm_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ExitConfirm_Callback);

	cEngine* mpEngine;
	cConfigFile* mpConfig;

	tWString msHomeDir;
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
};

#endif // HPL2_TOOLHUB_APP_H
