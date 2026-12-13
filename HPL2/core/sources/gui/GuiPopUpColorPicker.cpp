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

#include "gui/GuiPopUpColorPicker.h"

#include "gui/GuiTypes.h"

#include "system/LowLevelSystem.h"
#include "system/Platform.h"
#include "system/String.h"

#include "math/Math.h"

#include "graphics/FontData.h"
#include "graphics/Graphics.h"
#include "graphics/Texture.h"

#include "gui/Gui.h"
#include "gui/GuiSkin.h"
#include "gui/GuiSet.h"
#include "gui/GuiGfxElement.h"

#include "gui/WidgetTextBox.h"
#include "gui/WidgetWindow.h"
#include "gui/WidgetButton.h"
#include "gui/WidgetFrame.h"
#include "gui/WidgetLabel.h"

#include <cmath>
#include <cstdio>
#include <vector>

namespace hpl {

	namespace
	{
		struct sColorPreset
		{
			const wchar_t* mpName;
			float r, g, b, a;
		};

		// Curated lighting, fog, and atmospheric presets for HPL2 level/material/particle work
		static const sColorPreset gvPresets[12] = {
			{ L"Pure White",     1.00f, 1.00f, 1.00f, 1.0f },
			{ L"Warm Candle",    1.00f, 0.78f, 0.48f, 1.0f },
			{ L"Torch Amber",    1.00f, 0.56f, 0.22f, 1.0f },
			{ L"Lantern Gold",   0.95f, 0.85f, 0.52f, 1.0f },
			{ L"Moonlight Blue", 0.45f, 0.64f, 0.96f, 1.0f },
			{ L"Cold Crypt",     0.28f, 0.42f, 0.62f, 1.0f },
			{ L"Ghostly Cyan",   0.32f, 0.85f, 0.88f, 1.0f },
			{ L"Acid / Slime",   0.48f, 0.86f, 0.34f, 1.0f },
			{ L"Blood Crimson",  0.82f, 0.16f, 0.18f, 1.0f },
			{ L"Deep Ember",     0.64f, 0.24f, 0.14f, 1.0f },
			{ L"Neutral Gray",   0.50f, 0.52f, 0.56f, 1.0f },
			{ L"Pitch Black",    0.04f, 0.04f, 0.05f, 1.0f }
		};

		static std::vector<cColor> gvRecentColors;

		static void PushRecentColor(const cColor& aCol)
		{
			for(size_t i = 0; i < gvRecentColors.size(); ++i)
			{
				const cColor& c = gvRecentColors[i];
				if(fabsf(c.r - aCol.r) < 0.004f &&
				   fabsf(c.g - aCol.g) < 0.004f &&
				   fabsf(c.b - aCol.b) < 0.004f &&
				   fabsf(c.a - aCol.a) < 0.004f)
				{
					gvRecentColors.erase(gvRecentColors.begin() + i);
					break;
				}
			}
			gvRecentColors.insert(gvRecentColors.begin(), aCol);
			if(gvRecentColors.size() > 12)
				gvRecentColors.resize(12);
		}

		static float Clamp01(float f)
		{
			if(f < 0.0f) return 0.0f;
			if(f > 1.0f) return 1.0f;
			return f;
		}

		static cColor HsvToRgb(float afH, float afS, float afV, float afA = 1.0f)
		{
			float h = fmodf(afH, 360.0f);
			if(h < 0.0f) h += 360.0f;
			float s = Clamp01(afS);
			float v = Clamp01(afV);

			float c = v * s;
			float x = c * (1.0f - fabsf(fmodf(h / 60.0f, 2.0f) - 1.0f));
			float m = v - c;

			float r = 0, g = 0, b = 0;
			if(h < 60.0f)       { r = c; g = x; b = 0; }
			else if(h < 120.0f) { r = x; g = c; b = 0; }
			else if(h < 180.0f) { r = 0; g = c; b = x; }
			else if(h < 240.0f) { r = 0; g = x; b = c; }
			else if(h < 300.0f) { r = x; g = 0; b = c; }
			else                { r = c; g = 0; b = x; }

			return cColor(r + m, g + m, b + m, afA);
		}

		static void RgbToHsv(const cColor& aCol, float& afH, float& afS, float& afV)
		{
			float r = Clamp01(aCol.r);
			float g = Clamp01(aCol.g);
			float b = Clamp01(aCol.b);

			float fMax = cMath::Max(r, cMath::Max(g, b));
			float fMin = cMath::Min(r, cMath::Min(g, b));
			float fDelta = fMax - fMin;

			afV = fMax;
			if(fMax > 1e-5f)
				afS = fDelta / fMax;
			else
				afS = 0.0f;

			// Preserve previous Hue when unsaturated/black so dragging to black/white doesn't snap hue to red
			if(fDelta > 1e-5f)
			{
				float h = 0.0f;
				if(fMax == r)      h = 60.0f * fmodf((g - b) / fDelta, 6.0f);
				else if(fMax == g) h = 60.0f * (((b - r) / fDelta) + 2.0f);
				else               h = 60.0f * (((r - g) / fDelta) + 4.0f);
				if(h < 0.0f) h += 360.0f;
				afH = h;
			}
		}

		static int HexNibble(char c)
		{
			if(c >= '0' && c <= '9') return c - '0';
			if(c >= 'a' && c <= 'f') return 10 + (c - 'a');
			if(c >= 'A' && c <= 'F') return 10 + (c - 'A');
			return -1;
		}

		static bool ParseHexColor(const tString& asIn, cColor& aOutCol, float afDefaultAlpha)
		{
			tString s;
			for(size_t i = 0; i < asIn.size(); ++i)
			{
				char c = asIn[i];
				if(c == '#' || c == ' ' || c == '\t') continue;
				if(HexNibble(c) < 0) return false;
				s.push_back(c);
			}

			if(s.size() == 3)
			{
				int r = HexNibble(s[0]); r = (r << 4) | r;
				int g = HexNibble(s[1]); g = (g << 4) | g;
				int b = HexNibble(s[2]); b = (b << 4) | b;
				aOutCol = cColor(r / 255.0f, g / 255.0f, b / 255.0f, afDefaultAlpha);
				return true;
			}
			if(s.size() == 6 || s.size() == 8)
			{
				int r = (HexNibble(s[0]) << 4) | HexNibble(s[1]);
				int g = (HexNibble(s[2]) << 4) | HexNibble(s[3]);
				int b = (HexNibble(s[4]) << 4) | HexNibble(s[5]);
				float a = afDefaultAlpha;
				if(s.size() == 8)
				{
					int ai = (HexNibble(s[6]) << 4) | HexNibble(s[7]);
					a = ai / 255.0f;
				}
				aOutCol = cColor(r / 255.0f, g / 255.0f, b / 255.0f, a);
				return true;
			}
			return false;
		}

