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
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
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
// Theme Palette Table, User Themes & Script Font Registry
//--------------------------------------------------------------------

namespace
{
	static int gActiveThemeIndex = (int)eToolhubTheme_ObsidianDark;
	static bool gPalettesInitialized = false;
	static cToolhubThemePalette gBuiltInPalettes[eToolhubTheme_LastEnum];
	static std::vector<cToolhubSavedTheme> gvUserThemes;

	static cColor gCustomSlots[eToolhubCustomSlot_LastEnum] = {
		cColor(0.071f, 0.078f, 0.094f, 1.0f), // Backdrop
		cColor(0.118f, 0.129f, 0.157f, 1.0f), // Panel
		cColor(0.137f, 0.153f, 0.196f, 1.0f), // Card
		cColor(0.231f, 0.510f, 0.965f, 1.0f), // Accent
		cColor(0.890f, 0.910f, 0.949f, 1.0f), // Text
		cColor(0.071f, 0.078f, 0.102f, 1.0f)  // CodeBG
	};

	static const wchar_t* gCustomSlotLabels[eToolhubCustomSlot_LastEnum] = {
		L"Backdrop",
		L"Panel",
		L"Card",
		L"Accent",
		L"Text",
		L"Code BG"
	};

	static const char* gCustomSlotKeys[eToolhubCustomSlot_LastEnum] = {
		"Backdrop",
		"Panel",
		"Card",
		"Accent",
		"Text",
		"CodeBG"
	};

	struct sScriptFontEntry
	{
		const wchar_t* mpLabel;
		const char* mpFile;
	};

	static const sScriptFontEntry gScriptFonts[] = {
		{ L"DejaVu Sans Mono",       "code_mono.fnt" },
		{ L"DejaVu Sans Mono Bold",  "code_mono_bold.fnt" },
		{ L"Ubuntu Sans Mono",       "code_ubuntu_mono.fnt" },
		{ L"Liberation Mono",        "code_liberation_mono.fnt" },
		{ L"Noto Mono",              "code_noto_mono.fnt" },
		{ L"Inter UI (Sans)",        "inter_ui_regular.fnt" }
	};
	static const int gScriptFontCount = (int)(sizeof(gScriptFonts) / sizeof(gScriptFonts[0]));

	static int gThemeTexCounter = 0;

	inline unsigned char ToByte(float f)
	{
		if(f <= 0.0f) return 0;
		if(f >= 1.0f) return 255;
		return (unsigned char)(f * 255.0f + 0.5f);
	}

	inline float ColorLuminance(const cColor& c)
	{
		return c.r * 0.299f + c.g * 0.587f + c.b * 0.114f;
	}

	inline cColor LerpColor(const cColor& a, const cColor& b, float t)
	{
		return cColor(
			a.r + (b.r - a.r) * t,
			a.g + (b.g - a.g) * t,
			a.b + (b.b - a.b) * t,
			a.a + (b.a - a.a) * t);
	}

	inline cColor ShadeColor(const cColor& c, float afDelta)
	{
		return cColor(
			cMath::Clamp(c.r + afDelta, 0.0f, 1.0f),
			cMath::Clamp(c.g + afDelta, 0.0f, 1.0f),
			cMath::Clamp(c.b + afDelta, 0.0f, 1.0f),
			1.0f);
	}

	cToolhubThemePalette DerivePaletteFromSixSlots(
		const tString& asId,
		const tWString& asName,
		const cColor& aBackdrop,
		const cColor& aPanel,
		const cColor& aCard,
		const cColor& aAccent,
		const cColor& aText,
		const cColor& aCodeBG)
	{
		cToolhubThemePalette p;
		p.msId = asId;
		p.msDisplayName = asName;

		cColor backdrop(aBackdrop.r, aBackdrop.g, aBackdrop.b, 1.0f);
		cColor panel   (aPanel.r,    aPanel.g,    aPanel.b,    1.0f);
		cColor card    (aCard.r,     aCard.g,     aCard.b,     1.0f);
		cColor accent  (aAccent.r,   aAccent.g,   aAccent.b,   1.0f);
		cColor text    (aText.r,     aText.g,     aText.b,     1.0f);
		cColor codeBg  (aCodeBG.r,   aCodeBG.g,   aCodeBG.b,   1.0f);

		bool bLight = ColorLuminance(panel) > 0.52f;
		p.mbLightMode   = bLight;
		p.mBackdrop     = backdrop;
		p.mPanelSurface = panel;
		p.mCardSurface  = card;
		p.mAccent       = accent;
		p.mTextPrimary  = text;
		p.mCodeBG       = codeBg;

		if(bLight)
		{
			p.mHeaderBar    = ShadeColor(panel, -0.035f);
			p.mInputWell    = ShadeColor(card, 0.025f);
			p.mButtonUpTop  = ShadeColor(card, 0.01f);
			p.mButtonUpBot  = ShadeColor(panel, -0.055f);
			p.mBorderSubtle = ShadeColor(panel, -0.16f);
			p.mBorderStrong = ShadeColor(panel, -0.29f);
			p.mTextTitle    = ShadeColor(text, -0.04f);
			p.mTextMuted    = LerpColor(text, panel, 0.36f);
		}
		else
		{
			p.mHeaderBar    = ShadeColor(backdrop, 0.018f);
			p.mInputWell    = ShadeColor(backdrop, 0.012f);
			p.mButtonUpTop  = ShadeColor(card, 0.045f);
			p.mButtonUpBot  = ShadeColor(card, 0.012f);
			p.mBorderSubtle = ShadeColor(panel, 0.075f);
			p.mBorderStrong = ShadeColor(card, 0.130f);
			p.mTextTitle    = ShadeColor(text, 0.06f);
			p.mTextMuted    = LerpColor(text, panel, 0.50f);
		}

		p.mButtonDownTop = ShadeColor(accent, 0.04f);
		p.mButtonDownBot = ShadeColor(accent, -0.09f);
		p.mAccentBright  = ShadeColor(accent, 0.13f);

		bool bCodeLight = ColorLuminance(codeBg) > 0.52f;
		p.mCodeGutterBG   = ShadeColor(codeBg, bCodeLight ? -0.045f : 0.024f);
		p.mCodeActiveLine = ShadeColor(codeBg, bCodeLight ? -0.070f : 0.052f);
		p.mCodeSelection  = cColor(accent.r, accent.g, accent.b, bCodeLight ? 0.28f : 0.36f);
		return p;
	}

	void RebuildCustomPaletteFromSlots()
	{
		gBuiltInPalettes[eToolhubTheme_Custom] = DerivePaletteFromSixSlots(
			"custom", L"Custom Theme",
			gCustomSlots[eToolhubCustomSlot_Backdrop],
			gCustomSlots[eToolhubCustomSlot_Panel],
			gCustomSlots[eToolhubCustomSlot_Card],
			gCustomSlots[eToolhubCustomSlot_Accent],
			gCustomSlots[eToolhubCustomSlot_Text],
			gCustomSlots[eToolhubCustomSlot_CodeBG]);
	}

