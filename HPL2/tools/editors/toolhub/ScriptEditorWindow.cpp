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

#include "ScriptEditorWindow.h"
#include "ScriptNodeWorkspace.h"
#include "ScriptEventWorkspace.h"
#include "../common/EntityWrapperArea.h"
#include "ToolhubTheme.h"
#include "ToolhubScriptAPI.h"

#include "../common/EditorWorld.h"
#include "../common/EntityWrapper.h"

#include <angelscript.h>
#include "impl/scriptstring.h"

#if USE_SDL2
#include "SDL2/SDL.h"
#endif

#include <algorithm>
#include <cctype>
#include <cstdio>

//--------------------------------------------------------------------
// AngelScript Validator Helper
//--------------------------------------------------------------------

namespace
{
	struct cAsCheckMessage
	{
		int mlRow;
		int mlCol;
		int mlType;
		tString msMessage;
	};

	struct cAsCheckCollector
	{
		std::vector<cAsCheckMessage> mvMessages;

		void OnMessage(const asSMessageInfo* apMsg)
		{
			if(apMsg == NULL) return;
			cAsCheckMessage m;
			m.mlRow = apMsg->row;
			m.mlCol = apMsg->col;
			m.mlType = (int)apMsg->type;
			m.msMessage = apMsg->message ? apMsg->message : "";
			mvMessages.push_back(m);
		}
	};

	static void DummyAsGenericFunc(asIScriptGeneric*) {}

	static bool IsIdentStart(char c)
	{
		return std::isalpha((unsigned char)c) || c == '_';
	}

	static bool IsIdentChar(char c)
	{
		return std::isalnum((unsigned char)c) || c == '_';
	}

	static tString ToLowerAscii(const tString& s)
	{
		tString out = s;
		for(size_t i = 0; i < out.size(); ++i)
			out[i] = (char)std::tolower((unsigned char)out[i]);
		return out;
	}

	static bool CompareMapObjEntry(const cScriptMapObjectEntry& a, const cScriptMapObjectEntry& b)
	{
		if(a.msCategory != b.msCategory)
			return a.msCategory < b.msCategory;
		return ToLowerAscii(a.msName) < ToLowerAscii(b.msName);
	}

	// Dark syntax palette
	static const cColor kErrorLineBGDark (0.420f, 0.110f, 0.130f, 0.52f);
	static const cColor kErrorLineBGLight(0.950f, 0.720f, 0.720f, 0.75f);
	static const cColor kErrorMarker     (0.937f, 0.267f, 0.267f, 1.0f);
	static const cColor kFindMatchBG     (0.850f, 0.620f, 0.140f, 0.30f);
	static const cColor kFindActiveBG    (0.950f, 0.680f, 0.160f, 0.58f);

	static const cColor kSynDefaultDark      (0.890f, 0.910f, 0.949f, 1.0f);
	static const cColor kSynGutterNumDark    (0.420f, 0.467f, 0.553f, 1.0f);
	static const cColor kSynGutterActiveDark (0.850f, 0.880f, 0.940f, 1.0f);
	static const cColor kSynKeywordDark      (0.780f, 0.573f, 0.918f, 1.0f);
	static const cColor kSynTypeDark         (0.310f, 0.820f, 0.773f, 1.0f);
	static const cColor kSynApiFuncDark      (0.376f, 0.647f, 0.980f, 1.0f);
	static const cColor kSynCallbackDark     (0.961f, 0.651f, 0.137f, 1.0f);
	static const cColor kSynStringDark       (0.525f, 0.937f, 0.675f, 1.0f);
	static const cColor kSynNumberDark       (0.992f, 0.729f, 0.455f, 1.0f);
	static const cColor kSynCommentDark      (0.445f, 0.508f, 0.599f, 1.0f);
	static const cColor kSynPunctDark        (0.580f, 0.639f, 0.722f, 1.0f);

	// Light syntax palette
	static const cColor kSynDefaultLight      (0.118f, 0.145f, 0.196f, 1.0f);
	static const cColor kSynGutterNumLight    (0.490f, 0.533f, 0.600f, 1.0f);
	static const cColor kSynGutterActiveLight (0.110f, 0.137f, 0.188f, 1.0f);
	static const cColor kSynKeywordLight      (0.545f, 0.137f, 0.690f, 1.0f);
	static const cColor kSynTypeLight         (0.039f, 0.490f, 0.510f, 1.0f);
	static const cColor kSynApiFuncLight      (0.098f, 0.345f, 0.800f, 1.0f);
	static const cColor kSynCallbackLight     (0.761f, 0.376f, 0.039f, 1.0f);
	static const cColor kSynStringLight       (0.086f, 0.518f, 0.247f, 1.0f);
	static const cColor kSynNumberLight       (0.769f, 0.290f, 0.098f, 1.0f);
	static const cColor kSynCommentLight      (0.447f, 0.502f, 0.569f, 1.0f);
	static const cColor kSynPunctLight        (0.353f, 0.400f, 0.471f, 1.0f);

	static const cColor kStatusOk        (0.200f, 0.720f, 0.410f, 1.0f);
	static const cColor kStatusErr       (0.880f, 0.240f, 0.240f, 1.0f);
	static const cColor kStatusWarn      (0.850f, 0.560f, 0.100f, 1.0f);

	static const int kMaxUndoStates = 120;
	static const float kToolbarHeight = 34.0f;
	static const float kFindBarHeight = 30.0f;
	static const float kStatusBarHeight = 26.0f;
	static const float kSliderThickness = 14.0f;
	static const float kSidebarWidth = 300.0f;

	static const char* gsDefaultTemplate =
		"////////////////////////////\n"
		"// Run first time starting map\n"
		"void OnStart()\n"
		"{\n"
		"\t\n"
		"}\n"
		"\n"
		"////////////////////////////\n"
		"// Run when entering map\n"
		"void OnEnter()\n"
		"{\n"
		"\t\n"
		"}\n"
		"\n"
		"////////////////////////////\n"
		"// Run when leaving map\n"
		"void OnLeave()\n"
		"{\n"
		"\t\n"
		"}\n";

	static const tWString gsSnippetLabels[4] = {
		_W("+ Timer"),
		_W("+ Collide"),
		_W("+ Interact"),
		_W("+ Use Item")
	};

	static const char* gsSnippetBodies[4] = {
		"void OnTimerCallback(string &in asTimer)\n"
		"{\n"
		"\t\n"
		"}\n",

		"void OnCollideCallback(string &in asParent, string &in asChild, int alState)\n"
		"{\n"
		"\t\n"
		"}\n",

		"void OnInteractCallback(string &in asEntity)\n"
		"{\n"
		"\t\n"
		"}\n",

		"void OnUseItemCallback(string &in asItem, string &in asEntity)\n"
		"{\n"
		"\t\n"
		"}\n"
	};

	static const tWString gsMapCategories[] = {
		_W("All"),
		_W("Entity"),
		_W("Area"),
		_W("Light"),
		_W("Sound"),
		_W("Particle"),
		_W("StaticObject"),
		_W("Other")
	};
	static const int glMapCategoryCount = 8;
}

//--------------------------------------------------------------------
// Constructor / Destructor
//--------------------------------------------------------------------

cScriptEditorWindow::cScriptEditorWindow(iEditorBase* apEditor)
	: iEditorWindow(apEditor, "ScriptEditorWindow")
{
	mpCodeFont = NULL;
	mpWhiteGfx = NULL;
	msCodeFontFile = "code_mono.fnt";
	mfFontSize = 14.0f;
	mlTabSpaces = 4;
	mbShowLineNumbers = true;

	mlCursorLine = 0;
	mlCursorCol = 0;
	mbHasSelection = false;
	mlAnchorLine = 0;
	mlAnchorCol = 0;
	mbMouseDragging = false;
	mfCaretBlinkTimer = 0.0f;
	mbCaretVisible = true;

	mlScrollLine = 0;
	mfScrollX = 0.0f;
	mbUpdatingSliders = false;

	mbModified = false;
	mlErrorLine = -1;
	mlErrorCol = 0;

	mbFindVisible = false;
	mlCurrentFindMatch = -1;

	mPendingAction = ePendingAction_None;
	mlSidebarTab = 0;

	mpToolbarFrame = NULL;
	mpToolbarDivider = NULL;
	mpBtnNew = NULL;
	mpBtnOpen = NULL;
	mpBtnSave = NULL;
	mpBtnSaveAs = NULL;
	mpBtnSyncMap = NULL;
	mpBtnCheck = NULL;
	mpBtnFind = NULL;
	mpBtnFontDown = NULL;
	mpBtnFontUp = NULL;
	mpToolbarSep = NULL;
	mpModeSwitchFrame = NULL;
	mpBtnJumpManual = NULL;
	mpBtnJumpNodes = NULL;
	mpBtnJumpEvents = NULL;
	mpLblFilePath = NULL;

	mViewMode = eScriptViewMode_RawHps;
	mfModeSwitchAnim = 2.0f; // 0.0 = Nodes, 1.0 = Event Creator, 2.0 = Raw HPS
	mpNodeWorkspace = NULL;
	mpEventWorkspace = NULL;

	mpFindFrame = NULL;
	mpLblFind = NULL;
	mpTxtFind = NULL;
	mpBtnFindPrev = NULL;
	mpBtnFindNext = NULL;
	mpLblFindCount = NULL;
	mpBtnFindClose = NULL;

	mpCodeCanvas = NULL;
	mpVSlider = NULL;
	mpHSlider = NULL;

	mpSidebarFrame = NULL;
	mpSidebarDivider = NULL;
	mpBtnTabMapObjs = NULL;
	mpBtnTabApi = NULL;

	mpMapObjsPanel = NULL;
	mpBtnMapRefresh = NULL;
	mpCmbMapCategory = NULL;
	mpTxtMapSearch = NULL;
	mpLstMapObjects = NULL;
	mpLblMapHint = NULL;
	mpBtnMapInsert = NULL;

	mpApiPanel = NULL;
	mpLblSnippets = NULL;
	for(int i = 0; i < 4; ++i) mvSnippetButtons[i] = NULL;
	mpTxtApiSearch = NULL;
	mpLstApiFuncs = NULL;
	mpApiPreviewFrame = NULL;
	mpLblApiPreview = NULL;
	mpBtnApiInsert = NULL;

	mpStatusFrame = NULL;
	mpStatusDivider = NULL;
	mpLblStatusMsg = NULL;
	mpLblCursorInfo = NULL;
}

cScriptEditorWindow::~cScriptEditorWindow()
{
	if(mpEventWorkspace)
	{
		hplDelete(mpEventWorkspace);
		mpEventWorkspace = NULL;
	}
	if(mpNodeWorkspace)
	{
		hplDelete(mpNodeWorkspace);
		mpNodeWorkspace = NULL;
	}
	if(mpWhiteGfx && mpEditor && mpEditor->GetEngine())
	{
		mpEditor->GetEngine()->GetGui()->DestroyGfx(mpWhiteGfx);
		mpWhiteGfx = NULL;
	}
}

//--------------------------------------------------------------------
// Initialization
//--------------------------------------------------------------------

void cScriptEditorWindow::OnInit()
{
	// Populate AngelScript syntax lookup sets
	static const char* vKeywords[] = {
		"void", "if", "else", "for", "while", "do", "switch", "case", "default",
		"break", "continue", "return", "true", "false", "null", "const",
		"in", "out", "inout", "and", "or", "not", "xor", "class", "interface",
		"enum", "import", "from", "final", "shared", "private", "cast", "this"
	};
	for(size_t i = 0; i < sizeof(vKeywords) / sizeof(vKeywords[0]); ++i)
		msetKeywords.insert(vKeywords[i]);

	static const char* vTypes[] = {
		"int", "int8", "int16", "int32", "int64",
		"uint", "uint8", "uint16", "uint32", "uint64",
		"float", "double", "bool", "string", "auto"
	};
	for(size_t i = 0; i < sizeof(vTypes) / sizeof(vTypes[0]); ++i)
		msetTypes.insert(vTypes[i]);

	static const char* vCallbacks[] = {
		"OnStart", "OnEnter", "OnLeave", "OnGameStart"
	};
	for(size_t i = 0; i < sizeof(vCallbacks) / sizeof(vCallbacks[0]); ++i)
		msetCallbacks.insert(vCallbacks[i]);

	for(int i = 0; i < glToolhubScriptFuncCount; ++i)
		msetApiFuncs.insert(gvToolhubScriptFuncs[i].mpName);

	// Load bundled monospace code font (with clean fallback to UI font)
	SetCodeFont(msCodeFontFile);

	mpWhiteGfx = mpEditor->GetEngine()->GetGui()->CreateGfxFilledRect(cColor(1, 1), eGuiMaterial_Alpha);

	msLastScriptDir = mpEditor->GetMainLookUpDir(eDir_Maps);
	if(msLastScriptDir.empty())
		msLastScriptDir = mpEditor->GetWorkingDir();

	SetDocumentFromText(gsDefaultTemplate);
	mlCursorLine = 4;
	mlCursorCol = 1;
	mbModified = false;
}

