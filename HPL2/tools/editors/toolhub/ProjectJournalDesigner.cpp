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

#include "ProjectJournalDesigner.h"
#include "ProjectFullConversionPanel.h"
#include "ToolhubTheme.h"
#include "../common/EditorBaseClasses.h"
#include "impl/tinyXML/tinyxml.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace
{
	static const float kVirtW = 800.0f;
	static const float kVirtH = 600.0f;
	static const float kToolbarH = 38.0f;

	static const wchar_t* kViewLabels[5] = { L"Hub", L"Notes", L"Diaries", L"Mementos", L"Open Note" };
	static const char* kViewBgFiles[4]   = { "bg_main.tga", "bg_notes.tga", "bg_diaries.tga", "bg_questlog.tga" };
	static const wchar_t* kPaperLabels[4] = { L"Parchment", L"Notebook", L"Clipboard", L"Dossier" };

	static int SnapIntJ(int v, int step, int lo, int hi)
	{
		if(step <= 1) return cMath::Clamp(v, lo, hi);
		int s = ((v + (v >= 0 ? step / 2 : -step / 2)) / step) * step;
		return cMath::Clamp(s, lo, hi);
	}

	static unsigned char FToByteJ(float f)
	{
		int v = (int)(cMath::Clamp(f, 0.0f, 1.0f) * 255.0f + 0.5f);
		return (unsigned char)cMath::Clamp(v, 0, 255);
	}

	static float Hash2DJ(int x, int y, int seed)
	{
		unsigned int n = (unsigned int)(x * 374761393 + y * 668265263 + seed * 1442695041);
		n = (n ^ (n >> 13)) * 1274126177u;
		return (float)(n ^ (n >> 16)) / 4294967295.0f;
	}

	static void CreateDirRecursiveJ(const tWString& asDir)
	{
		tWString sClean = cString::ReplaceCharToW(asDir, _W("\\"), _W("/"));
		tWString sCur;
		size_t pos = 0;
		if(!sClean.empty() && sClean[0] == _W('/')) { sCur = _W("/"); pos = 1; }
		while(pos < sClean.size())
		{
			size_t slash = sClean.find(_W('/'), pos);
			tWString part = (slash == tWString::npos) ? sClean.substr(pos) : sClean.substr(pos, slash - pos);
			if(!part.empty())
			{
				if(!sCur.empty() && sCur[sCur.size() - 1] != _W('/')) sCur += _W("/");
				sCur += part;
				if(!cPlatform::FolderExists(sCur)) cPlatform::CreateFolder(sCur);
			}
			if(slash == tWString::npos) break;
			pos = slash + 1;
		}
	}

	static void WriteVec2J(TiXmlElement* apEl, const char* asAttr, const cVector2f& av)
	{
		if(apEl == NULL) return;
		char buf[64];
		snprintf(buf, sizeof(buf), "%.0f %.0f", av.x, av.y);
		apEl->SetAttribute(asAttr, buf);
	}

	static void WriteFloatJ(TiXmlElement* apEl, const char* asAttr, float af)
	{
		if(apEl == NULL) return;
		char buf[32];
		snprintf(buf, sizeof(buf), "%.0f", af);
		apEl->SetAttribute(asAttr, buf);
	}

	static tString SanitizeNoteSlug(const tString& asRaw)
	{
		tString out;
		for(size_t i = 0; i < asRaw.size(); ++i)
		{
			char c = asRaw[i];
			if((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-')
				out.push_back((c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c);
			else if(c == ' ')
				out.push_back('_');
		}
		// Strip trailing .tga or _large if user typed it
		if(out.size() > 4 && out.substr(out.size() - 4) == ".tga") out = out.substr(0, out.size() - 4);
		if(out.size() > 6 && out.substr(out.size() - 6) == "_large") out = out.substr(0, out.size() - 6);
		if(out.size() > 5 && out.substr(out.size() - 5) == "_icon") out = out.substr(0, out.size() - 5);
		return out;
	}
}

//--------------------------------------------------------------------

void cProjectJournalDesigner::sJournalData::SetDefaults()
{
	msDefaultFont        = "font_default.fnt";
	msMenuFont           = "menu.fnt";
	mfNoteTextWidth      = 460.0f;
	mlNoteMaxPageRows    = 16;
	mvNoteFontSize       = cVector2f(18.0f, 18.0f);
	mfNoteRowDist        = 22.0f;
	mvNoteHeaderFontSize = cVector2f(30.0f, 30.0f);
	mfNoteHeaderStartY   = 50.0f;
	mfNoteTextStartY     = 115.0f;
}

//--------------------------------------------------------------------

cProjectJournalDesigner::cProjectJournalDesigner(cProjectFullConversionPanel* apFcOwner, cProjectOverviewWindow* apProjOwner,
												 iEditorBase* apEditor, cGuiSet* apSet, iWidget* apParent)
{
	mpFcOwner = apFcOwner;
	mpProjOwner = apProjOwner;
	mpEditor = apEditor;
	mpSet = apSet;
	mpParent = apParent;

	mpWhiteGfx = NULL;
	mpTexActiveBg = NULL;
	mpTexActiveIcon = NULL;
	mpBodyFont = NULL;
	mpMenuFont = NULL;
	mbHasFC = false;
	mbSyncing = false;

	mData.SetDefaults();
	mViewMode = eJView_OpenNote;
	mlSelectedNoteStyle = 0;

	mlActiveWheelDrag = -1;
	mfWheelDragStartX = 0.0f;
	mlWheelDragStartVal = 0;
	mlPickerPurpose = 0;

	mpRoot = NULL;
	mpCanvasCard = mpCanvasToolbar = mpCanvasToolbarDiv = mpCanvasViewport = NULL;
	for(int i = 0; i < eJView_Count; ++i) mvBtnView[i] = NULL;
	mpBtnReset = NULL;
	mpLblCanvasHint = NULL;

	mpInspectorCol = NULL;
	mpCardBg = mpCardNotes = mpCardTypo = NULL;
	mpLblCardBg = mpLblBgTarget = mpLblCardNotes = mpLblNoteUsage = mpLblCardTypo = NULL;
	mpBtnSwapBg = mpBtnStockBg = NULL;
	for(int i = 0; i < ePaper_Count; ++i) mvBtnPaper[i] = NULL;
	mpCmbNoteStyle = NULL;
	mpTxtNewNoteName = mpTxtDefFont = mpTxtMenuFont = NULL;
	mpBtnCreateNote = mpBtnAssignEnt = mpBtnPickDefFont = mpBtnPickMenuFont = NULL;
}

cProjectJournalDesigner::~cProjectJournalDesigner()
{
	DestroyPreviewAssets();
	if(mpWhiteGfx && mpSet && mpSet->GetGui())
	{
		mpSet->GetGui()->DestroyGfx(mpWhiteGfx);
		mpWhiteGfx = NULL;
	}
}

//--------------------------------------------------------------------

void cProjectJournalDesigner::InitLayout()
{
	if(mpSet == NULL || mpParent == NULL) return;
	mpWhiteGfx = mpSet->GetGui()->CreateGfxFilledRect(cColor(1, 1, 1, 1), eGuiMaterial_Alpha);

	cEngine* pEng = mpEditor->GetEngine();
	auto SetBtnIcon = [pEng](cWidgetButton* apBtn, const char* asIcon, float afSz = 11.0f)
	{
		if(apBtn == NULL) return;
		if(cGuiGfxElement* pGfx = cToolhubTheme::LoadHiDpiIcon(pEng, asIcon, cVector2f(afSz, afSz)))
			apBtn->SetImage(pGfx, false);
	};

	auto MakeCard = [&](iWidget* apPar, const tWString& asTitle, cWidgetLabel*& apOutTitle) -> cWidgetFrame*
	{
		cWidgetFrame* pCard = mpSet->CreateWidgetFrame(cVector3f(0, 0, 1.0f), cVector2f(348, 150), true, apPar);
		pCard->SetDrawBackground(true);
		mvThemedCards.push_back(pCard);

		apOutTitle = mpSet->CreateWidgetLabel(cVector3f(12.0f, 7.0f, 1.0f), cVector2f(324.0f, 16.0f), asTitle, pCard);
		apOutTitle->SetDefaultFontSize(cVector2f(10.8f, 10.8f));
		mvThemedTitles.push_back(apOutTitle);

		cWidgetFrame* pDiv = mpSet->CreateWidgetFrame(cVector3f(12.0f, 25.0f, 1.0f), cVector2f(324.0f, 1.0f), false, pCard);
		pDiv->SetDrawBackground(true);
		mvThemedDividers.push_back(pDiv);
		return pCard;
	};

	auto MakeScrubWheel = [&](eWheelId aId, iWidget* apCard, float x, float y, float w, float h,
							  const tWString& asLbl, int alMin, int alMax, int alStep, const tWString& asTip)
	{
		sScrubWheel& wh = mvWheels[aId];
		wh.msLabel = asLbl; wh.mlMin = alMin; wh.mlMax = alMax; wh.mlStep = alStep;
		wh.mlValue = alMin; wh.mfTickPhase = 0.0f; wh.mbHovered = false;

		wh.mpFrame = mpSet->CreateWidgetFrame(cVector3f(x, y, 1.2f), cVector2f(w, h), false, apCard);
		wh.mpFrame->SetDrawBackground(false);
		wh.mpFrame->SetUserValue((int)aId);
		wh.mpFrame->SetToolTip(asTip);
		wh.mpFrame->SetToolTipEnabled(true);
		wh.mpFrame->AddCallback(eGuiMessage_OnDraw,     this, kGuiCallback(Wheel_OnDraw));
		wh.mpFrame->AddCallback(eGuiMessage_MouseDown,  this, kGuiCallback(Wheel_MouseDown));
		wh.mpFrame->AddCallback(eGuiMessage_MouseMove,  this, kGuiCallback(Wheel_MouseMove));
		wh.mpFrame->AddCallback(eGuiMessage_MouseUp,    this, kGuiCallback(Wheel_MouseUp));
		wh.mpFrame->AddCallback(eGuiMessage_MouseEnter, this, kGuiCallback(Wheel_MouseEnter));
		wh.mpFrame->AddCallback(eGuiMessage_MouseLeave, this, kGuiCallback(Wheel_MouseLeave));
	};

	mpRoot = mpSet->CreateWidgetFrame(cVector3f(0, 0, 1.0f), cVector2f(800, 520), false, mpParent);
	mpRoot->SetDrawBackground(false);

	// ================================================================
	// LEFT: Live 800x600 Journal, Notes & Mementos Preview Canvas
	// ================================================================
	mpCanvasCard = mpSet->CreateWidgetFrame(cVector3f(12, 12, 1.0f), cVector2f(460, 480), true, mpRoot);
	mpCanvasCard->SetDrawBackground(true);
	mvThemedCards.push_back(mpCanvasCard);

	mpCanvasToolbar = mpSet->CreateWidgetFrame(cVector3f(0, 0, 2.0f), cVector2f(460, kToolbarH), false, mpCanvasCard);
	mpCanvasToolbar->SetDrawBackground(true);

	mpCanvasToolbarDiv = mpSet->CreateWidgetFrame(cVector3f(0, kToolbarH - 1.0f, 3.0f), cVector2f(460, 1.0f), false, mpCanvasToolbar);
	mpCanvasToolbarDiv->SetDrawBackground(true);
	mvThemedDividers.push_back(mpCanvasToolbarDiv);

	static const float kViewW[5] = { 54.0f, 62.0f, 66.0f, 82.0f, 84.0f };
	float vx = 8.0f;
	for(int i = 0; i < eJView_Count; ++i)
	{
		mvBtnView[i] = mpSet->CreateWidgetButton(cVector3f(vx, 7.0f, 1.0f), cVector2f(kViewW[i], 23.0f), kViewLabels[i], mpCanvasToolbar, true);
		mvBtnView[i]->SetUserValue(i);
		mvBtnView[i]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ViewBtn_Pressed));
		vx += kViewW[i] + 4.0f;
	}

	mpBtnReset = mpSet->CreateWidgetButton(cVector3f(388.0f, 7.0f, 1.0f), cVector2f(64.0f, 23.0f), _W("Reset"), mpCanvasToolbar);
	SetBtnIcon(mpBtnReset, "ui_reload", 11.0f);
	mpBtnReset->SetToolTip(_W("Reset Journal fonts & page typography to Amnesia defaults"));
	mpBtnReset->SetToolTipEnabled(true);
	mpBtnReset->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnReset_Pressed));

	mpCanvasViewport = mpSet->CreateWidgetFrame(cVector3f(1, kToolbarH, 1.0f), cVector2f(458, 410), false, mpCanvasCard);
	mpCanvasViewport->SetDrawBackground(true);
	mpCanvasViewport->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(Canvas_OnDraw));

	mpLblCanvasHint = mpSet->CreateWidgetLabel(cVector3f(10.0f, 452.0f, 2.0f), cVector2f(440.0f, 16.0f),
		_W("Rec. BG size: 800x600 full-screen or 512x512 centered page (RGBA .tga/.dds). Each note gets its own unique page & icon!"),
		mpCanvasCard);
	mpLblCanvasHint->SetDefaultFontSize(cVector2f(9.6f, 9.6f));
	mvThemedMuted.push_back(mpLblCanvasHint);

	// ================================================================
	// RIGHT: 3 Studio Inspector Cards
	// ================================================================
	mpInspectorCol = mpSet->CreateWidgetFrame(cVector3f(480, 12, 1.0f), cVector2f(348, 480), false, mpRoot);
	mpInspectorCol->SetDrawBackground(false);

	// ---- Card 1: Background Image & Paper Presets ----
	mpCardBg = MakeCard(mpInspectorCol, _W("BACKGROUND IMAGE  (800x600 / 512x512 REC.)"), mpLblCardBg);

	mpLblBgTarget = mpSet->CreateWidgetLabel(cVector3f(12.0f, 31.0f, 1.0f), cVector2f(324.0f, 16.0f), _W("Target: note_generic_large.tga"), mpCardBg);
	mpLblBgTarget->SetDefaultFontSize(cVector2f(10.2f, 10.2f));
	mvThemedLabels.push_back(mpLblBgTarget);

	mpBtnSwapBg = mpSet->CreateWidgetButton(cVector3f(12.0f, 52.0f, 1.0f), cVector2f(224.0f, 23.0f), _W("Swap Background (.tga / .dds)..."), mpCardBg);
	SetBtnIcon(mpBtnSwapBg, "ui_open", 11.0f);
	mpBtnSwapBg->SetToolTip(_W("Replace this Journal screen or Unique Note background with any .tga, .dds, .png, or .bmp (800x600 or 512x512 rec.)"));
	mpBtnSwapBg->SetToolTipEnabled(true);
	mpBtnSwapBg->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnSwapBg_Pressed));

	mpBtnStockBg = mpSet->CreateWidgetButton(cVector3f(242.0f, 52.0f, 1.0f), cVector2f(94.0f, 23.0f), _W("Restore Stock"), mpCardBg);
	mpBtnStockBg->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnStockBg_Pressed));

	for(int i = 0; i < ePaper_Count; ++i)
	{
		float px = 12.0f + (float)i * 82.0f;
		mvBtnPaper[i] = mpSet->CreateWidgetButton(cVector3f(px, 81.0f, 1.0f), cVector2f(78.0f, 22.0f), kPaperLabels[i], mpCardBg);
		mvBtnPaper[i]->SetDefaultFontSize(cVector2f(10.0f, 10.0f));
		mvBtnPaper[i]->SetUserValue(i);
		mvBtnPaper[i]->SetToolTip(_W("Generate a textured 1-click paper background right into graphics/journal/ for the active target"));
		mvBtnPaper[i]->SetToolTipEnabled(true);
		mvBtnPaper[i]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(PaperPreset_Pressed));
	}

	// ---- Card 2: Per-Note / Per-Diary Unique Pages ----
	mpCardNotes = MakeCard(mpInspectorCol, _W("UNIQUE PER-NOTE & DIARY PAGES"), mpLblCardNotes);

	cWidgetLabel* pL = mpSet->CreateWidgetLabel(cVector3f(12.0f, 34.0f, 1.0f), cVector2f(48.0f, 16.0f), _W("Style:"), mpCardNotes);
	pL->SetDefaultFontSize(cVector2f(10.4f, 10.4f));
	mvThemedLabels.push_back(pL);

	mpCmbNoteStyle = mpSet->CreateWidgetComboBox(cVector3f(60.0f, 31.0f, 1.0f), cVector2f(174.0f, 22.0f), _W(""), mpCardNotes);
	mpCmbNoteStyle->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(NoteStyle_Changed));

	mpBtnAssignEnt = mpSet->CreateWidgetButton(cVector3f(238.0f, 31.0f, 1.0f), cVector2f(98.0f, 22.0f), _W("Bind to .ent..."), mpCardNotes);
	SetBtnIcon(mpBtnAssignEnt, "ui_wand", 10.0f);
	mpBtnAssignEnt->SetToolTip(_W("Assign this unique note background directly to any Note or Diary .ent file (writes ImageFile)"));
	mpBtnAssignEnt->SetToolTipEnabled(true);
	mpBtnAssignEnt->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnAssignEnt_Pressed));

	mpTxtNewNoteName = mpSet->CreateWidgetTextBox(cVector3f(12.0f, 59.0f, 1.0f), cVector2f(222.0f, 22.0f), _W("note_notebook_01"), mpCardNotes);
	mpTxtNewNoteName->SetToolTip(_W("Enter a unique style name (e.g. note_bloody_memo, diary_clipboard) and click + New Style"));
	mpTxtNewNoteName->SetToolTipEnabled(true);

	mpBtnCreateNote = mpSet->CreateWidgetButton(cVector3f(238.0f, 59.0f, 1.0f), cVector2f(98.0f, 22.0f), _W("+ New Style"), mpCardNotes);
	mpBtnCreateNote->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnCreateNoteStyle_Pressed));

	mpLblNoteUsage = mpSet->CreateWidgetLabel(cVector3f(12.0f, 86.0f, 1.0f), cVector2f(324.0f, 30.0f),
		_W("Script: AddNote(\"Entry\", \"note_generic.tga\")  |  BG & icon are per-note; fonts below are global."), mpCardNotes);
	mpLblNoteUsage->SetWordWrap(true);
	mpLblNoteUsage->SetDefaultFontSize(cVector2f(9.4f, 9.4f));
	mvThemedMuted.push_back(mpLblNoteUsage);

	// ---- Card 3: Global Journal Fonts & Page Typography ----
	mpCardTypo = MakeCard(mpInspectorCol, _W("GLOBAL JOURNAL FONTS & PAGE LAYOUT"), mpLblCardTypo);

	pL = mpSet->CreateWidgetLabel(cVector3f(12.0f, 34.0f, 1.0f), cVector2f(52.0f, 16.0f), _W("Body:"), mpCardTypo);
	pL->SetDefaultFontSize(cVector2f(10.3f, 10.3f));
	mvThemedLabels.push_back(pL);
	mpTxtDefFont = mpSet->CreateWidgetTextBox(cVector3f(64.0f, 31.0f, 1.0f), cVector2f(206.0f, 22.0f), _W("font_default.fnt"), mpCardTypo);
	mpTxtDefFont->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(FontField_Changed));
	mpBtnPickDefFont = mpSet->CreateWidgetButton(cVector3f(274.0f, 31.0f, 1.0f), cVector2f(62.0f, 22.0f), _W("Pick .fnt"), mpCardTypo);
	mpBtnPickDefFont->SetUserValue(1);
	mpBtnPickDefFont->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(FontBrowse_Pressed));

	pL = mpSet->CreateWidgetLabel(cVector3f(12.0f, 60.0f, 1.0f), cVector2f(52.0f, 16.0f), _W("Header:"), mpCardTypo);
	pL->SetDefaultFontSize(cVector2f(10.3f, 10.3f));
	mvThemedLabels.push_back(pL);
	mpTxtMenuFont = mpSet->CreateWidgetTextBox(cVector3f(64.0f, 57.0f, 1.0f), cVector2f(206.0f, 22.0f), _W("menu.fnt"), mpCardTypo);
	mpTxtMenuFont->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(FontField_Changed));
	mpBtnPickMenuFont = mpSet->CreateWidgetButton(cVector3f(274.0f, 57.0f, 1.0f), cVector2f(62.0f, 22.0f), _W("Pick .fnt"), mpCardTypo);
	mpBtnPickMenuFont->SetUserValue(2);
	mpBtnPickMenuFont->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(FontBrowse_Pressed));

	// 6 Chunky 38px Knurled Drag-Scrub Wheels!
	MakeScrubWheel(eJW_TextW,   mpCardTypo,  12.0f,  86.0f, 104.0f, 38.0f, _W("Text W"),   260, 700, 10, _W("Word-wrap column width in pixels (NoteTextWidth)"));
	MakeScrubWheel(eJW_MaxRows, mpCardTypo, 122.0f,  86.0f, 104.0f, 38.0f, _W("Max Rows"),   6,  28,  1, _W("Maximum text lines per note page (NoteMaxPageRows)"));
	MakeScrubWheel(eJW_BodyPt,  mpCardTypo, 232.0f,  86.0f, 104.0f, 38.0f, _W("Body Pt"),   12,  30,  1, _W("Note body text font size (NoteFontSize)"));

	MakeScrubWheel(eJW_RowDist, mpCardTypo,  12.0f, 130.0f, 104.0f, 38.0f, _W("Row Dist"),  14,  38,  1, _W("Vertical line spacing between rows (NoteRowDist)"));
	MakeScrubWheel(eJW_HdrPt,   mpCardTypo, 122.0f, 130.0f, 104.0f, 38.0f, _W("Hdr Pt"),    18,  48,  2, _W("Note title header font size (NoteHeaderFontSize)"));
	MakeScrubWheel(eJW_HdrY,    mpCardTypo, 232.0f, 130.0f, 104.0f, 38.0f, _W("Hdr Y"),     20, 180,  5, _W("Vertical Y start position of note title (NoteHeaderStartY)"));

	RefreshNoteStyleList();
	ApplyTheme();
	SyncInspectorFromData();
}