	void EnsurePalettesInitialized()
	{
		if(gPalettesInitialized) return;
		gPalettesInitialized = true;

		// 0: Obsidian Dark (Signature default)
		gBuiltInPalettes[eToolhubTheme_ObsidianDark] = DerivePaletteFromSixSlots(
			"obsidian_dark", L"Obsidian Dark",
			cColor(0.071f, 0.078f, 0.094f, 1.0f),
			cColor(0.118f, 0.129f, 0.157f, 1.0f),
			cColor(0.137f, 0.153f, 0.196f, 1.0f),
			cColor(0.231f, 0.510f, 0.965f, 1.0f),
			cColor(0.890f, 0.910f, 0.949f, 1.0f),
			cColor(0.071f, 0.078f, 0.102f, 1.0f));

		// 1: Amnesia Amber (Gothic dark charcoal + lantern gold)
		gBuiltInPalettes[eToolhubTheme_AmnesiaAmber] = DerivePaletteFromSixSlots(
			"amnesia_amber", L"Amnesia Amber (Dark)",
			cColor(0.075f, 0.067f, 0.063f, 1.0f),
			cColor(0.129f, 0.114f, 0.102f, 1.0f),
			cColor(0.165f, 0.145f, 0.125f, 1.0f),
			cColor(0.878f, 0.549f, 0.141f, 1.0f),
			cColor(0.929f, 0.902f, 0.859f, 1.0f),
			cColor(0.078f, 0.067f, 0.059f, 1.0f));

		// 2: Midnight Violet (Deep indigo-black + violet)
		gBuiltInPalettes[eToolhubTheme_MidnightViolet] = DerivePaletteFromSixSlots(
			"midnight_violet", L"Midnight Violet (Dark)",
			cColor(0.067f, 0.063f, 0.110f, 1.0f),
			cColor(0.110f, 0.102f, 0.176f, 1.0f),
			cColor(0.145f, 0.133f, 0.227f, 1.0f),
			cColor(0.545f, 0.361f, 0.965f, 1.0f),
			cColor(0.910f, 0.898f, 0.965f, 1.0f),
			cColor(0.071f, 0.067f, 0.118f, 1.0f));

		// 3: Emerald Slate (Dark pine-slate + emerald teal)
		gBuiltInPalettes[eToolhubTheme_EmeraldSlate] = DerivePaletteFromSixSlots(
			"emerald_slate", L"Emerald Slate (Dark)",
			cColor(0.059f, 0.086f, 0.086f, 1.0f),
			cColor(0.094f, 0.137f, 0.137f, 1.0f),
			cColor(0.122f, 0.176f, 0.176f, 1.0f),
			cColor(0.063f, 0.725f, 0.506f, 1.0f),
			cColor(0.878f, 0.933f, 0.925f, 1.0f),
			cColor(0.059f, 0.090f, 0.090f, 1.0f));

		// 4: Brennenburg Crimson (Red — gothic velvet burgundy + blood crimson)
		gBuiltInPalettes[eToolhubTheme_BrennenburgCrimson] = DerivePaletteFromSixSlots(
			"brennenburg_crimson", L"Brennenburg Crimson (Red)",
			cColor(0.078f, 0.047f, 0.055f, 1.0f),
			cColor(0.125f, 0.075f, 0.086f, 1.0f),
			cColor(0.169f, 0.102f, 0.118f, 1.0f),
			cColor(0.847f, 0.165f, 0.204f, 1.0f),
			cColor(0.953f, 0.898f, 0.906f, 1.0f),
			cColor(0.071f, 0.043f, 0.051f, 1.0f));

		// 5: Toxic Laboratory (Green — deep alchemy moss + luminous acid emerald)
		gBuiltInPalettes[eToolhubTheme_ToxicLaboratory] = DerivePaletteFromSixSlots(
			"toxic_laboratory", L"Toxic Laboratory (Green)",
			cColor(0.047f, 0.075f, 0.055f, 1.0f),
			cColor(0.078f, 0.125f, 0.090f, 1.0f),
			cColor(0.110f, 0.173f, 0.125f, 1.0f),
			cColor(0.165f, 0.776f, 0.376f, 1.0f),
			cColor(0.886f, 0.953f, 0.902f, 1.0f),
			cColor(0.047f, 0.078f, 0.059f, 1.0f));

		// 6: Rose Quartz (Pink — twilight plum-rose + vibrant rose-pink)
		gBuiltInPalettes[eToolhubTheme_RoseQuartz] = DerivePaletteFromSixSlots(
			"rose_quartz", L"Rose Quartz (Pink)",
			cColor(0.086f, 0.059f, 0.090f, 1.0f),
			cColor(0.137f, 0.094f, 0.145f, 1.0f),
			cColor(0.184f, 0.129f, 0.196f, 1.0f),
			cColor(0.918f, 0.294f, 0.608f, 1.0f),
			cColor(0.961f, 0.910f, 0.945f, 1.0f),
			cColor(0.082f, 0.055f, 0.086f, 1.0f));

		// 7: Brushed Steel (Gray/Steel — cool industrial gunmetal + titanium silver)
		gBuiltInPalettes[eToolhubTheme_BrushedSteel] = DerivePaletteFromSixSlots(
			"brushed_steel", L"Brushed Steel (Gray)",
			cColor(0.082f, 0.090f, 0.102f, 1.0f),
			cColor(0.129f, 0.141f, 0.157f, 1.0f),
			cColor(0.176f, 0.192f, 0.212f, 1.0f),
			cColor(0.494f, 0.561f, 0.651f, 1.0f),
			cColor(0.902f, 0.918f, 0.937f, 1.0f),
			cColor(0.078f, 0.086f, 0.098f, 1.0f));

		// 8: Liminal Monochrome (Stark eerie void black & pure chalk white)
		{
			cToolhubThemePalette p = DerivePaletteFromSixSlots(
				"liminal_monochrome", L"Liminal Monochrome (B&W)",
				cColor(0.020f, 0.020f, 0.020f, 1.0f),
				cColor(0.055f, 0.055f, 0.055f, 1.0f),
				cColor(0.095f, 0.095f, 0.095f, 1.0f),
				cColor(0.925f, 0.925f, 0.925f, 1.0f),
				cColor(0.955f, 0.955f, 0.955f, 1.0f),
				cColor(0.016f, 0.016f, 0.016f, 1.0f));
			p.mHeaderBar      = cColor(0.032f, 0.032f, 0.032f, 1.0f);
			p.mInputWell      = cColor(0.018f, 0.018f, 0.018f, 1.0f);
			p.mButtonUpTop    = cColor(0.120f, 0.120f, 0.120f, 1.0f);
			p.mButtonUpBot    = cColor(0.080f, 0.080f, 0.080f, 1.0f);
			p.mButtonDownTop  = cColor(0.950f, 0.950f, 0.950f, 1.0f);
			p.mButtonDownBot  = cColor(0.840f, 0.840f, 0.840f, 1.0f);
			p.mAccentBright   = cColor(1.000f, 1.000f, 1.000f, 1.0f);
			p.mBorderSubtle   = cColor(0.220f, 0.220f, 0.220f, 1.0f);
			p.mBorderStrong   = cColor(0.420f, 0.420f, 0.420f, 1.0f);
			p.mTextTitle      = cColor(1.000f, 1.000f, 1.000f, 1.0f);
			p.mTextMuted      = cColor(0.560f, 0.560f, 0.560f, 1.0f);
			p.mCodeGutterBG   = cColor(0.040f, 0.040f, 0.040f, 1.0f);
			p.mCodeActiveLine = cColor(0.110f, 0.110f, 0.110f, 1.0f);
			p.mCodeSelection  = cColor(0.880f, 0.880f, 0.880f, 0.28f);
			gBuiltInPalettes[eToolhubTheme_LiminalMonochrome] = p;
		}

		// 9: Bumblebee (Pitch jet-black carbon + high-voltage honey yellow!)
		{
			cToolhubThemePalette p = DerivePaletteFromSixSlots(
				"bumblebee", L"Bumblebee (Black & Yellow)",
				cColor(0.055f, 0.055f, 0.063f, 1.0f),
				cColor(0.094f, 0.094f, 0.106f, 1.0f),
				cColor(0.137f, 0.133f, 0.149f, 1.0f),
				cColor(0.957f, 0.776f, 0.075f, 1.0f),
				cColor(0.980f, 0.965f, 0.894f, 1.0f),
				cColor(0.047f, 0.047f, 0.055f, 1.0f));
			p.mButtonDownTop  = cColor(0.765f, 0.580f, 0.039f, 1.0f);
			p.mButtonDownBot  = cColor(0.612f, 0.451f, 0.024f, 1.0f);
			p.mAccentBright   = cColor(1.000f, 0.867f, 0.220f, 1.0f);
			p.mBorderSubtle   = cColor(0.220f, 0.200f, 0.110f, 1.0f);
			p.mBorderStrong   = cColor(0.450f, 0.376f, 0.090f, 1.0f);
			p.mCodeSelection  = cColor(0.957f, 0.776f, 0.075f, 0.30f);
			gBuiltInPalettes[eToolhubTheme_Bumblebee] = p;
		}

		// 10: Synthwave Outrun (80s ultraviolet midnight + electric laser cyan)
		gBuiltInPalettes[eToolhubTheme_SynthwaveOutrun] = DerivePaletteFromSixSlots(
			"synthwave_outrun", L"Synthwave Outrun (Neon Cyber)",
			cColor(0.067f, 0.035f, 0.129f, 1.0f),
			cColor(0.102f, 0.059f, 0.200f, 1.0f),
			cColor(0.149f, 0.090f, 0.290f, 1.0f),
			cColor(0.000f, 0.820f, 0.965f, 1.0f),
			cColor(0.941f, 0.918f, 1.000f, 1.0f),
			cColor(0.051f, 0.027f, 0.102f, 1.0f));

		// 11: Copper Steampunk (Roasted mahogany & iron + gleaming burnished copper)
		gBuiltInPalettes[eToolhubTheme_CopperSteampunk] = DerivePaletteFromSixSlots(
			"copper_steampunk", L"Copper Steampunk (Bronze)",
			cColor(0.086f, 0.059f, 0.047f, 1.0f),
			cColor(0.133f, 0.090f, 0.071f, 1.0f),
			cColor(0.184f, 0.125f, 0.098f, 1.0f),
			cColor(0.851f, 0.420f, 0.153f, 1.0f),
			cColor(0.969f, 0.902f, 0.831f, 1.0f),
			cColor(0.071f, 0.047f, 0.035f, 1.0f));

		// 12: Deep Abyssal (Oceanic trench navy + bioluminescent aqua)
		gBuiltInPalettes[eToolhubTheme_DeepAbyssal] = DerivePaletteFromSixSlots(
			"deep_abyssal", L"Deep Abyssal (Oceanic)",
			cColor(0.020f, 0.067f, 0.110f, 1.0f),
			cColor(0.039f, 0.114f, 0.180f, 1.0f),
			cColor(0.063f, 0.169f, 0.259f, 1.0f),
			cColor(0.078f, 0.776f, 0.800f, 1.0f),
			cColor(0.886f, 0.961f, 0.980f, 1.0f),
			cColor(0.016f, 0.055f, 0.090f, 1.0f));

		// 13: Studio Light (Crisp modern light mode + cobalt blue)
		gBuiltInPalettes[eToolhubTheme_StudioLight] = DerivePaletteFromSixSlots(
			"studio_light", L"Studio Light",
			cColor(0.845f, 0.870f, 0.908f, 1.0f),
			cColor(0.945f, 0.957f, 0.973f, 1.0f),
			cColor(0.988f, 0.992f, 0.998f, 1.0f),
			cColor(0.145f, 0.388f, 0.922f, 1.0f),
			cColor(0.075f, 0.094f, 0.133f, 1.0f),
			cColor(0.992f, 0.996f, 1.000f, 1.0f));

		// 14: Warm Parchment (Soft warm cream light mode + amber bronze)
		gBuiltInPalettes[eToolhubTheme_WarmParchment] = DerivePaletteFromSixSlots(
			"warm_parchment", L"Warm Parchment (Light)",
			cColor(0.867f, 0.835f, 0.776f, 1.0f),
			cColor(0.949f, 0.929f, 0.890f, 1.0f),
			cColor(0.984f, 0.973f, 0.945f, 1.0f),
			cColor(0.722f, 0.400f, 0.086f, 1.0f),
			cColor(0.110f, 0.086f, 0.067f, 1.0f),
			cColor(0.992f, 0.980f, 0.953f, 1.0f));

		// 15: Sakura Blossom (Soft cherry-blossom porcelain light mode + vibrant berry)
		gBuiltInPalettes[eToolhubTheme_SakuraBlossom] = DerivePaletteFromSixSlots(
			"sakura_blossom", L"Sakura Blossom (Light)",
			cColor(0.937f, 0.890f, 0.910f, 1.0f),
			cColor(0.980f, 0.949f, 0.961f, 1.0f),
			cColor(1.000f, 0.976f, 0.984f, 1.0f),
			cColor(0.839f, 0.200f, 0.424f, 1.0f),
			cColor(0.149f, 0.082f, 0.125f, 1.0f),
			cColor(1.000f, 0.984f, 0.992f, 1.0f));

		// 16: Custom Theme
		RebuildCustomPaletteFromSlots();
	}