void cScriptEditorWindow::OnInitLayout()
{
	cVector2f vScreen = mpSet->GetVirtualSize();
	float fTopOffset = mpEditor->GetTopOffset();

	mpBGFrame->SetPosition(cVector3f(0, fTopOffset, 0.05f));
	mpBGFrame->SetSize(cVector2f(vScreen.x, vScreen.y - fTopOffset));
	mpBGFrame->SetDrawBackground(true);
	mpBGFrame->SetBackGroundColor(cToolhubTheme::kBackdrop);
	mpBGFrame->SetDrawFrame(false);

	// ---------------------------------------------------------------
	// Top Toolbar
	// ---------------------------------------------------------------
	mpToolbarFrame = mpSet->CreateWidgetFrame(cVector3f(0, 0, 2.0f), cVector2f(100, kToolbarHeight), false, mpBGFrame);
	mpToolbarFrame->SetDrawBackground(true);
	mpToolbarFrame->SetBackGroundColor(cToolhubTheme::kPanelSurface);

	mpToolbarDivider = mpSet->CreateWidgetFrame(cVector3f(0, kToolbarHeight - 1.0f, 3.0f), cVector2f(100, 1.0f), false, mpToolbarFrame);
	mpToolbarDivider->SetDrawBackground(true);
	mpToolbarDivider->SetBackGroundColor(cToolhubTheme::kBorderSubtle);

	cEngine* pEng = mpEditor->GetEngine();
	auto SetBtnIcon = [pEng](cWidgetButton* apBtn, const char* asIconName)
	{
		if(apBtn == NULL) return;
		if(cGuiGfxElement* pGfx = cToolhubTheme::LoadHiDpiIcon(pEng, asIconName, cVector2f(14.0f, 14.0f)))
			apBtn->SetImage(pGfx, false);
	};

	const float fBtnH = 24.0f;
	const float fBtnY = 5.0f;
	float fX = 8.0f;

	const cColor colCheckGrn(0.18f, 0.82f, 0.52f, 1.0f);

	mpBtnNew = mpSet->CreateWidgetButton(cVector3f(fX, fBtnY, 1.0f), cVector2f(70, fBtnH), _W("New"), mpToolbarFrame);
	SetBtnIcon(mpBtnNew, "ui_file_new");
	mpBtnNew->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnNew_Pressed));
	fX += 76.0f;

	mpBtnOpen = mpSet->CreateWidgetButton(cVector3f(fX, fBtnY, 1.0f), cVector2f(82, fBtnH), _W("Open..."), mpToolbarFrame);
	SetBtnIcon(mpBtnOpen, "ui_open");
	mpBtnOpen->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnOpen_Pressed));
	fX += 88.0f;

	mpBtnSave = mpSet->CreateWidgetButton(cVector3f(fX, fBtnY, 1.0f), cVector2f(76, fBtnH), _W("Save"), mpToolbarFrame);
	SetBtnIcon(mpBtnSave, "ui_save");
	mpBtnSave->SetAccentColor(colCheckGrn);
	mpBtnSave->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnSave_Pressed));
	mpSet->AddGlobalShortcut(eKeyModifier_Ctrl, eKey_S, mpBtnSave, eGuiMessage_ButtonPressed);
	fX += 82.0f;

	mpBtnSaveAs = mpSet->CreateWidgetButton(cVector3f(fX, fBtnY, 1.0f), cVector2f(90, fBtnH), _W("Save As"), mpToolbarFrame);
	SetBtnIcon(mpBtnSaveAs, "ui_save_as");
	mpBtnSaveAs->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnSaveAs_Pressed));
	fX += 102.0f;

	mpBtnSyncMap = mpSet->CreateWidgetButton(cVector3f(fX, fBtnY, 1.0f), cVector2f(102, fBtnH), _W("Sync Map"), mpToolbarFrame);
	SetBtnIcon(mpBtnSyncMap, "ui_sync");
	mpBtnSyncMap->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnSyncMap_Pressed));
	fX += 108.0f;

	mpBtnCheck = mpSet->CreateWidgetButton(cVector3f(fX, fBtnY, 1.0f), cVector2f(122, fBtnH), _W("Check Script"), mpToolbarFrame);
	SetBtnIcon(mpBtnCheck, "ui_check");
	mpBtnCheck->SetAccentColor(colCheckGrn);
	mpBtnCheck->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnCheck_Pressed));
	fX += 128.0f;

	mpBtnFind = mpSet->CreateWidgetButton(cVector3f(fX, fBtnY, 1.0f), cVector2f(74, fBtnH), _W("Find"), mpToolbarFrame, true);
	SetBtnIcon(mpBtnFind, "ui_search");
	mpBtnFind->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnFind_Pressed));
	fX += 86.0f;

	mpBtnFontDown = mpSet->CreateWidgetButton(cVector3f(fX, fBtnY, 1.0f), cVector2f(58, fBtnH), _W("Font -"), mpToolbarFrame);
	mpBtnFontDown->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnFontSmaller_Pressed));
	fX += 64.0f;

	mpBtnFontUp = mpSet->CreateWidgetButton(cVector3f(fX, fBtnY, 1.0f), cVector2f(58, fBtnH), _W("Font +"), mpToolbarFrame);
	mpBtnFontUp->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnFontLarger_Pressed));
	fX += 66.0f;

	// Distinct vertical divider + animated "Nodes | Event Creator | Raw HPS" segmented switch
	mpToolbarSep = mpSet->CreateWidgetFrame(cVector3f(fX, 6.0f, 1.0f), cVector2f(1.0f, kToolbarHeight - 12.0f), false, mpToolbarFrame);
	mpToolbarSep->SetDrawBackground(true);
	fX += 8.0f;

	mpModeSwitchFrame = mpSet->CreateWidgetFrame(cVector3f(fX, fBtnY, 1.0f), cVector2f(234.0f, fBtnH), false, mpToolbarFrame);
	mpModeSwitchFrame->SetDrawBackground(false);
	mpModeSwitchFrame->SetToolTip(_W("Switch between Visual Nodes, Event Creator (Cutscene & Flashback Timeline), and Raw .hps AngelScript"));
	mpModeSwitchFrame->SetToolTipEnabled(true);
	mpModeSwitchFrame->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(ModeSwitch_OnDraw));
	mpModeSwitchFrame->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(ModeSwitch_MouseDown));
	fX += 242.0f;

	// Quick-jump section buttons (visible in Raw HPS view for instant navigation!)
	mpBtnJumpManual = mpSet->CreateWidgetButton(cVector3f(fX, fBtnY, 1.0f), cVector2f(62.0f, fBtnH), _W("Manual"), mpToolbarFrame);
	mpBtnJumpManual->SetDefaultFontSize(cVector2f(11.0f));
	mpBtnJumpManual->SetUserValue(0);
	mpBtnJumpManual->SetToolTip(_W("Jump straight to manual AngelScript code at the top of the file"));
	mpBtnJumpManual->SetToolTipEnabled(true);
	mpBtnJumpManual->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnJumpSection_Pressed));
	fX += 66.0f;

	mpBtnJumpNodes = mpSet->CreateWidgetButton(cVector3f(fX, fBtnY, 1.0f), cVector2f(56.0f, fBtnH), _W("Nodes"), mpToolbarFrame);
	mpBtnJumpNodes->SetDefaultFontSize(cVector2f(11.0f));
	mpBtnJumpNodes->SetUserValue(1);
	mpBtnJumpNodes->SetToolTip(_W("Jump to the auto-managed Visual Nodes code block"));
	mpBtnJumpNodes->SetToolTipEnabled(true);
	mpBtnJumpNodes->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnJumpSection_Pressed));
	fX += 60.0f;

	mpBtnJumpEvents = mpSet->CreateWidgetButton(cVector3f(fX, fBtnY, 1.0f), cVector2f(60.0f, fBtnH), _W("Events"), mpToolbarFrame);
	mpBtnJumpEvents->SetDefaultFontSize(cVector2f(11.0f));
	mpBtnJumpEvents->SetUserValue(2);
	mpBtnJumpEvents->SetToolTip(_W("Jump to the auto-managed Event Creator code block"));
	mpBtnJumpEvents->SetToolTipEnabled(true);
	mpBtnJumpEvents->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnJumpSection_Pressed));

	mpLblFilePath = mpSet->CreateWidgetLabel(cVector3f(0, 9.0f, 1.0f), cVector2f(200, 18.0f), _W("Untitled.hps"), mpToolbarFrame);
	mpLblFilePath->SetDefaultFontColor(cToolhubTheme::kTextPrimary);
	mpLblFilePath->SetTextAlign(eFontAlign_Right);

	// ---------------------------------------------------------------
	// Collapsible Find Bar
	// ---------------------------------------------------------------
	mpFindFrame = mpSet->CreateWidgetFrame(cVector3f(0, kToolbarHeight, 2.0f), cVector2f(100, kFindBarHeight), false, mpBGFrame);
	mpFindFrame->SetDrawBackground(true);
	mpFindFrame->SetBackGroundColor(cToolhubTheme::kCardSurface);
	mpFindFrame->SetVisible(false);

	mpLblFind = mpSet->CreateWidgetLabel(cVector3f(10.0f, 7.0f, 1.0f), cVector2f(38.0f, 16.0f), _W("Find:"), mpFindFrame);
	mpLblFind->SetDefaultFontColor(cToolhubTheme::kTextMuted);

	mpTxtFind = mpSet->CreateWidgetTextBox(cVector3f(50.0f, 4.0f, 1.0f), cVector2f(220.0f, 22.0f), _W(""), mpFindFrame);
	mpTxtFind->SetCallbackOnLostFocus(false);
	mpTxtFind->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(FindInput_Changed));
	mpTxtFind->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(FindInput_Enter));
	mpTxtFind->AddCallback(eGuiMessage_KeyPress, this, kGuiCallback(FindInput_KeyPress));

	mpBtnFindPrev = mpSet->CreateWidgetButton(cVector3f(276.0f, 4.0f, 1.0f), cVector2f(72.0f, 22.0f), _W("Previous"), mpFindFrame);
	mpBtnFindPrev->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnFindPrev_Pressed));

	mpBtnFindNext = mpSet->CreateWidgetButton(cVector3f(354.0f, 4.0f, 1.0f), cVector2f(58.0f, 22.0f), _W("Next"), mpFindFrame);
	mpBtnFindNext->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnFindNext_Pressed));

	mpLblFindCount = mpSet->CreateWidgetLabel(cVector3f(420.0f, 7.0f, 1.0f), cVector2f(110.0f, 16.0f), _W(""), mpFindFrame);
	mpLblFindCount->SetDefaultFontColor(cToolhubTheme::kTextMuted);

	mpBtnFindClose = mpSet->CreateWidgetButton(cVector3f(0, 4.0f, 1.0f), cVector2f(24.0f, 22.0f), _W("X"), mpFindFrame);
	mpBtnFindClose->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnFindClose_Pressed));

	// ---------------------------------------------------------------
	// Code Canvas & Scrollbars
	// ---------------------------------------------------------------
	mpCodeCanvas = mpSet->CreateWidgetFrame(cVector3f(0, kToolbarHeight, 1.0f), cVector2f(400, 300), false, mpBGFrame);
	mpCodeCanvas->SetDrawBackground(true);
	mpCodeCanvas->SetBackGroundColor(cToolhubTheme::GetActivePalette().mCodeBG);
	mpCodeCanvas->SetClipActive(true);
	mpCodeCanvas->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(Canvas_OnDraw));
	mpCodeCanvas->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(Canvas_MouseDown));
	mpCodeCanvas->AddCallback(eGuiMessage_MouseMove, this, kGuiCallback(Canvas_MouseMove));
	mpCodeCanvas->AddCallback(eGuiMessage_MouseUp, this, kGuiCallback(Canvas_MouseUp));
	mpCodeCanvas->AddCallback(eGuiMessage_MouseDoubleClick, this, kGuiCallback(Canvas_MouseDoubleClick));
	mpCodeCanvas->AddCallback(eGuiMessage_KeyPress, this, kGuiCallback(Canvas_KeyPress));

	mpVSlider = mpSet->CreateWidgetSlider(eWidgetSliderOrientation_Vertical, cVector3f(0, 0, 2.0f), cVector2f(kSliderThickness, 100), 10, mpBGFrame);
	mpVSlider->SetButtonValueAdd(3);
	mpVSlider->SetBarClickValueAdd(12);
	mpVSlider->AddCallback(eGuiMessage_SliderMove, this, kGuiCallback(VSlider_Move));

	mpHSlider = mpSet->CreateWidgetSlider(eWidgetSliderOrientation_Horizontal, cVector3f(0, 0, 2.0f), cVector2f(100, kSliderThickness), 10, mpBGFrame);
	mpHSlider->SetButtonValueAdd(32);
	mpHSlider->SetBarClickValueAdd(120);
	mpHSlider->AddCallback(eGuiMessage_SliderMove, this, kGuiCallback(HSlider_Move));

	// ---------------------------------------------------------------
	// Right Sidebar
	// ---------------------------------------------------------------
	mpSidebarFrame = mpSet->CreateWidgetFrame(cVector3f(0, kToolbarHeight, 2.0f), cVector2f(kSidebarWidth, 300), false, mpBGFrame);
	mpSidebarFrame->SetDrawBackground(true);
	mpSidebarFrame->SetBackGroundColor(cToolhubTheme::kPanelSurface);

	mpSidebarDivider = mpSet->CreateWidgetFrame(cVector3f(0, 0, 3.0f), cVector2f(1.0f, 300), false, mpSidebarFrame);
	mpSidebarDivider->SetDrawBackground(true);
	mpSidebarDivider->SetBackGroundColor(cToolhubTheme::kBorderSubtle);

	mpBtnTabMapObjs = mpSet->CreateWidgetButton(cVector3f(8.0f, 6.0f, 1.0f), cVector2f(138.0f, 24.0f), _W("Map Objects"), mpSidebarFrame, true);
	mpBtnTabMapObjs->SetUserValue(0);
	mpBtnTabMapObjs->SetPressed(true, false);
	mpBtnTabMapObjs->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(SidebarTab_Pressed));

	mpBtnTabApi = mpSet->CreateWidgetButton(cVector3f(152.0f, 6.0f, 1.0f), cVector2f(140.0f, 24.0f), _W("Script API"), mpSidebarFrame, true);
	mpBtnTabApi->SetUserValue(1);
	mpBtnTabApi->SetPressed(false, false);
	mpBtnTabApi->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(SidebarTab_Pressed));

	// Sidebar Tab 0: Map Objects
	mpMapObjsPanel = mpSet->CreateWidgetFrame(cVector3f(0, 36.0f, 1.0f), cVector2f(kSidebarWidth, 260), false, mpSidebarFrame);
	mpMapObjsPanel->SetDrawBackground(false);

	mpCmbMapCategory = mpSet->CreateWidgetComboBox(cVector3f(8.0f, 2.0f, 1.0f), cVector2f(184.0f, 22.0f), _W(""), mpMapObjsPanel);
	for(int i = 0; i < glMapCategoryCount; ++i)
		mpCmbMapCategory->AddItem(gsMapCategories[i]);
	mpCmbMapCategory->SetSelectedItem(0, false, false);
	mpCmbMapCategory->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(MapFilter_Changed));

	mpBtnMapRefresh = mpSet->CreateWidgetButton(cVector3f(198.0f, 2.0f, 1.0f), cVector2f(94.0f, 22.0f), _W("Refresh"), mpMapObjsPanel);
	SetBtnIcon(mpBtnMapRefresh, "ui_reload");
	mpBtnMapRefresh->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MapRefresh_Pressed));

	mpTxtMapSearch = mpSet->CreateWidgetTextBox(cVector3f(8.0f, 30.0f, 1.0f), cVector2f(kSidebarWidth - 16.0f, 22.0f), _W(""), mpMapObjsPanel);
	mpTxtMapSearch->SetCallbackOnLostFocus(false);
	mpTxtMapSearch->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(MapFilter_Changed));

	mpLstMapObjects = mpSet->CreateWidgetListBox(cVector3f(8.0f, 58.0f, 1.0f), cVector2f(kSidebarWidth - 16.0f, 200.0f), mpMapObjsPanel);
	mpLstMapObjects->SetBackgroundZ(0.001f);
	mpLstMapObjects->AddCallback(eGuiMessage_SelectionDoubleClick, this, kGuiCallback(MapList_DoubleClick));

	mpLblMapHint = mpSet->CreateWidgetLabel(cVector3f(8.0f, 0, 1.0f), cVector2f(kSidebarWidth - 16.0f, 16.0f), _W("Double-click to insert \"name\" at cursor"), mpMapObjsPanel);
	mpLblMapHint->SetDefaultFontColor(cToolhubTheme::kTextMuted);

	mpBtnMapInsert = mpSet->CreateWidgetButton(cVector3f(8.0f, 0, 1.0f), cVector2f(kSidebarWidth - 16.0f, 26.0f), _W("Insert \"Object Name\""), mpMapObjsPanel);
	SetBtnIcon(mpBtnMapInsert, "ui_insert");
	mpBtnMapInsert->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MapInsert_Pressed));

	// Sidebar Tab 1: Script API
	mpApiPanel = mpSet->CreateWidgetFrame(cVector3f(0, 36.0f, 1.0f), cVector2f(kSidebarWidth, 260), false, mpSidebarFrame);
	mpApiPanel->SetDrawBackground(false);
	mpApiPanel->SetVisible(false);

	mpLblSnippets = mpSet->CreateWidgetLabel(cVector3f(8.0f, 2.0f, 1.0f), cVector2f(kSidebarWidth - 16.0f, 16.0f), _W("Quick Callback Snippets:"), mpApiPanel);
	mpLblSnippets->SetDefaultFontColor(cToolhubTheme::kTextMuted);

	const float fSnipW = (kSidebarWidth - 16.0f - 6.0f) * 0.5f;
	for(int i = 0; i < 4; ++i)
	{
		float fSX = 8.0f + (i % 2) * (fSnipW + 6.0f);
		float fSY = 20.0f + (i / 2) * 26.0f;
		mvSnippetButtons[i] = mpSet->CreateWidgetButton(cVector3f(fSX, fSY, 1.0f), cVector2f(fSnipW, 22.0f), gsSnippetLabels[i], mpApiPanel);
		mvSnippetButtons[i]->SetUserValue(i);
		mvSnippetButtons[i]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Snippet_Pressed));
	}

	mpTxtApiSearch = mpSet->CreateWidgetTextBox(cVector3f(8.0f, 76.0f, 1.0f), cVector2f(kSidebarWidth - 16.0f, 22.0f), _W(""), mpApiPanel);
	mpTxtApiSearch->SetCallbackOnLostFocus(false);
	mpTxtApiSearch->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(ApiSearch_Changed));

	mpLstApiFuncs = mpSet->CreateWidgetListBox(cVector3f(8.0f, 104.0f, 1.0f), cVector2f(kSidebarWidth - 16.0f, 180.0f), mpApiPanel);
	mpLstApiFuncs->SetBackgroundZ(0.001f);
	mpLstApiFuncs->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(ApiList_SelectionChange));
	mpLstApiFuncs->AddCallback(eGuiMessage_SelectionDoubleClick, this, kGuiCallback(ApiList_DoubleClick));

	mpApiPreviewFrame = mpSet->CreateWidgetFrame(cVector3f(8.0f, 0, 1.0f), cVector2f(kSidebarWidth - 16.0f, 66.0f), true, mpApiPanel);
	mpApiPreviewFrame->SetDrawBackground(true);
	mpApiPreviewFrame->SetBackGroundColor(cToolhubTheme::kInputWell);

	mpLblApiPreview = mpSet->CreateWidgetLabel(cVector3f(6.0f, 5.0f, 1.0f), cVector2f(kSidebarWidth - 28.0f, 56.0f), _W("Select a function to preview signature"), mpApiPreviewFrame);
	mpLblApiPreview->SetWordWrap(true);
	mpLblApiPreview->SetDefaultFontColor(cToolhubTheme::GetActivePalette().mAccent);
	mpLblApiPreview->SetDefaultFontSize(cVector2f(11.5f, 11.5f));

	mpBtnApiInsert = mpSet->CreateWidgetButton(cVector3f(8.0f, 0, 1.0f), cVector2f(kSidebarWidth - 16.0f, 26.0f), _W("Insert Function Call"), mpApiPanel);
	SetBtnIcon(mpBtnApiInsert, "ui_insert");
	mpBtnApiInsert->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ApiInsert_Pressed));

	// ---------------------------------------------------------------
	// Bottom Status Bar
	// ---------------------------------------------------------------
	mpStatusFrame = mpSet->CreateWidgetFrame(cVector3f(0, 0, 2.0f), cVector2f(100, kStatusBarHeight), false, mpBGFrame);
	mpStatusFrame->SetDrawBackground(true);
	mpStatusFrame->SetBackGroundColor(cToolhubTheme::kHeaderBar);
	mpStatusFrame->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(StatusBar_MouseDown));

	mpStatusDivider = mpSet->CreateWidgetFrame(cVector3f(0, 0, 3.0f), cVector2f(100, 1.0f), false, mpStatusFrame);
	mpStatusDivider->SetDrawBackground(true);
	mpStatusDivider->SetBackGroundColor(cToolhubTheme::kBorderSubtle);

	mpLblStatusMsg = mpSet->CreateWidgetLabel(cVector3f(10.0f, 6.0f, 1.0f), cVector2f(400.0f, 16.0f), _W("Ready  |  Ctrl+S Save  |  F7 Check Script  |  Ctrl+F Find"), mpStatusFrame);
	mpLblStatusMsg->SetDefaultFontColor(cToolhubTheme::kTextMuted);
	mpLblStatusMsg->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(StatusBar_MouseDown));

	mpLblCursorInfo = mpSet->CreateWidgetLabel(cVector3f(0, 6.0f, 1.0f), cVector2f(240.0f, 16.0f), _W("Ln 1, Col 1"), mpStatusFrame);
	mpLblCursorInfo->SetDefaultFontColor(cToolhubTheme::kTextPrimary);
	mpLblCursorInfo->SetTextAlign(eFontAlign_Right);

	// Visual Node & Event Creator Workspaces (toggled via Nodes | Event Creator | Raw HPS switch)
	iFontData* pUiFont = (mpSet && mpSet->GetSkin() && mpSet->GetSkin()->GetFont(eGuiSkinFont_Default))
						 ? mpSet->GetSkin()->GetFont(eGuiSkinFont_Default)->mpFont : mpCodeFont;
	mpNodeWorkspace = hplNew(cScriptNodeWorkspace, (this, mpEditor, mpSet, mpBGFrame));
	mpNodeWorkspace->Init(mpWhiteGfx, pUiFont, mpCodeFont);
	mpNodeWorkspace->SetOnGraphModifiedCallback(this, kGuiCallback(NodeWorkspace_Modified));

	mpEventWorkspace = hplNew(cScriptEventWorkspace, (this, mpEditor, mpSet, mpBGFrame));
	mpEventWorkspace->Init(mpWhiteGfx, pUiFont, mpCodeFont);
	mpEventWorkspace->SetOnProjectModifiedCallback(this, kGuiCallback(EventWorkspace_Modified));

	PopulateApiList();
	RefreshMapObjects();
	ApplyTheme();
	UpdateLayout();
	UpdateHeaderAndStatus();
	FocusCodeCanvas();
}

void cScriptEditorWindow::OnUpdate(float afTimeStep)
{
	mfCaretBlinkTimer += afTimeStep;
	if(mfCaretBlinkTimer >= 0.55f)
	{
		mfCaretBlinkTimer = 0.0f;
		mbCaretVisible = !mbCaretVisible;
	}

	float fTargetAnim = (float)mViewMode;
	if(cMath::Abs(mfModeSwitchAnim - fTargetAnim) > 0.001f)
	{
		float fStep = cMath::Clamp(afTimeStep * 12.0f, 0.02f, 1.0f);
		mfModeSwitchAnim += (fTargetAnim - mfModeSwitchAnim) * fStep;
		if(cMath::Abs(mfModeSwitchAnim - fTargetAnim) < 0.01f)
			mfModeSwitchAnim = fTargetAnim;
	}

	if(mpNodeWorkspace)
		mpNodeWorkspace->Update(afTimeStep);
	if(mpEventWorkspace)
		mpEventWorkspace->Update(afTimeStep);
}

void cScriptEditorWindow::OnSetActive(bool abX)
{
	if(abX)
	{
		RefreshMapObjects();
		FocusCodeCanvas();
	}
	else
	{
		if(mpEventWorkspace)
		{
			mpEventWorkspace->StopPlayback();
			mpEventWorkspace->DeactivateLive3DPreview();
		}
	}
}

void cScriptEditorWindow::OnChangeSize()
{
	UpdateLayout();
}

void cScriptEditorWindow::OnResizeLayout(const cVector2f& avSize)
{
	SetPosition(cVector3f(0, mpEditor->GetTopOffset(), 0.05f));
	SetSize(avSize);
	UpdateLayout();
}

void cScriptEditorWindow::FocusCodeCanvas()
{
	if(mViewMode == eScriptViewMode_Nodes && mpNodeWorkspace)
	{
		mpNodeWorkspace->FocusCanvas();
		return;
	}
	if(mViewMode == eScriptViewMode_EventCreator && mpEventWorkspace)
	{
		mpEventWorkspace->FocusTimeline();
		return;
	}
	if(mpSet && mpCodeCanvas)
	{
		mpSet->SetFocusedWidget(mpCodeCanvas);
		mfCaretBlinkTimer = 0.0f;
		mbCaretVisible = true;
	}
}

void cScriptEditorWindow::ApplyTheme()
{
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	if(mpBGFrame)         mpBGFrame->SetBackGroundColor(pal.mBackdrop);
	if(mpToolbarFrame)    mpToolbarFrame->SetBackGroundColor(pal.mPanelSurface);
	if(mpToolbarDivider)  mpToolbarDivider->SetBackGroundColor(pal.mBorderSubtle);
	if(mpToolbarSep)      mpToolbarSep->SetBackGroundColor(pal.mBorderSubtle);
	if(mpLblFilePath)     mpLblFilePath->SetDefaultFontColor(pal.mTextPrimary);
	if(mpFindFrame)       mpFindFrame->SetBackGroundColor(pal.mCardSurface);
	if(mpLblFind)         mpLblFind->SetDefaultFontColor(pal.mTextMuted);
	if(mpLblFindCount)    mpLblFindCount->SetDefaultFontColor(pal.mTextMuted);
	if(mpCodeCanvas)      mpCodeCanvas->SetBackGroundColor(pal.mCodeBG);
	if(mpSidebarFrame)    mpSidebarFrame->SetBackGroundColor(pal.mPanelSurface);
	if(mpSidebarDivider)  mpSidebarDivider->SetBackGroundColor(pal.mBorderSubtle);
	if(mpLblMapHint)      mpLblMapHint->SetDefaultFontColor(pal.mTextMuted);
	if(mpLblSnippets)     mpLblSnippets->SetDefaultFontColor(pal.mTextMuted);
	if(mpApiPreviewFrame) mpApiPreviewFrame->SetBackGroundColor(pal.mInputWell);
	if(mpLblApiPreview)   mpLblApiPreview->SetDefaultFontColor(pal.mAccent);
	if(mpStatusFrame)     mpStatusFrame->SetBackGroundColor(pal.mHeaderBar);
	if(mpStatusDivider)   mpStatusDivider->SetBackGroundColor(pal.mBorderSubtle);
	if(mpLblStatusMsg)    mpLblStatusMsg->SetDefaultFontColor(pal.mTextMuted);
	if(mpLblCursorInfo)   mpLblCursorInfo->SetDefaultFontColor(pal.mTextPrimary);
	if(mpNodeWorkspace)   mpNodeWorkspace->ApplyTheme();
	if(mpEventWorkspace)  mpEventWorkspace->ApplyTheme();
}

