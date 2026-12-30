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

#ifndef HPL2_TOOLHUB_SCRIPT_NODE_WORKSPACE_H
#define HPL2_TOOLHUB_SCRIPT_NODE_WORKSPACE_H

#include "../common/EditorWindow.h"
#include "ScriptNodeGraph.h"
#include "ScriptEditorWindow.h"

#include <vector>
#include <set>
#include <map>

//--------------------------------------------------------------------

struct cNodeInspectorRow
{
	cWidgetLabel* mpLabel;
	cWidgetTextBox* mpTextBox;
	cWidgetCheckBox* mpCheckBox;
	cWidgetComboBox* mpComboBox;
	cWidgetButton* mpButton;
	int mlParamIndex;
	eScriptParamKind mKind;

	cNodeInspectorRow()
		: mpLabel(NULL), mpTextBox(NULL), mpCheckBox(NULL), mpComboBox(NULL), mpButton(NULL),
		  mlParamIndex(-1), mKind(eScriptParam_String) {}
};

//--------------------------------------------------------------------

class cScriptNodeWorkspace
{
public:
	cScriptNodeWorkspace(cScriptEditorWindow* apOwner, iEditorBase* apEditor, cGuiSet* apSet, cWidgetFrame* apParent);
	~cScriptNodeWorkspace();

	void Init(cGuiGfxElement* apWhiteGfx, iFontData* apUiFont, iFontData* apCodeFont);
	void SetBounds(const cVector3f& avPos, const cVector2f& avSize);
	void SetVisible(bool abVisible);
	bool IsVisible() const { return mbVisible; }
	void ApplyTheme();
	void SetCodeFont(iFontData* apCodeFont);

	cScriptNodeGraph& GetGraph() { return mGraph; }
	const cScriptNodeGraph& GetGraph() const { return mGraph; }

	void SetMapObjects(const std::vector<cScriptMapObjectEntry>& avObjects);
	void SetEventSequenceNames(const std::vector<tString>& avNames);
	void RefreshAfterGraphLoad();
	void FitView();
	void FocusCanvas();
	void ClearGraphWithUndo();
	void Update(float afTimeStep);

	void SetOnGraphModifiedCallback(void* apObj, tGuiCallbackFunc apCallback);

protected:
	// Coordinate conversions between world graph space and canvas screen space
	cVector2f WorldToCanvas(const cVector2f& avWorld) const;
	cVector2f CanvasToWorld(const cVector2f& avCanvas) const;
	cVector2f GetNodeSizeWorld(const cScriptNode& aNode) const;
	cVector2f GetInputPinWorldPos(const cScriptNode& aNode) const;
	cVector2f GetOutputPinWorldPos(const cScriptNode& aNode, int alPinIdx) const;

	// Selection & Group helpers
	bool IsNodeSelected(int alNodeId) const;
	bool IsNodeInBoxPreview(const cScriptNode& aNode) const;
	void FitGroupBounds(cScriptNodeGroup& aGroup) const;
	void FitAllGroupBounds();
	void SelectSingleNode(int alNodeId);
	void SelectGroup(int alGroupId);
	void ClearSelection();
	void GroupSelectedNodes();
	void UngroupSelected();
	void SelectAllNodes();
	void AlignSelectedNodes(bool abStackVertically);
	void AlignSelectedNodesTop();
	void AutoArrangeGraph();
	void AddStickyNoteAtCursor();
	void InsertRerouteOnWire(int alLinkIdx, const cVector2f& avWorldPos);
	void CenterCameraOnNode(int alNodeId);

	// Graph Validator, Debug Trace & Toast helpers
	struct sNodeValidationInfo
	{
		int mlSeverity; // 0 = ok, 1 = warning, 2 = error
		std::vector<tString> mvMessages;
		sNodeValidationInfo() : mlSeverity(0) {}
	};
	void ValidateGraph();
	void JumpToNextIssue();
	void ToggleDebugTrace();
	void SyncToolbarBadges();
	void ShowToast(const tString& asMsg, float afDur = 2.0f);

