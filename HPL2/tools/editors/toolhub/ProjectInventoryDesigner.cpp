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

#include "ProjectInventoryDesigner.h"
#include "ProjectFullConversionPanel.h"
#include "ToolhubTheme.h"

#include "impl/tinyXML/tinyxml.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#ifdef WIN32
#include <windows.h>
#ifdef LoadBitmap
#undef LoadBitmap
#endif
#else
#include <limits.h>
#include <unistd.h>
#endif

//--------------------------------------------------------------------

namespace
{
	static const float kVirtW = 800.0f;
	static const float kVirtH = 600.0f;
	static const float kToolbarH = 38.0f;

	static const float kSideLeftX  = 88.0f;
	static const float kSideRightX = 712.0f;
	static const float kRowUpperY  = 128.0f;
	static const float kRowMidY    = 300.0f;
	static const float kRowLowerY  = 472.0f;

	static const wchar_t* kElemNames[7] = {
		L"Main Item Grid (Center)",
		L"Health Icon",
		L"Sanity Icon",
		L"Oil / Battery Icon",
		L"Journal Icon",
		L"Tinderboxes Icon",
		L"Description Box"
	};

	static const char* kElemXmlTag[7] = {
		"Slots", "Health", "Sanity", "Oil", "Journal", "Tinderboxes", "DescBox"
	};

	static const wchar_t* kFrameStyleLabels[5] = {
		L"Clean", L"Vines", L"Metal", L"Stone", L"Paper"
	};

	static const wchar_t* kFrameStyleTips[5] = {
		L"Crisp modern solid outline matching your Outline Width & Color",
		L"Vanilla Amnesia gnarled vines & twigs (removes custom frame overrides)",
		L"Brushed riveted steel plate 9-slice frame (auto-fits any grid size & tints to Outline Color)",
		L"Chiseled dungeon masonry stone 9-slice frame (auto-fits any grid size)",
		L"Aged stitched parchment & leather 9-slice frame (auto-fits any grid size)"
	};

	static const wchar_t* kStageSuffixes[4] = { L"25", L"50", L"75", L"100" };
	static const char*    kStageSuffixes8[4] = { "25", "50", "75", "100" };

	static void WriteVec3Attr(TiXmlElement* pEl, const char* szName, const cVector3f& v)
	{
		char b[96]; snprintf(b, sizeof(b), "%.1f %.1f %.1f", v.x, v.y, v.z);
		pEl->SetAttribute(szName, b);
	}

	static void WriteVec2Attr(TiXmlElement* pEl, const char* szName, const cVector2f& v)
	{
		char b[64]; snprintf(b, sizeof(b), "%.1f %.1f", v.x, v.y);
		pEl->SetAttribute(szName, b);
	}

	static void WriteColAttr(TiXmlElement* pEl, const char* szName, const cColor& c)
	{
		char b[96]; snprintf(b, sizeof(b), "%.2f %.2f %.2f %.2f", c.r, c.g, c.b, c.a);
		pEl->SetAttribute(szName, b);
	}

	static inline unsigned char FToByte(float f)
	{
		if(f <= 0.0f) return 0;
		if(f >= 1.0f) return 255;
		return (unsigned char)(f * 255.0f + 0.5f);
	}

	static inline int SnapInt(int val, int step, int mn, int mx)
	{
		if(step > 1)
		{
			int rel = val - mn;
			int snapped = mn + ((rel + step / 2) / step) * step;
			return cMath::Clamp(snapped, mn, mx);
		}
		return cMath::Clamp(val, mn, mx);
	}

	static inline float Hash2D(int x, int y, int seed)
	{
		unsigned int n = (unsigned int)(x * 374761393 + y * 668265263 + seed * 1442695041);
		n = (n ^ (n >> 13)) * 1274126177u;
		return (float)((n ^ (n >> 16)) & 0xFFFFu) / 65535.0f;
	}

	static void CreateDirRecursiveLocal(const tWString& asDir)
	{
		tWString sNorm = cString::ReplaceCharToW(asDir, _W("\\"), _W("/"));
		while(!sNorm.empty() && sNorm[sNorm.size() - 1] == L'/') sNorm.erase(sNorm.size() - 1);
		if(sNorm.empty() || cPlatform::FolderExists(sNorm)) return;
		tWString sBuild;
		size_t i = 0;
		if(!sNorm.empty() && sNorm[0] == L'/') { sBuild = _W("/"); i = 1; }
		for(; i < sNorm.size(); ++i)
		{
			sBuild += sNorm[i];
			if(sNorm[i] == L'/' && sBuild.size() > 1 && !cPlatform::FolderExists(sBuild))
				cPlatform::CreateFolder(sBuild);
		}
		if(!cPlatform::FolderExists(sBuild)) cPlatform::CreateFolder(sBuild);
	}

	static bool CopyBinaryFileLocal(const tWString& asSrc, const tWString& asDst)
	{
		FILE* fIn = cPlatform::OpenFile(asSrc, _W("rb"));
		if(fIn == NULL) return false;
		FILE* fOut = cPlatform::OpenFile(asDst, _W("wb"));
		if(fOut == NULL) { fclose(fIn); return false; }
		char buf[16384];
		size_t n = 0;
		while((n = fread(buf, 1, sizeof(buf), fIn)) > 0) fwrite(buf, 1, n, fOut);
		bool bOk = (ferror(fIn) == 0 && ferror(fOut) == 0);
		fclose(fIn);
		fclose(fOut);
		return bOk;
	}
}

//--------------------------------------------------------------------

void cProjectInventoryDesigner::sInvDesignerData::SetDefaults()
{
	mCenterDock = eCenterDock_Top;
	mFrameStyle = eFrameStyle_VanillaVines;
	mbHasCustomBg = false;
	mlTinderboxCountAnchor = 4; // Center

	for(int i = 0; i < eInvEl_Count; ++i)
	{
		mvSide[i]  = eDockSide_Left;
		mvRow[i]   = eDockRow_Upper;
		mvStyle[i] = sElementStyle();
	}

	mvSide[eInvEl_Health]      = eDockSide_Left;  mvRow[eInvEl_Health]      = eDockRow_Upper;
	mvSide[eInvEl_Sanity]      = eDockSide_Left;  mvRow[eInvEl_Sanity]      = eDockRow_Lower;
	mvSide[eInvEl_Tinderboxes] = eDockSide_Right; mvRow[eInvEl_Tinderboxes] = eDockRow_Upper;
	mvSide[eInvEl_Oil]         = eDockSide_Right; mvRow[eInvEl_Oil]         = eDockRow_Middle;
	mvSide[eInvEl_Journal]     = eDockSide_Right; mvRow[eInvEl_Journal]     = eDockRow_Lower;

	mvStyle[eInvEl_Slots].mlOutlineWidth       = 2;
	mvStyle[eInvEl_Slots].mOutlineColor        = cColor(0.70f, 0.74f, 0.80f, 0.88f);
	mvStyle[eInvEl_Slots].mBacklitColor        = cColor(0.95f, 0.78f, 0.42f, 0.65f);

	mvStyle[eInvEl_Health].mlOutlineWidth      = 2;
	mvStyle[eInvEl_Health].mOutlineColor       = cColor(0.84f, 0.34f, 0.34f, 0.88f);
	mvStyle[eInvEl_Health].mBacklitColor       = cColor(0.92f, 0.28f, 0.28f, 0.72f);

	mvStyle[eInvEl_Sanity].mlOutlineWidth      = 2;
	mvStyle[eInvEl_Sanity].mOutlineColor       = cColor(0.42f, 0.72f, 0.94f, 0.88f);
	mvStyle[eInvEl_Sanity].mBacklitColor       = cColor(0.38f, 0.74f, 0.98f, 0.72f);

	mvStyle[eInvEl_Oil].mlOutlineWidth         = 2;
	mvStyle[eInvEl_Oil].mOutlineColor          = cColor(0.86f, 0.68f, 0.34f, 0.88f);
	mvStyle[eInvEl_Oil].mBacklitColor          = cColor(0.96f, 0.74f, 0.30f, 0.70f);

	mvStyle[eInvEl_Journal].mlOutlineWidth     = 2;
	mvStyle[eInvEl_Journal].mOutlineColor      = cColor(0.76f, 0.70f, 0.58f, 0.88f);
	mvStyle[eInvEl_Journal].mBacklitColor      = cColor(0.95f, 0.82f, 0.52f, 0.72f);

	mvStyle[eInvEl_Tinderboxes].mlOutlineWidth = 2;
	mvStyle[eInvEl_Tinderboxes].mOutlineColor  = cColor(0.86f, 0.58f, 0.32f, 0.88f);
	mvStyle[eInvEl_Tinderboxes].mBacklitColor  = cColor(1.00f, 0.68f, 0.26f, 0.70f);

	mvStyle[eInvEl_DescBox].mlOutlineWidth     = 2;
	mvStyle[eInvEl_DescBox].mOutlineColor      = cColor(0.70f, 0.74f, 0.80f, 0.88f);
	mvStyle[eInvEl_DescBox].mBacklitColor      = cColor(0.65f, 0.75f, 0.90f, 0.45f);

	mlSlotsRows       = 3;
	mlSlotsColumns    = 6;
	mvSlotSize        = cVector2f(64.0f, 84.0f);
	mvSlotsSeparation = cVector3f(8.0f, 8.0f, 0.0f);
	mSlotColor        = cColor(0.08f, 0.09f, 0.11f, 0.42f);
	mSlotsGridColor   = cColor(0.50f, 0.54f, 0.60f, 0.35f);
	mbSlotsDrawGrid   = true;

	mvItemTextFrameSize = cVector2f(420.0f, 110.0f);
	mfItemDescTextWidth = 392.0f;
	mvPopUpCenter       = cVector3f(400.0f, 265.0f, 20.0f);

	mvFontHeader    = cVector2f(22.0f, 22.0f);
	mvFontDesc      = cVector2f(15.0f, 15.0f);
	mvFontLabel     = cVector2f(18.0f, 18.0f);
	mvFontItemCount = cVector2f(16.0f, 16.0f);
	mvFontMessage   = cVector2f(20.0f, 20.0f);
}

//--------------------------------------------------------------------

cProjectInventoryDesigner::cProjectInventoryDesigner(cProjectFullConversionPanel* apFcOwner, cProjectOverviewWindow* apProjOwner,
													 iEditorBase* apEditor, cGuiSet* apSet, iWidget* apParent)
{
	mpFcOwner = apFcOwner;
	mpProjOwner = apProjOwner;
	mpEditor = apEditor;
	mpSet = apSet;
	mpParent = apParent;

	mpWhiteGfx = NULL;
	mbHasFC = false;
	mbSyncing = false;
	mbStylesModified = false;

	mData.SetDefaults();
	RecomputeDockedPositions();

	mSelectedEl = eInvEl_Slots;
	mHoveredEl = eInvEl_Count;
	mbDragging = false;
	mvDragVirtPos = 0;
	mbShowDockGuides = true;
	mbAlwaysShowBacklit = false;
	mbShowSampleItems = true;
	mbShowAllStagesOverlay = false;
	mlPreviewStageIdx = 3; // 100%

	mlActiveWheelDrag = -1;
	mfWheelDragStartX = 0.0f;
	mlWheelDragStartVal = 0;
	mlActiveColorTarget = 0;

	for(int i = 0; i < 4; ++i)
	{
		mpTexHealth[i] = mpTexSanity[i] = NULL;
		mpFrameGenC[i] = mpFrameGenB[i] = NULL;
		mpFrameHealthC[i] = mpFrameHealthB[i] = NULL;
		mpFrameSanityC[i] = mpFrameSanityB[i] = NULL;
	}
	mpTexTinderbox = mpTexOilBg = mpTexOilFg = mpTexOilLiq = mpTexJournal = mpTexSampleItem = mpTexCustomBg = NULL;

	mpRoot = NULL;
	mpCanvasCard = mpCanvasToolbar = mpCanvasToolbarDiv = mpCanvasViewport = NULL;
	mpChkDockGuides = mpChkHoverPreview = mpChkSampleItems = NULL;
	mpBtnCycleStage = mpBtnAllStages = mpBtnSetBg = mpBtnClearBg = mpBtnResetAll = NULL;
	mpLblCanvasHint = NULL;

	mpInspectorCol = NULL;
	mpCardElem = mpCardOutline = mpCardGrid = NULL;
	mpLblCardElem = mpLblCardOutline = mpLblCardGrid = NULL;
	mpCmbElement = NULL;
	mpLblDockRow1 = mpLblDockRow2 = mpLblCenterDock = mpLblAutoDockNote = NULL;
	for(int i = 0; i < 3; ++i)
	{
		mvBtnSide[i] = mvBtnRow[i] = mvBtnCenterDock[i] = NULL;
	}
	mpBtnInstall2000s = mpBtnSwapIcon = mpBtnResetIcon = NULL;
	mpLblCountPos = NULL;
	for(int i = 0; i < 9; ++i) mvBtnCountAnchor[i] = NULL;

	for(int i = 0; i < eFrameStyle_Count; ++i) mvBtnFrameStyle[i] = NULL;
	mpLblOutlineWidth = mpLblOutlinePx = NULL;
	mpSldOutlineWidth = NULL;
	mpSwatchOutline = mpSwatchBacklit = NULL;
	mpBtnColOutline = mpBtnColBacklit = mpBtnCopyStyleAll = NULL;

	mpLblRowsVal = mpLblColsVal = mpLblTotalSlots = NULL;
	mpSldRows = mpSldCols = NULL;
	mpChkDrawGrid = NULL;
	mpSwatchSlotBg = mpSwatchGridCol = NULL;
	mpBtnColSlotBg = mpBtnColGridCol = NULL;
}

cProjectInventoryDesigner::~cProjectInventoryDesigner()
{
	DestroyPreviewTextures();
	if(mpWhiteGfx && mpSet && mpSet->GetGui())
	{
		mpSet->GetGui()->DestroyGfx(mpWhiteGfx);
		mpWhiteGfx = NULL;
	}
}

//--------------------------------------------------------------------
// Dock-Grid Layout Engine
//--------------------------------------------------------------------

bool cProjectInventoryDesigner::IsSideElement(eInvElement aEl)
{
	return aEl == eInvEl_Health || aEl == eInvEl_Sanity || aEl == eInvEl_Oil ||
		   aEl == eInvEl_Journal || aEl == eInvEl_Tinderboxes;
}

cVector2f cProjectInventoryDesigner::GetSideDockCenter(eDockSide aSide, eDockRow aRow) const
{
	if(aSide == eDockSide_Hidden) return cVector2f(-900.0f, -900.0f);
	float x = (aSide == eDockSide_Left) ? kSideLeftX : kSideRightX;
	float y = (aRow == eDockRow_Upper) ? kRowUpperY : ((aRow == eDockRow_Middle) ? kRowMidY : kRowLowerY);
	return cVector2f(x, y);
}

void cProjectInventoryDesigner::RecomputeDockedPositions()
{
	float gridW = (float)mData.mlSlotsColumns * mData.mvSlotSize.x + (float)(mData.mlSlotsColumns - 1) * mData.mvSlotsSeparation.x;
	float gridH = (float)mData.mlSlotsRows    * mData.mvSlotSize.y + (float)(mData.mlSlotsRows - 1)    * mData.mvSlotsSeparation.y;

	float gridX = floorf((kVirtW - gridW) * 0.5f);
	float gridY = 44.0f;
	float descH = mData.mvItemTextFrameSize.y;
	float descY = 430.0f;

	if(mData.mCenterDock == eCenterDock_Top)
	{
		gridY = 44.0f;
		descY = cMath::Clamp(gridY + gridH + 34.0f, 320.0f, kVirtH - descH - 22.0f);
	}
	else if(mData.mCenterDock == eCenterDock_Middle)
	{
		gridY = cMath::Clamp(floorf((kVirtH - gridH - descH - 36.0f) * 0.5f) + 12.0f, 36.0f, kVirtH - gridH - descH - 42.0f);
		descY = cMath::Clamp(gridY + gridH + 28.0f, gridY + gridH + 18.0f, kVirtH - descH - 18.0f);
	}
	else // eCenterDock_Lower
	{
		gridY = cMath::Clamp(kVirtH - gridH - 38.0f, 178.0f, kVirtH - gridH - 22.0f);
		descY = cMath::Clamp(46.0f, 32.0f, gridY - descH - 24.0f);
	}

	mData.mvSlotsStart       = cVector3f(gridX, gridY, 1.0f);
	mData.mvItemHeaderCenter = cVector3f(400.0f, descY, 1.0f);
	mData.mvItemDescCenter   = cVector3f(400.0f, descY + 5.0f, 1.0f);
	mData.mvPopUpCenter      = cVector3f(400.0f, 275.0f, 20.0f);

	auto SetSidePos = [&](eInvElement el, cVector3f& vOut)
	{
		cVector2f c = GetSideDockCenter(mData.mvSide[el], mData.mvRow[el]);
		vOut = cVector3f(c.x, c.y, 1.0f);
	};
	SetSidePos(eInvEl_Health,      mData.mvHealthCenter);
	SetSidePos(eInvEl_Sanity,      mData.mvSanityCenter);
	SetSidePos(eInvEl_Oil,         mData.mvOilCenter);
	SetSidePos(eInvEl_Journal,     mData.mvJournalCenter);
	SetSidePos(eInvEl_Tinderboxes, mData.mvTinderboxesCenter);
}

void cProjectInventoryDesigner::AssignSideDock(eInvElement aEl, eDockSide aSide, eDockRow aRow)
{
	if(!IsSideElement(aEl)) return;
	eDockSide oldSide = mData.mvSide[aEl];
	eDockRow  oldRow  = mData.mvRow[aEl];

	if(aSide != eDockSide_Hidden)
	{
		for(int i = 0; i < eInvEl_Count; ++i)
		{
			eInvElement other = (eInvElement)i;
			if(other == aEl || !IsSideElement(other)) continue;
			if(mData.mvSide[other] == aSide && mData.mvRow[other] == aRow)
			{
				if(oldSide != eDockSide_Hidden)
				{
					mData.mvSide[other] = oldSide;
					mData.mvRow[other]  = oldRow;
				}
				else
				{
					bool bPlaced = false;
					for(int s = 0; s < 2 && !bPlaced; ++s)
					for(int r = 0; r < 3 && !bPlaced; ++r)
					{
						if((eDockSide)s == aSide && (eDockRow)r == aRow) continue;
						bool bUsed = false;
						for(int k = 0; k < eInvEl_Count; ++k)
						{
							if((eInvElement)k == aEl || (eInvElement)k == other || !IsSideElement((eInvElement)k)) continue;
							if(mData.mvSide[k] == (eDockSide)s && mData.mvRow[k] == (eDockRow)r) { bUsed = true; break; }
						}
						if(!bUsed) { mData.mvSide[other] = (eDockSide)s; mData.mvRow[other] = (eDockRow)r; bPlaced = true; }
					}
				}
				break;
			}
		}
	}

	mData.mvSide[aEl] = aSide;
	mData.mvRow[aEl]  = aRow;
	RecomputeDockedPositions();
}

void cProjectInventoryDesigner::InferDocksFromCoords()
{
	if(mData.mvSlotsStart.y < 90.0f)       mData.mCenterDock = eCenterDock_Top;
	else if(mData.mvSlotsStart.y > 235.0f) mData.mCenterDock = eCenterDock_Lower;
	else                                   mData.mCenterDock = eCenterDock_Middle;

	auto InferSide = [&](eInvElement el, const cVector3f& pos)
	{
		if(pos.x < -150.0f || pos.y < -150.0f) { mData.mvSide[el] = eDockSide_Hidden; return; }
		mData.mvSide[el] = (pos.x < 400.0f) ? eDockSide_Left : eDockSide_Right;
		if(pos.y < 215.0f)      mData.mvRow[el] = eDockRow_Upper;
		else if(pos.y > 385.0f) mData.mvRow[el] = eDockRow_Lower;
		else                    mData.mvRow[el] = eDockRow_Middle;
	};
	InferSide(eInvEl_Health,      mData.mvHealthCenter);
	InferSide(eInvEl_Sanity,      mData.mvSanityCenter);
	InferSide(eInvEl_Oil,         mData.mvOilCenter);
	InferSide(eInvEl_Journal,     mData.mvJournalCenter);
	InferSide(eInvEl_Tinderboxes, mData.mvTinderboxesCenter);

	RecomputeDockedPositions();
}

//--------------------------------------------------------------------
// UI Layout Construction
//--------------------------------------------------------------------

