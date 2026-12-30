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

#include "gui/WidgetTextBox.h"

#include "system/LowLevelSystem.h"

#include "math/Math.h"

#include "graphics/FontData.h"

#include "system/String.h"
#include "system/Platform.h"

#include "gui/Gui.h"
#include "gui/GuiSkin.h"
#include "gui/GuiSet.h"
#include "gui/GuiGfxElement.h"

#include "input/Input.h"
#include "input/Keyboard.h"
#include "input/Mouse.h"

#include "gui/WidgetButton.h"

namespace hpl {

	int cWidgetTextBox::mlDefaultDecimals = 3;

	//////////////////////////////////////////////////////////////////////////
	// CONSTRUCTORS
	//////////////////////////////////////////////////////////////////////////

	//-----------------------------------------------------------------------

	cWidgetTextBox::cWidgetTextBox(cGuiSet *apSet, cGuiSkin *apSkin, eWidgetTextBoxInputType aType) : iWidget(eWidgetType_TextBox,apSet, apSkin)
	{
		mvButtons[0] = NULL;
		mvButtons[1] = NULL;
		mInputType = aType;
		mbShowButtons = false;
		
		LoadGraphics();

		mpPointerGfx = mpSkin->GetGfx(eGuiSkinGfx_PointerText);
		mpPrevAttention = NULL;

		mlMarkerCharPos = -1;
		mlSelectedTextEnd = -1;

		mlFirstVisibleChar =0;
		mlVisibleCharSize =0;

		mfTextMaxSize =0;
		mfMaxTextSizeNeg =0;

		mlMaxCharacters = -1;

		mlVisibleCharSize =0;

		mbPressed = false;

		mbCanEdit = true;

		msIllegalChars = _W("");
		
		mbLegalCharCodeLimitEnabled = false;
		mlLegalCharCodeMaxLimit = 0;
		mlLegalCharCodeMinLimit = 0;

		mbChangedSinceLastEnter = false;
		mbForceCallBackOnEnter = false;
		mbCallbackOnLostFocus = true;

		mbHasLowerBound = false;
		mbHasUpperBound = false;
		mfLowerBound = 0;
		mfUpperBound = 0;

		mlDecimals = -1;

		mfNumericAdd = 0.5f;
		mfNumericValue = 0;
		mbNumericValueUpdated = true;

		mbUIKeyboardOpen = false;
		mfCaretBlinkTimer = 0.0f;

		mbScrubDragging = false;
		mbScrubHoverWheel = false;
		mbScrubShiftMode = false;
		mfScrubStartX = 0.0f;
		mfScrubStartVal = 0.0f;
		mfScrubTickPhase = 0.0f;
		mfScrubLastAppliedVal = 0.0f;
	}

	//-----------------------------------------------------------------------

	cWidgetTextBox::~cWidgetTextBox()
	{
		if(mpSet->IsDestroyingSet()==false)
		{
			for(int i=0;i<2;++i)
				if(mvButtons[i]) mpSet->DestroyWidget(mvButtons[i]);
		}
	}

	//-----------------------------------------------------------------------

	//////////////////////////////////////////////////////////////////////////
	// PUBLIC METHODS
	//////////////////////////////////////////////////////////////////////////

	//-----------------------------------------------------------------------

	void cWidgetTextBox::SetDefaultFontSize(const cVector2f& avSize)
	{
		iWidget::SetDefaultFontSize(avSize);
		OnChangeSize();
	}

	//-----------------------------------------------------------------------
	
	void cWidgetTextBox::SetMaxTextLength(int alLength)
	{
		if(mlMaxCharacters == alLength) return;

		mlMaxCharacters = alLength;

		if(mlMaxCharacters >=0 && (int)msText.size() > mlMaxCharacters)
		{
			SetText(cString::SubW(msText,0,mlMaxCharacters));
			
			if(mlSelectedTextEnd >= mlMaxCharacters) mlSelectedTextEnd = mlMaxCharacters-1;
			if(mlMarkerCharPos >= mlMaxCharacters) mlMarkerCharPos = mlMaxCharacters-1;

			OnChangeText();
		}
	}

	//-----------------------------------------------------------------------

	void cWidgetTextBox::SetSelectedText(int alStart, int alCount)
	{
		int lTextLen = (int)msText.length();

		if(alStart<0)
			alStart = 0;
		if(alStart>lTextLen)
			alStart = lTextLen;
		mlSelectedTextEnd=alStart;

		if(alCount==-1)
			alCount = lTextLen-mlSelectedTextEnd;

        SetMarkerPos(mlSelectedTextEnd+alCount);
	}

	//-----------------------------------------------------------------------

	cVector2f cWidgetTextBox::GetBackgroundSize()
	{
		return cVector2f(mvSize.x - mvGfxCorners[0]->GetActiveSize().x - 
										mvGfxCorners[1]->GetActiveSize().x,
						mvSize.y - mvGfxCorners[0]->GetActiveSize().y -
									mvGfxCorners[2]->GetActiveSize().y);
	}

	//-----------------------------------------------------------------------

	void cWidgetTextBox::SetMaxTextSizeNeg(float afX)
	{
		mfMaxTextSizeNeg = afX;

		OnChangeSize();
	}

	//-----------------------------------------------------------------------

	void cWidgetTextBox::SetCanEdit(bool abX)
	{
		mbCanEdit = abX;

		if(mbCanEdit)	mpPointerGfx = mpSkin->GetGfx(eGuiSkinGfx_PointerText);
		else			mpPointerGfx = mpSkin->GetGfx(eGuiSkinGfx_PointerNormal);

		for(int i=0;i<2;++i)
		{
			cWidgetButton* pButton = mvButtons[i];
			if(pButton)
				pButton->SetEnabled(mbCanEdit);
		}

	}

	//-----------------------------------------------------------------------

	void cWidgetTextBox::SetNumericValue(float afX)
	{
		if(mInputType!=eWidgetTextBoxInputType_Numeric)
			return;

		if(mbHasLowerBound && afX<mfLowerBound)
			afX = mfLowerBound;
		if(mbHasUpperBound && afX>mfUpperBound)
			afX = mfUpperBound;

		if(mfNumericValue==afX)
			return;

		mfNumericValue = afX;

		tWString sText = cString::ToStringW(mfNumericValue, GetDecimals(), true);
		SetText(sText);

		SetTextUpdated();
		mbNumericValueUpdated = false;
	}

	//-----------------------------------------------------------------------

	float cWidgetTextBox::GetNumericValue()
	{
		if(mbNumericValueUpdated)
		{
			mbNumericValueUpdated = false;
			mfNumericValue = cString::ToFloat(cString::To8Char(msText).c_str(), 0);
			mfNumericValue = cMath::RoundFloatToDecimals(mfNumericValue, GetDecimals());
		}

		return mfNumericValue;
	}

	//-----------------------------------------------------------------------

	void cWidgetTextBox::SetLowerBound(bool abX, float afValue)
	{
		mbHasLowerBound = abX;
		mfLowerBound = afValue;
	}

	//-----------------------------------------------------------------------

	void cWidgetTextBox::SetUpperBound(bool abX, float afValue)
	{
		mbHasUpperBound = abX;
		mfUpperBound = afValue;
	}

	//-----------------------------------------------------------------------

	int cWidgetTextBox::GetDecimals()
	{
		if(mlDecimals<0)
			return mlDefaultDecimals;

		return mlDecimals;
	}

	//-----------------------------------------------------------------------

	void cWidgetTextBox::SetIllegalChars(const tWString &asIllegalChars)
	{
		msIllegalChars = asIllegalChars;
	}