void cScriptEditorWindow::SetCodeFont(const tString& asFontFile)
{
	if(!asFontFile.empty())
		msCodeFontFile = asFontFile;

	if(mpEditor == NULL || mpEditor->GetEngine() == NULL)
		return;

	cResources* pRes = mpEditor->GetEngine()->GetResources();
	iFontData* pNewFont = pRes->GetFontManager()->CreateFontData(msCodeFontFile);
	if(pNewFont == NULL)
		pNewFont = pRes->GetFontManager()->CreateFontData("code_mono.fnt");
	if(pNewFont == NULL && mpSet && mpSet->GetSkin())
	{
		cGuiSkinFont* pSkinFont = mpSet->GetSkin()->GetFont(eGuiSkinFont_Default);
		if(pSkinFont) pNewFont = pSkinFont->mpFont;
	}
	if(pNewFont)
	{
		mpCodeFont = pNewFont;
		if(mpNodeWorkspace) mpNodeWorkspace->SetCodeFont(mpCodeFont);
		if(mpEventWorkspace) mpEventWorkspace->SetCodeFont(mpCodeFont);
		UpdateScrollbars();
	}
}

void cScriptEditorWindow::SetFontSize(float afSize)
{
	mfFontSize = cMath::Clamp(afSize, 11.0f, 22.0f);
	UpdateScrollbars();
}

void cScriptEditorWindow::SetTabSize(int alSpaces)
{
	mlTabSpaces = (alSpaces == 2) ? 2 : 4;
	UpdateScrollbars();
}

void cScriptEditorWindow::SetShowLineNumbers(bool abShow)
{
	mbShowLineNumbers = abShow;
	UpdateScrollbars();
}

//--------------------------------------------------------------------
// Layout
//--------------------------------------------------------------------

void cScriptEditorWindow::UpdateLayout()
{
	if(mpBGFrame == NULL || mpCodeCanvas == NULL)
		return;

	cVector2f vTotal = mpBGFrame->GetSize();
	if(vTotal.x < 320.0f) vTotal.x = 320.0f;
	if(vTotal.y < 240.0f) vTotal.y = 240.0f;

	// Top toolbar
	mpToolbarFrame->SetPosition(cVector3f(0, 0, 2.0f));
	mpToolbarFrame->SetSize(cVector2f(vTotal.x, kToolbarHeight));
	mpToolbarDivider->SetSize(cVector2f(vTotal.x, 1.0f));

	bool bRawHps = (mViewMode == eScriptViewMode_RawHps);
	bool bShowJumpBtns = bRawHps && (vTotal.x >= 1255.0f);
	if(mpBtnJumpManual) mpBtnJumpManual->SetVisible(bShowJumpBtns);
	if(mpBtnJumpNodes)  mpBtnJumpNodes->SetVisible(bShowJumpBtns);
	if(mpBtnJumpEvents) mpBtnJumpEvents->SetVisible(bShowJumpBtns);

	float fButtonsEnd = mpModeSwitchFrame ? (mpModeSwitchFrame->GetLocalPosition().x + mpModeSwitchFrame->GetSize().x + 8.0f) : 1058.0f;
	if(bShowJumpBtns && mpBtnJumpEvents)
		fButtonsEnd = mpBtnJumpEvents->GetLocalPosition().x + mpBtnJumpEvents->GetSize().x + 8.0f;
	float fPathW = vTotal.x - fButtonsEnd - 12.0f;
	if(fPathW < 80.0f) fPathW = 80.0f;
	mpLblFilePath->SetPosition(cVector3f(vTotal.x - fPathW - 10.0f, 9.0f, 1.0f));
	mpLblFilePath->SetSize(cVector2f(fPathW, 18.0f));
	mpLblFilePath->SetVisible(vTotal.x >= fButtonsEnd + 96.0f);

	// Bottom status bar
	float fStatusY = vTotal.y - kStatusBarHeight;
	mpStatusFrame->SetPosition(cVector3f(0, fStatusY, 2.0f));
	mpStatusFrame->SetSize(cVector2f(vTotal.x, kStatusBarHeight));
	mpStatusDivider->SetSize(cVector2f(vTotal.x, 1.0f));

	float fCursorW = 240.0f;
	mpLblCursorInfo->SetPosition(cVector3f(vTotal.x - fCursorW - 10.0f, 6.0f, 1.0f));
	mpLblCursorInfo->SetSize(cVector2f(fCursorW, 16.0f));

	float fStatusMsgW = vTotal.x - fCursorW - 24.0f;
	if(fStatusMsgW < 100.0f) fStatusMsgW = 100.0f;
	mpLblStatusMsg->SetSize(cVector2f(fStatusMsgW, 16.0f));

	// Main workspace below toolbar, above status bar
	float fWorkY = kToolbarHeight;
	float fWorkH = fStatusY - fWorkY;
	if(fWorkH < 100.0f) fWorkH = 100.0f;

	// Visual Nodes / Event Creator / Raw HPS visibility
	if(mpNodeWorkspace)
	{
		mpNodeWorkspace->SetBounds(cVector3f(0, fWorkY, 3.0f), cVector2f(vTotal.x, fWorkH));
		mpNodeWorkspace->SetVisible(mViewMode == eScriptViewMode_Nodes);
	}
	if(mpEventWorkspace)
	{
		mpEventWorkspace->SetBounds(cVector3f(0, fWorkY, 3.0f), cVector2f(vTotal.x, fWorkH));
		mpEventWorkspace->SetVisible(mViewMode == eScriptViewMode_EventCreator);
	}
	if(mpBtnFind)     mpBtnFind->SetEnabled(bRawHps);
	if(mpBtnFontDown) mpBtnFontDown->SetEnabled(bRawHps);
	if(mpBtnFontUp)   mpBtnFontUp->SetEnabled(bRawHps);

	if(!bRawHps)
	{
		mpSidebarFrame->SetVisible(false);
		mpFindFrame->SetVisible(false);
		mpCodeCanvas->SetVisible(false);
		mpVSlider->SetVisible(false);
		mpHSlider->SetVisible(false);
		return;
	}

	mpCodeCanvas->SetVisible(true);
	mpVSlider->SetVisible(true);
	mpHSlider->SetVisible(true);

	// Right sidebar
	bool bShowSidebar = (vTotal.x >= 720.0f);
	float fSideW = bShowSidebar ? kSidebarWidth : 0.0f;
	mpSidebarFrame->SetVisible(bShowSidebar);
	if(bShowSidebar)
	{
		mpSidebarFrame->SetPosition(cVector3f(vTotal.x - fSideW, fWorkY, 2.0f));
		mpSidebarFrame->SetSize(cVector2f(fSideW, fWorkH));
		mpSidebarDivider->SetSize(cVector2f(1.0f, fWorkH));

		float fPanelH = fWorkH - 36.0f;
		if(fPanelH < 80.0f) fPanelH = 80.0f;

		// Map Objects panel
		mpMapObjsPanel->SetSize(cVector2f(fSideW, fPanelH));
		float fMapListH = fPanelH - 58.0f - 54.0f;
		if(fMapListH < 60.0f) fMapListH = 60.0f;
		mpLstMapObjects->SetSize(cVector2f(fSideW - 16.0f, fMapListH));
		mpLblMapHint->SetPosition(cVector3f(8.0f, 58.0f + fMapListH + 5.0f, 1.0f));
		mpBtnMapInsert->SetPosition(cVector3f(8.0f, fPanelH - 32.0f, 1.0f));

		// Script API panel
		mpApiPanel->SetSize(cVector2f(fSideW, fPanelH));
		float fApiListH = fPanelH - 104.0f - 108.0f;
		if(fApiListH < 60.0f) fApiListH = 60.0f;
		mpLstApiFuncs->SetSize(cVector2f(fSideW - 16.0f, fApiListH));
		mpApiPreviewFrame->SetPosition(cVector3f(8.0f, 104.0f + fApiListH + 6.0f, 1.0f));
		mpBtnApiInsert->SetPosition(cVector3f(8.0f, fPanelH - 32.0f, 1.0f));
	}

	// Left code editor area
	float fEditorAreaW = vTotal.x - fSideW;
	float fCodeTop = fWorkY;

	// Optional Find bar above code canvas
	mpFindFrame->SetVisible(mbFindVisible);
	if(mbFindVisible)
	{
		mpFindFrame->SetPosition(cVector3f(0, fWorkY, 2.0f));
		mpFindFrame->SetSize(cVector2f(fEditorAreaW, kFindBarHeight));
		mpBtnFindClose->SetPosition(cVector3f(fEditorAreaW - 30.0f, 4.0f, 1.0f));
		fCodeTop += kFindBarHeight;
	}

	float fCodeAreaH = fStatusY - fCodeTop;
	if(fCodeAreaH < 60.0f) fCodeAreaH = 60.0f;

	float fCanvasW = fEditorAreaW - kSliderThickness;
	float fCanvasH = fCodeAreaH - kSliderThickness;
	if(fCanvasW < 80.0f) fCanvasW = 80.0f;
	if(fCanvasH < 40.0f) fCanvasH = 40.0f;

	mpCodeCanvas->SetPosition(cVector3f(0, fCodeTop, 1.0f));
	mpCodeCanvas->SetSize(cVector2f(fCanvasW, fCanvasH));

	mpVSlider->SetPosition(cVector3f(fCanvasW, fCodeTop, 2.0f));
	mpVSlider->SetSize(cVector2f(kSliderThickness, fCanvasH));

	mpHSlider->SetPosition(cVector3f(0, fCodeTop + fCanvasH, 2.0f));
	mpHSlider->SetSize(cVector2f(fCanvasW, kSliderThickness));

	UpdateScrollbars();
}

void cScriptEditorWindow::UpdateScrollbars()
{
	if(mpCodeCanvas == NULL || mpVSlider == NULL || mpHSlider == NULL)
		return;

	cVector2f vSize = mpCodeCanvas->GetSize();
	float fLineH = GetLineHeight();
	int lVisibleLines = cMath::Max(1, (int)(vSize.y / fLineH));
	int lTotalLines = (int)mvLines.size();
	int lMaxV = cMath::Max(0, lTotalLines - lVisibleLines + 2);

	if(mlScrollLine > lMaxV) mlScrollLine = lMaxV;
	if(mlScrollLine < 0) mlScrollLine = 0;

	// Compute max line pixel width
	float fMaxLinePx = 0.0f;
	for(size_t i = 0; i < mvLines.size(); ++i)
	{
		float fW = MeasureLinePrefix(mvLines[i], (int)mvLines[i].size());
		if(fW > fMaxLinePx) fMaxLinePx = fW;
	}
	float fTextViewportW = cMath::Max(40.0f, vSize.x - GetGutterWidth() - 16.0f);
	int lMaxH = cMath::Max(0, (int)(fMaxLinePx + 40.0f - fTextViewportW));

	if(mfScrollX > (float)lMaxH) mfScrollX = (float)lMaxH;
	if(mfScrollX < 0.0f) mfScrollX = 0.0f;

	mbUpdatingSliders = true;
	mpVSlider->SetMaxValue(lMaxV);
	mpVSlider->SetBarValueSize(cMath::Max(1, lVisibleLines));
	mpVSlider->SetValue(mlScrollLine, false);

	mpHSlider->SetMaxValue(lMaxH);
	mpHSlider->SetBarValueSize(cMath::Max(20, (int)fTextViewportW));
	mpHSlider->SetValue((int)mfScrollX, false);
	mbUpdatingSliders = false;
}

void cScriptEditorWindow::EnsureCursorVisible()
{
	if(mpCodeCanvas == NULL) return;

	cVector2f vSize = mpCodeCanvas->GetSize();
	float fLineH = GetLineHeight();
	int lVisibleLines = cMath::Max(1, (int)((vSize.y - 8.0f) / fLineH));

	if(mlCursorLine < mlScrollLine)
		mlScrollLine = mlCursorLine;
	else if(mlCursorLine >= mlScrollLine + lVisibleLines)
		mlScrollLine = mlCursorLine - lVisibleLines + 1;

	if(mlScrollLine < 0) mlScrollLine = 0;

	float fCaretX = MeasureLinePrefix(mvLines[mlCursorLine], mlCursorCol);
	float fTextViewportW = cMath::Max(40.0f, vSize.x - GetGutterWidth() - 20.0f);
	if(fCaretX < mfScrollX)
		mfScrollX = cMath::Max(0.0f, fCaretX - 24.0f);
	else if(fCaretX > mfScrollX + fTextViewportW)
		mfScrollX = fCaretX - fTextViewportW + 24.0f;

	UpdateScrollbars();
}

void cScriptEditorWindow::UpdateHeaderAndStatus()
{
	if(mpLblFilePath)
	{
		tWString sDisplay;
		if(msFilePath.empty())
			sDisplay = _W("Untitled.hps");
		else
			sDisplay = cString::GetFileNameW(msFilePath);

		if(mbModified)
			sDisplay += _W(" *");

		if(!msLinkedMapPath.empty())
		{
			sDisplay += _W("  [Map: ") + cString::GetFileNameW(msLinkedMapPath) + _W("]");
		}

		mpLblFilePath->SetText(sDisplay);
	}

	if(mpLblCursorInfo)
	{
		tWString sInfo = _W("Ln ") + cString::ToStringW(mlCursorLine + 1) +
						 _W(", Col ") + cString::ToStringW(mlCursorCol + 1) +
						 _W("  |  ") + cString::ToStringW((int)mvLines.size()) + _W(" lines");
		mpLblCursorInfo->SetText(sInfo);
	}
}

void cScriptEditorWindow::SetStatus(const tWString& asMsg, const cColor& aColor, int alErrorLine, int alErrorCol)
{
	mlErrorLine = alErrorLine;
	mlErrorCol = alErrorCol;
	if(mpLblStatusMsg)
	{
		mpLblStatusMsg->SetText(asMsg);
		mpLblStatusMsg->SetDefaultFontColor(aColor);
	}
}

//--------------------------------------------------------------------
// Document I/O & Map Sync
//--------------------------------------------------------------------

void cScriptEditorWindow::NewFromTemplate(const tWString& asTargetPath, const tWString& asMapPath)
{
	SetDocumentFromText(gsDefaultTemplate);
	mlCursorLine = 4;
	mlCursorCol = 1;
	mlScrollLine = 0;
	mfScrollX = 0.0f;
	msFilePath = asTargetPath;
	if(!asMapPath.empty())
		msLinkedMapPath = asMapPath;
	mbModified = false;
	mvUndoStack.clear();
	mvRedoStack.clear();
	mlErrorLine = -1;
	if(mpNodeWorkspace)
	{
		mpNodeWorkspace->GetGraph().Clear();
		mpNodeWorkspace->RefreshAfterGraphLoad();
	}
	if(mpEventWorkspace)
	{
		mpEventWorkspace->StopPlayback();
		mpEventWorkspace->GetProject().Clear();
		mpEventWorkspace->RefreshAfterProjectLoad();
	}
	SyncEventNamesToNodes();

	if(asTargetPath.empty())
		SetStatus(_W("New AngelScript template ready"), cToolhubTheme::GetActivePalette().mTextMuted);
	else
		SetStatus(_W("Created new script template for ") + cString::GetFileNameW(asTargetPath) + _W(" (press Ctrl+S to save)"), kStatusWarn);

	UpdateScrollbars();
	UpdateHeaderAndStatus();
	FocusCodeCanvas();
}

bool cScriptEditorWindow::LoadFromFile(const tWString& asFilename, const tWString& asLinkedMapPath)
{
	FILE* pFile = cPlatform::OpenFile(asFilename, _W("rb"));
	if(pFile == NULL)
	{
		SetStatus(_W("Failed to open: ") + asFilename, kStatusErr);
		return false;
	}

	fseek(pFile, 0, SEEK_END);
	long lSize = ftell(pFile);
	fseek(pFile, 0, SEEK_SET);

	tString sContent;
	if(lSize > 0)
	{
		sContent.resize((size_t)lSize);
		size_t lRead = fread(&sContent[0], 1, (size_t)lSize, pFile);
		sContent.resize(lRead);
	}
	fclose(pFile);

	// Strip UTF-8 BOM if present
	if(sContent.size() >= 3 &&
		(unsigned char)sContent[0] == 0xEF &&
		(unsigned char)sContent[1] == 0xBB &&
		(unsigned char)sContent[2] == 0xBF)
	{
		sContent.erase(0, 3);
	}

	SetDocumentFromText(sContent);
	msFilePath = asFilename;
	msLastScriptDir = cString::GetFilePathW(asFilename);
	if(!asLinkedMapPath.empty())
		msLinkedMapPath = asLinkedMapPath;

	mlCursorLine = 0;
	mlCursorCol = 0;
	mlScrollLine = 0;
	mfScrollX = 0.0f;
	mbModified = false;
	mvUndoStack.clear();
	mvRedoStack.clear();
	mlErrorLine = -1;

	bool bLoadedGraph = false;
	bool bLoadedEvents = false;
	if(mpNodeWorkspace)
	{
		if(cScriptNodeGraph::HasEmbeddedGraph(sContent) && mpNodeWorkspace->GetGraph().DeserializeFromHpsText(sContent))
			bLoadedGraph = true;
		else
			mpNodeWorkspace->GetGraph().Clear();
	}
	if(mpEventWorkspace)
	{
		mpEventWorkspace->StopPlayback();
		if(cScriptEventProject::HasEmbeddedEvents(sContent) && mpEventWorkspace->GetProject().DeserializeFromHpsText(sContent))
			bLoadedEvents = true;
		else
			mpEventWorkspace->GetProject().Clear();
	}

	if(bLoadedGraph)
		mViewMode = eScriptViewMode_Nodes;
	else if(bLoadedEvents)
		mViewMode = eScriptViewMode_EventCreator;
	else
		mViewMode = eScriptViewMode_RawHps;
	mfModeSwitchAnim = (float)mViewMode;

	UpdateLayout();
	if(mpNodeWorkspace)
	{
		mpNodeWorkspace->RefreshAfterGraphLoad();
		if(mViewMode == eScriptViewMode_Nodes)
			mpNodeWorkspace->FocusCanvas();
	}
	if(mpEventWorkspace)
	{
		mpEventWorkspace->RefreshAfterProjectLoad();
		if(mViewMode == eScriptViewMode_EventCreator)
			mpEventWorkspace->FocusTimeline();
	}
	SyncEventNamesToNodes();
	UpdateFindMatches();
	UpdateScrollbars();
	UpdateHeaderAndStatus();
	SetStatus(_W("Loaded ") + cString::GetFileNameW(asFilename), kStatusOk);
	return true;
}

bool cScriptEditorWindow::SaveToFile(const tWString& asFilename)
{
	if(asFilename.empty())
	{
		SaveFilePicker();
		return false;
	}

	tWString sTarget = asFilename;
	if(cString::GetFileExtW(sTarget).empty())
		sTarget += _W(".hps");

	FILE* pFile = cPlatform::OpenFile(sTarget, _W("wb"));
	if(pFile == NULL)
	{
		SetStatus(_W("Error: Could not write to ") + sTarget, kStatusErr);
		return false;
	}

	tString sContent = GetFullDocumentText();
	if(!sContent.empty())
		fwrite(sContent.data(), 1, sContent.size(), pFile);
	fclose(pFile);

	msFilePath = sTarget;
	msLastScriptDir = cString::GetFilePathW(sTarget);
	mbModified = false;
	UpdateHeaderAndStatus();
	SetStatus(_W("Saved ") + cString::GetFileNameW(sTarget), kStatusOk);
	return true;
}

