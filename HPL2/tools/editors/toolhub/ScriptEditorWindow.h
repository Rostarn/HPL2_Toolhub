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

#ifndef HPL2_TOOLHUB_SCRIPT_EDITOR_WINDOW_H
#define HPL2_TOOLHUB_SCRIPT_EDITOR_WINDOW_H

#include "../common/EditorWindow.h"
#include <set>
#include <vector>

//--------------------------------------------------------------------

struct cScriptUndoState
{
	std::vector<tString> mvLines;
	int mlCursorLine;
	int mlCursorCol;
};

struct cScriptFindMatch
{
	int mlLine;
	int mlCol;
	int mlLen;
};

struct cScriptMapObjectEntry
{
	tString msName;
	tString msCategory;
	tString msSubType;
	cVector3f mvPosition;

	cScriptMapObjectEntry() : mvPosition(0.0f) {}
};

//--------------------------------------------------------------------

class cScriptNodeWorkspace;
class cScriptEventWorkspace;

enum eScriptViewMode
{
	eScriptViewMode_Nodes = 0,
	eScriptViewMode_EventCreator = 1,
	eScriptViewMode_RawHps = 2
};

class cScriptEditorWindow : public iEditorWindow
{
public:
	cScriptEditorWindow(iEditorBase* apEditor);
	~cScriptEditorWindow();

	void FocusCodeCanvas();
	void OnResizeLayout(const cVector2f& avSize);

	bool HasUnsavedChanges() const { return mbModified; }
	const tWString& GetFilePath() const { return msFilePath; }

	void NewFromTemplate(const tWString& asTargetPath = _W(""), const tWString& asMapPath = _W(""));
	bool LoadFromFile(const tWString& asFilename, const tWString& asLinkedMapPath = _W(""));
	bool RestoreRecoveredFile(const tWString& asBackupPath, const tWString& asOriginalPath)
	{
		if(!LoadFromFile(asBackupPath)) return false;
		msFilePath = asOriginalPath;
		mbModified = true;
		UpdateHeaderAndStatus();
		return true;
	}
	bool SaveToFile(const tWString& asFilename);
	bool SaveAutosaveSnapshot(const tWString& asTargetPath) const;
	unsigned int GetAutosaveRevision() const;
	bool IsSafeForAutosave() const;
	bool TriggerSave();
	void SyncWithMapFile(const tWString& asMapPath, bool abForcePrompt = false);
	void RefreshMapObjects();

	void CheckScript();
	void StopEventPlayback();
	bool JumpToCodeSnippet(const tString& asNeedle);

	tString GetScriptText() const { return GetFullDocumentText(); }
	bool UpsertManagedCodeBlock(const tString& asTag, const tString& asCode,
								const tString& asHookFunc = "", const tString& asHookCallLine = "");

	// Live appearance & editor preferences
	void ApplyTheme();
	void SetCodeFont(const tString& asFontFile);
	const tString& GetCodeFontFile() const { return msCodeFontFile; }
	void SetFontSize(float afSize);
	float GetFontSize() const { return mfFontSize; }
	void SetTabSize(int alSpaces);
	int GetTabSize() const { return mlTabSpaces; }
	void SetShowLineNumbers(bool abShow);
	bool GetShowLineNumbers() const { return mbShowLineNumbers; }

protected:
	void OnInit();
	void OnInitLayout();
	void OnUpdate(float afTimeStep);
	void OnSetActive(bool abX);
	void OnChangeSize();

	// Layout helpers
	void UpdateLayout();
	void UpdateScrollbars();
	void EnsureCursorVisible();
	void UpdateHeaderAndStatus();
	void SetStatus(const tWString& asMsg, const cColor& aColor, int alErrorLine = -1, int alErrorCol = 0);

	// Document & cursor helpers
	void PushUndoState();
	void Undo();
	void Redo();
	void ClampCursor();
	void ClearSelection();
	void StartSelectionIfNeeded(bool abShift);
	bool GetOrderedSelection(int& alStartLine, int& alStartCol, int& alEndLine, int& alEndCol) const;
	void DeleteSelection();
	tString GetSelectedText() const;
	void InsertTextAtCursor(const tString& asText, bool abPushUndo = true);
	void InsertTextRaw(const tString& asText);
	tString GetFullDocumentText() const;
	void SetDocumentFromText(const tString& asText);

	void MoveCursorLeft(bool abShift, bool abCtrl);
	void MoveCursorRight(bool abShift, bool abCtrl);
	void MoveCursorUp(bool abShift);
	void MoveCursorDown(bool abShift);
	void IndentSelectionOrLine(bool abUnindent);
	void ToggleLineComment();

	// Coordinate conversion
	float GetGutterWidth() const;
	float GetLineHeight() const;
	tWString ExpandTabsW(const tString& asLine) const;
	int RawColToVisualCol(const tString& asLine, int alRawCol) const;
	float MeasureLinePrefix(const tString& asLine, int alRawCol) const;
	void ScreenPosToCursor(const cVector2f& avGlobalPos, int& alOutLine, int& alOutCol) const;