	const tWString& cWidgetTextBox::GetIllegalChars()
	{
		return msIllegalChars;
	}

	//-----------------------------------------------------------------------

	void cWidgetTextBox::SetLegalCharCodeLimitEnabled(bool abX)
	{
		mbLegalCharCodeLimitEnabled = abX;
	}
	
	void cWidgetTextBox::SetLegalCharCodeMinLimit(wchar_t alX)
	{
		mlLegalCharCodeMinLimit = alX;
	}
	
	void cWidgetTextBox::SetLegalCharCodeMaxLimit(wchar_t alX)
	{
		mlLegalCharCodeMaxLimit = alX;
	}

	//-----------------------------------------------------------------------

	//////////////////////////////////////////////////////////////////////////
	// PROTECTED METHODS
	//////////////////////////////////////////////////////////////////////////
	
	//-----------------------------------------------------------------------

	bool cWidgetTextBox::Widget_OnValueUp(iWidget* apWidget, const cGuiMessageData& aData)
	{
		if(UseScrubWheel())
		{
			if(mbEnabled==false || mbCanEdit==false) return false;
			if(ApplyScrubStep(GetNumericValue() + mfNumericAdd))
				mfScrubTickPhase += 5.0f;
			return true;
		}
		ButtonPressed(mvButtons[0], cGuiMessageData());
		return true;
	}
	kGuiCallbackDeclaredFuncEnd(cWidgetTextBox, Widget_OnValueUp);

	//-----------------------------------------------------------------------

	bool cWidgetTextBox::Widget_OnValueDown(iWidget* apWidget, const cGuiMessageData& aData)
	{
		if(UseScrubWheel())
		{
			if(mbEnabled==false || mbCanEdit==false) return false;
			if(ApplyScrubStep(GetNumericValue() - mfNumericAdd))
				mfScrubTickPhase -= 5.0f;
			return true;
		}
		ButtonPressed(mvButtons[1], cGuiMessageData());
		return true;
	}
	kGuiCallbackDeclaredFuncEnd(cWidgetTextBox, Widget_OnValueDown);

	//-----------------------------------------------------------------------

	bool cWidgetTextBox::ButtonPressed(iWidget* apWidget, const cGuiMessageData& aData)
	{
		if(IsEnabled()==false)
			return false;

		float fAdd=0;

		if(apWidget==mvButtons[0])
		{
			fAdd = mfNumericAdd;
		}
		else if(apWidget==mvButtons[1])
		{
			fAdd = -mfNumericAdd;
		}

		if(fAdd==0)
			return true;

		SetNumericValue(GetNumericValue()+fAdd);

		return OnEnter(aData);
	}
	kGuiCallbackDeclaredFuncEnd(cWidgetTextBox, ButtonPressed);

	//-----------------------------------------------------------------------

	int cWidgetTextBox::GetLastCharInSize(int alStartPos, float afMaxSize, float afLengthAdd)
	{
		int lCharPos = (int)msText.size();
		float fLength =0;
		int lFirst = mpDefaultFontType->GetFirstChar();
		int lLast = mpDefaultFontType->GetLastChar();
		for(int i=alStartPos; i< (int)msText.size(); ++i)
		{
			if(i < lFirst || i >lLast) continue;

			cGlyph* pGlyph = mpDefaultFontType->GetGlyph(msText[i] - lFirst);
			if(pGlyph==NULL)continue;

			fLength += pGlyph->mfAdvance * mvDefaultFontSize.x;
			if(fLength + afLengthAdd >= afMaxSize)
			{
				lCharPos = i;
				break;
			}
		}

		return lCharPos;
	}
	
	//-----------------------------------------------------------------------

	int cWidgetTextBox::GetFirstCharInSize(int alStartPos, float afMaxSize, float afLengthAdd)
	{
		int lCharPos = 0;
		float fLength =0;
		int lFirst = mpDefaultFontType->GetFirstChar();
		int lLast = mpDefaultFontType->GetLastChar();
		for(int i=alStartPos; i>=0 ; --i)
		{
			if(i < lFirst || i >lLast) continue;

			cGlyph* pGlyph = mpDefaultFontType->GetGlyph(msText[i] - lFirst);
			if(pGlyph==NULL)continue;

			fLength += pGlyph->mfAdvance * mvDefaultFontSize.x;
			if(fLength + afLengthAdd >= afMaxSize)
			{
				lCharPos = i;
				break;
			}
		}

		return lCharPos;
	}

	//-----------------------------------------------------------------------

	bool cWidgetTextBox::WidgetConsiderSomeCharsIllegal()
	{
		if(msIllegalChars.length()>0) return true;
		if(mbLegalCharCodeLimitEnabled) return true;
		return false;
	}
	
	bool cWidgetTextBox::IsIllegalChar(wchar_t alChar)
	{
		for(size_t i=0; i<msIllegalChars.length(); ++i)
		{
			if(msIllegalChars[i] == alChar) return true;
		}

        if(mbLegalCharCodeLimitEnabled)
		{
			if(alChar > mlLegalCharCodeMaxLimit) return true;
			if(alChar < mlLegalCharCodeMinLimit) return true;
		}
		return false;
	}

	//-----------------------------------------------------------------------

	void cWidgetTextBox::SetTextUpdated()
	{
		mbChangedSinceLastEnter = true;

		if(mInputType==eWidgetTextBoxInputType_Numeric)
			mbNumericValueUpdated = true;
	}

	//-----------------------------------------------------------------------

	bool cWidgetTextBox::UseScrubWheel() const
	{
		return (mInputType == eWidgetTextBoxInputType_Numeric &&
				mbShowButtons &&
				mpSkin && mpSkin->IsModernDarkTheme());
	}

	//-----------------------------------------------------------------------

	bool cWidgetTextBox::IsPointOnScrubWheel(const cVector2f& avWorldPos)
	{
		if(UseScrubWheel() == false) return false;
		const cVector3f& vGPos = GetGlobalPosition();
		cVector2f vLocal = avWorldPos - cVector2f(vGPos.x, vGPos.y);
		return (vLocal.y >= mvSize.y - 15.5f && vLocal.y <= mvSize.y + 2.0f &&
				vLocal.x >= -2.0f && vLocal.x <= mvSize.x + 2.0f);
	}

	//-----------------------------------------------------------------------

	bool cWidgetTextBox::IsShiftHeld() const
	{
		if(mpGui == NULL || mpGui->GetInput() == NULL) return false;
		iKeyboard* pKB = mpGui->GetInput()->GetKeyboard();
		if(pKB == NULL) return false;
		return pKB->KeyIsDown(eKey_LeftShift) || pKB->KeyIsDown(eKey_RightShift);
	}

	//-----------------------------------------------------------------------

	float cWidgetTextBox::GetScrubStep(bool abFine) const
	{
		float fBase = (mfNumericAdd > 0.00001f) ? mfNumericAdd : 0.1f;
		int lDec = (mlDecimals < 0) ? mlDefaultDecimals : mlDecimals;
		if(lDec == 0)
		{
			float fIntBase = cMath::Max(1.0f, floorf(fBase + 0.5f));
			if(abFine)
				return 1.0f;
			return fIntBase;
		}

		bool bSmallRange = (mbHasLowerBound && mbHasUpperBound && (mfUpperBound - mfLowerBound) <= 6.0f);
		float fMinDecStep = powf(10.0f, (float)(-cMath::Min(lDec, 4)));

		if(abFine)
		{
			if(bSmallRange) return cMath::Max(fMinDecStep, 0.01f);
			if(fBase >= 5.0f) return 1.0f;
			if(fBase >= 1.0f) return 0.1f;
			return cMath::Max(fMinDecStep, cMath::RoundFloatToDecimals(fBase * 0.2f, cMath::Min(lDec, 4)));
		}
		else
		{
			if(bSmallRange)
			{
				float fRng = mfUpperBound - mfLowerBound;
				float fNice = (fRng <= 2.5f) ? 0.1f : 0.25f;
				return cMath::Min(fBase, fNice);
			}
			return fBase;
		}
	}

