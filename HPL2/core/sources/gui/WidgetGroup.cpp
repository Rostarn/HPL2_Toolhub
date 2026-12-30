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

#include "gui/WidgetGroup.h"

#include "gui/GuiTypes.h"

#include "gui/Gui.h"
#include "gui/GuiSet.h"
#include "gui/GuiSkin.h"
#include "gui/GuiGfxElement.h"

#include "gui/WidgetLabel.h"

#include "graphics/FontData.h"
#include "math/Math.h"



namespace hpl {
	
	//////////////////////////////////////////////////////////////////////////
	// CONSTRUCTORS
	//////////////////////////////////////////////////////////////////////////

	//-----------------------------------------------------------------------

	cWidgetGroup::cWidgetGroup(cGuiSet* apSet, cGuiSkin *apSkin) : iWidget(eWidgetType_Group, apSet, apSkin)
	{
		mpHeader = NULL;
		mAccentColor = cColor(0.0f, 0.0f, 0.0f, 0.0f);

		LoadGraphics();
	}

	//-----------------------------------------------------------------------
	
	cWidgetGroup::~cWidgetGroup()
	{
		if(mpSet->IsDestroyingSet()==false)
		{
			mpSet->DestroyWidget(mpHeader);
		}
	}

	//-----------------------------------------------------------------------

	//-----------------------------------------------------------------------

	//////////////////////////////////////////////////////////////////////////
	// PUBLIC METHODS
	//////////////////////////////////////////////////////////////////////////

	//-----------------------------------------------------------------------

	void cWidgetGroup::SetDefaultFontSize(const cVector2f& avSize)
	{
		iWidget::SetDefaultFontSize(avSize);
		if(mpHeader)
			mpHeader->SetDefaultFontSize(avSize);
	}

	//-----------------------------------------------------------------------

	void cWidgetGroup::SetAccentColor(const cColor& aCol)
	{
		mAccentColor = aCol;
		if(mpHeader && mAccentColor.a > 0.01f)
			mpHeader->SetDefaultFontColor(mAccentColor);
	}

	//-----------------------------------------------------------------------

	//////////////////////////////////////////////////////////////////////////
	// PROTECTED METHODS
	//////////////////////////////////////////////////////////////////////////

	//-----------------------------------------------------------------------

	void cWidgetGroup::OnInit()
	{
		mpHeader = mpSet->CreateWidgetLabel(cVector3f(mfHeaderOffset,-mpDefaultFont->mvSize.y*0.5f,0.1f),0, msText, this);
		mpHeader->SetTextAlign(eFontAlign_Left);
		mpHeader->SetAutogenerateSize(true);
		if(mpSkin && mpSkin->IsModernDarkTheme())
			mpHeader->SetDefaultFontColor(cColor(0.68f, 0.74f, 0.85f, 1.0f));

		OnChangeText();
	}

	//-----------------------------------------------------------------------

	void cWidgetGroup::OnLoadGraphics()
	{
		mpGfxBackground = mpSkin->GetGfx(eGuiSkinGfx_GroupBackground);

		mvGfxBorders[0] = mpSkin->GetGfx(eGuiSkinGfx_GroupBorderRight);
		mvGfxBorders[1] = mpSkin->GetGfx(eGuiSkinGfx_GroupBorderLeft);
		mvGfxBorders[2] = mpSkin->GetGfx(eGuiSkinGfx_GroupBorderUp);
		mvGfxBorders[3] = mpSkin->GetGfx(eGuiSkinGfx_GroupBorderDown);

		mvGfxCorners[0] = mpSkin->GetGfx(eGuiSkinGfx_GroupCornerLU);
		mvGfxCorners[1] = mpSkin->GetGfx(eGuiSkinGfx_GroupCornerRU);
		mvGfxCorners[2] = mpSkin->GetGfx(eGuiSkinGfx_GroupCornerRD);
		mvGfxCorners[3] = mpSkin->GetGfx(eGuiSkinGfx_GroupCornerLD);

		mfHeaderOffset = mpSkin->GetAttribute(eGuiSkinAttribute_GroupHeaderOffset).x;
		mbHeaderBreaksUpperBorder = (mpSkin->GetAttribute(eGuiSkinAttribute_GroupHeaderOverUpperBorder).x==0);
	}

	//-----------------------------------------------------------------------

	void cWidgetGroup::OnChangeText()
	{
		if(mpHeader) 
			mpHeader->SetText(msText);
	}