		static void DrawRectBorder(cGuiSet* apSet, const cVector3f& avPos, const cVector2f& avSize, float afThick, const cColor& aCol)
		{
			apSet->DrawGfx(cGui::mpGfxRect, avPos, cVector2f(avSize.x, afThick), aCol);
			apSet->DrawGfx(cGui::mpGfxRect, avPos + cVector3f(0, avSize.y - afThick, 0), cVector2f(avSize.x, afThick), aCol);
			apSet->DrawGfx(cGui::mpGfxRect, avPos, cVector2f(afThick, avSize.y), aCol);
			apSet->DrawGfx(cGui::mpGfxRect, avPos + cVector3f(avSize.x - afThick, 0, 0), cVector2f(afThick, avSize.y), aCol);
		}
	}

	/////////////////////////////////////////////////////////////////////////////////
	// CONSTRUCTORS
	/////////////////////////////////////////////////////////////////////////////////

	//-------------------------------------------------------------------------------

	cGuiPopUpColorPicker::cGuiPopUpColorPicker(cGuiSet* apSet, 
											   cGuiSkin* apSkin, 
											   const cVector3f& avPos, 
											   cColor* apDestColor, 
											   void *apCallbackObject, tGuiCallbackFunc apCallback) : iGuiPopUp(apSet, true, cVector2f(430, 380))
	{
		mvPos = avPos;
		mpCallbackObject = apCallbackObject;
		mpCallback = apCallback;

		mpDestColor = apDestColor;
		if(mpDestColor)
			mColor = *mpDestColor;
		else
			mColor = cColor(1);

		mOldColor = mColor;

		mfHue = 0.0f;
		mfSat = 0.0f;
		mfVal = 1.0f;
		RgbToHsv(mColor, mfHue, mfSat, mfVal);

		mlDragTarget = 0;

		mpFrameSV = NULL;
		mpFrameHue = NULL;
		mpFrameAlpha = NULL;
		mpFramePreview = NULL;

		mpTexSVWhite = NULL;
		mpTexSVBlack = NULL;
		mpTexHue = NULL;
		mpTexAlphaGrad = NULL;
		mpTexChecker = NULL;

		mpGfxSVWhite = NULL;
		mpGfxSVBlack = NULL;
		mpGfxHue = NULL;
		mpGfxAlphaGrad = NULL;
		mpGfxChecker = NULL;

		mpLabelNew = NULL;
		mpLabelOld = NULL;
		mpLabelHex = NULL;
		mpInputHex = NULL;
		mpLabelHSV = NULL;
		mpLabelPresets = NULL;
		mpLabelRecent = NULL;

		for(int i = 0; i < 4; ++i)
		{
			mvLabelColorComponent[i] = NULL;
			mvInputColorComponent[i] = NULL;
		}
		for(int i = 0; i < 12; ++i)
		{
			mvPresetSwatches[i] = NULL;
			mvRecentSwatches[i] = NULL;
		}
		for(int i = 0; i < 3; ++i)
			mvButtons[i] = NULL;

		Init();
	}

    //-------------------------------------------------------------------------------

	cGuiPopUpColorPicker::~cGuiPopUpColorPicker()
	{
		DestroyGradientTextures();
	}

	//-------------------------------------------------------------------------------

	/////////////////////////////////////////////////////////////////////////////////
	// PROTECTED METHODS
	/////////////////////////////////////////////////////////////////////////////////

	//-------------------------------------------------------------------------------