	//-----------------------------------------------------------------------

	bool cWidgetTextBox::ApplyScrubStep(float afNewValue)
	{
		if(mbHasLowerBound && afNewValue < mfLowerBound) afNewValue = mfLowerBound;
		if(mbHasUpperBound && afNewValue > mfUpperBound) afNewValue = mfUpperBound;
		afNewValue = cMath::RoundFloatToDecimals(afNewValue, GetDecimals());
		if(fabsf(afNewValue) < 0.000001f) afNewValue = 0.0f;
		if(fabsf(afNewValue - GetNumericValue()) < 0.00001f) return false;

		SetNumericValue(afNewValue);
		OnEnter(cGuiMessageData());
		return true;
	}

	//-----------------------------------------------------------------------


	int cWidgetTextBox::WorldToCharPos(const cVector2f &avWorldPos)
	{
		float fTextPos =	WorldToLocalPosition(avWorldPos).x - 
							mvGfxCorners[0]->GetActiveSize().x + 3;

		int lMarkerCharPos;
		if(fTextPos >0)
		{
			lMarkerCharPos = GetLastCharInSize(mlFirstVisibleChar,fTextPos,3.0f);
		}
		else
		{
			lMarkerCharPos =mlFirstVisibleChar;
		}

		return lMarkerCharPos;
	}

	//-----------------------------------------------------------------------

	float cWidgetTextBox::CharToLocalPos(int alChar)
	{
		float fMarkerPos = -2;
		if(alChar>0 && alChar - mlFirstVisibleChar >0)
		{
			fMarkerPos = mpDefaultFontType->GetLength(mvDefaultFontSize,
				cString::SubW(msText,mlFirstVisibleChar,alChar-mlFirstVisibleChar).c_str());
		}
		return fMarkerPos;
	}

	//-----------------------------------------------------------------------

	void cWidgetTextBox::SetMarkerPos(int alPos)
	{
		mlMarkerCharPos = alPos;
		if(mlMarkerCharPos < 0) mlMarkerCharPos =0;
		if(mlMarkerCharPos > (int)msText.size() && msText.size()>0) mlMarkerCharPos =(int)msText.size();

		if(mlMarkerCharPos > mlFirstVisibleChar + mlVisibleCharSize)
		{
			mlFirstVisibleChar =	GetFirstCharInSize(mlMarkerCharPos,mfTextMaxSize,0)+1;
			if(msText.size()<=1) mlFirstVisibleChar =0;
			OnChangeText();
		}
		else if(mlMarkerCharPos < mlFirstVisibleChar)
		{
			mlFirstVisibleChar = mlMarkerCharPos;
			OnChangeText();
		}

	}
	
	//-----------------------------------------------------------------------

	void cWidgetTextBox::OnChangeSize()
	{
		bool bModern = (mpSkin && mpSkin->IsModernDarkTheme());
		bool bWheel = UseScrubWheel();
		float fVPad = bModern ? 3.0f : 2.0f;
		float fWheelH = bWheel ? 14.0f : 0.0f;
		mvSize.y =	mvGfxBorders[0]->GetActiveSize().y +
					mvGfxBorders[2]->GetActiveSize().y +
					mvDefaultFontSize.y + fVPad * 2.0f + fWheelH;

		float fButtonWidth = 0;
		if(mInputType==eWidgetTextBoxInputType_Numeric && mvButtons[0] && !bWheel)
		{
			if(bModern)
			{
				float fBtnW = 14.0f;
				float fBtnH = (mvSize.y - 2.0f) * 0.5f;
				for(int i=0; i<2; ++i)
				{
					mvButtons[i]->SetPosition(cVector3f(mvSize.x - fBtnW - 1.0f, 1.0f + i * fBtnH, 0.1f));
					mvButtons[i]->SetSize(cVector2f(fBtnW, fBtnH));
					mvButtons[i]->SetDefaultFontSize(cVector2f(9.5f));
				}
				fButtonWidth = fBtnW + 1.0f;
			}
			else
			{
				fButtonWidth = mvButtons[0]->GetSize().x;
			}
		}

		mfTextMaxSize = mvSize.x - mvGfxBorders[0]->GetActiveSize().x -
						mvGfxBorders[1]->GetActiveSize().x  - 3 * 2 -
						mfMaxTextSizeNeg - fButtonWidth;

		OnChangeText();
	}

	//-----------------------------------------------------------------------

	void cWidgetTextBox::OnChangeText()
	{
		if(msText == _W(""))
			mlVisibleCharSize = 0;
		else
			mlVisibleCharSize = GetLastCharInSize(	mlFirstVisibleChar,mfTextMaxSize,0) - 
													mlFirstVisibleChar;

		if(mlMaxCharacters >=0 && (int)msText.size() > mlMaxCharacters)
		{
			SetText(cString::SubW(msText,0,mlMaxCharacters));

			if(mlSelectedTextEnd >= mlMaxCharacters) mlSelectedTextEnd = mlMaxCharacters-1;
			if(mlMarkerCharPos >= mlMaxCharacters) mlMarkerCharPos = mlMaxCharacters-1;
		}

		if(mbTextChanged && mInputType == eWidgetTextBoxInputType_Numeric)
		{
			mbNumericValueUpdated = true;
		}
	}
	
	//-----------------------------------------------------------------------

	void cWidgetTextBox::OnInit()
	{
		if(mInputType!=eWidgetTextBoxInputType_Numeric)
			return;

		if(mbShowButtons==false)
			return;

		AddCallback(eGuiMessage_TextBoxValueUp, this, kGuiCallback(Widget_OnValueUp));
		AddCallback(eGuiMessage_TextBoxValueDown, this, kGuiCallback(Widget_OnValueDown));

		if(UseScrubWheel() == false)
		{
			for(int i=0;i<2;++i)
			{
				mvButtons[i] = mpSet->CreateWidgetButton(cVector3f(mvSize.x-10,1 + i*10.0f,0.1f), cVector2f(10), _W(""), this);
				mvButtons[i]->SetDefaultFontSize(12);
				mvButtons[i]->SetRepeatActive(true);
				mvButtons[i]->SetRepeatFreq(3);
				mvButtons[i]->AddCallback(eGuiMessage_ButtonPressed,this,kGuiCallback(ButtonPressed));
			}

			mvButtons[0]->SetText(_W("+"));
			mvButtons[1]->SetText(_W("-"));
		}

		// Init numeric value + text
		mfNumericValue = -1;
		SetNumericValue(0);
		OnChangeSize();
	}

	//-----------------------------------------------------------------------