	static tString SanitizeThemeId(const tString& asRaw)
	{
		tString sOut;
		for(size_t i = 0; i < asRaw.size(); ++i)
		{
			unsigned char c = (unsigned char)asRaw[i];
			if(std::isalnum(c))
				sOut.push_back((char)std::tolower(c));
			else if(c == ' ' || c == '-' || c == '_')
			{
				if(!sOut.empty() && sOut[sOut.size() - 1] != '_')
					sOut.push_back('_');
			}
		}
		while(!sOut.empty() && sOut[sOut.size() - 1] == '_')
			sOut.erase(sOut.size() - 1);
		if(sOut.empty()) sOut = "my_theme";
		return sOut;
	}

	static bool ParseRgbLine(const tString& asVal, cColor& aOut)
	{
		float r = 0, g = 0, b = 0;
		if(sscanf(asVal.c_str(), "%f %f %f", &r, &g, &b) == 3)
		{
			aOut = cColor(cMath::Clamp(r, 0.0f, 1.0f), cMath::Clamp(g, 0.0f, 1.0f), cMath::Clamp(b, 0.0f, 1.0f), 1.0f);
			return true;
		}
		return false;
	}

	static bool ReadThemeFile(const tWString& asFilePath, cToolhubSavedTheme& aOutTheme)
	{
		FILE* pFile = cPlatform::OpenFile(asFilePath, _W("rb"));
		if(pFile == NULL) return false;

		fseek(pFile, 0, SEEK_END);
		long lSize = ftell(pFile);
		fseek(pFile, 0, SEEK_SET);
		tString sData;
		if(lSize > 0)
		{
			sData.resize((size_t)lSize);
			size_t lRead = fread(&sData[0], 1, (size_t)lSize, pFile);
			sData.resize(lRead);
		}
		fclose(pFile);

		// Default to Obsidian Dark slots
		for(int i = 0; i < eToolhubCustomSlot_LastEnum; ++i)
			aOutTheme.mvSlots[i] = cToolhubTheme::GetThemeSlotColor(eToolhubTheme_ObsidianDark, (eToolhubCustomSlot)i);

		tString sName = cString::To8Char(cString::SetFileExtW(cString::GetFileNameW(asFilePath), _W("")));
		int lColorsFound = 0;

		size_t lPos = 0;
		while(lPos < sData.size())
		{
			size_t lEnd = sData.find('\n', lPos);
			tString sLine = (lEnd == tString::npos) ? sData.substr(lPos) : sData.substr(lPos, lEnd - lPos);
			if(!sLine.empty() && sLine[sLine.size() - 1] == '\r')
				sLine.erase(sLine.size() - 1);

			size_t lFirst = sLine.find_first_not_of(" \t");
			if(lFirst != tString::npos && sLine[lFirst] != '#' && sLine[lFirst] != ';')
			{
				size_t lEq = sLine.find('=', lFirst);
				if(lEq != tString::npos)
				{
					tString sKey = sLine.substr(lFirst, lEq - lFirst);
					tString sVal = sLine.substr(lEq + 1);
					// Trim key & val
					size_t kb = sKey.find_last_not_of(" \t");
					if(kb != tString::npos) sKey = sKey.substr(0, kb + 1);
					size_t va = sVal.find_first_not_of(" \t");
					size_t vb = sVal.find_last_not_of(" \t");
					sVal = (va == tString::npos) ? "" : sVal.substr(va, vb - va + 1);

					tString sKeyLow = cString::ToLowerCase(sKey);
					if(sKeyLow == "name" && !sVal.empty())
					{
						sName = sVal;
					}
					else
					{
						for(int i = 0; i < eToolhubCustomSlot_LastEnum; ++i)
						{
							if(sKeyLow == cString::ToLowerCase(gCustomSlotKeys[i]))
							{
								if(ParseRgbLine(sVal, aOutTheme.mvSlots[i]))
									lColorsFound++;
								break;
							}
						}
					}
				}
			}

			if(lEnd == tString::npos) break;
			lPos = lEnd + 1;
		}

		if(lColorsFound == 0)
			return false;

		aOutTheme.msName = cString::To16Char(sName);
		aOutTheme.msId = "user:" + SanitizeThemeId(sName);
		aOutTheme.msFilePath = asFilePath;
		aOutTheme.mPalette = DerivePaletteFromSixSlots(
			aOutTheme.msId,
			aOutTheme.msName,
			aOutTheme.mvSlots[eToolhubCustomSlot_Backdrop],
			aOutTheme.mvSlots[eToolhubCustomSlot_Panel],
			aOutTheme.mvSlots[eToolhubCustomSlot_Card],
			aOutTheme.mvSlots[eToolhubCustomSlot_Accent],
			aOutTheme.mvSlots[eToolhubCustomSlot_Text],
			aOutTheme.mvSlots[eToolhubCustomSlot_CodeBG]);
		return true;
	}

