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

#ifndef HPL_GUI_SKIN_H
#define HPL_GUI_SKIN_H

#include <map>

#include "gui/GuiTypes.h"

namespace hpl {

	class cGui;
	class cGuiGfxElement;
	class iFontData;
	class iGuiMaterial;

	//-------------------------------------
	
	class cGuiSkinFont
	{
	public:
		cGuiSkinFont(cGui *apGui);
		~cGuiSkinFont();

		iFontData* mpFont;
		cVector2f mvSize;
		cColor mColor;
		iGuiMaterial *mpMaterial;
	private:
		cGui *mpGui;
	};

	//-------------------------------------

	struct cGuiSkinThemeColors
	{
		cColor mBackdrop;
		cColor mHeaderBar;
		cColor mPanelSurface;
		cColor mCardSurface;
		cColor mInputWell;
		cColor mAccent;
		cColor mAccentBright;
		cColor mBorderSubtle;
		cColor mBorderStrong;
		cColor mTextPrimary;
		cColor mTextTitle;
		cColor mTextMuted;
		bool mbLightMode;

		cGuiSkinThemeColors()
			: mBackdrop     (0.071f, 0.078f, 0.094f, 1.0f)
			, mHeaderBar    (0.078f, 0.090f, 0.118f, 1.0f)
			, mPanelSurface (0.118f, 0.129f, 0.157f, 1.0f)
			, mCardSurface  (0.137f, 0.153f, 0.196f, 1.0f)
			, mInputWell    (0.078f, 0.090f, 0.118f, 1.0f)
			, mAccent       (0.231f, 0.510f, 0.965f, 1.0f)
			, mAccentBright (0.376f, 0.647f, 0.980f, 1.0f)
			, mBorderSubtle (0.180f, 0.204f, 0.259f, 1.0f)
			, mBorderStrong (0.239f, 0.271f, 0.345f, 1.0f)
			, mTextPrimary  (0.890f, 0.910f, 0.949f, 1.0f)
			, mTextTitle    (0.953f, 0.965f, 0.980f, 1.0f)
			, mTextMuted    (0.451f, 0.490f, 0.569f, 1.0f)
			, mbLightMode   (false)
		{}
	};

	//-------------------------------------

	class cGuiSkin
	{
	public:
		cGuiSkin(const tString & asName,cGui *apGui);
		~cGuiSkin();

		const tString& GetName(){ return msName;}

		bool LoadFromFile(const tWString &asFile);
		
        cGuiGfxElement* GetGfx(eGuiSkinGfx aType);
		cGuiSkinFont* GetFont(eGuiSkinFont aType);
		const cVector3f& GetAttribute(eGuiSkinAttribute aType);

		void SetGfx(eGuiSkinGfx aType, cGuiGfxElement* apGfx);
		void SetAttribute(eGuiSkinAttribute aType, const cVector3f& avVal);

		void SetModernDarkTheme(bool abX) { mbModernDarkTheme = abX; }
		bool IsModernDarkTheme() const { return mbModernDarkTheme; }

		void SetThemeColors(const cGuiSkinThemeColors& aColors) { mThemeColors = aColors; }
		const cGuiSkinThemeColors& GetThemeColors() const { return mThemeColors; }
	private:
					
		tString msName;
		cGui *mpGui;
		bool mbModernDarkTheme;
		cGuiSkinThemeColors mThemeColors;

		std::vector<cGuiGfxElement*> mvGfxElements;
		std::vector<cGuiSkinFont*> mvFonts;
		std::vector<cVector3f> mvAttributes;
	};

};
#endif // HPL_GUI_SKIN_H
