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

#ifndef HPL2_TOOLHUB_PROJECT_INVENTORY_DESIGNER_H
#define HPL2_TOOLHUB_PROJECT_INVENTORY_DESIGNER_H

#include "ProjectOverviewWindow.h"
#include <vector>

class cProjectFullConversionPanel;

//--------------------------------------------------------------------

class cProjectInventoryDesigner
{
public:
	cProjectInventoryDesigner(cProjectFullConversionPanel* apFcOwner, cProjectOverviewWindow* apProjOwner,
							  iEditorBase* apEditor, cGuiSet* apSet, iWidget* apParent);
	~cProjectInventoryDesigner();

	void InitLayout();
	void SetBounds(const cVector3f& avPos, const cVector2f& avSize);
	void SetVisible(bool abVisible);
	void ApplyTheme();

	void BindProject(const cProjectStoryInfo& aInfo, bool abHasFC);
	void LoadFromMenuCfg(const tWString& asMenuCfgPath);
	bool SaveToMenuCfg(const tWString& asMenuCfgPath);
	bool IsModified() const { return mbStylesModified; }
	void ReloadPreviewTextures();

protected:
	enum eInvElement
	{
		eInvEl_Slots = 0,
		eInvEl_Health,
		eInvEl_Sanity,
		eInvEl_Oil,
		eInvEl_Journal,
		eInvEl_Tinderboxes,
		eInvEl_DescBox,
		eInvEl_Count
	};

	enum eCenterDock
	{
		eCenterDock_Top = 0,
		eCenterDock_Middle,
		eCenterDock_Lower
	};

	enum eDockSide
	{
		eDockSide_Left = 0,
		eDockSide_Right,
		eDockSide_Hidden
	};

	enum eDockRow
	{
		eDockRow_Upper = 0,
		eDockRow_Middle,
		eDockRow_Lower
	};

	enum eFrameStyle
	{
		eFrameStyle_Clean = 0,
		eFrameStyle_VanillaVines,
		eFrameStyle_Metal,
		eFrameStyle_Stone,
		eFrameStyle_Parchment,
		eFrameStyle_Count
	};

	enum eScrubWheelId
	{
		eWheel_SlotW = 0,
		eWheel_SlotH,
		eWheel_Gap,
		eWheel_DescW,
		eWheel_DescH,
		eWheel_HdrPt,
		eWheel_TxtPt,
		eWheel_CountPt,
		eWheel_Count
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

	struct sElementStyle
	{
		int mlOutlineWidth;     // 0..10 px
		cColor mOutlineColor;   // RGBA outline color
		cColor mBacklitColor;   // RGBA hover/backlit glow color
		bool mbHasCustomIcon;

		sElementStyle()
			: mlOutlineWidth(2),
			  mOutlineColor(0.75f, 0.78f, 0.84f, 0.85f),
			  mBacklitColor(0.95f, 0.80f, 0.45f, 0.72f),
			  mbHasCustomIcon(false)
		{}
	};

	struct sInvDesignerData
	{
		eCenterDock mCenterDock;
		eFrameStyle mFrameStyle;
		bool mbHasCustomBg;
		int mlTinderboxCountAnchor; // 0..8: 3x3 grid (0=UL,1=UM,2=UR, 3=ML,4=C,5=MR, 6=LL,7=LM,8=LR)

		eDockSide mvSide[eInvEl_Count];
		eDockRow  mvRow[eInvEl_Count];
		sElementStyle mvStyle[eInvEl_Count];

		cVector3f mvSlotsStart;
		cVector3f mvHealthCenter;
		cVector3f mvSanityCenter;
		cVector3f mvOilCenter;
		cVector3f mvJournalCenter;
		cVector3f mvTinderboxesCenter;
		cVector3f mvItemHeaderCenter;
		cVector3f mvItemDescCenter;
		cVector3f mvPopUpCenter;

		int mlSlotsRows;
		int mlSlotsColumns;
		cVector2f mvSlotSize;
		cVector3f mvSlotsSeparation;
		cColor mSlotColor;
		cColor mSlotsGridColor;
		bool mbSlotsDrawGrid;