void cProjectJournalDesigner::SetBounds(const cVector3f& avPos, const cVector2f& avSize)
{
	if(mpRoot == NULL) return;
	mpRoot->SetPosition(avPos);
	mpRoot->SetSize(avSize);
	UpdateInnerLayout();
}

void cProjectJournalDesigner::SetVisible(bool abVisible)
{
	if(mpRoot)
	{
		mpRoot->SetVisible(abVisible);
		mpRoot->SetEnabled(abVisible);
	}
}

void cProjectJournalDesigner::ApplyTheme()
{
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	if(mpCanvasToolbar)  mpCanvasToolbar->SetBackGroundColor(pal.mHeaderBar);
	if(mpCanvasViewport) mpCanvasViewport->SetBackGroundColor(cColor(0.042f, 0.046f, 0.058f, 1.0f));
	for(size_t i = 0; i < mvThemedCards.size(); ++i)
		if(mvThemedCards[i]) mvThemedCards[i]->SetBackGroundColor(pal.mPanelSurface);
	for(size_t i = 0; i < mvThemedDividers.size(); ++i)
		if(mvThemedDividers[i]) mvThemedDividers[i]->SetBackGroundColor(pal.mBorderSubtle);
	for(size_t i = 0; i < mvThemedTitles.size(); ++i)
		if(mvThemedTitles[i]) mvThemedTitles[i]->SetDefaultFontColor(pal.mAccent);
	for(size_t i = 0; i < mvThemedLabels.size(); ++i)
		if(mvThemedLabels[i]) mvThemedLabels[i]->SetDefaultFontColor(pal.mTextPrimary);
	for(size_t i = 0; i < mvThemedMuted.size(); ++i)
		if(mvThemedMuted[i]) mvThemedMuted[i]->SetDefaultFontColor(pal.mTextMuted);
}

