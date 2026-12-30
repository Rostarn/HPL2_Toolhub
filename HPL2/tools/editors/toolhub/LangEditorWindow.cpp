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

#include "LangEditorWindow.h"
#include "ToolhubTheme.h"

#include "../common/EditorWorld.h"
#include "../common/EntityWrapper.h"
#include "../common/EditorVar.h"

#include "impl/tinyXML/tinyxml.h"

#if USE_SDL2
#include "SDL2/SDL.h"
#endif

#include <algorithm>
#include <cctype>
#include <cstdio>

namespace
{
	static const float kToolbarH = 38.0f;
	static const float kStatusBarH = 26.0f;
	static const float kSliderW = 14.0f;
	static const int   kMaxUndo = 80;

	static const char* gsPresetCategories[] = {
		"CustomStoryMain",
		"Journal",
		"Inventory",
		"Levels",
		"Messages",
		"Sign",
		"Examine",
		"Hints",
		"DeathHint",
		"Ending"
	};
	static const int glPresetCategoryCount = (int)(sizeof(gsPresetCategories) / sizeof(gsPresetCategories[0]));

	static const wchar_t* gsNewEntryTypes[] = {
		L"Note (Title + Body -> Journal)",
		L"Diary Entry (Title + Body -> Journal)",
		L"Inventory Item / Key (Name + Desc -> Inventory)",
		L"Quest / Memento (Journal)",
		L"Level Door Name (Levels)",
		L"Message / Sign / Custom (Current Category)"
	};
	static const int glNewEntryTypeCount = (int)(sizeof(gsNewEntryTypes) / sizeof(gsNewEntryTypes[0]));

	static const wchar_t* gsDetFilters[] = {
		L"All Detected",
		L"Missing / Unset Only",
		L"Notes & Diaries",
		L"Items & Keys",
		L"Doors & Areas",
		L"Script Calls (.hps)"
	};
	static const int glDetFilterCount = (int)(sizeof(gsDetFilters) / sizeof(gsDetFilters[0]));

	static tString ToLowerAscii(const tString& s)
	{
		tString out = s;
		for(size_t i = 0; i < out.size(); ++i)
			out[i] = (char)std::tolower((unsigned char)out[i]);
		return out;
	}

	static tString TrimAscii(const tString& s)
	{
		size_t a = 0;
		while(a < s.size() && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n'))
			++a;
		size_t b = s.size();
		while(b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n'))
			--b;
		return s.substr(a, b - a);
	}

	static tString SanitizeEntryId(const tString& asRaw)
	{
		tString out;
		for(size_t i = 0; i < asRaw.size(); ++i)
		{
			unsigned char c = (unsigned char)asRaw[i];
			if(std::isalnum(c) || c == '_' || c == '-')
				out.push_back((char)c);
			else if(c == ' ')
				out.push_back('_');
		}
		return out;
	}

	static tString EscapeXmlAttr(const tString& asRaw)
	{
		tString out;
		out.reserve(asRaw.size() + 8);
		for(size_t i = 0; i < asRaw.size(); ++i)
		{
			switch(asRaw[i])
			{
			case '&': out += "&amp;"; break;
			case '<': out += "&lt;"; break;
			case '>': out += "&gt;"; break;
			case '"': out += "&quot;"; break;
			default:  out.push_back(asRaw[i]); break;
			}
		}
		return out;
	}

	static bool StartsWith(const tString& s, const tString& pfx)
	{
		return s.size() >= pfx.size() && s.compare(0, pfx.size(), pfx) == 0;
	}

	static bool EndsWith(const tString& s, const tString& sfx)
	{
		return s.size() >= sfx.size() && s.compare(s.size() - sfx.size(), sfx.size(), sfx) == 0;
	}

	static bool IsWordChar(char c)
	{
		unsigned char u = (unsigned char)c;
		return std::isalnum(u) != 0 || c == '_';
	}

	static tString GetUserVarValue(iEntityWrapperUserDefinedEntity* apUE, const tWString& asVarName, bool& abExists)
	{
		abExists = false;
		if(apUE == NULL) return "";
		cEditorVarInstance* pVar = apUE->GetVar(asVarName);
		if(pVar == NULL) return "";
		abExists = true;
		return TrimAscii(cString::To8Char(pVar->GetValue()));
	}

	static bool LooksLikeCustomPickupItem(const tString& asNameLow)
	{
		static const char* kHints[] = {
			"key", "puzzle", "orb", "rod", "lever", "cog", "wheel", "jar",
			"container", "drill", "hammer", "chipper", "needle", "hollow",
			"chemical", "acid", "blood", "glass", "stone", "piece", "part",
			"crank", "handle", "valve", "fuse", "pipe", "relic", "artifact"
		};
		for(size_t i = 0; i < sizeof(kHints) / sizeof(kHints[0]); ++i)
		{
			if(asNameLow.find(kHints[i]) != tString::npos)
				return true;
		}
		return false;
	}

	static tWString Utf8ToWString(const tString& asUtf8)
	{
		tWString out;
		out.reserve(asUtf8.size());
		size_t i = 0;
		const size_t n = asUtf8.size();
		while(i < n)
		{
			unsigned char c = (unsigned char)asUtf8[i];
			if(c < 0x80)
			{
				out.push_back((wchar_t)c);
				++i;
			}
			else if((c & 0xE0) == 0xC0 && i + 1 < n && ((unsigned char)asUtf8[i + 1] & 0xC0) == 0x80)
			{
				unsigned int cp = ((unsigned int)(c & 0x1F) << 6) | (unsigned int)((unsigned char)asUtf8[i + 1] & 0x3F);
				out.push_back((wchar_t)cp);
				i += 2;
			}
			else if((c & 0xF0) == 0xE0 && i + 2 < n &&
					((unsigned char)asUtf8[i + 1] & 0xC0) == 0x80 &&
					((unsigned char)asUtf8[i + 2] & 0xC0) == 0x80)
			{
				unsigned int cp = ((unsigned int)(c & 0x0F) << 12) |
								  ((unsigned int)((unsigned char)asUtf8[i + 1] & 0x3F) << 6) |
								  (unsigned int)((unsigned char)asUtf8[i + 2] & 0x3F);
				out.push_back((wchar_t)cp);
				i += 3;
			}
			else
			{
				// Fallback for stray single byte (never crash via mbstowcs)
				out.push_back((wchar_t)c);
				++i;
			}
		}
		return out;
	}

	static tString WStringToUtf8(const tWString& asWide)
	{
		tString out;
		out.reserve(asWide.size());
		for(size_t i = 0; i < asWide.size(); ++i)
		{
			unsigned int cp = (unsigned int)asWide[i];
			if(cp < 0x80)
			{
				out.push_back((char)cp);
			}
			else if(cp < 0x800)
			{
				out.push_back((char)(0xC0 | ((cp >> 6) & 0x1F)));
				out.push_back((char)(0x80 | (cp & 0x3F)));
			}
			else if(cp < 0x10000)
			{
				out.push_back((char)(0xE0 | ((cp >> 12) & 0x0F)));
				out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
				out.push_back((char)(0x80 | (cp & 0x3F)));
			}
		}
		return out;
	}

	static int PrevUtf8Col(const tString& s, int col)
	{
		if(col <= 0) return 0;
		if(col > (int)s.size()) col = (int)s.size();
		--col;
		while(col > 0 && (((unsigned char)s[col]) & 0xC0) == 0x80)
			--col;
		return col;
	}

	static int NextUtf8Col(const tString& s, int col)
	{
		int n = (int)s.size();
		if(col < 0) return 0;
		if(col >= n) return n;
		++col;
		while(col < n && (((unsigned char)s[col]) & 0xC0) == 0x80)
			++col;
		return col;
	}

	// Extract string arguments of a call like FuncName("arg1", "arg2", ...) preserving comma-separated parameter positions
	static void ExtractScriptCallStringArgs(const tString& asCode, const tString& asFuncName, std::vector< std::vector<tString> >& avOutCalls)
	{
		size_t lPos = 0;
		while((lPos = asCode.find(asFuncName, lPos)) != tString::npos)
		{
			bool bLeftOk = (lPos == 0) || !IsWordChar(asCode[lPos - 1]);
			size_t lAfter = lPos + asFuncName.size();
			if(!bLeftOk)
			{
				lPos = lAfter;
				continue;
			}
			while(lAfter < asCode.size() && (asCode[lAfter] == ' ' || asCode[lAfter] == '\t'))
				++lAfter;
			if(lAfter >= asCode.size() || asCode[lAfter] != '(')
			{
				lPos = lAfter;
				continue;
			}

			// Skip if inside a // line comment
			size_t lLineStart = asCode.rfind('\n', lPos);
			lLineStart = (lLineStart == tString::npos) ? 0 : (lLineStart + 1);
			size_t lComment = asCode.find("//", lLineStart);
			if(lComment != tString::npos && lComment < lPos)
			{
				lPos = lAfter;
				continue;
			}

			// Parse comma-separated slots until matching ')'
			size_t p = lAfter + 1;
			std::vector<tString> vArgs;
			tString sCurArg;
			bool bCurHasStr = false;
			int lDepth = 1;
			while(p < asCode.size() && lDepth > 0)
			{
				char ch = asCode[p];
				if(ch == '"')
				{
					++p;
					tString sLit;
					while(p < asCode.size() && asCode[p] != '"')
					{
						if(asCode[p] == '\\' && p + 1 < asCode.size())
						{
							++p;
							sLit.push_back(asCode[p]);
						}
						else
						{
							sLit.push_back(asCode[p]);
						}
						++p;
					}
					if(p < asCode.size()) ++p;
					if(lDepth == 1 && !bCurHasStr)
					{
						sCurArg = sLit;
						bCurHasStr = true;
					}
					continue;
				}
				else if(ch == ',' && lDepth == 1)
				{
					vArgs.push_back(bCurHasStr ? sCurArg : "");
					sCurArg.clear();
					bCurHasStr = false;
				}
				else if(ch == '(') ++lDepth;
				else if(ch == ')')
				{
					--lDepth;
					if(lDepth == 0)
					{
						vArgs.push_back(bCurHasStr ? sCurArg : "");
						++p;
						break;
					}
				}
				++p;
			}
			if(!vArgs.empty())
				avOutCalls.push_back(vArgs);
			lPos = p;
		}
	}

	static const char* GetDetectedKindTag(cLangDetectedElement::eKind aKind)
	{
		switch(aKind)
		{
		case cLangDetectedElement::eKind_Note:            return "Note";
		case cLangDetectedElement::eKind_Diary:           return "Diary";
		case cLangDetectedElement::eKind_Item:            return "Item";
		case cLangDetectedElement::eKind_LevelDoor:       return "Door";
		case cLangDetectedElement::eKind_DoorLocked:      return "Locked";
		case cLangDetectedElement::eKind_Examine:         return "Examine";
		case cLangDetectedElement::eKind_Sign:            return "Sign";
		case cLangDetectedElement::eKind_EmotionStone:    return "Stone";
		case cLangDetectedElement::eKind_Quest:           return "Quest";
		case cLangDetectedElement::eKind_ScriptMessage:   return "Msg";
		case cLangDetectedElement::eKind_ScriptHint:      return "Hint";
		case cLangDetectedElement::eKind_ScriptDeathHint: return "Death";
		default:                                          return "Entry";
		}
	}

	static bool ReadWholeFile8(const tWString& asPath, tString& asOut)
	{
		FILE* pF = cPlatform::OpenFile(asPath, _W("rb"));
		if(pF == NULL) return false;
		fseek(pF, 0, SEEK_END);
		long lLen = ftell(pF);
		fseek(pF, 0, SEEK_SET);
		if(lLen < 0) lLen = 0;
		asOut.resize((size_t)lLen);
		if(lLen > 0)
		{
			size_t lRead = fread(&asOut[0], 1, (size_t)lLen, pF);
			asOut.resize(lRead);
		}
		fclose(pF);
		return true;
	}
}

//--------------------------------------------------------------------
// Constructor / Destructor
//--------------------------------------------------------------------

cLangEditorWindow::cLangEditorWindow(iEditorBase* apEditor)
	: iEditorWindow(apEditor, "Lang Editor")
{
	mbModified = false;
	mbUpdatingInputs = false;
	mbRawXmlMode = false;
	mfRawSwitchAnim = 0.0f;
	mlPendingConfirmAction = 0;
	mlSelectedCat = -1;
	mlSelectedDisplayIdx = -1;

	mvLines.push_back("");
	mfLastWrapWidth = 0.0f;
	mlCursorLine = 0;
	mlCursorCol = 0;
	mlSelAnchorLine = 0;
	mlSelAnchorCol = 0;
	mbHasSelection = false;
	mbDraggingSelection = false;
	mlScrollVisLine = 0;
	mfCaretBlinkTimer = 0.0f;
	mbCaretVisible = true;

	mpEditorFont = NULL;
	mpCodeFont = NULL;
	mpWhiteGfx = NULL;
	mfFontSize = 14.0f;

	mpToolbarFrame = NULL;
	mpToolbarDivider = NULL;
	mpBtnNew = NULL;
	mpBtnOpen = NULL;
	mpBtnSave = NULL;
	mpBtnSaveAs = NULL;
	mpBtnScanMap = NULL;
	mpBtnAddAllMissing = NULL;
	mpToolbarSep = NULL;
	mpRawSwitchFrame = NULL;
	mpLblFilePath = NULL;

	mpRawHeaderBar = NULL;
	mpLblRawHeader = NULL;
	mpLblRawHint = NULL;
	mpBtnFormatXml = NULL;

	mpLeftPanel = NULL;
	mpLblCatsHeader = NULL;
	mpLeftDiv1 = NULL;
	mpLstCategories = NULL;
	mpBtnAddCat = NULL;
	mpBtnDelCat = NULL;
	mpLblEntriesHeader = NULL;
	mpLeftDiv2 = NULL;
	mpTxtEntrySearch = NULL;
	mpLstEntries = NULL;
	mpBtnAddEntry = NULL;
	mpBtnDupEntry = NULL;
	mpBtnDelEntry = NULL;

	mpCenterPanel = NULL;
	mpLblEditorHeader = NULL;
	mpLblEditorHint = NULL;
	mpCenterDiv = NULL;
	mpLblEntryKey = NULL;
	mpTxtEntryKey = NULL;
	mpLblTitleField = NULL;
	mpTxtTitleField = NULL;
	mpBtnPasteClean = NULL;
	mpBtnPageBreak = NULL;
	mpBtnVoiceTag = NULL;
	mpBtnCleanText = NULL;
	mpTextCanvas = NULL;
	mpVSlider = NULL;
	mpXmlPreviewFrame = NULL;
	mpLblXmlPreviewTitle = NULL;
	mpLblXmlPreviewBody = NULL;

	mpRightPanel = NULL;
	mpLblMapHeader = NULL;
	mpLblMapCount = NULL;
	mpRightDiv = NULL;
	mpCmbDetFilter = NULL;
	mpLstDetected = NULL;
	mpLblDetHint = NULL;
	mpBtnActivateDet = NULL;
	mpBtnLocateDet = NULL;
	mpBtnAddMissingRight = NULL;

	mpStatusBar = NULL;
	mpStatusDivider = NULL;
	mpLblStatus = NULL;
	mpLblStats = NULL;

	mpWinAddEntry = NULL;
	mpCmbNewEntryType = NULL;
	mpTxtNewEntryId = NULL;
	mpTxtNewEntryTitle = NULL;
	mpBtnNewEntryCreate = NULL;
	mpBtnNewEntryCancel = NULL;
	mbPendingCloseAddEntry = false;

	mpWinAddCat = NULL;
	mpCmbNewCatPreset = NULL;
	mpTxtNewCatName = NULL;
	mpBtnNewCatCreate = NULL;
	mpBtnNewCatCancel = NULL;
	mbPendingCloseAddCat = false;

	msRawResourcesXml = "<RESOURCES></RESOURCES>";
}

cLangEditorWindow::~cLangEditorWindow()
{
	CloseAddEntryDialog();
	CloseAddCategoryDialog();
	if(mpWhiteGfx && mpSet && mpSet->GetGui())
	{
		mpSet->GetGui()->DestroyGfx(mpWhiteGfx);
		mpWhiteGfx = NULL;
	}
}

//--------------------------------------------------------------------
// Text Conversion (Zero-[br] Magic + Amnesia Font Safety)
//--------------------------------------------------------------------

tString cLangEditorWindow::SanitizeForAmnesia(const tString& asRaw)
{
	tString out;
	out.reserve(asRaw.size() + 16);

	for(size_t i = 0; i < asRaw.size(); ++i)
	{
		unsigned char c = (unsigned char)asRaw[i];
		if(c == '\r')
			continue;
		if(c == '\t')
		{
			out += "    ";
			continue;
		}
		// UTF-8 3-byte typography characters (Word, Docs, Discord) -> Amnesia-safe ASCII
		if(c == 0xE2 && i + 2 < asRaw.size())
		{
			unsigned char c1 = (unsigned char)asRaw[i + 1];
			unsigned char c2 = (unsigned char)asRaw[i + 2];
			if(c1 == 0x80)
			{
				if(c2 == 0x98 || c2 == 0x99 || c2 == 0x9A || c2 == 0x9B) // curly single quotes
				{
					out.push_back('\'');
					i += 2;
					continue;
				}
				if(c2 == 0x9C || c2 == 0x9D || c2 == 0x9E || c2 == 0x9F) // curly double quotes
				{
					out.push_back('"');
					i += 2;
					continue;
				}
				if(c2 == 0x93 || c2 == 0x94 || c2 == 0x95) // en-dash, em-dash
				{
					out += "--";
					i += 2;
					continue;
				}
				if(c2 == 0xA6) // horizontal ellipsis
				{
					out += "...";
					i += 2;
					continue;
				}
				if(c2 == 0xA2) // bullet
				{
					out += "- ";
					i += 2;
					continue;
				}
			}
		}
		// Non-breaking space (UTF-8 C2 A0) -> normal space
		if(c == 0xC2 && i + 1 < asRaw.size() && (unsigned char)asRaw[i + 1] == 0xA0)
		{
			out.push_back(' ');
			++i;
			continue;
		}
		// Keep valid 2-byte UTF-8 Latin-1 (C2/C3 xx) since HPL2 LanguageFile decodes 2-byte UTF-8
		if((c == 0xC2 || c == 0xC3) && i + 1 < asRaw.size())
		{
			out.push_back((char)c);
			out.push_back(asRaw[i + 1]);
			++i;
			continue;
		}
		// Skip unsupported multi-byte UTF-8 sequences cleanly
		if(c >= 0x80)
		{
			continue;
		}
		if(c == '\n' || c >= 32)
		{
			out.push_back((char)c);
		}
	}
	return out;
}

tString cLangEditorWindow::PlainToLangXmlText(const tString& asPlain)
{
	tString sClean = SanitizeForAmnesia(asPlain);

	// Split into logical lines so standalone [new_page] dividers serialize cleanly
	std::vector<tString> vLines;
	size_t lStart = 0;
	while(true)
	{
		size_t lNl = sClean.find('\n', lStart);
		if(lNl == tString::npos)
		{
			vLines.push_back(sClean.substr(lStart));
			break;
		}
		vLines.push_back(sClean.substr(lStart, lNl - lStart));
		lStart = lNl + 1;
	}

	tString out;
	out.reserve(sClean.size() + 32);

	for(size_t i = 0; i < vLines.size(); ++i)
	{
		tString sTrim = TrimAscii(vLines[i]);
		if(ToLowerAscii(sTrim) == "[new_page]")
		{
			out += "[new_page]";
			continue;
		}

		// Add [br] between consecutive normal lines (not right after [new_page])
		if(i > 0 && ToLowerAscii(TrimAscii(vLines[i - 1])) != "[new_page]")
		{
			out += "[br]";
		}

		// XML-escape text content
		for(size_t k = 0; k < vLines[i].size(); ++k)
		{
			char ch = vLines[i][k];
			switch(ch)
			{
			case '&': out += "&amp;"; break;
			case '<': out += "&lt;"; break;
			case '>': out += "&gt;"; break;
			default:  out.push_back(ch); break;
			}
		}
	}
	return out;
}

tString cLangEditorWindow::LangXmlTextToPlain(const tString& asXmlText)
{
	tString out;
	out.reserve(asXmlText.size() + 16);

	for(size_t i = 0; i < asXmlText.size(); ++i)
	{
		if(asXmlText[i] == '[')
		{
			size_t lEnd = asXmlText.find(']', i + 1);
			if(lEnd != tString::npos && (lEnd - i) <= 20)
			{
				tString sTag = ToLowerAscii(asXmlText.substr(i + 1, lEnd - i - 1));
				if(sTag == "br")
				{
					out.push_back('\n');
					i = lEnd;
					continue;
				}
				if(sTag == "new_page")
				{
					if(!out.empty() && out[out.size() - 1] != '\n')
						out.push_back('\n');
					out += "[new_page]";
					if(lEnd + 1 < asXmlText.size())
						out.push_back('\n');
					i = lEnd;
					continue;
				}
			}
		}
		if(asXmlText[i] != '\r')
			out.push_back(asXmlText[i]);
	}
	return out;
}

//--------------------------------------------------------------------
// Initialization & UI Creation
//--------------------------------------------------------------------

void cLangEditorWindow::OnInit()
{
	msLastLangDir = mpEditor->GetWorkingDir() + _W("custom_stories/");
	if(!cPlatform::FolderExists(msLastLangDir))
		msLastLangDir = mpEditor->GetWorkingDir();

	if(mpSet && mpSet->GetSkin())
	{
		cGuiSkinFont* pSkinFont = mpSet->GetSkin()->GetFont(eGuiSkinFont_Default);
		if(pSkinFont) mpEditorFont = pSkinFont->mpFont;
	}
	if(mpEditorFont == NULL && mpEditor && mpEditor->GetEngine())
	{
		mpEditorFont = mpEditor->GetEngine()->GetResources()->GetFontManager()->CreateFontData("inter_ui_regular.fnt");
	}
	if(mpEditor && mpEditor->GetEngine())
	{
		mpCodeFont = mpEditor->GetEngine()->GetResources()->GetFontManager()->CreateFontData("code_mono.fnt");
	}
	if(mpCodeFont == NULL)
		mpCodeFont = mpEditorFont;
	if(mpSet && mpSet->GetGui())
	{
		mpWhiteGfx = mpSet->GetGui()->CreateGfxFilledRect(cColor(1, 1, 1, 1), eGuiMaterial_Alpha);
	}
}

void cLangEditorWindow::OnInitLayout()
{
	cVector2f vScreen = mpSet->GetVirtualSize();
	float fTopOffset = mpEditor->GetTopOffset();

	mpBGFrame->SetPosition(cVector3f(0, fTopOffset, 0.05f));
	mpBGFrame->SetSize(cVector2f(vScreen.x, vScreen.y - fTopOffset));
	mpBGFrame->SetDrawBackground(true);
	mpBGFrame->SetDrawFrame(false);

	cEngine* pEng = mpEditor->GetEngine();
	auto SetBtnIcon = [pEng](cWidgetButton* apBtn, const char* asIconName)
	{
		if(apBtn == NULL) return;
		if(cGuiGfxElement* pGfx = cToolhubTheme::LoadHiDpiIcon(pEng, asIconName, cVector2f(14.0f, 14.0f)))
			apBtn->SetImage(pGfx, false);
	};

	// ================================================================
	// Top Toolbar
	// ================================================================
	mpToolbarFrame = mpSet->CreateWidgetFrame(cVector3f(0, 0, 2.0f), cVector2f(100, kToolbarH), false, mpBGFrame);
	mpToolbarFrame->SetDrawBackground(true);

	mpToolbarDivider = mpSet->CreateWidgetFrame(cVector3f(0, kToolbarH - 1.0f, 3.0f), cVector2f(100, 1.0f), false, mpToolbarFrame);
	mpToolbarDivider->SetDrawBackground(true);

	float fX = 10.0f;
	const float fBtnY = 7.0f;
	const float fBtnH = 24.0f;

	mpBtnNew = mpSet->CreateWidgetButton(cVector3f(fX, fBtnY, 1.0f), cVector2f(68.0f, fBtnH), _W("New"), mpToolbarFrame);
	SetBtnIcon(mpBtnNew, "ui_file_new");
	mpBtnNew->SetToolTip(_W("Start a fresh extra_english.lang template"));
	mpBtnNew->SetToolTipEnabled(true);
	mpBtnNew->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnNew_Pressed));
	fX += 74.0f;

