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

#include "ScriptNodeWorkspace.h"
#include "ToolhubTheme.h"
#include "../common/EditorKeybindings.h"
#include "ToolhubApp.h"
#include "LangEditor.h"
#include "LangEditorWindow.h"

#include <cmath>
#include <cstdio>
#include <algorithm>

//--------------------------------------------------------------------

namespace
{
	static const float kLeftW      = 264.0f;
	static const float kRightW     = 272.0f;
	static const float kCenterBarH = 40.0f;
	static const float kNodeCardH  = 27.0f;
	static const float kNodeCardGap = 3.0f;
	static const float kNodeW      = 222.0f;
	static const float kNodeHdrH   = 28.0f;
	static const float kPinRowH    = 19.0f;
	static const float kPinStartY  = 41.0f;
	static const float kGroupHdrH  = 28.0f;
	static const float kGroupPadX  = 24.0f;
	static const float kGroupPadTop = 44.0f;
	static const float kGroupPadBot = 22.0f;
	static const float kMinZoom    = 0.45f;
	static const float kMaxZoom    = 1.55f;

	struct cGroupColorPreset
	{
		const wchar_t* mpName;
		float r, g, b;
	};

	static const cGroupColorPreset kGroupColors[] = {
		{ L"Studio Blue",   0.231f, 0.510f, 0.965f },
		{ L"Crimson Event", 0.863f, 0.255f, 0.345f },
		{ L"Emerald Quest", 0.063f, 0.725f, 0.506f },
		{ L"Violet Audio",  0.545f, 0.361f, 0.965f },
		{ L"Amber Danger",  0.961f, 0.620f, 0.043f },
		{ L"Cyan Logic",    0.024f, 0.714f, 0.831f },
		{ L"Steel Slate",   0.460f, 0.520f, 0.620f },
	};
	static const int kGroupColorCount = (int)(sizeof(kGroupColors) / sizeof(kGroupColors[0]));

	enum eInspActionBtn
	{
		eInspAct_GroupSelected = 1001,
		eInspAct_AlignLeft     = 1002,
		eInspAct_StackVertical = 1003,
		eInspAct_DupSelected   = 1004,
		eInspAct_DelSelected   = 1005,
		eInspAct_SelectGrpNodes = 1006,
		eInspAct_UngroupKeep   = 1007,
		eInspAct_DeleteGrpAll  = 1008,
		eInspAct_LocateInMap   = 1009,
		eInspAct_AlignTop      = 1010,
		eInspAct_AutoLayout    = 1011
	};

	static int ScoreFuzzyMatch(const tString& asQuery, const tString& asTitle, const tString& asTypeId, const tString& asDesc)
	{
		if(asQuery.empty()) return 100;
		tString sT = cString::ToLowerCase(asTitle);
		tString sId = cString::ToLowerCase(asTypeId);
		tString sD = cString::ToLowerCase(asDesc);
		tString sAll = sT + " " + sId + " " + sD;

		// Multi-word token match (e.g. "door unl" matches "Lock / Unlock SwingDoor")
		std::vector<tString> vTokens;
		size_t pos = 0;
		while(pos < asQuery.size())
		{
			while(pos < asQuery.size() && asQuery[pos] == ' ') ++pos;
			if(pos >= asQuery.size()) break;
			size_t end = asQuery.find(' ', pos);
			if(end == tString::npos) end = asQuery.size();
			vTokens.push_back(asQuery.substr(pos, end - pos));
			pos = end;
		}
		if(vTokens.empty()) return 100;

		int lScore = 0;
		bool bAllSub = true;
		for(size_t ti = 0; ti < vTokens.size(); ++ti)
		{
			const tString& tok = vTokens[ti];
			size_t fT = sT.find(tok);
			if(fT == 0) lScore += 120;
			else if(fT != tString::npos) lScore += (fT > 0 && sT[fT - 1] == ' ') ? 95 : 70;
			else if(sId.find(tok) != tString::npos) lScore += 55;
			else if(sD.find(tok) != tString::npos) lScore += 28;
			else
			{
				bAllSub = false;
				break;
			}
		}
		if(bAllSub) return lScore;

		// Fallback: fuzzy ordered subsequence across title + typeId
		tString sCompact = sT + " " + sId;
		size_t qi = 0;
		int lConsec = 0;
		int lFuz = 0;
		for(size_t si = 0; si < sCompact.size() && qi < asQuery.size(); ++si)
		{
			if(asQuery[qi] == ' ') { ++qi; --si; continue; }
			if(sCompact[si] == asQuery[qi])
			{
				++lConsec;
				lFuz += 6 + lConsec * 3;
				++qi;
			}
			else
			{
				lConsec = 0;
			}
		}
		while(qi < asQuery.size() && asQuery[qi] == ' ') ++qi;
		return (qi >= asQuery.size()) ? lFuz : 0;
	}

	static const char* GetCategoryShortTag(eScriptNodeCategory aCat)
	{
		switch(aCat)
		{
		case eScriptNodeCat_Events:          return "[EVT] ";
		case eScriptNodeCat_Player:          return "[PLR] ";
		case eScriptNodeCat_DoorsEntities:   return "[ENT] ";
		case eScriptNodeCat_AudioAtmosphere: return "[SFX] ";
		case eScriptNodeCat_MessagesQuests:  return "[MSG] ";
		case eScriptNodeCat_FlowLogic:       return "[FLW] ";
		case eScriptNodeCat_Enemies:         return "[AI]  ";
		case eScriptNodeCat_Overlays:        return "[OVL] ";
		default:                             return "";
		}
	}

	static const char* GetCategoryFullTag(eScriptNodeCategory aCat)
	{
		switch(aCat)
		{
		case eScriptNodeCat_Events:          return "[Events] ";
		case eScriptNodeCat_Player:          return "[Player] ";
		case eScriptNodeCat_DoorsEntities:   return "[Entities] ";
		case eScriptNodeCat_AudioAtmosphere: return "[Audio] ";
		case eScriptNodeCat_MessagesQuests:  return "[Messages] ";
		case eScriptNodeCat_FlowLogic:       return "[Flow] ";
		case eScriptNodeCat_Enemies:         return "[Enemies] ";
		case eScriptNodeCat_Overlays:        return "[Overlays] ";
		default:                             return "";
		}
	}

	static tWString FitNodeCardText(iFontData* apFont, const tWString& asText, const cVector2f& avSz, float afMaxW)
	{
		if(apFont == NULL || afMaxW <= 10.0f) return _W("");
		if(apFont->GetLength(avSz, asText.c_str()) <= afMaxW) return asText;
		const tWString sEl = _W("..");
		float fElW = apFont->GetLength(avSz, sEl.c_str());
		tWString sOut = asText;
		while(!sOut.empty() && apFont->GetLength(avSz, sOut.c_str()) + fElW > afMaxW)
			sOut.erase(sOut.size() - 1);
		return sOut.empty() ? _W("") : (sOut + sEl);
	}

	static float DistPointToSegmentSq(const cVector2f& p, const cVector2f& a, const cVector2f& b)
	{
		cVector2f ab = b - a;
		float fLenSq = ab.x * ab.x + ab.y * ab.y;
		if(fLenSq < 0.0001f)
		{
			cVector2f d = p - a;
			return d.x * d.x + d.y * d.y;
		}
		float t = ((p.x - a.x) * ab.x + (p.y - a.y) * ab.y) / fLenSq;
		t = cMath::Clamp(t, 0.0f, 1.0f);
		cVector2f proj(a.x + ab.x * t, a.y + ab.y * t);
		cVector2f d = p - proj;
		return d.x * d.x + d.y * d.y;
	}

	static cVector2f EvalCubicBezier(const cVector2f& p0, const cVector2f& p1,
									 const cVector2f& p2, const cVector2f& p3, float t)
	{
		float u = 1.0f - t;
		float tt = t * t;
		float uu = u * u;
		float uuu = uu * u;
		float ttt = tt * t;
		cVector2f p;
		p.x = uuu * p0.x + 3.0f * uu * t * p1.x + 3.0f * u * tt * p2.x + ttt * p3.x;
		p.y = uuu * p0.y + 3.0f * uu * t * p1.y + 3.0f * u * tt * p2.y + ttt * p3.y;
		return p;
	}
}

//--------------------------------------------------------------------

cScriptNodeWorkspace::cScriptNodeWorkspace(cScriptEditorWindow* apOwner, iEditorBase* apEditor,
										   cGuiSet* apSet, cWidgetFrame* apParent)
{
	mpOwner = apOwner;
	mpEditor = apEditor;
	mpSet = apSet;
	mpParent = apParent;

	mpWhiteGfx = NULL;
	mpUiFont = NULL;
	mpCodeFont = NULL;

	mpGfxCircle = NULL;
	mpGfxRing = NULL;
	mpGfxCornerTL = NULL;
	mpGfxCornerTR = NULL;
	mpGfxCornerBL = NULL;
	mpGfxCornerBR = NULL;
	mpGfxBorderTL = NULL;
	mpGfxBorderTR = NULL;
	mpGfxBorderBL = NULL;
	mpGfxBorderBR = NULL;
	mpGfxGroupIcon = NULL;
	for(int i = 0; i < eScriptNodeCat_LastEnum; ++i)
		mpCatIcons[i] = NULL;

	mbVisible = false;
	mbSyncingInspector = false;

	mpModCallbackObj = NULL;
	mpModCallback = NULL;

	mvPan = cVector2f(-40.0f, -40.0f);
	mfZoom = 1.0f;

	mlSelectedNodeId = -1;
	mlSelectedGroupId = -1;
	mlHoveredNodeId = -1;
	mlHoveredGroupId = -1;
	mlHoveredLinkIdx = -1;
	mlHoveredOutPinNodeId = -1;
	mlHoveredOutPinIdx = 0;
	mlHoveredInPinNodeId = -1;

	mbDraggingNode = false;
	mlDragNodeId = -1;
	mbDragNarrowOnRelease = false;
	mvDragWorldStart = 0;
	mbDragMoved = false;

	mbDraggingGroup = false;
	mlDragGroupId = -1;
	mvDragGroupOrigin = 0;

	mbResizingSticky = false;
	mlResizeStickyNodeId = -1;
	mvResizeStickyOrigSz = 0;

	mbShowMinimap = true;
	mbDraggingMinimap = false;
	mlErrorCount = 0;
	mlWarningCount = 0;
	mlIssueCycleIdx = -1;
	mfToastTimer = 0.0f;

	mbBoxSelecting = false;
	mbBoxAdditive = false;
	mvBoxStartWorld = 0;
	mvBoxCurWorld = 0;

	mbPanning = false;
	mvPanMouseStart = 0;
	mvPanStart = 0;

	mbWiring = false;
	mbWireReverse = false;
	mlWireFromNodeId = -1;
	mlWireFromPinIdx = 0;
	mlWireToNodeId = -1;
	mvWireMouseWorld = 0;

	mbPaletteDragPending = false;
	mbPaletteDragging = false;
	mlPaletteDragSource = 0;
	mvPaletteDragStart = 0;
	mvPaletteDragCur = 0;
	mlPaletteDragTemplateIdx = -1;

	mlLeftTab = 0;
	mbShowFullCategoryTags = false;
	mlSelectedNodeListIdx = 0;
	mlHoveredNodeListIdx = -1;
	mfNodeListScrollY = 0.0f;
	mbUpdatingNodeListScroll = false;

	mpRootFrame = NULL;
	mpLeftFrame = NULL;
	mpLeftDiv = NULL;
	mpBtnLeftNodes = NULL;
	mpBtnLeftMap = NULL;
	mpBtnLeftTemplates = NULL;

	mpPanelNodes = NULL;
	mpCmbNodeCat = NULL;
	mpTxtNodeSearch = NULL;
	mpPillNodeTagMode = NULL;
	mpNodeListCanvas = NULL;
	mpNodeListScroll = NULL;
	mpLstNodes = NULL;
	mpLblNodeDesc = NULL;
	mpBtnAddNode = NULL;

	mpPanelMap = NULL;
	mpCmbMapCat = NULL;
	mpBtnMapRefresh = NULL;
	mpTxtMapSearch = NULL;
	mpLstMapObjs = NULL;
	mpBtnAddMapNode = NULL;
	mpBtnFillParam = NULL;
	mpBtnLocateMapObj = NULL;

	mpPanelTemplates = NULL;
	mpLstTemplates = NULL;
	mpLblTemplateDesc = NULL;
	mpBtnSpawnTemplate = NULL;

	mpCenterBar = NULL;
	mpCenterBarDiv = NULL;
	mpCenterSep1 = NULL;
	mpCenterSep2 = NULL;
	mpBtnFitView = NULL;
	mpBtnResetZoom = NULL;
	mpBtnGroupNodes = NULL;
	mpBtnUngroup = NULL;
	mpBtnDupNode = NULL;
	mpBtnDelNode = NULL;
	mpBtnClearCanvas = NULL;
	mpBtnAutoLayout = NULL;
	mpBtnAddNote = NULL;
	mpBtnMinimap = NULL;
	mpBtnDebugTrace = NULL;
	mpPillMinimap = NULL;
	mpPillDebugTrace = NULL;
	mpBtnIssues = NULL;
	mpLblCanvasHint = NULL;
	mpCanvasFrame = NULL;

	mpRightFrame = NULL;
	mpRightDiv = NULL;
	mpLblInspHeader = NULL;
	mpLblInspDesc = NULL;
	mpInspScrollFrame = NULL;
	mpBtnUnlinkNode = NULL;
	mpInspPreviewFrame = NULL;
	mpLblInspPreviewHdr = NULL;
	mpBtnViewRawCode = NULL;
	mpLblInspPreview = NULL;

	mbQuickAddOpen = false;
	mbQuickAddIgnoreNextText = false;
	mbQuickAddAutoWire = false;
	mbQuickAddAutoWireReverse = false;
	mlQuickAddWireNodeId = -1;
	mlQuickAddWirePinIdx = 0;
	mvQuickAddWorldPos = 0;
	mvLastCanvasMouseLocal = cVector2f(220.0f, 160.0f);
	mpQuickAddFrame = NULL;
	mpQuickAddTitle = NULL;
	mpQuickAddSearch = NULL;
	mpQuickAddList = NULL;
}

cScriptNodeWorkspace::~cScriptNodeWorkspace()
{
	ClearInspectorRows();
	FlushPendingDestroyWidgets();
}

void cScriptNodeWorkspace::Update(float afTimeStep)
{
	if(!mvPendingDestroyWidgets.empty())
		FlushPendingDestroyWidgets();

	if(mfToastTimer > 0.0f)
	{
		mfToastTimer -= afTimeStep;
		if(mfToastTimer < 0.0f) mfToastTimer = 0.0f;
	}

	// Auto-dismiss Quick-Add popup if user clicked outside onto palette, toolbar, or inspector
	if(mbQuickAddOpen && mpSet)
	{
		iWidget* pFoc = mpSet->GetFocusedWidget();
		bool bInsideQuickAdd = false;
		for(iWidget* pW = pFoc; pW != NULL; pW = pW->GetParent())
		{
			if(pW == mpQuickAddFrame) { bInsideQuickAdd = true; break; }
		}
		if(!bInsideQuickAdd)
			CloseQuickAddPopup(false);
	}
}

void cScriptNodeWorkspace::FocusCanvas()
{
	if(mpSet && mpCanvasFrame && mbVisible)
		mpSet->SetFocusedWidget(mpCanvasFrame);
}

//--------------------------------------------------------------------

void cScriptNodeWorkspace::SetOnGraphModifiedCallback(void* apObj, tGuiCallbackFunc apCallback)
{
	mpModCallbackObj = apObj;
	mpModCallback = apCallback;
}

void cScriptNodeWorkspace::NotifyGraphModified()
{
	ValidateGraph();
	SyncToolbarBadges();
	if(mpModCallbackObj && mpModCallback)
		mpModCallback(mpModCallbackObj, mpRootFrame, cGuiMessageData());
}

void cScriptNodeWorkspace::PushUndo()
{
	mvUndoStack.push_back(mGraph.SerializeMetadataBlock());
	if(mvUndoStack.size() > 60)
		mvUndoStack.erase(mvUndoStack.begin());
	mvRedoStack.clear();
}

void cScriptNodeWorkspace::Undo()
{
	if(mvUndoStack.empty()) return;
	mbDraggingNode = false;
	mbDraggingGroup = false;
	mbResizingSticky = false;
	mlResizeStickyNodeId = -1;
	mbDraggingMinimap = false;
	mbWiring = false;
	mbBoxSelecting = false;
	mbPanning = false;
	if(mpSet && mpSet->GetAttentionWidget() == mpCanvasFrame)
		mpSet->SetAttentionWidget(NULL);
	mvRedoStack.push_back(mGraph.SerializeMetadataBlock());
	tString sPrev = mvUndoStack.back();
	mvUndoStack.pop_back();
	if(!mGraph.DeserializeFromHpsText(sPrev))
		mGraph.Clear();
	FitAllGroupBounds();
	// Prune stale selections
	for(std::set<int>::iterator it = msetSelectedNodeIds.begin(); it != msetSelectedNodeIds.end(); )
	{
		if(mGraph.FindNode(*it) == NULL) msetSelectedNodeIds.erase(it++);
		else ++it;
	}
	if(mGraph.FindNode(mlSelectedNodeId) == NULL)
		mlSelectedNodeId = msetSelectedNodeIds.empty() ? -1 : *msetSelectedNodeIds.begin();
	if(mGraph.FindGroup(mlSelectedGroupId) == NULL)
		mlSelectedGroupId = -1;
	RebuildInspector();
	NotifyGraphModified();
}

void cScriptNodeWorkspace::Redo()
{
	if(mvRedoStack.empty()) return;
	mbDraggingNode = false;
	mbDraggingGroup = false;
	mbResizingSticky = false;
	mlResizeStickyNodeId = -1;
	mbDraggingMinimap = false;
	mbWiring = false;
	mbBoxSelecting = false;
	mbPanning = false;
	if(mpSet && mpSet->GetAttentionWidget() == mpCanvasFrame)
		mpSet->SetAttentionWidget(NULL);
	mvUndoStack.push_back(mGraph.SerializeMetadataBlock());
	tString sNext = mvRedoStack.back();
	mvRedoStack.pop_back();
	if(!mGraph.DeserializeFromHpsText(sNext))
		mGraph.Clear();
	FitAllGroupBounds();
	for(std::set<int>::iterator it = msetSelectedNodeIds.begin(); it != msetSelectedNodeIds.end(); )
	{
		if(mGraph.FindNode(*it) == NULL) msetSelectedNodeIds.erase(it++);
		else ++it;
	}
	if(mGraph.FindNode(mlSelectedNodeId) == NULL)
		mlSelectedNodeId = msetSelectedNodeIds.empty() ? -1 : *msetSelectedNodeIds.begin();
	if(mGraph.FindGroup(mlSelectedGroupId) == NULL)
		mlSelectedGroupId = -1;
	RebuildInspector();
	NotifyGraphModified();
}

//--------------------------------------------------------------------
// Init & UI Construction
//--------------------------------------------------------------------

void cScriptNodeWorkspace::Init(cGuiGfxElement* apWhiteGfx, iFontData* apUiFont, iFontData* apCodeFont)
{
	mpWhiteGfx = apWhiteGfx;
	mpUiFont = apUiFont;
	mpCodeFont = apCodeFont;

	cEngine* pEng = mpEditor ? mpEditor->GetEngine() : NULL;
	auto SetIcon = [pEng](cWidgetButton* apBtn, const char* asName)
	{
		if(apBtn == NULL || pEng == NULL) return;
		if(cGuiGfxElement* pGfx = cToolhubTheme::LoadHiDpiIcon(pEng, asName, cVector2f(14.0f, 14.0f)))
			apBtn->SetImage(pGfx, false);
	};

	// Load smooth white SDF shape masks & HiDPI category icons for rounded Blender-style node rendering
	if(pEng)
	{
		mpGfxCircle   = cToolhubTheme::LoadHiDpiIcon(pEng, "ui_shape_circle",    cVector2f(16.0f, 16.0f));
		mpGfxRing     = cToolhubTheme::LoadHiDpiIcon(pEng, "ui_shape_ring",      cVector2f(16.0f, 16.0f));
		mpGfxCornerTL = cToolhubTheme::LoadHiDpiIcon(pEng, "ui_shape_corner_tl", cVector2f(16.0f, 16.0f));
		mpGfxCornerTR = cToolhubTheme::LoadHiDpiIcon(pEng, "ui_shape_corner_tr", cVector2f(16.0f, 16.0f));
		mpGfxCornerBL = cToolhubTheme::LoadHiDpiIcon(pEng, "ui_shape_corner_bl", cVector2f(16.0f, 16.0f));
		mpGfxCornerBR = cToolhubTheme::LoadHiDpiIcon(pEng, "ui_shape_corner_br", cVector2f(16.0f, 16.0f));
		mpGfxBorderTL = cToolhubTheme::LoadHiDpiIcon(pEng, "ui_shape_border_tl", cVector2f(16.0f, 16.0f));
		mpGfxBorderTR = cToolhubTheme::LoadHiDpiIcon(pEng, "ui_shape_border_tr", cVector2f(16.0f, 16.0f));
		mpGfxBorderBL = cToolhubTheme::LoadHiDpiIcon(pEng, "ui_shape_border_bl", cVector2f(16.0f, 16.0f));
		mpGfxBorderBR = cToolhubTheme::LoadHiDpiIcon(pEng, "ui_shape_border_br", cVector2f(16.0f, 16.0f));
		mpGfxGroupIcon = cToolhubTheme::LoadHiDpiIcon(pEng, "ui_node_group",     cVector2f(16.0f, 16.0f));
		for(int c = 0; c < eScriptNodeCat_LastEnum; ++c)
		{
			mpCatIcons[c] = cToolhubTheme::LoadHiDpiIcon(pEng,
				cScriptNodeGraph::GetCategoryIconName((eScriptNodeCategory)c), cVector2f(16.0f, 16.0f));
		}
	}

	mpRootFrame = mpSet->CreateWidgetFrame(cVector3f(0, 0, 3.0f), cVector2f(900, 600), false, mpParent);
	mpRootFrame->SetDrawBackground(true);
	mpRootFrame->SetVisible(false);
	mpRootFrame->SetEnabled(false);
	mpRootFrame->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(Root_OnDraw));

	// ================================================================
	// LEFT PALETTE (Nodes | Map Objects | Templates)
	// ================================================================
	mpLeftFrame = mpSet->CreateWidgetFrame(cVector3f(0, 0, 1.0f), cVector2f(kLeftW, 600), false, mpRootFrame);
	mpLeftFrame->SetDrawBackground(true);

	mpLeftDiv = mpSet->CreateWidgetFrame(cVector3f(kLeftW - 1.0f, 0, 2.0f), cVector2f(1.0f, 600), false, mpLeftFrame);
	mpLeftDiv->SetDrawBackground(true);

	float fTabW = (kLeftW - 20.0f) / 3.0f;
	mpBtnLeftNodes = mpSet->CreateWidgetButton(cVector3f(6.0f, 6.0f, 1.0f), cVector2f(fTabW, 24.0f), _W("Nodes"), mpLeftFrame, true);
	mpBtnLeftNodes->SetUserValue(0);
	mpBtnLeftNodes->SetPressed(true, false);
	mpBtnLeftNodes->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(LeftTab_Pressed));

	mpBtnLeftMap = mpSet->CreateWidgetButton(cVector3f(6.0f + fTabW + 4.0f, 6.0f, 1.0f), cVector2f(fTabW, 24.0f), _W("Map Objects"), mpLeftFrame, true);
	mpBtnLeftMap->SetDefaultFontSize(cVector2f(10.5f, 10.5f));
	mpBtnLeftMap->SetUserValue(1);
	mpBtnLeftMap->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(LeftTab_Pressed));

	mpBtnLeftTemplates = mpSet->CreateWidgetButton(cVector3f(6.0f + (fTabW + 4.0f) * 2.0f, 6.0f, 1.0f), cVector2f(fTabW, 24.0f), _W("Presets"), mpLeftFrame, true);
	mpBtnLeftTemplates->SetUserValue(2);
	mpBtnLeftTemplates->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(LeftTab_Pressed));

	// --- Left Tab 0: Node Catalog ---
	mpPanelNodes = mpSet->CreateWidgetFrame(cVector3f(0, 36.0f, 1.0f), cVector2f(kLeftW - 1.0f, 500), false, mpLeftFrame);
	mpPanelNodes->SetDrawBackground(false);

	mpCmbNodeCat = mpSet->CreateWidgetComboBox(cVector3f(8.0f, 2.0f, 1.0f), cVector2f(kLeftW - 18.0f, 22.0f), _W(""), mpPanelNodes);
	mpCmbNodeCat->AddItem(_W("All Categories"));
	for(int c = 0; c < eScriptNodeCat_LastEnum; ++c)
		mpCmbNodeCat->AddItem(cScriptNodeGraph::GetCategoryLabel((eScriptNodeCategory)c));
	mpCmbNodeCat->SetSelectedItem(0, false, false);
	mpCmbNodeCat->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(NodeCat_Changed));

	mpTxtNodeSearch = mpSet->CreateWidgetTextBox(cVector3f(8.0f, 30.0f, 1.0f), cVector2f(kLeftW - 18.0f, 22.0f), _W(""), mpPanelNodes);
	mpTxtNodeSearch->SetCallbackOnLostFocus(false);
	mpTxtNodeSearch->SetToolTip(_W("Filter nodes by name or function"));
	mpTxtNodeSearch->SetToolTipEnabled(true);
	mpTxtNodeSearch->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(NodeSearch_Changed));

	// Pill Switch: Toggle [EVT] Short Tag vs [Events] Full Category Title
	mpPillNodeTagMode = mpSet->CreateWidgetFrame(cVector3f(8.0f, 57.0f, 1.0f), cVector2f(kLeftW - 18.0f, 22.0f), false, mpPanelNodes);
	mpPillNodeTagMode->SetDrawBackground(false);
	mpPillNodeTagMode->SetToolTip(_W("Toggle between shortened tags [EVT] and full category titles [Events]"));
	mpPillNodeTagMode->SetToolTipEnabled(true);
	mpPillNodeTagMode->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(NodeTagPill_OnDraw));
	mpPillNodeTagMode->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(NodeTagPill_MouseDown));

	// Eye-Candy Custom Node Top-Bar Card List + Scrollbar
	mpNodeListCanvas = mpSet->CreateWidgetFrame(cVector3f(8.0f, 83.0f, 1.0f), cVector2f(kLeftW - 32.0f, 280.0f), true, mpPanelNodes);
	mpNodeListCanvas->SetDrawBackground(true);
	mpNodeListCanvas->SetClipActive(true);
	mpNodeListCanvas->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(NodeCardList_OnDraw));
	mpNodeListCanvas->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(NodeCardList_MouseDown));
	mpNodeListCanvas->AddCallback(eGuiMessage_MouseMove, this, kGuiCallback(NodeCardList_MouseMove));
	mpNodeListCanvas->AddCallback(eGuiMessage_MouseUp, this, kGuiCallback(NodeCardList_MouseUp));
	mpNodeListCanvas->AddCallback(eGuiMessage_MouseDoubleClick, this, kGuiCallback(NodeCardList_MouseDoubleClick));
	mpNodeListCanvas->AddCallback(eGuiMessage_MouseLeave, this, kGuiCallback(NodeCardList_MouseLeave));

	mpNodeListScroll = mpSet->CreateWidgetSlider(eWidgetSliderOrientation_Vertical, cVector3f(kLeftW - 22.0f, 83.0f, 1.5f), cVector2f(14.0f, 280.0f), 100, mpPanelNodes);
	mpNodeListScroll->SetButtonValueAdd(30);
	mpNodeListScroll->SetBarClickValueAdd(120);
	mpNodeListScroll->AddCallback(eGuiMessage_SliderMove, this, kGuiCallback(NodeCardScroll_Move));

	mpLblNodeDesc = mpSet->CreateWidgetLabel(cVector3f(8.0f, 0, 1.0f), cVector2f(kLeftW - 18.0f, 36.0f), _W("Drag a node onto the canvas or double-click to add"), mpPanelNodes);
	mpLblNodeDesc->SetDefaultFontSize(cVector2f(11.0f, 11.0f));
	mpLblNodeDesc->SetWordWrap(true);

	mpBtnAddNode = mpSet->CreateWidgetButton(cVector3f(8.0f, 0, 1.0f), cVector2f(kLeftW - 18.0f, 26.0f), _W("Add Node to Canvas"), mpPanelNodes);
	SetIcon(mpBtnAddNode, "ui_insert");
	mpBtnAddNode->SetAccentColor(cColor(0.18f, 0.82f, 0.54f, 1.0f));
	mpBtnAddNode->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnAddNode_Pressed));

	// --- Left Tab 1: Live Map Objects ---
	mpPanelMap = mpSet->CreateWidgetFrame(cVector3f(0, 36.0f, 1.0f), cVector2f(kLeftW - 1.0f, 500), false, mpLeftFrame);
	mpPanelMap->SetDrawBackground(false);
	mpPanelMap->SetVisible(false);
	mpPanelMap->SetEnabled(false);

	mpCmbMapCat = mpSet->CreateWidgetComboBox(cVector3f(8.0f, 2.0f, 1.0f), cVector2f(kLeftW - 92.0f, 22.0f), _W(""), mpPanelMap);
	mpCmbMapCat->AddItem(_W("All"));
	mpCmbMapCat->AddItem(_W("Entities"));
	mpCmbMapCat->AddItem(_W("Areas"));
	mpCmbMapCat->AddItem(_W("Lights"));
	mpCmbMapCat->AddItem(_W("Sounds"));
	mpCmbMapCat->SetSelectedItem(0, false, false);
	mpCmbMapCat->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(MapFilter_Changed));

	mpBtnMapRefresh = mpSet->CreateWidgetButton(cVector3f(kLeftW - 86.0f, 2.0f, 1.0f), cVector2f(78.0f, 22.0f), _W("Refresh"), mpPanelMap);
	SetIcon(mpBtnMapRefresh, "ui_reload");
	mpBtnMapRefresh->SetAccentColor(cColor(0.18f, 0.78f, 0.90f, 1.0f));
	mpBtnMapRefresh->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnMapRefresh_Pressed));

	mpTxtMapSearch = mpSet->CreateWidgetTextBox(cVector3f(8.0f, 30.0f, 1.0f), cVector2f(kLeftW - 18.0f, 22.0f), _W(""), mpPanelMap);
	mpTxtMapSearch->SetCallbackOnLostFocus(false);
	mpTxtMapSearch->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(MapFilter_Changed));

	mpLstMapObjs = mpSet->CreateWidgetListBox(cVector3f(8.0f, 58.0f, 1.0f), cVector2f(kLeftW - 18.0f, 300.0f), mpPanelMap);
	mpLstMapObjs->SetBackgroundZ(0.001f);
	mpLstMapObjs->SetUserValue(1);
	mpLstMapObjs->AddCallback(eGuiMessage_SelectionDoubleClick, this, kGuiCallback(MapList_DoubleClick));
	mpLstMapObjs->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(PaletteList_MouseDown));
	mpLstMapObjs->AddCallback(eGuiMessage_MouseMove, this, kGuiCallback(PaletteList_MouseMove));
	mpLstMapObjs->AddCallback(eGuiMessage_MouseUp, this, kGuiCallback(PaletteList_MouseUp));

	mpBtnAddMapNode = mpSet->CreateWidgetButton(cVector3f(8.0f, 0, 1.0f), cVector2f(kLeftW - 18.0f, 26.0f), _W("Spawn Smart Node"), mpPanelMap);
	SetIcon(mpBtnAddMapNode, "ui_wand");
	mpBtnAddMapNode->SetToolTip(_W("Automatically spawns a matching Event or Action node bound to this map object"));
	mpBtnAddMapNode->SetToolTipEnabled(true);
	mpBtnAddMapNode->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnAddMapNode_Pressed));

	mpBtnFillParam = mpSet->CreateWidgetButton(cVector3f(8.0f, 0, 1.0f), cVector2f((kLeftW - 22.0f) * 0.52f, 24.0f), _W("Assign Node"), mpPanelMap);
	mpBtnFillParam->SetToolTip(_W("Put this map object's name into the currently selected node"));
	mpBtnFillParam->SetToolTipEnabled(true);
	mpBtnFillParam->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnFillParam_Pressed));

	mpBtnLocateMapObj = mpSet->CreateWidgetButton(cVector3f(12.0f + (kLeftW - 22.0f) * 0.52f, 0, 1.0f), cVector2f((kLeftW - 22.0f) * 0.48f, 24.0f), _W("Locate 3D"), mpPanelMap);
	SetIcon(mpBtnLocateMapObj, "ui_node_fit");
	mpBtnLocateMapObj->SetToolTip(_W("Jump to the Level Editor and frame this object in the 3D viewport"));
	mpBtnLocateMapObj->SetToolTipEnabled(true);
	mpBtnLocateMapObj->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnLocateMapObj_Pressed));

	// --- Left Tab 2: Starter Templates ---
	mpPanelTemplates = mpSet->CreateWidgetFrame(cVector3f(0, 36.0f, 1.0f), cVector2f(kLeftW - 1.0f, 500), false, mpLeftFrame);
	mpPanelTemplates->SetDrawBackground(false);
	mpPanelTemplates->SetVisible(false);
	mpPanelTemplates->SetEnabled(false);

	mpLstTemplates = mpSet->CreateWidgetListBox(cVector3f(8.0f, 6.0f, 1.0f), cVector2f(kLeftW - 18.0f, 200.0f), mpPanelTemplates);
	mpLstTemplates->SetBackgroundZ(0.001f);
	mpLstTemplates->SetUserValue(2);
	mpLstTemplates->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(TemplateList_Changed));
	mpLstTemplates->AddCallback(eGuiMessage_SelectionDoubleClick, this, kGuiCallback(TemplateList_DoubleClick));
	mpLstTemplates->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(PaletteList_MouseDown));
	mpLstTemplates->AddCallback(eGuiMessage_MouseMove, this, kGuiCallback(PaletteList_MouseMove));
	mpLstTemplates->AddCallback(eGuiMessage_MouseUp, this, kGuiCallback(PaletteList_MouseUp));

	mpLblTemplateDesc = mpSet->CreateWidgetLabel(cVector3f(8.0f, 214.0f, 1.0f), cVector2f(kLeftW - 18.0f, 64.0f), _W(""), mpPanelTemplates);
	mpLblTemplateDesc->SetDefaultFontSize(cVector2f(11.5f, 11.5f));
	mpLblTemplateDesc->SetWordWrap(true);

	mpBtnSpawnTemplate = mpSet->CreateWidgetButton(cVector3f(8.0f, 286.0f, 1.0f), cVector2f(kLeftW - 18.0f, 28.0f), _W("Spawn Preset Chain"), mpPanelTemplates);
	SetIcon(mpBtnSpawnTemplate, "ui_star");
	mpBtnSpawnTemplate->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnSpawnTemplate_Pressed));

	// ================================================================
	// CENTER CANVAS BAR (Clean Airy Studio Bar: Action Buttons vs Toggle Pills)
	// ================================================================
	mpCenterBar = mpSet->CreateWidgetFrame(cVector3f(kLeftW, 0, 2.0f), cVector2f(400, kCenterBarH), false, mpRootFrame);
	mpCenterBar->SetDrawBackground(true);

	mpCenterBarDiv = mpSet->CreateWidgetFrame(cVector3f(0, kCenterBarH - 1.0f, 2.5f), cVector2f(400, 1.0f), false, mpCenterBar);
	mpCenterBarDiv->SetDrawBackground(true);

	mpCenterSep1 = mpSet->CreateWidgetFrame(cVector3f(0, 8.0f, 1.5f), cVector2f(1.0f, 24.0f), false, mpCenterBar);
	mpCenterSep1->SetDrawBackground(true);

	mpCenterSep2 = mpSet->CreateWidgetFrame(cVector3f(0, 8.0f, 1.5f), cVector2f(1.0f, 24.0f), false, mpCenterBar);
	mpCenterSep2->SetDrawBackground(true);

	const cColor colCrimson(0.90f, 0.28f, 0.34f, 1.0f);
	const cColor colEmerald(0.18f, 0.82f, 0.50f, 1.0f);

	// Cluster 1: View & Auto-Layout (clean neutral action buttons — no rainbow clutter!)
	mpBtnFitView = mpSet->CreateWidgetButton(cVector3f(10.0f, 7.0f, 1.0f), cVector2f(78.0f, 26.0f), _W("Fit View"), mpCenterBar);
	SetIcon(mpBtnFitView, "ui_node_fit");
	mpBtnFitView->SetToolTip(_W("Fit entire graph in view (F)"));
	mpBtnFitView->SetToolTipEnabled(true);
	mpBtnFitView->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnFitView_Pressed));

	mpBtnResetZoom = mpSet->CreateWidgetButton(cVector3f(94.0f, 7.0f, 1.0f), cVector2f(84.0f, 26.0f), _W("Reset Zoom"), mpCenterBar);
	mpBtnResetZoom->SetToolTip(_W("Reset canvas zoom to 100%"));
	mpBtnResetZoom->SetToolTipEnabled(true);
	mpBtnResetZoom->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnResetZoom_Pressed));

	mpBtnAutoLayout = mpSet->CreateWidgetButton(cVector3f(184.0f, 7.0f, 1.0f), cVector2f(94.0f, 26.0f), _W("Auto Arrange"), mpCenterBar);
	mpBtnAutoLayout->SetToolTip(_W("Auto-arrange graph into clean left-to-right columns (Ctrl+Shift+L)"));
	mpBtnAutoLayout->SetToolTipEnabled(true);
	mpBtnAutoLayout->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnAutoLayout_Pressed));

	// Cluster 2: Selection & Edit Actions
	mpBtnGroupNodes = mpSet->CreateWidgetButton(cVector3f(0, 7.0f, 1.0f), cVector2f(76.0f, 26.0f), _W("Group"), mpCenterBar);
	SetIcon(mpBtnGroupNodes, "ui_node_group");
	mpBtnGroupNodes->SetToolTip(_W("Wrap selected nodes in a renameable Frame (Ctrl+G)"));
	mpBtnGroupNodes->SetToolTipEnabled(true);
	mpBtnGroupNodes->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnGroupNodes_Pressed));

	mpBtnUngroup = mpSet->CreateWidgetButton(cVector3f(0, 7.0f, 1.0f), cVector2f(88.0f, 26.0f), _W("Ungroup"), mpCenterBar);
	SetIcon(mpBtnUngroup, "ui_node_ungroup");
	mpBtnUngroup->SetToolTip(_W("Remove group frame while keeping nodes (Ctrl+Shift+G)"));
	mpBtnUngroup->SetToolTipEnabled(true);
	mpBtnUngroup->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnUngroup_Pressed));

	mpBtnAddNote = mpSet->CreateWidgetButton(cVector3f(0, 7.0f, 1.0f), cVector2f(86.0f, 26.0f), _W("Sticky Note"), mpCenterBar);
	mpBtnAddNote->SetToolTip(_W("Add a resizable Sticky Comment Note (N)"));
	mpBtnAddNote->SetToolTipEnabled(true);
	mpBtnAddNote->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnAddNote_Pressed));

	mpBtnDupNode = mpSet->CreateWidgetButton(cVector3f(0, 7.0f, 1.0f), cVector2f(88.0f, 26.0f), _W("Duplicate"), mpCenterBar);
	SetIcon(mpBtnDupNode, "ui_copy");
	mpBtnDupNode->SetToolTip(_W("Duplicate selection (Ctrl+D)"));
	mpBtnDupNode->SetToolTipEnabled(true);
	mpBtnDupNode->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnDupNode_Pressed));

	// Semantic Crimson accent ONLY on destructive actions
	mpBtnDelNode = mpSet->CreateWidgetButton(cVector3f(0, 7.0f, 1.0f), cVector2f(76.0f, 26.0f), _W("Delete"), mpCenterBar);
	SetIcon(mpBtnDelNode, "ui_trash");
	mpBtnDelNode->SetAccentColor(colCrimson);
	mpBtnDelNode->SetToolTip(_W("Delete selection (Del)"));
	mpBtnDelNode->SetToolTipEnabled(true);
	mpBtnDelNode->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnDelNode_Pressed));

	mpBtnClearCanvas = mpSet->CreateWidgetButton(cVector3f(0, 7.0f, 1.0f), cVector2f(90.0f, 26.0f), _W("Clear Canvas"), mpCenterBar);
	mpBtnClearCanvas->SetAccentColor(colCrimson);
	mpBtnClearCanvas->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnClearCanvas_Pressed));

	// Cluster 3 (Right-Aligned): Distinct Glowing Toggle Pill Switches + Validator Status!
	mpPillMinimap = mpSet->CreateWidgetFrame(cVector3f(0, 7.0f, 1.0f), cVector2f(88.0f, 26.0f), false, mpCenterBar);
	mpPillMinimap->SetDrawBackground(false);
	mpPillMinimap->SetToolTip(_W("Toggle Corner Minimap (M)"));
	mpPillMinimap->SetToolTipEnabled(true);
	mpPillMinimap->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(PillMinimap_OnDraw));
	mpPillMinimap->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(PillMinimap_MouseDown));

	mpPillDebugTrace = mpSet->CreateWidgetFrame(cVector3f(0, 7.0f, 1.0f), cVector2f(108.0f, 26.0f), false, mpCenterBar);
	mpPillDebugTrace->SetDrawBackground(false);
	mpPillDebugTrace->SetToolTip(_W("Debug Trace Mode: auto-inject AddDebugMessage() at every node for live Dev Mode tracing (Alt+D)"));
	mpPillDebugTrace->SetToolTipEnabled(true);
	mpPillDebugTrace->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(PillDebugTrace_OnDraw));
	mpPillDebugTrace->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(PillDebugTrace_MouseDown));

	mpBtnIssues = mpSet->CreateWidgetButton(cVector3f(0, 7.0f, 1.0f), cVector2f(96.0f, 26.0f), _W("Issues: 0"), mpCenterBar);
	mpBtnIssues->SetAccentColor(colEmerald);
	mpBtnIssues->SetToolTip(_W("Graph Validator: click or press F8 to jump to next Error/Warning"));
	mpBtnIssues->SetToolTipEnabled(true);
	mpBtnIssues->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnIssues_Pressed));

	mpLblCanvasHint = mpSet->CreateWidgetLabel(cVector3f(0, 0, 1.0f), cVector2f(220.0f, 16.0f),
		_W("Right-Click / Space: Quick Add  |  Middle-Drag: Pan"), mpCenterBar);
	mpLblCanvasHint->SetDefaultFontSize(cVector2f(10.0f, 10.0f));
	mpLblCanvasHint->SetVisible(false);

	mpCanvasFrame = mpSet->CreateWidgetFrame(cVector3f(kLeftW, kCenterBarH, 1.0f), cVector2f(400, 500), false, mpRootFrame);
	mpCanvasFrame->SetDrawBackground(true);
	mpCanvasFrame->SetClipActive(true);
	mpCanvasFrame->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(Canvas_OnDraw));
	mpCanvasFrame->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(Canvas_MouseDown));
	mpCanvasFrame->AddCallback(eGuiMessage_MouseDoubleClick, this, kGuiCallback(Canvas_MouseDoubleClick));
	mpCanvasFrame->AddCallback(eGuiMessage_MouseMove, this, kGuiCallback(Canvas_MouseMove));
	mpCanvasFrame->AddCallback(eGuiMessage_MouseUp, this, kGuiCallback(Canvas_MouseUp));
	mpCanvasFrame->AddCallback(eGuiMessage_KeyPress, this, kGuiCallback(Canvas_KeyPress));

	// ================================================================
	// RIGHT INSPECTOR PANEL
	// ================================================================
	mpRightFrame = mpSet->CreateWidgetFrame(cVector3f(600, 0, 1.0f), cVector2f(kRightW, 600), false, mpRootFrame);
	mpRightFrame->SetDrawBackground(true);

	mpRightDiv = mpSet->CreateWidgetFrame(cVector3f(0, 0, 2.0f), cVector2f(1.0f, 600), false, mpRightFrame);
	mpRightDiv->SetDrawBackground(true);

	mpLblInspHeader = mpSet->CreateWidgetLabel(cVector3f(10.0f, 8.0f, 1.0f), cVector2f(kRightW - 20.0f, 18.0f), _W("NODE INSPECTOR"), mpRightFrame);
	mpLblInspHeader->SetDefaultFontSize(cVector2f(13.0f, 13.0f));

	mpLblInspDesc = mpSet->CreateWidgetLabel(cVector3f(10.0f, 28.0f, 1.0f), cVector2f(kRightW - 20.0f, 40.0f),
		_W("Click any node on the canvas to edit its parameters, or spawn a Preset Chain from the left panel."), mpRightFrame);
	mpLblInspDesc->SetDefaultFontSize(cVector2f(11.0f, 11.0f));
	mpLblInspDesc->SetWordWrap(true);

	mpInspScrollFrame = mpSet->CreateWidgetFrame(cVector3f(6.0f, 72.0f, 1.0f), cVector2f(kRightW - 12.0f, 340.0f), false, mpRightFrame, false, true);
	mpInspScrollFrame->SetDrawBackground(false);

	mpBtnUnlinkNode = mpSet->CreateWidgetButton(cVector3f(10.0f, 0, 1.0f), cVector2f(kRightW - 20.0f, 24.0f), _W("Disconnect All Wires on Node"), mpRightFrame);
	mpBtnUnlinkNode->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnUnlinkNode_Pressed));
	mpBtnUnlinkNode->SetVisible(false);
	mpBtnUnlinkNode->SetEnabled(false);

	mpInspPreviewFrame = mpSet->CreateWidgetFrame(cVector3f(10.0f, 0, 1.0f), cVector2f(kRightW - 20.0f, 128.0f), true, mpRightFrame);
	mpInspPreviewFrame->SetDrawBackground(true);

	mpLblInspPreviewHdr = mpSet->CreateWidgetLabel(cVector3f(6.0f, 4.0f, 1.0f), cVector2f(130.0f, 16.0f), _W("GENERATED HPS"), mpInspPreviewFrame);
	mpLblInspPreviewHdr->SetDefaultFontSize(cVector2f(10.0f, 10.0f));

	mpBtnViewRawCode = mpSet->CreateWidgetButton(cVector3f(kRightW - 124.0f, 2.0f, 1.0f), cVector2f(98.0f, 19.0f), _W("View Raw Code"), mpInspPreviewFrame);
	mpBtnViewRawCode->SetAccentColor(cColor(0.28f, 0.58f, 0.98f, 1.0f));
	mpBtnViewRawCode->SetToolTip(_W("Switch to Raw HPS tab and highlight this node's generated AngelScript"));
	mpBtnViewRawCode->SetToolTipEnabled(true);
	mpBtnViewRawCode->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnViewRawCode_Pressed));

	mpLblInspPreview = mpSet->CreateWidgetLabel(cVector3f(6.0f, 24.0f, 1.0f), cVector2f(kRightW - 32.0f, 98.0f), _W("// Generated HPS preview"), mpInspPreviewFrame);
	mpLblInspPreview->SetWordWrap(true);
	mpLblInspPreview->SetDefaultFontSize(cVector2f(10.5f, 10.5f));
	if(mpCodeFont) mpLblInspPreview->SetDefaultFontType(mpCodeFont);

	// ================================================================
	// BLENDER-STYLE SHIFT+A FLOATING QUICK-ADD SEARCH POPUP
	// ================================================================
	mpQuickAddFrame = mpSet->CreateWidgetFrame(cVector3f(260.0f, 80.0f, 22.0f), cVector2f(264.0f, 290.0f), true, mpRootFrame);
	mpQuickAddFrame->SetDrawBackground(true);
	mpQuickAddFrame->SetVisible(false);
	mpQuickAddFrame->SetEnabled(false);

	mpQuickAddTitle = mpSet->CreateWidgetLabel(cVector3f(10.0f, 8.0f, 1.0f), cVector2f(244.0f, 16.0f),
		_W("QUICK ADD NODE  (Enter / Esc)"), mpQuickAddFrame);
	mpQuickAddTitle->SetDefaultFontSize(cVector2f(11.5f, 11.5f));

	mpQuickAddSearch = mpSet->CreateWidgetTextBox(cVector3f(8.0f, 28.0f, 1.0f), cVector2f(248.0f, 24.0f), _W(""), mpQuickAddFrame);
	mpQuickAddSearch->SetCallbackOnLostFocus(false);
	mpQuickAddSearch->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(QuickAddSearch_Changed));
	mpQuickAddSearch->AddCallback(eGuiMessage_KeyPress, this, kGuiCallback(QuickAddSearch_KeyPress));

	mpQuickAddList = mpSet->CreateWidgetListBox(cVector3f(8.0f, 58.0f, 1.0f), cVector2f(248.0f, 224.0f), mpQuickAddFrame);
	mpQuickAddList->SetBackgroundZ(0.001f);
	mpQuickAddList->AddCallback(eGuiMessage_SelectionDoubleClick, this, kGuiCallback(QuickAddList_DoubleClick));
	mpQuickAddList->AddCallback(eGuiMessage_KeyPress, this, kGuiCallback(QuickAddList_KeyPress));

	RebuildNodeCatalogList();
	RebuildTemplateList();
	ApplyTheme();
}