	void cGuiPopUpColorPicker::CreateGradientTextures()
	{
		cGui* pGui = mpSet->GetGui();
		cGraphics* pGraphics = pGui ? pGui->GetGraphics() : NULL;
		if(pGraphics == NULL)
			return;

		// 1. Horizontal White -> Transparent ramp (128x2) for SV saturation axis
		{
			const int w = 128, h = 2;
			std::vector<unsigned char> vData(w * h * 4);
			for(int y = 0; y < h; ++y)
			{
				for(int x = 0; x < w; ++x)
				{
					float t = (float)x / (float)(w - 1);
					unsigned char a = (unsigned char)cMath::RoundToInt((1.0f - t) * 255.0f);
					int idx = (y * w + x) * 4;
					vData[idx + 0] = 255;
					vData[idx + 1] = 255;
					vData[idx + 2] = 255;
					vData[idx + 3] = a;
				}
			}
			mpTexSVWhite = pGraphics->CreateTexture("ToolhubCP_SVWhite", eTextureType_2D, eTextureUsage_Normal);
			if(mpTexSVWhite && mpTexSVWhite->CreateFromRawData(cVector3l(w, h, 1), ePixelFormat_RGBA, &vData[0]))
			{
				mpTexSVWhite->SetWrapS(eTextureWrap_ClampToEdge);
				mpTexSVWhite->SetWrapT(eTextureWrap_ClampToEdge);
				mpTexSVWhite->SetFilter(eTextureFilter_Bilinear);
				mpGfxSVWhite = pGui->CreateGfxTexture(mpTexSVWhite, false, eGuiMaterial_Alpha);
			}
		}

		// 2. Vertical Transparent -> Black ramp (2x128) for SV value axis
		{
			const int w = 2, h = 128;
			std::vector<unsigned char> vData(w * h * 4);
			for(int y = 0; y < h; ++y)
			{
				float t = (float)y / (float)(h - 1);
				unsigned char a = (unsigned char)cMath::RoundToInt(t * 255.0f);
				for(int x = 0; x < w; ++x)
				{
					int idx = (y * w + x) * 4;
					vData[idx + 0] = 0;
					vData[idx + 1] = 0;
					vData[idx + 2] = 0;
					vData[idx + 3] = a;
				}
			}
			mpTexSVBlack = pGraphics->CreateTexture("ToolhubCP_SVBlack", eTextureType_2D, eTextureUsage_Normal);
			if(mpTexSVBlack && mpTexSVBlack->CreateFromRawData(cVector3l(w, h, 1), ePixelFormat_RGBA, &vData[0]))
			{
				mpTexSVBlack->SetWrapS(eTextureWrap_ClampToEdge);
				mpTexSVBlack->SetWrapT(eTextureWrap_ClampToEdge);
				mpTexSVBlack->SetFilter(eTextureFilter_Bilinear);
				mpGfxSVBlack = pGui->CreateGfxTexture(mpTexSVBlack, false, eGuiMaterial_Alpha);
			}
		}

		// 3. Vertical 360-deg Rainbow Hue Spectrum (2x256)
		{
			const int w = 2, h = 256;
			std::vector<unsigned char> vData(w * h * 4);
			for(int y = 0; y < h; ++y)
			{
				float hue = ((float)y / (float)(h - 1)) * 360.0f;
				cColor col = HsvToRgb(hue, 1.0f, 1.0f, 1.0f);
				unsigned char r = (unsigned char)cMath::RoundToInt(col.r * 255.0f);
				unsigned char g = (unsigned char)cMath::RoundToInt(col.g * 255.0f);
				unsigned char b = (unsigned char)cMath::RoundToInt(col.b * 255.0f);
				for(int x = 0; x < w; ++x)
				{
					int idx = (y * w + x) * 4;
					vData[idx + 0] = r;
					vData[idx + 1] = g;
					vData[idx + 2] = b;
					vData[idx + 3] = 255;
				}
			}
			mpTexHue = pGraphics->CreateTexture("ToolhubCP_Hue", eTextureType_2D, eTextureUsage_Normal);
			if(mpTexHue && mpTexHue->CreateFromRawData(cVector3l(w, h, 1), ePixelFormat_RGBA, &vData[0]))
			{
				mpTexHue->SetWrapS(eTextureWrap_ClampToEdge);
				mpTexHue->SetWrapT(eTextureWrap_ClampToEdge);
				mpTexHue->SetFilter(eTextureFilter_Bilinear);
				mpGfxHue = pGui->CreateGfxTexture(mpTexHue, false, eGuiMaterial_Alpha);
			}
		}

		// 4. Vertical Opaque -> Transparent Alpha Ramp (2x128), tinted by current RGB
		{
			const int w = 2, h = 128;
			std::vector<unsigned char> vData(w * h * 4);
			for(int y = 0; y < h; ++y)
			{
				float t = (float)y / (float)(h - 1);
				unsigned char a = (unsigned char)cMath::RoundToInt((1.0f - t) * 255.0f);
				for(int x = 0; x < w; ++x)
				{
					int idx = (y * w + x) * 4;
					vData[idx + 0] = 255;
					vData[idx + 1] = 255;
					vData[idx + 2] = 255;
					vData[idx + 3] = a;
				}
			}
			mpTexAlphaGrad = pGraphics->CreateTexture("ToolhubCP_AlphaGrad", eTextureType_2D, eTextureUsage_Normal);
			if(mpTexAlphaGrad && mpTexAlphaGrad->CreateFromRawData(cVector3l(w, h, 1), ePixelFormat_RGBA, &vData[0]))
			{
				mpTexAlphaGrad->SetWrapS(eTextureWrap_ClampToEdge);
				mpTexAlphaGrad->SetWrapT(eTextureWrap_ClampToEdge);
				mpTexAlphaGrad->SetFilter(eTextureFilter_Bilinear);
				mpGfxAlphaGrad = pGui->CreateGfxTexture(mpTexAlphaGrad, false, eGuiMaterial_Alpha);
			}
		}

		// 5. Crisp Slate Checkerboard (64x64, 8px cells) for Alpha & Preview backgrounds
		{
			const int w = 64, h = 64;
			std::vector<unsigned char> vData(w * h * 4);
			for(int y = 0; y < h; ++y)
			{
				for(int x = 0; x < w; ++x)
				{
					bool bLight = (((x / 8) + (y / 8)) & 1) == 0;
					unsigned char c = bLight ? 78 : 42;
					int idx = (y * w + x) * 4;
					vData[idx + 0] = c;
					vData[idx + 1] = c + 4;
					vData[idx + 2] = c + 12;
					vData[idx + 3] = 255;
				}
			}
			mpTexChecker = pGraphics->CreateTexture("ToolhubCP_Checker", eTextureType_2D, eTextureUsage_Normal);
			if(mpTexChecker && mpTexChecker->CreateFromRawData(cVector3l(w, h, 1), ePixelFormat_RGBA, &vData[0]))
			{
				mpTexChecker->SetWrapS(eTextureWrap_Repeat);
				mpTexChecker->SetWrapT(eTextureWrap_Repeat);
				mpTexChecker->SetFilter(eTextureFilter_Bilinear);
				mpGfxChecker = pGui->CreateGfxTexture(mpTexChecker, false, eGuiMaterial_Alpha);
			}
		}
	}

	//-------------------------------------------------------------------------------

	void cGuiPopUpColorPicker::DestroyGradientTextures()
	{
		cGui* pGui = mpSet ? mpSet->GetGui() : NULL;
		cGraphics* pGraphics = pGui ? pGui->GetGraphics() : NULL;

		if(pGui)
		{
			if(mpGfxSVWhite)   { pGui->DestroyGfx(mpGfxSVWhite);   mpGfxSVWhite = NULL; }
			if(mpGfxSVBlack)   { pGui->DestroyGfx(mpGfxSVBlack);   mpGfxSVBlack = NULL; }
			if(mpGfxHue)       { pGui->DestroyGfx(mpGfxHue);       mpGfxHue = NULL; }
			if(mpGfxAlphaGrad) { pGui->DestroyGfx(mpGfxAlphaGrad); mpGfxAlphaGrad = NULL; }
			if(mpGfxChecker)   { pGui->DestroyGfx(mpGfxChecker);   mpGfxChecker = NULL; }
		}
		if(pGraphics)
		{
			if(mpTexSVWhite)   { pGraphics->DestroyTexture(mpTexSVWhite);   mpTexSVWhite = NULL; }
			if(mpTexSVBlack)   { pGraphics->DestroyTexture(mpTexSVBlack);   mpTexSVBlack = NULL; }
			if(mpTexHue)       { pGraphics->DestroyTexture(mpTexHue);       mpTexHue = NULL; }
			if(mpTexAlphaGrad) { pGraphics->DestroyTexture(mpTexAlphaGrad); mpTexAlphaGrad = NULL; }
			if(mpTexChecker)   { pGraphics->DestroyTexture(mpTexChecker);   mpTexChecker = NULL; }
		}
	}