void cProjectInventoryDesigner::InitLayout()
{
	if(mpSet == NULL || mpParent == NULL) return;
	mpWhiteGfx = mpSet->GetGui()->CreateGfxFilledRect(cColor(1, 1, 1, 1), eGuiMaterial_Alpha);

	cEngine* pEng = mpEditor->GetEngine();
	auto SetBtnIcon = [pEng](cWidgetButton* apBtn, const char* asIcon, float afSz = 13.0f)
	{
		if(apBtn == NULL) return;
		if(cGuiGfxElement* pGfx = cToolhubTheme::LoadHiDpiIcon(pEng, asIcon, cVector2f(afSz, afSz)))
			apBtn->SetImage(pGfx, false);
	};

	auto MakeCard = [&](iWidget* apPar, const tWString& asTitle, cWidgetLabel*& apOutTitle) -> cWidgetFrame*
	{
		cWidgetFrame* pCard = mpSet->CreateWidgetFrame(cVector3f(0, 0, 1.0f), cVector2f(348, 160), true, apPar);
		pCard->SetDrawBackground(true);
		mvThemedCards.push_back(pCard);

		apOutTitle = mpSet->CreateWidgetLabel(cVector3f(12.0f, 7.0f, 1.0f), cVector2f(320.0f, 16.0f), asTitle, pCard);
		apOutTitle->SetDefaultFontSize(cVector2f(11.2f, 11.2f));
		mvThemedTitles.push_back(apOutTitle);

		cWidgetFrame* pDiv = mpSet->CreateWidgetFrame(cVector3f(12.0f, 25.0f, 1.0f), cVector2f(324.0f, 1.0f), false, pCard);
		pDiv->SetDrawBackground(true);
		mvThemedDividers.push_back(pDiv);
		return pCard;
	};

	auto MakeScrubWheel = [&](eScrubWheelId aId, iWidget* apCard, float x, float y, float w, float h,
							  const tWString& asLbl, int alMin, int alMax, int alStep, const tWString& asTip)
	{
		sScrubWheel& wh = mvWheels[aId];
		wh.msLabel = asLbl;
		wh.mlMin   = alMin;
		wh.mlMax   = alMax;
		wh.mlStep  = alStep;
		wh.mlValue = alMin;
		wh.mfTickPhase = 0.0f;
		wh.mbHovered = false;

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

	mpRoot = mpSet->CreateWidgetFrame(cVector3f(0, 0, 1.0f), cVector2f(800, 540), false, mpParent);
	mpRoot->SetDrawBackground(false);

	// ================================================================
	// LEFT: Interactive 800x600 Dock-Grid Canvas Card
	// ================================================================
	mpCanvasCard = mpSet->CreateWidgetFrame(cVector3f(12, 12, 1.0f), cVector2f(460, 500), true, mpRoot);
	mpCanvasCard->SetDrawBackground(true);
	mvThemedCards.push_back(mpCanvasCard);

	mpCanvasToolbar = mpSet->CreateWidgetFrame(cVector3f(0, 0, 2.0f), cVector2f(460, kToolbarH), false, mpCanvasCard);
	mpCanvasToolbar->SetDrawBackground(true);

	mpCanvasToolbarDiv = mpSet->CreateWidgetFrame(cVector3f(0, kToolbarH - 1.0f, 3.0f), cVector2f(460, 1.0f), false, mpCanvasToolbar);
	mpCanvasToolbarDiv->SetDrawBackground(true);
	mvThemedDividers.push_back(mpCanvasToolbarDiv);

	mpChkDockGuides = mpSet->CreateWidgetCheckBox(cVector3f(10.0f, 10.0f, 1.0f), cVector2f(64.0f, 18.0f), _W("Grid"), mpCanvasToolbar);
	mpChkDockGuides->SetChecked(true, false);
	mpChkDockGuides->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(ToolbarChk_Changed));

	mpChkHoverPreview = mpSet->CreateWidgetCheckBox(cVector3f(78.0f, 10.0f, 1.0f), cVector2f(74.0f, 18.0f), _W("Backlit"), mpCanvasToolbar);
	mpChkHoverPreview->SetChecked(false, false);
	mpChkHoverPreview->SetToolTip(_W("Keep hover backlit glow lit on every element while picking colors"));
	mpChkHoverPreview->SetToolTipEnabled(true);
	mpChkHoverPreview->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(ToolbarChk_Changed));

	mpChkSampleItems = mpSet->CreateWidgetCheckBox(cVector3f(156.0f, 10.0f, 1.0f), cVector2f(64.0f, 18.0f), _W("Mock"), mpCanvasToolbar);
	mpChkSampleItems->SetChecked(true, false);
	mpChkSampleItems->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(ToolbarChk_Changed));

	mpBtnCycleStage = mpSet->CreateWidgetButton(cVector3f(222.0f, 7.0f, 1.0f), cVector2f(78.0f, 23.0f), _W("100%"), mpCanvasToolbar);
	mpBtnCycleStage->SetToolTip(_W("Cycle preview stage (100% -> 75% -> 50% -> 25%) on the live canvas"));
	mpBtnCycleStage->SetToolTipEnabled(true);
	mpBtnCycleStage->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnCycleStage_Pressed));

	mpBtnAllStages = mpSet->CreateWidgetButton(cVector3f(304.0f, 7.0f, 1.0f), cVector2f(78.0f, 23.0f), _W("All Stages"), mpCanvasToolbar, true);
	mpBtnAllStages->SetToolTip(_W("Inspect all 4 damage, sanity & battery stages side-by-side in one view"));
	mpBtnAllStages->SetToolTipEnabled(true);
	mpBtnAllStages->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnAllStages_Pressed));

	mpBtnSetBg = mpSet->CreateWidgetButton(cVector3f(386.0f, 7.0f, 1.0f), cVector2f(104.0f, 23.0f), _W("BG (800x600)"), mpCanvasToolbar);
	SetBtnIcon(mpBtnSetBg, "ui_open", 11.0f);
	mpBtnSetBg->SetToolTip(_W("Set custom Inventory Background (.tga/.dds, recommended 800x600 or 4:3 — e.g. backpack/desk)"));
	mpBtnSetBg->SetToolTipEnabled(true);
	mpBtnSetBg->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnSetBg_Pressed));

	mpBtnClearBg = mpSet->CreateWidgetButton(cVector3f(494.0f, 7.0f, 1.0f), cVector2f(54.0f, 23.0f), _W("No BG"), mpCanvasToolbar);
	mpBtnClearBg->SetToolTip(_W("Remove custom inventory background and restore Amnesia's default blurred backdrop"));
	mpBtnClearBg->SetToolTipEnabled(true);
	mpBtnClearBg->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnClearBg_Pressed));

	mpBtnResetAll = mpSet->CreateWidgetButton(cVector3f(552.0f, 7.0f, 1.0f), cVector2f(64.0f, 23.0f), _W("Reset"), mpCanvasToolbar);
	SetBtnIcon(mpBtnResetAll, "ui_reload", 11.0f);
	mpBtnResetAll->SetToolTip(_W("Restore vanilla docks, frames, background & remove custom icon overrides"));
	mpBtnResetAll->SetToolTipEnabled(true);
	mpBtnResetAll->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnResetAll_Pressed));

	mpCanvasViewport = mpSet->CreateWidgetFrame(cVector3f(1, kToolbarH, 1.0f), cVector2f(458, 430), false, mpCanvasCard);
	mpCanvasViewport->SetDrawBackground(true);
	mpCanvasViewport->AddCallback(eGuiMessage_OnDraw,    this, kGuiCallback(Canvas_OnDraw));
	mpCanvasViewport->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(Canvas_MouseDown));
	mpCanvasViewport->AddCallback(eGuiMessage_MouseMove, this, kGuiCallback(Canvas_MouseMove));
	mpCanvasViewport->AddCallback(eGuiMessage_MouseUp,   this, kGuiCallback(Canvas_MouseUp));

	mpLblCanvasHint = mpSet->CreateWidgetLabel(cVector3f(10.0f, 470.0f, 2.0f), cVector2f(440.0f, 16.0f),
		_W("Drag side icons to Left/Right docks (auto-swaps). Drag Item Grid to Top/Mid/Lower. Grab wheels right to scrub cleanly!"),
		mpCanvasCard);
	mpLblCanvasHint->SetDefaultFontSize(cVector2f(9.8f, 9.8f));
	mvThemedMuted.push_back(mpLblCanvasHint);

	// ================================================================
	// RIGHT: 3 Clean Studio Inspector Cards (vertically scrollable on 1280x720!)
	// ================================================================
	mpInspectorCol = mpSet->CreateWidgetFrame(cVector3f(480, 12, 1.0f), cVector2f(348, 500), false, mpRoot, false, true);
	mpInspectorCol->SetDrawBackground(false);

	// ---- Card 1: Element Selection, Dock Grid & Icons ----
	mpCardElem = MakeCard(mpInspectorCol, _W("ELEMENT, DOCK SLOT & ICONS"), mpLblCardElem);

	mpCmbElement = mpSet->CreateWidgetComboBox(cVector3f(12.0f, 32.0f, 1.0f), cVector2f(324.0f, 22.0f), _W(""), mpCardElem);
	for(int i = 0; i < eInvEl_Count; ++i) mpCmbElement->AddItem(kElemNames[i]);
	mpCmbElement->SetSelectedItem(0, false, false);
	mpCmbElement->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(ElemSelect_Changed));

	mpLblDockRow1 = mpSet->CreateWidgetLabel(cVector3f(12.0f, 62.0f, 1.0f), cVector2f(44.0f, 16.0f), _W("Side:"), mpCardElem);
	mpLblDockRow1->SetDefaultFontSize(cVector2f(10.8f, 10.8f));
	mvThemedLabels.push_back(mpLblDockRow1);

	static const wchar_t* kSideLbls[3] = { L"Left", L"Right", L"Hidden" };
	for(int i = 0; i < 3; ++i)
	{
		mvBtnSide[i] = mpSet->CreateWidgetButton(cVector3f(58.0f + (float)i * 94.0f, 59.0f, 1.0f), cVector2f(90.0f, 21.0f), kSideLbls[i], mpCardElem, true);
		mvBtnSide[i]->SetUserValue(i);
		mvBtnSide[i]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(SideDockBtn_Pressed));
	}

	mpLblDockRow2 = mpSet->CreateWidgetLabel(cVector3f(12.0f, 87.0f, 1.0f), cVector2f(44.0f, 16.0f), _W("Row:"), mpCardElem);
	mpLblDockRow2->SetDefaultFontSize(cVector2f(10.8f, 10.8f));
	mvThemedLabels.push_back(mpLblDockRow2);

	static const wchar_t* kRowLbls[3] = { L"Upper", L"Middle", L"Lower" };
	for(int i = 0; i < 3; ++i)
	{
		mvBtnRow[i] = mpSet->CreateWidgetButton(cVector3f(58.0f + (float)i * 94.0f, 84.0f, 1.0f), cVector2f(90.0f, 21.0f), kRowLbls[i], mpCardElem, true);
		mvBtnRow[i]->SetUserValue(i);
		mvBtnRow[i]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(RowDockBtn_Pressed));
	}

	mpLblCenterDock = mpSet->CreateWidgetLabel(cVector3f(12.0f, 65.0f, 1.0f), cVector2f(44.0f, 16.0f), _W("Dock:"), mpCardElem);
	mpLblCenterDock->SetDefaultFontSize(cVector2f(10.8f, 10.8f));
	mvThemedLabels.push_back(mpLblCenterDock);

	static const wchar_t* kCenterLbls[3] = { L"Top", L"Middle", L"Lower" };
	for(int i = 0; i < 3; ++i)
	{
		mvBtnCenterDock[i] = mpSet->CreateWidgetButton(cVector3f(58.0f + (float)i * 94.0f, 62.0f, 1.0f), cVector2f(90.0f, 23.0f), kCenterLbls[i], mpCardElem, true);
		mvBtnCenterDock[i]->SetUserValue(i);
		mvBtnCenterDock[i]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(CenterDockBtn_Pressed));
	}

	mpLblAutoDockNote = mpSet->CreateWidgetLabel(cVector3f(12.0f, 64.0f, 1.0f), cVector2f(324.0f, 36.0f),
		_W("Description Box docks automatically below Top/Middle Item Grid, or flips above Lower Item Grid."), mpCardElem);
	mpLblAutoDockNote->SetWordWrap(true);
	mpLblAutoDockNote->SetDefaultFontSize(cVector2f(10.2f, 10.2f));
	mvThemedMuted.push_back(mpLblAutoDockNote);

	mpBtnInstall2000s = mpSet->CreateWidgetButton(cVector3f(12.0f, 112.0f, 1.0f), cVector2f(114.0f, 24.0f), _W("Modern Icons"), mpCardElem);
	SetBtnIcon(mpBtnInstall2000s, "ui_star", 12.0f);
	mpBtnInstall2000s->SetToolTip(_W("Install Modern icons: Anatomical Digital Heart (G/Y/O/R), Foggy Sanity Eye, Matchbox, 5-Bar Duracell Battery & Notebook+Pencil"));
	mpBtnInstall2000s->SetToolTipEnabled(true);
	mpBtnInstall2000s->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnInstall2000sIcon_Pressed));

	mpBtnSwapIcon = mpSet->CreateWidgetButton(cVector3f(130.0f, 112.0f, 1.0f), cVector2f(132.0f, 24.0f), _W("Swap .tga/.dds..."), mpCardElem);
	SetBtnIcon(mpBtnSwapIcon, "ui_open", 12.0f);
	mpBtnSwapIcon->SetToolTip(_W("Replace the selected element's icon with any .tga, .dds, .png, or .bmp file"));
	mpBtnSwapIcon->SetToolTipEnabled(true);
	mpBtnSwapIcon->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnSwapIcon_Pressed));

	mpBtnResetIcon = mpSet->CreateWidgetButton(cVector3f(266.0f, 112.0f, 1.0f), cVector2f(70.0f, 24.0f), _W("Stock"), mpCardElem);
	mpBtnResetIcon->SetToolTip(_W("Restore Amnesia's stock icon for this element"));
	mpBtnResetIcon->SetToolTipEnabled(true);
	mpBtnResetIcon->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnResetIcon_Pressed));

	// Tinderbox-only sub-controls: 9-Position Count Anchor Grid (3x3) + Count Size Scrub Wheel!
	mpLblCountPos = mpSet->CreateWidgetLabel(cVector3f(12.0f, 158.0f, 1.0f), cVector2f(44.0f, 16.0f), _W("Count:"), mpCardElem);
	mpLblCountPos->SetDefaultFontSize(cVector2f(10.5f, 10.5f));
	mvThemedLabels.push_back(mpLblCountPos);

	static const wchar_t* kAnchorLbls[9] = { L"UL", L"UM", L"UR", L"ML", L"C", L"MR", L"LL", L"LM", L"LR" };
	static const wchar_t* kAnchorTips[9] = {
		L"Upper-Left corner", L"Upper-Middle", L"Upper-Right corner",
		L"Middle-Left", L"Center (stock)", L"Middle-Right",
		L"Lower-Left corner", L"Lower-Middle", L"Lower-Right corner"
	};
	for(int i = 0; i < 9; ++i)
	{
		int col = i % 3;
		int row = i / 3;
		float bx = 58.0f + (float)col * 46.0f;
		float by = 142.0f + (float)row * 17.0f;
		mvBtnCountAnchor[i] = mpSet->CreateWidgetButton(cVector3f(bx, by, 1.0f), cVector2f(44.0f, 15.0f), kAnchorLbls[i], mpCardElem, true);
		mvBtnCountAnchor[i]->SetDefaultFontSize(cVector2f(9.2f, 9.2f));
		mvBtnCountAnchor[i]->SetUserValue(i);
		mvBtnCountAnchor[i]->SetToolTip(tWString(_W("Place Tinderbox count ('x 4') at: ")) + kAnchorTips[i]);
		mvBtnCountAnchor[i]->SetToolTipEnabled(true);
		mvBtnCountAnchor[i]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(CountAnchorBtn_Pressed));
	}
	MakeScrubWheel(eWheel_CountPt, mpCardElem, 204.0f, 147.0f, 132.0f, 38.0f, _W("Count Pt"), 10, 32, 1,
				   _W("Grab & drag left/right (or scroll) to resize the Tinderbox count text (FontSize_Label)"));

	// ---- Card 2: Frame Border Style, Outline Width & Hover Backlit ----
	mpCardOutline = MakeCard(mpInspectorCol, _W("FRAME STYLE, OUTLINE & BACKLIT"), mpLblCardOutline);

	// 5 Seamless Auto-Scaling Frame Border Style Pills (fits any grid size!)
	for(int i = 0; i < eFrameStyle_Count; ++i)
	{
		float bx = 12.0f + (float)i * 65.5f;
		mvBtnFrameStyle[i] = mpSet->CreateWidgetButton(cVector3f(bx, 31.0f, 1.0f), cVector2f(62.0f, 21.0f), kFrameStyleLabels[i], mpCardOutline, true);
		mvBtnFrameStyle[i]->SetDefaultFontSize(cVector2f(10.2f, 10.2f));
		mvBtnFrameStyle[i]->SetUserValue(i);
		mvBtnFrameStyle[i]->SetToolTip(kFrameStyleTips[i]);
		mvBtnFrameStyle[i]->SetToolTipEnabled(true);
		mvBtnFrameStyle[i]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(FrameStyleBtn_Pressed));
	}

	mpLblOutlineWidth = mpSet->CreateWidgetLabel(cVector3f(12.0f, 60.0f, 1.0f), cVector2f(84.0f, 16.0f), _W("Outline Width:"), mpCardOutline);
	mpLblOutlineWidth->SetDefaultFontSize(cVector2f(10.8f, 10.8f));
	mvThemedLabels.push_back(mpLblOutlineWidth);

	mpSldOutlineWidth = mpSet->CreateWidgetSlider(eWidgetSliderOrientation_Horizontal, cVector3f(98.0f, 59.0f, 1.0f), cVector2f(192.0f, 18.0f), 10, mpCardOutline);
	mpSldOutlineWidth->SetValue(2, false);
	mpSldOutlineWidth->AddCallback(eGuiMessage_SliderMove, this, kGuiCallback(OutlineSlider_Moved));

	mpLblOutlinePx = mpSet->CreateWidgetLabel(cVector3f(294.0f, 60.0f, 1.0f), cVector2f(42.0f, 16.0f), _W("2 px"), mpCardOutline);
	mpLblOutlinePx->SetTextAlign(eFontAlign_Right);
	mpLblOutlinePx->SetDefaultFontSize(cVector2f(10.8f, 10.8f));
	mvThemedTitles.push_back(mpLblOutlinePx);

	// Outline Color + Backlit Hover side-by-side cleanly!
	mpSwatchOutline = mpSet->CreateWidgetFrame(cVector3f(12.0f, 86.0f, 1.0f), cVector2f(22.0f, 22.0f), true, mpCardOutline);
	mpSwatchOutline->SetDrawBackground(true);
	mpBtnColOutline = mpSet->CreateWidgetButton(cVector3f(38.0f, 86.0f, 1.0f), cVector2f(132.0f, 22.0f), _W("Outline Color"), mpCardOutline);
	mpBtnColOutline->SetUserValue(0);
	mpBtnColOutline->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ColorBtn_Pressed));

	mpSwatchBacklit = mpSet->CreateWidgetFrame(cVector3f(178.0f, 86.0f, 1.0f), cVector2f(22.0f, 22.0f), true, mpCardOutline);
	mpSwatchBacklit->SetDrawBackground(true);
	mpBtnColBacklit = mpSet->CreateWidgetButton(cVector3f(204.0f, 86.0f, 1.0f), cVector2f(132.0f, 22.0f), _W("Hover Backlit"), mpCardOutline);
	mpBtnColBacklit->SetUserValue(1);
	mpBtnColBacklit->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ColorBtn_Pressed));

	mpBtnCopyStyleAll = mpSet->CreateWidgetButton(cVector3f(12.0f, 114.0f, 1.0f), cVector2f(324.0f, 22.0f), _W("Apply Outline & Backlit to All Elements"), mpCardOutline);
	SetBtnIcon(mpBtnCopyStyleAll, "ui_wand", 12.0f);
	mpBtnCopyStyleAll->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnCopyStyleAll_Pressed));

	// ---- Card 3: Item Grid Sliders & Knurled Drag-Scrub Wheels ----
	mpCardGrid = MakeCard(mpInspectorCol, _W("ITEM GRID & DESCRIPTION BOX"), mpLblCardGrid);

	// Rows slider (3..6) + Cols slider (1..8) + Total Slots Pill!
	mpLblRowsVal = mpSet->CreateWidgetLabel(cVector3f(12.0f, 33.0f, 1.0f), cVector2f(54.0f, 16.0f), _W("Rows: 3"), mpCardGrid);
	mpLblRowsVal->SetDefaultFontSize(cVector2f(10.5f, 10.5f));
	mvThemedLabels.push_back(mpLblRowsVal);

	mpSldRows = mpSet->CreateWidgetSlider(eWidgetSliderOrientation_Horizontal, cVector3f(68.0f, 32.0f, 1.0f), cVector2f(78.0f, 17.0f), 3, mpCardGrid); // 0..3 -> 3..6 rows
	mpSldRows->SetToolTip(_W("Slide to set number of slot rows (3 to 6)"));
	mpSldRows->SetToolTipEnabled(true);
	mpSldRows->AddCallback(eGuiMessage_SliderMove, this, kGuiCallback(GridSlider_Moved));

	mpLblColsVal = mpSet->CreateWidgetLabel(cVector3f(152.0f, 33.0f, 1.0f), cVector2f(52.0f, 16.0f), _W("Cols: 6"), mpCardGrid);
	mpLblColsVal->SetDefaultFontSize(cVector2f(10.5f, 10.5f));
	mvThemedLabels.push_back(mpLblColsVal);

	mpSldCols = mpSet->CreateWidgetSlider(eWidgetSliderOrientation_Horizontal, cVector3f(204.0f, 32.0f, 1.0f), cVector2f(76.0f, 17.0f), 7, mpCardGrid); // 0..7 -> 1..8 cols
	mpSldCols->SetToolTip(_W("Slide to set number of slot columns (1 to 8 -> 3, 6, 9, 12, 15, 18, 21, 24+ slots)"));
	mpSldCols->SetToolTipEnabled(true);
	mpSldCols->AddCallback(eGuiMessage_SliderMove, this, kGuiCallback(GridSlider_Moved));

	mpLblTotalSlots = mpSet->CreateWidgetLabel(cVector3f(282.0f, 33.0f, 1.0f), cVector2f(54.0f, 16.0f), _W("18 slots"), mpCardGrid);
	mpLblTotalSlots->SetTextAlign(eFontAlign_Right);
	mpLblTotalSlots->SetDefaultFontSize(cVector2f(10.5f, 10.5f));
	mvThemedTitles.push_back(mpLblTotalSlots);

	// 3 Chunkier Taller Knurled Drag-Scrub Wheels for Slot W / Slot H / Gap (38px tall!)
	MakeScrubWheel(eWheel_SlotW, mpCardGrid,  12.0f, 55.0f, 104.0f, 38.0f, _W("Slot W"), 32,  96, 4,  _W("Grab & drag left/right (or scroll) to adjust Slot Width in 4px snaps"));
	MakeScrubWheel(eWheel_SlotH, mpCardGrid, 122.0f, 55.0f, 104.0f, 38.0f, _W("Slot H"), 32, 108, 4,  _W("Grab & drag left/right (or scroll) to adjust Slot Height in 4px snaps"));
	MakeScrubWheel(eWheel_Gap,   mpCardGrid, 232.0f, 55.0f, 104.0f, 38.0f, _W("Gap"),     0,  20, 2,  _W("Grab & drag left/right (or scroll) to adjust Slot Gap in 2px snaps"));

	// Grid Lines pill + Slot Fill + Grid Color
	mpChkDrawGrid = mpSet->CreateWidgetCheckBox(cVector3f(12.0f, 101.0f, 1.0f), cVector2f(96.0f, 18.0f), _W("Grid Lines"), mpCardGrid);
	mpChkDrawGrid->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(GridChk_Changed));

	mpSwatchSlotBg = mpSet->CreateWidgetFrame(cVector3f(114.0f, 99.0f, 1.0f), cVector2f(18.0f, 20.0f), true, mpCardGrid);
	mpSwatchSlotBg->SetDrawBackground(true);
	mpBtnColSlotBg = mpSet->CreateWidgetButton(cVector3f(136.0f, 98.0f, 1.0f), cVector2f(84.0f, 22.0f), _W("Slot Fill"), mpCardGrid);
	mpBtnColSlotBg->SetUserValue(2);
	mpBtnColSlotBg->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ColorBtn_Pressed));

	mpSwatchGridCol = mpSet->CreateWidgetFrame(cVector3f(226.0f, 99.0f, 1.0f), cVector2f(18.0f, 20.0f), true, mpCardGrid);
	mpSwatchGridCol->SetDrawBackground(true);
	mpBtnColGridCol = mpSet->CreateWidgetButton(cVector3f(248.0f, 98.0f, 1.0f), cVector2f(88.0f, 22.0f), _W("Grid Color"), mpCardGrid);
	mpBtnColGridCol->SetUserValue(3);
	mpBtnColGridCol->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ColorBtn_Pressed));

	// 4 Chunkier Taller Snapped Knurled Drag-Scrub Wheels for Desc W / Desc H / Hdr / Txt (38px tall!)
	MakeScrubWheel(eWheel_DescW, mpCardGrid,  12.0f, 127.0f, 84.0f, 38.0f, _W("Desc W"), 220, 540, 10, _W("Grab & drag left/right (or scroll) to snap Description Width by 10px"));
	MakeScrubWheel(eWheel_DescH, mpCardGrid, 100.0f, 127.0f, 84.0f, 38.0f, _W("Desc H"),  60, 180, 10, _W("Grab & drag left/right (or scroll) to snap Description Height by 10px"));
	MakeScrubWheel(eWheel_HdrPt, mpCardGrid, 188.0f, 127.0f, 72.0f, 38.0f, _W("Hdr"),     12,  34,  2, _W("Grab & drag left/right (or scroll) to snap Header font size by 2pt"));
	MakeScrubWheel(eWheel_TxtPt, mpCardGrid, 264.0f, 127.0f, 72.0f, 38.0f, _W("Txt"),     10,  24,  1, _W("Grab & drag left/right (or scroll) to snap Description text size by 1pt"));

	ApplyTheme();
	SyncInspectorFromData();
}

void cProjectInventoryDesigner::SetBounds(const cVector3f& avPos, const cVector2f& avSize)
{
	if(mpRoot == NULL) return;
	mpRoot->SetPosition(avPos);
	mpRoot->SetSize(avSize);
	UpdateInnerLayout();
}

void cProjectInventoryDesigner::SetVisible(bool abVisible)
{
	if(mpRoot)
	{
		mpRoot->SetVisible(abVisible);
		mpRoot->SetEnabled(abVisible);
	}
}

void cProjectInventoryDesigner::ApplyTheme()
{
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	if(mpCanvasToolbar)  mpCanvasToolbar->SetBackGroundColor(pal.mHeaderBar);
	if(mpCanvasViewport) mpCanvasViewport->SetBackGroundColor(cColor(0.045f, 0.050f, 0.062f, 1.0f));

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

	UpdateColorSwatches();
}