	mpBtnOpen = mpSet->CreateWidgetButton(cVector3f(fX, fBtnY, 1.0f), cVector2f(80.0f, fBtnH), _W("Open..."), mpToolbarFrame);
	SetBtnIcon(mpBtnOpen, "ui_open");
	mpBtnOpen->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnOpen_Pressed));
	fX += 86.0f;

	mpBtnSave = mpSet->CreateWidgetButton(cVector3f(fX, fBtnY, 1.0f), cVector2f(72.0f, fBtnH), _W("Save"), mpToolbarFrame);
	SetBtnIcon(mpBtnSave, "ui_save");
	mpBtnSave->SetToolTip(_W("Save .lang file with automatic [br] & XML escaping (Ctrl+S)"));
	mpBtnSave->SetToolTipEnabled(true);
	mpBtnSave->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnSave_Pressed));
	fX += 78.0f;

	mpBtnSaveAs = mpSet->CreateWidgetButton(cVector3f(fX, fBtnY, 1.0f), cVector2f(86.0f, fBtnH), _W("Save As"), mpToolbarFrame);
	SetBtnIcon(mpBtnSaveAs, "ui_save_as");
	mpBtnSaveAs->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnSaveAs_Pressed));
	fX += 94.0f;

	mpBtnScanMap = mpSet->CreateWidgetButton(cVector3f(fX, fBtnY, 1.0f), cVector2f(122.0f, fBtnH), _W("Scan Map & .hps"), mpToolbarFrame);
	SetBtnIcon(mpBtnScanMap, "ui_sync");
	mpBtnScanMap->SetToolTip(_W("Detect notes, diaries, keys, doors, areas & script messages from the open Level Editor map"));
	mpBtnScanMap->SetToolTipEnabled(true);
	mpBtnScanMap->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnScanMap_Pressed));
	fX += 128.0f;

	mpBtnAddAllMissing = mpSet->CreateWidgetButton(cVector3f(fX, fBtnY, 1.0f), cVector2f(128.0f, fBtnH), _W("Add All Missing"), mpToolbarFrame);
	SetBtnIcon(mpBtnAddAllMissing, "ui_check");
	mpBtnAddAllMissing->SetToolTip(_W("Automatically create all missing .lang entries detected from your map & script"));
	mpBtnAddAllMissing->SetToolTipEnabled(true);
	mpBtnAddAllMissing->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnAddAllMissing_Pressed));
	fX += 136.0f;

	// Visual hairline divider + Custom Pill Toggle Switch (Visual <-> Raw XML)
	mpToolbarSep = mpSet->CreateWidgetFrame(cVector3f(fX, fBtnY + 2.0f, 1.0f), cVector2f(1.0f, fBtnH - 4.0f), false, mpToolbarFrame);
	mpToolbarSep->SetDrawBackground(true);
	fX += 9.0f;

	mpRawSwitchFrame = mpSet->CreateWidgetFrame(cVector3f(fX, fBtnY, 1.0f), cVector2f(162.0f, fBtnH), false, mpToolbarFrame);
	mpRawSwitchFrame->SetDrawBackground(false);
	mpRawSwitchFrame->SetToolTip(_W("Switch between Visual Entry Editor and Raw .lang XML source"));
	mpRawSwitchFrame->SetToolTipEnabled(true);
	mpRawSwitchFrame->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(RawSwitch_OnDraw));
	mpRawSwitchFrame->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(RawSwitch_MouseDown));

	mpLblFilePath = mpSet->CreateWidgetLabel(cVector3f(0, 11.0f, 1.0f), cVector2f(220.0f, 18.0f), _W("extra_english.lang"), mpToolbarFrame);
	mpLblFilePath->SetTextAlign(eFontAlign_Right);

	// Raw XML Mode Header Strip (hidden in Visual Mode)
	mpRawHeaderBar = mpSet->CreateWidgetFrame(cVector3f(10.0f, kToolbarH + 10.0f, 2.0f), cVector2f(400.0f, 30.0f), true, mpBGFrame);
	mpRawHeaderBar->SetDrawBackground(true);
	mpRawHeaderBar->SetVisible(false);
	mpRawHeaderBar->SetEnabled(false);

	mpLblRawHeader = mpSet->CreateWidgetLabel(cVector3f(10.0f, 7.0f, 1.0f), cVector2f(180.0f, 16.0f), _W("RAW .LANG XML SOURCE"), mpRawHeaderBar);
	mpLblRawHeader->SetDefaultFontSize(cVector2f(12.5f, 12.5f));

	mpLblRawHint = mpSet->CreateWidgetLabel(cVector3f(196.0f, 7.0f, 1.0f), cVector2f(420.0f, 16.0f), _W("Edit raw XML directly - flip the switch back to Visual at any time"), mpRawHeaderBar);
	mpLblRawHint->SetDefaultFontSize(cVector2f(11.5f, 11.5f));

	mpBtnFormatXml = mpSet->CreateWidgetButton(cVector3f(0, 3.0f, 1.0f), cVector2f(104.0f, 24.0f), _W("Format XML"), mpRawHeaderBar);
	SetBtnIcon(mpBtnFormatXml, "ui_wand");
	mpBtnFormatXml->SetToolTip(_W("Validate and cleanly re-indent the .lang XML"));
	mpBtnFormatXml->SetToolTipEnabled(true);
	mpBtnFormatXml->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnFormatXml_Pressed));

	// ================================================================
	// Left Panel: Categories & Entries
	// ================================================================
	mpLeftPanel = mpSet->CreateWidgetFrame(cVector3f(0, 0, 1.0f), cVector2f(260, 400), true, mpBGFrame);
	mpLeftPanel->SetDrawBackground(true);

	mpLblCatsHeader = mpSet->CreateWidgetLabel(cVector3f(10.0f, 10.0f, 1.0f), cVector2f(200.0f, 16.0f), _W("CATEGORIES"), mpLeftPanel);
	mpLblCatsHeader->SetDefaultFontSize(cVector2f(12.5f, 12.5f));

	mpLeftDiv1 = mpSet->CreateWidgetFrame(cVector3f(10.0f, 30.0f, 1.0f), cVector2f(220, 1.0f), false, mpLeftPanel);
	mpLeftDiv1->SetDrawBackground(true);

	mpLstCategories = mpSet->CreateWidgetListBox(cVector3f(10.0f, 38.0f, 1.0f), cVector2f(220, 140), mpLeftPanel);
	mpLstCategories->SetBackgroundZ(0.001f);
	mpLstCategories->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(CategoryList_SelectionChange));

	mpBtnAddCat = mpSet->CreateWidgetButton(cVector3f(10.0f, 0, 1.0f), cVector2f(110, 24), _W("Category"), mpLeftPanel);
	SetBtnIcon(mpBtnAddCat, "ui_folder_plus");
	mpBtnAddCat->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnAddCat_Pressed));

	mpBtnDelCat = mpSet->CreateWidgetButton(cVector3f(0, 0, 1.0f), cVector2f(80, 24), _W("Delete"), mpLeftPanel);
	SetBtnIcon(mpBtnDelCat, "ui_trash");
	mpBtnDelCat->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnDelCat_Pressed));

	mpLblEntriesHeader = mpSet->CreateWidgetLabel(cVector3f(10.0f, 0, 1.0f), cVector2f(200.0f, 16.0f), _W("ENTRIES"), mpLeftPanel);
	mpLblEntriesHeader->SetDefaultFontSize(cVector2f(12.5f, 12.5f));

	mpLeftDiv2 = mpSet->CreateWidgetFrame(cVector3f(10.0f, 0, 1.0f), cVector2f(220, 1.0f), false, mpLeftPanel);
	mpLeftDiv2->SetDrawBackground(true);

	mpTxtEntrySearch = mpSet->CreateWidgetTextBox(cVector3f(10.0f, 0, 1.0f), cVector2f(220, 22), _W(""), mpLeftPanel);
	mpTxtEntrySearch->SetCallbackOnLostFocus(false);
	mpTxtEntrySearch->SetToolTip(_W("Filter entries in this category"));
	mpTxtEntrySearch->SetToolTipEnabled(true);
	mpTxtEntrySearch->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(EntrySearch_Changed));

	mpLstEntries = mpSet->CreateWidgetListBox(cVector3f(10.0f, 0, 1.0f), cVector2f(220, 180), mpLeftPanel);
	mpLstEntries->SetBackgroundZ(0.001f);
	mpLstEntries->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(EntryList_SelectionChange));

	mpBtnAddEntry = mpSet->CreateWidgetButton(cVector3f(10.0f, 0, 1.0f), cVector2f(84, 24), _W("Add"), mpLeftPanel);
	SetBtnIcon(mpBtnAddEntry, "ui_file_new");
	mpBtnAddEntry->SetToolTip(_W("Add a Note, Diary, Item, Quest, Door, or custom entry"));
	mpBtnAddEntry->SetToolTipEnabled(true);
	mpBtnAddEntry->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnAddEntry_Pressed));

	mpBtnDupEntry = mpSet->CreateWidgetButton(cVector3f(0, 0, 1.0f), cVector2f(76, 24), _W("Copy"), mpLeftPanel);
	SetBtnIcon(mpBtnDupEntry, "ui_copy");
	mpBtnDupEntry->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnDupEntry_Pressed));

	mpBtnDelEntry = mpSet->CreateWidgetButton(cVector3f(0, 0, 1.0f), cVector2f(76, 24), _W("Delete"), mpLeftPanel);
	SetBtnIcon(mpBtnDelEntry, "ui_trash");
	mpBtnDelEntry->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnDelEntry_Pressed));

	// ================================================================
	// Center Panel: Zero-[br] Visual Plain-Text Editor
	// ================================================================
	mpCenterPanel = mpSet->CreateWidgetFrame(cVector3f(0, 0, 1.0f), cVector2f(500, 400), true, mpBGFrame);
	mpCenterPanel->SetDrawBackground(true);

	mpLblEditorHeader = mpSet->CreateWidgetLabel(cVector3f(12.0f, 10.0f, 1.0f), cVector2f(240.0f, 16.0f), _W("VISUAL ENTRY EDITOR"), mpCenterPanel);
	mpLblEditorHeader->SetDefaultFontSize(cVector2f(12.5f, 12.5f));

	mpLblEditorHint = mpSet->CreateWidgetLabel(cVector3f(0, 10.0f, 1.0f), cVector2f(300.0f, 16.0f), _W("Type or paste normal text - [br] is added automatically"), mpCenterPanel);
	mpLblEditorHint->SetTextAlign(eFontAlign_Right);
	mpLblEditorHint->SetDefaultFontSize(cVector2f(11.5f, 11.5f));

	mpCenterDiv = mpSet->CreateWidgetFrame(cVector3f(12.0f, 30.0f, 1.0f), cVector2f(460, 1.0f), false, mpCenterPanel);
	mpCenterDiv->SetDrawBackground(true);

	mpLblEntryKey = mpSet->CreateWidgetLabel(cVector3f(12.0f, 42.0f, 1.0f), cVector2f(88.0f, 16.0f), _W("Entry Name:"), mpCenterPanel);
	mpTxtEntryKey = mpSet->CreateWidgetTextBox(cVector3f(104.0f, 38.0f, 1.0f), cVector2f(360.0f, 22.0f), _W(""), mpCenterPanel);
	mpTxtEntryKey->SetCallbackOnLostFocus(false);
	mpTxtEntryKey->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(TitleOrName_Changed));

	mpLblTitleField = mpSet->CreateWidgetLabel(cVector3f(12.0f, 70.0f, 1.0f), cVector2f(88.0f, 16.0f), _W("Title / Name:"), mpCenterPanel);
	mpTxtTitleField = mpSet->CreateWidgetTextBox(cVector3f(104.0f, 66.0f, 1.0f), cVector2f(360.0f, 22.0f), _W(""), mpCenterPanel);
	mpTxtTitleField->SetCallbackOnLostFocus(false);
	mpTxtTitleField->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(TitleOrName_Changed));

	// Quick formatting bar above text canvas
	mpBtnPasteClean = mpSet->CreateWidgetButton(cVector3f(12.0f, 96.0f, 1.0f), cVector2f(118.0f, 24.0f), _W("Paste Text"), mpCenterPanel);
	SetBtnIcon(mpBtnPasteClean, "ui_insert");
	mpBtnPasteClean->SetToolTip(_W("Paste clipboard text and convert line breaks & smart quotes cleanly"));
	mpBtnPasteClean->SetToolTipEnabled(true);
	mpBtnPasteClean->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnPasteClean_Pressed));

	mpBtnPageBreak = mpSet->CreateWidgetButton(cVector3f(136.0f, 96.0f, 1.0f), cVector2f(114.0f, 24.0f), _W("Page Break"), mpCenterPanel);
	SetBtnIcon(mpBtnPageBreak, "ui_page_break");
	mpBtnPageBreak->SetToolTip(_W("Insert a [new_page] split for multi-page notes and diaries"));
	mpBtnPageBreak->SetToolTipEnabled(true);
	mpBtnPageBreak->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnPageBreak_Pressed));

	mpBtnVoiceTag = mpSet->CreateWidgetButton(cVector3f(256.0f, 96.0f, 1.0f), cVector2f(102.0f, 24.0f), _W("Voice Tag"), mpCenterPanel);
	SetBtnIcon(mpBtnVoiceTag, "ui_code");
	mpBtnVoiceTag->SetToolTip(_W("Insert a [voice file.ogg] tag for diary voiceovers"));
	mpBtnVoiceTag->SetToolTipEnabled(true);
	mpBtnVoiceTag->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnVoiceTag_Pressed));

	mpBtnCleanText = mpSet->CreateWidgetButton(cVector3f(364.0f, 96.0f, 1.0f), cVector2f(114.0f, 24.0f), _W("Clean Quotes"), mpCenterPanel);
	SetBtnIcon(mpBtnCleanText, "ui_wand");
	mpBtnCleanText->SetToolTip(_W("Convert smart quotes, em-dashes & ellipses into Amnesia-safe characters"));
	mpBtnCleanText->SetToolTipEnabled(true);
	mpBtnCleanText->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnCleanText_Pressed));

	// Custom word-wrapped plain-text / Raw XML editor canvas (owned by mpBGFrame so it smoothly expands in Raw XML mode)
	mpTextCanvas = mpSet->CreateWidgetFrame(cVector3f(12.0f, 126.0f, 2.0f), cVector2f(440.0f, 260.0f), true, mpBGFrame);
	mpTextCanvas->SetDrawBackground(true);
	mpTextCanvas->SetClipActive(true);
	mpTextCanvas->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(Canvas_OnDraw));
	mpTextCanvas->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(Canvas_MouseDown));
	mpTextCanvas->AddCallback(eGuiMessage_MouseMove, this, kGuiCallback(Canvas_MouseMove));
	mpTextCanvas->AddCallback(eGuiMessage_MouseUp, this, kGuiCallback(Canvas_MouseUp));
	mpTextCanvas->AddCallback(eGuiMessage_MouseDoubleClick, this, kGuiCallback(Canvas_MouseDoubleClick));
	mpTextCanvas->AddCallback(eGuiMessage_KeyPress, this, kGuiCallback(Canvas_KeyPress));

	mpVSlider = mpSet->CreateWidgetSlider(eWidgetSliderOrientation_Vertical, cVector3f(0, 126.0f, 2.5f), cVector2f(kSliderW, 260.0f), 10, mpBGFrame);
	mpVSlider->SetButtonValueAdd(2);
	mpVSlider->SetBarClickValueAdd(8);
	mpVSlider->AddCallback(eGuiMessage_SliderMove, this, kGuiCallback(VSlider_Move));

	// Live Generated XML Preview Strip
	mpXmlPreviewFrame = mpSet->CreateWidgetFrame(cVector3f(12.0f, 0, 1.0f), cVector2f(460.0f, 68.0f), true, mpCenterPanel);
	mpXmlPreviewFrame->SetDrawBackground(true);

	mpLblXmlPreviewTitle = mpSet->CreateWidgetLabel(cVector3f(8.0f, 5.0f, 1.0f), cVector2f(320.0f, 14.0f), _W("LIVE .LANG XML PREVIEW (AUTO-CONVERTED)"), mpXmlPreviewFrame);
	mpLblXmlPreviewTitle->SetDefaultFontSize(cVector2f(11.0f, 11.0f));

	mpLblXmlPreviewBody = mpSet->CreateWidgetLabel(cVector3f(8.0f, 22.0f, 1.0f), cVector2f(440.0f, 42.0f), _W(""), mpXmlPreviewFrame);
	mpLblXmlPreviewBody->SetWordWrap(true);
	mpLblXmlPreviewBody->SetDefaultFontSize(cVector2f(11.5f, 11.5f));

	// ================================================================
	// Right Panel: Live Map & Script Auto-Detector
	// ================================================================
	mpRightPanel = mpSet->CreateWidgetFrame(cVector3f(0, 0, 1.0f), cVector2f(280, 400), true, mpBGFrame);
	mpRightPanel->SetDrawBackground(true);

	mpLblMapHeader = mpSet->CreateWidgetLabel(cVector3f(10.0f, 10.0f, 1.0f), cVector2f(160.0f, 16.0f), _W("MAP ELEMENTS"), mpRightPanel);
	mpLblMapHeader->SetDefaultFontSize(cVector2f(12.5f, 12.5f));

	mpLblMapCount = mpSet->CreateWidgetLabel(cVector3f(0, 10.0f, 1.0f), cVector2f(120.0f, 16.0f), _W("0 found"), mpRightPanel);
	mpLblMapCount->SetTextAlign(eFontAlign_Right);
	mpLblMapCount->SetDefaultFontSize(cVector2f(11.5f, 11.5f));

	mpRightDiv = mpSet->CreateWidgetFrame(cVector3f(10.0f, 30.0f, 1.0f), cVector2f(240, 1.0f), false, mpRightPanel);
	mpRightDiv->SetDrawBackground(true);

	mpCmbDetFilter = mpSet->CreateWidgetComboBox(cVector3f(10.0f, 38.0f, 1.0f), cVector2f(240, 22), _W(""), mpRightPanel);
	for(int i = 0; i < glDetFilterCount; ++i)
		mpCmbDetFilter->AddItem(gsDetFilters[i]);
	mpCmbDetFilter->SetSelectedItem(0, false, false);
	mpCmbDetFilter->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(DetectedFilter_Changed));

	mpLstDetected = mpSet->CreateWidgetListBox(cVector3f(10.0f, 66.0f, 1.0f), cVector2f(240, 220), mpRightPanel);
	mpLstDetected->SetBackgroundZ(0.001f);
	mpLstDetected->AddCallback(eGuiMessage_SelectionDoubleClick, this, kGuiCallback(DetectedList_DoubleClick));

	mpLblDetHint = mpSet->CreateWidgetLabel(cVector3f(10.0f, 0, 1.0f), cVector2f(240, 32), _W("Double-click any item to jump to its entry or auto-create & bind it."), mpRightPanel);
	mpLblDetHint->SetWordWrap(true);
	mpLblDetHint->SetDefaultFontSize(cVector2f(11.5f, 11.5f));

	mpBtnActivateDet = mpSet->CreateWidgetButton(cVector3f(10.0f, 0, 1.0f), cVector2f(138, 25), _W("Add / Edit"), mpRightPanel);
	SetBtnIcon(mpBtnActivateDet, "ui_insert");
	mpBtnActivateDet->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnActivateDetected_Pressed));

	mpBtnLocateDet = mpSet->CreateWidgetButton(cVector3f(152.0f, 0, 1.0f), cVector2f(98, 25), _W("Locate 3D"), mpRightPanel);
	SetBtnIcon(mpBtnLocateDet, "ui_node_fit");
	mpBtnLocateDet->SetToolTip(_W("Jump to the Level Editor and frame this map object in the 3D viewport"));
	mpBtnLocateDet->SetToolTipEnabled(true);
	mpBtnLocateDet->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnLocateDetected_Pressed));

	mpBtnAddMissingRight = mpSet->CreateWidgetButton(cVector3f(10.0f, 0, 1.0f), cVector2f(240, 25), _W("Add All Missing"), mpRightPanel);
	SetBtnIcon(mpBtnAddMissingRight, "ui_check");
	mpBtnAddMissingRight->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnAddAllMissing_Pressed));

	// ================================================================
	// Bottom Status Bar
	// ================================================================
	mpStatusBar = mpSet->CreateWidgetFrame(cVector3f(0, 0, 2.0f), cVector2f(100, kStatusBarH), false, mpBGFrame);
	mpStatusBar->SetDrawBackground(true);

	mpStatusDivider = mpSet->CreateWidgetFrame(cVector3f(0, 0, 3.0f), cVector2f(100, 1.0f), false, mpStatusBar);
	mpStatusDivider->SetDrawBackground(true);

	mpLblStatus = mpSet->CreateWidgetLabel(cVector3f(12.0f, 6.0f, 1.0f), cVector2f(500.0f, 16.0f), _W("Ready  |  Ctrl+S Save  |  Paste plain text freely without [br] tags"), mpStatusBar);

	mpLblStats = mpSet->CreateWidgetLabel(cVector3f(0, 6.0f, 1.0f), cVector2f(260.0f, 16.0f), _W("0 lines | 0 chars"), mpStatusBar);
	mpLblStats->SetTextAlign(eFontAlign_Right);

	ApplyTheme();
	NewFromTemplate();
	UpdateLayout();
	ScanMapAndScript();
}

void cLangEditorWindow::OnUpdate(float afTimeStep)
{
	if(mbPendingCloseAddEntry)
		CloseAddEntryDialog();
	if(mbPendingCloseAddCat)
		CloseAddCategoryDialog();

	float fTargetAnim = mbRawXmlMode ? 1.0f : 0.0f;
	if(cMath::Abs(mfRawSwitchAnim - fTargetAnim) > 0.002f)
	{
		float fStep = cMath::Clamp(afTimeStep * 14.0f, 0.05f, 1.0f);
		mfRawSwitchAnim += (fTargetAnim - mfRawSwitchAnim) * fStep;
		if(cMath::Abs(mfRawSwitchAnim - fTargetAnim) <= 0.005f)
			mfRawSwitchAnim = fTargetAnim;
	}

	mfCaretBlinkTimer += afTimeStep;
	if(mfCaretBlinkTimer >= 0.55f)
	{
		mfCaretBlinkTimer = 0.0f;
		mbCaretVisible = !mbCaretVisible;
	}
}

void cLangEditorWindow::OnSetActive(bool abX)
{
	if(abX)
	{
		ScanMapAndScript();
		UpdateHeaderAndStatus();
	}
}

void cLangEditorWindow::OnChangeSize()
{
	UpdateLayout();
}

void cLangEditorWindow::OnResizeLayout(const cVector2f& avSize)
{
	SetPosition(cVector3f(0, mpEditor->GetTopOffset(), 0.05f));
	SetSize(avSize);
	UpdateLayout();
}

//--------------------------------------------------------------------
// Theme & Layout
//--------------------------------------------------------------------

void cLangEditorWindow::ApplyTheme()
{
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();

	if(mpBGFrame)            mpBGFrame->SetBackGroundColor(pal.mBackdrop);
	if(mpToolbarFrame)       mpToolbarFrame->SetBackGroundColor(pal.mPanelSurface);
	if(mpToolbarDivider)     mpToolbarDivider->SetBackGroundColor(pal.mBorderSubtle);
	if(mpToolbarSep)         mpToolbarSep->SetBackGroundColor(pal.mBorderSubtle);
	if(mpLblFilePath)        mpLblFilePath->SetDefaultFontColor(pal.mTextPrimary);

	if(mpLeftPanel)          mpLeftPanel->SetBackGroundColor(pal.mPanelSurface);
	if(mpLblCatsHeader)      mpLblCatsHeader->SetDefaultFontColor(pal.mAccent);
	if(mpLeftDiv1)           mpLeftDiv1->SetBackGroundColor(pal.mBorderSubtle);
	if(mpLblEntriesHeader)   mpLblEntriesHeader->SetDefaultFontColor(pal.mAccent);
	if(mpLeftDiv2)           mpLeftDiv2->SetBackGroundColor(pal.mBorderSubtle);

	if(mpCenterPanel)        mpCenterPanel->SetBackGroundColor(pal.mPanelSurface);
	if(mpLblEditorHeader)    mpLblEditorHeader->SetDefaultFontColor(pal.mAccent);
	if(mpLblEditorHint)      mpLblEditorHint->SetDefaultFontColor(pal.mTextMuted);
	if(mpCenterDiv)          mpCenterDiv->SetBackGroundColor(pal.mBorderSubtle);
	if(mpTextCanvas)         mpTextCanvas->SetBackGroundColor(pal.mCodeBG);
	if(mpXmlPreviewFrame)    mpXmlPreviewFrame->SetBackGroundColor(pal.mInputWell);
	if(mpLblXmlPreviewTitle) mpLblXmlPreviewTitle->SetDefaultFontColor(pal.mTextMuted);
	if(mpLblXmlPreviewBody)  mpLblXmlPreviewBody->SetDefaultFontColor(pal.mAccent);

	if(mpRightPanel)         mpRightPanel->SetBackGroundColor(pal.mPanelSurface);
	if(mpLblMapHeader)       mpLblMapHeader->SetDefaultFontColor(pal.mAccent);
	if(mpLblMapCount)        mpLblMapCount->SetDefaultFontColor(pal.mTextMuted);
	if(mpRightDiv)           mpRightDiv->SetBackGroundColor(pal.mBorderSubtle);
	if(mpLblDetHint)         mpLblDetHint->SetDefaultFontColor(pal.mTextMuted);

	if(mpStatusBar)          mpStatusBar->SetBackGroundColor(pal.mHeaderBar);
	if(mpStatusDivider)      mpStatusDivider->SetBackGroundColor(pal.mBorderSubtle);
	if(mpLblStatus)          mpLblStatus->SetDefaultFontColor(pal.mTextMuted);
	if(mpLblStats)           mpLblStats->SetDefaultFontColor(pal.mTextPrimary);

	if(mpRawHeaderBar)       mpRawHeaderBar->SetBackGroundColor(pal.mPanelSurface);
	if(mpLblRawHeader)       mpLblRawHeader->SetDefaultFontColor(pal.mAccent);
	if(mpLblRawHint)         mpLblRawHint->SetDefaultFontColor(pal.mTextMuted);
}