//--------------------------------------------------------------------
// Bounds, Visibility & Theme
//--------------------------------------------------------------------

void cScriptNodeWorkspace::SetBounds(const cVector3f& avPos, const cVector2f& avSize)
{
	if(mpRootFrame == NULL) return;
	if(mbQuickAddOpen) CloseQuickAddPopup(false);
	float fW = cMath::Max(600.0f, avSize.x);
	float fH = cMath::Max(260.0f, avSize.y);

	mpRootFrame->SetPosition(avPos);
	mpRootFrame->SetSize(cVector2f(fW, fH));

	float fLeftW = (fW < 920.0f) ? 204.0f : kLeftW;
	float fRightW = (fW < 920.0f) ? 236.0f : kRightW;
	float fCenterW = cMath::Max(160.0f, fW - fLeftW - fRightW);

	// Left pane
	mpLeftFrame->SetPosition(cVector3f(0, 0, 1.0f));
	mpLeftFrame->SetSize(cVector2f(fLeftW, fH));
	mpLeftDiv->SetPosition(cVector3f(fLeftW - 1.0f, 0, 2.0f));
	mpLeftDiv->SetSize(cVector2f(1.0f, fH));

	float fTabW = (fLeftW - 20.0f) / 3.0f;
	mpBtnLeftNodes->SetPosition(cVector3f(6.0f, 6.0f, 1.0f));
	mpBtnLeftNodes->SetSize(cVector2f(fTabW, 24.0f));
	mpBtnLeftMap->SetPosition(cVector3f(6.0f + fTabW + 4.0f, 6.0f, 1.0f));
	mpBtnLeftMap->SetSize(cVector2f(fTabW, 24.0f));
	mpBtnLeftTemplates->SetPosition(cVector3f(6.0f + (fTabW + 4.0f) * 2.0f, 6.0f, 1.0f));
	mpBtnLeftTemplates->SetSize(cVector2f(fTabW, 24.0f));

	float fPanelH = cMath::Max(120.0f, fH - 36.0f);
	float fInnerW = fLeftW - 18.0f;

	// Nodes sub-panel
	mpPanelNodes->SetSize(cVector2f(fLeftW - 1.0f, fPanelH));
	mpCmbNodeCat->SetSize(cVector2f(fInnerW, 22.0f));
	mpTxtNodeSearch->SetSize(cVector2f(fInnerW, 22.0f));
	if(mpPillNodeTagMode)
	{
		mpPillNodeTagMode->SetPosition(cVector3f(8.0f, 57.0f, 1.0f));
		mpPillNodeTagMode->SetSize(cVector2f(fInnerW, 22.0f));
	}
	float fNodeListH = cMath::Max(60.0f, fPanelH - 83.0f - 76.0f);
	float fScrollW = 14.0f;
	if(mpNodeListCanvas)
	{
		mpNodeListCanvas->SetPosition(cVector3f(8.0f, 83.0f, 1.0f));
		mpNodeListCanvas->SetSize(cVector2f(cMath::Max(40.0f, fInnerW - fScrollW - 2.0f), fNodeListH));
	}
	if(mpNodeListScroll)
	{
		mpNodeListScroll->SetPosition(cVector3f(8.0f + fInnerW - fScrollW, 83.0f, 1.5f));
		mpNodeListScroll->SetSize(cVector2f(fScrollW, fNodeListH));
	}
	UpdateNodeListScrollbar();
	mpLblNodeDesc->SetPosition(cVector3f(8.0f, 83.0f + fNodeListH + 4.0f, 1.0f));
	mpLblNodeDesc->SetSize(cVector2f(fInnerW, 34.0f));
	mpBtnAddNode->SetPosition(cVector3f(8.0f, fPanelH - 34.0f, 1.0f));
	mpBtnAddNode->SetSize(cVector2f(fInnerW, 26.0f));

	// Map Objects sub-panel
	mpPanelMap->SetSize(cVector2f(fLeftW - 1.0f, fPanelH));
	mpCmbMapCat->SetSize(cVector2f(cMath::Max(60.0f, fInnerW - 82.0f), 22.0f));
	mpBtnMapRefresh->SetPosition(cVector3f(8.0f + cMath::Max(60.0f, fInnerW - 82.0f) + 4.0f, 2.0f, 1.0f));
	mpTxtMapSearch->SetSize(cVector2f(fInnerW, 22.0f));
	float fMapListH = cMath::Max(60.0f, fPanelH - 58.0f - 66.0f);
	mpLstMapObjs->SetSize(cVector2f(fInnerW, fMapListH));
	mpBtnAddMapNode->SetPosition(cVector3f(8.0f, fPanelH - 60.0f, 1.0f));
	mpBtnAddMapNode->SetSize(cVector2f(fInnerW, 26.0f));
	float fHalfBtnW = (fInnerW - 4.0f) * 0.52f;
	mpBtnFillParam->SetPosition(cVector3f(8.0f, fPanelH - 30.0f, 1.0f));
	mpBtnFillParam->SetSize(cVector2f(fHalfBtnW, 24.0f));
	if(mpBtnLocateMapObj)
	{
		mpBtnLocateMapObj->SetPosition(cVector3f(8.0f + fHalfBtnW + 4.0f, fPanelH - 30.0f, 1.0f));
		mpBtnLocateMapObj->SetSize(cVector2f(fInnerW - fHalfBtnW - 4.0f, 24.0f));
	}

	// Templates sub-panel
	mpPanelTemplates->SetSize(cVector2f(fLeftW - 1.0f, fPanelH));
	float fTplListH = cMath::Clamp(fPanelH * 0.48f, 120.0f, 220.0f);
	mpLstTemplates->SetSize(cVector2f(fInnerW, fTplListH));
	mpLblTemplateDesc->SetPosition(cVector3f(8.0f, fTplListH + 14.0f, 1.0f));
	mpLblTemplateDesc->SetSize(cVector2f(fInnerW, 64.0f));
	mpBtnSpawnTemplate->SetPosition(cVector3f(8.0f, fTplListH + 84.0f, 1.0f));
	mpBtnSpawnTemplate->SetSize(cVector2f(fInnerW, 28.0f));

	// Center canvas: Responsive 1-row bar on wide screens (>= 1190px), airy 2-row wrap on narrower screens!
	bool bSingleRow = (fCenterW >= 1190.0f);
	float fBarH = bSingleRow ? 40.0f : 70.0f;
	mpCenterBar->SetPosition(cVector3f(fLeftW, 0, 2.0f));
	mpCenterBar->SetSize(cVector2f(fCenterW, fBarH));
	if(mpCenterBarDiv)
	{
		mpCenterBarDiv->SetPosition(cVector3f(0, fBarH - 1.0f, 2.5f));
		mpCenterBarDiv->SetSize(cVector2f(fCenterW, 1.0f));
	}

	float fY1 = bSingleRow ? 7.0f : 5.0f;
	float fY2 = bSingleRow ? 7.0f : 38.0f;

	// Left Cluster: View & Layout
	float fX = 10.0f;
	mpBtnFitView->SetPosition(cVector3f(fX, fY1, 1.0f));     fX += 84.0f;
	mpBtnResetZoom->SetPosition(cVector3f(fX, fY1, 1.0f));   fX += 90.0f;
	mpBtnAutoLayout->SetPosition(cVector3f(fX, fY1, 1.0f));  fX += 102.0f;

	if(mpCenterSep1)
	{
		mpCenterSep1->SetVisible(bSingleRow);
		mpCenterSep1->SetPosition(cVector3f(fX + 4.0f, fY1 + 2.0f, 1.5f));
		mpCenterSep1->SetSize(cVector2f(1.0f, 22.0f));
	}

	// Middle Cluster: Edit Actions (continues Row 1 on wide screens, starts Row 2 on narrow screens)
	float fEX = bSingleRow ? (fX + 16.0f) : 10.0f;
	mpBtnGroupNodes->SetPosition(cVector3f(fEX, fY2, 1.0f));  fEX += 82.0f;
	mpBtnUngroup->SetPosition(cVector3f(fEX, fY2, 1.0f));     fEX += 94.0f;
	mpBtnAddNote->SetPosition(cVector3f(fEX, fY2, 1.0f));     fEX += 94.0f;

	if(mpCenterSep2)
	{
		mpCenterSep2->SetVisible(true);
		mpCenterSep2->SetPosition(cVector3f(fEX + 2.0f, fY2 + 2.0f, 1.5f));
		mpCenterSep2->SetSize(cVector2f(1.0f, 22.0f));
	}
	fEX += 12.0f;

	mpBtnDupNode->SetPosition(cVector3f(fEX, fY2, 1.0f));     fEX += 94.0f;
	mpBtnDelNode->SetPosition(cVector3f(fEX, fY2, 1.0f));     fEX += 82.0f;
	mpBtnClearCanvas->SetPosition(cVector3f(fEX, fY2, 1.0f)); fEX += 96.0f;

	// Right Cluster (always cleanly right-aligned on Row 1, clamped past Left Cluster so it never overlaps!)
	float fMinRightStart = bSingleRow ? (fEX + 8.0f) : (fX + 8.0f);
	float fRightGroupX = cMath::Max(fMinRightStart, fCenterW - 10.0f - 96.0f - 116.0f - 96.0f);
	if(mpPillMinimap)    mpPillMinimap->SetPosition(cVector3f(fRightGroupX, fY1, 1.0f));
	if(mpPillDebugTrace) mpPillDebugTrace->SetPosition(cVector3f(fRightGroupX + 96.0f, fY1, 1.0f));
	mpBtnIssues->SetPosition(cVector3f(fRightGroupX + 212.0f, fY1, 1.0f));

	if(!bSingleRow && (fCenterW - fEX > 220.0f))
	{
		mpLblCanvasHint->SetVisible(true);
		mpLblCanvasHint->SetPosition(cVector3f(fEX + 12.0f, fY2 + 5.0f, 1.0f));
		mpLblCanvasHint->SetSize(cVector2f(fCenterW - fEX - 20.0f, 16.0f));
	}
	else
	{
		mpLblCanvasHint->SetVisible(false);
	}

	mpCanvasFrame->SetPosition(cVector3f(fLeftW, fBarH, 1.0f));
	mpCanvasFrame->SetSize(cVector2f(fCenterW, cMath::Max(100.0f, fH - fBarH)));

	// Right inspector
	mpRightFrame->SetPosition(cVector3f(fLeftW + fCenterW, 0, 1.0f));
	mpRightFrame->SetSize(cVector2f(fRightW, fH));
	mpRightDiv->SetSize(cVector2f(1.0f, fH));

	float fRInnerW = fRightW - 20.0f;
	mpLblInspHeader->SetSize(cVector2f(fRInnerW, 18.0f));
	mpLblInspDesc->SetSize(cVector2f(fRInnerW, 40.0f));

	float fPrevH = 128.0f;
	float fScrollH = cMath::Max(60.0f, fH - 72.0f - fPrevH - 44.0f);
	mpInspScrollFrame->SetSize(cVector2f(fRightW - 12.0f, fScrollH));

	mpBtnUnlinkNode->SetPosition(cVector3f(10.0f, fH - fPrevH - 36.0f, 1.0f));
	mpBtnUnlinkNode->SetSize(cVector2f(fRInnerW, 24.0f));

	mpInspPreviewFrame->SetPosition(cVector3f(10.0f, fH - fPrevH - 8.0f, 1.0f));
	mpInspPreviewFrame->SetSize(cVector2f(fRInnerW, fPrevH));
	if(mpBtnViewRawCode)
		mpBtnViewRawCode->SetPosition(cVector3f(cMath::Max(100.0f, fRInnerW - 92.0f), 2.0f, 1.0f));
	mpLblInspPreview->SetSize(cVector2f(fRInnerW - 12.0f, fPrevH - 28.0f));
}

void cScriptNodeWorkspace::SetVisible(bool abVisible)
{
	mbVisible = abVisible;
	if(mpRootFrame)
	{
		mpRootFrame->SetVisible(abVisible);
		mpRootFrame->SetEnabled(abVisible);
	}
	if(!abVisible)
	{
		CloseQuickAddPopup(false);
		if(mpSet && mpCanvasFrame && mpSet->GetAttentionWidget() == mpCanvasFrame)
			mpSet->SetAttentionWidget(NULL);
		mbDraggingNode = false;
		mbDraggingGroup = false;
		mbResizingSticky = false;
		mlResizeStickyNodeId = -1;
		mbDraggingMinimap = false;
		mbBoxSelecting = false;
		mbPanning = false;
		mbWiring = false;
		mbPaletteDragPending = false;
		mbPaletteDragging = false;
	}
}

void cScriptNodeWorkspace::SetCodeFont(iFontData* apCodeFont)
{
	mpCodeFont = apCodeFont;
	if(mpLblInspPreview && mpCodeFont)
		mpLblInspPreview->SetDefaultFontType(mpCodeFont);
}

void cScriptNodeWorkspace::ApplyTheme()
{
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	if(mpRootFrame)        mpRootFrame->SetBackGroundColor(pal.mBackdrop);
	if(mpLeftFrame)        mpLeftFrame->SetBackGroundColor(pal.mPanelSurface);
	if(mpLeftDiv)          mpLeftDiv->SetBackGroundColor(pal.mBorderSubtle);
	if(mpNodeListCanvas)   mpNodeListCanvas->SetBackGroundColor(pal.mInputWell);
	if(mpCenterBar)        mpCenterBar->SetBackGroundColor(pal.mHeaderBar);
	if(mpCenterBarDiv)     mpCenterBarDiv->SetBackGroundColor(pal.mBorderSubtle);
	if(mpCenterSep1)       mpCenterSep1->SetBackGroundColor(pal.mBorderStrong);
	if(mpCenterSep2)       mpCenterSep2->SetBackGroundColor(pal.mBorderStrong);
	if(mpCanvasFrame)      mpCanvasFrame->SetBackGroundColor(pal.mCodeBG);
	if(mpRightFrame)       mpRightFrame->SetBackGroundColor(pal.mPanelSurface);
	if(mpRightDiv)         mpRightDiv->SetBackGroundColor(pal.mBorderSubtle);
	if(mpLblNodeDesc)      mpLblNodeDesc->SetDefaultFontColor(pal.mTextMuted);
	if(mpLblTemplateDesc)  mpLblTemplateDesc->SetDefaultFontColor(pal.mTextMuted);
	if(mpLblCanvasHint)    mpLblCanvasHint->SetDefaultFontColor(pal.mTextMuted);
	if(mpLblInspHeader)    mpLblInspHeader->SetDefaultFontColor(pal.mAccent);
	if(mpLblInspDesc)      mpLblInspDesc->SetDefaultFontColor(pal.mTextMuted);
	if(mpQuickAddFrame)    mpQuickAddFrame->SetBackGroundColor(pal.mCardSurface);
	if(mpQuickAddTitle)    mpQuickAddTitle->SetDefaultFontColor(pal.mAccent);
	if(mpInspPreviewFrame) mpInspPreviewFrame->SetBackGroundColor(pal.mCodeBG);
	if(mpLblInspPreviewHdr) mpLblInspPreviewHdr->SetDefaultFontColor(pal.mAccent);
	if(mpLblInspPreview)
	{
		float fLum = pal.mCodeBG.r * 0.299f + pal.mCodeBG.g * 0.587f + pal.mCodeBG.b * 0.114f;
		mpLblInspPreview->SetDefaultFontColor(fLum > 0.52f ? cColor(0.10f, 0.36f, 0.78f, 1.0f) : cColor(0.55f, 0.85f, 0.98f, 1.0f));
	}
	for(size_t i = 0; i < mvInspectorRows.size(); ++i)
	{
		if(mvInspectorRows[i].mpLabel)
			mvInspectorRows[i].mpLabel->SetDefaultFontColor(pal.mTextPrimary);
	}
}

//--------------------------------------------------------------------
// Coordinate Math & Hit Testing
//--------------------------------------------------------------------

cVector2f cScriptNodeWorkspace::WorldToCanvas(const cVector2f& avWorld) const
{
	return cVector2f((avWorld.x - mvPan.x) * mfZoom, (avWorld.y - mvPan.y) * mfZoom);
}

cVector2f cScriptNodeWorkspace::CanvasToWorld(const cVector2f& avCanvas) const
{
	return cVector2f(avCanvas.x / mfZoom + mvPan.x, avCanvas.y / mfZoom + mvPan.y);
}

cVector2f cScriptNodeWorkspace::GetNodeSizeWorld(const cScriptNode& aNode) const
{
	if(aNode.msTypeId == "Reroute")
		return cVector2f(28.0f, 28.0f);
	if(aNode.msTypeId == "StickyNote")
	{
		float fW = (aNode.mfCustomW > 10.0f) ? cMath::Clamp(aNode.mfCustomW, 170.0f, 640.0f) : 236.0f;
		float fH = (aNode.mfCustomH > 10.0f) ? cMath::Clamp(aNode.mfCustomH, 92.0f, 480.0f) : 128.0f;
		return cVector2f(fW, fH);
	}

	const cScriptNodeDef* pDef = cScriptNodeGraph::FindNodeDef(aNode.msTypeId);
	int lPins = pDef ? (int)pDef->mvOutPinLabels.size() : 1;
	int lParams = pDef ? cMath::Min((int)pDef->mvParams.size(), 3) : 0;
	int lRows = cMath::Max(lPins, cMath::Max(1, lParams));
	float fH = kNodeHdrH + 14.0f + lRows * kPinRowH + 8.0f;
	return cVector2f(kNodeW, fH);
}

cVector2f cScriptNodeWorkspace::GetInputPinWorldPos(const cScriptNode& aNode) const
{
	if(aNode.msTypeId == "Reroute")
		return cVector2f(aNode.mfX - 2.0f, aNode.mfY + 14.0f);
	return cVector2f(aNode.mfX, aNode.mfY + kPinStartY);
}

cVector2f cScriptNodeWorkspace::GetOutputPinWorldPos(const cScriptNode& aNode, int alPinIdx) const
{
	if(aNode.msTypeId == "Reroute")
		return cVector2f(aNode.mfX + 30.0f, aNode.mfY + 14.0f);
	return cVector2f(aNode.mfX + kNodeW, aNode.mfY + kPinStartY + alPinIdx * kPinRowH);
}

bool cScriptNodeWorkspace::IsNodeSelected(int alNodeId) const
{
	return msetSelectedNodeIds.count(alNodeId) > 0;
}

bool cScriptNodeWorkspace::IsNodeInBoxPreview(const cScriptNode& aNode) const
{
	if(!mbBoxSelecting) return false;
	float x0 = cMath::Min(mvBoxStartWorld.x, mvBoxCurWorld.x);
	float y0 = cMath::Min(mvBoxStartWorld.y, mvBoxCurWorld.y);
	float x1 = cMath::Max(mvBoxStartWorld.x, mvBoxCurWorld.x);
	float y1 = cMath::Max(mvBoxStartWorld.y, mvBoxCurWorld.y);
	cVector2f vSz = GetNodeSizeWorld(aNode);
	return !(aNode.mfX + vSz.x < x0 || aNode.mfX > x1 || aNode.mfY + vSz.y < y0 || aNode.mfY > y1);
}

void cScriptNodeWorkspace::FitGroupBounds(cScriptNodeGroup& aGroup) const
{
	bool bAny = false;
	float fMinX = 0, fMinY = 0, fMaxX = 0, fMaxY = 0;
	for(size_t i = 0; i < aGroup.mvMemberNodeIds.size(); ++i)
	{
		const cScriptNode* pNode = mGraph.FindNode(aGroup.mvMemberNodeIds[i]);
		if(pNode == NULL) continue;
		cVector2f vSz = GetNodeSizeWorld(*pNode);
		if(!bAny)
		{
			fMinX = pNode->mfX;
			fMinY = pNode->mfY;
			fMaxX = pNode->mfX + vSz.x;
			fMaxY = pNode->mfY + vSz.y;
			bAny = true;
		}
		else
		{
			if(pNode->mfX < fMinX) fMinX = pNode->mfX;
			if(pNode->mfY < fMinY) fMinY = pNode->mfY;
			if(pNode->mfX + vSz.x > fMaxX) fMaxX = pNode->mfX + vSz.x;
			if(pNode->mfY + vSz.y > fMaxY) fMaxY = pNode->mfY + vSz.y;
		}
	}
	if(bAny)
	{
		aGroup.mfX = fMinX - kGroupPadX;
		aGroup.mfY = fMinY - kGroupPadTop;
		aGroup.mfW = cMath::Max(220.0f, (fMaxX - fMinX) + kGroupPadX * 2.0f);
		aGroup.mfH = cMath::Max(120.0f, (fMaxY - fMinY) + kGroupPadTop + kGroupPadBot);
	}
}

void cScriptNodeWorkspace::FitAllGroupBounds()
{
	std::vector<cScriptNodeGroup>& vGrps = mGraph.GetGroups();
	for(size_t i = 0; i < vGrps.size(); ++i)
		FitGroupBounds(vGrps[i]);
}

void cScriptNodeWorkspace::SelectSingleNode(int alNodeId)
{
	msetSelectedNodeIds.clear();
	mlSelectedGroupId = -1;
	if(alNodeId >= 0)
		msetSelectedNodeIds.insert(alNodeId);
	mlSelectedNodeId = alNodeId;
	RebuildInspector();
}

void cScriptNodeWorkspace::SelectGroup(int alGroupId)
{
	msetSelectedNodeIds.clear();
	mlSelectedNodeId = -1;
	mlSelectedGroupId = alGroupId;
	RebuildInspector();
}

void cScriptNodeWorkspace::ClearSelection()
{
	bool bHadAny = (!msetSelectedNodeIds.empty() || mlSelectedNodeId >= 0 || mlSelectedGroupId >= 0);
	msetSelectedNodeIds.clear();
	mlSelectedNodeId = -1;
	mlSelectedGroupId = -1;
	if(bHadAny)
		RebuildInspector();
}

