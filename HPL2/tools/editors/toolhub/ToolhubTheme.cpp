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

#include "ToolhubTheme.h"
#include <cmath>
#include <vector>

const cColor cToolhubTheme::kBackdrop     (0.071f, 0.078f, 0.094f, 1.0f);
const cColor cToolhubTheme::kHeaderBar    (0.078f, 0.090f, 0.118f, 1.0f);
const cColor cToolhubTheme::kPanelSurface (0.118f, 0.129f, 0.157f, 1.0f);
const cColor cToolhubTheme::kCardSurface  (0.137f, 0.153f, 0.196f, 1.0f);
const cColor cToolhubTheme::kInputWell    (0.078f, 0.090f, 0.118f, 1.0f);
const cColor cToolhubTheme::kButtonUp     (0.165f, 0.188f, 0.239f, 1.0f);
const cColor cToolhubTheme::kButtonDown   (0.145f, 0.388f, 0.922f, 1.0f);
const cColor cToolhubTheme::kAccent       (0.231f, 0.510f, 0.965f, 1.0f);
const cColor cToolhubTheme::kAccentBright (0.376f, 0.647f, 0.980f, 1.0f);
const cColor cToolhubTheme::kAccentWarm   (0.961f, 0.651f, 0.137f, 1.0f);
const cColor cToolhubTheme::kBorderSubtle (0.180f, 0.204f, 0.259f, 1.0f);
const cColor cToolhubTheme::kBorderStrong (0.239f, 0.271f, 0.345f, 1.0f);
const cColor cToolhubTheme::kTextPrimary  (0.890f, 0.910f, 0.949f, 1.0f);
const cColor cToolhubTheme::kTextTitle    (0.953f, 0.965f, 0.980f, 1.0f);
const cColor cToolhubTheme::kTextMuted    (0.451f, 0.490f, 0.569f, 1.0f);
const cColor cToolhubTheme::kViewportBG   (0.102f, 0.114f, 0.141f, 1.0f);

//--------------------------------------------------------------------
// Procedural RGBA texture helpers
//--------------------------------------------------------------------

namespace
{
	static int gThemeTexCounter = 0;

	inline unsigned char ToByte(float f)
	{
		if(f <= 0.0f) return 0;
		if(f >= 1.0f) return 255;
		return (unsigned char)(f * 255.0f + 0.5f);
	}

	inline void BlendPixel(std::vector<unsigned char>& vBuf, int w, int h, int x, int y, const cColor& col, float alpha)
	{
		if(x < 0 || x >= w || y < 0 || y >= h || alpha <= 0.0f) return;
		if(alpha > 1.0f) alpha = 1.0f;

		size_t idx = (size_t)(y * w + x) * 4;
		float dstA = vBuf[idx + 3] / 255.0f;
		float srcA = alpha * col.a;
		float outA = srcA + dstA * (1.0f - srcA);
		if(outA <= 0.0001f) return;

		float dstR = vBuf[idx + 0] / 255.0f;
		float dstG = vBuf[idx + 1] / 255.0f;
		float dstB = vBuf[idx + 2] / 255.0f;

		float outR = (col.r * srcA + dstR * dstA * (1.0f - srcA)) / outA;
		float outG = (col.g * srcA + dstG * dstA * (1.0f - srcA)) / outA;
		float outB = (col.b * srcA + dstB * dstA * (1.0f - srcA)) / outA;

		vBuf[idx + 0] = ToByte(outR);
		vBuf[idx + 1] = ToByte(outG);
		vBuf[idx + 2] = ToByte(outB);
		vBuf[idx + 3] = ToByte(outA);
	}

	// Distance from point (px, py) to segment (ax, ay)-(bx, by)
	float DistToSegment(float px, float py, float ax, float ay, float bx, float by)
	{
		float vx = bx - ax;
		float vy = by - ay;
		float wx = px - ax;
		float wy = py - ay;
		float c1 = vx * wx + vy * wy;
		if(c1 <= 0.0f) return sqrtf((px - ax) * (px - ax) + (py - ay) * (py - ay));
		float c2 = vx * vx + vy * vy;
		if(c2 <= c1) return sqrtf((px - bx) * (px - bx) + (py - by) * (py - by));
		float t = c1 / c2;
		float projX = ax + t * vx;
		float projY = ay + t * vy;
		return sqrtf((px - projX) * (px - projX) + (py - projY) * (py - projY));
	}