	// Rendering helpers
	void DrawCodeCanvas();
	void DrawSyntaxHighlightedLine(int alLineIdx, const tString& asLine, bool abInBlockCommentAtStart,
								   float afTextStartX, float afY, float afZ, float afMaxRightX);

	// Find helpers
	void SetFindBarVisible(bool abVisible);
	void UpdateFindMatches();
	void JumpToFindMatch(int alDelta);

	// Sidebar helpers
	void SetSidebarTab(int alTab);
	void PopulateMapObjectList();
	void PopulateApiList();
	void UpdateApiPreview();
	tString BuildFunctionCallSnippet(const char* apDecl) const;

	// Clipboard (SDL2)
	void CopyToClipboard(const tString& asText);
	tString PasteFromClipboard();

	// File dialogs
	void OpenFilePicker();
	void SaveFilePicker();
	void ExecutePendingAction();

	// Callbacks - Code canvas & scrollbars
	bool Canvas_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Canvas_OnDraw);

	bool Canvas_MouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Canvas_MouseDown);

	bool Canvas_MouseMove(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Canvas_MouseMove);

	bool Canvas_MouseUp(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Canvas_MouseUp);

	bool Canvas_MouseDoubleClick(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Canvas_MouseDoubleClick);

	bool Canvas_KeyPress(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Canvas_KeyPress);

	bool VSlider_Move(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(VSlider_Move);

	bool HSlider_Move(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(HSlider_Move);

	// Callbacks - Top toolbar
	bool BtnNew_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnNew_Pressed);

	bool BtnOpen_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnOpen_Pressed);

	bool BtnSave_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnSave_Pressed);

	bool BtnSaveAs_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnSaveAs_Pressed);

	bool BtnSyncMap_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnSyncMap_Pressed);

	bool BtnCheck_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnCheck_Pressed);

	bool BtnFind_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnFind_Pressed);

	bool BtnFontSmaller_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnFontSmaller_Pressed);

	bool BtnFontLarger_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnFontLarger_Pressed);

	bool BtnJumpSection_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnJumpSection_Pressed);

	// Callbacks - Find bar
	bool FindInput_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(FindInput_Changed);

	bool FindInput_Enter(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(FindInput_Enter);

	bool FindInput_KeyPress(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(FindInput_KeyPress);

	bool BtnFindPrev_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnFindPrev_Pressed);

	bool BtnFindNext_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnFindNext_Pressed);

	bool BtnFindClose_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnFindClose_Pressed);

	// Callbacks - Sidebar
	bool SidebarTab_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(SidebarTab_Pressed);

	bool MapRefresh_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(MapRefresh_Pressed);

	bool MapFilter_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(MapFilter_Changed);

	bool MapList_DoubleClick(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(MapList_DoubleClick);

	bool MapInsert_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(MapInsert_Pressed);

	bool ApiSearch_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ApiSearch_Changed);

	bool ApiList_SelectionChange(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ApiList_SelectionChange);

	bool ApiList_DoubleClick(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ApiList_DoubleClick);

	bool ApiInsert_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ApiInsert_Pressed);

	bool Snippet_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Snippet_Pressed);

	// Callbacks - Status bar error jump
	bool StatusBar_MouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(StatusBar_MouseDown);

	// Callbacks - Visual Nodes <-> Event Creator <-> Raw HPS mode switch
	void SetViewMode(eScriptViewMode aMode);
	void SetNodeMode(bool abNodeMode) { SetViewMode(abNodeMode ? eScriptViewMode_Nodes : eScriptViewMode_RawHps); }
	void SyncEventNamesToNodes();
	bool ModeSwitch_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ModeSwitch_OnDraw);

	bool ModeSwitch_MouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ModeSwitch_MouseDown);

	bool NodeWorkspace_Modified(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(NodeWorkspace_Modified);

	bool EventWorkspace_Modified(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(EventWorkspace_Modified);

	// Callbacks - Pickers & confirmation boxes
	bool OpenFilePicker_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(OpenFilePicker_Callback);

	bool SaveFilePicker_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(SaveFilePicker_Callback);

	bool UnsavedConfirm_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(UnsavedConfirm_Callback);

	////////////////////////////////////////////////////////////////
	// Data

	// Fonts & drawing gfx
	iFontData* mpCodeFont;
	cGuiGfxElement* mpWhiteGfx;
	tString msCodeFontFile;
	float mfFontSize;
	int mlTabSpaces;
	bool mbShowLineNumbers;

	// Document state
	std::vector<tString> mvLines;
	int mlCursorLine;
	int mlCursorCol;
	bool mbHasSelection;
	int mlAnchorLine;
	int mlAnchorCol;
	bool mbMouseDragging;
	float mfCaretBlinkTimer;
	bool mbCaretVisible;

	int mlScrollLine;
	float mfScrollX;
	bool mbUpdatingSliders;

	bool mbModified;
	tWString msFilePath;
	tWString msLinkedMapPath;
	tWString msLastScriptDir;

	// Undo / Redo
	std::vector<cScriptUndoState> mvUndoStack;
	std::vector<cScriptUndoState> mvRedoStack;

	// Syntax lookup sets
	std::set<tString> msetKeywords;
	std::set<tString> msetTypes;
	std::set<tString> msetApiFuncs;
	std::set<tString> msetCallbacks;

	// Error / status state
	int mlErrorLine;
	int mlErrorCol;

	// Find state
	bool mbFindVisible;
	tString msFindQuery;
	std::vector<cScriptFindMatch> mvFindMatches;
	int mlCurrentFindMatch;

	// Pending action after unsaved confirmation
	enum ePendingAction
	{
		ePendingAction_None,
		ePendingAction_New,
		ePendingAction_Open,
		ePendingAction_SyncMap
	};
	ePendingAction mPendingAction;
	tWString msPendingMapPath;

	// Picker destinations
	tWStringVec mvPickerLoadFiles;
	tWString msPickerSaveFile;

	// Sidebar data
	int mlSidebarTab; // 0 = Map Objects, 1 = Script API
	std::vector<cScriptMapObjectEntry> mvAllMapObjects;
	std::vector<tString> mvFilteredMapObjectNames;
	std::vector<int> mvFilteredApiIndices;

	// Widgets - Top bar
	cWidgetFrame* mpToolbarFrame;
	cWidgetFrame* mpToolbarDivider;
	cWidgetButton* mpBtnNew;
	cWidgetButton* mpBtnOpen;
	cWidgetButton* mpBtnSave;
	cWidgetButton* mpBtnSaveAs;
	cWidgetButton* mpBtnSyncMap;
	cWidgetButton* mpBtnCheck;
	cWidgetButton* mpBtnFind;
	cWidgetButton* mpBtnFontDown;
	cWidgetButton* mpBtnFontUp;
	cWidgetFrame* mpToolbarSep;
	cWidgetFrame* mpModeSwitchFrame;
	cWidgetButton* mpBtnJumpManual;
	cWidgetButton* mpBtnJumpNodes;
	cWidgetButton* mpBtnJumpEvents;
	cWidgetLabel* mpLblFilePath;

	// Visual Node & Event Creator Workspaces
	eScriptViewMode mViewMode;
	float mfModeSwitchAnim; // 0.0 = Nodes, 1.0 = Event Creator, 2.0 = Raw HPS
	cScriptNodeWorkspace* mpNodeWorkspace;
	cScriptEventWorkspace* mpEventWorkspace;

	// Widgets - Find bar
	cWidgetFrame* mpFindFrame;
	cWidgetLabel* mpLblFind;
	cWidgetTextBox* mpTxtFind;
	cWidgetButton* mpBtnFindPrev;
	cWidgetButton* mpBtnFindNext;
	cWidgetLabel* mpLblFindCount;
	cWidgetButton* mpBtnFindClose;

	// Widgets - Code editor area
	cWidgetFrame* mpCodeCanvas;
	cWidgetSlider* mpVSlider;
	cWidgetSlider* mpHSlider;

	// Widgets - Right sidebar
	cWidgetFrame* mpSidebarFrame;
	cWidgetFrame* mpSidebarDivider;
	cWidgetButton* mpBtnTabMapObjs;
	cWidgetButton* mpBtnTabApi;

	// Sidebar Tab 0: Map Objects
	cWidgetFrame* mpMapObjsPanel;
	cWidgetButton* mpBtnMapRefresh;
	cWidgetComboBox* mpCmbMapCategory;
	cWidgetTextBox* mpTxtMapSearch;
	cWidgetListBox* mpLstMapObjects;
	cWidgetLabel* mpLblMapHint;
	cWidgetButton* mpBtnMapInsert;

	// Sidebar Tab 1: Script API
	cWidgetFrame* mpApiPanel;
	cWidgetLabel* mpLblSnippets;
	cWidgetButton* mvSnippetButtons[4];
	cWidgetTextBox* mpTxtApiSearch;
	cWidgetListBox* mpLstApiFuncs;
	cWidgetFrame* mpApiPreviewFrame;
	cWidgetLabel* mpLblApiPreview;
	cWidgetButton* mpBtnApiInsert;

	// Widgets - Bottom status bar
	cWidgetFrame* mpStatusFrame;
	cWidgetFrame* mpStatusDivider;
	cWidgetLabel* mpLblStatusMsg;
	cWidgetLabel* mpLblCursorInfo;
};

//--------------------------------------------------------------------

#endif // HPL2_TOOLHUB_SCRIPT_EDITOR_WINDOW_H