void cScriptNodeWorkspace::GroupSelectedNodes()
{
	if(msetSelectedNodeIds.empty()) return;

	std::vector<int> vIds(msetSelectedNodeIds.begin(), msetSelectedNodeIds.end());

	// Pick default color from the first selected node's category accent
	cColor colFrame(0.231f, 0.510f, 0.965f, 1.0f);
	if(const cScriptNode* pFirst = mGraph.FindNode(vIds[0]))
	{
		if(const cScriptNodeDef* pDef = cScriptNodeGraph::FindNodeDef(pFirst->msTypeId))
			colFrame = cScriptNodeGraph::GetCategoryAccentColor(pDef->mCategory);
	}

	PushUndo();
	tString sTitle = "Group " + cString::ToString((int)mGraph.GetGroups().size() + 1);
	cScriptNodeGroup* pGrp = mGraph.CreateGroup(sTitle, vIds, colFrame);
	if(pGrp)
	{
		FitAllGroupBounds();
		SelectGroup(pGrp->mlId);
		NotifyGraphModified();
	}
}

void cScriptNodeWorkspace::UngroupSelected()
{
	if(mlSelectedGroupId >= 0)
	{
		PushUndo();
		if(mGraph.RemoveGroup(mlSelectedGroupId, false))
		{
			mlSelectedGroupId = -1;
			RebuildInspector();
			NotifyGraphModified();
		}
		return;
	}

	if(!msetSelectedNodeIds.empty())
	{
		PushUndo();
		bool bChanged = false;
		for(std::set<int>::const_iterator it = msetSelectedNodeIds.begin(); it != msetSelectedNodeIds.end(); ++it)
		{
			if(mGraph.FindGroupForNode(*it) != NULL)
			{
				mGraph.RemoveNodeFromAllGroups(*it);
				bChanged = true;
			}
		}
		if(bChanged)
		{
			// Remove any groups that became completely empty
			std::vector<cScriptNodeGroup>& vGrps = mGraph.GetGroups();
			for(size_t i = vGrps.size(); i > 0; --i)
			{
				if(vGrps[i - 1].mvMemberNodeIds.empty())
					vGrps.erase(vGrps.begin() + (i - 1));
			}
			FitAllGroupBounds();
			NotifyGraphModified();
		}
	}
}

void cScriptNodeWorkspace::SelectAllNodes()
{
	msetSelectedNodeIds.clear();
	mlSelectedGroupId = -1;
	const std::vector<cScriptNode>& v = mGraph.GetNodes();
	for(size_t i = 0; i < v.size(); ++i)
		msetSelectedNodeIds.insert(v[i].mlId);
	mlSelectedNodeId = (msetSelectedNodeIds.size() == 1) ? *msetSelectedNodeIds.begin() : -1;
	RebuildInspector();
}

void cScriptNodeWorkspace::AlignSelectedNodes(bool abStackVertically)
{
	if(msetSelectedNodeIds.size() < 2) return;
	PushUndo();

	std::vector<cScriptNode*> vSel;
	float fMinX = 1e9f, fMinY = 1e9f;
	for(std::set<int>::const_iterator it = msetSelectedNodeIds.begin(); it != msetSelectedNodeIds.end(); ++it)
	{
		if(cScriptNode* pN = mGraph.FindNode(*it))
		{
			vSel.push_back(pN);
			if(pN->mfX < fMinX) fMinX = pN->mfX;
			if(pN->mfY < fMinY) fMinY = pN->mfY;
		}
	}
	if(vSel.size() < 2) return;

	std::sort(vSel.begin(), vSel.end(), [](const cScriptNode* a, const cScriptNode* b)
	{
		if(a->mfY != b->mfY) return a->mfY < b->mfY;
		return a->mfX < b->mfX;
	});

	float fCurY = floorf(fMinY / 10.0f + 0.5f) * 10.0f;
	float fSnapX = floorf(fMinX / 10.0f + 0.5f) * 10.0f;
	for(size_t i = 0; i < vSel.size(); ++i)
	{
		vSel[i]->mfX = fSnapX;
		if(abStackVertically)
		{
			vSel[i]->mfY = fCurY;
			fCurY += floorf((GetNodeSizeWorld(*vSel[i]).y + 22.0f) / 10.0f + 0.5f) * 10.0f;
		}
	}

	FitAllGroupBounds();
	NotifyGraphModified();
}

void cScriptNodeWorkspace::AlignSelectedNodesTop()
{
	if(msetSelectedNodeIds.size() < 2) return;
	PushUndo();

	std::vector<cScriptNode*> vSel;
	float fMinX = 1e9f, fMinY = 1e9f;
	for(std::set<int>::const_iterator it = msetSelectedNodeIds.begin(); it != msetSelectedNodeIds.end(); ++it)
	{
		if(cScriptNode* pN = mGraph.FindNode(*it))
		{
			vSel.push_back(pN);
			if(pN->mfX < fMinX) fMinX = pN->mfX;
			if(pN->mfY < fMinY) fMinY = pN->mfY;
		}
	}
	if(vSel.size() < 2) return;

	std::sort(vSel.begin(), vSel.end(), [](const cScriptNode* a, const cScriptNode* b)
	{
		if(a->mfX != b->mfX) return a->mfX < b->mfX;
		return a->mfY < b->mfY;
	});

	float fSnapY = floorf(fMinY / 10.0f + 0.5f) * 10.0f;
	float fCurX = floorf(fMinX / 10.0f + 0.5f) * 10.0f;
	for(size_t i = 0; i < vSel.size(); ++i)
	{
		vSel[i]->mfY = fSnapY;
		vSel[i]->mfX = fCurX;
		fCurX += floorf((GetNodeSizeWorld(*vSel[i]).x + 44.0f) / 10.0f + 0.5f) * 10.0f;
	}

	FitAllGroupBounds();
	NotifyGraphModified();
	ShowToast("Aligned & distributed selection horizontally");
}

void cScriptNodeWorkspace::AutoArrangeGraph()
{
	std::vector<cScriptNode>& vNodes = mGraph.GetNodes();
	if(vNodes.empty()) return;

	// Separate Sticky Notes from logic nodes
	bool bHasLogicNodes = false;
	for(size_t i = 0; i < vNodes.size(); ++i)
		if(vNodes[i].msTypeId != "StickyNote") { bHasLogicNodes = true; break; }
	if(!bHasLogicNodes) return;

	PushUndo();

	std::vector<int> vRoots;
	std::set<int> setHasIncoming;
	const std::vector<cScriptNodeLink>& vLinks = mGraph.GetLinks();
	for(size_t i = 0; i < vLinks.size(); ++i)
		setHasIncoming.insert(vLinks[i].mlToNodeId);

	for(size_t i = 0; i < vNodes.size(); ++i)
	{
		if(vNodes[i].msTypeId == "StickyNote") continue;
		const cScriptNodeDef* pDef = cScriptNodeGraph::FindNodeDef(vNodes[i].msTypeId);
		if((pDef && pDef->mbIsEvent) || setHasIncoming.count(vNodes[i].mlId) == 0)
			vRoots.push_back(vNodes[i].mlId);
	}

	// Sort roots top-to-bottom by their existing Y so relative story flow is preserved
	std::sort(vRoots.begin(), vRoots.end(), [this](int a, int b)
	{
		const cScriptNode* pA = mGraph.FindNode(a);
		const cScriptNode* pB = mGraph.FindNode(b);
		if(pA == NULL || pB == NULL) return a < b;
		if(cMath::Abs(pA->mfY - pB->mfY) > 10.0f) return pA->mfY < pB->mfY;
		return pA->mfX < pB->mfX;
	});

	std::set<int> setPlaced;
	float fCompTopY = 40.0f;
	const float fColStepX = 268.0f;
	const float fRowGapY = 26.0f;
	const float fCompGapY = 88.0f;

	auto LayoutFromRoot = [&](int alRootId)
	{
		if(setPlaced.count(alRootId) > 0) return;

		// BFS discovery + longest-path column relaxation (capped to prevent cycle runaway)
		std::map<int, int> mapCol;
		std::vector<int> vCompNodes;
		vCompNodes.push_back(alRootId);
		mapCol[alRootId] = 0;
		setPlaced.insert(alRootId);

		size_t qHead = 0;
		while(qHead < vCompNodes.size())
		{
			int lCur = vCompNodes[qHead++];
			int lCol = mapCol[lCur];
			const cScriptNode* pCur = mGraph.FindNode(lCur);
			const cScriptNodeDef* pDef = pCur ? cScriptNodeGraph::FindNodeDef(pCur->msTypeId) : NULL;
			int lPins = pDef ? (int)pDef->mvOutPinLabels.size() : 1;
			for(int p = 0; p < lPins; ++p)
			{
				std::vector<int> vNext = mGraph.GetTargetNodesForPin(lCur, p);
				for(size_t k = 0; k < vNext.size(); ++k)
				{
					int lTid = vNext[k];
					if(setPlaced.count(lTid) == 0)
					{
						setPlaced.insert(lTid);
						mapCol[lTid] = lCol + 1;
						vCompNodes.push_back(lTid);
					}
				}
			}
		}

		// Relax column indices for diamond/join graphs (longest path, bounded by component size)
		int lMaxIter = (int)vCompNodes.size();
		for(int iter = 0; iter < lMaxIter; ++iter)
		{
			bool bChanged = false;
			for(size_t i = 0; i < vLinks.size(); ++i)
			{
				std::map<int, int>::iterator itF = mapCol.find(vLinks[i].mlFromNodeId);
				std::map<int, int>::iterator itT = mapCol.find(vLinks[i].mlToNodeId);
				if(itF != mapCol.end() && itT != mapCol.end())
				{
					if(itF->second + 1 > itT->second && itF->second + 1 < lMaxIter)
					{
						itT->second = itF->second + 1;
						bChanged = true;
					}
				}
			}
			if(!bChanged) break;
		}

		int lMaxCol = 0;
		for(size_t i = 0; i < vCompNodes.size(); ++i)
			if(mapCol[vCompNodes[i]] > lMaxCol) lMaxCol = mapCol[vCompNodes[i]];

		// Group nodes by column and lay out cleanly left-to-right
		std::vector<std::vector<int> > vvCols((size_t)lMaxCol + 1);
		for(size_t i = 0; i < vCompNodes.size(); ++i)
			vvCols[(size_t)mapCol[vCompNodes[i]]].push_back(vCompNodes[i]);

		float fCompMaxBottom = fCompTopY + 90.0f;
		for(int c = 0; c <= lMaxCol; ++c)
		{
			float fCurY = fCompTopY;
			for(size_t r = 0; r < vvCols[c].size(); ++r)
			{
				cScriptNode* pN = mGraph.FindNode(vvCols[c][r]);
				if(pN == NULL) continue;
				cVector2f vSz = GetNodeSizeWorld(*pN);
				float fNodeX = 40.0f + c * fColStepX;
				if(pN->msTypeId == "Reroute")
					fNodeX += (kNodeW - vSz.x) * 0.5f;
				pN->mfX = floorf(fNodeX / 10.0f + 0.5f) * 10.0f;
				pN->mfY = floorf(fCurY / 10.0f + 0.5f) * 10.0f;
				fCurY += floorf((vSz.y + fRowGapY) / 10.0f + 0.5f) * 10.0f;
				if(fCurY > fCompMaxBottom) fCompMaxBottom = fCurY;
			}
		}
		fCompTopY = floorf((fCompMaxBottom + fCompGapY) / 10.0f + 0.5f) * 10.0f;
	};

	for(size_t i = 0; i < vRoots.size(); ++i)
		LayoutFromRoot(vRoots[i]);

	// Any cycle-only nodes not reached from a root
	for(size_t i = 0; i < vNodes.size(); ++i)
	{
		if(vNodes[i].msTypeId == "StickyNote") continue;
		if(setPlaced.count(vNodes[i].mlId) == 0)
			LayoutFromRoot(vNodes[i].mlId);
	}

	// Keep grouped Sticky Notes neatly tucked beside their group's logic nodes
	std::vector<cScriptNodeGroup>& vGrps = mGraph.GetGroups();
	for(size_t gi = 0; gi < vGrps.size(); ++gi)
	{
		float fMinX = 1e9f, fMaxY = -1e9f;
		bool bHasLogic = false;
		std::vector<cScriptNode*> vGrpNotes;
		for(size_t mi = 0; mi < vGrps[gi].mvMemberNodeIds.size(); ++mi)
		{
			cScriptNode* pN = mGraph.FindNode(vGrps[gi].mvMemberNodeIds[mi]);
			if(pN == NULL) continue;
			if(pN->msTypeId == "StickyNote") vGrpNotes.push_back(pN);
			else
			{
				cVector2f vSz = GetNodeSizeWorld(*pN);
				if(pN->mfX < fMinX) fMinX = pN->mfX;
				if(pN->mfY + vSz.y > fMaxY) fMaxY = pN->mfY + vSz.y;
				bHasLogic = true;
			}
		}
		if(bHasLogic && !vGrpNotes.empty())
		{
			float fNoteX = fMinX;
			float fNoteY = floorf((fMaxY + 20.0f) / 10.0f + 0.5f) * 10.0f;
			for(size_t ni = 0; ni < vGrpNotes.size(); ++ni)
			{
				vGrpNotes[ni]->mfX = fNoteX;
				vGrpNotes[ni]->mfY = fNoteY;
				fNoteX += GetNodeSizeWorld(*vGrpNotes[ni]).x + 20.0f;
			}
		}
	}

	FitAllGroupBounds();
	FitView();
	NotifyGraphModified();
	ShowToast("Graph auto-arranged cleanly!");
}

void cScriptNodeWorkspace::AddStickyNoteAtCursor()
{
	cVector2f vLocal = mvLastCanvasMouseLocal;
	if(mpCanvasFrame)
	{
		cVector2f vSz = mpCanvasFrame->GetSize();
		if(vLocal.x < 10.0f || vLocal.y < 10.0f || vLocal.x > vSz.x - 10.0f || vLocal.y > vSz.y - 10.0f)
			vLocal = vSz * 0.5f;
	}
	cVector2f vWorld = CanvasToWorld(vLocal);
	float fX = floorf((vWorld.x - 118.0f) / 10.0f + 0.5f) * 10.0f;
	float fY = floorf((vWorld.y - 64.0f) / 10.0f + 0.5f) * 10.0f;

	PushUndo();
	if(cScriptNode* pNote = mGraph.AddNode("StickyNote", fX, fY))
	{
		SelectSingleNode(pNote->mlId);
		NotifyGraphModified();
		ShowToast("Sticky Note added (drag bottom-right corner to resize)");
	}
}

void cScriptNodeWorkspace::InsertRerouteOnWire(int alLinkIdx, const cVector2f& avWorldPos)
{
	if(alLinkIdx < 0 || alLinkIdx >= (int)mGraph.GetLinks().size()) return;
	PushUndo();
	cScriptNodeLink l = mGraph.GetLinks()[alLinkIdx];
	mGraph.RemoveLink(l.mlFromNodeId, l.mlFromPinIdx, l.mlToNodeId);
	float fRx = floorf((avWorldPos.x - 14.0f) / 10.0f + 0.5f) * 10.0f;
	float fRy = floorf((avWorldPos.y - 14.0f) / 10.0f + 0.5f) * 10.0f;
	if(cScriptNode* pDot = mGraph.AddNode("Reroute", fRx, fRy))
	{
		mGraph.Connect(l.mlFromNodeId, l.mlFromPinIdx, pDot->mlId);
		mGraph.Connect(pDot->mlId, 0, l.mlToNodeId);
		SelectSingleNode(pDot->mlId);
	}
	mlHoveredLinkIdx = -1;
	NotifyGraphModified();
}

void cScriptNodeWorkspace::CenterCameraOnNode(int alNodeId)
{
	const cScriptNode* pN = mGraph.FindNode(alNodeId);
	if(pN == NULL || mpCanvasFrame == NULL) return;
	cVector2f vSz = mpCanvasFrame->GetSize();
	cVector2f vNSz = GetNodeSizeWorld(*pN);
	cVector2f vCenter(pN->mfX + vNSz.x * 0.5f, pN->mfY + vNSz.y * 0.5f);
	mvPan.x = vCenter.x - (vSz.x * 0.5f) / mfZoom;
	mvPan.y = vCenter.y - (vSz.y * 0.5f) / mfZoom;
}

void cScriptNodeWorkspace::ShowToast(const tString& asMsg, float afDur)
{
	msToastText = asMsg;
	mfToastTimer = afDur;
}

void cScriptNodeWorkspace::ValidateGraph()
{
	mmapValidation.clear();
	mlErrorCount = 0;
	mlWarningCount = 0;

	const std::vector<cScriptNode>& vNodes = mGraph.GetNodes();
	const std::vector<cScriptNodeLink>& vLinks = mGraph.GetLinks();

	std::set<int> setHasIn;
	std::set<int> setHasOut;
	std::map<int, std::vector<int> > mapOutAdj;
	for(size_t i = 0; i < vLinks.size(); ++i)
	{
		setHasOut.insert(vLinks[i].mlFromNodeId);
		setHasIn.insert(vLinks[i].mlToNodeId);
		mapOutAdj[vLinks[i].mlFromNodeId].push_back(vLinks[i].mlToNodeId);
	}

	// BFS reachability from all non-StickyNote Event roots (catches disconnected chains & cycles!)
	std::set<int> setReachable;
	{
		std::vector<int> vQ;
		for(size_t i = 0; i < vNodes.size(); ++i)
		{
			if(vNodes[i].msTypeId == "StickyNote") continue;
			const cScriptNodeDef* pDef = cScriptNodeGraph::FindNodeDef(vNodes[i].msTypeId);
			if(pDef && pDef->mbIsEvent)
			{
				setReachable.insert(vNodes[i].mlId);
				vQ.push_back(vNodes[i].mlId);
			}
		}
		for(size_t h = 0; h < vQ.size(); ++h)
		{
			std::map<int, std::vector<int> >::const_iterator itA = mapOutAdj.find(vQ[h]);
			if(itA == mapOutAdj.end()) continue;
			for(size_t k = 0; k < itA->second.size(); ++k)
			{
				if(setReachable.insert(itA->second[k]).second)
					vQ.push_back(itA->second[k]);
			}
		}
	}

	// Build fast lookup sets for currently open Map Objects & Event Sequences
	bool bHasMapData = !mvAllMapObjects.empty();
	std::set<tString> setMapNames;
	for(size_t i = 0; i < mvAllMapObjects.size(); ++i)
		setMapNames.insert(mvAllMapObjects[i].msName);

	std::set<tString> setEventNames;
	for(size_t i = 0; i < mvEventSequenceNames.size(); ++i)
		setEventNames.insert(mvEventSequenceNames[i]);

	for(size_t i = 0; i < vNodes.size(); ++i)
	{
		const cScriptNode& n = vNodes[i];
		if(n.msTypeId == "StickyNote") continue;
		const cScriptNodeDef* pDef = cScriptNodeGraph::FindNodeDef(n.msTypeId);
		if(pDef == NULL) continue;

		sNodeValidationInfo info;
		auto AddErr = [&](const tString& asMsg)
		{
			info.mlSeverity = 2;
			info.mvMessages.push_back("ERROR: " + asMsg);
		};
		auto AddWarn = [&](const tString& asMsg)
		{
			if(info.mlSeverity < 1) info.mlSeverity = 1;
			info.mvMessages.push_back("WARN: " + asMsg);
		};

		// 1. Connectivity checks
		if(!pDef->mbIsEvent)
		{
			if(setHasIn.count(n.mlId) == 0)
				AddWarn("Disconnected node (no incoming wire - will never run)");
			else if(setReachable.count(n.mlId) == 0)
				AddWarn("Unreachable from any Event trigger (will never run)");
		}
		else
		{
			if(setHasOut.count(n.mlId) == 0)
				AddWarn("Event trigger has no connected actions");
		}

		// 2. Parameter validation against live Map Objects & Event Sequences
		for(size_t p = 0; p < pDef->mvParams.size(); ++p)
		{
			const cScriptNodeParamDef& pd = pDef->mvParams[p];
			tString sVal = (p < n.mvParamValues.size()) ? n.mvParamValues[p] : pd.msDefaultValue;

			bool bIsMapKind = (pd.mKind == eScriptParam_MapAny || pd.mKind == eScriptParam_MapArea ||
							   pd.mKind == eScriptParam_MapEntity || pd.mKind == eScriptParam_MapLight ||
							   pd.mKind == eScriptParam_MapSound || pd.mKind == eScriptParam_MapPathNode);
			if(bIsMapKind)
			{
				if(sVal.empty())
				{
					AddErr(pd.msLabel + " is empty");
				}
				else if(bHasMapData && sVal != "Player" && setMapNames.count(sVal) == 0)
				{
					// Don't flag StopSound IDs or RemoveItem/OnUseItem inventory item names as hard errors
					bool bDynamicInventoryItem = (n.msTypeId == "RemoveItem" || (n.msTypeId == "OnUseItem" && pd.msKey == "item"));
					if(pd.mKind == eScriptParam_MapSound || bDynamicInventoryItem)
						AddWarn(pd.msLabel + " '" + sVal + "' not found in open map");
					else
						AddErr(pd.msLabel + " '" + sVal + "' not found in open map");
				}
			}
			else if(pd.mKind == eScriptParam_EventSequence)
			{
				if(sVal.empty())
					AddErr("Event Sequence name is empty");
				else if(setEventNames.count(sVal) == 0)
					AddErr("Event Sequence '" + sVal + "' does not exist in Event Creator");
			}
			else if(pd.mKind == eScriptParam_String)
			{
				// Check required identifiers (skip optional fields; require custom_event when OverlayMask is Custom)
				bool bCustomMaskNeeded = (n.msTypeId == "OverlayMask" && pd.msKey == "custom_event" &&
										  !n.mvParamValues.empty() && n.mvParamValues[0] == "Custom");
				bool bOptional = (pd.msKey == "sound_name" || pd.msKey == "icon" ||
								  pd.msKey == "start_sound" || pd.msKey == "end_sound" || pd.msKey == "anim" ||
								  (pd.msKey == "custom_event" && !bCustomMaskNeeded) || pd.msKey == "sound");
				if(!bOptional && sVal.empty())
					AddErr(pd.msLabel + " is empty");
			}
			else if(pd.mKind == eScriptParam_LangEntry || pd.mKind == eScriptParam_LangCategory)
			{
				if(sVal.empty())
					AddWarn(pd.msLabel + " is empty");
			}
		}

		if(info.mlSeverity > 0)
		{
			mmapValidation[n.mlId] = info;
			if(info.mlSeverity == 2) ++mlErrorCount;
			else ++mlWarningCount;
		}
	}
}

void cScriptNodeWorkspace::SyncToolbarBadges()
{
	if(mpBtnMinimap)
		mpBtnMinimap->SetPressed(mbShowMinimap, false);
	if(mpBtnDebugTrace)
		mpBtnDebugTrace->SetPressed(mGraph.IsDebugTraceEnabled(), false);
	if(mpBtnIssues)
	{
		if(mlErrorCount == 0 && mlWarningCount == 0)
		{
			mpBtnIssues->SetText(_W("Issues: 0"));
			mpBtnIssues->SetAccentColor(cColor(0.18f, 0.82f, 0.50f, 1.0f));
		}
		else if(mlErrorCount > 0 && mlWarningCount > 0)
		{
			mpBtnIssues->SetText(cString::ToStringW(mlErrorCount) + _W(" Err, ") + cString::ToStringW(mlWarningCount) + _W(" Warn"));
			mpBtnIssues->SetAccentColor(cColor(0.92f, 0.28f, 0.34f, 1.0f));
		}
		else if(mlErrorCount > 0)
		{
			mpBtnIssues->SetText(_W("Errors: ") + cString::ToStringW(mlErrorCount));
			mpBtnIssues->SetAccentColor(cColor(0.92f, 0.28f, 0.34f, 1.0f));
		}
		else
		{
			mpBtnIssues->SetText(_W("Warnings: ") + cString::ToStringW(mlWarningCount));
			mpBtnIssues->SetAccentColor(cColor(0.96f, 0.68f, 0.18f, 1.0f));
		}
	}
}

void cScriptNodeWorkspace::JumpToNextIssue()
{
	ValidateGraph();
	SyncToolbarBadges();

	if(mmapValidation.empty())
	{
		ShowToast("Graph Validator: 0 errors, 0 warnings - all clear!");
		return;
	}

	// Collect errors first, then warnings
	std::vector<int> vIds;
	for(std::map<int, sNodeValidationInfo>::const_iterator it = mmapValidation.begin(); it != mmapValidation.end(); ++it)
		if(it->second.mlSeverity == 2) vIds.push_back(it->first);
	for(std::map<int, sNodeValidationInfo>::const_iterator it = mmapValidation.begin(); it != mmapValidation.end(); ++it)
		if(it->second.mlSeverity == 1) vIds.push_back(it->first);

	if(vIds.empty()) return;
	mlIssueCycleIdx = (mlIssueCycleIdx + 1) % (int)vIds.size();
	int lTargetId = vIds[mlIssueCycleIdx];
	SelectSingleNode(lTargetId);
	CenterCameraOnNode(lTargetId);

	const sNodeValidationInfo& inf = mmapValidation[lTargetId];
	tString sSummary = inf.mvMessages.empty() ? "Issue found" : inf.mvMessages[0];
	ShowToast("[" + cString::ToString(mlIssueCycleIdx + 1) + "/" + cString::ToString((int)vIds.size()) + "] " + sSummary, 3.0f);
}

void cScriptNodeWorkspace::ToggleDebugTrace()
{
	PushUndo();
	bool bNext = !mGraph.IsDebugTraceEnabled();
	mGraph.SetDebugTraceEnabled(bNext);
	SyncToolbarBadges();
	UpdateInspectorPreview();
	NotifyGraphModified();
	ShowToast(bNext
		? "Debug Trace ON: AddDebugMessage() injected into compiled HPS!"
		: "Debug Trace OFF: Clean production HPS generated");
}

int cScriptNodeWorkspace::HitTestStickyResizeHandle(const cVector2f& avWorld) const
{
	int lTopNode = HitTestNode(avWorld);
	const std::vector<cScriptNode>& v = mGraph.GetNodes();
	for(int i = (int)v.size() - 1; i >= 0; --i)
	{
		if(v[i].msTypeId != "StickyNote") continue;
		if(lTopNode >= 0 && lTopNode != v[i].mlId) continue;
		cVector2f vSz = GetNodeSizeWorld(v[i]);
		float fGrip = 18.0f / cMath::Max(0.4f, mfZoom);
		if(avWorld.x >= v[i].mfX + vSz.x - fGrip && avWorld.x <= v[i].mfX + vSz.x + 4.0f &&
		   avWorld.y >= v[i].mfY + vSz.y - fGrip && avWorld.y <= v[i].mfY + vSz.y + 4.0f)
		{
			return v[i].mlId;
		}
	}
	return -1;
}

bool cScriptNodeWorkspace::GetMinimapRect(cVector2f& avOutPos, cVector2f& avOutSize, cVector2f& avOutWorldMin, cVector2f& avOutWorldMax) const
{
	if(!mbShowMinimap || mpCanvasFrame == NULL) return false;
	cVector2f vCSz = mpCanvasFrame->GetSize();
	if(vCSz.x < 340.0f || vCSz.y < 220.0f) return false;

	const float fMapW = 188.0f;
	const float fMapH = 122.0f;
	avOutSize = cVector2f(fMapW, fMapH);
	avOutPos = cVector2f(vCSz.x - fMapW - 12.0f, vCSz.y - fMapH - 12.0f);

	// Compute world bounding box encompassing all nodes, groups, and current camera viewport
	float fMinX = mvPan.x;
	float fMinY = mvPan.y;
	float fMaxX = mvPan.x + vCSz.x / mfZoom;
	float fMaxY = mvPan.y + vCSz.y / mfZoom;

	const std::vector<cScriptNode>& vNodes = mGraph.GetNodes();
	for(size_t i = 0; i < vNodes.size(); ++i)
	{
		cVector2f ns = GetNodeSizeWorld(vNodes[i]);
		if(vNodes[i].mfX < fMinX) fMinX = vNodes[i].mfX;
		if(vNodes[i].mfY < fMinY) fMinY = vNodes[i].mfY;
		if(vNodes[i].mfX + ns.x > fMaxX) fMaxX = vNodes[i].mfX + ns.x;
		if(vNodes[i].mfY + ns.y > fMaxY) fMaxY = vNodes[i].mfY + ns.y;
	}
	const std::vector<cScriptNodeGroup>& vGrps = mGraph.GetGroups();
	for(size_t i = 0; i < vGrps.size(); ++i)
	{
		if(vGrps[i].mfX < fMinX) fMinX = vGrps[i].mfX;
		if(vGrps[i].mfY < fMinY) fMinY = vGrps[i].mfY;
		if(vGrps[i].mfX + vGrps[i].mfW > fMaxX) fMaxX = vGrps[i].mfX + vGrps[i].mfW;
		if(vGrps[i].mfY + vGrps[i].mfH > fMaxY) fMaxY = vGrps[i].mfY + vGrps[i].mfH;
	}

	float fPadX = cMath::Max(120.0f, (fMaxX - fMinX) * 0.12f);
	float fPadY = cMath::Max(100.0f, (fMaxY - fMinY) * 0.12f);
	avOutWorldMin = cVector2f(fMinX - fPadX, fMinY - fPadY);
	avOutWorldMax = cVector2f(fMaxX + fPadX, fMaxY + fPadY);
	return true;
}

bool cScriptNodeWorkspace::IsPointInMinimap(const cVector2f& avCanvasLocal) const
{
	cVector2f vMP, vMS, vWMin, vWMax;
	if(!GetMinimapRect(vMP, vMS, vWMin, vWMax)) return false;
	return (avCanvasLocal.x >= vMP.x && avCanvasLocal.x <= vMP.x + vMS.x &&
			avCanvasLocal.y >= vMP.y && avCanvasLocal.y <= vMP.y + vMS.y);
}

void cScriptNodeWorkspace::PanCameraFromMinimap(const cVector2f& avCanvasLocal)
{
	if(mpCanvasFrame == NULL) return;
	cVector2f vMP, vMS, vWMin, vWMax;
	if(!GetMinimapRect(vMP, vMS, vWMin, vWMax)) return;

	if(mbDraggingMinimap)
	{
		vWMin = mvMinimapDragWMin;
		vWMax = mvMinimapDragWMax;
	}

	float u = cMath::Clamp((avCanvasLocal.x - (vMP.x + 6.0f)) / cMath::Max(10.0f, vMS.x - 12.0f), 0.0f, 1.0f);
	float v = cMath::Clamp((avCanvasLocal.y - (vMP.y + 18.0f)) / cMath::Max(10.0f, vMS.y - 24.0f), 0.0f, 1.0f);

	float fWorldX = vWMin.x + u * (vWMax.x - vWMin.x);
	float fWorldY = vWMin.y + v * (vWMax.y - vWMin.y);
	cVector2f vCSz = mpCanvasFrame->GetSize();
	mvPan.x = fWorldX - (vCSz.x * 0.5f) / mfZoom;
	mvPan.y = fWorldY - (vCSz.y * 0.5f) / mfZoom;
}

void cScriptNodeWorkspace::DrawMinimap(const cVector3f& avCanvasPos, const cVector2f& avCanvasSz, float afZ)
{
	cVector2f vMP, vMS, vWMin, vWMax;
	if(!GetMinimapRect(vMP, vMS, vWMin, vWMax)) return;
	if(mbDraggingMinimap)
	{
		vWMin = mvMinimapDragWMin;
		vWMax = mvMinimapDragWMax;
	}

	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	float fX = avCanvasPos.x + vMP.x;
	float fY = avCanvasPos.y + vMP.y;

	// Glassy translucent panel background & header
	cColor colBg = pal.mbLightMode ? cColor(0.95f, 0.96f, 0.98f, 0.90f) : cColor(0.06f, 0.08f, 0.12f, 0.88f);
	DrawRoundedRect(cVector2f(fX, fY), vMS, 7.0f, afZ, colBg);
	DrawRoundedBorder(cVector2f(fX, fY), vMS, 7.0f, afZ + 0.08f, pal.mBorderStrong);

	if(mpUiFont)
	{
		mpSet->DrawFont(_W("MINIMAP"), mpUiFont,
			cVector3f(fX + 8.0f, fY + 3.0f, afZ + 0.06f),
			cVector2f(9.5f, 9.5f), pal.mTextMuted, eFontAlign_Left);
		tWString sCnt = cString::ToStringW((int)mGraph.GetNodes().size()) + _W(" nodes");
		mpSet->DrawFont(sCnt, mpUiFont,
			cVector3f(fX + vMS.x - 8.0f, fY + 3.0f, afZ + 0.06f),
			cVector2f(9.0f, 9.0f), pal.mTextMuted, eFontAlign_Right);
	}

	float fInnerX = fX + 6.0f;
	float fInnerY = fY + 18.0f;
	float fInnerW = vMS.x - 12.0f;
	float fInnerH = vMS.y - 24.0f;
	float fSpanX = cMath::Max(1.0f, vWMax.x - vWMin.x);
	float fSpanY = cMath::Max(1.0f, vWMax.y - vWMin.y);

	auto ToMap = [&](float wx, float wy) -> cVector2f
	{
		return cVector2f(
			fInnerX + ((wx - vWMin.x) / fSpanX) * fInnerW,
			fInnerY + ((wy - vWMin.y) / fSpanY) * fInnerH);
	};

	// 1. Groups (with crisp group names displayed right on the minimap!)
	const std::vector<cScriptNodeGroup>& vGrps = mGraph.GetGroups();
	for(size_t i = 0; i < vGrps.size(); ++i)
	{
		cVector2f a = ToMap(vGrps[i].mfX, vGrps[i].mfY);
		cVector2f b = ToMap(vGrps[i].mfX + vGrps[i].mfW, vGrps[i].mfY + vGrps[i].mfH);
		float gw = cMath::Max(4.0f, b.x - a.x);
		float gh = cMath::Max(3.0f, b.y - a.y);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(a.x, a.y, afZ + 0.02f), cVector2f(gw, gh),
			cColor(vGrps[i].mColor.r, vGrps[i].mColor.g, vGrps[i].mColor.b, 0.24f));
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(a.x, a.y, afZ + 0.025f), cVector2f(gw, 1.5f),
			cColor(vGrps[i].mColor.r, vGrps[i].mColor.g, vGrps[i].mColor.b, 0.85f));
		if(mpUiFont && !vGrps[i].msTitle.empty() && gw >= 16.0f && gh >= 11.0f)
		{
			float fAvailW = cMath::Min(gw - 4.0f, (fInnerX + fInnerW) - (a.x + 2.5f));
			if(fAvailW >= 12.0f)
			{
				const cVector2f vFSz(8.5f, 8.5f);
				tWString sFullW = cString::To16Char(vGrps[i].msTitle);
				tWString sDrawW = sFullW;
				if(mpUiFont->GetLength(vFSz, sDrawW.c_str()) > fAvailW)
				{
					while(sDrawW.size() > 1 && mpUiFont->GetLength(vFSz, (sDrawW + _W(".")).c_str()) > fAvailW)
						sDrawW.erase(sDrawW.size() - 1);
					sDrawW += _W(".");
				}
				if(mpUiFont->GetLength(vFSz, sDrawW.c_str()) <= fAvailW + 1.0f)
				{
					cColor colName(
						cMath::Min(1.0f, vGrps[i].mColor.r * 0.7f + 0.35f),
						cMath::Min(1.0f, vGrps[i].mColor.g * 0.7f + 0.35f),
						cMath::Min(1.0f, vGrps[i].mColor.b * 0.7f + 0.35f), 0.96f);
					mpSet->DrawFont(sDrawW, mpUiFont,
						cVector3f(a.x + 2.5f, a.y + 1.5f, afZ + 0.065f),
						vFSz, colName, eFontAlign_Left);
				}
			}
		}
	}

	// 2. Nodes
	const std::vector<cScriptNode>& vNodes = mGraph.GetNodes();
	for(size_t i = 0; i < vNodes.size(); ++i)
	{
		const cScriptNode& n = vNodes[i];
		cVector2f ns = GetNodeSizeWorld(n);
		cVector2f a = ToMap(n.mfX, n.mfY);
		cVector2f b = ToMap(n.mfX + ns.x, n.mfY + ns.y);
		const cScriptNodeDef* pDef = cScriptNodeGraph::FindNodeDef(n.msTypeId);
		cColor col = pDef ? cScriptNodeGraph::GetCategoryAccentColor(pDef->mCategory) : pal.mAccent;
		if(n.msTypeId == "StickyNote") col = cColor(0.95f, 0.78f, 0.22f, 0.95f);
		if(IsNodeSelected(n.mlId)) col = cColor(1.0f, 1.0f, 1.0f, 1.0f);

		std::map<int, sNodeValidationInfo>::const_iterator vit = mmapValidation.find(n.mlId);
		if(vit != mmapValidation.end() && vit->second.mlSeverity == 2)
			col = cColor(0.96f, 0.26f, 0.30f, 1.0f);

		mpSet->DrawGfx(mpWhiteGfx, cVector3f(a.x, a.y, afZ + 0.04f),
			cVector2f(cMath::Max(3.5f, b.x - a.x), cMath::Max(2.5f, b.y - a.y)), col);
	}

	// 3. Live Camera Viewport rectangle
	cVector2f vCamA = ToMap(mvPan.x, mvPan.y);
	cVector2f vCamB = ToMap(mvPan.x + avCanvasSz.x / mfZoom, mvPan.y + avCanvasSz.y / mfZoom);
	float cx0 = cMath::Clamp(vCamA.x, fInnerX, fInnerX + fInnerW);
	float cy0 = cMath::Clamp(vCamA.y, fInnerY, fInnerY + fInnerH);
	float cx1 = cMath::Clamp(vCamB.x, fInnerX, fInnerX + fInnerW);
	float cy1 = cMath::Clamp(vCamB.y, fInnerY, fInnerY + fInnerH);
	float cw = cMath::Max(6.0f, cx1 - cx0);
	float ch = cMath::Max(6.0f, cy1 - cy0);

	cColor colCam(pal.mAccentBright.r, pal.mAccentBright.g, pal.mAccentBright.b, 0.92f);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(cx0, cy0, afZ + 0.05f), cVector2f(cw, ch), cColor(colCam.r, colCam.g, colCam.b, 0.12f));
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(cx0, cy0, afZ + 0.07f), cVector2f(cw, 1.5f), colCam);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(cx0, cy0 + ch - 1.5f, afZ + 0.07f), cVector2f(cw, 1.5f), colCam);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(cx0, cy0, afZ + 0.07f), cVector2f(1.5f, ch), colCam);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(cx0 + cw - 1.5f, cy0, afZ + 0.07f), cVector2f(1.5f, ch), colCam);
}