	cGuiGfxElement* MakeTextureGfx(cEngine* apEngine, int w, int h, const std::vector<unsigned char>& vPixels,
								   const cVector2f& avDisplaySize = cVector2f(-1, -1), bool abMipMaps = false)
	{
		cGraphics* pGfx = apEngine->GetGraphics();
		cGui* pGui = apEngine->GetGui();

		tString sName = "ToolhubThemeTex_" + cString::ToString(++gThemeTexCounter);
		iTexture* pTex = pGfx->CreateTexture(sName, eTextureType_2D, eTextureUsage_Normal);
		pTex->SetUseMipMaps(abMipMaps);
		pTex->SetWrapS(eTextureWrap_ClampToEdge);
		pTex->SetWrapT(eTextureWrap_ClampToEdge);
		pTex->SetFilter(abMipMaps ? eTextureFilter_Trilinear : eTextureFilter_Bilinear);
		pTex->CreateFromRawData(cVector3l(w, h, 1), ePixelFormat_RGBA, const_cast<unsigned char*>(&vPixels[0]));

		// Pass abAutoDestroyTexture=false because cGraphics owns pTex (not cTextureManager)
		cGuiGfxElement* pElem = pGui->CreateGfxTexture(pTex, false, eGuiMaterial_Alpha, cColor(1, 1), true);
		cVector2f vSize = (avDisplaySize.x > 0 && avDisplaySize.y > 0) ? avDisplaySize : cVector2f((float)w, (float)h);
		pElem->SetImageSize(vSize);
		pElem->SetActiveSize(vSize);
		return pElem;
	}

	cGuiGfxElement* MakeSolidGfx(cEngine* apEngine, int w, int h, const cColor& aCol)
	{
		std::vector<unsigned char> vPixels((size_t)(w * h * 4), 0);
		unsigned char r = ToByte(aCol.r);
		unsigned char g = ToByte(aCol.g);
		unsigned char b = ToByte(aCol.b);
		unsigned char a = ToByte(aCol.a);
		for(int i = 0; i < w * h; ++i)
		{
			vPixels[i * 4 + 0] = r;
			vPixels[i * 4 + 1] = g;
			vPixels[i * 4 + 2] = b;
			vPixels[i * 4 + 3] = a;
		}
		return MakeTextureGfx(apEngine, w, h, vPixels);
	}

	// Vertical subtle gradient texture (top -> bottom)
	cGuiGfxElement* MakeVerticalGradientGfx(cEngine* apEngine, int h, const cColor& aTop, const cColor& aBottom,
											bool abTopAccentLine = false, const cColor& aAccent = cColor(1, 1))
	{
		const int w = 2;
		std::vector<unsigned char> vPixels((size_t)(w * h * 4), 0);
		for(int y = 0; y < h; ++y)
		{
			cColor col;
			if(abTopAccentLine && y < 2)
			{
				col = aAccent;
			}
			else
			{
				float t = (h > 1) ? ((float)y / (float)(h - 1)) : 0.0f;
				col = cColor(
					aTop.r + (aBottom.r - aTop.r) * t,
					aTop.g + (aBottom.g - aTop.g) * t,
					aTop.b + (aBottom.b - aTop.b) * t,
					aTop.a + (aBottom.a - aTop.a) * t);
			}
			for(int x = 0; x < w; ++x)
			{
				size_t idx = (size_t)(y * w + x) * 4;
				vPixels[idx + 0] = ToByte(col.r);
				vPixels[idx + 1] = ToByte(col.g);
				vPixels[idx + 2] = ToByte(col.b);
				vPixels[idx + 3] = ToByte(col.a);
			}
		}
		return MakeTextureGfx(apEngine, w, h, vPixels);
	}

	// Set all 4 borders & 4 corners of a widget group to crisp 1px hairline
	void ApplyBorderSet(cEngine* apEngine, cGuiSkin* apSkin,
						eGuiSkinGfx aRight, eGuiSkinGfx aLeft, eGuiSkinGfx aUp, eGuiSkinGfx aDown,
						eGuiSkinGfx aLU, eGuiSkinGfx aRU, eGuiSkinGfx aRD, eGuiSkinGfx aLD,
						const cColor& aBorderCol, const cColor& aTopHighlight)
	{
		apSkin->SetGfx(aRight, MakeSolidGfx(apEngine, 1, 1, aBorderCol));
		apSkin->SetGfx(aLeft,  MakeSolidGfx(apEngine, 1, 1, aBorderCol));
		apSkin->SetGfx(aUp,    MakeSolidGfx(apEngine, 1, 1, aTopHighlight));
		apSkin->SetGfx(aDown,  MakeSolidGfx(apEngine, 1, 1, aBorderCol));

		apSkin->SetGfx(aLU, MakeSolidGfx(apEngine, 1, 1, aTopHighlight));
		apSkin->SetGfx(aRU, MakeSolidGfx(apEngine, 1, 1, aTopHighlight));
		apSkin->SetGfx(aRD, MakeSolidGfx(apEngine, 1, 1, aBorderCol));
		apSkin->SetGfx(aLD, MakeSolidGfx(apEngine, 1, 1, aBorderCol));
	}