void cLangEditorWindow::UpdateLayout()
{
	if(mpBGFrame == NULL || mpToolbarFrame == NULL)
		return;

	cVector2f vTotal = mpBGFrame->GetSize();
	if(vTotal.x < 680.0f) vTotal.x = 680.0f;
	if(vTotal.y < 380.0f) vTotal.y = 380.0f;

	// Top Toolbar
	mpToolbarFrame->SetPosition(cVector3f(0, 0, 2.0f));
	mpToolbarFrame->SetSize(cVector2f(vTotal.x, kToolbarH));
	mpToolbarDivider->SetSize(cVector2f(vTotal.x, 1.0f));

	float fButtonsEnd = 782.0f;
	float fPathW = vTotal.x - fButtonsEnd - 14.0f;
	bool bShowPath = (fPathW >= 100.0f);
	mpLblFilePath->SetVisible(bShowPath);
	if(bShowPath)
	{
		mpLblFilePath->SetPosition(cVector3f(vTotal.x - fPathW - 12.0f, 11.0f, 1.0f));
		mpLblFilePath->SetSize(cVector2f(fPathW, 18.0f));
	}

	// Bottom Status Bar
	float fStatusY = vTotal.y - kStatusBarH;
	mpStatusBar->SetPosition(cVector3f(0, fStatusY, 2.0f));
	mpStatusBar->SetSize(cVector2f(vTotal.x, kStatusBarH));
	mpStatusDivider->SetSize(cVector2f(vTotal.x, 1.0f));
	float fStatsW = 240.0f;
	mpLblStats->SetPosition(cVector3f(vTotal.x - fStatsW - 12.0f, 6.0f, 1.0f));
	mpLblStats->SetSize(cVector2f(fStatsW, 16.0f));
	mpLblStatus->SetSize(cVector2f(cMath::Max(120.0f, vTotal.x - fStatsW - 28.0f), 16.0f));

	// 3-Column Workspace (Visual Mode) OR Full-Width Raw XML Mode
	const float fPad = 10.0f;
	const float fGap = 10.0f;
	float fColY = kToolbarH + fPad;
	float fColH = cMath::Max(220.0f, fStatusY - fColY - fPad);

	bool bVisual = !mbRawXmlMode;
	mpLeftPanel->SetVisible(bVisual);
	mpLeftPanel->SetEnabled(bVisual);
	mpCenterPanel->SetVisible(bVisual);
	mpCenterPanel->SetEnabled(bVisual);
	mpRightPanel->SetVisible(bVisual);
	mpRightPanel->SetEnabled(bVisual);
	mpRawHeaderBar->SetVisible(mbRawXmlMode);
	mpRawHeaderBar->SetEnabled(mbRawXmlMode);

	if(mbRawXmlMode)
	{
		float fFullW = vTotal.x - fPad * 2.0f;
		const float fHdrH = 30.0f;
		mpRawHeaderBar->SetPosition(cVector3f(fPad, fColY, 2.0f));
		mpRawHeaderBar->SetSize(cVector2f(fFullW, fHdrH));
		mpBtnFormatXml->SetPosition(cVector3f(fFullW - 110.0f, 3.0f, 1.0f));
		mpLblRawHint->SetVisible(fFullW >= 620.0f);
		mpLblRawHint->SetSize(cVector2f(cMath::Max(100.0f, fFullW - 320.0f), 16.0f));

		float fRawY = fColY + fHdrH + 6.0f;
		float fRawH = cMath::Max(120.0f, fColH - fHdrH - 6.0f);
		float fRawCanvasW = cMath::Max(200.0f, fFullW - kSliderW - 2.0f);
		mpTextCanvas->SetPosition(cVector3f(fPad, fRawY, 2.0f));
		mpTextCanvas->SetSize(cVector2f(fRawCanvasW, fRawH));
		mpVSlider->SetPosition(cVector3f(fPad + fRawCanvasW + 2.0f, fRawY, 2.5f));
		mpVSlider->SetSize(cVector2f(kSliderW, fRawH));

		RebuildWrappedLines();
		UpdateScrollbar();
		return;
	}

	float fAvailW = vTotal.x - fPad * 2.0f - fGap * 2.0f;

	float fLeftW  = floorf(cMath::Clamp(fAvailW * 0.24f, 220.0f, 310.0f));
	float fRightW = floorf(cMath::Clamp(fAvailW * 0.27f, 240.0f, 340.0f));
	float fMidW   = fAvailW - fLeftW - fRightW;
	if(fMidW < 300.0f)
	{
		float fNeed = 300.0f - fMidW;
		fLeftW  = cMath::Max(190.0f, fLeftW - fNeed * 0.5f);
		fRightW = cMath::Max(200.0f, fRightW - fNeed * 0.5f);
		fMidW   = fAvailW - fLeftW - fRightW;
	}

	// ---- Left Panel: Categories (top ~36%) + Entries (bottom ~64%) ----
	mpLeftPanel->SetPosition(cVector3f(fPad, fColY, 1.0f));
	mpLeftPanel->SetSize(cVector2f(fLeftW, fColH));
	float fLIn = fLeftW - 20.0f;

	mpLeftDiv1->SetSize(cVector2f(fLIn, 1.0f));
	float fCatListH = floorf(cMath::Clamp(fColH * 0.28f, 96.0f, 210.0f));
	mpLstCategories->SetPosition(cVector3f(10.0f, 38.0f, 1.0f));
	mpLstCategories->SetSize(cVector2f(fLIn, fCatListH));

	float fCatBtnY = 38.0f + fCatListH + 6.0f;
	float fHalfL = floorf((fLIn - 6.0f) * 0.5f);
	mpBtnAddCat->SetPosition(cVector3f(10.0f, fCatBtnY, 1.0f));
	mpBtnAddCat->SetSize(cVector2f(fHalfL, 24.0f));
	mpBtnDelCat->SetPosition(cVector3f(10.0f + fHalfL + 6.0f, fCatBtnY, 1.0f));
	mpBtnDelCat->SetSize(cVector2f(fLIn - fHalfL - 6.0f, 24.0f));

	float fEntHdrY = fCatBtnY + 34.0f;
	mpLblEntriesHeader->SetPosition(cVector3f(10.0f, fEntHdrY, 1.0f));
	mpLeftDiv2->SetPosition(cVector3f(10.0f, fEntHdrY + 20.0f, 1.0f));
	mpLeftDiv2->SetSize(cVector2f(fLIn, 1.0f));

	float fSearchY = fEntHdrY + 28.0f;
	mpTxtEntrySearch->SetPosition(cVector3f(10.0f, fSearchY, 1.0f));
	mpTxtEntrySearch->SetSize(cVector2f(fLIn, 22.0f));

	float fEntListY = fSearchY + 28.0f;
	float fEntBtnY = fColH - 34.0f;
	float fEntListH = cMath::Max(60.0f, fEntBtnY - fEntListY - 6.0f);
	mpLstEntries->SetPosition(cVector3f(10.0f, fEntListY, 1.0f));
	mpLstEntries->SetSize(cVector2f(fLIn, fEntListH));

	float fThirdL = floorf((fLIn - 12.0f) / 3.0f);
	mpBtnAddEntry->SetPosition(cVector3f(10.0f, fEntBtnY, 1.0f));
	mpBtnAddEntry->SetSize(cVector2f(fThirdL, 24.0f));
	mpBtnDupEntry->SetPosition(cVector3f(10.0f + fThirdL + 6.0f, fEntBtnY, 1.0f));
	mpBtnDupEntry->SetSize(cVector2f(fThirdL, 24.0f));
	mpBtnDelEntry->SetPosition(cVector3f(10.0f + (fThirdL + 6.0f) * 2.0f, fEntBtnY, 1.0f));
	mpBtnDelEntry->SetSize(cVector2f(fLIn - (fThirdL + 6.0f) * 2.0f, 24.0f));

	// ---- Center Panel: Visual Plain-Text Editor ----
	float fMidX = fPad + fLeftW + fGap;
	mpCenterPanel->SetPosition(cVector3f(fMidX, fColY, 1.0f));
	mpCenterPanel->SetSize(cVector2f(fMidW, fColH));
	float fMIn = fMidW - 24.0f;

	mpLblEditorHint->SetPosition(cVector3f(fMidW - 312.0f, 10.0f, 1.0f));
	mpLblEditorHint->SetVisible(fMidW >= 460.0f);
	mpCenterDiv->SetSize(cVector2f(fMIn, 1.0f));

	float fFieldX = 104.0f;
	float fFieldW = cMath::Max(120.0f, fMidW - fFieldX - 12.0f);
	mpTxtEntryKey->SetPosition(cVector3f(fFieldX, 38.0f, 1.0f));
	mpTxtEntryKey->SetSize(cVector2f(fFieldW, 22.0f));

	bool bPaired = (mlSelectedDisplayIdx >= 0 &&
					mlSelectedDisplayIdx < (int)mvDisplayItems.size() &&
					mvDisplayItems[mlSelectedDisplayIdx].mKind != cLangDisplayItem::ePair_Single);

	mpLblTitleField->SetVisible(bPaired);
	mpTxtTitleField->SetVisible(bPaired);
	mpTxtTitleField->SetEnabled(bPaired);
	if(bPaired)
	{
		mpTxtTitleField->SetPosition(cVector3f(fFieldX, 66.0f, 1.0f));
		mpTxtTitleField->SetSize(cVector2f(fFieldW, 22.0f));
	}

	float fFmtY = bPaired ? 96.0f : 68.0f;
	float fQuarterM = floorf((fMIn - 18.0f) / 4.0f);
	mpBtnPasteClean->SetPosition(cVector3f(12.0f, fFmtY, 1.0f));
	mpBtnPasteClean->SetSize(cVector2f(fQuarterM, 24.0f));
	mpBtnPageBreak->SetPosition(cVector3f(12.0f + (fQuarterM + 6.0f), fFmtY, 1.0f));
	mpBtnPageBreak->SetSize(cVector2f(fQuarterM, 24.0f));
	mpBtnVoiceTag->SetPosition(cVector3f(12.0f + (fQuarterM + 6.0f) * 2.0f, fFmtY, 1.0f));
	mpBtnVoiceTag->SetSize(cVector2f(fQuarterM, 24.0f));
	mpBtnCleanText->SetPosition(cVector3f(12.0f + (fQuarterM + 6.0f) * 3.0f, fFmtY, 1.0f));
	mpBtnCleanText->SetSize(cVector2f(fMIn - (fQuarterM + 6.0f) * 3.0f, 24.0f));

	float fXmlH = 68.0f;
	float fXmlY = fColH - fXmlH - 10.0f;
	float fCanvasY = fFmtY + 30.0f;
	float fCanvasH = cMath::Max(90.0f, fXmlY - fCanvasY - 8.0f);
	float fCanvasW = cMath::Max(140.0f, fMIn - kSliderW - 2.0f);

	mpTextCanvas->SetPosition(cVector3f(fMidX + 12.0f, fColY + fCanvasY, 2.0f));
	mpTextCanvas->SetSize(cVector2f(fCanvasW, fCanvasH));

	mpVSlider->SetPosition(cVector3f(fMidX + 12.0f + fCanvasW + 2.0f, fColY + fCanvasY, 2.5f));
	mpVSlider->SetSize(cVector2f(kSliderW, fCanvasH));

	mpXmlPreviewFrame->SetPosition(cVector3f(12.0f, fXmlY, 1.0f));
	mpXmlPreviewFrame->SetSize(cVector2f(fMIn, fXmlH));
	mpLblXmlPreviewBody->SetSize(cVector2f(fMIn - 16.0f, fXmlH - 26.0f));

	RebuildWrappedLines();
	UpdateScrollbar();

	// ---- Right Panel: Map & Script Auto-Detector ----
	float fRightX = fMidX + fMidW + fGap;
	mpRightPanel->SetPosition(cVector3f(fRightX, fColY, 1.0f));
	mpRightPanel->SetSize(cVector2f(fRightW, fColH));
	float fRIn = fRightW - 20.0f;

	mpLblMapCount->SetPosition(cVector3f(fRightW - 130.0f, 10.0f, 1.0f));
	mpRightDiv->SetSize(cVector2f(fRIn, 1.0f));
	mpCmbDetFilter->SetSize(cVector2f(fRIn, 22.0f));

	float fDetBtn2Y = fColH - 35.0f;
	float fDetBtn1Y = fDetBtn2Y - 30.0f;
	float fDetHintY = fDetBtn1Y - 42.0f;
	float fDetListH = cMath::Max(64.0f, fDetHintY - 66.0f - 6.0f);

	mpLstDetected->SetPosition(cVector3f(10.0f, 66.0f, 1.0f));
	mpLstDetected->SetSize(cVector2f(fRIn, fDetListH));

	mpLblDetHint->SetPosition(cVector3f(10.0f, fDetHintY, 1.0f));
	mpLblDetHint->SetSize(cVector2f(fRIn, 38.0f));

	float fActW = floorf((fRIn - 4.0f) * 0.56f);
	mpBtnActivateDet->SetPosition(cVector3f(10.0f, fDetBtn1Y, 1.0f));
	mpBtnActivateDet->SetSize(cVector2f(fActW, 25.0f));
	if(mpBtnLocateDet)
	{
		mpBtnLocateDet->SetPosition(cVector3f(10.0f + fActW + 4.0f, fDetBtn1Y, 1.0f));
		mpBtnLocateDet->SetSize(cVector2f(fRIn - fActW - 4.0f, 25.0f));
	}

	mpBtnAddMissingRight->SetPosition(cVector3f(10.0f, fDetBtn2Y, 1.0f));
	mpBtnAddMissingRight->SetSize(cVector2f(fRIn, 25.0f));
}

void cLangEditorWindow::SetStatus(const tWString& asMsg, bool abIsError, bool abIsSuccess)
{
	if(mpLblStatus == NULL) return;
	mpLblStatus->SetText(asMsg);
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	if(abIsError)
		mpLblStatus->SetDefaultFontColor(pal.mbLightMode ? cColor(0.74f, 0.14f, 0.14f, 1.0f) : cColor(0.92f, 0.30f, 0.30f, 1.0f));
	else if(abIsSuccess)
		mpLblStatus->SetDefaultFontColor(pal.mbLightMode ? cColor(0.08f, 0.50f, 0.24f, 1.0f) : cColor(0.24f, 0.78f, 0.46f, 1.0f));
	else
		mpLblStatus->SetDefaultFontColor(pal.mTextMuted);
}

void cLangEditorWindow::UpdateHeaderAndStatus()
{
	if(mpLblFilePath)
	{
		tWString sPath;
		if(msCurrentFile.empty())
			sPath = _W("extra_english.lang (Unsaved)");
		else
		{
			sPath = mpEditor->GetPathRelToWD(msCurrentFile);
			for(size_t i = 0; i < sPath.size(); ++i)
				if(sPath[i] == L'\\') sPath[i] = L'/';
			if(sPath.size() > 62)
				sPath = _W("...") + sPath.substr(sPath.size() - 59);
		}
		if(mbModified) sPath += _W(" *");
		mpLblFilePath->SetText(sPath);
	}

	if(mpLblStats)
	{
		tString sPlain = GetEditorPlainText();
		int lPages = 1;
		for(size_t i = 0; i < mvLines.size(); ++i)
		{
			if(ToLowerAscii(TrimAscii(mvLines[i])) == "[new_page]")
				++lPages;
		}
		char buf[128];
		if(mbRawXmlMode)
			sprintf(buf, "Raw XML | %d lines | %d chars", (int)mvLines.size(), (int)sPlain.size());
		else if(lPages > 1)
			sprintf(buf, "%d pages | %d lines | %d chars", lPages, (int)mvLines.size(), (int)sPlain.size());
		else
			sprintf(buf, "%d lines | %d chars", (int)mvLines.size(), (int)sPlain.size());
		mpLblStats->SetText(cString::To16Char(buf));
	}
}

//--------------------------------------------------------------------
// Model & XML File I/O
//--------------------------------------------------------------------

tString cLangEditorWindow::SerializeModelToXml() const
{
	tString sXml;
	sXml.reserve(8192);
	sXml += "<LANGUAGE>\n";
	if(!msRawResourcesXml.empty())
		sXml += "\t" + msRawResourcesXml + "\n\n";
	else
		sXml += "\t<RESOURCES></RESOURCES>\n\n";

	for(size_t c = 0; c < mvCategories.size(); ++c)
	{
		const cLangCategory& cat = mvCategories[c];
		sXml += "\t<CATEGORY Name=\"" + EscapeXmlAttr(cat.msName) + "\">\n";
		for(size_t e = 0; e < cat.mvEntries.size(); ++e)
		{
			const cLangEntry& ent = cat.mvEntries[e];
			tString sConverted = PlainToLangXmlText(ent.msPlainText);
			sXml += "\t\t<Entry Name=\"" + EscapeXmlAttr(ent.msName) + "\">" + sConverted + "</Entry>\n";
		}
		sXml += "\t</CATEGORY>\n";
		if(c + 1 < mvCategories.size())
			sXml += "\n";
	}
	sXml += "</LANGUAGE>\n";
	return sXml;
}

bool cLangEditorWindow::ParseXmlStringToModel(const tString& asXml, tWString& asOutError)
{
	TiXmlDocument doc;
	doc.Parse(asXml.c_str());
	if(doc.Error())
	{
		char errBuf[256];
		sprintf(errBuf, "XML error (line %d): %s", doc.ErrorRow(), doc.ErrorDesc());
		asOutError = cString::To16Char(errBuf);
		return false;
	}

	TiXmlElement* pRoot = doc.FirstChildElement("LANGUAGE");
	if(pRoot == NULL)
		pRoot = doc.FirstChildElement();
	if(pRoot == NULL)
	{
		asOutError = _W("Invalid .lang XML: missing <LANGUAGE> root element.");
		return false;
	}

	mvCategories.clear();

	TiXmlElement* pResElem = pRoot->FirstChildElement("RESOURCES");
	if(pResElem)
	{
		TiXmlPrinter printer;
		printer.SetIndent("\t");
		pResElem->Accept(&printer);
		msRawResourcesXml = TrimAscii(printer.CStr());
	}
	else
	{
		msRawResourcesXml = "<RESOURCES></RESOURCES>";
	}

	for(TiXmlElement* pCatElem = pRoot->FirstChildElement("CATEGORY"); pCatElem != NULL; pCatElem = pCatElem->NextSiblingElement("CATEGORY"))
	{
		const char* pCatAttr = pCatElem->Attribute("Name");
		tString sCatName = pCatAttr ? tString(pCatAttr) : "Unnamed";
		int lCatIdx = EnsureCategory(sCatName);

		for(TiXmlElement* pEntElem = pCatElem->FirstChildElement("Entry"); pEntElem != NULL; pEntElem = pEntElem->NextSiblingElement("Entry"))
		{
			const char* pEntAttr = pEntElem->Attribute("Name");
			if(pEntAttr == NULL) continue;
			tString sEntName = pEntAttr;
			const char* pRawText = pEntElem->GetText();
			tString sPlain = pRawText ? LangXmlTextToPlain(tString(pRawText)) : "";

			int lExisting = FindEntry(lCatIdx, sEntName);
			if(lExisting >= 0)
				mvCategories[lCatIdx].mvEntries[lExisting].msPlainText = sPlain;
			else
				EnsureEntry(lCatIdx, sEntName, sPlain);
		}
	}

	return true;
}

void cLangEditorWindow::SetRawXmlMode(bool abRaw)
{
	if(mbRawXmlMode == abRaw)
		return;

	if(abRaw)
	{
		CloseAddEntryDialog();
		CloseAddCategoryDialog();
		CommitEditorToModel();
		mbRawXmlMode = true;
		mvUndoStack.clear();
		mvRedoStack.clear();
		SetEditorPlainText(SerializeModelToXml());
		UpdateLayout();
		UpdateHeaderAndStatus();
		FocusTextCanvas();
		SetStatus(_W("Switched to Raw XML mode - edit .lang XML directly"));
	}
	else
	{
		tWString sErr;
		if(!ParseXmlStringToModel(GetEditorPlainText(), sErr))
		{
			SetStatus(_W("Cannot switch to Visual Editor: ") + sErr, true);
			return;
		}
		mbRawXmlMode = false;
		if(mlSelectedCat < 0 && !mvCategories.empty()) mlSelectedCat = 0;
		if(mlSelectedCat >= (int)mvCategories.size()) mlSelectedCat = (int)mvCategories.size() - 1;
		RebuildCategoryList();
		RebuildEntryList();
		LoadSelectedItemIntoEditor();
		UpdateDetectedExistsFlags();
		RebuildDetectedList();
		UpdateLayout();
		UpdateHeaderAndStatus();
		SetStatus(_W("Returned to Visual Editor (all XML edits synced)"), false, true);
	}
}

int cLangEditorWindow::FindCategory(const tString& asName) const
{
	for(size_t i = 0; i < mvCategories.size(); ++i)
	{
		if(mvCategories[i].msName == asName)
			return (int)i;
	}
	return -1;
}

int cLangEditorWindow::EnsureCategory(const tString& asName)
{
	int lIdx = FindCategory(asName);
	if(lIdx >= 0) return lIdx;
	cLangCategory cat;
	cat.msName = asName;
	mvCategories.push_back(cat);
	return (int)mvCategories.size() - 1;
}

int cLangEditorWindow::FindEntry(int alCatIdx, const tString& asName) const
{
	if(alCatIdx < 0 || alCatIdx >= (int)mvCategories.size()) return -1;
	const std::vector<cLangEntry>& v = mvCategories[alCatIdx].mvEntries;
	for(size_t i = 0; i < v.size(); ++i)
	{
		if(v[i].msName == asName)
			return (int)i;
	}
	return -1;
}

int cLangEditorWindow::EnsureEntry(int alCatIdx, const tString& asName, const tString& asDefaultPlain)
{
	int lIdx = FindEntry(alCatIdx, asName);
	if(lIdx >= 0) return lIdx;
	cLangEntry e;
	e.msName = asName;
	e.msPlainText = asDefaultPlain;
	mvCategories[alCatIdx].mvEntries.push_back(e);
	return (int)mvCategories[alCatIdx].mvEntries.size() - 1;
}

