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

#ifndef HPL2_TOOLHUB_LANG_EDITOR_WINDOW_H
#define HPL2_TOOLHUB_LANG_EDITOR_WINDOW_H

#include "../common/EditorWindow.h"

#include <vector>

//--------------------------------------------------------------------

struct cLangEntry
{
	tString msName;
	tString msPlainText; // Real '\n' line breaks; '[new_page]' on its own line
};

struct cLangCategory
{
	tString msName;
	std::vector<cLangEntry> mvEntries;
};

// Visual list row (pairs Note_X_Name+Note_X_Text, Diary_X_NameN+Diary_X_TextN, ItemName_X+ItemDesc_X)
struct cLangDisplayItem
{
	enum ePairKind
	{
		ePair_Single = 0,
		ePair_Note,
		ePair_Diary,
		ePair_Item
	};

	ePairKind mKind;
	tString msBaseId;       // e.g. "LibraryLetter" for Note_LibraryLetter_Name/_Text
	tString msTitleEntry;   // e.g. "Note_LibraryLetter_Name" (empty for Single)
	tString msBodyEntry;    // e.g. "Note_LibraryLetter_Text" (or sole entry for Single)
	tString msDiaryNum;     // e.g. "1" for Diary_X_Name1/_Text1
	tWString msLabel;       // Display text in Entries list
};

// Auto-detected element from live Level Editor map or matching .hps script
struct cLangDetectedElement
{
	enum eKind
	{
		eKind_Note = 0,
		eKind_Diary,
		eKind_Item,
		eKind_LevelDoor,
		eKind_DoorLocked,
		eKind_Examine,
		eKind_Sign,
		eKind_EmotionStone,
		eKind_Quest,
		eKind_ScriptMessage,
		eKind_ScriptHint,
		eKind_ScriptDeathHint
	};

	eKind mKind;
	tString msSourceObject;   // Map entity/area name or ".hps script"
	tString msCategory;       // Target .lang category (e.g. "Journal", "Inventory", "Levels")
	tString msPrimaryEntry;   // Body/main entry name (e.g. "Note_Foo_Text", "ItemDesc_Key")
	tString msTitleEntry;     // Partner title entry name if paired (e.g. "Note_Foo_Name", "ItemName_Key")
	tString msBaseId;         // Short ID (e.g. "Foo", "Key")
	tString msBindVarName;    // If unset on map entity, which var to populate (e.g. "NoteText")
	tString msBindCatVarName; // Optional category var to populate (e.g. "DescCat", "TextCat")
	bool mbUnsetInMap;        // True if entity placed in map without lang variable filled yet
	bool mbExistsInLang;      // True if primary/title entry already exists in loaded .lang
};

struct cLangWrapLine
{
	int mlLine;
	int mlColStart;
	int mlColLen;
	bool mbIsPageBreak;
	int mlPageNumber;
};

struct cLangUndoState
{
	std::vector<tString> mvLines;
	int mlCursorLine;
	int mlCursorCol;
};

//--------------------------------------------------------------------

class cLangEditorWindow : public iEditorWindow
{
public:
	cLangEditorWindow(iEditorBase* apEditor);
	~cLangEditorWindow();

	void OnResizeLayout(const cVector2f& avSize);
	void ApplyTheme();

	void NewFromTemplate();
	bool LoadLangFile(const tWString& asFilePath);
	bool RestoreRecoveredFile(const tWString& asBackupPath, const tWString& asOriginalPath)
	{
		if(!LoadLangFile(asBackupPath)) return false;
		msCurrentFile = asOriginalPath;
		mbModified = true;
		UpdateHeaderAndStatus();
		return true;
	}
	bool SaveLangFile(const tWString& asFilePath);
	bool SaveAutosaveSnapshot(const tWString& asTargetPath);
	unsigned int GetAutosaveRevision();
	bool SaveCurrentFile();