	// Minimap helpers
	bool GetMinimapRect(cVector2f& avOutPos, cVector2f& avOutSize, cVector2f& avOutWorldMin, cVector2f& avOutWorldMax) const;
	bool IsPointInMinimap(const cVector2f& avCanvasLocal) const;
	void PanCameraFromMinimap(const cVector2f& avCanvasLocal);
	void DrawMinimap(const cVector3f& avCanvasPos, const cVector2f& avCanvasSz, float afZ);

	// Hit testing
	int HitTestNode(const cVector2f& avWorld) const;
	int HitTestStickyResizeHandle(const cVector2f& avWorld) const;
	int HitTestGroup(const cVector2f& avWorld) const;
	bool HitTestOutputPin(const cVector2f& avWorld, int& alOutNodeId, int& alOutPinIdx) const;
	int HitTestInputPin(const cVector2f& avWorld) const;
	int HitTestLink(const cVector2f& avWorld) const;

	// Rounded 2D drawing primitives
	void DrawCircle(const cVector2f& avCenter, float afDiam, float afZ, const cColor& aCol);
	void DrawRing(const cVector2f& avCenter, float afDiam, float afZ, const cColor& aCol);
	void DrawRoundedRect(const cVector2f& avPos, const cVector2f& avSz, float afRadius, float afZ, const cColor& aCol);
	void DrawRoundedTopRect(const cVector2f& avPos, const cVector2f& avSz, float afRadius, float afZ, const cColor& aCol);
	void DrawRoundedBorder(const cVector2f& avPos, const cVector2f& avSz, float afRadius, float afZ, const cColor& aCol);

	// Canvas drawing helpers
	void DrawCanvas();
	void DrawGrid(const cVector3f& avPos, const cVector2f& avSz, float afZ);
	void DrawGroupFrame(const cScriptNodeGroup& aGroup, const cVector3f& avCanvasPos, const cVector2f& avCanvasSz, float afZ);
	void DrawWireSegment(const cVector2f& avA, const cVector2f& avB, float afThickness, float afZ, const cColor& aCol);
	void DrawBezierWire(const cVector2f& avStart, const cVector2f& avEnd, float afZ, const cColor& aCol, bool abHighlight);
	void DrawNodeCard(const cScriptNode& aNode, const cVector3f& avCanvasPos, const cVector2f& avCanvasSz, float afZ);
	void DrawPaletteDragGhost();

	// Palette / Inspector helpers
	void SetLeftTab(int alTab);
	void RebuildNodeCatalogList();
	void UpdateNodeListScrollbar();
	int HitTestNodeCardList(float afGlobalY) const;
	void RebuildMapObjectList();
	void RebuildTemplateList();
	void SelectNode(int alNodeId);
	void RebuildInspector();
	void ClearInspectorRows();
	void QueueDestroyWidget(iWidget* apWidget);
	void FlushPendingDestroyWidgets();
	void UpdateInspectorPreview();
	void PopulatePickerCombo(cWidgetComboBox* apCombo, eScriptParamKind aKind, const tString& asCurrentVal);

	void PushUndo();
	void Undo();
	void Redo();
	void NotifyGraphModified();

	void AddSelectedCatalogNode();
	void AddSelectedMapObjectNode();
	void SpawnSelectedTemplate();
	void DeleteSelectedNode();
	void DuplicateSelectedNode();

	// Blender-style Shift+A Quick-Add Search Popup
	void OpenQuickAddPopup(const cVector2f& avCanvasLocal, const cVector2f& avWorldPos, bool abFromHotkey = false);
	void CloseQuickAddPopup(bool abRefocusCanvas = true);
	void RebuildQuickAddList();
	void SpawnSelectedQuickAddNode();

	// Callbacks - Quick-Add Popup
	bool QuickAddSearch_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(QuickAddSearch_Changed);

	bool QuickAddSearch_KeyPress(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(QuickAddSearch_KeyPress);

	bool QuickAddList_DoubleClick(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(QuickAddList_DoubleClick);

	bool QuickAddList_KeyPress(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(QuickAddList_KeyPress);

	bool BtnLocateMapObj_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnLocateMapObj_Pressed);

	// Callbacks - Root overlay draw (for palette drag ghost)
	bool Root_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Root_OnDraw);

	// Callbacks - Palette Drag & Drop
	bool PaletteList_MouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PaletteList_MouseDown);