	void cWidgetTextBox::OnLoadGraphics()
	{
		mpGfxMarker = mpSkin->GetGfx(eGuiSkinGfx_TextBoxMarker);
		mpGfxSelectedTextBack = mpSkin->GetGfx(eGuiSkinGfx_TextBoxSelectedTextBack);

		mpGfxBackground = mpSkin->GetGfx(eGuiSkinGfx_TextBoxBackground);

		mvGfxBorders[0] = mpSkin->GetGfx(eGuiSkinGfx_FrameBorderRight);
		mvGfxBorders[1] = mpSkin->GetGfx(eGuiSkinGfx_FrameBorderLeft);
		mvGfxBorders[2] = mpSkin->GetGfx(eGuiSkinGfx_FrameBorderUp);
		mvGfxBorders[3] = mpSkin->GetGfx(eGuiSkinGfx_FrameBorderDown);

		mvGfxCorners[0] = mpSkin->GetGfx(eGuiSkinGfx_FrameCornerLU);
		mvGfxCorners[1] = mpSkin->GetGfx(eGuiSkinGfx_FrameCornerRU);
		mvGfxCorners[2] = mpSkin->GetGfx(eGuiSkinGfx_FrameCornerRD);
		mvGfxCorners[3] = mpSkin->GetGfx(eGuiSkinGfx_FrameCornerLD);

		OnChangeSize();
	}

	//-----------------------------------------------------------------------

	void cWidgetTextBox::OnUpdate(float afTimeStep)
	{
		// Safety: if LMB was released outside the OS window during scrub drag, release attention cleanly
		if(mbScrubDragging && mpGui && mpGui->GetInput() && mpGui->GetInput()->GetMouse())
		{
			if(!mpGui->GetInput()->GetMouse()->ButtonIsDown(eMouseButton_Left))
			{
				mbScrubDragging = false;
				mbScrubHoverWheel = false;
				if(mpSet && mpSet->GetAttentionWidget() == this)
					mpSet->SetAttentionWidget(mpPrevAttention, false);
				if(mbCanEdit && mpSkin)
					mpPointerGfx = mpSkin->GetGfx(eGuiSkinGfx_PointerText);
			}
		}

		if(mlMarkerCharPos >= 0)
		{
			mfCaretBlinkTimer += afTimeStep;
			if(mfCaretBlinkTimer >= 1.06f)
				mfCaretBlinkTimer -= 1.06f;
		}
		else
		{
			mfCaretBlinkTimer = 0.0f;
		}
	}

	//-----------------------------------------------------------------------