bool cScriptEditorWindow::SaveAutosaveSnapshot(const tWString& asTargetPath) const
{
	if(asTargetPath.empty()) return false;
	tWString sTmp = asTargetPath + _W(".tmp");
	FILE* pFile = cPlatform::OpenFile(sTmp, _W("wb"));
	if(pFile == NULL) return false;

	tString sContent = GetFullDocumentText();
	if(!sContent.empty())
		fwrite(sContent.data(), 1, sContent.size(), pFile);
	fclose(pFile);

	bool bOk = iEditorBase::ReplaceFileAtomically(sTmp, asTargetPath);
	if(!bOk) cPlatform::RemoveFile(sTmp);
	return bOk;
}

unsigned int cScriptEditorWindow::GetAutosaveRevision() const
{
	tString sContent = GetFullDocumentText();
	unsigned int lHash = 2166136261u;
	for(size_t i = 0; i < sContent.size(); ++i)
	{
		lHash ^= (unsigned char)sContent[i];
		lHash *= 16777619u;
	}
	return lHash;
}

bool cScriptEditorWindow::IsSafeForAutosave() const
{
	if(mbMouseDragging) return false;
	if(mpEventWorkspace && mpEventWorkspace->IsPlaying()) return false;
	return true;
}

void cScriptEditorWindow::SyncWithMapFile(const tWString& asMapPath, bool abForcePrompt)
{
	if(asMapPath.empty())
	{
		RefreshMapObjects();
		SetStatus(_W("No map open in Level Editor yet"), kStatusWarn);
		return;
	}

	tWString sHpsPath = cString::SetFileExtW(asMapPath, _W("hps"));
	msLinkedMapPath = asMapPath;
	RefreshMapObjects();

	// If we're already editing this exact .hps file, don't clobber unsaved edits unless forced
	if(cString::ToLowerCaseW(msFilePath) == cString::ToLowerCaseW(sHpsPath) && !abForcePrompt)
	{
		UpdateHeaderAndStatus();
		return;
	}

	// If current buffer has unsaved edits to a different script, ask before switching
	if(mbModified)
	{
		mPendingAction = ePendingAction_SyncMap;
		msPendingMapPath = asMapPath;
		mpEditor->ShowMessageBox(
			_W("Unsaved Script Changes"),
			_W("You have unsaved changes in the Script Editor.\nSwitch to ") + cString::GetFileNameW(sHpsPath) + _W(" and discard unsaved changes?"),
			_W("Switch"), _W("Keep Current"),
			this, kGuiCallback(UnsavedConfirm_Callback));
		return;
	}

	if(cPlatform::FileExists(sHpsPath))
	{
		LoadFromFile(sHpsPath, asMapPath);
		SetStatus(_W("Synced with map -> ") + cString::GetFileNameW(sHpsPath), kStatusOk);
	}
	else
	{
		NewFromTemplate(sHpsPath, asMapPath);
	}
}

void cScriptEditorWindow::RefreshMapObjects()
{
	mvAllMapObjects.clear();

	iToolhubHost* pHost = mpEditor->GetToolhubHost();
	if(pHost)
	{
		iEditorBase* pLevelEd = pHost->GetToolhubEditor(0); // eToolhubTab_Level == 0
		if(pLevelEd && pLevelEd->GetEditorWorld())
		{
			tEntityWrapperMap& mapEnts = pLevelEd->GetEditorWorld()->GetEntities();
			for(tEntityWrapperMapIt it = mapEnts.begin(); it != mapEnts.end(); ++it)
			{
				iEntityWrapper* pEnt = it->second;
				if(pEnt == NULL) continue;
				const tString& sName = pEnt->GetName();
				if(sName.empty()) continue;

				tString sType = cString::To8Char(pEnt->GetTypeName());
				tString sCat = "Other";
				tString sTypeLow = ToLowerAscii(sType);
				if(sTypeLow.find("entity") != tString::npos) sCat = "Entity";
				else if(sTypeLow.find("area") != tString::npos) sCat = "Area";
				else if(sTypeLow.find("light") != tString::npos) sCat = "Light";
				else if(sTypeLow.find("sound") != tString::npos) sCat = "Sound";
				else if(sTypeLow.find("particle") != tString::npos) sCat = "Particle";
				else if(sTypeLow.find("static") != tString::npos) sCat = "StaticObject";

				cScriptMapObjectEntry entry;
				entry.msName = sName;
				entry.msCategory = sCat;
				entry.mvPosition = pEnt->GetPosition();
				if(pEnt->GetTypeID() == eEditorEntityType_Area)
					entry.msSubType = ((cEntityWrapperArea*)pEnt)->GetAreaType();
				mvAllMapObjects.push_back(entry);
			}
		}
	}

	std::sort(mvAllMapObjects.begin(), mvAllMapObjects.end(), CompareMapObjEntry);
	PopulateMapObjectList();
	if(mpNodeWorkspace)
		mpNodeWorkspace->SetMapObjects(mvAllMapObjects);
	if(mpEventWorkspace)
		mpEventWorkspace->SetMapObjects(mvAllMapObjects);
}

//--------------------------------------------------------------------
// Real HPL2 AngelScript Compiler Check
//--------------------------------------------------------------------

void cScriptEditorWindow::CheckScript()
{
	asIScriptEngine* pAs = asCreateScriptEngine(ANGELSCRIPT_VERSION);
	if(pAs == NULL)
	{
		SetStatus(_W("Failed to initialize AngelScript engine"), kStatusErr);
		return;
	}

	RegisterScriptString(pAs);

	// Register all 261 real Amnesia: The Dark Descent AngelScript API functions (includes Math* helpers)
	for(int i = 0; i < glToolhubScriptFuncCount; ++i)
	{
		pAs->RegisterGlobalFunction(gvToolhubScriptFuncs[i].mpDecl, asFUNCTION(DummyAsGenericFunc), asCALL_GENERIC);
	}

	cAsCheckCollector collector;
	pAs->SetMessageCallback(asMETHOD(cAsCheckCollector, OnMessage), &collector, asCALL_THISCALL);

	tString sCode = GetFullDocumentText();
	asIScriptModule* pMod = pAs->GetModule("ToolhubCheck", asGM_ALWAYS_CREATE);
	if(pMod == NULL)
	{
		pAs->Release();
		SetStatus(_W("AngelScript module creation failed"), kStatusErr);
		return;
	}

	pMod->AddScriptSection("script.hps", sCode.c_str(), sCode.size());
	int r = pMod->Build();
	pAs->Release();

	if(r >= 0)
	{
		// Check if there were warnings
		for(size_t i = 0; i < collector.mvMessages.size(); ++i)
		{
			if(collector.mvMessages[i].mlType == asMSGTYPE_WARNING)
			{
				const cAsCheckMessage& m = collector.mvMessages[i];
				tWString sMsg = _W("OK with warning (Ln ") + cString::ToStringW(m.mlRow) + _W("): ") + cString::To16Char(m.msMessage);
				SetStatus(sMsg, kStatusWarn, m.mlRow - 1, cMath::Max(0, m.mlCol - 1));
				return;
			}
		}
		SetStatus(_W("OK: Script compiled cleanly (0 errors, 0 warnings)"), kStatusOk, -1, 0);
	}
	else
	{
		// Find first error message
		const cAsCheckMessage* pErr = NULL;
		for(size_t i = 0; i < collector.mvMessages.size(); ++i)
		{
			if(collector.mvMessages[i].mlType == asMSGTYPE_ERROR)
			{
				pErr = &collector.mvMessages[i];
				break;
			}
		}
		if(pErr == NULL && !collector.mvMessages.empty())
			pErr = &collector.mvMessages[0];

		if(pErr)
		{
			int lErrLine = cMath::Clamp(pErr->mlRow - 1, 0, (int)mvLines.size() - 1);
			int lErrCol = cMath::Max(0, pErr->mlCol - 1);
			tWString sMsg = _W("Error Ln ") + cString::ToStringW(pErr->mlRow) +
							_W(", Col ") + cString::ToStringW(pErr->mlCol) +
							_W(": ") + cString::To16Char(pErr->msMessage) +
							_W("  (click to jump)");
			SetStatus(sMsg, kStatusErr, lErrLine, lErrCol);

			// Jump cursor directly to the error line so it's immediately visible
			mlCursorLine = lErrLine;
			mlCursorCol = cMath::Clamp(lErrCol, 0, (int)mvLines[mlCursorLine].size());
			ClearSelection();
			EnsureCursorVisible();
			UpdateHeaderAndStatus();
		}
		else
		{
			SetStatus(_W("Script compilation failed (unknown AngelScript error)"), kStatusErr);
		}
	}
}

//--------------------------------------------------------------------
// Document & Cursor Manipulation
//--------------------------------------------------------------------

void cScriptEditorWindow::PushUndoState()
{
	cScriptUndoState state;
	state.mvLines = mvLines;
	state.mlCursorLine = mlCursorLine;
	state.mlCursorCol = mlCursorCol;
	mvUndoStack.push_back(state);
	if((int)mvUndoStack.size() > kMaxUndoStates)
		mvUndoStack.erase(mvUndoStack.begin());
	mvRedoStack.clear();
}

void cScriptEditorWindow::Undo()
{
	if(mvUndoStack.empty()) return;

	cScriptUndoState cur;
	cur.mvLines = mvLines;
	cur.mlCursorLine = mlCursorLine;
	cur.mlCursorCol = mlCursorCol;
	mvRedoStack.push_back(cur);

	const cScriptUndoState& prev = mvUndoStack.back();
	mvLines = prev.mvLines;
	mlCursorLine = prev.mlCursorLine;
	mlCursorCol = prev.mlCursorCol;
	mvUndoStack.pop_back();

	ClearSelection();
	ClampCursor();
	mbModified = true;
	mlErrorLine = -1;
	UpdateFindMatches();
	EnsureCursorVisible();
	UpdateHeaderAndStatus();
}

void cScriptEditorWindow::Redo()
{
	if(mvRedoStack.empty()) return;

	cScriptUndoState cur;
	cur.mvLines = mvLines;
	cur.mlCursorLine = mlCursorLine;
	cur.mlCursorCol = mlCursorCol;
	mvUndoStack.push_back(cur);

	const cScriptUndoState& next = mvRedoStack.back();
	mvLines = next.mvLines;
	mlCursorLine = next.mlCursorLine;
	mlCursorCol = next.mlCursorCol;
	mvRedoStack.pop_back();

	ClearSelection();
	ClampCursor();
	mbModified = true;
	mlErrorLine = -1;
	UpdateFindMatches();
	EnsureCursorVisible();
	UpdateHeaderAndStatus();
}

void cScriptEditorWindow::ClampCursor()
{
	if(mvLines.empty()) mvLines.push_back("");
	if(mlCursorLine < 0) mlCursorLine = 0;
	if(mlCursorLine >= (int)mvLines.size()) mlCursorLine = (int)mvLines.size() - 1;
	int lLen = (int)mvLines[mlCursorLine].size();
	if(mlCursorCol < 0) mlCursorCol = 0;
	if(mlCursorCol > lLen) mlCursorCol = lLen;
}

void cScriptEditorWindow::ClearSelection()
{
	mbHasSelection = false;
	mlAnchorLine = mlCursorLine;
	mlAnchorCol = mlCursorCol;
}

void cScriptEditorWindow::StartSelectionIfNeeded(bool abShift)
{
	if(abShift)
	{
		if(!mbHasSelection)
		{
			mbHasSelection = true;
			mlAnchorLine = mlCursorLine;
			mlAnchorCol = mlCursorCol;
		}
	}
	else
	{
		mbHasSelection = false;
	}
}

bool cScriptEditorWindow::GetOrderedSelection(int& alStartLine, int& alStartCol, int& alEndLine, int& alEndCol) const
{
	if(!mbHasSelection || mvLines.empty()) return false;
	int lMaxLine = (int)mvLines.size() - 1;
	int lAL = cMath::Clamp(mlAnchorLine, 0, lMaxLine);
	int lAC = cMath::Clamp(mlAnchorCol, 0, (int)mvLines[lAL].size());
	int lCL = cMath::Clamp(mlCursorLine, 0, lMaxLine);
	int lCC = cMath::Clamp(mlCursorCol, 0, (int)mvLines[lCL].size());

	if(lAL == lCL && lAC == lCC) return false;

	if(lAL < lCL || (lAL == lCL && lAC < lCC))
	{
		alStartLine = lAL; alStartCol = lAC;
		alEndLine = lCL;   alEndCol = lCC;
	}
	else
	{
		alStartLine = lCL; alStartCol = lCC;
		alEndLine = lAL;   alEndCol = lAC;
	}
	return true;
}

void cScriptEditorWindow::DeleteSelection()
{
	int lSL, lSC, lEL, lEC;
	if(!GetOrderedSelection(lSL, lSC, lEL, lEC)) return;

	if(lSL == lEL)
	{
		mvLines[lSL].erase((size_t)lSC, (size_t)(lEC - lSC));
	}
	else
	{
		tString sPrefix = mvLines[lSL].substr(0, (size_t)lSC);
		tString sSuffix = mvLines[lEL].substr((size_t)lEC);
		mvLines[lSL] = sPrefix + sSuffix;
		mvLines.erase(mvLines.begin() + lSL + 1, mvLines.begin() + lEL + 1);
	}

	mlCursorLine = lSL;
	mlCursorCol = lSC;
	ClearSelection();
	ClampCursor();
}

tString cScriptEditorWindow::GetSelectedText() const
{
	int lSL, lSC, lEL, lEC;
	if(!GetOrderedSelection(lSL, lSC, lEL, lEC)) return "";

	if(lSL == lEL)
		return mvLines[lSL].substr((size_t)lSC, (size_t)(lEC - lSC));

	tString sOut = mvLines[lSL].substr((size_t)lSC);
	for(int i = lSL + 1; i < lEL; ++i)
	{
		sOut += "\n";
		sOut += mvLines[i];
	}
	sOut += "\n";
	sOut += mvLines[lEL].substr(0, (size_t)lEC);
	return sOut;
}

void cScriptEditorWindow::InsertTextRaw(const tString& asText)
{
	DeleteSelection();

	// Normalize CRLF -> LF
	tString sClean;
	sClean.reserve(asText.size());
	for(size_t i = 0; i < asText.size(); ++i)
	{
		if(asText[i] == '\r') continue;
		sClean.push_back(asText[i]);
	}

	size_t lStart = 0;
	bool bFirst = true;
	tString sTail = mvLines[mlCursorLine].substr((size_t)mlCursorCol);
	mvLines[mlCursorLine].erase((size_t)mlCursorCol);

	while(true)
	{
		size_t lNl = sClean.find('\n', lStart);
		tString sChunk = (lNl == tString::npos) ? sClean.substr(lStart) : sClean.substr(lStart, lNl - lStart);

		if(bFirst)
		{
			mvLines[mlCursorLine] += sChunk;
			mlCursorCol = (int)mvLines[mlCursorLine].size();
			bFirst = false;
		}
		else
		{
			mlCursorLine++;
			mvLines.insert(mvLines.begin() + mlCursorLine, sChunk);
			mlCursorCol = (int)sChunk.size();
		}

		if(lNl == tString::npos) break;
		lStart = lNl + 1;
	}

	mvLines[mlCursorLine] += sTail;
	ClampCursor();
}

void cScriptEditorWindow::InsertTextAtCursor(const tString& asText, bool abPushUndo)
{
	if(abPushUndo) PushUndoState();
	InsertTextRaw(asText);
	mbModified = true;
	mlErrorLine = -1;
	mfCaretBlinkTimer = 0.0f;
	mbCaretVisible = true;
	UpdateFindMatches();
	EnsureCursorVisible();
	UpdateHeaderAndStatus();
}

tString cScriptEditorWindow::GetFullDocumentText() const
{
	tString sOut;
	for(size_t i = 0; i < mvLines.size(); ++i)
	{
		if(i > 0) sOut += "\n";
		sOut += mvLines[i];
	}
	return sOut;
}

void cScriptEditorWindow::SetDocumentFromText(const tString& asText)
{
	mvLines.clear();
	size_t lStart = 0;
	while(true)
	{
		size_t lNl = asText.find('\n', lStart);
		tString sLine = (lNl == tString::npos) ? asText.substr(lStart) : asText.substr(lStart, lNl - lStart);
		if(!sLine.empty() && sLine[sLine.size() - 1] == '\r')
			sLine.erase(sLine.size() - 1);
		mvLines.push_back(sLine);
		if(lNl == tString::npos) break;
		lStart = lNl + 1;
	}
	if(mvLines.empty()) mvLines.push_back("");
	mlCursorLine = 0;
	mlCursorCol = 0;
	ClearSelection();
}

bool cScriptEditorWindow::UpsertManagedCodeBlock(const tString& asTag, const tString& asCode,
												 const tString& asHookFunc, const tString& asHookCallLine)
{
	if(asTag.empty() || asCode.empty()) return false;

	PushUndoState();
	tString sDoc = GetFullDocumentText();

	const tString sBegin = "// >>> TOOLHUB_" + asTag + "_BEGIN";
	const tString sEnd   = "// <<< TOOLHUB_" + asTag + "_END";

	tString sBlock = sBegin + "\n" + asCode;
	if(!sBlock.empty() && sBlock[sBlock.size() - 1] != '\n')
		sBlock += "\n";
	sBlock += sEnd;

	size_t lB = sDoc.find(sBegin);
	size_t lE = (lB != tString::npos) ? sDoc.find(sEnd, lB) : tString::npos;
	if(lB != tString::npos && lE != tString::npos)
	{
		sDoc.replace(lB, (lE + sEnd.size()) - lB, sBlock);
	}
	else
	{
		if(!sDoc.empty() && sDoc[sDoc.size() - 1] != '\n') sDoc += "\n";
		if(!sDoc.empty()) sDoc += "\n";
		sDoc += sBlock + "\n";
	}

	// Optionally inject call line inside OnStart() / OnEnter() with proper brace-depth & comment skipping
	if(!asHookFunc.empty() && !asHookCallLine.empty())
	{
		tString sSig = "void " + asHookFunc + "(";
		size_t lFnPos = tString::npos;
		// Scan skipping // and /* */ comments and string literals
		bool bInStr = false, bInLineCmt = false, bInBlkCmt = false;
		for(size_t i = 0; i < sDoc.size(); ++i)
		{
			char c = sDoc[i];
			char n = (i + 1 < sDoc.size()) ? sDoc[i + 1] : '\0';
			if(bInLineCmt) { if(c == '\n') bInLineCmt = false; continue; }
			if(bInBlkCmt)  { if(c == '*' && n == '/') { bInBlkCmt = false; ++i; } continue; }
			if(bInStr)     { if(c == '\\') { ++i; } else if(c == '"') { bInStr = false; } continue; }
			if(c == '/' && n == '/') { bInLineCmt = true; ++i; continue; }
			if(c == '/' && n == '*') { bInBlkCmt = true; ++i; continue; }
			if(c == '"') { bInStr = true; continue; }
			if(i + sSig.size() <= sDoc.size() && sDoc.compare(i, sSig.size(), sSig) == 0)
			{
				lFnPos = i;
				break;
			}
		}

		if(lFnPos != tString::npos)
		{
			size_t lBrace = tString::npos;
			size_t lClose = tString::npos;
			int lDepth = 0;
			bInStr = bInLineCmt = bInBlkCmt = false;
			for(size_t i = lFnPos; i < sDoc.size(); ++i)
			{
				char c = sDoc[i];
				char n = (i + 1 < sDoc.size()) ? sDoc[i + 1] : '\0';
				if(bInLineCmt) { if(c == '\n') bInLineCmt = false; continue; }
				if(bInBlkCmt)  { if(c == '*' && n == '/') { bInBlkCmt = false; ++i; } continue; }
				if(bInStr)     { if(c == '\\') { ++i; } else if(c == '"') { bInStr = false; } continue; }
				if(c == '/' && n == '/') { bInLineCmt = true; ++i; continue; }
				if(c == '/' && n == '*') { bInBlkCmt = true; ++i; continue; }
				if(c == '"') { bInStr = true; continue; }
				if(c == '{')
				{
					if(lDepth == 0) lBrace = i;
					++lDepth;
				}
				else if(c == '}' && lDepth > 0)
				{
					--lDepth;
					if(lDepth == 0) { lClose = i; break; }
				}
			}

			if(lBrace != tString::npos && lClose != tString::npos)
			{
				// Check if call line already exists outside comments in this function body
				bool bFoundCall = false;
				bInStr = bInLineCmt = bInBlkCmt = false;
				for(size_t i = lBrace + 1; i < lClose; ++i)
				{
					char c = sDoc[i];
					char n = (i + 1 < lClose) ? sDoc[i + 1] : '\0';
					if(bInLineCmt) { if(c == '\n') bInLineCmt = false; continue; }
					if(bInBlkCmt)  { if(c == '*' && n == '/') { bInBlkCmt = false; ++i; } continue; }
					if(bInStr)     { if(c == '\\') { ++i; } else if(c == '"') { bInStr = false; } continue; }
					if(c == '/' && n == '/') { bInLineCmt = true; ++i; continue; }
					if(c == '/' && n == '*') { bInBlkCmt = true; ++i; continue; }
					if(c == '"') { bInStr = true; continue; }
					if(i + asHookCallLine.size() <= lClose && sDoc.compare(i, asHookCallLine.size(), asHookCallLine) == 0)
					{
						bFoundCall = true;
						break;
					}
				}
				if(!bFoundCall)
					sDoc.insert(lBrace + 1, "\n\t" + asHookCallLine);
			}
		}
	}

	SetDocumentFromText(sDoc);
	mbModified = true;
	UpdateScrollbars();
	UpdateHeaderAndStatus();
	SetStatus(_W("Synced generated code block [") + cString::To16Char(asTag) + _W("] (Ctrl+S to save)"),
		cColor(0.24f, 0.80f, 0.46f, 1.0f));
	return true;
}