int cLangEditorWindow::SyncEntriesFromEventCreator(
	const std::vector<std::pair<tString, std::pair<tString, tString> > >& avEntries,
	const tWString& asLangFilePath,
	bool abAlreadySavedOnDisk)
{
	if(avEntries.empty()) return 0;

	// If Lang Editor has no file open yet and the story's .lang file exists on disk, load it first!
	bool bHadUnsaved = mbModified;
	if(msCurrentFile.empty() && !asLangFilePath.empty() && cPlatform::FileExists(asLangFilePath))
	{
		LoadLangFile(asLangFilePath);
		bHadUnsaved = false;
	}

	// Flush any active in-editor text before modifying categories
	if(!mbRawXmlMode)
		CommitEditorToModel();

	int lUpdated = 0;
	for(size_t i = 0; i < avEntries.size(); ++i)
	{
		const tString& sCat   = avEntries[i].first;
		const tString& sEntry = avEntries[i].second.first;
		const tString& sText  = avEntries[i].second.second;
		if(sCat.empty() || sEntry.empty()) continue;

		int lCatIdx = EnsureCategory(sCat);
		int lEntIdx = EnsureEntry(lCatIdx, sEntry, sText);
		if(lCatIdx >= 0 && lEntIdx >= 0)
		{
			mvCategories[lCatIdx].mvEntries[lEntIdx].msPlainText = sText;
			++lUpdated;
		}
	}

	if(lUpdated > 0)
	{
		RebuildCategoryList();
		RebuildEntryList();
		LoadSelectedItemIntoEditor();
		UpdateXmlPreview();

		bool bSameFile = (!msCurrentFile.empty() && !asLangFilePath.empty() &&
						  cString::ToLowerCaseW(msCurrentFile) == cString::ToLowerCaseW(asLangFilePath));
		if(abAlreadySavedOnDisk && bSameFile && !bHadUnsaved)
			mbModified = false;
		else
			mbModified = true;

		UpdateHeaderAndStatus();
		SetStatus(_W("Synced ") + cString::ToStringW(lUpdated) + _W(" subtitle(s) from Event Creator"), false, true);
	}
	return lUpdated;
}

bool cLangEditorWindow::EntryExists(const tString& asCat, const tString& asEntry) const
{
	int lCat = FindCategory(asCat);
	if(lCat < 0) return false;
	return FindEntry(lCat, asEntry) >= 0;
}

void cLangEditorWindow::NewFromTemplate()
{
	mvCategories.clear();
	msCurrentFile = _W("");
	msRawResourcesXml = "<RESOURCES></RESOURCES>";
	mbModified = false;

	int cMain = EnsureCategory("CustomStoryMain");
	EnsureEntry(cMain, "Description", "Write your custom story description here.\nLine breaks become [br] automatically when you save!");

	int cJour = EnsureCategory("Journal");
	EnsureEntry(cJour, "Note_ExampleNote_Name", "My First Note");
	EnsureEntry(cJour, "Note_ExampleNote_Text", "Write or paste your note directly in plain text.\n\nPress Page Break to start a second page.");

	EnsureCategory("Inventory");
	EnsureCategory("Levels");
	EnsureCategory("Messages");

	mlSelectedCat = 0;
	mlSelectedDisplayIdx = 0;
	RebuildCategoryList();
	RebuildEntryList();
	if(mbRawXmlMode)
	{
		mvUndoStack.clear();
		mvRedoStack.clear();
		SetEditorPlainText(SerializeModelToXml());
	}
	else
		LoadSelectedItemIntoEditor();
	UpdateDetectedExistsFlags();
	RebuildDetectedList();
	UpdateHeaderAndStatus();
	SetStatus(_W("Created new extra_english.lang template"));
}

bool cLangEditorWindow::LoadLangFile(const tWString& asFilePath)
{
	if(asFilePath.empty() || !cPlatform::FileExists(asFilePath))
	{
		SetStatus(_W("Language file not found."), true);
		return false;
	}

	tString sRawXml;
	if(!ReadWholeFile8(asFilePath, sRawXml))
	{
		SetStatus(_W("Failed to read ") + cString::GetFileNameW(asFilePath), true);
		return false;
	}

	tWString sErr;
	if(!ParseXmlStringToModel(sRawXml, sErr))
	{
		SetStatus(cString::GetFileNameW(asFilePath) + _W(": ") + sErr, true);
		return false;
	}

	msCurrentFile = asFilePath;
	msLastLangDir = cString::GetFilePathW(asFilePath);
	mbModified = false;
	mlSelectedCat = mvCategories.empty() ? -1 : 0;
	mlSelectedDisplayIdx = 0;

	RebuildCategoryList();
	RebuildEntryList();
	if(mbRawXmlMode)
	{
		mvUndoStack.clear();
		mvRedoStack.clear();
		SetEditorPlainText(sRawXml);
	}
	else
		LoadSelectedItemIntoEditor();
	UpdateDetectedExistsFlags();
	RebuildDetectedList();
	UpdateHeaderAndStatus();
	SetStatus(_W("Loaded ") + cString::GetFileNameW(asFilePath) + _W(" (") + cString::ToStringW((int)mvCategories.size()) + _W(" categories)"), false, true);
	return true;
}

bool cLangEditorWindow::SaveLangFile(const tWString& asFilePath)
{
	if(asFilePath.empty()) return false;

	tString sXml;
	bool bXmlWarning = false;
	tWString sWarnMsg;

	if(mbRawXmlMode)
	{
		sXml = GetEditorPlainText();
		if(!sXml.empty() && sXml[sXml.size() - 1] != '\n')
			sXml.push_back('\n');
		tWString sErr;
		if(ParseXmlStringToModel(sXml, sErr))
		{
			UpdateDetectedExistsFlags();
			RebuildDetectedList();
		}
		else
		{
			bXmlWarning = true;
			sWarnMsg = sErr;
		}
	}
	else
	{
		CommitEditorToModel();
		sXml = SerializeModelToXml();
	}

	FILE* pF = cPlatform::OpenFile(asFilePath, _W("wb"));
	if(pF == NULL)
	{
		SetStatus(_W("Failed to write ") + asFilePath, true);
		return false;
	}
	fwrite(sXml.data(), 1, sXml.size(), pF);
	fclose(pF);

	msCurrentFile = asFilePath;
	msLastLangDir = cString::GetFilePathW(asFilePath);
	mbModified = false;
	UpdateHeaderAndStatus();
	if(bXmlWarning)
		SetStatus(_W("Saved raw file, but XML has an issue: ") + sWarnMsg, true);
	else
		SetStatus(_W("Saved ") + cString::GetFileNameW(asFilePath) + _W(" cleanly (all line breaks converted to [br])"), false, true);
	return true;
}

bool cLangEditorWindow::SaveCurrentFile()
{
	if(msCurrentFile.empty())
	{
		SaveFilePicker();
		return false;
	}
	return SaveLangFile(msCurrentFile);
}

bool cLangEditorWindow::SaveAutosaveSnapshot(const tWString& asTargetPath)
{
	if(asTargetPath.empty()) return false;
	tString sXml;
	if(mbRawXmlMode)
	{
		sXml = GetEditorPlainText();
		if(!sXml.empty() && sXml[sXml.size() - 1] != '\n')
			sXml.push_back('\n');
	}
	else
	{
		CommitEditorToModel();
		sXml = SerializeModelToXml();
	}

	tWString sTmp = asTargetPath + _W(".tmp");
	FILE* pF = cPlatform::OpenFile(sTmp, _W("wb"));
	if(pF == NULL) return false;
	if(!sXml.empty())
		fwrite(sXml.data(), 1, sXml.size(), pF);
	fclose(pF);

	bool bOk = iEditorBase::ReplaceFileAtomically(sTmp, asTargetPath);
	if(!bOk) cPlatform::RemoveFile(sTmp);
	return bOk;
}

unsigned int cLangEditorWindow::GetAutosaveRevision()
{
	tString sXml;
	if(mbRawXmlMode)
	{
		sXml = GetEditorPlainText();
	}
	else
	{
		// Read-only revision hash (never mutate mvCategories / mbModified during autosave check!)
		sXml = SerializeModelToXml();
		if(mpTxtTitleField) sXml += "\n#T:" + cString::S16BitToUTF8(mpTxtTitleField->GetText());
		sXml += "\n#B:" + GetEditorPlainText();
	}
	unsigned int lHash = 2166136261u;
	for(size_t i = 0; i < sXml.size(); ++i)
	{
		lHash ^= (unsigned char)sXml[i];
		lHash *= 16777619u;
	}
	return lHash;
}

void cLangEditorWindow::SyncWithMapFile(const tWString& asMapPath)
{
	msLastSyncedMap = asMapPath;

	// Walk up from map directory to find the custom story's extra_english.lang
	if(!asMapPath.empty() && !mbModified)
	{
		tWString sDir = cString::GetFilePathW(asMapPath);
		for(int depth = 0; depth < 4 && !sDir.empty(); ++depth)
		{
			tWString sSlash = sDir;
			if(!sSlash.empty() && sSlash[sSlash.size() - 1] != L'/' && sSlash[sSlash.size() - 1] != L'\\')
				sSlash += _W("/");
			tWString sCand = sSlash + _W("extra_english.lang");
			if(cPlatform::FileExists(sCand))
			{
				if(cString::ToLowerCaseW(sCand) != cString::ToLowerCaseW(msCurrentFile))
					LoadLangFile(sCand);
				break;
			}
			// Go up one level
			tWString sTrim = sDir;
			while(!sTrim.empty() && (sTrim[sTrim.size() - 1] == L'/' || sTrim[sTrim.size() - 1] == L'\\'))
				sTrim.erase(sTrim.size() - 1);
			size_t lSep = sTrim.find_last_of(_W("/\\"));
			if(lSep == tWString::npos) break;
			sDir = sTrim.substr(0, lSep);
		}
	}

	ScanMapAndScript();
}

//--------------------------------------------------------------------
// Category & Paired Entry Lists
//--------------------------------------------------------------------

void cLangEditorWindow::RebuildCategoryList()
{
	if(mpLstCategories == NULL) return;
	mpLstCategories->ClearItems();
	for(size_t i = 0; i < mvCategories.size(); ++i)
	{
		tWString sRow = cString::To16Char(mvCategories[i].msName) +
						_W(" (") + cString::ToStringW((int)mvCategories[i].mvEntries.size()) + _W(")");
		mpLstCategories->AddItem(sRow);
	}
	if(mlSelectedCat < 0 && !mvCategories.empty())
		mlSelectedCat = 0;
	if(mlSelectedCat >= (int)mvCategories.size())
		mlSelectedCat = (int)mvCategories.size() - 1;
	if(mlSelectedCat >= 0)
		mpLstCategories->SetSelectedItem(mlSelectedCat, false, false);
}

void cLangEditorWindow::RebuildEntryList(const tString& asSelectBodyEntry)
{
	mvDisplayItems.clear();
	if(mpLstEntries == NULL) return;
	mpLstEntries->ClearItems();

	if(mlSelectedCat < 0 || mlSelectedCat >= (int)mvCategories.size())
	{
		mlSelectedDisplayIdx = -1;
		return;
	}

	const cLangCategory& cat = mvCategories[mlSelectedCat];
	tString sSearch = ToLowerAscii(TrimAscii(cString::To8Char(mpTxtEntrySearch ? mpTxtEntrySearch->GetText() : _W(""))));

	std::vector<bool> vConsumed(cat.mvEntries.size(), false);

	for(size_t i = 0; i < cat.mvEntries.size(); ++i)
	{
		if(vConsumed[i]) continue;
		const tString& sName = cat.mvEntries[i].msName;
		cLangDisplayItem item;
		item.mKind = cLangDisplayItem::ePair_Single;
		item.msBodyEntry = sName;
		item.msBaseId = sName;

		// Pair Note_<ID>_Name + Note_<ID>_Text
		if(StartsWith(sName, "Note_") && sName.size() > 10 && (EndsWith(sName, "_Name") || EndsWith(sName, "_Text")))
		{
			bool bIsName = EndsWith(sName, "_Name");
			tString sBase = sName.substr(5, sName.size() - 5 - 5);
			tString sNameKey = "Note_" + sBase + "_Name";
			tString sTextKey = "Note_" + sBase + "_Text";
			int lPartner = FindEntry(mlSelectedCat, bIsName ? sTextKey : sNameKey);
			if(lPartner >= 0) vConsumed[lPartner] = true;
			item.mKind = cLangDisplayItem::ePair_Note;
			item.msBaseId = sBase;
			item.msTitleEntry = sNameKey;
			item.msBodyEntry = sTextKey;
			item.msLabel = _W("[Note] ") + cString::To16Char(sBase);
		}
		// Pair Diary_<ID>_Name<N> + Diary_<ID>_Text<N>
		else if(StartsWith(sName, "Diary_"))
		{
			size_t lNamePos = sName.rfind("_Name");
			size_t lTextPos = sName.rfind("_Text");
			if(lNamePos != tString::npos && lNamePos > 6)
			{
				tString sBase = sName.substr(6, lNamePos - 6);
				tString sNum = sName.substr(lNamePos + 5);
				tString sTextKey = "Diary_" + sBase + "_Text" + sNum;
				int lPartner = FindEntry(mlSelectedCat, sTextKey);
				if(lPartner >= 0) vConsumed[lPartner] = true;
				item.mKind = cLangDisplayItem::ePair_Diary;
				item.msBaseId = sBase;
				item.msDiaryNum = sNum;
				item.msTitleEntry = sName;
				item.msBodyEntry = sTextKey;
				item.msLabel = _W("[Diary ") + cString::To16Char(sNum) + _W("] ") + cString::To16Char(sBase);
			}
			else if(lTextPos != tString::npos && lTextPos > 6)
			{
				tString sBase = sName.substr(6, lTextPos - 6);
				tString sNum = sName.substr(lTextPos + 5);
				tString sNameKey = "Diary_" + sBase + "_Name" + sNum;
				int lPartner = FindEntry(mlSelectedCat, sNameKey);
				if(lPartner >= 0) vConsumed[lPartner] = true;
				item.mKind = cLangDisplayItem::ePair_Diary;
				item.msBaseId = sBase;
				item.msDiaryNum = sNum;
				item.msTitleEntry = sNameKey;
				item.msBodyEntry = sName;
				item.msLabel = _W("[Diary ") + cString::To16Char(sNum) + _W("] ") + cString::To16Char(sBase);
			}
			else
			{
				item.msLabel = cString::To16Char(sName);
			}
		}
		// Pair ItemName_<ID> + ItemDesc_<ID>
		else if(StartsWith(sName, "ItemName_") || StartsWith(sName, "ItemDesc_"))
		{
			bool bIsName = StartsWith(sName, "ItemName_");
			tString sBase = sName.substr(9);
			tString sNameKey = "ItemName_" + sBase;
			tString sDescKey = "ItemDesc_" + sBase;
			int lPartner = FindEntry(mlSelectedCat, bIsName ? sDescKey : sNameKey);
			if(lPartner >= 0) vConsumed[lPartner] = true;
			item.mKind = cLangDisplayItem::ePair_Item;
			item.msBaseId = sBase;
			item.msTitleEntry = sNameKey;
			item.msBodyEntry = sDescKey;
			item.msLabel = _W("[Item] ") + cString::To16Char(sBase);
		}
		else if(StartsWith(sName, "Quest_") && sName.size() > 11 && EndsWith(sName, "_Text"))
		{
			tString sBase = sName.substr(6, sName.size() - 6 - 5);
			item.msLabel = _W("[Quest] ") + Utf8ToWString(sBase);
		}
		else
		{
			item.msLabel = cString::To16Char(sName);
		}

		vConsumed[i] = true;

		if(!sSearch.empty())
		{
			tString sLblLow = ToLowerAscii(cString::To8Char(item.msLabel));
			tString sBodyLow = ToLowerAscii(item.msBodyEntry);
			if(sLblLow.find(sSearch) == tString::npos && sBodyLow.find(sSearch) == tString::npos)
				continue;
		}

		mvDisplayItems.push_back(item);
		mpLstEntries->AddItem(item.msLabel);
	}

	int lTarget = -1;
	if(!asSelectBodyEntry.empty())
	{
		for(size_t i = 0; i < mvDisplayItems.size(); ++i)
		{
			if(mvDisplayItems[i].msBodyEntry == asSelectBodyEntry ||
			   mvDisplayItems[i].msTitleEntry == asSelectBodyEntry)
			{
				lTarget = (int)i;
				break;
			}
		}
	}
	if(lTarget < 0 && !mvDisplayItems.empty())
	{
		lTarget = cMath::Clamp(mlSelectedDisplayIdx, 0, (int)mvDisplayItems.size() - 1);
	}
	mlSelectedDisplayIdx = lTarget;
	if(mlSelectedDisplayIdx >= 0)
		mpLstEntries->SetSelectedItem(mlSelectedDisplayIdx, false, false);
}

void cLangEditorWindow::LoadSelectedItemIntoEditor()
{
	mbUpdatingInputs = true;
	mvUndoStack.clear();
	mvRedoStack.clear();

	if(mlSelectedCat < 0 || mlSelectedCat >= (int)mvCategories.size() ||
	   mlSelectedDisplayIdx < 0 || mlSelectedDisplayIdx >= (int)mvDisplayItems.size())
	{
		mpTxtEntryKey->SetText(_W(""));
		mpTxtEntryKey->SetEnabled(false);
		mpTxtTitleField->SetText(_W(""));
		mpTxtTitleField->SetEnabled(false);
		SetEditorPlainText("");
		mbUpdatingInputs = false;
		UpdateLayout();
		UpdateXmlPreview();
		UpdateHeaderAndStatus();
		return;
	}

	const cLangDisplayItem& item = mvDisplayItems[mlSelectedDisplayIdx];
	mpTxtEntryKey->SetEnabled(true);

	if(item.mKind == cLangDisplayItem::ePair_Note)
	{
		mpLblEntryKey->SetText(_W("Note ID:"));
		mpLblTitleField->SetText(_W("Note Title:"));
		mpTxtEntryKey->SetText(cString::To16Char(item.msBaseId));
	}
	else if(item.mKind == cLangDisplayItem::ePair_Diary)
	{
		mpLblEntryKey->SetText(_W("Diary ID:"));
		mpLblTitleField->SetText(_W("Diary Title:"));
		mpTxtEntryKey->SetText(cString::To16Char(item.msBaseId));
	}
	else if(item.mKind == cLangDisplayItem::ePair_Item)
	{
		mpLblEntryKey->SetText(_W("Item ID:"));
		mpLblTitleField->SetText(_W("Item Name:"));
		mpTxtEntryKey->SetText(cString::To16Char(item.msBaseId));
	}
	else
	{
		mpLblEntryKey->SetText(_W("Entry Name:"));
		mpTxtEntryKey->SetText(cString::To16Char(item.msBodyEntry));
	}

	if(item.mKind != cLangDisplayItem::ePair_Single)
	{
		int lTitleIdx = FindEntry(mlSelectedCat, item.msTitleEntry);
		mpTxtTitleField->SetText(lTitleIdx >= 0 ? Utf8ToWString(mvCategories[mlSelectedCat].mvEntries[lTitleIdx].msPlainText) : _W(""));
	}
	else
	{
		mpTxtTitleField->SetText(_W(""));
	}

	int lBodyIdx = FindEntry(mlSelectedCat, item.msBodyEntry);
	SetEditorPlainText(lBodyIdx >= 0 ? mvCategories[mlSelectedCat].mvEntries[lBodyIdx].msPlainText : "");

	mbUpdatingInputs = false;
	UpdateLayout();
	UpdateXmlPreview();
	UpdateHeaderAndStatus();
}

void cLangEditorWindow::CommitEditorToModel()
{
	if(mbUpdatingInputs) return;
	if(mbRawXmlMode)
	{
		mbModified = true;
		UpdateHeaderAndStatus();
		return;
	}
	if(mlSelectedCat < 0 || mlSelectedCat >= (int)mvCategories.size() ||
	   mlSelectedDisplayIdx < 0 || mlSelectedDisplayIdx >= (int)mvDisplayItems.size())
		return;

	cLangDisplayItem& item = mvDisplayItems[mlSelectedDisplayIdx];
	tString sBodyText = GetEditorPlainText();

	// Save title partner if paired
	if(item.mKind != cLangDisplayItem::ePair_Single)
	{
		tString sTitleText = SanitizeForAmnesia(WStringToUtf8(mpTxtTitleField->GetText()));
		int lTitleIdx = EnsureEntry(mlSelectedCat, item.msTitleEntry, "");
		if(mvCategories[mlSelectedCat].mvEntries[lTitleIdx].msPlainText != sTitleText)
		{
			mvCategories[mlSelectedCat].mvEntries[lTitleIdx].msPlainText = sTitleText;
			mbModified = true;
		}
	}

	// Save body entry
	int lBodyIdx = EnsureEntry(mlSelectedCat, item.msBodyEntry, "");
	if(mvCategories[mlSelectedCat].mvEntries[lBodyIdx].msPlainText != sBodyText)
	{
		mvCategories[mlSelectedCat].mvEntries[lBodyIdx].msPlainText = sBodyText;
		mbModified = true;
	}

	UpdateXmlPreview();
	UpdateHeaderAndStatus();
}

void cLangEditorWindow::UpdateXmlPreview()
{
	if(mpLblXmlPreviewBody == NULL) return;
	if(mlSelectedCat < 0 || mlSelectedCat >= (int)mvCategories.size() ||
	   mlSelectedDisplayIdx < 0 || mlSelectedDisplayIdx >= (int)mvDisplayItems.size())
	{
		mpLblXmlPreviewBody->SetText(_W("Select or add an entry to preview its generated .lang XML."));
		return;
	}

	const cLangDisplayItem& item = mvDisplayItems[mlSelectedDisplayIdx];
	tString sBodyXml = PlainToLangXmlText(GetEditorPlainText());
	if(sBodyXml.size() > 165)
		sBodyXml = sBodyXml.substr(0, 162) + "...";

	tString sPreview;
	if(item.mKind != cLangDisplayItem::ePair_Single)
	{
		tString sTitleXml = PlainToLangXmlText(WStringToUtf8(mpTxtTitleField->GetText()));
		sPreview = "<Entry Name=\"" + item.msTitleEntry + "\">" + sTitleXml + "</Entry>\n";
	}
	sPreview += "<Entry Name=\"" + item.msBodyEntry + "\">" + sBodyXml + "</Entry>";

	mpLblXmlPreviewBody->SetText(Utf8ToWString(sPreview));
}

void cLangEditorWindow::SelectEntryByName(const tString& asCat, const tString& asEntryName)
{
	if(mbRawXmlMode) return;
	int lCat = FindCategory(asCat);
	if(lCat < 0) return;

	CommitEditorToModel();
	mlSelectedCat = lCat;
	if(mpTxtEntrySearch) mpTxtEntrySearch->SetText(_W(""));
	RebuildCategoryList();
	RebuildEntryList(asEntryName);
	LoadSelectedItemIntoEditor();
	FocusTextCanvas();
}

//--------------------------------------------------------------------
// Live Map & Script Auto-Detector
//--------------------------------------------------------------------

void cLangEditorWindow::ScanMapAndScript()
{
	mvAllDetected.clear();
	ScanLiveLevelEditor();

	// Also scan linked .hps file if available
	tWString sMapPath = msLastSyncedMap;
	if(!sMapPath.empty())
	{
		tWString sHps = cString::SetFileExtW(sMapPath, _W("hps"));
		if(cPlatform::FileExists(sHps))
			ScanHpsScriptFile(sHps);
	}

	UpdateDetectedExistsFlags();
	RebuildDetectedList();
}