	void cWidgetTextBox::OnDraw(float afTimeStep, cGuiClipRegion *apClipRegion)
	{
		bool bModern = (mpSkin && mpSkin->IsModernDarkTheme());

		////////////////////////////////
		// Text
		cColor col = IsEnabled()? mDefaultFontColor : mpSkin->GetFont(eGuiSkinFont_Disabled)->mColor;

		float fVPad = bModern ? 3.0f : 2.0f;
		cVector3f vTextAdd = cVector3f(bModern ? 5.0f : 3.0f, fVPad, 0.2f) + mvGfxCorners[0]->GetActiveSize();
		DrawDefaultText(cString::SubW(msText,mlFirstVisibleChar,mlVisibleCharSize),
						GetGlobalPosition()+ vTextAdd,
						eFontAlign_Left,col);

		//Marker
		if(mlMarkerCharPos >=0)
		{
			float fMarkerPos = CharToLocalPos(mlMarkerCharPos);
			bool bShowCaret = (!bModern) || (mfCaretBlinkTimer < 0.56f);
			if(bShowCaret)
			{
				mpSet->DrawGfx(	mpGfxMarker,GetGlobalPosition() + vTextAdd + cVector3f(fMarkerPos,0,0.1f),
								cVector2f(bModern ? 1.5f : 2.0f, mvDefaultFontSize.y));
			}

			//Selected text
			if(mlSelectedTextEnd >=0)
			{
				int lStart = mlMarkerCharPos < mlSelectedTextEnd ? mlMarkerCharPos : mlSelectedTextEnd;
				int lEnd = mlMarkerCharPos > mlSelectedTextEnd ? mlMarkerCharPos : mlSelectedTextEnd;
				int lSelectSize = lEnd - lStart;

				int lHighlightStart = mlFirstVisibleChar > lStart ? mlFirstVisibleChar : lStart;
				int lHighlightEnd =  mlFirstVisibleChar+mlVisibleCharSize < lEnd ? mlFirstVisibleChar+mlVisibleCharSize : lEnd;
				int lHighlightSize = lHighlightEnd - lHighlightStart;

				float fSelectEnd = CharToLocalPos(mlSelectedTextEnd);

				float fPos = fSelectEnd < fMarkerPos ? fSelectEnd : fMarkerPos;
				float fEnd = fSelectEnd > fMarkerPos ? fSelectEnd : fMarkerPos;
				
				if(fPos <0)fPos =0;
				if(fEnd > mfTextMaxSize) fEnd = mfTextMaxSize;
				
				float fSize = fEnd - fPos;

				mpSet->DrawGfx( mpGfxSelectedTextBack, GetGlobalPosition() + 
								vTextAdd + cVector3f(fPos,0,0.01f),
								cVector2f(fSize,mvDefaultFontSize.y));

				DrawDefaultTextHighlight(cString::SubW(msText,lHighlightStart,lHighlightSize), 
								GetGlobalPosition() + vTextAdd + cVector3f(fPos,0,0.02f),
								eFontAlign_Left);
			}
		}

		
		////////////////////////////////
		// Background and Borders
		DrawBordersAndCorners(	mpGfxBackground, mvGfxBorders, mvGfxCorners, 
								GetGlobalPosition(), mvSize);

		// Modern focus ring, subtle hover border & Tactile Knurled Scrub Wheel
		if(bModern)
		{
			const cGuiSkinThemeColors& tc = mpSkin->GetThemeColors();
			bool bWheel = UseScrubWheel();

			if(bWheel && mvSize.x > 16.0f && mvSize.y > 20.0f)
			{
				cVector3f vPos = GetGlobalPosition();
				float fZ = vPos.z + 0.14f;
				float fTrackH = 12.5f;
				float fTrackX = vPos.x + 2.0f;
				float fTrackY = vPos.y + mvSize.y - fTrackH - 1.5f;
				float fTrackW = cMath::Max(6.0f, mvSize.x - 4.0f);
				bool bEnabledEdit = IsEnabled() && mbCanEdit;
				bool bWheelHot = bEnabledEdit && (mbScrubDragging || mbScrubHoverWheel);
				bool bFineActive = mbScrubDragging && mbScrubShiftMode;

				// Subtle hairline divider between text readout and wheel track
				cColor divCol = bFineActive
					? cColor(0.98f, 0.78f, 0.24f, 0.85f)
					: (mbScrubDragging
						? cColor(tc.mAccent.r, tc.mAccent.g, tc.mAccent.b, 0.75f)
						: (tc.mbLightMode ? cColor(0.0f, 0.0f, 0.0f, 0.14f) : cColor(1.0f, 1.0f, 1.0f, 0.09f)));
				mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(fTrackX, fTrackY - 1.0f, fZ), cVector2f(fTrackW, 1.0f), divCol);

				// Recessed metallic wheel groove
				cColor grooveCol = tc.mbLightMode
					? cColor(0.78f, 0.81f, 0.86f, bEnabledEdit ? 0.95f : 0.45f)
					: cColor(0.032f, 0.038f, 0.052f, bEnabledEdit ? 0.96f : 0.45f);
				mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(fTrackX, fTrackY, fZ + 0.01f), cVector2f(fTrackW, fTrackH), grooveCol);

				float fCurVal = GetNumericValue();
				bool bBoundedBoth = (mbHasLowerBound && mbHasUpperBound && mfUpperBound > mfLowerBound);

				// Visible Min/Max gauge directly on the wheel!
				if(bBoundedBoth)
				{
					float fNorm = cMath::Clamp((fCurVal - mfLowerBound) / (mfUpperBound - mfLowerBound), 0.0f, 1.0f);
					float fFillW = fTrackW * fNorm;
					bool bAtLimit = (fNorm <= 0.001f || fNorm >= 0.999f);

					cColor fillCol = bAtLimit
						? cColor(0.95f, 0.65f, 0.18f, bEnabledEdit ? (bWheelHot ? 0.58f : 0.40f) : 0.16f)
						: (bFineActive
							? cColor(0.96f, 0.76f, 0.22f, 0.52f)
							: cColor(tc.mAccent.r, tc.mAccent.g, tc.mAccent.b, bEnabledEdit ? (bWheelHot ? 0.54f : 0.36f) : 0.14f));
					if(fFillW > 0.5f)
						mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(fTrackX, fTrackY, fZ + 0.02f), cVector2f(fFillW, fTrackH), fillCol);

					// Crisp min/max boundary wall caps
					cColor capMinCol = (fNorm <= 0.001f) ? cColor(0.98f, 0.72f, 0.22f, 0.98f) : cColor(tc.mAccent.r, tc.mAccent.g, tc.mAccent.b, 0.65f);
					cColor capMaxCol = (fNorm >= 0.999f) ? cColor(0.98f, 0.72f, 0.22f, 0.98f) : cColor(tc.mAccent.r, tc.mAccent.g, tc.mAccent.b, 0.65f);
					mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(fTrackX, fTrackY, fZ + 0.05f), cVector2f(2.0f, fTrackH), capMinCol);
					mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(fTrackX + fTrackW - 2.0f, fTrackY, fZ + 0.05f), cVector2f(2.0f, fTrackH), capMaxCol);

					// Bright needle indicator at current normalized position
					float fNeedleX = cMath::Clamp(fTrackX + fFillW - 1.0f, fTrackX, fTrackX + fTrackW - 2.0f);
					cColor needleCol = bAtLimit ? cColor(1.0f, 0.80f, 0.30f, 0.98f) : (bFineActive ? cColor(1.0f, 0.88f, 0.42f, 0.98f) : tc.mAccentBright);
					if(!bEnabledEdit) needleCol.a = 0.35f;
					mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(floorf(fNeedleX), fTrackY, fZ + 0.06f), cVector2f(2.5f, fTrackH), needleCol);
				}
				else if(mbHasLowerBound)
				{
					bool bAtMin = (fCurVal <= mfLowerBound + 0.0001f);
					cColor capCol = bAtMin ? cColor(0.98f, 0.72f, 0.22f, 0.98f) : cColor(tc.mAccent.r, tc.mAccent.g, tc.mAccent.b, 0.68f);
					mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(fTrackX, fTrackY, fZ + 0.05f), cVector2f(2.0f, fTrackH), capCol);
				}
				else if(mbHasUpperBound)
				{
					bool bAtMax = (fCurVal >= mfUpperBound - 0.0001f);
					cColor capCol = bAtMax ? cColor(0.98f, 0.72f, 0.22f, 0.98f) : cColor(tc.mAccent.r, tc.mAccent.g, tc.mAccent.b, 0.68f);
					mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(fTrackX + fTrackW - 2.0f, fTrackY, fZ + 0.05f), cVector2f(2.0f, fTrackH), capCol);
				}

				// Chunkier tactile scrolling knurled wheel notches
				float fStepPx = 6.5f;
				float fPhase = fmodf(mfScrubTickPhase, fStepPx);
				if(fPhase < 0.0f) fPhase += fStepPx;
				for(float fTX = fTrackX + 3.5f + fPhase; fTX < fTrackX + fTrackW - 3.5f; fTX += fStepPx)
				{
					float fNormX = ((fTX - fTrackX) / fTrackW) * 2.0f - 1.0f;
					float fShade = cMath::Clamp(1.0f - fNormX * fNormX * 0.65f, 0.28f, 1.0f);
					cColor notchCol;
					if(bFineActive)
						notchCol = cColor(1.0f, 0.84f, 0.34f, 0.95f * fShade);
					else if(mbScrubDragging)
						notchCol = cColor(tc.mAccentBright.r, tc.mAccentBright.g, tc.mAccentBright.b, 0.95f * fShade);
					else if(bWheelHot)
						notchCol = cColor(0.84f, 0.90f, 0.98f, 0.76f * fShade);
					else
						notchCol = tc.mbLightMode
							? cColor(0.32f, 0.36f, 0.44f, (bEnabledEdit ? 0.56f : 0.22f) * fShade)
							: cColor(0.68f, 0.75f, 0.86f, (bEnabledEdit ? 0.48f : 0.18f) * fShade);

					mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(floorf(fTX), fTrackY + 2.0f, fZ + 0.04f), cVector2f(2.0f, fTrackH - 4.0f), notchCol);
				}

				// Subtle right-aligned range hint (or FINE cue while holding Shift)
				if(bWheelHot && mlMarkerCharPos < 0 && mvSize.x >= 78.0f && mpDefaultFontType)
				{
					tWString sBadge;
					cColor badgeCol = cColor(tc.mTextMuted.r, tc.mTextMuted.g, tc.mTextMuted.b, 0.85f);
					if(bFineActive)
					{
						sBadge = _W("FINE");
						badgeCol = cColor(1.0f, 0.82f, 0.30f, 0.96f);
					}
					else if(bBoundedBoth && mvSize.x >= 96.0f)
					{
						int lRngDec = ((mfUpperBound - mfLowerBound) < 0.5f) ? 2 : 1;
						sBadge = cString::ToStringW(mfLowerBound, lRngDec, true) + _W("..") + cString::ToStringW(mfUpperBound, lRngDec, true);
					}

					if(!sBadge.empty())
					{
						cVector2f vSmallFont(8.5f, 8.5f);
						float fRngW = mpDefaultFontType->GetLength(vSmallFont, sBadge.c_str());
						float fValW = mpDefaultFontType->GetLength(mvDefaultFontSize, msText.c_str());
						if(fValW + fRngW + 12.0f < mvSize.x)
						{
							mpSet->DrawFont(sBadge, mpDefaultFontType,
								cVector3f(vPos.x + mvSize.x - 5.0f, vPos.y + 4.5f, vPos.z + 0.22f),
								vSmallFont, badgeCol, eFontAlign_Right);
						}
					}
				}
			}

			if(IsEnabled() && mbCanEdit)
			{
				bool bFocused = (HasFocus() || mlMarkerCharPos >= 0 || mbScrubDragging);
				bool bHovered = GetMouseIsOver();
				if(bFocused || bHovered)
				{
					cColor ringCol = bFocused
						? tc.mAccent
						: (mbScrubHoverWheel ? tc.mAccentBright : cColor(0.320f, 0.365f, 0.455f, 1.0f));
					cVector3f vPos = GetGlobalPosition() + cVector3f(0, 0, 0.18f);
					mpSet->DrawGfx(cGui::mpGfxRect, vPos, cVector2f(mvSize.x, 1), ringCol);
					mpSet->DrawGfx(cGui::mpGfxRect, vPos + cVector3f(0, mvSize.y - 1, 0), cVector2f(mvSize.x, 1), ringCol);
					mpSet->DrawGfx(cGui::mpGfxRect, vPos, cVector2f(1, mvSize.y), ringCol);
					mpSet->DrawGfx(cGui::mpGfxRect, vPos + cVector3f(mvSize.x - 1, 0, 0), cVector2f(1, mvSize.y), ringCol);
				}
			}
		}
	}

	//-----------------------------------------------------------------------
	
	bool cWidgetTextBox::OnMouseMove(const cGuiMessageData& aData)
	{
		if(mbScrubDragging)
		{
			if(mpGui && mpGui->GetInput() && mpGui->GetInput()->GetMouse() &&
			   !mpGui->GetInput()->GetMouse()->ButtonIsDown(eMouseButton_Left))
			{
				mbScrubDragging = false;
				mbScrubHoverWheel = false;
				if(mpSet && mpSet->GetAttentionWidget() == this)
					mpSet->SetAttentionWidget(mpPrevAttention, false);
				return true;
			}

			bool bShiftNow = IsShiftHeld();
			if(bShiftNow != mbScrubShiftMode)
			{
				// Seamless mid-drag re-anchor when pressing/releasing Shift so value never jumps!
				mbScrubShiftMode = bShiftNow;
				mfScrubStartX = aData.mvPos.x;
				mfScrubStartVal = GetNumericValue();
			}

			float fDx = aData.mvPos.x - mfScrubStartX;
			float fStep = GetScrubStep(mbScrubShiftMode);
			float fPxPerStep = mbScrubShiftMode ? 7.0f : 8.0f;
			float fSteps = floorf(fDx / fPxPerStep + (fDx >= 0.0f ? 0.5f : -0.5f));
			float fTarget = mfScrubStartVal + fSteps * fStep;

			// In fast whole-number drag, snap cleanly onto even step multiples when stepping
			if(!mbScrubShiftMode && fStep >= 1.0f && fabs(fSteps) >= 1.0f)
				fTarget = floorf(fTarget / fStep + (fTarget >= 0.0f ? 0.5f : -0.5f)) * fStep;

			// Re-anchor drag origin when clamping hits a bound so reversing never has a dead zone!
			bool bHitBound = false;
			if(mbHasLowerBound && fTarget < mfLowerBound) { fTarget = mfLowerBound; bHitBound = true; }
			if(mbHasUpperBound && fTarget > mfUpperBound) { fTarget = mfUpperBound; bHitBound = true; }

			float fPrevVal = GetNumericValue();
			if(ApplyScrubStep(fTarget))
			{
				float fCurVal = GetNumericValue();
				mfScrubTickPhase += (fCurVal > fPrevVal ? 1.0f : -1.0f) * (mbScrubShiftMode ? 3.5f : 6.0f);
				cGui::TriggerUiSound(eGuiUiSound_WheelTick);
			}
			if(bHitBound)
			{
				mfScrubStartX = aData.mvPos.x;
				mfScrubStartVal = GetNumericValue();
			}
			return true;
		}

		if(UseScrubWheel() && mbCanEdit)
		{
			bool bOverWheel = IsPointOnScrubWheel(aData.mvPos);
			if(bOverWheel != mbScrubHoverWheel)
			{
				mbScrubHoverWheel = bOverWheel;
				mpPointerGfx = mpSkin->GetGfx(bOverWheel ? eGuiSkinGfx_PointerNormal : eGuiSkinGfx_PointerText);
			}
		}

		if(mbPressed)
		{
			int lPos = WorldToCharPos(aData.mvPos);
			if(lPos != mlMarkerCharPos)
			{
				if(mlSelectedTextEnd==-1) mlSelectedTextEnd = mlMarkerCharPos;
				SetMarkerPos(lPos);
			}
		}

		return true;
	}

	//-----------------------------------------------------------------------

	bool cWidgetTextBox::OnMouseDown(const cGuiMessageData& aData)
	{
		if(mbCanEdit==false) return false;

		// Mouse wheel scrolling on numeric scrub-wheel textboxes (only when focused or hovering the wheel strip!)
		if(UseScrubWheel())
		{
			bool bFine = IsShiftHeld();
			bool bOverWheel = IsPointOnScrubWheel(aData.mvPos);
			float fWheelStep = GetScrubStep(bFine);
			if((aData.mlVal & eGuiMouseButton_WheelUp) && (HasFocus() || bOverWheel))
			{
				if(ApplyScrubStep(GetNumericValue() + fWheelStep))
				{
					mfScrubTickPhase += 5.0f;
					cGui::TriggerUiSound(eGuiUiSound_WheelTick);
				}
				return true;
			}
			if((aData.mlVal & eGuiMouseButton_WheelDown) && (HasFocus() || bOverWheel))
			{
				if(ApplyScrubStep(GetNumericValue() - fWheelStep))
				{
					mfScrubTickPhase -= 5.0f;
					cGui::TriggerUiSound(eGuiUiSound_WheelTick);
				}
				return true;
			}
			if((aData.mlVal & eGuiMouseButton_Left) && bOverWheel)
			{
				mbScrubDragging = true;
				mbScrubHoverWheel = true;
				mbScrubShiftMode = bFine;
				mfScrubStartX = aData.mvPos.x;
				mfScrubStartVal = GetNumericValue();
				mlMarkerCharPos = -1;
				mlSelectedTextEnd = -1;
				mpPrevAttention = mpSet->GetAttentionWidget();
				mpSet->SetAttentionWidget(this);
				return true;
			}
		}

		if((aData.mlVal & eGuiMouseButton_Left) == 0) return false;

		SetMarkerPos(WorldToCharPos(aData.mvPos));
		mlSelectedTextEnd=-1;
		mfCaretBlinkTimer = 0.0f;

		mbPressed = true;
		mpPrevAttention = mpSet->GetAttentionWidget();
		mpSet->SetAttentionWidget(this);

		return true;
	}

	//-----------------------------------------------------------------------

	bool cWidgetTextBox::OnMouseUp(const cGuiMessageData& aData)
	{
		if(mbScrubDragging && (aData.mlVal & eGuiMouseButton_Left))
		{
			mbScrubDragging = false;
			mbScrubHoverWheel = IsPointOnScrubWheel(aData.mvPos);
			if(!mbScrubHoverWheel && mbCanEdit && mpSkin)
				mpPointerGfx = mpSkin->GetGfx(eGuiSkinGfx_PointerText);
			mpSet->SetAttentionWidget(mpPrevAttention, false);
			return true;
		}

		if((aData.mlVal &  eGuiMouseButton_Left) == 0) return true;
		if(mbCanEdit==false) return true;

		if(mbGotFocusRecently)
		{
			int lPos = WorldToCharPos(aData.mvPos);
			if(mlSelectedTextEnd==-1 || mlSelectedTextEnd==lPos)
			{
				SetMarkerPos((int)msText.size());
				mlSelectedTextEnd=0;
			}

			mbGotFocusRecently = false;
		}

		mbPressed = false;

		// SetAttention steals focus, so restore vars after it
		int lMarker = mlMarkerCharPos;
		int lSelectEnd = mlSelectedTextEnd;

		mpSet->SetAttentionWidget(mpPrevAttention, false);

		mbGotFocusRecently = false;

		SetMarkerPos(lMarker);
		mlSelectedTextEnd = lSelectEnd;

		return true;
	}

	//-----------------------------------------------------------------------

	bool cWidgetTextBox::OnMouseDoubleClick(const cGuiMessageData& aData)
	{
		if((aData.mlVal & eGuiMouseButton_Left) == 0) return true;
		if(mbCanEdit==false) return true;
		if(UseScrubWheel() && IsPointOnScrubWheel(aData.mvPos)) return true;

        SetMarkerPos(WorldToCharPos(aData.mvPos));

		if(mlMarkerCharPos!=msText.size() && msText[mlMarkerCharPos] == _W(' ')) return true;

		/////////////////////////////
		//Get space to the right.
		for(mlSelectedTextEnd=mlMarkerCharPos; mlSelectedTextEnd>0; --mlSelectedTextEnd)
		{
			if(msText[mlSelectedTextEnd-1] == _W(' ') )
				break;
		}

		/////////////////////////////
		//Get space to the left
		for(size_t i=mlMarkerCharPos; i<msText.size(); ++i)
		{
			if(msText[i] == _W(' ') || i==msText.size()-1)
			{
				if(i==(int)msText.size()-1) SetMarkerPos((int)i+1);
				else						SetMarkerPos((int)i);
				break;
			}
		}
		
		mbPressed = false;
		
		return true;
	}

	//-----------------------------------------------------------------------

	bool cWidgetTextBox::OnMouseEnter(const cGuiMessageData& aData)
	{
		return true;
	}
	
	//-----------------------------------------------------------------------
	
	bool cWidgetTextBox::OnMouseLeave(const cGuiMessageData& aData)
	{
		if(!mbScrubDragging)
		{
			mbScrubHoverWheel = false;
			if(mbCanEdit && mpSkin) mpPointerGfx = mpSkin->GetGfx(eGuiSkinGfx_PointerText);
		}
		return false;
	}

	//-----------------------------------------------------------------------

	bool cWidgetTextBox::OnGotFocus(const cGuiMessageData& aData)
	{
		mbGotFocusRecently = true;
		if(mlMarkerCharPos < 0)
			SetMarkerPos((int)msText.size());

		return true;
	}

	//-----------------------------------------------------------------------

	bool cWidgetTextBox::OnGotTabFocus(const cGuiMessageData& aData)
	{
		//SetSelectedText();
		mlMarkerCharPos = (int)msText.size();
		mlSelectedTextEnd = 0;
		mbGotFocusRecently = false;

		return true;
	}

	//-----------------------------------------------------------------------

	bool cWidgetTextBox::OnLostFocus(const cGuiMessageData& aData)
	{
		if(mbScrubDragging)
		{
			mbScrubDragging = false;
			mbScrubHoverWheel = false;
			if(mpSet && mpSet->GetAttentionWidget() == this)
				mpSet->SetAttentionWidget(mpPrevAttention, false);
		}
		// TODO : better change this to call some OnLostFocus callback
		if(mbCallbackOnLostFocus)
			OnEnter(aData);

		mbPressed = false;
		mlMarkerCharPos = -1;
		mlSelectedTextEnd = -1;
		return false;
	}

	//-----------------------------------------------------------------------
	
	bool cWidgetTextBox::OnKeyPress(const cGuiMessageData& aData)
	{
		// XXX = maybe does not have sense to capture keypresses if edit is disabled?
		if(mbCanEdit==false) return false;
		if(mlMarkerCharPos <0) return false;
		
		eKey key = aData.mKeyPress.mKey;
		int mod = aData.mKeyPress.mlModifier;

		if(mpGfxMarker)mpGfxMarker->SetAnimationTime(0);
		mfCaretBlinkTimer = 0.0f;
 
		//////////////////////////////
		//Enter
		if(key == eKey_Return || key == eKey_KP_Enter)
		{
			return OnEnter(aData);
		}
		//////////////////////////////
		//Copy / Pase / Cut
		else if(mod & eKeyModifier_Ctrl)
		{
			int lStart = mlMarkerCharPos < mlSelectedTextEnd ? mlMarkerCharPos : mlSelectedTextEnd;
			int lEnd = mlMarkerCharPos > mlSelectedTextEnd ? mlMarkerCharPos : mlSelectedTextEnd;
			int lSelectSize = lEnd - lStart;
			
			/////////////////////////////
			// Select all
			if(key == eKey_A)
			{
				mlSelectedTextEnd = 0;
				mlMarkerCharPos = (int)msText.size(); // Marker must be after the last character.

				return true;
			}
			/////////////////////////////
			// Copy
			else if(key == eKey_C)
			{
				if(mlSelectedTextEnd >=0)
					cPlatform::CopyTextToClipboard(cString::SubW(msText,lStart, lSelectSize));

				return true;
			}
			/////////////////////////////
			// Cut
			else if(key == eKey_X)
			{
				if(mlSelectedTextEnd >=0)
				{
					cPlatform::CopyTextToClipboard(cString::SubW(msText,lStart, lSelectSize));
					SetText(cString::SubW(msText,0,	lStart) + cString::SubW(msText,lEnd));
					mlSelectedTextEnd = -1;

					SetTextUpdated();
				}

				return true;
			}
			/////////////////////////////
			// Paste
			else if(key == eKey_V)
			{
				tWString sExtra = cPlatform::LoadTextFromClipboard();
				if(sExtra.empty())
					return true;

				// Strip line breaks so pasting into single-line text boxes stays clean
				{
					tWString sClean;
					sClean.reserve(sExtra.size());
					for(size_t i=0; i<sExtra.size(); ++i)
					{
						if(sExtra[i] != _W('\r') && sExtra[i] != _W('\n'))
							sClean += sExtra[i];
					}
					sExtra = sClean;
					if(sExtra.empty())
						return true;
				}

				//Make sure extra does not contain illegal character
				if(WidgetConsiderSomeCharsIllegal())
				{
					tWString sTempExtra = sExtra;
					sExtra = _W("");
					for(size_t i=0; i<sTempExtra.size(); ++i)
					{
						if(IsIllegalChar(sTempExtra[i])==false)
							sExtra += sTempExtra[i];
					}
				}
				
				if(mlSelectedTextEnd <0)
				{
					if(	mlMaxCharacters ==-1 || 
						(int)msText.size() + (int)sExtra.size() <= mlMaxCharacters)
					{
						SetText(cString::SubW(msText,0,	mlMarkerCharPos)+ sExtra +
								cString::SubW(msText,mlMarkerCharPos) );

						SetMarkerPos(mlMarkerCharPos+(int)sExtra.size());
					}
				}
				else
				{
					if(	mlMaxCharacters < 0 ||
						(int)sExtra.size() <= lSelectSize ||
						(int)sExtra.size() + (int)msText.size() - lSelectSize <= mlMaxCharacters)
					{
						SetText(cString::SubW(msText,0,	lStart) + sExtra + 
								cString::SubW(msText,lEnd));

						mlSelectedTextEnd = -1;
						SetMarkerPos(lStart+(int)sExtra.size());
					}
				}

				SetTextUpdated();

				return true;
			}
		}
		//////////////////////////////
		//Arrow keys		
		else if(key == eKey_Left || key == eKey_Right)
		{
			if(mod & eKeyModifier_Shift)
			{
				if(mlSelectedTextEnd==-1) 
					mlSelectedTextEnd = mlMarkerCharPos;

				if(key == eKey_Left)	SetMarkerPos(mlMarkerCharPos-1);
				else					SetMarkerPos(mlMarkerCharPos+1);
			}
			else
			{
				if(key == eKey_Left)	SetMarkerPos(mlMarkerCharPos-1);
				else					SetMarkerPos(mlMarkerCharPos+1);

				mlSelectedTextEnd = -1;
			}

			return true;
		}
		//////////////////////////////
		//Delete and backspace
		else if(key == eKey_Delete || key == eKey_BackSpace)
		{
            if(mlSelectedTextEnd >=0)
			{
				int lStart = mlMarkerCharPos < mlSelectedTextEnd ? mlMarkerCharPos : mlSelectedTextEnd;
				int lEnd = mlMarkerCharPos > mlSelectedTextEnd ? mlMarkerCharPos : mlSelectedTextEnd;

				SetText(cString::SubW(msText,0,	lStart) + cString::SubW(msText,lEnd));

				mlSelectedTextEnd = -1;
				SetMarkerPos(lStart);

				SetTextUpdated();
			}
			else
			{
				if(key == eKey_Delete)
				{
					SetText(cString::SubW(msText,0,	mlMarkerCharPos)+ 
							cString::SubW(msText,mlMarkerCharPos+1));

					SetTextUpdated();
				}
				else
				{
					if(mlMarkerCharPos!=0)
					{
						SetText(cString::SubW(msText,0,	mlMarkerCharPos-1)+ 
								cString::SubW(msText,mlMarkerCharPos));
						SetMarkerPos(mlMarkerCharPos-1);

						SetTextUpdated();
					}
				}
			}

			return true;
		}
		//////////////////////////////
		//Home
		else if(key == eKey_Home)
		{
			if(mod & eKeyModifier_Shift)
			{
				if(mlSelectedTextEnd==-1) mlSelectedTextEnd = mlMarkerCharPos;
			}
			else
			{
				mlSelectedTextEnd = -1;
			}
			SetMarkerPos(0);


			return true;
		}
		//////////////////////////////
		//End
		else if(key == eKey_End)
		{
			if(mod & eKeyModifier_Shift)
			{
				if(mlSelectedTextEnd==-1) mlSelectedTextEnd = mlMarkerCharPos;
			}
			else
			{
				mlSelectedTextEnd = -1;
			}
			SetMarkerPos((int)msText.size());


			return true;
		}
		//////////////////////////////////
		// Character
		else 
		{
			//////////////////////////////
			// Set up data
			int lFirstFontChar = mpDefaultFontType->GetFirstChar();
			int lLastFontChar = mpDefaultFontType->GetLastChar();
			wchar_t unicode = aData.mKeyPress.mlUnicode;
			wchar_t lFirstNum = _W('0');
			wchar_t lLastNum = _W('9');

			//////////////////////
			// Check so character is not illegal
			if(IsIllegalChar(unicode)) return true;
			
			///////////////////////////
			// Numerical Input
			if(mInputType == eWidgetTextBoxInputType_Numeric)
			{
				if(	unicode >= lFirstNum && unicode <= lLastNum ||
					(unicode == _W('.') || unicode == _W('-')) &&
					mpDefaultFontType->GetGlyph(unicode - lFirstFontChar))
				{
					if(mlSelectedTextEnd<0)
					{
						if(unicode==_W('-'))
						{
							if(mlMarkerCharPos==0)
							{
								if(msText.empty() || msText[0]!=_W('-'))
								{
									SetText(unicode + cString::SubW(msText,0));
									SetMarkerPos(mlMarkerCharPos+1);

									SetTextUpdated();
								}
							}
						}
						else if(unicode==_W('.'))
						{
							if(mlDecimals!=0 && cString::CountCharsInStringW(msText,_W("."))==0)
							{
								SetText(cString::SubW(msText,0,mlMarkerCharPos) + unicode +
										cString::SubW(msText,mlMarkerCharPos) );
								SetMarkerPos(mlMarkerCharPos+1);

								SetTextUpdated();
							}
						}
						else
						{
							
							SetText(cString::SubW(msText,0,mlMarkerCharPos) + unicode +
										cString::SubW(msText,mlMarkerCharPos) );
							SetMarkerPos(mlMarkerCharPos+1);

							SetTextUpdated();
						}
					}
					else
					{
						int lStart = mlMarkerCharPos < mlSelectedTextEnd ? mlMarkerCharPos : mlSelectedTextEnd;
						int lEnd = mlMarkerCharPos > mlSelectedTextEnd ? mlMarkerCharPos : mlSelectedTextEnd;
					
						if(unicode==_W('-'))
						{
							if(lStart==0)
							{
								SetText(unicode + cString::SubW(msText,lEnd));

								SetTextUpdated();
							}
						}
						else if(unicode==_W('.'))
						{
							int lNumDots = cString::CountCharsInStringW(msText,_W("."));
							int lDotPos = cString::GetLastStringPosW(msText,_W("."));

							if(	lNumDots==0 ||
								lNumDots==1 && 
								lDotPos >=lStart && lDotPos <= lEnd)
							{
								SetText(cString::SubW(msText,0,lStart) + unicode +
										cString::SubW(msText,lEnd));

								SetTextUpdated();
							}
						}
						else
						{
							SetText(cString::SubW(msText,0,lStart) + unicode +
										cString::SubW(msText,lEnd));

							SetTextUpdated();
						}
					
						mlSelectedTextEnd = -1;

						SetMarkerPos(lStart+1);
					}
				}
			}
			///////////////////////////
			// Normal text input
			else
			{
				if( unicode >= lFirstFontChar && unicode <= lLastFontChar &&
					mpDefaultFontType->GetGlyph(unicode - lFirstFontChar))
				{
					if(	mlSelectedTextEnd <0)
					{
						if(mlMaxCharacters ==-1 || (int)msText.size() < mlMaxCharacters)
						{
							SetText(cString::SubW(msText,0,	mlMarkerCharPos)+ unicode +
									cString::SubW(msText,mlMarkerCharPos) );		

							SetMarkerPos(mlMarkerCharPos+1);

							SetTextUpdated();
						}
					}
					else
					{
						int lStart = mlMarkerCharPos < mlSelectedTextEnd ? mlMarkerCharPos : mlSelectedTextEnd;
						int lEnd = mlMarkerCharPos > mlSelectedTextEnd ? mlMarkerCharPos : mlSelectedTextEnd;
					
						SetText(cString::SubW(msText,0,	lStart) + unicode + 
								cString::SubW(msText,lEnd));

						mlSelectedTextEnd = -1;

						SetMarkerPos(lStart+1);

						SetTextUpdated();
					}
				}
			}

			return true;
		}
		
		return false;
	}

	//-----------------------------------------------------------------------
	
	bool cWidgetTextBox::OnUIButtonPress(const cGuiMessageData& aData)
	{
		// XXX = maybe does not have sense to capture keypresses if edit is disabled?
		if(mbCanEdit==false) return false;
		
		if(HasFocus() && aData.mlVal==eUIButton_Primary)
		{
			mlSelectedTextEnd = 0;
			SetMarkerPos(msText.length());
			mpSet->CreatePopUpUIKeyboard(this);

			return true;
		}
		
		return false;
	}

	//-----------------------------------------------------------------------

	bool cWidgetTextBox::OnEnter(const cGuiMessageData& aData)
	{
		if(mInputType==eWidgetTextBoxInputType_Numeric)
		{
			float fVal = GetNumericValue();
			if(mbHasLowerBound && fVal < mfLowerBound) fVal = mfLowerBound;
			if(mbHasUpperBound && fVal > mfUpperBound) fVal = mfUpperBound;
			mfNumericValue = fVal;
			SetText(cString::ToStringW(mfNumericValue, GetDecimals(), true));
			mbNumericValueUpdated = false;
		}

		if(mbChangedSinceLastEnter || mbForceCallBackOnEnter)
		{
			mbChangedSinceLastEnter = false;
			return ProcessMessage(eGuiMessage_TextBoxEnter, aData);
		}

		return true;
	}

	//-----------------------------------------------------------------------

	void cWidgetTextBox::OnUIKeyboardOpen()
	{
		mbUIKeyboardOpen = true;

		mlSelectedTextEnd = 0;
		SetMarkerPos(msText.length());
	}
	
	//-----------------------------------------------------------------------

	void cWidgetTextBox::OnUIKeyboardClose()
	{
		mbUIKeyboardOpen = false;
		mfCaretBlinkTimer = 0.0f;
		OnLostFocus(cGuiMessageData());
	}
	
	//-----------------------------------------------------------------------
	
}