void cProjectJournalDesigner::UpdateInnerLayout()
{
	if(mpRoot == NULL) return;
	cVector2f vTot = mpRoot->GetSize();
	if(vTot.x < 620.0f) vTot.x = 620.0f;
	if(vTot.y < 420.0f) vTot.y = 420.0f;

	const float fPad = 12.0f, fGap = 12.0f, fInspW = 348.0f;
	float fCanvasW = cMath::Max(340.0f, vTot.x - fPad * 2.0f - fGap - fInspW);
	float fBodyH   = cMath::Max(430.0f, vTot.y - fPad * 2.0f);

	mpCanvasCard->SetPosition(cVector3f(fPad, fPad, 1.0f));
	mpCanvasCard->SetSize(cVector2f(fCanvasW, fBodyH));
	mpCanvasToolbar->SetSize(cVector2f(fCanvasW, kToolbarH));
	mpCanvasToolbarDiv->SetSize(cVector2f(fCanvasW, 1.0f));
	if(mpBtnReset) mpBtnReset->SetPosition(cVector3f(fCanvasW - 72.0f, 7.0f, 1.0f));

	float fHintH = 22.0f;
	mpCanvasViewport->SetPosition(cVector3f(1.0f, kToolbarH, 1.0f));
	mpCanvasViewport->SetSize(cVector2f(cMath::Max(100.0f, fCanvasW - 2.0f), cMath::Max(140.0f, fBodyH - kToolbarH - fHintH)));
	mpLblCanvasHint->SetPosition(cVector3f(10.0f, fBodyH - fHintH + 3.0f, 2.0f));
	mpLblCanvasHint->SetSize(cVector2f(fCanvasW - 20.0f, 16.0f));

	mpInspectorCol->SetPosition(cVector3f(fPad + fCanvasW + fGap, fPad, 1.0f));
	mpInspectorCol->SetSize(cVector2f(fInspW, fBodyH));

	float fC1H = 112.0f;
	float fC2H = 120.0f;
	float fC3H = cMath::Max(176.0f, fBodyH - fC1H - fC2H - 14.0f);

	mpCardBg->SetPosition(cVector3f(0, 0, 1.0f));
	mpCardBg->SetSize(cVector2f(fInspW, fC1H));
	mpCardNotes->SetPosition(cVector3f(0, fC1H + 7.0f, 1.0f));
	mpCardNotes->SetSize(cVector2f(fInspW, fC2H));
	mpCardTypo->SetPosition(cVector3f(0, fC1H + fC2H + 14.0f, 1.0f));
	mpCardTypo->SetSize(cVector2f(fInspW, fC3H));
}

//--------------------------------------------------------------------
// Bind Project, Note Discovery & menu.cfg <Journal> I/O
//--------------------------------------------------------------------

void cProjectJournalDesigner::BindProject(const cProjectStoryInfo& aInfo, bool abHasFC)
{
	mProject = aInfo;
	mbHasFC = abHasFC;
	RefreshNoteStyleList();
	if(mbHasFC && !mProject.msMenuCfgPath.empty())
	{
		LoadFromMenuCfg(mProject.msMenuCfgPath);
		ReloadPreviewAssets();
	}
}

void cProjectJournalDesigner::RefreshNoteStyleList()
{
	tString sPrev;
	if(mlSelectedNoteStyle >= 0 && mlSelectedNoteStyle < (int)mvNoteStyles.size())
		sPrev = mvNoteStyles[mlSelectedNoteStyle];

	mvNoteStyles.clear();
	static const char* kDefaults[4] = { "note_generic", "note_letter", "note_paper01", "diary_paper01" };
	for(int i = 0; i < 4; ++i) mvNoteStyles.push_back(kDefaults[i]);

	auto ScanDir = [&](const tWString& asDir)
	{
		if(asDir.empty() || !cPlatform::FolderExists(asDir)) return;
		tWStringList lst;
		cPlatform::FindFilesInDir(lst, asDir, _W("*_large.tga"), false);
		for(tWStringListIt it = lst.begin(); it != lst.end(); ++it)
		{
			tString fn = cString::To8Char(*it);
			if(fn.size() > 10)
			{
				tString slug = fn.substr(0, fn.size() - 10); // strip "_large.tga"
				if(std::find(mvNoteStyles.begin(), mvNoteStyles.end(), slug) == mvNoteStyles.end())
					mvNoteStyles.push_back(slug);
			}
		}
	};

	if(mbHasFC && !mProject.msRootDir.empty())
		ScanDir(cString::AddSlashAtEndW(cString::ReplaceCharToW(mProject.msRootDir, _W("\\"), _W("/"))) + _W("graphics/journal/"));
	if(mpEditor)
		ScanDir(cString::AddSlashAtEndW(cString::ReplaceCharToW(mpEditor->GetWorkingDir(), _W("\\"), _W("/"))) + _W("graphics/journal/"));

	mlSelectedNoteStyle = 0;
	for(size_t i = 0; i < mvNoteStyles.size(); ++i)
		if(mvNoteStyles[i] == sPrev) { mlSelectedNoteStyle = (int)i; break; }

	if(mpCmbNoteStyle)
	{
		bool bPrevSync = mbSyncing;
		mbSyncing = true;
		mpCmbNoteStyle->ClearItems();
		for(size_t i = 0; i < mvNoteStyles.size(); ++i)
			mpCmbNoteStyle->AddItem(cString::To16Char(mvNoteStyles[i]));
		mpCmbNoteStyle->SetSelectedItem(mlSelectedNoteStyle, false, false);
		mbSyncing = bPrevSync;
	}
}

tString cProjectJournalDesigner::GetActiveBgFileName() const
{
	if(mViewMode < eJView_OpenNote) return tString(kViewBgFiles[(int)mViewMode]);
	tString slug = (mlSelectedNoteStyle >= 0 && mlSelectedNoteStyle < (int)mvNoteStyles.size()) ? mvNoteStyles[mlSelectedNoteStyle] : "note_generic";
	return slug + "_large.tga";
}

tWString cProjectJournalDesigner::ResolveJournalFile(const tString& asFileName) const
{
	if(asFileName.empty() || mpEditor == NULL) return _W("");
	tWString sW = cString::To16Char(asFileName);
	if(mbHasFC && !mProject.msRootDir.empty())
	{
		tWString p = cString::AddSlashAtEndW(cString::ReplaceCharToW(mProject.msRootDir, _W("\\"), _W("/"))) + _W("graphics/journal/") + sW;
		if(cPlatform::FileExists(p)) return p;
	}
	tWString pVan = cString::AddSlashAtEndW(cString::ReplaceCharToW(mpEditor->GetWorkingDir(), _W("\\"), _W("/"))) + _W("graphics/journal/") + sW;
	if(cPlatform::FileExists(pVan)) return pVan;
	return _W("");
}

