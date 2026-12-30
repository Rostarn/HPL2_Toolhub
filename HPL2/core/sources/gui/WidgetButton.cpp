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

#include "gui/WidgetButton.h"

#include "system/LowLevelSystem.h"

#include "math/Math.h"

#include "system/String.h"

#include "gui/Gui.h"
#include "gui/GuiSkin.h"
#include "gui/GuiSet.h"
#include "gui/GuiGfxElement.h"

#include "graphics/FontData.h"

namespace hpl {

	//////////////////////////////////////////////////////////////////////////
	// CONSTRUCTORS
	//////////////////////////////////////////////////////////////////////////

	//-----------------------------------------------------------------------

	cWidgetButton::cWidgetButton(cGuiSet *apSet, cGuiSkin *apSkin) : iWidget(eWidgetType_Button,apSet, apSkin)
	{
		mbToggleable = false;
		mbPressed = false;
		mpImage = NULL;

		mfTimer = 0;
		mbRepeatActive = false;
		mfRepeatPeriod = 1;
		mlRepeatTimes = 0;
		mAccentColor = cColor(0.0f, 0.0f, 0.0f, 0.0f);
	}

	//-----------------------------------------------------------------------

	cWidgetButton::~cWidgetButton()
	{
		if(mpImage && mbDestroyImage)
		{
			mpGui->DestroyGfx(mpImage);
		}
	}

	//-----------------------------------------------------------------------

	//////////////////////////////////////////////////////////////////////////
	// PUBLIC METHODS
	//////////////////////////////////////////////////////////////////////////

	//-----------------------------------------------------------------------
	
	void cWidgetButton::SetImage(cGuiGfxElement *apImage, bool abDestroyImage)
	{
		mpImage = apImage;
		mbDestroyImage = abDestroyImage;
	}

	//-----------------------------------------------------------------------

	void cWidgetButton::SetRepeatFreq(float afFreq)
	{
		mfRepeatPeriod = 1/afFreq;
	}

	void cWidgetButton::SetPressed(bool abX, bool abGenCallback)
	{
		if(mbToggleable)
		{
			mbPressed = abX;
			cGuiMessageData data;
			if(abGenCallback)
				ProcessMessage(eGuiMessage_ButtonPressed, data);
		}
	}

	//-----------------------------------------------------------------------

	//////////////////////////////////////////////////////////////////////////
	// PROTECTED METHODS
	//////////////////////////////////////////////////////////////////////////

	//-----------------------------------------------------------------------

	void cWidgetButton::OnLoadGraphics()
	{
		/////////////////////////
		//Up
		mpGfxBackgroundUp = mpSkin->GetGfx(eGuiSkinGfx_ButtonUpBackground);

		mvGfxBordersUp[0] = mpSkin->GetGfx(eGuiSkinGfx_ButtonUpBorderRight);
		mvGfxBordersUp[1] = mpSkin->GetGfx(eGuiSkinGfx_ButtonUpBorderLeft);
		mvGfxBordersUp[2] = mpSkin->GetGfx(eGuiSkinGfx_ButtonUpBorderUp);
		mvGfxBordersUp[3] = mpSkin->GetGfx(eGuiSkinGfx_ButtonUpBorderDown);

		mvGfxCornersUp[0] = mpSkin->GetGfx(eGuiSkinGfx_ButtonUpCornerLU);
		mvGfxCornersUp[1] = mpSkin->GetGfx(eGuiSkinGfx_ButtonUpCornerRU);
		mvGfxCornersUp[2] = mpSkin->GetGfx(eGuiSkinGfx_ButtonUpCornerRD);
		mvGfxCornersUp[3] = mpSkin->GetGfx(eGuiSkinGfx_ButtonUpCornerLD);

		/////////////////////////
		//Down
		mpGfxBackgroundDown = mpSkin->GetGfx(eGuiSkinGfx_ButtonDownBackground);

		mvGfxBordersDown[0] = mpSkin->GetGfx(eGuiSkinGfx_ButtonDownBorderRight);
		mvGfxBordersDown[1] = mpSkin->GetGfx(eGuiSkinGfx_ButtonDownBorderLeft);
		mvGfxBordersDown[2] = mpSkin->GetGfx(eGuiSkinGfx_ButtonDownBorderUp);
		mvGfxBordersDown[3] = mpSkin->GetGfx(eGuiSkinGfx_ButtonDownBorderDown);

		mvGfxCornersDown[0] = mpSkin->GetGfx(eGuiSkinGfx_ButtonDownCornerLU);
		mvGfxCornersDown[1] = mpSkin->GetGfx(eGuiSkinGfx_ButtonDownCornerRU);
		mvGfxCornersDown[2] = mpSkin->GetGfx(eGuiSkinGfx_ButtonDownCornerRD);
		mvGfxCornersDown[3] = mpSkin->GetGfx(eGuiSkinGfx_ButtonDownCornerLD);
	}

