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

#include "gui/WidgetMultiPropertyListBox.h"

#include "system/LowLevelSystem.h"
#include "system/String.h"

#include "gui/WidgetLabel.h"

#include "graphics/FontData.h"


#include "gui/Gui.h"
#include "gui/GuiSet.h"
#include "gui/GuiSkin.h"


namespace hpl {

	/////////////////////////////////////////////////////////////////////////////////
	// CONSTRUCTORS
	/////////////////////////////////////////////////////////////////////////////////

	//-------------------------------------------------------------------------------

	cWidgetMultiPropertyListBox::cWidgetMultiPropertyListBox(cGuiSet* apSet, cGuiSkin* apSkin) : iWidgetListBoxBase(apSet,apSkin)
	{
		mbClipsGraphics = true;
		mlNumBlankRows = 1;
	}

	cWidgetMultiPropertyListBox::~cWidgetMultiPropertyListBox()
	{
		if(mpSet->IsDestroyingSet()==false)
		{
			for(size_t i=0;i<mvColumns.size();++i)
			{
				mpSet->DestroyWidget(mvColumns[i]);
			}
		}
		mvColumns.clear();
	}

	//-------------------------------------------------------------------------------

	/////////////////////////////////////////////////////////////////////////////////
	// PUBLIC METHODS
	/////////////////////////////////////////////////////////////////////////////////

	//-------------------------------------------------------------------------------

	/**	Adds a new column
	 *
	 * \param asName 
	 * \param alIndex 
	 */
	void cWidgetMultiPropertyListBox::AddColumn(const tString& asName, const int alIndex, eFontAlign aAlign)
	{
		mvSubLists.push_back(cSubList(asName,alIndex, aAlign));

		cWidgetLabel* pLabel = mpSet->CreateWidgetLabel( cVector3f(0,0,mfBackgroundZ+0.5f),
														 -1, 
														 cString::To16Char(asName), 
														 this);
		pLabel->SetDefaultFontSize(mvDefaultFontSize);
		pLabel->SetVisible(false);
		mvColumns.push_back(pLabel);

		SetColumnWidth((int)mvColumns.size()-1, 0);
        
		UpdateColumns();
	}

	//-------------------------------------------------------------------------------

	/** Sets column width, and updates the others positions
	 *
	 * \param alIdx 
	 * \param afWidth 
	 */
	void cWidgetMultiPropertyListBox::SetColumnWidth(const int alIdx, float afWidth)
	{
		if(alIdx>=0 && alIdx<(int)mvColumns.size())
		{
			cWidgetLabel* pLabel = mvColumns[alIdx];
			cVector2f vSize = pLabel->GetSize();

			float fTextWidth = mpDefaultFontType->GetLength(mvDefaultFontSize, pLabel->GetText().c_str());

			if(afWidth < fTextWidth)
				vSize.x = fTextWidth;
			else
				vSize.x = afWidth;

			mvColumns[alIdx]->SetSize(vSize);

			UpdateColumns();
		}
	}

	cVector3f cWidgetMultiPropertyListBox::GetItemStartPos()
	{
		return GetGlobalPosition() + cVector3f(0, mlNumBlankRows * (mvDefaultFontSize.y+2), mfBackgroundZ+0.02f);
	}

	//-------------------------------------------------------------------------------

	/////////////////////////////////////////////////////////////////////////////////
	// PROTECTED METHODS
	/////////////////////////////////////////////////////////////////////////////////

	//-------------------------------------------------------------------------------

	void cWidgetMultiPropertyListBox::UpdateColumns()
	{
		cVector3f vPos = cVector3f(0,0,0.02f);
		for(size_t i=0;i<mvColumns.size();++i)
		{
			mvColumns[i]->SetPosition(vPos);
			vPos.x += mvColumns[i]->GetSize().x;
		}
	}

	//-------------------------------------------------------------------------------