void cProjectJournalDesigner::LoadFromMenuCfg(const tWString& asMenuCfgPath)
{
	mData.SetDefaults();
	TiXmlDocument doc;
	if(!asMenuCfgPath.empty() && doc.LoadFile(cString::To8Char(asMenuCfgPath).c_str()))
	{
		if(TiXmlElement* pJ = doc.FirstChildElement("Journal"))
		{
			auto RStr = [&](const char* k, const tString& d) -> tString { const char* s = pJ->Attribute(k); return (s && s[0]) ? tString(s) : d; };
			auto RVec = [&](const char* k, const cVector2f& d) -> cVector2f { const char* s = pJ->Attribute(k); return (s && s[0]) ? cString::ToVector2f(s, d) : d; };
			auto RFlt = [&](const char* k, float d) -> float { const char* s = pJ->Attribute(k); return (s && s[0]) ? cString::ToFloat(s, d) : d; };
			auto RInt = [&](const char* k, int d) -> int { const char* s = pJ->Attribute(k); return (s && s[0]) ? cString::ToInt(s, d) : d; };

			mData.msDefaultFont        = RStr("DefaultFont",        mData.msDefaultFont);
			mData.msMenuFont           = RStr("MenuFont",           mData.msMenuFont);
			mData.mfNoteTextWidth      = (float)SnapIntJ((int)(RFlt("NoteTextWidth", mData.mfNoteTextWidth) + 0.5f), 10, 260, 700);
			mData.mlNoteMaxPageRows    = cMath::Clamp(RInt("NoteMaxPageRows", mData.mlNoteMaxPageRows), 6, 28);
			cVector2f vB               = RVec("NoteFontSize", mData.mvNoteFontSize);
			int fb = SnapIntJ((int)(vB.y + 0.5f), 1, 12, 30);
			mData.mvNoteFontSize       = cVector2f((float)fb, (float)fb);
			mData.mfNoteRowDist        = (float)SnapIntJ((int)(RFlt("NoteRowDist", mData.mfNoteRowDist) + 0.5f), 1, 14, 38);
			cVector2f vH               = RVec("NoteHeaderFontSize", mData.mvNoteHeaderFontSize);
			int fh = SnapIntJ((int)(vH.y + 0.5f), 2, 18, 48);
			mData.mvNoteHeaderFontSize = cVector2f((float)fh, (float)fh);
			mData.mfNoteHeaderStartY   = (float)SnapIntJ((int)(RFlt("NoteHeaderStartY", mData.mfNoteHeaderStartY) + 0.5f), 5, 20, 180);
			mData.mfNoteTextStartY     = RFlt("NoteTextStartY", mData.mfNoteTextStartY);
		}
	}
	mbModified = false;
	SyncInspectorFromData();
}

bool cProjectJournalDesigner::SaveToMenuCfg(const tWString& asMenuCfgPath)
{
	if(asMenuCfgPath.empty()) return false;
	TiXmlDocument doc;
	if(cPlatform::FileExists(asMenuCfgPath) && !doc.LoadFile(cString::To8Char(asMenuCfgPath).c_str()))
		return false;

	TiXmlElement* pJ = doc.FirstChildElement("Journal");
	if(pJ == NULL)
	{
		pJ = new TiXmlElement("Journal");
		doc.LinkEndChild(pJ);
	}

	pJ->SetAttribute("DefaultFont", mData.msDefaultFont.c_str());
	pJ->SetAttribute("MenuFont",    mData.msMenuFont.c_str());
	WriteFloatJ(pJ, "NoteTextWidth",      mData.mfNoteTextWidth);
	pJ->SetAttribute("NoteMaxPageRows",   mData.mlNoteMaxPageRows);
	WriteVec2J(pJ,  "NoteFontSize",       mData.mvNoteFontSize);
	WriteFloatJ(pJ, "NoteRowDist",        mData.mfNoteRowDist);
	WriteVec2J(pJ,  "NoteHeaderFontSize", mData.mvNoteHeaderFontSize);
	WriteFloatJ(pJ, "NoteHeaderStartY",   mData.mfNoteHeaderStartY);
	WriteFloatJ(pJ, "NoteTextStartY",     mData.mfNoteHeaderStartY + mData.mvNoteHeaderFontSize.y + 30.0f);

	bool bSaved = doc.SaveFile(cString::To8Char(asMenuCfgPath).c_str());
	if(bSaved) mbModified = false;
	return bSaved;
}

//--------------------------------------------------------------------
// Image I/O & 4 Built-in Procedural Paper Presets
//--------------------------------------------------------------------

void cProjectJournalDesigner::DestroyPreviewAssets()
{
	if(mpSet && mpSet->GetGui())
	{
		if(mpTexActiveBg)   { mpSet->GetGui()->DestroyGfx(mpTexActiveBg);   mpTexActiveBg = NULL; }
		if(mpTexActiveIcon) { mpSet->GetGui()->DestroyGfx(mpTexActiveIcon); mpTexActiveIcon = NULL; }
	}
	if(mpEditor && mpEditor->GetEngine() && mpEditor->GetEngine()->GetResources())
	{
		cFontManager* pFM = mpEditor->GetEngine()->GetResources()->GetFontManager();
		if(mpBodyFont) pFM->Destroy(mpBodyFont);
		if(mpMenuFont) pFM->Destroy(mpMenuFont);
	}
	mpBodyFont = NULL;
	mpMenuFont = NULL;
}

bool cProjectJournalDesigner::LoadImageAsRgba(const tWString& asSrcPath, int& alOutW, int& alOutH, std::vector<unsigned char>& avOutRgba)
{
	alOutW = alOutH = 0; avOutRgba.clear();
	if(asSrcPath.empty() || !cPlatform::FileExists(asSrcPath) || mpEditor == NULL || mpEditor->GetEngine() == NULL) return false;
	cBitmap* pBmp = mpEditor->GetEngine()->GetResources()->GetBitmapLoaderHandler()->LoadBitmap(asSrcPath, eBitmapLoadFlag_ForceNoCompression);
	if(pBmp == NULL) return false;
	int w = pBmp->GetWidth(), h = pBmp->GetHeight(), bpp = pBmp->GetBytesPerPixel();
	ePixelFormat fmt = pBmp->GetPixelFormat();
	cBitmapData* pData = pBmp->GetData(0, 0);
	if(w <= 0 || h <= 0 || pData == NULL || pData->mpData == NULL) { hplDelete(pBmp); return false; }

	avOutRgba.assign((size_t)w * (size_t)h * 4, 255);
	const unsigned char* src = pData->mpData;
	for(int i = 0; i < w * h; ++i)
	{
		const unsigned char* p = src + (size_t)i * (size_t)bpp;
		unsigned char r = 255, g = 255, b = 255, a = 255;
		if(fmt == ePixelFormat_BGRA || (bpp == 4 && fmt == ePixelFormat_BGR)) { b = p[0]; g = p[1]; r = p[2]; a = (bpp >= 4) ? p[3] : 255; }
		else if(fmt == ePixelFormat_BGR)  { b = p[0]; g = p[1]; r = p[2]; }
		else if(fmt == ePixelFormat_RGBA) { r = p[0]; g = p[1]; b = p[2]; a = p[3]; }
		else if(fmt == ePixelFormat_RGB)  { r = p[0]; g = p[1]; b = p[2]; }
		else if(bpp == 1) { r = g = b = p[0]; }
		else { r = p[0]; g = (bpp > 1) ? p[1] : r; b = (bpp > 2) ? p[2] : r; a = (bpp > 3) ? p[3] : 255; }
		avOutRgba[i * 4 + 0] = r; avOutRgba[i * 4 + 1] = g; avOutRgba[i * 4 + 2] = b; avOutRgba[i * 4 + 3] = a;
	}
	alOutW = w; alOutH = h;
	hplDelete(pBmp);
	return true;
}

bool cProjectJournalDesigner::SaveRgbaToTga(const tWString& asOutPath, int alW, int alH, const std::vector<unsigned char>& avRgba)
{
	if(alW <= 0 || alH <= 0 || avRgba.size() < (size_t)alW * (size_t)alH * 4) return false;
	FILE* f = cPlatform::OpenFile(asOutPath, _W("wb"));
	if(f == NULL) return false;
	unsigned char hdr[18]; memset(hdr, 0, sizeof(hdr));
	hdr[2] = 2; hdr[12] = (unsigned char)(alW & 0xFF); hdr[13] = (unsigned char)((alW >> 8) & 0xFF);
	hdr[14] = (unsigned char)(alH & 0xFF); hdr[15] = (unsigned char)((alH >> 8) & 0xFF);
	hdr[16] = 32; hdr[17] = 0x28;
	fwrite(hdr, 1, 18, f);
	std::vector<unsigned char> bgra((size_t)alW * (size_t)alH * 4);
	for(size_t i = 0; i < (size_t)alW * (size_t)alH; ++i)
	{
		bgra[i * 4 + 0] = avRgba[i * 4 + 2]; bgra[i * 4 + 1] = avRgba[i * 4 + 1];
		bgra[i * 4 + 2] = avRgba[i * 4 + 0]; bgra[i * 4 + 3] = avRgba[i * 4 + 3];
	}
	fwrite(&bgra[0], 1, bgra.size(), f);
	fclose(f);
	return true;
}

void cProjectJournalDesigner::ResizeRgbaFit(const std::vector<unsigned char>& avSrc, int alSW, int alSH,
											int alDW, int alDH, std::vector<unsigned char>& avDst)
{
	avDst.assign((size_t)alDW * (size_t)alDH * 4, 0);
	if(alSW <= 0 || alSH <= 0 || alDW <= 0 || alDH <= 0) return;
	float scale = cMath::Min((float)alDW / (float)alSW, (float)alDH / (float)alSH);
	int rw = cMath::Max(1, (int)(alSW * scale + 0.5f));
	int rh = cMath::Max(1, (int)(alSH * scale + 0.5f));
	int ox = (alDW - rw) / 2, oy = (alDH - rh) / 2;
	for(int y = 0; y < rh; ++y)
	{
		float fy = ((float)y + 0.5f) * (float)alSH / (float)rh - 0.5f;
		int y0 = cMath::Clamp((int)floorf(fy), 0, alSH - 1), y1 = cMath::Clamp(y0 + 1, 0, alSH - 1);
		float wy = cMath::Clamp(fy - (float)y0, 0.0f, 1.0f);
		for(int x = 0; x < rw; ++x)
		{
			float fx = ((float)x + 0.5f) * (float)alSW / (float)rw - 0.5f;
			int x0 = cMath::Clamp((int)floorf(fx), 0, alSW - 1), x1 = cMath::Clamp(x0 + 1, 0, alSW - 1);
			float wx = cMath::Clamp(fx - (float)x0, 0.0f, 1.0f);
			size_t i00 = ((size_t)y0 * alSW + x0) * 4, i10 = ((size_t)y0 * alSW + x1) * 4;
			size_t i01 = ((size_t)y1 * alSW + x0) * 4, i11 = ((size_t)y1 * alSW + x1) * 4;
			size_t di  = ((size_t)(oy + y) * alDW + (ox + x)) * 4;
			for(int c = 0; c < 4; ++c)
			{
				float top = avSrc[i00 + c] * (1.0f - wx) + avSrc[i10 + c] * wx;
				float bot = avSrc[i01 + c] * (1.0f - wx) + avSrc[i11 + c] * wx;
				avDst[di + c] = (unsigned char)cMath::Clamp((int)(top * (1.0f - wy) + bot * wy + 0.5f), 0, 255);
			}
		}
	}
}