	//-----------------------------------------------------------------------

	void cWidgetButton::OnDraw(float afTimeStep, cGuiClipRegion *apClipRegion)
	{
		cVector3f vOffset = 0;
		if(mbPressed) vOffset = mpSkin->GetAttribute(eGuiSkinAttribute_ButtonPressedContentOffset);

		bool bModern = (mpSkin && mpSkin->IsModernDarkTheme());
		bool bIconAndText = (bModern && mpImage != NULL && msText.empty() == false);

		float fIconX = 0.0f;
		float fTextX = 0.0f;
		if(bIconAndText)
		{
			const float fImgW = mpImage->GetImageSize().x;
			if(fImgW <= 15.5f && mpDefaultFontType != NULL)
			{
				const float fGap = 5.0f;
				const float fTextW = mpDefaultFontType->GetLength(mvDefaultFontSize, msText.c_str());
				const float fTotalW = fImgW + fGap + fTextW;
				fIconX = cMath::Max(6.0f, floorf((mvSize.x - fTotalW) * 0.5f));
				fTextX = fIconX + fImgW + fGap;
			}
			else
			{
				const float fPadX = (mvSize.x < 78.0f) ? 6.0f : 9.0f;
				const float fGap = (mvSize.x < 78.0f) ? 4.0f : 8.0f;
				fIconX = fPadX;
				fTextX = fPadX + fImgW + fGap;
			}
		}

		////////////////////////////////
		// Image
		if(mpImage)
		{
			cColor color = IsEnabled() ? cColor(1) : cColor(1, bModern ? 0.34f : 0.2f);
			if(bIconAndText)
			{
				mpSet->DrawGfx( mpImage, GetGlobalPosition() +
								cVector3f(	fIconX,
											mvSize.y/2 - mpImage->GetImageSize().y/2, 0.2f) + vOffset,
								-1,
								color
								);
			}
			else
			{
				mpSet->DrawGfx( mpImage,GetGlobalPosition()+
								cVector3f(	mvSize.x/2 - mpImage->GetImageSize().x/2, 
											mvSize.y/2 - mpImage->GetImageSize().y/2,0.2f) + vOffset,
								-1,
								color
								);
			}
		}

		////////////////////////////////
		// Text
		if(msText.empty() == false)
		{
			cColor textCol = IsEnabled()
				? mDefaultFontColor
				: (bModern ? mpSkin->GetFont(eGuiSkinFont_Disabled)->mColor : cColor(0.5f,1));
			if(bModern && IsEnabled() && mbPressed)
			{
				const cColor& acc = mpSkin->GetThemeColors().mAccent;
				float fAccLum = acc.r * 0.299f + acc.g * 0.587f + acc.b * 0.114f;
				textCol = (fAccLum > 0.62f) ? cColor(0.08f, 0.09f, 0.12f, 1.0f) : cColor(0.98f, 0.99f, 1.0f, 1.0f);
			}

			if(bIconAndText)
			{
				DrawDefaultText( msText, GetGlobalPosition() +
								cVector3f(fTextX, mvSize.y/2 - mvDefaultFontSize.y/2, 0.5f) + vOffset,
								eFontAlign_Left, textCol);
			}
			else
			{
				DrawDefaultText( msText, GetGlobalPosition() +
								cVector3f(mvSize.x/2, mvSize.y/2 - mvDefaultFontSize.y/2, 0.5f) + vOffset,
								eFontAlign_Center, textCol);
			}
		}
		

		////////////////////////////////
		// Borders and background
		if(mbPressed)
		{
			DrawBordersAndCorners(	mpGfxBackgroundDown, mvGfxBordersDown, mvGfxCornersDown, 
									GetGlobalPosition(), mvSize);
		}
		else
		{
			DrawBordersAndCorners(	mpGfxBackgroundUp, mvGfxBordersUp, mvGfxCornersUp, 
									GetGlobalPosition(), mvSize);
		}

		// Modern studio styling: subtle top specular sheen, optional colored left accent strip & crisp hover glow
		if(bModern)
		{
			const bool bHovered = IsEnabled() && GetMouseIsOver();
			const bool bLight = mpSkin->GetThemeColors().mbLightMode;
			const bool bHasAccent = (mAccentColor.a > 0.01f);
			cVector3f vP = GetGlobalPosition();

			// Crisp 1px top specular bevel sheen on unpressed buttons
			if(!mbPressed && mvSize.x > 6.0f && mvSize.y > 6.0f)
			{
				cColor sheen = bLight ? cColor(1.0f, 1.0f, 1.0f, 0.35f) : cColor(1.0f, 1.0f, 1.0f, 0.065f);
				mpSet->DrawGfx(cGui::mpGfxRect, vP + cVector3f(2.0f, 1.0f, 0.11f), cVector2f(mvSize.x - 4.0f, 1.0f), sheen);
			}

			// Optional studio left colored accent bar + tinted wash (Button Reference style!)
			if(bHasAccent && mvSize.y >= 12.0f)
			{
				float fStripAlpha = IsEnabled() ? (mbPressed ? 1.0f : (bHovered ? 0.96f : 0.80f)) : 0.32f;
				cColor stripCol(mAccentColor.r, mAccentColor.g, mAccentColor.b, fStripAlpha);
				mpSet->DrawGfx(cGui::mpGfxRect, vP + cVector3f(1.0f, 3.0f, 0.18f),
								cVector2f(3.0f, cMath::Max(4.0f, mvSize.y - 6.0f)), stripCol);

				if(IsEnabled() && (bHovered || mbPressed))
				{
					cColor washCol(mAccentColor.r, mAccentColor.g, mAccentColor.b, mbPressed ? 0.22f : 0.13f);
					mpSet->DrawGfx(cGui::mpGfxRect, vP + cVector3f(4.0f, 1.0f, 0.12f),
									cVector2f(cMath::Max(1.0f, mvSize.x - 5.0f), mvSize.y - 2.0f), washCol);

					cColor rimCol(mAccentColor.r, mAccentColor.g, mAccentColor.b, mbPressed ? 0.88f : 0.55f);
					mpSet->DrawGfx(cGui::mpGfxRect, vP + cVector3f(0, 0, 0.17f), cVector2f(mvSize.x, 1.0f), rimCol);
					mpSet->DrawGfx(cGui::mpGfxRect, vP + cVector3f(0, mvSize.y - 1.0f, 0.17f), cVector2f(mvSize.x, 1.0f), rimCol);
					mpSet->DrawGfx(cGui::mpGfxRect, vP + cVector3f(mvSize.x - 1.0f, 0, 0.17f), cVector2f(1.0f, mvSize.y), rimCol);
				}
			}
			else if(bIconAndText && mbToggleable && mbPressed)
			{
				mpSet->DrawGfx(cGui::mpGfxRect, vP + cVector3f(1, 4, 0.18f),
								cVector2f(3, cMath::Max(4.0f, mvSize.y - 8.0f)),
								mpSkin->GetThemeColors().mAccentBright);
			}

			// Modern subtle hover highlight
			if(bHovered && !bHasAccent)
			{
				cColor hovCol = (bLight && !mbPressed) ? cColor(0.0f, 0.0f, 0.0f, 0.06f) : cColor(1.0f, 1.0f, 1.0f, 0.08f);
				mpSet->DrawGfx(cGui::mpGfxRect, vP + cVector3f(1, 1, 0.12f),
								mvSize - cVector2f(2, 2), hovCol);
				if(!mbPressed)
				{
					const cColor& acc = mpSkin->GetThemeColors().mAccent;
					cColor hovRim(acc.r, acc.g, acc.b, 0.38f);
					mpSet->DrawGfx(cGui::mpGfxRect, vP + cVector3f(0, 0, 0.16f), cVector2f(mvSize.x, 1.0f), hovRim);
					mpSet->DrawGfx(cGui::mpGfxRect, vP + cVector3f(0, mvSize.y - 1.0f, 0.16f), cVector2f(mvSize.x, 1.0f), hovRim);
					mpSet->DrawGfx(cGui::mpGfxRect, vP + cVector3f(0, 0, 0.16f), cVector2f(1.0f, mvSize.y), hovRim);
					mpSet->DrawGfx(cGui::mpGfxRect, vP + cVector3f(mvSize.x - 1.0f, 0, 0.16f), cVector2f(1.0f, mvSize.y), hovRim);
				}
			}
		}
	}