void cLangEditorWindow::ScanLiveLevelEditor()
{
	iToolhubHost* pHost = mpEditor->GetToolhubHost();
	if(pHost == NULL) return;

	iEditorBase* pLevelEd = pHost->GetToolhubEditor(0); // eToolhubTab_Level == 0
	if(pLevelEd == NULL || pLevelEd->GetEditorWorld() == NULL) return;

	auto AddUnique = [this](const cLangDetectedElement& aEl)
	{
		for(size_t i = 0; i < mvAllDetected.size(); ++i)
		{
			if(mvAllDetected[i].msCategory == aEl.msCategory &&
			   mvAllDetected[i].msPrimaryEntry == aEl.msPrimaryEntry &&
			   mvAllDetected[i].mbUnsetInMap == aEl.mbUnsetInMap &&
			   mvAllDetected[i].msSourceObject == aEl.msSourceObject)
				return;
		}
		mvAllDetected.push_back(aEl);
	};

	tEntityWrapperMap& mapEnts = pLevelEd->GetEditorWorld()->GetEntities();
	for(tEntityWrapperMapIt it = mapEnts.begin(); it != mapEnts.end(); ++it)
	{
		iEntityWrapper* pEnt = it->second;
		if(pEnt == NULL) continue;
		int lType = pEnt->GetTypeID();
		if(lType != eEditorEntityType_Entity && lType != eEditorEntityType_Area)
			continue;

		iEntityWrapperUserDefinedEntity* pUE = static_cast<iEntityWrapperUserDefinedEntity*>(pEnt);
		const tString& sEntName = pEnt->GetName();
		tString sCleanId = SanitizeEntryId(sEntName);
		if(sCleanId.empty()) sCleanId = "Unnamed";

		// 1. Notes (NoteText)
		bool bHasNote = false;
		tString sNote = GetUserVarValue(pUE, _W("NoteText"), bHasNote);
		if(bHasNote)
		{
			cLangDetectedElement el;
			el.mKind = cLangDetectedElement::eKind_Note;
			el.msSourceObject = sEntName;
			el.msCategory = "Journal";
			el.msBaseId = sNote.empty() ? sCleanId : sNote;
			el.msTitleEntry = "Note_" + el.msBaseId + "_Name";
			el.msPrimaryEntry = "Note_" + el.msBaseId + "_Text";
			el.msBindVarName = "NoteText";
			el.mbUnsetInMap = sNote.empty();
			el.mbExistsInLang = false;
			AddUnique(el);
		}

		// 2. Diaries (DiaryText)
		bool bHasDiary = false;
		tString sDiary = GetUserVarValue(pUE, _W("DiaryText"), bHasDiary);
		if(bHasDiary)
		{
			cLangDetectedElement el;
			el.mKind = cLangDetectedElement::eKind_Diary;
			el.msSourceObject = sEntName;
			el.msCategory = "Journal";
			el.msBaseId = sDiary.empty() ? sCleanId : sDiary;
			el.msTitleEntry = "Diary_" + el.msBaseId + "_Name1";
			el.msPrimaryEntry = "Diary_" + el.msBaseId + "_Text1";
			el.msBindVarName = "DiaryText";
			el.mbUnsetInMap = sDiary.empty();
			el.mbExistsInLang = false;
			AddUnique(el);
		}

		// 3. Inventory Items / Keys (CustomSubItemTypeName)
		bool bHasItem = false;
		tString sSubItem = GetUserVarValue(pUE, _W("CustomSubItemTypeName"), bHasItem);
		if(bHasItem && !bHasNote && !bHasDiary)
		{
			if(!sSubItem.empty() || LooksLikeCustomPickupItem(ToLowerAscii(sEntName)))
			{
				cLangDetectedElement el;
				el.mKind = cLangDetectedElement::eKind_Item;
				el.msSourceObject = sEntName;
				el.msCategory = "Inventory";
				el.msBaseId = sSubItem.empty() ? sCleanId : sSubItem;
				el.msTitleEntry = "ItemName_" + el.msBaseId;
				el.msPrimaryEntry = "ItemDesc_" + el.msBaseId;
				el.msBindVarName = "CustomSubItemTypeName";
				el.mbUnsetInMap = sSubItem.empty();
				el.mbExistsInLang = false;
				AddUnique(el);
			}
		}

		// 4. Level Doors (MapFile + TextEntry + optional LockedTextCat/LockedTextEntry)
		bool bHasMapFile = false;
		GetUserVarValue(pUE, _W("MapFile"), bHasMapFile);
		bool bHasTextEntry = false;
		tString sTextEntry = GetUserVarValue(pUE, _W("TextEntry"), bHasTextEntry);
		bool bHasTextCat = false;
		tString sTextCat = GetUserVarValue(pUE, _W("TextCat"), bHasTextCat);

		if(bHasMapFile && bHasTextEntry)
		{
			cLangDetectedElement el;
			el.mKind = cLangDetectedElement::eKind_LevelDoor;
			el.msSourceObject = sEntName;
			el.msCategory = "Levels";
			el.msBaseId = sTextEntry.empty() ? sCleanId : sTextEntry;
			el.msPrimaryEntry = el.msBaseId;
			el.msBindVarName = "TextEntry";
			el.mbUnsetInMap = sTextEntry.empty();
			el.mbExistsInLang = false;
			AddUnique(el);
		}

		// 5. Locked Door messages (LevelDoor or SwingDoor)
		bool bHasLockedCat = false, bHasLockedEntry = false;
		tString sLockedCat = GetUserVarValue(pUE, _W("LockedTextCat"), bHasLockedCat);
		tString sLockedEntry = GetUserVarValue(pUE, _W("LockedTextEntry"), bHasLockedEntry);
		if(!sLockedCat.empty() && !sLockedEntry.empty())
		{
			cLangDetectedElement el;
			el.mKind = cLangDetectedElement::eKind_DoorLocked;
			el.msSourceObject = sEntName;
			el.msCategory = sLockedCat;
			el.msBaseId = sLockedEntry;
			el.msPrimaryEntry = sLockedEntry;
			el.mbUnsetInMap = false;
			el.mbExistsInLang = false;
			AddUnique(el);
		}

		// 6. Sign Areas (Area with TextCat + TextEntry)
		if(lType == eEditorEntityType_Area && bHasTextCat && bHasTextEntry)
		{
			cLangDetectedElement el;
			el.mKind = cLangDetectedElement::eKind_Sign;
			el.msSourceObject = sEntName;
			el.msCategory = sTextCat.empty() ? "Sign" : sTextCat;
			el.msBaseId = sTextEntry.empty() ? sCleanId : sTextEntry;
			el.msPrimaryEntry = el.msBaseId;
			el.msBindCatVarName = "TextCat";
			el.msBindVarName = "TextEntry";
			el.mbUnsetInMap = (sTextCat.empty() || sTextEntry.empty());
			el.mbExistsInLang = false;
			AddUnique(el);
		}

		// 7. Examine Areas & Emotion Stones (DescCat + DescEntry + optional Insane)
		bool bHasDescCat = false, bHasDescEntry = false;
		tString sDescCat = GetUserVarValue(pUE, _W("DescCat"), bHasDescCat);
		tString sDescEntry = GetUserVarValue(pUE, _W("DescEntry"), bHasDescEntry);
		if(bHasDescCat && bHasDescEntry)
		{
			bool bUnset = (sDescCat.empty() || sDescEntry.empty());
			if(lType == eEditorEntityType_Area || !bUnset)
			{
				cLangDetectedElement el;
				el.mKind = (lType == eEditorEntityType_Area) ? cLangDetectedElement::eKind_Examine : cLangDetectedElement::eKind_EmotionStone;
				el.msSourceObject = sEntName;
				el.msCategory = sDescCat.empty() ? "Examine" : sDescCat;
				el.msBaseId = sDescEntry.empty() ? sCleanId : sDescEntry;
				el.msPrimaryEntry = el.msBaseId;
				el.msBindCatVarName = "DescCat";
				el.msBindVarName = "DescEntry";
				el.mbUnsetInMap = bUnset;
				el.mbExistsInLang = false;
				AddUnique(el);
			}
		}

		bool bHasInsCat = false, bHasInsEnt = false;
		tString sInsCat = GetUserVarValue(pUE, _W("DescInsaneCat"), bHasInsCat);
		tString sInsEnt = GetUserVarValue(pUE, _W("DescInsaneEntry"), bHasInsEnt);
		if(!sInsCat.empty() && !sInsEnt.empty())
		{
			cLangDetectedElement el;
			el.mKind = cLangDetectedElement::eKind_Examine;
			el.msSourceObject = sEntName + " (Insane)";
			el.msCategory = sInsCat;
			el.msBaseId = sInsEnt;
			el.msPrimaryEntry = sInsEnt;
			el.mbUnsetInMap = false;
			el.mbExistsInLang = false;
			AddUnique(el);
		}

		// Emotion Stone TextCat/TextEntry (Entity, not Area)
		if(lType == eEditorEntityType_Entity && bHasTextCat && bHasTextEntry && !sTextCat.empty() && !sTextEntry.empty())
		{
			cLangDetectedElement el;
			el.mKind = cLangDetectedElement::eKind_EmotionStone;
			el.msSourceObject = sEntName;
			el.msCategory = sTextCat;
			el.msBaseId = sTextEntry;
			el.msPrimaryEntry = sTextEntry;
			el.mbUnsetInMap = false;
			el.mbExistsInLang = false;
			AddUnique(el);
		}
	}
}

void cLangEditorWindow::ScanHpsScriptFile(const tWString& asHpsPath)
{
	tString sCode;
	if(!ReadWholeFile8(asHpsPath, sCode) || sCode.empty())
		return;

	tString sSrcName = cString::To8Char(cString::GetFileNameW(asHpsPath));

	auto AddUniqueScript = [this](const cLangDetectedElement& aEl)
	{
		for(size_t i = 0; i < mvAllDetected.size(); ++i)
		{
			if(mvAllDetected[i].msCategory == aEl.msCategory &&
			   mvAllDetected[i].msPrimaryEntry == aEl.msPrimaryEntry)
				return;
		}
		mvAllDetected.push_back(aEl);
	};

	std::vector< std::vector<tString> > vCalls;

	// SetMessage("Cat", "Entry", fTime)
	ExtractScriptCallStringArgs(sCode, "SetMessage", vCalls);
	for(size_t i = 0; i < vCalls.size(); ++i)
	{
		if(vCalls[i].size() >= 2 && !vCalls[i][0].empty() && !vCalls[i][1].empty())
		{
			cLangDetectedElement el;
			el.mKind = cLangDetectedElement::eKind_ScriptMessage;
			el.msSourceObject = sSrcName;
			el.msCategory = vCalls[i][0];
			el.msBaseId = vCalls[i][1];
			el.msPrimaryEntry = vCalls[i][1];
			el.mbUnsetInMap = false;
			el.mbExistsInLang = false;
			AddUniqueScript(el);
		}
	}

	// AddQuest("Name", "Entry") -> Journal: Quest_<Entry>_Text
	vCalls.clear();
	ExtractScriptCallStringArgs(sCode, "AddQuest", vCalls);
	for(size_t i = 0; i < vCalls.size(); ++i)
	{
		if(vCalls[i].size() >= 2 && !vCalls[i][1].empty())
		{
			cLangDetectedElement el;
			el.mKind = cLangDetectedElement::eKind_Quest;
			el.msSourceObject = sSrcName;
			el.msCategory = "Journal";
			el.msBaseId = vCalls[i][1];
			el.msPrimaryEntry = "Quest_" + vCalls[i][1] + "_Text";
			el.mbUnsetInMap = false;
			el.mbExistsInLang = false;
			AddUniqueScript(el);
		}
	}

	// GiveHint("Name", "Cat", "Entry", fTime)
	vCalls.clear();
	ExtractScriptCallStringArgs(sCode, "GiveHint", vCalls);
	for(size_t i = 0; i < vCalls.size(); ++i)
	{
		if(vCalls[i].size() >= 3 && !vCalls[i][1].empty() && !vCalls[i][2].empty())
		{
			cLangDetectedElement el;
			el.mKind = cLangDetectedElement::eKind_ScriptHint;
			el.msSourceObject = sSrcName;
			el.msCategory = vCalls[i][1];
			el.msBaseId = vCalls[i][2];
			el.msPrimaryEntry = vCalls[i][2];
			el.mbUnsetInMap = false;
			el.mbExistsInLang = false;
			AddUniqueScript(el);
		}
	}

	// SetDeathHint("Cat", "Entry")
	vCalls.clear();
	ExtractScriptCallStringArgs(sCode, "SetDeathHint", vCalls);
	for(size_t i = 0; i < vCalls.size(); ++i)
	{
		if(vCalls[i].size() >= 2 && !vCalls[i][0].empty() && !vCalls[i][1].empty())
		{
			cLangDetectedElement el;
			el.mKind = cLangDetectedElement::eKind_ScriptDeathHint;
			el.msSourceObject = sSrcName;
			el.msCategory = vCalls[i][0];
			el.msBaseId = vCalls[i][1];
			el.msPrimaryEntry = vCalls[i][1];
			el.mbUnsetInMap = false;
			el.mbExistsInLang = false;
			AddUniqueScript(el);
		}
	}

	// AddNote("NameAndText", "Icon") -> Journal: Note_<ID>_Name / _Text
	vCalls.clear();
	ExtractScriptCallStringArgs(sCode, "AddNote", vCalls);
	for(size_t i = 0; i < vCalls.size(); ++i)
	{
		if(vCalls[i].size() >= 1 && !vCalls[i][0].empty())
		{
			cLangDetectedElement el;
			el.mKind = cLangDetectedElement::eKind_Note;
			el.msSourceObject = sSrcName;
			el.msCategory = "Journal";
			el.msBaseId = vCalls[i][0];
			el.msTitleEntry = "Note_" + el.msBaseId + "_Name";
			el.msPrimaryEntry = "Note_" + el.msBaseId + "_Text";
			el.mbUnsetInMap = false;
			el.mbExistsInLang = false;
			AddUniqueScript(el);
		}
	}

	// AddDiary("NameAndText", "Icon") -> Journal: Diary_<ID>_Name1 / _Text1
	vCalls.clear();
	ExtractScriptCallStringArgs(sCode, "AddDiary", vCalls);
	for(size_t i = 0; i < vCalls.size(); ++i)
	{
		if(vCalls[i].size() >= 1 && !vCalls[i][0].empty())
		{
			cLangDetectedElement el;
			el.mKind = cLangDetectedElement::eKind_Diary;
			el.msSourceObject = sSrcName;
			el.msCategory = "Journal";
			el.msBaseId = vCalls[i][0];
			el.msTitleEntry = "Diary_" + el.msBaseId + "_Name1";
			el.msPrimaryEntry = "Diary_" + el.msBaseId + "_Text1";
			el.mbUnsetInMap = false;
			el.mbExistsInLang = false;
			AddUniqueScript(el);
		}
	}
}

void cLangEditorWindow::UpdateDetectedExistsFlags()
{
	for(size_t i = 0; i < mvAllDetected.size(); ++i)
	{
		cLangDetectedElement& el = mvAllDetected[i];
		if(el.mbUnsetInMap)
		{
			el.mbExistsInLang = false;
			continue;
		}
		bool bPrimary = EntryExists(el.msCategory, el.msPrimaryEntry);
		bool bTitle = el.msTitleEntry.empty() ? true : EntryExists(el.msCategory, el.msTitleEntry);
		el.mbExistsInLang = (bPrimary && bTitle);
	}
}

void cLangEditorWindow::RebuildDetectedList()
{
	mvFilteredDetected.clear();
	if(mpLstDetected == NULL) return;
	mpLstDetected->ClearItems();

	int lFilter = mpCmbDetFilter ? mpCmbDetFilter->GetSelectedItem() : 0;
	int lMissingCount = 0;

	for(size_t i = 0; i < mvAllDetected.size(); ++i)
	{
		const cLangDetectedElement& el = mvAllDetected[i];
		if(!el.mbExistsInLang) ++lMissingCount;

		bool bShow = true;
		if(lFilter == 1) // Missing / Unset Only
			bShow = !el.mbExistsInLang;
		else if(lFilter == 2) // Notes & Diaries
			bShow = (el.mKind == cLangDetectedElement::eKind_Note || el.mKind == cLangDetectedElement::eKind_Diary);
		else if(lFilter == 3) // Items & Keys
			bShow = (el.mKind == cLangDetectedElement::eKind_Item);
		else if(lFilter == 4) // Doors & Areas
			bShow = (el.mKind == cLangDetectedElement::eKind_LevelDoor ||
					 el.mKind == cLangDetectedElement::eKind_DoorLocked ||
					 el.mKind == cLangDetectedElement::eKind_Examine ||
					 el.mKind == cLangDetectedElement::eKind_Sign ||
					 el.mKind == cLangDetectedElement::eKind_EmotionStone);
		else if(lFilter == 5) // Script Calls
			bShow = (el.mKind == cLangDetectedElement::eKind_Quest ||
					 el.mKind == cLangDetectedElement::eKind_ScriptMessage ||
					 el.mKind == cLangDetectedElement::eKind_ScriptHint ||
					 el.mKind == cLangDetectedElement::eKind_ScriptDeathHint);

		if(!bShow) continue;

		tString sBadge = el.mbUnsetInMap ? "[UNSET]" : (el.mbExistsInLang ? "[OK]" : "[NEW]");
		tString sRow = sBadge + " [" + GetDetectedKindTag(el.mKind) + "] " + el.msBaseId;
		if(!el.msSourceObject.empty() && el.msSourceObject != el.msBaseId)
			sRow += " (" + el.msSourceObject + ")";

		mvFilteredDetected.push_back((int)i);
		mpLstDetected->AddItem(cString::To16Char(sRow));
	}

	if(mpLblMapCount)
	{
		char buf[64];
		if(lMissingCount > 0)
			sprintf(buf, "%d found (%d new)", (int)mvAllDetected.size(), lMissingCount);
		else
			sprintf(buf, "%d found", (int)mvAllDetected.size());
		mpLblMapCount->SetText(cString::To16Char(buf));
	}
}

void cLangEditorWindow::ActivateDetectedElement(int alDetIdx)
{
	if(alDetIdx < 0 || alDetIdx >= (int)mvAllDetected.size()) return;
	cLangDetectedElement& el = mvAllDetected[alDetIdx];

	// If entity variable is unset in the Level Editor, auto-bind it right now!
	if(el.mbUnsetInMap && !el.msBindVarName.empty())
	{
		iToolhubHost* pHost = mpEditor->GetToolhubHost();
		iEditorBase* pLevelEd = pHost ? pHost->GetToolhubEditor(0) : NULL;
		if(pLevelEd && pLevelEd->GetEditorWorld())
		{
			tEntityWrapperMap& mapEnts = pLevelEd->GetEditorWorld()->GetEntities();
			for(tEntityWrapperMapIt it = mapEnts.begin(); it != mapEnts.end(); ++it)
			{
				iEntityWrapper* pEnt = it->second;
				if(pEnt && pEnt->GetName() == el.msSourceObject &&
				   (pEnt->GetTypeID() == eEditorEntityType_Entity || pEnt->GetTypeID() == eEditorEntityType_Area))
				{
					iEntityWrapperUserDefinedEntity* pUE = static_cast<iEntityWrapperUserDefinedEntity*>(pEnt);
					if(!el.msBindCatVarName.empty())
						pUE->SetVar(cString::To16Char(el.msBindCatVarName), cString::To16Char(el.msCategory));
					pUE->SetVar(cString::To16Char(el.msBindVarName), cString::To16Char(el.msBaseId));
					pLevelEd->GetEditorWorld()->IncModifications();
					pLevelEd->SetLayoutNeedsUpdate(true);
					el.mbUnsetInMap = false;
					break;
				}
			}
		}
	}

	// Ensure category and entries exist in .lang
	CommitEditorToModel();
	int lCat = EnsureCategory(el.msCategory);
	bool bCreated = false;
	if(!el.msTitleEntry.empty() && FindEntry(lCat, el.msTitleEntry) < 0)
	{
		EnsureEntry(lCat, el.msTitleEntry, el.msBaseId);
		bCreated = true;
	}
	if(FindEntry(lCat, el.msPrimaryEntry) < 0)
	{
		EnsureEntry(lCat, el.msPrimaryEntry, "");
		bCreated = true;
	}
	if(bCreated) mbModified = true;

	UpdateDetectedExistsFlags();
	RebuildDetectedList();
	SelectEntryByName(el.msCategory, el.msPrimaryEntry);

	if(bCreated)
		SetStatus(_W("Added ") + Utf8ToWString(el.msCategory + "/" + el.msBaseId) + _W(" - ready to write!"), false, true);
	else
		SetStatus(_W("Opened ") + Utf8ToWString(el.msCategory + "/" + el.msBaseId));
}

void cLangEditorWindow::AddAllMissingDetected()
{
	if(mbRawXmlMode)
	{
		tWString sErr;
		if(!ParseXmlStringToModel(GetEditorPlainText(), sErr))
		{
			SetStatus(_W("Fix XML syntax before adding missing entries: ") + sErr, true);
			return;
		}
		UpdateDetectedExistsFlags();
	}
	else
	{
		CommitEditorToModel();
	}
	int lAdded = 0;
	int lBound = 0;

	iToolhubHost* pHost = mpEditor->GetToolhubHost();
	iEditorBase* pLevelEd = pHost ? pHost->GetToolhubEditor(0) : NULL;

	for(size_t i = 0; i < mvAllDetected.size(); ++i)
	{
		cLangDetectedElement& el = mvAllDetected[i];
		if(el.mbExistsInLang) continue;

		if(el.mbUnsetInMap && !el.msBindVarName.empty() && pLevelEd && pLevelEd->GetEditorWorld())
		{
			tEntityWrapperMap& mapEnts = pLevelEd->GetEditorWorld()->GetEntities();
			for(tEntityWrapperMapIt it = mapEnts.begin(); it != mapEnts.end(); ++it)
			{
				iEntityWrapper* pEnt = it->second;
				if(pEnt && pEnt->GetName() == el.msSourceObject &&
				   (pEnt->GetTypeID() == eEditorEntityType_Entity || pEnt->GetTypeID() == eEditorEntityType_Area))
				{
					iEntityWrapperUserDefinedEntity* pUE = static_cast<iEntityWrapperUserDefinedEntity*>(pEnt);
					if(!el.msBindCatVarName.empty())
						pUE->SetVar(cString::To16Char(el.msBindCatVarName), cString::To16Char(el.msCategory));
					pUE->SetVar(cString::To16Char(el.msBindVarName), cString::To16Char(el.msBaseId));
					pLevelEd->GetEditorWorld()->IncModifications();
					pLevelEd->SetLayoutNeedsUpdate(true);
					el.mbUnsetInMap = false;
					++lBound;
					break;
				}
			}
		}

		int lCat = EnsureCategory(el.msCategory);
		bool bDidAdd = false;
		if(!el.msTitleEntry.empty() && FindEntry(lCat, el.msTitleEntry) < 0)
		{
			EnsureEntry(lCat, el.msTitleEntry, el.msBaseId);
			bDidAdd = true;
		}
		if(FindEntry(lCat, el.msPrimaryEntry) < 0)
		{
			EnsureEntry(lCat, el.msPrimaryEntry, "");
			bDidAdd = true;
		}
		if(bDidAdd)
		{
			++lAdded;
			mbModified = true;
		}
	}

	UpdateDetectedExistsFlags();
	RebuildCategoryList();
	RebuildEntryList();
	if(mbRawXmlMode)
	{
		mvUndoStack.clear();
		mvRedoStack.clear();
		SetEditorPlainText(SerializeModelToXml());
	}
	else
		LoadSelectedItemIntoEditor();
	RebuildDetectedList();
	UpdateHeaderAndStatus();

	if(lAdded > 0)
	{
		tWString sMsg = _W("Added ") + cString::ToStringW(lAdded) + _W(" missing entries from map & script");
		if(lBound > 0)
			sMsg += _W(" (and auto-bound ") + cString::ToStringW(lBound) + _W(" map entities!)");
		SetStatus(sMsg, false, true);
	}
	else
	{
		SetStatus(_W("All detected map & script elements are already in your .lang file!"));
	}
}

//--------------------------------------------------------------------
// Word-Wrapped Plain-Text Canvas Engine
//--------------------------------------------------------------------

void cLangEditorWindow::SetEditorPlainText(const tString& asPlain)
{
	mvLines.clear();
	tString sClean = SanitizeForAmnesia(asPlain);
	size_t lPos = 0;
	while(true)
	{
		size_t lNl = sClean.find('\n', lPos);
		if(lNl == tString::npos)
		{
			mvLines.push_back(sClean.substr(lPos));
			break;
		}
		mvLines.push_back(sClean.substr(lPos, lNl - lPos));
		lPos = lNl + 1;
	}
	if(mvLines.empty()) mvLines.push_back("");

	mlCursorLine = 0;
	mlCursorCol = 0;
	ClearSelection();
	mlScrollVisLine = 0;
	RebuildWrappedLines();
	UpdateScrollbar();
}

tString cLangEditorWindow::GetEditorPlainText() const
{
	tString out;
	for(size_t i = 0; i < mvLines.size(); ++i)
	{
		if(i > 0) out.push_back('\n');
		out += mvLines[i];
	}
	return out;
}

iFontData* cLangEditorWindow::GetActiveCanvasFont() const
{
	return (mbRawXmlMode && mpCodeFont) ? mpCodeFont : mpEditorFont;
}

float cLangEditorWindow::GetCanvasGutterWidth() const
{
	return mbRawXmlMode ? 48.0f : 0.0f;
}

float cLangEditorWindow::GetLineHeight() const
{
	return mfFontSize + 6.0f;
}

float cLangEditorWindow::MeasureSubstr(const tString& asLine, int alStart, int alLen) const
{
	iFontData* pFont = GetActiveCanvasFont();
	if(pFont == NULL || alLen <= 0 || alStart >= (int)asLine.size())
		return 0.0f;
	int lSafeLen = cMath::Min(alLen, (int)asLine.size() - alStart);
	if(lSafeLen <= 0) return 0.0f;
	tWString wSub = Utf8ToWString(asLine.substr((size_t)alStart, (size_t)lSafeLen));
	return pFont->GetLength(cVector2f(mfFontSize, mfFontSize), wSub.c_str());
}