cGuiGfxElement* cProjectJournalDesigner::CreateGfxFromRgba(const std::vector<unsigned char>& avRgba, int alW, int alH)
{
	if(mpEditor == NULL || mpEditor->GetEngine() == NULL || mpSet == NULL || alW <= 0 || alH <= 0) return NULL;
	cBitmap* pBmp = hplNew(cBitmap, ());
	pBmp->CreateData(cVector3l(alW, alH, 1), ePixelFormat_RGBA, 0, 0);
	memcpy(pBmp->GetData(0, 0)->mpData, &avRgba[0], (size_t)alW * (size_t)alH * 4);
	iTexture* pTex = mpEditor->GetEngine()->GetGraphics()->GetLowLevel()->CreateTexture("ToolhubJTex", eTextureType_Rect, eTextureUsage_Normal);
	if(pTex == NULL || !pTex->CreateFromBitmap(pBmp))
	{
		if(pTex) hplDelete(pTex);
		hplDelete(pBmp);
		return NULL;
	}
	pTex->SetWrapSTR(eTextureWrap_ClampToEdge);
	hplDelete(pBmp);
	return mpSet->GetGui()->CreateGfxTexture(pTex, true, eGuiMaterial_Alpha);
}

void cProjectJournalDesigner::GeneratePaperPresetRgba(ePaperPreset aPreset, int alW, int alH, std::vector<unsigned char>& avOutRgba)
{
	avOutRgba.assign((size_t)alW * (size_t)alH * 4, 0);
	int padX = (alW >= 700) ? 90 : 18;
	int padY = (alH >= 560) ? 34 : 18;
	int x0 = padX, x1 = alW - padX, y0 = padY, y1 = alH - padY;

	for(int y = 0; y < alH; ++y)
	for(int x = 0; x < alW; ++x)
	{
		size_t idx = ((size_t)y * (size_t)alW + (size_t)x) * 4u;
		float nFine = (Hash2DJ(x, y, 71 + (int)aPreset) - 0.5f) * 0.08f;
		float nSoft = (Hash2DJ(x / 8, y / 8, 19 + (int)aPreset) - 0.5f) * 0.07f;

		if(aPreset == ePaper_Parchment)
		{
			// Soft torn parchment edges
			float edgeJitter = sinf((float)y * 0.08f) * 4.0f + cosf((float)x * 0.07f) * 4.0f;
			if(x < x0 + edgeJitter || x > x1 - edgeJitter || y < y0 + edgeJitter || y > y1 - edgeJitter) continue;
			float dx = cMath::Min((float)(x - x0), (float)(x1 - x)) / 42.0f;
			float dy = cMath::Min((float)(y - y0), (float)(y1 - y)) / 42.0f;
			float vig = cMath::Clamp(cMath::Min(dx, dy), 0.0f, 1.0f);
			float burn = 0.55f + 0.45f * powf(vig, 0.55f);
			avOutRgba[idx + 0] = FToByteJ((0.42f * burn + nFine + nSoft));
			avOutRgba[idx + 1] = FToByteJ((0.35f * burn + nFine + nSoft * 0.9f));
			avOutRgba[idx + 2] = FToByteJ((0.25f * burn + nFine * 0.8f));
			avOutRgba[idx + 3] = FToByteJ(cMath::Clamp(vig * 3.5f, 0.0f, 0.94f));
		}
		else if(aPreset == ePaper_Notebook)
		{
			if(x < x0 || x > x1 || y < y0 || y > y1) continue;
			// Punched spiral holes along left margin!
			int hx = x0 + 22;
			bool bHole = false;
			for(int hy = y0 + 28; hy < y1 - 20; hy += 28)
			{
				float d = sqrtf((float)((x - hx) * (x - hx) + (y - hy) * (y - hy)));
				if(d < 7.5f) { bHole = true; break; }
			}
			if(bHole) continue;

			float r = 0.24f + nFine * 0.6f + nSoft * 0.5f;
			float g = 0.25f + nFine * 0.6f + nSoft * 0.5f;
			float b = 0.26f + nFine * 0.6f + nSoft * 0.5f;
			// Pale-blue ruled lines every 22px (matching NoteRowDist!)
			if(y > y0 + 52 && ((y - (y0 + 52)) % 22 == 0)) { r += 0.04f; g += 0.09f; b += 0.16f; }
			// Vertical dark-red margin line
			if(abs(x - (x0 + 52)) <= 1) { r += 0.24f; g -= 0.04f; b -= 0.04f; }
			// Subtle dark page border
			if(x < x0 + 2 || x > x1 - 3 || y < y0 + 2 || y > y1 - 3) { r *= 0.45f; g *= 0.45f; b *= 0.45f; }
			avOutRgba[idx + 0] = FToByteJ(r);
			avOutRgba[idx + 1] = FToByteJ(g);
			avOutRgba[idx + 2] = FToByteJ(b);
			avOutRgba[idx + 3] = 238;
		}
		else if(aPreset == ePaper_Clipboard)
		{
			// Outer dark masonite clipboard board + metal top clip + inner paper sheet!
			int bx0 = x0 - 16, bx1 = x1 + 16, by0 = y0 - 12, by1 = y1 + 12;
			if(x < bx0 || x > bx1 || y < by0 || y > by1) continue;
			bool inPaper = (x >= x0 + 6 && x <= x1 - 6 && y >= y0 + 20 && y <= y1 - 6);
			bool inClip  = (x >= (x0 + x1) / 2 - 74 && x <= (x0 + x1) / 2 + 74 && y >= by0 + 4 && y <= y0 + 28);
			float r, g, b;
			if(inClip)
			{
				float spec = 0.65f + 0.35f * sinf((float)(x - (x0 + x1) / 2 + 74) / 148.0f * 3.14159f);
				r = 0.42f * spec + nFine; g = 0.44f * spec + nFine; b = 0.47f * spec + nFine;
			}
			else if(inPaper)
			{
				r = 0.28f + nFine * 0.7f + nSoft * 0.5f;
				g = 0.27f + nFine * 0.7f + nSoft * 0.5f;
				b = 0.24f + nFine * 0.7f + nSoft * 0.5f;
				if(y == y0 + 58) { r *= 0.6f; g *= 0.6f; b *= 0.6f; }
			}
			else
			{
				r = 0.26f + nFine + nSoft * 0.8f;
				g = 0.17f + nFine * 0.8f + nSoft * 0.6f;
				b = 0.11f + nFine * 0.6f;
			}
			avOutRgba[idx + 0] = FToByteJ(r);
			avOutRgba[idx + 1] = FToByteJ(g);
			avOutRgba[idx + 2] = FToByteJ(b);
			avOutRgba[idx + 3] = 244;
		}
		else // ePaper_Dossier
		{
			if(x < x0 || x > x1 || y < y0 || y > y1) continue;
			float r = 0.15f + nFine * 0.6f + nSoft * 0.5f;
			float g = 0.16f + nFine * 0.6f + nSoft * 0.5f;
			float b = 0.19f + nFine * 0.6f + nSoft * 0.5f;
			bool border = (x == x0 + 10 || x == x1 - 10 || y == y0 + 10 || y == y1 - 10);
			if(border) { r += 0.24f; g += 0.20f; b += 0.14f; }
			avOutRgba[idx + 0] = FToByteJ(r);
			avOutRgba[idx + 1] = FToByteJ(g);
			avOutRgba[idx + 2] = FToByteJ(b);
			avOutRgba[idx + 3] = 236;
		}
	}
}

bool cProjectJournalDesigner::InstallBackgroundForActiveTarget(const std::vector<unsigned char>& avRgba, int alW, int alH)
{
	if(!mbHasFC || mProject.msRootDir.empty()) return false;
	tWString sJDir = cString::AddSlashAtEndW(cString::ReplaceCharToW(mProject.msRootDir, _W("\\"), _W("/"))) + _W("graphics/journal/");
	CreateDirRecursiveJ(sJDir);

	tString sTarget = GetActiveBgFileName();
	std::vector<unsigned char> vFinal;
	int outW = alW, outH = alH;
	if(alW > 800 || alH > 600)
	{
		outW = 800; outH = 600;
		ResizeRgbaFit(avRgba, alW, alH, outW, outH, vFinal);
	}
	else vFinal = avRgba;

	if(!SaveRgbaToTga(sJDir + cString::To16Char(sTarget), outW, outH, vFinal)) return false;

	// If this is an Open Note / Unique Note style, ALSO auto-generate its 64x64 list icon (<slug>_icon.tga)!
	if(mViewMode == eJView_OpenNote && mlSelectedNoteStyle >= 0 && mlSelectedNoteStyle < (int)mvNoteStyles.size())
	{
		std::vector<unsigned char> vIcon;
		ResizeRgbaFit(vFinal, outW, outH, 64, 64, vIcon);
		SaveRgbaToTga(sJDir + cString::To16Char(mvNoteStyles[mlSelectedNoteStyle] + "_icon.tga"), 64, 64, vIcon);
	}
	ReloadPreviewAssets();
	NotifyDirty();
	return true;
}

void cProjectJournalDesigner::ReloadPreviewAssets()
{
	DestroyPreviewAssets();
	tWString sBg = ResolveJournalFile(GetActiveBgFileName());
	if(!sBg.empty())
	{
		int w = 0, h = 0; std::vector<unsigned char> rgba;
		if(LoadImageAsRgba(sBg, w, h, rgba))
			mpTexActiveBg = CreateGfxFromRgba(rgba, w, h);
	}
	if(mViewMode == eJView_OpenNote && mlSelectedNoteStyle >= 0 && mlSelectedNoteStyle < (int)mvNoteStyles.size())
	{
		tWString sIc = ResolveJournalFile(mvNoteStyles[mlSelectedNoteStyle] + "_icon.tga");
		if(!sIc.empty())
		{
			int w = 0, h = 0; std::vector<unsigned char> rgba;
			if(LoadImageAsRgba(sIc, w, h, rgba))
				mpTexActiveIcon = CreateGfxFromRgba(rgba, w, h);
		}
	}
	if(mpEditor && mpEditor->GetEngine())
	{
		cFontManager* pFM = mpEditor->GetEngine()->GetResources()->GetFontManager();
		if(!mData.msDefaultFont.empty()) mpBodyFont = pFM->CreateFontData(mData.msDefaultFont);
		if(!mData.msMenuFont.empty())    mpMenuFont = pFM->CreateFontData(mData.msMenuFont);
	}
}

