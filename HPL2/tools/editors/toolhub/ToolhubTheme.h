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

class cToolhubTheme
{
public:
	// Palette constants (2026 Obsidian Slate Dark Studio Theme)
	static const cColor kBackdrop;       // #121418 - Deep app backdrop
	static const cColor kHeaderBar;      // #14171E - Top studio tab bar
	static const cColor kPanelSurface;   // #1E2128 - Editor sidebars/toolbars
	static const cColor kCardSurface;    // #232732 - Floating windows & cards
	static const cColor kInputWell;      // #14171E - Textboxes, listboxes, tracks
	static const cColor kButtonUp;       // #2A303D - Default button surface
	static const cColor kButtonDown;     // #2563EB - Active/pressed cobalt accent
	static const cColor kAccent;         // #3B82F6 - Primary cobalt blue accent
	static const cColor kAccentBright;   // #60A5FA - Caret / highlight accent
	static const cColor kAccentWarm;     // #F5A623 - Camera orbit mode indicator
	static const cColor kBorderSubtle;   // #2E3442 - 1px hairline dividers
	static const cColor kBorderStrong;   // #3D4558 - Window & button borders
	static const cColor kTextPrimary;    // #E3E8F2 - Crisp soft-white text
	static const cColor kTextTitle;      // #F3F6FA - Bright header/title text
	static const cColor kTextMuted;      // #737D91 - Disabled/secondary text
	static const cColor kViewportBG;     // #1A1D24 - Neutral dark 3D studio BG

	static void ApplyDarkTheme(cEngine* apEngine, cGuiSkin* apSkin);
	static cGuiGfxElement* LoadHiDpiIcon(cEngine* apEngine, const tString& asBaseName,
										 const cVector2f& avDisplaySize,
										 const cVector3f& avOffset=0);
};

#endif // HPL2_TOOLHUB_THEME_H