void cLangEditorWindow::RebuildWrappedLines()
{
	mvWrapLines.clear();
	float fGutter = GetCanvasGutterWidth();
	float fMaxW = mpTextCanvas ? (mpTextCanvas->GetSize().x - fGutter - 24.0f) : 400.0f;
	if(fMaxW < 80.0f) fMaxW = 80.0f;
	mfLastWrapWidth = fMaxW;

	iFontData* pFont = GetActiveCanvasFont();
	int lPageNum = 1;
	for(int i = 0; i < (int)mvLines.size(); ++i)
	{
		const tString& sLine = mvLines[i];
		if(!mbRawXmlMode && ToLowerAscii(TrimAscii(sLine)) == "[new_page]")
		{
			++lPageNum;
			cLangWrapLine wl;
			wl.mlLine = i;
			wl.mlColStart = 0;
			wl.mlColLen = (int)sLine.size();
			wl.mbIsPageBreak = true;
			wl.mlPageNumber = lPageNum;
			mvWrapLines.push_back(wl);
			continue;
		}

		if(sLine.empty() || pFont == NULL)
		{
			cLangWrapLine wl;
			wl.mlLine = i;
			wl.mlColStart = 0;
			wl.mlColLen = (int)sLine.size();
			wl.mbIsPageBreak = false;
			wl.mlPageNumber = lPageNum;
			mvWrapLines.push_back(wl);
			continue;
		}

		int lPos = 0;
		int lTotal = (int)sLine.size();
		while(lPos < lTotal)
		{
			int lRem = lTotal - lPos;
			if(MeasureSubstr(sLine, lPos, lRem) <= fMaxW)
			{
				cLangWrapLine wl;
				wl.mlLine = i;
				wl.mlColStart = lPos;
				wl.mlColLen = lRem;
				wl.mbIsPageBreak = false;
				wl.mlPageNumber = lPageNum;
				mvWrapLines.push_back(wl);
				break;
			}

			// Binary search max chars that fit on one visual line
			int lo = 1, hi = lRem;
			while(lo < hi)
			{
				int mid = (lo + hi + 1) / 2;
				if(MeasureSubstr(sLine, lPos, mid) <= fMaxW)
					lo = mid;
				else
					hi = mid - 1;
			}

			int lTake = lo;
			// Never split in the middle of a UTF-8 multibyte sequence
			while(lTake > 1 && lPos + lTake < lTotal && (((unsigned char)sLine[lPos + lTake]) & 0xC0) == 0x80)
				--lTake;
			if(lPos + lTake < lTotal && (((unsigned char)sLine[lPos + lTake]) & 0xC0) == 0x80)
				lTake = NextUtf8Col(sLine, lPos) - lPos;
			// Prefer breaking at last space for clean word-wrap
			if(lPos + lTake < lTotal)
			{
				int lSpace = -1;
				for(int k = lTake; k >= 1; --k)
				{
					if(sLine[lPos + k - 1] == ' ')
					{
						lSpace = k;
						break;
					}
				}
				if(lSpace > 0)
					lTake = lSpace;
			}
			if(lTake < 1) lTake = NextUtf8Col(sLine, lPos) - lPos;

			cLangWrapLine wl;
			wl.mlLine = i;
			wl.mlColStart = lPos;
			wl.mlColLen = lTake;
			wl.mbIsPageBreak = false;
			wl.mlPageNumber = lPageNum;
			mvWrapLines.push_back(wl);
			lPos += lTake;
		}
	}

	if(mvWrapLines.empty())
	{
		cLangWrapLine wl = { 0, 0, 0, false, 1 };
		mvWrapLines.push_back(wl);
	}
}

void cLangEditorWindow::ClampCursor()
{
	if(mvLines.empty()) mvLines.push_back("");
	mlCursorLine = cMath::Clamp(mlCursorLine, 0, (int)mvLines.size() - 1);
	mlCursorCol  = cMath::Clamp(mlCursorCol, 0, (int)mvLines[mlCursorLine].size());
}

int cLangEditorWindow::FindVisualLineForCursor(int alLine, int alCol) const
{
	int lLastForLine = 0;
	for(int v = 0; v < (int)mvWrapLines.size(); ++v)
	{
		const cLangWrapLine& wl = mvWrapLines[v];
		if(wl.mlLine == alLine)
		{
			lLastForLine = v;
			bool bIsLastSegOfLine = (v + 1 >= (int)mvWrapLines.size() || mvWrapLines[v + 1].mlLine != alLine);
			if(alCol >= wl.mlColStart && (alCol < wl.mlColStart + wl.mlColLen || (bIsLastSegOfLine && alCol <= wl.mlColStart + wl.mlColLen)))
				return v;
		}
	}
	return lLastForLine;
}

void cLangEditorWindow::EnsureCursorVisible()
{
	if(mpTextCanvas == NULL) return;
	int lVis = FindVisualLineForCursor(mlCursorLine, mlCursorCol);
	int lVisRows = cMath::Max(1, (int)((mpTextCanvas->GetSize().y - 12.0f) / GetLineHeight()));
	if(lVis < mlScrollVisLine)
		mlScrollVisLine = lVis;
	else if(lVis >= mlScrollVisLine + lVisRows)
		mlScrollVisLine = lVis - lVisRows + 1;
	int lMaxScroll = cMath::Max(0, (int)mvWrapLines.size() - lVisRows);
	mlScrollVisLine = cMath::Clamp(mlScrollVisLine, 0, lMaxScroll);
	UpdateScrollbar();
}

void cLangEditorWindow::UpdateScrollbar()
{
	if(mpVSlider == NULL || mpTextCanvas == NULL) return;
	int lVisRows = cMath::Max(1, (int)((mpTextCanvas->GetSize().y - 12.0f) / GetLineHeight()));
	int lMaxScroll = cMath::Max(0, (int)mvWrapLines.size() - lVisRows);
	mlScrollVisLine = cMath::Clamp(mlScrollVisLine, 0, lMaxScroll);
	mpVSlider->SetMaxValue(lMaxScroll);
	mpVSlider->SetBarValueSize(lVisRows);
	mpVSlider->SetValue(mlScrollVisLine, false);
}

void cLangEditorWindow::ClearSelection()
{
	mbHasSelection = false;
	mlSelAnchorLine = mlCursorLine;
	mlSelAnchorCol = mlCursorCol;
}

bool cLangEditorWindow::HasSelection() const
{
	return mbHasSelection && (mlSelAnchorLine != mlCursorLine || mlSelAnchorCol != mlCursorCol);
}

void cLangEditorWindow::GetOrderedSelection(int& lSL, int& lSC, int& lEL, int& lEC) const
{
	if(mlSelAnchorLine < mlCursorLine || (mlSelAnchorLine == mlCursorLine && mlSelAnchorCol <= mlCursorCol))
	{
		lSL = mlSelAnchorLine; lSC = mlSelAnchorCol;
		lEL = mlCursorLine;    lEC = mlCursorCol;
	}
	else
	{
		lSL = mlCursorLine;    lSC = mlCursorCol;
		lEL = mlSelAnchorLine; lEC = mlSelAnchorCol;
	}
}

tString cLangEditorWindow::GetSelectedText() const
{
	if(!HasSelection()) return "";
	int lSL, lSC, lEL, lEC;
	GetOrderedSelection(lSL, lSC, lEL, lEC);
	if(lSL == lEL)
		return mvLines[lSL].substr((size_t)lSC, (size_t)(lEC - lSC));

	tString out = mvLines[lSL].substr((size_t)lSC);
	for(int i = lSL + 1; i < lEL; ++i)
	{
		out.push_back('\n');
		out += mvLines[i];
	}
	out.push_back('\n');
	out += mvLines[lEL].substr(0, (size_t)lEC);
	return out;
}

void cLangEditorWindow::DeleteSelection()
{
	if(!HasSelection()) return;
	int lSL, lSC, lEL, lEC;
	GetOrderedSelection(lSL, lSC, lEL, lEC);
	tString sBefore = mvLines[lSL].substr(0, (size_t)lSC);
	tString sAfter  = mvLines[lEL].substr((size_t)lEC);
	mvLines[lSL] = sBefore + sAfter;
	if(lEL > lSL)
		mvLines.erase(mvLines.begin() + lSL + 1, mvLines.begin() + lEL + 1);
	mlCursorLine = lSL;
	mlCursorCol  = lSC;
	ClearSelection();
}

void cLangEditorWindow::PushUndoState()
{
	cLangUndoState st;
	st.mvLines = mvLines;
	st.mlCursorLine = mlCursorLine;
	st.mlCursorCol = mlCursorCol;
	mvUndoStack.push_back(st);
	if((int)mvUndoStack.size() > kMaxUndo)
		mvUndoStack.erase(mvUndoStack.begin());
	mvRedoStack.clear();
}

void cLangEditorWindow::Undo()
{
	if(mvUndoStack.empty()) return;
	cLangUndoState cur;
	cur.mvLines = mvLines;
	cur.mlCursorLine = mlCursorLine;
	cur.mlCursorCol = mlCursorCol;
	mvRedoStack.push_back(cur);

	cLangUndoState prev = mvUndoStack.back();
	mvUndoStack.pop_back();
	mvLines = prev.mvLines;
	mlCursorLine = prev.mlCursorLine;
	mlCursorCol = prev.mlCursorCol;
	ClearSelection();
	ClampCursor();
	RebuildWrappedLines();
	EnsureCursorVisible();
	CommitEditorToModel();
}

void cLangEditorWindow::Redo()
{
	if(mvRedoStack.empty()) return;
	cLangUndoState cur;
	cur.mvLines = mvLines;
	cur.mlCursorLine = mlCursorLine;
	cur.mlCursorCol = mlCursorCol;
	mvUndoStack.push_back(cur);

	cLangUndoState nxt = mvRedoStack.back();
	mvRedoStack.pop_back();
	mvLines = nxt.mvLines;
	mlCursorLine = nxt.mlCursorLine;
	mlCursorCol = nxt.mlCursorCol;
	ClearSelection();
	ClampCursor();
	RebuildWrappedLines();
	EnsureCursorVisible();
	CommitEditorToModel();
}

void cLangEditorWindow::InsertTextAtCursor(const tString& asText)
{
	if(!mbRawXmlMode && mlSelectedDisplayIdx < 0) return;

	tString sClean = SanitizeForAmnesia(asText);
	PushUndoState();
	if(HasSelection())
		DeleteSelection();
	ClampCursor();

	tString sBefore = mvLines[mlCursorLine].substr(0, (size_t)mlCursorCol);
	tString sAfter  = mvLines[mlCursorLine].substr((size_t)mlCursorCol);

	std::vector<tString> vParts;
	size_t p = 0;
	while(true)
	{
		size_t nl = sClean.find('\n', p);
		if(nl == tString::npos)
		{
			vParts.push_back(sClean.substr(p));
			break;
		}
		vParts.push_back(sClean.substr(p, nl - p));
		p = nl + 1;
	}

	if(vParts.size() == 1)
	{
		mvLines[mlCursorLine] = sBefore + vParts[0] + sAfter;
		mlCursorCol += (int)vParts[0].size();
	}
	else
	{
		mvLines[mlCursorLine] = sBefore + vParts[0];
		for(size_t i = 1; i + 1 < vParts.size(); ++i)
			mvLines.insert(mvLines.begin() + mlCursorLine + (int)i, vParts[i]);
		tString sLast = vParts.back();
		mvLines.insert(mvLines.begin() + mlCursorLine + (int)vParts.size() - 1, sLast + sAfter);
		mlCursorLine += (int)vParts.size() - 1;
		mlCursorCol = (int)sLast.size();
	}

	ClearSelection();
	RebuildWrappedLines();
	EnsureCursorVisible();
	CommitEditorToModel();
}

void cLangEditorWindow::ScreenPosToCursor(const cVector2f& avGlobalPos, int& alOutLine, int& alOutCol) const
{
	cVector3f vOrigin = mpTextCanvas->GetGlobalPosition();
	float fLineH = GetLineHeight();
	int lVisIdx = mlScrollVisLine + (int)((avGlobalPos.y - (vOrigin.y + 8.0f)) / fLineH);
	lVisIdx = cMath::Clamp(lVisIdx, 0, (int)mvWrapLines.size() - 1);

	const cLangWrapLine& wl = mvWrapLines[lVisIdx];
	alOutLine = wl.mlLine;

	float fRelX = avGlobalPos.x - (vOrigin.x + GetCanvasGutterWidth() + 12.0f);
	if(fRelX <= 0.0f || wl.mlColLen <= 0)
	{
		alOutCol = wl.mlColStart;
		return;
	}

	const tString& sLine = mvLines[wl.mlLine];
	float fPrev = 0.0f;
	int lSegEnd = wl.mlColStart + wl.mlColLen;
	int lPos = wl.mlColStart;
	while(lPos < lSegEnd)
	{
		int lNext = cMath::Min(lSegEnd, NextUtf8Col(sLine, lPos));
		float fCur = MeasureSubstr(sLine, wl.mlColStart, lNext - wl.mlColStart);
		if(fRelX < (fPrev + fCur) * 0.5f)
		{
			alOutCol = lPos;
			return;
		}
		fPrev = fCur;
		lPos = lNext;
	}
	alOutCol = lSegEnd;
}

void cLangEditorWindow::DrawTextCanvas()
{
	iFontData* pFont = GetActiveCanvasFont();
	if(mpTextCanvas == NULL || pFont == NULL || mpWhiteGfx == NULL)
		return;

	cVector3f vOrigin = mpTextCanvas->GetGlobalPosition();
	cVector2f vSize = mpTextCanvas->GetSize();
	float fGutter = GetCanvasGutterWidth();
	if(cMath::Abs((vSize.x - fGutter - 24.0f) - mfLastWrapWidth) > 2.0f)
		RebuildWrappedLines();

	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	float fZ = vOrigin.z + 0.5f;
	float fLineH = GetLineHeight();
	float fTextX = vOrigin.x + fGutter + 12.0f;
	float fTopY  = vOrigin.y + 8.0f;
	cVector2f vFontSz(mfFontSize, mfFontSize);

	// Line number gutter in Raw XML mode
	if(mbRawXmlMode && fGutter > 0.0f)
	{
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(vOrigin.x, vOrigin.y, fZ), cVector2f(fGutter, vSize.y), pal.mCodeGutterBG);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(vOrigin.x + fGutter, vOrigin.y, fZ + 0.05f), cVector2f(1.0f, vSize.y), pal.mBorderSubtle);
	}

	int lSelSL = 0, lSelSC = 0, lSelEL = 0, lSelEC = 0;
	bool bSel = HasSelection();
	if(bSel) GetOrderedSelection(lSelSL, lSelSC, lSelEL, lSelEC);

	int lCurVis = FindVisualLineForCursor(mlCursorLine, mlCursorCol);
	int lVisRows = (int)((vSize.y - 8.0f) / fLineH) + 2;
	int lFirstVis = cMath::Clamp(mlScrollVisLine, 0, (int)mvWrapLines.size() - 1);
	int lLastVis  = cMath::Min((int)mvWrapLines.size() - 1, lFirstVis + lVisRows);

	bool bFocused = (mpSet && mpSet->GetFocusedWidget() == mpTextCanvas);

	// Placeholder when empty (Visual Mode only)
	if(!mbRawXmlMode && mvLines.size() == 1 && mvLines[0].empty() && mlSelectedDisplayIdx >= 0)
	{
		mpSet->DrawFont(_W("Write or paste your note/message text here... (Enter = new line, auto-saved as [br])"),
						pFont, cVector3f(fTextX, fTopY + 2.0f, fZ + 0.4f), vFontSz, pal.mTextMuted);
	}

	const float fCodeLum = pal.mCodeBG.r * 0.299f + pal.mCodeBG.g * 0.587f + pal.mCodeBG.b * 0.114f;
	const bool bLight = (fCodeLum > 0.52f);
	cColor colXmlTag    = bLight ? cColor(0.10f, 0.35f, 0.78f, 1.0f) : cColor(0.45f, 0.72f, 1.00f, 1.0f);
	cColor colXmlString = bLight ? cColor(0.72f, 0.36f, 0.05f, 1.0f) : cColor(0.96f, 0.74f, 0.42f, 1.0f);
	cColor colLangTag   = bLight ? cColor(0.08f, 0.52f, 0.42f, 1.0f) : cColor(0.36f, 0.86f, 0.76f, 1.0f);

	for(int v = lFirstVis; v <= lLastVis; ++v)
	{
		const cLangWrapLine& wl = mvWrapLines[v];
		float fY = fTopY + (v - mlScrollVisLine) * fLineH;
		if(fY + fLineH < vOrigin.y || fY > vOrigin.y + vSize.y)
			continue;

		// Subtle active line highlight
		if(bFocused && v == lCurVis)
		{
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(vOrigin.x + fGutter + 2.0f, fY, fZ + 0.1f),
						   cVector2f(vSize.x - fGutter - 4.0f, fLineH), pal.mCodeActiveLine);
		}

		// Draw line number in gutter on first wrapped segment of each logical line
		if(mbRawXmlMode && wl.mlColStart == 0)
		{
			char lbuf[16];
			sprintf(lbuf, "%d", wl.mlLine + 1);
			cColor numCol = (wl.mlLine == mlCursorLine) ? pal.mTextPrimary : pal.mTextMuted;
			mpSet->DrawFont(cString::To16Char(lbuf), pFont,
							cVector3f(vOrigin.x + fGutter - 6.0f, fY + 2.0f, fZ + 0.3f),
							cVector2f(mfFontSize - 1.5f, mfFontSize - 1.5f), numCol, eFontAlign_Right);
		}

		// Visual Page Break divider for [new_page]
		if(wl.mbIsPageBreak)
		{
			cColor barCol(pal.mAccent.r, pal.mAccent.g, pal.mAccent.b, 0.22f);
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(vOrigin.x + 8.0f, fY + 2.0f, fZ + 0.15f),
						   cVector2f(vSize.x - 16.0f, fLineH - 4.0f), barCol);
			char pbuf[64];
			sprintf(pbuf, "----------  PAGE %d  ([new_page])  ----------", wl.mlPageNumber);
			mpSet->DrawFont(cString::To16Char(pbuf), pFont,
							cVector3f(vOrigin.x + vSize.x * 0.5f, fY + 2.0f, fZ + 0.4f),
							cVector2f(mfFontSize - 1.5f, mfFontSize - 1.5f), pal.mAccent, eFontAlign_Center);
		}
		else
		{
			const tString& sLine = mvLines[wl.mlLine];

			// Selection highlight rectangle
			if(bSel && wl.mlLine >= lSelSL && wl.mlLine <= lSelEL)
			{
				int lSegStart = wl.mlColStart;
				int lSegEnd   = wl.mlColStart + wl.mlColLen;
				int lA = (wl.mlLine == lSelSL) ? cMath::Max(lSegStart, lSelSC) : lSegStart;
				int lB = (wl.mlLine == lSelEL) ? cMath::Min(lSegEnd,   lSelEC) : lSegEnd;
				if(lB > lA || (wl.mlLine < lSelEL && lA == lSegEnd))
				{
					float fX1 = fTextX + MeasureSubstr(sLine, lSegStart, lA - lSegStart);
					float fX2 = fTextX + MeasureSubstr(sLine, lSegStart, lB - lSegStart);
					if(wl.mlLine < lSelEL && lB == lSegEnd) fX2 += 6.0f;
					if(fX2 > fX1)
					{
						cColor selCol(pal.mAccent.r, pal.mAccent.g, pal.mAccent.b, 0.32f);
						mpSet->DrawGfx(mpWhiteGfx, cVector3f(fX1, fY, fZ + 0.2f), cVector2f(fX2 - fX1, fLineH), selCol);
					}
				}
			}

			// Draw text segment (XML syntax highlighted in Raw XML mode; [voice ...] tinted in Visual mode)
			if(wl.mlColLen > 0)
			{
				tString sSeg = sLine.substr((size_t)wl.mlColStart, (size_t)wl.mlColLen);
				if(mbRawXmlMode)
				{
					float fDrawX = fTextX;
					size_t p = 0;
					while(p < sSeg.size())
					{
						size_t start = p;
						cColor segCol = pal.mTextPrimary;
						if(sSeg[p] == '<')
						{
							// Highlight XML tag up to '>' or '"'
							++p;
							while(p < sSeg.size() && sSeg[p] != '>' && sSeg[p] != '"') ++p;
							if(p < sSeg.size() && sSeg[p] == '>') ++p;
							segCol = colXmlTag;
						}
						else if(sSeg[p] == '"')
						{
							++p;
							while(p < sSeg.size() && sSeg[p] != '"') ++p;
							if(p < sSeg.size()) ++p;
							segCol = colXmlString;
						}
						else if(sSeg[p] == '>')
						{
							++p;
							segCol = colXmlTag;
						}
						else if(sSeg[p] == '[')
						{
							size_t rb = sSeg.find(']', p + 1);
							if(rb != tString::npos && (rb - p) <= 24)
							{
								p = rb + 1;
								segCol = colLangTag;
							}
							else
							{
								++p;
							}
						}
						else
						{
							while(p < sSeg.size() && sSeg[p] != '<' && sSeg[p] != '>' && sSeg[p] != '"' && sSeg[p] != '[')
								++p;
						}

						tWString wTok = Utf8ToWString(sSeg.substr(start, p - start));
						mpSet->DrawFont(wTok, pFont, cVector3f(fDrawX, fY + 2.0f, fZ + 0.4f), vFontSz, segCol);
						fDrawX += pFont->GetLength(vFontSz, wTok.c_str());
					}
				}
				else
				{
					cColor txtCol = pal.mTextPrimary;
					if(ToLowerAscii(sSeg).find("[voice") != tString::npos)
						txtCol = pal.mAccent;
					mpSet->DrawFont(Utf8ToWString(sSeg), pFont,
									cVector3f(fTextX, fY + 2.0f, fZ + 0.4f), vFontSz, txtCol);
				}
			}
		}

		// Caret
		if(bFocused && mbCaretVisible && v == lCurVis)
		{
			float fCaretX = fTextX;
			if(!wl.mbIsPageBreak)
				fCaretX += MeasureSubstr(mvLines[wl.mlLine], wl.mlColStart, mlCursorCol - wl.mlColStart);
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fCaretX, fY + 1.0f, fZ + 0.7f),
						   cVector2f(2.0f, fLineH - 2.0f), pal.mAccent);
		}
	}
}

void cLangEditorWindow::CopyToClipboard(const tString& asText)
{
#if USE_SDL2
	SDL_SetClipboardText(asText.c_str());
#endif
}

tString cLangEditorWindow::PasteFromClipboard()
{
#if USE_SDL2
	char* pText = SDL_GetClipboardText();
	if(pText)
	{
		tString sRes(pText);
		SDL_free(pText);
		return sRes;
	}
#endif
	return "";
}

void cLangEditorWindow::FocusTextCanvas()
{
	if(mpSet && mpTextCanvas)
	{
		mpSet->SetFocusedWidget(mpTextCanvas);
		mfCaretBlinkTimer = 0.0f;
		mbCaretVisible = true;
	}
}

//--------------------------------------------------------------------
// Modals: Add Entry & Add Category
//--------------------------------------------------------------------