int cScriptNodeWorkspace::HitTestNode(const cVector2f& avWorld) const
{
	const std::vector<cScriptNode>& v = mGraph.GetNodes();
	for(int i = (int)v.size() - 1; i >= 0; --i)
	{
		cVector2f vSz = GetNodeSizeWorld(v[i]);
		if(avWorld.x >= v[i].mfX && avWorld.x <= v[i].mfX + vSz.x &&
		   avWorld.y >= v[i].mfY && avWorld.y <= v[i].mfY + vSz.y)
		{
			return v[i].mlId;
		}
	}
	return -1;
}

int cScriptNodeWorkspace::HitTestGroup(const cVector2f& avWorld) const
{
	const std::vector<cScriptNodeGroup>& v = mGraph.GetGroups();
	for(int i = (int)v.size() - 1; i >= 0; --i)
	{
		const cScriptNodeGroup& g = v[i];
		if(avWorld.x >= g.mfX && avWorld.x <= g.mfX + g.mfW &&
		   avWorld.y >= g.mfY && avWorld.y <= g.mfY + g.mfH)
		{
			return g.mlId;
		}
	}
	return -1;
}

bool cScriptNodeWorkspace::HitTestOutputPin(const cVector2f& avWorld, int& alOutNodeId, int& alOutPinIdx) const
{
	const std::vector<cScriptNode>& v = mGraph.GetNodes();
	for(int i = (int)v.size() - 1; i >= 0; --i)
	{
		const cScriptNodeDef* pDef = cScriptNodeGraph::FindNodeDef(v[i].msTypeId);
		if(pDef == NULL) continue;
		float fRad = (v[i].msTypeId == "Reroute") ? 7.5f : 15.0f;
		float fRadSq = fRad * fRad;
		for(int p = 0; p < (int)pDef->mvOutPinLabels.size(); ++p)
		{
			cVector2f vPin = GetOutputPinWorldPos(v[i], p);
			cVector2f d = avWorld - vPin;
			if(d.x * d.x + d.y * d.y <= fRadSq)
			{
				alOutNodeId = v[i].mlId;
				alOutPinIdx = p;
				return true;
			}
		}
	}
	return false;
}

int cScriptNodeWorkspace::HitTestInputPin(const cVector2f& avWorld) const
{
	const std::vector<cScriptNode>& v = mGraph.GetNodes();
	for(int i = (int)v.size() - 1; i >= 0; --i)
	{
		const cScriptNodeDef* pDef = cScriptNodeGraph::FindNodeDef(v[i].msTypeId);
		if(pDef == NULL || pDef->mbIsEvent) continue;
		float fRad = (v[i].msTypeId == "Reroute") ? 7.5f : 16.0f;
		float fRadSq = fRad * fRad;
		cVector2f vPin = GetInputPinWorldPos(v[i]);
		cVector2f d = avWorld - vPin;
		if(d.x * d.x + d.y * d.y <= fRadSq)
			return v[i].mlId;
	}
	return -1;
}

int cScriptNodeWorkspace::HitTestLink(const cVector2f& avWorld) const
{
	const float fMaxDistSq = 9.0f * 9.0f;
	const std::vector<cScriptNodeLink>& vLinks = mGraph.GetLinks();
	for(int i = (int)vLinks.size() - 1; i >= 0; --i)
	{
		const cScriptNode* pFrom = mGraph.FindNode(vLinks[i].mlFromNodeId);
		const cScriptNode* pTo   = mGraph.FindNode(vLinks[i].mlToNodeId);
		if(pFrom == NULL || pTo == NULL) continue;

		cVector2f p0 = GetOutputPinWorldPos(*pFrom, vLinks[i].mlFromPinIdx);
		cVector2f p3 = GetInputPinWorldPos(*pTo);
		float fTang = cMath::Clamp(cMath::Abs(p3.x - p0.x) * 0.45f, 45.0f, 160.0f);
		cVector2f p1(p0.x + fTang, p0.y);
		cVector2f p2(p3.x - fTang, p3.y);

		cVector2f prev = p0;
		for(int s = 1; s <= 16; ++s)
		{
			cVector2f cur = EvalCubicBezier(p0, p1, p2, p3, (float)s / 16.0f);
			if(DistPointToSegmentSq(avWorld, prev, cur) <= fMaxDistSq)
				return i;
			prev = cur;
		}
	}
	return -1;
}

//--------------------------------------------------------------------
// 2D Rounded Primitives & Canvas Rendering
//--------------------------------------------------------------------

void cScriptNodeWorkspace::DrawCircle(const cVector2f& avCenter, float afDiam, float afZ, const cColor& aCol)
{
	cGuiGfxElement* pGfx = mpGfxCircle ? mpGfxCircle : mpWhiteGfx;
	if(pGfx == NULL) return;
	float fHalf = afDiam * 0.5f;
	mpSet->DrawGfx(pGfx, cVector3f(avCenter.x - fHalf, avCenter.y - fHalf, afZ), cVector2f(afDiam, afDiam), aCol);
}

void cScriptNodeWorkspace::DrawRing(const cVector2f& avCenter, float afDiam, float afZ, const cColor& aCol)
{
	cGuiGfxElement* pGfx = mpGfxRing ? mpGfxRing : mpGfxCircle;
	if(pGfx == NULL) return;
	float fHalf = afDiam * 0.5f;
	mpSet->DrawGfx(pGfx, cVector3f(avCenter.x - fHalf, avCenter.y - fHalf, afZ), cVector2f(afDiam, afDiam), aCol);
}

void cScriptNodeWorkspace::DrawRoundedRect(const cVector2f& avPos, const cVector2f& avSz, float afRadius, float afZ, const cColor& aCol)
{
	if(mpWhiteGfx == NULL) return;
	float r = cMath::Clamp(afRadius, 0.0f, cMath::Min(avSz.x, avSz.y) * 0.5f);
	if(r < 1.5f || mpGfxCornerTL == NULL || mpGfxCornerTR == NULL || mpGfxCornerBL == NULL || mpGfxCornerBR == NULL)
	{
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(avPos.x, avPos.y, afZ), avSz, aCol);
		return;
	}

	float x = avPos.x, y = avPos.y, w = avSz.x, h = avSz.y;
	float fMidW = w - r * 2.0f;
	float fMidH = h - r * 2.0f;

	// 4 rounded corners (zero overlap with interior bars so translucent fills are 100% seamless)
	mpSet->DrawGfx(mpGfxCornerTL, cVector3f(x, y, afZ),                 cVector2f(r, r), aCol);
	mpSet->DrawGfx(mpGfxCornerTR, cVector3f(x + w - r, y, afZ),         cVector2f(r, r), aCol);
	mpSet->DrawGfx(mpGfxCornerBL, cVector3f(x, y + h - r, afZ),         cVector2f(r, r), aCol);
	mpSet->DrawGfx(mpGfxCornerBR, cVector3f(x + w - r, y + h - r, afZ), cVector2f(r, r), aCol);

	// 3 non-overlapping interior strips
	if(fMidW > 0.0f)
	{
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(x + r, y, afZ),         cVector2f(fMidW, r), aCol);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(x + r, y + h - r, afZ), cVector2f(fMidW, r), aCol);
	}
	if(fMidH > 0.0f)
	{
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(x, y + r, afZ), cVector2f(w, fMidH), aCol);
	}
}

void cScriptNodeWorkspace::DrawRoundedTopRect(const cVector2f& avPos, const cVector2f& avSz, float afRadius, float afZ, const cColor& aCol)
{
	if(mpWhiteGfx == NULL) return;
	float r = cMath::Clamp(afRadius, 0.0f, cMath::Min(avSz.x * 0.5f, avSz.y));
	if(r < 1.5f || mpGfxCornerTL == NULL || mpGfxCornerTR == NULL)
	{
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(avPos.x, avPos.y, afZ), avSz, aCol);
		return;
	}

	float x = avPos.x, y = avPos.y, w = avSz.x, h = avSz.y;
	float fMidW = w - r * 2.0f;
	float fBotH = h - r;

	mpSet->DrawGfx(mpGfxCornerTL, cVector3f(x, y, afZ),         cVector2f(r, r), aCol);
	mpSet->DrawGfx(mpGfxCornerTR, cVector3f(x + w - r, y, afZ), cVector2f(r, r), aCol);
	if(fMidW > 0.0f)
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(x + r, y, afZ), cVector2f(fMidW, r), aCol);
	if(fBotH > 0.0f)
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(x, y + r, afZ), cVector2f(w, fBotH), aCol);
}

void cScriptNodeWorkspace::DrawRoundedBorder(const cVector2f& avPos, const cVector2f& avSz, float afRadius, float afZ, const cColor& aCol)
{
	if(mpWhiteGfx == NULL) return;
	float r = cMath::Clamp(afRadius, 0.0f, cMath::Min(avSz.x, avSz.y) * 0.5f);
	float fBW = cMath::Max(1.25f, r * 0.18f);

	if(r < 2.0f || mpGfxBorderTL == NULL || mpGfxBorderTR == NULL || mpGfxBorderBL == NULL || mpGfxBorderBR == NULL)
	{
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(avPos.x, avPos.y, afZ), cVector2f(avSz.x, fBW), aCol);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(avPos.x, avPos.y + avSz.y - fBW, afZ), cVector2f(avSz.x, fBW), aCol);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(avPos.x, avPos.y, afZ), cVector2f(fBW, avSz.y), aCol);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(avPos.x + avSz.x - fBW, avPos.y, afZ), cVector2f(fBW, avSz.y), aCol);
		return;
	}

	float x = avPos.x, y = avPos.y, w = avSz.x, h = avSz.y;
	float fMidW = w - r * 2.0f;
	float fMidH = h - r * 2.0f;

	mpSet->DrawGfx(mpGfxBorderTL, cVector3f(x, y, afZ),                 cVector2f(r, r), aCol);
	mpSet->DrawGfx(mpGfxBorderTR, cVector3f(x + w - r, y, afZ),         cVector2f(r, r), aCol);
	mpSet->DrawGfx(mpGfxBorderBL, cVector3f(x, y + h - r, afZ),         cVector2f(r, r), aCol);
	mpSet->DrawGfx(mpGfxBorderBR, cVector3f(x + w - r, y + h - r, afZ), cVector2f(r, r), aCol);

	if(fMidW > 0.0f)
	{
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(x + r, y, afZ),           cVector2f(fMidW, fBW), aCol);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(x + r, y + h - fBW, afZ), cVector2f(fMidW, fBW), aCol);
	}
	if(fMidH > 0.0f)
	{
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(x, y + r, afZ),           cVector2f(fBW, fMidH), aCol);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(x + w - fBW, y + r, afZ), cVector2f(fBW, fMidH), aCol);
	}
}

void cScriptNodeWorkspace::DrawGrid(const cVector3f& avPos, const cVector2f& avSz, float afZ)
{
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	float fCodeLum = pal.mCodeBG.r * 0.299f + pal.mCodeBG.g * 0.587f + pal.mCodeBG.b * 0.114f;
	bool bLight = (fCodeLum > 0.52f);

	cColor colMinor = bLight ? cColor(0.0f, 0.0f, 0.0f, 0.050f) : cColor(1.0f, 1.0f, 1.0f, 0.040f);
	cColor colMajor = bLight ? cColor(0.0f, 0.0f, 0.0f, 0.105f) : cColor(1.0f, 1.0f, 1.0f, 0.090f);

	float fStep = 24.0f * mfZoom;
	if(fStep < 12.0f) fStep *= 2.0f;
	float fMajorStep = fStep * 5.0f;

	float fOffX = fmodf(-mvPan.x * mfZoom, fStep);
	if(fOffX < 0) fOffX += fStep;
	float fOffY = fmodf(-mvPan.y * mfZoom, fStep);
	if(fOffY < 0) fOffY += fStep;

	for(float x = fOffX; x < avSz.x; x += fStep)
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(avPos.x + x, avPos.y, afZ), cVector2f(1.0f, avSz.y), colMinor);
	for(float y = fOffY; y < avSz.y; y += fStep)
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(avPos.x, avPos.y + y, afZ), cVector2f(avSz.x, 1.0f), colMinor);

	float fMOffX = fmodf(-mvPan.x * mfZoom, fMajorStep);
	if(fMOffX < 0) fMOffX += fMajorStep;
	float fMOffY = fmodf(-mvPan.y * mfZoom, fMajorStep);
	if(fMOffY < 0) fMOffY += fMajorStep;

	for(float x = fMOffX; x < avSz.x; x += fMajorStep)
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(avPos.x + x, avPos.y, afZ + 0.01f), cVector2f(1.0f, avSz.y), colMajor);
	for(float y = fMOffY; y < avSz.y; y += fMajorStep)
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(avPos.x, avPos.y + y, afZ + 0.01f), cVector2f(avSz.x, 1.0f), colMajor);
}

void cScriptNodeWorkspace::DrawGroupFrame(const cScriptNodeGroup& aGroup, const cVector3f& avCanvasPos, const cVector2f& avCanvasSz, float afZ)
{
	cVector2f vLocalPos = WorldToCanvas(cVector2f(aGroup.mfX, aGroup.mfY));
	cVector2f vSz(aGroup.mfW * mfZoom, aGroup.mfH * mfZoom);

	if(vLocalPos.x + vSz.x < -20.0f || vLocalPos.y + vSz.y < -20.0f ||
	   vLocalPos.x > avCanvasSz.x + 20.0f || vLocalPos.y > avCanvasSz.y + 20.0f)
		return;

	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	bool bSel   = (aGroup.mlId == mlSelectedGroupId);
	bool bHover = (aGroup.mlId == mlHoveredGroupId && mlHoveredNodeId < 0);

	float fX = avCanvasPos.x + vLocalPos.x;
	float fY = avCanvasPos.y + vLocalPos.y;
	float fRad = cMath::Clamp(12.0f * mfZoom, 5.0f, 18.0f);
	float fHdrH = kGroupHdrH * mfZoom;

	// Subtle translucent backdrop tint (Blender Frame aesthetic)
	cColor colFill(aGroup.mColor.r, aGroup.mColor.g, aGroup.mColor.b, bSel ? 0.19f : 0.13f);
	DrawRoundedRect(cVector2f(fX, fY), vSz, fRad, afZ, colFill);

	// Rounded top header bar
	cColor colHdr(aGroup.mColor.r, aGroup.mColor.g, aGroup.mColor.b, bSel ? 0.48f : 0.34f);
	DrawRoundedTopRect(cVector2f(fX, fY), cVector2f(vSz.x, fHdrH), fRad, afZ + 0.02f, colHdr);

	// Subtle separator line below group header
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fX + 1.0f, fY + fHdrH, afZ + 0.03f),
		cVector2f(vSz.x - 2.0f, 1.0f), cColor(aGroup.mColor.r, aGroup.mColor.g, aGroup.mColor.b, 0.45f));

	// Crisp rounded border
	cColor colBorder = bSel ? cColor(1.0f, 1.0f, 1.0f, 0.92f)
					 : (bHover ? cColor(aGroup.mColor.r, aGroup.mColor.g, aGroup.mColor.b, 0.90f)
							   : cColor(aGroup.mColor.r, aGroup.mColor.g, aGroup.mColor.b, 0.55f));
	DrawRoundedBorder(cVector2f(fX, fY), vSz, fRad, afZ + 0.04f, colBorder);

	// Group icon + title + member count badge
	float fTextX = fX + 10.0f * mfZoom;
	if(mpGfxGroupIcon && mfZoom >= 0.50f)
	{
		float fIco = cMath::Clamp(15.0f * mfZoom, 9.0f, 20.0f);
		mpSet->DrawGfx(mpGfxGroupIcon,
			cVector3f(fX + 8.0f * mfZoom, fY + (fHdrH - fIco) * 0.5f, afZ + 0.05f),
			cVector2f(fIco, fIco), cColor(1.0f, 1.0f, 1.0f, 0.95f));
		fTextX += fIco + 5.0f * mfZoom;
	}

	if(mpUiFont && mfZoom >= 0.48f)
	{
		float fTitleSz = cMath::Clamp(12.5f * mfZoom, 8.5f, 17.0f);
		cColor colTitle = pal.mbLightMode ? pal.mTextPrimary : cColor(0.96f, 0.98f, 1.0f, 0.96f);
		mpSet->DrawFont(cString::To16Char(aGroup.msTitle), mpUiFont,
			cVector3f(fTextX, fY + (fHdrH - fTitleSz) * 0.5f - 1.0f, afZ + 0.05f),
			cVector2f(fTitleSz, fTitleSz), colTitle, eFontAlign_Left);

		tWString sCount = cString::ToStringW((int)aGroup.mvMemberNodeIds.size()) + _W(" nodes");
		float fCntSz = cMath::Clamp(10.0f * mfZoom, 7.5f, 13.0f);
		mpSet->DrawFont(sCount, mpUiFont,
			cVector3f(fX + vSz.x - 10.0f * mfZoom, fY + (fHdrH - fCntSz) * 0.5f - 0.5f, afZ + 0.05f),
			cVector2f(fCntSz, fCntSz), cColor(colTitle.r, colTitle.g, colTitle.b, 0.70f), eFontAlign_Right);
	}
}

void cScriptNodeWorkspace::DrawWireSegment(const cVector2f& avA, const cVector2f& avB, float afThickness, float afZ, const cColor& aCol)
{
	float fDx = avB.x - avA.x;
	float fDy = avB.y - avA.y;
	float fDist = sqrtf(fDx * fDx + fDy * fDy);
	if(fDist < 0.1f) return;

	float fStepPx = cMath::Max(1.3f, afThickness * 0.45f);
	int lSteps = cMath::Clamp((int)(fDist / fStepPx) + 1, 1, 36);
	cGuiGfxElement* pDot = mpGfxCircle ? mpGfxCircle : mpWhiteGfx;
	float fDiam = mpGfxCircle ? (afThickness * 1.18f) : afThickness;
	float fHalf = fDiam * 0.5f;
	for(int i = 0; i <= lSteps; ++i)
	{
		float t = (float)i / (float)lSteps;
		float px = avA.x + fDx * t - fHalf;
		float py = avA.y + fDy * t - fHalf;
		mpSet->DrawGfx(pDot, cVector3f(px, py, afZ), cVector2f(fDiam, fDiam), aCol);
	}
}

void cScriptNodeWorkspace::DrawBezierWire(const cVector2f& avStart, const cVector2f& avEnd, float afZ, const cColor& aCol, bool abHighlight)
{
	float fTang = cMath::Clamp(cMath::Abs(avEnd.x - avStart.x) * 0.45f, 48.0f * mfZoom, 170.0f * mfZoom);
	cVector2f p1(avStart.x + fTang, avStart.y);
	cVector2f p2(avEnd.x - fTang, avEnd.y);

	float fThick = cMath::Clamp((abHighlight ? 4.0f : 2.7f) * mfZoom, 2.0f, 5.5f);
	const int kSegs = 22;

	// Subtle dark backing outline for contrast over grids and groups
	cColor colShadow(0.04f, 0.05f, 0.08f, abHighlight ? 0.52f : 0.34f);
	cVector2f prev = avStart;
	for(int i = 1; i <= kSegs; ++i)
	{
		cVector2f cur = EvalCubicBezier(avStart, p1, p2, avEnd, (float)i / (float)kSegs);
		DrawWireSegment(prev, cur, fThick + 2.0f * mfZoom, afZ - 0.01f, colShadow);
		DrawWireSegment(prev, cur, fThick, afZ, aCol);
		prev = cur;
	}

	// Subtle bright flow bead at the curve midpoint
	cVector2f vMid = EvalCubicBezier(avStart, p1, p2, avEnd, 0.5f);
	DrawCircle(vMid, fThick * 2.0f, afZ + 0.01f, cColor(1.0f, 1.0f, 1.0f, abHighlight ? 0.95f : 0.70f));
}

void cScriptNodeWorkspace::DrawNodeCard(const cScriptNode& aNode, const cVector3f& avCanvasPos, const cVector2f& avCanvasSz, float afZ)
{
	const cScriptNodeDef* pDef = cScriptNodeGraph::FindNodeDef(aNode.msTypeId);
	if(pDef == NULL) return;

	cVector2f vWorldSz = GetNodeSizeWorld(aNode);
	cVector2f vLocalPos = WorldToCanvas(cVector2f(aNode.mfX, aNode.mfY));
	cVector2f vSz(vWorldSz.x * mfZoom, vWorldSz.y * mfZoom);

	// Cull completely off-screen cards
	if(vLocalPos.x + vSz.x < -24.0f || vLocalPos.y + vSz.y < -24.0f ||
	   vLocalPos.x > avCanvasSz.x + 24.0f || vLocalPos.y > avCanvasSz.y + 24.0f)
		return;

	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	cColor colCat = cScriptNodeGraph::GetCategoryAccentColor(pDef->mCategory);
	bool bSel = IsNodeSelected(aNode.mlId);
	bool bBoxHit = IsNodeInBoxPreview(aNode);
	bool bHover = (aNode.mlId == mlHoveredNodeId);

	float fX = avCanvasPos.x + vLocalPos.x;
	float fY = avCanvasPos.y + vLocalPos.y;
	float fHdrH = kNodeHdrH * mfZoom;
	float fRad = cMath::Clamp(10.0f * mfZoom, 4.5f, 15.0f);

	// ----------------------------------------------------------------
	// Special Compact Renderer: Reroute Dot
	// ----------------------------------------------------------------
	if(aNode.msTypeId == "Reroute")
	{
		cVector2f vCenter(fX + vSz.x * 0.5f, fY + vSz.y * 0.5f);
		float fDotDiam = cMath::Clamp(18.0f * mfZoom, 10.0f, 26.0f);
		bool bPinHover = (mlHoveredOutPinNodeId == aNode.mlId || mlHoveredInPinNodeId == aNode.mlId);

		// Soft drop shadow
		DrawCircle(cVector2f(vCenter.x + 1.5f * mfZoom, vCenter.y + 2.5f * mfZoom), fDotDiam + 4.0f * mfZoom, afZ, cColor(0.0f, 0.0f, 0.0f, 0.34f));

		if(bSel || bBoxHit || bHover || bPinHover)
		{
			cColor colHalo = (bSel || bBoxHit) ? cColor(pal.mAccentBright.r, pal.mAccentBright.g, pal.mAccentBright.b, 0.78f)
											   : cColor(1.0f, 1.0f, 1.0f, 0.62f);
			DrawRing(vCenter, fDotDiam + 10.0f * mfZoom, afZ + 0.06f, colHalo);
		}

		// Dark rim + crisp cyan/accent fill + bright inner core
		DrawCircle(vCenter, fDotDiam + 3.5f * mfZoom, afZ + 0.12f, cColor(0.06f, 0.07f, 0.10f, 1.0f));
		DrawCircle(vCenter, fDotDiam, afZ + 0.18f, (bSel || bBoxHit) ? pal.mAccentBright : colCat);
		DrawCircle(vCenter, fDotDiam * 0.40f, afZ + 0.24f, cColor(1.0f, 1.0f, 1.0f, 0.92f));

		// Tiny left/right pin nubs when hovered or wiring so drag-connect feels effortless
		if(bHover || bPinHover || mbWiring)
		{
			cVector2f vInC = WorldToCanvas(GetInputPinWorldPos(aNode));
			cVector2f vOutC = WorldToCanvas(GetOutputPinWorldPos(aNode, 0));
			float fNub = cMath::Clamp(7.5f * mfZoom, 4.5f, 11.0f);
			DrawCircle(cVector2f(avCanvasPos.x + vInC.x, avCanvasPos.y + vInC.y), fNub, afZ + 0.30f, cColor(0.92f, 0.96f, 1.0f, 0.95f));
			DrawCircle(cVector2f(avCanvasPos.x + vOutC.x, avCanvasPos.y + vOutC.y), fNub, afZ + 0.30f, colCat);
		}
		return;
	}

	// ----------------------------------------------------------------
	// Special Comment Card Renderer: Sticky Note
	// ----------------------------------------------------------------
	if(aNode.msTypeId == "StickyNote")
	{
		tString sTitle = (aNode.mvParamValues.size() > 0 && !aNode.mvParamValues[0].empty()) ? aNode.mvParamValues[0] : "Note";
		tString sBody  = (aNode.mvParamValues.size() > 1) ? aNode.mvParamValues[1] : "";
		tString sColName = (aNode.mvParamValues.size() > 2) ? aNode.mvParamValues[2] : "Yellow";

		cColor colHdr(0.92f, 0.72f, 0.16f, 1.0f);
		cColor colBg(0.24f, 0.21f, 0.12f, 0.95f);
		cColor colText(0.98f, 0.95f, 0.84f, 0.96f);
		if(pal.mbLightMode)
		{
			colBg = cColor(1.0f, 0.97f, 0.82f, 0.98f);
			colText = cColor(0.18f, 0.15f, 0.08f, 1.0f);
		}
		if(sColName == "Blue")
		{
			colHdr = cColor(0.26f, 0.56f, 0.94f, 1.0f);
			colBg = pal.mbLightMode ? cColor(0.88f, 0.94f, 1.0f, 0.98f) : cColor(0.12f, 0.18f, 0.28f, 0.95f);
			colText = pal.mbLightMode ? cColor(0.08f, 0.14f, 0.26f, 1.0f) : cColor(0.88f, 0.94f, 1.0f, 0.96f);
		}
		else if(sColName == "Green")
		{
			colHdr = cColor(0.16f, 0.72f, 0.48f, 1.0f);
			colBg = pal.mbLightMode ? cColor(0.86f, 0.98f, 0.92f, 0.98f) : cColor(0.11f, 0.22f, 0.18f, 0.95f);
			colText = pal.mbLightMode ? cColor(0.07f, 0.22f, 0.14f, 1.0f) : cColor(0.86f, 0.98f, 0.92f, 0.96f);
		}
		else if(sColName == "Rose")
		{
			colHdr = cColor(0.88f, 0.34f, 0.46f, 1.0f);
			colBg = pal.mbLightMode ? cColor(1.0f, 0.89f, 0.92f, 0.98f) : cColor(0.26f, 0.13f, 0.17f, 0.95f);
			colText = pal.mbLightMode ? cColor(0.26f, 0.08f, 0.12f, 1.0f) : cColor(1.0f, 0.89f, 0.92f, 0.96f);
		}
		else if(sColName == "Violet")
		{
			colHdr = cColor(0.58f, 0.40f, 0.94f, 1.0f);
			colBg = pal.mbLightMode ? cColor(0.93f, 0.89f, 1.0f, 0.98f) : cColor(0.18f, 0.14f, 0.28f, 0.95f);
			colText = pal.mbLightMode ? cColor(0.16f, 0.10f, 0.28f, 1.0f) : cColor(0.93f, 0.89f, 1.0f, 0.96f);
		}

		// Shadow + Selection Halo + Body + Top Ribbon + Border
		DrawRoundedRect(cVector2f(fX + 3.0f * mfZoom, fY + 5.0f * mfZoom), vSz, fRad + 1.0f, afZ, cColor(0.0f, 0.0f, 0.0f, 0.28f));
		if(bSel || bBoxHit)
		{
			float fPad = 3.0f * mfZoom;
			DrawRoundedRect(cVector2f(fX - fPad, fY - fPad), cVector2f(vSz.x + fPad * 2.0f, vSz.y + fPad * 2.0f),
				fRad + fPad, afZ + 0.02f, cColor(colHdr.r, colHdr.g, colHdr.b, 0.42f));
		}
		DrawRoundedRect(cVector2f(fX, fY), vSz, fRad, afZ + 0.05f, colBg);
		DrawRoundedTopRect(cVector2f(fX, fY), cVector2f(vSz.x, fHdrH), fRad, afZ + 0.10f, colHdr);
		DrawRoundedBorder(cVector2f(fX, fY), vSz, fRad, afZ + 0.25f,
			(bSel || bBoxHit) ? cColor(1.0f, 1.0f, 1.0f, 0.95f) : cColor(colHdr.r, colHdr.g, colHdr.b, 0.72f));

		if(mpUiFont && mfZoom >= 0.48f)
		{
			float fTitleSz = cMath::Clamp(12.0f * mfZoom, 8.0f, 16.0f);
			tWString sWT = cString::To16Char(sTitle);
			if(sWT.size() > 26) sWT = sWT.substr(0, 24) + _W("..");
			cColor colHdrText = (sColName == "Yellow") ? cColor(0.12f, 0.09f, 0.03f, 1.0f) : cColor(1.0f, 1.0f, 1.0f, 1.0f);
			mpSet->DrawFont(sWT, mpUiFont,
				cVector3f(fX + 10.0f * mfZoom, fY + (fHdrH - fTitleSz) * 0.5f - 1.0f, afZ + 0.30f),
				cVector2f(fTitleSz, fTitleSz), colHdrText, eFontAlign_Left);
		}

		if(mpUiFont && mfZoom >= 0.55f && !sBody.empty())
		{
			// Support typed "\n" escape sequences so single-line inspector text can produce multi-line sticky notes!
			tString sExpanded;
			sExpanded.reserve(sBody.size());
			for(size_t ci = 0; ci < sBody.size(); ++ci)
			{
				if(sBody[ci] == '\\' && ci + 1 < sBody.size() && sBody[ci + 1] == 'n')
				{
					sExpanded.push_back('\n');
					++ci;
				}
				else
				{
					sExpanded.push_back(sBody[ci]);
				}
			}

			float fBodySz = cMath::Clamp(11.0f * mfZoom, 7.5f, 15.0f);
			float fMaxLinePx = cMath::Max(40.0f, vSz.x - 20.0f * mfZoom);
			int lMaxLines = cMath::Clamp((int)((vSz.y - fHdrH - 16.0f * mfZoom) / cMath::Max(8.0f, 16.5f * mfZoom)), 2, 24);
			int lLineIdx = 0;
			size_t pos = 0;
			while(pos < sExpanded.size() && lLineIdx < lMaxLines)
			{
				size_t nl = sExpanded.find('\n', pos);
				tString sPara = (nl == tString::npos) ? sExpanded.substr(pos) : sExpanded.substr(pos, nl - pos);
				size_t pOff = 0;
				do
				{
					// Measure actual glyph width with mpUiFont so uppercase/wide text never overflows the card
					size_t bestLen = 0;
					size_t lastSpace = tString::npos;
					while(pOff + bestLen < sPara.size())
					{
						size_t nextLen = bestLen + 1;
						tWString sTest = cString::To16Char(sPara.substr(pOff, nextLen));
						if(mpUiFont->GetLength(cVector2f(fBodySz, fBodySz), sTest.c_str()) > fMaxLinePx)
							break;
						if(sPara[pOff + bestLen] == ' ') lastSpace = bestLen;
						bestLen = nextLen;
					}
					if(bestLen == 0) bestLen = 1;
					if(pOff + bestLen < sPara.size() && lastSpace != tString::npos && lastSpace > 4)
						bestLen = lastSpace;

					tString sLine = sPara.substr(pOff, bestLen);
					while(!sLine.empty() && sLine[0] == ' ') sLine.erase(0, 1);
					float fLY = fY + fHdrH + (8.0f + lLineIdx * 16.5f) * mfZoom;
					mpSet->DrawFont(cString::To16Char(sLine), mpUiFont,
						cVector3f(fX + 10.0f * mfZoom, fLY, afZ + 0.22f),
						cVector2f(fBodySz, fBodySz), colText, eFontAlign_Left);
					++lLineIdx;
					pOff += bestLen;
					while(pOff < sPara.size() && sPara[pOff] == ' ') ++pOff;
				}
				while(pOff < sPara.size() && lLineIdx < lMaxLines);

				if(nl == tString::npos) break;
				pos = nl + 1;
			}
		}

		// Bottom-right diagonal resize grip on Sticky Note
		{
			float gS = cMath::Clamp(11.0f * mfZoom, 6.0f, 15.0f);
			cColor colGrip(colHdr.r, colHdr.g, colHdr.b, 0.85f);
			DrawWireSegment(cVector2f(fX + vSz.x - gS, fY + vSz.y - 3.0f),
							cVector2f(fX + vSz.x - 3.0f, fY + vSz.y - gS), 1.6f, afZ + 0.30f, colGrip);
			DrawWireSegment(cVector2f(fX + vSz.x - gS * 0.55f, fY + vSz.y - 3.0f),
							cVector2f(fX + vSz.x - 3.0f, fY + vSz.y - gS * 0.55f), 1.6f, afZ + 0.30f, colGrip);
		}
		return;
	}

	// Soft rounded drop shadow
	DrawRoundedRect(cVector2f(fX + 3.0f * mfZoom, fY + 5.0f * mfZoom), vSz, fRad + 1.0f, afZ, cColor(0.0f, 0.0f, 0.0f, 0.30f));

	// Glowing outer halo when selected or box-selected
	if(bSel || bBoxHit)
	{
		cColor colGlow = bSel ? cColor(pal.mAccentBright.r, pal.mAccentBright.g, pal.mAccentBright.b, 0.38f)
							  : cColor(pal.mAccent.r, pal.mAccent.g, pal.mAccent.b, 0.28f);
		float fPad = 3.0f * mfZoom;
		DrawRoundedRect(cVector2f(fX - fPad, fY - fPad), cVector2f(vSz.x + fPad * 2.0f, vSz.y + fPad * 2.0f), fRad + fPad, afZ + 0.02f, colGlow);
	}

	// Rounded card body
	DrawRoundedRect(cVector2f(fX, fY), vSz, fRad, afZ + 0.05f, pal.mCardSurface);

	// Rounded category accent header bar
	DrawRoundedTopRect(cVector2f(fX, fY), cVector2f(vSz.x, fHdrH), fRad, afZ + 0.10f, colCat);

	// Subtle top gloss & crisp header bottom seam
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fX + fRad, fY + 1.0f, afZ + 0.12f),
		cVector2f(cMath::Max(0.0f, vSz.x - fRad * 2.0f), 1.0f), cColor(1.0f, 1.0f, 1.0f, 0.26f));
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fX, fY + fHdrH, afZ + 0.12f),
		cVector2f(vSz.x, 1.0f), cColor(0.0f, 0.0f, 0.0f, 0.28f));

	// Rounded card border (tinted red/amber if node has validation errors/warnings!)
	int lValSev = 0;
	{
		std::map<int, sNodeValidationInfo>::const_iterator vit = mmapValidation.find(aNode.mlId);
		if(vit != mmapValidation.end()) lValSev = vit->second.mlSeverity;
	}
	cColor colBorder = (bSel || bBoxHit) ? pal.mAccentBright
					 : (lValSev == 2 ? cColor(0.96f, 0.26f, 0.30f, 0.96f)
					 : (lValSev == 1 ? cColor(0.96f, 0.72f, 0.16f, 0.92f)
					 : (bHover ? cColor(0.80f, 0.85f, 0.94f, 0.92f) : pal.mBorderStrong)));
	DrawRoundedBorder(cVector2f(fX, fY), vSz, fRad, afZ + 0.25f, colBorder);

	// Glowing Graph Validator Error / Warning corner badge!
	if(lValSev > 0)
	{
		float fBDiam = cMath::Clamp(17.0f * mfZoom, 11.0f, 22.0f);
		cVector2f vBC(fX + vSz.x - 4.0f * mfZoom, fY + 4.0f * mfZoom);
		cColor colBadge = (lValSev == 2) ? cColor(0.94f, 0.22f, 0.26f, 1.0f) : cColor(0.96f, 0.68f, 0.12f, 1.0f);
		DrawCircle(vBC, fBDiam + 3.0f, afZ + 0.38f, cColor(0.06f, 0.07f, 0.10f, 0.95f));
		DrawCircle(vBC, fBDiam, afZ + 0.40f, colBadge);
		if(mpUiFont && mfZoom >= 0.45f)
		{
			float fBSz = cMath::Clamp(11.5f * mfZoom, 8.0f, 14.0f);
			mpSet->DrawFont(lValSev == 2 ? _W("X") : _W("!"), mpUiFont,
				cVector3f(vBC.x, vBC.y - fBSz * 0.56f, afZ + 0.42f),
				cVector2f(fBSz, fBSz), cColor(1.0f, 1.0f, 1.0f, 1.0f), eFontAlign_Center);
		}
	}

	// Category HiDPI icon + Header title
	float fTitleX = fX + 9.0f * mfZoom;
	cGuiGfxElement* pCatIcon = (pDef->mCategory >= 0 && pDef->mCategory < eScriptNodeCat_LastEnum) ? mpCatIcons[pDef->mCategory] : NULL;
	if(pCatIcon && mfZoom >= 0.48f)
	{
		float fIco = cMath::Clamp(16.0f * mfZoom, 9.0f, 22.0f);
		mpSet->DrawGfx(pCatIcon,
			cVector3f(fX + 7.5f * mfZoom, fY + (fHdrH - fIco) * 0.5f, afZ + 0.29f),
			cVector2f(fIco, fIco), cColor(1.0f, 1.0f, 1.0f, 1.0f));
		fTitleX += fIco + 4.5f * mfZoom;
	}

	if(mpUiFont && mfZoom >= 0.48f)
	{
		float fTitleSz = cMath::Clamp(12.0f * mfZoom, 8.0f, 16.0f);
		tWString sTitle = cString::To16Char(pDef->msTitle);
		if(sTitle.size() > 23) sTitle = sTitle.substr(0, 21) + _W("..");
		mpSet->DrawFont(sTitle, mpUiFont,
			cVector3f(fTitleX, fY + (fHdrH - fTitleSz) * 0.5f - 1.0f, afZ + 0.30f),
			cVector2f(fTitleSz, fTitleSz), cColor(1.0f, 1.0f, 1.0f, 1.0f), eFontAlign_Left);
	}

	// Parameter preview lines inside card body
	if(mpUiFont && mfZoom >= 0.60f)
	{
		float fBodyFont = cMath::Clamp(10.5f * mfZoom, 7.5f, 14.0f);
		int lMaxShow = cMath::Min((int)pDef->mvParams.size(), 3);
		for(int p = 0; p < lMaxShow; ++p)
		{
			tString sVal = (p < (int)aNode.mvParamValues.size()) ? aNode.mvParamValues[p] : pDef->mvParams[p].msDefaultValue;
			if(sVal.size() > 16) sVal = sVal.substr(0, 14) + "..";
			tWString sLine = cString::To16Char(pDef->mvParams[p].msLabel + ": " + (sVal.empty() ? "-" : sVal));
			if(sLine.size() > 25) sLine = sLine.substr(0, 23) + _W("..");

			float fLineY = fY + fHdrH + (7.0f + p * kPinRowH) * mfZoom;
			mpSet->DrawFont(sLine, mpUiFont,
				cVector3f(fX + 13.0f * mfZoom, fLineY, afZ + 0.22f),
				cVector2f(fBodyFont, fBodyFont), pal.mTextPrimary, eFontAlign_Left);
		}
	}

	// Circular Blender-style Input exec pin (left edge, on non-event nodes)
	float fPinDiam = cMath::Clamp(12.5f * mfZoom, 7.0f, 17.0f);
	if(!pDef->mbIsEvent)
	{
		cVector2f vIn = WorldToCanvas(GetInputPinWorldPos(aNode));
		cVector2f vInScreen(avCanvasPos.x + vIn.x, avCanvasPos.y + vIn.y);
		bool bInTarget = (mbWiring && !mbWireReverse && (bHover || mlHoveredInPinNodeId == aNode.mlId));
		bool bInHover  = (mlHoveredInPinNodeId == aNode.mlId);

		// Check if any incoming link exists
		bool bInConnected = false;
		const std::vector<cScriptNodeLink>& vL = mGraph.GetLinks();
		for(size_t li = 0; li < vL.size(); ++li)
		{
			if(vL[li].mlToNodeId == aNode.mlId) { bInConnected = true; break; }
		}

		cColor colIn = bInTarget ? cColor(0.22f, 0.96f, 0.62f, 1.0f)
					 : (bInHover ? cColor(1.0f, 1.0f, 1.0f, 1.0f) : cColor(0.88f, 0.92f, 0.98f, 1.0f));

		if(bInTarget || bInHover)
			DrawRing(vInScreen, fPinDiam + 8.0f * mfZoom, afZ + 0.31f, cColor(colIn.r, colIn.g, colIn.b, 0.72f));

		DrawCircle(vInScreen, fPinDiam + 3.0f * mfZoom, afZ + 0.33f, cColor(0.07f, 0.08f, 0.11f, 1.0f));
		DrawCircle(vInScreen, fPinDiam, afZ + 0.35f, colIn);
		if(bInConnected)
			DrawCircle(vInScreen, fPinDiam * 0.42f, afZ + 0.37f, cColor(0.10f, 0.14f, 0.22f, 1.0f));
	}

	// Circular Blender-style Output exec pin(s) (right edge — supports multi-connection fan-out!)
	for(int p = 0; p < (int)pDef->mvOutPinLabels.size(); ++p)
	{
		cVector2f vOut = WorldToCanvas(GetOutputPinWorldPos(aNode, p));
		cVector2f vOutScreen(avCanvasPos.x + vOut.x, avCanvasPos.y + vOut.y);
		const tString& sLbl = pDef->mvOutPinLabels[p];
		int lOutCount = mGraph.GetOutgoingLinkCount(aNode.mlId, p);
		bool bPinHover = (mlHoveredOutPinNodeId == aNode.mlId && mlHoveredOutPinIdx == p) ||
						 (mbWiring && mbWireReverse && bHover && p == 0);

		cColor colPin = colCat;
		if(sLbl == "True") colPin = cColor(0.16f, 0.85f, 0.52f, 1.0f);
		else if(sLbl == "False") colPin = cColor(0.94f, 0.32f, 0.36f, 1.0f);
		else if(sLbl == "After Delay") colPin = cColor(0.98f, 0.74f, 0.18f, 1.0f);

		// Multi-output outer halo ring (or hover ring)
		if(bPinHover)
			DrawRing(vOutScreen, fPinDiam + 8.5f * mfZoom, afZ + 0.31f, cColor(1.0f, 1.0f, 1.0f, 0.85f));
		else if(lOutCount > 1)
			DrawRing(vOutScreen, fPinDiam + 6.5f * mfZoom, afZ + 0.31f, cColor(colPin.r, colPin.g, colPin.b, 0.70f));

		DrawCircle(vOutScreen, fPinDiam + 3.0f * mfZoom, afZ + 0.33f, cColor(0.07f, 0.08f, 0.11f, 1.0f));
		DrawCircle(vOutScreen, fPinDiam, afZ + 0.35f, colPin);
		if(lOutCount > 0)
			DrawCircle(vOutScreen, fPinDiam * 0.42f, afZ + 0.37f, cColor(1.0f, 1.0f, 1.0f, 0.95f));

		if(mpUiFont && mfZoom >= 0.66f)
		{
			float fLblSz = cMath::Clamp(10.0f * mfZoom, 7.5f, 13.0f);
			if(pDef->mvOutPinLabels.size() > 1)
			{
				tString sShow = sLbl;
				if(lOutCount > 1) sShow += " x" + cString::ToString(lOutCount);
				mpSet->DrawFont(cString::To16Char(sShow), mpUiFont,
					cVector3f(vOutScreen.x - fPinDiam * 0.6f - 4.0f, vOutScreen.y - fLblSz * 0.5f - 1.0f, afZ + 0.30f),
					cVector2f(fLblSz, fLblSz), colPin, eFontAlign_Right);
			}
			else if(lOutCount > 1)
			{
				// Compact fan-out multiplier badge ("x3") next to multi-connected output pin
				tWString sBadge = _W("x") + cString::ToStringW(lOutCount);
				mpSet->DrawFont(sBadge, mpUiFont,
					cVector3f(vOutScreen.x - fPinDiam * 0.6f - 4.0f, vOutScreen.y - fLblSz * 0.5f - 1.0f, afZ + 0.30f),
					cVector2f(fLblSz, fLblSz), colPin, eFontAlign_Right);
			}
		}
	}
}