void cScriptEditorWindow::MoveCursorLeft(bool abShift, bool abCtrl)
{
	StartSelectionIfNeeded(abShift);
	if(abCtrl)
	{
		if(mlCursorCol == 0)
		{
			if(mlCursorLine > 0)
			{
				mlCursorLine--;
				mlCursorCol = (int)mvLines[mlCursorLine].size();
			}
		}
		else
		{
			const tString& s = mvLines[mlCursorLine];
			int c = mlCursorCol - 1;
			while(c > 0 && !IsIdentChar(s[c])) --c;
			while(c > 0 && IsIdentChar(s[c - 1])) --c;
			mlCursorCol = c;
		}
	}
	else
	{
		if(mlCursorCol > 0)
			mlCursorCol--;
		else if(mlCursorLine > 0)
		{
			mlCursorLine--;
			mlCursorCol = (int)mvLines[mlCursorLine].size();
		}
	}
	if(!abShift) ClearSelection();
}

void cScriptEditorWindow::MoveCursorRight(bool abShift, bool abCtrl)
{
	StartSelectionIfNeeded(abShift);
	const tString& s = mvLines[mlCursorLine];
	int lLen = (int)s.size();
	if(abCtrl)
	{
		if(mlCursorCol >= lLen)
		{
			if(mlCursorLine + 1 < (int)mvLines.size())
			{
				mlCursorLine++;
				mlCursorCol = 0;
			}
		}
		else
		{
			int c = mlCursorCol;
			while(c < lLen && IsIdentChar(s[c])) ++c;
			while(c < lLen && !IsIdentChar(s[c])) ++c;
			mlCursorCol = c;
		}
	}
	else
	{
		if(mlCursorCol < lLen)
			mlCursorCol++;
		else if(mlCursorLine + 1 < (int)mvLines.size())
		{
			mlCursorLine++;
			mlCursorCol = 0;
		}
	}
	if(!abShift) ClearSelection();
}

void cScriptEditorWindow::MoveCursorUp(bool abShift)
{
	StartSelectionIfNeeded(abShift);
	if(mlCursorLine > 0)
	{
		int lVis = RawColToVisualCol(mvLines[mlCursorLine], mlCursorCol);
		mlCursorLine--;
		// Match approximate visual column on new line
		const tString& s = mvLines[mlCursorLine];
		int lCurVis = 0;
		int lNewCol = 0;
		for(size_t i = 0; i < s.size(); ++i)
		{
			if(lCurVis >= lVis) break;
			lCurVis += (s[i] == '\t') ? (mlTabSpaces - (lCurVis % mlTabSpaces)) : 1;
			lNewCol = (int)i + 1;
		}
		mlCursorCol = lNewCol;
	}
	else
	{
		mlCursorCol = 0;
	}
	if(!abShift) ClearSelection();
}

void cScriptEditorWindow::MoveCursorDown(bool abShift)
{
	StartSelectionIfNeeded(abShift);
	if(mlCursorLine + 1 < (int)mvLines.size())
	{
		int lVis = RawColToVisualCol(mvLines[mlCursorLine], mlCursorCol);
		mlCursorLine++;
		const tString& s = mvLines[mlCursorLine];
		int lCurVis = 0;
		int lNewCol = 0;
		for(size_t i = 0; i < s.size(); ++i)
		{
			if(lCurVis >= lVis) break;
			lCurVis += (s[i] == '\t') ? (mlTabSpaces - (lCurVis % mlTabSpaces)) : 1;
			lNewCol = (int)i + 1;
		}
		mlCursorCol = lNewCol;
	}
	else
	{
		mlCursorCol = (int)mvLines[mlCursorLine].size();
	}
	if(!abShift) ClearSelection();
}

void cScriptEditorWindow::IndentSelectionOrLine(bool abUnindent)
{
	PushUndoState();
	int lSL, lSC, lEL, lEC;
	if(GetOrderedSelection(lSL, lSC, lEL, lEC))
	{
		if(lEC == 0 && lEL > lSL) lEL--;
		for(int l = lSL; l <= lEL; ++l)
		{
			if(!abUnindent)
			{
				mvLines[l].insert(0, "\t");
			}
			else if(!mvLines[l].empty())
			{
				if(mvLines[l][0] == '\t')
					mvLines[l].erase(0, 1);
				else
				{
					int lSpaces = 0;
					while(lSpaces < mlTabSpaces && lSpaces < (int)mvLines[l].size() && mvLines[l][lSpaces] == ' ')
						++lSpaces;
					if(lSpaces > 0) mvLines[l].erase(0, (size_t)lSpaces);
				}
			}
		}
		mlAnchorLine = lSL;
		mlAnchorCol = 0;
		mlCursorLine = lEL;
		mlCursorCol = (int)mvLines[lEL].size();
	}
	else
	{
		if(!abUnindent)
		{
			InsertTextRaw("\t");
		}
		else if(!mvLines[mlCursorLine].empty())
		{
			tString& s = mvLines[mlCursorLine];
			if(s[0] == '\t')
			{
				s.erase(0, 1);
				if(mlCursorCol > 0) mlCursorCol--;
			}
			else
			{
				int lSpaces = 0;
				while(lSpaces < mlTabSpaces && lSpaces < (int)s.size() && s[lSpaces] == ' ')
					++lSpaces;
				if(lSpaces > 0)
				{
					s.erase(0, (size_t)lSpaces);
					mlCursorCol = cMath::Max(0, mlCursorCol - lSpaces);
				}
			}
		}
	}
	mbModified = true;
	mlErrorLine = -1;
	UpdateFindMatches();
	EnsureCursorVisible();
	UpdateHeaderAndStatus();
}

void cScriptEditorWindow::ToggleLineComment()
{
	PushUndoState();
	int lSL = mlCursorLine, lEL = mlCursorLine;
	int lSC = 0, lEC = 0;
	if(GetOrderedSelection(lSL, lSC, lEL, lEC))
	{
		if(lEC == 0 && lEL > lSL) lEL--;
	}

	// Check if all non-empty lines already start with "//"
	bool bAllCommented = true;
	for(int l = lSL; l <= lEL; ++l)
	{
		size_t p = mvLines[l].find_first_not_of(" \t");
		if(p == tString::npos) continue;
		if(p + 1 >= mvLines[l].size() || mvLines[l][p] != '/' || mvLines[l][p + 1] != '/')
		{
			bAllCommented = false;
			break;
		}
	}

	for(int l = lSL; l <= lEL; ++l)
	{
		size_t p = mvLines[l].find_first_not_of(" \t");
		if(bAllCommented)
		{
			if(p != tString::npos && p + 1 < mvLines[l].size() && mvLines[l][p] == '/' && mvLines[l][p + 1] == '/')
			{
				int lDel = (p + 2 < mvLines[l].size() && mvLines[l][p + 2] == ' ') ? 3 : 2;
				mvLines[l].erase(p, (size_t)lDel);
				if(l == mlCursorLine && mlCursorCol > (int)p)
					mlCursorCol = cMath::Max((int)p, mlCursorCol - lDel);
				if(mbHasSelection && l == mlAnchorLine && mlAnchorCol > (int)p)
					mlAnchorCol = cMath::Max((int)p, mlAnchorCol - lDel);
			}
		}
		else
		{
			size_t lIns = (p == tString::npos) ? 0 : p;
			mvLines[l].insert(lIns, "// ");
			if(l == mlCursorLine && mlCursorCol >= (int)lIns)
				mlCursorCol += 3;
			if(mbHasSelection && l == mlAnchorLine && mlAnchorCol >= (int)lIns)
				mlAnchorCol += 3;
		}
	}

	ClampCursor();
	mbModified = true;
	mlErrorLine = -1;
	UpdateFindMatches();
	EnsureCursorVisible();
	UpdateHeaderAndStatus();
}

//--------------------------------------------------------------------
// Coordinate / Text Measurement Helpers
//--------------------------------------------------------------------

float cScriptEditorWindow::GetGutterWidth() const
{
	if(!mbShowLineNumbers) return 6.0f;
	int lDigits = 3;
	int lCount = (int)mvLines.size();
	if(lCount >= 1000) lDigits = 4;
	if(lCount >= 10000) lDigits = 5;
	return 18.0f + (float)lDigits * (mfFontSize * 0.65f);
}

float cScriptEditorWindow::GetLineHeight() const
{
	return mfFontSize * 1.42f;
}

tWString cScriptEditorWindow::ExpandTabsW(const tString& asLine) const
{
	tWString sOut;
	sOut.reserve(asLine.size() + 8);
	int lVis = 0;
	for(size_t i = 0; i < asLine.size(); ++i)
	{
		unsigned char ch = (unsigned char)asLine[i];
		if(ch == '\t')
		{
			int lAdd = mlTabSpaces - (lVis % mlTabSpaces);
			for(int k = 0; k < lAdd; ++k) sOut.push_back(L' ');
			lVis += lAdd;
		}
		else if(ch >= 32)
		{
			sOut.push_back((wchar_t)ch);
			lVis++;
		}
	}
	return sOut;
}

int cScriptEditorWindow::RawColToVisualCol(const tString& asLine, int alRawCol) const
{
	int lVis = 0;
	int lLim = cMath::Clamp(alRawCol, 0, (int)asLine.size());
	for(int i = 0; i < lLim; ++i)
	{
		if(asLine[i] == '\t')
			lVis += mlTabSpaces - (lVis % mlTabSpaces);
		else
			lVis++;
	}
	return lVis;
}

float cScriptEditorWindow::MeasureLinePrefix(const tString& asLine, int alRawCol) const
{
	if(mpCodeFont == NULL || alRawCol <= 0) return 0.0f;
	int lLim = cMath::Clamp(alRawCol, 0, (int)asLine.size());
	tWString wPrefix = ExpandTabsW(asLine.substr(0, (size_t)lLim));
	return mpCodeFont->GetLength(cVector2f(mfFontSize, mfFontSize), wPrefix.c_str());
}

void cScriptEditorWindow::ScreenPosToCursor(const cVector2f& avGlobalPos, int& alOutLine, int& alOutCol) const
{
	cVector3f vOrigin = mpCodeCanvas->GetGlobalPosition();
	float fLineH = GetLineHeight();
	float fGutterW = GetGutterWidth();

	int lLine = mlScrollLine + (int)((avGlobalPos.y - (vOrigin.y + 4.0f)) / fLineH);
	lLine = cMath::Clamp(lLine, 0, (int)mvLines.size() - 1);
	alOutLine = lLine;

	float fRelX = (avGlobalPos.x - (vOrigin.x + fGutterW + 8.0f)) + mfScrollX;
	if(fRelX <= 0.0f)
	{
		alOutCol = 0;
		return;
	}

	const tString& sLine = mvLines[lLine];
	int lBestCol = (int)sLine.size();
	float fPrevX = 0.0f;
	for(int c = 1; c <= (int)sLine.size(); ++c)
	{
		float fCurX = MeasureLinePrefix(sLine, c);
		if(fRelX < (fPrevX + fCurX) * 0.5f)
		{
			lBestCol = c - 1;
			break;
		}
		fPrevX = fCurX;
	}
	alOutCol = lBestCol;
}

//--------------------------------------------------------------------
// Rendering (Gutter, Syntax Highlighting, Selection, Find, Caret)
//--------------------------------------------------------------------

void cScriptEditorWindow::DrawCodeCanvas()
{
	if(mpCodeCanvas == NULL || mpCodeFont == NULL || mpWhiteGfx == NULL)
		return;

	cVector3f vOrigin = mpCodeCanvas->GetGlobalPosition();
	cVector2f vSize = mpCodeCanvas->GetSize();
	float fZ = vOrigin.z + 0.5f;
	float fGutterW = GetGutterWidth();
	float fLineH = GetLineHeight();
	cVector2f vFontSize(mfFontSize, mfFontSize);
	float fTextOriginX = vOrigin.x + fGutterW + 8.0f - mfScrollX;
	float fTopPad = 4.0f;

	int lVisibleCount = (int)(vSize.y / fLineH) + 2;
	int lFirstLine = cMath::Clamp(mlScrollLine, 0, (int)mvLines.size() - 1);
	int lLastLine = cMath::Min((int)mvLines.size() - 1, lFirstLine + lVisibleCount);

	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	const float fCodeLum = pal.mCodeBG.r * 0.299f + pal.mCodeBG.g * 0.587f + pal.mCodeBG.b * 0.114f;
	const bool bLight = (fCodeLum > 0.52f);

	// Draw gutter background + hairline divider
	if(mbShowLineNumbers)
	{
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(vOrigin.x, vOrigin.y, fZ), cVector2f(fGutterW, vSize.y), pal.mCodeGutterBG);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(vOrigin.x + fGutterW, vOrigin.y, fZ + 0.1f), cVector2f(1.0f, vSize.y), pal.mBorderSubtle);
	}

	// Precompute block-comment state up to lFirstLine
	bool bInBlockComment = false;
	for(int i = 0; i < lFirstLine; ++i)
	{
		const tString& s = mvLines[i];
		bool bInStr = false;
		char cStrQuote = 0;
		for(size_t k = 0; k < s.size(); ++k)
		{
			char ch = s[k];
			char nxt = (k + 1 < s.size()) ? s[k + 1] : 0;
			if(bInBlockComment)
			{
				if(ch == '*' && nxt == '/') { bInBlockComment = false; ++k; }
			}
			else if(bInStr)
			{
				if(ch == '\\' && nxt != 0) ++k;
				else if(ch == cStrQuote) bInStr = false;
			}
			else
			{
				if(ch == '/' && nxt == '/') break;
				if(ch == '/' && nxt == '*') { bInBlockComment = true; ++k; }
				else if(ch == '"' || ch == '\'') { bInStr = true; cStrQuote = ch; }
			}
		}
	}

	int lSelSL = 0, lSelSC = 0, lSelEL = 0, lSelEC = 0;
	bool bHasSel = GetOrderedSelection(lSelSL, lSelSC, lSelEL, lSelEC);

	// Clip region for code area (so horizontal scroll never bleeds into line number gutter)
	cGuiClipRegion* pBaseClip = mpSet->GetCurrentClipRegion();
	cGuiClipRegion* pCodeClip = pBaseClip->CreateChild(
		cVector3f(vOrigin.x + fGutterW + 1.0f, vOrigin.y, 0),
		cVector2f(cMath::Max(1.0f, vSize.x - fGutterW - 1.0f), vSize.y));

	for(int l = lFirstLine; l <= lLastLine; ++l)
	{
		float fY = vOrigin.y + fTopPad + (float)(l - lFirstLine) * fLineH;
		if(fY > vOrigin.y + vSize.y) break;

		// Line backgrounds (active line / error line)
		if(l == mlErrorLine)
		{
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(vOrigin.x, fY, fZ + 0.15f), cVector2f(3.0f, fLineH), kErrorMarker);
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(vOrigin.x + fGutterW + 1.0f, fY, fZ + 0.15f),
						   cVector2f(vSize.x - fGutterW - 1.0f, fLineH), bLight ? kErrorLineBGLight : kErrorLineBGDark);
		}
		else if(l == mlCursorLine)
		{
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(vOrigin.x + fGutterW + 1.0f, fY, fZ + 0.12f),
						   cVector2f(vSize.x - fGutterW - 1.0f, fLineH), pal.mCodeActiveLine);
		}

		// Line number in gutter (right-aligned)
		if(mbShowLineNumbers)
		{
			tWString sNum = cString::ToStringW(l + 1);
			cColor numCol = (l == mlErrorLine)
				? kStatusErr
				: ((l == mlCursorLine) ? (bLight ? kSynGutterActiveLight : kSynGutterActiveDark)
									   : (bLight ? kSynGutterNumLight : kSynGutterNumDark));
			mpSet->DrawFont(sNum, mpCodeFont, cVector3f(vOrigin.x + fGutterW - 8.0f, fY + 1.0f, fZ + 0.25f),
							vFontSize, numCol, eFontAlign_Right);
		}

		// Switch clip to code area
		mpSet->SetCurrentClipRegion(pCodeClip);

		// Find match highlights on this line
		if(mbFindVisible && !mvFindMatches.empty())
		{
			for(size_t m = 0; m < mvFindMatches.size(); ++m)
			{
				if(mvFindMatches[m].mlLine != l) continue;
				float fX0 = fTextOriginX + MeasureLinePrefix(mvLines[l], mvFindMatches[m].mlCol);
				float fX1 = fTextOriginX + MeasureLinePrefix(mvLines[l], mvFindMatches[m].mlCol + mvFindMatches[m].mlLen);
				cColor col = ((int)m == mlCurrentFindMatch) ? kFindActiveBG : kFindMatchBG;
				mpSet->DrawGfx(mpWhiteGfx, cVector3f(fX0, fY, fZ + 0.18f), cVector2f(cMath::Max(2.0f, fX1 - fX0), fLineH), col);
			}
		}

		// Selection highlight on this line
		if(bHasSel && l >= lSelSL && l <= lSelEL)
		{
			int lC0 = (l == lSelSL) ? lSelSC : 0;
			int lC1 = (l == lSelEL) ? lSelEC : (int)mvLines[l].size();
			float fX0 = fTextOriginX + MeasureLinePrefix(mvLines[l], lC0);
			float fX1 = fTextOriginX + MeasureLinePrefix(mvLines[l], lC1);
			if(l < lSelEL) fX1 += mfFontSize * 0.55f;
			if(fX1 > fX0)
			{
				mpSet->DrawGfx(mpWhiteGfx, cVector3f(fX0, fY, fZ + 0.20f), cVector2f(fX1 - fX0, fLineH), pal.mCodeSelection);
			}
		}

		// Syntax-highlighted line text
		DrawSyntaxHighlightedLine(l, mvLines[l], bInBlockComment, fTextOriginX, fY + 1.0f, fZ + 0.30f, vOrigin.x + vSize.x + 20.0f);

		// Advance block comment state across this line
		{
			const tString& s = mvLines[l];
			bool bInStr = false;
			char cStrQuote = 0;
			for(size_t k = 0; k < s.size(); ++k)
			{
				char ch = s[k];
				char nxt = (k + 1 < s.size()) ? s[k + 1] : 0;
				if(bInBlockComment)
				{
					if(ch == '*' && nxt == '/') { bInBlockComment = false; ++k; }
				}
				else if(bInStr)
				{
					if(ch == '\\' && nxt != 0) ++k;
					else if(ch == cStrQuote) bInStr = false;
				}
				else
				{
					if(ch == '/' && nxt == '/') break;
					if(ch == '/' && nxt == '*') { bInBlockComment = true; ++k; }
					else if(ch == '"' || ch == '\'') { bInStr = true; cStrQuote = ch; }
				}
			}
		}

		// Caret on cursor line
		if(l == mlCursorLine && mpCodeCanvas->HasFocus() && mbCaretVisible)
		{
			float fCaretX = fTextOriginX + MeasureLinePrefix(mvLines[l], mlCursorCol);
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fCaretX, fY + 1.0f, fZ + 0.45f),
						   cVector2f(2.0f, fLineH - 2.0f), pal.mAccent);
		}

		mpSet->SetCurrentClipRegion(pBaseClip);
	}
}