void cLangEditorWindow::OpenAddEntryDialog()
{
	if(mpWinAddEntry) return;

	cVector2f vScreen = mpSet->GetVirtualSize();
	const float fW = 390.0f;
	const float fH = 216.0f;
	mpWinAddEntry = mpSet->CreateWidgetWindow(eWidgetWindowButtonFlag_ButtonClose,
		cVector3f((vScreen.x - fW) * 0.5f, (vScreen.y - fH) * 0.5f, 30.0f),
		cVector2f(fW, fH), _W("Add .lang Entry"), NULL);
	mpWinAddEntry->AddCallback(eGuiMessage_WindowClose, this, kGuiCallback(AddEntryCancel_Pressed));

	mpSet->CreateWidgetLabel(cVector3f(14, 34, 1), cVector2f(92, 16), _W("Entry Type:"), mpWinAddEntry);
	mpCmbNewEntryType = mpSet->CreateWidgetComboBox(cVector3f(110, 30, 1), cVector2f(264, 22), _W(""), mpWinAddEntry);
	for(int i = 0; i < glNewEntryTypeCount; ++i)
		mpCmbNewEntryType->AddItem(gsNewEntryTypes[i]);
	// Smart default based on current category
	int lDefType = 5;
	if(mlSelectedCat >= 0 && mlSelectedCat < (int)mvCategories.size())
	{
		tString sCat = mvCategories[mlSelectedCat].msName;
		if(sCat == "Journal") lDefType = 0;
		else if(sCat == "Inventory") lDefType = 2;
		else if(sCat == "Levels") lDefType = 4;
	}
	mpCmbNewEntryType->SetSelectedItem(lDefType, false, false);

	mpSet->CreateWidgetLabel(cVector3f(14, 68, 1), cVector2f(92, 16), _W("ID / Name:"), mpWinAddEntry);
	mpTxtNewEntryId = mpSet->CreateWidgetTextBox(cVector3f(110, 64, 1), cVector2f(264, 22), _W("MyNewEntry"), mpWinAddEntry);
	mpTxtNewEntryId->SetCallbackOnLostFocus(false);
	mpTxtNewEntryId->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(AddEntryConfirm_Pressed));

	mpSet->CreateWidgetLabel(cVector3f(14, 102, 1), cVector2f(92, 16), _W("Title (opt):"), mpWinAddEntry);
	mpTxtNewEntryTitle = mpSet->CreateWidgetTextBox(cVector3f(110, 98, 1), cVector2f(264, 22), _W(""), mpWinAddEntry);
	mpTxtNewEntryTitle->SetCallbackOnLostFocus(false);
	mpTxtNewEntryTitle->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(AddEntryConfirm_Pressed));

	cWidgetLabel* pHint = mpSet->CreateWidgetLabel(cVector3f(14, 130, 1), cVector2f(360, 32),
		_W("For Notes/Diaries/Items, Toolhub automatically creates both the Name/Title and Text/Desc entries in the right category!"), mpWinAddEntry);
	pHint->SetWordWrap(true);
	pHint->SetDefaultFontSize(cVector2f(11.5f, 11.5f));
	pHint->SetDefaultFontColor(cToolhubTheme::GetActivePalette().mTextMuted);

	mpBtnNewEntryCreate = mpSet->CreateWidgetButton(cVector3f(fW - 196, fH - 36, 1), cVector2f(90, 26), _W("Create"), mpWinAddEntry);
	mpBtnNewEntryCreate->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(AddEntryConfirm_Pressed));

	mpBtnNewEntryCancel = mpSet->CreateWidgetButton(cVector3f(fW - 100, fH - 36, 1), cVector2f(86, 26), _W("Cancel"), mpWinAddEntry);
	mpBtnNewEntryCancel->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(AddEntryCancel_Pressed));

	mpSet->SetFocusedWidget(mpTxtNewEntryId);
}

void cLangEditorWindow::CloseAddEntryDialog()
{
	mbPendingCloseAddEntry = false;
	if(mpWinAddEntry && mpSet)
	{
		mpSet->DestroyWidget(mpWinAddEntry, true);
		mpWinAddEntry = NULL;
		mpCmbNewEntryType = NULL;
		mpTxtNewEntryId = NULL;
		mpTxtNewEntryTitle = NULL;
		mpBtnNewEntryCreate = NULL;
		mpBtnNewEntryCancel = NULL;
	}
}

void cLangEditorWindow::OpenAddCategoryDialog()
{
	if(mpWinAddCat) return;

	cVector2f vScreen = mpSet->GetVirtualSize();
	const float fW = 340.0f;
	const float fH = 166.0f;
	mpWinAddCat = mpSet->CreateWidgetWindow(eWidgetWindowButtonFlag_ButtonClose,
		cVector3f((vScreen.x - fW) * 0.5f, (vScreen.y - fH) * 0.5f, 30.0f),
		cVector2f(fW, fH), _W("Add Category"), NULL);
	mpWinAddCat->AddCallback(eGuiMessage_WindowClose, this, kGuiCallback(AddCatCancel_Pressed));

	mpSet->CreateWidgetLabel(cVector3f(14, 34, 1), cVector2f(92, 16), _W("Preset:"), mpWinAddCat);
	mpCmbNewCatPreset = mpSet->CreateWidgetComboBox(cVector3f(108, 30, 1), cVector2f(216, 22), _W(""), mpWinAddCat);
	mpCmbNewCatPreset->AddItem(_W("(Custom Name Below)"));
	for(int i = 0; i < glPresetCategoryCount; ++i)
		mpCmbNewCatPreset->AddItem(cString::To16Char(gsPresetCategories[i]));
	mpCmbNewCatPreset->SetSelectedItem(0, false, false);

	mpSet->CreateWidgetLabel(cVector3f(14, 68, 1), cVector2f(92, 16), _W("Custom Name:"), mpWinAddCat);
	mpTxtNewCatName = mpSet->CreateWidgetTextBox(cVector3f(108, 64, 1), cVector2f(216, 22), _W("Messages"), mpWinAddCat);
	mpTxtNewCatName->SetCallbackOnLostFocus(false);
	mpTxtNewCatName->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(AddCatConfirm_Pressed));

	mpBtnNewCatCreate = mpSet->CreateWidgetButton(cVector3f(fW - 196, fH - 36, 1), cVector2f(90, 26), _W("Add"), mpWinAddCat);
	mpBtnNewCatCreate->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(AddCatConfirm_Pressed));

	mpBtnNewCatCancel = mpSet->CreateWidgetButton(cVector3f(fW - 100, fH - 36, 1), cVector2f(86, 26), _W("Cancel"), mpWinAddCat);
	mpBtnNewCatCancel->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(AddCatCancel_Pressed));

	mpSet->SetFocusedWidget(mpTxtNewCatName);
}

void cLangEditorWindow::CloseAddCategoryDialog()
{
	mbPendingCloseAddCat = false;
	if(mpWinAddCat && mpSet)
	{
		mpSet->DestroyWidget(mpWinAddCat, true);
		mpWinAddCat = NULL;
		mpCmbNewCatPreset = NULL;
		mpTxtNewCatName = NULL;
		mpBtnNewCatCreate = NULL;
		mpBtnNewCatCancel = NULL;
	}
}

//--------------------------------------------------------------------
// File Pickers
//--------------------------------------------------------------------

void cLangEditorWindow::OpenFilePicker()
{
	mvPickerLoadFiles.clear();
	tWStringList lstFilters;
	lstFilters.push_back(_W("*.lang"));
	mpEditor->ShowLoadFilePicker(mvPickerLoadFiles, msLastLangDir, this, kGuiCallback(OpenFilePicker_Callback), _W("Language Files"), lstFilters);
}

void cLangEditorWindow::SaveFilePicker()
{
	tWString sStartFile = msCurrentFile.empty() ? _W("extra_english.lang") : cString::GetFileNameW(msCurrentFile);
	msPickerSaveFile = sStartFile;
	mpSet->CreatePopUpSaveFilePicker(msPickerSaveFile, _W("Language Files"), _W("*.lang"), msLastLangDir, false, this, kGuiCallback(SaveFilePicker_Callback));
}

//--------------------------------------------------------------------
// GUI Callbacks
//--------------------------------------------------------------------

bool cLangEditorWindow::ConfirmDialog_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	int lAct = mlPendingConfirmAction;
	mlPendingConfirmAction = 0;
	if(aData.mlVal != 0) return true; // 0 == Yes

	if(lAct == 1)
	{
		NewFromTemplate();
	}
	else if(lAct == 2)
	{
		OpenFilePicker();
	}
	else if(lAct == 3)
	{
		if(mlSelectedCat >= 0 && mlSelectedCat < (int)mvCategories.size())
		{
			tString sDel = mvCategories[mlSelectedCat].msName;
			mvCategories.erase(mvCategories.begin() + mlSelectedCat);
			if(mlSelectedCat >= (int)mvCategories.size())
				mlSelectedCat = (int)mvCategories.size() - 1;
			mlSelectedDisplayIdx = 0;
			mbModified = true;
			RebuildCategoryList();
			RebuildEntryList();
			LoadSelectedItemIntoEditor();
			UpdateDetectedExistsFlags();
			RebuildDetectedList();
			UpdateHeaderAndStatus();
			SetStatus(_W("Removed category '") + Utf8ToWString(sDel) + _W("'"));
		}
	}
	else if(lAct == 4)
	{
		if(mlSelectedCat >= 0 && mlSelectedCat < (int)mvCategories.size() &&
		   mlSelectedDisplayIdx >= 0 && mlSelectedDisplayIdx < (int)mvDisplayItems.size())
		{
			const cLangDisplayItem item = mvDisplayItems[mlSelectedDisplayIdx];
			std::vector<cLangEntry>& v = mvCategories[mlSelectedCat].mvEntries;
			for(size_t i = v.size(); i > 0; --i)
			{
				if(v[i - 1].msName == item.msBodyEntry || (!item.msTitleEntry.empty() && v[i - 1].msName == item.msTitleEntry))
					v.erase(v.begin() + (i - 1));
			}
			mbModified = true;
			RebuildCategoryList();
			RebuildEntryList();
			LoadSelectedItemIntoEditor();
			UpdateDetectedExistsFlags();
			RebuildDetectedList();
			UpdateHeaderAndStatus();
			SetStatus(_W("Deleted entry '") + Utf8ToWString(item.msBaseId) + _W("'"));
		}
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, ConfirmDialog_Callback);

bool cLangEditorWindow::BtnNew_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbModified)
	{
		mlPendingConfirmAction = 1;
		mpEditor->ShowMessageBox(_W("Unsaved Changes"),
			_W("Discard unsaved changes and create a new .lang template?"),
			_W("Yes"), _W("Cancel"), this, kGuiCallback(ConfirmDialog_Callback));
		return true;
	}
	NewFromTemplate();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, BtnNew_Pressed);

bool cLangEditorWindow::BtnOpen_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbModified)
	{
		mlPendingConfirmAction = 2;
		mpEditor->ShowMessageBox(_W("Unsaved Changes"),
			_W("Discard unsaved changes and open another .lang file?"),
			_W("Yes"), _W("Cancel"), this, kGuiCallback(ConfirmDialog_Callback));
		return true;
	}
	OpenFilePicker();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, BtnOpen_Pressed);

bool cLangEditorWindow::BtnSave_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	SaveCurrentFile();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, BtnSave_Pressed);

bool cLangEditorWindow::BtnSaveAs_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	SaveFilePicker();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, BtnSaveAs_Pressed);

bool cLangEditorWindow::BtnScanMap_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	ScanMapAndScript();
	SetStatus(_W("Scanned live Level Editor map & .hps script (") + cString::ToStringW((int)mvAllDetected.size()) + _W(" elements found)"));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, BtnScanMap_Pressed);

bool cLangEditorWindow::BtnAddAllMissing_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	AddAllMissingDetected();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, BtnAddAllMissing_Pressed);

bool cLangEditorWindow::RawSwitch_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpRawSwitchFrame == NULL || mpWhiteGfx == NULL || mpEditorFont == NULL)
		return true;

	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	cVector3f vPos = mpRawSwitchFrame->GetGlobalPosition();
	cVector2f vSz  = mpRawSwitchFrame->GetSize();
	float fZ = vPos.z + 0.5f;
	float t = cMath::Clamp(mfRawSwitchAnim, 0.0f, 1.0f);

	// Recessed switch housing capsule (visually distinct from raised toolbar buttons)
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vPos.x, vPos.y, fZ), vSz, pal.mInputWell);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vPos.x, vPos.y, fZ + 0.05f), cVector2f(vSz.x, 1.0f), pal.mBorderStrong);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vPos.x, vPos.y + vSz.y - 1.0f, fZ + 0.05f), cVector2f(vSz.x, 1.0f), pal.mBorderStrong);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vPos.x, vPos.y, fZ + 0.05f), cVector2f(1.0f, vSz.y), pal.mBorderStrong);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vPos.x + vSz.x - 1.0f, vPos.y, fZ + 0.05f), cVector2f(1.0f, vSz.y), pal.mBorderStrong);

	// Center sliding toggle track
	const float fTrackW = 36.0f;
	const float fTrackH = 16.0f;
	const float fTrackX = vPos.x + 56.0f;
	const float fTrackY = vPos.y + (vSz.y - fTrackH) * 0.5f;

	cColor trackOff = pal.mbLightMode ? cColor(0.70f, 0.73f, 0.78f, 1.0f) : cColor(0.24f, 0.27f, 0.34f, 1.0f);
	cColor trackOn  = pal.mAccent;
	cColor trackCol(
		trackOff.r + (trackOn.r - trackOff.r) * t,
		trackOff.g + (trackOn.g - trackOff.g) * t,
		trackOff.b + (trackOn.b - trackOff.b) * t,
		1.0f);

	// Rounded pill track (center body + vertical bevel inset)
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fTrackX + 2.0f, fTrackY, fZ + 0.12f), cVector2f(fTrackW - 4.0f, fTrackH), trackCol);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fTrackX + 1.0f, fTrackY + 1.0f, fZ + 0.12f), cVector2f(fTrackW - 2.0f, fTrackH - 2.0f), trackCol);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fTrackX, fTrackY + 2.0f, fZ + 0.12f), cVector2f(fTrackW, fTrackH - 4.0f), trackCol);

	// Crisp sliding knob/thumb
	const float fKnobW = 14.0f;
	const float fKnobH = 12.0f;
	const float fKnobX = fTrackX + 2.0f + (fTrackW - fKnobW - 4.0f) * t;
	const float fKnobY = fTrackY + (fTrackH - fKnobH) * 0.5f;
	cColor knobCol = (pal.mbLightMode && t < 0.5f) ? cColor(1.0f, 1.0f, 1.0f, 1.0f) : cColor(0.96f, 0.97f, 0.99f, 1.0f);
	cColor knobShadow(0.05f, 0.06f, 0.08f, 0.35f);

	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fKnobX + 1.0f, fKnobY + 1.0f, fZ + 0.18f), cVector2f(fKnobW, fKnobH), knobShadow);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fKnobX + 1.0f, fKnobY, fZ + 0.22f), cVector2f(fKnobW - 2.0f, fKnobH), knobCol);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fKnobX, fKnobY + 1.0f, fZ + 0.22f), cVector2f(fKnobW, fKnobH - 2.0f), knobCol);

	// Left ("Visual") and Right ("Raw XML") mode labels
	cVector2f vLblSz(12.0f, 12.0f);
	float fLblY = vPos.y + (vSz.y - vLblSz.y) * 0.5f - 1.0f;
	cColor colVisual = !mbRawXmlMode ? pal.mAccent : pal.mTextMuted;
	cColor colRaw    =  mbRawXmlMode ? pal.mAccent : pal.mTextMuted;

	mpSet->DrawFont(_W("Visual"), mpEditorFont, cVector3f(vPos.x + 29.0f, fLblY, fZ + 0.25f), vLblSz, colVisual, eFontAlign_Center);
	mpSet->DrawFont(_W("Raw XML"), mpEditorFont, cVector3f(vPos.x + 127.0f, fLblY, fZ + 0.25f), vLblSz, colRaw, eFontAlign_Center);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, RawSwitch_OnDraw);

bool cLangEditorWindow::RawSwitch_MouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(!(aData.mlVal & eGuiMouseButton_Left) || mpRawSwitchFrame == NULL)
		return true;

	float fRelX = aData.mvPos.x - mpRawSwitchFrame->GetGlobalPosition().x;
	if(fRelX < 52.0f)
		SetRawXmlMode(false);
	else if(fRelX > 96.0f)
		SetRawXmlMode(true);
	else
		SetRawXmlMode(!mbRawXmlMode);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, RawSwitch_MouseDown);

bool cLangEditorWindow::BtnFormatXml_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(!mbRawXmlMode) return true;
	tWString sErr;
	if(!ParseXmlStringToModel(GetEditorPlainText(), sErr))
	{
		SetStatus(_W("Cannot format: ") + sErr, true);
		return true;
	}
	PushUndoState();
	SetEditorPlainText(SerializeModelToXml());
	mbModified = true;
	UpdateHeaderAndStatus();
	SetStatus(_W("XML validated and cleanly formatted!"), false, true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, BtnFormatXml_Pressed);

bool cLangEditorWindow::CategoryList_SelectionChange(iWidget* apWidget, const cGuiMessageData& aData)
{
	int lSel = mpLstCategories->GetSelectedItem();
	if(lSel < 0 || lSel >= (int)mvCategories.size()) return true;
	CommitEditorToModel();
	mlSelectedCat = lSel;
	mlSelectedDisplayIdx = 0;
	RebuildEntryList();
	LoadSelectedItemIntoEditor();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, CategoryList_SelectionChange);

bool cLangEditorWindow::BtnAddCat_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	OpenAddCategoryDialog();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, BtnAddCat_Pressed);

bool cLangEditorWindow::BtnDelCat_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mlSelectedCat < 0 || mlSelectedCat >= (int)mvCategories.size()) return true;
	const cLangCategory& cat = mvCategories[mlSelectedCat];
	mlPendingConfirmAction = 3;
	mpEditor->ShowMessageBox(_W("Delete Category"),
		_W("Delete category '") + Utf8ToWString(cat.msName) + _W("' and its ") +
		cString::ToStringW((int)cat.mvEntries.size()) + _W(" entries?"),
		_W("Delete"), _W("Cancel"), this, kGuiCallback(ConfirmDialog_Callback));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, BtnDelCat_Pressed);

bool cLangEditorWindow::EntrySearch_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	CommitEditorToModel();
	RebuildEntryList();
	LoadSelectedItemIntoEditor();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, EntrySearch_Changed);

bool cLangEditorWindow::EntryList_SelectionChange(iWidget* apWidget, const cGuiMessageData& aData)
{
	int lSel = mpLstEntries->GetSelectedItem();
	if(lSel < 0 || lSel >= (int)mvDisplayItems.size()) return true;
	CommitEditorToModel();
	mlSelectedDisplayIdx = lSel;
	LoadSelectedItemIntoEditor();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, EntryList_SelectionChange);

bool cLangEditorWindow::BtnAddEntry_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	OpenAddEntryDialog();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, BtnAddEntry_Pressed);

bool cLangEditorWindow::BtnDupEntry_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mlSelectedCat < 0 || mlSelectedCat >= (int)mvCategories.size() ||
	   mlSelectedDisplayIdx < 0 || mlSelectedDisplayIdx >= (int)mvDisplayItems.size())
		return true;

	CommitEditorToModel();
	const cLangDisplayItem item = mvDisplayItems[mlSelectedDisplayIdx];
	tString sNewBase = item.msBaseId + "_Copy";
	tString sTargetBody;

	if(item.mKind == cLangDisplayItem::ePair_Note)
	{
		int lT = FindEntry(mlSelectedCat, item.msTitleEntry);
		int lB = FindEntry(mlSelectedCat, item.msBodyEntry);
		EnsureEntry(mlSelectedCat, "Note_" + sNewBase + "_Name", lT >= 0 ? mvCategories[mlSelectedCat].mvEntries[lT].msPlainText : "");
		sTargetBody = "Note_" + sNewBase + "_Text";
		EnsureEntry(mlSelectedCat, sTargetBody, lB >= 0 ? mvCategories[mlSelectedCat].mvEntries[lB].msPlainText : "");
	}
	else if(item.mKind == cLangDisplayItem::ePair_Item)
	{
		int lT = FindEntry(mlSelectedCat, item.msTitleEntry);
		int lB = FindEntry(mlSelectedCat, item.msBodyEntry);
		EnsureEntry(mlSelectedCat, "ItemName_" + sNewBase, lT >= 0 ? mvCategories[mlSelectedCat].mvEntries[lT].msPlainText : "");
		sTargetBody = "ItemDesc_" + sNewBase;
		EnsureEntry(mlSelectedCat, sTargetBody, lB >= 0 ? mvCategories[mlSelectedCat].mvEntries[lB].msPlainText : "");
	}
	else if(item.mKind == cLangDisplayItem::ePair_Diary)
	{
		int lT = FindEntry(mlSelectedCat, item.msTitleEntry);
		int lB = FindEntry(mlSelectedCat, item.msBodyEntry);
		EnsureEntry(mlSelectedCat, "Diary_" + sNewBase + "_Name" + item.msDiaryNum, lT >= 0 ? mvCategories[mlSelectedCat].mvEntries[lT].msPlainText : "");
		sTargetBody = "Diary_" + sNewBase + "_Text" + item.msDiaryNum;
		EnsureEntry(mlSelectedCat, sTargetBody, lB >= 0 ? mvCategories[mlSelectedCat].mvEntries[lB].msPlainText : "");
	}
	else
	{
		int lB = FindEntry(mlSelectedCat, item.msBodyEntry);
		sTargetBody = item.msBodyEntry + "_Copy";
		EnsureEntry(mlSelectedCat, sTargetBody, lB >= 0 ? mvCategories[mlSelectedCat].mvEntries[lB].msPlainText : "");
	}

	mbModified = true;
	RebuildCategoryList();
	RebuildEntryList(sTargetBody);
	LoadSelectedItemIntoEditor();
	UpdateHeaderAndStatus();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, BtnDupEntry_Pressed);

bool cLangEditorWindow::BtnDelEntry_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mlSelectedCat < 0 || mlSelectedCat >= (int)mvCategories.size() ||
	   mlSelectedDisplayIdx < 0 || mlSelectedDisplayIdx >= (int)mvDisplayItems.size())
		return true;

	const cLangDisplayItem& item = mvDisplayItems[mlSelectedDisplayIdx];
	mlPendingConfirmAction = 4;
	mpEditor->ShowMessageBox(_W("Delete Entry"),
		_W("Delete entry '") + Utf8ToWString(item.msBaseId) + _W("'?"),
		_W("Delete"), _W("Cancel"), this, kGuiCallback(ConfirmDialog_Callback));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, BtnDelEntry_Pressed);

bool cLangEditorWindow::TitleOrName_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbUpdatingInputs) return true;
	if(mlSelectedCat < 0 || mlSelectedCat >= (int)mvCategories.size() ||
	   mlSelectedDisplayIdx < 0 || mlSelectedDisplayIdx >= (int)mvDisplayItems.size())
		return true;

	cLangDisplayItem& item = mvDisplayItems[mlSelectedDisplayIdx];

	if(apWidget == mpTxtEntryKey)
	{
		tString sNewId = TrimAscii(cString::To8Char(mpTxtEntryKey->GetText()));
		if(sNewId.empty()) return true;

		if(item.mKind == cLangDisplayItem::ePair_Note)
		{
			tString sNewT = "Note_" + sNewId + "_Name";
			tString sNewB = "Note_" + sNewId + "_Text";
			int lT = FindEntry(mlSelectedCat, item.msTitleEntry);
			int lB = FindEntry(mlSelectedCat, item.msBodyEntry);
			if(lT >= 0) mvCategories[mlSelectedCat].mvEntries[lT].msName = sNewT;
			if(lB >= 0) mvCategories[mlSelectedCat].mvEntries[lB].msName = sNewB;
			item.msBaseId = sNewId; item.msTitleEntry = sNewT; item.msBodyEntry = sNewB;
			item.msLabel = _W("[Note] ") + cString::To16Char(sNewId);
		}
		else if(item.mKind == cLangDisplayItem::ePair_Diary)
		{
			tString sNewT = "Diary_" + sNewId + "_Name" + item.msDiaryNum;
			tString sNewB = "Diary_" + sNewId + "_Text" + item.msDiaryNum;
			int lT = FindEntry(mlSelectedCat, item.msTitleEntry);
			int lB = FindEntry(mlSelectedCat, item.msBodyEntry);
			if(lT >= 0) mvCategories[mlSelectedCat].mvEntries[lT].msName = sNewT;
			if(lB >= 0) mvCategories[mlSelectedCat].mvEntries[lB].msName = sNewB;
			item.msBaseId = sNewId; item.msTitleEntry = sNewT; item.msBodyEntry = sNewB;
			item.msLabel = _W("[Diary ") + cString::To16Char(item.msDiaryNum) + _W("] ") + cString::To16Char(sNewId);
		}
		else if(item.mKind == cLangDisplayItem::ePair_Item)
		{
			tString sNewT = "ItemName_" + sNewId;
			tString sNewB = "ItemDesc_" + sNewId;
			int lT = FindEntry(mlSelectedCat, item.msTitleEntry);
			int lB = FindEntry(mlSelectedCat, item.msBodyEntry);
			if(lT >= 0) mvCategories[mlSelectedCat].mvEntries[lT].msName = sNewT;
			if(lB >= 0) mvCategories[mlSelectedCat].mvEntries[lB].msName = sNewB;
			item.msBaseId = sNewId; item.msTitleEntry = sNewT; item.msBodyEntry = sNewB;
			item.msLabel = _W("[Item] ") + cString::To16Char(sNewId);
		}
		else
		{
			int lB = FindEntry(mlSelectedCat, item.msBodyEntry);
			if(lB >= 0) mvCategories[mlSelectedCat].mvEntries[lB].msName = sNewId;
			item.msBaseId = sNewId; item.msBodyEntry = sNewId;
			item.msLabel = cString::To16Char(sNewId);
		}
		if(mpLstEntries && mlSelectedDisplayIdx < mpLstEntries->GetItemNum())
			mpLstEntries->SetItemText(mlSelectedDisplayIdx, item.msLabel);
		mbModified = true;
		UpdateDetectedExistsFlags();
		RebuildDetectedList();
		UpdateXmlPreview();
		UpdateHeaderAndStatus();
	}
	else if(apWidget == mpTxtTitleField)
	{
		CommitEditorToModel();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, TitleOrName_Changed);