void cScriptNodeWorkspace::DrawCanvas()
{
	if(mpCanvasFrame == NULL || mpWhiteGfx == NULL) return;

	const cVector3f vPos = mpCanvasFrame->GetGlobalPosition();
	const cVector2f vSz  = mpCanvasFrame->GetSize();
	const float fBaseZ   = vPos.z + 0.2f;

	DrawGrid(vPos, vSz, fBaseZ);

	// Empty canvas welcome hint
	if(mGraph.IsEmpty() && mpUiFont)
	{
		const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
		mpSet->DrawFont(_W("Visual Node Script Canvas"), mpUiFont,
			cVector3f(vPos.x + vSz.x * 0.5f, vPos.y + vSz.y * 0.40f, fBaseZ + 0.1f),
			cVector2f(16.0f, 16.0f), pal.mAccent, eFontAlign_Center);
		mpSet->DrawFont(_W("Drag nodes from the left list onto the canvas, or spawn a Preset Chain!"), mpUiFont,
			cVector3f(vPos.x + vSz.x * 0.5f, vPos.y + vSz.y * 0.40f + 26.0f, fBaseZ + 0.1f),
			cVector2f(12.5f, 12.5f), pal.mTextMuted, eFontAlign_Center);
		mpSet->DrawFont(_W("Middle-Mouse Drag to Pan  |  Left-Drag to Box Select  |  Ctrl+G to Group  |  Drag pins to Multi-Connect"), mpUiFont,
			cVector3f(vPos.x + vSz.x * 0.5f, vPos.y + vSz.y * 0.40f + 48.0f, fBaseZ + 0.1f),
			cVector2f(11.0f, 11.0f), pal.mTextMuted, eFontAlign_Center);
	}

	// 1. Draw Blender-style Node Groups / Frames BEHIND wires and nodes
	const std::vector<cScriptNodeGroup>& vGroups = mGraph.GetGroups();
	for(size_t i = 0; i < vGroups.size(); ++i)
	{
		DrawGroupFrame(vGroups[i], vPos, vSz, fBaseZ + 0.05f + (float)i * 0.002f);
	}

	// 2. Draw all existing Bezier wires
	const std::vector<cScriptNodeLink>& vLinks = mGraph.GetLinks();
	for(int i = 0; i < (int)vLinks.size(); ++i)
	{
		const cScriptNode* pFrom = mGraph.FindNode(vLinks[i].mlFromNodeId);
		const cScriptNode* pTo   = mGraph.FindNode(vLinks[i].mlToNodeId);
		if(pFrom == NULL || pTo == NULL) continue;
		const cScriptNodeDef* pFromDef = cScriptNodeGraph::FindNodeDef(pFrom->msTypeId);

		cVector2f vA = WorldToCanvas(GetOutputPinWorldPos(*pFrom, vLinks[i].mlFromPinIdx));
		cVector2f vB = WorldToCanvas(GetInputPinWorldPos(*pTo));
		vA.x += vPos.x; vA.y += vPos.y;
		vB.x += vPos.x; vB.y += vPos.y;

		bool bHighlight = (i == mlHoveredLinkIdx || IsNodeSelected(vLinks[i].mlFromNodeId) || IsNodeSelected(vLinks[i].mlToNodeId));
		cColor colWire = pFromDef ? cScriptNodeGraph::GetCategoryAccentColor(pFromDef->mCategory) : cColor(0.35f, 0.7f, 1.0f, 1.0f);
		if(i == mlHoveredLinkIdx)
			colWire = cColor(0.98f, 0.35f, 0.38f, 1.0f);
		else if(!bHighlight)
			colWire.a = 0.84f;

		DrawBezierWire(vA, vB, fBaseZ + 0.20f, colWire, bHighlight);
	}

	// 3. Draw active wire being dragged (forward from output pin OR reverse from input pin)
	if(mbWiring)
	{
		if(!mbWireReverse)
		{
			const cScriptNode* pFrom = mGraph.FindNode(mlWireFromNodeId);
			if(pFrom)
			{
				cVector2f vA = WorldToCanvas(GetOutputPinWorldPos(*pFrom, mlWireFromPinIdx));
				cVector2f vB = WorldToCanvas(mvWireMouseWorld);
				vA.x += vPos.x; vA.y += vPos.y;
				vB.x += vPos.x; vB.y += vPos.y;
				DrawBezierWire(vA, vB, fBaseZ + 0.92f, cColor(0.25f, 0.96f, 0.65f, 1.0f), true);
			}
		}
		else
		{
			const cScriptNode* pTo = mGraph.FindNode(mlWireToNodeId);
			if(pTo)
			{
				cVector2f vA = WorldToCanvas(mvWireMouseWorld);
				cVector2f vB = WorldToCanvas(GetInputPinWorldPos(*pTo));
				vA.x += vPos.x; vA.y += vPos.y;
				vB.x += vPos.x; vB.y += vPos.y;
				DrawBezierWire(vA, vB, fBaseZ + 0.92f, cColor(0.25f, 0.96f, 0.65f, 1.0f), true);
			}
		}
	}

	// 4. Draw all node cards (selected nodes on top)
	const std::vector<cScriptNode>& vNodes = mGraph.GetNodes();
	for(size_t i = 0; i < vNodes.size(); ++i)
	{
		if(IsNodeSelected(vNodes[i].mlId)) continue;
		DrawNodeCard(vNodes[i], vPos, vSz, fBaseZ + 0.32f);
	}
	for(size_t i = 0; i < vNodes.size(); ++i)
	{
		if(!IsNodeSelected(vNodes[i].mlId)) continue;
		DrawNodeCard(vNodes[i], vPos, vSz, fBaseZ + 0.68f);
	}

	// 5. Draw marquee Box Selection rectangle
	if(mbBoxSelecting)
	{
		const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
		cVector2f vA = WorldToCanvas(mvBoxStartWorld);
		cVector2f vB = WorldToCanvas(mvBoxCurWorld);
		float x0 = vPos.x + cMath::Min(vA.x, vB.x);
		float y0 = vPos.y + cMath::Min(vA.y, vB.y);
		float w  = cMath::Abs(vB.x - vA.x);
		float h  = cMath::Abs(vB.y - vA.y);
		if(w > 2.0f && h > 2.0f)
		{
			cColor colBoxFill(pal.mAccent.r, pal.mAccent.g, pal.mAccent.b, 0.16f);
			cColor colBoxLine(pal.mAccentBright.r, pal.mAccentBright.g, pal.mAccentBright.b, 0.90f);
			DrawRoundedRect(cVector2f(x0, y0), cVector2f(w, h), 6.0f, fBaseZ + 0.95f, colBoxFill);
			DrawRoundedBorder(cVector2f(x0, y0), cVector2f(w, h), 6.0f, fBaseZ + 0.97f, colBoxLine);
		}
	}

	// 6. Interactive Corner Minimap
	if(mbShowMinimap)
		DrawMinimap(vPos, vSz, fBaseZ + 1.05f);

	// 7. Debug Trace Active HUD Pill (top-right of canvas when Debug Trace Mode is ON)
	if(mGraph.IsDebugTraceEnabled() && mpUiFont)
	{
		tWString sDbg = _W("DEBUG TRACE ON  (AddDebugMessage Active)");
		float fDW = 266.0f;
		float fDX = vPos.x + vSz.x - fDW - 12.0f;
		float fDY = vPos.y + 10.0f;
		DrawRoundedRect(cVector2f(fDX, fDY), cVector2f(fDW, 22.0f), 6.0f, fBaseZ + 1.08f, cColor(0.75f, 0.20f, 0.12f, 0.88f));
		DrawRoundedBorder(cVector2f(fDX, fDY), cVector2f(fDW, 22.0f), 6.0f, fBaseZ + 1.10f, cColor(1.0f, 0.55f, 0.25f, 0.95f));
		mpSet->DrawFont(sDbg, mpUiFont,
			cVector3f(fDX + fDW * 0.5f, fDY + 5.0f, fBaseZ + 1.12f),
			cVector2f(10.5f, 10.5f), cColor(1.0f, 0.96f, 0.90f, 1.0f), eFontAlign_Center);
	}

	// 8. Floating Status Toast Pill
	if(mfToastTimer > 0.0f && !msToastText.empty() && mpUiFont)
	{
		float fAlpha = cMath::Clamp(mfToastTimer * 2.5f, 0.0f, 1.0f);
		tWString sW = cString::To16Char(msToastText);
		float fTW = cMath::Clamp(mpUiFont->GetLength(cVector2f(11.5f, 11.5f), sW.c_str()) + 28.0f, 140.0f, vSz.x - 40.0f);
		float fTX = vPos.x + (vSz.x - fTW) * 0.5f;
		float fTY = vPos.y + vSz.y - 36.0f;
		DrawRoundedRect(cVector2f(fTX, fTY), cVector2f(fTW, 24.0f), 7.0f, fBaseZ + 1.18f, cColor(0.08f, 0.11f, 0.18f, 0.90f * fAlpha));
		DrawRoundedBorder(cVector2f(fTX, fTY), cVector2f(fTW, 24.0f), 7.0f, fBaseZ + 1.20f, cColor(0.35f, 0.78f, 1.0f, 0.85f * fAlpha));
		mpSet->DrawFont(sW, mpUiFont,
			cVector3f(fTX + fTW * 0.5f, fTY + 5.5f, fBaseZ + 1.22f),
			cVector2f(11.5f, 11.5f), cColor(0.95f, 0.98f, 1.0f, fAlpha), eFontAlign_Center);
	}
}

void cScriptNodeWorkspace::DrawPaletteDragGhost()
{
	if(!mbPaletteDragging || mpWhiteGfx == NULL || mpRootFrame == NULL) return;

	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	float fZ = mpRootFrame->GetGlobalPosition().z + 25.0f;

	// Determine label, accent color, and icon
	tWString sTitle = _W("New Node");
	tWString sSub   = _W("Drop on canvas");
	cColor colAcc   = pal.mAccent;
	cGuiGfxElement* pIcon = mpCatIcons[eScriptNodeCat_FlowLogic];

	if(mlPaletteDragSource == 0)
	{
		if(const cScriptNodeDef* pDef = cScriptNodeGraph::FindNodeDef(msPaletteDragTypeId))
		{
			sTitle = cString::To16Char(pDef->msTitle);
			colAcc = cScriptNodeGraph::GetCategoryAccentColor(pDef->mCategory);
			pIcon  = mpCatIcons[pDef->mCategory];
			sSub   = cString::To16Char(pDef->mbIsEvent ? "Event Trigger" : "Action Node");
		}
	}
	else if(mlPaletteDragSource == 1)
	{
		sTitle = cString::To16Char(mPaletteDragMapObj.msName);
		sSub   = cString::To16Char("Smart Node (" + mPaletteDragMapObj.msCategory + ")");
		if(mPaletteDragMapObj.msCategory == "Area")
		{
			colAcc = cScriptNodeGraph::GetCategoryAccentColor(eScriptNodeCat_Events);
			pIcon  = mpCatIcons[eScriptNodeCat_Events];
		}
		else if(mPaletteDragMapObj.msCategory == "Light" || mPaletteDragMapObj.msCategory == "Sound")
		{
			colAcc = cScriptNodeGraph::GetCategoryAccentColor(eScriptNodeCat_AudioAtmosphere);
			pIcon  = mpCatIcons[eScriptNodeCat_AudioAtmosphere];
		}
		else
		{
			colAcc = cScriptNodeGraph::GetCategoryAccentColor(eScriptNodeCat_DoorsEntities);
			pIcon  = mpCatIcons[eScriptNodeCat_DoorsEntities];
		}
	}
	else if(mlPaletteDragSource == 2 && mlPaletteDragTemplateIdx >= 0)
	{
		sTitle = cScriptNodeGraph::GetTemplateName(mlPaletteDragTemplateIdx);
		sSub   = _W("Preset Chain");
		colAcc = cScriptNodeGraph::GetCategoryAccentColor(eScriptNodeCat_FlowLogic);
		pIcon  = mpCatIcons[eScriptNodeCat_FlowLogic];
	}

	// Check if cursor is over the canvas drop area
	bool bOverCanvas = false;
	if(mpCanvasFrame)
	{
		cVector3f cp = mpCanvasFrame->GetGlobalPosition();
		cVector2f cs = mpCanvasFrame->GetSize();
		bOverCanvas = (mvPaletteDragCur.x >= cp.x && mvPaletteDragCur.x <= cp.x + cs.x &&
					   mvPaletteDragCur.y >= cp.y && mvPaletteDragCur.y <= cp.y + cs.y);
	}

	float fW = 204.0f;
	float fH = 62.0f;
	float fX = mvPaletteDragCur.x - fW * 0.5f;
	float fY = mvPaletteDragCur.y - 16.0f;
	float fRad = 9.0f;
	float fAlpha = bOverCanvas ? 0.94f : 0.72f;

	DrawRoundedRect(cVector2f(fX + 4.0f, fY + 6.0f), cVector2f(fW, fH), fRad, fZ, cColor(0.0f, 0.0f, 0.0f, 0.32f));
	DrawRoundedRect(cVector2f(fX, fY), cVector2f(fW, fH), fRad, fZ + 0.05f,
		cColor(pal.mCardSurface.r, pal.mCardSurface.g, pal.mCardSurface.b, fAlpha));
	DrawRoundedTopRect(cVector2f(fX, fY), cVector2f(fW, 26.0f), fRad, fZ + 0.10f,
		cColor(colAcc.r, colAcc.g, colAcc.b, fAlpha));

	cColor colBorder = bOverCanvas ? cColor(0.24f, 0.94f, 0.62f, 0.98f) : pal.mBorderStrong;
	DrawRoundedBorder(cVector2f(fX, fY), cVector2f(fW, fH), fRad, fZ + 0.18f, colBorder);

	float fTitleX = fX + 10.0f;
	if(pIcon)
	{
		mpSet->DrawGfx(pIcon, cVector3f(fX + 8.0f, fY + 5.0f, fZ + 0.20f), cVector2f(15.0f, 15.0f), cColor(1, 1, 1, fAlpha));
		fTitleX += 19.0f;
	}
	if(mpUiFont)
	{
		if(sTitle.size() > 21) sTitle = sTitle.substr(0, 19) + _W("..");
		mpSet->DrawFont(sTitle, mpUiFont, cVector3f(fTitleX, fY + 6.0f, fZ + 0.22f),
			cVector2f(12.0f, 12.0f), cColor(1.0f, 1.0f, 1.0f, fAlpha), eFontAlign_Left);
		mpSet->DrawFont(bOverCanvas ? (_W("+ Drop here: ") + sSub) : sSub, mpUiFont,
			cVector3f(fX + 12.0f, fY + 36.0f, fZ + 0.22f),
			cVector2f(10.5f, 10.5f), bOverCanvas ? cColor(0.28f, 0.96f, 0.66f, 1.0f) : pal.mTextMuted, eFontAlign_Left);
	}
}

//--------------------------------------------------------------------
// Palette & Map Objects
//--------------------------------------------------------------------

void cScriptNodeWorkspace::SetLeftTab(int alTab)
{
	mlLeftTab = alTab;
	mpBtnLeftNodes->SetPressed(alTab == 0, false);
	mpBtnLeftMap->SetPressed(alTab == 1, false);
	mpBtnLeftTemplates->SetPressed(alTab == 2, false);

	mpPanelNodes->SetVisible(alTab == 0);     mpPanelNodes->SetEnabled(alTab == 0);
	mpPanelMap->SetVisible(alTab == 1);       mpPanelMap->SetEnabled(alTab == 1);
	mpPanelTemplates->SetVisible(alTab == 2); mpPanelTemplates->SetEnabled(alTab == 2);
}

void cScriptNodeWorkspace::RebuildNodeCatalogList()
{
	mvFilteredNodeTypes.clear();

	int lCatSel = mpCmbNodeCat ? mpCmbNodeCat->GetSelectedItem() : 0;
	tString sQuery = mpTxtNodeSearch ? cString::ToLowerCase(cString::To8Char(mpTxtNodeSearch->GetText())) : "";

	const std::vector<cScriptNodeDef>& vCat = cScriptNodeGraph::GetNodeCatalog();
	for(size_t i = 0; i < vCat.size(); ++i)
	{
		const cScriptNodeDef& d = vCat[i];
		if(lCatSel > 0 && (int)d.mCategory != (lCatSel - 1))
			continue;

		if(!sQuery.empty())
		{
			tString sHay = cString::ToLowerCase(d.msTitle + " " + d.msTypeId + " " + d.msDescription);
			if(sHay.find(sQuery) == tString::npos)
				continue;
		}

		mvFilteredNodeTypes.push_back(d.msTypeId);
	}

	if(mvFilteredNodeTypes.empty())
		mlSelectedNodeListIdx = -1;
	else
		mlSelectedNodeListIdx = cMath::Clamp(mlSelectedNodeListIdx, 0, (int)mvFilteredNodeTypes.size() - 1);

	mfNodeListScrollY = 0.0f;
	UpdateNodeListScrollbar();

	if(mpLblNodeDesc && mlSelectedNodeListIdx >= 0 && mlSelectedNodeListIdx < (int)mvFilteredNodeTypes.size())
	{
		if(const cScriptNodeDef* pDef = cScriptNodeGraph::FindNodeDef(mvFilteredNodeTypes[mlSelectedNodeListIdx]))
			mpLblNodeDesc->SetText(cString::To16Char(pDef->msDescription));
	}
}

void cScriptNodeWorkspace::UpdateNodeListScrollbar()
{
	if(mpNodeListScroll == NULL || mpNodeListCanvas == NULL) return;
	float fViewH = mpNodeListCanvas->GetSize().y;
	float fTotalH = 6.0f + (float)mvFilteredNodeTypes.size() * (kNodeCardH + kNodeCardGap);
	float fMaxScroll = cMath::Max(0.0f, fTotalH - fViewH);
	mfNodeListScrollY = cMath::Clamp(mfNodeListScrollY, 0.0f, fMaxScroll);

	mbUpdatingNodeListScroll = true;
	int lMax = (int)ceilf(fMaxScroll);
	mpNodeListScroll->SetMaxValue(lMax);
	mpNodeListScroll->SetBarValueSize(cMath::Max(20, (int)fViewH));
	mpNodeListScroll->SetValue((int)mfNodeListScrollY, false);
	mpNodeListScroll->SetEnabled(lMax > 0);
	mbUpdatingNodeListScroll = false;
}

int cScriptNodeWorkspace::HitTestNodeCardList(float afGlobalY) const
{
	if(mpNodeListCanvas == NULL || mvFilteredNodeTypes.empty()) return -1;
	float fLocalY = afGlobalY - mpNodeListCanvas->GetGlobalPosition().y + mfNodeListScrollY - 4.0f;
	if(fLocalY < 0.0f) return -1;
	int lIdx = (int)(fLocalY / (kNodeCardH + kNodeCardGap));
	if(lIdx < 0 || lIdx >= (int)mvFilteredNodeTypes.size()) return -1;
	return lIdx;
}

void cScriptNodeWorkspace::SetMapObjects(const std::vector<cScriptMapObjectEntry>& avObjects)
{
	mvAllMapObjects = avObjects;
	RebuildMapObjectList();
	ValidateGraph();
	SyncToolbarBadges();
	// Refresh inspector pickers if a node is currently selected
	if(mlSelectedNodeId >= 0)
		RebuildInspector();
}

void cScriptNodeWorkspace::SetEventSequenceNames(const std::vector<tString>& avNames)
{
	mvEventSequenceNames = avNames;
	ValidateGraph();
	SyncToolbarBadges();
	if(mlSelectedNodeId >= 0)
		RebuildInspector();
}

void cScriptNodeWorkspace::RebuildMapObjectList()
{
	if(mpLstMapObjs == NULL) return;
	mpLstMapObjs->ClearItems();
	mvFilteredMapObjects.clear();

	static const char* kCats[] = { "All", "Entity", "Area", "Light", "Sound" };
	int lCatIdx = mpCmbMapCat ? mpCmbMapCat->GetSelectedItem() : 0;
	tString sWantCat = (lCatIdx >= 0 && lCatIdx < 5) ? kCats[lCatIdx] : "All";
	tString sQuery = mpTxtMapSearch ? cString::ToLowerCase(cString::To8Char(mpTxtMapSearch->GetText())) : "";

	for(size_t i = 0; i < mvAllMapObjects.size(); ++i)
	{
		const cScriptMapObjectEntry& o = mvAllMapObjects[i];
		if(sWantCat != "All" && o.msCategory != sWantCat)
			continue;
		if(!sQuery.empty() && cString::ToLowerCase(o.msName).find(sQuery) == tString::npos)
			continue;

		tString sTag = (o.msCategory == "Area") ? "[Area] " :
					   (o.msCategory == "Light") ? "[Light] " :
					   (o.msCategory == "Sound") ? "[Snd] " : "[Ent] ";
		mpLstMapObjs->AddItem(cString::To16Char(sTag + o.msName));
		mvFilteredMapObjects.push_back(o);
	}
}

void cScriptNodeWorkspace::RebuildTemplateList()
{
	if(mpLstTemplates == NULL) return;
	mpLstTemplates->ClearItems();
	for(int i = 0; i < cScriptNodeGraph::GetTemplateCount(); ++i)
		mpLstTemplates->AddItem(cScriptNodeGraph::GetTemplateName(i));
	if(cScriptNodeGraph::GetTemplateCount() > 0)
	{
		mpLstTemplates->SetSelectedItem(0, false, false);
		mpLblTemplateDesc->SetText(cScriptNodeGraph::GetTemplateDescription(0));
	}
}

//--------------------------------------------------------------------
// Node Spawning, Selection & Inspector
//--------------------------------------------------------------------

void cScriptNodeWorkspace::SelectNode(int alNodeId)
{
	SelectSingleNode(alNodeId);
}

void cScriptNodeWorkspace::QueueDestroyWidget(iWidget* apWidget)
{
	if(apWidget == NULL) return;
	apWidget->SetVisible(false);
	apWidget->SetEnabled(false);
	apWidget->SetPosition(cVector3f(0.0f, 0.0f, -5.0f));
	apWidget->SetSize(cVector2f(0.0f, 0.0f));
	mvPendingDestroyWidgets.push_back(apWidget);
}

void cScriptNodeWorkspace::FlushPendingDestroyWidgets()
{
	if(mvPendingDestroyWidgets.empty()) return;
	std::vector<iWidget*> vToKill;
	vToKill.swap(mvPendingDestroyWidgets);
	if(mpSet == NULL || mpSet->IsDestroyingSet()) return;
	for(size_t i = 0; i < vToKill.size(); ++i)
	{
		if(vToKill[i] && mpSet->IsValidWidget(vToKill[i]))
			mpSet->DestroyWidget(vToKill[i]);
	}
}

void cScriptNodeWorkspace::ClearInspectorRows()
{
	for(size_t i = 0; i < mvInspectorRows.size(); ++i)
	{
		if(mvInspectorRows[i].mpLabel)    QueueDestroyWidget(mvInspectorRows[i].mpLabel);
		if(mvInspectorRows[i].mpTextBox)  QueueDestroyWidget(mvInspectorRows[i].mpTextBox);
		if(mvInspectorRows[i].mpCheckBox) QueueDestroyWidget(mvInspectorRows[i].mpCheckBox);
		if(mvInspectorRows[i].mpComboBox) QueueDestroyWidget(mvInspectorRows[i].mpComboBox);
		if(mvInspectorRows[i].mpButton)   QueueDestroyWidget(mvInspectorRows[i].mpButton);
	}
	mvInspectorRows.clear();
}