//--------------------------------------------------------------------
// Live 800x600 Journal Canvas Drawing
//--------------------------------------------------------------------

void cProjectJournalDesigner::ComputeViewportRect(cVector2f& avOutOrigin, float& afOutScale) const
{
	if(mpCanvasViewport == NULL) { avOutOrigin = 0; afOutScale = 0.5f; return; }
	cVector3f gp = mpCanvasViewport->GetGlobalPosition();
	cVector2f gs = mpCanvasViewport->GetSize();
	float pad = 10.0f;
	float aw = cMath::Max(120.0f, gs.x - pad * 2.0f);
	float ah = cMath::Max(90.0f,  gs.y - pad * 2.0f);
	afOutScale = cMath::Min(aw / kVirtW, ah / kVirtH);
	float dw = kVirtW * afOutScale, dh = kVirtH * afOutScale;
	avOutOrigin = cVector2f(gp.x + (gs.x - dw) * 0.5f, gp.y + (gs.y - dh) * 0.5f);
}

void cProjectJournalDesigner::DrawWireRect(const cVector2f& avPos, const cVector2f& avSize, float afZ, float afThick, const cColor& aCol)
{
	if(mpWhiteGfx == NULL || mpSet == NULL || afThick <= 0.05f) return;
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(avPos.x, avPos.y, afZ), cVector2f(avSize.x, afThick), aCol);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(avPos.x, avPos.y + avSize.y - afThick, afZ), cVector2f(avSize.x, afThick), aCol);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(avPos.x, avPos.y, afZ), cVector2f(afThick, avSize.y), aCol);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(avPos.x + avSize.x - afThick, avPos.y, afZ), cVector2f(afThick, avSize.y), aCol);
}

bool cProjectJournalDesigner::Canvas_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpWhiteGfx == NULL || mpSet == NULL) return true;
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	iFontData* pGuiFont  = mpSet->GetSkin()->GetFont(eGuiSkinFont_Default)->mpFont;
	iFontData* pHdrFont  = mpMenuFont ? mpMenuFont : pGuiFont;
	iFontData* pBodyFont = mpBodyFont ? mpBodyFont : pGuiFont;

	cVector2f vOrig; float fS = 1.0f;
	ComputeViewportRect(vOrig, fS);
	float fZ = mpCanvasViewport->GetGlobalPosition().z + 0.5f;
	cVector2f vDrawSz(kVirtW * fS, kVirtH * fS);
	auto ToScr = [&](const cVector2f& vp) -> cVector2f { return cVector2f(vOrig.x + vp.x * fS, vOrig.y + vp.y * fS); };

	// Dark atmospheric 800x600 backdrop
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vOrig.x, vOrig.y, fZ), vDrawSz, cColor(0.055f, 0.060f, 0.072f, 1.0f));
	DrawWireRect(vOrig, vDrawSz, fZ + 0.04f, 1.0f, pal.mBorderStrong);

	// Centered Journal / Note background graphic (exact LuxJournal::OnDraw behavior: 400-w/2, 300-h/2!)
	if(mpTexActiveBg)
	{
		cVector2f sz = mpTexActiveBg->GetImageSize();
		if(sz.x > 4.0f && sz.y > 4.0f)
		{
			cVector2f p = ToScr(cVector2f(400.0f - sz.x * 0.5f, 300.0f - sz.y * 0.5f));
			mpSet->DrawGfx(mpTexActiveBg, cVector3f(p.x, p.y, fZ + 0.12f), sz * fS, cColor(1, 1));
		}
	}
	else if(pGuiFont)
	{
		cVector2f c = ToScr(cVector2f(400.0f, 290.0f));
		mpSet->DrawFont(_W("(No background image yet — click a Paper Preset or Swap Background!)"), pGuiFont,
						cVector3f(c.x, c.y, fZ + 0.15f), cVector2f(11.0f, 11.0f), pal.mTextMuted, eFontAlign_Center);
	}

	// Render live UI content matching the selected Journal Screen!
	if(mViewMode == eJView_Hub && pHdrFont)
	{
		static const wchar_t* kHub[3] = { L"Notes", L"Diaries", L"Mementos" };
		for(int i = 0; i < 3; ++i)
		{
			cVector2f p = ToScr(cVector2f(400.0f, 200.0f + (float)i * 64.0f));
			float fs = cMath::Max(12.0f, 34.0f * fS);
			mpSet->DrawFont(kHub[i], pHdrFont, cVector3f(p.x, p.y, fZ + 0.25f), cVector2f(fs, fs),
							i == 0 ? cColor(1.0f, 0.90f, 0.55f, 0.98f) : cColor(0.95f, 0.95f, 0.95f, 0.92f), eFontAlign_Center);
		}
	}
	else if((mViewMode == eJView_Notes || mViewMode == eJView_Diaries || mViewMode == eJView_Mementos) && pHdrFont && pBodyFont)
	{
		const wchar_t* hdr = (mViewMode == eJView_Notes) ? L"Notes" : ((mViewMode == eJView_Diaries) ? L"Diaries" : L"Mementos");
		cVector2f hp = ToScr(cVector2f(400.0f, 40.0f));
		float hfs = cMath::Max(11.0f, 30.0f * fS);
		mpSet->DrawFont(hdr, pHdrFont, cVector3f(hp.x, hp.y, fZ + 0.25f), cVector2f(hfs, hfs), cColor(0.96f, 0.95f, 0.90f, 0.96f), eFontAlign_Center);

		static const wchar_t* kSample[4] = {
			L"Facility Incident Report - Sector B",
			L"Maintenance Keycode Reminder",
			L"Dr. Vance's Lab Observation #04",
			L"Emergency Power Restoration Log"
		};
		float bfs = cMath::Max(9.0f, 20.0f * fS);
		for(int i = 0; i < 4; ++i)
		{
			cVector2f lp = ToScr(cVector2f(175.0f, 132.0f + (float)i * 44.0f));
			mpSet->DrawFont(kSample[i], pBodyFont, cVector3f(lp.x, lp.y, fZ + 0.25f), cVector2f(bfs, bfs),
							i == 0 ? cColor(1.0f, 0.88f, 0.50f, 0.98f) : cColor(0.92f, 0.92f, 0.92f, 0.90f), eFontAlign_Left);
		}
	}
	else if(mViewMode == eJView_OpenNote)
	{
		// Draw subtle guide showing NoteTextWidth column box
		cVector2f colPos = ToScr(cVector2f(400.0f - mData.mfNoteTextWidth * 0.5f, mData.mfNoteHeaderStartY));
		cVector2f colSz(mData.mfNoteTextWidth * fS, (490.0f - mData.mfNoteHeaderStartY) * fS);
		DrawWireRect(colPos, colSz, fZ + 0.18f, 1.0f, cColor(pal.mAccent.r, pal.mAccent.g, pal.mAccent.b, 0.28f));

		if(pHdrFont)
		{
			cVector2f hp = ToScr(cVector2f(400.0f, mData.mfNoteHeaderStartY));
			float hfs = cMath::Max(10.0f, mData.mvNoteHeaderFontSize.y * fS);
			mpSet->DrawFont(_W("Maintenance Log - Entry #14"), pHdrFont, cVector3f(hp.x, hp.y, fZ + 0.28f),
							cVector2f(hfs, hfs), cColor(0.98f, 0.96f, 0.90f, 0.98f), eFontAlign_Center);
		}

		if(pBodyFont)
		{
			tWString sSample = _W("October 19th. The backup generator in the lower corridor stopped responding just after midnight. ")
							   _W("I left the override key inside the storage locker before sealing the bulkhead door behind me. ")
							   _W("If anyone finds this note, do not step into the dark without a working light source.");
			tWStringVec vRows;
			pBodyFont->GetWordWrapRows(mData.mfNoteTextWidth, mData.mvNoteFontSize.y, mData.mvNoteFontSize.y, sSample, &vRows);
			int maxR = cMath::Min((int)vRows.size(), mData.mlNoteMaxPageRows);
			float fHalf = (float)maxR * 0.5f;
			float startY = 300.0f - (mData.mfNoteRowDist * fHalf);
			if(startY < mData.mfNoteHeaderStartY + mData.mvNoteHeaderFontSize.y + 18.0f)
				startY = mData.mfNoteHeaderStartY + mData.mvNoteHeaderFontSize.y + 18.0f;

			float bfs = cMath::Max(8.0f, mData.mvNoteFontSize.y * fS);
			for(int r = 0; r < maxR; ++r)
			{
				cVector2f rp = ToScr(cVector2f(400.0f - mData.mfNoteTextWidth * 0.5f, startY + (float)r * mData.mfNoteRowDist));
				mpSet->DrawFont(vRows[r], pBodyFont, cVector3f(rp.x, rp.y, fZ + 0.28f),
								cVector2f(bfs, bfs), cColor(0.96f, 0.96f, 0.94f, 0.96f), eFontAlign_Left);
			}
		}

		// Mini icon thumbnail preview in bottom-right corner
		if(mpTexActiveIcon)
		{
			cVector2f ip = ToScr(cVector2f(734.0f, 534.0f));
			cVector2f is(44.0f * fS, 44.0f * fS);
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(ip.x - 3, ip.y - 3, fZ + 0.24f), is + cVector2f(6, 6), cColor(0.05f, 0.06f, 0.08f, 0.85f));
			mpSet->DrawGfx(mpTexActiveIcon, cVector3f(ip.x, ip.y, fZ + 0.28f), is, cColor(1, 1));
			DrawWireRect(ip - cVector2f(3, 3), is + cVector2f(6, 6), fZ + 0.30f, 1.0f, pal.mBorderStrong);
		}
	}

	// Bottom "Back" button preview matching LuxJournal (mfBackTextY = 530)
	if(pHdrFont)
	{
		cVector2f bp = ToScr(cVector2f(400.0f, 530.0f));
		float bs = cMath::Max(10.0f, 26.0f * fS);
		mpSet->DrawFont(_W("Back"), pHdrFont, cVector3f(bp.x, bp.y, fZ + 0.25f), cVector2f(bs, bs), cColor(0.92f, 0.92f, 0.92f, 0.88f), eFontAlign_Center);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectJournalDesigner, Canvas_OnDraw);