	void cWidgetMultiPropertyListBox::DrawItems(float afTimeStep, cGuiClipRegion* apClipRegion)
	{
		cVector3f vBasePos = GetGlobalPosition();
		cVector3f vPosition = vBasePos;
		vPosition.z += mfBackgroundZ+0.01f;

		bool bSelected = false;
		const float fRowH = mvDefaultFontSize.y + 2.0f;
		const float fContentW = (mvSize.x > mfSliderWidth) ? (mvSize.x - mfSliderWidth) : 0.0f;

		///////////////////////////////////////
		// Draw Header background & bottom divider
		bool bModern = (mpSkin && mpSkin->IsModernDarkTheme());
		cColor headerCol = bModern ? mpSkin->GetThemeColors().mHeaderBar : cColor(0.82f,0.81f,0.79f,1);
		cColor dividerCol = bModern ? mpSkin->GetThemeColors().mBorderSubtle : cColor(0.65f,0.64f,0.62f,0.7f);
		cColor headerTxtCol = bModern ? mpSkin->GetThemeColors().mTextTitle : mDefaultFontColor;
		cColor stripeCol = bModern
			? (mpSkin->GetThemeColors().mbLightMode ? cColor(0.0f, 0.0f, 0.0f, 0.035f) : cColor(1.0f, 1.0f, 1.0f, 0.03f))
			: cColor(0.0f, 0.0f, 0.0f, 0.0f);

		mpSet->DrawGfx(bModern ? cGui::mpGfxRect : mpGfxBackground, vPosition, cVector2f(mvSize.x, fRowH), headerCol);
		if(bModern)
		{
			mpSet->DrawGfx(cGui::mpGfxRect, vPosition + cVector3f(0.0f, fRowH - 1.0f, 0.005f), cVector2f(mvSize.x, 1.0f), dividerCol);
		}

		/////////////////////////////
		// Sets up column clipping & draws aligned header titles + vertical column guides
		std::vector<cGuiClipRegion*> pRegion;
		cColor colGuideCol(dividerCol.r, dividerCol.g, dividerCol.b, 0.45f);
		for(size_t i=0; i<mvColumns.size();++i)
		{
			cWidgetLabel* pCol = mvColumns[i];
			cVector3f vPos = pCol->GetGlobalPosition();
			cVector2f vSize = cVector2f(pCol->GetSize().x, mvSize.y);
			
			pRegion.push_back( apClipRegion->CreateChild(vPos, vSize) );

			if(bModern && i > 0)
			{
				// Header divider above header bg, body divider below selection highlight
				mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(vPos.x, vBasePos.y, vPosition.z + 0.004f), cVector2f(1.0f, fRowH), colGuideCol);
				if(mvSize.y > fRowH)
					mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(vPos.x, vBasePos.y + fRowH, vBasePos.z + mfBackgroundZ + 0.009f), cVector2f(1.0f, mvSize.y - fRowH), colGuideCol);
			}

			// Draw column header text aligned identically to its data cells
			const cSubList& sublist = mvSubLists[i];
			cVector3f vHdrPos(vPos.x, vBasePos.y + 1.0f, vPosition.z + 0.015f);
			if(sublist.mAlign == eFontAlign_Left)
				vHdrPos.x += 5.0f;
			else if(sublist.mAlign == eFontAlign_Right)
				vHdrPos.x += pCol->GetSize().x - 8.0f;
			else if(sublist.mAlign == eFontAlign_Center)
				vHdrPos.x += pCol->GetSize().x * 0.5f;

			mpSet->SetCurrentClipRegion(pRegion[i]);
			DrawDefaultText(pCol->GetText(), vHdrPos, sublist.mAlign, headerTxtCol);
			mpSet->SetCurrentClipRegion(apClipRegion);
		}

		/////////////////////////////
		// Draws items
		vPosition = GetItemStartPos();
		for(size_t i=mlFirstItem; i<mvItems.size(); ++i)
		{
			if(i-mlFirstItem > mlMaxItems) break;

			cWidgetItem* pItem = mvItems[i];

			bSelected = pItem->IsSelected();

			vPosition.x = vBasePos.x;

			// Draw Highlight or subtle zebra stripe
			if(bSelected)
			{
				mpSet->DrawGfx(	mpGfxSelection,vPosition - cVector3f(0,0,0.01f),
								cVector2f(fContentW, fRowH));
			}
			else if(bModern && ((i & 1) == 1))
			{
				mpSet->DrawGfx(	cGui::mpGfxRect, vPosition - cVector3f(0,0,0.012f),
								cVector2f(fContentW, fRowH), stripeCol);
			}

			// One property per column
			for(size_t j=0; j<mvSubLists.size(); ++j)
			{
				const cSubList& sublist = mvSubLists[j];
				cWidgetItemProperty* pProp = pItem->GetProperty(sublist.mlIndex);

				vPosition.x = mvColumns[j]->GetGlobalPosition().x;
				if(sublist.mAlign == eFontAlign_Left)
					vPosition.x += 5.0f;
				else if(sublist.mAlign == eFontAlign_Right)
					vPosition.x += mvColumns[j]->GetSize().x - 8.0f;
				else if(sublist.mAlign == eFontAlign_Center)
					vPosition.x += mvColumns[j]->GetSize().x * 0.5f;

				if(pProp==NULL)
					continue;

				mpSet->SetCurrentClipRegion(pRegion[j]);

				////////////////////////////////////////////
				// Draw property according to type (image or string)
				switch(pProp->GetType())
				{
				case eItemPropertyType_String:
					if(bSelected)
                        DrawDefaultTextHighlight(pProp->GetText(), vPosition, sublist.mAlign);
					else
						DrawDefaultText(pProp->GetText(), vPosition, sublist.mAlign);
					break;
				case eItemPropertyType_Image:
					if(pProp->GetGfx()) mpSet->DrawGfx(pProp->GetGfx(), vPosition, mfIconSize);
					break;
				}

				mpSet->SetCurrentClipRegion(apClipRegion);
			}
			vPosition.y += fRowH;
		}


	}

	//-------------------------------------------------------------------------------

	void cWidgetMultiPropertyListBox::OnLoadGraphics()
	{
		iWidgetListBoxBase::OnLoadGraphics();

		mfIconSize = 15;
	}

	//-------------------------------------------------------------------------------

};