void cProjectInventoryDesigner::UpdateInnerLayout()
{
	if(mpRoot == NULL) return;
	cVector2f vTot = mpRoot->GetSize();
	if(vTot.x < 620.0f) vTot.x = 620.0f;
	if(vTot.y < 420.0f) vTot.y = 420.0f;

	const float fPad = 12.0f;
	const float fGap = 12.0f;
	const float fInspW = 348.0f;
	float fCanvasW = cMath::Max(340.0f, vTot.x - fPad * 2.0f - fGap - fInspW);
	float fBodyH   = cMath::Max(456.0f, vTot.y - fPad * 2.0f);

	mpCanvasCard->SetPosition(cVector3f(fPad, fPad, 1.0f));
	mpCanvasCard->SetSize(cVector2f(fCanvasW, fBodyH));
	mpCanvasToolbar->SetSize(cVector2f(fCanvasW, kToolbarH));
	mpCanvasToolbarDiv->SetSize(cVector2f(fCanvasW, 1.0f));
	// Right-align toolbar action buttons cleanly so nothing clips on any width
	float rx = fCanvasW - 8.0f;
	auto PlaceTB = [&](cWidgetButton* b, float w) {
		if(b == NULL) return;
		rx -= w; b->SetPosition(cVector3f(rx, 7.0f, 1.0f)); b->SetSize(cVector2f(w, 23.0f)); rx -= 4.0f;
	};
	PlaceTB(mpBtnResetAll,   62.0f);
	PlaceTB(mpBtnClearBg,    50.0f);
	PlaceTB(mpBtnSetBg,     128.0f);
	PlaceTB(mpBtnAllStages,  76.0f);
	PlaceTB(mpBtnCycleStage, 52.0f);

	float fHintH = 22.0f;
	mpCanvasViewport->SetPosition(cVector3f(1.0f, kToolbarH, 1.0f));
	mpCanvasViewport->SetSize(cVector2f(cMath::Max(100.0f, fCanvasW - 2.0f), cMath::Max(160.0f, fBodyH - kToolbarH - fHintH)));
	mpLblCanvasHint->SetPosition(cVector3f(10.0f, fBodyH - fHintH + 3.0f, 2.0f));
	mpLblCanvasHint->SetSize(cVector2f(fCanvasW - 20.0f, 16.0f));

	mpInspectorCol->SetPosition(cVector3f(fPad + fCanvasW + fGap, fPad, 1.0f));
	mpInspectorCol->SetSize(cVector2f(fInspW, fBodyH));

	float fCard1H = (mSelectedEl == eInvEl_Tinderboxes) ? 198.0f : 144.0f;
	float fCard2H = 144.0f;
	float fCard3H = cMath::Max(172.0f, fBodyH - fCard1H - fCard2H - 14.0f);

	mpCardElem->SetPosition(cVector3f(0, 0, 1.0f));
	mpCardElem->SetSize(cVector2f(fInspW, fCard1H));

	mpCardOutline->SetPosition(cVector3f(0, fCard1H + 7.0f, 1.0f));
	mpCardOutline->SetSize(cVector2f(fInspW, fCard2H));

	mpCardGrid->SetPosition(cVector3f(0, fCard1H + fCard2H + 14.0f, 1.0f));
	mpCardGrid->SetSize(cVector2f(fInspW, fCard3H));

	for(size_t i = 0; i < mvThemedDividers.size(); ++i)
	{
		if(mvThemedDividers[i] && mvThemedDividers[i] != mpCanvasToolbarDiv && mvThemedDividers[i]->GetParent())
		{
			float fPW = mvThemedDividers[i]->GetParent()->GetSize().x;
			mvThemedDividers[i]->SetSize(cVector2f(cMath::Max(100.0f, fPW - 24.0f), 1.0f));
		}
	}
}

//--------------------------------------------------------------------
// Bind Project, Persistent State & menu.cfg Read/Write
//--------------------------------------------------------------------

tWString cProjectInventoryDesigner::GetDesignerConfigPath() const
{
	if(!mbHasFC || mProject.msRootDir.empty()) return _W("");
	return cString::AddSlashAtEndW(cString::ReplaceCharToW(mProject.msRootDir, _W("\\"), _W("/"))) + _W("config/toolhub_inv_designer.cfg");
}

void cProjectInventoryDesigner::BindProject(const cProjectStoryInfo& aInfo, bool abHasFC)
{
	mProject = aInfo;
	mbHasFC = abHasFC;
	mbStylesModified = false;
	if(mbHasFC && !mProject.msMenuCfgPath.empty())
	{
		LoadFromMenuCfg(mProject.msMenuCfgPath);
		ReloadPreviewTextures();
	}
}

bool cProjectInventoryDesigner::LoadDesignerStateFile()
{
	tWString sPath = GetDesignerConfigPath();
	if(sPath.empty() || !cPlatform::FileExists(sPath)) return false;

	TiXmlDocument doc;
	if(!doc.LoadFile(cString::To8Char(sPath).c_str())) return false;
	TiXmlElement* pRoot = doc.FirstChildElement("InventoryDesigner");
	if(pRoot == NULL) return false;

	int cDock = 0, fStyle = 0, hasBg = 0, cntAnchor = 4;
	if(pRoot->QueryIntAttribute("CenterDock", &cDock) == TIXML_SUCCESS)
		mData.mCenterDock = (eCenterDock)cMath::Clamp(cDock, 0, 2);
	if(pRoot->QueryIntAttribute("FrameStyle", &fStyle) == TIXML_SUCCESS)
		mData.mFrameStyle = (eFrameStyle)cMath::Clamp(fStyle, 0, (int)eFrameStyle_Count - 1);
	if(pRoot->QueryIntAttribute("HasCustomBg", &hasBg) == TIXML_SUCCESS)
		mData.mbHasCustomBg = (hasBg != 0);
	if(pRoot->QueryIntAttribute("TinderboxCountAnchor", &cntAnchor) == TIXML_SUCCESS)
		mData.mlTinderboxCountAnchor = cMath::Clamp(cntAnchor, 0, 8);
	int descW = 0, descH = 0;
	if(pRoot->QueryIntAttribute("DescFrameW", &descW) == TIXML_SUCCESS &&
	   pRoot->QueryIntAttribute("DescFrameH", &descH) == TIXML_SUCCESS && descW >= 220 && descH >= 60)
	{
		mData.mvItemTextFrameSize = cVector2f((float)SnapInt(descW, 10, 220, 540), (float)SnapInt(descH, 10, 60, 180));
		mData.mfItemDescTextWidth = (float)cMath::Max(160, (int)mData.mvItemTextFrameSize.x - 28);
	}

	for(int i = 0; i < eInvEl_Count; ++i)
	{
		if(TiXmlElement* pEl = pRoot->FirstChildElement(kElemXmlTag[i]))
		{
			int s = 0, r = 0, w = 2, ci = 0;
			if(pEl->QueryIntAttribute("Side", &s) == TIXML_SUCCESS)
				mData.mvSide[i] = (eDockSide)cMath::Clamp(s, 0, 2);
			if(pEl->QueryIntAttribute("Row", &r) == TIXML_SUCCESS)
				mData.mvRow[i] = (eDockRow)cMath::Clamp(r, 0, 2);
			if(pEl->QueryIntAttribute("OutlineWidth", &w) == TIXML_SUCCESS)
				mData.mvStyle[i].mlOutlineWidth = cMath::Clamp(w, 0, 10);
			if(const char* szOC = pEl->Attribute("OutlineColor"))
				mData.mvStyle[i].mOutlineColor = cString::ToColor(szOC, mData.mvStyle[i].mOutlineColor);
			if(const char* szBC = pEl->Attribute("BacklitColor"))
				mData.mvStyle[i].mBacklitColor = cString::ToColor(szBC, mData.mvStyle[i].mBacklitColor);
			if(pEl->QueryIntAttribute("CustomIcon", &ci) == TIXML_SUCCESS)
				mData.mvStyle[i].mbHasCustomIcon = (ci != 0);
		}
	}
	RecomputeDockedPositions();
	return true;
}

bool cProjectInventoryDesigner::SaveDesignerStateFile()
{
	tWString sPath = GetDesignerConfigPath();
	if(sPath.empty()) return false;

	TiXmlDocument doc;
	TiXmlElement* pRoot = new TiXmlElement("InventoryDesigner");
	pRoot->SetAttribute("CenterDock",           (int)mData.mCenterDock);
	pRoot->SetAttribute("FrameStyle",           (int)mData.mFrameStyle);
	pRoot->SetAttribute("HasCustomBg",          mData.mbHasCustomBg ? 1 : 0);
	pRoot->SetAttribute("TinderboxCountAnchor", cMath::Clamp(mData.mlTinderboxCountAnchor, 0, 8));
	pRoot->SetAttribute("DescFrameW",           (int)(mData.mvItemTextFrameSize.x + 0.5f));
	pRoot->SetAttribute("DescFrameH",           (int)(mData.mvItemTextFrameSize.y + 0.5f));
	doc.LinkEndChild(pRoot);

	for(int i = 0; i < eInvEl_Count; ++i)
	{
		TiXmlElement* pEl = new TiXmlElement(kElemXmlTag[i]);
		if(IsSideElement((eInvElement)i))
		{
			pEl->SetAttribute("Side", (int)mData.mvSide[i]);
			pEl->SetAttribute("Row",  (int)mData.mvRow[i]);
		}
		pEl->SetAttribute("OutlineWidth", mData.mvStyle[i].mlOutlineWidth);
		WriteColAttr(pEl, "OutlineColor", mData.mvStyle[i].mOutlineColor);
		WriteColAttr(pEl, "BacklitColor", mData.mvStyle[i].mBacklitColor);
		pEl->SetAttribute("CustomIcon",   mData.mvStyle[i].mbHasCustomIcon ? 1 : 0);
		pRoot->LinkEndChild(pEl);
	}
	return doc.SaveFile(cString::To8Char(sPath).c_str());
}

void cProjectInventoryDesigner::LoadFromMenuCfg(const tWString& asMenuCfgPath)
{
	mData.SetDefaults();

	TiXmlDocument doc;
	if(!asMenuCfgPath.empty() && doc.LoadFile(cString::To8Char(asMenuCfgPath).c_str()))
	{
		if(TiXmlElement* pInv = doc.FirstChildElement("Inventory"))
		{
			auto RVec3 = [&](const char* k, const cVector3f& def) -> cVector3f {
				const char* s = pInv->Attribute(k); return (s && s[0]) ? cString::ToVector3f(s, def) : def;
			};
			auto RVec2 = [&](const char* k, const cVector2f& def) -> cVector2f {
				const char* s = pInv->Attribute(k); return (s && s[0]) ? cString::ToVector2f(s, def) : def;
			};
			auto RCol = [&](const char* k, const cColor& def) -> cColor {
				const char* s = pInv->Attribute(k); return (s && s[0]) ? cString::ToColor(s, def) : def;
			};
			auto RFlt = [&](const char* k, float def) -> float {
				const char* s = pInv->Attribute(k); return (s && s[0]) ? cString::ToFloat(s, def) : def;
			};
			auto RInt = [&](const char* k, int def) -> int {
				const char* s = pInv->Attribute(k); return (s && s[0]) ? cString::ToInt(s, def) : def;
			};
			auto RBool = [&](const char* k, bool def) -> bool {
				const char* s = pInv->Attribute(k);
				if(!s || !s[0]) return def;
				tString low = cString::ToLowerCase(s);
				if(low == "true" || low == "1") return true;
				if(low == "false" || low == "0") return false;
				return def;
			};

			mData.mlSlotsRows       = cMath::Clamp(RInt("SlotsRows", mData.mlSlotsRows), 3, 6);
			mData.mlSlotsColumns    = cMath::Clamp(RInt("SlotsColumns", mData.mlSlotsColumns), 1, 8);
			mData.mvSlotsStart      = RVec3("SlotsStart", mData.mvSlotsStart);
			mData.mvSlotSize        = RVec2("SlotSize", mData.mvSlotSize);
			mData.mvSlotSize.x      = (float)SnapInt((int)(mData.mvSlotSize.x + 0.5f), 4, 32, 96);
			mData.mvSlotSize.y      = (float)SnapInt((int)(mData.mvSlotSize.y + 0.5f), 4, 32, 108);
			mData.mvSlotsSeparation = RVec3("SlotsSeparation", mData.mvSlotsSeparation);
			float g = (float)SnapInt((int)(mData.mvSlotsSeparation.x + 0.5f), 2, 0, 20);
			mData.mvSlotsSeparation = cVector3f(g, g, 0.0f);

			mData.mSlotColor      = RCol("SlotColor", mData.mSlotColor);
			mData.mSlotsGridColor = RCol("SlotsGridColor", mData.mSlotsGridColor);
			mData.mbSlotsDrawGrid = RBool("SlotsDrawGrid", mData.mbSlotsDrawGrid);
			mData.mvStyle[eInvEl_Slots].mBacklitColor = RCol("SlotMouseOverColor", mData.mvStyle[eInvEl_Slots].mBacklitColor);

			mData.mvHealthCenter      = RVec3("HealthCenter", mData.mvHealthCenter);
			mData.mvSanityCenter      = RVec3("SanityCenter", mData.mvSanityCenter);
			mData.mvOilCenter         = RVec3("OilCenter", mData.mvOilCenter);
			mData.mvJournalCenter     = RVec3("JournalCenter", mData.mvJournalCenter);
			mData.mvTinderboxesCenter = RVec3("TinderboxesCenter", mData.mvTinderboxesCenter);

			mData.mvItemTextFrameSize = RVec2("ItemTextFrameSize", mData.mvItemTextFrameSize);
			int dw = SnapInt((int)(mData.mvItemTextFrameSize.x + 0.5f), 10, 220, 540);
			int dh = SnapInt((int)(mData.mvItemTextFrameSize.y + 0.5f), 10, 60, 180);
			mData.mvItemTextFrameSize = cVector2f((float)dw, (float)dh);
			mData.mfItemDescTextWidth = (float)cMath::Max(160, dw - 28);

			cVector2f vH = RVec2("FontSize_Header", mData.mvFontHeader);
			cVector2f vD = RVec2("FontSize_Description", mData.mvFontDesc);
			cVector2f vL = RVec2("FontSize_Label", mData.mvFontLabel);
			int fh = SnapInt((int)(vH.y + 0.5f), 2, 12, 34);
			int fd = SnapInt((int)(vD.y + 0.5f), 1, 10, 24);
			int fl = SnapInt((int)(vL.y + 0.5f), 1, 10, 32);
			mData.mvFontHeader = cVector2f((float)fh, (float)fh);
			mData.mvFontDesc   = cVector2f((float)fd, (float)fd);
			mData.mvFontLabel  = cVector2f((float)fl, (float)fl);
			(void)RFlt;
		}
	}

	if(!LoadDesignerStateFile())
		InferDocksFromCoords();

	mbStylesModified = false;
	SyncInspectorFromData();
	RebuildLiveFramePreviewTextures();
}

bool cProjectInventoryDesigner::SaveToMenuCfg(const tWString& asMenuCfgPath)
{
	if(asMenuCfgPath.empty()) return false;
	RecomputeDockedPositions();

	TiXmlDocument doc;
	if(cPlatform::FileExists(asMenuCfgPath) && !doc.LoadFile(cString::To8Char(asMenuCfgPath).c_str()))
		return false;

	TiXmlElement* pInv = doc.FirstChildElement("Inventory");
	if(pInv == NULL)
	{
		pInv = new TiXmlElement("Inventory");
		doc.LinkEndChild(pInv);
	}

	// Compute clean Tinderbox icon size & exact 9-position counter shift for stock Amnesia.exe!
	int tbVisW = 88, tbVisH = 88;
	if(mpTexTinderbox && mpTexTinderbox->GetImageSize().x > 4.0f && mpTexTinderbox->GetImageSize().y > 4.0f)
	{
		tbVisW = (int)(mpTexTinderbox->GetImageSize().x + 0.5f);
		tbVisH = (int)(mpTexTinderbox->GetImageSize().y + 0.5f);
	}
	float fTbDx = 0.0f, fTbDy = 0.0f;
	ComputeTinderboxCountOffset((float)tbVisW, (float)tbVisH, fTbDx, fTbDy);
	int tbOx = (int)(fTbDx >= 0.0f ? (fTbDx + 0.5f) : (fTbDx - 0.5f));
	int tbOy = (int)(fTbDy >= 0.0f ? (fTbDy + 0.5f) : (fTbDy - 0.5f));
	bool bShiftTinder = (mData.mvSide[eInvEl_Tinderboxes] != eDockSide_Hidden) && (tbOx != 0 || tbOy != 0);

	WriteVec3Attr(pInv, "PopUpMessageCenter", mData.mvPopUpCenter);
	WriteVec3Attr(pInv, "HealthCenter",       mData.mvHealthCenter);
	WriteVec3Attr(pInv, "SanityCenter",       mData.mvSanityCenter);
	WriteVec3Attr(pInv, "TinderboxesCenter",  bShiftTinder ? (mData.mvTinderboxesCenter + cVector3f((float)tbOx, (float)tbOy, 0.0f)) : mData.mvTinderboxesCenter);
	WriteVec3Attr(pInv, "OilCenter",          mData.mvOilCenter);
	WriteVec3Attr(pInv, "JournalCenter",      mData.mvJournalCenter);

	pInv->SetAttribute("SlotsRows",    cMath::Clamp(mData.mlSlotsRows, 3, 6));
	pInv->SetAttribute("SlotsColumns", cMath::Clamp(mData.mlSlotsColumns, 1, 8));
	WriteVec3Attr(pInv, "SlotsStart",         mData.mvSlotsStart);
	WriteVec2Attr(pInv, "SlotSize",           mData.mvSlotSize);
	WriteVec3Attr(pInv, "SlotsSeparation",    mData.mvSlotsSeparation);
	WriteColAttr(pInv,  "SlotColor",          mData.mSlotColor);
	WriteColAttr(pInv,  "SlotMouseOverColor", mData.mvStyle[eInvEl_Slots].mBacklitColor);
	WriteColAttr(pInv,  "SlotsGridColor",     mData.mSlotsGridColor);
	pInv->SetAttribute("SlotMouseOverImage",  "inventory/inventory_slot_hover.tga");
	pInv->SetAttribute("SlotsDrawGrid",       mData.mbSlotsDrawGrid ? "true" : "false");
	bool bSlotsFrameOn = (!mData.mbHasCustomBg) && (mData.mFrameStyle == eFrameStyle_VanillaVines || mData.mvStyle[eInvEl_Slots].mlOutlineWidth > 0);
	pInv->SetAttribute("SlotsDrawFrame",      bSlotsFrameOn ? "true" : "false");
	WriteVec2Attr(pInv, "SlotsFrameSize",     cVector2f(-1.0f, -1.0f));

	bool bUse9SliceForSides = (!mData.mbHasCustomBg) && (mData.mFrameStyle != eFrameStyle_Clean);
	WriteVec3Attr(pInv, "HealthFrameOffset",      (bUse9SliceForSides || mData.mvStyle[eInvEl_Health].mlOutlineWidth > 0) ? cVector3f(0, 0, 0) : cVector3f(-5000, -5000, 0));
	WriteVec3Attr(pInv, "SanityFrameOffset",      (bUse9SliceForSides || mData.mvStyle[eInvEl_Sanity].mlOutlineWidth > 0) ? cVector3f(0, 0, 0) : cVector3f(-5000, -5000, 0));
	WriteVec3Attr(pInv, "OilFrameOffset",         bUse9SliceForSides ? cVector3f(0, 0, 0) : cVector3f(-5000, -5000, 0));
	if(bUse9SliceForSides && bShiftTinder)
	{
		int pasteX = abs(tbOx) - tbOx;
		int pasteY = abs(tbOy) - tbOy;
		WriteVec2Attr(pInv, "TinderboxesFrameSize",   cVector2f((float)tbVisW, (float)tbVisH));
		WriteVec3Attr(pInv, "TinderboxesFrameOffset", cVector3f((float)pasteX, (float)pasteY, 0.0f));
	}
	else
	{
		WriteVec2Attr(pInv, "TinderboxesFrameSize",   cVector2f(-1.0f, -1.0f));
		WriteVec3Attr(pInv, "TinderboxesFrameOffset", bUse9SliceForSides ? cVector3f(0, 0, 0) : cVector3f(-5000, -5000, 0));
	}
	WriteVec3Attr(pInv, "JournalFrameOffset",     bUse9SliceForSides ? cVector3f(0, 0, 0) : cVector3f(-5000, -5000, 0));

	WriteVec3Attr(pInv, "ItemHeaderCenter",  mData.mvItemHeaderCenter);
	WriteVec3Attr(pInv, "ItemDescCenter",    mData.mvItemDescCenter);
	if(mData.mbHasCustomBg)
	{
		// Place 800x600 custom background (inventory_frame_generic_corner_lu.tga) at exact (0, 0, 0.3) behind all slots & icons!
		WriteVec2Attr(pInv, "ItemTextFrameSize",     cVector2f(0.0f, 0.0f));
		WriteVec2Attr(pInv, "ItemTextFrameHPadding", cVector2f(0.0f, 0.0f));
		WriteVec2Attr(pInv, "ItemTextFrameVPadding", cVector2f(0.0f, 0.0f));
		WriteVec3Attr(pInv, "ItemTextFrameOffset",   cVector3f(kVirtW - mData.mvItemHeaderCenter.x, kVirtH - mData.mvItemHeaderCenter.y, -0.7f));
	}
	else
	{
		WriteVec2Attr(pInv, "ItemTextFrameSize",     mData.mvItemTextFrameSize);
		WriteVec2Attr(pInv, "ItemTextFrameHPadding", cVector2f(4.0f, 4.0f));
		WriteVec2Attr(pInv, "ItemTextFrameVPadding", cVector2f(4.0f, 4.0f));
		WriteVec3Attr(pInv, "ItemTextFrameOffset",   (bUse9SliceForSides || mData.mvStyle[eInvEl_DescBox].mlOutlineWidth > 0) ? cVector3f(0, 0, 0) : cVector3f(-5000, -5000, 0));
	}
	char bufW[32]; snprintf(bufW, sizeof(bufW), "%.0f", mData.mfItemDescTextWidth);
	pInv->SetAttribute("ItemDescTextWidth", bufW);

	WriteVec2Attr(pInv, "FontSize_Header",      mData.mvFontHeader);
	WriteVec2Attr(pInv, "FontSize_Description", mData.mvFontDesc);
	WriteVec2Attr(pInv, "FontSize_Label",       mData.mvFontLabel);
	WriteVec2Attr(pInv, "FontSize_ItemCount",   mData.mvFontItemCount);
	WriteVec2Attr(pInv, "FontSize_Message",     mData.mvFontMessage);

	bool bOk = doc.SaveFile(cString::To8Char(asMenuCfgPath).c_str());
	if(bOk)
	{
		SaveDesignerStateFile();
		if(mbHasFC) BakeAllCustomVisualsToDisk();
		mbStylesModified = false;
	}
	return bOk;
}

//--------------------------------------------------------------------
// Auto-Scaling 9-Slice Frame Style Generator (Clean / Metal / Stone / Parchment)
//--------------------------------------------------------------------