	void SyncWithMapFile(const tWString& asMapPath);
	void ScanMapAndScript();
	int SyncEntriesFromEventCreator(const std::vector<std::pair<tString, std::pair<tString, tString> > >& avEntries,
									const tWString& asLangFilePath,
									bool abAlreadySavedOnDisk);

	bool IsModified() const { return mbModified; }
	const tWString& GetCurrentFilePath() const { return msCurrentFile; }
	const std::vector<cLangCategory>& GetCategories() const { return mvCategories; }

protected:
	void OnInit();
	void OnInitLayout();
	void OnUpdate(float afTimeStep);
	void OnSetActive(bool abX);
	void OnChangeSize();

	// Layout & Theme
	void UpdateLayout();
	void UpdateHeaderAndStatus();
	void SetStatus(const tWString& asMsg, bool abIsError = false, bool abIsSuccess = false);

	// Data Model Helpers
	tString SerializeModelToXml() const;
	bool ParseXmlStringToModel(const tString& asXml, tWString& asOutError);
	void SetRawXmlMode(bool abRaw);
	int FindCategory(const tString& asName) const;
	int EnsureCategory(const tString& asName);
	int FindEntry(int alCatIdx, const tString& asName) const;
	int EnsureEntry(int alCatIdx, const tString& asName, const tString& asDefaultPlain = "");
	bool EntryExists(const tString& asCat, const tString& asEntry) const;

	void RebuildCategoryList();
	void RebuildEntryList(const tString& asSelectBodyEntry = "");
	void LoadSelectedItemIntoEditor();
	void CommitEditorToModel();
	void UpdateXmlPreview();
	void SelectEntryByName(const tString& asCat, const tString& asEntryName);

	// Text Conversion (Zero-[br] Magic!)
	static tString SanitizeForAmnesia(const tString& asRaw);
	static tString PlainToLangXmlText(const tString& asPlain);
	static tString LangXmlTextToPlain(const tString& asXmlText);

	// Map & Script Auto-Detection
	void ScanLiveLevelEditor();
	void ScanHpsScriptFile(const tWString& asHpsPath);
	void UpdateDetectedExistsFlags();
	void RebuildDetectedList();
	void ActivateDetectedElement(int alDetIdx);
	void AddAllMissingDetected();

	// Plain-Text Canvas Operations
	iFontData* GetActiveCanvasFont() const;
	float GetCanvasGutterWidth() const;
	void SetEditorPlainText(const tString& asPlain);
	tString GetEditorPlainText() const;
	void RebuildWrappedLines();
	float GetLineHeight() const;
	void ClampCursor();
	void EnsureCursorVisible();
	void UpdateScrollbar();
	void ClearSelection();
	bool HasSelection() const;
	void GetOrderedSelection(int& lSL, int& lSC, int& lEL, int& lEC) const;
	tString GetSelectedText() const;
	void DeleteSelection();
	void InsertTextAtCursor(const tString& asText);
	void PushUndoState();
	void Undo();
	void Redo();
	int FindVisualLineForCursor(int alLine, int alCol) const;
	void ScreenPosToCursor(const cVector2f& avGlobalPos, int& alOutLine, int& alOutCol) const;
	float MeasureSubstr(const tString& asLine, int alStart, int alLen) const;
	void DrawTextCanvas();
	void CopyToClipboard(const tString& asText);
	tString PasteFromClipboard();
	void FocusTextCanvas();

	// Quick Add Entry Modal / Popups
	void OpenAddEntryDialog();
	void CloseAddEntryDialog();
	void OpenAddCategoryDialog();
	void CloseAddCategoryDialog();

	// File Pickers
	void OpenFilePicker();
	void SaveFilePicker();