	// HiDPI 4x supersampled modern 2026 pill toggle switch (96x56 -> 24x14 logical)
	cGuiGfxElement* MakeCheckBoxGfx(cEngine* apEngine, const cColor& aFill, const cColor& aBorder, bool abChecked, const cColor& aThumbCol)
	{
		const int w = 96;
		const int h = 56;
		std::vector<unsigned char> vPixels((size_t)(w * h * 4), 0);

		const float cy = (h - 1) * 0.5f;
		const float trackR = 23.0f;          // Outer capsule radius (4x)
		const float borderW = 4.5f;          // Crisp ~1.1px logical border
		const float capLeft = 26.0f;
		const float capRight = (float)(w - 1) - 26.0f;

		const float thumbCx = abChecked ? capRight : capLeft;
		const float thumbCy = cy;
		const float thumbR = 16.5f;

		cColor fillTop(
			cMath::Min(1.0f, aFill.r * (abChecked ? 1.18f : 0.88f)),
			cMath::Min(1.0f, aFill.g * (abChecked ? 1.18f : 0.88f)),
			cMath::Min(1.0f, aFill.b * (abChecked ? 1.14f : 0.90f)),
			aFill.a);
		cColor fillBot(
			cMath::Min(1.0f, aFill.r * (abChecked ? 0.84f : 1.15f)),
			cMath::Min(1.0f, aFill.g * (abChecked ? 0.84f : 1.15f)),
			cMath::Min(1.0f, aFill.b * (abChecked ? 0.88f : 1.15f)),
			aFill.a);

		for(int y = 0; y < h; ++y)
		{
			float fy = (float)y;
			float vGrad = fy / (float)(h - 1);
			cColor trackCol(
				fillTop.r + (fillBot.r - fillTop.r) * vGrad,
				fillTop.g + (fillBot.g - fillTop.g) * vGrad,
				fillTop.b + (fillBot.b - fillTop.b) * vGrad,
				1.0f);

			for(int x = 0; x < w; ++x)
			{
				float fx = (float)x;

				// Signed distance to horizontal capsule track
				float clampedX = fx < capLeft ? capLeft : (fx > capRight ? capRight : fx);
				float dTrack = sqrtf((fx - clampedX) * (fx - clampedX) + (fy - cy) * (fy - cy)) - trackR;

				float outerAlpha = 0.75f - dTrack * 0.55f;
				if(outerAlpha > 0.0f)
				{
					if(outerAlpha > 1.0f) outerAlpha = 1.0f;
					float innerAlpha = 0.75f - (dTrack + borderW) * 0.55f;
					if(innerAlpha < 0.0f) innerAlpha = 0.0f;
					if(innerAlpha > 1.0f) innerAlpha = 1.0f;

					BlendPixel(vPixels, w, h, x, y, aBorder, outerAlpha);
					BlendPixel(vPixels, w, h, x, y, trackCol, innerAlpha);

					// Soft drop shadow under thumb inside the track
					float dShadow = sqrtf((fx - thumbCx) * (fx - thumbCx) + (fy - (thumbCy + 3.2f)) * (fy - (thumbCy + 3.2f))) - (thumbR + 1.5f);
					float shadowAlpha = (0.75f - dShadow * 0.22f) * 0.32f * innerAlpha;
					if(shadowAlpha > 0.0f)
						BlendPixel(vPixels, w, h, x, y, cColor(0.0f, 0.0f, 0.0f, 1.0f), shadowAlpha);
				}

				// Crisp circular thumb with subtle top specular sheen
				float dThumb = sqrtf((fx - thumbCx) * (fx - thumbCx) + (fy - thumbCy) * (fy - thumbCy)) - thumbR;
				float thumbAlpha = 0.75f - dThumb * 0.65f;
				if(thumbAlpha > 0.0f)
				{
					if(thumbAlpha > 1.0f) thumbAlpha = 1.0f;
					float sheen = 1.0f - ((fy - (thumbCy - thumbR)) / (thumbR * 2.0f)) * 0.10f;
					cColor shadedThumb(
						cMath::Min(1.0f, aThumbCol.r * sheen),
						cMath::Min(1.0f, aThumbCol.g * sheen),
						cMath::Min(1.0f, aThumbCol.b * sheen),
						1.0f);
					BlendPixel(vPixels, w, h, x, y, shadedThumb, thumbAlpha);
				}
			}
		}

		return MakeTextureGfx(apEngine, w, h, vPixels, cVector2f(24.0f, 14.0f), true);
	}