	static bool WriteThemeFile(const tWString& asFilePath, const tWString& asThemeName, const cColor avSlots[eToolhubCustomSlot_LastEnum])
	{
		FILE* pFile = cPlatform::OpenFile(asFilePath, _W("wb"));
		if(pFile == NULL) return false;

		tString sName = cString::To8Char(asThemeName);
		if(sName.empty()) sName = "Custom Theme";

		fprintf(pFile, "# HPL2 Toolhub Theme File\n");
		fprintf(pFile, "Name=%s\n", sName.c_str());
		for(int i = 0; i < eToolhubCustomSlot_LastEnum; ++i)
		{
			fprintf(pFile, "%s=%.4f %.4f %.4f\n", gCustomSlotKeys[i], avSlots[i].r, avSlots[i].g, avSlots[i].b);
		}
		fclose(pFile);
		return true;
	}

	static bool CompareSavedThemes(const cToolhubSavedTheme& a, const cToolhubSavedTheme& b)
	{
		return cString::ToLowerCase(a.msId) < cString::ToLowerCase(b.msId);
	}

	// Procedural RGBA drawing helpers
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

	struct sCachedSkinTex
	{
		cGuiGfxElement* mpElem;
		iTexture* mpTex;
		int mlW;
		int mlH;
		bool mbMipMaps;
	};
	static cEngine* gCachedTexEngine = NULL;
	static std::vector<sCachedSkinTex> gSkinTexPool;
	static size_t gSkinTexSeq = 0;
	static std::map<tString, iTexture*> gIconTexCache;

