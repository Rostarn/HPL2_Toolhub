/*
 * Copyright © 2009-2020 Frictional Games
 * 
 * This file is part of Amnesia: The Dark Descent.
 * 
 * Amnesia: The Dark Descent is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version. 

 * Amnesia: The Dark Descent is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 * 
 * You should have received a copy of the GNU General Public License
 * along with Amnesia: The Dark Descent.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "gui/WidgetTabFrame.h"

#include "gui/GuiTypes.h"

#include "gui/Widget.h"
#include "gui/WidgetFrame.h"
#include "gui/WidgetButton.h"
#include "gui/GuiGfxElement.h"

#include "gui/Gui.h"
#include "gui/GuiSet.h"
#include "gui/GuiSkin.h"

#include "graphics/FontData.h"

#include "math/Math.h"



namespace hpl
{

	//////////////////////////////////////////////////////////////////
	// Tab Label
	//////////////////////////////////////////////////////////////////

	//-------------------------------------------------------------------
	//-------------------------------------------------------------------
	//-------------------------------------------------------------------

	//////////////////////////////////////////////////////////////////
	// CONSTRUCTORS
	//////////////////////////////////////////////////////////////////


	//-------------------------------------------------------------------

	cWidgetTabLabel::cWidgetTabLabel(cGuiSet* apSet, cGuiSkin* apSkin) : iWidget(eWidgetType_TabLabel, apSet, apSkin)
	{
		mpGfxIcon = NULL;

		LoadGraphics();
	}

	//-------------------------------------------------------------------

	cWidgetTabLabel::~cWidgetTabLabel()
	{
	}

	//-------------------------------------------------------------------

	//////////////////////////////////////////////////////////////////
	// PROTECTED METHODS
	//////////////////////////////////////////////////////////////////

	
	bool cWidgetTabLabel::OnMouseDown(const cGuiMessageData& aData)
	{
		cWidgetTabFrame* pFrame = mpParentTab->mpParentTabFrame;
		
		if(pFrame->mlTabsPerRow <= 0)
		{
			int lGuard = (int)pFrame->mvTabs.size() + 2;
			while (mvPosition.x + mvSize.x > pFrame->mvSize.x && lGuard-- > 0)
			{
				float fPrevX = mvPosition.x;
				pFrame->ArrowButton_Pressed(pFrame->mvArrowButtons[1], cGuiMessageData());
				if(mvPosition.x >= fPrevX)
					break;
			}
		}

		mpParentTab->GetParentTabFrame()->SetTabOnTop(mpParentTab);

		return true;
	}

	//-------------------------------------------------------------------

	void cWidgetTabLabel::OnChangeText()
	{
		cWidgetTabFrame* pTabFrame = mpParentTab->mpParentTabFrame;
		if(pTabFrame->mlTabsPerRow > 0)
			return;

		bool bModern = (mpSkin && mpSkin->IsModernDarkTheme());
		float fBordersWidth = pTabFrame->mvGfxTabLabelBorders[0]->GetImageSize().x + 
								pTabFrame->mvGfxTabLabelBorders[1]->GetImageSize().x;
		float fPadL = bModern ? cMath::Max(pTabFrame->mfTextLeftPadding, 9.0f) : pTabFrame->mfTextLeftPadding;
		float fPadR = bModern ? cMath::Max(pTabFrame->mfTextRightPadding, 9.0f) : pTabFrame->mfTextRightPadding;
		float fNewWidth = mpDefaultFontType->GetLength(mpDefaultFont->mvSize, msText.c_str()) + 
								fPadL + fPadR + fBordersWidth;

		if(mpGfxIcon!=NULL)
		{
			fNewWidth += mpGfxIcon->GetImageSize().x + 2*pTabFrame->mfIconPadding;
		}

		SetSize(cVector2f(fNewWidth,mvSize.y));
	}

	//-------------------------------------------------------------------

	bool cWidgetTabLabel::OnGetUINavFocus(const cGuiMessageData& aData)
	{
		mpParentTab->GetParentTabFrame()->SetTabOnTop(this->mpParentTab);

		return true;
	}

	//-------------------------------------------------------------------

	void cWidgetTabLabel::OnDraw(float afTimeStep, cGuiClipRegion* apClipRegion)
	{
		cWidgetTabFrame* pTabFrame = mpParentTab->mpParentTabFrame;
		bool bModern = (mpSkin && mpSkin->IsModernDarkTheme());
		bool bOnTop = mpParentTab->IsOnTop();

		if(bModern)
		{
			const cGuiSkinThemeColors& tc = mpSkin->GetThemeColors();
			cColor colAccent = mpParentTab->mbUseAccentColor ? mpParentTab->mAccentColor : tc.mAccent;
			bool bMulti = (pTabFrame->mlTabsPerRow > 0);
			bool bHover = GetMouseIsOver();
			cVector3f vPos = GetGlobalPosition();

			float fTopInset = (!bMulti && !bOnTop) ? 2.0f : 0.0f;
			cVector3f vBoxPos = vPos + cVector3f(0.0f, fTopInset, 0.05f);
			cVector2f vBoxSz(mvSize.x, cMath::Max(4.0f, mvSize.y - fTopInset));

			if(bOnTop)
			{
				cColor colBG = bMulti ? tc.mCardSurface : tc.mPanelSurface;
				mpSet->DrawGfx(cGui::mpGfxRect, vBoxPos, vBoxSz, colBG);
				// Subtle colored top tint wash
				mpSet->DrawGfx(cGui::mpGfxRect, vBoxPos + cVector3f(1, 1, 0.02f),
					cVector2f(vBoxSz.x - 2.0f, bMulti ? (vBoxSz.y - 2.0f) : (vBoxSz.y * 0.55f)),
					cColor(colAccent.r, colAccent.g, colAccent.b, bMulti ? 0.18f : 0.13f));

				// Crisp active borders
				cColor colEdge = bMulti ? cColor(colAccent.r, colAccent.g, colAccent.b, 0.72f) : tc.mBorderStrong;
				mpSet->DrawGfx(cGui::mpGfxRect, vBoxPos + cVector3f(0, 0, 0.04f), cVector2f(1.0f, vBoxSz.y), colEdge);
				mpSet->DrawGfx(cGui::mpGfxRect, vBoxPos + cVector3f(vBoxSz.x - 1.0f, 0, 0.04f), cVector2f(1.0f, vBoxSz.y), colEdge);
				if(bMulti)
					mpSet->DrawGfx(cGui::mpGfxRect, vBoxPos + cVector3f(0, vBoxSz.y - 1.0f, 0.04f), cVector2f(vBoxSz.x, 1.0f), colEdge);
				else
					mpSet->DrawGfx(cGui::mpGfxRect, vBoxPos + cVector3f(1, vBoxSz.y - 1.0f, 0.08f), cVector2f(vBoxSz.x - 2.0f, 2.0f), tc.mPanelSurface);

				// Bold glowing top accent bar
				mpSet->DrawGfx(cGui::mpGfxRect, vBoxPos + cVector3f(0, 0, 0.06f), cVector2f(vBoxSz.x, 2.5f), colAccent);
			}
			else
			{
				cColor colBG = bHover ? tc.mCardSurface : tc.mHeaderBar;
				cColor colEdge = bHover ? tc.mBorderStrong : tc.mBorderSubtle;
				mpSet->DrawGfx(cGui::mpGfxRect, vBoxPos, vBoxSz, colBG);
				if(bHover)
				{
					mpSet->DrawGfx(cGui::mpGfxRect, vBoxPos + cVector3f(1, 1, 0.02f),
						vBoxSz - cVector2f(2.0f, 2.0f), cColor(colAccent.r, colAccent.g, colAccent.b, 0.09f));
				}

				// Hairline card border
				mpSet->DrawGfx(cGui::mpGfxRect, vBoxPos + cVector3f(0, 0, 0.04f), cVector2f(vBoxSz.x, 1.0f), colEdge);
				mpSet->DrawGfx(cGui::mpGfxRect, vBoxPos + cVector3f(0, 0, 0.04f), cVector2f(1.0f, vBoxSz.y), colEdge);
				mpSet->DrawGfx(cGui::mpGfxRect, vBoxPos + cVector3f(vBoxSz.x - 1.0f, 0, 0.04f), cVector2f(1.0f, vBoxSz.y), colEdge);
				mpSet->DrawGfx(cGui::mpGfxRect, vBoxPos + cVector3f(0, vBoxSz.y - 1.0f, 0.04f), cVector2f(vBoxSz.x, 1.0f), colEdge);

				// Subtle category indicator stripe (left edge for multi-row pills, top bar on hover)
				if(bMulti)
				{
					mpSet->DrawGfx(cGui::mpGfxRect, vBoxPos + cVector3f(1.0f, 4.0f, 0.06f),
						cVector2f(2.5f, cMath::Max(4.0f, vBoxSz.y - 8.0f)),
						cColor(colAccent.r, colAccent.g, colAccent.b, bHover ? 0.88f : 0.48f));
				}
				else if(bHover)
				{
					mpSet->DrawGfx(cGui::mpGfxRect, vBoxPos + cVector3f(1.0f, 0.0f, 0.06f),
						cVector2f(vBoxSz.x - 2.0f, 2.0f), cColor(colAccent.r, colAccent.g, colAccent.b, 0.55f));
				}
			}

			float fTextY = vBoxPos.y + (vBoxSz.y - mvDefaultFontSize.y) * 0.5f + (bOnTop ? 0.5f : 0.0f);
			cColor textCol = bOnTop
				? tc.mTextTitle
				: (bHover ? tc.mTextTitle : tc.mTextMuted);

			if(mpGfxIcon != NULL)
			{
				float fIconW = mpGfxIcon->GetImageSize().x;
				float fTextW = mpDefaultFontType ? mpDefaultFontType->GetLength(mvDefaultFontSize, msText.c_str()) : 0.0f;
				float fTotalW = fIconW + 4.0f + fTextW;
				float fStartX = vBoxPos.x + (vBoxSz.x - fTotalW) * 0.5f;
				mpSet->DrawGfx(mpGfxIcon, cVector3f(fStartX, vBoxPos.y + (vBoxSz.y - mpGfxIcon->GetImageSize().y) * 0.5f, vPos.z + 0.2f));
				DrawDefaultText(msText, cVector3f(fStartX + fIconW + 4.0f, fTextY, vPos.z + 0.2f), eFontAlign_Left, textCol);
			}
			else
			{
				DrawDefaultText(msText, cVector3f(vBoxPos.x + vBoxSz.x * 0.5f, fTextY, vPos.z + 0.2f), eFontAlign_Center, textCol);
			}
			return;
		}

		float fTextY = 2.0f;
		cVector3f vTextPos = GetGlobalPosition() + cVector3f(pTabFrame->mfTextLeftPadding, fTextY, 0.2f);
		cGuiGfxElement* pBG = bOnTop ? pTabFrame->mpGfxTabLabelBGActive : pTabFrame->mpGfxTabLabelBG;

		if(mpGfxIcon!=NULL)
		{
			vTextPos.x += 2*pTabFrame->mfIconPadding + mpGfxIcon->GetImageSize().x;
		}

		DrawDefaultText(msText, vTextPos, eFontAlign_Left, mDefaultFontColor);
		DrawBordersAndCorners(pBG, 
								pTabFrame->mvGfxTabLabelBorders, 
								pTabFrame->mvGfxTabLabelCorners, GetGlobalPosition(), mvSize);
	}

	//-------------------------------------------------------------------

	void cWidgetTabLabel::OnLoadGraphics()
	{
		// TODO : Add nice gfx here
		
		// Debug
		//mpGfxIcon = mvGfxCorners[0];
	}

	//-------------------------------------------------------------------
	//-------------------------------------------------------------------
	//-------------------------------------------------------------------
	
	//////////////////////////////////////////////////////////////////
	// Tab
	//////////////////////////////////////////////////////////////////

	//-------------------------------------------------------------------
	//-------------------------------------------------------------------
	//-------------------------------------------------------------------

	//////////////////////////////////////////////////////////////////
	// CONSTRUCTORS
	//////////////////////////////////////////////////////////////////


	cWidgetTab::cWidgetTab(cWidgetTabFrame* apParent) : iWidget(eWidgetType_Tab, apParent->GetSet(), apParent->GetSet()->GetSkin())
	{
		LoadGraphics();

		mpTabLabel = NULL;
		mpFrame = NULL;
		mbOnTop = false;
		mbUseAccentColor = false;
		mAccentColor = cColor(0, 0, 0, 0);

		mpParentTabFrame = apParent;
		mlIndex = mpParentTabFrame->GetTabNum();
	}

	//-------------------------------------------------------------------

	cWidgetTab::~cWidgetTab()
	{
		if(mpSet->IsDestroyingSet()==false)
		{
			mpSet->DestroyWidget(mpTabLabel);
			mpSet->DestroyWidget(mpFrame);
		}
	}



	//-------------------------------------------------------------------

	//////////////////////////////////////////////////////////////////
	// PUBLIC METHODS
	//////////////////////////////////////////////////////////////////

	//-------------------------------------------------------------------

	void cWidgetTab::AttachChild(iWidget* apChild)
	{
		if(apChild==mpTabLabel || apChild==mpFrame)
			iWidget::AttachChild(apChild);
		else
            mpFrame->AttachChild(apChild);
	}

	//-------------------------------------------------------------------

	void cWidgetTab::RemoveChild(iWidget* apChild)
	{
		if(apChild==mpTabLabel || apChild==mpFrame)
			iWidget::RemoveChild(apChild);
		else
			mpFrame->RemoveChild(apChild);
	}

	//-------------------------------------------------------------------

	void cWidgetTab::SetLabelPosX(float afPosX)
	{
		cVector3f vNewPos = mpTabLabel->GetLocalPosition();
		vNewPos.x = afPosX;
		mpTabLabel->SetPosition(vNewPos);
	}

	//-------------------------------------------------------------------

	void cWidgetTab::SetIcon(cGuiGfxElement* apIcon)
	{
		mpTabLabel->mpGfxIcon = apIcon;
		mpTabLabel->OnChangeText();
	}

	//-------------------------------------------------------------------

	void cWidgetTab::SetOnTop(bool abX)
	{
		mbOnTop = abX;
		if(mpParentTabFrame->mlTabsPerRow <= 0)
		{
			float fOffset = abX ? mpParentTabFrame->mfTabActiveOffset : mpParentTabFrame->mfTabInactiveOffset;
			cVector3f vPos = mpTabLabel->GetLocalPosition();
			vPos.y = -fOffset;
			mpTabLabel->SetPosition(vPos);
		}
		mpFrame->SetEnabled(abX);
		mpFrame->SetVisible(abX);
	}

	//-------------------------------------------------------------------

	bool cWidgetTab::PointIsInside(const cVector2f& avPoint, bool abOnlyClipped)
	{
		if(CheckPointInsideClippingParent(avPoint)==false)
			return false;

		if(abOnlyClipped && mbClipsGraphics==false) return true;

		bool bLabelVisible = mpTabLabel->IsVisible();
		cVector3f vLabelGlobalPos = mpTabLabel->GetGlobalPosition();
		cVector2f vLabelSize = mpTabLabel->GetSize();

		cVector3f vFrameGlobalPos = mpFrame->GetGlobalPosition();
		cVector2f vFrameSize = mpFrame->GetSize();

		if( avPoint.x < vFrameGlobalPos.x || avPoint.x > vFrameGlobalPos.x + vFrameSize.x || 
			avPoint.y < vFrameGlobalPos.y || avPoint.y > vFrameGlobalPos.y + vFrameSize.y)
		{
			if( bLabelVisible==false || 
				avPoint.x < vLabelGlobalPos.x || avPoint.x > vLabelGlobalPos.x + vLabelSize.x || 
				avPoint.y < vLabelGlobalPos.y || avPoint.y > vLabelGlobalPos.y + vLabelSize.y) 
				return false;
			else
				return true;
		}
		else
		{
			return true;	
		}
	}

	//-------------------------------------------------------------------

	//////////////////////////////////////////////////////////////////
	// PROTECTED METHODS
	//////////////////////////////////////////////////////////////////

	//-------------------------------------------------------------------

	void cWidgetTab::OnChangeText()
	{
		if(mpTabLabel!=NULL) mpTabLabel->SetText(msText);
	}

	//-------------------------------------------------------------------

	void cWidgetTab::OnChangeSize()
	{
		if(mpTabLabel == NULL || mpFrame == NULL) return;

		float fHeaderH = mpParentTabFrame->GetTabHeaderHeight();
		cVector2f vCornerSize = cVector2f(mpParentTabFrame->mvGfxTabCorners[0]->GetActiveSize().x +
										  mpParentTabFrame->mvGfxTabCorners[1]->GetActiveSize().x,
										  mpParentTabFrame->mvGfxTabCorners[0]->GetActiveSize().y +
										  mpParentTabFrame->mvGfxTabCorners[2]->GetActiveSize().y);

		if(mpParentTabFrame->mlTabsPerRow <= 0)
		{
			float fOffset = mbOnTop ? mpParentTabFrame->mfTabActiveOffset : mpParentTabFrame->mfTabInactiveOffset;
			cVector3f vLabelPos = mpTabLabel->GetLocalPosition();
			vLabelPos.y = -fOffset;
			vLabelPos.z = 0.1f;
			mpTabLabel->SetPosition(vLabelPos);
		}

		mpFrame->SetPosition(cVector3f(mpParentTabFrame->mvGfxTabCorners[0]->GetActiveSize().x,
									   fHeaderH,
									   0));
		mpFrame->SetSize(cVector2f(cMath::Max(1.0f, mvSize.x - vCornerSize.x),
								   cMath::Max(1.0f, mvSize.y - (fHeaderH + vCornerSize.y))));
	}

	//-------------------------------------------------------------------

	void cWidgetTab::OnInit()
	{
		bool bModern = (mpSkin && mpSkin->IsModernDarkTheme());
		float fLabelHeight = bModern ? (mpParentTabFrame->mlTabsPerRow > 0 ? 26.0f : 25.0f) : (mpDefaultFont->mvSize.y + 8.0f);
		mpTabLabel = mpSet->CreateWidgetTabLabel(0,
												 cVector2f(0, fLabelHeight),
												 msText,
												 NULL);
		mpTabLabel->mpParentTab = this;

		float fHeaderH = mpParentTabFrame->GetTabHeaderHeight();
		cVector2f vCornerSize = cVector2f(mpParentTabFrame->mvGfxTabCorners[0]->GetActiveSize().x + 
										  mpParentTabFrame->mvGfxTabCorners[1]->GetActiveSize().x, 
										  mpParentTabFrame->mvGfxTabCorners[0]->GetActiveSize().y +
										  mpParentTabFrame->mvGfxTabCorners[2]->GetActiveSize().y);

		mpFrame = mpSet->CreateWidgetFrame(0,
											cVector2f(cMath::Max(1.0f, mvSize.x - vCornerSize.x),
													  cMath::Max(1.0f, mvSize.y - (fHeaderH + vCornerSize.y))),
											false,
											NULL,
											mpParentTabFrame->mbHoriScrollEnabled, mpParentTabFrame->mbVertScrollEnabled);
		mpFrame->SetClipActive(true);

		AttachChild(mpTabLabel);
		AttachChild(mpFrame);
		mpTabLabel->SetPosition(cVector3f(0, 0, 0.1f));

		mpFrame->SetPosition(cVector3f(mpParentTabFrame->mvGfxTabCorners[0]->GetActiveSize().x, fHeaderH, 0));

		SetOnTop(false);
	}

	//-------------------------------------------------------------------

	void cWidgetTab::OnDraw(float afTimeStep, cGuiClipRegion* apClipRegion)
	{
		if(!IsOnTop()) return;
		if(mpSkin && mpSkin->IsModernDarkTheme())
		{
			const cGuiSkinThemeColors& tc = mpSkin->GetThemeColors();
			cVector3f vP = mpFrame->GetGlobalPosition();
			cVector2f vS = mpFrame->GetSize();
			mpSet->DrawGfx(cGui::mpGfxRect, vP, vS, tc.mPanelSurface);
			mpSet->DrawGfx(cGui::mpGfxRect, vP + cVector3f(0, 0, 0.02f), cVector2f(vS.x, 1.0f), tc.mBorderStrong);
			mpSet->DrawGfx(cGui::mpGfxRect, vP + cVector3f(0, vS.y - 1.0f, 0.02f), cVector2f(vS.x, 1.0f), tc.mBorderStrong);
			mpSet->DrawGfx(cGui::mpGfxRect, vP + cVector3f(0, 0, 0.02f), cVector2f(1.0f, vS.y), tc.mBorderStrong);
			mpSet->DrawGfx(cGui::mpGfxRect, vP + cVector3f(vS.x - 1.0f, 0, 0.02f), cVector2f(1.0f, vS.y), tc.mBorderStrong);
			return;
		}
		DrawBordersAndCorners(mpParentTabFrame->mpGfxTabBG, 
								mpParentTabFrame->mvGfxTabBorders, 
								mpParentTabFrame->mvGfxTabCorners, 
								mpFrame->GetGlobalPosition(), mpFrame->GetSize(), true);
	}

	//-------------------------------------------------------------------

	void cWidgetTab::OnLoadGraphics()
	{
	}

	//-------------------------------------------------------------------
	//-------------------------------------------------------------------
	//-------------------------------------------------------------------

	//////////////////////////////////////////////////////////////////
	// Tab Frame
	//////////////////////////////////////////////////////////////////

	//-------------------------------------------------------------------
	//-------------------------------------------------------------------
	//-------------------------------------------------------------------

	//-------------------------------------------------------------------

	//////////////////////////////////////////////////////////////////
	// CONSTRUCTORS
	//////////////////////////////////////////////////////////////////

	//-------------------------------------------------------------------

	cWidgetTabFrame::cWidgetTabFrame(cGuiSet* apSet, cGuiSkin* apSkin) : iWidget(eWidgetType_TabFrame, apSet, apSkin)
	{
		mfBackgroundZ = 0;
		mfForegroundZ = 0.9f;

		mlFirstVisibleTab = 0;
		mlLastVisibleTab = 0;

		mpTopTab = NULL;

		mvArrowButtons[0] =NULL;
		mvArrowButtons[1] =NULL;

		mbHoriScrollEnabled = true;
		mbVertScrollEnabled = true;
		mlTabsPerRow = 0;

		LoadGraphics();

		SetClipActive(true);
	}

	//-------------------------------------------------------------------

	cWidgetTabFrame::~cWidgetTabFrame()
	{
		if(mpSet->IsDestroyingSet()==false)
		{
			for(int i=0;i<2;++i)
				mpSet->DestroyWidget(mvArrowButtons[i]);
			ClearTabs();
		}
	}

	//-------------------------------------------------------------------

	//////////////////////////////////////////////////////////////////
	// PUBLIC METHODS
	//////////////////////////////////////////////////////////////////

	//-------------------------------------------------------------------

	cWidgetTab* cWidgetTabFrame::AddTab(const tWString& asTabCaption)
	{
		////////////////////////////////////////////////////////////////////
		// Create new tab, if first tab created, set as topmost
		// If not, check if fits in frame, and show scroll buttons if needed.
		cWidgetTab* pTab = mpSet->CreateWidgetTab(mvPosition,mvSize,_W(""), this);

		pTab->SetText(asTabCaption);
		pTab->SetPosition(cVector3f(0,0,mfBackgroundZ));
				
		if(mvTabs.empty())
			SetTabOnTop(pTab);
		
		mvTabs.push_back(pTab);

		UpdateTabVisibility();

		return pTab;
	}

	//-------------------------------------------------------------------

	void cWidgetTabFrame::ClearTabs()
	{
		for(tWidgetTabVectorIt it = mvTabs.begin(); it != mvTabs.end(); ++it)
			mpSet->DestroyWidget(*it);

		mvTabs.clear();
		mlFirstVisibleTab = 0;
		mlLastVisibleTab = 0;
		mpTopTab = NULL;
	}

	//-------------------------------------------------------------------

	int cWidgetTabFrame::GetTabNum()
	{
		return (int)mvTabs.size();
	}

	//-------------------------------------------------------------------

	cWidgetTab* cWidgetTabFrame::GetTab(int alIdx)
	{
		return mvTabs[alIdx];
	}

	//-------------------------------------------------------------------

	cWidgetTab* cWidgetTabFrame::GetTab(const tWString& asTabCaption)
	{
		for(int i=0;i<GetTabNum(); ++i)
		{
			cWidgetTab* pTab = GetTab(i);
			if(pTab->GetText()==asTabCaption)
				return pTab;
		}

		return NULL;
	}

	//-------------------------------------------------------------------

	//-------------------------------------------------------------------

	int cWidgetTabFrame::GetTabOnTopIndex()
	{
		int lIndex = -1;
		for(int i=0;i<(int)mvTabs.size();++i)
		{
			if(mpTopTab==mvTabs[i])
			{
				lIndex = i;
				break;
			}
		}

		return lIndex;
	}

	//-------------------------------------------------------------------

	void cWidgetTabFrame::SetTabOnTop(cWidgetTab* apTab)
	{
		/////////////////////////////////////////////
		// Move current top tab to the background, 
		// and then move apTab to top
		if(apTab == mpTopTab) return;

		cVector3f vNewPos;

		if(mpTopTab!=NULL)
		{
			vNewPos = mpTopTab->GetLocalPosition();
			vNewPos.z = mfBackgroundZ;
			mpTopTab->SetPosition(vNewPos);
			mpTopTab->SetOnTop(false);
		}

		mpTopTab = apTab;

		vNewPos = mpTopTab->GetLocalPosition();
		vNewPos.z = mfForegroundZ;
		mpTopTab->SetPosition(vNewPos);
		mpTopTab->SetOnTop(true);

		if(mvTabs.empty()==false)
			ProcessMessage(eGuiMessage_SelectionChange, cGuiMessageData(mpTopTab->GetIndex()));
	}

	//-------------------------------------------------------------------

	void cWidgetTabFrame::SetTabOnTopByIndex(int alIdx)
	{
		if(alIdx<0 || alIdx>=(int)mvTabs.size())
			return;

		SetTabOnTop(mvTabs[alIdx]);
	}

	//-------------------------------------------------------------------

	void cWidgetTabFrame::SetHorizontalScrollEnabled(bool abX)
	{
		if(mvTabs.empty())
			mbHoriScrollEnabled = abX;
	}

	//-------------------------------------------------------------------

	void cWidgetTabFrame::SetVerticalScrollEnabled(bool abX)
	{
		if(mvTabs.empty())
			mbVertScrollEnabled = abX;
	}

	//-------------------------------------------------------------------

	void cWidgetTabFrame::SetTabsPerRow(int alTabsPerRow)
	{
		mlTabsPerRow = alTabsPerRow;
		OnChangeSize();
	}

	//-------------------------------------------------------------------

	float cWidgetTabFrame::GetTabHeaderHeight() const
	{
		if(mlTabsPerRow > 0)
		{
			int lCount = cMath::Max(1, (int)mvTabs.size());
			int lRows = (lCount + mlTabsPerRow - 1) / mlTabsPerRow;
			return 4.0f + (float)lRows * 26.0f + (float)(lRows - 1) * 4.0f + 5.0f;
		}
		bool bModern = (mpSkin && mpSkin->IsModernDarkTheme());
		float fLabelH = bModern ? 25.0f : (mpDefaultFont ? (mpDefaultFont->mvSize.y + 8.0f) : 20.0f);
		return fLabelH + mfTabActiveOffset;
	}

	//-------------------------------------------------------------------

	//////////////////////////////////////////////////////////////////
	// PROTECTED METHODS
	//////////////////////////////////////////////////////////////////

	//-------------------------------------------------------------------

	bool cWidgetTabFrame::OnUIButtonPress(const cGuiMessageData& aData)
	{
		int lTabOnTopIndex = GetTabOnTopIndex();

		if(aData.mlVal & eUIButton_PrevPage)
		{
			SetTabOnTopByIndex(--lTabOnTopIndex);
		}
		else if(aData.mlVal & eUIButton_NextPage)
		{
			SetTabOnTopByIndex(++lTabOnTopIndex);
		}
		else
			return false;

		return true;
	}

	//-------------------------------------------------------------------

	bool cWidgetTabFrame::ArrowButton_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
	{
		///////////////////////////
		// Left Arrow Button
		if(apWidget==mvArrowButtons[0])
		{
			if(mlFirstVisibleTab>0)
				mlFirstVisibleTab--;
		}
		///////////////////////////
		// Right Arrow Button
		if(apWidget==mvArrowButtons[1])
		{
			if(mlLastVisibleTab < (int) mvTabs.size()-1)
				mlFirstVisibleTab++;
		}
		
		UpdateTabVisibility();
		return true;
	}
	kGuiCallbackDeclaredFuncEnd(cWidgetTabFrame, ArrowButton_Pressed);

	//-------------------------------------------------------------------

	void cWidgetTabFrame::UpdateTabVisibility()
	{
		if(mvTabs.empty())
		{
			if(mvArrowButtons[0]) { mvArrowButtons[0]->SetVisible(false); mvArrowButtons[0]->SetEnabled(false); }
			if(mvArrowButtons[1]) { mvArrowButtons[1]->SetVisible(false); mvArrowButtons[1]->SetEnabled(false); }
			return;
		}

		// Multi-row symmetrical pill tab grid (all tabs visible simultaneously, zero scrolling!)
		if(mlTabsPerRow > 0)
		{
			mlFirstVisibleTab = 0;
			mlLastVisibleTab = (int)mvTabs.size() - 1;
			const float fPadX = 4.0f;
			const float fTopY = 4.0f;
			const float fGapX = 4.0f;
			const float fGapY = 4.0f;
			const float fTabH = 26.0f;
			float fTabW = floorf(cMath::Max(32.0f, (mvSize.x - fPadX * 2.0f - fGapX * (float)(mlTabsPerRow - 1)) / (float)mlTabsPerRow));

			for(size_t i = 0; i < mvTabs.size(); ++i)
			{
				int lRow = (int)i / mlTabsPerRow;
				int lCol = (int)i % mlTabsPerRow;
				cWidgetTab* pTab = mvTabs[i];
				pTab->mpTabLabel->SetClipActive(true);
				pTab->mpTabLabel->SetVisible(true);
				pTab->mpTabLabel->SetEnabled(true);
				pTab->mpTabLabel->SetSize(cVector2f(fTabW, fTabH));
				pTab->mpTabLabel->SetPosition(cVector3f(
					fPadX + (float)lCol * (fTabW + fGapX),
					fTopY + (float)lRow * (fTabH + fGapY),
					0.1f));
				pTab->OnChangeSize();
			}
			if(mvArrowButtons[0]) { mvArrowButtons[0]->SetEnabled(false); mvArrowButtons[0]->SetVisible(false); }
			if(mvArrowButtons[1]) { mvArrowButtons[1]->SetEnabled(false); mvArrowButtons[1]->SetVisible(false); }
			return;
		}

		// First check if ALL tabs fit inside mvSize.x without needing scroll arrows at all!
		float fTotalW = mfFirstTabOffset;
		for(size_t i = 0; i < mvTabs.size(); ++i)
		{
			fTotalW += mvTabs[i]->mpTabLabel->GetSize().x;
			if(i + 1 < mvTabs.size()) fTotalW += mfTabSeparation;
		}

		if(fTotalW <= mvSize.x + 1.0f)
		{
			mlFirstVisibleTab = 0;
			mlLastVisibleTab = (int)mvTabs.size() - 1;
			float fPosX = mfFirstTabOffset;
			for(size_t i = 0; i < mvTabs.size(); ++i)
			{
				cWidgetTab* pTab = mvTabs[i];
				pTab->mpTabLabel->SetVisible(true);
				pTab->mpTabLabel->SetEnabled(true);
				pTab->SetLabelPosX(fPosX);
				fPosX += pTab->mpTabLabel->GetSize().x + mfTabSeparation;
			}
			mvArrowButtons[0]->SetEnabled(false);
			mvArrowButtons[1]->SetEnabled(false);
			mvArrowButtons[0]->SetVisible(false);
			mvArrowButtons[1]->SetVisible(false);
			return;
		}

		// Tabs genuinely exceed width: reserve clean space on the right for < > arrows
		// and never allow a tab label to bleed underneath the arrow buttons!
		mlFirstVisibleTab = cMath::Clamp(mlFirstVisibleTab, 0, (int)mvTabs.size() - 1);
		float fRightLimit = mvSize.x - (mfButtonSize * 2.0f + 6.0f);
		float fPosX = mfFirstTabOffset;

		for(int i = 0; i < mlFirstVisibleTab; ++i)
		{
			cWidgetTab* pTab = mvTabs[i];
			pTab->mpTabLabel->SetVisible(false);
			pTab->mpTabLabel->SetEnabled(false);
		}

		mlLastVisibleTab = mlFirstVisibleTab;
		bool bStopped = false;
		for(int i = mlFirstVisibleTab; i < (int)mvTabs.size(); ++i)
		{
			cWidgetTab* pTab = mvTabs[i];
			float fLabelW = pTab->mpTabLabel->GetSize().x;

			if(!bStopped && (i == mlFirstVisibleTab || (fPosX + fLabelW <= fRightLimit)))
			{
				pTab->mpTabLabel->SetVisible(true);
				pTab->mpTabLabel->SetEnabled(true);
				pTab->SetLabelPosX(fPosX);
				mlLastVisibleTab = i;
				fPosX += fLabelW + mfTabSeparation;
			}
			else
			{
				bStopped = true;
				pTab->mpTabLabel->SetVisible(false);
				pTab->mpTabLabel->SetEnabled(false);
			}
		}

		mvArrowButtons[0]->SetEnabled(mlFirstVisibleTab > 0);
		mvArrowButtons[1]->SetEnabled(mlLastVisibleTab < (int)mvTabs.size() - 1);
		mvArrowButtons[0]->SetVisible(true);
		mvArrowButtons[1]->SetVisible(true);
	}

	//-------------------------------------------------------------------

	void cWidgetTabFrame::SetScrollButtonsHidden(bool abX)
	{
		for(int i=0; i<2; ++i)
		{
			cWidgetButton* pArrow = mvArrowButtons[i];

			pArrow->SetEnabled(!abX);
			pArrow->SetVisible(!abX);
		}

	}
    
	//-------------------------------------------------------------------

	void cWidgetTabFrame::OnInit()
	{
		////////////////////////////////
		// Init Scroll buttons

		for(int i = 0; i < 2; ++i)
		{
			mvArrowButtons[i] = mpSet->CreateWidgetButton(0,0,_W(""),this);
			mvArrowButtons[i]->SetImage(mvGfxArrows[i],false);
			mvArrowButtons[i]->SetSize(mfButtonSize);
			mvArrowButtons[i]->AddCallback(eGuiMessage_ButtonPressed,this,kGuiCallback(ArrowButton_Pressed));	
		}

		OnChangeSize();
	}

	//-------------------------------------------------------------------

	void cWidgetTabFrame::OnChangeSize()
	{
		if(mvArrowButtons[0]==NULL || mvArrowButtons[1]==NULL) return;
		for(int i = 0; i<2; ++i)
			mvArrowButtons[i]->SetPosition(cVector3f(mvSize.x - (mfButtonSize+2)*(2-i), 0, mfForegroundZ+0.5f));

		for(int i=0; i<(int)mvTabs.size(); ++i)
			mvTabs[i]->SetSize(mvSize);

		UpdateTabVisibility();
	}

	//-------------------------------------------------------------------

	void cWidgetTabFrame::OnLoadGraphics()
	{
		//////////////////////////////////////////////
		// Attributes
		mfButtonSize = mpSkin->GetAttribute(eGuiSkinAttribute_TabFrameButtonSize).x;
		mfFirstTabOffset = mpSkin->GetAttribute(eGuiSkinAttribute_FirstTabOffset).x;
		mfTabSeparation = mpSkin->GetAttribute(eGuiSkinAttribute_TabSeparation).x;
		if(mpSkin && mpSkin->IsModernDarkTheme())
		{
			mfFirstTabOffset = cMath::Max(mfFirstTabOffset, 4.0f);
			mfTabSeparation = cMath::Max(mfTabSeparation, 2.0f);
		}

		mfTabInactiveOffset = mpSkin->GetAttribute(eGuiSkinAttribute_TabFrameLabelInactiveOffset).x;
		mfTabActiveOffset = mpSkin->GetAttribute(eGuiSkinAttribute_TabFrameLabelActiveOffset).x;

		mfIconPadding = mpSkin->GetAttribute(eGuiSkinAttribute_TabFrameIconPadding).x;
		mfTextLeftPadding = mpSkin->GetAttribute(eGuiSkinAttribute_TabFrameTextLeftPadding).x;
		mfTextRightPadding = mpSkin->GetAttribute(eGuiSkinAttribute_TabFrameTextRightPadding).x;

		//////////////////////////////////////////////
		// Tab scroll buttons gfx
		mvGfxArrows[0] = mpSkin->GetGfx(eGuiSkinGfx_TabFrameArrowLeft);
		mvGfxArrows[1] = mpSkin->GetGfx(eGuiSkinGfx_TabFrameArrowRight);
		for(int i=0; i<2; ++i)
		{
			if(mvArrowButtons[i])
				mvArrowButtons[i]->SetImage(mvGfxArrows[i], false);
		}

		//////////////////////////////////////////////
		// Tab label gfx
		mvGfxTabLabelBorders[0] = mpSkin->GetGfx(eGuiSkinGfx_TabLabelBorderRight);
		mvGfxTabLabelBorders[1] = mpSkin->GetGfx(eGuiSkinGfx_TabLabelBorderLeft);
		mvGfxTabLabelBorders[2] = mpSkin->GetGfx(eGuiSkinGfx_TabLabelBorderUp);
		mvGfxTabLabelBorders[3] = mpSkin->GetGfx(eGuiSkinGfx_TabLabelBorderDown);

		mvGfxTabLabelCorners[0] = mpSkin->GetGfx(eGuiSkinGfx_TabLabelCornerLU);
		mvGfxTabLabelCorners[1] = mpSkin->GetGfx(eGuiSkinGfx_TabLabelCornerRU);
		mvGfxTabLabelCorners[2] = mpSkin->GetGfx(eGuiSkinGfx_TabLabelCornerRD);
		mvGfxTabLabelCorners[3] = mpSkin->GetGfx(eGuiSkinGfx_TabLabelCornerLD);
		
		mpGfxTabLabelBG = mpSkin->GetGfx(eGuiSkinGfx_TabLabelBackground);
		mpGfxTabLabelBGActive = mpSkin->GetGfx(eGuiSkinGfx_TabLabelBackgroundActive);
		
		//////////////////////////////////////////////
		// Tab Frame gfx
		mvGfxTabBorders[0] = mpSkin->GetGfx(eGuiSkinGfx_TabBorderRight);
		mvGfxTabBorders[1] = mpSkin->GetGfx(eGuiSkinGfx_TabBorderLeft);
		mvGfxTabBorders[2] = mpSkin->GetGfx(eGuiSkinGfx_TabBorderUp);
		mvGfxTabBorders[3] = mpSkin->GetGfx(eGuiSkinGfx_TabBorderDown);

		mvGfxTabCorners[0] = mpSkin->GetGfx(eGuiSkinGfx_TabCornerLU);
		mvGfxTabCorners[1] = mpSkin->GetGfx(eGuiSkinGfx_TabCornerRU);
		mvGfxTabCorners[2] = mpSkin->GetGfx(eGuiSkinGfx_TabCornerRD);
		mvGfxTabCorners[3] = mpSkin->GetGfx(eGuiSkinGfx_TabCornerLD);
		
		mpGfxTabBG = mpSkin->GetGfx(eGuiSkinGfx_TabBackground);
	}

	//-------------------------------------------------------------------

};

