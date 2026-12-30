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

#ifndef HPL2_TOOLHUB_PROJECT_JOURNAL_DESIGNER_H
#define HPL2_TOOLHUB_PROJECT_JOURNAL_DESIGNER_H

#include "ProjectOverviewWindow.h"
#include <vector>

class cProjectFullConversionPanel;

//--------------------------------------------------------------------

class cProjectJournalDesigner
{
public:
	cProjectJournalDesigner(cProjectFullConversionPanel* apFcOwner, cProjectOverviewWindow* apProjOwner,
							iEditorBase* apEditor, cGuiSet* apSet, iWidget* apParent);
	~cProjectJournalDesigner();

	void InitLayout();
	void SetBounds(const cVector3f& avPos, const cVector2f& avSize);
	void SetVisible(bool abVisible);
	void ApplyTheme();

	void BindProject(const cProjectStoryInfo& aInfo, bool abHasFC);
	void LoadFromMenuCfg(const tWString& asMenuCfgPath);
	bool SaveToMenuCfg(const tWString& asMenuCfgPath);
	bool IsModified() const { return mbModified; }
	void ReloadPreviewAssets();

protected:
	enum eViewMode
	{
		eJView_Hub = 0,     // journal/bg_main.tga
		eJView_Notes,       // journal/bg_notes.tga
		eJView_Diaries,     // journal/bg_diaries.tga
		eJView_Mementos,    // journal/bg_questlog.tga
		eJView_OpenNote,    // journal/<selected_note>_large.tga
		eJView_Count
	};

	enum ePaperPreset
	{
		ePaper_Parchment = 0,
		ePaper_Notebook,
		ePaper_Clipboard,
		ePaper_Dossier,
		ePaper_Count
	};

	enum eWheelId
	{
		eJW_TextW = 0,
		eJW_MaxRows,
		eJW_BodyPt,
		eJW_RowDist,
		eJW_HdrPt,
		eJW_HdrY,
		eJW_Count
	};

	struct sScrubWheel
	{
		cWidgetFrame* mpFrame;
		tWString msLabel;
		int mlMin;
		int mlMax;
		int mlStep;
		int mlValue;
		float mfTickPhase;
		bool mbHovered;
		sScrubWheel() : mpFrame(NULL), mlMin(0), mlMax(100), mlStep(1), mlValue(0), mfTickPhase(0.0f), mbHovered(false) {}
	};

	struct sJournalData
	{
		tString msDefaultFont;
		tString msMenuFont;
		float mfNoteTextWidth;
		int mlNoteMaxPageRows;
		cVector2f mvNoteFontSize;
		float mfNoteRowDist;
		cVector2f mvNoteHeaderFontSize;
		float mfNoteHeaderStartY;
		float mfNoteTextStartY;

		void SetDefaults();
	};

	void UpdateInnerLayout();
	void DestroyPreviewAssets();
	void RefreshNoteStyleList();
	tString GetActiveBgFileName() const;
	tWString ResolveJournalFile(const tString& asFileName) const;

	bool LoadImageAsRgba(const tWString& asSrcPath, int& alOutW, int& alOutH, std::vector<unsigned char>& avOutRgba);
	bool SaveRgbaToTga(const tWString& asOutPath, int alW, int alH, const std::vector<unsigned char>& avRgba);
	void ResizeRgbaFit(const std::vector<unsigned char>& avSrc, int alSW, int alSH,
					   int alDW, int alDH, std::vector<unsigned char>& avDst);
	cGuiGfxElement* CreateGfxFromRgba(const std::vector<unsigned char>& avRgba, int alW, int alH);
	void GeneratePaperPresetRgba(ePaperPreset aPreset, int alW, int alH, std::vector<unsigned char>& avOutRgba);
	bool InstallBackgroundForActiveTarget(const std::vector<unsigned char>& avRgba, int alW, int alH);

	void ComputeViewportRect(cVector2f& avOutOrigin, float& afOutScale) const;
	void DrawWireRect(const cVector2f& avPos, const cVector2f& avSize, float afZ, float afThick, const cColor& aCol);