	// HiDPI 4x supersampled checkmark icon (48x48 -> 12x12 logical) for menus
	cGuiGfxElement* MakeCheckMarkGfx(cEngine* apEngine, const cColor& aCol)
	{
		const int s = 48;
		const float sc = 4.0f;
		std::vector<unsigned char> vPixels((size_t)(s * s * 4), 0);
		for(int y = 0; y < s; ++y)
		{
			for(int x = 0; x < s; ++x)
			{
				float d1 = DistToSegment((float)x, (float)y, 2.2f * sc, 6.0f * sc, 4.8f * sc, 8.8f * sc);
				float d2 = DistToSegment((float)x, (float)y, 4.8f * sc, 8.8f * sc, 9.6f * sc, 3.2f * sc);
				float d = d1 < d2 ? d1 : d2;
				float a = (1.1f * sc - d) * 0.65f;
				if(a > 0.0f) BlendPixel(vPixels, s, s, x, y, aCol, a);
			}
		}
		return MakeTextureGfx(apEngine, s, s, vPixels, cVector2f(12.0f, 12.0f), true);
	}

	// HiDPI 4x supersampled chevron arrow (40x40 -> 10x10 logical): dir 0=down, 1=up, 2=right, 3=left
	cGuiGfxElement* MakeChevronGfx(cEngine* apEngine, int aDir, const cColor& aCol)
	{
		const int s = 40;
		const float sc = 4.0f;
		std::vector<unsigned char> vPixels((size_t)(s * s * 4), 0);
		float x0, y0, xm, ym, x1, y1;
		switch(aDir)
		{
		case 0: // Down
			x0 = 2.0f * sc; y0 = 3.5f * sc; xm = 4.5f * sc; ym = 6.5f * sc; x1 = 7.0f * sc; y1 = 3.5f * sc;
			break;
		case 1: // Up
			x0 = 2.0f * sc; y0 = 6.5f * sc; xm = 4.5f * sc; ym = 3.5f * sc; x1 = 7.0f * sc; y1 = 6.5f * sc;
			break;
		case 2: // Right
			x0 = 3.5f * sc; y0 = 2.0f * sc; xm = 6.5f * sc; ym = 4.5f * sc; x1 = 3.5f * sc; y1 = 7.0f * sc;
			break;
		default: // Left
			x0 = 6.5f * sc; y0 = 2.0f * sc; xm = 3.5f * sc; ym = 4.5f * sc; x1 = 6.5f * sc; y1 = 7.0f * sc;
			break;
		}
		for(int y = 0; y < s; ++y)
		{
			for(int x = 0; x < s; ++x)
			{
				float d1 = DistToSegment((float)x, (float)y, x0, y0, xm, ym);
				float d2 = DistToSegment((float)x, (float)y, xm, ym, x1, y1);
				float d = d1 < d2 ? d1 : d2;
				float a = (1.05f * sc - d) * 0.65f;
				if(a > 0.0f) BlendPixel(vPixels, s, s, x, y, aCol, a);
			}
		}
		return MakeTextureGfx(apEngine, s, s, vPixels, cVector2f(10.0f, 10.0f), true);
	}

	// HiDPI 4x supersampled window close 'X' icon (48x48 -> 12x12 logical)
	cGuiGfxElement* MakeCrossGfx(cEngine* apEngine, const cColor& aCol)
	{
		const int s = 48;
		const float sc = 4.0f;
		std::vector<unsigned char> vPixels((size_t)(s * s * 4), 0);
		for(int y = 0; y < s; ++y)
		{
			for(int x = 0; x < s; ++x)
			{
				float d1 = DistToSegment((float)x, (float)y, 2.5f * sc, 2.5f * sc, 8.5f * sc, 8.5f * sc);
				float d2 = DistToSegment((float)x, (float)y, 8.5f * sc, 2.5f * sc, 2.5f * sc, 8.5f * sc);
				float d = d1 < d2 ? d1 : d2;
				float a = (1.05f * sc - d) * 0.65f;
				if(a > 0.0f) BlendPixel(vPixels, s, s, x, y, aCol, a);
			}
		}
		return MakeTextureGfx(apEngine, s, s, vPixels, cVector2f(12.0f, 12.0f), true);
	}
}

//--------------------------------------------------------------------