void cProjectInventoryDesigner::BuildStyled9SlicePieceRgba(eFrameStyle aStyle, bool abIsCorner, int alIdx,
														   int alWidthPx, const cColor& aCol,
														   int& alOutW, int& alOutH, std::vector<unsigned char>& avOutRgba)
{
	if(aStyle == eFrameStyle_Clean)
	{
		int S = cMath::Max(6, alWidthPx + 4);
		alOutW = alOutH = S;
		avOutRgba.assign((size_t)S * (size_t)S * 4, 0);
		unsigned char r = FToByte(aCol.r), g = FToByte(aCol.g), b = FToByte(aCol.b), a = FToByte(aCol.a);
		if(alWidthPx <= 0 || a <= 2) return;
		int pad = 2;
		for(int y = 0; y < S; ++y)
		for(int x = 0; x < S; ++x)
		{
			bool bHit = false;
			if(abIsCorner)
			{
				int lx = (alIdx == 1 || alIdx == 2) ? (S - 1 - x) : x;
				int ly = (alIdx == 2 || alIdx == 3) ? (S - 1 - y) : y;
				bHit = (lx >= pad && ly >= pad && (lx < pad + alWidthPx || ly < pad + alWidthPx));
			}
			else
			{
				int dist = (alIdx == 0) ? y : ((alIdx == 1) ? (S - 1 - x) : ((alIdx == 2) ? (S - 1 - y) : x));
				bHit = (dist >= pad && dist < pad + alWidthPx);
			}
			if(bHit)
			{
				size_t i = ((size_t)y * (size_t)S + (size_t)x) * 4;
				avOutRgba[i + 0] = r; avOutRgba[i + 1] = g; avOutRgba[i + 2] = b; avOutRgba[i + 3] = a;
			}
		}
		return;
	}

	// Rich textured 9-slice styles: Metal, Stone, Parchment (auto-scales to ANY grid size!)
	int thick = cMath::Clamp(alWidthPx + 6, 8, 16);
	int C = thick + 4; // corner square (12..20 px)
	int B = 32;        // tileable border strip length
	if(abIsCorner) { alOutW = C; alOutH = C; }
	else if(alIdx == 0 || alIdx == 2) { alOutW = B; alOutH = C; }
	else { alOutW = C; alOutH = B; }

	avOutRgba.assign((size_t)alOutW * (size_t)alOutH * 4, 0);
	int pad = 2;

	// Blend material base color subtly with user's Outline Color tint (35% tint influence!)
	float tr = 0.65f + aCol.r * 0.45f;
	float tg = 0.65f + aCol.g * 0.45f;
	float tb = 0.65f + aCol.b * 0.45f;

	for(int y = 0; y < alOutH; ++y)
	for(int x = 0; x < alOutW; ++x)
	{
		// Distance from outer edge into the frame band (0..thick-1) & along-edge coordinate
		int dOuter = 0;
		int along = 0;
		bool inBand = false;
		bool isCornerZone = abIsCorner;

		if(abIsCorner)
		{
			int lx = (alIdx == 1 || alIdx == 2) ? (alOutW - 1 - x) : x;
			int ly = (alIdx == 2 || alIdx == 3) ? (alOutH - 1 - y) : y;
			int dx = lx - pad;
			int dy = ly - pad;
			if(dx >= 0 && dy >= 0 && (dx < thick || dy < thick))
			{
				inBand = true;
				dOuter = cMath::Min(dx, dy);
				along = cMath::Max(dx, dy);
			}
		}
		else
		{
			int dist = (alIdx == 0) ? y : ((alIdx == 1) ? (alOutW - 1 - x) : ((alIdx == 2) ? (alOutH - 1 - y) : x));
			along = (alIdx == 0 || alIdx == 2) ? x : y;
			if(dist >= pad && dist < pad + thick)
			{
				inBand = true;
				dOuter = dist - pad;
			}
		}

		if(!inBand) continue;

		float u = (float)dOuter / (float)cMath::Max(1, thick - 1); // 0 outer rim -> 1 inner rim
		float n1 = Hash2D(x, y, (int)aStyle * 31 + alIdx);
		float n2 = Hash2D(x / 2, y / 2, (int)aStyle * 97);
		float r = 0.5f, g = 0.5f, b = 0.5f, a = 1.0f;

		if(aStyle == eFrameStyle_Metal)
		{
			// Brushed riveted steel plate: bright bevel specular + dark grooves + corner bolt!
			float bevel = sinf(u * 3.14159f);
			float brush = (Hash2D(along, dOuter / 2, 17) - 0.5f) * 0.14f;
			float v = 0.22f + 0.36f * bevel + brush;
			if(dOuter == 0 || dOuter == thick - 1) v = 0.08f;
			else if(dOuter == 1) v += 0.24f; // crisp top bevel highlight
			else if(dOuter == thick - 2) v *= 0.65f;

			// Corner machined rivet stud
			if(isCornerZone)
			{
				int lx = (alIdx == 1 || alIdx == 2) ? (alOutW - 1 - x) : x;
				int ly = (alIdx == 2 || alIdx == 3) ? (alOutH - 1 - y) : y;
				float rx = (float)lx - (float)(pad + thick / 2);
				float ry = (float)ly - (float)(pad + thick / 2);
				float rd = sqrtf(rx * rx + ry * ry);
				if(rd < 2.2f) v = 0.78f - rd * 0.16f;
				else if(rd < 3.1f) v = 0.10f;
			}
			else if((along % 16) == 8 && abs(dOuter - thick / 2) <= 1)
			{
				v = 0.68f; // periodic border bolt
			}
			r = v * 0.92f * tr; g = v * 0.96f * tg; b = v * 1.04f * tb;
		}
		else if(aStyle == eFrameStyle_Stone)
		{
			// Chiseled dungeon masonry blocks with mortar joints & pitted granite grain!
			float chiseled = (dOuter <= 1) ? 0.68f : ((dOuter >= thick - 2) ? 0.24f : (0.44f + (n2 - 0.5f) * 0.22f + (n1 - 0.5f) * 0.12f));
			// Mortar seam every 16px along border
			if(!isCornerZone && (along % 16) == 0) chiseled *= 0.42f;
			if(!isCornerZone && (along % 16) == 1) chiseled *= 1.18f;
			// Rough chipped outer pixel edge
			if(dOuter == 0 && n1 > 0.76f) a = 0.35f;
			r = chiseled * 0.96f * tr; g = chiseled * 0.94f * tg; b = chiseled * 0.88f * tb;
		}
		else if(aStyle == eFrameStyle_Parchment)
		{
			// Warm deckled antique parchment border with dark leather stitching & corner brass dot
			float paper = 0.68f + (n2 - 0.5f) * 0.16f + (n1 - 0.5f) * 0.08f;
			// Darken outer burned/aged edge
			float edgeBurn = 1.0f - powf(fabsf(u - 0.5f) * 2.0f, 2.2f) * 0.42f;
			paper *= edgeBurn;
			// Subtle stitched dashed seam down the center
			if(abs(dOuter - thick / 2) == 0 && ((along / 3) % 2) == 0) paper *= 0.45f;
			// Organic deckled torn outer edge
			if(dOuter == 0 && n1 > 0.55f) a = 0.0f;
			if(isCornerZone)
			{
				int lx = (alIdx == 1 || alIdx == 2) ? (alOutW - 1 - x) : x;
				int ly = (alIdx == 2 || alIdx == 3) ? (alOutH - 1 - y) : y;
				float rx = (float)lx - (float)(pad + thick / 2);
				float ry = (float)ly - (float)(pad + thick / 2);
				if(sqrtf(rx * rx + ry * ry) < 2.2f) { r = 0.86f; g = 0.68f; b = 0.32f; } // brass clasp dot
				else { r = paper * 1.02f * tr; g = paper * 0.90f * tg; b = paper * 0.68f * tb; }
			}
			else
			{
				r = paper * 1.02f * tr; g = paper * 0.90f * tg; b = paper * 0.68f * tb;
			}
		}

		size_t i = ((size_t)y * (size_t)alOutW + (size_t)x) * 4;
		avOutRgba[i + 0] = FToByte(r);
		avOutRgba[i + 1] = FToByte(g);
		avOutRgba[i + 2] = FToByte(b);
		avOutRgba[i + 3] = FToByte(a * aCol.a);
	}
}

bool cProjectInventoryDesigner::GenerateStyled9SliceSetToDisk(const tWString& asInvDir, const char* asSetName,
															  eFrameStyle aStyle, int alWidthPx, const cColor& aCol)
{
	static const char* kCorners[4] = { "corner_lu", "corner_ru", "corner_rd", "corner_ld" };
	static const char* kBorders[4] = { "border_u", "border_r", "border_d", "border_l" };
	bool bOk = true;
	for(int i = 0; i < 4; ++i)
	{
		int w = 0, h = 0; std::vector<unsigned char> px;
		BuildStyled9SlicePieceRgba(aStyle, true, i, alWidthPx, aCol, w, h, px);
		tWString fn = _W("inventory_frame_") + cString::To16Char(asSetName) + _W("_") + cString::To16Char(kCorners[i]) + _W(".tga");
		bOk = bOk && SaveRgbaToTga(asInvDir + fn, w, h, px);
	}
	for(int i = 0; i < 4; ++i)
	{
		int w = 0, h = 0; std::vector<unsigned char> px;
		BuildStyled9SlicePieceRgba(aStyle, false, i, alWidthPx, aCol, w, h, px);
		tWString fn = _W("inventory_frame_") + cString::To16Char(asSetName) + _W("_") + cString::To16Char(kBorders[i]) + _W(".tga");
		bOk = bOk && SaveRgbaToTga(asInvDir + fn, w, h, px);
	}
	return bOk;
}

void cProjectInventoryDesigner::RemoveCustomFrameOverrides(const tWString& asInvDir)
{
	static const wchar_t* kFSets[3] = { L"generic", L"health", L"sanity" };
	static const wchar_t* kFC[4] = { L"corner_lu", L"corner_ru", L"corner_rd", L"corner_ld" };
	static const wchar_t* kFB[4] = { L"border_u", L"border_r", L"border_d", L"border_l" };
	for(int s = 0; s < 3; ++s)
	for(int i = 0; i < 4; ++i)
	{
		tWString pC = asInvDir + _W("inventory_frame_") + tWString(kFSets[s]) + _W("_") + tWString(kFC[i]) + _W(".tga");
		tWString pB = asInvDir + _W("inventory_frame_") + tWString(kFSets[s]) + _W("_") + tWString(kFB[i]) + _W(".tga");
		if(cPlatform::FileExists(pC)) cPlatform::RemoveFile(pC);
		if(cPlatform::FileExists(pB)) cPlatform::RemoveFile(pB);
	}
}

cGuiGfxElement* cProjectInventoryDesigner::CreateGfxFromRgba(const std::vector<unsigned char>& avRgba, int alW, int alH)
{
	if(alW <= 0 || alH <= 0 || mpEditor == NULL || mpSet == NULL) return NULL;
	cBitmap* pBmp = hplNew(cBitmap, ());
	pBmp->CreateData(cVector3l(alW, alH, 1), ePixelFormat_RGBA, 0, 0);
	pBmp->GetData(0, 0)->SetData(&avRgba[0], alW * alH * 4);

	iLowLevelGraphics* pLLG = mpEditor->GetEngine()->GetGraphics()->GetLowLevel();
	iTexture* pTex = pLLG ? pLLG->CreateTexture("fc_inv_9sl", eTextureType_2D, eTextureUsage_Normal) : NULL;
	if(pTex && pTex->CreateFromBitmap(pBmp))
	{
		pTex->SetWrapSTR(eTextureWrap_ClampToEdge);
		hplDelete(pBmp);
		return mpSet->GetGui()->CreateGfxTexture(pTex, true, eGuiMaterial_Alpha);
	}
	if(pTex) hplDelete(pTex);
	hplDelete(pBmp);
	return NULL;
}

void cProjectInventoryDesigner::RebuildLiveFramePreviewTextures()
{
	if(mpSet == NULL || mpSet->GetGui() == NULL) return;
	cGui* pGui = mpSet->GetGui();
	auto Kill = [pGui](cGuiGfxElement*& p) { if(p) { pGui->DestroyGfx(p); p = NULL; } };
	for(int i = 0; i < 4; ++i)
	{
		Kill(mpFrameGenC[i]); Kill(mpFrameGenB[i]);
		Kill(mpFrameHealthC[i]); Kill(mpFrameHealthB[i]);
		Kill(mpFrameSanityC[i]); Kill(mpFrameSanityB[i]);
	}

	if(mData.mFrameStyle == eFrameStyle_Clean) return;

	if(mData.mFrameStyle == eFrameStyle_VanillaVines)
	{
		// Load real vanilla Amnesia vine/twig frames directly from <GameDir>/graphics/inventory/!
		static const char* kC[4] = { "corner_lu", "corner_ru", "corner_rd", "corner_ld" };
		static const char* kB[4] = { "border_u", "border_r", "border_d", "border_l" };
		tWString sGameDir = cString::AddSlashAtEndW(cString::ReplaceCharToW(mpEditor->GetWorkingDir(), _W("\\"), _W("/")));
		auto LoadVanilla = [&](const tString& fn) -> cGuiGfxElement*
		{
			tWString p = sGameDir + _W("graphics/inventory/") + cString::To16Char(fn);
			if(!cPlatform::FileExists(p)) return NULL;
			int w = 0, h = 0; std::vector<unsigned char> rgba;
			if(!LoadImageAsRgba(p, w, h, rgba)) return NULL;
			return CreateGfxFromRgba(rgba, w, h);
		};
		for(int i = 0; i < 4; ++i)
		{
			mpFrameGenC[i]    = LoadVanilla(tString("inventory_frame_generic_") + kC[i] + ".tga");
			mpFrameGenB[i]    = LoadVanilla(tString("inventory_frame_generic_") + kB[i] + ".tga");
			mpFrameHealthC[i] = LoadVanilla(tString("inventory_frame_health_")  + kC[i] + ".tga");
			mpFrameHealthB[i] = LoadVanilla(tString("inventory_frame_health_")  + kB[i] + ".tga");
			mpFrameSanityC[i] = LoadVanilla(tString("inventory_frame_sanity_")  + kC[i] + ".tga");
			mpFrameSanityB[i] = LoadVanilla(tString("inventory_frame_sanity_")  + kB[i] + ".tga");
		}
		return;
	}

	// Build live Metal / Stone / Parchment 9-slice textures in RAM for instant real-time preview!
	for(int i = 0; i < 4; ++i)
	{
		int w = 0, h = 0; std::vector<unsigned char> px;
		BuildStyled9SlicePieceRgba(mData.mFrameStyle, true,  i, mData.mvStyle[eInvEl_Slots].mlOutlineWidth,  mData.mvStyle[eInvEl_Slots].mOutlineColor,  w, h, px);
		mpFrameGenC[i] = CreateGfxFromRgba(px, w, h);
		BuildStyled9SlicePieceRgba(mData.mFrameStyle, false, i, mData.mvStyle[eInvEl_Slots].mlOutlineWidth,  mData.mvStyle[eInvEl_Slots].mOutlineColor,  w, h, px);
		mpFrameGenB[i] = CreateGfxFromRgba(px, w, h);

		BuildStyled9SlicePieceRgba(mData.mFrameStyle, true,  i, mData.mvStyle[eInvEl_Health].mlOutlineWidth, mData.mvStyle[eInvEl_Health].mOutlineColor, w, h, px);
		mpFrameHealthC[i] = CreateGfxFromRgba(px, w, h);
		BuildStyled9SlicePieceRgba(mData.mFrameStyle, false, i, mData.mvStyle[eInvEl_Health].mlOutlineWidth, mData.mvStyle[eInvEl_Health].mOutlineColor, w, h, px);
		mpFrameHealthB[i] = CreateGfxFromRgba(px, w, h);

		BuildStyled9SlicePieceRgba(mData.mFrameStyle, true,  i, mData.mvStyle[eInvEl_Sanity].mlOutlineWidth, mData.mvStyle[eInvEl_Sanity].mOutlineColor, w, h, px);
		mpFrameSanityC[i] = CreateGfxFromRgba(px, w, h);
		BuildStyled9SlicePieceRgba(mData.mFrameStyle, false, i, mData.mvStyle[eInvEl_Sanity].mlOutlineWidth, mData.mvStyle[eInvEl_Sanity].mOutlineColor, w, h, px);
		mpFrameSanityB[i] = CreateGfxFromRgba(px, w, h);
	}
}

//--------------------------------------------------------------------
// Image Decoding (.tga/.dds/.png/.bmp), TGA Writing & 2000s Icon Pack
//--------------------------------------------------------------------

tWString cProjectInventoryDesigner::LocateBundledIconPackDir(const char* asPackSlug) const
{
	tString sBinDir;
#ifdef WIN32
	char sExePath[MAX_PATH];
	DWORD lLen = GetModuleFileNameA(NULL, sExePath, MAX_PATH);
	if(lLen > 0 && lLen < MAX_PATH)
	{
		sExePath[lLen] = '\0';
		tString sFull(sExePath);
		size_t lSep = sFull.find_last_of("/\\");
		if(lSep != tString::npos) sBinDir = sFull.substr(0, lSep + 1);
	}
#else
	char sExePath[PATH_MAX];
	ssize_t lLen = readlink("/proc/self/exe", sExePath, sizeof(sExePath) - 1);
	if(lLen > 0)
	{
		sExePath[lLen] = '\0';
		tString sFull(sExePath);
		size_t lSep = sFull.find_last_of("/\\");
		if(lSep != tString::npos) sBinDir = sFull.substr(0, lSep + 1);
	}
#endif
	tString sRel = tString("inventory_icons/") + asPackSlug;
	static const char* kPrefixes[] = { "assets/", "../assets/", "../../assets/" };
	if(!sBinDir.empty())
	{
		for(int i = 0; i < 3; ++i)
		{
			tWString sCand = cString::To16Char(sBinDir + kPrefixes[i] + sRel);
			if(cPlatform::FolderExists(sCand)) return cString::AddSlashAtEndW(sCand);
		}
	}
	return _W("");
}

bool cProjectInventoryDesigner::Install2000sIconsForTarget(eInvElement aTargetEl)
{
	if(!mbHasFC || mProject.msRootDir.empty()) return false;
	tWString sPackDir = LocateBundledIconPackDir("modern_2005");
	if(sPackDir.empty()) return false;

	tWString sInvDir = cString::AddSlashAtEndW(cString::ReplaceCharToW(mProject.msRootDir, _W("\\"), _W("/"))) + _W("graphics/inventory/");
	tWString sSrcDir = sInvDir + _W("_designer_src/");
	CreateDirRecursiveLocal(sSrcDir);

	auto InstallFile = [&](const tWString& fn, bool bCleanCache)
	{
		if(!cPlatform::FileExists(sPackDir + fn)) return;
		CopyBinaryFileLocal(sPackDir + fn, sInvDir + fn);
		if(bCleanCache) CopyBinaryFileLocal(sPackDir + fn, sSrcDir + fn);
	};

	bool bAll = !IsSideElement(aTargetEl);
	if(bAll || aTargetEl == eInvEl_Health)
	{
		for(int i = 0; i < 4; ++i)
		{
			InstallFile(_W("inventory_health_") + tWString(kStageSuffixes[i]) + _W(".tga"), true);
			InstallFile(_W("inventory_health_glow_") + tWString(kStageSuffixes[i]) + _W(".tga"), false);
		}
		mData.mvStyle[eInvEl_Health].mbHasCustomIcon = true;
	}
	if(bAll || aTargetEl == eInvEl_Sanity)
	{
		for(int i = 0; i < 4; ++i)
		{
			InstallFile(_W("inventory_sanity_") + tWString(kStageSuffixes[i]) + _W(".tga"), true);
			InstallFile(_W("inventory_sanity_glow_") + tWString(kStageSuffixes[i]) + _W(".tga"), false);
		}
		mData.mvStyle[eInvEl_Sanity].mbHasCustomIcon = true;
	}
	if(bAll || aTargetEl == eInvEl_Oil)
	{
		InstallFile(_W("inventory_oil_bg.tga"), true);
		InstallFile(_W("inventory_oil_fg.tga"), true);
		InstallFile(_W("inventory_oil_liquid.tga"), false);
		InstallFile(_W("inventory_oil_bubble_1.tga"), false);
		InstallFile(_W("inventory_oil_bubble_2.tga"), false);
		InstallFile(_W("inventory_oil_bubble_3.tga"), false);
		mData.mvStyle[eInvEl_Oil].mbHasCustomIcon = true;
	}
	if(bAll || aTargetEl == eInvEl_Journal)
	{
		InstallFile(_W("inventory_journal.tga"), true);
		InstallFile(_W("inventory_journal_mouse_over.tga"), false);
		mData.mvStyle[eInvEl_Journal].mbHasCustomIcon = true;
	}
	if(bAll || aTargetEl == eInvEl_Tinderboxes)
	{
		InstallFile(_W("inventory_tinderboxes.tga"), true);
		mData.mvStyle[eInvEl_Tinderboxes].mbHasCustomIcon = true;
	}

	ReloadPreviewTextures();
	NotifyDirty();
	return true;
}

bool cProjectInventoryDesigner::LoadImageAsRgba(const tWString& asSrcPath, int& alOutW, int& alOutH, std::vector<unsigned char>& avOutRgba)
{
	alOutW = alOutH = 0;
	avOutRgba.clear();
	if(!cPlatform::FileExists(asSrcPath) || mpEditor == NULL || mpEditor->GetEngine() == NULL)
		return false;

	cBitmap* pBmp = mpEditor->GetEngine()->GetResources()->GetBitmapLoaderHandler()->LoadBitmap(asSrcPath, eBitmapLoadFlag_ForceNoCompression);
	if(pBmp == NULL) return false;
	cBitmapData* pDat = pBmp->GetData(0, 0);
	if(pDat == NULL || pDat->mpData == NULL || pBmp->IsCompressed())
	{
		hplDelete(pBmp);
		return false;
	}

	alOutW = pBmp->GetWidth();
	alOutH = pBmp->GetHeight();
	ePixelFormat fmt = pBmp->GetPixelFormat();
	int bpp = (int)pBmp->GetBytesPerPixel();
	avOutRgba.assign((size_t)alOutW * (size_t)alOutH * 4, 255);

	for(int i = 0; i < alOutW * alOutH; ++i)
	{
		const unsigned char* s = pDat->mpData + (size_t)i * (size_t)bpp;
		unsigned char r = 255, g = 255, b = 255, a = 255;
		if(fmt == ePixelFormat_RGBA && bpp >= 4)                { r = s[0]; g = s[1]; b = s[2]; a = s[3]; }
		else if(fmt == ePixelFormat_BGRA && bpp >= 4)           { b = s[0]; g = s[1]; r = s[2]; a = s[3]; }
		else if(fmt == ePixelFormat_RGB && bpp >= 3)            { r = s[0]; g = s[1]; b = s[2]; a = 255; }
		else if(fmt == ePixelFormat_BGR && bpp >= 3)            { b = s[0]; g = s[1]; r = s[2]; a = 255; }
		else if(fmt == ePixelFormat_LuminanceAlpha && bpp >= 2) { r = g = b = s[0]; a = s[1]; }
		else if(bpp >= 1)                                       { r = g = b = s[0]; a = 255; }
		avOutRgba[i * 4 + 0] = r; avOutRgba[i * 4 + 1] = g; avOutRgba[i * 4 + 2] = b; avOutRgba[i * 4 + 3] = a;
	}

	hplDelete(pBmp);
	return true;
}

bool cProjectInventoryDesigner::SaveRgbaToTga(const tWString& asOutPath, int alW, int alH, const std::vector<unsigned char>& avRgba)
{
	if(alW <= 0 || alH <= 0 || (int)avRgba.size() < alW * alH * 4) return false;
	FILE* fp = cPlatform::OpenFile(asOutPath, _W("wb"));
	if(fp == NULL) return false;

	unsigned char hdr[18];
	memset(hdr, 0, sizeof(hdr));
	hdr[2]  = 2;
	hdr[12] = (unsigned char)(alW & 0xFF);
	hdr[13] = (unsigned char)((alW >> 8) & 0xFF);
	hdr[14] = (unsigned char)(alH & 0xFF);
	hdr[15] = (unsigned char)((alH >> 8) & 0xFF);
	hdr[16] = 32;
	hdr[17] = 0x28;
	fwrite(hdr, 1, 18, fp);

	std::vector<unsigned char> vBgra((size_t)alW * (size_t)alH * 4);
	for(int i = 0; i < alW * alH; ++i)
	{
		vBgra[i * 4 + 0] = avRgba[i * 4 + 2];
		vBgra[i * 4 + 1] = avRgba[i * 4 + 1];
		vBgra[i * 4 + 2] = avRgba[i * 4 + 0];
		vBgra[i * 4 + 3] = avRgba[i * 4 + 3];
	}
	fwrite(&vBgra[0], 1, vBgra.size(), fp);
	fclose(fp);
	return true;
}

void cProjectInventoryDesigner::ResizeRgbaFit(const std::vector<unsigned char>& avSrc, int alSW, int alSH,
											  int alDW, int alDH, int alPad, std::vector<unsigned char>& avDst)
{
	avDst.assign((size_t)alDW * (size_t)alDH * 4, 0);
	if(alSW <= 0 || alSH <= 0 || alDW <= 0 || alDH <= 0) return;

	float availW = (float)cMath::Max(1, alDW - alPad * 2);
	float availH = (float)cMath::Max(1, alDH - alPad * 2);
	float scale = cMath::Min(availW / (float)alSW, availH / (float)alSH);
	int nw = cMath::Max(1, (int)floorf((float)alSW * scale + 0.5f));
	int nh = cMath::Max(1, (int)floorf((float)alSH * scale + 0.5f));
	int ox = (alDW - nw) / 2;
	int oy = (alDH - nh) / 2;

	for(int y = 0; y < nh; ++y)
	{
		float fy = ((float)y + 0.5f) * ((float)alSH / (float)nh) - 0.5f;
		int y0 = cMath::Clamp((int)floorf(fy), 0, alSH - 1);
		int y1 = cMath::Clamp(y0 + 1, 0, alSH - 1);
		float ty = cMath::Clamp(fy - (float)y0, 0.0f, 1.0f);

		for(int x = 0; x < nw; ++x)
		{
			float fx = ((float)x + 0.5f) * ((float)alSW / (float)nw) - 0.5f;
			int x0 = cMath::Clamp((int)floorf(fx), 0, alSW - 1);
			int x1 = cMath::Clamp(x0 + 1, 0, alSW - 1);
			float tx = cMath::Clamp(fx - (float)x0, 0.0f, 1.0f);

			const unsigned char* p00 = &avSrc[((size_t)y0 * (size_t)alSW + (size_t)x0) * 4];
			const unsigned char* p10 = &avSrc[((size_t)y0 * (size_t)alSW + (size_t)x1) * 4];
			const unsigned char* p01 = &avSrc[((size_t)y1 * (size_t)alSW + (size_t)x0) * 4];
			const unsigned char* p11 = &avSrc[((size_t)y1 * (size_t)alSW + (size_t)x1) * 4];

			unsigned char* dst = &avDst[((size_t)(oy + y) * (size_t)alDW + (size_t)(ox + x)) * 4];
			for(int c = 0; c < 4; ++c)
			{
				float v0 = p00[c] * (1.0f - tx) + p10[c] * tx;
				float v1 = p01[c] * (1.0f - tx) + p11[c] * tx;
				dst[c] = (unsigned char)cMath::Clamp((int)(v0 * (1.0f - ty) + v1 * ty + 0.5f), 0, 255);
			}
		}
	}
}