	cGuiGfxElement* MakeTextureGfx(cEngine* apEngine, int w, int h, const std::vector<unsigned char>& vPixels,
								   const cVector2f& avDisplaySize = cVector2f(-1, -1), bool abMipMaps = false)
	{
		if(gCachedTexEngine != apEngine)
		{
			gCachedTexEngine = apEngine;
			gSkinTexPool.clear();
			gIconTexCache.clear();
		}

		cVector2f vSize = (avDisplaySize.x > 0 && avDisplaySize.y > 0) ? avDisplaySize : cVector2f((float)w, (float)h);

		if(gSkinTexSeq < gSkinTexPool.size())
		{
			sCachedSkinTex& slot = gSkinTexPool[gSkinTexSeq++];
			if(slot.mpTex && slot.mpElem && slot.mlW == w && slot.mlH == h && slot.mbMipMaps == abMipMaps)
			{
				slot.mpTex->CreateFromRawData(cVector3l(w, h, 1), ePixelFormat_RGBA, const_cast<unsigned char*>(&vPixels[0]));
				slot.mpElem->SetImageSize(vSize);
				slot.mpElem->SetActiveSize(vSize);
				return slot.mpElem;
			}
		}

		cGraphics* pGfx = apEngine->GetGraphics();
		cGui* pGui = apEngine->GetGui();

		tString sName = "ToolhubThemeTex_" + cString::ToString(++gThemeTexCounter);
		iTexture* pTex = pGfx->CreateTexture(sName, eTextureType_2D, eTextureUsage_Normal);
		pTex->SetUseMipMaps(abMipMaps);
		pTex->SetWrapS(eTextureWrap_ClampToEdge);
		pTex->SetWrapT(eTextureWrap_ClampToEdge);
		pTex->SetFilter(abMipMaps ? eTextureFilter_Trilinear : eTextureFilter_Bilinear);
		pTex->CreateFromRawData(cVector3l(w, h, 1), ePixelFormat_RGBA, const_cast<unsigned char*>(&vPixels[0]));

		cGuiGfxElement* pElem = pGui->CreateGfxTexture(pTex, false, eGuiMaterial_Alpha, cColor(1, 1), true);
		pElem->SetImageSize(vSize);
		pElem->SetActiveSize(vSize);

		sCachedSkinTex entry;
		entry.mpElem = pElem;
		entry.mpTex = pTex;
		entry.mlW = w;
		entry.mlH = h;
		entry.mbMipMaps = abMipMaps;
		if(gSkinTexSeq > gSkinTexPool.size())
			gSkinTexPool.push_back(entry);
		else if(gSkinTexSeq == gSkinTexPool.size())
		{
			gSkinTexPool.push_back(entry);
			++gSkinTexSeq;
		}
		else
		{
			gSkinTexPool[gSkinTexSeq - 1] = entry;
		}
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

	cGuiGfxElement* MakeVerticalGradientGfx(cEngine* apEngine, int h, const cColor& aTop, const cColor& aBottom,
											bool abTopAccentLine = false, const cColor& aAccent = cColor(1, 1))
	{
		const int w = 2;
		std::vector<unsigned char> vPixels((size_t)(w * h * 4), 0);
		for(int y = 0; y < h; ++y)
		{
			cColor col;
			if(abTopAccentLine && y < 2)
				col = aAccent;
			else
				col = LerpColor(aTop, aBottom, (h > 1) ? ((float)y / (float)(h - 1)) : 0.0f);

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

	cGuiGfxElement* MakeCheckBoxGfx(cEngine* apEngine, const cColor& aFill, const cColor& aBorder, bool abChecked, const cColor& aThumbCol)
	{
		const int w = 96;
		const int h = 56;
		std::vector<unsigned char> vPixels((size_t)(w * h * 4), 0);

		const float cy = (h - 1) * 0.5f;
		const float trackR = 23.0f;
		const float borderW = 4.5f;
		const float capLeft = 26.0f;
		const float capRight = (float)(w - 1) - 26.0f;
		const float thumbCx = abChecked ? capRight : capLeft;
		const float thumbCy = cy;
		const float thumbR = 16.5f;

		cColor fillTop(
			cMath::Min(1.0f, aFill.r * (abChecked ? 1.12f : 0.92f)),
			cMath::Min(1.0f, aFill.g * (abChecked ? 1.12f : 0.92f)),
			cMath::Min(1.0f, aFill.b * (abChecked ? 1.10f : 0.94f)),
			aFill.a);
		cColor fillBot(
			cMath::Min(1.0f, aFill.r * (abChecked ? 0.86f : 1.05f)),
			cMath::Min(1.0f, aFill.g * (abChecked ? 0.86f : 1.05f)),
			cMath::Min(1.0f, aFill.b * (abChecked ? 0.88f : 1.05f)),
			aFill.a);

		for(int y = 0; y < h; ++y)
		{
			float fy = (float)y;
			cColor trackCol = LerpColor(fillTop, fillBot, fy / (float)(h - 1));
			for(int x = 0; x < w; ++x)
			{
				float fx = (float)x;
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

					float dShadow = sqrtf((fx - thumbCx) * (fx - thumbCx) + (fy - (thumbCy + 3.2f)) * (fy - (thumbCy + 3.2f))) - (thumbR + 1.5f);
					float shadowAlpha = (0.75f - dShadow * 0.22f) * 0.30f * innerAlpha;
					if(shadowAlpha > 0.0f)
						BlendPixel(vPixels, w, h, x, y, cColor(0.0f, 0.0f, 0.0f, 1.0f), shadowAlpha);
				}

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

	cGuiGfxElement* MakeChevronGfx(cEngine* apEngine, int aDir, const cColor& aCol)
	{
		const int s = 40;
		const float sc = 4.0f;
		std::vector<unsigned char> vPixels((size_t)(s * s * 4), 0);
		float x0, y0, xm, ym, x1, y1;
		switch(aDir)
		{
		case 0: x0 = 2.0f * sc; y0 = 3.5f * sc; xm = 4.5f * sc; ym = 6.5f * sc; x1 = 7.0f * sc; y1 = 3.5f * sc; break;
		case 1: x0 = 2.0f * sc; y0 = 6.5f * sc; xm = 4.5f * sc; ym = 3.5f * sc; x1 = 7.0f * sc; y1 = 6.5f * sc; break;
		case 2: x0 = 3.5f * sc; y0 = 2.0f * sc; xm = 6.5f * sc; ym = 4.5f * sc; x1 = 3.5f * sc; y1 = 7.0f * sc; break;
		default: x0 = 6.5f * sc; y0 = 2.0f * sc; xm = 3.5f * sc; ym = 4.5f * sc; x1 = 6.5f * sc; y1 = 7.0f * sc; break;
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
// Theme Queries
//--------------------------------------------------------------------

int cToolhubTheme::GetTotalThemeCount()
{
	EnsurePalettesInitialized();
	return (int)eToolhubTheme_LastEnum + (int)gvUserThemes.size();
}

const cToolhubThemePalette& cToolhubTheme::GetThemePaletteByIndex(int alIndex)
{
	EnsurePalettesInitialized();
	if(alIndex >= 0 && alIndex < (int)eToolhubTheme_LastEnum)
		return gBuiltInPalettes[alIndex];
	int lUserIdx = alIndex - (int)eToolhubTheme_LastEnum;
	if(lUserIdx >= 0 && lUserIdx < (int)gvUserThemes.size())
		return gvUserThemes[lUserIdx].mPalette;
	return gBuiltInPalettes[eToolhubTheme_ObsidianDark];
}

const cToolhubThemePalette& cToolhubTheme::GetThemePalette(eToolhubTheme aTheme)
{
	return GetThemePaletteByIndex((int)aTheme);
}

const cToolhubThemePalette& cToolhubTheme::GetActivePalette()
{
	return GetThemePaletteByIndex(gActiveThemeIndex);
}

int cToolhubTheme::GetActiveThemeIndex()
{
	EnsurePalettesInitialized();
	return gActiveThemeIndex;
}

eToolhubTheme cToolhubTheme::GetActiveTheme()
{
	if(gActiveThemeIndex >= 0 && gActiveThemeIndex < (int)eToolhubTheme_LastEnum)
		return (eToolhubTheme)gActiveThemeIndex;
	return eToolhubTheme_Custom;
}

int cToolhubTheme::FindThemeIndexById(const tString& asId)
{
	EnsurePalettesInitialized();
	tString sLow = cString::ToLowerCase(asId);
	for(int i = 0; i < (int)eToolhubTheme_LastEnum; ++i)
	{
		if(sLow == gBuiltInPalettes[i].msId)
			return i;
	}
	for(size_t i = 0; i < gvUserThemes.size(); ++i)
	{
		if(sLow == cString::ToLowerCase(gvUserThemes[i].msId))
			return (int)eToolhubTheme_LastEnum + (int)i;
	}
	return (int)eToolhubTheme_ObsidianDark;
}

eToolhubTheme cToolhubTheme::ParseThemeId(const tString& asId)
{
	int lIdx = FindThemeIndexById(asId);
	if(lIdx >= 0 && lIdx < (int)eToolhubTheme_LastEnum)
		return (eToolhubTheme)lIdx;
	return eToolhubTheme_ObsidianDark;
}

//--------------------------------------------------------------------
// Custom Theme Slots & User .ththeme Library
//--------------------------------------------------------------------

void cToolhubTheme::CopyThemeIndexToCustom(int alSourceIndex)
{
	EnsurePalettesInitialized();
	const cToolhubThemePalette& src = GetThemePaletteByIndex(alSourceIndex);
	gCustomSlots[eToolhubCustomSlot_Backdrop] = src.mBackdrop;
	gCustomSlots[eToolhubCustomSlot_Panel]    = src.mPanelSurface;
	gCustomSlots[eToolhubCustomSlot_Card]     = src.mCardSurface;
	gCustomSlots[eToolhubCustomSlot_Accent]   = src.mAccent;
	gCustomSlots[eToolhubCustomSlot_Text]     = src.mTextPrimary;
	gCustomSlots[eToolhubCustomSlot_CodeBG]   = src.mCodeBG;
	RebuildCustomPaletteFromSlots();
}

void cToolhubTheme::CopyThemeToCustom(eToolhubTheme aSourceTheme)
{
	CopyThemeIndexToCustom((int)aSourceTheme);
}

void cToolhubTheme::SetCustomSlotColor(eToolhubCustomSlot aSlot, const cColor& aColor)
{
	EnsurePalettesInitialized();
	if(aSlot < 0 || aSlot >= eToolhubCustomSlot_LastEnum) return;
	gCustomSlots[aSlot] = cColor(aColor.r, aColor.g, aColor.b, 1.0f);
	RebuildCustomPaletteFromSlots();
}

cColor cToolhubTheme::GetThemeSlotColorByIndex(int alIndex, eToolhubCustomSlot aSlot)
{
	const cToolhubThemePalette& p = GetThemePaletteByIndex(alIndex);
	switch(aSlot)
	{
	case eToolhubCustomSlot_Backdrop: return p.mBackdrop;
	case eToolhubCustomSlot_Panel:    return p.mPanelSurface;
	case eToolhubCustomSlot_Card:     return p.mCardSurface;
	case eToolhubCustomSlot_Accent:   return p.mAccent;
	case eToolhubCustomSlot_Text:     return p.mTextPrimary;
	case eToolhubCustomSlot_CodeBG:   return p.mCodeBG;
	default:                          return p.mAccent;
	}
}

cColor cToolhubTheme::GetThemeSlotColor(eToolhubTheme aTheme, eToolhubCustomSlot aSlot)
{
	return GetThemeSlotColorByIndex((int)aTheme, aSlot);
}

cColor cToolhubTheme::GetCustomSlotColor(eToolhubCustomSlot aSlot)
{
	EnsurePalettesInitialized();
	if(aSlot < 0 || aSlot >= eToolhubCustomSlot_LastEnum) return cColor(1, 1);
	return gCustomSlots[aSlot];
}

const wchar_t* cToolhubTheme::GetCustomSlotLabel(eToolhubCustomSlot aSlot)
{
	if(aSlot < 0 || aSlot >= eToolhubCustomSlot_LastEnum) return L"";
	return gCustomSlotLabels[aSlot];
}

const char* cToolhubTheme::GetCustomSlotConfigKey(eToolhubCustomSlot aSlot)
{
	if(aSlot < 0 || aSlot >= eToolhubCustomSlot_LastEnum) return "";
	return gCustomSlotKeys[aSlot];
}

void cToolhubTheme::LoadUserThemesFromDir(const tWString& asDir)
{
	EnsurePalettesInitialized();
	gvUserThemes.clear();
	if(asDir.empty()) return;

	if(!cPlatform::FolderExists(asDir))
		cPlatform::CreateFolder(asDir);

	tWStringList lstFiles;
	cPlatform::FindFilesInDir(lstFiles, asDir, _W("*.ththeme"), false);

	tWString sDirSlash = cString::AddSlashAtEndW(asDir);
	for(tWStringListIt it = lstFiles.begin(); it != lstFiles.end(); ++it)
	{
		cToolhubSavedTheme saved;
		if(ReadThemeFile(sDirSlash + *it, saved))
		{
			gvUserThemes.push_back(saved);
		}
	}

	std::sort(gvUserThemes.begin(), gvUserThemes.end(), CompareSavedThemes);
}

bool cToolhubTheme::ExportThemeToFile(const tWString& asFilePath, const tWString& asThemeName, int alSourceThemeIndex)
{
	EnsurePalettesInitialized();
	if(asFilePath.empty()) return false;

	tWString sTarget = asFilePath;
	if(cString::GetFileExtW(sTarget).empty())
		sTarget += _W(".ththeme");

	tWString sName = asThemeName;
	if(sName.empty())
		sName = cString::SetFileExtW(cString::GetFileNameW(sTarget), _W(""));

	cColor vSlots[eToolhubCustomSlot_LastEnum];
	for(int i = 0; i < eToolhubCustomSlot_LastEnum; ++i)
		vSlots[i] = GetThemeSlotColorByIndex(alSourceThemeIndex, (eToolhubCustomSlot)i);

	return WriteThemeFile(sTarget, sName, vSlots);
}

int cToolhubTheme::SaveNamedThemeToDir(const tWString& asUserThemesDir, const tWString& asThemeName, int alSourceThemeIndex)
{
	EnsurePalettesInitialized();
	if(asUserThemesDir.empty()) return -1;

	if(!cPlatform::FolderExists(asUserThemesDir))
		cPlatform::CreateFolder(asUserThemesDir);

	tWString sCleanName = asThemeName;
	if(sCleanName.empty()) sCleanName = _W("My Custom Theme");

	tString sIdSlug = SanitizeThemeId(cString::To8Char(sCleanName));
	tWString sFilePath = cString::AddSlashAtEndW(asUserThemesDir) + cString::To16Char(sIdSlug) + _W(".ththeme");

	if(!ExportThemeToFile(sFilePath, sCleanName, alSourceThemeIndex))
		return -1;

	LoadUserThemesFromDir(asUserThemesDir);
	return FindThemeIndexById("user:" + sIdSlug);
}

int cToolhubTheme::ImportThemeFromFile(const tWString& asFilePath, const tWString& asUserThemesDir, tWString* apOutName)
{
	EnsurePalettesInitialized();
	cToolhubSavedTheme loaded;
	if(!ReadThemeFile(asFilePath, loaded))
		return -1;

	if(apOutName) *apOutName = loaded.msName;

	// Also copy into user's ToolhubThemes folder so imported themes stay in their dropdown!
	if(!asUserThemesDir.empty())
	{
		if(!cPlatform::FolderExists(asUserThemesDir))
			cPlatform::CreateFolder(asUserThemesDir);

		tString sSlug = SanitizeThemeId(cString::To8Char(loaded.msName));
		tWString sDest = cString::AddSlashAtEndW(asUserThemesDir) + cString::To16Char(sSlug) + _W(".ththeme");
		WriteThemeFile(sDest, loaded.msName, loaded.mvSlots);
		LoadUserThemesFromDir(asUserThemesDir);
		int lIdx = FindThemeIndexById("user:" + sSlug);
		if(lIdx >= (int)eToolhubTheme_LastEnum)
			return lIdx;
	}

	// Fallback: load into Custom Theme slot directly
	for(int i = 0; i < eToolhubCustomSlot_LastEnum; ++i)
		gCustomSlots[i] = loaded.mvSlots[i];
	RebuildCustomPaletteFromSlots();
	return (int)eToolhubTheme_Custom;
}

//--------------------------------------------------------------------
// Script Font Registry
//--------------------------------------------------------------------

int cToolhubTheme::GetScriptFontCount()
{
	return gScriptFontCount;
}

const wchar_t* cToolhubTheme::GetScriptFontLabel(int alIdx)
{
	if(alIdx < 0 || alIdx >= gScriptFontCount) return gScriptFonts[0].mpLabel;
	return gScriptFonts[alIdx].mpLabel;
}

const char* cToolhubTheme::GetScriptFontFile(int alIdx)
{
	if(alIdx < 0 || alIdx >= gScriptFontCount) return gScriptFonts[0].mpFile;
	return gScriptFonts[alIdx].mpFile;
}

int cToolhubTheme::FindScriptFontIndex(const tString& asFontFile)
{
	tString sLow = cString::ToLowerCase(asFontFile);
	for(int i = 0; i < gScriptFontCount; ++i)
	{
		if(sLow == gScriptFonts[i].mpFile)
			return i;
	}
	return 0;
}

//--------------------------------------------------------------------

cGuiGfxElement* cToolhubTheme::LoadHiDpiIcon(cEngine* apEngine, const tString& asBaseName,
											 const cVector2f& avDisplaySize,
											 const cVector3f& avOffset)
{
	if(apEngine == NULL)
		return NULL;

	if(gCachedTexEngine != apEngine)
	{
		gCachedTexEngine = apEngine;
		gSkinTexPool.clear();
		gIconTexCache.clear();
	}

	cResources* pRes = apEngine->GetResources();
	cGraphics* pGfx = apEngine->GetGraphics();
	cGui* pGui = apEngine->GetGui();

	tString sFileName = asBaseName;
	if(cString::GetFileExt(sFileName).empty())
		sFileName += ".png";
	else
		sFileName = cString::SetFileExt(sFileName, "png");

	tString sTexKey = cString::ToLowerCase(sFileName);
	iTexture* pTex = NULL;
	std::map<tString, iTexture*>::iterator itCache = gIconTexCache.find(sTexKey);
	if(itCache != gIconTexCache.end())
	{
		pTex = itCache->second;
	}
	else
	{
		tWString sPath = pRes->GetFileSearcher()->GetFilePath(sFileName);
		if(sPath.empty())
			return NULL;

		cBitmap* pBmp = pRes->GetBitmapLoaderHandler()->LoadBitmap(sPath, 0);
		if(pBmp == NULL)
			return NULL;

		tString sTexName = "ToolhubIcon_" + asBaseName + "_" + cString::ToString(++gThemeTexCounter);
		pTex = pGfx->CreateTexture(sTexName, eTextureType_2D, eTextureUsage_Normal);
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
		gIconTexCache[sTexKey] = pTex;
	}

	// Return a fresh cGuiGfxElement wrapper (abAutoDestroyTexture=false) so popups/buttons can safely destroy their own Gfx without UAF!
	cGuiGfxElement* pElem = pGui->CreateGfxTexture(pTex, false, eGuiMaterial_Alpha, cColor(1, 1), true);
	pElem->SetImageSize(avDisplaySize);
	pElem->SetActiveSize(avDisplaySize);
	pElem->SetOffset(avOffset);
	return pElem;
}

//--------------------------------------------------------------------

void cToolhubTheme::ApplyDarkTheme(cEngine* apEngine, cGuiSkin* apSkin)
{
	ApplyThemeByIndex(apEngine, apSkin, gActiveThemeIndex);
}

void cToolhubTheme::ApplyTheme(cEngine* apEngine, cGuiSkin* apSkin, eToolhubTheme aTheme)
{
	ApplyThemeByIndex(apEngine, apSkin, (int)aTheme);
}

void cToolhubTheme::ApplyThemeByIndex(cEngine* apEngine, cGuiSkin* apSkin, int alIndex)
{
	if(apEngine == NULL || apSkin == NULL)
		return;

	gSkinTexSeq = 0;

	EnsurePalettesInitialized();
	if(alIndex < 0 || alIndex >= GetTotalThemeCount())
		alIndex = (int)eToolhubTheme_ObsidianDark;

	gActiveThemeIndex = alIndex;
	const cToolhubThemePalette& p = GetThemePaletteByIndex(alIndex);

	apSkin->SetModernDarkTheme(true);

	cGuiSkinThemeColors tc;
	tc.mBackdrop     = p.mBackdrop;
	tc.mHeaderBar    = p.mHeaderBar;
	tc.mPanelSurface = p.mPanelSurface;
	tc.mCardSurface  = p.mCardSurface;
	tc.mInputWell    = p.mInputWell;
	tc.mAccent       = p.mAccent;
	tc.mAccentBright = p.mAccentBright;
	tc.mBorderSubtle = p.mBorderSubtle;
	tc.mBorderStrong = p.mBorderStrong;
	tc.mTextPrimary  = p.mTextPrimary;
	tc.mTextTitle    = p.mTextTitle;
	tc.mTextMuted    = p.mTextMuted;
	tc.mbLightMode   = p.mbLightMode;
	apSkin->SetThemeColors(tc);

	//////////////////////////////////////////////////////////////////
	// 1. Typography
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
		pFont->mColor = p.mTextPrimary;
	}
	if(cGuiSkinFont* pFont = apSkin->GetFont(eGuiSkinFont_Disabled))
	{
		if(pInterRegular)
		{
			pFont->mpFont = pInterRegular;
			pFont->mvSize = cVector2f(14.5f, 14.5f);
		}
		pFont->mColor = p.mTextMuted;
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
		pFont->mColor = p.mTextTitle;
	}

	cColor selBg = p.mbLightMode ? p.mAccent : LerpColor(p.mAccent, p.mInputWell, 0.20f);
	bool bBrightSel = ColorLuminance(selBg) > 0.58f;
	apSkin->SetAttribute(eGuiSkinAttribute_DefaultFontHighlightColor,
		bBrightSel ? cVector3f(0.05f, 0.05f, 0.06f) : cVector3f(1.0f, 1.0f, 1.0f));
	apSkin->SetAttribute(eGuiSkinAttribute_ButtonPressedContentOffset, cVector3f(0.0f, 1.0f, 0.0f));
	apSkin->SetAttribute(eGuiSkinAttribute_MenuSeparatorHeight, cVector3f(1.0f, 0.0f, 0.0f));
	apSkin->SetAttribute(eGuiSkinAttribute_MainMenuItemTextPadding, cVector3f(10.0f, 0.0f, 0.0f));
	apSkin->SetAttribute(eGuiSkinAttribute_MainMenuItemVPadding, cVector3f(4.0f, 0.0f, 0.0f));
	apSkin->SetAttribute(eGuiSkinAttribute_MainMenuItemSeparation, cVector3f(2.0f, 0.0f, 0.0f));

	//////////////////////////////////////////////////////////////////
	// 2. Windows
	//////////////////////////////////////////////////////////////////
	apSkin->SetGfx(eGuiSkinGfx_WindowBackground, MakeSolidGfx(apEngine, 2, 2, p.mCardSurface));
	apSkin->SetGfx(eGuiSkinGfx_WindowLabel, MakeVerticalGradientGfx(
		apEngine, 24,
		LerpColor(p.mHeaderBar, p.mCardSurface, 0.35f),
		p.mHeaderBar,
		true, p.mAccent));
	ApplyBorderSet(apEngine, apSkin,
		eGuiSkinGfx_WindowBorderRight, eGuiSkinGfx_WindowBorderLeft,
		eGuiSkinGfx_WindowBorderUp, eGuiSkinGfx_WindowBorderDown,
		eGuiSkinGfx_WindowCornerLU, eGuiSkinGfx_WindowCornerRU,
		eGuiSkinGfx_WindowCornerRD, eGuiSkinGfx_WindowCornerLD,
		p.mBorderStrong, p.mBorderStrong);
	apSkin->SetGfx(eGuiSkinGfx_WindowButtonCross, MakeCrossGfx(apEngine, p.mTextPrimary));

	//////////////////////////////////////////////////////////////////
	// 3. Frames
	//////////////////////////////////////////////////////////////////
	apSkin->SetGfx(eGuiSkinGfx_FrameBackground, MakeSolidGfx(apEngine, 2, 2, p.mPanelSurface));
	ApplyBorderSet(apEngine, apSkin,
		eGuiSkinGfx_FrameBorderRight, eGuiSkinGfx_FrameBorderLeft,
		eGuiSkinGfx_FrameBorderUp, eGuiSkinGfx_FrameBorderDown,
		eGuiSkinGfx_FrameCornerLU, eGuiSkinGfx_FrameCornerRU,
		eGuiSkinGfx_FrameCornerRD, eGuiSkinGfx_FrameCornerLD,
		p.mBorderSubtle, p.mBorderSubtle);

	//////////////////////////////////////////////////////////////////
	// 4. Buttons
	//////////////////////////////////////////////////////////////////
	cColor btnUpHighlight = p.mbLightMode ? cColor(1, 1, 1, 1) : LerpColor(p.mBorderStrong, cColor(1, 1, 1, 1), 0.12f);
	apSkin->SetGfx(eGuiSkinGfx_ButtonUpBackground, MakeVerticalGradientGfx(apEngine, 24, p.mButtonUpTop, p.mButtonUpBot));
	ApplyBorderSet(apEngine, apSkin,
		eGuiSkinGfx_ButtonUpBorderRight, eGuiSkinGfx_ButtonUpBorderLeft,
		eGuiSkinGfx_ButtonUpBorderUp, eGuiSkinGfx_ButtonUpBorderDown,
		eGuiSkinGfx_ButtonUpCornerLU, eGuiSkinGfx_ButtonUpCornerRU,
		eGuiSkinGfx_ButtonUpCornerRD, eGuiSkinGfx_ButtonUpCornerLD,
		p.mBorderStrong, btnUpHighlight);

	apSkin->SetGfx(eGuiSkinGfx_ButtonDownBackground, MakeVerticalGradientGfx(apEngine, 24, p.mButtonDownTop, p.mButtonDownBot));
	ApplyBorderSet(apEngine, apSkin,
		eGuiSkinGfx_ButtonDownBorderRight, eGuiSkinGfx_ButtonDownBorderLeft,
		eGuiSkinGfx_ButtonDownBorderUp, eGuiSkinGfx_ButtonDownBorderDown,
		eGuiSkinGfx_ButtonDownCornerLU, eGuiSkinGfx_ButtonDownCornerRU,
		eGuiSkinGfx_ButtonDownCornerRD, eGuiSkinGfx_ButtonDownCornerLD,
		p.mAccent, p.mAccentBright);

	//////////////////////////////////////////////////////////////////
	// 5. CheckBoxes (pill toggles with contrast-aware thumb)
	//////////////////////////////////////////////////////////////////
	cColor chkOffFill = p.mbLightMode ? LerpColor(p.mBorderSubtle, p.mPanelSurface, 0.25f) : p.mInputWell;
	cColor chkOffThumb = p.mbLightMode ? cColor(1.0f, 1.0f, 1.0f, 1.0f) : cColor(0.65f, 0.68f, 0.74f, 1.0f);
	cColor chkOnThumb = (ColorLuminance(p.mAccent) > 0.65f) ? cColor(0.06f, 0.06f, 0.08f, 1.0f) : cColor(0.98f, 0.99f, 1.0f, 1.0f);
	apSkin->SetGfx(eGuiSkinGfx_CheckBoxEnabledUnchecked,
		MakeCheckBoxGfx(apEngine, chkOffFill, p.mBorderStrong, false, chkOffThumb));
	apSkin->SetGfx(eGuiSkinGfx_CheckBoxEnabledChecked,
		MakeCheckBoxGfx(apEngine, p.mAccent, p.mAccentBright, true, chkOnThumb));
	apSkin->SetGfx(eGuiSkinGfx_CheckBoxDisabledUnchecked,
		MakeCheckBoxGfx(apEngine, LerpColor(p.mPanelSurface, p.mInputWell, 0.5f), p.mBorderSubtle, false, p.mTextMuted));
	apSkin->SetGfx(eGuiSkinGfx_CheckBoxDisabledChecked,
		MakeCheckBoxGfx(apEngine, LerpColor(p.mAccent, p.mPanelSurface, 0.5f), p.mBorderSubtle, true, p.mTextPrimary));

	//////////////////////////////////////////////////////////////////
	// 6. TextBoxes & ListBoxes
	//////////////////////////////////////////////////////////////////
	apSkin->SetGfx(eGuiSkinGfx_TextBoxBackground, MakeSolidGfx(apEngine, 2, 2, p.mInputWell));
	apSkin->SetGfx(eGuiSkinGfx_TextBoxSelectedTextBack, MakeSolidGfx(apEngine, 2, 2, selBg));
	apSkin->SetGfx(eGuiSkinGfx_TextBoxMarker, MakeSolidGfx(apEngine, 2, 2, p.mAccent));
	apSkin->SetGfx(eGuiSkinGfx_ListBoxBackground, MakeSolidGfx(apEngine, 2, 2, p.mInputWell));

	//////////////////////////////////////////////////////////////////
	// 7. ComboBoxes & Context Menus
	//////////////////////////////////////////////////////////////////
	apSkin->SetGfx(eGuiSkinGfx_ComboBoxBackground, MakeSolidGfx(apEngine, 2, 2, p.mCardSurface));
	ApplyBorderSet(apEngine, apSkin,
		eGuiSkinGfx_ComboBoxBorderRight, eGuiSkinGfx_ComboBoxBorderLeft,
		eGuiSkinGfx_ComboBoxBorderUp, eGuiSkinGfx_ComboBoxBorderDown,
		eGuiSkinGfx_ComboBoxCornerLU, eGuiSkinGfx_ComboBoxCornerRU,
		eGuiSkinGfx_ComboBoxCornerRD, eGuiSkinGfx_ComboBoxCornerLD,
		p.mBorderStrong, p.mBorderStrong);
	apSkin->SetGfx(eGuiSkinGfx_ComboBoxButtonIcon, MakeChevronGfx(apEngine, 0, p.mTextPrimary));

	apSkin->SetGfx(eGuiSkinGfx_MenuEnabledChecked, MakeCheckMarkGfx(apEngine, p.mAccent));
	apSkin->SetGfx(eGuiSkinGfx_MenuDisabledChecked, MakeCheckMarkGfx(apEngine, p.mTextMuted));
	apSkin->SetGfx(eGuiSkinGfx_MenuSeparatorLine, MakeSolidGfx(apEngine, 2, 1, p.mBorderSubtle));
	apSkin->SetGfx(eGuiSkinGfx_MenuItemArrow, MakeChevronGfx(apEngine, 2, p.mTextPrimary));

	//////////////////////////////////////////////////////////////////
	// 8. Sliders & Scrollbars
	//////////////////////////////////////////////////////////////////
	cColor handleCol = p.mbLightMode ? LerpColor(p.mBorderStrong, p.mBorderSubtle, 0.35f) : LerpColor(p.mButtonUpTop, p.mBorderStrong, 0.55f);
	apSkin->SetGfx(eGuiSkinGfx_SliderVertBackground, MakeSolidGfx(apEngine, 2, 2, p.mInputWell));
	apSkin->SetGfx(eGuiSkinGfx_SliderHoriBackground, MakeSolidGfx(apEngine, 2, 2, p.mInputWell));
	apSkin->SetGfx(eGuiSkinGfx_SliderHandleBackground, MakeSolidGfx(apEngine, 2, 2, handleCol));
	ApplyBorderSet(apEngine, apSkin,
		eGuiSkinGfx_SliderHandleBorderRight, eGuiSkinGfx_SliderHandleBorderLeft,
		eGuiSkinGfx_SliderHandleBorderUp, eGuiSkinGfx_SliderHandleBorderDown,
		eGuiSkinGfx_SliderHandleCornerLU, eGuiSkinGfx_SliderHandleCornerRU,
		eGuiSkinGfx_SliderHandleCornerRD, eGuiSkinGfx_SliderHandleCornerLD,
		p.mBorderStrong, p.mBorderStrong);
	apSkin->SetGfx(eGuiSkinGfx_SliderVertArrowUp,   MakeChevronGfx(apEngine, 1, p.mTextPrimary));
	apSkin->SetGfx(eGuiSkinGfx_SliderVertArrowDown, MakeChevronGfx(apEngine, 0, p.mTextPrimary));
	apSkin->SetGfx(eGuiSkinGfx_SliderHoriArrowUp,   MakeChevronGfx(apEngine, 3, p.mTextPrimary));
	apSkin->SetGfx(eGuiSkinGfx_SliderHoriArrowDown, MakeChevronGfx(apEngine, 2, p.mTextPrimary));

	//////////////////////////////////////////////////////////////////
	// 9. Tab Frames
	//////////////////////////////////////////////////////////////////
	apSkin->SetGfx(eGuiSkinGfx_TabBackground, MakeSolidGfx(apEngine, 2, 2, p.mPanelSurface));
	ApplyBorderSet(apEngine, apSkin,
		eGuiSkinGfx_TabBorderRight, eGuiSkinGfx_TabBorderLeft,
		eGuiSkinGfx_TabBorderUp, eGuiSkinGfx_TabBorderDown,
		eGuiSkinGfx_TabCornerLU, eGuiSkinGfx_TabCornerRU,
		eGuiSkinGfx_TabCornerRD, eGuiSkinGfx_TabCornerLD,
		p.mBorderSubtle, p.mBorderSubtle);

	apSkin->SetGfx(eGuiSkinGfx_TabLabelBackground, MakeSolidGfx(apEngine, 2, 2, p.mHeaderBar));
	apSkin->SetGfx(eGuiSkinGfx_TabLabelBackgroundActive, MakeVerticalGradientGfx(
		apEngine, 22,
		p.mCardSurface,
		p.mPanelSurface,
		true, p.mAccent));
	ApplyBorderSet(apEngine, apSkin,
		eGuiSkinGfx_TabLabelBorderRight, eGuiSkinGfx_TabLabelBorderLeft,
		eGuiSkinGfx_TabLabelBorderUp, eGuiSkinGfx_TabLabelBorderDown,
		eGuiSkinGfx_TabLabelCornerLU, eGuiSkinGfx_TabLabelCornerRU,
		eGuiSkinGfx_TabLabelCornerRD, eGuiSkinGfx_TabLabelCornerLD,
		p.mBorderSubtle, p.mBorderStrong);

	apSkin->SetGfx(eGuiSkinGfx_TabFrameArrowLeft,  MakeChevronGfx(apEngine, 3, p.mTextPrimary));
	apSkin->SetGfx(eGuiSkinGfx_TabFrameArrowRight, MakeChevronGfx(apEngine, 2, p.mTextPrimary));

	//////////////////////////////////////////////////////////////////
	// 10. Group Boxes
	//////////////////////////////////////////////////////////////////
	apSkin->SetGfx(eGuiSkinGfx_GroupBackground, MakeSolidGfx(apEngine, 2, 2, LerpColor(p.mPanelSurface, p.mBackdrop, 0.25f)));
	ApplyBorderSet(apEngine, apSkin,
		eGuiSkinGfx_GroupBorderRight, eGuiSkinGfx_GroupBorderLeft,
		eGuiSkinGfx_GroupBorderUp, eGuiSkinGfx_GroupBorderDown,
		eGuiSkinGfx_GroupCornerLU, eGuiSkinGfx_GroupCornerRU,
		eGuiSkinGfx_GroupCornerRD, eGuiSkinGfx_GroupCornerLD,
		p.mBorderSubtle, p.mBorderSubtle);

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