void cScriptNodeWorkspace::PopulatePickerCombo(cWidgetComboBox* apCombo, eScriptParamKind aKind, const tString& asCurrentVal)
{
	if(apCombo == NULL) return;
	apCombo->ClearItems();
	if(aKind == eScriptParam_EventSequence)
	{
		apCombo->AddItem(_W("-- Pick Event Sequence --"));
		for(size_t i = 0; i < mvEventSequenceNames.size(); ++i)
			apCombo->AddItem(cString::To16Char(mvEventSequenceNames[i]));
		apCombo->SetSelectedItem(0, false, false);
		return;
	}
	apCombo->AddItem(_W("-- Pick from Map/Lang --"));

	if(aKind == eScriptParam_LangCategory || aKind == eScriptParam_LangEntry)
	{
		iToolhubHost* pHost = mpEditor ? mpEditor->GetToolhubHost() : NULL;
		iEditorBase* pLangBase = pHost ? pHost->GetToolhubEditor((int)eToolhubTab_Lang) : NULL;
		cLangEditor* pLangEd = (cLangEditor*)pLangBase;
		if(pLangEd && pLangEd->GetLangWindow())
		{
			const std::vector<cLangCategory>& vCats = pLangEd->GetLangWindow()->GetCategories();
			if(aKind == eScriptParam_LangCategory)
			{
				for(size_t i = 0; i < vCats.size(); ++i)
					apCombo->AddItem(cString::To16Char(vCats[i].msName));
			}
			else
			{
				for(size_t c = 0; c < vCats.size(); ++c)
				{
					for(size_t e = 0; e < vCats[c].mvEntries.size(); ++e)
						apCombo->AddItem(cString::To16Char(vCats[c].mvEntries[e].msName));
				}
			}
		}
	}
	else
	{
		if(aKind == eScriptParam_MapAny)
			apCombo->AddItem(_W("Player"));

		for(size_t i = 0; i < mvAllMapObjects.size(); ++i)
		{
			const cScriptMapObjectEntry& o = mvAllMapObjects[i];
			bool bOk = false;
			if(aKind == eScriptParam_MapAny) bOk = true;
			else if(aKind == eScriptParam_MapArea) bOk = (o.msCategory == "Area");
			else if(aKind == eScriptParam_MapEntity) bOk = (o.msCategory == "Entity");
			else if(aKind == eScriptParam_MapLight) bOk = (o.msCategory == "Light");
			else if(aKind == eScriptParam_MapSound) bOk = (o.msCategory == "Sound");
			else if(aKind == eScriptParam_MapPathNode)
				bOk = (cString::ToLowerCase(o.msName).find("pathnode") != tString::npos || o.msCategory == "Area");

			if(bOk)
				apCombo->AddItem(cString::To16Char(o.msName));
		}
	}

	apCombo->SetSelectedItem(0, false, false);
}

void cScriptNodeWorkspace::RebuildInspector()
{
	ClearInspectorRows();
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	float fW = mpInspScrollFrame->GetSize().x - 22.0f;
	if(fW < 150.0f) fW = 190.0f;

	// Case 1: Group Frame selected
	if(mlSelectedGroupId >= 0)
	{
		cScriptNodeGroup* pGrp = mGraph.FindGroup(mlSelectedGroupId);
		if(pGrp != NULL)
		{
			mpLblInspHeader->SetText(_W("NODE GROUP FRAME"));
			mpLblInspHeader->SetDefaultFontColor(pGrp->mColor);
			mpLblInspDesc->SetText(_W("Rename this group frame, pick its tint color, or drag its header on the canvas to move all grouped nodes together."));
			mpBtnUnlinkNode->SetVisible(false);
			mpBtnUnlinkNode->SetEnabled(false);

			mbSyncingInspector = true;
			float fY = 4.0f;

			// Group Title row
			{
				cNodeInspectorRow row;
				row.mpLabel = mpSet->CreateWidgetLabel(cVector3f(4.0f, fY, 1.0f), cVector2f(fW, 15.0f), _W("Group Name:"), mpInspScrollFrame);
				row.mpLabel->SetDefaultFontSize(cVector2f(11.5f, 11.5f));
				row.mpLabel->SetDefaultFontColor(pal.mTextPrimary);
				fY += 17.0f;

				row.mpTextBox = mpSet->CreateWidgetTextBox(cVector3f(4.0f, fY, 1.0f), cVector2f(fW, 24.0f), cString::To16Char(pGrp->msTitle), mpInspScrollFrame);
				row.mpTextBox->SetCallbackOnLostFocus(false);
				row.mpTextBox->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(GroupTitle_Changed));
				mvInspectorRows.push_back(row);
				fY += 32.0f;
			}

			// Group Frame Color preset dropdown
			{
				cNodeInspectorRow row;
				row.mpLabel = mpSet->CreateWidgetLabel(cVector3f(4.0f, fY, 1.0f), cVector2f(fW, 15.0f), _W("Frame Accent Color:"), mpInspScrollFrame);
				row.mpLabel->SetDefaultFontSize(cVector2f(11.5f, 11.5f));
				row.mpLabel->SetDefaultFontColor(pal.mTextPrimary);
				fY += 17.0f;

				row.mpComboBox = mpSet->CreateWidgetComboBox(cVector3f(4.0f, fY, 1.0f), cVector2f(fW, 24.0f), _W(""), mpInspScrollFrame);
				int lBestIdx = 0;
				float fBestDist = 999.0f;
				for(int c = 0; c < kGroupColorCount; ++c)
				{
					row.mpComboBox->AddItem(kGroupColors[c].mpName);
					float dr = pGrp->mColor.r - kGroupColors[c].r;
					float dg = pGrp->mColor.g - kGroupColors[c].g;
					float db = pGrp->mColor.b - kGroupColors[c].b;
					float d = dr * dr + dg * dg + db * db;
					if(d < fBestDist) { fBestDist = d; lBestIdx = c; }
				}
				row.mpComboBox->SetSelectedItem(lBestIdx, false, false);
				row.mpComboBox->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(GroupColor_Changed));
				mvInspectorRows.push_back(row);
				fY += 34.0f;
			}

			// Action buttons
			auto AddActBtn = [&](const wchar_t* asLbl, int alActId)
			{
				cNodeInspectorRow row;
				row.mpButton = mpSet->CreateWidgetButton(cVector3f(4.0f, fY, 1.0f), cVector2f(fW, 26.0f), asLbl, mpInspScrollFrame);
				row.mpButton->SetUserValue(alActId);
				row.mpButton->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InspectorActionBtn_Pressed));
				mvInspectorRows.push_back(row);
				fY += 32.0f;
			};

			AddActBtn(_W("Select All Nodes in Group"), eInspAct_SelectGrpNodes);
			AddActBtn(_W("Ungroup (Keep Nodes)"), eInspAct_UngroupKeep);
			AddActBtn(_W("Delete Group & Member Nodes"), eInspAct_DeleteGrpAll);

			mbSyncingInspector = false;
			tWString sInfo = _W("// Group '") + cString::To16Char(pGrp->msTitle) + _W("' (")
						   + cString::ToStringW((int)pGrp->mvMemberNodeIds.size()) + _W(" nodes)");
			mpLblInspPreview->SetText(sInfo);
			return;
		}
		mlSelectedGroupId = -1;
	}

	// Case 2: Multiple nodes selected
	if(msetSelectedNodeIds.size() > 1)
	{
		tWString sHdr = cString::ToStringW((int)msetSelectedNodeIds.size()) + _W(" NODES SELECTED");
		mpLblInspHeader->SetText(sHdr);
		mpLblInspHeader->SetDefaultFontColor(pal.mAccentBright);
		mpLblInspDesc->SetText(_W("Drag any selected node to move the whole selection, or press Ctrl+G to wrap them in a renameable Group Frame."));
		mpBtnUnlinkNode->SetVisible(false);
		mpBtnUnlinkNode->SetEnabled(false);

		float fY = 6.0f;
		auto AddMultiBtn = [&](const wchar_t* asLbl, int alActId)
		{
			cNodeInspectorRow row;
			row.mpButton = mpSet->CreateWidgetButton(cVector3f(4.0f, fY, 1.0f), cVector2f(fW, 26.0f), asLbl, mpInspScrollFrame);
			row.mpButton->SetUserValue(alActId);
			row.mpButton->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InspectorActionBtn_Pressed));
			mvInspectorRows.push_back(row);
			fY += 32.0f;
		};

		AddMultiBtn(_W("Group into Frame (Ctrl+G)"), eInspAct_GroupSelected);
		AddMultiBtn(_W("Stack Vertically (Clean Fan-Out)"), eInspAct_StackVertical);
		AddMultiBtn(_W("Align Left Edges"), eInspAct_AlignLeft);
		AddMultiBtn(_W("Align & Distribute Horizontally"), eInspAct_AlignTop);
		AddMultiBtn(_W("Auto-Arrange Entire Graph"), eInspAct_AutoLayout);
		AddMultiBtn(_W("Duplicate Selection (Ctrl+D)"), eInspAct_DupSelected);
		AddMultiBtn(_W("Delete Selection (Del)"), eInspAct_DelSelected);

		mpLblInspPreview->SetText(_W("// Tip: Connect multiple actions to one output pin - they run top-to-bottom!"));
		return;
	}

	// Case 3: Single node selected (or none)
	cScriptNode* pNode = mGraph.FindNode(mlSelectedNodeId);
	const cScriptNodeDef* pDef = pNode ? cScriptNodeGraph::FindNodeDef(pNode->msTypeId) : NULL;

	if(pNode == NULL || pDef == NULL)
	{
		mpLblInspHeader->SetText(_W("NODE INSPECTOR"));
		mpLblInspHeader->SetDefaultFontColor(pal.mAccent);
		mpLblInspDesc->SetText(_W("Click a node or group to edit, drag from the left list to drop onto the canvas, or Left-drag empty canvas to Box Select."));
		mpBtnUnlinkNode->SetVisible(false);
		mpBtnUnlinkNode->SetEnabled(false);
		mpLblInspPreview->SetText(_W("// Select a node to preview its generated AngelScript"));
		return;
	}

	mpLblInspHeader->SetText(cString::To16Char(pDef->msTitle));
	mpLblInspHeader->SetDefaultFontColor(cScriptNodeGraph::GetCategoryAccentColor(pDef->mCategory));
	mpLblInspDesc->SetText(cString::To16Char(pDef->msDescription));

	bool bHasPins = (!pDef->mbIsEvent || !pDef->mvOutPinLabels.empty());
	mpBtnUnlinkNode->SetVisible(bHasPins);
	mpBtnUnlinkNode->SetEnabled(bHasPins);

	mbSyncingInspector = true;
	float fY = 4.0f;
	tString sFirstMapEntity;

	// Live Graph Validator diagnostics banner at top of Inspector when node has issues!
	{
		std::map<int, sNodeValidationInfo>::const_iterator vit = mmapValidation.find(pNode->mlId);
		if(vit != mmapValidation.end() && !vit->second.mvMessages.empty())
		{
			tString sJoined;
			for(size_t mi = 0; mi < vit->second.mvMessages.size(); ++mi)
			{
				if(mi > 0) sJoined += "\n";
				sJoined += vit->second.mvMessages[mi];
			}
			float fDiagH = cMath::Clamp(18.0f + (float)vit->second.mvMessages.size() * 15.0f, 30.0f, 78.0f);
			cNodeInspectorRow diagRow;
			diagRow.mpLabel = mpSet->CreateWidgetLabel(cVector3f(4.0f, fY, 1.0f), cVector2f(fW, fDiagH), cString::To16Char(sJoined), mpInspScrollFrame);
			diagRow.mpLabel->SetDefaultFontSize(cVector2f(10.5f, 10.5f));
			diagRow.mpLabel->SetWordWrap(true);
			diagRow.mpLabel->SetDefaultFontColor(vit->second.mlSeverity == 2
				? cColor(0.98f, 0.36f, 0.38f, 1.0f)
				: cColor(0.98f, 0.76f, 0.22f, 1.0f));
			mvInspectorRows.push_back(diagRow);
			fY += fDiagH + 6.0f;
		}
	}

	for(int i = 0; i < (int)pDef->mvParams.size(); ++i)
	{
		const cScriptNodeParamDef& pd = pDef->mvParams[i];
		tString sCurVal = (i < (int)pNode->mvParamValues.size()) ? pNode->mvParamValues[i] : pd.msDefaultValue;

		cNodeInspectorRow row;
		row.mlParamIndex = i;
		row.mKind = pd.mKind;

		if(pd.mKind == eScriptParam_Bool)
		{
			row.mpCheckBox = mpSet->CreateWidgetCheckBox(cVector3f(4.0f, fY + 2.0f, 1.0f), cVector2f(fW, 20.0f), cString::To16Char(pd.msLabel), mpInspScrollFrame);
			row.mpCheckBox->SetChecked(cScriptNodeGraph::FormatBoolLiteral(sCurVal, true) == "true", false);
			row.mpCheckBox->SetUserValue(i);
			row.mpCheckBox->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(InspectorBool_Changed));
			fY += 26.0f;
		}
		else if(pd.mKind == eScriptParam_Enum)
		{
			row.mpLabel = mpSet->CreateWidgetLabel(cVector3f(4.0f, fY, 1.0f), cVector2f(fW, 15.0f), cString::To16Char(pd.msLabel + ":"), mpInspScrollFrame);
			row.mpLabel->SetDefaultFontSize(cVector2f(11.5f, 11.5f));
			row.mpLabel->SetDefaultFontColor(pal.mTextPrimary);
			fY += 16.0f;

			row.mpComboBox = mpSet->CreateWidgetComboBox(cVector3f(4.0f, fY, 1.0f), cVector2f(fW, 22.0f), _W(""), mpInspScrollFrame);
			row.mpComboBox->SetUserValue(i);

			// Parse pipe-separated options (prefer exact match over prefix match!)
			int lExactIdx = -1;
			int lPrefixIdx = -1;
			int lOptIdx = 0;
			size_t lStart = 0;
			while(lStart <= pd.msEnumOptions.size())
			{
				size_t lBar = pd.msEnumOptions.find('|', lStart);
				tString sOpt = (lBar == tString::npos) ? pd.msEnumOptions.substr(lStart) : pd.msEnumOptions.substr(lStart, lBar - lStart);
				row.mpComboBox->AddItem(cString::To16Char(sOpt));
				if(sOpt == sCurVal)
					lExactIdx = lOptIdx;
				else if(lPrefixIdx < 0 && !sCurVal.empty() && sOpt.find(sCurVal) == 0 &&
						(sOpt.size() == sCurVal.size() || sOpt[sCurVal.size()] == ' '))
					lPrefixIdx = lOptIdx;
				++lOptIdx;
				if(lBar == tString::npos) break;
				lStart = lBar + 1;
			}
			int lMatchIdx = (lExactIdx >= 0) ? lExactIdx : ((lPrefixIdx >= 0) ? lPrefixIdx : 0);
			row.mpComboBox->SetSelectedItem(lMatchIdx, false, false);
			row.mpComboBox->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(InspectorCombo_Changed));
			fY += 28.0f;
		}
		else
		{
			row.mpLabel = mpSet->CreateWidgetLabel(cVector3f(4.0f, fY, 1.0f), cVector2f(fW, 15.0f), cString::To16Char(pd.msLabel + ":"), mpInspScrollFrame);
			row.mpLabel->SetDefaultFontSize(cVector2f(11.5f, 11.5f));
			row.mpLabel->SetDefaultFontColor(pal.mTextPrimary);
			fY += 16.0f;

			row.mpTextBox = mpSet->CreateWidgetTextBox(cVector3f(4.0f, fY, 1.0f), cVector2f(fW, 22.0f), cString::To16Char(sCurVal), mpInspScrollFrame);
			row.mpTextBox->SetCallbackOnLostFocus(false);
			row.mpTextBox->SetUserValue(i);
			row.mpTextBox->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(InspectorText_Changed));
			fY += 26.0f;

			bool bNeedsPicker = (pd.mKind == eScriptParam_MapAny || pd.mKind == eScriptParam_MapArea ||
								 pd.mKind == eScriptParam_MapEntity || pd.mKind == eScriptParam_MapLight ||
								 pd.mKind == eScriptParam_MapSound || pd.mKind == eScriptParam_MapPathNode ||
								 pd.mKind == eScriptParam_LangCategory || pd.mKind == eScriptParam_LangEntry ||
								 pd.mKind == eScriptParam_EventSequence);
			if(bNeedsPicker)
			{
				if(sFirstMapEntity.empty() && !sCurVal.empty() && sCurVal != "Player" &&
				   (pd.mKind == eScriptParam_MapAny || pd.mKind == eScriptParam_MapArea ||
					pd.mKind == eScriptParam_MapEntity || pd.mKind == eScriptParam_MapLight ||
					pd.mKind == eScriptParam_MapSound || pd.mKind == eScriptParam_MapPathNode))
				{
					sFirstMapEntity = sCurVal;
				}
				row.mpComboBox = mpSet->CreateWidgetComboBox(cVector3f(4.0f, fY, 1.0f), cVector2f(fW, 21.0f), _W(""), mpInspScrollFrame);
				row.mpComboBox->SetUserValue(i);
				row.mpComboBox->SetMaxShownItems(8);
				PopulatePickerCombo(row.mpComboBox, pd.mKind, sCurVal);
				row.mpComboBox->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(InspectorCombo_Changed));
				fY += 27.0f;
			}
		}

		mvInspectorRows.push_back(row);
	}

	// Cross-tab Studio Bridge: Locate referenced map entity directly in Level Editor 3D viewport
	if(!sFirstMapEntity.empty())
	{
		fY += 4.0f;
		cNodeInspectorRow locRow;
		tWString sLocTxt = _W("Locate '") + cString::To16Char(sFirstMapEntity) + _W("' in 3D");
		locRow.mpButton = mpSet->CreateWidgetButton(cVector3f(4.0f, fY, 1.0f), cVector2f(fW, 24.0f), sLocTxt, mpInspScrollFrame);
		locRow.mpButton->SetUserValue(eInspAct_LocateInMap);
		locRow.mpButton->SetToolTip(_W("Switch to Level Editor, select this object, and frame it in the 3D viewports"));
		locRow.mpButton->SetToolTipEnabled(true);
		locRow.mpButton->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InspectorActionBtn_Pressed));
		mvInspectorRows.push_back(locRow);
		fY += 28.0f;
	}

	mbSyncingInspector = false;
	UpdateInspectorPreview();
}

void cScriptNodeWorkspace::UpdateInspectorPreview()
{
	if(mpLblInspPreview == NULL) return;
	if(mlSelectedNodeId < 0)
	{
		if(mpBtnViewRawCode) mpBtnViewRawCode->SetEnabled(false);
		mpLblInspPreview->SetText(_W("// Select a node to preview its generated AngelScript"));
		return;
	}
	tString sCode = mGraph.PreviewChainCode(mlSelectedNodeId);
	if(sCode.size() > 420) sCode = sCode.substr(0, 417) + "...";
	mpLblInspPreview->SetText(cString::To16Char(sCode.empty() ? "// (No code emitted)" : sCode));
	if(mpBtnViewRawCode)
	{
		tString sNeedle = mGraph.GetNodeCodeSearchNeedle(mlSelectedNodeId);
		mpBtnViewRawCode->SetEnabled(!sNeedle.empty());
	}
}

void cScriptNodeWorkspace::RefreshAfterGraphLoad()
{
	mvUndoStack.clear();
	mvRedoStack.clear();
	msetSelectedNodeIds.clear();
	mlSelectedNodeId = -1;
	mlSelectedGroupId = -1;
	mlHoveredNodeId = -1;
	mlHoveredGroupId = -1;
	mlHoveredLinkIdx = -1;
	mlHoveredOutPinNodeId = -1;
	mlHoveredInPinNodeId = -1;
	mbDraggingNode = false;
	mbDraggingGroup = false;
	mbResizingSticky = false;
	mlResizeStickyNodeId = -1;
	mbDraggingMinimap = false;
	mbBoxSelecting = false;
	mbWiring = false;
	mbPaletteDragPending = false;
	mbPaletteDragging = false;
	mlIssueCycleIdx = -1;
	FitAllGroupBounds();
	ValidateGraph();
	SyncToolbarBadges();
	RebuildInspector();
	FitView();
}

void cScriptNodeWorkspace::FitView()
{
	if(mpCanvasFrame == NULL) return;
	const cVector2f vSz = mpCanvasFrame->GetSize();
	const std::vector<cScriptNode>& v = mGraph.GetNodes();
	const std::vector<cScriptNodeGroup>& vGrps = mGraph.GetGroups();

	if(v.empty() && vGrps.empty())
	{
		mvPan = cVector2f(-40.0f, -40.0f);
		mfZoom = 1.0f;
		if(mpBtnResetZoom) mpBtnResetZoom->SetText(_W("100%"));
		return;
	}

	bool bAny = false;
	float fMinX = 0, fMinY = 0, fMaxX = 0, fMaxY = 0;
	for(size_t i = 0; i < v.size(); ++i)
	{
		cVector2f ns = GetNodeSizeWorld(v[i]);
		if(!bAny) { fMinX = v[i].mfX; fMinY = v[i].mfY; fMaxX = v[i].mfX + ns.x; fMaxY = v[i].mfY + ns.y; bAny = true; }
		else
		{
			if(v[i].mfX < fMinX) fMinX = v[i].mfX;
			if(v[i].mfY < fMinY) fMinY = v[i].mfY;
			if(v[i].mfX + ns.x > fMaxX) fMaxX = v[i].mfX + ns.x;
			if(v[i].mfY + ns.y > fMaxY) fMaxY = v[i].mfY + ns.y;
		}
	}
	for(size_t i = 0; i < vGrps.size(); ++i)
	{
		const cScriptNodeGroup& g = vGrps[i];
		if(!bAny) { fMinX = g.mfX; fMinY = g.mfY; fMaxX = g.mfX + g.mfW; fMaxY = g.mfY + g.mfH; bAny = true; }
		else
		{
			if(g.mfX < fMinX) fMinX = g.mfX;
			if(g.mfY < fMinY) fMinY = g.mfY;
			if(g.mfX + g.mfW > fMaxX) fMaxX = g.mfX + g.mfW;
			if(g.mfY + g.mfH > fMaxY) fMaxY = g.mfY + g.mfH;
		}
	}

	float fBoundsW = cMath::Max(200.0f, (fMaxX - fMinX) + 100.0f);
	float fBoundsH = cMath::Max(160.0f, (fMaxY - fMinY) + 100.0f);
	float fScaleX = vSz.x / fBoundsW;
	float fScaleY = vSz.y / fBoundsH;
	mfZoom = cMath::Clamp(cMath::Min(fScaleX, fScaleY), kMinZoom, 1.0f);

	float fCenterX = (fMinX + fMaxX) * 0.5f;
	float fCenterY = (fMinY + fMaxY) * 0.5f;
	mvPan.x = fCenterX - (vSz.x * 0.5f) / mfZoom;
	mvPan.y = fCenterY - (vSz.y * 0.5f) / mfZoom;

	if(mpBtnResetZoom)
		mpBtnResetZoom->SetText(cString::ToStringW((int)(mfZoom * 100.0f + 0.5f)) + _W("%"));
}

void cScriptNodeWorkspace::ClearGraphWithUndo()
{
	if(mGraph.IsEmpty()) return;
	PushUndo();
	mGraph.Clear();
	msetSelectedNodeIds.clear();
	mlSelectedNodeId = -1;
	mlSelectedGroupId = -1;
	RebuildInspector();
	NotifyGraphModified();
}

//--------------------------------------------------------------------
// Actions (Add, Duplicate, Delete, Spawn Template)
//--------------------------------------------------------------------

void cScriptNodeWorkspace::AddSelectedCatalogNode()
{
	int lSel = mlSelectedNodeListIdx;
	if(lSel < 0 || lSel >= (int)mvFilteredNodeTypes.size()) return;

	const tString& sTypeId = mvFilteredNodeTypes[lSel];
	const cScriptNodeDef* pDef = cScriptNodeGraph::FindNodeDef(sTypeId);
	if(pDef == NULL) return;

	PushUndo();

	cVector2f vCanvasSz = mpCanvasFrame ? mpCanvasFrame->GetSize() : cVector2f(600, 400);
	cVector2f vSpawn = CanvasToWorld(vCanvasSz * 0.5f) - cVector2f(kNodeW * 0.5f, 45.0f);

	// Auto-place neatly & auto-connect (supports multi-output fan-out stacking!)
	int lAutoWireFromId = -1;
	if(!pDef->mbIsEvent && mlSelectedNodeId >= 0)
	{
		if(const cScriptNode* pPrev = mGraph.FindNode(mlSelectedNodeId))
		{
			std::vector<int> vExisting = mGraph.GetTargetNodesForPin(pPrev->mlId, 0);
			if(vExisting.empty())
			{
				vSpawn = cVector2f(pPrev->mfX + 270.0f, pPrev->mfY);
				lAutoWireFromId = pPrev->mlId;
			}
			else
			{
				// Fan out cleanly below the lowest existing connected target!
				float fMaxY = pPrev->mfY;
				for(size_t i = 0; i < vExisting.size(); ++i)
				{
					if(const cScriptNode* pT = mGraph.FindNode(vExisting[i]))
					{
						float fBot = pT->mfY + GetNodeSizeWorld(*pT).y + 22.0f;
						if(fBot > fMaxY) fMaxY = fBot;
					}
				}
				vSpawn = cVector2f(pPrev->mfX + 270.0f, floorf(fMaxY / 10.0f + 0.5f) * 10.0f);
				lAutoWireFromId = pPrev->mlId;
			}
		}
	}

	cScriptNode* pNew = mGraph.AddNode(sTypeId, vSpawn.x, vSpawn.y);
	if(pNew)
	{
		if(pNew->msTypeId == "StartEventSequence" && !mvEventSequenceNames.empty() && !pNew->mvParamValues.empty())
			pNew->mvParamValues[0] = mvEventSequenceNames[0];
		if(lAutoWireFromId >= 0)
			mGraph.Connect(lAutoWireFromId, 0, pNew->mlId);
		SelectSingleNode(pNew->mlId);
		NotifyGraphModified();
	}
}

void cScriptNodeWorkspace::AddSelectedMapObjectNode()
{
	if(mpLstMapObjs == NULL) return;
	int lSel = mpLstMapObjs->GetSelectedItem();
	if(lSel < 0 || lSel >= (int)mvFilteredMapObjects.size()) return;

	const cScriptMapObjectEntry& obj = mvFilteredMapObjects[lSel];
	PushUndo();

	cVector2f vCanvasSz = mpCanvasFrame ? mpCanvasFrame->GetSize() : cVector2f(600, 400);
	cVector2f vSpawn = CanvasToWorld(vCanvasSz * 0.5f) - cVector2f(kNodeW * 0.5f, 45.0f);

	int lAutoWireFromId = -1;
	if(mlSelectedNodeId >= 0)
	{
		if(const cScriptNode* pPrev = mGraph.FindNode(mlSelectedNodeId))
		{
			std::vector<int> vExisting = mGraph.GetTargetNodesForPin(pPrev->mlId, 0);
			float fTargetY = pPrev->mfY;
			for(size_t i = 0; i < vExisting.size(); ++i)
			{
				if(const cScriptNode* pT = mGraph.FindNode(vExisting[i]))
				{
					float fBot = pT->mfY + GetNodeSizeWorld(*pT).y + 22.0f;
					if(fBot > fTargetY) fTargetY = fBot;
				}
			}
			vSpawn = cVector2f(pPrev->mfX + 270.0f, floorf(fTargetY / 10.0f + 0.5f) * 10.0f);
			lAutoWireFromId = pPrev->mlId;
		}
	}

	cScriptNode* pNew = mGraph.AddNodeForMapObject(obj.msName, obj.msCategory, vSpawn.x, vSpawn.y);
	if(pNew)
	{
		const cScriptNodeDef* pDef = cScriptNodeGraph::FindNodeDef(pNew->msTypeId);
		if(lAutoWireFromId >= 0 && pDef && !pDef->mbIsEvent)
			mGraph.Connect(lAutoWireFromId, 0, pNew->mlId);
		SelectSingleNode(pNew->mlId);
		NotifyGraphModified();
	}
}

void cScriptNodeWorkspace::SpawnSelectedTemplate()
{
	if(mpLstTemplates == NULL) return;
	int lSel = mpLstTemplates->GetSelectedItem();
	if(lSel < 0 || lSel >= cScriptNodeGraph::GetTemplateCount()) return;

	PushUndo();

	float fOriginX = 40.0f;
	float fOriginY = 40.0f;
	const std::vector<cScriptNode>& v = mGraph.GetNodes();
	for(size_t i = 0; i < v.size(); ++i)
	{
		cVector2f ns = GetNodeSizeWorld(v[i]);
		if(v[i].mfY + ns.y + 54.0f > fOriginY)
			fOriginY = v[i].mfY + ns.y + 54.0f;
	}

	int lFirstId = mGraph.SpawnTemplate(lSel, fOriginX, fOriginY);
	if(lFirstId >= 0)
	{
		SelectSingleNode(lFirstId);
		FitView();
		NotifyGraphModified();
	}
}

void cScriptNodeWorkspace::DeleteSelectedNode()
{
	if(mlSelectedGroupId >= 0)
	{
		// Deleting a selected Group Frame safely ungroups it (keeps the nodes!)
		UngroupSelected();
		return;
	}

	if(msetSelectedNodeIds.empty()) return;
	PushUndo();

	std::vector<int> vIds(msetSelectedNodeIds.begin(), msetSelectedNodeIds.end());
	for(size_t i = 0; i < vIds.size(); ++i)
		mGraph.RemoveNode(vIds[i]);

	// Clean up any groups that are now completely empty
	std::vector<cScriptNodeGroup>& vGrps = mGraph.GetGroups();
	for(size_t i = vGrps.size(); i > 0; --i)
	{
		if(vGrps[i - 1].mvMemberNodeIds.empty())
			vGrps.erase(vGrps.begin() + (i - 1));
	}
	FitAllGroupBounds();

	msetSelectedNodeIds.clear();
	mlSelectedNodeId = -1;
	RebuildInspector();
	NotifyGraphModified();
}

void cScriptNodeWorkspace::DuplicateSelectedNode()
{
	if(msetSelectedNodeIds.empty()) return;
	PushUndo();

	std::map<int, int> mapOldToNew;
	std::vector<int> vOrig(msetSelectedNodeIds.begin(), msetSelectedNodeIds.end());
	for(size_t i = 0; i < vOrig.size(); ++i)
	{
		if(cScriptNode* pCopy = mGraph.DuplicateNode(vOrig[i], 40.0f, 40.0f))
			mapOldToNew[vOrig[i]] = pCopy->mlId;
	}

	// Preserve internal links between duplicated nodes!
	std::vector<cScriptNodeLink> vOrigLinks = mGraph.GetLinks();
	for(size_t i = 0; i < vOrigLinks.size(); ++i)
	{
		std::map<int, int>::iterator itFrom = mapOldToNew.find(vOrigLinks[i].mlFromNodeId);
		std::map<int, int>::iterator itTo   = mapOldToNew.find(vOrigLinks[i].mlToNodeId);
		if(itFrom != mapOldToNew.end() && itTo != mapOldToNew.end())
			mGraph.Connect(itFrom->second, vOrigLinks[i].mlFromPinIdx, itTo->second);
	}

	msetSelectedNodeIds.clear();
	mlSelectedGroupId = -1;
	for(std::map<int, int>::const_iterator it = mapOldToNew.begin(); it != mapOldToNew.end(); ++it)
		msetSelectedNodeIds.insert(it->second);
	mlSelectedNodeId = (msetSelectedNodeIds.size() == 1) ? *msetSelectedNodeIds.begin() : -1;

	RebuildInspector();
	NotifyGraphModified();
}

//--------------------------------------------------------------------
// Callbacks - Root Overlay & Left Palette Drag-and-Drop
//--------------------------------------------------------------------

bool cScriptNodeWorkspace::Root_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbPaletteDragging)
		DrawPaletteDragGhost();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, Root_OnDraw);

bool cScriptNodeWorkspace::PaletteList_MouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal != eGuiMouseButton_Left || apWidget == NULL)
		return false;

	// Ignore clicks on the listbox's right scrollbar track
	cVector3f vListPos = apWidget->GetGlobalPosition();
	if(aData.mvPos.x > vListPos.x + apWidget->GetSize().x - 18.0f)
		return false;

	int lSrc = apWidget->GetUserValue();
	cWidgetListBox* pList = (cWidgetListBox*)apWidget;
	int lSel = pList->GetSelectedItem();

	mbPaletteDragPending = false;
	mbPaletteDragging = false;
	mlPaletteDragSource = lSrc;
	mvPaletteDragStart = cVector2f(aData.mvPos.x, aData.mvPos.y);
	mvPaletteDragCur = mvPaletteDragStart;
	msPaletteDragTypeId.clear();
	mlPaletteDragTemplateIdx = -1;

	if(lSrc == 0)
	{
		if(lSel >= 0 && lSel < (int)mvFilteredNodeTypes.size())
		{
			msPaletteDragTypeId = mvFilteredNodeTypes[lSel];
			mbPaletteDragPending = true;
		}
	}
	else if(lSrc == 1)
	{
		if(lSel >= 0 && lSel < (int)mvFilteredMapObjects.size())
		{
			mPaletteDragMapObj = mvFilteredMapObjects[lSel];
			mbPaletteDragPending = true;
		}
	}
	else if(lSrc == 2)
	{
		if(lSel >= 0 && lSel < cScriptNodeGraph::GetTemplateCount())
		{
			mlPaletteDragTemplateIdx = lSel;
			mbPaletteDragPending = true;
		}
	}
	return false;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, PaletteList_MouseDown);

bool cScriptNodeWorkspace::PaletteList_MouseMove(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(!mbPaletteDragPending && !mbPaletteDragging)
		return false;

	mvPaletteDragCur = cVector2f(aData.mvPos.x, aData.mvPos.y);
	if(!mbPaletteDragging)
	{
		float fDx = mvPaletteDragCur.x - mvPaletteDragStart.x;
		float fDy = mvPaletteDragCur.y - mvPaletteDragStart.y;
		if(fDx * fDx + fDy * fDy >= 49.0f) // 7px threshold so normal click / double-click stays crisp
			mbPaletteDragging = true;
	}
	return mbPaletteDragging;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, PaletteList_MouseMove);

bool cScriptNodeWorkspace::PaletteList_MouseUp(iWidget* apWidget, const cGuiMessageData& aData)
{
	bool bWasDragging = mbPaletteDragging;
	mbPaletteDragPending = false;
	mbPaletteDragging = false;
	if(!bWasDragging || mpCanvasFrame == NULL)
		return false;

	mvPaletteDragCur = cVector2f(aData.mvPos.x, aData.mvPos.y);
	cVector3f vCPos = mpCanvasFrame->GetGlobalPosition();
	cVector2f vCSz  = mpCanvasFrame->GetSize();

	if(mvPaletteDragCur.x >= vCPos.x && mvPaletteDragCur.x <= vCPos.x + vCSz.x &&
	   mvPaletteDragCur.y >= vCPos.y && mvPaletteDragCur.y <= vCPos.y + vCSz.y)
	{
		cVector2f vLocal(mvPaletteDragCur.x - vCPos.x, mvPaletteDragCur.y - vCPos.y);
		cVector2f vWorld = CanvasToWorld(vLocal);
		float fSnapX = floorf((vWorld.x - kNodeW * 0.5f) / 10.0f + 0.5f) * 10.0f;
		float fSnapY = floorf((vWorld.y - 20.0f) / 10.0f + 0.5f) * 10.0f;

		int lDropGroupId = HitTestGroup(vWorld);

		if(mlPaletteDragSource == 0 && !msPaletteDragTypeId.empty())
		{
			PushUndo();
			if(cScriptNode* pNew = mGraph.AddNode(msPaletteDragTypeId, fSnapX, fSnapY))
			{
				if(pNew->msTypeId == "StartEventSequence" && !mvEventSequenceNames.empty() && !pNew->mvParamValues.empty())
					pNew->mvParamValues[0] = mvEventSequenceNames[0];
				if(lDropGroupId >= 0)
				{
					mGraph.AddNodeToGroup(lDropGroupId, pNew->mlId);
					FitAllGroupBounds();
				}
				SelectSingleNode(pNew->mlId);
				NotifyGraphModified();
			}
		}
		else if(mlPaletteDragSource == 1 && !mPaletteDragMapObj.msName.empty())
		{
			PushUndo();
			if(cScriptNode* pNew = mGraph.AddNodeForMapObject(mPaletteDragMapObj.msName, mPaletteDragMapObj.msCategory, fSnapX, fSnapY))
			{
				if(lDropGroupId >= 0)
				{
					mGraph.AddNodeToGroup(lDropGroupId, pNew->mlId);
					FitAllGroupBounds();
				}
				SelectSingleNode(pNew->mlId);
				NotifyGraphModified();
			}
		}
		else if(mlPaletteDragSource == 2 && mlPaletteDragTemplateIdx >= 0)
		{
			PushUndo();
			int lFirstId = mGraph.SpawnTemplate(mlPaletteDragTemplateIdx, fSnapX, fSnapY);
			if(lFirstId >= 0)
			{
				SelectSingleNode(lFirstId);
				NotifyGraphModified();
			}
		}

		mpSet->SetFocusedWidget(mpCanvasFrame);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, PaletteList_MouseUp);

//--------------------------------------------------------------------
// Callbacks - Left Palette & Center Toolbar
//--------------------------------------------------------------------

bool cScriptNodeWorkspace::LeftTab_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	SetLeftTab(apWidget->GetUserValue());
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, LeftTab_Pressed);