void cProjectInventoryDesigner::BakeOutlineOnRgba(std::vector<unsigned char>& avRgba, int alW, int alH,
												  int alWidthPx, const cColor& aCol)
{
	if(alWidthPx <= 0 || alW <= 2 || alH <= 2 || aCol.a <= 0.01f) return;
	for(int y = 0; y < alH; ++y)
	for(int x = 0; x < alW; ++x)
	{
		if(!(x < alWidthPx || x >= alW - alWidthPx || y < alWidthPx || y >= alH - alWidthPx)) continue;
		size_t idx = ((size_t)y * (size_t)alW + (size_t)x) * 4;
		float dr = avRgba[idx] / 255.0f, dg = avRgba[idx + 1] / 255.0f, db = avRgba[idx + 2] / 255.0f, da = avRgba[idx + 3] / 255.0f;
		float sa = aCol.a;
		float outA = sa + da * (1.0f - sa);
		if(outA > 0.001f)
		{
			avRgba[idx + 0] = FToByte((aCol.r * sa + dr * da * (1.0f - sa)) / outA);
			avRgba[idx + 1] = FToByte((aCol.g * sa + dg * da * (1.0f - sa)) / outA);
			avRgba[idx + 2] = FToByte((aCol.b * sa + db * da * (1.0f - sa)) / outA);
			avRgba[idx + 3] = FToByte(outA);
		}
	}
}

void cProjectInventoryDesigner::BakeBacklitHaloBehindRgba(std::vector<unsigned char>& avRgba, int alW, int alH,
														  const cColor& aCol, float afStrength)
{
	if(afStrength <= 0.01f || aCol.a <= 0.01f) return;
	float cx = (float)alW * 0.5f, cy = (float)alH * 0.5f;
	float rx = (float)alW * 0.48f, ry = (float)alH * 0.48f;
	for(int y = 0; y < alH; ++y)
	for(int x = 0; x < alW; ++x)
	{
		float dx = ((float)x + 0.5f - cx) / rx, dy = ((float)y + 0.5f - cy) / ry;
		float dist = sqrtf(dx * dx + dy * dy);
		if(dist >= 1.0f) continue;
		float ga = powf(1.0f - dist, 2.0f) * aCol.a * afStrength;
		if(ga <= 0.002f) continue;
		size_t idx = ((size_t)y * (size_t)alW + (size_t)x) * 4;
		float fgR = avRgba[idx] / 255.0f, fgG = avRgba[idx + 1] / 255.0f, fgB = avRgba[idx + 2] / 255.0f, fgA = avRgba[idx + 3] / 255.0f;
		float outA = fgA + ga * (1.0f - fgA);
		if(outA > 0.001f)
		{
			avRgba[idx + 0] = FToByte((fgR * fgA + aCol.r * ga * (1.0f - fgA)) / outA);
			avRgba[idx + 1] = FToByte((fgG * fgA + aCol.g * ga * (1.0f - fgA)) / outA);
			avRgba[idx + 2] = FToByte((fgB * fgA + aCol.b * ga * (1.0f - fgA)) / outA);
			avRgba[idx + 3] = FToByte(outA);
		}
	}
}

bool cProjectInventoryDesigner::GenerateRadialGlowTga(const tWString& asOutPath, int alSize, const cColor& aCol, float afPeakAlpha)
{
	std::vector<unsigned char> px((size_t)alSize * (size_t)alSize * 4, 0);
	float c = (float)(alSize - 1) * 0.5f, rad = (float)alSize * 0.48f;
	unsigned char r = FToByte(aCol.r), g = FToByte(aCol.g), b = FToByte(aCol.b);
	for(int y = 0; y < alSize; ++y)
	for(int x = 0; x < alSize; ++x)
	{
		float d = sqrtf(((float)x - c) * ((float)x - c) + ((float)y - c) * ((float)y - c)) / rad;
		if(d < 1.0f)
		{
			size_t i = ((size_t)y * (size_t)alSize + (size_t)x) * 4;
			px[i + 0] = r; px[i + 1] = g; px[i + 2] = b; px[i + 3] = FToByte(powf(1.0f - d, 2.0f) * aCol.a * afPeakAlpha);
		}
	}
	return SaveRgbaToTga(asOutPath, alSize, alSize, px);
}

bool cProjectInventoryDesigner::GenerateSlotHoverTga(const tWString& asOutPath, const cColor& aBacklitCol, int alOutlineW)
{
	const int S = 64;
	std::vector<unsigned char> px((size_t)S * (size_t)S * 4, 0);
	int bw = cMath::Clamp(alOutlineW, 1, 6);
	float c = (float)(S - 1) * 0.5f;
	for(int y = 0; y < S; ++y)
	for(int x = 0; x < S; ++x)
	{
		float dx = ((float)x - c) / c, dy = ((float)y - c) / c;
		float glow = cMath::Clamp(1.0f - sqrtf(dx * dx + dy * dy) * 0.72f, 0.0f, 1.0f) * 0.42f;
		bool bRim = (x < bw || x >= S - bw || y < bw || y >= S - bw);
		size_t i = ((size_t)y * (size_t)S + (size_t)x) * 4;
		px[i + 0] = 255; px[i + 1] = 255; px[i + 2] = 255; px[i + 3] = FToByte(bRim ? 0.92f : glow);
	}
	(void)aBacklitCol;
	return SaveRgbaToTga(asOutPath, S, S, px);
}

bool cProjectInventoryDesigner::BakeAllCustomVisualsToDisk()
{
	if(!mbHasFC || mProject.msRootDir.empty()) return false;
	tWString sFcRoot = cString::AddSlashAtEndW(cString::ReplaceCharToW(mProject.msRootDir, _W("\\"), _W("/")));
	tWString sInvDir = sFcRoot + _W("graphics/inventory/");
	tWString sSrcDir = sInvDir + _W("_designer_src/");
	tWString sGameDir = cString::AddSlashAtEndW(cString::ReplaceCharToW(mpEditor->GetWorkingDir(), _W("\\"), _W("/")));
	CreateDirRecursiveLocal(sSrcDir);

	// 1. Frame 9-slice generation + optional 800x600 Custom Background!
	if(mData.mbHasCustomBg)
	{
		// Write custom 800x600 background into inventory_frame_generic_corner_lu.tga (anchored to 0,0,0.3 by ItemTextFrameOffset!)
		tWString sBgSrc = sSrcDir + _W("inventory_custom_bg.tga");
		int bw = 0, bh = 0; std::vector<unsigned char> vBg;
		if(LoadImageAsRgba(sBgSrc, bw, bh, vBg))
		{
			std::vector<unsigned char> vCanvas;
			ResizeRgbaFit(vBg, bw, bh, 800, 600, 0, vCanvas);
			// Also composite Slots Grid & Description Box outlines cleanly onto the 800x600 backdrop if OutlineWidth > 0!
			auto DrawRectOnBg = [&](int rx, int ry, int rw, int rh, int thick, const cColor& col)
			{
				if(thick <= 0 || col.a <= 0.01f) return;
				for(int y = cMath::Max(0, ry - thick); y < cMath::Min(600, ry + rh + thick); ++y)
				for(int x = cMath::Max(0, rx - thick); x < cMath::Min(800, rx + rw + thick); ++x)
				{
					if(x >= rx && x < rx + rw && y >= ry && y < ry + rh) continue;
					size_t i = ((size_t)y * 800u + (size_t)x) * 4u;
					float da = vCanvas[i + 3] / 255.0f, sa = col.a, outA = sa + da * (1.0f - sa);
					if(outA > 0.001f)
					{
						vCanvas[i + 0] = FToByte((col.r * sa + (vCanvas[i + 0] / 255.0f) * da * (1.0f - sa)) / outA);
						vCanvas[i + 1] = FToByte((col.g * sa + (vCanvas[i + 1] / 255.0f) * da * (1.0f - sa)) / outA);
						vCanvas[i + 2] = FToByte((col.b * sa + (vCanvas[i + 2] / 255.0f) * da * (1.0f - sa)) / outA);
						vCanvas[i + 3] = FToByte(outA);
					}
				}
			};
			cVector2f sp, ss;
			GetElementVirtualRect(eInvEl_Slots, sp, ss);
			DrawRectOnBg((int)sp.x - 4, (int)sp.y - 4, (int)ss.x + 8, (int)ss.y + 8,
						 mData.mvStyle[eInvEl_Slots].mlOutlineWidth, mData.mvStyle[eInvEl_Slots].mOutlineColor);
			GetElementVirtualRect(eInvEl_DescBox, sp, ss);
			DrawRectOnBg((int)sp.x, (int)sp.y, (int)ss.x, (int)ss.y,
						 mData.mvStyle[eInvEl_DescBox].mlOutlineWidth, mData.mvStyle[eInvEl_DescBox].mOutlineColor);
			SaveRgbaToTga(sInvDir + _W("inventory_frame_generic_corner_lu.tga"), 800, 600, vCanvas);
		}
		// Other 7 generic frame pieces become 1x1 transparent pixels so only corner_lu draws the full 800x600 BG!
		std::vector<unsigned char> vEmpty(4, 0);
		static const wchar_t* kRestGen[7] = {
			L"inventory_frame_generic_corner_ru.tga", L"inventory_frame_generic_corner_rd.tga", L"inventory_frame_generic_corner_ld.tga",
			L"inventory_frame_generic_border_u.tga",  L"inventory_frame_generic_border_r.tga",
			L"inventory_frame_generic_border_d.tga",  L"inventory_frame_generic_border_l.tga"
		};
		for(int k = 0; k < 7; ++k) SaveRgbaToTga(sInvDir + tWString(kRestGen[k]), 1, 1, vEmpty);

		eFrameStyle sideStyle = (mData.mFrameStyle == eFrameStyle_VanillaVines) ? eFrameStyle_Clean : mData.mFrameStyle;
		GenerateStyled9SliceSetToDisk(sInvDir, "health", sideStyle, mData.mvStyle[eInvEl_Health].mlOutlineWidth, mData.mvStyle[eInvEl_Health].mOutlineColor);
		GenerateStyled9SliceSetToDisk(sInvDir, "sanity", sideStyle, mData.mvStyle[eInvEl_Sanity].mlOutlineWidth, mData.mvStyle[eInvEl_Sanity].mOutlineColor);
	}
	else if(mData.mFrameStyle == eFrameStyle_VanillaVines)
	{
		RemoveCustomFrameOverrides(sInvDir);
	}
	else
	{
		int genW = (mData.mvStyle[eInvEl_Slots].mlOutlineWidth > 0) ? mData.mvStyle[eInvEl_Slots].mlOutlineWidth : mData.mvStyle[eInvEl_DescBox].mlOutlineWidth;
		cColor genCol = (mData.mvStyle[eInvEl_Slots].mlOutlineWidth > 0) ? mData.mvStyle[eInvEl_Slots].mOutlineColor : mData.mvStyle[eInvEl_DescBox].mOutlineColor;
		GenerateStyled9SliceSetToDisk(sInvDir, "generic", mData.mFrameStyle, genW, genCol);
		GenerateStyled9SliceSetToDisk(sInvDir, "health",  mData.mFrameStyle, mData.mvStyle[eInvEl_Health].mlOutlineWidth, mData.mvStyle[eInvEl_Health].mOutlineColor);
		GenerateStyled9SliceSetToDisk(sInvDir, "sanity",  mData.mFrameStyle, mData.mvStyle[eInvEl_Sanity].mlOutlineWidth, mData.mvStyle[eInvEl_Sanity].mOutlineColor);
	}

	// 2. Backlit hover & pulse glows
	GenerateSlotHoverTga(sInvDir + _W("inventory_slot_hover.tga"),
						 mData.mvStyle[eInvEl_Slots].mBacklitColor, mData.mvStyle[eInvEl_Slots].mlOutlineWidth);
	GenerateRadialGlowTga(sInvDir + _W("inventory_journal_mouse_over.tga"), 104,
						  mData.mvStyle[eInvEl_Journal].mBacklitColor, 0.85f);
	for(int i = 0; i < 4; ++i)
	{
		float boost = 0.68f + (3 - i) * 0.08f;
		GenerateRadialGlowTga(sInvDir + _W("inventory_health_glow_") + tWString(kStageSuffixes[i]) + _W(".tga"), 112,
							  mData.mvStyle[eInvEl_Health].mBacklitColor, cMath::Min(1.0f, boost));
		GenerateRadialGlowTga(sInvDir + _W("inventory_sanity_glow_") + tWString(kStageSuffixes[i]) + _W(".tga"), 112,
							  mData.mvStyle[eInvEl_Sanity].mBacklitColor, cMath::Min(1.0f, boost));
	}

	// 3. Per-element icon outline baking (only when Clean Outline mode is active; textured 9-slice styles wrap natively!)
	bool bBakePerIconOutline = (mData.mFrameStyle == eFrameStyle_Clean || mData.mbHasCustomBg);
	auto BakeSingleIcon = [&](eInvElement el, const tWString& asFileName, int alDefW, int alDefH, bool abAddBacklit)
	{
		tWString sCleanSrc = sSrcDir + asFileName;
		if(!cPlatform::FileExists(sCleanSrc))
		{
			tWString sSeed = cPlatform::FileExists(sInvDir + asFileName) ? (sInvDir + asFileName) : (sGameDir + _W("graphics/inventory/") + asFileName);
			int w = 0, h = 0; std::vector<unsigned char> rgba;
			if(LoadImageAsRgba(sSeed, w, h, rgba)) SaveRgbaToTga(sCleanSrc, w, h, rgba);
		}
		int w = 0, h = 0; std::vector<unsigned char> rgba;
		if(!LoadImageAsRgba(sCleanSrc, w, h, rgba)) { w = alDefW; h = alDefH; rgba.assign((size_t)w * (size_t)h * 4, 0); }
		if(abAddBacklit) BakeBacklitHaloBehindRgba(rgba, w, h, mData.mvStyle[el].mBacklitColor, 0.34f);
		if(bBakePerIconOutline) BakeOutlineOnRgba(rgba, w, h, mData.mvStyle[el].mlOutlineWidth, mData.mvStyle[el].mOutlineColor);
		SaveRgbaToTga(sInvDir + asFileName, w, h, rgba);
	};

	BakeSingleIcon(eInvEl_Journal,     _W("inventory_journal.tga"),     84, 84, false);
	BakeSingleIcon(eInvEl_Oil,         _W("inventory_oil_fg.tga"),      64, 98, false);
	BakeSingleIcon(eInvEl_Oil,         _W("inventory_oil_bg.tga"),      64, 98, true);

	// Tinderbox icon: bake tight outline/halo on clean sprite, then pad symmetrically if a non-center 9-grid count anchor is chosen
	// so stock Amnesia.exe's center-drawn 'x %d' lands cleanly at the exact chosen anchor while the matchbox + outline never shifts!
	{
		tWString sFile = _W("inventory_tinderboxes.tga");
		tWString sCleanSrc = sSrcDir + sFile;
		if(!cPlatform::FileExists(sCleanSrc))
		{
			tWString sSeed = cPlatform::FileExists(sInvDir + sFile) ? (sInvDir + sFile) : (sGameDir + _W("graphics/inventory/") + sFile);
			int sw = 0, sh = 0; std::vector<unsigned char> rgba;
			if(LoadImageAsRgba(sSeed, sw, sh, rgba)) SaveRgbaToTga(sCleanSrc, sw, sh, rgba);
		}
		int w = 0, h = 0; std::vector<unsigned char> rgba;
		if(!LoadImageAsRgba(sCleanSrc, w, h, rgba)) { w = 88; h = 88; rgba.assign((size_t)w * (size_t)h * 4, 0); }
		BakeBacklitHaloBehindRgba(rgba, w, h, mData.mvStyle[eInvEl_Tinderboxes].mBacklitColor, 0.34f);
		if(bBakePerIconOutline) BakeOutlineOnRgba(rgba, w, h, mData.mvStyle[eInvEl_Tinderboxes].mlOutlineWidth, mData.mvStyle[eInvEl_Tinderboxes].mOutlineColor);

		float fDx = 0.0f, fDy = 0.0f;
		ComputeTinderboxCountOffset((float)w, (float)h, fDx, fDy);
		int ox = (int)(fDx >= 0.0f ? (fDx + 0.5f) : (fDx - 0.5f));
		int oy = (int)(fDy >= 0.0f ? (fDy + 0.5f) : (fDy - 0.5f));
		if(ox != 0 || oy != 0)
		{
			int outW = w + 2 * abs(ox);
			int outH = h + 2 * abs(oy);
			int pasteX = abs(ox) - ox;
			int pasteY = abs(oy) - oy;
			std::vector<unsigned char> padded((size_t)outW * (size_t)outH * 4, 0);
			for(int y = 0; y < h; ++y)
			{
				memcpy(&padded[((size_t)(pasteY + y) * (size_t)outW + (size_t)pasteX) * 4u],
					   &rgba[(size_t)y * (size_t)w * 4u],
					   (size_t)w * 4u);
			}
			SaveRgbaToTga(sInvDir + sFile, outW, outH, padded);
		}
		else
		{
			SaveRgbaToTga(sInvDir + sFile, w, h, rgba);
		}
	}
	return true;
}

//--------------------------------------------------------------------
// Live Preview Textures (All 4 Damage/Sanity Stages + Live 9-Slice Frames)
//--------------------------------------------------------------------

void cProjectInventoryDesigner::DestroyPreviewTextures()
{
	if(mpSet == NULL || mpSet->GetGui() == NULL) return;
	cGui* pGui = mpSet->GetGui();
	auto Kill = [pGui](cGuiGfxElement*& p) { if(p) { pGui->DestroyGfx(p); p = NULL; } };

	for(int i = 0; i < 4; ++i)
	{
		Kill(mpTexHealth[i]); Kill(mpTexSanity[i]);
		Kill(mpFrameGenC[i]); Kill(mpFrameGenB[i]);
		Kill(mpFrameHealthC[i]); Kill(mpFrameHealthB[i]);
		Kill(mpFrameSanityC[i]); Kill(mpFrameSanityB[i]);
	}
	Kill(mpTexTinderbox); Kill(mpTexOilBg); Kill(mpTexOilFg); Kill(mpTexOilLiq);
	Kill(mpTexJournal); Kill(mpTexSampleItem); Kill(mpTexCustomBg);
}

cGuiGfxElement* cProjectInventoryDesigner::LoadPreviewTexture(const tString& asRelFileName, bool abPreferCleanSrc)
{
	if(asRelFileName.empty() || mpEditor == NULL || mpEditor->GetEngine() == NULL || mpSet == NULL)
		return NULL;

	tWString sFileW = cString::To16Char(asRelFileName);
	tWString sGameDir = cString::AddSlashAtEndW(cString::ReplaceCharToW(mpEditor->GetWorkingDir(), _W("\\"), _W("/")));

	tWString sFound;
	if(mbHasFC && !mProject.msRootDir.empty())
	{
		tWString sFcRoot = cString::AddSlashAtEndW(cString::ReplaceCharToW(mProject.msRootDir, _W("\\"), _W("/")));
		if(abPreferCleanSrc)
		{
			tWString sClean = sFcRoot + _W("graphics/inventory/_designer_src/") + sFileW;
			if(cPlatform::FileExists(sClean)) sFound = sClean;
		}
		if(sFound.empty())
		{
			tWString sCand1 = sFcRoot + _W("graphics/inventory/") + sFileW;
			if(cPlatform::FileExists(sCand1)) sFound = sCand1;
		}
	}
	if(sFound.empty())
	{
		tWString sVan1 = sGameDir + _W("graphics/inventory/") + sFileW;
		tWString sVan2 = sGameDir + _W("graphics/item/") + sFileW;
		if(cPlatform::FileExists(sVan1)) sFound = sVan1;
		else if(cPlatform::FileExists(sVan2)) sFound = sVan2;
	}

	if(!sFound.empty())
	{
		int w = 0, h = 0; std::vector<unsigned char> rgba;
		if(LoadImageAsRgba(sFound, w, h, rgba))
			return CreateGfxFromRgba(rgba, w, h);
	}
	return NULL;
}

void cProjectInventoryDesigner::ReloadPreviewTextures()
{
	DestroyPreviewTextures();

	for(int i = 0; i < 4; ++i)
	{
		mpTexHealth[i] = LoadPreviewTexture(tString("inventory_health_") + kStageSuffixes8[i] + ".tga", true);
		mpTexSanity[i] = LoadPreviewTexture(tString("inventory_sanity_") + kStageSuffixes8[i] + ".tga", true);
	}
	mpTexTinderbox  = LoadPreviewTexture("inventory_tinderboxes.tga", true);
	mpTexOilBg      = LoadPreviewTexture("inventory_oil_bg.tga", true);
	mpTexOilFg      = LoadPreviewTexture("inventory_oil_fg.tga", true);
	mpTexOilLiq     = LoadPreviewTexture("inventory_oil_liquid.tga", false);
	mpTexJournal    = LoadPreviewTexture("inventory_journal.tga", true);
	mpTexSampleItem = LoadPreviewTexture("key_tomb.tga", false);
	if(mpTexSampleItem == NULL) mpTexSampleItem = LoadPreviewTexture("lantern.tga", false);
	if(mData.mbHasCustomBg)
		mpTexCustomBg = LoadPreviewTexture("inventory_custom_bg.tga", true);

	RebuildLiveFramePreviewTextures();
}

//--------------------------------------------------------------------
// Virtual 800x600 Mapping, Hit Testing & Drawing
//--------------------------------------------------------------------

void cProjectInventoryDesigner::ComputeViewportRect(cVector2f& avOutOrigin, float& afOutScale) const
{
	if(mpCanvasViewport == NULL) { avOutOrigin = 0; afOutScale = 1.0f; return; }
	cVector3f vGPos = mpCanvasViewport->GetGlobalPosition();
	cVector2f vSz   = mpCanvasViewport->GetSize();
	float fPad = 14.0f;
	float fAvailW = cMath::Max(80.0f, vSz.x - fPad * 2.0f);
	float fAvailH = cMath::Max(60.0f, vSz.y - fPad * 2.0f);
	afOutScale = cMath::Min(fAvailW / kVirtW, fAvailH / kVirtH);
	avOutOrigin.x = vGPos.x + floorf((vSz.x - kVirtW * afOutScale) * 0.5f);
	avOutOrigin.y = vGPos.y + floorf((vSz.y - kVirtH * afOutScale) * 0.5f);
}

cVector2f cProjectInventoryDesigner::ScreenToVirtual(const cVector2f& avGlobalMouse) const
{
	cVector2f vOrig; float fScale = 1.0f;
	ComputeViewportRect(vOrig, fScale);
	if(fScale < 0.001f) fScale = 1.0f;
	return cVector2f((avGlobalMouse.x - vOrig.x) / fScale, (avGlobalMouse.y - vOrig.y) / fScale);
}

bool cProjectInventoryDesigner::IsElementHidden(eInvElement aEl) const
{
	return IsSideElement(aEl) && mData.mvSide[aEl] == eDockSide_Hidden;
}