//--------------------------------------------------------------------
// Knurled Drag-Scrub Wheels
//--------------------------------------------------------------------

void cProjectJournalDesigner::SyncWheelsFromData()
{
	mvWheels[eJW_TextW].mlValue   = SnapIntJ((int)(mData.mfNoteTextWidth + 0.5f), 10, 260, 700);
	mvWheels[eJW_MaxRows].mlValue = cMath::Clamp(mData.mlNoteMaxPageRows, 6, 28);
	mvWheels[eJW_BodyPt].mlValue  = SnapIntJ((int)(mData.mvNoteFontSize.y + 0.5f), 1, 12, 30);
	mvWheels[eJW_RowDist].mlValue = SnapIntJ((int)(mData.mfNoteRowDist + 0.5f), 1, 14, 38);
	mvWheels[eJW_HdrPt].mlValue   = SnapIntJ((int)(mData.mvNoteHeaderFontSize.y + 0.5f), 2, 18, 48);
	mvWheels[eJW_HdrY].mlValue    = SnapIntJ((int)(mData.mfNoteHeaderStartY + 0.5f), 5, 20, 180);
}

void cProjectJournalDesigner::ApplyWheelValueToData(eWheelId aId, int alVal)
{
	sScrubWheel& wh = mvWheels[aId];
	int sn = SnapIntJ(alVal, wh.mlStep, wh.mlMin, wh.mlMax);
	if(sn == wh.mlValue) return;
	wh.mlValue = sn;
	switch(aId)
	{
	case eJW_TextW:   mData.mfNoteTextWidth = (float)sn; break;
	case eJW_MaxRows: mData.mlNoteMaxPageRows = sn; break;
	case eJW_BodyPt:  mData.mvNoteFontSize = cVector2f((float)sn, (float)sn); break;
	case eJW_RowDist: mData.mfNoteRowDist = (float)sn; break;
	case eJW_HdrPt:   mData.mvNoteHeaderFontSize = cVector2f((float)sn, (float)sn); break;
	case eJW_HdrY:    mData.mfNoteHeaderStartY = (float)sn; break;
	default: break;
	}
	NotifyDirty();
}

bool cProjectJournalDesigner::Wheel_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == NULL || mpWhiteGfx == NULL || mpSet == NULL) return true;
	int id = apWidget->GetUserValue();
	if(id < 0 || id >= eJW_Count) return true;
	const sScrubWheel& wh = mvWheels[id];
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	iFontData* pFont = mpSet->GetSkin()->GetFont(eGuiSkinFont_Default)->mpFont;

	cVector3f p = apWidget->GetGlobalPosition();
	cVector2f s = apWidget->GetSize();
	float z = p.z + 0.2f;
	bool bAct = (mlActiveWheelDrag == id);

	cColor bg = bAct ? cColor(pal.mAccent.r * 0.20f + 0.06f, pal.mAccent.g * 0.20f + 0.07f, pal.mAccent.b * 0.20f + 0.10f, 1.0f)
					 : (wh.mbHovered ? cColor(0.11f, 0.13f, 0.17f, 1.0f) : pal.mInputWell);
	cColor rim = bAct ? pal.mAccent : (wh.mbHovered ? pal.mAccentBright : pal.mBorderStrong);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(p.x, p.y, z), s, bg);
	DrawWireRect(cVector2f(p.x, p.y), s, z + 0.08f, bAct ? 1.5f : 1.0f, rim);

	if(pFont)
	{
		mpSet->DrawFont(wh.msLabel, pFont, cVector3f(p.x + 6.0f, p.y + 4.0f, z + 0.10f), cVector2f(10.0f, 10.0f), pal.mTextMuted, eFontAlign_Left);
		mpSet->DrawFont(cString::ToStringW(wh.mlValue), pFont, cVector3f(p.x + s.x - 6.0f, p.y + 4.0f, z + 0.10f),
						cVector2f(11.0f, 11.0f), bAct ? pal.mAccentBright : pal.mTextPrimary, eFontAlign_Right);
	}

	float trackY = p.y + s.y - 16.0f, trackH = 12.0f;
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(p.x + 4.0f, trackY, z + 0.04f), cVector2f(s.x - 8.0f, trackH), cColor(0.03f, 0.04f, 0.05f, 0.90f));
	float stepPx = 7.0f;
	float phase = fmodf(wh.mfTickPhase, stepPx);
	if(phase < 0.0f) phase += stepPx;
	for(float tx = p.x + 6.0f + phase; tx < p.x + s.x - 6.0f; tx += stepPx)
	{
		float dC = fabsf((tx - (p.x + s.x * 0.5f)) / cMath::Max(1.0f, s.x * 0.5f));
		float bright = cMath::Clamp(1.0f - dC * 0.72f, 0.25f, 1.0f);
		cColor tc = bAct ? cColor(pal.mAccent.r, pal.mAccent.g, pal.mAccent.b, 0.95f * bright) : cColor(0.66f, 0.72f, 0.82f, 0.62f * bright);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(tx, trackY + 2.0f, z + 0.06f), cVector2f(2.0f, trackH - 4.0f), tc);
	}
	float frac = (wh.mlMax > wh.mlMin) ? ((float)(wh.mlValue - wh.mlMin) / (float)(wh.mlMax - wh.mlMin)) : 0.0f;
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(p.x + 4.0f, p.y + s.y - 3.0f, z + 0.09f), cVector2f((s.x - 8.0f) * cMath::Clamp(frac, 0.0f, 1.0f), 2.5f), pal.mAccent);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectJournalDesigner, Wheel_OnDraw);

bool cProjectJournalDesigner::Wheel_MouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == NULL) return true;
	int id = apWidget->GetUserValue();
	if(id < 0 || id >= eJW_Count) return true;
	if(aData.mlVal == eGuiMouseButton_WheelUp)   { mvWheels[id].mfTickPhase += 5.0f; ApplyWheelValueToData((eWheelId)id, mvWheels[id].mlValue + mvWheels[id].mlStep); return true; }
	if(aData.mlVal == eGuiMouseButton_WheelDown) { mvWheels[id].mfTickPhase -= 5.0f; ApplyWheelValueToData((eWheelId)id, mvWheels[id].mlValue - mvWheels[id].mlStep); return true; }
	if(aData.mlVal == eGuiMouseButton_Left)
	{
		mlActiveWheelDrag = id; mfWheelDragStartX = aData.mvPos.x; mlWheelDragStartVal = mvWheels[id].mlValue;
		if(mpSet) mpSet->SetAttentionWidget(apWidget);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectJournalDesigner, Wheel_MouseDown);

bool cProjectJournalDesigner::Wheel_MouseMove(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mlActiveWheelDrag < 0 || mlActiveWheelDrag >= eJW_Count) return true;
	float dx = aData.mvPos.x - mfWheelDragStartX;
	sScrubWheel& wh = mvWheels[mlActiveWheelDrag];
	wh.mfTickPhase = dx * 0.65f;
	int steps = (int)floorf(dx / 8.0f + (dx >= 0.0f ? 0.5f : -0.5f));
	ApplyWheelValueToData((eWheelId)mlActiveWheelDrag, mlWheelDragStartVal + steps * wh.mlStep);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectJournalDesigner, Wheel_MouseMove);

bool cProjectJournalDesigner::Wheel_MouseUp(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mlActiveWheelDrag >= 0)
	{
		mlActiveWheelDrag = -1;
		if(mpSet && mpSet->GetAttentionWidget() == apWidget) mpSet->SetAttentionWidget(NULL);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectJournalDesigner, Wheel_MouseUp);

bool cProjectJournalDesigner::Wheel_MouseEnter(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget) { int id = apWidget->GetUserValue(); if(id >= 0 && id < eJW_Count) mvWheels[id].mbHovered = true; }
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectJournalDesigner, Wheel_MouseEnter);

bool cProjectJournalDesigner::Wheel_MouseLeave(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget) { int id = apWidget->GetUserValue(); if(id >= 0 && id < eJW_Count) mvWheels[id].mbHovered = false; }
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectJournalDesigner, Wheel_MouseLeave);

//--------------------------------------------------------------------
// Inspector Sync & Callbacks
//--------------------------------------------------------------------

void cProjectJournalDesigner::SyncInspectorFromData()
{
	mbSyncing = true;
	for(int i = 0; i < eJView_Count; ++i)
		if(mvBtnView[i]) mvBtnView[i]->SetPressed(i == (int)mViewMode, false);
	if(mpLblBgTarget)
		mpLblBgTarget->SetText(_W("Active Target: graphics/journal/") + cString::To16Char(GetActiveBgFileName()));
	if(mpTxtDefFont)  mpTxtDefFont->SetText(cString::To16Char(mData.msDefaultFont));
	if(mpTxtMenuFont) mpTxtMenuFont->SetText(cString::To16Char(mData.msMenuFont));
	if(mpLblNoteUsage && mlSelectedNoteStyle >= 0 && mlSelectedNoteStyle < (int)mvNoteStyles.size())
	{
		tWString sSlug = cString::To16Char(mvNoteStyles[mlSelectedNoteStyle]);
		mpLblNoteUsage->SetText(_W("Script: AddNote(\"Entry\", \"") + sSlug + _W(".tga\")  |  BG & icon are per-note; fonts below are global."));
	}
	SyncWheelsFromData();
	mbSyncing = false;
}

void cProjectJournalDesigner::NotifyDirty()
{
	mbModified = true;
	if(mpFcOwner) mpFcOwner->NotifyChildDirty();
}

bool cProjectJournalDesigner::ViewBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == NULL) return true;
	mViewMode = (eViewMode)cMath::Clamp(apWidget->GetUserValue(), 0, (int)eJView_Count - 1);
	ReloadPreviewAssets();
	SyncInspectorFromData();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectJournalDesigner, ViewBtn_Pressed);