bool cLangEditorWindow::BtnPasteClean_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	tString sClip = PasteFromClipboard();
	if(sClip.empty())
	{
		SetStatus(_W("Clipboard is empty."), true);
		return true;
	}
	FocusTextCanvas();
	InsertTextAtCursor(sClip);
	SetStatus(_W("Pasted plain text - all line breaks & quotes auto-converted for Amnesia!"), false, true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, BtnPasteClean_Pressed);

bool cLangEditorWindow::BtnPageBreak_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	FocusTextCanvas();
	tString sIns;
	if(mlCursorCol > 0) sIns += "\n";
	sIns += "[new_page]\n";
	InsertTextAtCursor(sIns);
	SetStatus(_W("Inserted [new_page] split"));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, BtnPageBreak_Pressed);

bool cLangEditorWindow::BtnVoiceTag_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	FocusTextCanvas();
	InsertTextAtCursor("[voice my_voice.ogg]");
	SetStatus(_W("Inserted [voice ...] tag - replace filename with your .ogg"));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, BtnVoiceTag_Pressed);

bool cLangEditorWindow::BtnCleanText_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mlSelectedDisplayIdx < 0) return true;
	PushUndoState();
	tString sClean = SanitizeForAmnesia(GetEditorPlainText());
	SetEditorPlainText(sClean);
	CommitEditorToModel();
	SetStatus(_W("Normalized typography & smart quotes to Amnesia-safe characters"), false, true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, BtnCleanText_Pressed);

bool cLangEditorWindow::DetectedFilter_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	RebuildDetectedList();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, DetectedFilter_Changed);

bool cLangEditorWindow::DetectedList_DoubleClick(iWidget* apWidget, const cGuiMessageData& aData)
{
	int lSel = mpLstDetected->GetSelectedItem();
	if(lSel >= 0 && lSel < (int)mvFilteredDetected.size())
		ActivateDetectedElement(mvFilteredDetected[lSel]);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, DetectedList_DoubleClick);

bool cLangEditorWindow::BtnActivateDetected_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	int lSel = mpLstDetected->GetSelectedItem();
	if(lSel >= 0 && lSel < (int)mvFilteredDetected.size())
		ActivateDetectedElement(mvFilteredDetected[lSel]);
	else
		SetStatus(_W("Select a map element in the right panel first."));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, BtnActivateDetected_Pressed);

bool cLangEditorWindow::BtnLocateDetected_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpLstDetected == NULL || mpEditor == NULL || mpEditor->GetToolhubHost() == NULL) return true;
	int lSel = mpLstDetected->GetSelectedItem();
	if(lSel < 0 || lSel >= (int)mvFilteredDetected.size())
	{
		SetStatus(_W("Select a map element in the right panel first."));
		return true;
	}
	int lIdx = mvFilteredDetected[lSel];
	if(lIdx < 0 || lIdx >= (int)mvAllDetected.size()) return true;
	const cLangDetectedElement& el = mvAllDetected[lIdx];
	tString sSrc = el.msSourceObject;
	tString sLowSrc = cString::ToLowerCase(sSrc);
	if(sSrc.empty() || sSrc == ".hps script" ||
	   (sLowSrc.size() >= 4 && sLowSrc.compare(sLowSrc.size() - 4, 4, ".hps") == 0))
	{
		SetStatus(_W("This entry comes from an .hps script (not a 3D map object)."));
		return true;
	}
	// Strip "(Insane)" annotation appended for ExamineArea insane descriptions
	size_t lInsPos = sSrc.find(" (Insane)");
	if(lInsPos != tString::npos)
		sSrc = sSrc.substr(0, lInsPos);
	mpEditor->GetToolhubHost()->FocusEntityInLevelEditor(sSrc);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, BtnLocateDetected_Pressed);

//--------------------------------------------------------------------
// Canvas Input & Drawing Callbacks
//--------------------------------------------------------------------

bool cLangEditorWindow::Canvas_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	DrawTextCanvas();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, Canvas_OnDraw);

bool cLangEditorWindow::Canvas_MouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal & eGuiMouseButton_WheelUp)
	{
		mlScrollVisLine = cMath::Max(0, mlScrollVisLine - 3);
		UpdateScrollbar();
		return true;
	}
	if(aData.mlVal & eGuiMouseButton_WheelDown)
	{
		mlScrollVisLine += 3;
		UpdateScrollbar();
		return true;
	}
	if(aData.mlVal & eGuiMouseButton_Left)
	{
		FocusTextCanvas();
		int lL = 0, lC = 0;
		ScreenPosToCursor(aData.mvPos, lL, lC);
		iKeyboard* pKB = mpEditor->GetEngine()->GetInput()->GetKeyboard();
		bool bShift = pKB && (pKB->GetModifier() & eKeyModifier_Shift);
		if(!bShift)
		{
			mlSelAnchorLine = lL;
			mlSelAnchorCol  = lC;
			mbHasSelection  = true;
		}
		else if(!mbHasSelection)
		{
			mlSelAnchorLine = mlCursorLine;
			mlSelAnchorCol  = mlCursorCol;
			mbHasSelection  = true;
		}
		mlCursorLine = lL;
		mlCursorCol  = lC;
		mbDraggingSelection = true;
		mfCaretBlinkTimer = 0.0f;
		mbCaretVisible = true;
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, Canvas_MouseDown);

bool cLangEditorWindow::Canvas_MouseMove(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbDraggingSelection)
	{
		if(!(aData.mlVal & eGuiMouseButton_Left))
		{
			mbDraggingSelection = false;
			return true;
		}
		int lL = 0, lC = 0;
		ScreenPosToCursor(aData.mvPos, lL, lC);
		mlCursorLine = lL;
		mlCursorCol  = lC;
		mbHasSelection = true;
		EnsureCursorVisible();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, Canvas_MouseMove);

bool cLangEditorWindow::Canvas_MouseUp(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal & eGuiMouseButton_Left)
	{
		mbDraggingSelection = false;
		if(!HasSelection())
			ClearSelection();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, Canvas_MouseUp);

bool cLangEditorWindow::Canvas_MouseDoubleClick(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal & eGuiMouseButton_Left)
	{
		FocusTextCanvas();
		mbDraggingSelection = false;
		int lL = 0, lC = 0;
		ScreenPosToCursor(aData.mvPos, lL, lC);
		const tString& s = mvLines[lL];
		int a = lC, b = lC;
		while(a > 0 && IsWordChar(s[a - 1])) --a;
		while(b < (int)s.size() && IsWordChar(s[b])) ++b;
		mlSelAnchorLine = lL; mlSelAnchorCol = a;
		mlCursorLine = lL;    mlCursorCol = b;
		mbHasSelection = (b > a);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, Canvas_MouseDoubleClick);

bool cLangEditorWindow::Canvas_KeyPress(iWidget* apWidget, const cGuiMessageData& aData)
{
	eKey key = aData.mKeyPress.mKey;
	int mod = aData.mKeyPress.mlModifier;
	int unicode = aData.mKeyPress.mlUnicode;
	bool bCtrl  = (mod & eKeyModifier_Ctrl) != 0;
	bool bShift = (mod & eKeyModifier_Shift) != 0;
	bool bAlt   = (mod & eKeyModifier_Alt) != 0;

	// Let global Toolhub Ctrl+1..7 tab switching pass through cleanly
	if(bCtrl && !bAlt && (key == eKey_1 || key == eKey_2 || key == eKey_3 || key == eKey_4 || key == eKey_5 || key == eKey_6 || key == eKey_7))
		return false;

	mfCaretBlinkTimer = 0.0f;
	mbCaretVisible = true;

	// Handle SDL_TEXTINPUT (including Windows European AltGr which sets Ctrl+Alt with key == eKey_None)
	if(key == eKey_None && unicode >= 32 && unicode <= 255)
	{
		tString sChar;
		if(unicode < 128)
			sChar.push_back((char)unicode);
		else
		{
			sChar.push_back((char)(0xC0 | ((unicode >> 6) & 0x1F)));
			sChar.push_back((char)(0x80 | (unicode & 0x3F)));
		}
		InsertTextAtCursor(sChar);
		return true;
	}

	if(key == eKey_Escape)
	{
		ClearSelection();
		return true;
	}

	// Ctrl shortcuts (only when Alt is not held, so AltGr never triggers shortcuts)
	if(bCtrl && !bAlt)
	{
		if(key == eKey_S)
		{
			if(bShift) SaveFilePicker();
			else SaveCurrentFile();
			return true;
		}
		if(key == eKey_A)
		{
			mlSelAnchorLine = 0;
			mlSelAnchorCol  = 0;
			mlCursorLine    = (int)mvLines.size() - 1;
			mlCursorCol     = (int)mvLines.back().size();
			mbHasSelection  = true;
			return true;
		}
		if(key == eKey_C)
		{
			if(HasSelection()) CopyToClipboard(GetSelectedText());
			return true;
		}
		if(key == eKey_X)
		{
			if(HasSelection())
			{
				CopyToClipboard(GetSelectedText());
				PushUndoState();
				DeleteSelection();
				RebuildWrappedLines();
				EnsureCursorVisible();
				CommitEditorToModel();
			}
			return true;
		}
		if(key == eKey_V)
		{
			tString sClip = PasteFromClipboard();
			if(!sClip.empty()) InsertTextAtCursor(sClip);
			return true;
		}
		if(key == eKey_Z)
		{
			if(bShift) Redo();
			else Undo();
			return true;
		}
		if(key == eKey_Y)
		{
			Redo();
			return true;
		}
		if(key == eKey_Left)
		{
			if(!bShift) ClearSelection();
			else if(!mbHasSelection) { mlSelAnchorLine = mlCursorLine; mlSelAnchorCol = mlCursorCol; mbHasSelection = true; }
			const tString& s = mvLines[mlCursorLine];
			if(mlCursorCol == 0 && mlCursorLine > 0)
			{
				--mlCursorLine;
				mlCursorCol = (int)mvLines[mlCursorLine].size();
			}
			else
			{
				while(mlCursorCol > 0 && !IsWordChar(s[PrevUtf8Col(s, mlCursorCol)]))
					mlCursorCol = PrevUtf8Col(s, mlCursorCol);
				while(mlCursorCol > 0 && IsWordChar(s[PrevUtf8Col(s, mlCursorCol)]))
					mlCursorCol = PrevUtf8Col(s, mlCursorCol);
			}
			EnsureCursorVisible();
			return true;
		}
		if(key == eKey_Right)
		{
			if(!bShift) ClearSelection();
			else if(!mbHasSelection) { mlSelAnchorLine = mlCursorLine; mlSelAnchorCol = mlCursorCol; mbHasSelection = true; }
			const tString& s = mvLines[mlCursorLine];
			if(mlCursorCol >= (int)s.size() && mlCursorLine + 1 < (int)mvLines.size())
			{
				++mlCursorLine;
				mlCursorCol = 0;
			}
			else
			{
				while(mlCursorCol < (int)s.size() && IsWordChar(s[mlCursorCol]))
					mlCursorCol = NextUtf8Col(s, mlCursorCol);
				while(mlCursorCol < (int)s.size() && !IsWordChar(s[mlCursorCol]))
					mlCursorCol = NextUtf8Col(s, mlCursorCol);
			}
			EnsureCursorVisible();
			return true;
		}
		if(key == eKey_Home)
		{
			if(!bShift) ClearSelection();
			else if(!mbHasSelection) { mlSelAnchorLine = mlCursorLine; mlSelAnchorCol = mlCursorCol; mbHasSelection = true; }
			mlCursorLine = 0;
			mlCursorCol = 0;
			EnsureCursorVisible();
			return true;
		}
		if(key == eKey_End)
		{
			if(!bShift) ClearSelection();
			else if(!mbHasSelection) { mlSelAnchorLine = mlCursorLine; mlSelAnchorCol = mlCursorCol; mbHasSelection = true; }
			mlCursorLine = (int)mvLines.size() - 1;
			mlCursorCol = (int)mvLines.back().size();
			EnsureCursorVisible();
			return true;
		}
		return false;
	}

	auto PrepareMove = [this, bShift]()
	{
		if(bShift)
		{
			if(!mbHasSelection)
			{
				mlSelAnchorLine = mlCursorLine;
				mlSelAnchorCol  = mlCursorCol;
				mbHasSelection  = true;
			}
		}
		else
		{
			ClearSelection();
		}
	};

	if(key == eKey_Left)
	{
		PrepareMove();
		if(mlCursorCol > 0) mlCursorCol = PrevUtf8Col(mvLines[mlCursorLine], mlCursorCol);
		else if(mlCursorLine > 0)
		{
			--mlCursorLine;
			mlCursorCol = (int)mvLines[mlCursorLine].size();
		}
		EnsureCursorVisible();
		return true;
	}
	if(key == eKey_Right)
	{
		PrepareMove();
		if(mlCursorCol < (int)mvLines[mlCursorLine].size()) mlCursorCol = NextUtf8Col(mvLines[mlCursorLine], mlCursorCol);
		else if(mlCursorLine + 1 < (int)mvLines.size())
		{
			++mlCursorLine;
			mlCursorCol = 0;
		}
		EnsureCursorVisible();
		return true;
	}
	if(key == eKey_Up || key == eKey_Down || key == eKey_PageUp || key == eKey_PageDown)
	{
		PrepareMove();
		int lVis = FindVisualLineForCursor(mlCursorLine, mlCursorCol);
		int lPageStep = cMath::Max(4, mpTextCanvas ? (int)(mpTextCanvas->GetSize().y / GetLineHeight()) - 2 : 10);
		int lDelta = (key == eKey_Up) ? -1 : (key == eKey_Down) ? 1 : (key == eKey_PageUp ? -lPageStep : lPageStep);
		int lTarget = cMath::Clamp(lVis + lDelta, 0, (int)mvWrapLines.size() - 1);
		float fCurX = MeasureSubstr(mvLines[mlCursorLine], mvWrapLines[lVis].mlColStart, mlCursorCol - mvWrapLines[lVis].mlColStart);
		const cLangWrapLine& dst = mvWrapLines[lTarget];
		mlCursorLine = dst.mlLine;
		int lSegEnd = dst.mlColStart + dst.mlColLen;
		int lBest = lSegEnd;
		float fPrev = 0.0f;
		int lPos = dst.mlColStart;
		while(lPos < lSegEnd)
		{
			int lNext = cMath::Min(lSegEnd, NextUtf8Col(mvLines[dst.mlLine], lPos));
			float fX = MeasureSubstr(mvLines[dst.mlLine], dst.mlColStart, lNext - dst.mlColStart);
			if(fCurX < (fPrev + fX) * 0.5f) { lBest = lPos; break; }
			fPrev = fX;
			lPos = lNext;
		}
		if(fCurX <= 1.0f) lBest = dst.mlColStart;
		mlCursorCol = lBest;
		EnsureCursorVisible();
		return true;
	}
	if(key == eKey_Home)
	{
		PrepareMove();
		int lVis = FindVisualLineForCursor(mlCursorLine, mlCursorCol);
		mlCursorCol = mvWrapLines[lVis].mlColStart;
		EnsureCursorVisible();
		return true;
	}
	if(key == eKey_End)
	{
		PrepareMove();
		int lVis = FindVisualLineForCursor(mlCursorLine, mlCursorCol);
		const cLangWrapLine& wl = mvWrapLines[lVis];
		bool bIsLastSeg = (lVis + 1 >= (int)mvWrapLines.size() || mvWrapLines[lVis + 1].mlLine != wl.mlLine);
		if(bIsLastSeg)
			mlCursorCol = wl.mlColStart + wl.mlColLen;
		else
			mlCursorCol = PrevUtf8Col(mvLines[wl.mlLine], wl.mlColStart + wl.mlColLen);
		EnsureCursorVisible();
		return true;
	}
	if(key == eKey_Tab && mbRawXmlMode)
	{
		InsertTextAtCursor("    ");
		return true;
	}
	if(key == eKey_Return || key == eKey_KP_Enter)
	{
		InsertTextAtCursor("\n");
		return true;
	}
	if(key == eKey_BackSpace)
	{
		if(!mbRawXmlMode && mlSelectedDisplayIdx < 0) return true;
		if(!HasSelection() && mlCursorLine == 0 && mlCursorCol == 0) return true;
		PushUndoState();
		if(HasSelection())
		{
			DeleteSelection();
		}
		else if(mlCursorCol > 0)
		{
			int lPrev = PrevUtf8Col(mvLines[mlCursorLine], mlCursorCol);
			mvLines[mlCursorLine].erase((size_t)lPrev, (size_t)(mlCursorCol - lPrev));
			mlCursorCol = lPrev;
		}
		else if(mlCursorLine > 0)
		{
			int lPrevLen = (int)mvLines[mlCursorLine - 1].size();
			mvLines[mlCursorLine - 1] += mvLines[mlCursorLine];
			mvLines.erase(mvLines.begin() + mlCursorLine);
			--mlCursorLine;
			mlCursorCol = lPrevLen;
		}
		ClearSelection();
		RebuildWrappedLines();
		EnsureCursorVisible();
		CommitEditorToModel();
		return true;
	}
	if(key == eKey_Delete)
	{
		if(!mbRawXmlMode && mlSelectedDisplayIdx < 0) return true;
		if(!HasSelection() && mlCursorLine + 1 >= (int)mvLines.size() && mlCursorCol >= (int)mvLines[mlCursorLine].size()) return true;
		PushUndoState();
		if(HasSelection())
		{
			DeleteSelection();
		}
		else if(mlCursorCol < (int)mvLines[mlCursorLine].size())
		{
			int lNext = NextUtf8Col(mvLines[mlCursorLine], mlCursorCol);
			mvLines[mlCursorLine].erase((size_t)mlCursorCol, (size_t)(lNext - mlCursorCol));
		}
		else if(mlCursorLine + 1 < (int)mvLines.size())
		{
			mvLines[mlCursorLine] += mvLines[mlCursorLine + 1];
			mvLines.erase(mvLines.begin() + mlCursorLine + 1);
		}
		ClearSelection();
		RebuildWrappedLines();
		EnsureCursorVisible();
		CommitEditorToModel();
		return true;
	}

	// Printable ASCII / Latin-1 characters
	if(unicode >= 32 && unicode <= 255)
	{
		tString sChar;
		if(unicode < 128)
		{
			sChar.push_back((char)unicode);
		}
		else
		{
			// Encode Latin-1 as 2-byte UTF-8 (supported by HPL2 LanguageFile)
			sChar.push_back((char)(0xC0 | ((unicode >> 6) & 0x1F)));
			sChar.push_back((char)(0x80 | (unicode & 0x3F)));
		}
		InsertTextAtCursor(sChar);
		return true;
	}

	return false;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, Canvas_KeyPress);

bool cLangEditorWindow::VSlider_Move(iWidget* apWidget, const cGuiMessageData& aData)
{
	mlScrollVisLine = mpVSlider->GetValue();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, VSlider_Move);

//--------------------------------------------------------------------
// Picker & Dialog Callbacks
//--------------------------------------------------------------------

bool cLangEditorWindow::OpenFilePicker_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal == 1 && !mvPickerLoadFiles.empty())
		LoadLangFile(mvPickerLoadFiles[0]);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, OpenFilePicker_Callback);

bool cLangEditorWindow::SaveFilePicker_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal == 1 && !msPickerSaveFile.empty())
	{
		tWString sTarget = msPickerSaveFile;
		if(cString::ToLowerCaseW(cString::GetFileExtW(sTarget)) != _W("lang"))
			sTarget += _W(".lang");
		SaveLangFile(sTarget);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, SaveFilePicker_Callback);

bool cLangEditorWindow::AddEntryConfirm_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpWinAddEntry == NULL) return true;
	int lType = mpCmbNewEntryType ? mpCmbNewEntryType->GetSelectedItem() : 5;
	tString sId = SanitizeEntryId(cString::To8Char(mpTxtNewEntryId->GetText()));
	tString sTitle = SanitizeForAmnesia(cString::To8Char(mpTxtNewEntryTitle->GetText()));

	if(sId.empty())
	{
		SetStatus(_W("Please enter an ID / Name for the entry."), true);
		return true;
	}

	CommitEditorToModel();
	tString sCatName = (mlSelectedCat >= 0 && mlSelectedCat < (int)mvCategories.size()) ? mvCategories[mlSelectedCat].msName : "Messages";
	tString sSelectEntry;

	if(lType == 0) // Note
	{
		sCatName = "Journal";
		int c = EnsureCategory(sCatName);
		EnsureEntry(c, "Note_" + sId + "_Name", sTitle.empty() ? sId : sTitle);
		sSelectEntry = "Note_" + sId + "_Text";
		EnsureEntry(c, sSelectEntry, "");
	}
	else if(lType == 1) // Diary
	{
		sCatName = "Journal";
		int c = EnsureCategory(sCatName);
		EnsureEntry(c, "Diary_" + sId + "_Name1", sTitle.empty() ? sId : sTitle);
		sSelectEntry = "Diary_" + sId + "_Text1";
		EnsureEntry(c, sSelectEntry, "");
	}
	else if(lType == 2) // Inventory Item
	{
		sCatName = "Inventory";
		int c = EnsureCategory(sCatName);
		EnsureEntry(c, "ItemName_" + sId, sTitle.empty() ? sId : sTitle);
		sSelectEntry = "ItemDesc_" + sId;
		EnsureEntry(c, sSelectEntry, "");
	}
	else if(lType == 3) // Quest
	{
		sCatName = "Journal";
		int c = EnsureCategory(sCatName);
		sSelectEntry = "Quest_" + sId + "_Text";
		EnsureEntry(c, sSelectEntry, sTitle);
	}
	else if(lType == 4) // Level Door
	{
		sCatName = "Levels";
		int c = EnsureCategory(sCatName);
		sSelectEntry = sId;
		EnsureEntry(c, sSelectEntry, sTitle.empty() ? sId : sTitle);
	}
	else // Custom in current category
	{
		int c = EnsureCategory(sCatName);
		sSelectEntry = sId;
		EnsureEntry(c, sSelectEntry, sTitle);
	}

	mbModified = true;
	mbPendingCloseAddEntry = true;
	UpdateDetectedExistsFlags();
	RebuildDetectedList();
	SelectEntryByName(sCatName, sSelectEntry);
	SetStatus(_W("Created ") + cString::To16Char(sCatName + "/" + sId), false, true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, AddEntryConfirm_Pressed);

bool cLangEditorWindow::AddEntryCancel_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	mbPendingCloseAddEntry = true;
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, AddEntryCancel_Pressed);

bool cLangEditorWindow::AddCatConfirm_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpWinAddCat == NULL) return true;
	int lPreset = mpCmbNewCatPreset ? mpCmbNewCatPreset->GetSelectedItem() : 0;
	tString sCatName;
	if(lPreset >= 1 && lPreset <= glPresetCategoryCount)
		sCatName = gsPresetCategories[lPreset - 1];
	else
		sCatName = SanitizeEntryId(cString::To8Char(mpTxtNewCatName->GetText()));

	if(sCatName.empty())
	{
		SetStatus(_W("Please choose a preset or type a category name."), true);
		return true;
	}

	CommitEditorToModel();
	mlSelectedCat = EnsureCategory(sCatName);
	mlSelectedDisplayIdx = 0;
	mbModified = true;
	mbPendingCloseAddCat = true;
	RebuildCategoryList();
	RebuildEntryList();
	LoadSelectedItemIntoEditor();
	UpdateHeaderAndStatus();
	SetStatus(_W("Added category '") + cString::To16Char(sCatName) + _W("'"), false, true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, AddCatConfirm_Pressed);

bool cLangEditorWindow::AddCatCancel_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	mbPendingCloseAddCat = true;
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLangEditorWindow, AddCatCancel_Pressed);