void cProjectInventoryDesigner::ComputeTinderboxCountOffset(float afVisW, float afVisH, float& afOutDx, float& afOutDy) const
{
	int anc = cMath::Clamp(mData.mlTinderboxCountAnchor, 0, 8);
	int col = (anc % 3) - 1; // -1, 0, +1
	int row = (anc / 3) - 1; // -1, 0, +1
	float fLbl = cMath::Clamp(mData.mvFontLabel.y, 10.0f, 32.0f);
	float maxDx = cMath::Max(0.0f, afVisW * 0.5f - fLbl * 0.85f - 4.0f);
	float maxDy = cMath::Max(0.0f, afVisH * 0.5f - fLbl * 0.55f - 3.0f);
	afOutDx = (float)col * cMath::Min(afVisW * 0.31f, maxDx);
	afOutDy = (float)row * cMath::Min(afVisH * 0.33f, maxDy);
}

void cProjectInventoryDesigner::GetElementVirtualRect(eInvElement aEl, cVector2f& avPos, cVector2f& avSize) const
{
	auto TexSz = [](cGuiGfxElement* pTex, float fDefW, float fDefH) -> cVector2f
	{
		if(pTex && pTex->GetImageSize().x > 4.0f && pTex->GetImageSize().y > 4.0f)
			return pTex->GetImageSize();
		return cVector2f(fDefW, fDefH);
	};

	switch(aEl)
	{
	case eInvEl_Slots:
	{
		float w = (float)mData.mlSlotsColumns * mData.mvSlotSize.x + (float)(mData.mlSlotsColumns - 1) * mData.mvSlotsSeparation.x;
		float h = (float)mData.mlSlotsRows    * mData.mvSlotSize.y + (float)(mData.mlSlotsRows - 1)    * mData.mvSlotsSeparation.y;
		avPos  = cVector2f(mData.mvSlotsStart.x, mData.mvSlotsStart.y);
		avSize = cVector2f(w, h);
		break;
	}
	case eInvEl_Health:
		avSize = TexSz(mpTexHealth[mlPreviewStageIdx], 88.0f, 88.0f);
		avPos  = cVector2f(mData.mvHealthCenter.x - avSize.x * 0.5f, mData.mvHealthCenter.y - avSize.y * 0.5f);
		break;
	case eInvEl_Sanity:
		avSize = TexSz(mpTexSanity[mlPreviewStageIdx], 88.0f, 88.0f);
		avPos  = cVector2f(mData.mvSanityCenter.x - avSize.x * 0.5f, mData.mvSanityCenter.y - avSize.y * 0.5f);
		break;
	case eInvEl_Oil:
		avSize = TexSz(mpTexOilFg ? mpTexOilFg : mpTexOilBg, 64.0f, 98.0f);
		avPos  = cVector2f(mData.mvOilCenter.x - avSize.x * 0.5f, mData.mvOilCenter.y - avSize.y * 0.5f);
		break;
	case eInvEl_Journal:
		avSize = TexSz(mpTexJournal, 84.0f, 84.0f);
		avPos  = cVector2f(mData.mvJournalCenter.x - avSize.x * 0.5f, mData.mvJournalCenter.y - avSize.y * 0.5f);
		break;
	case eInvEl_Tinderboxes:
		avSize = TexSz(mpTexTinderbox, 82.0f, 82.0f);
		avPos  = cVector2f(mData.mvTinderboxesCenter.x - avSize.x * 0.5f, mData.mvTinderboxesCenter.y - avSize.y * 0.5f);
		break;
	case eInvEl_DescBox:
		avSize = mData.mvItemTextFrameSize;
		avPos  = cVector2f(mData.mvItemHeaderCenter.x - avSize.x * 0.5f, mData.mvItemHeaderCenter.y - 6.0f);
		break;
	default:
		avPos = 0; avSize = 0; break;
	}
}

cProjectInventoryDesigner::eInvElement cProjectInventoryDesigner::HitTestElement(const cVector2f& avVirtPos) const
{
	static const eInvElement kOrder[] = {
		eInvEl_Health, eInvEl_Sanity, eInvEl_Oil, eInvEl_Journal, eInvEl_Tinderboxes,
		eInvEl_DescBox, eInvEl_Slots
	};
	for(size_t i = 0; i < sizeof(kOrder) / sizeof(kOrder[0]); ++i)
	{
		eInvElement el = kOrder[i];
		if(IsElementHidden(el)) continue;
		cVector2f p, s;
		GetElementVirtualRect(el, p, s);
		if(avVirtPos.x >= p.x - 8.0f && avVirtPos.x <= p.x + s.x + 8.0f &&
		   avVirtPos.y >= p.y - 8.0f && avVirtPos.y <= p.y + s.y + 8.0f)
			return el;
	}
	return eInvEl_Count;
}

bool cProjectInventoryDesigner::FindNearestSideDock(const cVector2f& avVirtPos, eDockSide& aOutSide, eDockRow& aOutRow) const
{
	aOutSide = (avVirtPos.x < 400.0f) ? eDockSide_Left : eDockSide_Right;
	if(avVirtPos.y < 214.0f)      aOutRow = eDockRow_Upper;
	else if(avVirtPos.y > 386.0f) aOutRow = eDockRow_Lower;
	else                          aOutRow = eDockRow_Middle;
	return true;
}

cProjectInventoryDesigner::eCenterDock cProjectInventoryDesigner::FindNearestCenterDock(const cVector2f& avVirtPos) const
{
	if(avVirtPos.y < 210.0f) return eCenterDock_Top;
	if(avVirtPos.y > 390.0f) return eCenterDock_Lower;
	return eCenterDock_Middle;
}

void cProjectInventoryDesigner::DrawWireRect(const cVector2f& avPos, const cVector2f& avSize, float afZ, float afThick, const cColor& aCol)
{
	if(mpWhiteGfx == NULL || mpSet == NULL || afThick <= 0.05f || aCol.a <= 0.005f) return;
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(avPos.x, avPos.y, afZ), cVector2f(avSize.x, afThick), aCol);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(avPos.x, avPos.y + avSize.y - afThick, afZ), cVector2f(avSize.x, afThick), aCol);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(avPos.x, avPos.y, afZ), cVector2f(afThick, avSize.y), aCol);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(avPos.x + avSize.x - afThick, avPos.y, afZ), cVector2f(afThick, avSize.y), aCol);
}

void cProjectInventoryDesigner::DrawSoftBacklitGlow(const cVector2f& avScrPos, const cVector2f& avScrSize, float afZ, const cColor& aCol)
{
	if(mpWhiteGfx == NULL || mpSet == NULL || aCol.a <= 0.01f) return;
	static const float kPads[4]   = { 14.0f, 9.0f, 5.0f, 2.0f };
	static const float kAlphas[4] = { 0.14f, 0.22f, 0.30f, 0.40f };
	for(int i = 0; i < 4; ++i)
	{
		float p = kPads[i];
		cColor c(aCol.r, aCol.g, aCol.b, aCol.a * kAlphas[i]);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(avScrPos.x - p, avScrPos.y - p, afZ),
					   cVector2f(avScrSize.x + p * 2.0f, avScrSize.y + p * 2.0f), c);
	}
}

void cProjectInventoryDesigner::DrawScaled9Slice(cGuiGfxElement* const apCorners[4], cGuiGfxElement* const apBorders[4],
												 const cVector2f& avVirtPos, const cVector2f& avVirtSize,
												 const cVector2f& avOrigin, float afScale, float afZ)
{
	if(apCorners[0] == NULL || apBorders[0] == NULL) return;
	cVector2f cSz = apCorners[0]->GetImageSize();
	if(cSz.x < 2.0f) cSz = cVector2f(12.0f, 12.0f);
	float cw = cSz.x * afScale, ch = cSz.y * afScale;
	float x = avOrigin.x + (avVirtPos.x - cSz.x) * afScale;
	float y = avOrigin.y + (avVirtPos.y - cSz.y) * afScale;
	float w = avVirtSize.x * afScale, h = avVirtSize.y * afScale;

	mpSet->DrawGfx(apCorners[0], cVector3f(x, y, afZ),                 cVector2f(cw, ch), cColor(1, 1));
	mpSet->DrawGfx(apBorders[3], cVector3f(x, y + ch, afZ),            cVector2f(cw, h),  cColor(1, 1));
	mpSet->DrawGfx(apCorners[3], cVector3f(x, y + ch + h, afZ),        cVector2f(cw, ch), cColor(1, 1));
	mpSet->DrawGfx(apBorders[0], cVector3f(x + cw, y, afZ),            cVector2f(w, ch),  cColor(1, 1));
	mpSet->DrawGfx(apBorders[2], cVector3f(x + cw, y + ch + h, afZ),   cVector2f(w, ch),  cColor(1, 1));
	mpSet->DrawGfx(apCorners[1], cVector3f(x + cw + w, y, afZ),        cVector2f(cw, ch), cColor(1, 1));
	mpSet->DrawGfx(apBorders[1], cVector3f(x + cw + w, y + ch, afZ),   cVector2f(cw, h),  cColor(1, 1));
	mpSet->DrawGfx(apCorners[2], cVector3f(x + cw + w, y + ch + h, afZ), cVector2f(cw, ch), cColor(1, 1));
}

bool cProjectInventoryDesigner::Canvas_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpWhiteGfx == NULL || mpSet == NULL || mpCanvasViewport == NULL) return true;
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	iFontData* pFont = mpSet->GetSkin()->GetFont(eGuiSkinFont_Default)->mpFont;

	cVector2f vOrig; float fS = 1.0f;
	ComputeViewportRect(vOrig, fS);
	float fZ = mpCanvasViewport->GetGlobalPosition().z + 0.5f;
	cVector2f vDrawSz(kVirtW * fS, kVirtH * fS);
	auto ToScr = [&](const cVector2f& vp) -> cVector2f { return cVector2f(vOrig.x + vp.x * fS, vOrig.y + vp.y * fS); };

	// 1. Dark atmospheric 800x600 backdrop (or user's custom .tga/.dds background!)
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vOrig.x, vOrig.y, fZ), vDrawSz, cColor(0.070f, 0.078f, 0.095f, 1.0f));
	if(mData.mbHasCustomBg && mpTexCustomBg)
	{
		mpSet->DrawGfx(mpTexCustomBg, cVector3f(vOrig.x, vOrig.y, fZ + 0.015f), vDrawSz, cColor(1, 1));
	}
	else
	{
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(vOrig.x, vOrig.y, fZ + 0.02f), cVector2f(vDrawSz.x, vDrawSz.y * 0.12f), cColor(0.02f, 0.02f, 0.03f, 0.42f));
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(vOrig.x, vOrig.y + vDrawSz.y * 0.88f, fZ + 0.02f), cVector2f(vDrawSz.x, vDrawSz.y * 0.12f), cColor(0.02f, 0.02f, 0.03f, 0.42f));
	}
	DrawWireRect(vOrig, vDrawSz, fZ + 0.04f, 1.0f, pal.mBorderStrong);

	// 1b. ALL STAGES INSPECTION OVERLAY (shows all 4 Health, Sanity & Battery stages side-by-side!)
	if(mbShowAllStagesOverlay)
	{
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(vOrig.x, vOrig.y, fZ + 0.06f), vDrawSz, cColor(0.045f, 0.052f, 0.068f, 0.94f));
		if(pFont)
		{
			mpSet->DrawFont(_W("ALL ICON STAGES INSPECTOR  (100%  /  75%  /  50%  /  25%)"), pFont,
							cVector3f(vOrig.x + vDrawSz.x * 0.5f, vOrig.y + 16.0f * fS, fZ + 0.10f),
							cVector2f(cMath::Max(10.0f, 14.0f * fS), cMath::Max(10.0f, 14.0f * fS)), pal.mAccent, eFontAlign_Center);
			static const wchar_t* kColHdr[4] = { L"100% FULL", L"75% GOOD", L"50% LOW", L"25% CRITICAL" };
			for(int c = 0; c < 4; ++c)
			{
				cVector2f hp = ToScr(cVector2f(215.0f + (float)c * 145.0f, 52.0f));
				mpSet->DrawFont(kColHdr[c], pFont, cVector3f(hp.x, hp.y, fZ + 0.10f),
								cVector2f(cMath::Max(9.0f, 11.5f * fS), cMath::Max(9.0f, 11.5f * fS)), pal.mTextMuted, eFontAlign_Center);
			}
			static const wchar_t* kRowHdr[4] = { L"HEALTH", L"SANITY", L"OIL / BATT", L"UTILITY" };
			static const float kRowY[4] = { 132.0f, 258.0f, 392.0f, 524.0f };
			for(int r = 0; r < 4; ++r)
			{
				cVector2f rp = ToScr(cVector2f(52.0f, kRowY[r] - 8.0f));
				mpSet->DrawFont(kRowHdr[r], pFont, cVector3f(rp.x, rp.y, fZ + 0.10f),
								cVector2f(cMath::Max(9.0f, 12.0f * fS), cMath::Max(9.0f, 12.0f * fS)), pal.mTextPrimary, eFontAlign_Left);
			}
		}

		// Rows 0 & 1: Health & Sanity across stages 3->2->1->0 (100% -> 25%)
		for(int c = 0; c < 4; ++c)
		{
			int stIdx = 3 - c; // 100, 75, 50, 25
			float cx = 215.0f + (float)c * 145.0f;

			// Health
			if(mpTexHealth[stIdx])
			{
				cVector2f sz = mpTexHealth[stIdx]->GetImageSize();
				if(sz.x < 4.0f) sz = cVector2f(88, 88);
				cVector2f p = ToScr(cVector2f(cx - sz.x * 0.5f, 132.0f - sz.y * 0.5f));
				mpSet->DrawGfx(mpTexHealth[stIdx], cVector3f(p.x, p.y, fZ + 0.20f), sz * fS, cColor(1, 1));
			}
			// Sanity
			if(mpTexSanity[stIdx])
			{
				cVector2f sz = mpTexSanity[stIdx]->GetImageSize();
				if(sz.x < 4.0f) sz = cVector2f(88, 88);
				cVector2f p = ToScr(cVector2f(cx - sz.x * 0.5f, 258.0f - sz.y * 0.5f));
				mpSet->DrawGfx(mpTexSanity[stIdx], cVector3f(p.x, p.y, fZ + 0.20f), sz * fS, cColor(1, 1));
			}
			// Oil / Battery (bottom-up clipped through green->red gradient!)
			{
				cGuiGfxElement* pFg = mpTexOilFg ? mpTexOilFg : mpTexOilBg;
				cVector2f sz = (pFg && pFg->GetImageSize().x > 4.0f) ? pFg->GetImageSize() : cVector2f(64, 98);
				cVector2f p = ToScr(cVector2f(cx - sz.x * 0.5f, 392.0f - sz.y * 0.5f));
				cVector2f ss = sz * fS;
				if(mpTexOilBg) mpSet->DrawGfx(mpTexOilBg, cVector3f(p.x, p.y, fZ + 0.16f), ss, cColor(1, 1));
				float frac = (float)(stIdx + 1) * 0.25f;
				float winTop = p.y + ss.y * 0.34f;
				float winH   = ss.y * 0.52f;
				float fillH  = winH * frac;
				if(mpTexOilLiq)
				{
					cGuiClipRegion* pOldClip = mpSet->GetCurrentClipRegion();
					cGuiClipRegion* pChild = pOldClip->CreateChild(cVector3f(p.x + ss.x * 0.20f, winTop + winH - fillH, fZ + 0.18f),
																   cVector2f(ss.x * 0.60f, fillH));
					mpSet->SetCurrentClipRegion(pChild);
					mpSet->DrawGfx(mpTexOilLiq, cVector3f(p.x + ss.x * 0.20f, winTop, fZ + 0.18f), cVector2f(ss.x * 0.60f, winH), cColor(1, 0.95f));
					mpSet->SetCurrentClipRegion(pOldClip);
				}
				if(mpTexOilFg) mpSet->DrawGfx(mpTexOilFg, cVector3f(p.x, p.y, fZ + 0.22f), ss, cColor(1, 1));
			}
		}

		// Row 3: Tinderboxes (with 'x 4' at chosen 9-grid anchor & size!) + Journal
		if(mpTexTinderbox)
		{
			cVector2f sz = mpTexTinderbox->GetImageSize();
			if(sz.x < 4.0f) sz = cVector2f(88, 88);
			cVector2f p = ToScr(cVector2f(270.0f - sz.x * 0.5f, 524.0f - sz.y * 0.5f));
			cVector2f ss = sz * fS;
			mpSet->DrawGfx(mpTexTinderbox, cVector3f(p.x, p.y, fZ + 0.20f), ss, cColor(1, 1));
			if(pFont)
			{
				float fDx = 0.0f, fDy = 0.0f;
				ComputeTinderboxCountOffset(sz.x, sz.y, fDx, fDy);
				float fLbl = cMath::Max(8.0f, mData.mvFontLabel.y * fS);
				mpSet->DrawFont(_W("x 4"), pFont,
								cVector3f(p.x + ss.x * 0.5f + fDx * fS, p.y + ss.y * 0.5f + fDy * fS - fLbl * 0.5f, fZ + 0.24f),
								cVector2f(fLbl, fLbl), cColor(1, 0.96f), eFontAlign_Center);
			}
		}
		if(mpTexJournal)
		{
			cVector2f sz = mpTexJournal->GetImageSize();
			if(sz.x < 4.0f) sz = cVector2f(84, 84);
			cVector2f p = ToScr(cVector2f(475.0f - sz.x * 0.5f, 524.0f - sz.y * 0.5f));
			mpSet->DrawGfx(mpTexJournal, cVector3f(p.x, p.y, fZ + 0.20f), sz * fS, cColor(1, 1));
		}
		return true;
	}

	// 2. Structured Dock-Grid Guides
	bool bDragSide   = (mbDragging && IsSideElement(mSelectedEl));
	bool bDragCenter = (mbDragging && mSelectedEl == eInvEl_Slots);

	if(mbShowDockGuides || mbDragging)
	{
		cColor colSep(1.0f, 1.0f, 1.0f, bDragCenter ? 0.16f : 0.06f);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(vOrig.x + 162.0f * fS, vOrig.y, fZ + 0.05f), cVector2f(1.0f, vDrawSz.y), colSep);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(vOrig.x + 638.0f * fS, vOrig.y, fZ + 0.05f), cVector2f(1.0f, vDrawSz.y), colSep);

		if(bDragCenter)
		{
			eCenterDock tgt = FindNearestCenterDock(mvDragVirtPos);
			static const float kBandY[3] = { 24.0f, 210.0f, 392.0f };
			static const wchar_t* kBandLbl[3] = { L"TOP CENTER", L"MIDDLE CENTER", L"LOWER CENTER" };
			for(int b = 0; b < 3; ++b)
			{
				bool bAct = ((eCenterDock)b == tgt);
				cVector2f bp = ToScr(cVector2f(174.0f, kBandY[b]));
				cVector2f bs(452.0f * fS, 174.0f * fS);
				mpSet->DrawGfx(mpWhiteGfx, cVector3f(bp.x, bp.y, fZ + 0.06f), bs,
							   bAct ? cColor(pal.mAccent.r, pal.mAccent.g, pal.mAccent.b, 0.18f) : cColor(1, 1, 1, 0.04f));
				DrawWireRect(bp, bs, fZ + 0.07f, bAct ? 2.0f : 1.0f, bAct ? pal.mAccent : cColor(1, 1, 1, 0.18f));
				if(pFont)
					mpSet->DrawFont(kBandLbl[b], pFont, cVector3f(bp.x + bs.x * 0.5f, bp.y + 6.0f, fZ + 0.08f),
									cVector2f(10.0f, 10.0f), bAct ? pal.mAccent : cColor(1, 1, 1, 0.25f), eFontAlign_Center);
			}
		}

		eDockSide dragSide = eDockSide_Left; eDockRow dragRow = eDockRow_Upper;
		if(bDragSide) FindNearestSideDock(mvDragVirtPos, dragSide, dragRow);

		static const wchar_t* kDockTag[2][3] = {
			{ L"L-UPPER", L"L-MID", L"L-LOWER" },
			{ L"R-UPPER", L"R-MID", L"R-LOWER" }
		};
		for(int s = 0; s < 2; ++s)
		for(int r = 0; r < 3; ++r)
		{
			cVector2f c = GetSideDockCenter((eDockSide)s, (eDockRow)r);
			cVector2f sp = ToScr(cVector2f(c.x - 54.0f, c.y - 54.0f));
			cVector2f ss(108.0f * fS, 108.0f * fS);
			bool bHot = (bDragSide && dragSide == (eDockSide)s && dragRow == (eDockRow)r);
			cColor fill = bHot ? cColor(pal.mAccent.r, pal.mAccent.g, pal.mAccent.b, 0.22f) : cColor(1.0f, 1.0f, 1.0f, bDragSide ? 0.05f : 0.025f);
			cColor rim  = bHot ? pal.mAccent : cColor(0.75f, 0.80f, 0.90f, bDragSide ? 0.36f : 0.14f);
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(sp.x, sp.y, fZ + 0.06f), ss, fill);
			DrawWireRect(sp, ss, fZ + 0.07f, bHot ? 2.0f : 1.0f, rim);
			if(pFont)
				mpSet->DrawFont(kDockTag[s][r], pFont, cVector3f(sp.x + ss.x * 0.5f, sp.y + ss.y - 14.0f, fZ + 0.08f),
								cVector2f(8.5f, 8.5f), rim, eFontAlign_Center);
		}
	}

	auto DrawElementBorder = [&](eInvElement el, const cVector2f& vp, const cVector2f& vs, float padV, float z,
								 cGuiGfxElement* const fC[4], cGuiGfxElement* const fB[4])
	{
		const sElementStyle& st = mData.mvStyle[el];
		if(mData.mFrameStyle != eFrameStyle_Clean && fC[0] != NULL)
		{
			DrawScaled9Slice(fC, fB, vp - cVector2f(padV, padV), vs + cVector2f(padV * 2.0f, padV * 2.0f), vOrig, fS, z);
		}
		else if(st.mlOutlineWidth > 0)
		{
			float outTh = cMath::Max(1.0f, (float)st.mlOutlineWidth * fS);
			float pPx = padV * fS;
			cVector2f sp = ToScr(vp);
			cVector2f ss(vs.x * fS, vs.y * fS);
			DrawWireRect(cVector2f(sp.x - pPx - outTh, sp.y - pPx - outTh),
						 cVector2f(ss.x + (pPx + outTh) * 2.0f, ss.y + (pPx + outTh) * 2.0f),
						 z, outTh, st.mOutlineColor);
		}
	};

	// 3. Main Item Slots Grid
	{
		cVector2f vGridPos, vGridSz;
		GetElementVirtualRect(eInvEl_Slots, vGridPos, vGridSz);
		cVector2f gScrPos = ToScr(vGridPos);
		cVector2f gScrSz(vGridSz.x * fS, vGridSz.y * fS);
		const sElementStyle& st = mData.mvStyle[eInvEl_Slots];

		if(mbAlwaysShowBacklit || mHoveredEl == eInvEl_Slots)
			DrawSoftBacklitGlow(gScrPos, gScrSz, fZ + 0.14f, st.mBacklitColor);

		for(int r = 0; r < mData.mlSlotsRows; ++r)
		for(int c = 0; c < mData.mlSlotsColumns; ++c)
		{
			cVector2f vp(mData.mvSlotsStart.x + (float)c * (mData.mvSlotSize.x + mData.mvSlotsSeparation.x),
						 mData.mvSlotsStart.y + (float)r * (mData.mvSlotSize.y + mData.mvSlotsSeparation.y));
			cVector2f sp = ToScr(vp);
			cVector2f ss(mData.mvSlotSize.x * fS, mData.mvSlotSize.y * fS);
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(sp.x, sp.y, fZ + 0.22f), ss, mData.mSlotColor);

			if(mbShowSampleItems && r == 0 && c == 0)
			{
				cColor hovFill(st.mBacklitColor.r, st.mBacklitColor.g, st.mBacklitColor.b, st.mBacklitColor.a * 0.45f);
				mpSet->DrawGfx(mpWhiteGfx, cVector3f(sp.x, sp.y, fZ + 0.25f), ss, hovFill);
				DrawWireRect(sp, ss, fZ + 0.26f, cMath::Max(1.5f, (float)st.mlOutlineWidth * fS * 0.7f), st.mBacklitColor);

				if(mpTexSampleItem)
				{
					cVector2f iSz = mpTexSampleItem->GetImageSize();
					float fit = cMath::Min((ss.x * 0.82f) / cMath::Max(1.0f, iSz.x), (ss.y * 0.82f) / cMath::Max(1.0f, iSz.y));
					cVector2f dSz = iSz * fit;
					mpSet->DrawGfx(mpTexSampleItem, cVector3f(sp.x + (ss.x - dSz.x) * 0.5f, sp.y + (ss.y - dSz.y) * 0.5f, fZ + 0.28f), dSz, cColor(1, 1));
				}
			}
		}

		if(mData.mbSlotsDrawGrid)
		{
			cVector2f step(mData.mvSlotSize.x + mData.mvSlotsSeparation.x, mData.mvSlotSize.y + mData.mvSlotsSeparation.y);
			float thickX = cMath::Max(1.0f, mData.mvSlotsSeparation.x * fS);
			float thickY = cMath::Max(1.0f, mData.mvSlotsSeparation.y * fS);
			for(int r = 1; r < mData.mlSlotsRows; ++r)
			{
				cVector2f lp = ToScr(cVector2f(vGridPos.x, vGridPos.y + step.y * (float)r - mData.mvSlotsSeparation.y));
				mpSet->DrawGfx(mpWhiteGfx, cVector3f(lp.x, lp.y, fZ + 0.30f), cVector2f(gScrSz.x, thickY), mData.mSlotsGridColor);
			}
			for(int c = 1; c < mData.mlSlotsColumns; ++c)
			{
				cVector2f lp = ToScr(cVector2f(vGridPos.x + step.x * (float)c - mData.mvSlotsSeparation.x, vGridPos.y));
				mpSet->DrawGfx(mpWhiteGfx, cVector3f(lp.x, lp.y, fZ + 0.30f), cVector2f(thickX, gScrSz.y), mData.mSlotsGridColor);
			}
		}

		DrawElementBorder(eInvEl_Slots, vGridPos, vGridSz, 4.0f, fZ + 0.34f, mpFrameGenC, mpFrameGenB);
	}

	// 4. Side Icons (with Stage Preview 100/75/50/25 + Live 9-Slice or Outline + Hover Backlit!)
	float fStageFrac = (float)(mlPreviewStageIdx + 1) * 0.25f;
	auto DrawSideIcon = [&](eInvElement el, cGuiGfxElement* pTex, const tWString& asLbl, const cColor& aFallCol,
							bool isOil, bool isTinder, cGuiGfxElement* const fC[4], cGuiGfxElement* const fB[4])
	{
		if(IsElementHidden(el)) return;
		cVector2f vp, vs;
		GetElementVirtualRect(el, vp, vs);
		cVector2f sp = ToScr(vp);
		cVector2f ss(vs.x * fS, vs.y * fS);
		const sElementStyle& st = mData.mvStyle[el];

		if(mbAlwaysShowBacklit || mHoveredEl == el)
			DrawSoftBacklitGlow(sp, ss, fZ + 0.38f, st.mBacklitColor);

		if(isOil && mpTexOilBg)
			mpSet->DrawGfx(mpTexOilBg, cVector3f(sp.x, sp.y, fZ + 0.42f), ss, cColor(1, 1));
		if(isOil)
		{
			float winTop = sp.y + ss.y * 0.34f;
			float winH   = ss.y * 0.52f;
			float fillH  = winH * fStageFrac;
			if(mpTexOilLiq)
			{
				cGuiClipRegion* pOldClip = mpSet->GetCurrentClipRegion();
				cGuiClipRegion* pChild = pOldClip->CreateChild(cVector3f(sp.x + ss.x * 0.20f, winTop + winH - fillH, fZ + 0.44f),
															   cVector2f(ss.x * 0.60f, fillH));
				mpSet->SetCurrentClipRegion(pChild);
				mpSet->DrawGfx(mpTexOilLiq, cVector3f(sp.x + ss.x * 0.20f, winTop, fZ + 0.44f), cVector2f(ss.x * 0.60f, winH), cColor(1, 0.94f));
				mpSet->SetCurrentClipRegion(pOldClip);
			}
			else
			{
				mpSet->DrawGfx(mpWhiteGfx, cVector3f(sp.x + ss.x * 0.22f, winTop + winH - fillH, fZ + 0.44f), cVector2f(ss.x * 0.56f, fillH), cColor(0.35f, 0.88f, 0.45f, 0.80f));
			}
		}

		if(pTex)
		{
			mpSet->DrawGfx(pTex, cVector3f(sp.x, sp.y, fZ + 0.46f), ss, cColor(1, 1));
		}
		else
		{
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(sp.x, sp.y, fZ + 0.44f), ss, aFallCol);
			if(pFont)
				mpSet->DrawFont(asLbl, pFont, cVector3f(sp.x + ss.x * 0.5f, sp.y + ss.y * 0.42f, fZ + 0.48f),
								cVector2f(cMath::Max(8.0f, 10.5f * fS), cMath::Max(8.0f, 10.5f * fS)), cColor(1, 0.92f), eFontAlign_Center);
		}

		if(isTinder && pFont)
		{
			float fDx = 0.0f, fDy = 0.0f;
			ComputeTinderboxCountOffset(vs.x, vs.y, fDx, fDy);
			float fLbl = cMath::Max(8.0f, mData.mvFontLabel.y * fS);
			mpSet->DrawFont(_W("x 4"), pFont,
							cVector3f(sp.x + ss.x * 0.5f + fDx * fS, sp.y + ss.y * 0.5f + fDy * fS - fLbl * 0.5f, fZ + 0.49f),
							cVector2f(fLbl, fLbl), cColor(1, 0.96f), eFontAlign_Center);
		}

		DrawElementBorder(el, vp, vs, 2.0f, fZ + 0.52f, fC, fB);
	};

	DrawSideIcon(eInvEl_Health,      mpTexHealth[mlPreviewStageIdx], _W("HEALTH"),  cColor(0.45f, 0.14f, 0.14f, 0.72f), false, false, mpFrameHealthC, mpFrameHealthB);
	DrawSideIcon(eInvEl_Sanity,      mpTexSanity[mlPreviewStageIdx], _W("SANITY"),  cColor(0.14f, 0.26f, 0.48f, 0.72f), false, false, mpFrameSanityC, mpFrameSanityB);
	DrawSideIcon(eInvEl_Oil,         mpTexOilFg ? mpTexOilFg : mpTexOilBg, _W("OIL"), cColor(0.32f, 0.24f, 0.12f, 0.72f), true, false, mpFrameGenC, mpFrameGenB);
	DrawSideIcon(eInvEl_Journal,     mpTexJournal,   _W("JOURNAL"), cColor(0.28f, 0.22f, 0.16f, 0.72f), false, false, mpFrameGenC, mpFrameGenB);
	DrawSideIcon(eInvEl_Tinderboxes, mpTexTinderbox, _W("TINDER"),  cColor(0.38f, 0.26f, 0.14f, 0.72f), false, true,  mpFrameGenC, mpFrameGenB);

	// 5. Auto-Docked Description Box
	{
		cVector2f vp, vs;
		GetElementVirtualRect(eInvEl_DescBox, vp, vs);
		cVector2f sp = ToScr(vp);
		cVector2f ss(vs.x * fS, vs.y * fS);
		const sElementStyle& st = mData.mvStyle[eInvEl_DescBox];

		if(mbAlwaysShowBacklit || mHoveredEl == eInvEl_DescBox)
			DrawSoftBacklitGlow(sp, ss, fZ + 0.36f, st.mBacklitColor);

		mpSet->DrawGfx(mpWhiteGfx, cVector3f(sp.x, sp.y, fZ + 0.42f), ss, cColor(0.03f, 0.04f, 0.06f, 0.50f));
		DrawElementBorder(eInvEl_DescBox, vp, vs, 0.0f, fZ + 0.50f, mpFrameGenC, mpFrameGenB);

		if(pFont && mbShowSampleItems)
		{
			cVector2f hPos = ToScr(cVector2f(mData.mvItemHeaderCenter.x, mData.mvItemHeaderCenter.y));
			float fHdr = cMath::Max(9.0f, mData.mvFontHeader.y * fS);
			mpSet->DrawFont(_W("Iron Key"), pFont, cVector3f(hPos.x, hPos.y, fZ + 0.52f),
							cVector2f(fHdr, fHdr), cColor(1.0f, 0.96f, 0.88f, 0.95f), eFontAlign_Center);

			cVector2f dPos = ToScr(cVector2f(mData.mvItemDescCenter.x, mData.mvItemDescCenter.y + 30.0f));
			float fDsc = cMath::Max(8.0f, mData.mvFontDesc.y * fS);
			mpSet->DrawFont(_W("A rusted iron key with intricate engravings."), pFont, cVector3f(dPos.x, dPos.y, fZ + 0.52f),
							cVector2f(fDsc, fDsc), cColor(0.84f, 0.86f, 0.90f, 0.85f), eFontAlign_Center);
		}
	}

	// 6. Active Selection Highlight
	if(mSelectedEl < eInvEl_Count && !IsElementHidden(mSelectedEl))
	{
		cVector2f vp, vs;
		GetElementVirtualRect(mSelectedEl, vp, vs);
		float outExtra = (float)mData.mvStyle[mSelectedEl].mlOutlineWidth + 6.0f;
		cVector2f sp = ToScr(cVector2f(vp.x - outExtra, vp.y - outExtra));
		cVector2f ss((vs.x + outExtra * 2.0f) * fS, (vs.y + outExtra * 2.0f) * fS);
		DrawWireRect(sp, ss, fZ + 0.80f, 1.5f, pal.mAccent);

		if(pFont)
		{
			tWString sTag = kElemNames[mSelectedEl];
			float tagW = (float)sTag.size() * 6.0f + 12.0f;
			float tagY = (sp.y > vOrig.y + 20.0f) ? (sp.y - 18.0f) : (sp.y + ss.y + 3.0f);
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(sp.x, tagY, fZ + 0.82f), cVector2f(tagW, 16.0f), pal.mAccent);
			mpSet->DrawFont(sTag, pFont, cVector3f(sp.x + 6.0f, tagY + 2.0f, fZ + 0.84f),
							cVector2f(10.0f, 10.0f), cColor(0.05f, 0.06f, 0.08f, 1.0f), eFontAlign_Left);
		}
	}

	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectInventoryDesigner, Canvas_OnDraw);