		cVector2f mvItemTextFrameSize;
		float mfItemDescTextWidth;
		cVector2f mvFontHeader;
		cVector2f mvFontDesc;
		cVector2f mvFontLabel;
		cVector2f mvFontItemCount;
		cVector2f mvFontMessage;

		void SetDefaults();
	};

	static bool IsSideElement(eInvElement aEl);
	void RecomputeDockedPositions();
	void AssignSideDock(eInvElement aEl, eDockSide aSide, eDockRow aRow);
	void InferDocksFromCoords();

	void UpdateInnerLayout();
	void DestroyPreviewTextures();
	cGuiGfxElement* LoadPreviewTexture(const tString& asRelFileName, bool abPreferCleanSrc = false);
	void RebuildLiveFramePreviewTextures();
	cGuiGfxElement* CreateGfxFromRgba(const std::vector<unsigned char>& avRgba, int alW, int alH);

	// Real .tga / .dds conversion & in-game asset baking
	bool LoadImageAsRgba(const tWString& asSrcPath, int& alOutW, int& alOutH, std::vector<unsigned char>& avOutRgba);
	bool SaveRgbaToTga(const tWString& asOutPath, int alW, int alH, const std::vector<unsigned char>& avRgba);
	void ResizeRgbaFit(const std::vector<unsigned char>& avSrc, int alSW, int alSH,
					   int alDW, int alDH, int alPad, std::vector<unsigned char>& avDst);
	void BakeOutlineOnRgba(std::vector<unsigned char>& avRgba, int alW, int alH,
						   int alWidthPx, const cColor& aCol);
	void BakeBacklitHaloBehindRgba(std::vector<unsigned char>& avRgba, int alW, int alH,
								   const cColor& aCol, float afStrength);

	// Auto-scaling 9-slice procedural frame generator (Clean / Metal / Stone / Parchment)
	void BuildStyled9SlicePieceRgba(eFrameStyle aStyle, bool abIsCorner, int alIdx,
									int alWidthPx, const cColor& aCol,
									int& alOutW, int& alOutH, std::vector<unsigned char>& avOutRgba);
	bool GenerateStyled9SliceSetToDisk(const tWString& asInvDir, const char* asSetName,
									   eFrameStyle aStyle, int alWidthPx, const cColor& aCol);
	void RemoveCustomFrameOverrides(const tWString& asInvDir);

	bool GenerateRadialGlowTga(const tWString& asOutPath, int alSize, const cColor& aCol, float afPeakAlpha);
	bool GenerateSlotHoverTga(const tWString& asOutPath, const cColor& aBacklitCol, int alOutlineW);
	bool BakeAllCustomVisualsToDisk();

	tWString LocateBundledIconPackDir(const char* asPackSlug) const;
	bool Install2000sIconsForTarget(eInvElement aTargetEl);

	tWString GetDesignerConfigPath() const;
	bool LoadDesignerStateFile();
	bool SaveDesignerStateFile();

	// Canvas coordinate mapping & drawing
	void ComputeViewportRect(cVector2f& avOutOrigin, float& afOutScale) const;
	cVector2f ScreenToVirtual(const cVector2f& avGlobalMouse) const;
	cVector2f GetSideDockCenter(eDockSide aSide, eDockRow aRow) const;
	void ComputeTinderboxCountOffset(float afVisW, float afVisH, float& afOutDx, float& afOutDy) const;
	void GetElementVirtualRect(eInvElement aEl, cVector2f& avPos, cVector2f& avSize) const;
	bool IsElementHidden(eInvElement aEl) const;
	eInvElement HitTestElement(const cVector2f& avVirtPos) const;
	bool FindNearestSideDock(const cVector2f& avVirtPos, eDockSide& aOutSide, eDockRow& aOutRow) const;
	eCenterDock FindNearestCenterDock(const cVector2f& avVirtPos) const;

	void DrawWireRect(const cVector2f& avPos, const cVector2f& avSize, float afZ, float afThick, const cColor& aCol);
	void DrawSoftBacklitGlow(const cVector2f& avScrPos, const cVector2f& avScrSize, float afZ, const cColor& aCol);
	void DrawScaled9Slice(cGuiGfxElement* const apCorners[4], cGuiGfxElement* const apBorders[4],
						  const cVector2f& avVirtPos, const cVector2f& avVirtSize,
						  const cVector2f& avOrigin, float afScale, float afZ);