	bool PaletteList_MouseMove(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PaletteList_MouseMove);

	bool PaletteList_MouseUp(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PaletteList_MouseUp);

	// Callbacks - Left Palette
	bool LeftTab_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(LeftTab_Pressed);

	bool NodeCat_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(NodeCat_Changed);

	bool NodeSearch_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(NodeSearch_Changed);

	bool NodeList_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(NodeList_Changed);

	bool NodeList_DoubleClick(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(NodeList_DoubleClick);

	bool NodeTagPill_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(NodeTagPill_OnDraw);

	bool NodeTagPill_MouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(NodeTagPill_MouseDown);

	bool NodeCardList_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(NodeCardList_OnDraw);

	bool NodeCardList_MouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(NodeCardList_MouseDown);

	bool NodeCardList_MouseMove(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(NodeCardList_MouseMove);

	bool NodeCardList_MouseUp(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(NodeCardList_MouseUp);

	bool NodeCardList_MouseDoubleClick(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(NodeCardList_MouseDoubleClick);

	bool NodeCardList_MouseLeave(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(NodeCardList_MouseLeave);

	bool NodeCardScroll_Move(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(NodeCardScroll_Move);

	bool BtnAddNode_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnAddNode_Pressed);

	bool MapFilter_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(MapFilter_Changed);

	bool BtnMapRefresh_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnMapRefresh_Pressed);

	bool MapList_DoubleClick(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(MapList_DoubleClick);

	bool BtnAddMapNode_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnAddMapNode_Pressed);

	bool BtnFillParam_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnFillParam_Pressed);

	bool TemplateList_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(TemplateList_Changed);

	bool TemplateList_DoubleClick(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(TemplateList_DoubleClick);

	bool BtnSpawnTemplate_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnSpawnTemplate_Pressed);

	// Callbacks - Canvas toolbar & canvas interaction
	bool BtnFitView_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnFitView_Pressed);

	bool BtnResetZoom_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnResetZoom_Pressed);

	bool BtnGroupNodes_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnGroupNodes_Pressed);