void cScriptEditorWindow::DrawSyntaxHighlightedLine(
	int alLineIdx, const tString& asLine, bool abInBlockCommentAtStart,
	float afTextStartX, float afY, float afZ, float afMaxRightX)
{
	if(asLine.empty()) return;

	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	const float fCodeLum = pal.mCodeBG.r * 0.299f + pal.mCodeBG.g * 0.587f + pal.mCodeBG.b * 0.114f;
	const bool bLight = (fCodeLum > 0.52f);
	const float fViewportLeftX = mpCodeCanvas ? (mpCodeCanvas->GetGlobalPosition().x + GetGutterWidth()) : afTextStartX;
	const cColor& synDef     = bLight ? kSynDefaultLight  : kSynDefaultDark;
	const cColor& synKw      = bLight ? kSynKeywordLight  : kSynKeywordDark;
	const cColor& synType    = bLight ? kSynTypeLight     : kSynTypeDark;
	const cColor& synApi     = bLight ? kSynApiFuncLight  : kSynApiFuncDark;
	const cColor& synCb      = bLight ? kSynCallbackLight : kSynCallbackDark;
	const cColor& synStr     = bLight ? kSynStringLight   : kSynStringDark;
	const cColor& synNum     = bLight ? kSynNumberLight   : kSynNumberDark;
	const cColor& synComment = bLight ? kSynCommentLight  : kSynCommentDark;
	const cColor& synPunct   = bLight ? kSynPunctLight    : kSynPunctDark;

	cVector2f vFontSize(mfFontSize, mfFontSize);
	bool bInBlock = abInBlockCommentAtStart;
	float fCurX = afTextStartX;
	int lVisCol = 0;
	size_t i = 0;
	size_t lLen = asLine.size();

	while(i < lLen)
	{
		if(fCurX > afMaxRightX) break;

		size_t lStart = i;
		cColor col = synDef;

		if(bInBlock)
		{
			col = synComment;
			while(i < lLen)
			{
				if(asLine[i] == '*' && i + 1 < lLen && asLine[i + 1] == '/')
				{
					i += 2;
					bInBlock = false;
					break;
				}
				++i;
			}
		}
		else
		{
			char ch = asLine[i];
			char nxt = (i + 1 < lLen) ? asLine[i + 1] : 0;

			if(ch == ' ' || ch == '\t')
			{
				while(i < lLen && (asLine[i] == ' ' || asLine[i] == '\t')) ++i;
				col = synDef;
			}
			else if(ch == '/' && nxt == '/')
			{
				i = lLen;
				col = synComment;
			}
			else if(ch == '/' && nxt == '*')
			{
				i += 2;
				bInBlock = true;
				col = synComment;
				while(i < lLen)
				{
					if(asLine[i] == '*' && i + 1 < lLen && asLine[i + 1] == '/')
					{
						i += 2;
						bInBlock = false;
						break;
					}
					++i;
				}
			}
			else if(ch == '"' || ch == '\'')
			{
				char quote = ch;
				++i;
				while(i < lLen)
				{
					if(asLine[i] == '\\' && i + 1 < lLen) { i += 2; continue; }
					if(asLine[i] == quote) { ++i; break; }
					++i;
				}
				col = synStr;
			}
			else if(std::isdigit((unsigned char)ch) || (ch == '.' && std::isdigit((unsigned char)nxt)))
			{
				++i;
				while(i < lLen && (std::isalnum((unsigned char)asLine[i]) || asLine[i] == '.')) ++i;
				col = synNum;
			}
			else if(IsIdentStart(ch))
			{
				++i;
				while(i < lLen && IsIdentChar(asLine[i])) ++i;
				tString sTok = asLine.substr(lStart, i - lStart);
				if(msetKeywords.count(sTok)) col = synKw;
				else if(msetTypes.count(sTok)) col = synType;
				else if(msetCallbacks.count(sTok)) col = synCb;
				else if(msetApiFuncs.count(sTok)) col = synApi;
				else col = synDef;
			}
			else
			{
				++i;
				col = synPunct;
			}
		}

		// Expand tabs tracking visual column so indentation aligns cleanly
		tWString wSeg;
		wSeg.reserve((i - lStart) + 4);
		bool bAllSpaces = true;
		for(size_t k = lStart; k < i; ++k)
		{
			unsigned char c = (unsigned char)asLine[k];
			if(c == '\t')
			{
				int lAdd = mlTabSpaces - (lVisCol % mlTabSpaces);
				for(int sp = 0; sp < lAdd; ++sp) wSeg.push_back(L' ');
				lVisCol += lAdd;
			}
			else if(c >= 32)
			{
				if(c != ' ') bAllSpaces = false;
				wSeg.push_back((wchar_t)c);
				lVisCol++;
			}
		}

		float fSegW = mpCodeFont->GetLength(vFontSize, wSeg.c_str());
		if(!bAllSpaces && fCurX + fSegW >= fViewportLeftX - 20.0f)
		{
			mpSet->DrawFont(wSeg, mpCodeFont, cVector3f(fCurX, afY, afZ), vFontSize, col, eFontAlign_Left);
		}
		fCurX += fSegW;
	}
}

//--------------------------------------------------------------------
// Find Bar Helpers
//--------------------------------------------------------------------

void cScriptEditorWindow::SetFindBarVisible(bool abVisible)
{
	mbFindVisible = abVisible;
	if(mpBtnFind) mpBtnFind->SetPressed(abVisible, false);
	UpdateLayout();

	if(abVisible)
	{
		// Pre-fill find box with single-line selection if any
		tString sSel = GetSelectedText();
		if(!sSel.empty() && sSel.find('\n') == tString::npos)
		{
			msFindQuery = sSel;
			mpTxtFind->SetText(cString::To16Char(sSel));
		}
		mpSet->SetFocusedWidget(mpTxtFind);
		mpTxtFind->SetSelectedText(0, -1);
		UpdateFindMatches();
	}
	else
	{
		FocusCodeCanvas();
	}
}

void cScriptEditorWindow::UpdateFindMatches()
{
	mvFindMatches.clear();
	mlCurrentFindMatch = -1;

	if(msFindQuery.empty())
	{
		if(mpLblFindCount) mpLblFindCount->SetText(_W(""));
		return;
	}

	tString sNeedle = ToLowerAscii(msFindQuery);
	for(int l = 0; l < (int)mvLines.size(); ++l)
	{
		tString sHay = ToLowerAscii(mvLines[l]);
		size_t pos = 0;
		while((pos = sHay.find(sNeedle, pos)) != tString::npos)
		{
			cScriptFindMatch m;
			m.mlLine = l;
			m.mlCol = (int)pos;
			m.mlLen = (int)sNeedle.size();
			mvFindMatches.push_back(m);
			pos += sNeedle.size();
		}
	}

	if(mvFindMatches.empty())
	{
		if(mpLblFindCount) mpLblFindCount->SetText(_W("No matches"));
	}
	else
	{
		// Pick first match at or after cursor
		mlCurrentFindMatch = 0;
		for(size_t i = 0; i < mvFindMatches.size(); ++i)
		{
			if(mvFindMatches[i].mlLine > mlCursorLine ||
				(mvFindMatches[i].mlLine == mlCursorLine && mvFindMatches[i].mlCol >= mlCursorCol))
			{
				mlCurrentFindMatch = (int)i;
				break;
			}
		}
		if(mpLblFindCount)
		{
			mpLblFindCount->SetText(cString::ToStringW(mlCurrentFindMatch + 1) + _W(" / ") + cString::ToStringW((int)mvFindMatches.size()));
		}
	}
}

void cScriptEditorWindow::JumpToFindMatch(int alDelta)
{
	if(mvFindMatches.empty()) return;

	int lCount = (int)mvFindMatches.size();
	mlCurrentFindMatch = (mlCurrentFindMatch + alDelta) % lCount;
	if(mlCurrentFindMatch < 0) mlCurrentFindMatch += lCount;

	const cScriptFindMatch& m = mvFindMatches[mlCurrentFindMatch];
	mlAnchorLine = m.mlLine;
	mlAnchorCol = m.mlCol;
	mlCursorLine = m.mlLine;
	mlCursorCol = m.mlCol + m.mlLen;
	mbHasSelection = true;

	if(mpLblFindCount)
	{
		mpLblFindCount->SetText(cString::ToStringW(mlCurrentFindMatch + 1) + _W(" / ") + cString::ToStringW(lCount));
	}

	EnsureCursorVisible();
	UpdateHeaderAndStatus();
}

//--------------------------------------------------------------------
// Sidebar Helpers
//--------------------------------------------------------------------

void cScriptEditorWindow::SetSidebarTab(int alTab)
{
	mlSidebarTab = alTab;
	mpBtnTabMapObjs->SetPressed(alTab == 0, false);
	mpBtnTabApi->SetPressed(alTab == 1, false);
	mpMapObjsPanel->SetVisible(alTab == 0);
	mpApiPanel->SetVisible(alTab == 1);
	if(alTab == 0) RefreshMapObjects();
}

void cScriptEditorWindow::PopulateMapObjectList()
{
	if(mpLstMapObjects == NULL) return;

	mpLstMapObjects->ClearItems();
	mvFilteredMapObjectNames.clear();

	tString sCatFilter = "All";
	if(mpCmbMapCategory && mpCmbMapCategory->GetSelectedItem() >= 0)
		sCatFilter = cString::To8Char(mpCmbMapCategory->GetItemText(mpCmbMapCategory->GetSelectedItem()));

	tString sSearch = mpTxtMapSearch ? ToLowerAscii(cString::To8Char(mpTxtMapSearch->GetText())) : "";

	for(size_t i = 0; i < mvAllMapObjects.size(); ++i)
	{
		const cScriptMapObjectEntry& e = mvAllMapObjects[i];
		if(sCatFilter != "All" && e.msCategory != sCatFilter)
			continue;
		if(!sSearch.empty() && ToLowerAscii(e.msName).find(sSearch) == tString::npos)
			continue;

		tString sTag = "[" + e.msCategory.substr(0, 3) + "] " + e.msName;
		mpLstMapObjects->AddItem(cString::To16Char(sTag));
		mvFilteredMapObjectNames.push_back(e.msName);
	}

	if(mvFilteredMapObjectNames.empty())
	{
		if(mvAllMapObjects.empty())
			mpLblMapHint->SetText(_W("Open a .map in Level Editor to list objects"));
		else
			mpLblMapHint->SetText(_W("No matching map objects"));
	}
	else
	{
		mpLblMapHint->SetText(cString::ToStringW((int)mvFilteredMapObjectNames.size()) + _W(" objects (double-click to insert)"));
	}
}

void cScriptEditorWindow::PopulateApiList()
{
	if(mpLstApiFuncs == NULL) return;

	mpLstApiFuncs->ClearItems();
	mvFilteredApiIndices.clear();

	tString sSearch = mpTxtApiSearch ? ToLowerAscii(cString::To8Char(mpTxtApiSearch->GetText())) : "";

	for(int i = 0; i < glToolhubScriptFuncCount; ++i)
	{
		if(!sSearch.empty())
		{
			tString sDeclLow = ToLowerAscii(gvToolhubScriptFuncs[i].mpDecl);
			if(sDeclLow.find(sSearch) == tString::npos)
				continue;
		}
		mpLstApiFuncs->AddItem(cString::To16Char(gvToolhubScriptFuncs[i].mpName));
		mvFilteredApiIndices.push_back(i);
	}

	if(!mvFilteredApiIndices.empty())
		mpLstApiFuncs->SetSelectedItem(0, false, false);
	UpdateApiPreview();
}

void cScriptEditorWindow::UpdateApiPreview()
{
	if(mpLstApiFuncs == NULL || mpLblApiPreview == NULL) return;
	int lSel = mpLstApiFuncs->GetSelectedItem();
	if(lSel >= 0 && lSel < (int)mvFilteredApiIndices.size())
	{
		int lIdx = mvFilteredApiIndices[lSel];
		mpLblApiPreview->SetText(cString::To16Char(gvToolhubScriptFuncs[lIdx].mpDecl));
	}
	else
	{
		mpLblApiPreview->SetText(_W("Select a function to preview signature"));
	}
}

tString cScriptEditorWindow::BuildFunctionCallSnippet(const char* apDecl) const
{
	tString sDecl = apDecl ? apDecl : "";
	size_t lOpen = sDecl.find('(');
	size_t lClose = sDecl.rfind(')');
	if(lOpen == tString::npos || lClose == tString::npos || lClose < lOpen)
		return sDecl;

	// Extract function name (word right before '(')
	size_t lNameEnd = lOpen;
	while(lNameEnd > 0 && sDecl[lNameEnd - 1] == ' ') --lNameEnd;
	size_t lNameStart = lNameEnd;
	while(lNameStart > 0 && IsIdentChar(sDecl[lNameStart - 1])) --lNameStart;
	tString sName = sDecl.substr(lNameStart, lNameEnd - lNameStart);

	tString sParams = sDecl.substr(lOpen + 1, lClose - lOpen - 1);
	tString sOut = sName + "(";

	// Split comma-separated params into clean placeholder values
	size_t lPos = 0;
	bool bFirstArg = true;
	while(lPos < sParams.size())
	{
		size_t lComma = sParams.find(',', lPos);
		tString sParam = (lComma == tString::npos) ? sParams.substr(lPos) : sParams.substr(lPos, lComma - lPos);

		// Trim whitespace
		size_t a = sParam.find_first_not_of(" \t");
		size_t b = sParam.find_last_not_of(" \t");
		if(a != tString::npos && b != tString::npos)
		{
			sParam = sParam.substr(a, b - a + 1);
			if(!sParam.empty())
			{
				if(!bFirstArg) sOut += ", ";
				bFirstArg = false;

				tString sLow = ToLowerAscii(sParam);
				if(sLow.find("string") == 0)
					sOut += "\"\"";
				else if(sLow.find("bool") == 0)
					sOut += "true";
				else if(sLow.find("float") == 0)
					sOut += "1.0f";
				else if(sLow.find("int") == 0)
					sOut += "0";
				else
					sOut += sParam;
			}
		}

		if(lComma == tString::npos) break;
		lPos = lComma + 1;
	}

	sOut += ");";
	return sOut;
}

//--------------------------------------------------------------------
// OS Clipboard (SDL2)
//--------------------------------------------------------------------

void cScriptEditorWindow::CopyToClipboard(const tString& asText)
{
#if USE_SDL2
	SDL_SetClipboardText(asText.c_str());
#endif
}

tString cScriptEditorWindow::PasteFromClipboard()
{
#if USE_SDL2
	char* pText = SDL_GetClipboardText();
	if(pText)
	{
		tString sRes(pText);
		SDL_free(pText);
		return sRes;
	}
#endif
	return "";
}

//--------------------------------------------------------------------
// File Pickers & Unsaved Confirmation
//--------------------------------------------------------------------

void cScriptEditorWindow::OpenFilePicker()
{
	mvPickerLoadFiles.clear();
	tWStringList lstFilters;
	lstFilters.push_back(_W("*.hps"));
	lstFilters.push_back(_W("*.txt"));
	mpEditor->ShowLoadFilePicker(mvPickerLoadFiles, msLastScriptDir, this, kGuiCallback(OpenFilePicker_Callback), _W("HPL2 Scripts"), lstFilters);
}

void cScriptEditorWindow::SaveFilePicker()
{
	msPickerSaveFile = msFilePath.empty() ? _W("untitled.hps") : cString::GetFileNameW(msFilePath);
	tWString sStartDir = msFilePath.empty() ? msLastScriptDir : cString::GetFilePathW(msFilePath);
	mpSet->CreatePopUpSaveFilePicker(msPickerSaveFile, _W("HPL2 Scripts"), _W("*.hps"), sStartDir, false, this, kGuiCallback(SaveFilePicker_Callback));
}

void cScriptEditorWindow::ExecutePendingAction()
{
	ePendingAction act = mPendingAction;
	tWString sMap = msPendingMapPath;
	mPendingAction = ePendingAction_None;
	msPendingMapPath.clear();

	if(act == ePendingAction_New)
	{
		NewFromTemplate();
	}
	else if(act == ePendingAction_Open)
	{
		OpenFilePicker();
	}
	else if(act == ePendingAction_SyncMap)
	{
		mbModified = false;
		SyncWithMapFile(sMap, false);
	}
}

//--------------------------------------------------------------------
// Callbacks - Code Canvas & Scrollbars
//--------------------------------------------------------------------

bool cScriptEditorWindow::Canvas_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	DrawCodeCanvas();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, Canvas_OnDraw);

bool cScriptEditorWindow::Canvas_MouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal & eGuiMouseButton_WheelUp)
	{
		bool bShift = (mpEditor->GetEngine()->GetInput()->GetKeyboard()->GetModifier() & eKeyModifier_Shift) != 0;
		if(bShift)
			mfScrollX = cMath::Max(0.0f, mfScrollX - 48.0f);
		else
			mlScrollLine = cMath::Max(0, mlScrollLine - 3);
		UpdateScrollbars();
		return true;
	}
	if(aData.mlVal & eGuiMouseButton_WheelDown)
	{
		bool bShift = (mpEditor->GetEngine()->GetInput()->GetKeyboard()->GetModifier() & eKeyModifier_Shift) != 0;
		if(bShift)
			mfScrollX += 48.0f;
		else
			mlScrollLine += 3;
		UpdateScrollbars();
		return true;
	}

	if(aData.mlVal & eGuiMouseButton_Left)
	{
		FocusCodeCanvas();
		bool bShift = (mpEditor->GetEngine()->GetInput()->GetKeyboard()->GetModifier() & eKeyModifier_Shift) != 0;
		StartSelectionIfNeeded(bShift);
		ScreenPosToCursor(aData.mvPos, mlCursorLine, mlCursorCol);
		if(!bShift)
		{
			mlAnchorLine = mlCursorLine;
			mlAnchorCol = mlCursorCol;
			mbHasSelection = false;
		}
		mbMouseDragging = true;
		EnsureCursorVisible();
		UpdateHeaderAndStatus();
		return true;
	}

	return false;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, Canvas_MouseDown);

bool cScriptEditorWindow::Canvas_MouseMove(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpSet) mpSet->SetSystemCursorOverride((int)iLowLevelGraphics::eSystemCursor_IBeam);
	if(!mbMouseDragging) return false;
	if((aData.mlVal & eGuiMouseButton_Left) == 0)
	{
		mbMouseDragging = false;
		return false;
	}

	int lLine = 0, lCol = 0;
	ScreenPosToCursor(aData.mvPos, lLine, lCol);
	mlCursorLine = lLine;
	mlCursorCol = lCol;
	mbHasSelection = (mlCursorLine != mlAnchorLine || mlCursorCol != mlAnchorCol);
	EnsureCursorVisible();
	UpdateHeaderAndStatus();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, Canvas_MouseMove);