bool cScriptNodeWorkspace::NodeCat_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	RebuildNodeCatalogList();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, NodeCat_Changed);

bool cScriptNodeWorkspace::NodeSearch_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	RebuildNodeCatalogList();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, NodeSearch_Changed);

bool cScriptNodeWorkspace::NodeList_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpLblNodeDesc == NULL) return true;
	int lSel = mlSelectedNodeListIdx;
	if(lSel >= 0 && lSel < (int)mvFilteredNodeTypes.size())
	{
		if(const cScriptNodeDef* pDef = cScriptNodeGraph::FindNodeDef(mvFilteredNodeTypes[lSel]))
			mpLblNodeDesc->SetText(cString::To16Char(pDef->msDescription));
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, NodeList_Changed);

bool cScriptNodeWorkspace::NodeList_DoubleClick(iWidget* apWidget, const cGuiMessageData& aData)
{
	AddSelectedCatalogNode();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, NodeList_DoubleClick);

bool cScriptNodeWorkspace::NodeTagPill_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpPillNodeTagMode == NULL || mpWhiteGfx == NULL) return true;
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	cVector3f vP = mpPillNodeTagMode->GetGlobalPosition();
	cVector2f vS = mpPillNodeTagMode->GetSize();
	float fZ = vP.z + 0.3f;

	if(mpUiFont)
	{
		mpSet->DrawFont(_W("Tag Style:"), mpUiFont, cVector3f(vP.x + 2.0f, vP.y + 4.0f, fZ),
						cVector2f(10.5f, 10.5f), pal.mTextMuted, eFontAlign_Left);
	}

	float fPillW = cMath::Min(154.0f, vS.x - 66.0f);
	float fPillH = 20.0f;
	float fPillX = vP.x + vS.x - fPillW;
	float fPillY = vP.y + 1.0f;

	cColor trackCol = mbShowFullCategoryTags
		? cColor(0.14f, 0.56f, 0.42f, 0.95f)
		: cColor(0.16f, 0.21f, 0.30f, 0.95f);
	cColor rimCol = mbShowFullCategoryTags
		? cColor(0.24f, 0.88f, 0.62f, 0.95f)
		: pal.mBorderStrong;
	DrawRoundedRect(cVector2f(fPillX, fPillY), cVector2f(fPillW, fPillH), 9.0f, fZ, trackCol);
	DrawRoundedBorder(cVector2f(fPillX, fPillY), cVector2f(fPillW, fPillH), 9.0f, fZ + 0.04f, rimCol);

	float fKnobDiam = 14.0f;
	float fKnobX = mbShowFullCategoryTags ? (fPillX + fPillW - fKnobDiam * 0.5f - 4.0f) : (fPillX + fKnobDiam * 0.5f + 4.0f);
	DrawCircle(cVector2f(fKnobX, fPillY + fPillH * 0.5f), fKnobDiam, fZ + 0.06f, cColor(0.95f, 0.97f, 1.0f, 1.0f));

	if(mpUiFont)
	{
		tWString sTxt = mbShowFullCategoryTags ? _W("Full Category") : _W("Short [EVT]");
		float fTxtX = mbShowFullCategoryTags ? (fPillX + 10.0f) : (fPillX + 24.0f);
		mpSet->DrawFont(sTxt, mpUiFont, cVector3f(fTxtX, fPillY + 4.0f, fZ + 0.08f),
						cVector2f(10.0f, 10.0f), cColor(0.95f, 0.97f, 1.0f, 1.0f), eFontAlign_Left);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, NodeTagPill_OnDraw);

bool cScriptNodeWorkspace::NodeTagPill_MouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if((aData.mlVal & eGuiMouseButton_Left) == 0) return false;
	mbShowFullCategoryTags = !mbShowFullCategoryTags;
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, NodeTagPill_MouseDown);

bool cScriptNodeWorkspace::NodeCardList_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpNodeListCanvas == NULL || mpWhiteGfx == NULL) return true;
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	cVector3f vP = mpNodeListCanvas->GetGlobalPosition();
	cVector2f vS = mpNodeListCanvas->GetSize();
	float fZ = vP.z + 0.2f;

	float fStep = kNodeCardH + kNodeCardGap;
	int lFirst = cMath::Max(0, (int)((mfNodeListScrollY - 6.0f) / fStep));
	int lLast = cMath::Min((int)mvFilteredNodeTypes.size() - 1, (int)((mfNodeListScrollY + vS.y + 8.0f) / fStep));

	for(int i = lFirst; i <= lLast; ++i)
	{
		const cScriptNodeDef* pDef = cScriptNodeGraph::FindNodeDef(mvFilteredNodeTypes[i]);
		if(pDef == NULL) continue;

		float fY = vP.y + 4.0f + (float)i * fStep - mfNodeListScrollY;
		if(fY + kNodeCardH < vP.y || fY > vP.y + vS.y) continue;

		float fX = vP.x + 4.0f;
		float fW = vS.x - 8.0f;
		bool bSel = (i == mlSelectedNodeListIdx);
		bool bHov = (i == mlHoveredNodeListIdx);

		cColor catCol = cScriptNodeGraph::GetCategoryAccentColor(pDef->mCategory);

		// Miniature Node Top-Bar Card!
		float fTint = bSel ? 0.42f : (bHov ? 0.29f : 0.18f);
		cColor bgCol(
			pal.mCardSurface.r * (1.0f - fTint) + catCol.r * fTint,
			pal.mCardSurface.g * (1.0f - fTint) + catCol.g * fTint,
			pal.mCardSurface.b * (1.0f - fTint) + catCol.b * fTint,
			1.0f);
		DrawRoundedRect(cVector2f(fX, fY), cVector2f(fW, kNodeCardH), 4.0f, fZ, bgCol);

		// Subtle top specular highlight (just like a Node card header!)
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fX + 4.0f, fY + 1.0f, fZ + 0.03f),
			cVector2f(fW - 8.0f, 1.0f), cColor(1.0f, 1.0f, 1.0f, bSel ? 0.24f : 0.10f));

		// Vibrant 4px left category accent bar
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fX, fY + 1.0f, fZ + 0.04f),
			cVector2f(4.0f, kNodeCardH - 2.0f), catCol);

		// Border (glowing category rim on hover/selection)
		cColor rimCol = bSel
			? cColor(catCol.r, catCol.g, catCol.b, 0.96f)
			: (bHov ? cColor(catCol.r, catCol.g, catCol.b, 0.62f)
					: cColor(catCol.r, catCol.g, catCol.b, 0.24f));
		DrawRoundedBorder(cVector2f(fX, fY), cVector2f(fW, kNodeCardH), 4.0f, fZ + 0.05f, rimCol);

		// Tiny category icon
		float fCurX = fX + 8.0f;
		int lCatIdx = (int)pDef->mCategory;
		if(lCatIdx >= 0 && lCatIdx < eScriptNodeCat_LastEnum && mpCatIcons[lCatIdx])
		{
			mpSet->DrawGfx(mpCatIcons[lCatIdx], cVector3f(fCurX, fY + (kNodeCardH - 13.0f) * 0.5f, fZ + 0.08f),
				cVector2f(13.0f, 13.0f), cColor(1.0f, 1.0f, 1.0f, bSel ? 1.0f : 0.92f));
			fCurX += 17.0f;
		}

		// Category Tag + Node Title
		if(mpUiFont)
		{
			cVector2f vTagFont(9.6f, 9.6f);
			cVector2f vTitleFont(10.8f, 10.8f);
			tWString sTag = cString::To16Char(mbShowFullCategoryTags
				? GetCategoryFullTag(pDef->mCategory)
				: GetCategoryShortTag(pDef->mCategory));
			float fTagW = mpUiFont->GetLength(vTagFont, sTag.c_str());

			cColor tagCol(
				cMath::Min(1.0f, catCol.r * 0.55f + 0.45f),
				cMath::Min(1.0f, catCol.g * 0.55f + 0.45f),
				cMath::Min(1.0f, catCol.b * 0.55f + 0.45f),
				1.0f);
			mpSet->DrawFont(sTag, mpUiFont, cVector3f(fCurX, fY + (kNodeCardH - vTagFont.y) * 0.5f, fZ + 0.10f),
				vTagFont, tagCol, eFontAlign_Left);
			fCurX += fTagW + 1.0f;

			float fAvailW = (fX + fW - 6.0f) - fCurX;
			tWString sTitle = FitNodeCardText(mpUiFont, cString::To16Char(pDef->msTitle), vTitleFont, fAvailW);
			cColor titleCol = bSel ? cColor(1.0f, 1.0f, 1.0f, 1.0f) : pal.mTextPrimary;
			mpSet->DrawFont(sTitle, mpUiFont, cVector3f(fCurX, fY + (kNodeCardH - vTitleFont.y) * 0.5f, fZ + 0.10f),
				vTitleFont, titleCol, eFontAlign_Left);
		}
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, NodeCardList_OnDraw);

bool cScriptNodeWorkspace::NodeCardList_MouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal & eGuiMouseButton_WheelUp)
	{
		mfNodeListScrollY -= 42.0f;
		UpdateNodeListScrollbar();
		return true;
	}
	if(aData.mlVal & eGuiMouseButton_WheelDown)
	{
		mfNodeListScrollY += 42.0f;
		UpdateNodeListScrollbar();
		return true;
	}
	if((aData.mlVal & eGuiMouseButton_Left) == 0) return false;

	int lHit = HitTestNodeCardList(aData.mvPos.y);
	if(lHit >= 0 && lHit < (int)mvFilteredNodeTypes.size())
	{
		mlSelectedNodeListIdx = lHit;
		if(mpLblNodeDesc)
		{
			if(const cScriptNodeDef* pDef = cScriptNodeGraph::FindNodeDef(mvFilteredNodeTypes[lHit]))
				mpLblNodeDesc->SetText(cString::To16Char(pDef->msDescription));
		}

		// Arm drag-and-drop onto canvas!
		mbPaletteDragPending = true;
		mbPaletteDragging = false;
		mlPaletteDragSource = 0;
		mvPaletteDragStart = cVector2f(aData.mvPos.x, aData.mvPos.y);
		mvPaletteDragCur = mvPaletteDragStart;
		msPaletteDragTypeId = mvFilteredNodeTypes[lHit];
		mlPaletteDragTemplateIdx = -1;
		if(mpSet && mpNodeListCanvas) mpSet->SetAttentionWidget(mpNodeListCanvas);
		return true;
	}
	return false;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, NodeCardList_MouseDown);

bool cScriptNodeWorkspace::NodeCardList_MouseMove(iWidget* apWidget, const cGuiMessageData& aData)
{
	mlHoveredNodeListIdx = HitTestNodeCardList(aData.mvPos.y);
	if(mbPaletteDragPending || mbPaletteDragging)
		return PaletteList_MouseMove(apWidget, aData);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, NodeCardList_MouseMove);

bool cScriptNodeWorkspace::NodeCardList_MouseUp(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpSet && mpNodeListCanvas && mpSet->GetAttentionWidget() == mpNodeListCanvas)
		mpSet->SetAttentionWidget(NULL);
	if(mbPaletteDragPending || mbPaletteDragging)
		return PaletteList_MouseUp(apWidget, aData);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, NodeCardList_MouseUp);

bool cScriptNodeWorkspace::NodeCardList_MouseDoubleClick(iWidget* apWidget, const cGuiMessageData& aData)
{
	mbPaletteDragPending = false;
	mbPaletteDragging = false;
	int lHit = HitTestNodeCardList(aData.mvPos.y);
	if(lHit >= 0 && lHit < (int)mvFilteredNodeTypes.size())
	{
		mlSelectedNodeListIdx = lHit;
		AddSelectedCatalogNode();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, NodeCardList_MouseDoubleClick);

bool cScriptNodeWorkspace::NodeCardList_MouseLeave(iWidget* apWidget, const cGuiMessageData& aData)
{
	mlHoveredNodeListIdx = -1;
	return false;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, NodeCardList_MouseLeave);

bool cScriptNodeWorkspace::NodeCardScroll_Move(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbUpdatingNodeListScroll || mpNodeListScroll == NULL) return true;
	mfNodeListScrollY = (float)mpNodeListScroll->GetValue();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, NodeCardScroll_Move);

bool cScriptNodeWorkspace::BtnAddNode_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	AddSelectedCatalogNode();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, BtnAddNode_Pressed);

bool cScriptNodeWorkspace::MapFilter_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	RebuildMapObjectList();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, MapFilter_Changed);

bool cScriptNodeWorkspace::BtnMapRefresh_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpOwner) mpOwner->RefreshMapObjects();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, BtnMapRefresh_Pressed);

bool cScriptNodeWorkspace::MapList_DoubleClick(iWidget* apWidget, const cGuiMessageData& aData)
{
	AddSelectedMapObjectNode();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, MapList_DoubleClick);

bool cScriptNodeWorkspace::BtnAddMapNode_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	AddSelectedMapObjectNode();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, BtnAddMapNode_Pressed);

bool cScriptNodeWorkspace::BtnFillParam_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpLstMapObjs == NULL || mlSelectedNodeId < 0) return true;
	int lSel = mpLstMapObjs->GetSelectedItem();
	if(lSel < 0 || lSel >= (int)mvFilteredMapObjects.size()) return true;

	cScriptNode* pNode = mGraph.FindNode(mlSelectedNodeId);
	const cScriptNodeDef* pDef = pNode ? cScriptNodeGraph::FindNodeDef(pNode->msTypeId) : NULL;
	if(pNode == NULL || pDef == NULL) return true;

	// Find first map-object parameter on the selected node
	for(int i = 0; i < (int)pDef->mvParams.size(); ++i)
	{
		eScriptParamKind k = pDef->mvParams[i].mKind;
		if(k == eScriptParam_MapAny || k == eScriptParam_MapArea || k == eScriptParam_MapEntity ||
		   k == eScriptParam_MapLight || k == eScriptParam_MapSound || k == eScriptParam_MapPathNode)
		{
			PushUndo();
			pNode->mvParamValues[i] = mvFilteredMapObjects[lSel].msName;
			RebuildInspector();
			NotifyGraphModified();
			break;
		}
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, BtnFillParam_Pressed);

bool cScriptNodeWorkspace::TemplateList_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	int lSel = mpLstTemplates->GetSelectedItem();
	if(lSel >= 0 && lSel < cScriptNodeGraph::GetTemplateCount())
		mpLblTemplateDesc->SetText(cScriptNodeGraph::GetTemplateDescription(lSel));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, TemplateList_Changed);

bool cScriptNodeWorkspace::TemplateList_DoubleClick(iWidget* apWidget, const cGuiMessageData& aData)
{
	SpawnSelectedTemplate();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, TemplateList_DoubleClick);

bool cScriptNodeWorkspace::BtnSpawnTemplate_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	SpawnSelectedTemplate();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, BtnSpawnTemplate_Pressed);

bool cScriptNodeWorkspace::BtnFitView_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	FitView();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, BtnFitView_Pressed);

bool cScriptNodeWorkspace::BtnResetZoom_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpCanvasFrame)
	{
		cVector2f vCenter = mpCanvasFrame->GetSize() * 0.5f;
		cVector2f vWorldCenter = CanvasToWorld(vCenter);
		mfZoom = 1.0f;
		mvPan.x = vWorldCenter.x - vCenter.x;
		mvPan.y = vWorldCenter.y - vCenter.y;
	}
	else
	{
		mfZoom = 1.0f;
	}
	mpBtnResetZoom->SetText(_W("100%"));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, BtnResetZoom_Pressed);

bool cScriptNodeWorkspace::BtnGroupNodes_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	GroupSelectedNodes();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, BtnGroupNodes_Pressed);

bool cScriptNodeWorkspace::BtnUngroup_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	UngroupSelected();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, BtnUngroup_Pressed);

bool cScriptNodeWorkspace::BtnDupNode_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	DuplicateSelectedNode();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, BtnDupNode_Pressed);

bool cScriptNodeWorkspace::BtnDelNode_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	DeleteSelectedNode();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, BtnDelNode_Pressed);

bool cScriptNodeWorkspace::BtnClearCanvas_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	ClearGraphWithUndo();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, BtnClearCanvas_Pressed);

bool cScriptNodeWorkspace::BtnAutoLayout_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	AutoArrangeGraph();
	FocusCanvas();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, BtnAutoLayout_Pressed);

bool cScriptNodeWorkspace::BtnAddNote_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	AddStickyNoteAtCursor();
	FocusCanvas();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, BtnAddNote_Pressed);

bool cScriptNodeWorkspace::BtnMinimap_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	mbShowMinimap = !mbShowMinimap;
	SyncToolbarBadges();
	FocusCanvas();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, BtnMinimap_Pressed);

bool cScriptNodeWorkspace::BtnDebugTrace_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	ToggleDebugTrace();
	FocusCanvas();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, BtnDebugTrace_Pressed);

bool cScriptNodeWorkspace::PillMinimap_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpPillMinimap == NULL || mpWhiteGfx == NULL) return true;
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	cVector3f vP = mpPillMinimap->GetGlobalPosition();
	cVector2f vS = mpPillMinimap->GetSize();
	float fZ = vP.z + 0.3f;
	float fY = vP.y + 2.0f;
	float fH = vS.y - 4.0f;

	cColor trackCol = mbShowMinimap ? cColor(0.10f, 0.44f, 0.32f, 0.96f) : cColor(0.14f, 0.16f, 0.22f, 0.96f);
	cColor rimCol   = mbShowMinimap ? cColor(0.24f, 0.88f, 0.62f, 0.96f) : pal.mBorderStrong;
	cColor knobCol  = mbShowMinimap ? cColor(0.88f, 1.0f, 0.95f, 1.0f)   : cColor(0.55f, 0.60f, 0.68f, 0.95f);
	cColor txtCol   = mbShowMinimap ? cColor(0.95f, 1.0f, 0.97f, 1.0f)   : pal.mTextMuted;

	DrawRoundedRect(cVector2f(vP.x, fY), cVector2f(vS.x, fH), 10.0f, fZ, trackCol);
	DrawRoundedBorder(cVector2f(vP.x, fY), cVector2f(vS.x, fH), 10.0f, fZ + 0.04f, rimCol);

	float fKnobD = 14.0f;
	float fKnobX = mbShowMinimap ? (vP.x + vS.x - fKnobD * 0.5f - 4.0f) : (vP.x + fKnobD * 0.5f + 4.0f);
	DrawCircle(cVector2f(fKnobX, fY + fH * 0.5f), fKnobD, fZ + 0.06f, knobCol);

	if(mpUiFont)
	{
		float fTxtX = mbShowMinimap ? (vP.x + 11.0f) : (vP.x + 24.0f);
		mpSet->DrawFont(_W("Minimap"), mpUiFont, cVector3f(fTxtX, fY + 4.5f, fZ + 0.08f),
						cVector2f(10.5f, 10.5f), txtCol, eFontAlign_Left);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, PillMinimap_OnDraw);

bool cScriptNodeWorkspace::PillMinimap_MouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if((aData.mlVal & eGuiMouseButton_Left) == 0) return false;
	mbShowMinimap = !mbShowMinimap;
	SyncToolbarBadges();
	FocusCanvas();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, PillMinimap_MouseDown);

bool cScriptNodeWorkspace::PillDebugTrace_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpPillDebugTrace == NULL || mpWhiteGfx == NULL) return true;
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	cVector3f vP = mpPillDebugTrace->GetGlobalPosition();
	cVector2f vS = mpPillDebugTrace->GetSize();
	float fZ = vP.z + 0.3f;
	float fY = vP.y + 2.0f;
	float fH = vS.y - 4.0f;
	bool bOn = mGraph.IsDebugTraceEnabled();

	cColor trackCol = bOn ? cColor(0.52f, 0.32f, 0.08f, 0.96f) : cColor(0.14f, 0.16f, 0.22f, 0.96f);
	cColor rimCol   = bOn ? cColor(0.98f, 0.72f, 0.20f, 0.96f) : pal.mBorderStrong;
	cColor knobCol  = bOn ? cColor(1.0f, 0.94f, 0.80f, 1.0f)   : cColor(0.55f, 0.60f, 0.68f, 0.95f);
	cColor txtCol   = bOn ? cColor(1.0f, 0.96f, 0.86f, 1.0f)   : pal.mTextMuted;

	DrawRoundedRect(cVector2f(vP.x, fY), cVector2f(vS.x, fH), 10.0f, fZ, trackCol);
	DrawRoundedBorder(cVector2f(vP.x, fY), cVector2f(vS.x, fH), 10.0f, fZ + 0.04f, rimCol);

	float fKnobD = 14.0f;
	float fKnobX = bOn ? (vP.x + vS.x - fKnobD * 0.5f - 4.0f) : (vP.x + fKnobD * 0.5f + 4.0f);
	DrawCircle(cVector2f(fKnobX, fY + fH * 0.5f), fKnobD, fZ + 0.06f, knobCol);

	if(mpUiFont)
	{
		float fTxtX = bOn ? (vP.x + 11.0f) : (vP.x + 24.0f);
		mpSet->DrawFont(_W("Debug Trace"), mpUiFont, cVector3f(fTxtX, fY + 4.5f, fZ + 0.08f),
						cVector2f(10.5f, 10.5f), txtCol, eFontAlign_Left);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, PillDebugTrace_OnDraw);

bool cScriptNodeWorkspace::PillDebugTrace_MouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if((aData.mlVal & eGuiMouseButton_Left) == 0) return false;
	ToggleDebugTrace();
	FocusCanvas();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, PillDebugTrace_MouseDown);

bool cScriptNodeWorkspace::BtnIssues_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	JumpToNextIssue();
	FocusCanvas();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, BtnIssues_Pressed);

bool cScriptNodeWorkspace::BtnViewRawCode_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpOwner == NULL || mlSelectedNodeId < 0) return true;
	tString sNeedle = mGraph.GetNodeCodeSearchNeedle(mlSelectedNodeId);
	if(!sNeedle.empty())
		mpOwner->JumpToCodeSnippet(sNeedle);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, BtnViewRawCode_Pressed);

//--------------------------------------------------------------------
// Callbacks - Interactive Node Canvas
//--------------------------------------------------------------------

bool cScriptNodeWorkspace::Canvas_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	DrawCanvas();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, Canvas_OnDraw);

bool cScriptNodeWorkspace::Canvas_MouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpCanvasFrame == NULL) return true;
	if(mbQuickAddOpen)
		CloseQuickAddPopup(false);
	mpSet->SetFocusedWidget(mpCanvasFrame);

	cVector3f vCPos = mpCanvasFrame->GetGlobalPosition();
	cVector2f vLocal(aData.mvPos.x - vCPos.x, aData.mvPos.y - vCPos.y);
	mvLastCanvasMouseLocal = vLocal;
	cVector2f vWorld = CanvasToWorld(vLocal);

	iKeyboard* pKB = (mpEditor && mpEditor->GetEngine()) ? mpEditor->GetEngine()->GetInput()->GetKeyboard() : NULL;
	bool bShift = pKB && ((pKB->GetModifier() & eKeyModifier_Shift) != 0);

	// Mouse wheel zoom anchored on cursor
	if((aData.mlVal & eGuiMouseButton_WheelUp) || (aData.mlVal & eGuiMouseButton_WheelDown))
	{
		float fOldZoom = mfZoom;
		float fFactor = (aData.mlVal & eGuiMouseButton_WheelUp) ? 1.10f : (1.0f / 1.10f);
		mfZoom = cMath::Clamp(mfZoom * fFactor, kMinZoom, kMaxZoom);
		if(cMath::Abs(mfZoom - fOldZoom) > 0.0001f)
		{
			mvPan.x = vWorld.x - vLocal.x / mfZoom;
			mvPan.y = vWorld.y - vLocal.y / mfZoom;
			if(mpBtnResetZoom)
				mpBtnResetZoom->SetText(cString::ToStringW((int)(mfZoom * 100.0f + 0.5f)) + _W("%"));
		}
		return true;
	}

	// Middle-click (scroll wheel hold): ONLY pan trigger (Blender-style navigation)
	if(aData.mlVal & eGuiMouseButton_Middle)
	{
		mbPanning = true;
		mvPanMouseStart = vLocal;
		mvPanStart = mvPan;
		mpSet->SetAttentionWidget(mpCanvasFrame);
		return true;
	}

	// Right-click: cut hovered wire / disconnect pin, OR open Quick-Add Context Menu on empty canvas!
	if(aData.mlVal & eGuiMouseButton_Right)
	{
		if(IsPointInMinimap(vLocal)) return true;

		int lOutId = -1, lOutPin = 0;
		if(HitTestOutputPin(vWorld, lOutId, lOutPin))
		{
			PushUndo();
			if(mGraph.DisconnectFromPin(lOutId, lOutPin))
				NotifyGraphModified();
			return true;
		}
		int lInId = HitTestInputPin(vWorld);
		if(lInId >= 0)
		{
			PushUndo();
			if(mGraph.DisconnectIntoNode(lInId))
				NotifyGraphModified();
			return true;
		}
		int lLinkIdx = HitTestLink(vWorld);
		if(lLinkIdx >= 0 && lLinkIdx < (int)mGraph.GetLinks().size())
		{
			if(bShift)
			{
				InsertRerouteOnWire(lLinkIdx, vWorld);
			}
			else
			{
				PushUndo();
				cScriptNodeLink l = mGraph.GetLinks()[lLinkIdx];
				mGraph.RemoveLink(l.mlFromNodeId, l.mlFromPinIdx, l.mlToNodeId);
				mlHoveredLinkIdx = -1;
				NotifyGraphModified();
			}
			return true;
		}

		// Right-click on empty canvas -> instant Unreal/Blender-style Quick-Add Context Search!
		if(HitTestNode(vWorld) < 0)
		{
			mbQuickAddAutoWire = false;
			OpenQuickAddPopup(vLocal, vWorld, false);
		}
		return true;
	}

	// Left-click: Minimap jump, Sticky resize, start wire, select/drag node(s), select/drag group, or Box Select!
	if(aData.mlVal & eGuiMouseButton_Left)
	{
		// 0. Interactive Corner Minimap navigation (freeze world bounds during drag!)
		if(IsPointInMinimap(vLocal))
		{
			cVector2f vMP, vMS;
			if(GetMinimapRect(vMP, vMS, mvMinimapDragWMin, mvMinimapDragWMax))
			{
				mbDraggingMinimap = true;
				PanCameraFromMinimap(vLocal);
				mpSet->SetAttentionWidget(mpCanvasFrame);
			}
			return true;
		}

		// 0b. Resizable Sticky Note bottom-right corner grip
		int lStickyResizeId = HitTestStickyResizeHandle(vWorld);
		if(lStickyResizeId >= 0)
		{
			if(const cScriptNode* pSN = mGraph.FindNode(lStickyResizeId))
			{
				SelectSingleNode(lStickyResizeId);
				mbResizingSticky = true;
				mlResizeStickyNodeId = lStickyResizeId;
				mvDragWorldStart = vWorld;
				mvResizeStickyOrigSz = GetNodeSizeWorld(*pSN);
				mbDragMoved = false;
				mpSet->SetAttentionWidget(mpCanvasFrame);
				return true;
			}
		}
		// 1. Output pin -> start multi-output wire
		int lOutId = -1, lOutPin = 0;
		if(HitTestOutputPin(vWorld, lOutId, lOutPin))
		{
			mbWiring = true;
			mbWireReverse = false;
			mlWireFromNodeId = lOutId;
			mlWireFromPinIdx = lOutPin;
			mlWireToNodeId = -1;
			mvWireMouseWorld = vWorld;
			SelectSingleNode(lOutId);
			mpSet->SetAttentionWidget(mpCanvasFrame);
			return true;
		}

		// 2. Input pin -> start reverse wire (connect back to an output pin!)
		int lInId = HitTestInputPin(vWorld);
		if(lInId >= 0)
		{
			mbWiring = true;
			mbWireReverse = true;
			mlWireToNodeId = lInId;
			mlWireFromNodeId = -1;
			mlWireFromPinIdx = 0;
			mvWireMouseWorld = vWorld;
			SelectSingleNode(lInId);
			mpSet->SetAttentionWidget(mpCanvasFrame);
			return true;
		}

		// 3. Node card hit -> multi-select / drag selection
		int lHitId = HitTestNode(vWorld);
		if(lHitId >= 0)
		{
			mlSelectedGroupId = -1;
			mbDragNarrowOnRelease = false;

			if(bShift)
			{
				if(msetSelectedNodeIds.count(lHitId) > 0)
					msetSelectedNodeIds.erase(lHitId);
				else
					msetSelectedNodeIds.insert(lHitId);
				mlSelectedNodeId = (msetSelectedNodeIds.size() == 1) ? *msetSelectedNodeIds.begin() : -1;
				RebuildInspector();
			}
			else
			{
				if(msetSelectedNodeIds.count(lHitId) > 0 && msetSelectedNodeIds.size() > 1)
				{
					// Keep multi-selection intact so user can drag all selected nodes together
					mbDragNarrowOnRelease = true;
				}
				else
				{
					SelectSingleNode(lHitId);
				}
			}

			if(msetSelectedNodeIds.count(lHitId) > 0)
			{
				mbDraggingNode = true;
				mlDragNodeId = lHitId;
				mvDragWorldStart = vWorld;
				mbDragMoved = false;
				mmapDragNodeOrigins.clear();
				for(std::set<int>::const_iterator it = msetSelectedNodeIds.begin(); it != msetSelectedNodeIds.end(); ++it)
				{
					if(const cScriptNode* pN = mGraph.FindNode(*it))
						mmapDragNodeOrigins[*it] = cVector2f(pN->mfX, pN->mfY);
				}
				mpSet->SetAttentionWidget(mpCanvasFrame);
			}
			return true;
		}

		// 4. Group Frame hit -> select group & drag group + all its member nodes!
		int lHitGroupId = HitTestGroup(vWorld);
		if(lHitGroupId >= 0)
		{
			SelectGroup(lHitGroupId);
			if(const cScriptNodeGroup* pGrp = mGraph.FindGroup(lHitGroupId))
			{
				mbDraggingGroup = true;
				mlDragGroupId = lHitGroupId;
				mvDragWorldStart = vWorld;
				mvDragGroupOrigin = cVector2f(pGrp->mfX, pGrp->mfY);
				mbDragMoved = false;
				mmapDragNodeOrigins.clear();
				for(size_t i = 0; i < pGrp->mvMemberNodeIds.size(); ++i)
				{
					int lMid = pGrp->mvMemberNodeIds[i];
					if(const cScriptNode* pN = mGraph.FindNode(lMid))
						mmapDragNodeOrigins[lMid] = cVector2f(pN->mfX, pN->mfY);
				}
				mpSet->SetAttentionWidget(mpCanvasFrame);
			}
			return true;
		}

		// 5. Empty canvas -> start Left-Drag Box Selection (Blender-style!)
		if(!bShift)
			ClearSelection();
		mbBoxSelecting = true;
		mbBoxAdditive = bShift;
		mvBoxStartWorld = vWorld;
		mvBoxCurWorld = vWorld;
		mpSet->SetAttentionWidget(mpCanvasFrame);
	}

	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, Canvas_MouseDown);

bool cScriptNodeWorkspace::Canvas_MouseDoubleClick(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpCanvasFrame == NULL || !(aData.mlVal & eGuiMouseButton_Left)) return false;
	cVector3f vCPos = mpCanvasFrame->GetGlobalPosition();
	cVector2f vLocal(aData.mvPos.x - vCPos.x, aData.mvPos.y - vCPos.y);
	if(IsPointInMinimap(vLocal)) return true;

	cVector2f vWorld = CanvasToWorld(vLocal);

	// 1. Double-click any wire -> drop a clean Blueprint Reroute Dot right on that wire!
	int lHitNode = HitTestNode(vWorld);
	if(lHitNode < 0)
	{
		int lLinkIdx = HitTestLink(vWorld);
		if(lLinkIdx >= 0)
		{
			InsertRerouteOnWire(lLinkIdx, vWorld);
			ShowToast("Reroute Dot inserted on wire");
			return true;
		}
		return false;
	}

	// 2. Double-click a Sticky Note -> immediately focus its body text box in the Inspector!
	if(const cScriptNode* pN = mGraph.FindNode(lHitNode))
	{
		if(pN->msTypeId == "StickyNote")
		{
			SelectSingleNode(lHitNode);
			if(mvInspectorRows.size() > 1 && mvInspectorRows[1].mpTextBox && mpSet)
				mpSet->SetFocusedWidget(mvInspectorRows[1].mpTextBox);
			return true;
		}
	}
	return false;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, Canvas_MouseDoubleClick);

