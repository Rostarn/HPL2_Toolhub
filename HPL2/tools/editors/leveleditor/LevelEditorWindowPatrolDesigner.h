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

#ifndef LEVEL_EDITOR_WINDOW_PATROL_DESIGNER_H
#define LEVEL_EDITOR_WINDOW_PATROL_DESIGNER_H

#include "../common/EditorWindow.h"

#include <map>
#include <vector>

class cEditorWindowViewport;

//--------------------------------------------------------------------

struct cPatrolWaypoint
{
	tString msNodeName;
	float mfWaitTime;
	tString msAnimation;

	cPatrolWaypoint()
		: mfWaitTime(0.0f)
	{}
};

struct cEnemyPatrolPlan
{
	std::vector<cPatrolWaypoint> mvWaypoints;
	bool mbLoop;
	int mlTriggerMode; // 0 = Function Only, 1 = OnStart, 2 = OnEnter

	cEnemyPatrolPlan()
		: mbLoop(true)
		, mlTriggerMode(1)
	{}
};

//--------------------------------------------------------------------

class cLevelEditorWindowPatrolDesigner : public iEditorWindowPopUp
{
public:
	cLevelEditorWindowPatrolDesigner(iEditorBase* apEditor);
	~cLevelEditorWindowPatrolDesigner();

	bool IsPlacingWaypoints() { return IsActive() && mbPlacingWaypoints; }
	bool ShouldDrawOverlay() { return IsActive() || mbAlwaysShowOverlay; }
	void StopPlacingWaypoints();
	void Reset();

	// Called by cLevelEditor when user clicks in 3D viewport while placing waypoints
	bool HandleViewportMouseDown(cEditorWindowViewport* apViewport, int alButtons);

	// Called by cLevelEditor::DrawCustomOverlays inside OnPostTranslucentDraw
	void DrawViewportOverlay(cEditorWindowViewport* apViewport, cRendererCallbackFunctions* apFunctions);

	void RefreshEnemyList();

protected:
	void OnInitLayout();
	void OnSetActive(bool abX);
	void OnUpdate(float afTimeStep);

	void CommitPendingInspectorEdits(int alTargetIdx);

	tString GetSelectedEnemyName() const;
	cEnemyPatrolPlan* GetActivePlan();
	const cEnemyPatrolPlan* GetActivePlan() const;

	iEntityWrapper* FindEntityByName(const tString& asName) const;
	cVector3f PickFloorPosition(cEditorWindowViewport* apViewport) const;
	tString CreatePathNodeAt(const cVector3f& avPos);

	void RebuildWaypointTable(int alSelectIdx = -1);
	void UpdateWaypointInspector();
	void TryImportPatrolFromHps(const tString& asEnemyName, bool abOverwrite);
	void SetStatus(const tWString& asMsg, bool abIsError = false);

	tString BuildGeneratedAngelScript(const tString& asEnemyName, const cEnemyPatrolPlan& aPlan, tString& asOutFuncName) const;

	// Drawing helpers
	void DrawArrowSegment(iLowLevelGraphics* apGfx, const cVector3f& avFrom, const cVector3f& avTo,
						  const cColor& aCol, bool abDashed = false) const;
	void DrawGroundRing(iLowLevelGraphics* apGfx, const cVector3f& avCenter, float afRadius, const cColor& aCol) const;

	// Callbacks
	bool EnemyCombo_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(EnemyCombo_Changed);

	bool ShowAllEnts_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ShowAllEnts_Changed);

	bool BtnUseSelectedEnemy_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnUseSelectedEnemy_Pressed);

	bool BtnFocusEnemy_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnFocusEnemy_Pressed);

	bool BtnPlaceMode_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnPlaceMode_Pressed);

	bool BtnAddSelectedNodes_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnAddSelectedNodes_Pressed);

	bool BtnImportHps_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnImportHps_Pressed);

	bool WaypointList_SelectionChange(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(WaypointList_SelectionChange);

	bool WaypointList_DoubleClick(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(WaypointList_DoubleClick);

	bool WaitTime_Commit(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(WaitTime_Commit);

	bool AnimCombo_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AnimCombo_Changed);

	bool BtnMoveUp_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnMoveUp_Pressed);

	bool BtnMoveDown_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnMoveDown_Pressed);

	bool BtnRemoveWp_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnRemoveWp_Pressed);

	bool BtnClearPath_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnClearPath_Pressed);

	bool LoopCheck_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(LoopCheck_Changed);

	bool AlwaysShow_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AlwaysShow_Changed);

	bool TriggerCombo_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(TriggerCombo_Changed);

	bool BtnSyncScript_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnSyncScript_Pressed);

	bool BtnClose_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnClose_Pressed);

	cWidgetComboBox* mpCmbEnemy;
	cWidgetCheckBox* mpChkShowAll;
	cWidgetButton* mpBtnUseSelected;
	cWidgetButton* mpBtnFocusEnemy;

	cWidgetButton* mpBtnPlaceMode;
	cWidgetButton* mpBtnAddSelectedNodes;
	cWidgetButton* mpBtnImportHps;

	cWidgetMultiPropertyListBox* mpLstWaypoints;

	cWidgetFrame* mpWpCardFrame;
	cWidgetTextBox* mpTxtWaitTime;
	cWidgetComboBox* mpCmbAnim;
	cWidgetButton* mpBtnMoveUp;
	cWidgetButton* mpBtnMoveDown;
	cWidgetButton* mpBtnRemoveWp;
	cWidgetButton* mpBtnClearPath;

	cWidgetCheckBox* mpChkLoop;
	cWidgetCheckBox* mpChkAlwaysShow;
	cWidgetComboBox* mpCmbTrigger;

	cWidgetButton* mpBtnSyncScript;
	cWidgetButton* mpBtnClose;
	cWidgetLabel* mpLblStatus;

	std::vector<tString> mvEnemyNames;
	std::map<tString, cEnemyPatrolPlan> mmapPlans;
	bool mbPlacingWaypoints;
	bool mbAlwaysShowOverlay;
	bool mbSyncingUI;
	int mlInspectedWpIdx;
	bool mbHasHoverPos;
	cVector3f mvHoverPos;
};

//--------------------------------------------------------------------

#endif // LEVEL_EDITOR_WINDOW_PATROL_DESIGNER_H