bool cProjectJournalDesigner::BtnReset_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	mData.SetDefaults();
	ReloadPreviewAssets();
	SyncInspectorFromData();
	NotifyDirty();
	if(mpProjOwner) mpProjOwner->NotifyExternalStatus(_W("Reset Journal typography to defaults (Save FC Configs to write menu.cfg)"), false, true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectJournalDesigner, BtnReset_Pressed);

bool cProjectJournalDesigner::BtnSwapBg_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(!mbHasFC || mpSet == NULL) return true;
	mlPickerPurpose = 0;
	mvPickerFiles.clear();
	tWString sStart = cString::AddSlashAtEndW(mProject.msRootDir) + _W("graphics/");
	if(!cPlatform::FolderExists(sStart)) sStart = mpEditor->GetWorkingDir();
	cGuiPopUpFilePicker* pPick = mpSet->CreatePopUpLoadFilePicker(mvPickerFiles, false, sStart, false, this, kGuiCallback(FilePicker_Callback));
	if(pPick)
	{
		pPick->AddCategory(_W("TGA / DDS (800x600 or 512x512 rec.)"), _W("*.tga;*.dds"));
		pPick->AddCategory(_W("All Images"), _W("*.tga;*.dds;*.png;*.bmp;*.jpg"));
		pPick->AddCategory(_W("All Files"), _W("*.*"));
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectJournalDesigner, BtnSwapBg_Pressed);

bool cProjectJournalDesigner::BtnStockBg_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(!mbHasFC || mProject.msRootDir.empty()) return true;
	tWString sJDir = cString::AddSlashAtEndW(cString::ReplaceCharToW(mProject.msRootDir, _W("\\"), _W("/"))) + _W("graphics/journal/");
	tWString sF = sJDir + cString::To16Char(GetActiveBgFileName());
	if(cPlatform::FileExists(sF)) cPlatform::RemoveFile(sF);
	ReloadPreviewAssets();
	if(mpProjOwner) mpProjOwner->NotifyExternalStatus(_W("Restored stock Journal graphic for ") + cString::To16Char(GetActiveBgFileName()), false, true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectJournalDesigner, BtnStockBg_Pressed);

bool cProjectJournalDesigner::PaperPreset_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == NULL || !mbHasFC) return true;
	ePaperPreset p = (ePaperPreset)cMath::Clamp(apWidget->GetUserValue(), 0, (int)ePaper_Count - 1);
	int w = (mViewMode == eJView_OpenNote) ? 580 : 800;
	int h = (mViewMode == eJView_OpenNote) ? 520 : 600;
	std::vector<unsigned char> rgba;
	GeneratePaperPresetRgba(p, w, h, rgba);
	if(InstallBackgroundForActiveTarget(rgba, w, h) && mpProjOwner)
		mpProjOwner->NotifyExternalStatus(_W("Applied ") + tWString(kPaperLabels[(int)p]) + _W(" background to graphics/journal/") + cString::To16Char(GetActiveBgFileName()), false, true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectJournalDesigner, PaperPreset_Pressed);

bool cProjectJournalDesigner::NoteStyle_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing || mpCmbNoteStyle == NULL) return true;
	int sel = mpCmbNoteStyle->GetSelectedItem();
	if(sel >= 0 && sel < (int)mvNoteStyles.size())
	{
		mlSelectedNoteStyle = sel;
		mViewMode = eJView_OpenNote;
		ReloadPreviewAssets();
		SyncInspectorFromData();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectJournalDesigner, NoteStyle_Changed);

bool cProjectJournalDesigner::BtnCreateNoteStyle_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(!mbHasFC || mpTxtNewNoteName == NULL) return true;
	tString slug = SanitizeNoteSlug(cString::To8Char(mpTxtNewNoteName->GetText()));
	if(slug.empty()) slug = "note_custom_01";

	mViewMode = eJView_OpenNote;
	if(std::find(mvNoteStyles.begin(), mvNoteStyles.end(), slug) == mvNoteStyles.end())
		mvNoteStyles.push_back(slug);
	for(size_t i = 0; i < mvNoteStyles.size(); ++i)
		if(mvNoteStyles[i] == slug) { mlSelectedNoteStyle = (int)i; break; }

	// Seed the new unique note with a clean Notebook sheet (user can immediately swap or apply any paper preset!)
	std::vector<unsigned char> rgba;
	GeneratePaperPresetRgba(ePaper_Notebook, 580, 520, rgba);
	InstallBackgroundForActiveTarget(rgba, 580, 520);
	RefreshNoteStyleList();
	for(size_t i = 0; i < mvNoteStyles.size(); ++i)
		if(mvNoteStyles[i] == slug) { mlSelectedNoteStyle = (int)i; break; }
	if(mpCmbNoteStyle) mpCmbNoteStyle->SetSelectedItem(mlSelectedNoteStyle, false, false);
	ReloadPreviewAssets();
	SyncInspectorFromData();
	if(mpProjOwner)
		mpProjOwner->NotifyExternalStatus(_W("Created unique note style '") + cString::To16Char(slug) + _W("' (_large.tga + _icon.tga)! Swap its BG or bind it to a .ent."), false, true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectJournalDesigner, BtnCreateNoteStyle_Pressed);

bool cProjectJournalDesigner::BtnAssignEnt_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(!mbHasFC || mpSet == NULL) return true;
	mlPickerPurpose = 3;
	mvPickerFiles.clear();
	tWString sStart = cString::AddSlashAtEndW(mProject.msRootDir) + _W("entities/");
	if(!cPlatform::FolderExists(sStart)) sStart = cString::AddSlashAtEndW(mProject.msRootDir);
	cGuiPopUpFilePicker* pPick = mpSet->CreatePopUpLoadFilePicker(mvPickerFiles, false, sStart, false, this, kGuiCallback(FilePicker_Callback));
	if(pPick)
	{
		pPick->AddCategory(_W("Note / Diary Entities (*.ent)"), _W("*.ent"));
		pPick->AddCategory(_W("All Files"), _W("*.*"));
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectJournalDesigner, BtnAssignEnt_Pressed);

bool cProjectJournalDesigner::FontField_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing) return true;
	if(mpTxtDefFont)  mData.msDefaultFont = cString::To8Char(mpTxtDefFont->GetText());
	if(mpTxtMenuFont) mData.msMenuFont    = cString::To8Char(mpTxtMenuFont->GetText());
	ReloadPreviewAssets();
	NotifyDirty();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectJournalDesigner, FontField_Changed);

bool cProjectJournalDesigner::FontBrowse_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == NULL || mpSet == NULL || mpEditor == NULL) return true;
	mlPickerPurpose = apWidget->GetUserValue(); // 1=DefFont, 2=MenuFont
	mvPickerFiles.clear();
	tWString sStart = (mbHasFC && !mProject.msRootDir.empty() && cPlatform::FolderExists(cString::AddSlashAtEndW(mProject.msRootDir) + _W("fonts/")))
		? (cString::AddSlashAtEndW(mProject.msRootDir) + _W("fonts/"))
		: (cString::AddSlashAtEndW(mpEditor->GetWorkingDir()) + _W("fonts/"));
	cGuiPopUpFilePicker* pPick = mpSet->CreatePopUpLoadFilePicker(mvPickerFiles, false, sStart, false, this, kGuiCallback(FilePicker_Callback));
	if(pPick)
	{
		pPick->AddCategory(_W("HPL2 Fonts (*.fnt)"), _W("*.fnt"));
		pPick->AddCategory(_W("All Files"), _W("*.*"));
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectJournalDesigner, FontBrowse_Pressed);

bool cProjectJournalDesigner::FilePicker_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal != 1 || mvPickerFiles.empty()) return true;
	tWString sPicked = mvPickerFiles[0];

	if(mlPickerPurpose == 0)
	{
		int w = 0, h = 0; std::vector<unsigned char> rgba;
		if(LoadImageAsRgba(sPicked, w, h, rgba))
		{
			InstallBackgroundForActiveTarget(rgba, w, h);
			if(mpProjOwner)
				mpProjOwner->NotifyExternalStatus(_W("Installed custom background into graphics/journal/") + cString::To16Char(GetActiveBgFileName()), false, true);
		}
		else if(mpProjOwner)
			mpProjOwner->NotifyExternalStatus(_W("Could not decode image (use .tga, .dds, .png, or .bmp)"), true, false);
	}
	else if(mlPickerPurpose == 1 || mlPickerPurpose == 2)
	{
		tString sFnt = cString::To8Char(cString::GetFileNameW(sPicked));
		if(mlPickerPurpose == 1) mData.msDefaultFont = sFnt;
		else                     mData.msMenuFont    = sFnt;
		ReloadPreviewAssets();
		SyncInspectorFromData();
		NotifyDirty();
	}
	else if(mlPickerPurpose == 3 && mlSelectedNoteStyle >= 0 && mlSelectedNoteStyle < (int)mvNoteStyles.size())
	{
		// Bind selected unique note style directly to the chosen .ent file's ImageFile UserDefinedVariable!
		tString sImgVal = mvNoteStyles[mlSelectedNoteStyle] + ".tga";
		TiXmlDocument doc;
		if(doc.LoadFile(cString::To8Char(sPicked).c_str()))
		{
			TiXmlElement* pRoot = doc.FirstChildElement("Entity");
			TiXmlElement* pVars = pRoot ? pRoot->FirstChildElement("UserDefinedVariables") : NULL;
			if(pVars)
			{
				bool bFound = false;
				for(TiXmlElement* pV = pVars->FirstChildElement("Var"); pV; pV = pV->NextSiblingElement("Var"))
				{
					const char* nm = pV->Attribute("Name");
					if(nm && strcmp(nm, "ImageFile") == 0)
					{
						pV->SetAttribute("Value", sImgVal.c_str());
						bFound = true;
						break;
					}
				}
				if(!bFound)
				{
					TiXmlElement* pNew = new TiXmlElement("Var");
					pNew->SetAttribute("Name", "ImageFile");
					pNew->SetAttribute("Value", sImgVal.c_str());
					pVars->LinkEndChild(pNew);
				}
				if(doc.SaveFile(cString::To8Char(sPicked).c_str()) && mpProjOwner)
					mpProjOwner->NotifyExternalStatus(_W("Bound unique page '") + cString::To16Char(sImgVal) + _W("' to ") + cString::GetFileNameW(sPicked) + _W("!"), false, true);
			}
			else if(mpProjOwner)
				mpProjOwner->NotifyExternalStatus(_W("Selected .ent has no UserDefinedVariables section."), true, false);
		}
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectJournalDesigner, FilePicker_Callback);