	//-------------------------------------------------------------------------------

	void cGuiPopUpColorPicker::SetColorFromRGB(const cColor& aColor, bool abUpdateHSV)
	{
		mColor.r = Clamp01(aColor.r);
		mColor.g = Clamp01(aColor.g);
		mColor.b = Clamp01(aColor.b);
		mColor.a = Clamp01(aColor.a);

		if(abUpdateHSV)
			RgbToHsv(mColor, mfHue, mfSat, mfVal);

		UpdateInputs();
		UpdateHexAndHSVReadout();
	}

	//-------------------------------------------------------------------------------

	void cGuiPopUpColorPicker::UpdateColorFromHSV()
	{
		mColor = HsvToRgb(mfHue, mfSat, mfVal, mColor.a);
		UpdateInputs();
		UpdateHexAndHSVReadout();
	}

	//-------------------------------------------------------------------------------

	void cGuiPopUpColorPicker::UpdateFromMousePos(const cVector2f& avMousePos)
	{
		if(mlDragTarget == 1 && mpFrameSV)
		{
			cVector3f vPos = mpFrameSV->GetGlobalPosition();
			cVector2f vSize = mpFrameSV->GetSize();
			mfSat = Clamp01((avMousePos.x - vPos.x) / vSize.x);
			mfVal = Clamp01(1.0f - (avMousePos.y - vPos.y) / vSize.y);
			UpdateColorFromHSV();
		}
		else if(mlDragTarget == 2 && mpFrameHue)
		{
			cVector3f vPos = mpFrameHue->GetGlobalPosition();
			cVector2f vSize = mpFrameHue->GetSize();
			float fT = Clamp01((avMousePos.y - vPos.y) / vSize.y);
			mfHue = fT * 359.9f;
			UpdateColorFromHSV();
		}
		else if(mlDragTarget == 3 && mpFrameAlpha)
		{
			cVector3f vPos = mpFrameAlpha->GetGlobalPosition();
			cVector2f vSize = mpFrameAlpha->GetSize();
			mColor.a = Clamp01(1.0f - (avMousePos.y - vPos.y) / vSize.y);
			UpdateInputs();
			UpdateHexAndHSVReadout();
		}
	}

	//-------------------------------------------------------------------------------

	bool cGuiPopUpColorPicker::Button_Pressed(iWidget* apWidget, const cGuiMessageData &aData)
	{
		// Reset to original color
		if(apWidget == mvButtons[0])
		{
			SetColorFromRGB(mOldColor, true);
			return true;
		}
		// OK
		if(apWidget == mvButtons[1])
		{
			ClosePopUp();
			return true;
		}
		// Cancel
		if(apWidget == mvButtons[2])
		{
			SelfDestruct();
			return true;
		}
		return true;
	}
	kGuiCallbackDeclaredFuncEnd(cGuiPopUpColorPicker, Button_Pressed);

	//-------------------------------------------------------------------------------

	bool cGuiPopUpColorPicker::Input_OnTextBoxEnter(iWidget* apWidget, const cGuiMessageData& aData)
	{
		int i = 0;
		for(; i < 4; ++i) if(mvInputColorComponent[i] == apWidget) break;
		if(i >= 4) return false;

		cColor col = mColor;
		col.v[i] = Clamp01(mvInputColorComponent[i]->GetNumericValue());
		SetColorFromRGB(col, i < 3);
		return true;
	}
	kGuiCallbackDeclaredFuncEnd(cGuiPopUpColorPicker, Input_OnTextBoxEnter);

	//-------------------------------------------------------------------------------

	bool cGuiPopUpColorPicker::HexInput_OnEnter(iWidget* apWidget, const cGuiMessageData& aData)
	{
		if(mpInputHex == NULL) return false;

		cColor col;
		if(ParseHexColor(cString::To8Char(mpInputHex->GetText()), col, mColor.a))
			SetColorFromRGB(col, true);
		else
			UpdateHexAndHSVReadout();

		return true;
	}
	kGuiCallbackDeclaredFuncEnd(cGuiPopUpColorPicker, HexInput_OnEnter);

	//-------------------------------------------------------------------------------