	void SyncInspectorFromData();
	void SyncWheelsFromData();
	void ApplyWheelValueToData(eScrubWheelId aId, int alVal);
	void UpdateColorSwatches();
	void NotifyDirty();

	// Callbacks - Canvas
	bool Canvas_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Canvas_OnDraw);
	bool Canvas_MouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Canvas_MouseDown);
	bool Canvas_MouseMove(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Canvas_MouseMove);
	bool Canvas_MouseUp(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Canvas_MouseUp);

	// Callbacks - Toolbar
	bool ToolbarChk_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ToolbarChk_Changed);
	bool BtnCycleStage_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnCycleStage_Pressed);
	bool BtnAllStages_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnAllStages_Pressed);
	bool BtnSetBg_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnSetBg_Pressed);
	bool BtnClearBg_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnClearBg_Pressed);
	bool BgPicker_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BgPicker_Callback);
	bool BtnResetAll_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnResetAll_Pressed);

	// Callbacks - Element, Dock & Icons
	bool ElemSelect_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ElemSelect_Changed);
	bool SideDockBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(SideDockBtn_Pressed);
	bool RowDockBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(RowDockBtn_Pressed);
	bool CenterDockBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(CenterDockBtn_Pressed);
	bool CountAnchorBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(CountAnchorBtn_Pressed);
	bool BtnInstall2000sIcon_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnInstall2000sIcon_Pressed);
	bool BtnSwapIcon_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnSwapIcon_Pressed);
	bool BtnResetIcon_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnResetIcon_Pressed);
	bool IconPicker_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(IconPicker_Callback);

	// Callbacks - Frame Style, Outline & Backlit
	bool FrameStyleBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(FrameStyleBtn_Pressed);
	bool OutlineSlider_Moved(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(OutlineSlider_Moved);
	bool ColorBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ColorBtn_Pressed);
	bool ColorPicker_Picked(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ColorPicker_Picked);
	bool BtnCopyStyleAll_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnCopyStyleAll_Pressed);

	// Callbacks - Grid Sliders & Knurled Drag-Scrub Wheels
	bool GridSlider_Moved(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(GridSlider_Moved);
	bool GridChk_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(GridChk_Changed);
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
	cProjectStoryInfo mProject;
	bool mbHasFC;
	bool mbSyncing;
	bool mbStylesModified;

	sInvDesignerData mData;
	eInvElement mSelectedEl;
	eInvElement mHoveredEl;
	bool mbDragging;
	cVector2f mvDragVirtPos;
	bool mbShowDockGuides;
	bool mbAlwaysShowBacklit;
	bool mbShowSampleItems;
	bool mbShowAllStagesOverlay;
	int mlPreviewStageIdx; // 3=100%, 2=75%, 1=50%, 0=25%

	// Scrub wheel drag state
	int mlActiveWheelDrag;
	float mfWheelDragStartX;
	int mlWheelDragStartVal;

	int mlActiveColorTarget; // 0=ElemOutline, 1=ElemBacklit, 2=SlotFill, 3=GridLines
	cColor mTempPickColor;
	tWStringVec mvIconPickerFiles;
	tWStringVec mvBgPickerFiles;

	// Live preview icon textures (all 4 stages for Health & Sanity so Stage cycler works live!)
	cGuiGfxElement* mpTexHealth[4];
	cGuiGfxElement* mpTexSanity[4];
	cGuiGfxElement* mpTexTinderbox;
	cGuiGfxElement* mpTexOilBg;
	cGuiGfxElement* mpTexOilFg;
	cGuiGfxElement* mpTexOilLiq;
	cGuiGfxElement* mpTexJournal;
	cGuiGfxElement* mpTexSampleItem;
	cGuiGfxElement* mpTexCustomBg;

	// Live 9-slice frame preview textures (for Vanilla Vines / Metal / Stone / Parchment!)
	cGuiGfxElement* mpFrameGenC[4];
	cGuiGfxElement* mpFrameGenB[4];
	cGuiGfxElement* mpFrameHealthC[4];
	cGuiGfxElement* mpFrameHealthB[4];
	cGuiGfxElement* mpFrameSanityC[4];
	cGuiGfxElement* mpFrameSanityB[4];

	// Widgets
	cWidgetFrame* mpRoot;

	// Left: Live 800x600 Interactive Dock-Grid Canvas Card
	cWidgetFrame* mpCanvasCard;
	cWidgetFrame* mpCanvasToolbar;
	cWidgetFrame* mpCanvasToolbarDiv;
	cWidgetCheckBox* mpChkDockGuides;
	cWidgetCheckBox* mpChkHoverPreview;
	cWidgetCheckBox* mpChkSampleItems;
	cWidgetButton* mpBtnCycleStage;
	cWidgetButton* mpBtnAllStages;
	cWidgetButton* mpBtnSetBg;
	cWidgetButton* mpBtnClearBg;
	cWidgetButton* mpBtnResetAll;
	cWidgetLabel* mpLblCanvasHint;
	cWidgetFrame* mpCanvasViewport;

	// Right: 3 Clean Modern Studio Inspector Cards
	cWidgetFrame* mpInspectorCol;

	// Card 1: Element, Dock Position & Icon Swap
	cWidgetFrame* mpCardElem;
	cWidgetLabel* mpLblCardElem;
	cWidgetComboBox* mpCmbElement;
	cWidgetLabel* mpLblDockRow1;
	cWidgetButton* mvBtnSide[3];       // Left, Right, Hidden
	cWidgetLabel* mpLblDockRow2;
	cWidgetButton* mvBtnRow[3];        // Upper, Middle, Lower
	cWidgetLabel* mpLblCenterDock;
	cWidgetButton* mvBtnCenterDock[3]; // Top, Middle, Lower
	cWidgetLabel* mpLblAutoDockNote;
	cWidgetButton* mpBtnInstall2000s;
	cWidgetButton* mpBtnSwapIcon;
	cWidgetButton* mpBtnResetIcon;
	cWidgetLabel* mpLblCountPos;
	cWidgetButton* mvBtnCountAnchor[9]; // 3x3 anchor grid for Tinderbox 'x N' counter

	// Card 2: Frame Border Style, Outline Width/Color & Hover Backlit
	cWidgetFrame* mpCardOutline;
	cWidgetLabel* mpLblCardOutline;
	cWidgetButton* mvBtnFrameStyle[eFrameStyle_Count];
	cWidgetLabel* mpLblOutlineWidth;
	cWidgetSlider* mpSldOutlineWidth;
	cWidgetLabel* mpLblOutlinePx;
	cWidgetFrame* mpSwatchOutline;
	cWidgetButton* mpBtnColOutline;
	cWidgetFrame* mpSwatchBacklit;
	cWidgetButton* mpBtnColBacklit;
	cWidgetButton* mpBtnCopyStyleAll;

	// Card 3: Item Grid Sliders & Knurled Drag-Scrub Wheels
	cWidgetFrame* mpCardGrid;
	cWidgetLabel* mpLblCardGrid;
	cWidgetLabel* mpLblRowsVal;
	cWidgetSlider* mpSldRows;
	cWidgetLabel* mpLblColsVal;
	cWidgetSlider* mpSldCols;
	cWidgetLabel* mpLblTotalSlots;
	cWidgetCheckBox* mpChkDrawGrid;
	cWidgetFrame* mpSwatchSlotBg;
	cWidgetButton* mpBtnColSlotBg;
	cWidgetFrame* mpSwatchGridCol;
	cWidgetButton* mpBtnColGridCol;
	sScrubWheel mvWheels[eWheel_Count];

	std::vector<cWidgetFrame*> mvThemedCards;
	std::vector<cWidgetFrame*> mvThemedDividers;
	std::vector<cWidgetLabel*> mvThemedTitles;
	std::vector<cWidgetLabel*> mvThemedLabels;
	std::vector<cWidgetLabel*> mvThemedMuted;
};

//--------------------------------------------------------------------

#endif // HPL2_TOOLHUB_PROJECT_INVENTORY_DESIGNER_H