	//-----------------------------------------------------------------------

	void cWidgetButton::OnUpdate(float afTimeStep)
	{
		if(mbPressed && mbRepeatActive)
		{
			mfTimer+=afTimeStep;

			if(mfTimer>mfRepeatPeriod)
			{
				mfTimer=0;
				mlRepeatTimes++;

				ProcessMessage(eGuiMessage_ButtonPressed, mPressedData);
			}

		}
	}

	//-----------------------------------------------------------------------
	
	bool cWidgetButton::OnMouseMove(const cGuiMessageData& aData)
	{
		return true;
	}

	//-----------------------------------------------------------------------

	bool cWidgetButton::OnMouseDown(const cGuiMessageData& aData)
	{
		if(IsEnabled() && aData.mlVal==eGuiMouseButton_Left)
		{
			if(mbToggleable)
			{
				mbPressed = !mbPressed;
				cGui::TriggerUiSound(eGuiUiSound_Click);
				ProcessMessage(eGuiMessage_ButtonPressed,aData);
			}
			else
				mbPressed = true;

			mPressedData = aData;

			return true;
		}
		return false;
	}

	//-----------------------------------------------------------------------

	bool cWidgetButton::OnMouseUp(const cGuiMessageData& aData)
	{
		if(IsEnabled() && aData.mlVal==eGuiMouseButton_Left)
		{
			if(GetMouseIsOver()==false) return false;

			if(mbToggleable==false)
			{
				if(mbPressed && mlRepeatTimes==0)
				{
					cGui::TriggerUiSound(eGuiUiSound_Click);
					ProcessMessage(eGuiMessage_ButtonPressed,aData);
				}
				mbPressed = false;
				mlRepeatTimes = 0;
			}

			return true;
		}

		return false;
	}