	bool cGuiPopUpColorPicker::Picker_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
	{
		cVector3f vPos = apWidget->GetGlobalPosition();
		cVector2f vSize = apWidget->GetSize();
		const cColor borderCol(0.30f, 0.35f, 0.46f, 1.0f);

		if(apWidget == mpFrameSV)
		{
			// 1. Base pure Hue rectangle
			cColor pureHue = HsvToRgb(mfHue, 1.0f, 1.0f, 1.0f);
			mpSet->DrawGfx(cGui::mpGfxRect, vPos + cVector3f(0, 0, 0.02f), vSize, pureHue);

			// 2. White saturation ramp + Black value ramp = exact GPU HSV square
			if(mpGfxSVWhite)
				mpSet->DrawGfx(mpGfxSVWhite, vPos + cVector3f(0, 0, 0.04f), vSize, cColor(1, 1));
			if(mpGfxSVBlack)
				mpSet->DrawGfx(mpGfxSVBlack, vPos + cVector3f(0, 0, 0.06f), vSize, cColor(1, 1));

			DrawRectBorder(mpSet, vPos + cVector3f(-1, -1, 0.08f), vSize + cVector2f(2, 2), 1.0f, borderCol);

			// 3. Crisp crosshair reticle at (S, 1 - V)
			float cx = vPos.x + mfSat * vSize.x;
			float cy = vPos.y + (1.0f - mfVal) * vSize.y;
			mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(cx - 7, cy - 7, vPos.z + 0.14f), cVector2f(14, 14), cColor(0.05f, 0.06f, 0.09f, 0.90f));
			mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(cx - 6, cy - 6, vPos.z + 0.16f), cVector2f(12, 12), cColor(1.0f, 1.0f, 1.0f, 1.0f));
			mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(cx - 4, cy - 4, vPos.z + 0.18f), cVector2f(8, 8), cColor(0.08f, 0.10f, 0.14f, 1.0f));
			mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(cx - 3, cy - 3, vPos.z + 0.20f), cVector2f(6, 6), cColor(mColor.r, mColor.g, mColor.b, 1.0f));
		}
		else if(apWidget == mpFrameHue)
		{
			if(mpGfxHue)
				mpSet->DrawGfx(mpGfxHue, vPos + cVector3f(0, 0, 0.02f), vSize, cColor(1, 1));

			DrawRectBorder(mpSet, vPos + cVector3f(-1, -1, 0.08f), vSize + cVector2f(2, 2), 1.0f, borderCol);

			float ty = vPos.y + Clamp01(mfHue / 360.0f) * vSize.y;
			cColor pureHue = HsvToRgb(mfHue, 1.0f, 1.0f, 1.0f);
			mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(vPos.x - 3, ty - 4, vPos.z + 0.14f), cVector2f(vSize.x + 6, 8), cColor(0.05f, 0.06f, 0.09f, 0.92f));
			mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(vPos.x - 2, ty - 3, vPos.z + 0.16f), cVector2f(vSize.x + 4, 6), cColor(1.0f, 1.0f, 1.0f, 1.0f));
			mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(vPos.x, ty - 1.5f, vPos.z + 0.18f), cVector2f(vSize.x, 3), pureHue);
		}
		else if(apWidget == mpFrameAlpha)
		{
			// Checkerboard tiled vertically in squares so cells stay crisp
			if(mpGfxChecker)
			{
				float fTile = vSize.x;
				for(float y = 0; y < vSize.y; y += fTile)
				{
					float fH = cMath::Min(fTile, vSize.y - y);
					mpSet->DrawGfx(mpGfxChecker, vPos + cVector3f(0, y, 0.02f), cVector2f(vSize.x, fH), cColor(1, 1));
				}
			}
			if(mpGfxAlphaGrad)
				mpSet->DrawGfx(mpGfxAlphaGrad, vPos + cVector3f(0, 0, 0.04f), vSize, cColor(mColor.r, mColor.g, mColor.b, 1.0f));

			DrawRectBorder(mpSet, vPos + cVector3f(-1, -1, 0.08f), vSize + cVector2f(2, 2), 1.0f, borderCol);

			float ty = vPos.y + Clamp01(1.0f - mColor.a) * vSize.y;
			mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(vPos.x - 3, ty - 4, vPos.z + 0.14f), cVector2f(vSize.x + 6, 8), cColor(0.05f, 0.06f, 0.09f, 0.92f));
			mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(vPos.x - 2, ty - 3, vPos.z + 0.16f), cVector2f(vSize.x + 4, 6), cColor(1.0f, 1.0f, 1.0f, 1.0f));
			mpSet->DrawGfx(cGui::mpGfxRect, cVector3f(vPos.x, ty - 1.5f, vPos.z + 0.18f), cVector2f(vSize.x, 3), cColor(mColor.r, mColor.g, mColor.b, 1.0f));
		}

		return true;
	}
	kGuiCallbackDeclaredFuncEnd(cGuiPopUpColorPicker, Picker_OnDraw);

	//-------------------------------------------------------------------------------

	bool cGuiPopUpColorPicker::Picker_OnMouseDown(iWidget* apWidget, const cGuiMessageData& aData)
	{
		if((aData.mlVal & eGuiMouseButton_Left) == 0)
			return false;

		if(apWidget == mpFrameSV)         mlDragTarget = 1;
		else if(apWidget == mpFrameHue)   mlDragTarget = 2;
		else if(apWidget == mpFrameAlpha) mlDragTarget = 3;
		else return false;

		mpSet->SetFocusedWidget(apWidget);
		UpdateFromMousePos(aData.mvPos);
		return true;
	}
	kGuiCallbackDeclaredFuncEnd(cGuiPopUpColorPicker, Picker_OnMouseDown);

	//-------------------------------------------------------------------------------

	bool cGuiPopUpColorPicker::Picker_OnMouseMove(iWidget* apWidget, const cGuiMessageData& aData)
	{
		if(mlDragTarget == 0)
			return false;

		if((aData.mlVal & eGuiMouseButton_Left) == 0)
		{
			mlDragTarget = 0;
			return false;
		}

		UpdateFromMousePos(aData.mvPos);
		return true;
	}
	kGuiCallbackDeclaredFuncEnd(cGuiPopUpColorPicker, Picker_OnMouseMove);

	//-------------------------------------------------------------------------------

	bool cGuiPopUpColorPicker::Picker_OnMouseUp(iWidget* apWidget, const cGuiMessageData& aData)
	{
		if(mlDragTarget != 0)
		{
			mlDragTarget = 0;
			return true;
		}
		return false;
	}
	kGuiCallbackDeclaredFuncEnd(cGuiPopUpColorPicker, Picker_OnMouseUp);

	//-------------------------------------------------------------------------------

	bool cGuiPopUpColorPicker::Preview_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
	{
		cVector3f vPos = apWidget->GetGlobalPosition();
		cVector2f vSize = apWidget->GetSize();
		float fHalfW = vSize.x * 0.5f;

		// Checkerboard under alpha-blended New | Old split swatch
		if(mpGfxChecker)
		{
			for(float x = 0; x < vSize.x; x += vSize.y)
			{
				float fW = cMath::Min(vSize.y, vSize.x - x);
				mpSet->DrawGfx(mpGfxChecker, vPos + cVector3f(x, 0, 0.02f), cVector2f(fW, vSize.y), cColor(1, 1));
			}
		}

		// Left half: New color (shows true alpha over checker + solid opaque strip on top edge)
		mpSet->DrawGfx(cGui::mpGfxRect, vPos + cVector3f(0, 0, 0.04f), cVector2f(fHalfW, vSize.y), mColor);
		mpSet->DrawGfx(cGui::mpGfxRect, vPos + cVector3f(0, 0, 0.05f), cVector2f(fHalfW, 12.0f), cColor(mColor.r, mColor.g, mColor.b, 1.0f));

		// Right half: Original color (clickable to revert)
		mpSet->DrawGfx(cGui::mpGfxRect, vPos + cVector3f(fHalfW, 0, 0.04f), cVector2f(fHalfW, vSize.y), mOldColor);
		mpSet->DrawGfx(cGui::mpGfxRect, vPos + cVector3f(fHalfW, 0, 0.05f), cVector2f(fHalfW, 12.0f), cColor(mOldColor.r, mOldColor.g, mOldColor.b, 1.0f));

		// Crisp center seam & outer border
		mpSet->DrawGfx(cGui::mpGfxRect, vPos + cVector3f(fHalfW - 0.5f, 0, 0.08f), cVector2f(1.0f, vSize.y), cColor(0.12f, 0.14f, 0.18f, 0.85f));
		DrawRectBorder(mpSet, vPos + cVector3f(-1, -1, 0.09f), vSize + cVector2f(2, 2), 1.0f, cColor(0.32f, 0.37f, 0.48f, 1.0f));
		return true;
	}
	kGuiCallbackDeclaredFuncEnd(cGuiPopUpColorPicker, Preview_OnDraw);

	//-------------------------------------------------------------------------------

	bool cGuiPopUpColorPicker::Preview_OnMouseDown(iWidget* apWidget, const cGuiMessageData& aData)
	{
		if((aData.mlVal & eGuiMouseButton_Left) == 0)
			return false;

		cVector3f vPos = apWidget->GetGlobalPosition();
		float fHalfW = apWidget->GetSize().x * 0.5f;
		// Clicking right half ("OLD") reverts to original color
		if(aData.mvPos.x >= vPos.x + fHalfW)
		{
			SetColorFromRGB(mOldColor, true);
			return true;
		}
		return false;
	}
	kGuiCallbackDeclaredFuncEnd(cGuiPopUpColorPicker, Preview_OnMouseDown);

	//-------------------------------------------------------------------------------

	bool cGuiPopUpColorPicker::Swatch_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
	{
		cVector3f vPos = apWidget->GetGlobalPosition();
		cVector2f vSize = apWidget->GetSize();
		int lTag = apWidget->GetUserValue();
		bool bHover = apWidget->GetMouseIsOver();

		bool bHasColor = false;
		cColor col(0.14f, 0.16f, 0.21f, 1.0f);

		if(lTag >= 0 && lTag < 12)
		{
			bHasColor = true;
			col = cColor(gvPresets[lTag].r, gvPresets[lTag].g, gvPresets[lTag].b, gvPresets[lTag].a);
		}
		else if(lTag >= 100 && lTag < 112)
		{
			int lIdx = lTag - 100;
			if(lIdx < (int)gvRecentColors.size())
			{
				bHasColor = true;
				col = gvRecentColors[lIdx];
			}
		}

		if(bHasColor)
		{
			if(mpGfxChecker && col.a < 0.99f)
				mpSet->DrawGfx(mpGfxChecker, vPos + cVector3f(0, 0, 0.02f), vSize, cColor(1, 1));
			mpSet->DrawGfx(cGui::mpGfxRect, vPos + cVector3f(0, 0, 0.04f), vSize, col);
			DrawRectBorder(mpSet, vPos + cVector3f(0, 0, 0.08f), vSize, bHover ? 2.0f : 1.0f,
						   bHover ? cColor(0.95f, 0.97f, 1.0f, 1.0f) : cColor(0.28f, 0.33f, 0.43f, 0.95f));
		}
		else
		{
			mpSet->DrawGfx(cGui::mpGfxRect, vPos + cVector3f(0, 0, 0.04f), vSize, cColor(0.11f, 0.13f, 0.17f, 0.85f));
			DrawRectBorder(mpSet, vPos + cVector3f(0, 0, 0.08f), vSize, 1.0f, cColor(0.20f, 0.23f, 0.30f, 0.75f));
		}
		return true;
	}
	kGuiCallbackDeclaredFuncEnd(cGuiPopUpColorPicker, Swatch_OnDraw);

	//-------------------------------------------------------------------------------

	bool cGuiPopUpColorPicker::Swatch_OnMouseDown(iWidget* apWidget, const cGuiMessageData& aData)
	{
		if((aData.mlVal & eGuiMouseButton_Left) == 0)
			return false;

		int lTag = apWidget->GetUserValue();
		if(lTag >= 0 && lTag < 12)
		{
			cColor col(gvPresets[lTag].r, gvPresets[lTag].g, gvPresets[lTag].b, mColor.a);
			SetColorFromRGB(col, true);
			return true;
		}
		else if(lTag >= 100 && lTag < 112)
		{
			int lIdx = lTag - 100;
			if(lIdx < (int)gvRecentColors.size())
			{
				SetColorFromRGB(gvRecentColors[lIdx], true);
				return true;
			}
		}
		return false;
	}
	kGuiCallbackDeclaredFuncEnd(cGuiPopUpColorPicker, Swatch_OnMouseDown);

	//-------------------------------------------------------------------------------

	bool cGuiPopUpColorPicker::WindowClose(iWidget* apWidget, const cGuiMessageData& aData)
	{
		SelfDestruct();
		return true;
	}
	kGuiCallbackDeclaredFuncEnd(cGuiPopUpColorPicker, WindowClose);

	//-------------------------------------------------------------------------------

	void cGuiPopUpColorPicker::Init()
	{
		CreateGradientTextures();

		// Main window setup & smart clamping near click position
		mpWindow->SetText(_W("Color Picker"));
		mpWindow->SetStatic(false);
		mpWindow->AddCallback(eGuiMessage_MouseMove, this, kGuiCallback(Picker_OnMouseMove));
		mpWindow->AddCallback(eGuiMessage_MouseUp, this, kGuiCallback(Picker_OnMouseUp));

		cVector2f vVirt = mpSet->GetVirtualSize();
		cVector2f vWinSize = mpWindow->GetSize();
		float fWinX = mvPos.x - vWinSize.x * 0.5f;
		float fWinY = mvPos.y - vWinSize.y * 0.35f;
		if(mvPos.x <= 1.0f && mvPos.y <= 1.0f)
		{
			fWinX = (vVirt.x - vWinSize.x) * 0.5f;
			fWinY = (vVirt.y - vWinSize.y) * 0.5f;
		}
		fWinX = cMath::Clamp(fWinX, 12.0f, cMath::Max(12.0f, vVirt.x - vWinSize.x - 12.0f));
		fWinY = cMath::Clamp(fWinY, 12.0f, cMath::Max(12.0f, vVirt.y - vWinSize.y - 12.0f));
		mpWindow->SetPosition(cVector3f(fWinX, fWinY, mpWindow->GetLocalPosition().z));

		// 1. 2D Saturation x Value Square (210 x 210)
		mpFrameSV = mpSet->CreateWidgetFrame(cVector3f(14, 36, 0.2f), cVector2f(210, 210), false, mpWindow);
		mpFrameSV->SetDrawBackground(false);
		mpFrameSV->SetDrawFrame(false);
		mpFrameSV->SetClipActive(false);
		mpFrameSV->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(Picker_OnDraw));
		mpFrameSV->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(Picker_OnMouseDown));
		mpFrameSV->AddCallback(eGuiMessage_MouseMove, this, kGuiCallback(Picker_OnMouseMove));
		mpFrameSV->AddCallback(eGuiMessage_MouseUp, this, kGuiCallback(Picker_OnMouseUp));

		// 2. Vertical Hue Spectrum Bar (22 x 210)
		mpFrameHue = mpSet->CreateWidgetFrame(cVector3f(234, 36, 0.2f), cVector2f(22, 210), false, mpWindow);
		mpFrameHue->SetDrawBackground(false);
		mpFrameHue->SetDrawFrame(false);
		mpFrameHue->SetClipActive(false);
		mpFrameHue->SetToolTipEnabled(true);
		mpFrameHue->SetToolTip(_W("Hue (drag to select spectrum color)"));
		mpFrameHue->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(Picker_OnDraw));
		mpFrameHue->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(Picker_OnMouseDown));
		mpFrameHue->AddCallback(eGuiMessage_MouseMove, this, kGuiCallback(Picker_OnMouseMove));
		mpFrameHue->AddCallback(eGuiMessage_MouseUp, this, kGuiCallback(Picker_OnMouseUp));

		// 3. Vertical Alpha Bar (22 x 210)
		mpFrameAlpha = mpSet->CreateWidgetFrame(cVector3f(266, 36, 0.2f), cVector2f(22, 210), false, mpWindow);
		mpFrameAlpha->SetDrawBackground(false);
		mpFrameAlpha->SetDrawFrame(false);
		mpFrameAlpha->SetClipActive(false);
		mpFrameAlpha->SetToolTipEnabled(true);
		mpFrameAlpha->SetToolTip(_W("Alpha / Opacity"));
		mpFrameAlpha->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(Picker_OnDraw));
		mpFrameAlpha->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(Picker_OnMouseDown));
		mpFrameAlpha->AddCallback(eGuiMessage_MouseMove, this, kGuiCallback(Picker_OnMouseMove));
		mpFrameAlpha->AddCallback(eGuiMessage_MouseUp, this, kGuiCallback(Picker_OnMouseUp));

		// 4. Right Inspector: Split New | Original preview swatch
		mpFramePreview = mpSet->CreateWidgetFrame(cVector3f(298, 36, 0.2f), cVector2f(118, 40), false, mpWindow);
		mpFramePreview->SetDrawBackground(false);
		mpFramePreview->SetDrawFrame(false);
		mpFramePreview->SetClipActive(false);
		mpFramePreview->SetToolTipEnabled(true);
		mpFramePreview->SetToolTip(_W("New (left) vs Original (right - click to revert)"));
		mpFramePreview->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(Preview_OnDraw));
		mpFramePreview->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(Preview_OnMouseDown));

		mpLabelNew = mpSet->CreateWidgetLabel(cVector3f(298, 78, 0.2f), cVector2f(59, 13), _W("NEW"), mpWindow);
		mpLabelNew->SetDefaultFontSize(10.5f);
		mpLabelNew->SetDefaultFontColor(cColor(0.62f, 0.68f, 0.78f, 1.0f));
		mpLabelNew->SetTextAlign(eFontAlign_Center);

		mpLabelOld = mpSet->CreateWidgetLabel(cVector3f(357, 78, 0.2f), cVector2f(59, 13), _W("ORIG"), mpWindow);
		mpLabelOld->SetDefaultFontSize(10.5f);
		mpLabelOld->SetDefaultFontColor(cColor(0.54f, 0.60f, 0.70f, 1.0f));
		mpLabelOld->SetTextAlign(eFontAlign_Center);

		// 5. Hex Input (#RRGGBB / #RRGGBBAA)
		mpLabelHex = mpSet->CreateWidgetLabel(cVector3f(298, 95, 0.2f), cVector2f(14, 18), _W("#"), mpWindow);
		mpLabelHex->SetDefaultFontSize(12.5f);
		mpLabelHex->SetDefaultFontColor(cColor(0.65f, 0.72f, 0.85f, 1.0f));

		mpInputHex = mpSet->CreateWidgetTextBox(cVector3f(312, 92, 0.2f), cVector2f(104, 22), _W(""), mpWindow);
		mpInputHex->SetDefaultFontSize(12.0f);
		mpInputHex->SetToolTipEnabled(true);
		mpInputHex->SetToolTip(_W("Hex color (#RRGGBB or #RRGGBBAA) - press Enter"));
		mpInputHex->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(HexInput_OnEnter));

		// 6. R / G / B / A Float Inputs (exact HPL2 0..1 precision)
		tWString vLabelStrings[4] = { _W("R"), _W("G"), _W("B"), _W("A") };
		cColor vChannelColors[4] = {
			cColor(0.95f, 0.42f, 0.42f, 1.0f),
			cColor(0.36f, 0.85f, 0.56f, 1.0f),
			cColor(0.42f, 0.68f, 1.00f, 1.0f),
			cColor(0.80f, 0.84f, 0.92f, 1.0f)
		};

		for(int i = 0; i < 4; ++i)
		{
			float fY = 120.0f + 26.0f * i;
			mvLabelColorComponent[i] = mpSet->CreateWidgetLabel(cVector3f(298, fY + 3.0f, 0.2f), cVector2f(16, 18), vLabelStrings[i], mpWindow);
			mvLabelColorComponent[i]->SetDefaultFontSize(12.0f);
			mvLabelColorComponent[i]->SetDefaultFontColor(vChannelColors[i]);

			mvInputColorComponent[i] = mpSet->CreateWidgetTextBox(cVector3f(316, fY, 0.2f), cVector2f(100, 22), _W(""), mpWindow, eWidgetTextBoxInputType_Numeric, 0.05f);
			mvInputColorComponent[i]->SetDefaultFontSize(11.5f);
			mvInputColorComponent[i]->SetLowerBound(true, 0.0f);
			mvInputColorComponent[i]->SetUpperBound(true, 1.0f);
			mvInputColorComponent[i]->SetDecimals(3);
			mvInputColorComponent[i]->SetNumericValue(mColor.v[i]);
			mvInputColorComponent[i]->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(Input_OnTextBoxEnter));
		}

		// 7. Compact HSV Readout
		mpLabelHSV = mpSet->CreateWidgetLabel(cVector3f(298, 228, 0.2f), cVector2f(118, 18), _W(""), mpWindow);
		mpLabelHSV->SetDefaultFontSize(11.0f);
		mpLabelHSV->SetDefaultFontColor(cColor(0.60f, 0.66f, 0.78f, 1.0f));

		// 8. Curated Lighting & Atmospheric Presets (12 swatches)
		mpLabelPresets = mpSet->CreateWidgetLabel(cVector3f(14, 254, 0.2f), cVector2f(120, 14), _W("Presets"), mpWindow);
		mpLabelPresets->SetDefaultFontSize(11.0f);
		mpLabelPresets->SetDefaultFontColor(cColor(0.66f, 0.72f, 0.82f, 1.0f));

		for(int i = 0; i < 12; ++i)
		{
			cWidgetFrame* pSw = mpSet->CreateWidgetFrame(cVector3f(14.0f + i * 34.0f, 269.0f, 0.2f), cVector2f(28, 18), false, mpWindow);
			pSw->SetDrawBackground(false);
			pSw->SetDrawFrame(false);
			pSw->SetClipActive(false);
			pSw->SetUserValue(i);
			pSw->SetToolTipEnabled(true);
			pSw->SetToolTip(tWString(gvPresets[i].mpName));
			pSw->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(Swatch_OnDraw));
			pSw->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(Swatch_OnMouseDown));
			mvPresetSwatches[i] = pSw;
		}

		// 9. Recent Colors Strip (12 swatches persisted across session)
		mpLabelRecent = mpSet->CreateWidgetLabel(cVector3f(14, 293, 0.2f), cVector2f(120, 14), _W("Recent"), mpWindow);
		mpLabelRecent->SetDefaultFontSize(11.0f);
		mpLabelRecent->SetDefaultFontColor(cColor(0.66f, 0.72f, 0.82f, 1.0f));

		for(int i = 0; i < 12; ++i)
		{
			cWidgetFrame* pSw = mpSet->CreateWidgetFrame(cVector3f(14.0f + i * 34.0f, 308.0f, 0.2f), cVector2f(28, 18), false, mpWindow);
			pSw->SetDrawBackground(false);
			pSw->SetDrawFrame(false);
			pSw->SetClipActive(false);
			pSw->SetUserValue(100 + i);
			pSw->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(Swatch_OnDraw));
			pSw->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(Swatch_OnMouseDown));
			mvRecentSwatches[i] = pSw;
		}

		// 10. Action Buttons: Reset | OK | Cancel
		mvButtons[0] = mpSet->CreateWidgetButton(cVector3f(14, 338, 0.5f), cVector2f(76, 28), _W("Reset"), mpWindow);
		mvButtons[0]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_Pressed));
		mvButtons[0]->SetToolTipEnabled(true);
		mvButtons[0]->SetToolTip(_W("Revert to original color"));

		mvButtons[1] = mpSet->CreateWidgetButton(cVector3f(236, 338, 0.5f), cVector2f(86, 28), _W("OK"), mpWindow);
		mvButtons[1]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_Pressed));

		mvButtons[2] = mpSet->CreateWidgetButton(cVector3f(330, 338, 0.5f), cVector2f(86, 28), _W("Cancel"), mpWindow);
		mvButtons[2]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_Pressed));

		UpdateInputs();
		UpdateHexAndHSVReadout();
	}

	//-------------------------------------------------------------------------------

	void cGuiPopUpColorPicker::ClosePopUp()
	{
		PushRecentColor(mColor);

		if((mColor == mOldColor) == false)
		{
			if(mpDestColor)
				*mpDestColor = mColor;

			RunCallback(mpCallbackObject, mpCallback, NULL, cGuiMessageData(), true);
		}

		SelfDestruct();
	}

	//-------------------------------------------------------------------------------

	void cGuiPopUpColorPicker::UpdateInputs()
	{
		for(int i = 0; i < 4; ++i)
		{
			if(mvInputColorComponent[i])
				mvInputColorComponent[i]->SetNumericValue(mColor.v[i]);
		}
	}

	//-------------------------------------------------------------------------------

	void cGuiPopUpColorPicker::UpdateHexAndHSVReadout()
	{
		if(mpInputHex)
		{
			int r = cMath::Clamp(cMath::RoundToInt(mColor.r * 255.0f), 0, 255);
			int g = cMath::Clamp(cMath::RoundToInt(mColor.g * 255.0f), 0, 255);
			int b = cMath::Clamp(cMath::RoundToInt(mColor.b * 255.0f), 0, 255);
			int a = cMath::Clamp(cMath::RoundToInt(mColor.a * 255.0f), 0, 255);
			char sBuf[16];
			if(a < 255)
				snprintf(sBuf, sizeof(sBuf), "%02X%02X%02X%02X", r, g, b, a);
			else
				snprintf(sBuf, sizeof(sBuf), "%02X%02X%02X", r, g, b);
			mpInputHex->SetText(cString::To16Char(sBuf));
		}

		if(mpLabelHSV)
		{
			int h = cMath::RoundToInt(mfHue) % 360;
			int s = cMath::RoundToInt(mfSat * 100.0f);
			int v = cMath::RoundToInt(mfVal * 100.0f);
			char sBuf[48];
			snprintf(sBuf, sizeof(sBuf), "H:%d  S:%d%%  V:%d%%", h, s, v);
			mpLabelHSV->SetText(cString::To16Char(sBuf));
		}
	}

	//-------------------------------------------------------------------------------

};