bool cScriptNodeWorkspace::Canvas_MouseMove(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpCanvasFrame == NULL) return true;
	cVector3f vCPos = mpCanvasFrame->GetGlobalPosition();
	cVector2f vLocal(aData.mvPos.x - vCPos.x, aData.mvPos.y - vCPos.y);
	mvLastCanvasMouseLocal = vLocal;
	cVector2f vWorld = CanvasToWorld(vLocal);

	if(mbDraggingMinimap)
	{
		PanCameraFromMinimap(vLocal);
		if(mpSet) mpSet->SetSystemCursorOverride((int)iLowLevelGraphics::eSystemCursor_Hand);
		return true;
	}

	if(mbResizingSticky)
	{
		if(mpSet) mpSet->SetSystemCursorOverride((int)iLowLevelGraphics::eSystemCursor_SizeWE);
		cVector2f vDelta = vWorld - mvDragWorldStart;
		if(!mbDragMoved && (vDelta.x * vDelta.x + vDelta.y * vDelta.y) > 4.0f)
		{
			PushUndo();
			mbDragMoved = true;
		}
		if(mbDragMoved)
		{
			if(cScriptNode* pSN = mGraph.FindNode(mlResizeStickyNodeId))
			{
				pSN->mfCustomW = cMath::Clamp(floorf((mvResizeStickyOrigSz.x + vDelta.x) / 10.0f + 0.5f) * 10.0f, 170.0f, 640.0f);
				pSN->mfCustomH = cMath::Clamp(floorf((mvResizeStickyOrigSz.y + vDelta.y) / 10.0f + 0.5f) * 10.0f, 92.0f, 480.0f);
				FitAllGroupBounds();
			}
		}
		return true;
	}

	if(mbPanning)
	{
		mvPan.x = mvPanStart.x - (vLocal.x - mvPanMouseStart.x) / mfZoom;
		mvPan.y = mvPanStart.y - (vLocal.y - mvPanMouseStart.y) / mfZoom;
		return true;
	}

	if(mbWiring)
	{
		mvWireMouseWorld = vWorld;
		mlHoveredNodeId = HitTestNode(vWorld);
		mlHoveredInPinNodeId = HitTestInputPin(vWorld);
		int lOutId = -1, lOutPin = 0;
		if(HitTestOutputPin(vWorld, lOutId, lOutPin))
		{
			mlHoveredOutPinNodeId = lOutId;
			mlHoveredOutPinIdx = lOutPin;
		}
		else
		{
			mlHoveredOutPinNodeId = -1;
		}
		return true;
	}

	if(mbBoxSelecting)
	{
		mvBoxCurWorld = vWorld;
		return true;
	}

	if(mbDraggingGroup)
	{
		cVector2f vDelta = vWorld - mvDragWorldStart;
		if(!mbDragMoved && (vDelta.x * vDelta.x + vDelta.y * vDelta.y) > 9.0f)
		{
			PushUndo();
			mbDragMoved = true;
		}
		if(mbDragMoved)
		{
			float fSnapDX = floorf(vDelta.x / 10.0f + 0.5f) * 10.0f;
			float fSnapDY = floorf(vDelta.y / 10.0f + 0.5f) * 10.0f;
			if(cScriptNodeGroup* pGrp = mGraph.FindGroup(mlDragGroupId))
			{
				pGrp->mfX = mvDragGroupOrigin.x + fSnapDX;
				pGrp->mfY = mvDragGroupOrigin.y + fSnapDY;
			}
			for(std::map<int, cVector2f>::const_iterator it = mmapDragNodeOrigins.begin(); it != mmapDragNodeOrigins.end(); ++it)
			{
				if(cScriptNode* pN = mGraph.FindNode(it->first))
				{
					pN->mfX = it->second.x + fSnapDX;
					pN->mfY = it->second.y + fSnapDY;
				}
			}
		}
		return true;
	}

	if(mbDraggingNode)
	{
		cVector2f vDelta = vWorld - mvDragWorldStart;
		if(!mbDragMoved && (vDelta.x * vDelta.x + vDelta.y * vDelta.y) > 9.0f)
		{
			PushUndo();
			mbDragMoved = true;
		}
		if(mbDragMoved)
		{
			float fSnapDX = floorf(vDelta.x / 10.0f + 0.5f) * 10.0f;
			float fSnapDY = floorf(vDelta.y / 10.0f + 0.5f) * 10.0f;
			for(std::map<int, cVector2f>::const_iterator it = mmapDragNodeOrigins.begin(); it != mmapDragNodeOrigins.end(); ++it)
			{
				if(cScriptNode* pN = mGraph.FindNode(it->first))
				{
					pN->mfX = floorf((it->second.x + fSnapDX) / 10.0f + 0.5f) * 10.0f;
					pN->mfY = floorf((it->second.y + fSnapDY) / 10.0f + 0.5f) * 10.0f;
				}
			}
			FitAllGroupBounds();
		}
		return true;
	}

	// Hover tracking (pins, nodes, links, groups)
	int lOutId = -1, lOutPin = 0;
	if(HitTestOutputPin(vWorld, lOutId, lOutPin))
	{
		mlHoveredOutPinNodeId = lOutId;
		mlHoveredOutPinIdx = lOutPin;
	}
	else
	{
		mlHoveredOutPinNodeId = -1;
	}
	mlHoveredInPinNodeId = HitTestInputPin(vWorld);
	mlHoveredNodeId = HitTestNode(vWorld);
	mlHoveredGroupId = (mlHoveredNodeId < 0) ? HitTestGroup(vWorld) : -1;
	mlHoveredLinkIdx = (mlHoveredNodeId < 0 && mlHoveredOutPinNodeId < 0 && mlHoveredInPinNodeId < 0) ? HitTestLink(vWorld) : -1;

	if(mpSet)
	{
		if(IsPointInMinimap(vLocal))
			mpSet->SetSystemCursorOverride((int)iLowLevelGraphics::eSystemCursor_Hand);
		else if(HitTestStickyResizeHandle(vWorld) >= 0)
			mpSet->SetSystemCursorOverride((int)iLowLevelGraphics::eSystemCursor_SizeWE);
		else if(mlHoveredOutPinNodeId >= 0 || mlHoveredInPinNodeId >= 0 || mlHoveredLinkIdx >= 0)
			mpSet->SetSystemCursorOverride((int)iLowLevelGraphics::eSystemCursor_Hand);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, Canvas_MouseMove);

bool cScriptNodeWorkspace::Canvas_MouseUp(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpCanvasFrame == NULL) return true;
	if(mpSet && mpSet->GetAttentionWidget() == mpCanvasFrame)
		mpSet->SetAttentionWidget(NULL);
	cVector3f vCPos = mpCanvasFrame->GetGlobalPosition();
	cVector2f vLocal(aData.mvPos.x - vCPos.x, aData.mvPos.y - vCPos.y);
	cVector2f vWorld = CanvasToWorld(vLocal);

	if(mbDraggingMinimap)
	{
		mbDraggingMinimap = false;
		return true;
	}

	if(mbResizingSticky)
	{
		mbResizingSticky = false;
		mlResizeStickyNodeId = -1;
		if(mbDragMoved)
		{
			FitAllGroupBounds();
			NotifyGraphModified();
		}
		mbDragMoved = false;
		return true;
	}

	if(mbWiring)
	{
		mbWiring = false;
		bool bConnected = false;
		if(!mbWireReverse)
		{
			int lTargetId = HitTestInputPin(vWorld);
			if(lTargetId < 0)
				lTargetId = HitTestNode(vWorld); // Forgiving drop anywhere on target action card!

			if(lTargetId >= 0 && lTargetId != mlWireFromNodeId)
			{
				tString sSnap = mGraph.SerializeMetadataBlock();
				if(mGraph.Connect(mlWireFromNodeId, mlWireFromPinIdx, lTargetId))
				{
					mvUndoStack.push_back(sSnap);
					if(mvUndoStack.size() > 60) mvUndoStack.erase(mvUndoStack.begin());
					mvRedoStack.clear();
					NotifyGraphModified();
				}
				bConnected = true;
			}
			else if(lTargetId < 0 && mlWireFromNodeId >= 0)
			{
				// QoL: Dropping a dragged wire on empty canvas opens Quick-Add & auto-connects the new node!
				if(const cScriptNode* pFrom = mGraph.FindNode(mlWireFromNodeId))
				{
					cVector2f vStart = GetOutputPinWorldPos(*pFrom, mlWireFromPinIdx);
					cVector2f vDiff = vWorld - vStart;
					if(vDiff.x * vDiff.x + vDiff.y * vDiff.y > 400.0f)
					{
						mbQuickAddAutoWire = true;
						mbQuickAddAutoWireReverse = false;
						mlQuickAddWireNodeId = mlWireFromNodeId;
						mlQuickAddWirePinIdx = mlWireFromPinIdx;
						OpenQuickAddPopup(vLocal, vWorld, false);
						bConnected = true;
					}
				}
			}
		}
		else
		{
			int lSrcId = -1, lSrcPin = 0;
			if(!HitTestOutputPin(vWorld, lSrcId, lSrcPin))
			{
				lSrcId = HitTestNode(vWorld);
				lSrcPin = 0;
			}
			if(lSrcId >= 0 && lSrcId != mlWireToNodeId)
			{
				tString sSnap = mGraph.SerializeMetadataBlock();
				if(mGraph.Connect(lSrcId, lSrcPin, mlWireToNodeId))
				{
					mvUndoStack.push_back(sSnap);
					if(mvUndoStack.size() > 60) mvUndoStack.erase(mvUndoStack.begin());
					mvRedoStack.clear();
					NotifyGraphModified();
				}
				bConnected = true;
			}
			else if(lSrcId < 0 && mlWireToNodeId >= 0)
			{
				if(const cScriptNode* pTo = mGraph.FindNode(mlWireToNodeId))
				{
					cVector2f vStart = GetInputPinWorldPos(*pTo);
					cVector2f vDiff = vWorld - vStart;
					if(vDiff.x * vDiff.x + vDiff.y * vDiff.y > 400.0f)
					{
						mbQuickAddAutoWire = true;
						mbQuickAddAutoWireReverse = true;
						mlQuickAddWireNodeId = mlWireToNodeId;
						mlQuickAddWirePinIdx = 0;
						OpenQuickAddPopup(vLocal, vWorld, false);
						bConnected = true;
					}
				}
			}
		}
		(void)bConnected;
		mlWireFromNodeId = -1;
		mlWireToNodeId = -1;
		return true;
	}

	if(mbBoxSelecting)
	{
		mbBoxSelecting = false;
		float fDx = mvBoxCurWorld.x - mvBoxStartWorld.x;
		float fDy = mvBoxCurWorld.y - mvBoxStartWorld.y;
		if(fDx * fDx + fDy * fDy > 25.0f)
		{
			if(!mbBoxAdditive)
				msetSelectedNodeIds.clear();
			mlSelectedGroupId = -1;
			const std::vector<cScriptNode>& vNodes = mGraph.GetNodes();
			float x0 = cMath::Min(mvBoxStartWorld.x, mvBoxCurWorld.x);
			float y0 = cMath::Min(mvBoxStartWorld.y, mvBoxCurWorld.y);
			float x1 = cMath::Max(mvBoxStartWorld.x, mvBoxCurWorld.x);
			float y1 = cMath::Max(mvBoxStartWorld.y, mvBoxCurWorld.y);
			for(size_t i = 0; i < vNodes.size(); ++i)
			{
				cVector2f vSz = GetNodeSizeWorld(vNodes[i]);
				if(!(vNodes[i].mfX + vSz.x < x0 || vNodes[i].mfX > x1 || vNodes[i].mfY + vSz.y < y0 || vNodes[i].mfY > y1))
					msetSelectedNodeIds.insert(vNodes[i].mlId);
			}
			mlSelectedNodeId = (msetSelectedNodeIds.size() == 1) ? *msetSelectedNodeIds.begin() : -1;
			RebuildInspector();
		}
		return true;
	}

	if(mbDraggingGroup)
	{
		mbDraggingGroup = false;
		if(mbDragMoved)
		{
			FitAllGroupBounds();
			NotifyGraphModified();
		}
		mbDragMoved = false;
		mlDragGroupId = -1;
		mmapDragNodeOrigins.clear();
		return true;
	}

	if(mbDraggingNode)
	{
		mbDraggingNode = false;
		if(mbDragMoved)
		{
			FitAllGroupBounds();
			NotifyGraphModified();
		}
		else if(mbDragNarrowOnRelease && mlDragNodeId >= 0)
		{
			SelectSingleNode(mlDragNodeId);
		}
		mbDragMoved = false;
		mbDragNarrowOnRelease = false;
		mlDragNodeId = -1;
		mmapDragNodeOrigins.clear();
		return true;
	}

	mbPanning = false;
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, Canvas_MouseUp);

bool cScriptNodeWorkspace::Canvas_KeyPress(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbQuickAddOpen) return false;
	iWidget* pFoc = mpSet ? mpSet->GetFocusedWidget() : NULL;
	if(pFoc && pFoc != apWidget && pFoc->GetType() == eWidgetType_TextBox)
		return false;

	const cKeyPress& kp = aData.mKeyPress;
	eKey key = kp.mKey;
	int mod = kp.mlModifier;
	bool bCtrl = (mod & eKeyModifier_Ctrl) != 0;
	bool bShift = (mod & eKeyModifier_Shift) != 0;
	const cEditorKeybindings& kb = cEditorKeybindings::Get();

	// 1. Check all user-rebindable keybindings FIRST so custom bindings are never shadowed by fallback aliases
	if(kb.Matches(eKeyAct_Node_Delete, kp))
	{
		DeleteSelectedNode();
		return true;
	}
	if(kb.Matches(eKeyAct_Node_Group, kp))
	{
		GroupSelectedNodes();
		return true;
	}
	if(kb.Matches(eKeyAct_Node_QuickAdd, kp))
	{
		cVector2f vLocal = mvLastCanvasMouseLocal;
		if(mpCanvasFrame)
		{
			cVector2f vSz = mpCanvasFrame->GetSize();
			if(vLocal.x < 4.0f || vLocal.y < 4.0f || vLocal.x > vSz.x - 4.0f || vLocal.y > vSz.y - 4.0f)
				vLocal = vSz * 0.5f;
		}
		mbQuickAddAutoWire = false;
		OpenQuickAddPopup(vLocal, CanvasToWorld(vLocal), true);
		return true;
	}
	if(kb.Matches(eKeyAct_Node_Reroute, kp))
	{
		cVector2f vWorld = CanvasToWorld(mvLastCanvasMouseLocal);
		int lHoverLink = HitTestLink(vWorld);
		if(lHoverLink >= 0)
		{
			InsertRerouteOnWire(lHoverLink, vWorld);
			ShowToast("Reroute Dot inserted on wire");
			return true;
		}
		float fRx = floorf((vWorld.x - 14.0f) / 10.0f + 0.5f) * 10.0f;
		float fRy = floorf((vWorld.y - 14.0f) / 10.0f + 0.5f) * 10.0f;
		PushUndo();
		if(cScriptNode* pDot = mGraph.AddNode("Reroute", fRx, fRy))
		{
			SelectSingleNode(pDot->mlId);
			NotifyGraphModified();
		}
		return true;
	}
	if(kb.Matches(eKeyAct_Node_AutoLayout, kp))
	{
		AutoArrangeGraph();
		return true;
	}
	if(kb.Matches(eKeyAct_Node_AddNote, kp))
	{
		AddStickyNoteAtCursor();
		return true;
	}
	if(kb.Matches(eKeyAct_Node_ToggleMinimap, kp))
	{
		mbShowMinimap = !mbShowMinimap;
		SyncToolbarBadges();
		ShowToast(mbShowMinimap ? "Minimap: Shown" : "Minimap: Hidden");
		return true;
	}
	if(kb.Matches(eKeyAct_Node_ToggleDebug, kp))
	{
		ToggleDebugTrace();
		return true;
	}
	if(kb.Matches(eKeyAct_Node_NextIssue, kp))
	{
		JumpToNextIssue();
		return true;
	}
	if(kb.Matches(eKeyAct_Node_AlignNodes, kp))
	{
		if(msetSelectedNodeIds.size() >= 2)
			AlignSelectedNodes(true);
		else
			ShowToast("Select 2+ nodes to align");
		return true;
	}
	if(kb.Matches(eKeyAct_Node_Duplicate, kp))
	{
		DuplicateSelectedNode();
		return true;
	}
	if(kb.Matches(eKeyAct_Node_Undo, kp))
	{
		Undo();
		return true;
	}
	if(kb.Matches(eKeyAct_Node_Redo, kp))
	{
		Redo();
		return true;
	}
	if(kb.Matches(eKeyAct_Node_Fit, kp))
	{
		FitView();
		return true;
	}

	// 2. Convenient fallback aliases (only if not claimed by a custom binding above)
	if(key == eKey_BackSpace && mod == 0)
	{
		DeleteSelectedNode();
		return true;
	}
	if(bCtrl && bShift && key == eKey_G)
	{
		UngroupSelected();
		return true;
	}
	if(key == eKey_Space && mod == 0)
	{
		cVector2f vLocal = mvLastCanvasMouseLocal;
		if(mpCanvasFrame)
		{
			cVector2f vSz = mpCanvasFrame->GetSize();
			if(vLocal.x < 4.0f || vLocal.y < 4.0f || vLocal.x > vSz.x - 4.0f || vLocal.y > vSz.y - 4.0f)
				vLocal = vSz * 0.5f;
		}
		mbQuickAddAutoWire = false;
		OpenQuickAddPopup(vLocal, CanvasToWorld(vLocal), true);
		return true;
	}
	if(bCtrl && !bShift && key == eKey_A)
	{
		SelectAllNodes();
		return true;
	}
	if(bCtrl && bShift && key == eKey_Z)
	{
		Redo();
		return true;
	}
	if(bCtrl && key == eKey_S)
	{
		if(mpOwner) mpOwner->TriggerSave();
		return true;
	}
	if(key == eKey_F7)
	{
		if(mpOwner) mpOwner->CheckScript();
		return true;
	}
	if(key == eKey_Escape)
	{
		if(mpSet && mpCanvasFrame && mpSet->GetAttentionWidget() == mpCanvasFrame)
			mpSet->SetAttentionWidget(NULL);
		// Restore original positions if Escape cancelled an active drag
		if((mbDraggingNode || mbDraggingGroup) && mbDragMoved)
		{
			for(std::map<int, cVector2f>::const_iterator it = mmapDragNodeOrigins.begin(); it != mmapDragNodeOrigins.end(); ++it)
			{
				if(cScriptNode* pN = mGraph.FindNode(it->first))
				{
					pN->mfX = it->second.x;
					pN->mfY = it->second.y;
				}
			}
			FitAllGroupBounds();
			if(!mvUndoStack.empty()) mvUndoStack.pop_back();
		}
		// Restore original sticky size if Escape cancelled an active resize
		if(mbResizingSticky && mlResizeStickyNodeId >= 0)
		{
			if(mbDragMoved)
			{
				if(cScriptNode* pSN = mGraph.FindNode(mlResizeStickyNodeId))
				{
					pSN->mfCustomW = mvResizeStickyOrigSz.x;
					pSN->mfCustomH = mvResizeStickyOrigSz.y;
				}
				FitAllGroupBounds();
				if(!mvUndoStack.empty()) mvUndoStack.pop_back();
			}
			mbResizingSticky = false;
			mlResizeStickyNodeId = -1;
		}
		mbDraggingMinimap = false;
		mbWiring = false;
		mbDraggingNode = false;
		mbDraggingGroup = false;
		mbDragMoved = false;
		mmapDragNodeOrigins.clear();
		mbBoxSelecting = false;
		mbPanning = false;
		mbPaletteDragPending = false;
		mbPaletteDragging = false;
		return true;
	}
	return false;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, Canvas_KeyPress);

//--------------------------------------------------------------------
// Callbacks - Right Inspector
//--------------------------------------------------------------------

bool cScriptNodeWorkspace::InspectorText_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncingInspector || mlSelectedNodeId < 0) return true;
	cScriptNode* pNode = mGraph.FindNode(mlSelectedNodeId);
	if(pNode == NULL) return true;

	int lParamIdx = apWidget->GetUserValue();
	if(lParamIdx >= 0 && lParamIdx < (int)pNode->mvParamValues.size())
	{
		pNode->mvParamValues[lParamIdx] = cString::To8Char(apWidget->GetText());
		UpdateInspectorPreview();
		NotifyGraphModified();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, InspectorText_Changed);

bool cScriptNodeWorkspace::InspectorBool_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncingInspector || mlSelectedNodeId < 0) return true;
	cScriptNode* pNode = mGraph.FindNode(mlSelectedNodeId);
	if(pNode == NULL) return true;

	int lParamIdx = apWidget->GetUserValue();
	if(lParamIdx >= 0 && lParamIdx < (int)pNode->mvParamValues.size())
	{
		cWidgetCheckBox* pChk = (cWidgetCheckBox*)apWidget;
		PushUndo();
		pNode->mvParamValues[lParamIdx] = pChk->IsChecked() ? "true" : "false";
		UpdateInspectorPreview();
		NotifyGraphModified();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, InspectorBool_Changed);

bool cScriptNodeWorkspace::InspectorCombo_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncingInspector || mlSelectedNodeId < 0) return true;
	cScriptNode* pNode = mGraph.FindNode(mlSelectedNodeId);
	if(pNode == NULL) return true;

	cWidgetComboBox* pCmb = (cWidgetComboBox*)apWidget;
	int lSel = pCmb->GetSelectedItem();
	int lParamIdx = apWidget->GetUserValue();
	if(lSel < 0 || lParamIdx < 0 || lParamIdx >= (int)pNode->mvParamValues.size())
		return true;

	// Find matching inspector row
	cNodeInspectorRow* pRow = NULL;
	for(size_t i = 0; i < mvInspectorRows.size(); ++i)
	{
		if(mvInspectorRows[i].mlParamIndex == lParamIdx)
		{
			pRow = &mvInspectorRows[i];
			break;
		}
	}
	if(pRow == NULL) return true;

	tString sPicked = cString::To8Char(pCmb->GetItemText(lSel));
	if(pRow->mKind == eScriptParam_Enum)
	{
		PushUndo();
		pNode->mvParamValues[lParamIdx] = sPicked;
		UpdateInspectorPreview();
		NotifyGraphModified();
	}
	else
	{
		// Picker combo: index 0 is "-- Pick from Map/Lang --" placeholder
		if(lSel == 0) return true;
		PushUndo();
		pNode->mvParamValues[lParamIdx] = sPicked;
		mbSyncingInspector = true;
		if(pRow->mpTextBox) pRow->mpTextBox->SetText(cString::To16Char(sPicked));
		pCmb->SetSelectedItem(0, false, false);
		mbSyncingInspector = false;
		UpdateInspectorPreview();
		NotifyGraphModified();
	}

	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, InspectorCombo_Changed);

bool cScriptNodeWorkspace::GroupTitle_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncingInspector || mlSelectedGroupId < 0) return true;
	cScriptNodeGroup* pGrp = mGraph.FindGroup(mlSelectedGroupId);
	if(pGrp == NULL) return true;

	pGrp->msTitle = cString::To8Char(apWidget->GetText());
	tWString sInfo = _W("// Group '") + cString::To16Char(pGrp->msTitle) + _W("' (")
				   + cString::ToStringW((int)pGrp->mvMemberNodeIds.size()) + _W(" nodes)");
	if(mpLblInspPreview) mpLblInspPreview->SetText(sInfo);
	NotifyGraphModified();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, GroupTitle_Changed);

bool cScriptNodeWorkspace::GroupColor_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncingInspector || mlSelectedGroupId < 0) return true;
	cScriptNodeGroup* pGrp = mGraph.FindGroup(mlSelectedGroupId);
	if(pGrp == NULL) return true;

	cWidgetComboBox* pCmb = (cWidgetComboBox*)apWidget;
	int lSel = pCmb->GetSelectedItem();
	if(lSel >= 0 && lSel < kGroupColorCount)
	{
		PushUndo();
		pGrp->mColor = cColor(kGroupColors[lSel].r, kGroupColors[lSel].g, kGroupColors[lSel].b, 1.0f);
		if(mpLblInspHeader) mpLblInspHeader->SetDefaultFontColor(pGrp->mColor);
		NotifyGraphModified();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, GroupColor_Changed);

bool cScriptNodeWorkspace::InspectorActionBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == NULL) return true;
	int lAct = apWidget->GetUserValue();
	switch(lAct)
	{
	case eInspAct_GroupSelected:
		GroupSelectedNodes();
		break;
	case eInspAct_AlignLeft:
		AlignSelectedNodes(false);
		break;
	case eInspAct_StackVertical:
		AlignSelectedNodes(true);
		break;
	case eInspAct_AlignTop:
		AlignSelectedNodesTop();
		break;
	case eInspAct_AutoLayout:
		AutoArrangeGraph();
		break;
	case eInspAct_DupSelected:
		DuplicateSelectedNode();
		break;
	case eInspAct_DelSelected:
		DeleteSelectedNode();
		break;
	case eInspAct_SelectGrpNodes:
		if(const cScriptNodeGroup* pGrp = mGraph.FindGroup(mlSelectedGroupId))
		{
			msetSelectedNodeIds.clear();
			for(size_t i = 0; i < pGrp->mvMemberNodeIds.size(); ++i)
				msetSelectedNodeIds.insert(pGrp->mvMemberNodeIds[i]);
			mlSelectedGroupId = -1;
			mlSelectedNodeId = (msetSelectedNodeIds.size() == 1) ? *msetSelectedNodeIds.begin() : -1;
			RebuildInspector();
		}
		break;
	case eInspAct_UngroupKeep:
		UngroupSelected();
		break;
	case eInspAct_DeleteGrpAll:
		if(mlSelectedGroupId >= 0)
		{
			PushUndo();
			if(mGraph.RemoveGroup(mlSelectedGroupId, true))
			{
				mlSelectedGroupId = -1;
				msetSelectedNodeIds.clear();
				mlSelectedNodeId = -1;
				RebuildInspector();
				NotifyGraphModified();
			}
		}
		break;
	case eInspAct_LocateInMap:
		if(mlSelectedNodeId >= 0 && mpEditor && mpEditor->GetToolhubHost())
		{
			const cScriptNode* pNode = mGraph.FindNode(mlSelectedNodeId);
			const cScriptNodeDef* pDef = pNode ? cScriptNodeGraph::FindNodeDef(pNode->msTypeId) : NULL;
			if(pNode && pDef)
			{
				for(int i = 0; i < (int)pDef->mvParams.size(); ++i)
				{
					eScriptParamKind k = pDef->mvParams[i].mKind;
					if(k == eScriptParam_MapAny || k == eScriptParam_MapArea || k == eScriptParam_MapEntity ||
					   k == eScriptParam_MapLight || k == eScriptParam_MapSound || k == eScriptParam_MapPathNode)
					{
						tString sVal = (i < (int)pNode->mvParamValues.size()) ? pNode->mvParamValues[i] : pDef->mvParams[i].msDefaultValue;
						if(!sVal.empty() && sVal != "Player")
						{
							mpEditor->GetToolhubHost()->FocusEntityInLevelEditor(sVal);
							break;
						}
					}
				}
			}
		}
		break;
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, InspectorActionBtn_Pressed);

//--------------------------------------------------------------------
// Blender-style Shift+A Quick-Add Popup & Locate-in-3D Bridge
//--------------------------------------------------------------------

void cScriptNodeWorkspace::OpenQuickAddPopup(const cVector2f& avCanvasLocal, const cVector2f& avWorldPos, bool abFromHotkey)
{
	if(mpQuickAddFrame == NULL || mpRootFrame == NULL || mpCanvasFrame == NULL) return;

	mvQuickAddWorldPos = avWorldPos;
	mbQuickAddOpen = true;
	mbQuickAddIgnoreNextText = abFromHotkey;

	cVector3f vCanvasPos = mpCanvasFrame->GetLocalPosition();
	cVector2f vRootSz = mpRootFrame->GetSize();
	cVector2f vPopSz = mpQuickAddFrame->GetSize();

	float fPX = cMath::Clamp(vCanvasPos.x + avCanvasLocal.x - 16.0f, 8.0f, cMath::Max(8.0f, vRootSz.x - vPopSz.x - 8.0f));
	float fPY = cMath::Clamp(vCanvasPos.y + avCanvasLocal.y - 16.0f, 8.0f, cMath::Max(8.0f, vRootSz.y - vPopSz.y - 8.0f));
	mpQuickAddFrame->SetPosition(cVector3f(fPX, fPY, 22.0f));
	mpQuickAddFrame->SetVisible(true);
	mpQuickAddFrame->SetEnabled(true);

	if(mpQuickAddTitle)
		mpQuickAddTitle->SetText(mbQuickAddAutoWire ? _W("ADD & CONNECT NODE  (Enter / Esc)") : _W("QUICK ADD NODE  (Enter / Esc)"));

	if(mpQuickAddSearch)
	{
		mpQuickAddSearch->SetText(_W(""));
		mpSet->SetFocusedWidget(mpQuickAddSearch);
	}
	RebuildQuickAddList();
}

void cScriptNodeWorkspace::CloseQuickAddPopup(bool abRefocusCanvas)
{
	mbQuickAddOpen = false;
	mbQuickAddIgnoreNextText = false;
	mbQuickAddAutoWire = false;
	mlQuickAddWireNodeId = -1;
	if(mpQuickAddFrame)
	{
		mpQuickAddFrame->SetVisible(false);
		mpQuickAddFrame->SetEnabled(false);
	}
	if(abRefocusCanvas && mpSet && mpCanvasFrame)
		mpSet->SetFocusedWidget(mpCanvasFrame);
}

void cScriptNodeWorkspace::RebuildQuickAddList()
{
	if(mpQuickAddList == NULL) return;
	mpQuickAddList->ClearItems();
	mvQuickAddTypes.clear();

	tString sQuery = mpQuickAddSearch ? cString::ToLowerCase(cString::To8Char(mpQuickAddSearch->GetText())) : "";
	const std::vector<cScriptNodeDef>& vCat = cScriptNodeGraph::GetNodeCatalog();

	struct sScoredDef { int mlScore; size_t mlIdx; };
	std::vector<sScoredDef> vMatches;
	vMatches.reserve(vCat.size());

	for(size_t i = 0; i < vCat.size(); ++i)
	{
		const cScriptNodeDef& d = vCat[i];
		// When auto-wiring forward from an output pin, exclude event nodes (they have no input pin!)
		if(mbQuickAddAutoWire && !mbQuickAddAutoWireReverse && d.mbIsEvent)
			continue;
		// When auto-wiring reverse from an input pin, exclude StickyNote (no output pin!)
		if(mbQuickAddAutoWire && mbQuickAddAutoWireReverse && d.mvOutPinLabels.empty())
			continue;

		int lScore = ScoreFuzzyMatch(sQuery, d.msTitle, d.msTypeId, d.msDescription);
		if(lScore > 0)
		{
			sScoredDef sd; sd.mlScore = lScore; sd.mlIdx = i;
			vMatches.push_back(sd);
		}
	}

	if(!sQuery.empty())
	{
		std::stable_sort(vMatches.begin(), vMatches.end(), [](const sScoredDef& a, const sScoredDef& b)
		{
			return a.mlScore > b.mlScore;
		});
	}

	for(size_t i = 0; i < vMatches.size(); ++i)
	{
		const cScriptNodeDef& d = vCat[vMatches[i].mlIdx];
		mvQuickAddTypes.push_back(d.msTypeId);
		mpQuickAddList->AddItem(cString::To16Char(tString(GetCategoryShortTag(d.mCategory)) + d.msTitle));
	}

	if(!mvQuickAddTypes.empty())
		mpQuickAddList->SetSelectedItem(0, false, false);
}

void cScriptNodeWorkspace::SpawnSelectedQuickAddNode()
{
	if(mpQuickAddList == NULL) return;
	int lSel = mpQuickAddList->GetSelectedItem();
	if(lSel < 0 && !mvQuickAddTypes.empty()) lSel = 0;
	if(lSel < 0 || lSel >= (int)mvQuickAddTypes.size())
	{
		CloseQuickAddPopup(true);
		return;
	}

	tString sTypeId = mvQuickAddTypes[lSel];
	bool bDoAutoWire = mbQuickAddAutoWire;
	bool bAutoWireRev = mbQuickAddAutoWireReverse;
	int lWireNode = mlQuickAddWireNodeId;
	int lWirePin = mlQuickAddWirePinIdx;
	CloseQuickAddPopup(true);

	PushUndo();
	float fHalfW = (sTypeId == "Reroute") ? 14.0f : (kNodeW * 0.5f);
	float fHalfH = (sTypeId == "Reroute") ? 14.0f : 32.0f;
	float fSX = floorf((mvQuickAddWorldPos.x - fHalfW) / 10.0f + 0.5f) * 10.0f;
	float fSY = floorf((mvQuickAddWorldPos.y - fHalfH) / 10.0f + 0.5f) * 10.0f;

	cScriptNode* pNew = mGraph.AddNode(sTypeId, fSX, fSY);
	if(pNew)
	{
		if(pNew->msTypeId == "StartEventSequence" && !mvEventSequenceNames.empty() && !pNew->mvParamValues.empty())
			pNew->mvParamValues[0] = mvEventSequenceNames[0];
		if(bDoAutoWire && lWireNode >= 0)
		{
			if(!bAutoWireRev)
				mGraph.Connect(lWireNode, lWirePin, pNew->mlId);
			else
				mGraph.Connect(pNew->mlId, 0, lWireNode);
		}
		int lDropGrp = HitTestGroup(mvQuickAddWorldPos);
		if(lDropGrp >= 0)
		{
			mGraph.AddNodeToGroup(lDropGrp, pNew->mlId);
			FitAllGroupBounds();
		}
		SelectSingleNode(pNew->mlId);
		NotifyGraphModified();
	}
}

bool cScriptNodeWorkspace::QuickAddSearch_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	RebuildQuickAddList();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, QuickAddSearch_Changed);

bool cScriptNodeWorkspace::QuickAddSearch_KeyPress(iWidget* apWidget, const cGuiMessageData& aData)
{
	eKey k = aData.mKeyPress.mKey;
	// Eat SDL2's same-frame TEXTINPUT('A') that arrives immediately after Shift+A opens the popup
	if(mbQuickAddIgnoreNextText)
	{
		mbQuickAddIgnoreNextText = false;
		if(k == eKey_None)
			return true;
	}
	if(k == eKey_Escape)
	{
		CloseQuickAddPopup(true);
		return true;
	}
	if(k == eKey_Return || k == eKey_KP_Enter)
	{
		SpawnSelectedQuickAddNode();
		return true;
	}
	if(k == eKey_Down && mpQuickAddList && !mvQuickAddTypes.empty())
	{
		int lCur = mpQuickAddList->GetSelectedItem();
		int lNext = cMath::Clamp(lCur + 1, 0, (int)mvQuickAddTypes.size() - 1);
		mpQuickAddList->SetSelectedItem(lNext, false, true);
		return true;
	}
	if(k == eKey_Up && mpQuickAddList && !mvQuickAddTypes.empty())
	{
		int lCur = mpQuickAddList->GetSelectedItem();
		int lNext = cMath::Clamp(lCur - 1, 0, (int)mvQuickAddTypes.size() - 1);
		mpQuickAddList->SetSelectedItem(lNext, false, true);
		return true;
	}
	return false;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, QuickAddSearch_KeyPress);

bool cScriptNodeWorkspace::QuickAddList_DoubleClick(iWidget* apWidget, const cGuiMessageData& aData)
{
	SpawnSelectedQuickAddNode();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, QuickAddList_DoubleClick);

bool cScriptNodeWorkspace::QuickAddList_KeyPress(iWidget* apWidget, const cGuiMessageData& aData)
{
	eKey k = aData.mKeyPress.mKey;
	if(k == eKey_Escape)
	{
		CloseQuickAddPopup(true);
		return true;
	}
	if(k == eKey_Return || k == eKey_KP_Enter)
	{
		SpawnSelectedQuickAddNode();
		return true;
	}
	if((k == eKey_BackSpace || aData.mKeyPress.mlUnicode >= 32) && mpQuickAddSearch)
	{
		mpSet->SetFocusedWidget(mpQuickAddSearch);
		return false;
	}
	return false;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, QuickAddList_KeyPress);

bool cScriptNodeWorkspace::BtnLocateMapObj_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpLstMapObjs == NULL || mpEditor == NULL || mpEditor->GetToolhubHost() == NULL) return true;
	int lSel = mpLstMapObjs->GetSelectedItem();
	if(lSel < 0 || lSel >= (int)mvFilteredMapObjects.size()) return true;
	mpEditor->GetToolhubHost()->FocusEntityInLevelEditor(mvFilteredMapObjects[lSel].msName);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, BtnLocateMapObj_Pressed);

bool cScriptNodeWorkspace::BtnUnlinkNode_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mlSelectedNodeId < 0) return true;
	const cScriptNode* pNode = mGraph.FindNode(mlSelectedNodeId);
	const cScriptNodeDef* pDef = pNode ? cScriptNodeGraph::FindNodeDef(pNode->msTypeId) : NULL;
	if(pNode == NULL || pDef == NULL) return true;

	PushUndo();
	bool bAny = mGraph.DisconnectIntoNode(mlSelectedNodeId);
	for(int p = 0; p < (int)pDef->mvOutPinLabels.size(); ++p)
		bAny = mGraph.DisconnectFromPin(mlSelectedNodeId, p) || bAny;

	if(bAny)
		NotifyGraphModified();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cScriptNodeWorkspace, BtnUnlinkNode_Pressed);