	// GUI Callbacks
	bool BtnNew_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnNew_Pressed);

	bool BtnOpen_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnOpen_Pressed);

	bool BtnSave_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnSave_Pressed);

	bool BtnSaveAs_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnSaveAs_Pressed);

	bool BtnScanMap_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnScanMap_Pressed);

	bool BtnAddAllMissing_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnAddAllMissing_Pressed);

	bool RawSwitch_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(RawSwitch_OnDraw);

	bool RawSwitch_MouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(RawSwitch_MouseDown);

	bool BtnFormatXml_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnFormatXml_Pressed);

	bool ConfirmDialog_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ConfirmDialog_Callback);

	bool CategoryList_SelectionChange(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(CategoryList_SelectionChange);

	bool BtnAddCat_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnAddCat_Pressed);

	bool BtnDelCat_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnDelCat_Pressed);

	bool EntrySearch_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(EntrySearch_Changed);

	bool EntryList_SelectionChange(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(EntryList_SelectionChange);

	bool BtnAddEntry_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnAddEntry_Pressed);

	bool BtnDupEntry_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnDupEntry_Pressed);

	bool BtnDelEntry_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnDelEntry_Pressed);

	bool TitleOrName_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(TitleOrName_Changed);

	bool BtnPasteClean_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnPasteClean_Pressed);

	bool BtnPageBreak_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnPageBreak_Pressed);

	bool BtnVoiceTag_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnVoiceTag_Pressed);

	bool BtnCleanText_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnCleanText_Pressed);

	bool DetectedFilter_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(DetectedFilter_Changed);

	bool DetectedList_DoubleClick(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(DetectedList_DoubleClick);

	bool BtnActivateDetected_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnActivateDetected_Pressed);

	bool BtnLocateDetected_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnLocateDetected_Pressed);

	// Canvas callbacks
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

	// Picker & Modal callbacks
	bool OpenFilePicker_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(OpenFilePicker_Callback);

	bool SaveFilePicker_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(SaveFilePicker_Callback);

	bool AddEntryConfirm_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AddEntryConfirm_Pressed);

	bool AddEntryCancel_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AddEntryCancel_Pressed);

	bool AddCatConfirm_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AddCatConfirm_Pressed);

	bool AddCatCancel_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AddCatCancel_Pressed);

	// ---------------------------------------------------------------
	// Data State
	// ---------------------------------------------------------------
	tWString msCurrentFile;
	tWString msLastLangDir;
	tWString msLastSyncedMap;
	tString msRawResourcesXml;
	bool mbModified;
	bool mbUpdatingInputs;
	bool mbRawXmlMode;
	float mfRawSwitchAnim;
	int mlPendingConfirmAction; // 0=none, 1=New, 2=Open, 3=DelCat, 4=DelEntry

	std::vector<cLangCategory> mvCategories;
	int mlSelectedCat;
	std::vector<cLangDisplayItem> mvDisplayItems;
	int mlSelectedDisplayIdx;

	std::vector<cLangDetectedElement> mvAllDetected;
	std::vector<int> mvFilteredDetected;

	// Multi-line plain-text canvas state
	std::vector<tString> mvLines;
	std::vector<cLangWrapLine> mvWrapLines;
	float mfLastWrapWidth;
	int mlCursorLine;
	int mlCursorCol;
	int mlSelAnchorLine;
	int mlSelAnchorCol;
	bool mbHasSelection;
	bool mbDraggingSelection;
	int mlScrollVisLine;
	float mfCaretBlinkTimer;
	bool mbCaretVisible;

	std::vector<cLangUndoState> mvUndoStack;
	std::vector<cLangUndoState> mvRedoStack;

	iFontData* mpEditorFont;
	iFontData* mpCodeFont;
	cGuiGfxElement* mpWhiteGfx;
	float mfFontSize;

	// ---------------------------------------------------------------
	// Widgets
	// ---------------------------------------------------------------
	// Top Toolbar
	cWidgetFrame* mpToolbarFrame;
	cWidgetFrame* mpToolbarDivider;
	cWidgetButton* mpBtnNew;
	cWidgetButton* mpBtnOpen;
	cWidgetButton* mpBtnSave;
	cWidgetButton* mpBtnSaveAs;
	cWidgetButton* mpBtnScanMap;
	cWidgetButton* mpBtnAddAllMissing;
	cWidgetFrame* mpToolbarSep;
	cWidgetFrame* mpRawSwitchFrame;
	cWidgetLabel* mpLblFilePath;

	// Raw XML mode header strip
	cWidgetFrame* mpRawHeaderBar;
	cWidgetLabel* mpLblRawHeader;
	cWidgetLabel* mpLblRawHint;
	cWidgetButton* mpBtnFormatXml;

	// Left Panel: Categories & Entries
	cWidgetFrame* mpLeftPanel;
	cWidgetLabel* mpLblCatsHeader;
	cWidgetFrame* mpLeftDiv1;
	cWidgetListBox* mpLstCategories;
	cWidgetButton* mpBtnAddCat;
	cWidgetButton* mpBtnDelCat;
	cWidgetLabel* mpLblEntriesHeader;
	cWidgetFrame* mpLeftDiv2;
	cWidgetTextBox* mpTxtEntrySearch;
	cWidgetListBox* mpLstEntries;
	cWidgetButton* mpBtnAddEntry;
	cWidgetButton* mpBtnDupEntry;
	cWidgetButton* mpBtnDelEntry;

	// Center Panel: Visual Plain-Text Editor + Live XML Preview
	cWidgetFrame* mpCenterPanel;
	cWidgetLabel* mpLblEditorHeader;
	cWidgetLabel* mpLblEditorHint;
	cWidgetFrame* mpCenterDiv;
	cWidgetLabel* mpLblEntryKey;
	cWidgetTextBox* mpTxtEntryKey;
	cWidgetLabel* mpLblTitleField;
	cWidgetTextBox* mpTxtTitleField;
	cWidgetButton* mpBtnPasteClean;
	cWidgetButton* mpBtnPageBreak;
	cWidgetButton* mpBtnVoiceTag;
	cWidgetButton* mpBtnCleanText;
	cWidgetFrame* mpTextCanvas;
	cWidgetSlider* mpVSlider;
	cWidgetFrame* mpXmlPreviewFrame;
	cWidgetLabel* mpLblXmlPreviewTitle;
	cWidgetLabel* mpLblXmlPreviewBody;

	// Right Panel: Map & Script Auto-Detector
	cWidgetFrame* mpRightPanel;
	cWidgetLabel* mpLblMapHeader;
	cWidgetLabel* mpLblMapCount;
	cWidgetFrame* mpRightDiv;
	cWidgetComboBox* mpCmbDetFilter;
	cWidgetListBox* mpLstDetected;
	cWidgetLabel* mpLblDetHint;
	cWidgetButton* mpBtnActivateDet;
	cWidgetButton* mpBtnLocateDet;
	cWidgetButton* mpBtnAddMissingRight;

	// Bottom Status Bar
	cWidgetFrame* mpStatusBar;
	cWidgetFrame* mpStatusDivider;
	cWidgetLabel* mpLblStatus;
	cWidgetLabel* mpLblStats;

	// Add Entry Dialog
	cWidgetWindow* mpWinAddEntry;
	cWidgetComboBox* mpCmbNewEntryType;
	cWidgetTextBox* mpTxtNewEntryId;
	cWidgetTextBox* mpTxtNewEntryTitle;
	cWidgetButton* mpBtnNewEntryCreate;
	cWidgetButton* mpBtnNewEntryCancel;
	bool mbPendingCloseAddEntry;

	// Add Category Dialog
	cWidgetWindow* mpWinAddCat;
	cWidgetComboBox* mpCmbNewCatPreset;
	cWidgetTextBox* mpTxtNewCatName;
	cWidgetButton* mpBtnNewCatCreate;
	cWidgetButton* mpBtnNewCatCancel;
	bool mbPendingCloseAddCat;

	// File picker buffers
	tWStringVec mvPickerLoadFiles;
	tWString msPickerSaveFile;
};

//--------------------------------------------------------------------

#endif // HPL2_TOOLHUB_LANG_EDITOR_WINDOW_H
