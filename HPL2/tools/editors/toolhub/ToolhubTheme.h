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

#ifndef HPL2_TOOLHUB_THEME_H
#define HPL2_TOOLHUB_THEME_H

#include "../common/StdAfx.h"
using namespace hpl;

#include <vector>

//--------------------------------------------------------------------

enum eToolhubTheme
{
	eToolhubTheme_ObsidianDark = 0,
	eToolhubTheme_AmnesiaAmber,
	eToolhubTheme_MidnightViolet,
	eToolhubTheme_EmeraldSlate,
	eToolhubTheme_BrennenburgCrimson,
	eToolhubTheme_ToxicLaboratory,
	eToolhubTheme_RoseQuartz,
	eToolhubTheme_BrushedSteel,
	eToolhubTheme_LiminalMonochrome,
	eToolhubTheme_Bumblebee,
	eToolhubTheme_SynthwaveOutrun,
	eToolhubTheme_CopperSteampunk,
	eToolhubTheme_DeepAbyssal,
	eToolhubTheme_StudioLight,
	eToolhubTheme_WarmParchment,
	eToolhubTheme_SakuraBlossom,
	eToolhubTheme_Custom,

	eToolhubTheme_LastEnum
};

enum eToolhubCustomSlot
{
	eToolhubCustomSlot_Backdrop = 0,
	eToolhubCustomSlot_Panel,
	eToolhubCustomSlot_Card,
	eToolhubCustomSlot_Accent,
	eToolhubCustomSlot_Text,
	eToolhubCustomSlot_CodeBG,

	eToolhubCustomSlot_LastEnum
};

//--------------------------------------------------------------------

struct cToolhubThemePalette
{
	tString msId;
	tWString msDisplayName;
	bool mbLightMode;

	cColor mBackdrop;
	cColor mHeaderBar;
	cColor mPanelSurface;
	cColor mCardSurface;
	cColor mInputWell;
	cColor mButtonUpTop;
	cColor mButtonUpBot;
	cColor mButtonDownTop;
	cColor mButtonDownBot;
	cColor mAccent;
	cColor mAccentBright;
	cColor mBorderSubtle;
	cColor mBorderStrong;
	cColor mTextPrimary;
	cColor mTextTitle;
	cColor mTextMuted;

	// Script editor surfaces
	cColor mCodeBG;
	cColor mCodeGutterBG;
	cColor mCodeActiveLine;
	cColor mCodeSelection;
};

struct cToolhubSavedTheme
{
	tString msId;
	tWString msName;
	tWString msFilePath;
	cColor mvSlots[eToolhubCustomSlot_LastEnum];
	cToolhubThemePalette mPalette;
};

//--------------------------------------------------------------------

class cToolhubTheme
{
public:
	// Default Obsidian Dark palette constants
	static const cColor kBackdrop;
	static const cColor kHeaderBar;
	static const cColor kPanelSurface;
	static const cColor kCardSurface;
	static const cColor kInputWell;
	static const cColor kButtonUp;
	static const cColor kButtonDown;
	static const cColor kAccent;
	static const cColor kAccentBright;
	static const cColor kAccentWarm;
	static const cColor kBorderSubtle;
	static const cColor kBorderStrong;
	static const cColor kTextPrimary;
	static const cColor kTextTitle;
	static const cColor kTextMuted;
	static const cColor kViewportBG;

	// Unified theme list API (indices 0..eToolhubTheme_LastEnum-1 are built-in + Custom,
	// indices >= eToolhubTheme_LastEnum are user-saved .ththeme files!)
	static int GetBuiltInThemeCount() { return (int)eToolhubTheme_LastEnum; }
	static int GetTotalThemeCount();
	static const cToolhubThemePalette& GetThemePaletteByIndex(int alIndex);
	static const cToolhubThemePalette& GetThemePalette(eToolhubTheme aTheme);
	static const cToolhubThemePalette& GetActivePalette();
	static int GetActiveThemeIndex();
	static eToolhubTheme GetActiveTheme();
	static int FindThemeIndexById(const tString& asId);
	static eToolhubTheme ParseThemeId(const tString& asId);

	static void ApplyThemeByIndex(cEngine* apEngine, cGuiSkin* apSkin, int alIndex);
	static void ApplyTheme(cEngine* apEngine, cGuiSkin* apSkin, eToolhubTheme aTheme);
	static void ApplyDarkTheme(cEngine* apEngine, cGuiSkin* apSkin);

	// Custom theme editor API (6 primary user-editable slots, auto-derives full palette)
	static void CopyThemeIndexToCustom(int alSourceIndex);
	static void CopyThemeToCustom(eToolhubTheme aSourceTheme);
	static void SetCustomSlotColor(eToolhubCustomSlot aSlot, const cColor& aColor);
	static cColor GetThemeSlotColorByIndex(int alIndex, eToolhubCustomSlot aSlot);
	static cColor GetThemeSlotColor(eToolhubTheme aTheme, eToolhubCustomSlot aSlot);
	static cColor GetCustomSlotColor(eToolhubCustomSlot aSlot);
	static const wchar_t* GetCustomSlotLabel(eToolhubCustomSlot aSlot);
	static const char* GetCustomSlotConfigKey(eToolhubCustomSlot aSlot);

	// User theme library & .ththeme Export / Import
	static void LoadUserThemesFromDir(const tWString& asDir);
	static bool ExportThemeToFile(const tWString& asFilePath, const tWString& asThemeName, int alSourceThemeIndex);
	static int ImportThemeFromFile(const tWString& asFilePath, const tWString& asUserThemesDir, tWString* apOutName = NULL);
	static int SaveNamedThemeToDir(const tWString& asUserThemesDir, const tWString& asThemeName, int alSourceThemeIndex);

	// Script editor font registry
	static int GetScriptFontCount();
	static const wchar_t* GetScriptFontLabel(int alIdx);
	static const char* GetScriptFontFile(int alIdx);
	static int FindScriptFontIndex(const tString& asFontFile);

	static cGuiGfxElement* LoadHiDpiIcon(cEngine* apEngine, const tString& asBaseName,
										 const cVector2f& avDisplaySize,
										 const cVector3f& avOffset=0);
};

#endif // HPL2_TOOLHUB_THEME_H