bool cScriptEditorWindow::Canvas_MouseUp(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal & eGuiMouseButton_Left)
	{
		mbMouseDragging = false;
		return true;
	}
	return false;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, Canvas_MouseUp);

bool cScriptEditorWindow::Canvas_MouseDoubleClick(iWidget* apWidget, const cGuiMessageData& aData)
{
	if((aData.mlVal & eGuiMouseButton_Left) == 0) return false;

	FocusCodeCanvas();
	ScreenPosToCursor(aData.mvPos, mlCursorLine, mlCursorCol);
	const tString& s = mvLines[mlCursorLine];
	if(s.empty()) return true;

	int lPos = cMath::Clamp(mlCursorCol, 0, (int)s.size() - 1);
	if(IsIdentChar(s[lPos]))
	{
		int lStart = lPos;
		int lEnd = lPos + 1;
		while(lStart > 0 && IsIdentChar(s[lStart - 1])) --lStart;
		while(lEnd < (int)s.size() && IsIdentChar(s[lEnd])) ++lEnd;
		mlAnchorLine = mlCursorLine;
		mlAnchorCol = lStart;
		mlCursorCol = lEnd;
		mbHasSelection = true;
	}
	mbMouseDragging = false;
	UpdateHeaderAndStatus();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, Canvas_MouseDoubleClick);

bool cScriptEditorWindow::Canvas_KeyPress(iWidget* apWidget, const cGuiMessageData& aData)
{
	iWidget* pFoc = mpSet ? mpSet->GetFocusedWidget() : NULL;
	if(pFoc && pFoc != apWidget && pFoc->GetType() == eWidgetType_TextBox)
		return false;

	eKey key = aData.mKeyPress.mKey;
	int mod = aData.mKeyPress.mlModifier;
	int unicode = aData.mKeyPress.mlUnicode;

	bool bCtrl  = (mod & eKeyModifier_Ctrl) != 0;
	bool bShift = (mod & eKeyModifier_Shift) != 0;
	bool bAlt   = (mod & eKeyModifier_Alt) != 0;

	// Let global Toolhub Ctrl+1..7 tab switching pass through cleanly
	if(bCtrl && !bAlt && (key == eKey_1 || key == eKey_2 || key == eKey_3 || key == eKey_4 || key == eKey_5 || key == eKey_6 || key == eKey_7))
		return false;

	mfCaretBlinkTimer = 0.0f;
	mbCaretVisible = true;

	// F3 / Shift+F3 = Find Next / Prev
	if(key == eKey_F3)
	{
		if(bShift) JumpToFindMatch(-1);
		else JumpToFindMatch(1);
		return true;
	}

	// F7 = Check Script
	if(key == eKey_F7)
	{
		CheckScript();
		return true;
	}

	// Escape = close find bar or clear selection
	if(key == eKey_Escape)
	{
		if(mbFindVisible) SetFindBarVisible(false);
		else ClearSelection();
		return true;
	}

	// Ctrl shortcuts
	if(bCtrl && !bAlt)
	{
		if(key == eKey_S)
		{
			if(bShift) SaveFilePicker();
			else TriggerSave();
			return true;
		}
		if(key == eKey_O)
		{
			BtnOpen_Pressed(NULL, cGuiMessageData());
			return true;
		}
		if(key == eKey_F)
		{
			SetFindBarVisible(true);
			return true;
		}
		if(key == eKey_A)
		{
			mlAnchorLine = 0;
			mlAnchorCol = 0;
			mlCursorLine = (int)mvLines.size() - 1;
			mlCursorCol = (int)mvLines[mlCursorLine].size();
			mbHasSelection = true;
			UpdateHeaderAndStatus();
			return true;
		}
		if(key == eKey_C)
		{
			tString sSel = GetSelectedText();
			if(sSel.empty()) sSel = mvLines[mlCursorLine] + "\n";
			CopyToClipboard(sSel);
			return true;
		}
		if(key == eKey_X)
		{
			tString sSel = GetSelectedText();
			if(!sSel.empty())
			{
				CopyToClipboard(sSel);
				PushUndoState();
				DeleteSelection();
				mbModified = true;
				mlErrorLine = -1;
				UpdateFindMatches();
				EnsureCursorVisible();
				UpdateHeaderAndStatus();
			}
			return true;
		}
		if(key == eKey_V)
		{
			tString sClip = PasteFromClipboard();
			if(!sClip.empty())
				InsertTextAtCursor(sClip, true);
			return true;
		}
		if(key == eKey_Z)
		{
			if(bShift) Redo();
			else Undo();
			return true;
		}
		if(key == eKey_Y)
		{
			Redo();
			return true;
		}
		if(key == eKey_Slash || key == eKey_KP_Divide)
		{
			ToggleLineComment();
			return true;
		}
		if(key == eKey_Plus || key == eKey_Equals || key == eKey_KP_Plus)
		{
			BtnFontLarger_Pressed(NULL, cGuiMessageData());
			return true;
		}
		if(key == eKey_Minus || key == eKey_KP_Minus)
		{
			BtnFontSmaller_Pressed(NULL, cGuiMessageData());
			return true;
		}
	}

	// Navigation keys
	switch(key)
	{
	case eKey_Left:
		MoveCursorLeft(bShift, bCtrl);
		EnsureCursorVisible();
		UpdateHeaderAndStatus();
		return true;
	case eKey_Right:
		MoveCursorRight(bShift, bCtrl);
		EnsureCursorVisible();
		UpdateHeaderAndStatus();
		return true;
	case eKey_Up:
		MoveCursorUp(bShift);
		EnsureCursorVisible();
		UpdateHeaderAndStatus();
		return true;
	case eKey_Down:
		MoveCursorDown(bShift);
		EnsureCursorVisible();
		UpdateHeaderAndStatus();
		return true;
	case eKey_Home:
		StartSelectionIfNeeded(bShift);
		if(bCtrl)
		{
			mlCursorLine = 0;
			mlCursorCol = 0;
		}
		else
		{
			// Smart Home: toggle between first non-whitespace char and col 0
			size_t p = mvLines[mlCursorLine].find_first_not_of(" \t");
			int lFirstNonWs = (p == tString::npos) ? 0 : (int)p;
			mlCursorCol = (mlCursorCol == lFirstNonWs) ? 0 : lFirstNonWs;
		}
		if(!bShift) ClearSelection();
		EnsureCursorVisible();
		UpdateHeaderAndStatus();
		return true;
	case eKey_End:
		StartSelectionIfNeeded(bShift);
		if(bCtrl)
		{
			mlCursorLine = (int)mvLines.size() - 1;
			mlCursorCol = (int)mvLines[mlCursorLine].size();
		}
		else
		{
			mlCursorCol = (int)mvLines[mlCursorLine].size();
		}
		if(!bShift) ClearSelection();
		EnsureCursorVisible();
		UpdateHeaderAndStatus();
		return true;
	case eKey_PageUp:
	{
		StartSelectionIfNeeded(bShift);
		int lPage = cMath::Max(1, (int)(mpCodeCanvas->GetSize().y / GetLineHeight()) - 2);
		mlCursorLine = cMath::Max(0, mlCursorLine - lPage);
		ClampCursor();
		if(!bShift) ClearSelection();
		EnsureCursorVisible();
		UpdateHeaderAndStatus();
		return true;
	}
	case eKey_PageDown:
	{
		StartSelectionIfNeeded(bShift);
		int lPage = cMath::Max(1, (int)(mpCodeCanvas->GetSize().y / GetLineHeight()) - 2);
		mlCursorLine = cMath::Min((int)mvLines.size() - 1, mlCursorLine + lPage);
		ClampCursor();
		if(!bShift) ClearSelection();
		EnsureCursorVisible();
		UpdateHeaderAndStatus();
		return true;
	}
	case eKey_Tab:
		IndentSelectionOrLine(bShift);
		return true;
	case eKey_Return:
	case eKey_KP_Enter:
	{
		PushUndoState();
		DeleteSelection();
		// Smart auto-indent: keep current leading whitespace, add extra tab after '{'
		const tString& sCur = mvLines[mlCursorLine];
		tString sIndent;
		for(int i = 0; i < mlCursorCol && i < (int)sCur.size(); ++i)
		{
			if(sCur[i] == ' ' || sCur[i] == '\t') sIndent.push_back(sCur[i]);
			else break;
		}
		int lCheck = mlCursorCol - 1;
		while(lCheck >= 0 && (sCur[lCheck] == ' ' || sCur[lCheck] == '\t')) --lCheck;
		if(lCheck >= 0 && sCur[lCheck] == '{')
			sIndent.push_back('\t');

		InsertTextRaw("\n" + sIndent);
		mbModified = true;
		mlErrorLine = -1;
		UpdateFindMatches();
		EnsureCursorVisible();
		UpdateHeaderAndStatus();
		return true;
	}
	case eKey_BackSpace:
	{
		int lSL, lSC, lEL, lEC;
		bool bHasSel = GetOrderedSelection(lSL, lSC, lEL, lEC);
		if(!bHasSel && mlCursorLine == 0 && mlCursorCol == 0)
			return true;

		PushUndoState();
		if(bHasSel)
		{
			DeleteSelection();
		}
		else if(mlCursorCol > 0)
		{
			mvLines[mlCursorLine].erase((size_t)(mlCursorCol - 1), 1);
			mlCursorCol--;
		}
		else if(mlCursorLine > 0)
		{
			int lPrevLen = (int)mvLines[mlCursorLine - 1].size();
			mvLines[mlCursorLine - 1] += mvLines[mlCursorLine];
			mvLines.erase(mvLines.begin() + mlCursorLine);
			mlCursorLine--;
			mlCursorCol = lPrevLen;
		}
		mbModified = true;
		mlErrorLine = -1;
		UpdateFindMatches();
		EnsureCursorVisible();
		UpdateHeaderAndStatus();
		return true;
	}
	case eKey_Delete:
	{
		int lSL, lSC, lEL, lEC;
		bool bHasSel = GetOrderedSelection(lSL, lSC, lEL, lEC);
		if(!bHasSel && mlCursorLine + 1 >= (int)mvLines.size() && mlCursorCol >= (int)mvLines[mlCursorLine].size())
			return true;

		PushUndoState();
		if(bHasSel)
		{
			DeleteSelection();
		}
		else if(mlCursorCol < (int)mvLines[mlCursorLine].size())
		{
			mvLines[mlCursorLine].erase((size_t)mlCursorCol, 1);
		}
		else if(mlCursorLine + 1 < (int)mvLines.size())
		{
			mvLines[mlCursorLine] += mvLines[mlCursorLine + 1];
			mvLines.erase(mvLines.begin() + mlCursorLine + 1);
		}
		mbModified = true;
		mlErrorLine = -1;
		UpdateFindMatches();
		EnsureCursorVisible();
		UpdateHeaderAndStatus();
		return true;
	}
	default:
		break;
	}

	// Printable ASCII input (also allow Windows AltGr which sets Ctrl+Alt with key == eKey_None)
	bool bTextInputEvent = (key == eKey_None) || (!bCtrl && !bAlt) || (bCtrl && bAlt);
	if(bTextInputEvent && unicode >= 32 && unicode <= 126)
	{
		tString sCh(1, (char)unicode);
		// Auto-outdent closing brace '}' on an indented-only line
		if(unicode == '}' && !mbHasSelection && mlCursorCol > 0)
		{
			const tString& sCur = mvLines[mlCursorLine];
			bool bOnlyWsBefore = true;
			for(int i = 0; i < mlCursorCol; ++i)
			{
				if(sCur[i] != ' ' && sCur[i] != '\t') { bOnlyWsBefore = false; break; }
			}
			if(bOnlyWsBefore)
			{
				PushUndoState();
				if(mvLines[mlCursorLine][mlCursorCol - 1] == '\t')
				{
					mvLines[mlCursorLine].erase((size_t)(mlCursorCol - 1), 1);
					mlCursorCol--;
				}
				InsertTextRaw("}");
				mbModified = true;
				mlErrorLine = -1;
				UpdateFindMatches();
				EnsureCursorVisible();
				UpdateHeaderAndStatus();
				return true;
			}
		}

		InsertTextAtCursor(sCh, true);
		return true;
	}

	return false;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, Canvas_KeyPress);

bool cScriptEditorWindow::VSlider_Move(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbUpdatingSliders) return true;
	mlScrollLine = mpVSlider->GetValue();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, VSlider_Move);

bool cScriptEditorWindow::HSlider_Move(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbUpdatingSliders) return true;
	mfScrollX = (float)mpHSlider->GetValue();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, HSlider_Move);

//--------------------------------------------------------------------
// Callbacks - Top Toolbar
//--------------------------------------------------------------------

bool cScriptEditorWindow::BtnNew_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbModified)
	{
		mPendingAction = ePendingAction_New;
		mpEditor->ShowMessageBox(
			_W("Unsaved Script Changes"),
			_W("Create a new script and discard unsaved changes?"),
			_W("Discard"), _W("Cancel"),
			this, kGuiCallback(UnsavedConfirm_Callback));
	}
	else
	{
		NewFromTemplate();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, BtnNew_Pressed);

bool cScriptEditorWindow::BtnOpen_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbModified)
	{
		mPendingAction = ePendingAction_Open;
		mpEditor->ShowMessageBox(
			_W("Unsaved Script Changes"),
			_W("Open another script and discard unsaved changes?"),
			_W("Discard"), _W("Cancel"),
			this, kGuiCallback(UnsavedConfirm_Callback));
	}
	else
	{
		OpenFilePicker();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, BtnOpen_Pressed);

bool cScriptEditorWindow::TriggerSave()
{
	bool bSaved = false;
	if(msFilePath.empty()) SaveFilePicker();
	else bSaved = SaveToFile(msFilePath);

	if(bSaved && mpEventWorkspace)
		mpEventWorkspace->PushSubtitlesToLangEditor(true, false);

	if(mpEventWorkspace && mpEventWorkspace->IsVisible())
		mpEventWorkspace->FocusTimeline();
	else if(mpNodeWorkspace && mpNodeWorkspace->IsVisible())
		mpNodeWorkspace->FocusCanvas();
	else if(mViewMode == eScriptViewMode_RawHps)
		FocusCodeCanvas();
	return bSaved;
}

bool cScriptEditorWindow::BtnSave_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	TriggerSave();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, BtnSave_Pressed);

bool cScriptEditorWindow::BtnSaveAs_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	SaveFilePicker();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, BtnSaveAs_Pressed);

bool cScriptEditorWindow::BtnSyncMap_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(!msLinkedMapPath.empty())
	{
		SyncWithMapFile(msLinkedMapPath, true);
	}
	else
	{
		RefreshMapObjects();
		SetStatus(_W("Open or save a .map in Level Editor to auto-link its .hps script"), kStatusWarn);
	}
	FocusCodeCanvas();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, BtnSyncMap_Pressed);

bool cScriptEditorWindow::BtnCheck_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	CheckScript();
	FocusCodeCanvas();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, BtnCheck_Pressed);

bool cScriptEditorWindow::BtnFind_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	SetFindBarVisible(!mbFindVisible);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, BtnFind_Pressed);

bool cScriptEditorWindow::BtnFontSmaller_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	mfFontSize = cMath::Max(11.0f, mfFontSize - 1.0f);
	UpdateScrollbars();
	FocusCodeCanvas();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, BtnFontSmaller_Pressed);

bool cScriptEditorWindow::BtnFontLarger_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	mfFontSize = cMath::Min(22.0f, mfFontSize + 1.0f);
	UpdateScrollbars();
	FocusCodeCanvas();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, BtnFontLarger_Pressed);

//--------------------------------------------------------------------
// Callbacks - Find Bar
//--------------------------------------------------------------------

bool cScriptEditorWindow::FindInput_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	msFindQuery = cString::To8Char(mpTxtFind->GetText());
	UpdateFindMatches();
	if(!mvFindMatches.empty())
		JumpToFindMatch(0);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, FindInput_Changed);

bool cScriptEditorWindow::FindInput_Enter(iWidget* apWidget, const cGuiMessageData& aData)
{
	JumpToFindMatch(1);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, FindInput_Enter);

bool cScriptEditorWindow::FindInput_KeyPress(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mKeyPress.mKey == eKey_Escape)
	{
		SetFindBarVisible(false);
		return true;
	}
	return false;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, FindInput_KeyPress);

bool cScriptEditorWindow::BtnFindPrev_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	JumpToFindMatch(-1);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, BtnFindPrev_Pressed);

bool cScriptEditorWindow::BtnFindNext_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	JumpToFindMatch(1);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, BtnFindNext_Pressed);

bool cScriptEditorWindow::BtnFindClose_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	SetFindBarVisible(false);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, BtnFindClose_Pressed);

//--------------------------------------------------------------------
// Callbacks - Sidebar
//--------------------------------------------------------------------

bool cScriptEditorWindow::SidebarTab_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	SetSidebarTab(apWidget->GetUserValue());
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, SidebarTab_Pressed);

bool cScriptEditorWindow::MapRefresh_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	RefreshMapObjects();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, MapRefresh_Pressed);

bool cScriptEditorWindow::MapFilter_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	PopulateMapObjectList();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, MapFilter_Changed);

bool cScriptEditorWindow::MapList_DoubleClick(iWidget* apWidget, const cGuiMessageData& aData)
{
	return MapInsert_Pressed(apWidget, aData);
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, MapList_DoubleClick);

bool cScriptEditorWindow::MapInsert_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	int lSel = mpLstMapObjects->GetSelectedItem();
	if(lSel >= 0 && lSel < (int)mvFilteredMapObjectNames.size())
	{
		InsertTextAtCursor("\"" + mvFilteredMapObjectNames[lSel] + "\"", true);
		FocusCodeCanvas();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, MapInsert_Pressed);

bool cScriptEditorWindow::ApiSearch_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	PopulateApiList();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, ApiSearch_Changed);

bool cScriptEditorWindow::ApiList_SelectionChange(iWidget* apWidget, const cGuiMessageData& aData)
{
	UpdateApiPreview();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, ApiList_SelectionChange);

bool cScriptEditorWindow::ApiList_DoubleClick(iWidget* apWidget, const cGuiMessageData& aData)
{
	return ApiInsert_Pressed(apWidget, aData);
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, ApiList_DoubleClick);

bool cScriptEditorWindow::ApiInsert_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	int lSel = mpLstApiFuncs->GetSelectedItem();
	if(lSel >= 0 && lSel < (int)mvFilteredApiIndices.size())
	{
		int lIdx = mvFilteredApiIndices[lSel];
		tString sSnippet = BuildFunctionCallSnippet(gvToolhubScriptFuncs[lIdx].mpDecl);
		InsertTextAtCursor(sSnippet, true);
		FocusCodeCanvas();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, ApiInsert_Pressed);

bool cScriptEditorWindow::Snippet_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	int lIdx = apWidget->GetUserValue();
	if(lIdx >= 0 && lIdx < 4)
	{
		tString sBody = gsSnippetBodies[lIdx];
		// Add leading newline if cursor is not on an empty line
		if(!mvLines[mlCursorLine].empty())
			sBody = "\n" + sBody;
		InsertTextAtCursor(sBody, true);
		FocusCodeCanvas();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, Snippet_Pressed);

//--------------------------------------------------------------------
// Callbacks - Status Bar & Pickers
//--------------------------------------------------------------------

bool cScriptEditorWindow::StatusBar_MouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mlErrorLine >= 0 && mlErrorLine < (int)mvLines.size())
	{
		if(mViewMode != eScriptViewMode_RawHps)
			SetViewMode(eScriptViewMode_RawHps);
		mlCursorLine = mlErrorLine;
		mlCursorCol = cMath::Clamp(mlErrorCol, 0, (int)mvLines[mlCursorLine].size());
		ClearSelection();
		EnsureCursorVisible();
		UpdateHeaderAndStatus();
		FocusCodeCanvas();
		return true;
	}
	return false;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, StatusBar_MouseDown);