	bool BtnUngroup_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnUngroup_Pressed);

	bool BtnDupNode_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnDupNode_Pressed);

	bool BtnDelNode_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnDelNode_Pressed);

	bool BtnClearCanvas_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnClearCanvas_Pressed);

	bool BtnAutoLayout_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnAutoLayout_Pressed);

	bool BtnAddNote_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnAddNote_Pressed);

	bool BtnMinimap_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnMinimap_Pressed);

	bool BtnDebugTrace_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnDebugTrace_Pressed);

	bool PillMinimap_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PillMinimap_OnDraw);
	bool PillMinimap_MouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PillMinimap_MouseDown);

	bool PillDebugTrace_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PillDebugTrace_OnDraw);
	bool PillDebugTrace_MouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PillDebugTrace_MouseDown);

	bool BtnIssues_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnIssues_Pressed);

	bool BtnViewRawCode_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnViewRawCode_Pressed);

	bool Canvas_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Canvas_OnDraw);

	bool Canvas_MouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Canvas_MouseDown);

	bool Canvas_MouseDoubleClick(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Canvas_MouseDoubleClick);

	bool Canvas_MouseMove(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Canvas_MouseMove);

	bool Canvas_MouseUp(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Canvas_MouseUp);

	bool Canvas_KeyPress(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Canvas_KeyPress);

	// Callbacks - Right Inspector (Nodes, Groups & Multi-select)
	bool InspectorText_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(InspectorText_Changed);

	bool InspectorBool_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(InspectorBool_Changed);

	bool InspectorCombo_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(InspectorCombo_Changed);

	bool GroupTitle_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(GroupTitle_Changed);

	bool GroupColor_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(GroupColor_Changed);

	bool InspectorActionBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(InspectorActionBtn_Pressed);

	bool BtnUnlinkNode_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnUnlinkNode_Pressed);

	////////////////////////////////////////////////////////////////
	// Data
	cScriptEditorWindow* mpOwner;
	iEditorBase* mpEditor;
	cGuiSet* mpSet;
	cWidgetFrame* mpParent;

	cGuiGfxElement* mpWhiteGfx;
	iFontData* mpUiFont;
	iFontData* mpCodeFont;

	// HiDPI rounded SDF shape masks & category icons
	cGuiGfxElement* mpGfxCircle;
	cGuiGfxElement* mpGfxRing;
	cGuiGfxElement* mpGfxCornerTL;
	cGuiGfxElement* mpGfxCornerTR;
	cGuiGfxElement* mpGfxCornerBL;
	cGuiGfxElement* mpGfxCornerBR;
	cGuiGfxElement* mpGfxBorderTL;
	cGuiGfxElement* mpGfxBorderTR;
	cGuiGfxElement* mpGfxBorderBL;
	cGuiGfxElement* mpGfxBorderBR;
	cGuiGfxElement* mpGfxGroupIcon;
	cGuiGfxElement* mpCatIcons[eScriptNodeCat_LastEnum];

	bool mbVisible;
	bool mbSyncingInspector;

	cScriptNodeGraph mGraph;
	std::vector<tString> mvUndoStack; // Serialized metadata snapshots
	std::vector<tString> mvRedoStack;

	void* mpModCallbackObj;
	tGuiCallbackFunc mpModCallback;

	// Viewport pan & zoom
	cVector2f mvPan; // World offset of canvas top-left
	float mfZoom;

	// Selection & interaction state
	int mlSelectedNodeId;             // Primary selected node (-1 if none or multi)
	std::set<int> msetSelectedNodeIds;
	int mlSelectedGroupId;            // Selected group (-1 if none)
	int mlHoveredNodeId;
	int mlHoveredGroupId;
	int mlHoveredLinkIdx;
	int mlHoveredOutPinNodeId;
	int mlHoveredOutPinIdx;
	int mlHoveredInPinNodeId;

	// Multi-node / Group dragging
	bool mbDraggingNode;
	int mlDragNodeId;
	bool mbDragNarrowOnRelease;
	cVector2f mvDragWorldStart;
	std::map<int, cVector2f> mmapDragNodeOrigins;
	bool mbDragMoved;

	bool mbDraggingGroup;
	int mlDragGroupId;
	cVector2f mvDragGroupOrigin;

	// Resizable Sticky Note state
	bool mbResizingSticky;
	int mlResizeStickyNodeId;
	cVector2f mvResizeStickyOrigSz;

	// Interactive Minimap & Validator & Toast state
	bool mbShowMinimap;
	bool mbDraggingMinimap;
	cVector2f mvMinimapDragWMin;
	cVector2f mvMinimapDragWMax;
	std::map<int, sNodeValidationInfo> mmapValidation;
	int mlErrorCount;
	int mlWarningCount;
	int mlIssueCycleIdx;
	tString msToastText;
	float mfToastTimer;

	// Left-click marquee box selection
	bool mbBoxSelecting;
	bool mbBoxAdditive;
	cVector2f mvBoxStartWorld;
	cVector2f mvBoxCurWorld;

	// Middle-mouse panning
	bool mbPanning;
	cVector2f mvPanMouseStart;
	cVector2f mvPanStart;

	// Pin wiring (forward from output pin OR reverse from input pin)
	bool mbWiring;
	bool mbWireReverse;
	int mlWireFromNodeId;
	int mlWireFromPinIdx;
	int mlWireToNodeId;
	cVector2f mvWireMouseWorld;

	// Drag-and-drop from Left Palette lists onto Canvas
	bool mbPaletteDragPending;
	bool mbPaletteDragging;
	int mlPaletteDragSource; // 0=Nodes, 1=MapObjects, 2=Templates
	cVector2f mvPaletteDragStart;
	cVector2f mvPaletteDragCur;
	tString msPaletteDragTypeId;
	cScriptMapObjectEntry mPaletteDragMapObj;
	int mlPaletteDragTemplateIdx;

	// Palette data
	int mlLeftTab; // 0=Nodes, 1=Map Objects, 2=Templates
	bool mbShowFullCategoryTags;
	int mlSelectedNodeListIdx;
	int mlHoveredNodeListIdx;
	float mfNodeListScrollY;
	bool mbUpdatingNodeListScroll;
	std::vector<tString> mvFilteredNodeTypes;
	std::vector<cScriptMapObjectEntry> mvAllMapObjects;
	std::vector<cScriptMapObjectEntry> mvFilteredMapObjects;
	std::vector<tString> mvEventSequenceNames;

	// Root container
	cWidgetFrame* mpRootFrame;

	// Left Palette widgets
	cWidgetFrame* mpLeftFrame;
	cWidgetFrame* mpLeftDiv;
	cWidgetButton* mpBtnLeftNodes;
	cWidgetButton* mpBtnLeftMap;
	cWidgetButton* mpBtnLeftTemplates;

	cWidgetFrame* mpPanelNodes;
	cWidgetComboBox* mpCmbNodeCat;
	cWidgetTextBox* mpTxtNodeSearch;
	cWidgetFrame* mpPillNodeTagMode;
	cWidgetFrame* mpNodeListCanvas;
	cWidgetSlider* mpNodeListScroll;
	cWidgetListBox* mpLstNodes;
	cWidgetLabel* mpLblNodeDesc;
	cWidgetButton* mpBtnAddNode;

	cWidgetFrame* mpPanelMap;
	cWidgetComboBox* mpCmbMapCat;
	cWidgetButton* mpBtnMapRefresh;
	cWidgetTextBox* mpTxtMapSearch;
	cWidgetListBox* mpLstMapObjs;
	cWidgetButton* mpBtnAddMapNode;
	cWidgetButton* mpBtnFillParam;
	cWidgetButton* mpBtnLocateMapObj;

	cWidgetFrame* mpPanelTemplates;
	cWidgetListBox* mpLstTemplates;
	cWidgetLabel* mpLblTemplateDesc;
	cWidgetButton* mpBtnSpawnTemplate;

	// Center Canvas widgets
	cWidgetFrame* mpCenterBar;
	cWidgetFrame* mpCenterBarDiv;
	cWidgetFrame* mpCenterSep1;
	cWidgetFrame* mpCenterSep2;
	cWidgetButton* mpBtnFitView;
	cWidgetButton* mpBtnResetZoom;
	cWidgetButton* mpBtnGroupNodes;
	cWidgetButton* mpBtnUngroup;
	cWidgetButton* mpBtnDupNode;
	cWidgetButton* mpBtnDelNode;
	cWidgetButton* mpBtnClearCanvas;
	cWidgetButton* mpBtnAutoLayout;
	cWidgetButton* mpBtnAddNote;
	cWidgetButton* mpBtnMinimap;
	cWidgetButton* mpBtnDebugTrace;
	cWidgetFrame* mpPillMinimap;
	cWidgetFrame* mpPillDebugTrace;
	cWidgetButton* mpBtnIssues;
	cWidgetLabel* mpLblCanvasHint;
	cWidgetFrame* mpCanvasFrame;

	// Right Inspector widgets
	cWidgetFrame* mpRightFrame;
	cWidgetFrame* mpRightDiv;
	cWidgetLabel* mpLblInspHeader;
	cWidgetLabel* mpLblInspDesc;
	cWidgetFrame* mpInspScrollFrame;
	std::vector<cNodeInspectorRow> mvInspectorRows;
	std::vector<iWidget*> mvPendingDestroyWidgets;
	cWidgetButton* mpBtnUnlinkNode;
	cWidgetFrame* mpInspPreviewFrame;
	cWidgetLabel* mpLblInspPreviewHdr;
	cWidgetButton* mpBtnViewRawCode;
	cWidgetLabel* mpLblInspPreview;

	// Blender-style Shift+A Floating Quick-Add Search Popup
	bool mbQuickAddOpen;
	bool mbQuickAddIgnoreNextText;
	bool mbQuickAddAutoWire;
	bool mbQuickAddAutoWireReverse;
	int mlQuickAddWireNodeId;
	int mlQuickAddWirePinIdx;
	cVector2f mvQuickAddWorldPos;
	cVector2f mvLastCanvasMouseLocal;
	cWidgetFrame* mpQuickAddFrame;
	cWidgetLabel* mpQuickAddTitle;
	cWidgetTextBox* mpQuickAddSearch;
	cWidgetListBox* mpQuickAddList;
	std::vector<tString> mvQuickAddTypes;
};

//--------------------------------------------------------------------

#endif // HPL2_TOOLHUB_SCRIPT_NODE_WORKSPACE_H