cGuiGfxElement* cToolhubTheme::LoadHiDpiIcon(cEngine* apEngine, const tString& asBaseName,
											 const cVector2f& avDisplaySize,
											 const cVector3f& avOffset)
{
	if(apEngine == NULL)
		return NULL;

	cResources* pRes = apEngine->GetResources();
	cGraphics* pGfx = apEngine->GetGraphics();
	cGui* pGui = apEngine->GetGui();

	tString sFileName = asBaseName;
	if(cString::GetFileExt(sFileName).empty())
		sFileName += ".png";
	else
		sFileName = cString::SetFileExt(sFileName, "png");

	tWString sPath = pRes->GetFileSearcher()->GetFilePath(sFileName);
	if(sPath.empty())
		return NULL;

	cBitmap* pBmp = pRes->GetBitmapLoaderHandler()->LoadBitmap(sPath, 0);
	if(pBmp == NULL)
		return NULL;

	tString sTexName = "ToolhubIcon_" + asBaseName + "_" + cString::ToString(++gThemeTexCounter);
	iTexture* pTex = pGfx->CreateTexture(sTexName, eTextureType_2D, eTextureUsage_Normal);
	pTex->SetUseMipMaps(true);
	pTex->SetWrapS(eTextureWrap_ClampToEdge);
	pTex->SetWrapT(eTextureWrap_ClampToEdge);
	pTex->SetFilter(eTextureFilter_Trilinear);
	if(pTex->CreateFromBitmap(pBmp) == false)
	{
		hplDelete(pBmp);
		pGfx->DestroyTexture(pTex);
		return NULL;
	}
	hplDelete(pBmp);

	cGuiGfxElement* pElem = pGui->CreateGfxTexture(pTex, false, eGuiMaterial_Alpha, cColor(1, 1), true);
	pElem->SetImageSize(avDisplaySize);
	pElem->SetActiveSize(avDisplaySize);
	pElem->SetOffset(avOffset);
	return pElem;
}

//--------------------------------------------------------------------