//--------------------------------------------------------------------
// Canvas Drag-and-Drop to Dock Grid Slots
//--------------------------------------------------------------------

bool cProjectInventoryDesigner::Canvas_MouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbShowAllStagesOverlay) return true;
	if(aData.mlVal != eGuiMouseButton_Left) return true;
	cVector2f vVirt = ScreenToVirtual(aData.mvPos);
	eInvElement hit = HitTestElement(vVirt);
	if(hit < eInvEl_Count)
	{
		mSelectedEl = hit;
		mvDragVirtPos = vVirt;
		if(IsSideElement(hit) || hit == eInvEl_Slots)
		{
			mbDragging = true;
			if(mpSet) mpSet->SetAttentionWidget(mpCanvasViewport);
		}
		SyncInspectorFromData();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectInventoryDesigner, Canvas_MouseDown);

bool cProjectInventoryDesigner::Canvas_MouseMove(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbShowAllStagesOverlay)
	{
		mHoveredEl = eInvEl_Count;
		return true;
	}
	cVector2f vVirt = ScreenToVirtual(aData.mvPos);
	mvDragVirtPos = vVirt;
	if(!mbDragging) mHoveredEl = HitTestElement(vVirt);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectInventoryDesigner, Canvas_MouseMove);

bool cProjectInventoryDesigner::Canvas_MouseUp(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbDragging)
	{
		cVector2f vVirt = ScreenToVirtual(aData.mvPos);
		if(IsSideElement(mSelectedEl))
		{
			eDockSide tgtSide; eDockRow tgtRow;
			if(FindNearestSideDock(vVirt, tgtSide, tgtRow))
			{
				if(tgtSide != mData.mvSide[mSelectedEl] || tgtRow != mData.mvRow[mSelectedEl])
				{
					AssignSideDock(mSelectedEl, tgtSide, tgtRow);
					SyncInspectorFromData();
					NotifyDirty();
				}
			}
		}
		else if(mSelectedEl == eInvEl_Slots)
		{
			eCenterDock tgt = FindNearestCenterDock(vVirt);
			if(tgt != mData.mCenterDock)
			{
				mData.mCenterDock = tgt;
				RecomputeDockedPositions();
				SyncInspectorFromData();
				NotifyDirty();
			}
		}

		mbDragging = false;
		if(mpSet && mpSet->GetAttentionWidget() == mpCanvasViewport)
			mpSet->SetAttentionWidget(NULL);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectInventoryDesigner, Canvas_MouseUp);

//--------------------------------------------------------------------
// Knurled Drag-Scrub Wheels (Grab & Drag Left/Right + Mouse Scroll!)
//--------------------------------------------------------------------

void cProjectInventoryDesigner::SyncWheelsFromData()
{
	mvWheels[eWheel_SlotW].mlValue = SnapInt((int)(mData.mvSlotSize.x + 0.5f), 4, 32, 96);
	mvWheels[eWheel_SlotH].mlValue = SnapInt((int)(mData.mvSlotSize.y + 0.5f), 4, 32, 108);
	mvWheels[eWheel_Gap].mlValue   = SnapInt((int)(mData.mvSlotsSeparation.x + 0.5f), 2, 0, 20);
	mvWheels[eWheel_DescW].mlValue = SnapInt((int)(mData.mvItemTextFrameSize.x + 0.5f), 10, 220, 540);
	mvWheels[eWheel_DescH].mlValue = SnapInt((int)(mData.mvItemTextFrameSize.y + 0.5f), 10, 60, 180);
	mvWheels[eWheel_HdrPt].mlValue   = SnapInt((int)(mData.mvFontHeader.y + 0.5f), 2, 12, 34);
	mvWheels[eWheel_TxtPt].mlValue   = SnapInt((int)(mData.mvFontDesc.y + 0.5f), 1, 10, 24);
	mvWheels[eWheel_CountPt].mlValue = SnapInt((int)(mData.mvFontLabel.y + 0.5f), 1, 10, 32);
}

void cProjectInventoryDesigner::ApplyWheelValueToData(eScrubWheelId aId, int alVal)
{
	sScrubWheel& wh = mvWheels[aId];
	int snapped = SnapInt(alVal, wh.mlStep, wh.mlMin, wh.mlMax);
	if(snapped == wh.mlValue) return;
	wh.mlValue = snapped;

	switch(aId)
	{
	case eWheel_SlotW: mData.mvSlotSize.x = (float)snapped; break;
	case eWheel_SlotH: mData.mvSlotSize.y = (float)snapped; break;
	case eWheel_Gap:   mData.mvSlotsSeparation = cVector3f((float)snapped, (float)snapped, 0.0f); break;
	case eWheel_DescW:
		mData.mvItemTextFrameSize.x = (float)snapped;
		mData.mfItemDescTextWidth   = (float)cMath::Max(160, snapped - 28);
		break;
	case eWheel_DescH:   mData.mvItemTextFrameSize.y = (float)snapped; break;
	case eWheel_HdrPt:   mData.mvFontHeader = cVector2f((float)snapped, (float)snapped); break;
	case eWheel_TxtPt:   mData.mvFontDesc   = cVector2f((float)snapped, (float)snapped); break;
	case eWheel_CountPt: mData.mvFontLabel  = cVector2f((float)snapped, (float)snapped); break;
	default: break;
	}
	RecomputeDockedPositions();
	NotifyDirty();
}

bool cProjectInventoryDesigner::Wheel_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == NULL || mpWhiteGfx == NULL || mpSet == NULL) return true;
	int id = apWidget->GetUserValue();
	if(id < 0 || id >= eWheel_Count) return true;
	const sScrubWheel& wh = mvWheels[id];
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	iFontData* pFont = mpSet->GetSkin()->GetFont(eGuiSkinFont_Default)->mpFont;

	cVector3f p = apWidget->GetGlobalPosition();
	cVector2f s = apWidget->GetSize();
	float z = p.z + 0.2f;
	bool bActive = (mlActiveWheelDrag == id);

	// Recessed dark dial capsule
	cColor bg = bActive ? cColor(pal.mAccent.r * 0.20f + 0.06f, pal.mAccent.g * 0.20f + 0.07f, pal.mAccent.b * 0.20f + 0.10f, 1.0f)
						: (wh.mbHovered ? cColor(0.11f, 0.13f, 0.17f, 1.0f) : pal.mInputWell);
	cColor rim = bActive ? pal.mAccent : (wh.mbHovered ? pal.mAccentBright : pal.mBorderStrong);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(p.x, p.y, z), s, bg);
	DrawWireRect(cVector2f(p.x, p.y), s, z + 0.08f, bActive ? 1.5f : 1.0f, rim);

	// Subtle top label + snapped numeric readout
	if(pFont)
	{
		mpSet->DrawFont(wh.msLabel, pFont, cVector3f(p.x + 6.0f, p.y + 4.0f, z + 0.10f),
						cVector2f(10.0f, 10.0f), pal.mTextMuted, eFontAlign_Left);
		mpSet->DrawFont(cString::ToStringW(wh.mlValue), pFont, cVector3f(p.x + s.x - 6.0f, p.y + 4.0f, z + 0.10f),
						cVector2f(11.2f, 11.2f), bActive ? pal.mAccentBright : pal.mTextPrimary, eFontAlign_Right);
	}

	// Chunky tactile knurled wheel track along lower half (vertical notches scroll smoothly as you drag!)
	float trackY = p.y + s.y - 16.0f;
	float trackH = 12.0f;
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(p.x + 4.0f, trackY, z + 0.04f), cVector2f(s.x - 8.0f, trackH), cColor(0.03f, 0.04f, 0.05f, 0.90f));

	float stepPx = 7.0f;
	float phase = fmodf(wh.mfTickPhase, stepPx);
	if(phase < 0.0f) phase += stepPx;
	for(float tx = p.x + 6.0f + phase; tx < p.x + s.x - 6.0f; tx += stepPx)
	{
		float normX = ((tx - p.x) / cMath::Max(1.0f, s.x)) * 2.0f - 1.0f; // -1..1
		float shade = cMath::Clamp(1.0f - normX * normX * 0.70f, 0.25f, 1.0f);
		cColor tc = bActive ? cColor(pal.mAccent.r, pal.mAccent.g, pal.mAccent.b, 0.90f * shade)
							: cColor(0.68f, 0.75f, 0.85f, (wh.mbHovered ? 0.62f : 0.38f) * shade);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(floorf(tx), trackY + 2.0f, z + 0.06f), cVector2f(2.0f, trackH - 4.0f), tc);
	}

	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectInventoryDesigner, Wheel_OnDraw);

bool cProjectInventoryDesigner::Wheel_MouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == NULL) return true;
	int id = apWidget->GetUserValue();
	if(id < 0 || id >= eWheel_Count) return true;

	if(aData.mlVal == eGuiMouseButton_WheelUp)
	{
		mvWheels[id].mfTickPhase += 4.0f;
		ApplyWheelValueToData((eScrubWheelId)id, mvWheels[id].mlValue + mvWheels[id].mlStep);
		return true;
	}
	if(aData.mlVal == eGuiMouseButton_WheelDown)
	{
		mvWheels[id].mfTickPhase -= 4.0f;
		ApplyWheelValueToData((eScrubWheelId)id, mvWheels[id].mlValue - mvWheels[id].mlStep);
		return true;
	}
	if(aData.mlVal == eGuiMouseButton_Left)
	{
		mlActiveWheelDrag   = id;
		mfWheelDragStartX   = aData.mvPos.x;
		mlWheelDragStartVal = mvWheels[id].mlValue;
		if(mpSet) mpSet->SetAttentionWidget(apWidget);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectInventoryDesigner, Wheel_MouseDown);

bool cProjectInventoryDesigner::Wheel_MouseMove(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mlActiveWheelDrag < 0 || mlActiveWheelDrag >= eWheel_Count) return true;
	sScrubWheel& wh = mvWheels[mlActiveWheelDrag];
	float dx = aData.mvPos.x - mfWheelDragStartX;
	wh.mfTickPhase = dx * 0.75f;
	int steps = (int)floorf(dx / 7.0f + (dx >= 0.0f ? 0.5f : -0.5f));
	ApplyWheelValueToData((eScrubWheelId)mlActiveWheelDrag, mlWheelDragStartVal + steps * wh.mlStep);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectInventoryDesigner, Wheel_MouseMove);

bool cProjectInventoryDesigner::Wheel_MouseUp(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mlActiveWheelDrag >= 0)
	{
		mlActiveWheelDrag = -1;
		if(mpSet && mpSet->GetAttentionWidget() == apWidget)
			mpSet->SetAttentionWidget(NULL);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectInventoryDesigner, Wheel_MouseUp);

bool cProjectInventoryDesigner::Wheel_MouseEnter(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget)
	{
		int id = apWidget->GetUserValue();
		if(id >= 0 && id < eWheel_Count) mvWheels[id].mbHovered = true;
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectInventoryDesigner, Wheel_MouseEnter);

bool cProjectInventoryDesigner::Wheel_MouseLeave(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget)
	{
		int id = apWidget->GetUserValue();
		if(id >= 0 && id < eWheel_Count) mvWheels[id].mbHovered = false;
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectInventoryDesigner, Wheel_MouseLeave);

//--------------------------------------------------------------------
// Inspector Sync & Remaining Callbacks
//--------------------------------------------------------------------

void cProjectInventoryDesigner::SyncInspectorFromData()
{
	mbSyncing = true;
	if(mpCmbElement) mpCmbElement->SetSelectedItem((int)mSelectedEl, false, false);

	bool bSide   = IsSideElement(mSelectedEl);
	bool bCenter = (mSelectedEl == eInvEl_Slots);

	if(mpLblDockRow1)     mpLblDockRow1->SetVisible(bSide);
	if(mpLblDockRow2)     mpLblDockRow2->SetVisible(bSide);
	if(mpLblCenterDock)   mpLblCenterDock->SetVisible(bCenter);
	if(mpLblAutoDockNote) mpLblAutoDockNote->SetVisible(!bSide && !bCenter);

	for(int i = 0; i < 3; ++i)
	{
		if(mvBtnSide[i])
		{
			mvBtnSide[i]->SetVisible(bSide);
			mvBtnSide[i]->SetEnabled(bSide);
			mvBtnSide[i]->SetPressed(bSide && mData.mvSide[mSelectedEl] == (eDockSide)i, false);
		}
		if(mvBtnRow[i])
		{
			bool bRowActive = (bSide && mData.mvSide[mSelectedEl] != eDockSide_Hidden);
			mvBtnRow[i]->SetVisible(bSide);
			mvBtnRow[i]->SetEnabled(bRowActive);
			mvBtnRow[i]->SetPressed(bRowActive && mData.mvRow[mSelectedEl] == (eDockRow)i, false);
		}
		if(mvBtnCenterDock[i])
		{
			mvBtnCenterDock[i]->SetVisible(bCenter);
			mvBtnCenterDock[i]->SetEnabled(bCenter);
			mvBtnCenterDock[i]->SetPressed(bCenter && mData.mCenterDock == (eCenterDock)i, false);
		}
	}

	if(mpBtnInstall2000s)
		mpBtnInstall2000s->SetText(bSide ? _W("Modern Icon") : _W("Modern Icons"));
	if(mpBtnSwapIcon)  mpBtnSwapIcon->SetEnabled(bSide);
	if(mpBtnResetIcon) mpBtnResetIcon->SetEnabled(bSide);
	if(mpBtnClearBg)   mpBtnClearBg->SetEnabled(mData.mbHasCustomBg);

	bool bIsTinder = (mSelectedEl == eInvEl_Tinderboxes);
	if(mpLblCountPos) mpLblCountPos->SetVisible(bIsTinder);
	for(int i = 0; i < 9; ++i)
	{
		if(mvBtnCountAnchor[i])
		{
			mvBtnCountAnchor[i]->SetVisible(bIsTinder);
			mvBtnCountAnchor[i]->SetEnabled(bIsTinder);
			mvBtnCountAnchor[i]->SetPressed(bIsTinder && mData.mlTinderboxCountAnchor == i, false);
		}
	}
	if(mvWheels[eWheel_CountPt].mpFrame)
		mvWheels[eWheel_CountPt].mpFrame->SetVisible(bIsTinder);

	UpdateInnerLayout();

	for(int i = 0; i < eFrameStyle_Count; ++i)
		if(mvBtnFrameStyle[i]) mvBtnFrameStyle[i]->SetPressed((int)mData.mFrameStyle == i, false);

	const sElementStyle& st = mData.mvStyle[mSelectedEl];
	if(mpSldOutlineWidth) mpSldOutlineWidth->SetValue(st.mlOutlineWidth, false);
	if(mpLblOutlinePx)    mpLblOutlinePx->SetText(cString::ToStringW(st.mlOutlineWidth) + _W(" px"));

	if(mpSldRows)       mpSldRows->SetValue(cMath::Clamp(mData.mlSlotsRows - 3, 0, 3), false);
	if(mpSldCols)       mpSldCols->SetValue(cMath::Clamp(mData.mlSlotsColumns - 1, 0, 7), false);
	if(mpLblRowsVal)    mpLblRowsVal->SetText(_W("Rows: ") + cString::ToStringW(mData.mlSlotsRows));
	if(mpLblColsVal)    mpLblColsVal->SetText(_W("Cols: ") + cString::ToStringW(mData.mlSlotsColumns));
	if(mpLblTotalSlots) mpLblTotalSlots->SetText(cString::ToStringW(mData.mlSlotsRows * mData.mlSlotsColumns) + _W(" slots"));
	if(mpChkDrawGrid)   mpChkDrawGrid->SetChecked(mData.mbSlotsDrawGrid, false);

	SyncWheelsFromData();
	UpdateColorSwatches();
	mbSyncing = false;
}