	void SyncInspectorFromData();
	void SyncWheelsFromData();
	void ApplyWheelValueToData(eWheelId aId, int alVal);
	void NotifyDirty();

	// Callbacks
	bool Canvas_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Canvas_OnDraw);

	bool ViewBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ViewBtn_Pressed);
	bool BtnReset_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnReset_Pressed);

	bool BtnSwapBg_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnSwapBg_Pressed);
	bool BtnStockBg_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnStockBg_Pressed);
	bool PaperPreset_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PaperPreset_Pressed);

	bool NoteStyle_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(NoteStyle_Changed);
	bool BtnCreateNoteStyle_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnCreateNoteStyle_Pressed);
	bool BtnAssignEnt_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnAssignEnt_Pressed);

	bool FontField_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(FontField_Changed);
	bool FontBrowse_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(FontBrowse_Pressed);
	bool FilePicker_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(FilePicker_Callback);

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
	cGuiGfxElement* mpTexActiveBg;
	cGuiGfxElement* mpTexActiveIcon;
	iFontData* mpBodyFont;
	iFontData* mpMenuFont;
	cProjectStoryInfo mProject;
	bool mbHasFC;
	bool mbSyncing;

	sJournalData mData;
	eViewMode mViewMode;
	std::vector<tString> mvNoteStyles; // base slugs without _large.tga (e.g. "note_generic", "note_notebook")
	int mlSelectedNoteStyle;

	int mlActiveWheelDrag;
	float mfWheelDragStartX;
	int mlWheelDragStartVal;

	int mlPickerPurpose; // 0=BgImage, 1=DefaultFont, 2=MenuFont, 3=AssignEntity
	tWStringVec mvPickerFiles;

	// Widgets
	cWidgetFrame* mpRoot;

	cWidgetFrame* mpCanvasCard;
	cWidgetFrame* mpCanvasToolbar;
	cWidgetFrame* mpCanvasToolbarDiv;
	cWidgetButton* mvBtnView[eJView_Count];
	cWidgetButton* mpBtnReset;
	cWidgetFrame* mpCanvasViewport;
	cWidgetLabel* mpLblCanvasHint;

	cWidgetFrame* mpInspectorCol;

	// Card 1: Background Image & Paper Presets
	cWidgetFrame* mpCardBg;
	cWidgetLabel* mpLblCardBg;
	cWidgetLabel* mpLblBgTarget;
	cWidgetButton* mpBtnSwapBg;
	cWidgetButton* mpBtnStockBg;
	cWidgetButton* mvBtnPaper[ePaper_Count];

	// Card 2: Unique Per-Note / Diary Backgrounds
	cWidgetFrame* mpCardNotes;
	cWidgetLabel* mpLblCardNotes;
	cWidgetComboBox* mpCmbNoteStyle;
	cWidgetTextBox* mpTxtNewNoteName;
	cWidgetButton* mpBtnCreateNote;
	cWidgetButton* mpBtnAssignEnt;
	cWidgetLabel* mpLblNoteUsage;

	// Card 3: Global Fonts & Page Typography
	cWidgetFrame* mpCardTypo;
	cWidgetLabel* mpLblCardTypo;
	cWidgetTextBox* mpTxtDefFont;
	cWidgetButton* mpBtnPickDefFont;
	cWidgetTextBox* mpTxtMenuFont;
	cWidgetButton* mpBtnPickMenuFont;
	bool mbModified;
	sScrubWheel mvWheels[eJW_Count];

	std::vector<cWidgetFrame*> mvThemedCards;
	std::vector<cWidgetFrame*> mvThemedDividers;
	std::vector<cWidgetLabel*> mvThemedTitles;
	std::vector<cWidgetLabel*> mvThemedLabels;
	std::vector<cWidgetLabel*> mvThemedMuted;
};

//--------------------------------------------------------------------

#endif // HPL2_TOOLHUB_PROJECT_JOURNAL_DESIGNER_H