void cToolhubTheme::ApplyDarkTheme(cEngine* apEngine, cGuiSkin* apSkin)
{
	if(apEngine == NULL || apSkin == NULL)
		return;

	apSkin->SetModernDarkTheme(true);

	//////////////////////////////////////////////////////////////////
	// 1. Typography (modern HiDPI Inter font atlases + colors)
	//////////////////////////////////////////////////////////////////
	cFontManager* pFontMgr = apEngine->GetResources()->GetFontManager();
	iFontData* pInterRegular = pFontMgr ? pFontMgr->CreateFontData("inter_ui_regular.fnt") : NULL;
	iFontData* pInterSemiBold = pFontMgr ? pFontMgr->CreateFontData("inter_ui_semibold.fnt") : NULL;

	if(cGuiSkinFont* pFont = apSkin->GetFont(eGuiSkinFont_Default))
	{
		if(pInterRegular)
		{
			pFont->mpFont = pInterRegular;
			pFont->mvSize = cVector2f(14.5f, 14.5f);
		}
		pFont->mColor = kTextPrimary;
	}
	if(cGuiSkinFont* pFont = apSkin->GetFont(eGuiSkinFont_Disabled))
	{
		if(pInterRegular)
		{
			pFont->mpFont = pInterRegular;
			pFont->mvSize = cVector2f(14.5f, 14.5f);
		}
		pFont->mColor = kTextMuted;
	}
	if(cGuiSkinFont* pFont = apSkin->GetFont(eGuiSkinFont_WindowLabel))
	{
		if(pInterSemiBold)
		{
			pFont->mpFont = pInterSemiBold;
			pFont->mvSize = cVector2f(15.0f, 15.0f);
		}
		else if(pInterRegular)
		{
			pFont->mpFont = pInterRegular;
			pFont->mvSize = cVector2f(15.0f, 15.0f);
		}
		pFont->mColor = kTextTitle;
	}

	apSkin->SetAttribute(eGuiSkinAttribute_DefaultFontHighlightColor, cVector3f(1.0f, 1.0f, 1.0f));
	apSkin->SetAttribute(eGuiSkinAttribute_ButtonPressedContentOffset, cVector3f(0.0f, 1.0f, 0.0f));
	apSkin->SetAttribute(eGuiSkinAttribute_MenuSeparatorHeight, cVector3f(1.0f, 0.0f, 0.0f));
	apSkin->SetAttribute(eGuiSkinAttribute_MainMenuItemTextPadding, cVector3f(10.0f, 0.0f, 0.0f));
	apSkin->SetAttribute(eGuiSkinAttribute_MainMenuItemVPadding, cVector3f(4.0f, 0.0f, 0.0f));
	apSkin->SetAttribute(eGuiSkinAttribute_MainMenuItemSeparation, cVector3f(2.0f, 0.0f, 0.0f));

	//////////////////////////////////////////////////////////////////
	// 2. Windows (floating dialogs, browsers, popups)
	//////////////////////////////////////////////////////////////////
	apSkin->SetGfx(eGuiSkinGfx_WindowBackground, MakeSolidGfx(apEngine, 2, 2, kCardSurface));
	apSkin->SetGfx(eGuiSkinGfx_WindowLabel, MakeVerticalGradientGfx(
		apEngine, 24,
		cColor(0.118f, 0.133f, 0.173f, 1.0f),
		cColor(0.094f, 0.106f, 0.137f, 1.0f),
		true, kAccent));
	ApplyBorderSet(apEngine, apSkin,
		eGuiSkinGfx_WindowBorderRight, eGuiSkinGfx_WindowBorderLeft,
		eGuiSkinGfx_WindowBorderUp, eGuiSkinGfx_WindowBorderDown,
		eGuiSkinGfx_WindowCornerLU, eGuiSkinGfx_WindowCornerRU,
		eGuiSkinGfx_WindowCornerRD, eGuiSkinGfx_WindowCornerLD,
		kBorderStrong, kBorderStrong);
	apSkin->SetGfx(eGuiSkinGfx_WindowButtonCross, MakeCrossGfx(apEngine, kTextPrimary));

	//////////////////////////////////////////////////////////////////
	// 3. Frames (panels, textboxes, listboxes)
	//////////////////////////////////////////////////////////////////
	apSkin->SetGfx(eGuiSkinGfx_FrameBackground, MakeSolidGfx(apEngine, 2, 2, kPanelSurface));
	ApplyBorderSet(apEngine, apSkin,
		eGuiSkinGfx_FrameBorderRight, eGuiSkinGfx_FrameBorderLeft,
		eGuiSkinGfx_FrameBorderUp, eGuiSkinGfx_FrameBorderDown,
		eGuiSkinGfx_FrameCornerLU, eGuiSkinGfx_FrameCornerRU,
		eGuiSkinGfx_FrameCornerRD, eGuiSkinGfx_FrameCornerLD,
		kBorderSubtle, kBorderSubtle);

	//////////////////////////////////////////////////////////////////
	// 4. Buttons (elevated modern slate + cobalt pressed state)
	//////////////////////////////////////////////////////////////////
	apSkin->SetGfx(eGuiSkinGfx_ButtonUpBackground, MakeVerticalGradientGfx(
		apEngine, 24,
		cColor(0.184f, 0.212f, 0.267f, 1.0f),
		cColor(0.149f, 0.173f, 0.220f, 1.0f)));
	ApplyBorderSet(apEngine, apSkin,
		eGuiSkinGfx_ButtonUpBorderRight, eGuiSkinGfx_ButtonUpBorderLeft,
		eGuiSkinGfx_ButtonUpBorderUp, eGuiSkinGfx_ButtonUpBorderDown,
		eGuiSkinGfx_ButtonUpCornerLU, eGuiSkinGfx_ButtonUpCornerRU,
		eGuiSkinGfx_ButtonUpCornerRD, eGuiSkinGfx_ButtonUpCornerLD,
		kBorderStrong, cColor(0.286f, 0.325f, 0.412f, 1.0f));

	apSkin->SetGfx(eGuiSkinGfx_ButtonDownBackground, MakeVerticalGradientGfx(
		apEngine, 24,
		cColor(0.176f, 0.435f, 0.945f, 1.0f),
		cColor(0.129f, 0.345f, 0.855f, 1.0f)));
	ApplyBorderSet(apEngine, apSkin,
		eGuiSkinGfx_ButtonDownBorderRight, eGuiSkinGfx_ButtonDownBorderLeft,
		eGuiSkinGfx_ButtonDownBorderUp, eGuiSkinGfx_ButtonDownBorderDown,
		eGuiSkinGfx_ButtonDownCornerLU, eGuiSkinGfx_ButtonDownCornerRU,
		eGuiSkinGfx_ButtonDownCornerRD, eGuiSkinGfx_ButtonDownCornerLD,
		kAccent, kAccentBright);

	//////////////////////////////////////////////////////////////////
	// 5. CheckBoxes (modern 2026 HiDPI pill toggle switches)
	//////////////////////////////////////////////////////////////////
	apSkin->SetGfx(eGuiSkinGfx_CheckBoxEnabledUnchecked,
		MakeCheckBoxGfx(apEngine, kInputWell, kBorderStrong, false, cColor(0.62f, 0.67f, 0.77f, 1.0f)));
	apSkin->SetGfx(eGuiSkinGfx_CheckBoxEnabledChecked,
		MakeCheckBoxGfx(apEngine, kAccent, kAccentBright, true, cColor(0.98f, 0.99f, 1.0f, 1.0f)));
	apSkin->SetGfx(eGuiSkinGfx_CheckBoxDisabledUnchecked,
		MakeCheckBoxGfx(apEngine, cColor(0.10f, 0.11f, 0.14f, 1.0f), kBorderSubtle, false, cColor(0.32f, 0.36f, 0.44f, 1.0f)));
	apSkin->SetGfx(eGuiSkinGfx_CheckBoxDisabledChecked,
		MakeCheckBoxGfx(apEngine, cColor(0.16f, 0.27f, 0.46f, 1.0f), kBorderSubtle, true, cColor(0.65f, 0.72f, 0.84f, 1.0f)));

	//////////////////////////////////////////////////////////////////
	// 6. TextBoxes & ListBoxes (recessed dark wells, bright caret)
	//////////////////////////////////////////////////////////////////
	apSkin->SetGfx(eGuiSkinGfx_TextBoxBackground, MakeSolidGfx(apEngine, 2, 2, kInputWell));
	apSkin->SetGfx(eGuiSkinGfx_TextBoxSelectedTextBack, MakeSolidGfx(apEngine, 2, 2, cColor(0.149f, 0.325f, 0.659f, 1.0f)));
	apSkin->SetGfx(eGuiSkinGfx_TextBoxMarker, MakeSolidGfx(apEngine, 2, 2, kAccentBright));
	apSkin->SetGfx(eGuiSkinGfx_ListBoxBackground, MakeSolidGfx(apEngine, 2, 2, kInputWell));

	//////////////////////////////////////////////////////////////////
	// 7. ComboBoxes & Context Menus
	//////////////////////////////////////////////////////////////////
	apSkin->SetGfx(eGuiSkinGfx_ComboBoxBackground, MakeSolidGfx(apEngine, 2, 2, cColor(0.114f, 0.129f, 0.165f, 1.0f)));
	ApplyBorderSet(apEngine, apSkin,
		eGuiSkinGfx_ComboBoxBorderRight, eGuiSkinGfx_ComboBoxBorderLeft,
		eGuiSkinGfx_ComboBoxBorderUp, eGuiSkinGfx_ComboBoxBorderDown,
		eGuiSkinGfx_ComboBoxCornerLU, eGuiSkinGfx_ComboBoxCornerRU,
		eGuiSkinGfx_ComboBoxCornerRD, eGuiSkinGfx_ComboBoxCornerLD,
		kBorderStrong, kBorderStrong);
	apSkin->SetGfx(eGuiSkinGfx_ComboBoxButtonIcon, MakeChevronGfx(apEngine, 0, kTextPrimary));

	apSkin->SetGfx(eGuiSkinGfx_MenuEnabledChecked, MakeCheckMarkGfx(apEngine, kAccentBright));
	apSkin->SetGfx(eGuiSkinGfx_MenuDisabledChecked, MakeCheckMarkGfx(apEngine, kTextMuted));
	apSkin->SetGfx(eGuiSkinGfx_MenuSeparatorLine, MakeSolidGfx(apEngine, 2, 1, kBorderSubtle));
	apSkin->SetGfx(eGuiSkinGfx_MenuItemArrow, MakeChevronGfx(apEngine, 2, kTextPrimary));

	//////////////////////////////////////////////////////////////////
	// 8. Sliders & Scrollbars
	//////////////////////////////////////////////////////////////////
	apSkin->SetGfx(eGuiSkinGfx_SliderVertBackground, MakeSolidGfx(apEngine, 2, 2, kInputWell));
	apSkin->SetGfx(eGuiSkinGfx_SliderHoriBackground, MakeSolidGfx(apEngine, 2, 2, kInputWell));
	apSkin->SetGfx(eGuiSkinGfx_SliderHandleBackground, MakeSolidGfx(apEngine, 2, 2, cColor(0.243f, 0.278f, 0.353f, 1.0f)));
	ApplyBorderSet(apEngine, apSkin,
		eGuiSkinGfx_SliderHandleBorderRight, eGuiSkinGfx_SliderHandleBorderLeft,
		eGuiSkinGfx_SliderHandleBorderUp, eGuiSkinGfx_SliderHandleBorderDown,
		eGuiSkinGfx_SliderHandleCornerLU, eGuiSkinGfx_SliderHandleCornerRU,
		eGuiSkinGfx_SliderHandleCornerRD, eGuiSkinGfx_SliderHandleCornerLD,
		cColor(0.310f, 0.353f, 0.447f, 1.0f), cColor(0.340f, 0.388f, 0.490f, 1.0f));
	apSkin->SetGfx(eGuiSkinGfx_SliderVertArrowUp,   MakeChevronGfx(apEngine, 1, kTextPrimary));
	apSkin->SetGfx(eGuiSkinGfx_SliderVertArrowDown, MakeChevronGfx(apEngine, 0, kTextPrimary));
	apSkin->SetGfx(eGuiSkinGfx_SliderHoriArrowUp,   MakeChevronGfx(apEngine, 3, kTextPrimary));
	apSkin->SetGfx(eGuiSkinGfx_SliderHoriArrowDown, MakeChevronGfx(apEngine, 2, kTextPrimary));

	//////////////////////////////////////////////////////////////////
	// 9. Tab Frames (ParticleEditor categories & EditBox tabs)
	//////////////////////////////////////////////////////////////////
	apSkin->SetGfx(eGuiSkinGfx_TabBackground, MakeSolidGfx(apEngine, 2, 2, kPanelSurface));
	ApplyBorderSet(apEngine, apSkin,
		eGuiSkinGfx_TabBorderRight, eGuiSkinGfx_TabBorderLeft,
		eGuiSkinGfx_TabBorderUp, eGuiSkinGfx_TabBorderDown,
		eGuiSkinGfx_TabCornerLU, eGuiSkinGfx_TabCornerRU,
		eGuiSkinGfx_TabCornerRD, eGuiSkinGfx_TabCornerLD,
		kBorderSubtle, kBorderSubtle);

	apSkin->SetGfx(eGuiSkinGfx_TabLabelBackground, MakeSolidGfx(apEngine, 2, 2, cColor(0.094f, 0.106f, 0.133f, 1.0f)));
	apSkin->SetGfx(eGuiSkinGfx_TabLabelBackgroundActive, MakeVerticalGradientGfx(
		apEngine, 22,
		cColor(0.153f, 0.176f, 0.224f, 1.0f),
		kPanelSurface,
		true, kAccent));
	ApplyBorderSet(apEngine, apSkin,
		eGuiSkinGfx_TabLabelBorderRight, eGuiSkinGfx_TabLabelBorderLeft,
		eGuiSkinGfx_TabLabelBorderUp, eGuiSkinGfx_TabLabelBorderDown,
		eGuiSkinGfx_TabLabelCornerLU, eGuiSkinGfx_TabLabelCornerRU,
		eGuiSkinGfx_TabLabelCornerRD, eGuiSkinGfx_TabLabelCornerLD,
		kBorderSubtle, kBorderStrong);

	apSkin->SetGfx(eGuiSkinGfx_TabFrameArrowLeft,  MakeChevronGfx(apEngine, 3, kTextPrimary));
	apSkin->SetGfx(eGuiSkinGfx_TabFrameArrowRight, MakeChevronGfx(apEngine, 2, kTextPrimary));

	//////////////////////////////////////////////////////////////////
	// 10. Group Boxes
	//////////////////////////////////////////////////////////////////
	apSkin->SetGfx(eGuiSkinGfx_GroupBackground, MakeSolidGfx(apEngine, 2, 2, cColor(0.106f, 0.118f, 0.145f, 1.0f)));
	ApplyBorderSet(apEngine, apSkin,
		eGuiSkinGfx_GroupBorderRight, eGuiSkinGfx_GroupBorderLeft,
		eGuiSkinGfx_GroupBorderUp, eGuiSkinGfx_GroupBorderDown,
		eGuiSkinGfx_GroupCornerLU, eGuiSkinGfx_GroupCornerRU,
		eGuiSkinGfx_GroupCornerRD, eGuiSkinGfx_GroupCornerLD,
		kBorderSubtle, kBorderSubtle);

	//////////////////////////////////////////////////////////////////
	// 11. HiDPI Modern Cursors & File Picker Icons
	//////////////////////////////////////////////////////////////////
	if(cGuiGfxElement* pGfx = LoadHiDpiIcon(apEngine, "pointer_normal", cVector2f(22, 22), cVector3f(-1, -1, 0)))
		apSkin->SetGfx(eGuiSkinGfx_PointerNormal, pGfx);
	if(cGuiGfxElement* pGfx = LoadHiDpiIcon(apEngine, "pointer_text", cVector2f(20, 20), cVector3f(-10, -10, 0)))
		apSkin->SetGfx(eGuiSkinGfx_PointerText, pGfx);

	if(cGuiGfxElement* pGfx = LoadHiDpiIcon(apEngine, "fp_up", cVector2f(16, 16)))
		apSkin->SetGfx(eGuiSkinGfx_FilePickerUpButton, pGfx);
	if(cGuiGfxElement* pGfx = LoadHiDpiIcon(apEngine, "fp_folder", cVector2f(16, 16)))
		apSkin->SetGfx(eGuiSkinGfx_FilePickerIconFolder, pGfx);
	if(cGuiGfxElement* pGfx = LoadHiDpiIcon(apEngine, "fp_graphics", cVector2f(16, 16)))
		apSkin->SetGfx(eGuiSkinGfx_FilePickerIconGraphics, pGfx);
	if(cGuiGfxElement* pGfx = LoadHiDpiIcon(apEngine, "fp_models", cVector2f(16, 16)))
		apSkin->SetGfx(eGuiSkinGfx_FilePickerIconModels, pGfx);
	if(cGuiGfxElement* pGfx = LoadHiDpiIcon(apEngine, "fp_sounds", cVector2f(16, 16)))
		apSkin->SetGfx(eGuiSkinGfx_FilePickerIconSounds, pGfx);
	if(cGuiGfxElement* pGfx = LoadHiDpiIcon(apEngine, "fp_text", cVector2f(16, 16)))
		apSkin->SetGfx(eGuiSkinGfx_FilePickerIconText, pGfx);
	if(cGuiGfxElement* pGfx = LoadHiDpiIcon(apEngine, "fp_other", cVector2f(16, 16)))
		apSkin->SetGfx(eGuiSkinGfx_FilePickerIconOther, pGfx);
}