bool cScriptEditorWindow::OpenFilePicker_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal == 1 && !mvPickerLoadFiles.empty())
	{
		LoadFromFile(mvPickerLoadFiles.front());
	}
	FocusCodeCanvas();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, OpenFilePicker_Callback);

bool cScriptEditorWindow::SaveFilePicker_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal == 1 && !msPickerSaveFile.empty())
	{
		SaveToFile(msPickerSaveFile);
	}
	FocusCodeCanvas();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, SaveFilePicker_Callback);

bool cScriptEditorWindow::UnsavedConfirm_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal == 0)
	{
		ExecutePendingAction();
	}
	else
	{
		mPendingAction = ePendingAction_None;
		msPendingMapPath.clear();
		FocusCodeCanvas();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, UnsavedConfirm_Callback);

//--------------------------------------------------------------------
// Visual Nodes | Event Creator | Raw HPS Segmented Mode Switch
//--------------------------------------------------------------------

void cScriptEditorWindow::SyncEventNamesToNodes()
{
	if(mpNodeWorkspace == NULL) return;
	std::vector<tString> vNames;
	if(mpEventWorkspace)
	{
		const std::vector<cScriptEventSequence>& vSeqs = mpEventWorkspace->GetProject().GetSequences();
		for(size_t i = 0; i < vSeqs.size(); ++i)
			vNames.push_back(vSeqs[i].msName);
	}
	mpNodeWorkspace->SetEventSequenceNames(vNames);
}

void cScriptEditorWindow::StopEventPlayback()
{
	if(mpEventWorkspace)
	{
		mpEventWorkspace->StopPlayback();
		mpEventWorkspace->DeactivateLive3DPreview();
	}
}

bool cScriptEditorWindow::BtnJumpSection_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == NULL || mvLines.empty()) return true;
	int lMode = apWidget->GetUserValue();
	int lTarget = 0;

	if(lMode == 0) // Manual code at top (jump to OnStart or line 0)
	{
		lTarget = 0;
		for(int i = 0; i < (int)mvLines.size(); ++i)
		{
			if(mvLines[i].find("TOOLHUB_NODES_CODE_BEGIN") != tString::npos ||
			   mvLines[i].find("TOOLHUB_EVENTS_BEGIN") != tString::npos)
				break;
			if(mvLines[i].find("void OnStart()") != tString::npos)
			{
				lTarget = i;
				break;
			}
		}
		mlCursorLine = lTarget;
		mlCursorCol = 0;
		ClearSelection();
		mlScrollLine = cMath::Max(0, lTarget - 2);
		EnsureCursorVisible();
		UpdateScrollbars();
		UpdateHeaderAndStatus();
		FocusCodeCanvas();
		SetStatus(_W("Jumped to Manual Script section (line ") + cString::ToStringW(lTarget + 1) + _W(")"), kStatusOk);
	}
	else if(lMode == 1) // Visual Nodes region
	{
		int lFound = -1;
		for(int i = 0; i < (int)mvLines.size(); ++i)
		{
			if(mvLines[i].find("TOOLHUB_NODES_CODE_BEGIN") != tString::npos ||
			   mvLines[i].find("@TOOLHUB_NODES_BEGIN") != tString::npos)
			{
				lFound = i;
				break;
			}
		}
		if(lFound >= 0)
		{
			mlCursorLine = lFound;
			mlCursorCol = 0;
			ClearSelection();
			mlScrollLine = cMath::Max(0, lFound - 2);
			EnsureCursorVisible();
			UpdateScrollbars();
			UpdateHeaderAndStatus();
			FocusCodeCanvas();
			SetStatus(_W("Jumped to Visual Nodes block (line ") + cString::ToStringW(lFound + 1) + _W(")"), kStatusOk);
		}
		else
			SetStatus(_W("No Visual Nodes block in this script yet"), kStatusWarn);
	}
	else if(lMode == 2) // Event Creator region
	{
		int lFound = -1;
		for(int i = 0; i < (int)mvLines.size(); ++i)
		{
			if(mvLines[i].find("TOOLHUB_EVENTS_BEGIN") != tString::npos)
			{
				lFound = i;
				break;
			}
		}
		if(lFound >= 0)
		{
			mlCursorLine = lFound;
			mlCursorCol = 0;
			ClearSelection();
			mlScrollLine = cMath::Max(0, lFound - 2);
			EnsureCursorVisible();
			UpdateScrollbars();
			UpdateHeaderAndStatus();
			FocusCodeCanvas();
			SetStatus(_W("Jumped to Event Creator block (line ") + cString::ToStringW(lFound + 1) + _W(")"), kStatusOk);
		}
		else
			SetStatus(_W("No Event Creator block in this script yet"), kStatusWarn);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, BtnJumpSection_Pressed);

bool cScriptEditorWindow::JumpToCodeSnippet(const tString& asNeedle)
{
	if(mViewMode != eScriptViewMode_RawHps)
		SetViewMode(eScriptViewMode_RawHps);

	// Take first non-empty trimmed line if multiline
	tString sNeedle;
	size_t lStartPos = 0;
	while(lStartPos < asNeedle.size())
	{
		size_t lNL = asNeedle.find('\n', lStartPos);
		tString sCand = (lNL == tString::npos) ? asNeedle.substr(lStartPos) : asNeedle.substr(lStartPos, lNL - lStartPos);
		while(!sCand.empty() && (sCand[0] == ' ' || sCand[0] == '\t' || sCand[0] == '\r'))
			sCand.erase(0, 1);
		while(!sCand.empty() && (sCand[sCand.size() - 1] == ' ' || sCand[sCand.size() - 1] == '\t' || sCand[sCand.size() - 1] == '\r'))
			sCand.erase(sCand.size() - 1);
		if(!sCand.empty()) { sNeedle = sCand; break; }
		if(lNL == tString::npos) break;
		lStartPos = lNL + 1;
	}

	if(sNeedle.empty())
	{
		FocusCodeCanvas();
		return false;
	}

	int lFoundLine = -1;
	int lFoundCol = 0;

	// Prefer searching inside TOOLHUB_NODES_CODE_BEGIN..END first so jumps land on generated node code
	int lNodesBegLine = -1, lNodesEndLine = -1;
	for(int i = 0; i < (int)mvLines.size(); ++i)
	{
		if(lNodesBegLine < 0 && mvLines[i].find("TOOLHUB_NODES_CODE_BEGIN") != tString::npos) lNodesBegLine = i;
		if(lNodesBegLine >= 0 && mvLines[i].find("TOOLHUB_NODES_CODE_END") != tString::npos) { lNodesEndLine = i; break; }
	}

	auto SearchRange = [&](int lStart, int lEnd)
	{
		bool bInMetaBlock = false;
		for(int i = lStart; i <= lEnd && i < (int)mvLines.size(); ++i)
		{
			if(mvLines[i].find("@TOOLHUB_NODES_BEGIN") != tString::npos ||
			   mvLines[i].find("@TOOLHUB_EVENTS_BEGIN") != tString::npos ||
			   mvLines[i].find("TOOLHUB_EVENTS_DATA_BEGIN") != tString::npos)
			{
				bInMetaBlock = true;
				continue;
			}
			if(bInMetaBlock)
			{
				if(mvLines[i].find("@TOOLHUB_NODES_END") != tString::npos ||
				   mvLines[i].find("@TOOLHUB_EVENTS_END") != tString::npos ||
				   mvLines[i].find("TOOLHUB_EVENTS_DATA_END") != tString::npos)
					bInMetaBlock = false;
				continue;
			}
			size_t pos = mvLines[i].find(sNeedle);
			if(pos != tString::npos)
			{
				lFoundLine = i;
				lFoundCol = (int)pos;
				return;
			}
		}
	};

	if(lNodesBegLine >= 0 && lNodesEndLine > lNodesBegLine)
		SearchRange(lNodesBegLine, lNodesEndLine);
	if(lFoundLine < 0 && !mvLines.empty())
		SearchRange(0, (int)mvLines.size() - 1);

	if(lFoundLine >= 0 && lFoundLine < (int)mvLines.size())
	{
		mlAnchorLine = lFoundLine;
		mlAnchorCol  = lFoundCol;
		mlCursorLine = lFoundLine;
		mlCursorCol  = cMath::Min((int)mvLines[lFoundLine].size(), lFoundCol + (int)sNeedle.size());
		mbHasSelection = true;
		EnsureCursorVisible();
		UpdateHeaderAndStatus();
		FocusCodeCanvas();
		return true;
	}

	FocusCodeCanvas();
	return false;
}

void cScriptEditorWindow::SetViewMode(eScriptViewMode aMode)
{
	if(mViewMode == aMode) return;

	if(mViewMode == eScriptViewMode_EventCreator && mpEventWorkspace)
		mpEventWorkspace->StopPlayback();

	tString sDoc = GetFullDocumentText();

	auto SyncEventWorkspaceFromDoc = [&]()
	{
		if(mpEventWorkspace == NULL) return;
		if(cScriptEventProject::HasEmbeddedEvents(sDoc))
		{
			tString sCurMeta = mpEventWorkspace->GetProject().SerializeMetadataBlock();
			if(mpEventWorkspace->GetProject().IsEmpty() || sDoc.find(sCurMeta) == tString::npos)
			{
				if(mpEventWorkspace->GetProject().DeserializeFromHpsText(sDoc))
					mpEventWorkspace->RefreshAfterProjectLoad();
			}
		}
		else if(!mpEventWorkspace->GetProject().IsEmpty())
		{
			mpEventWorkspace->GetProject().Clear();
			mpEventWorkspace->RefreshAfterProjectLoad();
		}
	};

	if(aMode == eScriptViewMode_Nodes)
	{
		// Keep Event Creator in sync too so Raw HPS edits aren't overwritten if user edits Nodes next!
		SyncEventWorkspaceFromDoc();

		// Sync embedded node graph only if metadata changed in Raw HPS
		if(mpNodeWorkspace)
		{
			if(cScriptNodeGraph::HasEmbeddedGraph(sDoc))
			{
				tString sCurMeta = mpNodeWorkspace->GetGraph().SerializeMetadataBlock();
				if(mpNodeWorkspace->GetGraph().IsEmpty() || sDoc.find(sCurMeta) == tString::npos)
				{
					if(mpNodeWorkspace->GetGraph().DeserializeFromHpsText(sDoc))
						mpNodeWorkspace->RefreshAfterGraphLoad();
				}
			}
			else if(!mpNodeWorkspace->GetGraph().IsEmpty())
			{
				mpNodeWorkspace->GetGraph().Clear();
				mpNodeWorkspace->RefreshAfterGraphLoad();
			}
		}
		SyncEventNamesToNodes();
		mViewMode = eScriptViewMode_Nodes;
		SetFindBarVisible(false);
		UpdateLayout();
		FocusCodeCanvas();
		if(mpNodeWorkspace && mpNodeWorkspace->GetGraph().IsEmpty())
			SetStatus(_W("Node Mode - press Shift+A, drag from left list, or spawn a Preset Chain!"), cToolhubTheme::GetActivePalette().mAccent);
		else if(mpNodeWorkspace)
			SetStatus(_W("Node Mode - ") + cString::ToStringW((int)mpNodeWorkspace->GetGraph().GetNodes().size()) + _W(" nodes loaded"), cToolhubTheme::GetActivePalette().mAccent);
	}
	else if(aMode == eScriptViewMode_EventCreator)
	{
		// Sync embedded Event Creator data if edited/added in Raw HPS
		SyncEventWorkspaceFromDoc();
		mViewMode = eScriptViewMode_EventCreator;
		SetFindBarVisible(false);
		UpdateLayout();
		FocusCodeCanvas();
		if(mpEventWorkspace && mpEventWorkspace->GetProject().IsEmpty())
			SetStatus(_W("Event Creator - click + New Event or load a Flashback / Cutscene Template!"), cToolhubTheme::GetActivePalette().mAccent);
		else if(mpEventWorkspace)
			SetStatus(_W("Event Creator - ") + cString::ToStringW((int)mpEventWorkspace->GetProject().GetSequences().size()) +
					  _W(" event sequence(s) ready (Space to play, drag clips to retime)"), cToolhubTheme::GetActivePalette().mAccent);
	}
	else
	{
		mViewMode = eScriptViewMode_RawHps;
		UpdateLayout();
		UpdateScrollbars();
		FocusCodeCanvas();
		SetStatus(_W("Raw .hps AngelScript view"), cToolhubTheme::GetActivePalette().mTextMuted);
	}
}

bool cScriptEditorWindow::ModeSwitch_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpModeSwitchFrame == NULL || mpWhiteGfx == NULL) return true;

	iFontData* pFont = (mpSet && mpSet->GetSkin() && mpSet->GetSkin()->GetFont(eGuiSkinFont_Default))
					   ? mpSet->GetSkin()->GetFont(eGuiSkinFont_Default)->mpFont : mpCodeFont;
	if(pFont == NULL) return true;

	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	cVector3f vPos = mpModeSwitchFrame->GetGlobalPosition();
	cVector2f vSz  = mpModeSwitchFrame->GetSize();
	float fZ = vPos.z + 0.5f;

	// Recessed 3-segment switch capsule
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vPos.x, vPos.y, fZ), vSz, pal.mInputWell);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vPos.x, vPos.y, fZ + 0.05f), cVector2f(vSz.x, 1.0f), pal.mBorderStrong);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vPos.x, vPos.y + vSz.y - 1.0f, fZ + 0.05f), cVector2f(vSz.x, 1.0f), pal.mBorderStrong);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vPos.x, vPos.y, fZ + 0.05f), cVector2f(1.0f, vSz.y), pal.mBorderStrong);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vPos.x + vSz.x - 1.0f, vPos.y, fZ + 0.05f), cVector2f(1.0f, vSz.y), pal.mBorderStrong);

	// Segment boundaries (total 234px): [2..64] Nodes | [64..164] Event Creator | [164..232] Raw HPS
	const float vfSegX[3] = { 2.0f, 64.0f, 164.0f };
	const float vfSegW[3] = { 62.0f, 100.0f, 68.0f };

	// Subtle vertical hairlines between segments
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vPos.x + 64.0f,  vPos.y + 4.0f, fZ + 0.08f), cVector2f(1.0f, vSz.y - 8.0f), pal.mBorderSubtle);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vPos.x + 164.0f, vPos.y + 4.0f, fZ + 0.08f), cVector2f(1.0f, vSz.y - 8.0f), pal.mBorderSubtle);

	// Smoothly interpolated sliding active pill
	float fAnim = cMath::Clamp(mfModeSwitchAnim, 0.0f, 2.0f);
	float fPillX, fPillW;
	if(fAnim <= 1.0f)
	{
		fPillX = vfSegX[0] + (vfSegX[1] - vfSegX[0]) * fAnim;
		fPillW = vfSegW[0] + (vfSegW[1] - vfSegW[0]) * fAnim;
	}
	else
	{
		float t = fAnim - 1.0f;
		fPillX = vfSegX[1] + (vfSegX[2] - vfSegX[1]) * t;
		fPillW = vfSegW[1] + (vfSegW[2] - vfSegW[1]) * t;
	}

	cColor pillCol = pal.mAccent;
	pillCol.a = 0.92f;
	float fPillY = vPos.y + 2.0f;
	float fPillH = vSz.y - 4.0f;
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vPos.x + fPillX + 1.0f, fPillY, fZ + 0.14f), cVector2f(fPillW - 2.0f, fPillH), pillCol);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vPos.x + fPillX, fPillY + 1.0f, fZ + 0.14f), cVector2f(fPillW, fPillH - 2.0f), pillCol);

	// Contrasting active label color based on accent brightness
	float fAccentLuma = pal.mAccent.r * 0.299f + pal.mAccent.g * 0.587f + pal.mAccent.b * 0.114f;
	cColor colActive = (fAccentLuma > 0.62f) ? cColor(0.08f, 0.09f, 0.11f, 1.0f) : cColor(0.98f, 0.99f, 1.0f, 1.0f);

	cVector2f vLblSz(11.5f, 11.5f);
	float fLblY = vPos.y + (vSz.y - vLblSz.y) * 0.5f - 1.0f;

	cColor colNodes  = (mViewMode == eScriptViewMode_Nodes)        ? colActive : pal.mTextMuted;
	cColor colEvents = (mViewMode == eScriptViewMode_EventCreator) ? colActive : pal.mTextMuted;
	cColor colRaw    = (mViewMode == eScriptViewMode_RawHps)       ? colActive : pal.mTextMuted;

	mpSet->DrawFont(_W("Nodes"),         pFont, cVector3f(vPos.x + vfSegX[0] + vfSegW[0] * 0.5f, fLblY, fZ + 0.25f), vLblSz, colNodes,  eFontAlign_Center);
	mpSet->DrawFont(_W("Event Creator"), pFont, cVector3f(vPos.x + vfSegX[1] + vfSegW[1] * 0.5f, fLblY, fZ + 0.25f), vLblSz, colEvents, eFontAlign_Center);
	mpSet->DrawFont(_W("Raw HPS"),       pFont, cVector3f(vPos.x + vfSegX[2] + vfSegW[2] * 0.5f, fLblY, fZ + 0.25f), vLblSz, colRaw,    eFontAlign_Center);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, ModeSwitch_OnDraw);

bool cScriptEditorWindow::ModeSwitch_MouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(!(aData.mlVal & eGuiMouseButton_Left) || mpModeSwitchFrame == NULL)
		return true;

	float fRelX = aData.mvPos.x - mpModeSwitchFrame->GetGlobalPosition().x;
	if(fRelX < 64.0f)
		SetViewMode(eScriptViewMode_Nodes);
	else if(fRelX < 164.0f)
		SetViewMode(eScriptViewMode_EventCreator);
	else
		SetViewMode(eScriptViewMode_RawHps);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, ModeSwitch_MouseDown);

bool cScriptEditorWindow::NodeWorkspace_Modified(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpNodeWorkspace == NULL) return true;

	PushUndoState();
	// Non-destructive merge: preserves all manual Raw HPS code AND Event Creator blocks!
	tString sCurrentDoc = GetFullDocumentText();
	tString sMerged = mpNodeWorkspace->GetGraph().MergeIntoHpsDocument(sCurrentDoc, mlTabSpaces);

	SetDocumentFromText(sMerged);
	mbModified = true;
	mlErrorLine = -1;
	UpdateHeaderAndStatus();

	int lNodes = (int)mpNodeWorkspace->GetGraph().GetNodes().size();
	int lLinks = (int)mpNodeWorkspace->GetGraph().GetLinks().size();
	SetStatus(_W("Node graph synced to .hps (") + cString::ToStringW(lNodes) + _W(" nodes, ") +
			  cString::ToStringW(lLinks) + _W(" wires) - manual code preserved!"), kStatusOk);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, NodeWorkspace_Modified);

bool cScriptEditorWindow::EventWorkspace_Modified(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpEventWorkspace == NULL) return true;

	PushUndoState();
	tString sCurrentDoc = GetFullDocumentText();
	tString sMerged = mpEventWorkspace->GetProject().MergeIntoHpsDocument(sCurrentDoc, mlTabSpaces);
	SetDocumentFromText(sMerged);
	SyncEventNamesToNodes();
	mbModified = true;
	mlErrorLine = -1;
	UpdateHeaderAndStatus();

	int lSeqs = (int)mpEventWorkspace->GetProject().GetSequences().size();
	int lTotalClips = 0;
	for(size_t i = 0; i < mpEventWorkspace->GetProject().GetSequences().size(); ++i)
		lTotalClips += (int)mpEventWorkspace->GetProject().GetSequences()[i].mvClips.size();

	SetStatus(_W("Event Creator synced to .hps (") + cString::ToStringW(lSeqs) + _W(" event(s), ") +
			  cString::ToStringW(lTotalClips) + _W(" clip(s)) - Ctrl+S to save, F7 to verify"), kStatusOk);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptEditorWindow, EventWorkspace_Modified);