	//-----------------------------------------------------------------------

	void cWidgetGroup::OnDraw(float afTimeStep, cGuiClipRegion* apClipRegion)
	{
		const cVector3f& vPos = GetGlobalPosition();
		if(mpSkin && mpSkin->IsModernDarkTheme() && cGui::mpGfxRect)
		{
			const cGuiSkinThemeColors& tc = mpSkin->GetThemeColors();
			cColor acc = (mAccentColor.a > 0.01f) ? mAccentColor : tc.mAccent;
			if(mpHeader && mAccentColor.a <= 0.01f)
				mpHeader->SetDefaultFontColor(cColor(acc.r * 0.72f + tc.mTextPrimary.r * 0.28f,
													 acc.g * 0.72f + tc.mTextPrimary.g * 0.28f,
													 acc.b * 0.72f + tc.mTextPrimary.b * 0.28f, 1.0f));

			float fZ = vPos.z;
			// Soft elevated studio card fill
			cColor fillCol = tc.mbLightMode
				? cColor(tc.mCardSurface.r, tc.mCardSurface.g, tc.mCardSurface.b, 0.85f)
				: cColor(tc.mCardSurface.r * 0.88f, tc.mCardSurface.g * 0.88f, tc.mCardSurface.b * 0.92f, 0.55f);
			mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(vPos.x + 1.0f, vPos.y + 1.0f, fZ),
				cVector2f(cMath::Max(1.0f, mvSize.x - 2.0f), cMath::Max(1.0f, mvSize.y - 2.0f)), fillCol);

			// Subtle accent-tinted frame border
			cColor brdCol(acc.r * 0.35f + tc.mBorderSubtle.r * 0.65f,
						  acc.g * 0.35f + tc.mBorderSubtle.g * 0.65f,
						  acc.b * 0.35f + tc.mBorderSubtle.b * 0.65f, 0.85f);
			// Left, Right, Bottom
			mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(vPos.x, vPos.y, fZ + 0.02f), cVector2f(1.0f, mvSize.y), brdCol);
			mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(vPos.x + mvSize.x - 1.0f, vPos.y, fZ + 0.02f), cVector2f(1.0f, mvSize.y), brdCol);
			mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(vPos.x, vPos.y + mvSize.y - 1.0f, fZ + 0.02f), cVector2f(mvSize.x, 1.0f), brdCol);

			if(msText.empty() || mpHeader == NULL)
			{
				mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(vPos.x, vPos.y, fZ + 0.02f), cVector2f(mvSize.x, 1.0f), brdCol);
			}
			else
			{
				const cVector3f& vHP = mpHeader->GetLocalPosition();
				float fPreW = cMath::Max(0.0f, vHP.x - 6.0f);
				float fPostX = vHP.x + mpHeader->GetSize().x + 6.0f;
				float fPostW = cMath::Max(0.0f, mvSize.x - fPostX);

				// Crisp 3px vertical accent pill directly in front of the group header title!
				mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(vPos.x + cMath::Max(3.0f, vHP.x - 5.0f), vPos.y - 4.0f, fZ + 0.06f),
					cVector2f(3.0f, 10.0f), cColor(acc.r, acc.g, acc.b, 0.95f));

				if(fPreW > 1.0f)
					mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(vPos.x, vPos.y, fZ + 0.02f), cVector2f(fPreW, 1.0f), brdCol);
				if(fPostW > 1.0f)
					mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(vPos.x + fPostX, vPos.y, fZ + 0.02f), cVector2f(fPostW, 1.0f),
						cColor(acc.r * 0.45f + tc.mBorderSubtle.r * 0.55f,
							   acc.g * 0.45f + tc.mBorderSubtle.g * 0.55f,
							   acc.b * 0.45f + tc.mBorderSubtle.b * 0.55f, 0.85f));
			}
			return;
		}

		if(mbHeaderBreaksUpperBorder)
		{
			const cVector3f& vHeaderPos = mpHeader->GetLocalPosition();
			cVector3f vPostHeaderPos = cVector3f(vHeaderPos.x + mpHeader->GetSize().x,0,0);

			float fPreHeaderWidth = vHeaderPos.x;
			float fPostHeaderWidth = mvSize.x - fPreHeaderWidth - mpHeader->GetSize().x;

			mpSet->SetDrawOffset(vPos);

			cVector3f vOffset;
			cVector2f vSize;

			vOffset.z = 0;

			///////////////////////
			// Background
			if(mpGfxBackground)
			{
				vOffset.x = mvGfxCorners[0]->GetActiveSize().x;
				vOffset.y = mvGfxCorners[0]->GetActiveSize().y;

				vSize = mvSize - mvGfxCorners[2]->GetActiveSize()-mvGfxCorners[0]->GetActiveSize();
				
				mpSet->DrawGfx(mpGfxBackground,vOffset,
								vSize,
								cColor(1,1));
			}

			{
				///////////////////////
				// Borders
				//Right
				mpSet->DrawGfx(	mvGfxBorders[0],
					cVector3f(	mvSize.x - mvGfxBorders[0]->GetActiveSize().x,
					mvGfxCorners[1]->GetActiveSize().y,0),
					cVector2f(	mvGfxBorders[0]->GetImageSize().x, 
					mvSize.y - (mvGfxCorners[2]->GetActiveSize().y +
					mvGfxCorners[1]->GetActiveSize().y)));
				//Left
				mpSet->DrawGfx(	mvGfxBorders[1],
					cVector3f(	0,mvGfxCorners[0]->GetActiveSize().y,0),
					cVector2f(	mvGfxBorders[1]->GetImageSize().x, 
					mvSize.y - (mvGfxCorners[3]->GetActiveSize().y + 
					mvGfxCorners[0]->GetActiveSize().y)));

				//Up
				if(msText.empty() || mpHeader == NULL)
				{
					mpSet->DrawGfx(mvGfxBorders[2],
									cVector3f(mvGfxCorners[0]->GetActiveSize().x, 0, 0),
									cVector2f(cMath::Max(0.0f, mvSize.x - mvGfxCorners[0]->GetActiveSize().x - mvGfxCorners[1]->GetActiveSize().x),
											  mvGfxBorders[2]->GetActiveSize().y));
				}
				else
				{
					float fPreW = cMath::Max(0.0f, fPreHeaderWidth - 4.0f);
					float fPostW = cMath::Max(0.0f, fPostHeaderWidth - mvGfxCorners[1]->GetActiveSize().x - 4.0f);
					if(fPreW > 0.0f)
						mpSet->DrawGfx(mvGfxBorders[2], 
										cVector3f(mvGfxCorners[0]->GetActiveSize().x,0,0), 
										cVector2f(fPreW, mvGfxBorders[2]->GetActiveSize().y));
					if(fPostW > 0.0f)
						mpSet->DrawGfx(mvGfxBorders[2], 
										vPostHeaderPos+cVector3f(4,0,0) , 
										cVector2f(fPostW, mvGfxBorders[2]->GetActiveSize().y));
				}

				//Down
				mpSet->DrawGfx(	mvGfxBorders[3],
					cVector3f(	mvGfxCorners[3]->GetActiveSize().x, 
					mvSize.y - mvGfxCorners[3]->GetActiveSize().y,0),
					cVector2f(	mvSize.x - (mvGfxCorners[2]->GetActiveSize().x+
					mvGfxCorners[3]->GetActiveSize().x), 
					mvGfxBorders[3]->GetImageSize().y));


				///////////////////////
				// Corners
				//Left Up
				mpSet->DrawGfx(mvGfxCorners[0], cVector3f(0,0,0));
				//Right Up
				mpSet->DrawGfx(mvGfxCorners[1], cVector3f(	mvSize.x - mvGfxCorners[1]->GetActiveSize().x,0,0));

				//Right Down
				mpSet->DrawGfx(mvGfxCorners[2], cVector3f(	mvSize.x -  mvGfxCorners[2]->GetActiveSize().x,
					mvSize.y -  mvGfxCorners[2]->GetActiveSize().y,0));
				//Left Down
				mpSet->DrawGfx(mvGfxCorners[3], cVector3f(	0,mvSize.y - mvGfxCorners[3]->GetActiveSize().y,0));
			}

			mpSet->SetDrawOffset(0);
		}
		else
		{
			DrawBordersAndCorners(mpGfxBackground, mvGfxBorders, mvGfxCorners, vPos, mvSize);
		}
	}

	//-----------------------------------------------------------------------

	void cWidgetGroup::OnDrawAfterClip(float afTimeStep, cGuiClipRegion* apClipRegion)
	{
	}

	//-----------------------------------------------------------------------

};