void cProjectInventoryDesigner::UpdateColorSwatches()
{
	const sElementStyle& st = mData.mvStyle[mSelectedEl];
	if(mpSwatchOutline) mpSwatchOutline->SetBackGroundColor(cColor(st.mOutlineColor.r, st.mOutlineColor.g, st.mOutlineColor.b, 1.0f));
	if(mpSwatchBacklit) mpSwatchBacklit->SetBackGroundColor(cColor(st.mBacklitColor.r, st.mBacklitColor.g, st.mBacklitColor.b, 1.0f));
	if(mpSwatchSlotBg)  mpSwatchSlotBg->SetBackGroundColor(cColor(mData.mSlotColor.r, mData.mSlotColor.g, mData.mSlotColor.b, 1.0f));
	if(mpSwatchGridCol) mpSwatchGridCol->SetBackGroundColor(cColor(mData.mSlotsGridColor.r, mData.mSlotsGridColor.g, mData.mSlotsGridColor.b, 1.0f));
}

void cProjectInventoryDesigner::NotifyDirty()
{
	mbStylesModified = true;
	if(mpFcOwner) mpFcOwner->NotifyChildDirty();
}

bool cProjectInventoryDesigner::ToolbarChk_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpChkDockGuides)   mbShowDockGuides    = mpChkDockGuides->IsChecked();
	if(mpChkHoverPreview) mbAlwaysShowBacklit = mpChkHoverPreview->IsChecked();
	if(mpChkSampleItems)  mbShowSampleItems   = mpChkSampleItems->IsChecked();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectInventoryDesigner, ToolbarChk_Changed);

bool cProjectInventoryDesigner::BtnCycleStage_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	mlPreviewStageIdx = (mlPreviewStageIdx + 3) % 4; // 100 -> 75 -> 50 -> 25 -> 100
	if(mpBtnCycleStage)
		mpBtnCycleStage->SetText(tWString(kStageSuffixes[mlPreviewStageIdx]) + _W("%"));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectInventoryDesigner, BtnCycleStage_Pressed);

bool cProjectInventoryDesigner::BtnAllStages_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	mbShowAllStagesOverlay = !mbShowAllStagesOverlay;
	if(mpBtnAllStages) mpBtnAllStages->SetPressed(mbShowAllStagesOverlay, false);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectInventoryDesigner, BtnAllStages_Pressed);

bool cProjectInventoryDesigner::BtnSetBg_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(!mbHasFC || mpSet == NULL) return true;
	mvBgPickerFiles.clear();
	tWString sStart = cString::AddSlashAtEndW(mProject.msRootDir) + _W("graphics/");
	if(!cPlatform::FolderExists(sStart)) sStart = mpEditor->GetWorkingDir();

	cGuiPopUpFilePicker* pPick = mpSet->CreatePopUpLoadFilePicker(mvBgPickerFiles, false, sStart, false, this, kGuiCallback(BgPicker_Callback));
	if(pPick)
	{
		pPick->AddCategory(_W("TGA / DDS (800x600 rec.)"), _W("*.tga;*.dds"));
		pPick->AddCategory(_W("All Images (800x600 rec.)"), _W("*.tga;*.dds;*.png;*.bmp;*.jpg"));
		pPick->AddCategory(_W("All Files"), _W("*.*"));
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectInventoryDesigner, BtnSetBg_Pressed);

bool cProjectInventoryDesigner::BgPicker_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal != 1 || mvBgPickerFiles.empty() || !mbHasFC) return true;
	int sw = 0, sh = 0; std::vector<unsigned char> vSrc;
	if(!LoadImageAsRgba(mvBgPickerFiles[0], sw, sh, vSrc))
	{
		if(mpProjOwner) mpProjOwner->NotifyExternalStatus(_W("Could not decode background image (use .tga, .dds, .png, or .bmp)"), true, false);
		return true;
	}

	tWString sSrcDir = cString::AddSlashAtEndW(cString::ReplaceCharToW(mProject.msRootDir, _W("\\"), _W("/"))) + _W("graphics/inventory/_designer_src/");
	CreateDirRecursiveLocal(sSrcDir);
	std::vector<unsigned char> vFit;
	ResizeRgbaFit(vSrc, sw, sh, 800, 600, 0, vFit);
	SaveRgbaToTga(sSrcDir + _W("inventory_custom_bg.tga"), 800, 600, vFit);

	mData.mbHasCustomBg = true;
	ReloadPreviewTextures();
	SyncInspectorFromData();
	NotifyDirty();
	if(mpProjOwner)
		mpProjOwner->NotifyExternalStatus(_W("Loaded custom 800x600 Inventory Background: ") + cString::GetFileNameW(mvBgPickerFiles[0]) + _W(" (click 'Save FC Configs' to apply in-game!)"), false, true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectInventoryDesigner, BgPicker_Callback);

bool cProjectInventoryDesigner::BtnClearBg_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(!mbHasFC) return true;
	tWString sSrc = cString::AddSlashAtEndW(cString::ReplaceCharToW(mProject.msRootDir, _W("\\"), _W("/"))) + _W("graphics/inventory/_designer_src/inventory_custom_bg.tga");
	if(cPlatform::FileExists(sSrc)) cPlatform::RemoveFile(sSrc);
	mData.mbHasCustomBg = false;
	ReloadPreviewTextures();
	SyncInspectorFromData();
	NotifyDirty();
	if(mpProjOwner) mpProjOwner->NotifyExternalStatus(_W("Cleared custom inventory background (restored default blurred backdrop)"), false, true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectInventoryDesigner, BtnClearBg_Pressed);

bool cProjectInventoryDesigner::BtnResetAll_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	mData.SetDefaults();
	RecomputeDockedPositions();

	if(mbHasFC && !mProject.msRootDir.empty())
	{
		tWString sInvDir = cString::AddSlashAtEndW(cString::ReplaceCharToW(mProject.msRootDir, _W("\\"), _W("/"))) + _W("graphics/inventory/");
		tWString sSrcDir = sInvDir + _W("_designer_src/");
		auto RmBoth = [&](const tWString& fn) {
			if(cPlatform::FileExists(sInvDir + fn)) cPlatform::RemoveFile(sInvDir + fn);
			if(cPlatform::FileExists(sSrcDir + fn)) cPlatform::RemoveFile(sSrcDir + fn);
		};
		for(int i = 0; i < 4; ++i)
		{
			RmBoth(_W("inventory_health_") + tWString(kStageSuffixes[i]) + _W(".tga"));
			RmBoth(_W("inventory_health_glow_") + tWString(kStageSuffixes[i]) + _W(".tga"));
			RmBoth(_W("inventory_sanity_") + tWString(kStageSuffixes[i]) + _W(".tga"));
			RmBoth(_W("inventory_sanity_glow_") + tWString(kStageSuffixes[i]) + _W(".tga"));
		}
		RmBoth(_W("inventory_oil_bg.tga"));
		RmBoth(_W("inventory_oil_fg.tga"));
		RmBoth(_W("inventory_oil_liquid.tga"));
		RmBoth(_W("inventory_oil_bubble_1.tga"));
		RmBoth(_W("inventory_oil_bubble_2.tga"));
		RmBoth(_W("inventory_oil_bubble_3.tga"));
		RmBoth(_W("inventory_journal.tga"));
		RmBoth(_W("inventory_journal_mouse_over.tga"));
		RmBoth(_W("inventory_tinderboxes.tga"));
		RmBoth(_W("inventory_slot_hover.tga"));
		RmBoth(_W("inventory_custom_bg.tga"));
		RemoveCustomFrameOverrides(sInvDir);

		tWString sCfg = GetDesignerConfigPath();
		if(!sCfg.empty() && cPlatform::FileExists(sCfg)) cPlatform::RemoveFile(sCfg);
		ReloadPreviewTextures();
	}

	SyncInspectorFromData();
	NotifyDirty();
	if(mpProjOwner) mpProjOwner->NotifyExternalStatus(_W("Reset Inventory Designer to defaults (click 'Save FC Configs' to write menu.cfg)"), false, true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectInventoryDesigner, BtnResetAll_Pressed);

bool cProjectInventoryDesigner::ElemSelect_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing || mpCmbElement == NULL) return true;
	int sel = mpCmbElement->GetSelectedItem();
	if(sel >= 0 && sel < eInvEl_Count)
	{
		mSelectedEl = (eInvElement)sel;
		SyncInspectorFromData();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectInventoryDesigner, ElemSelect_Changed);

bool cProjectInventoryDesigner::SideDockBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == NULL || !IsSideElement(mSelectedEl)) return true;
	eDockSide newSide = (eDockSide)cMath::Clamp(apWidget->GetUserValue(), 0, 2);
	AssignSideDock(mSelectedEl, newSide, mData.mvRow[mSelectedEl]);
	SyncInspectorFromData();
	NotifyDirty();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectInventoryDesigner, SideDockBtn_Pressed);

bool cProjectInventoryDesigner::RowDockBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == NULL || !IsSideElement(mSelectedEl)) return true;
	if(mData.mvSide[mSelectedEl] == eDockSide_Hidden) mData.mvSide[mSelectedEl] = eDockSide_Left;
	eDockRow newRow = (eDockRow)cMath::Clamp(apWidget->GetUserValue(), 0, 2);
	AssignSideDock(mSelectedEl, mData.mvSide[mSelectedEl], newRow);
	SyncInspectorFromData();
	NotifyDirty();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectInventoryDesigner, RowDockBtn_Pressed);

bool cProjectInventoryDesigner::CenterDockBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == NULL) return true;
	mData.mCenterDock = (eCenterDock)cMath::Clamp(apWidget->GetUserValue(), 0, 2);
	RecomputeDockedPositions();
	SyncInspectorFromData();
	NotifyDirty();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectInventoryDesigner, CenterDockBtn_Pressed);

bool cProjectInventoryDesigner::CountAnchorBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == NULL) return true;
	mData.mlTinderboxCountAnchor = cMath::Clamp(apWidget->GetUserValue(), 0, 8);
	SyncInspectorFromData();
	NotifyDirty();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectInventoryDesigner, CountAnchorBtn_Pressed);

bool cProjectInventoryDesigner::BtnInstall2000sIcon_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(Install2000sIconsForTarget(mSelectedEl))
	{
		if(mpProjOwner)
		{
			tWString sMsg = IsSideElement(mSelectedEl)
				? (_W("Installed Modern icon for ") + tWString(kElemNames[mSelectedEl]) + _W(" (click 'All Stages' to inspect every stage!)"))
				: _W("Installed all 5 Modern icons (Anatomical Heart, Foggy Eye, Matchbox, 5-Bar Duracell Battery, Notebook+Pencil)!");
			mpProjOwner->NotifyExternalStatus(sMsg, false, true);
		}
	}
	else if(mpProjOwner)
	{
		mpProjOwner->NotifyExternalStatus(_W("Could not locate bundled assets/inventory_icons/modern_2005/ folder"), true, false);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectInventoryDesigner, BtnInstall2000sIcon_Pressed);

bool cProjectInventoryDesigner::BtnSwapIcon_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(!mbHasFC || mpSet == NULL || !IsSideElement(mSelectedEl)) return true;
	mvIconPickerFiles.clear();
	tWString sStart = cString::AddSlashAtEndW(mProject.msRootDir) + _W("graphics/");
	if(!cPlatform::FolderExists(sStart)) sStart = mpEditor->GetWorkingDir();

	cGuiPopUpFilePicker* pPick = mpSet->CreatePopUpLoadFilePicker(mvIconPickerFiles, false, sStart, false, this, kGuiCallback(IconPicker_Callback));
	if(pPick)
	{
		pPick->AddCategory(_W("TGA / DDS Textures"), _W("*.tga;*.dds"));
		pPick->AddCategory(_W("All Images"), _W("*.tga;*.dds;*.png;*.bmp;*.jpg"));
		pPick->AddCategory(_W("All Files"), _W("*.*"));
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectInventoryDesigner, BtnSwapIcon_Pressed);

bool cProjectInventoryDesigner::IconPicker_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal != 1 || mvIconPickerFiles.empty() || !mbHasFC || !IsSideElement(mSelectedEl)) return true;

	int sw = 0, sh = 0;
	std::vector<unsigned char> vSrcRgba;
	if(!LoadImageAsRgba(mvIconPickerFiles[0], sw, sh, vSrcRgba))
	{
		if(mpProjOwner) mpProjOwner->NotifyExternalStatus(_W("Could not decode image file (try .tga, .dds, .png, or .bmp)"), true, false);
		return true;
	}

	tWString sFcRoot = cString::AddSlashAtEndW(cString::ReplaceCharToW(mProject.msRootDir, _W("\\"), _W("/")));
	tWString sInvDir = sFcRoot + _W("graphics/inventory/");
	tWString sSrcDir = sInvDir + _W("_designer_src/");
	CreateDirRecursiveLocal(sSrcDir);

	int tw = 88, th = 88;
	if(mSelectedEl == eInvEl_Oil)              { tw = 64; th = 98; }
	else if(mSelectedEl == eInvEl_Journal)     { tw = 84; th = 84; }
	else if(mSelectedEl == eInvEl_Tinderboxes) { tw = 82; th = 82; }

	std::vector<unsigned char> vFit;
	ResizeRgbaFit(vSrcRgba, sw, sh, tw, th, 2, vFit);

	if(mSelectedEl == eInvEl_Health || mSelectedEl == eInvEl_Sanity)
	{
		tWString sBase = (mSelectedEl == eInvEl_Health) ? _W("inventory_health_") : _W("inventory_sanity_");
		static const float kDim[4] = { 0.62f, 0.76f, 0.88f, 1.00f };
		for(int s = 0; s < 4; ++s)
		{
			std::vector<unsigned char> vStage = vFit;
			if(kDim[s] < 0.99f)
			{
				for(size_t i = 0; i < vStage.size(); i += 4)
				{
					vStage[i + 0] = (unsigned char)((float)vStage[i + 0] * kDim[s]);
					vStage[i + 1] = (unsigned char)((float)vStage[i + 1] * kDim[s]);
					vStage[i + 2] = (unsigned char)((float)vStage[i + 2] * kDim[s]);
				}
			}
			SaveRgbaToTga(sSrcDir + sBase + tWString(kStageSuffixes[s]) + _W(".tga"), tw, th, vStage);
			SaveRgbaToTga(sInvDir + sBase + tWString(kStageSuffixes[s]) + _W(".tga"), tw, th, vStage);
		}
	}
	else if(mSelectedEl == eInvEl_Oil)
	{
		SaveRgbaToTga(sSrcDir + _W("inventory_oil_fg.tga"), tw, th, vFit);
		SaveRgbaToTga(sInvDir + _W("inventory_oil_fg.tga"), tw, th, vFit);
	}
	else if(mSelectedEl == eInvEl_Journal)
	{
		SaveRgbaToTga(sSrcDir + _W("inventory_journal.tga"), tw, th, vFit);
		SaveRgbaToTga(sInvDir + _W("inventory_journal.tga"), tw, th, vFit);
	}
	else if(mSelectedEl == eInvEl_Tinderboxes)
	{
		SaveRgbaToTga(sSrcDir + _W("inventory_tinderboxes.tga"), tw, th, vFit);
		SaveRgbaToTga(sInvDir + _W("inventory_tinderboxes.tga"), tw, th, vFit);
	}

	mData.mvStyle[mSelectedEl].mbHasCustomIcon = true;
	ReloadPreviewTextures();
	NotifyDirty();
	if(mpProjOwner)
		mpProjOwner->NotifyExternalStatus(_W("Swapped ") + tWString(kElemNames[mSelectedEl]) + _W(" from ") + cString::GetFileNameW(mvIconPickerFiles[0]), false, true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectInventoryDesigner, IconPicker_Callback);

bool cProjectInventoryDesigner::BtnResetIcon_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(!mbHasFC || !IsSideElement(mSelectedEl)) return true;
	tWString sInvDir = cString::AddSlashAtEndW(cString::ReplaceCharToW(mProject.msRootDir, _W("\\"), _W("/"))) + _W("graphics/inventory/");
	tWString sSrcDir = sInvDir + _W("_designer_src/");
	auto Rm = [&](const tWString& fn) {
		if(cPlatform::FileExists(sInvDir + fn)) cPlatform::RemoveFile(sInvDir + fn);
		if(cPlatform::FileExists(sSrcDir + fn)) cPlatform::RemoveFile(sSrcDir + fn);
	};

	if(mSelectedEl == eInvEl_Health || mSelectedEl == eInvEl_Sanity)
	{
		tWString sBase = (mSelectedEl == eInvEl_Health) ? _W("inventory_health_") : _W("inventory_sanity_");
		for(int i = 0; i < 4; ++i) Rm(sBase + tWString(kStageSuffixes[i]) + _W(".tga"));
	}
	else if(mSelectedEl == eInvEl_Oil)
	{
		Rm(_W("inventory_oil_bg.tga")); Rm(_W("inventory_oil_fg.tga")); Rm(_W("inventory_oil_liquid.tga"));
		Rm(_W("inventory_oil_bubble_1.tga")); Rm(_W("inventory_oil_bubble_2.tga")); Rm(_W("inventory_oil_bubble_3.tga"));
	}
	else if(mSelectedEl == eInvEl_Journal)     Rm(_W("inventory_journal.tga"));
	else if(mSelectedEl == eInvEl_Tinderboxes) Rm(_W("inventory_tinderboxes.tga"));

	mData.mvStyle[mSelectedEl].mbHasCustomIcon = false;
	ReloadPreviewTextures();
	NotifyDirty();
	if(mpProjOwner) mpProjOwner->NotifyExternalStatus(_W("Restored stock icon for ") + tWString(kElemNames[mSelectedEl]), false, true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectInventoryDesigner, BtnResetIcon_Pressed);

bool cProjectInventoryDesigner::FrameStyleBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == NULL) return true;
	int st = cMath::Clamp(apWidget->GetUserValue(), 0, (int)eFrameStyle_Count - 1);
	mData.mFrameStyle = (eFrameStyle)st;
	for(int i = 0; i < eFrameStyle_Count; ++i)
		if(mvBtnFrameStyle[i]) mvBtnFrameStyle[i]->SetPressed(i == st, false);
	RebuildLiveFramePreviewTextures();
	NotifyDirty();
	if(mpProjOwner)
		mpProjOwner->NotifyExternalStatus(_W("Frame Style set to '") + tWString(kFrameStyleLabels[st]) + _W("' (auto-scales to any Rows x Cols!)"), false, true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectInventoryDesigner, FrameStyleBtn_Pressed);

bool cProjectInventoryDesigner::OutlineSlider_Moved(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing || mpSldOutlineWidth == NULL) return true;
	int w = cMath::Clamp(mpSldOutlineWidth->GetValue(), 0, 10);
	mData.mvStyle[mSelectedEl].mlOutlineWidth = w;
	if(mpLblOutlinePx) mpLblOutlinePx->SetText(cString::ToStringW(w) + _W(" px"));
	if(mData.mFrameStyle != eFrameStyle_Clean && mData.mFrameStyle != eFrameStyle_VanillaVines)
		RebuildLiveFramePreviewTextures();
	NotifyDirty();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectInventoryDesigner, OutlineSlider_Moved);

bool cProjectInventoryDesigner::ColorBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == NULL || mpSet == NULL) return true;
	mlActiveColorTarget = apWidget->GetUserValue();
	if(mlActiveColorTarget == 0)      mTempPickColor = mData.mvStyle[mSelectedEl].mOutlineColor;
	else if(mlActiveColorTarget == 1) mTempPickColor = mData.mvStyle[mSelectedEl].mBacklitColor;
	else if(mlActiveColorTarget == 2) mTempPickColor = mData.mSlotColor;
	else                              mTempPickColor = mData.mSlotsGridColor;

	cVector2f vSc = mpSet->GetVirtualSize();
	mpSet->CreatePopUpColorPicker(&mTempPickColor, cVector3f(cMath::Max(40.0f, vSc.x * 0.5f - 180.0f), 140.0f, 60.0f),
								  this, kGuiCallback(ColorPicker_Picked));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectInventoryDesigner, ColorBtn_Pressed);

bool cProjectInventoryDesigner::ColorPicker_Picked(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mlActiveColorTarget == 0)      mData.mvStyle[mSelectedEl].mOutlineColor = mTempPickColor;
	else if(mlActiveColorTarget == 1) mData.mvStyle[mSelectedEl].mBacklitColor = mTempPickColor;
	else if(mlActiveColorTarget == 2) mData.mSlotColor = mTempPickColor;
	else                              mData.mSlotsGridColor = mTempPickColor;
	UpdateColorSwatches();
	if(mlActiveColorTarget == 0 && mData.mFrameStyle != eFrameStyle_Clean && mData.mFrameStyle != eFrameStyle_VanillaVines)
		RebuildLiveFramePreviewTextures();
	NotifyDirty();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectInventoryDesigner, ColorPicker_Picked);

bool cProjectInventoryDesigner::BtnCopyStyleAll_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	const sElementStyle src = mData.mvStyle[mSelectedEl];
	for(int i = 0; i < eInvEl_Count; ++i)
	{
		mData.mvStyle[i].mlOutlineWidth = src.mlOutlineWidth;
		mData.mvStyle[i].mOutlineColor  = src.mOutlineColor;
		mData.mvStyle[i].mBacklitColor  = src.mBacklitColor;
	}
	UpdateColorSwatches();
	if(mData.mFrameStyle != eFrameStyle_Clean && mData.mFrameStyle != eFrameStyle_VanillaVines)
		RebuildLiveFramePreviewTextures();
	NotifyDirty();
	if(mpProjOwner) mpProjOwner->NotifyExternalStatus(_W("Applied outline width, outline color & hover backlit color to all elements!"), false, true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectInventoryDesigner, BtnCopyStyleAll_Pressed);

bool cProjectInventoryDesigner::GridSlider_Moved(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing) return true;
	if(mpSldRows) mData.mlSlotsRows    = cMath::Clamp(mpSldRows->GetValue() + 3, 3, 6);
	if(mpSldCols) mData.mlSlotsColumns = cMath::Clamp(mpSldCols->GetValue() + 1, 1, 8);
	if(mpLblRowsVal)    mpLblRowsVal->SetText(_W("Rows: ") + cString::ToStringW(mData.mlSlotsRows));
	if(mpLblColsVal)    mpLblColsVal->SetText(_W("Cols: ") + cString::ToStringW(mData.mlSlotsColumns));
	if(mpLblTotalSlots) mpLblTotalSlots->SetText(cString::ToStringW(mData.mlSlotsRows * mData.mlSlotsColumns) + _W(" slots"));
	RecomputeDockedPositions();
	NotifyDirty();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectInventoryDesigner, GridSlider_Moved);

bool cProjectInventoryDesigner::GridChk_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncing) return true;
	if(mpChkDrawGrid) mData.mbSlotsDrawGrid = mpChkDrawGrid->IsChecked();
	NotifyDirty();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectInventoryDesigner, GridChk_Changed);