	//-----------------------------------------------------------------------

	bool cWidgetButton::OnMouseEnter(const cGuiMessageData& aData)
	{
		return false;
	}
	
	//-----------------------------------------------------------------------
	
	bool cWidgetButton::OnMouseLeave(const cGuiMessageData& aData)
	{
		if(mbToggleable==false)
			mbPressed = false;

		return false;
	}

	//-----------------------------------------------------------------------

	bool cWidgetButton::OnLostFocus(const cGuiMessageData& aData)
	{
		if(mbToggleable==false)
			mbPressed = false;

		return false;
	}

	//-----------------------------------------------------------------------

	bool cWidgetButton::OnUIButtonPress(const cGuiMessageData& aData)
	{
		if(HasFocus())
		{
			if(aData.mlVal==eUIButton_Primary)
				return OnMouseDown(cGuiMessageData(eGuiMouseButton_Left));
		}
		
		return false;
	}

	bool cWidgetButton::OnUIButtonRelease(const cGuiMessageData& aData)
	{
		if(HasFocus())
		{
			if(aData.mlVal==eUIButton_Primary)
			{
				// Lil hack: make widget think mouse is over.
				bool bPrevMouseOver = mbMouseIsOver;
				mbMouseIsOver = true;
				{
					OnMouseUp(cGuiMessageData(eGuiMouseButton_Left));
				}
				mbMouseIsOver = bPrevMouseOver;

				return true;
			}
		}

		return false;
	}

	//-----------------------------------------------------------------------

}
