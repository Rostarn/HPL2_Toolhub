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

#include "ProjectOverviewWindow.h"
#include "ProjectFullConversionPanel.h"
#include "ToolhubTheme.h"
#include "../common/EditorAssetPacks.h"

#include "impl/tinyXML/tinyxml.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <map>
#include <stdint.h>

#ifdef WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <unistd.h>
#include <sys/wait.h>
#endif

namespace
{
	static const float kTopBarH = 38.0f;
	static const float kSubTabBarH = 34.0f;
	static const float kStatusBarH = 26.0f;

	static void CopyDirectoryRecursive(const tWString& asSrcDir, const tWString& asDstDir, int alDepth = 0)
	{
		if(alDepth > 10 || !cPlatform::FolderExists(asSrcDir)) return;
		tWString sSrc = cString::AddSlashAtEndW(asSrcDir);
		tWString sDst = cString::AddSlashAtEndW(asDstDir);
		if(!cPlatform::FolderExists(sDst)) cPlatform::CreateFolder(sDst);

		tWStringList lstFiles;
		cPlatform::FindFilesInDir(lstFiles, sSrc, _W("*"), false);
		for(tWStringListIt it = lstFiles.begin(); it != lstFiles.end(); ++it)
		{
			tString sLow = cString::ToLowerCase(cString::To8Char(*it));
			if(sLow.find(".map_cache") != tString::npos || sLow.find(".msh_cache") != tString::npos) continue;
			if(sLow == "custom_story_settings.cfg") continue;
			cPlatform::CloneFile(sSrc + *it, sDst + *it, true);
		}
		tWStringList lstDirs;
		cPlatform::FindFoldersInDir(lstDirs, sSrc, false, false);
		for(tWStringListIt it = lstDirs.begin(); it != lstDirs.end(); ++it)
		{
			if(*it == _W(".") || *it == _W("..")) continue;
			CopyDirectoryRecursive(sSrc + *it, sDst + *it, alDepth + 1);
		}
	}

	static const tWString gsAssetCategories[] = {
		_W("All Assets"),
		_W("Entity"),
		_W("Material"),
		_W("Particle"),
		_W("Model"),
		_W("Texture"),
		_W("Audio"),
		_W("Script"),
		_W("Other")
	};
	static const int glAssetCategoryCount = 9;

	static bool CreateFolderRecursive(const tWString& asDir)
	{
		if(asDir.empty()) return false;
		if(cPlatform::FolderExists(asDir)) return true;

		tWString sNorm = cString::ReplaceCharToW(asDir, _W("\\"), _W("/"));
		while(sNorm.size() > 1 && sNorm[sNorm.size() - 1] == L'/')
			sNorm.erase(sNorm.size() - 1);

		size_t lPos = (sNorm.size() > 2 && sNorm[1] == L':') ? 3 : 1;
		while(lPos < sNorm.size())
		{
			size_t lNext = sNorm.find(L'/', lPos);
			tWString sPart = (lNext == tWString::npos) ? sNorm : sNorm.substr(0, lNext);
			if(!sPart.empty() && !cPlatform::FolderExists(sPart))
				cPlatform::CreateFolder(sPart);
			if(lNext == tWString::npos) break;
			lPos = lNext + 1;
		}
		return cPlatform::FolderExists(sNorm);
	}

	static void OpenPathOnShellSafe(const tWString& asPath)
	{
#ifdef WIN32
		tWString sWin = cString::ReplaceCharToW(asPath, _W("/"), _W("\\"));
		cPlatform::OpenFileOnShell(sWin);
#else
		cPlatform::OpenFileOnShell(asPath);
#endif
	}

	static tString ToLowerAscii(const tString& s)
	{
		tString out = s;
		for(size_t i = 0; i < out.size(); ++i)
			out[i] = (char)std::tolower((unsigned char)out[i]);
		return out;
	}

	static tString SanitizeFileStem(const tString& asRaw)
	{
		tString sOut;
		for(size_t i = 0; i < asRaw.size(); ++i)
		{
			unsigned char c = (unsigned char)asRaw[i];
			if(std::isalnum(c) || c == '_' || c == '-')
				sOut.push_back((char)c);
			else if(c == ' ')
				sOut.push_back('_');
		}
		return sOut;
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

	static tString FormatFileSize(unsigned long alBytes)
	{
		char buf[64];
		if(alBytes < 1024)
			sprintf(buf, "%lu B", alBytes);
		else if(alBytes < 1024 * 1024)
			sprintf(buf, "%.1f KB", (double)alBytes / 1024.0);
		else
			sprintf(buf, "%.2f MB", (double)alBytes / (1024.0 * 1024.0));
		return tString(buf);
	}

	static bool CompareStoryInfo(const cProjectStoryInfo& a, const cProjectStoryInfo& b)
	{
		return cString::ToLowerCaseW(a.msFolderName) < cString::ToLowerCaseW(b.msFolderName);
	}

	static bool CompareMapEntry(const cProjectMapEntry& a, const cProjectMapEntry& b)
	{
		if(a.mbIsStartMap != b.mbIsStartMap)
			return a.mbIsStartMap;
		return cString::ToLowerCaseW(a.msFileName) < cString::ToLowerCaseW(b.msFileName);
	}

	static bool CompareAssetEntry(const cProjectAssetEntry& a, const cProjectAssetEntry& b)
	{
		if(a.msCategory != b.msCategory)
			return a.msCategory < b.msCategory;
		return cString::ToLowerCaseW(a.msRelPath) < cString::ToLowerCaseW(b.msRelPath);
	}

	static tString CategorizeAssetExt(const tString& asExtLow)
	{
		if(asExtLow == "ent") return "Entity";
		if(asExtLow == "mat") return "Material";
		if(asExtLow == "ps") return "Particle";
		if(asExtLow == "dae" || asExtLow == "msh" || asExtLow == "fbx") return "Model";
		if(asExtLow == "dds" || asExtLow == "tga" || asExtLow == "png" || asExtLow == "jpg" || asExtLow == "bmp") return "Texture";
		if(asExtLow == "ogg" || asExtLow == "wav" || asExtLow == "snt") return "Audio";
		if(asExtLow == "hps" || asExtLow == "lang" || asExtLow == "cfg" || asExtLow == "map") return "Script";
		return "Other";
	}

	static uint32_t ComputeCRC32(const unsigned char* apData, size_t alLen)
	{
		static uint32_t gTable[256];
		static bool gbInit = false;
		if(!gbInit)
		{
			for(uint32_t i = 0; i < 256; ++i)
			{
				uint32_t c = i;
				for(int k = 0; k < 8; ++k)
					c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
				gTable[i] = c;
			}
			gbInit = true;
		}
		uint32_t crc = 0xFFFFFFFFu;
		for(size_t i = 0; i < alLen; ++i)
			crc = gTable[(crc ^ apData[i]) & 0xFFu] ^ (crc >> 8);
		return crc ^ 0xFFFFFFFFu;
	}

	static void WriteLE16(FILE* fp, uint16_t v)
	{
		unsigned char b[2] = { (unsigned char)(v & 0xFF), (unsigned char)((v >> 8) & 0xFF) };
		fwrite(b, 1, 2, fp);
	}

	static void WriteLE32(FILE* fp, uint32_t v)
	{
		unsigned char b[4] = {
			(unsigned char)(v & 0xFF), (unsigned char)((v >> 8) & 0xFF),
			(unsigned char)((v >> 16) & 0xFF), (unsigned char)((v >> 24) & 0xFF)
		};
		fwrite(b, 1, 4, fp);
	}

	struct sZipFileItem
	{
		tString msZipPath;
		tWString msDiskPath;
	};

	static void CollectStoryFilesForZip(const tWString& asDir, const tString& asZipPrefix, std::vector<sZipFileItem>& avOut, int alDepth)
	{
		if(alDepth > 10) return;
		tWString sSlashDir = cString::AddSlashAtEndW(asDir);

		tWStringList lstFiles;
		cPlatform::FindFilesInDir(lstFiles, sSlashDir, _W("*"), false);
		for(tWStringListIt it = lstFiles.begin(); it != lstFiles.end(); ++it)
		{
			tString sName = cString::S16BitToUTF8(*it);
			tString sLow = cString::ToLowerCase(sName);
			if(sLow == ".ds_store" || sLow == "thumbs.db") continue;
			if(sLow.find(".map_cache") != tString::npos || sLow.find(".msh_cache") != tString::npos || sLow.find(".nodes") != tString::npos) continue;
			if(sLow.size() > 4 && sLow.compare(sLow.size() - 4, 4, ".bak") == 0) continue;
			if(!sLow.empty() && sLow[0] == '~') continue;
			if(sLow.find("toolhub_dev_") == 0) continue;
			if(sLow == "toolhub_inv_designer.cfg") continue;

			sZipFileItem item;
			item.msZipPath = asZipPrefix + sName;
			item.msDiskPath = sSlashDir + *it;
			avOut.push_back(item);
		}

		tWStringList lstDirs;
		cPlatform::FindFoldersInDir(lstDirs, sSlashDir, false, false);
		for(tWStringListIt it = lstDirs.begin(); it != lstDirs.end(); ++it)
		{
			tString sSub = cString::S16BitToUTF8(*it);
			if(sSub == "." || sSub == ".." || sSub == ".git" || sSub == "_designer_src" || sSub == "_autosave") continue;
			CollectStoryFilesForZip(sSlashDir + *it, asZipPrefix + sSub + "/", avOut, alDepth + 1);
		}
	}
}

//--------------------------------------------------------------------
// Constructor / Destructor
//--------------------------------------------------------------------

cProjectOverviewWindow::cProjectOverviewWindow(iEditorBase* apEditor)
	: iEditorWindow(apEditor, "ProjectOverviewWindow")
{
	mlSelectedStory = -1;
	mbSyncingStoryCombo = false;
	mlPendingDeleteMapIdx = -1;
	mbPendingCloseNewStory = false;

	mpTopBar = NULL;
	mpTopBarDivider = NULL;
	mpLblStory = NULL;
	mpCmbStory = NULL;
	mpBtnNewStory = NULL;
	mpBtnRefresh = NULL;
	mpBtnCleanCache = NULL;
	mpBtnOpenFolder = NULL;
	mpBtnPlayStoryDev = NULL;
	mpBtnExportZip = NULL;
	mpBtnBundlePacks = NULL;
	mpLblStoryPath = NULL;

	mpSubTabBar = NULL;
	mpSubTabDivider = NULL;
	mpBtnSubTabOverview = NULL;
	mpBtnSubTabFC = NULL;
	mpSubTabAccentOverview = NULL;
	mpSubTabAccentFC = NULL;
	mpLblProjectTypeBadge = NULL;
	mlActiveSubTab = 0;
	mpFcPanel = NULL;

	mpLeftPanel = NULL;
	mpLblMapsHeader = NULL;
	mpLblMapsCount = NULL;
	mpLeftDivider = NULL;
	mpTxtNewMapName = NULL;
	mpBtnCreateMap = NULL;
	mpTxtMapSearch = NULL;
	mpLstMaps = NULL;
	mpBtnPlayMapDev = NULL;
	mpBtnOpenMap = NULL;
	mpBtnEditHps = NULL;
	mpBtnSetStartMap = NULL;
	mpBtnCreateHps = NULL;
	mpBtnDuplicateMap = NULL;
	mpBtnDeleteMap = NULL;
	mpInspectorFrame = NULL;
	mpLblInspectorTitle = NULL;
	mpLblInspectorBody = NULL;

	mpMidPanel = NULL;
	mpLblSettingsHeader = NULL;
	mpMidDivider = NULL;
	mpLblSetName = NULL;
	mpTxtSetName = NULL;
	mpLblSetAuthor = NULL;
	mpTxtSetAuthor = NULL;
	mpLblSetMapsDir = NULL;
	mpTxtSetMapsDir = NULL;
	mpLblSetStartMap = NULL;
	mpTxtSetStartMap = NULL;
	mpLblSetStartPos = NULL;
	mpTxtSetStartPos = NULL;
	mpBtnPickStartPos = NULL;
	mpLblSetImg = NULL;
	mpTxtSetImg = NULL;
	mpLblSetDesc = NULL;
	mpTxtSetDesc = NULL;
	mpBtnSaveSettings = NULL;
	mpBtnEditLang = NULL;
	mpHealthFrame = NULL;
	mpLblHealthTitle = NULL;
	mpBtnDeepValidate = NULL;
	mpLblHealthBody = NULL;
	mpLstHealthIssues = NULL;

	mpRightPanel = NULL;
	mpLblAssetsHeader = NULL;
	mpLblAssetsCount = NULL;
	mpRightDivider = NULL;
	mpCmbAssetCategory = NULL;
	mpTxtAssetSearch = NULL;
	mpLstAssets = NULL;
	mpBtnOpenAsset = NULL;
	mpBtnCreateAssetDirs = NULL;

	mpStatusBar = NULL;
	mpStatusDivider = NULL;
	mpLblStatus = NULL;

	mpNewStoryWin = NULL;
	mpBtnTypeCS = NULL;
	mpBtnTypeFC = NULL;
	mpLblNewProjectHint = NULL;
	mpTxtNewStoryFolder = NULL;
	mpTxtNewStoryTitle = NULL;
	mpTxtNewStoryAuthor = NULL;
	mpTxtNewStoryFirstMap = NULL;
	mpBtnNewStoryOk = NULL;
	mpBtnNewStoryCancel = NULL;
	mbNewProjectIsFC = false;
}

cProjectOverviewWindow::~cProjectOverviewWindow()
{
	CloseNewStoryDialog();
	if(mpFcPanel)
	{
		hplDelete(mpFcPanel);
		mpFcPanel = NULL;
	}
}

//--------------------------------------------------------------------
// Init & Layout Creation
//--------------------------------------------------------------------

void cProjectOverviewWindow::OnInit()
{
	tWString sWorkDir = cString::AddSlashAtEndW(mpEditor->GetWorkingDir());
	msCustomStoriesRoot = sWorkDir + _W("custom_stories/");
	if(!cPlatform::FolderExists(msCustomStoriesRoot))
		cPlatform::CreateFolder(msCustomStoriesRoot);
}

void cProjectOverviewWindow::OnInitLayout()
{
	cVector2f vScreen = mpSet->GetVirtualSize();
	float fTopOffset = mpEditor->GetTopOffset();

	mpBGFrame->SetPosition(cVector3f(0, fTopOffset, 0.05f));
	mpBGFrame->SetSize(cVector2f(vScreen.x, vScreen.y - fTopOffset));
	mpBGFrame->SetDrawBackground(true);
	mpBGFrame->SetDrawFrame(false);

	// ================================================================
	// Top Project Bar
	// ================================================================
	mpTopBar = mpSet->CreateWidgetFrame(cVector3f(0, 0, 2.0f), cVector2f(100, kTopBarH), false, mpBGFrame);
	mpTopBar->SetDrawBackground(true);

	mpTopBarDivider = mpSet->CreateWidgetFrame(cVector3f(0, kTopBarH - 1.0f, 3.0f), cVector2f(100, 1.0f), false, mpTopBar);
	mpTopBarDivider->SetDrawBackground(true);

	cEngine* pEng = mpEditor->GetEngine();
	auto SetBtnIcon = [pEng](cWidgetButton* apBtn, const char* asIconName)
	{
		if(apBtn == NULL) return;
		if(cGuiGfxElement* pGfx = cToolhubTheme::LoadHiDpiIcon(pEng, asIconName, cVector2f(14.0f, 14.0f)))
			apBtn->SetImage(pGfx, false);
	};

	float fX = 12.0f;
	mpLblStory = mpSet->CreateWidgetLabel(cVector3f(fX, 11.0f, 1.0f), cVector2f(64.0f, 18.0f), _W("Project:"), mpTopBar);
	fX += 68.0f;

	mpCmbStory = mpSet->CreateWidgetComboBox(cVector3f(fX, 7.0f, 1.0f), cVector2f(242.0f, 24.0f), _W(""), mpTopBar);
	mpCmbStory->SetMaxShownItems(14);
	mpCmbStory->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(StoryCombo_Changed));
	fX += 250.0f;

	mpBtnNewStory = mpSet->CreateWidgetButton(cVector3f(fX, 7.0f, 1.0f), cVector2f(108.0f, 24.0f), _W("New Project"), mpTopBar);
	SetBtnIcon(mpBtnNewStory, "ui_folder_plus");
	mpBtnNewStory->SetToolTip(_W("Create a brand-new Custom Story or standalone Full Conversion project"));
	mpBtnNewStory->SetToolTipEnabled(true);
	mpBtnNewStory->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnNewStory_Pressed));
	fX += 114.0f;

	mpBtnRefresh = mpSet->CreateWidgetButton(cVector3f(fX, 7.0f, 1.0f), cVector2f(86.0f, 24.0f), _W("Refresh"), mpTopBar);
	SetBtnIcon(mpBtnRefresh, "ui_reload");
	mpBtnRefresh->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnRefresh_Pressed));
	fX += 92.0f;

	mpBtnCleanCache = mpSet->CreateWidgetButton(cVector3f(fX, 7.0f, 1.0f), cVector2f(110.0f, 24.0f), _W("Clean Cache"), mpTopBar);
	SetBtnIcon(mpBtnCleanCache, "ui_broom");
	mpBtnCleanCache->SetToolTip(_W("Delete stale .map_cache files in this story's maps folder"));
	mpBtnCleanCache->SetToolTipEnabled(true);
	mpBtnCleanCache->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnCleanCache_Pressed));
	fX += 116.0f;

	mpBtnOpenFolder = mpSet->CreateWidgetButton(cVector3f(fX, 7.0f, 1.0f), cVector2f(110.0f, 24.0f), _W("Open Folder"), mpTopBar);
	SetBtnIcon(mpBtnOpenFolder, "ui_folder");
	mpBtnOpenFolder->SetToolTip(_W("Open the active Custom Story folder in your file manager"));
	mpBtnOpenFolder->SetToolTipEnabled(true);
	mpBtnOpenFolder->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnOpenFolder_Pressed));
	fX += 116.0f;

	mpBtnPlayStoryDev = mpSet->CreateWidgetButton(cVector3f(fX, 7.0f, 1.0f), cVector2f(134.0f, 24.0f), _W("Play Story (Dev)"), mpTopBar);
	SetBtnIcon(mpBtnPlayStoryDev, "ui_wand");
	mpBtnPlayStoryDev->SetToolTip(_W("Launch the story's StartMap directly in Amnesia Dev Mode (Windowed, F1 Debug Menu, skips menus)"));
	mpBtnPlayStoryDev->SetToolTipEnabled(true);
	mpBtnPlayStoryDev->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnPlayStoryDev_Pressed));
	fX += 140.0f;

	mpBtnExportZip = mpSet->CreateWidgetButton(cVector3f(fX, 7.0f, 1.0f), cVector2f(102.0f, 24.0f), _W("Export .zip"), mpTopBar);
	SetBtnIcon(mpBtnExportZip, "ui_export");
	mpBtnExportZip->SetToolTip(_W("Package this Custom Story cleanly into a release-ready .zip archive (skips caches & backups)"));
	mpBtnExportZip->SetToolTipEnabled(true);
	mpBtnExportZip->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnExportZip_Pressed));
	fX += 108.0f;

	mpBtnBundlePacks = mpSet->CreateWidgetButton(cVector3f(fX, 7.0f, 1.0f), cVector2f(114.0f, 24.0f), _W("Bundle AMFP"), mpTopBar);
	SetBtnIcon(mpBtnBundlePacks, "ui_import");
	mpBtnBundlePacks->SetToolTip(_W("Auto-copy ONLY the AMFP / Extra Pack assets used by your maps into this story folder and update map paths"));
	mpBtnBundlePacks->SetToolTipEnabled(true);
	mpBtnBundlePacks->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnBundlePacks_Pressed));

	mpLblStoryPath = mpSet->CreateWidgetLabel(cVector3f(0, 11.0f, 1.0f), cVector2f(220.0f, 18.0f), _W(""), mpTopBar);
	mpLblStoryPath->SetTextAlign(eFontAlign_Right);

	// ================================================================
	// Sub-Tab Bar (Project Overview | Full Conversion Settings)
	// ================================================================
	mpSubTabBar = mpSet->CreateWidgetFrame(cVector3f(0, kTopBarH, 2.0f), cVector2f(100, kSubTabBarH), false, mpBGFrame);
	mpSubTabBar->SetDrawBackground(true);

	mpSubTabDivider = mpSet->CreateWidgetFrame(cVector3f(0, kSubTabBarH - 1.0f, 3.0f), cVector2f(100, 1.0f), false, mpSubTabBar);
	mpSubTabDivider->SetDrawBackground(true);

	mpBtnSubTabOverview = mpSet->CreateWidgetButton(cVector3f(12.0f, 4.0f, 1.0f), cVector2f(164.0f, 26.0f), _W("  Project Overview"), mpSubTabBar, true);
	SetBtnIcon(mpBtnSubTabOverview, "ui_tab_project");
	mpBtnSubTabOverview->SetUserValue(0);
	mpBtnSubTabOverview->SetPressed(true, false);
	mpBtnSubTabOverview->SetToolTip(_W("Maps, scripts, story settings, health check, and asset browser"));
	mpBtnSubTabOverview->SetToolTipEnabled(true);
	mpBtnSubTabOverview->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(SubTab_Pressed));

	mpSubTabAccentOverview = mpSet->CreateWidgetFrame(cVector3f(12.0f, kSubTabBarH - 3.0f, 3.2f), cVector2f(164.0f, 3.0f), false, mpSubTabBar);
	mpSubTabAccentOverview->SetDrawBackground(true);

	mpBtnSubTabFC = mpSet->CreateWidgetButton(cVector3f(184.0f, 4.0f, 1.0f), cVector2f(212.0f, 26.0f), _W("  Full Conversion Settings"), mpSubTabBar, true);
	SetBtnIcon(mpBtnSubTabFC, "ui_settings");
	mpBtnSubTabFC->SetUserValue(1);
	mpBtnSubTabFC->SetPressed(false, false);
	mpBtnSubTabFC->SetToolTip(_W("Configure Lantern, Player Physics, Character Sounds, Inventory, Main Menu & Resources for Full Conversions"));
	mpBtnSubTabFC->SetToolTipEnabled(true);
	mpBtnSubTabFC->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(SubTab_Pressed));

	mpSubTabAccentFC = mpSet->CreateWidgetFrame(cVector3f(184.0f, kSubTabBarH - 3.0f, 3.2f), cVector2f(212.0f, 3.0f), false, mpSubTabBar);
	mpSubTabAccentFC->SetDrawBackground(true);
	mpSubTabAccentFC->SetVisible(false);

	mpLblProjectTypeBadge = mpSet->CreateWidgetLabel(cVector3f(412.0f, 9.0f, 1.0f), cVector2f(320.0f, 16.0f), _W("Mode: Custom Story"), mpSubTabBar);
	mpLblProjectTypeBadge->SetDefaultFontSize(cVector2f(11.0f, 11.0f));

	// ================================================================
	// Left Column: Maps & Scripts Browser
	// ================================================================
	mpLeftPanel = mpSet->CreateWidgetFrame(cVector3f(0, 0, 1.0f), cVector2f(400, 400), true, mpBGFrame);
	mpLeftPanel->SetDrawBackground(true);

	mpLblMapsHeader = mpSet->CreateWidgetLabel(cVector3f(12.0f, 10.0f, 1.0f), cVector2f(180.0f, 18.0f), _W("MAPS & SCRIPTS"), mpLeftPanel);
	mpLblMapsHeader->SetDefaultFontSize(cVector2f(13.0f, 13.0f));

	mpLblMapsCount = mpSet->CreateWidgetLabel(cVector3f(0, 11.0f, 1.0f), cVector2f(160.0f, 16.0f), _W("0 maps"), mpLeftPanel);
	mpLblMapsCount->SetTextAlign(eFontAlign_Right);

	mpLeftDivider = mpSet->CreateWidgetFrame(cVector3f(12.0f, 32.0f, 1.0f), cVector2f(300, 1.0f), false, mpLeftPanel);
	mpLeftDivider->SetDrawBackground(true);

	mpTxtNewMapName = mpSet->CreateWidgetTextBox(cVector3f(12.0f, 42.0f, 1.0f), cVector2f(200.0f, 24.0f), _W("02_new_map"), mpLeftPanel);
	mpTxtNewMapName->SetCallbackOnLostFocus(false);
	mpTxtNewMapName->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(MapNameInput_Enter));

	mpBtnCreateMap = mpSet->CreateWidgetButton(cVector3f(220.0f, 42.0f, 1.0f), cVector2f(158.0f, 24.0f), _W("Create Map & .hps"), mpLeftPanel);
	SetBtnIcon(mpBtnCreateMap, "ui_map_plus");
	mpBtnCreateMap->SetToolTip(_W("Generate a new .map and matching .hps script with this name"));
	mpBtnCreateMap->SetToolTipEnabled(true);
	mpBtnCreateMap->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnCreateMap_Pressed));

	mpTxtMapSearch = mpSet->CreateWidgetTextBox(cVector3f(12.0f, 72.0f, 1.0f), cVector2f(300.0f, 22.0f), _W(""), mpLeftPanel);
	mpTxtMapSearch->SetCallbackOnLostFocus(false);
	mpTxtMapSearch->SetToolTip(_W("Filter maps by name"));
	mpTxtMapSearch->SetToolTipEnabled(true);
	mpTxtMapSearch->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(MapSearch_Changed));

	mpLstMaps = mpSet->CreateWidgetListBox(cVector3f(12.0f, 100.0f, 1.0f), cVector2f(300.0f, 200.0f), mpLeftPanel);
	mpLstMaps->SetBackgroundZ(0.001f);
	mpLstMaps->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(MapList_SelectionChange));
	mpLstMaps->AddCallback(eGuiMessage_SelectionDoubleClick, this, kGuiCallback(MapList_DoubleClick));

	mpBtnPlayMapDev = mpSet->CreateWidgetButton(cVector3f(12.0f, 0, 1.0f), cVector2f(300, 27), _W("Play Selected Map (Dev Mode)"), mpLeftPanel);
	SetBtnIcon(mpBtnPlayMapDev, "ui_wand");
	mpBtnPlayMapDev->SetToolTip(_W("Boot Amnesia straight into this map (Windowed 1280x720, F1 Debug Menu, Quick Save, custom .lang & assets)"));
	mpBtnPlayMapDev->SetToolTipEnabled(true);
	mpBtnPlayMapDev->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnPlayMapDev_Pressed));

	mpBtnOpenMap = mpSet->CreateWidgetButton(cVector3f(12.0f, 0, 1.0f), cVector2f(100, 26), _W("Open Map"), mpLeftPanel);
	SetBtnIcon(mpBtnOpenMap, "ui_open");
	mpBtnOpenMap->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnOpenMap_Pressed));

	mpBtnEditHps = mpSet->CreateWidgetButton(cVector3f(0, 0, 1.0f), cVector2f(100, 26), _W("Edit .hps"), mpLeftPanel);
	SetBtnIcon(mpBtnEditHps, "ui_code");
	mpBtnEditHps->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnEditHps_Pressed));

	mpBtnSetStartMap = mpSet->CreateWidgetButton(cVector3f(0, 0, 1.0f), cVector2f(110, 26), _W("Set StartMap"), mpLeftPanel);
	SetBtnIcon(mpBtnSetStartMap, "ui_star");
	mpBtnSetStartMap->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnSetStartMap_Pressed));

	mpBtnCreateHps = mpSet->CreateWidgetButton(cVector3f(12.0f, 0, 1.0f), cVector2f(100, 24), _W("Create .hps"), mpLeftPanel);
	SetBtnIcon(mpBtnCreateHps, "ui_file_new");
	mpBtnCreateHps->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnCreateHps_Pressed));

	mpBtnDuplicateMap = mpSet->CreateWidgetButton(cVector3f(0, 0, 1.0f), cVector2f(100, 24), _W("Duplicate"), mpLeftPanel);
	SetBtnIcon(mpBtnDuplicateMap, "ui_copy");
	mpBtnDuplicateMap->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnDuplicateMap_Pressed));

	mpBtnDeleteMap = mpSet->CreateWidgetButton(cVector3f(0, 0, 1.0f), cVector2f(100, 24), _W("Delete"), mpLeftPanel);
	SetBtnIcon(mpBtnDeleteMap, "ui_trash");
	mpBtnDeleteMap->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnDeleteMap_Pressed));

	mpInspectorFrame = mpSet->CreateWidgetFrame(cVector3f(12.0f, 0, 1.0f), cVector2f(300, 114.0f), true, mpLeftPanel);
	mpInspectorFrame->SetDrawBackground(true);

	mpLblInspectorTitle = mpSet->CreateWidgetLabel(cVector3f(10.0f, 7.0f, 1.0f), cVector2f(280.0f, 16.0f), _W("MAP INSPECTOR"), mpInspectorFrame);
	mpLblInspectorTitle->SetDefaultFontSize(cVector2f(12.0f, 12.0f));

	mpLblInspectorBody = mpSet->CreateWidgetLabel(cVector3f(10.0f, 26.0f, 1.0f), cVector2f(280.0f, 82.0f), _W("Select a map to inspect stats and PlayerStartAreas."), mpInspectorFrame);
	mpLblInspectorBody->SetWordWrap(true);
	mpLblInspectorBody->SetDefaultFontSize(cVector2f(12.5f, 12.5f));

	// ================================================================
	// Middle Column: Story Settings & Health Checker
	// ================================================================
	mpMidPanel = mpSet->CreateWidgetFrame(cVector3f(0, 0, 1.0f), cVector2f(320, 400), true, mpBGFrame);
	mpMidPanel->SetDrawBackground(true);

	mpLblSettingsHeader = mpSet->CreateWidgetLabel(cVector3f(12.0f, 10.0f, 1.0f), cVector2f(260.0f, 18.0f), _W("STORY SETTINGS"), mpMidPanel);
	mpLblSettingsHeader->SetDefaultFontSize(cVector2f(13.0f, 13.0f));

	mpMidDivider = mpSet->CreateWidgetFrame(cVector3f(12.0f, 32.0f, 1.0f), cVector2f(280, 1.0f), false, mpMidPanel);
	mpMidDivider->SetDrawBackground(true);

	mpLblSetName     = mpSet->CreateWidgetLabel(cVector3f(12.0f, 44.0f, 1.0f), cVector2f(84, 16), _W("Story Name:"), mpMidPanel);
	mpTxtSetName     = mpSet->CreateWidgetTextBox(cVector3f(100.0f, 40.0f, 1.0f), cVector2f(180, 22), _W(""), mpMidPanel);
	mpTxtSetName->SetCallbackOnLostFocus(false);

	mpLblSetAuthor   = mpSet->CreateWidgetLabel(cVector3f(12.0f, 72.0f, 1.0f), cVector2f(84, 16), _W("Author:"), mpMidPanel);
	mpTxtSetAuthor   = mpSet->CreateWidgetTextBox(cVector3f(100.0f, 68.0f, 1.0f), cVector2f(180, 22), _W(""), mpMidPanel);
	mpTxtSetAuthor->SetCallbackOnLostFocus(false);

	mpLblSetMapsDir  = mpSet->CreateWidgetLabel(cVector3f(12.0f, 100.0f, 1.0f), cVector2f(84, 16), _W("Maps Folder:"), mpMidPanel);
	mpTxtSetMapsDir  = mpSet->CreateWidgetTextBox(cVector3f(100.0f, 96.0f, 1.0f), cVector2f(180, 22), _W("maps/"), mpMidPanel);
	mpTxtSetMapsDir->SetCallbackOnLostFocus(false);

	mpLblSetStartMap = mpSet->CreateWidgetLabel(cVector3f(12.0f, 128.0f, 1.0f), cVector2f(84, 16), _W("Start Map:"), mpMidPanel);
	mpTxtSetStartMap = mpSet->CreateWidgetTextBox(cVector3f(100.0f, 124.0f, 1.0f), cVector2f(180, 22), _W(""), mpMidPanel);
	mpTxtSetStartMap->SetCallbackOnLostFocus(false);

	mpLblSetStartPos = mpSet->CreateWidgetLabel(cVector3f(12.0f, 156.0f, 1.0f), cVector2f(84, 16), _W("Start Pos:"), mpMidPanel);
	mpTxtSetStartPos = mpSet->CreateWidgetTextBox(cVector3f(100.0f, 152.0f, 1.0f), cVector2f(130, 22), _W("PlayerStartArea_1"), mpMidPanel);
	mpTxtSetStartPos->SetCallbackOnLostFocus(false);

	mpBtnPickStartPos = mpSet->CreateWidgetButton(cVector3f(236.0f, 152.0f, 1.0f), cVector2f(48, 22), _W("Auto"), mpMidPanel);
	mpBtnPickStartPos->SetToolTip(_W("Fill Start Pos with the first PlayerStartArea found in the Start Map"));
	mpBtnPickStartPos->SetToolTipEnabled(true);
	mpBtnPickStartPos->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnUseDetectedStartPos_Pressed));

	mpLblSetImg      = mpSet->CreateWidgetLabel(cVector3f(12.0f, 184.0f, 1.0f), cVector2f(84, 16), _W("Banner Img:"), mpMidPanel);
	mpTxtSetImg      = mpSet->CreateWidgetTextBox(cVector3f(100.0f, 180.0f, 1.0f), cVector2f(180, 22), _W(""), mpMidPanel);
	mpTxtSetImg->SetCallbackOnLostFocus(false);

	mpLblSetDesc     = mpSet->CreateWidgetLabel(cVector3f(12.0f, 212.0f, 1.0f), cVector2f(240, 16), _W("Story Description (extra_english.lang):"), mpMidPanel);
	mpTxtSetDesc     = mpSet->CreateWidgetTextBox(cVector3f(12.0f, 230.0f, 1.0f), cVector2f(268, 24), _W(""), mpMidPanel);
	mpTxtSetDesc->SetCallbackOnLostFocus(false);

	mpBtnSaveSettings = mpSet->CreateWidgetButton(cVector3f(12.0f, 264.0f, 1.0f), cVector2f(136, 26), _W("Save Settings"), mpMidPanel);
	SetBtnIcon(mpBtnSaveSettings, "ui_save");
	mpBtnSaveSettings->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnSaveSettings_Pressed));

	mpBtnEditLang = mpSet->CreateWidgetButton(cVector3f(154.0f, 264.0f, 1.0f), cVector2f(136, 26), _W("Edit .lang File"), mpMidPanel);
	SetBtnIcon(mpBtnEditLang, "ui_lang");
	mpBtnEditLang->SetToolTip(_W("Open extra_english.lang inside the Lang Editor tab"));
	mpBtnEditLang->SetToolTipEnabled(true);
	mpBtnEditLang->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnEditLang_Pressed));

	mpHealthFrame = mpSet->CreateWidgetFrame(cVector3f(12.0f, 302.0f, 1.0f), cVector2f(268, 160), true, mpMidPanel);
	mpHealthFrame->SetDrawBackground(true);

	mpLblHealthTitle = mpSet->CreateWidgetLabel(cVector3f(10.0f, 9.0f, 1.0f), cVector2f(160, 16), _W("STORY HEALTH CHECK"), mpHealthFrame);
	mpLblHealthTitle->SetDefaultFontSize(cVector2f(12.0f, 12.0f));

	mpBtnDeepValidate = mpSet->CreateWidgetButton(cVector3f(174.0f, 5.0f, 1.0f), cVector2f(86.0f, 22.0f), _W("Deep Scan"), mpHealthFrame);
	SetBtnIcon(mpBtnDeepValidate, "ui_check");
	mpBtnDeepValidate->SetToolTip(_W("Deeply audit all maps, scripts, lamp lights & .lang entries for broken references"));
	mpBtnDeepValidate->SetToolTipEnabled(true);
	mpBtnDeepValidate->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnDeepValidate_Pressed));

	mpLblHealthBody = mpSet->CreateWidgetLabel(cVector3f(10.0f, 30.0f, 1.0f), cVector2f(248, 56), _W(""), mpHealthFrame);
	mpLblHealthBody->SetWordWrap(true);
	mpLblHealthBody->SetDefaultFontSize(cVector2f(11.5f, 11.5f));

	mpLstHealthIssues = mpSet->CreateWidgetListBox(cVector3f(8.0f, 90.0f, 1.0f), cVector2f(252, 62), mpHealthFrame);
	mpLstHealthIssues->SetBackgroundZ(0.001f);
	mpLstHealthIssues->SetToolTip(_W("Double-click any issue to jump straight to that map, entity, script, or .lang file"));
	mpLstHealthIssues->SetToolTipEnabled(true);
	mpLstHealthIssues->AddCallback(eGuiMessage_SelectionDoubleClick, this, kGuiCallback(HealthIssueList_DoubleClick));
	mpLstHealthIssues->SetVisible(false);
	mpLstHealthIssues->SetEnabled(false);

	// ================================================================
	// Right Column: Custom Story Assets Browser
	// ================================================================
	mpRightPanel = mpSet->CreateWidgetFrame(cVector3f(0, 0, 1.0f), cVector2f(300, 400), true, mpBGFrame);
	mpRightPanel->SetDrawBackground(true);

	mpLblAssetsHeader = mpSet->CreateWidgetLabel(cVector3f(12.0f, 10.0f, 1.0f), cVector2f(180, 18), _W("STORY ASSETS"), mpRightPanel);
	mpLblAssetsHeader->SetDefaultFontSize(cVector2f(13.0f, 13.0f));

	mpLblAssetsCount = mpSet->CreateWidgetLabel(cVector3f(0, 11.0f, 1.0f), cVector2f(110, 16), _W("0 files"), mpRightPanel);
	mpLblAssetsCount->SetTextAlign(eFontAlign_Right);

	mpRightDivider = mpSet->CreateWidgetFrame(cVector3f(12.0f, 32.0f, 1.0f), cVector2f(260, 1.0f), false, mpRightPanel);
	mpRightDivider->SetDrawBackground(true);

	mpCmbAssetCategory = mpSet->CreateWidgetComboBox(cVector3f(12.0f, 42.0f, 1.0f), cVector2f(260, 22), _W(""), mpRightPanel);
	for(int i = 0; i < glAssetCategoryCount; ++i)
		mpCmbAssetCategory->AddItem(gsAssetCategories[i]);
	mpCmbAssetCategory->SetSelectedItem(0, false, false);
	mpCmbAssetCategory->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(AssetFilter_Changed));

	mpTxtAssetSearch = mpSet->CreateWidgetTextBox(cVector3f(12.0f, 70.0f, 1.0f), cVector2f(260, 22), _W(""), mpRightPanel);
	mpTxtAssetSearch->SetCallbackOnLostFocus(false);
	mpTxtAssetSearch->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(AssetFilter_Changed));

	mpLstAssets = mpSet->CreateWidgetListBox(cVector3f(12.0f, 98.0f, 1.0f), cVector2f(260, 220), mpRightPanel);
	mpLstAssets->SetBackgroundZ(0.001f);
	mpLstAssets->AddCallback(eGuiMessage_SelectionDoubleClick, this, kGuiCallback(AssetList_DoubleClick));

	mpBtnOpenAsset = mpSet->CreateWidgetButton(cVector3f(12.0f, 0, 1.0f), cVector2f(126, 26), _W("Open in Editor"), mpRightPanel);
	SetBtnIcon(mpBtnOpenAsset, "ui_open");
	mpBtnOpenAsset->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnOpenAsset_Pressed));

	mpBtnCreateAssetDirs = mpSet->CreateWidgetButton(cVector3f(0, 0, 1.0f), cVector2f(126, 26), _W("Asset Folders"), mpRightPanel);
	SetBtnIcon(mpBtnCreateAssetDirs, "ui_folder_plus");
	mpBtnCreateAssetDirs->SetToolTip(_W("Create standard Amnesia subfolders (maps, entities, static_objects, textures, sounds, music, particles)"));
	mpBtnCreateAssetDirs->SetToolTipEnabled(true);
	mpBtnCreateAssetDirs->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnCreateAssetDirs_Pressed));

	// ================================================================
	// Bottom Status Bar
	// ================================================================
	mpStatusBar = mpSet->CreateWidgetFrame(cVector3f(0, 0, 2.0f), cVector2f(100, kStatusBarH), false, mpBGFrame);
	mpStatusBar->SetDrawBackground(true);

	mpStatusDivider = mpSet->CreateWidgetFrame(cVector3f(0, 0, 3.0f), cVector2f(100, 1.0f), false, mpStatusBar);
	mpStatusDivider->SetDrawBackground(true);

	mpLblStatus = mpSet->CreateWidgetLabel(cVector3f(12.0f, 6.0f, 1.0f), cVector2f(600.0f, 16.0f), _W("Ready  |  Double-click any map to open in Level Editor & sync its .hps script"), mpStatusBar);

	// Full Conversion Studio Sub-Tab Panel
	mpFcPanel = hplNew(cProjectFullConversionPanel, (this, mpEditor, mpSet, mpBGFrame));
	mpFcPanel->InitLayout();

	ApplyTheme();
	SwitchSubTab(0);
	UpdateLayout();
	RefreshAll();
}

void cProjectOverviewWindow::OnUpdate(float afTimeStep)
{
	if(mbPendingCloseNewStory)
	{
		CloseNewStoryDialog();
	}
	if(mpFcPanel && mpFcPanel->IsVisible())
	{
		mpFcPanel->Update(afTimeStep);
	}
}

void cProjectOverviewWindow::OnSetActive(bool abX)
{
	if(!abX)
	{
		if(mpFcPanel) mpFcPanel->StopAllAudition();
		return;
	}
	if(abX)
	{
		if(mlSelectedStory >= 0 && mlSelectedStory < (int)mvStories.size())
		{
			ScanStoryMaps();
			ScanStoryAssets();
			UpdateStoryHealth();
		}
	}
}

void cProjectOverviewWindow::OnChangeSize()
{
	UpdateLayout();
}

void cProjectOverviewWindow::OnResizeLayout(const cVector2f& avSize)
{
	SetPosition(cVector3f(0, mpEditor->GetTopOffset(), 0.05f));
	SetSize(avSize);
	UpdateLayout();
}

void cProjectOverviewWindow::ApplyTheme()
{
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();

	if(mpBGFrame)            mpBGFrame->SetBackGroundColor(pal.mBackdrop);
	if(mpTopBar)             mpTopBar->SetBackGroundColor(pal.mPanelSurface);
	if(mpTopBarDivider)      mpTopBarDivider->SetBackGroundColor(pal.mBorderSubtle);
	if(mpSubTabBar)          mpSubTabBar->SetBackGroundColor(pal.mHeaderBar);
	if(mpSubTabDivider)      mpSubTabDivider->SetBackGroundColor(pal.mBorderSubtle);
	if(mpSubTabAccentOverview) mpSubTabAccentOverview->SetBackGroundColor(pal.mAccent);
	if(mpSubTabAccentFC)     mpSubTabAccentFC->SetBackGroundColor(pal.mAccent);
	if(mpLblProjectTypeBadge) mpLblProjectTypeBadge->SetDefaultFontColor(pal.mAccent);
	if(mpLblStory)           mpLblStory->SetDefaultFontColor(pal.mTextPrimary);
	if(mpLblStoryPath)       mpLblStoryPath->SetDefaultFontColor(pal.mTextMuted);
	if(mpFcPanel)            mpFcPanel->ApplyTheme();

	if(mpLeftPanel)          mpLeftPanel->SetBackGroundColor(pal.mPanelSurface);
	if(mpLblMapsHeader)      mpLblMapsHeader->SetDefaultFontColor(pal.mAccent);
	if(mpLblMapsCount)       mpLblMapsCount->SetDefaultFontColor(pal.mTextMuted);
	if(mpLeftDivider)        mpLeftDivider->SetBackGroundColor(pal.mBorderSubtle);
	if(mpInspectorFrame)     mpInspectorFrame->SetBackGroundColor(pal.mInputWell);
	if(mpLblInspectorTitle)  mpLblInspectorTitle->SetDefaultFontColor(pal.mAccent);
	if(mpLblInspectorBody)   mpLblInspectorBody->SetDefaultFontColor(pal.mTextPrimary);

	if(mpMidPanel)           mpMidPanel->SetBackGroundColor(pal.mPanelSurface);
	if(mpLblSettingsHeader)  mpLblSettingsHeader->SetDefaultFontColor(pal.mAccent);
	if(mpMidDivider)         mpMidDivider->SetBackGroundColor(pal.mBorderSubtle);
	if(mpHealthFrame)        mpHealthFrame->SetBackGroundColor(pal.mInputWell);
	if(mpLblHealthTitle)     mpLblHealthTitle->SetDefaultFontColor(pal.mAccent);
	if(mpLblHealthBody)      mpLblHealthBody->SetDefaultFontColor(pal.mTextPrimary);

	if(mpRightPanel)         mpRightPanel->SetBackGroundColor(pal.mPanelSurface);
	if(mpLblAssetsHeader)    mpLblAssetsHeader->SetDefaultFontColor(pal.mAccent);
	if(mpLblAssetsCount)     mpLblAssetsCount->SetDefaultFontColor(pal.mTextMuted);
	if(mpRightDivider)       mpRightDivider->SetBackGroundColor(pal.mBorderSubtle);

	if(mpStatusBar)          mpStatusBar->SetBackGroundColor(pal.mHeaderBar);
	if(mpStatusDivider)      mpStatusDivider->SetBackGroundColor(pal.mBorderSubtle);
	if(mpLblStatus)          mpLblStatus->SetDefaultFontColor(pal.mTextMuted);
}

//--------------------------------------------------------------------
// Responsive 3-Column Layout
//--------------------------------------------------------------------

void cProjectOverviewWindow::UpdateLayout()
{
	if(mpBGFrame == NULL || mpTopBar == NULL)
		return;

	cVector2f vTotal = mpBGFrame->GetSize();
	if(vTotal.x < 640.0f) vTotal.x = 640.0f;
	if(vTotal.y < 360.0f) vTotal.y = 360.0f;

	// Top Bar
	mpTopBar->SetPosition(cVector3f(0, 0, 2.0f));
	mpTopBar->SetSize(cVector2f(vTotal.x, kTopBarH));
	mpTopBarDivider->SetSize(cVector2f(vTotal.x, 1.0f));

	if(mpSubTabBar)
	{
		mpSubTabBar->SetPosition(cVector3f(0, kTopBarH, 2.0f));
		mpSubTabBar->SetSize(cVector2f(vTotal.x, kSubTabBarH));
	}
	if(mpSubTabDivider)
		mpSubTabDivider->SetSize(cVector2f(vTotal.x, 1.0f));

	float fPathW = vTotal.x - 1150.0f;
	bool bShowPath = (fPathW >= 110.0f);
	mpLblStoryPath->SetVisible(bShowPath);
	if(bShowPath)
	{
		mpLblStoryPath->SetPosition(cVector3f(vTotal.x - fPathW - 12.0f, 11.0f, 1.0f));
		mpLblStoryPath->SetSize(cVector2f(fPathW, 18.0f));
	}

	// Bottom Status Bar
	float fStatusY = vTotal.y - kStatusBarH;
	mpStatusBar->SetPosition(cVector3f(0, fStatusY, 2.0f));
	mpStatusBar->SetSize(cVector2f(vTotal.x, kStatusBarH));
	mpStatusDivider->SetSize(cVector2f(vTotal.x, 1.0f));
	mpLblStatus->SetSize(cVector2f(vTotal.x - 24.0f, 16.0f));

	// Full Conversion Studio Panel Bounds
	float fContentTop = kTopBarH + kSubTabBarH;
	if(mpFcPanel)
		mpFcPanel->SetBounds(cVector3f(0.0f, fContentTop, 1.0f), cVector2f(vTotal.x, cMath::Max(200.0f, fStatusY - fContentTop)));

	// 3 Columns (Overview Sub-Tab)
	const float fPad = 10.0f;
	const float fGap = 10.0f;
	float fColY = fContentTop + fPad;
	float fColH = fStatusY - fColY - fPad;
	if(fColH < 200.0f) fColH = 200.0f;

	float fAvailW = vTotal.x - fPad * 2.0f - fGap * 2.0f;
	float fLeftW = floorf(fAvailW * 0.42f);
	float fMidW  = floorf(fAvailW * 0.31f);
	float fRightW = fAvailW - fLeftW - fMidW;

	if(fMidW < 270.0f)
	{
		float fDelta = 270.0f - fMidW;
		fMidW = 270.0f;
		fLeftW = cMath::Max(240.0f, fLeftW - fDelta * 0.5f);
		fRightW = cMath::Max(180.0f, fAvailW - fLeftW - fMidW);
	}

	// ---- Left Column: Maps & Scripts ----
	mpLeftPanel->SetPosition(cVector3f(fPad, fColY, 1.0f));
	mpLeftPanel->SetSize(cVector2f(fLeftW, fColH));
	float fLInner = fLeftW - 24.0f;
	mpLblMapsCount->SetPosition(cVector3f(fLeftW - 172.0f, 11.0f, 1.0f));
	mpLeftDivider->SetSize(cVector2f(fLInner, 1.0f));

	float fCreateBtnW = 158.0f;
	mpTxtNewMapName->SetSize(cVector2f(cMath::Max(80.0f, fLInner - fCreateBtnW - 6.0f), 24.0f));
	mpBtnCreateMap->SetPosition(cVector3f(12.0f + fLInner - fCreateBtnW, 42.0f, 1.0f));
	mpBtnCreateMap->SetSize(cVector2f(fCreateBtnW, 24.0f));
	mpTxtMapSearch->SetSize(cVector2f(fLInner, 22.0f));

	float fBtnBlockH = 94.0f;
	float fInspectorH = (fColH < 410.0f) ? cMath::Clamp(fColH - 294.0f, 70.0f, 114.0f) : 114.0f;
	float fMapListH = fColH - 100.0f - fBtnBlockH - fInspectorH - 22.0f;
	if(fMapListH < 56.0f) fMapListH = 56.0f;

	mpLstMaps->SetSize(cVector2f(fLInner, fMapListH));

	float fPlayY = 100.0f + fMapListH + 8.0f;
	mpBtnPlayMapDev->SetPosition(cVector3f(12.0f, fPlayY, 1.0f));
	mpBtnPlayMapDev->SetSize(cVector2f(fLInner, 27.0f));
	if(mpEditor && mpEditor->GetToolhubHost())
	{
		int lDW = 1280, lDH = 720;
		mpEditor->GetToolhubHost()->GetDevModeResolution(lDW, lDH);
		mpBtnPlayMapDev->SetToolTip(_W("Launch Amnesia directly into this map (Windowed ") +
			cString::ToStringW(lDW) + _W("x") + cString::ToStringW(lDH) + _W(" + Debug Menu + Dev Mode)"));
	}

	float fRow1Y = fPlayY + 32.0f;
	float fRow2Y = fRow1Y + 30.0f;
	float fThirdW = floorf((fLInner - 12.0f) / 3.0f);

	mpBtnOpenMap->SetPosition(cVector3f(12.0f, fRow1Y, 1.0f));
	mpBtnOpenMap->SetSize(cVector2f(fThirdW, 25.0f));
	mpBtnEditHps->SetPosition(cVector3f(12.0f + fThirdW + 6.0f, fRow1Y, 1.0f));
	mpBtnEditHps->SetSize(cVector2f(fThirdW, 25.0f));
	mpBtnSetStartMap->SetPosition(cVector3f(12.0f + (fThirdW + 6.0f) * 2.0f, fRow1Y, 1.0f));
	mpBtnSetStartMap->SetSize(cVector2f(fLInner - (fThirdW + 6.0f) * 2.0f, 25.0f));

	mpBtnCreateHps->SetPosition(cVector3f(12.0f, fRow2Y, 1.0f));
	mpBtnCreateHps->SetSize(cVector2f(fThirdW, 24.0f));
	mpBtnDuplicateMap->SetPosition(cVector3f(12.0f + fThirdW + 6.0f, fRow2Y, 1.0f));
	mpBtnDuplicateMap->SetSize(cVector2f(fThirdW, 24.0f));
	mpBtnDeleteMap->SetPosition(cVector3f(12.0f + (fThirdW + 6.0f) * 2.0f, fRow2Y, 1.0f));
	mpBtnDeleteMap->SetSize(cVector2f(fLInner - (fThirdW + 6.0f) * 2.0f, 24.0f));

	float fInspY = cMath::Max(fRow2Y + 30.0f, fColH - fInspectorH - 10.0f);
	float fActualInspH = cMath::Max(54.0f, fColH - fInspY - 8.0f);
	mpInspectorFrame->SetPosition(cVector3f(12.0f, fInspY, 1.0f));
	mpInspectorFrame->SetSize(cVector2f(fLInner, fActualInspH));
	mpLblInspectorTitle->SetSize(cVector2f(fLInner - 20.0f, 16.0f));
	mpLblInspectorBody->SetSize(cVector2f(fLInner - 20.0f, cMath::Max(24.0f, fActualInspH - 30.0f)));

	// ---- Middle Column: Story Settings & Health ----
	float fMidX = fPad + fLeftW + fGap;
	mpMidPanel->SetPosition(cVector3f(fMidX, fColY, 1.0f));
	mpMidPanel->SetSize(cVector2f(fMidW, fColH));
	float fMInner = fMidW - 24.0f;
	float fInputX = 100.0f;
	float fInputW = cMath::Max(80.0f, fMidW - fInputX - 12.0f);

	mpMidDivider->SetSize(cVector2f(fMInner, 1.0f));
	mpTxtSetName->SetSize(cVector2f(fInputW, 22.0f));
	mpTxtSetAuthor->SetSize(cVector2f(fInputW, 22.0f));
	mpTxtSetMapsDir->SetSize(cVector2f(fInputW, 22.0f));
	mpTxtSetStartMap->SetSize(cVector2f(fInputW, 22.0f));

	float fAutoW = 48.0f;
	mpTxtSetStartPos->SetSize(cVector2f(cMath::Max(60.0f, fInputW - fAutoW - 5.0f), 22.0f));
	mpBtnPickStartPos->SetPosition(cVector3f(fInputX + fInputW - fAutoW, 152.0f, 1.0f));
	mpBtnPickStartPos->SetSize(cVector2f(fAutoW, 22.0f));

	mpTxtSetImg->SetSize(cVector2f(fInputW, 22.0f));
	mpTxtSetDesc->SetSize(cVector2f(fMInner, 24.0f));

	float fHalfM = floorf((fMInner - 6.0f) * 0.5f);
	mpBtnSaveSettings->SetPosition(cVector3f(12.0f, 264.0f, 1.0f));
	mpBtnSaveSettings->SetSize(cVector2f(fHalfM, 26.0f));
	mpBtnEditLang->SetPosition(cVector3f(12.0f + fHalfM + 6.0f, 264.0f, 1.0f));
	mpBtnEditLang->SetSize(cVector2f(fMInner - fHalfM - 6.0f, 26.0f));

	float fHealthY = 302.0f;
	float fHealthH = cMath::Max(72.0f, fColH - fHealthY - 10.0f);
	mpHealthFrame->SetPosition(cVector3f(12.0f, fHealthY, 1.0f));
	mpHealthFrame->SetSize(cVector2f(fMInner, fHealthH));
	mpLblHealthTitle->SetSize(cVector2f(cMath::Max(100.0f, fMInner - 106.0f), 16.0f));
	if(mpBtnDeepValidate)
		mpBtnDeepValidate->SetPosition(cVector3f(fMInner - 94.0f, 5.0f, 1.0f));
	if(mpLstHealthIssues && mpLstHealthIssues->IsVisible())
	{
		float fBodyH = 34.0f;
		mpLblHealthBody->SetPosition(cVector3f(10.0f, 28.0f, 1.0f));
		mpLblHealthBody->SetSize(cVector2f(fMInner - 20.0f, fBodyH));
		mpLstHealthIssues->SetPosition(cVector3f(8.0f, 28.0f + fBodyH + 4.0f, 1.0f));
		mpLstHealthIssues->SetSize(cVector2f(fMInner - 16.0f, cMath::Max(32.0f, fHealthH - 28.0f - fBodyH - 10.0f)));
	}
	else
	{
		mpLblHealthBody->SetPosition(cVector3f(10.0f, 30.0f, 1.0f));
		mpLblHealthBody->SetSize(cVector2f(fMInner - 20.0f, fHealthH - 36.0f));
	}

	// ---- Right Column: Story Assets ----
	float fRightX = fMidX + fMidW + fGap;
	mpRightPanel->SetPosition(cVector3f(fRightX, fColY, 1.0f));
	mpRightPanel->SetSize(cVector2f(fRightW, fColH));
	float fRInner = fRightW - 24.0f;

	mpLblAssetsCount->SetPosition(cVector3f(fRightW - 122.0f, 11.0f, 1.0f));
	mpRightDivider->SetSize(cVector2f(fRInner, 1.0f));
	mpCmbAssetCategory->SetSize(cVector2f(fRInner, 22.0f));
	mpTxtAssetSearch->SetSize(cVector2f(fRInner, 22.0f));

	float fAssetListH = cMath::Max(80.0f, fColH - 98.0f - 44.0f);
	mpLstAssets->SetSize(cVector2f(fRInner, fAssetListH));

	float fAssetBtnY = fColH - 36.0f;
	float fHalfR = floorf((fRInner - 6.0f) * 0.5f);
	mpBtnOpenAsset->SetPosition(cVector3f(12.0f, fAssetBtnY, 1.0f));
	mpBtnOpenAsset->SetSize(cVector2f(fHalfR, 26.0f));
	mpBtnCreateAssetDirs->SetPosition(cVector3f(12.0f + fHalfR + 6.0f, fAssetBtnY, 1.0f));
	mpBtnCreateAssetDirs->SetSize(cVector2f(fRInner - fHalfR - 6.0f, 26.0f));
}

void cProjectOverviewWindow::SetStatus(const tWString& asMsg, bool abIsError, bool abIsSuccess)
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

//--------------------------------------------------------------------
// Story Discovery & Scanning
//--------------------------------------------------------------------

void cProjectOverviewWindow::RefreshAll()
{
	tWString sPrevFolder = GetActiveStoryFolder();
	ScanCustomStories();
	if(!sPrevFolder.empty())
	{
		SelectStoryByFolder(sPrevFolder);
		return;
	}
	else if(!mvStories.empty() && mlSelectedStory < 0)
	{
		mlSelectedStory = 0;
		mbSyncingStoryCombo = true;
		mpCmbStory->SetSelectedItem(0, false, false);
		mbSyncingStoryCombo = false;
	}
	LoadSelectedStoryDetails();
}

tWString cProjectOverviewWindow::GetActiveStoryFolder() const
{
	if(mlSelectedStory >= 0 && mlSelectedStory < (int)mvStories.size())
		return mvStories[mlSelectedStory].msFolderName;
	return _W("");
}

void cProjectOverviewWindow::SelectStoryByFolder(const tWString& asFolderName)
{
	if(asFolderName.empty()) return;
	tWString sTarget = cString::ToLowerCaseW(asFolderName);
	for(size_t i = 0; i < mvStories.size(); ++i)
	{
		if(cString::ToLowerCaseW(mvStories[i].msFolderName) == sTarget)
		{
			mlSelectedStory = (int)i;
			if(mpCmbStory)
			{
				mbSyncingStoryCombo = true;
				mpCmbStory->SetSelectedItem((int)i, false, false);
				mbSyncingStoryCombo = false;
			}
			LoadSelectedStoryDetails();
			return;
		}
	}
}

void cProjectOverviewWindow::ScanCustomStories()
{
	mvStories.clear();

	// 1. Scan Custom Stories in custom_stories/
	tWStringList lstFolders;
	if(cPlatform::FolderExists(msCustomStoriesRoot))
		cPlatform::FindFoldersInDir(lstFolders, msCustomStoriesRoot, false, false);

	for(tWStringListIt it = lstFolders.begin(); it != lstFolders.end(); ++it)
	{
		const tWString& sFolder = *it;
		if(sFolder.empty() || sFolder == _W(".") || sFolder == _W(".."))
			continue;

		cProjectStoryInfo info;
		info.mbIsFullConversion = false;
		info.msFolderName = sFolder;
		info.msRootDir = msCustomStoriesRoot + sFolder + _W("/");
		info.msDisplayName = sFolder;
		info.msAuthor = _W("");
		info.msMapsFolder = _W("maps/");
		info.msStartMap = _W("");
		info.msStartPos = _W("PlayerStartArea_1");
		info.msImgFile = _W("");
		info.msExtraLangPrefix = _W("extra_");
		info.mbHasConfig = false;

		tWString sCfgPath = info.msRootDir + _W("custom_story_settings.cfg");
		if(cPlatform::FileExists(sCfgPath))
		{
			cConfigFile* pCfg = hplNew(cConfigFile, (sCfgPath));
			if(pCfg->Load())
			{
				info.mbHasConfig = true;
				tWString sName = cString::To16Char(pCfg->GetString("Main", "Name", ""));
				if(!sName.empty()) info.msDisplayName = sName;
				info.msAuthor          = cString::To16Char(pCfg->GetString("Main", "Author", ""));
				info.msMapsFolder      = cString::AddSlashAtEndW(cString::To16Char(pCfg->GetString("Main", "MapsFolder", "maps")));
				info.msStartMap        = cString::To16Char(pCfg->GetString("Main", "StartMap", ""));
				info.msStartPos        = cString::To16Char(pCfg->GetString("Main", "StartPos", "PlayerStartArea_1"));
				info.msImgFile         = cString::To16Char(pCfg->GetString("Main", "ImgFile", ""));
				info.msExtraLangPrefix = cString::To16Char(pCfg->GetString("Main", "ExtraLangFilePrefix", "extra_"));
			}
			hplDelete(pCfg);
		}

		ReadExtraLangDescription(info.msRootDir, info.msDescription);
		mvStories.push_back(info);
	}

	// 2. Scan Standalone Full Conversions in <GameDir>/<fc_folder>/config/main_init.cfg
	tWString sGameDir = cString::AddSlashAtEndW(cString::ReplaceCharToW(mpEditor->GetWorkingDir(), _W("\\"), _W("/")));
	tWStringList lstRootDirs;
	if(cPlatform::FolderExists(sGameDir))
		cPlatform::FindFoldersInDir(lstRootDirs, sGameDir, false, false);

	static const char* kStockDirs[] = {
		"config", "maps", "entities", "static_objects", "textures", "sounds", "music",
		"particles", "shaders", "fonts", "gui", "graphics", "lang", "custom_stories",
		"redist", "libs", "libs64", "lib64", "assets", "build", "dist", "core", "billboards",
		"commentary", "flashbacks", "lights", "misc", "models", "viewer"
	};

	for(tWStringListIt it = lstRootDirs.begin(); it != lstRootDirs.end(); ++it)
	{
		const tWString& sFolder = *it;
		if(sFolder.empty() || sFolder == _W(".") || sFolder == _W("..")) continue;

		tString sLow = ToLowerAscii(cString::To8Char(sFolder));
		bool bIsStock = false;
		for(size_t k = 0; k < sizeof(kStockDirs) / sizeof(kStockDirs[0]); ++k)
		{
			if(sLow == kStockDirs[k]) { bIsStock = true; break; }
		}
		if(bIsStock) continue;

		tWString sFcRoot = sGameDir + sFolder + _W("/");
		tWString sInitPath = sFcRoot + _W("config/main_init.cfg");
		if(!cPlatform::FileExists(sInitPath)) continue;

		cProjectStoryInfo info;
		info.mbIsFullConversion = true;
		info.mbHasConfig = true;
		info.msFolderName = sFolder;
		info.msRootDir = sFcRoot;
		info.msDisplayName = sFolder;
		info.msMainInitPath = sInitPath;
		info.msGameCfgPath = sFcRoot + _W("config/game.cfg");
		info.msMenuCfgPath = sFcRoot + _W("config/menu.cfg");
		info.msResourcesCfgPath = sFcRoot + _W("resources.cfg");
		info.msLangDir = sFcRoot + _W("config/lang_main/");
		info.msMapsFolder = _W("maps/");
		info.msStartPos = _W("PlayerStartArea_1");
		info.msPersonalSaveFolder = sFolder;

		TiXmlDocument docInit;
		if(docInit.LoadFile(cString::To8Char(sInitPath).c_str()))
		{
			if(TiXmlElement* pVars = docInit.FirstChildElement("Variables"))
			{
				if(const char* szN = pVars->Attribute("GameName"))
					if(szN[0]) info.msDisplayName = cString::To16Char(szN);
			}
			if(TiXmlElement* pDirs = docInit.FirstChildElement("Directories"))
			{
				if(const char* szS = pDirs->Attribute("MainSaveFolder"))
					if(szS[0]) info.msPersonalSaveFolder = cString::To16Char(szS);
				if(const char* szL = pDirs->Attribute("GameLanguageFolder"))
				{
					if(szL[0])
					{
						tWString sL = cString::AddSlashAtEndW(cString::ReplaceCharToW(cString::To16Char(szL), _W("\\"), _W("/")));
						info.msLangDir = sGameDir + sL;
					}
				}
			}
			if(TiXmlElement* pCfg = docInit.FirstChildElement("ConfigFiles"))
			{
				auto ResolveCfg = [&](const char* szAttr, tWString& rOut)
				{
					if(const char* szP = pCfg->Attribute(szAttr))
					{
						if(szP[0])
						{
							tWString sRel = cString::ReplaceCharToW(cString::To16Char(szP), _W("\\"), _W("/"));
							while(!sRel.empty() && sRel[0] == L'/') sRel.erase(0, 1);
							rOut = sGameDir + sRel;
						}
					}
				};
				ResolveCfg("Game", info.msGameCfgPath);
				ResolveCfg("Menu", info.msMenuCfgPath);
				ResolveCfg("Resources", info.msResourcesCfgPath);
			}
			if(TiXmlElement* pStart = docInit.FirstChildElement("StartMap"))
			{
				if(const char* szF = pStart->Attribute("File")) info.msStartMap = cString::To16Char(szF);
				if(const char* szP = pStart->Attribute("Pos"))  info.msStartPos = cString::To16Char(szP);
				if(const char* szD = pStart->Attribute("Folder"))
				{
					tString sDir = cString::ReplaceCharTo(szD, "\\", "/");
					tString sPrefix = cString::To8Char(sFolder) + "/";
					if(ToLowerAscii(sDir).find(ToLowerAscii(sPrefix)) == 0)
						sDir = sDir.substr(sPrefix.size());
					if(!sDir.empty()) info.msMapsFolder = cString::AddSlashAtEndW(cString::To16Char(sDir));
				}
			}
		}

		mvStories.push_back(info);
	}

	std::sort(mvStories.begin(), mvStories.end(), CompareStoryInfo);

	if(mpCmbStory)
	{
		mbSyncingStoryCombo = true;
		mpCmbStory->ClearItems();
		for(size_t i = 0; i < mvStories.size(); ++i)
		{
			tWString sLabel = mvStories[i].mbIsFullConversion ? _W("[FC] ") : _W("[CS] ");
			sLabel += mvStories[i].msDisplayName;
			if(mvStories[i].msDisplayName != mvStories[i].msFolderName)
				sLabel += _W(" (") + mvStories[i].msFolderName + _W(")");
			mpCmbStory->AddItem(sLabel);
		}
		if(mvStories.empty())
		{
			mlSelectedStory = -1;
			mpCmbStory->SetText(_W("(No projects found - click New Project)"));
		}
		else
		{
			if(mlSelectedStory < 0 || mlSelectedStory >= (int)mvStories.size())
				mlSelectedStory = 0;
			mpCmbStory->SetSelectedItem(mlSelectedStory, false, false);
		}
		mbSyncingStoryCombo = false;
	}
}

void cProjectOverviewWindow::LoadSelectedStoryDetails()
{
	// Clear any previous story's Deep Scan results so stale issues never bleed across stories
	mvHealthIssues.clear();
	if(mpLstHealthIssues)
	{
		mpLstHealthIssues->ClearItems();
		mpLstHealthIssues->SetVisible(false);
		mpLstHealthIssues->SetEnabled(false);
	}

	if(mlSelectedStory < 0 || mlSelectedStory >= (int)mvStories.size())
	{
		mvMaps.clear();
		mvAssets.clear();
		PopulateMapList();
		PopulateAssetList();
		if(mpLblStoryPath) mpLblStoryPath->SetText(_W("custom_stories/"));
		if(mpTxtSetName) mpTxtSetName->SetText(_W(""));
		if(mpTxtSetAuthor) mpTxtSetAuthor->SetText(_W(""));
		if(mpTxtSetMapsDir) mpTxtSetMapsDir->SetText(_W("maps/"));
		if(mpTxtSetStartMap) mpTxtSetStartMap->SetText(_W(""));
		if(mpTxtSetStartPos) mpTxtSetStartPos->SetText(_W("PlayerStartArea_1"));
		if(mpTxtSetImg) mpTxtSetImg->SetText(_W(""));
		if(mpTxtSetDesc) mpTxtSetDesc->SetText(_W(""));
		if(mpLblHealthBody) mpLblHealthBody->SetText(_W("Create or select a Custom Story or Full Conversion to inspect maps, settings, and assets."));
		if(mpLblProjectTypeBadge) mpLblProjectTypeBadge->SetText(_W("No project selected"));
		if(mpFcPanel) mpFcPanel->BindProject(NULL);
		return;
	}

	const cProjectStoryInfo& st = mvStories[mlSelectedStory];
	if(mpEditor && mpEditor->GetEngine() && cPlatform::FolderExists(st.msRootDir))
	{
		mpEditor->GetEngine()->GetResources()->AddResourceDir(st.msRootDir, true);
	}
	if(mpLblStoryPath)
		mpLblStoryPath->SetText(st.mbIsFullConversion ? (st.msFolderName + _W("/ (FC)")) : (_W("custom_stories/") + st.msFolderName + _W("/")));
	if(mpLblProjectTypeBadge)
		mpLblProjectTypeBadge->SetText(st.mbIsFullConversion ? _W("Active Mode: FULL CONVERSION  (game.cfg / menu.cfg / resources.cfg unlocked)") : _W("Active Mode: CUSTOM STORY"));
	if(mpLblSettingsHeader)
		mpLblSettingsHeader->SetText(st.mbIsFullConversion ? _W("FULL CONVERSION QUICK INFO") : _W("STORY SETTINGS"));
	if(mpTxtSetName)     mpTxtSetName->SetText(st.msDisplayName);
	if(mpTxtSetAuthor)   mpTxtSetAuthor->SetText(st.msAuthor);
	if(mpTxtSetMapsDir)  mpTxtSetMapsDir->SetText(st.msMapsFolder);
	if(mpTxtSetStartMap) mpTxtSetStartMap->SetText(st.msStartMap);
	if(mpTxtSetStartPos) mpTxtSetStartPos->SetText(st.msStartPos);
	if(mpTxtSetImg)      mpTxtSetImg->SetText(st.msImgFile);
	if(mpTxtSetDesc)     mpTxtSetDesc->SetText(st.msDescription);

	if(mpFcPanel) mpFcPanel->BindProject(&st);

	ScanStoryMaps();
	ScanStoryAssets();
	UpdateStoryHealth();
}

void cProjectOverviewWindow::ScanStoryMaps()
{
	mvMaps.clear();
	if(mlSelectedStory < 0 || mlSelectedStory >= (int)mvStories.size())
	{
		PopulateMapList();
		return;
	}

	const cProjectStoryInfo& st = mvStories[mlSelectedStory];
	tWString sMapsDir = st.msRootDir + cString::AddSlashAtEndW(st.msMapsFolder);
	tWString sStartLow = cString::ToLowerCaseW(st.msStartMap);

	if(cPlatform::FolderExists(sMapsDir))
	{
		tWStringList lstMapFiles;
		cPlatform::FindFilesInDir(lstMapFiles, sMapsDir, _W("*.map"), false);
		for(tWStringListIt it = lstMapFiles.begin(); it != lstMapFiles.end(); ++it)
		{
			cProjectMapEntry e;
			e.msFileName = *it;
			e.msFullPath = sMapsDir + *it;
			e.msHpsPath = cString::SetFileExtW(e.msFullPath, _W("hps"));
			e.msCachePath = cString::SetFileExtW(e.msFullPath, _W("map_cache"));
			e.mbHasHps = cPlatform::FileExists(e.msHpsPath);
			e.mbHasCache = cPlatform::FileExists(e.msCachePath);
			e.mbIsStartMap = (!sStartLow.empty() && cString::ToLowerCaseW(*it) == sStartLow);
			e.mlFileSize = cPlatform::GetFileSize(e.msFullPath);
			mvMaps.push_back(e);
		}
	}

	std::sort(mvMaps.begin(), mvMaps.end(), CompareMapEntry);
	PopulateMapList();
}

void cProjectOverviewWindow::PopulateMapList()
{
	if(mpLstMaps == NULL) return;

	int lPrevSel = mpLstMaps->GetSelectedItem();
	mpLstMaps->ClearItems();
	mvFilteredMapIndices.clear();

	tString sSearch = mpTxtMapSearch ? ToLowerAscii(cString::To8Char(mpTxtMapSearch->GetText())) : "";

	int lHpsCount = 0;
	for(size_t i = 0; i < mvMaps.size(); ++i)
	{
		if(mvMaps[i].mbHasHps) lHpsCount++;
		if(!sSearch.empty() && ToLowerAscii(cString::To8Char(mvMaps[i].msFileName)).find(sSearch) == tString::npos)
			continue;

		tWString sRow;
		if(mvMaps[i].mbIsStartMap) sRow += _W("[START] ");
		sRow += mvMaps[i].mbHasHps ? _W("[.hps] ") : _W("[no hps] ");
		if(mvMaps[i].mbHasCache) sRow += _W("[cache] ");
		sRow += mvMaps[i].msFileName;

		mpLstMaps->AddItem(sRow);
		mvFilteredMapIndices.push_back((int)i);
	}

	if(mpLblMapsCount)
	{
		mpLblMapsCount->SetText(
			cString::ToStringW((int)mvMaps.size()) + _W(" maps | ") +
			cString::ToStringW(lHpsCount) + _W(" scripts"));
	}

	if(!mvFilteredMapIndices.empty())
	{
		int lSel = cMath::Clamp(lPrevSel < 0 ? 0 : lPrevSel, 0, (int)mvFilteredMapIndices.size() - 1);
		mpLstMaps->SetSelectedItem(lSel, false, false);
	}

	UpdateSelectedMapInspector();
}

void cProjectOverviewWindow::UpdateSelectedMapInspector()
{
	if(mpLblInspectorBody == NULL || mpLstMaps == NULL) return;

	int lSel = mpLstMaps->GetSelectedItem();
	if(lSel < 0 || lSel >= (int)mvFilteredMapIndices.size())
	{
		mpLblInspectorBody->SetText(_W("No map selected.\nEnter a map name above and click '+ Create Map & .hps' to generate a new map + script pair."));
		return;
	}

	const cProjectMapEntry& m = mvMaps[mvFilteredMapIndices[lSel]];
	int lEnts = 0, lStatics = 0, lLights = 0, lAreas = 0;
	tStringVec vStartAreas;
	InspectMapXml(m.msFullPath, lEnts, lStatics, lLights, lAreas, vStartAreas);

	tString sStartList;
	for(size_t i = 0; i < vStartAreas.size(); ++i)
	{
		if(i > 0) sStartList += ", ";
		sStartList += vStartAreas[i];
	}
	if(sStartList.empty()) sStartList = "(none found!)";

	tString sScriptInfo = m.mbHasHps
		? (cString::ToString(CountFileLines(m.msHpsPath)) + " lines")
		: "Missing (.hps not created)";

	tString sSummary =
		"File: " + cString::To8Char(m.msFileName) + " (" + FormatFileSize(m.mlFileSize) + ")" +
		(m.mbIsStartMap ? "  [StartMap]\n" : "\n") +
		"Objects: " + cString::ToString(lStatics) + " static, " +
		cString::ToString(lEnts) + " entities, " +
		cString::ToString(lLights) + " lights, " +
		cString::ToString(lAreas) + " areas\n" +
		"PlayerStarts: " + sStartList + "\n" +
		"Script: " + sScriptInfo;

	mpLblInspectorBody->SetText(cString::To16Char(sSummary));
}

void cProjectOverviewWindow::UpdateStoryHealth()
{
	if(mpLblHealthBody == NULL) return;
	if(mlSelectedStory < 0 || mlSelectedStory >= (int)mvStories.size())
		return;

	const cProjectStoryInfo& st = mvStories[mlSelectedStory];
	tWString sMapsDir = st.msRootDir + cString::AddSlashAtEndW(st.msMapsFolder);
	tWString sStartMapPath = sMapsDir + st.msStartMap;
	tWString sLangPath = st.mbIsFullConversion
		? (cString::AddSlashAtEndW(st.msLangDir) + _W("english.lang"))
		: (st.msRootDir + _W("extra_english.lang"));

	tString sReport;
	if(st.mbIsFullConversion)
	{
		sReport += (!st.msMainInitPath.empty() && cPlatform::FileExists(st.msMainInitPath))
			? "[OK] config/main_init.cfg found\n" : "[ERR] Missing config/main_init.cfg\n";
		bool bGameOk = (!st.msGameCfgPath.empty() && cPlatform::FileExists(st.msGameCfgPath));
		bool bMenuOk = (!st.msMenuCfgPath.empty() && cPlatform::FileExists(st.msMenuCfgPath));
		bool bResOk  = (!st.msResourcesCfgPath.empty() && cPlatform::FileExists(st.msResourcesCfgPath));
		if(bGameOk && bMenuOk && bResOk)
			sReport += "[OK] game.cfg, menu.cfg & resources.cfg ready\n";
		else
			sReport += "[WARN] Missing FC config(s) - check Full Conversion Settings\n";
	}
	else
	{
		sReport += st.mbHasConfig ? "[OK] custom_story_settings.cfg found\n" : "[ERR] Missing custom_story_settings.cfg\n";
	}

	bool bStartMapOk = (!st.msStartMap.empty() && cPlatform::FileExists(sStartMapPath));
	if(bStartMapOk)
		sReport += "[OK] StartMap exists (" + cString::To8Char(st.msStartMap) + ")\n";
	else
		sReport += "[ERR] StartMap missing! Select a map & click 'Set StartMap'\n";

	msDetectedStartPos.clear();
	if(bStartMapOk)
	{
		int a = 0, b = 0, c = 0, d = 0;
		tStringVec vStarts;
		InspectMapXml(sStartMapPath, a, b, c, d, vStarts);
		if(!vStarts.empty())
			msDetectedStartPos = vStarts[0];

		tString sWantPos = cString::To8Char(st.msStartPos);
		bool bFoundPos = false;
		for(size_t i = 0; i < vStarts.size(); ++i)
		{
			if(vStarts[i] == sWantPos) { bFoundPos = true; break; }
		}
		if(bFoundPos)
			sReport += "[OK] StartPos '" + sWantPos + "' verified in StartMap\n";
		else if(!vStarts.empty())
			sReport += "[WARN] StartPos '" + sWantPos + "' not in StartMap (found: " + vStarts[0] + ")\n";
		else
			sReport += "[WARN] No PlayerStartArea found in StartMap!\n";
	}

	if(st.mbIsFullConversion)
	{
		sReport += cPlatform::FileExists(sLangPath)
			? "[OK] lang_main/english.lang found\n"
			: "[WARN] lang_main/english.lang missing\n";
		tWString sGameDir = cString::AddSlashAtEndW(cString::ReplaceCharToW(mpEditor->GetWorkingDir(), _W("\\"), _W("/")));
		bool bBat = cPlatform::FileExists(sGameDir + _W("Launch_") + st.msFolderName + _W(".bat"));
		bool bSh  = cPlatform::FileExists(sGameDir + _W("launch_") + st.msFolderName + _W(".sh"));
		if(bBat && bSh)
			sReport += "[OK] Standalone .bat & .sh launchers present\n";
		else
			sReport += "[INFO] Tip: Click 'Build Launchers' in Full Conversion Settings\n";
	}
	else
	{
		sReport += cPlatform::FileExists(sLangPath)
			? "[OK] extra_english.lang found\n"
			: "[WARN] extra_english.lang missing (click Save Settings)\n";
	}

	int lMissingHps = 0, lCaches = 0;
	for(size_t i = 0; i < mvMaps.size(); ++i)
	{
		if(!mvMaps[i].mbHasHps) lMissingHps++;
		if(mvMaps[i].mbHasCache) lCaches++;
	}
	if(lMissingHps > 0)
		sReport += "[INFO] " + cString::ToString(lMissingHps) + " map(s) without .hps script\n";
	if(lCaches > 0)
		sReport += "[INFO] " + cString::ToString(lCaches) + " .map_cache file(s) present\n";

	mpLblHealthBody->SetText(cString::To16Char(sReport));
}

void cProjectOverviewWindow::ScanStoryAssets()
{
	mvAssets.clear();
	if(mlSelectedStory >= 0 && mlSelectedStory < (int)mvStories.size())
	{
		ScanAssetsRecursive(mvStories[mlSelectedStory].msRootDir, _W(""), 0);
		std::sort(mvAssets.begin(), mvAssets.end(), CompareAssetEntry);
	}
	PopulateAssetList();
}

void cProjectOverviewWindow::ScanAssetsRecursive(const tWString& asBaseDir, const tWString& asRelPrefix, int alDepth)
{
	if(alDepth > 5) return;

	tWString sDir = cString::AddSlashAtEndW(asBaseDir);
	tWStringList lstFiles;
	cPlatform::FindFilesInDir(lstFiles, sDir, _W("*.*"), false);
	for(tWStringListIt it = lstFiles.begin(); it != lstFiles.end(); ++it)
	{
		tWString sExtW = cString::GetFileExtW(*it);
		tString sExtLow = ToLowerAscii(cString::To8Char(sExtW));
		if(sExtLow == "map_cache" || sExtLow == "msh_cache" || sExtLow == "nodes")
			continue;

		cProjectAssetEntry e;
		e.msRelPath = asRelPrefix + *it;
		e.msFullPath = sDir + *it;
		e.msExt = sExtLow;
		e.msCategory = CategorizeAssetExt(sExtLow);
		mvAssets.push_back(e);
	}

	tWStringList lstFolders;
	cPlatform::FindFoldersInDir(lstFolders, sDir, false, false);
	for(tWStringListIt it = lstFolders.begin(); it != lstFolders.end(); ++it)
	{
		if(it->empty() || *it == _W(".") || *it == _W(".."))
			continue;
		ScanAssetsRecursive(sDir + *it + _W("/"), asRelPrefix + *it + _W("/"), alDepth + 1);
	}
}

void cProjectOverviewWindow::PopulateAssetList()
{
	if(mpLstAssets == NULL) return;
	mpLstAssets->ClearItems();
	mvFilteredAssetIndices.clear();

	tString sCat = "All Assets";
	if(mpCmbAssetCategory && mpCmbAssetCategory->GetSelectedItem() >= 0)
		sCat = cString::To8Char(mpCmbAssetCategory->GetItemText(mpCmbAssetCategory->GetSelectedItem()));

	tString sSearch = mpTxtAssetSearch ? ToLowerAscii(cString::To8Char(mpTxtAssetSearch->GetText())) : "";

	for(size_t i = 0; i < mvAssets.size(); ++i)
	{
		if(sCat != "All Assets" && mvAssets[i].msCategory != sCat)
			continue;
		if(!sSearch.empty() && ToLowerAscii(cString::To8Char(mvAssets[i].msRelPath)).find(sSearch) == tString::npos)
			continue;

		tWString sTag = _W("[") + cString::To16Char(mvAssets[i].msCategory.substr(0, 3)) + _W("] ") + mvAssets[i].msRelPath;
		mpLstAssets->AddItem(sTag);
		mvFilteredAssetIndices.push_back((int)i);
	}

	if(mpLblAssetsCount)
		mpLblAssetsCount->SetText(cString::ToStringW((int)mvFilteredAssetIndices.size()) + _W(" files"));
}

//--------------------------------------------------------------------
// File Generators & XML Helpers
//--------------------------------------------------------------------

bool cProjectOverviewWindow::WriteStarterMapFile(const tWString& asMapPath, const tString& asStartPosName)
{
	FILE* pFile = cPlatform::OpenFile(asMapPath, _W("wb"));
	if(pFile == NULL) return false;

	tString sStartName = asStartPosName.empty() ? "PlayerStartArea_1" : EscapeXmlAttr(asStartPosName);

	const char* pXml =
		"<Level>\n"
		"    <EditorSession>\n"
		"        <Performance CamClipPlanes=\"0.05 1000\" LightsActive=\"true\" PSActive=\"true\" ShowFog=\"true\" ShowSkybox=\"true\" WorldReflection=\"true\" />\n"
		"        <ViewportConfig BGColor=\"0.102 0.114 0.141 1\" GAmbientLight=\"true\" GPointLight=\"true\" GridSnap=\"true\" GridSnapSeparation=\"0.25\" SelectedViewport=\"3\" UsingEnlargedViewport=\"false\">\n"
		"            <Viewport CameraPosition=\"0 0 180\" CameraTarget=\"0 0 0\" CameraZoom=\"0\" GridHeight=\"0\" GridPlane=\"2\" Preset=\"0\" RenderMode=\"1\" ShowAxes=\"true\" ShowGrid=\"true\" UsingLTCam=\"false\" />\n"
		"            <Viewport CameraPosition=\"180 0 0\" CameraTarget=\"0 0 0\" CameraZoom=\"0\" GridHeight=\"0\" GridPlane=\"0\" Preset=\"1\" RenderMode=\"1\" ShowAxes=\"true\" ShowGrid=\"true\" UsingLTCam=\"false\" />\n"
		"            <Viewport CameraPosition=\"0 180 0\" CameraTarget=\"0 0 0\" CameraZoom=\"0\" GridHeight=\"0\" GridPlane=\"1\" Preset=\"2\" RenderMode=\"1\" ShowAxes=\"true\" ShowGrid=\"true\" UsingLTCam=\"false\" />\n"
		"            <Viewport CameraPosition=\"6 5 6\" CameraTarget=\"0 1 0\" CameraZoom=\"2.5\" GridHeight=\"0\" GridPlane=\"1\" Preset=\"3\" RenderMode=\"0\" ShowAxes=\"true\" ShowGrid=\"true\" UsingLTCam=\"false\" />\n"
		"        </ViewportConfig>\n"
		"    </EditorSession>\n"
		"    <MapData FogActive=\"false\" FogColor=\"1 1 1 1\" FogCulling=\"true\" FogEnd=\"20\" FogFalloffExp=\"1\" FogStart=\"0\" GlobalDecalMaxTris=\"300\" Name=\"\" SkyBoxActive=\"false\" SkyBoxColor=\"1 1 1 1\" SkyBoxTexture=\"\">\n"
		"        <MapContents>\n"
		"            <FileIndex_StaticObjects NumOfFiles=\"0\" />\n"
		"            <FileIndex_Entities NumOfFiles=\"0\" />\n"
		"            <FileIndex_Decals NumOfFiles=\"0\" />\n"
		"            <StaticObjects />\n"
		"            <Primitives />\n"
		"            <Decals />\n"
		"            <Entities>\n"
		"                <Area Active=\"true\" AreaType=\"PlayerStart\" ID=\"1\" Mesh=\"\" Name=\"%s\" Rotation=\"0 0 0\" Scale=\"1 1 1\" Tag=\"\" WorldPos=\"0 1 0\">\n"
		"                    <UserVariables>\n"
		"                        <Var Name=\"PlayerBodyActive\" Value=\"true\" />\n"
		"                    </UserVariables>\n"
		"                </Area>\n"
		"            </Entities>\n"
		"            <Misc />\n"
		"            <StaticObjectCombos />\n"
		"        </MapContents>\n"
		"    </MapData>\n"
		"</Level>\n";

	fprintf(pFile, pXml, sStartName.c_str());
	fclose(pFile);
	return true;
}

bool cProjectOverviewWindow::WriteStarterHpsFile(const tWString& asHpsPath, const tString& asMapFileName)
{
	FILE* pFile = cPlatform::OpenFile(asHpsPath, _W("wb"));
	if(pFile == NULL) return false;

	fprintf(pFile,
		"////////////////////////////\n"
		"// Script for %s\n"
		"// Run first time starting map\n"
		"void OnStart()\n"
		"{\n"
		"\t\n"
		"}\n"
		"\n"
		"////////////////////////////\n"
		"// Run when entering map\n"
		"void OnEnter()\n"
		"{\n"
		"\t\n"
		"}\n"
		"\n"
		"////////////////////////////\n"
		"// Run when leaving map\n"
		"void OnLeave()\n"
		"{\n"
		"\t\n"
		"}\n",
		asMapFileName.c_str());

	fclose(pFile);
	return true;
}

bool cProjectOverviewWindow::WriteStoryConfig(const cProjectStoryInfo& aInfo)
{
	if(aInfo.mbIsFullConversion && !aInfo.msMainInitPath.empty())
	{
		TiXmlDocument doc;
		doc.LoadFile(cString::To8Char(aInfo.msMainInitPath).c_str());
		auto Ensure = [&](const char* asTag) -> TiXmlElement*
		{
			TiXmlElement* p = doc.FirstChildElement(asTag);
			if(p == NULL) { p = new TiXmlElement(asTag); doc.LinkEndChild(p); }
			return p;
		};
		Ensure("Variables")->SetAttribute("GameName", cString::To8Char(aInfo.msDisplayName).c_str());
		tString sMapsRel = cString::AddSlashAtEnd(cString::To8Char(aInfo.msMapsFolder));
		if(sMapsRel.empty()) sMapsRel = "maps/";
		tString sFullMapFolder = cString::To8Char(aInfo.msFolderName) + "/" + sMapsRel;
		TiXmlElement* pStart = Ensure("StartMap");
		pStart->SetAttribute("File", cString::To8Char(aInfo.msStartMap).c_str());
		pStart->SetAttribute("Folder", sFullMapFolder.c_str());
		pStart->SetAttribute("Pos", cString::To8Char(aInfo.msStartPos).c_str());
		return doc.SaveFile(cString::To8Char(aInfo.msMainInitPath).c_str());
	}

	tWString sCfgPath = aInfo.msRootDir + _W("custom_story_settings.cfg");
	FILE* pFile = cPlatform::OpenFile(sCfgPath, _W("wb"));
	if(pFile == NULL) return false;

	tString sMapsDir = cString::AddSlashAtEnd(cString::To8Char(aInfo.msMapsFolder));
	if(sMapsDir.empty()) sMapsDir = "maps/";
	tString sExtraLang = cString::To8Char(aInfo.msExtraLangPrefix);

	fprintf(pFile,
		"<Main\n"
		"\tImgFile = \"%s\"\n"
		"\tName = \"%s\"\n"
		"\tAuthor = \"%s\"\n"
		"\n"
		"\tMapsFolder = \"%s\"\n"
		"\tStartMap = \"%s\"\n"
		"\tStartPos = \"%s\"\n",
		EscapeXmlAttr(cString::To8Char(aInfo.msImgFile)).c_str(),
		EscapeXmlAttr(cString::To8Char(aInfo.msDisplayName)).c_str(),
		EscapeXmlAttr(cString::To8Char(aInfo.msAuthor)).c_str(),
		EscapeXmlAttr(sMapsDir).c_str(),
		EscapeXmlAttr(cString::To8Char(aInfo.msStartMap)).c_str(),
		EscapeXmlAttr(cString::To8Char(aInfo.msStartPos)).c_str());

	if(!sExtraLang.empty() && sExtraLang != "extra_")
		fprintf(pFile, "\tExtraLangFilePrefix = \"%s\"\n", EscapeXmlAttr(sExtraLang).c_str());

	fprintf(pFile, "/>\n");

	fclose(pFile);
	return true;
}

bool cProjectOverviewWindow::ReadExtraLangDescription(const tWString& asStoryDir, tWString& asOutDesc)
{
	asOutDesc.clear();
	tWString sLangPath = asStoryDir + _W("extra_english.lang");
	if(!cPlatform::FileExists(sLangPath)) return false;

	iXmlDocument* pDoc = mpEditor->GetEngine()->GetResources()->GetLowLevel()->CreateXmlDocument();
	if(!pDoc->CreateFromFile(sLangPath))
	{
		mpEditor->GetEngine()->GetResources()->DestroyXmlDocument(pDoc);
		return false;
	}

	cXmlNodeListIterator itCat = pDoc->GetChildIterator();
	while(itCat.HasNext())
	{
		cXmlElement* pCat = itCat.Next()->ToElement();
		if(pCat && pCat->GetAttributeString("Name") == "CustomStoryMain")
		{
			cXmlNodeListIterator itEnt = pCat->GetChildIterator();
			while(itEnt.HasNext())
			{
				cXmlElement* pEnt = itEnt.Next()->ToElement();
				if(pEnt && pEnt->GetAttributeString("Name") == "Description")
				{
					asOutDesc = cString::To16Char(pEnt->GetValue());
					// In HPL2 TinyXML wrapper, text content is stored as first child text node or value; check child node too
					if(asOutDesc == _W("Entry") || asOutDesc.empty())
					{
						cXmlNodeListIterator itTxt = pEnt->GetChildIterator();
						if(itTxt.HasNext())
							asOutDesc = cString::To16Char(itTxt.Next()->GetValue());
						else
							asOutDesc.clear();
					}
					break;
				}
			}
			break;
		}
	}

	mpEditor->GetEngine()->GetResources()->DestroyXmlDocument(pDoc);
	return !asOutDesc.empty();
}

bool cProjectOverviewWindow::WriteExtraLangDescription(const tWString& asStoryDir, const tWString& asDesc)
{
	tWString sLangPath = asStoryDir + _W("extra_english.lang");
	tString sDescPlain = cString::S16BitToUTF8(asDesc);
	tString sDescEsc = EscapeXmlAttr(sDescPlain);

	// If extra_english.lang doesn't exist yet, create a clean Amnesia starter lang file
	if(!cPlatform::FileExists(sLangPath))
	{
		FILE* pFile = cPlatform::OpenFile(sLangPath, _W("wb"));
		if(pFile == NULL) return false;
		fprintf(pFile,
			"<LANGUAGE>\n"
			"\t<RESOURCES></RESOURCES>\n\n"
			"\t<CATEGORY Name=\"CustomStoryMain\">\n"
			"\t\t<Entry Name=\"Description\">%s</Entry>\n"
			"\t</CATEGORY>\n"
			"\t<CATEGORY Name=\"Inventory\">\n"
			"\t</CATEGORY>\n"
			"\t<CATEGORY Name=\"Journal\">\n"
			"\t</CATEGORY>\n"
			"</LANGUAGE>\n",
			sDescEsc.c_str());
		fclose(pFile);
		return true;
	}

	// Safely update via TinyXML so self-closing tags and all existing entries stay intact
	TiXmlDocument doc;
	FILE* pRead = cPlatform::OpenFile(sLangPath, _W("rb"));
	bool bLoaded = false;
	if(pRead)
	{
		bLoaded = doc.LoadFile(pRead);
		fclose(pRead);
	}
	if(!bLoaded) return false;

	TiXmlElement* pRoot = doc.FirstChildElement("LANGUAGE");
	if(pRoot == NULL) pRoot = doc.FirstChildElement();
	if(pRoot == NULL) return false;

	TiXmlElement* pCat = NULL;
	for(TiXmlElement* pC = pRoot->FirstChildElement("CATEGORY"); pC != NULL; pC = pC->NextSiblingElement("CATEGORY"))
	{
		const char* pName = pC->Attribute("Name");
		if(pName && tString(pName) == "CustomStoryMain")
		{
			pCat = pC;
			break;
		}
	}
	if(pCat == NULL)
	{
		pCat = new TiXmlElement("CATEGORY");
		pCat->SetAttribute("Name", "CustomStoryMain");
		pRoot->LinkEndChild(pCat);
	}

	TiXmlElement* pDescEntry = NULL;
	for(TiXmlElement* pE = pCat->FirstChildElement("Entry"); pE != NULL; pE = pE->NextSiblingElement("Entry"))
	{
		const char* pName = pE->Attribute("Name");
		if(pName && tString(pName) == "Description")
		{
			pDescEntry = pE;
			break;
		}
	}
	if(pDescEntry == NULL)
	{
		pDescEntry = new TiXmlElement("Entry");
		pDescEntry->SetAttribute("Name", "Description");
		pCat->LinkEndChild(pDescEntry);
	}

	pDescEntry->Clear();
	pDescEntry->LinkEndChild(new TiXmlText(sDescPlain.c_str()));

	TiXmlPrinter printer;
	printer.SetIndent("\t");
	doc.Accept(&printer);

	FILE* pWrite = cPlatform::OpenFile(sLangPath, _W("wb"));
	if(pWrite == NULL) return false;
	fwrite(printer.CStr(), 1, printer.Size(), pWrite);
	fclose(pWrite);
	return true;
}

bool cProjectOverviewWindow::InspectMapXml(const tWString& asMapPath, int& alEntities, int& alStatics, int& alLights, int& alAreas, tStringVec& avStartAreas)
{
	alEntities = alStatics = alLights = alAreas = 0;
	avStartAreas.clear();

	iXmlDocument* pDoc = mpEditor->GetEngine()->GetResources()->GetLowLevel()->CreateXmlDocument();
	if(!pDoc->CreateFromFile(asMapPath))
	{
		mpEditor->GetEngine()->GetResources()->DestroyXmlDocument(pDoc);
		return false;
	}

	cXmlElement* pMapData = pDoc->GetFirstElement("MapData");
	cXmlElement* pContents = pMapData ? pMapData->GetFirstElement("MapContents") : NULL;
	if(pContents)
	{
		if(cXmlElement* pStatics = pContents->GetFirstElement("StaticObjects"))
		{
			cXmlNodeListIterator it = pStatics->GetChildIterator();
			while(it.HasNext()) { it.Next(); alStatics++; }
		}
		if(cXmlElement* pEnts = pContents->GetFirstElement("Entities"))
		{
			cXmlNodeListIterator it = pEnts->GetChildIterator();
			while(it.HasNext())
			{
				cXmlElement* pEl = it.Next()->ToElement();
				if(pEl == NULL) continue;
				const tString& sTag = pEl->GetValue();
				if(sTag == "Area")
				{
					alAreas++;
					if(pEl->GetAttributeString("AreaType") == "PlayerStart")
					{
						tString sName = pEl->GetAttributeString("Name");
						if(!sName.empty()) avStartAreas.push_back(sName);
					}
				}
				else if(sTag == "PointLight" || sTag == "SpotLight" || sTag == "BoxLight")
				{
					alLights++;
				}
				else
				{
					alEntities++;
				}
			}
		}
	}

	mpEditor->GetEngine()->GetResources()->DestroyXmlDocument(pDoc);
	return true;
}

int cProjectOverviewWindow::CountFileLines(const tWString& asPath)
{
	FILE* pFile = cPlatform::OpenFile(asPath, _W("rb"));
	if(pFile == NULL) return 0;
	int lLines = 1;
	int ch;
	while((ch = fgetc(pFile)) != EOF)
	{
		if(ch == '\n') lLines++;
	}
	fclose(pFile);
	return lLines;
}

//--------------------------------------------------------------------
// New Story Modal Dialog
//--------------------------------------------------------------------

void cProjectOverviewWindow::NotifyExternalStatus(const tWString& asMsg, bool abIsError, bool abIsSuccess)
{
	SetStatus(asMsg, abIsError, abIsSuccess);
}

void cProjectOverviewWindow::SwitchSubTab(int alTabIdx)
{
	mlActiveSubTab = (alTabIdx == 1) ? 1 : 0;
	bool bOv = (mlActiveSubTab == 0);

	if(mpBtnSubTabOverview)    mpBtnSubTabOverview->SetPressed(bOv, false);
	if(mpBtnSubTabFC)          mpBtnSubTabFC->SetPressed(!bOv, false);
	if(mpSubTabAccentOverview) mpSubTabAccentOverview->SetVisible(bOv);
	if(mpSubTabAccentFC)       mpSubTabAccentFC->SetVisible(!bOv);

	if(mpLeftPanel)  { mpLeftPanel->SetVisible(bOv);  mpLeftPanel->SetEnabled(bOv); }
	if(mpMidPanel)   { mpMidPanel->SetVisible(bOv);   mpMidPanel->SetEnabled(bOv); }
	if(mpRightPanel) { mpRightPanel->SetVisible(bOv); mpRightPanel->SetEnabled(bOv); }

	if(mpFcPanel) mpFcPanel->SetVisible(!bOv);
}

bool cProjectOverviewWindow::SubTab_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget) SwitchSubTab(apWidget->GetUserValue());
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, SubTab_Pressed);

void cProjectOverviewWindow::OpenNewProjectDialog(bool abDefaultFullConversion)
{
	mbNewProjectIsFC = abDefaultFullConversion;
	OpenNewStoryDialog();
}

void cProjectOverviewWindow::OpenNewStoryDialog()
{
	if(mpNewStoryWin) return;

	const float fW = 448.0f;
	const float fH = 292.0f;
	cVector2f vScreen = mpSet->GetVirtualSize();
	float fX = cMath::Max(16.0f, (vScreen.x - fW) * 0.5f);
	float fY = cMath::Max(44.0f, (vScreen.y - fH) * 0.5f);

	mpNewStoryWin = mpSet->CreateWidgetWindow(
		eWidgetWindowButtonFlag_ButtonClose,
		cVector3f(fX, fY, 15.0f),
		cVector2f(fW, fH),
		mbNewProjectIsFC ? _W("Create New Full Conversion") : _W("Create New Project"),
		NULL,
		"NewStoryModal");
	mpNewStoryWin->AddCallback(eGuiMessage_WindowClose, this, kGuiCallback(NewStoryWindow_Close));

	cEngine* pEng = mpEditor->GetEngine();
	auto SetBtnIcon = [pEng](cWidgetButton* apBtn, const char* asIconName)
	{
		if(apBtn == NULL) return;
		if(cGuiGfxElement* pGfx = cToolhubTheme::LoadHiDpiIcon(pEng, asIconName, cVector2f(14.0f, 14.0f)))
			apBtn->SetImage(pGfx, false);
	};

	// Project Type Selector Toggle Buttons
	mpBtnTypeCS = mpSet->CreateWidgetButton(cVector3f(16, 36, 1), cVector2f(204, 28), _W("  Custom Story [CS]"), mpNewStoryWin, true);
	SetBtnIcon(mpBtnTypeCS, "ui_tab_project");
	mpBtnTypeCS->SetUserValue(0);
	mpBtnTypeCS->SetPressed(!mbNewProjectIsFC, false);
	mpBtnTypeCS->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(NewProjectType_Changed));

	mpBtnTypeFC = mpSet->CreateWidgetButton(cVector3f(228, 36, 1), cVector2f(204, 28), _W("  Full Conversion [FC]"), mpNewStoryWin, true);
	SetBtnIcon(mpBtnTypeFC, "ui_wand");
	mpBtnTypeFC->SetUserValue(1);
	mpBtnTypeFC->SetPressed(mbNewProjectIsFC, false);
	mpBtnTypeFC->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(NewProjectType_Changed));

	mpLblNewProjectHint = mpSet->CreateWidgetLabel(cVector3f(16, 70, 1), cVector2f(416, 26),
		mbNewProjectIsFC
			? _W("Standalone FC folder with main_init.cfg, game.cfg, menu.cfg, resources.cfg & launchers.")
			: _W("Standard Custom Story inside custom_stories/ (maps, scripts & extra_english.lang)."),
		mpNewStoryWin);
	mpLblNewProjectHint->SetWordWrap(true);
	mpLblNewProjectHint->SetDefaultFontSize(cVector2f(10.5f, 10.5f));

	float fYPos = 104.0f;
	mpSet->CreateWidgetLabel(cVector3f(16, fYPos + 3, 1), cVector2f(120, 16), _W("Folder Name:"), mpNewStoryWin);
	mpTxtNewStoryFolder = mpSet->CreateWidgetTextBox(cVector3f(140, fYPos, 1), cVector2f(292, 22), mbNewProjectIsFC ? _W("my_full_conversion") : _W("my_custom_story"), mpNewStoryWin);
	mpTxtNewStoryFolder->SetCallbackOnLostFocus(false);
	mpTxtNewStoryFolder->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(NewStoryCreate_Pressed));
	fYPos += 32.0f;

	mpSet->CreateWidgetLabel(cVector3f(16, fYPos + 3, 1), cVector2f(120, 16), _W("Project Title:"), mpNewStoryWin);
	mpTxtNewStoryTitle = mpSet->CreateWidgetTextBox(cVector3f(140, fYPos, 1), cVector2f(292, 22), mbNewProjectIsFC ? _W("My Full Conversion") : _W("My Custom Story"), mpNewStoryWin);
	mpTxtNewStoryTitle->SetCallbackOnLostFocus(false);
	mpTxtNewStoryTitle->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(NewStoryCreate_Pressed));
	fYPos += 32.0f;

	mpSet->CreateWidgetLabel(cVector3f(16, fYPos + 3, 1), cVector2f(120, 16), _W("Author:"), mpNewStoryWin);
	mpTxtNewStoryAuthor = mpSet->CreateWidgetTextBox(cVector3f(140, fYPos, 1), cVector2f(292, 22), _W("Author"), mpNewStoryWin);
	mpTxtNewStoryAuthor->SetCallbackOnLostFocus(false);
	mpTxtNewStoryAuthor->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(NewStoryCreate_Pressed));
	fYPos += 32.0f;

	mpSet->CreateWidgetLabel(cVector3f(16, fYPos + 3, 1), cVector2f(120, 16), _W("First Map Name:"), mpNewStoryWin);
	mpTxtNewStoryFirstMap = mpSet->CreateWidgetTextBox(cVector3f(140, fYPos, 1), cVector2f(292, 22), _W("01_start"), mpNewStoryWin);
	mpTxtNewStoryFirstMap->SetCallbackOnLostFocus(false);
	mpTxtNewStoryFirstMap->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(NewStoryCreate_Pressed));

	mpBtnNewStoryOk = mpSet->CreateWidgetButton(cVector3f(fW - 238, fH - 38, 1), cVector2f(132, 26), mbNewProjectIsFC ? _W("Create Full Conv.") : _W("Create Story"), mpNewStoryWin);
	mpBtnNewStoryOk->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(NewStoryCreate_Pressed));

	mpBtnNewStoryCancel = mpSet->CreateWidgetButton(cVector3f(fW - 98, fH - 38, 1), cVector2f(82, 26), _W("Cancel"), mpNewStoryWin);
	mpBtnNewStoryCancel->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(NewStoryCancel_Pressed));
}

bool cProjectOverviewWindow::NewProjectType_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == NULL) return true;
	mbNewProjectIsFC = (apWidget->GetUserValue() == 1);
	if(mpBtnTypeCS) mpBtnTypeCS->SetPressed(!mbNewProjectIsFC, false);
	if(mpBtnTypeFC) mpBtnTypeFC->SetPressed(mbNewProjectIsFC, false);
	if(mpBtnNewStoryOk) mpBtnNewStoryOk->SetText(mbNewProjectIsFC ? _W("Create Full Conv.") : _W("Create Story"));
	if(mpLblNewProjectHint)
	{
		mpLblNewProjectHint->SetText(mbNewProjectIsFC
			? _W("Standalone FC folder with main_init.cfg, game.cfg, menu.cfg, resources.cfg & launchers.")
			: _W("Standard Custom Story inside custom_stories/ (maps, scripts & extra_english.lang)."));
	}
	if(mpTxtNewStoryFolder)
	{
		tWString sCur = mpTxtNewStoryFolder->GetText();
		if(sCur == _W("my_custom_story") && mbNewProjectIsFC) mpTxtNewStoryFolder->SetText(_W("my_full_conversion"));
		else if(sCur == _W("my_full_conversion") && !mbNewProjectIsFC) mpTxtNewStoryFolder->SetText(_W("my_custom_story"));
	}
	if(mpTxtNewStoryTitle)
	{
		tWString sCur = mpTxtNewStoryTitle->GetText();
		if(sCur == _W("My Custom Story") && mbNewProjectIsFC) mpTxtNewStoryTitle->SetText(_W("My Full Conversion"));
		else if(sCur == _W("My Full Conversion") && !mbNewProjectIsFC) mpTxtNewStoryTitle->SetText(_W("My Custom Story"));
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, NewProjectType_Changed);

void cProjectOverviewWindow::CloseNewStoryDialog()
{
	mbPendingCloseNewStory = false;
	if(mpNewStoryWin && mpSet)
	{
		mpSet->DestroyWidget(mpNewStoryWin, true);
		mpNewStoryWin = NULL;
		mpBtnTypeCS = NULL;
		mpBtnTypeFC = NULL;
		mpLblNewProjectHint = NULL;
		mpTxtNewStoryFolder = NULL;
		mpTxtNewStoryTitle = NULL;
		mpTxtNewStoryAuthor = NULL;
		mpTxtNewStoryFirstMap = NULL;
		mpBtnNewStoryOk = NULL;
		mpBtnNewStoryCancel = NULL;
	}
}

//--------------------------------------------------------------------
// Callbacks - Top Bar
//--------------------------------------------------------------------

bool cProjectOverviewWindow::StoryCombo_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncingStoryCombo) return true;
	int lIdx = aData.mlVal;
	if(lIdx >= 0 && lIdx < (int)mvStories.size())
	{
		mlSelectedStory = lIdx;
		LoadSelectedStoryDetails();
		SetStatus(_W("Opened project: ") + mvStories[lIdx].msDisplayName);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, StoryCombo_Changed);

bool cProjectOverviewWindow::BtnNewStory_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	OpenNewStoryDialog();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, BtnNewStory_Pressed);

bool cProjectOverviewWindow::BtnRefresh_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	RefreshAll();
	SetStatus(_W("Project refreshed"), false, true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, BtnRefresh_Pressed);

bool cProjectOverviewWindow::BtnCleanCache_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mlSelectedStory < 0 || mlSelectedStory >= (int)mvStories.size()) return true;

	const cProjectStoryInfo& st = mvStories[mlSelectedStory];
	tWString sMapsDir = st.msRootDir + cString::AddSlashAtEndW(st.msMapsFolder);
	int lDeleted = 0;
	if(cPlatform::FolderExists(sMapsDir))
	{
		tWStringList lstCaches;
		cPlatform::FindFilesInDir(lstCaches, sMapsDir, _W("*.map_cache"), false);
		for(tWStringListIt it = lstCaches.begin(); it != lstCaches.end(); ++it)
		{
			cPlatform::RemoveFile(sMapsDir + *it);
			lDeleted++;
		}
	}

	ScanStoryMaps();
	UpdateStoryHealth();
	if(lDeleted > 0)
		SetStatus(_W("Cleaned ") + cString::ToStringW(lDeleted) + _W(" .map_cache file(s)"), false, true);
	else
		SetStatus(_W("No .map_cache files found to clean"));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, BtnCleanCache_Pressed);

bool cProjectOverviewWindow::BtnOpenFolder_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	tWString sTarget = msCustomStoriesRoot;
	if(mlSelectedStory >= 0 && mlSelectedStory < (int)mvStories.size())
		sTarget = mvStories[mlSelectedStory].msRootDir;
	OpenPathOnShellSafe(sTarget);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, BtnOpenFolder_Pressed);

//--------------------------------------------------------------------
// Amnesia Development Environment Launcher (Windowed + F1 DebugMenu)
//--------------------------------------------------------------------

bool cProjectOverviewWindow::LaunchMapByFullPath(const tWString& asMapFullPath, tWString* apOutError)
{
	if(asMapFullPath.empty() || !cPlatform::FileExists(asMapFullPath))
	{
		if(apOutError) *apOutError = _W("Map file not found on disk. Save the map first!");
		return false;
	}

	if(mvStories.empty())
		ScanCustomStories();

	tWString sNormMap = cString::ReplaceCharToW(asMapFullPath, _W("\\"), _W("/"));
	tWString sLowMap  = cString::ToLowerCaseW(sNormMap);
	tWString sFileName = cString::GetFileNameW(sNormMap);
	tWString sMapDir   = cString::ReplaceCharToW(cString::GetFilePathW(sNormMap), _W("\\"), _W("/"));

	// 1. Check if the map belongs to one of the Custom Stories
	for(size_t i = 0; i < mvStories.size(); ++i)
	{
		tWString sStoryRoot = cString::AddSlashAtEndW(cString::ReplaceCharToW(mvStories[i].msRootDir, _W("\\"), _W("/")));
		tWString sLowRoot = cString::ToLowerCaseW(sStoryRoot);
		if(sLowMap.find(sLowRoot) == 0)
		{
			cProjectStoryInfo launchInfo = mvStories[i];
			// Exact relative folder from story root to this map's folder (supports root or nested subfolders!)
			tWString sRelDir = sMapDir.substr((std::min)(sMapDir.size(), sStoryRoot.size()));
			while(!sRelDir.empty() && sRelDir[0] == L'/') sRelDir.erase(0, 1);
			launchInfo.msMapsFolder = sRelDir.empty() ? _W(".") : sRelDir;

			bool bOk = LaunchMapInDevMode(launchInfo, sFileName, sNormMap);
			if(!bOk && apOutError && mpLblStatus)
				*apOutError = mpLblStatus->GetText();
			return bOk;
		}
	}

	// 2. Fallback: standalone map inside the Amnesia working directory (e.g. maps/...)
	tWString sGameDir = cString::AddSlashAtEndW(cString::ReplaceCharToW(mpEditor->GetWorkingDir(), _W("\\"), _W("/")));
	tWString sLowGame = cString::ToLowerCaseW(sGameDir);
	cProjectStoryInfo standalone;
	standalone.msFolderName = _W("");
	standalone.msRootDir = sMapDir;
	if(sLowMap.find(sLowGame) == 0)
	{
		tWString sRelDir = sMapDir.substr((std::min)(sMapDir.size(), sGameDir.size()));
		while(!sRelDir.empty() && sRelDir[0] == L'/') sRelDir.erase(0, 1);
		standalone.msMapsFolder = sRelDir.empty() ? _W("maps") : sRelDir;
	}
	else
	{
		standalone.msMapsFolder = sMapDir;
	}

	bool bOk = LaunchMapInDevMode(standalone, sFileName, sNormMap);
	if(!bOk && apOutError && mpLblStatus)
		*apOutError = mpLblStatus->GetText();
	return bOk;
}

bool cProjectOverviewWindow::LaunchMapInDevMode(const cProjectStoryInfo& aStory, const tWString& asMapFileName, const tWString& asMapFullPath)
{
	if(asMapFileName.empty() || !cPlatform::FileExists(asMapFullPath))
	{
		SetStatus(_W("Map file not found: ") + asMapFileName, true);
		return false;
	}

	tWString sGameDir = cString::AddSlashAtEndW(cString::ReplaceCharToW(mpEditor->GetWorkingDir(), _W("\\"), _W("/")));

	// 1. Locate Amnesia game executable in game directory
	tWString sExePath;
#ifdef WIN32
	static const wchar_t* kExeCandidates[] = { L"Amnesia.exe" };
	const int kExeCount = 1;
#else
	static const wchar_t* kExeCandidates[] = {
		L"Amnesia.bin.x86_64",
		L"Amnesia.bin64",
		L"Amnesia.bin",
		L"Amnesia.bin.x86"
	};
	const int kExeCount = 4;
#endif
	for(int i = 0; i < kExeCount; ++i)
	{
		tWString sCand = sGameDir + kExeCandidates[i];
		if(cPlatform::FileExists(sCand))
		{
			sExePath = sCand;
			break;
		}
	}
	if(sExePath.empty())
	{
		SetStatus(_W("Could not find Amnesia executable in: ") + sGameDir, true);
		return false;
	}

	// 2. Pick exact PlayerStartArea for this map
	int lEnts = 0, lStat = 0, lLights = 0, lAreas = 0;
	tStringVec vStartAreas;
	InspectMapXml(asMapFullPath, lEnts, lStat, lLights, lAreas, vStartAreas);

	tString sStartPos = cString::To8Char(aStory.msStartPos);
	bool bStoryStartValid = false;
	for(size_t i = 0; i < vStartAreas.size(); ++i)
	{
		if(vStartAreas[i] == sStartPos) { bStoryStartValid = true; break; }
	}
	if(!bStoryStartValid)
	{
		if(!vStartAreas.empty()) sStartPos = vStartAreas[0];
		else if(sStartPos.empty()) sStartPos = "PlayerStartArea_1";
	}

	// 3. Build config/toolhub_dev_resources.cfg (stock resources.cfg + this custom story folder)
	tWString sConfigDir = sGameDir + _W("config/");
	CreateFolderRecursive(sConfigDir);

	tString sStoryRel;
	tString sMapsRaw  = cString::ReplaceCharTo(cString::To8Char(aStory.msMapsFolder), "\\", "/");
	bool bIsAbsPosix  = (!sMapsRaw.empty() && sMapsRaw[0] == '/');
	bool bIsAbsWin    = (sMapsRaw.size() >= 2 && sMapsRaw[1] == ':');
	tString sMapsRel  = sMapsRaw;
	if(!bIsAbsPosix)
	{
		while(!sMapsRel.empty() && sMapsRel[0] == '/') sMapsRel.erase(0, 1);
	}
	while(sMapsRel.size() > 1 && sMapsRel[sMapsRel.size() - 1] == '/') sMapsRel.erase(sMapsRel.size() - 1);
	tString sStartMapFolderRel;
	if(!aStory.msFolderName.empty())
	{
		sStoryRel = aStory.mbIsFullConversion
			? cString::To8Char(aStory.msFolderName)
			: ("custom_stories/" + cString::To8Char(aStory.msFolderName));
		if(sMapsRel == ".")
			sStartMapFolderRel = sStoryRel + "/";
		else
		{
			if(sMapsRel.empty()) sMapsRel = "maps";
			sStartMapFolderRel = sStoryRel + "/" + sMapsRel + "/";
		}
	}
	else
	{
		if(sMapsRel.empty()) sMapsRel = "maps";
		sStartMapFolderRel = sMapsRel + "/";
	}

	// HPL2's LoadResourceDirsFile strips one leading '/' or '\\' before calling AddResourceDir.
	// Prefixing absolute POSIX paths with an extra '/' ensures "/home/..." stays absolute!
	auto ToHplResourceDirAttr = [](const tString& asRawPath) -> tString
	{
		tString s = cString::ReplaceCharTo(asRawPath, "\\", "/");
		if(!s.empty() && s[0] == '/') return "/" + s; // becomes "//..." -> stripped once to "/..."
		if(s.size() >= 2 && s[1] == ':') return s;    // Windows drive letter (X:/...)
		return "/" + s;                               // Relative path inside game dir
	};

	{
		TiXmlDocument docRes;
		tString sStockRes = (aStory.mbIsFullConversion && !aStory.msResourcesCfgPath.empty() && cPlatform::FileExists(aStory.msResourcesCfgPath))
			? cString::To8Char(aStory.msResourcesCfgPath)
			: cString::To8Char(sGameDir + _W("resources.cfg"));
		if(!docRes.LoadFile(sStockRes.c_str()))
		{
			TiXmlElement* pRoot = new TiXmlElement("Resources");
			docRes.LinkEndChild(pRoot);
		}
		TiXmlElement* pRoot = docRes.FirstChildElement("Resources");
		if(pRoot)
		{
			if(!sStoryRel.empty())
			{
				TiXmlElement* pStoryDir = new TiXmlElement("Directory");
				pStoryDir->SetAttribute("Path", ToHplResourceDirAttr(sStoryRel).c_str());
				pStoryDir->SetAttribute("AddSubDirs", "true");
				pRoot->LinkEndChild(pStoryDir);
			}
			else if(!sMapsRel.empty())
			{
				TiXmlElement* pMapDir = new TiXmlElement("Directory");
				pMapDir->SetAttribute("Path", ToHplResourceDirAttr(sMapsRel).c_str());
				pMapDir->SetAttribute("AddSubDirs", "true");
				pRoot->LinkEndChild(pMapDir);
			}

			// Also mount enabled external Asset Packs (AMFP / Extra Pack) asset subdirs for instant Dev Mode playtesting!
			static const char* kPackSubDirs[] = { "static_objects", "entities", "textures", "sounds", "particles", "billboards", "lights", "models" };
			auto AppendPackDirs = [&](const tWString& asPackRoot)
			{
				tWString sNorm = cString::AddSlashAtEndW(cString::ReplaceCharToW(asPackRoot, _W("\\"), _W("/")));
				for(size_t k = 0; k < sizeof(kPackSubDirs) / sizeof(kPackSubDirs[0]); ++k)
				{
					tWString sSub = sNorm + cString::To16Char(kPackSubDirs[k]);
					if(cPlatform::FolderExists(sSub))
					{
						TiXmlElement* pExtDir = new TiXmlElement("Directory");
						pExtDir->SetAttribute("Path", ToHplResourceDirAttr(cString::To8Char(sSub)).c_str());
						pExtDir->SetAttribute("AddSubDirs", "true");
						pRoot->LinkEndChild(pExtDir);
					}
				}
			};
			cEditorAssetPacks& packs = cEditorAssetPacks::Get();
			if(packs.IsAmfpActive())
			{
				AppendPackDirs(packs.GetAmfpDir());
				tWString sConvEnts = packs.GetConvertedEntitiesDir();
				if(!sConvEnts.empty() && cPlatform::FolderExists(sConvEnts))
				{
					TiXmlElement* pConvDir = new TiXmlElement("Directory");
					pConvDir->SetAttribute("Path", ToHplResourceDirAttr(cString::To8Char(sConvEnts)).c_str());
					pConvDir->SetAttribute("AddSubDirs", "true");
					pRoot->LinkEndChild(pConvDir);
				}
			}
			if(packs.IsCustomPackActive()) AppendPackDirs(packs.GetCustomPackDir());
		}
		docRes.SaveFile(cString::To8Char(sConfigDir + _W("toolhub_dev_resources.cfg")).c_str());
	}

	// 4. Build config/toolhub_dev_lang/english.lang (base english.lang + custom story extra_english.lang merged!)
	tWString sDevLangDir = sConfigDir + _W("toolhub_dev_lang/");
	CreateFolderRecursive(sDevLangDir);
	{
		TiXmlDocument docLang;
		tString sBaseLang = cString::To8Char(sGameDir + _W("config/lang_main/english.lang"));
		if(!docLang.LoadFile(sBaseLang.c_str()))
		{
			TiXmlElement* pRoot = new TiXmlElement("LANGUAGE");
			docLang.LinkEndChild(pRoot);
		}

		tWString sPrefix = aStory.msExtraLangPrefix.empty() ? _W("extra_") : aStory.msExtraLangPrefix;
		tWString sExtraLang = cString::AddSlashAtEndW(aStory.msRootDir) + sPrefix + _W("english.lang");
		if(!cPlatform::FileExists(sExtraLang))
			sExtraLang = cString::AddSlashAtEndW(aStory.msRootDir) + _W("extra_english.lang");
		if(cPlatform::FileExists(sExtraLang))
		{
			TiXmlDocument docExtra;
			if(docExtra.LoadFile(cString::To8Char(sExtraLang).c_str()))
			{
				TiXmlElement* pBaseRoot = docLang.FirstChildElement("LANGUAGE");
				TiXmlElement* pExtraRoot = docExtra.FirstChildElement("LANGUAGE");
				if(pBaseRoot && pExtraRoot)
				{
					for(TiXmlElement* pECat = pExtraRoot->FirstChildElement("CATEGORY"); pECat; pECat = pECat->NextSiblingElement("CATEGORY"))
					{
						const char* szCatName = pECat->Attribute("Name");
						if(!szCatName || !szCatName[0]) continue;

						TiXmlElement* pBCat = NULL;
						for(TiXmlElement* pC = pBaseRoot->FirstChildElement("CATEGORY"); pC; pC = pC->NextSiblingElement("CATEGORY"))
						{
							const char* szBN = pC->Attribute("Name");
							if(szBN && strcmp(szBN, szCatName) == 0) { pBCat = pC; break; }
						}
						if(pBCat == NULL)
						{
							pBCat = new TiXmlElement("CATEGORY");
							pBCat->SetAttribute("Name", szCatName);
							pBaseRoot->LinkEndChild(pBCat);
						}

						for(TiXmlElement* pEEnt = pECat->FirstChildElement("Entry"); pEEnt; pEEnt = pEEnt->NextSiblingElement("Entry"))
						{
							const char* szEntName = pEEnt->Attribute("Name");
							if(!szEntName || !szEntName[0]) continue;
							const char* szText = pEEnt->GetText() ? pEEnt->GetText() : "";

							TiXmlElement* pBEnt = NULL;
							for(TiXmlElement* pE = pBCat->FirstChildElement("Entry"); pE; pE = pE->NextSiblingElement("Entry"))
							{
								const char* szEN = pE->Attribute("Name");
								if(szEN && strcmp(szEN, szEntName) == 0) { pBEnt = pE; break; }
							}
							if(pBEnt == NULL)
							{
								pBEnt = new TiXmlElement("Entry");
								pBEnt->SetAttribute("Name", szEntName);
								pBCat->LinkEndChild(pBEnt);
							}
							pBEnt->Clear();
							pBEnt->LinkEndChild(new TiXmlText(szText));
						}
					}
				}
			}
		}
		docLang.SaveFile(cString::To8Char(sDevLangDir + _W("english.lang")).c_str());
	}

	// 5. Build config/toolhub_dev_init.cfg (copied from FC main_init.cfg or stock config/main_init.cfg so SDL2/SDL1 paths stay intact!)
	tWString sDevInitPath = sConfigDir + _W("toolhub_dev_init.cfg");
	{
		TiXmlDocument docInit;
		tString sSourceInit = (aStory.mbIsFullConversion && !aStory.msMainInitPath.empty() && cPlatform::FileExists(aStory.msMainInitPath))
			? cString::To8Char(aStory.msMainInitPath)
			: cString::To8Char(sConfigDir + _W("main_init.cfg"));
		if(!docInit.LoadFile(sSourceInit.c_str()))
		{
			SetStatus(_W("Could not read main_init.cfg in game folder"), true);
			return false;
		}

		auto EnsureElem = [&](const char* asName) -> TiXmlElement*
		{
			TiXmlElement* pEl = docInit.FirstChildElement(asName);
			if(pEl == NULL)
			{
				pEl = new TiXmlElement(asName);
				docInit.LinkEndChild(pEl);
			}
			return pEl;
		};

		TiXmlElement* pCfgFiles = EnsureElem("ConfigFiles");
		pCfgFiles->SetAttribute("Resources", "config/toolhub_dev_resources.cfg");

		TiXmlElement* pDirs = EnsureElem("Directories");
		pDirs->SetAttribute("MainSaveFolder", "ToolhubDev");
		if(!aStory.mbIsFullConversion)
			pDirs->SetAttribute("GameLanguageFolder", "config/toolhub_dev_lang/");

		TiXmlElement* pVars = EnsureElem("Variables");
		pVars->SetAttribute("GameName", ("Amnesia Dev - " + cString::To8Char(asMapFileName)).c_str());

		TiXmlElement* pStartMap = EnsureElem("StartMap");
		pStartMap->SetAttribute("File", cString::To8Char(asMapFileName).c_str());
		pStartMap->SetAttribute("Folder", sStartMapFolderRel.c_str());
		pStartMap->SetAttribute("Pos", sStartPos.c_str());

		if(!docInit.SaveFile(cString::To8Char(sDevInitPath).c_str()))
		{
			SetStatus(_W("Failed to write config/toolhub_dev_init.cfg (check folder permissions)"), true);
			return false;
		}
	}

	// 6. Configure isolated ToolhubDev profile (Windowed 1280x720 + DebugMenu + Skip Menus)
	tWString sPersonal = cString::AddSlashAtEndW(cString::ReplaceCharToW(cPlatform::GetSystemSpecialPath(eSystemPath_Personal), _W("\\"), _W("/")));
#ifdef WIN32
	tWString sDevBase = sPersonal + _W("Amnesia/ToolhubDev/");
#elif defined(__linux__)
	tWString sDevBase = sPersonal + _W(".frictionalgames/Amnesia/ToolhubDev/");
#else
	tWString sDevBase = sPersonal + _W("Library/Application Support/Frictional Games/Amnesia/ToolhubDev/");
#endif
	tWString sDevProfileDir = sDevBase + _W("ToolhubDev/");
	CreateFolderRecursive(sDevProfileDir);

	int lDevW = 1280, lDevH = 720;
	if(mpEditor && mpEditor->GetToolhubHost())
		mpEditor->GetToolhubHost()->GetDevModeResolution(lDevW, lDevH);

	// main_settings.cfg inside ToolhubDev/
	{
		tWString sMainSetPath = sDevBase + _W("main_settings.cfg");
		TiXmlDocument docMain;
		if(!docMain.LoadFile(cString::To8Char(sMainSetPath).c_str()))
		{
			// Seed from stock default_main_settings_sdl2.cfg (or default_main_settings.cfg)
			tWString sDefMain = sConfigDir + _W("default_main_settings_sdl2.cfg");
			if(!cPlatform::FileExists(sDefMain))
				sDefMain = sConfigDir + _W("default_main_settings.cfg");
			docMain.LoadFile(cString::To8Char(sDefMain).c_str());
		}

		auto EnsureMainEl = [&](const char* asName) -> TiXmlElement*
		{
			TiXmlElement* pEl = docMain.FirstChildElement(asName);
			if(pEl == NULL)
			{
				pEl = new TiXmlElement(asName);
				docMain.LinkEndChild(pEl);
			}
			return pEl;
		};

		TiXmlElement* pMain = EnsureMainEl("Main");
		pMain->SetAttribute("ShowMenu", "false");
		pMain->SetAttribute("ShowPreMenu", "false");
		pMain->SetAttribute("ExitMenuDirectly", "true");
		pMain->SetAttribute("LoadDebugMenu", "true");
		pMain->SetAttribute("DefaultProfileName", "ToolhubDev");
		pMain->SetAttribute("ForceCacheLoadingAndSkipSaving", "false");
		pMain->SetAttribute("SaveConfig", "true");
		pMain->SetAttribute("StartLanguage", "english.lang");

		TiXmlElement* pScreen = EnsureMainEl("Screen");
		pScreen->SetAttribute("FullScreen", "false");
		pScreen->SetAttribute("Width", cString::ToString(lDevW).c_str());
		pScreen->SetAttribute("Height", cString::ToString(lDevH).c_str());
		pScreen->SetAttribute("Vsync", "true");

		docMain.SaveFile(cString::To8Char(sMainSetPath).c_str());
	}

	// user_settings.cfg inside ToolhubDev/ToolhubDev/
	{
		tWString sUserSetPath = sDevProfileDir + _W("user_settings.cfg");
		TiXmlDocument docUser;
		if(!docUser.LoadFile(cString::To8Char(sUserSetPath).c_str()))
		{
			tWString sDefUser = sConfigDir + _W("default_user_settings.cfg");
			docUser.LoadFile(cString::To8Char(sDefUser).c_str());
		}

		TiXmlElement* pDebug = docUser.FirstChildElement("Debug");
		if(pDebug == NULL)
		{
			pDebug = new TiXmlElement("Debug");
			docUser.LinkEndChild(pDebug);
		}
		pDebug->SetAttribute("ShowFPS", "true");
		pDebug->SetAttribute("ShowDebugMessages", "true");
		pDebug->SetAttribute("ShowErrorsAndWarnings", "true");
		pDebug->SetAttribute("AllowQuickSave", "true");
		pDebug->SetAttribute("ReloadFromCurrentPosition", "true");

		docUser.SaveFile(cString::To8Char(sUserSetPath).c_str());
	}

	// 7. Launch Amnesia asynchronously (non-blocking!)
#ifdef WIN32
	tWString sExeWin = cString::ReplaceCharToW(sExePath, _W("/"), _W("\\"));
	tWString sDirWin = cString::ReplaceCharToW(sGameDir, _W("/"), _W("\\"));
	tWString sCmdLine = _W("\"") + sExeWin + _W("\" config/toolhub_dev_init.cfg");

	STARTUPINFOW si;
	PROCESS_INFORMATION pi;
	ZeroMemory(&si, sizeof(si));
	si.cb = sizeof(si);
	ZeroMemory(&pi, sizeof(pi));

	std::vector<wchar_t> vCmdBuf(sCmdLine.begin(), sCmdLine.end());
	vCmdBuf.push_back(L'\0');

	BOOL bOk = CreateProcessW(
		sExeWin.c_str(),
		&vCmdBuf[0],
		NULL, NULL, FALSE,
		DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP,
		NULL,
		sDirWin.c_str(),
		&si, &pi);

	if(!bOk)
	{
		SetStatus(_W("Failed to launch Amnesia.exe in Dev Mode"), true);
		return false;
	}
	CloseHandle(pi.hProcess);
	CloseHandle(pi.hThread);
#else
	tString sGameDir8 = cString::To8Char(sGameDir);
	tString sExePath8 = cString::To8Char(sExePath);

	// Precompute LD_LIBRARY_PATH BEFORE fork() so the child process performs zero heap allocations
	tString sNewLd;
	if(cPlatform::FolderExists(sGameDir + _W("libs64")))
		sNewLd += sGameDir8 + "libs64:";
	if(cPlatform::FolderExists(sGameDir + _W("libs")))
		sNewLd += sGameDir8 + "libs:";
	const char* pOldLd = getenv("LD_LIBRARY_PATH");
	if(pOldLd && pOldLd[0])
		sNewLd += pOldLd;

	// Double-fork so Amnesia runs completely detached with zero zombies
	pid_t pid = fork();
	if(pid < 0)
	{
		SetStatus(_W("Failed to fork process for Amnesia Dev Mode"), true);
		return false;
	}
	if(pid == 0)
	{
		pid_t pid2 = fork();
		if(pid2 == 0)
		{
			setsid();
			if(chdir(sGameDir8.c_str()) != 0) _exit(127);

			if(!sNewLd.empty())
				setenv("LD_LIBRARY_PATH", sNewLd.c_str(), 1);

			execl(sExePath8.c_str(), sExePath8.c_str(), "config/toolhub_dev_init.cfg", (char*)NULL);
			_exit(127);
		}
		_exit(0);
	}
	waitpid(pid, NULL, 0);
#endif

	SetStatus(_W("Launched ") + asMapFileName + _W(" in Dev Mode (Windowed ") +
			  cString::ToStringW(lDevW) + _W("x") + cString::ToStringW(lDevH) +
			  _W(", F1 = Debug Menu, spawn: ") + cString::To16Char(sStartPos) + _W(")"), false, true);
	return true;
}

bool cProjectOverviewWindow::BtnPlayStoryDev_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mlSelectedStory < 0 || mlSelectedStory >= (int)mvStories.size())
	{
		SetStatus(_W("Select a Custom Story first"), true);
		return true;
	}
	const cProjectStoryInfo& st = mvStories[mlSelectedStory];
	tWString sTargetMap = st.msStartMap;
	tWString sTargetFull;
	for(size_t i = 0; i < mvMaps.size(); ++i)
	{
		if(cString::ToLowerCaseW(mvMaps[i].msFileName) == cString::ToLowerCaseW(sTargetMap))
		{
			sTargetMap = mvMaps[i].msFileName;
			sTargetFull = mvMaps[i].msFullPath;
			break;
		}
	}
	if(sTargetFull.empty() && !mvMaps.empty())
	{
		sTargetMap = mvMaps[0].msFileName;
		sTargetFull = mvMaps[0].msFullPath;
	}
	if(sTargetFull.empty())
	{
		SetStatus(_W("No maps found in this Custom Story yet"), true);
		return true;
	}

	LaunchMapInDevMode(st, sTargetMap, sTargetFull);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, BtnPlayStoryDev_Pressed);

bool cProjectOverviewWindow::BtnPlayMapDev_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mlSelectedStory < 0 || mlSelectedStory >= (int)mvStories.size())
	{
		SetStatus(_W("Select a Custom Story first"), true);
		return true;
	}
	int lSel = mpLstMaps->GetSelectedItem();
	if(lSel < 0 || lSel >= (int)mvFilteredMapIndices.size())
	{
		SetStatus(_W("Select a map from the list first"), true);
		return true;
	}

	const cProjectStoryInfo& st = mvStories[mlSelectedStory];
	const cProjectMapEntry& m = mvMaps[mvFilteredMapIndices[lSel]];
	LaunchMapInDevMode(st, m.msFileName, m.msFullPath);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, BtnPlayMapDev_Pressed);

//--------------------------------------------------------------------
// Callbacks - Maps & Scripts Column
//--------------------------------------------------------------------

bool cProjectOverviewWindow::MapSearch_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	PopulateMapList();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, MapSearch_Changed);

bool cProjectOverviewWindow::MapNameInput_Enter(iWidget* apWidget, const cGuiMessageData& aData)
{
	return BtnCreateMap_Pressed(apWidget, aData);
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, MapNameInput_Enter);

bool cProjectOverviewWindow::BtnCreateMap_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mlSelectedStory < 0 || mlSelectedStory >= (int)mvStories.size())
	{
		SetStatus(_W("Create or select a Custom Story first"), true);
		return true;
	}

	tString sRaw = cString::To8Char(mpTxtNewMapName->GetText());
	// Strip .map or .hps if user typed an extension
	tString sExtLow = ToLowerAscii(cString::GetFileExt(sRaw));
	if(sExtLow == "map" || sExtLow == "hps")
		sRaw = cString::SetFileExt(sRaw, "");

	tString sStem = SanitizeFileStem(sRaw);
	if(sStem.empty())
	{
		SetStatus(_W("Enter a valid map name (letters, numbers, underscores)"), true);
		return true;
	}

	cProjectStoryInfo& st = mvStories[mlSelectedStory];
	tWString sMapsDir = st.msRootDir + cString::AddSlashAtEndW(st.msMapsFolder);
	if(!cPlatform::FolderExists(sMapsDir))
		CreateFolderRecursive(sMapsDir);

	tWString sMapFile = cString::To16Char(sStem + ".map");
	tWString sMapPath = sMapsDir + sMapFile;
	tWString sHpsPath = sMapsDir + cString::To16Char(sStem + ".hps");

	if(cPlatform::FileExists(sMapPath))
	{
		SetStatus(_W("Map '") + sMapFile + _W("' already exists!"), true);
		return true;
	}

	bool bMapOk = WriteStarterMapFile(sMapPath, "PlayerStartArea_1");
	bool bHpsOk = true;
	if(!cPlatform::FileExists(sHpsPath))
		bHpsOk = WriteStarterHpsFile(sHpsPath, sStem + ".map");

	if(!bMapOk)
	{
		SetStatus(_W("Failed to write ") + sMapPath, true);
		return true;
	}

	// If the story had no StartMap yet, automatically set this new map as StartMap
	if(st.msStartMap.empty())
	{
		st.msStartMap = sMapFile;
		WriteStoryConfig(st);
		mpTxtSetStartMap->SetText(sMapFile);
	}

	ScanStoryMaps();
	ScanStoryAssets();
	UpdateStoryHealth();

	// Select the newly created map in the list
	for(size_t i = 0; i < mvFilteredMapIndices.size(); ++i)
	{
		if(mvMaps[mvFilteredMapIndices[i]].msFileName == sMapFile)
		{
			mpLstMaps->SetSelectedItem((int)i, true, false);
			UpdateSelectedMapInspector();
			break;
		}
	}

	SetStatus(_W("Created ") + sMapFile + (bHpsOk ? _W(" + matching .hps script!") : _W(" (existing .hps kept)")), false, true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, BtnCreateMap_Pressed);

bool cProjectOverviewWindow::MapList_SelectionChange(iWidget* apWidget, const cGuiMessageData& aData)
{
	UpdateSelectedMapInspector();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, MapList_SelectionChange);

bool cProjectOverviewWindow::MapList_DoubleClick(iWidget* apWidget, const cGuiMessageData& aData)
{
	return BtnOpenMap_Pressed(apWidget, aData);
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, MapList_DoubleClick);

bool cProjectOverviewWindow::BtnOpenMap_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	int lSel = mpLstMaps->GetSelectedItem();
	if(lSel < 0 || lSel >= (int)mvFilteredMapIndices.size()) return true;

	const cProjectMapEntry& m = mvMaps[mvFilteredMapIndices[lSel]];
	if(mpEditor->GetToolhubHost())
	{
		mpEditor->GetToolhubHost()->OpenFileInToolhub(m.msFullPath);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, BtnOpenMap_Pressed);

bool cProjectOverviewWindow::BtnEditHps_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	int lSel = mpLstMaps->GetSelectedItem();
	if(lSel < 0 || lSel >= (int)mvFilteredMapIndices.size()) return true;

	// Copy by value so ScanStoryMaps() clearing mvMaps cannot invalidate references
	const cProjectMapEntry m = mvMaps[mvFilteredMapIndices[lSel]];
	if(!cPlatform::FileExists(m.msHpsPath))
	{
		WriteStarterHpsFile(m.msHpsPath, cString::To8Char(m.msFileName));
		ScanStoryMaps();
	}
	if(mpEditor->GetToolhubHost())
	{
		mpEditor->GetToolhubHost()->OpenFileInToolhub(m.msHpsPath);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, BtnEditHps_Pressed);

bool cProjectOverviewWindow::BtnSetStartMap_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mlSelectedStory < 0 || mlSelectedStory >= (int)mvStories.size()) return true;
	int lSel = mpLstMaps->GetSelectedItem();
	if(lSel < 0 || lSel >= (int)mvFilteredMapIndices.size()) return true;

	cProjectStoryInfo& st = mvStories[mlSelectedStory];
	st.msStartMap = mvMaps[mvFilteredMapIndices[lSel]].msFileName;
	if(WriteStoryConfig(st))
	{
		mpTxtSetStartMap->SetText(st.msStartMap);
		ScanStoryMaps();
		UpdateStoryHealth();
		SetStatus(_W("Set StartMap to ") + st.msStartMap, false, true);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, BtnSetStartMap_Pressed);

bool cProjectOverviewWindow::BtnCreateHps_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	int lSel = mpLstMaps->GetSelectedItem();
	if(lSel < 0 || lSel >= (int)mvFilteredMapIndices.size()) return true;

	// Copy by value so ScanStoryMaps() clearing mvMaps cannot invalidate references
	const cProjectMapEntry m = mvMaps[mvFilteredMapIndices[lSel]];
	if(cPlatform::FileExists(m.msHpsPath))
	{
		SetStatus(_W("Script already exists for ") + m.msFileName);
		return true;
	}
	if(WriteStarterHpsFile(m.msHpsPath, cString::To8Char(m.msFileName)))
	{
		ScanStoryMaps();
		ScanStoryAssets();
		UpdateStoryHealth();
		SetStatus(_W("Created ") + cString::GetFileNameW(m.msHpsPath), false, true);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, BtnCreateHps_Pressed);

bool cProjectOverviewWindow::BtnDuplicateMap_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	int lSel = mpLstMaps->GetSelectedItem();
	if(lSel < 0 || lSel >= (int)mvFilteredMapIndices.size()) return true;

	const cProjectMapEntry& m = mvMaps[mvFilteredMapIndices[lSel]];
	tWString sDir = cString::GetFilePathW(m.msFullPath);
	tWString sBase = cString::SetFileExtW(m.msFileName, _W(""));

	tWString sDstMap;
	tWString sDstHps;
	for(int k = 1; k < 100; ++k)
	{
		tWString sSuffix = (k == 1) ? _W("_copy") : (_W("_copy") + cString::ToStringW(k));
		sDstMap = sDir + sBase + sSuffix + _W(".map");
		sDstHps = sDir + sBase + sSuffix + _W(".hps");
		if(!cPlatform::FileExists(sDstMap)) break;
	}

	if(cPlatform::CloneFile(m.msFullPath, sDstMap, true))
	{
		if(m.mbHasHps && !cPlatform::FileExists(sDstHps))
			cPlatform::CloneFile(m.msHpsPath, sDstHps, true);
		ScanStoryMaps();
		ScanStoryAssets();
		UpdateStoryHealth();
		SetStatus(_W("Duplicated map -> ") + cString::GetFileNameW(sDstMap), false, true);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, BtnDuplicateMap_Pressed);

bool cProjectOverviewWindow::BtnDeleteMap_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	int lSel = mpLstMaps->GetSelectedItem();
	if(lSel < 0 || lSel >= (int)mvFilteredMapIndices.size()) return true;

	mlPendingDeleteMapIdx = mvFilteredMapIndices[lSel];
	const cProjectMapEntry& m = mvMaps[mlPendingDeleteMapIdx];
	mpEditor->ShowMessageBox(
		_W("Delete Map"),
		_W("Permanently delete '") + m.msFileName + _W("' and its matching .hps / .map_cache?"),
		_W("Delete"), _W("Cancel"),
		this, kGuiCallback(DeleteMapConfirm_Callback));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, BtnDeleteMap_Pressed);

bool cProjectOverviewWindow::DeleteMapConfirm_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal == 0 && mlPendingDeleteMapIdx >= 0 && mlPendingDeleteMapIdx < (int)mvMaps.size())
	{
		const cProjectMapEntry m = mvMaps[mlPendingDeleteMapIdx];
		cPlatform::RemoveFile(m.msFullPath);
		if(cPlatform::FileExists(m.msHpsPath)) cPlatform::RemoveFile(m.msHpsPath);
		if(cPlatform::FileExists(m.msCachePath)) cPlatform::RemoveFile(m.msCachePath);
		ScanStoryMaps();
		ScanStoryAssets();
		UpdateStoryHealth();
		SetStatus(_W("Deleted ") + m.msFileName);
	}
	mlPendingDeleteMapIdx = -1;
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, DeleteMapConfirm_Callback);

//--------------------------------------------------------------------
// Callbacks - Middle Column (Story Settings)
//--------------------------------------------------------------------

bool cProjectOverviewWindow::BtnSaveSettings_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mlSelectedStory < 0 || mlSelectedStory >= (int)mvStories.size()) return true;

	cProjectStoryInfo& st = mvStories[mlSelectedStory];
	st.msDisplayName = mpTxtSetName->GetText();
	st.msAuthor      = mpTxtSetAuthor->GetText();
	tWString sMapsInput = mpTxtSetMapsDir->GetText();
	if(sMapsInput.empty()) sMapsInput = _W("maps/");
	st.msMapsFolder  = cString::AddSlashAtEndW(sMapsInput);
	st.msStartMap    = mpTxtSetStartMap->GetText();
	st.msStartPos    = mpTxtSetStartPos->GetText();
	st.msImgFile     = mpTxtSetImg->GetText();
	st.msDescription = mpTxtSetDesc->GetText();
	st.mbHasConfig   = true;

	bool bCfgOk = WriteStoryConfig(st);
	bool bLangOk = st.mbIsFullConversion ? true : WriteExtraLangDescription(st.msRootDir, st.msDescription);

	if(bCfgOk && bLangOk)
	{
		RefreshAll();
		SetStatus(st.mbIsFullConversion ? _W("Saved Full Conversion main_init.cfg") : _W("Saved custom_story_settings.cfg & extra_english.lang"), false, true);
	}
	else
	{
		SetStatus(_W("Failed to save project settings"), true);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, BtnSaveSettings_Pressed);

bool cProjectOverviewWindow::BtnEditLang_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mlSelectedStory < 0 || mlSelectedStory >= (int)mvStories.size()) return true;

	const cProjectStoryInfo& st = mvStories[mlSelectedStory];
	tWString sLangPath = st.mbIsFullConversion
		? (cString::AddSlashAtEndW(st.msLangDir) + _W("english.lang"))
		: (st.msRootDir + _W("extra_english.lang"));
	if(!st.mbIsFullConversion && !cPlatform::FileExists(sLangPath))
		WriteExtraLangDescription(st.msRootDir, st.msDescription);

	if(mpEditor->GetToolhubHost())
		mpEditor->GetToolhubHost()->OpenFileInToolhub(sLangPath);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, BtnEditLang_Pressed);

bool cProjectOverviewWindow::BtnUseDetectedStartPos_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(!msDetectedStartPos.empty())
	{
		mpTxtSetStartPos->SetText(cString::To16Char(msDetectedStartPos));
		SetStatus(_W("Filled StartPos from StartMap: ") + cString::To16Char(msDetectedStartPos));
	}
	else
	{
		SetStatus(_W("No PlayerStartArea detected in StartMap"), true);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, BtnUseDetectedStartPos_Pressed);

//--------------------------------------------------------------------
// Callbacks - Right Column (Story Assets)
//--------------------------------------------------------------------

bool cProjectOverviewWindow::AssetFilter_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	PopulateAssetList();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, AssetFilter_Changed);

bool cProjectOverviewWindow::AssetList_DoubleClick(iWidget* apWidget, const cGuiMessageData& aData)
{
	return BtnOpenAsset_Pressed(apWidget, aData);
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, AssetList_DoubleClick);

bool cProjectOverviewWindow::BtnOpenAsset_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	int lSel = mpLstAssets->GetSelectedItem();
	if(lSel < 0 || lSel >= (int)mvFilteredAssetIndices.size()) return true;

	const cProjectAssetEntry& a = mvAssets[mvFilteredAssetIndices[lSel]];
	if(a.msExt == "map" || a.msExt == "ent" || a.msExt == "mat" || a.msExt == "ps" ||
	   a.msExt == "hps" || a.msExt == "lang" || a.msExt == "cfg" || a.msExt == "txt")
	{
		if(mpEditor->GetToolhubHost())
			mpEditor->GetToolhubHost()->OpenFileInToolhub(a.msFullPath);
	}
	else
	{
		OpenPathOnShellSafe(a.msFullPath);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, BtnOpenAsset_Pressed);

bool cProjectOverviewWindow::BtnCreateAssetDirs_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mlSelectedStory < 0 || mlSelectedStory >= (int)mvStories.size()) return true;

	const tWString& sRoot = mvStories[mlSelectedStory].msRootDir;
	static const wchar_t* vSubDirs[] = {
		L"maps", L"entities", L"static_objects", L"textures", L"sounds", L"music", L"particles"
	};
	int lCreated = 0;
	for(size_t i = 0; i < sizeof(vSubDirs) / sizeof(vSubDirs[0]); ++i)
	{
		tWString sDir = sRoot + vSubDirs[i];
		if(!cPlatform::FolderExists(sDir))
		{
			if(cPlatform::CreateFolder(sDir)) lCreated++;
		}
	}

	if(lCreated > 0)
		SetStatus(_W("Created ") + cString::ToStringW(lCreated) + _W(" standard asset folder(s)"), false, true);
	else
		SetStatus(_W("All standard asset folders already exist"));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, BtnCreateAssetDirs_Pressed);

//--------------------------------------------------------------------
// Callbacks - New Story Modal
//--------------------------------------------------------------------

bool cProjectOverviewWindow::ScaffoldFullConversion(const tWString& asFolderName, const tWString& asTitle, const tWString& asAuthor,
													const tString& asFirstMapStem, const cProjectStoryInfo* apUpgradeFromStory)
{
	tWString sGameDir = cString::AddSlashAtEndW(cString::ReplaceCharToW(mpEditor->GetWorkingDir(), _W("\\"), _W("/")));
	tWString sFcRoot = sGameDir + asFolderName + _W("/");
	if(cPlatform::FolderExists(sFcRoot))
	{
		SetStatus(_W("Full Conversion folder '") + asFolderName + _W("' already exists!"), true);
		return false;
	}

	if(!CreateFolderRecursive(sFcRoot))
	{
		SetStatus(_W("Failed to create folder '") + sFcRoot + _W("'"), true);
		return false;
	}

	static const wchar_t* kFcSubs[] = {
		L"config", L"config/lang_main", L"maps", L"entities", L"static_objects",
		L"textures", L"sounds", L"music", L"particles", L"graphics", L"fonts", L"gui"
	};
	for(size_t i = 0; i < sizeof(kFcSubs) / sizeof(kFcSubs[0]); ++i)
		CreateFolderRecursive(sFcRoot + kFcSubs[i]);

	tString sFc8 = cString::To8Char(asFolderName);
	tString sStartMapFile = asFirstMapStem + ".map";
	tString sStartPos = "PlayerStartArea_1";

	// If upgrading an existing Custom Story, copy all maps, scripts, and assets cleanly!
	if(apUpgradeFromStory != NULL)
	{
		CopyDirectoryRecursive(apUpgradeFromStory->msRootDir, sFcRoot);
		if(!apUpgradeFromStory->msStartMap.empty()) sStartMapFile = cString::To8Char(apUpgradeFromStory->msStartMap);
		if(!apUpgradeFromStory->msStartPos.empty()) sStartPos = cString::To8Char(apUpgradeFromStory->msStartPos);
	}
	else
	{
		WriteStarterMapFile(sFcRoot + _W("maps/") + cString::To16Char(sStartMapFile), sStartPos);
		WriteStarterHpsFile(sFcRoot + _W("maps/") + cString::To16Char(asFirstMapStem + ".hps"), sStartMapFile);
	}

	// Copy stock game.cfg, menu.cfg, pre_menu.cfg, base_english.lang, lang_main/english.lang
	tWString sStockCfg = sGameDir + _W("config/");
	auto CopyOrFallback = [&](const tWString& asSrc, const tWString& asDst, const char* asFallbackXml)
	{
		if(cPlatform::FileExists(asSrc))
			cPlatform::CloneFile(asSrc, asDst, true);
		else if(FILE* fp = cPlatform::OpenFile(asDst, _W("wb")))
		{
			fwrite(asFallbackXml, 1, strlen(asFallbackXml), fp);
			fclose(fp);
		}
	};

	CopyOrFallback(sStockCfg + _W("game.cfg"), sFcRoot + _W("config/game.cfg"),
		"<Player_General FOV=\"70.0\" NearClipPlane=\"0.05\" FarClipPlane=\"400.0\" />\n"
		"<Player_Body Size=\"0.8 1.7 0.8\" CrouchSize=\"0.8 1.1 0.8\" CameraPosAdd=\"0 -0.05 0\" Mass=\"70\" GravityForce=\"0 -20 0\" MaxStepSize=\"0.35\" />\n"
		"<Player_Movement_Normal MaxForwardSpeed=\"2.5\" MaxBackwardSpeed=\"2.0\" MaxSidwaySpeed=\"2.25\" RunForwardMul=\"1.7\" CrouchForwardMul=\"0.65\" JumpStartForce=\"280\" JumpSound=\"player_jump\" CrouchSound=\"player_crouch\" StandSound=\"player_stand\" />\n"
		"<Player_Lantern Color=\"0.88 0.72 0.48 0.7\" Radius=\"11.0\" LowerOilSpeed=\"0.20\" FadeLightOilAmount=\"15.0\" CastShadows=\"false\" LocalOffset=\"0.3 -0.3 -0.1\" TurnOnSound=\"ui_lantern_on.snt\" TurnOffSound=\"ui_lantern_off.snt\" OutOfOilSound=\"ui_lantern_out.snt\" DisabledSound=\"ui_lantern_disabled.snt\" />\n"
		"<Player_Darkness MinLightLevel=\"0.15\" SanityLossPerSecond=\"0.35\" RadiusAdd=\"10.0\" LoopSoundFile=\"player_darkness.snt\" />\n"
		"<Player_Sanity SanityRegainSpeed=\"0.5\" SanityEffectsStart=\"65.0\" SanityLowLimit=\"25.0\" NearEnemyDecrease=\"2.0\" />\n"
		"<Player_Interaction GrabMaxForce=\"10000.0\" GrabMaxTorque=\"1000.0\" GrabMinSlowPlayerMass=\"10.0\" GrabMaxSlowPlayerMass=\"40.0\" />\n");

	CopyOrFallback(sStockCfg + _W("menu.cfg"), sFcRoot + _W("config/menu.cfg"),
		"<Main BGScene=\"menu_bg.map\" Music=\"music_menu.ogg\" MenuLogo=\"menu_logo.tga\" ZoomSound=\"ui_zoom.snt\" BGCamera_FOV=\"70.0\" />\n"
		"<Options ShowCommentary=\"false\" />\n"
		"<Inventory FadeInTime=\"0.30\" FadeOutTime=\"0.30\" DefaultFont=\"game_default.fnt\" HeaderFont=\"game_default.fnt\" />\n");

	if(cPlatform::FileExists(sStockCfg + _W("pre_menu.cfg")))
		cPlatform::CloneFile(sStockCfg + _W("pre_menu.cfg"), sFcRoot + _W("config/pre_menu.cfg"), true);
	CopyOrFallback(sStockCfg + _W("base_english.lang"), sFcRoot + _W("config/base_english.lang"),
		"<LANGUAGE>\n\t<RESOURCES></RESOURCES>\n\t<CATEGORY Name=\"MainMenu\"></CATEGORY>\n</LANGUAGE>\n");

	// Seed config/lang_main/english.lang (merging extra_english.lang if upgrading a Custom Story!)
	tWString sFcLangPath = sFcRoot + _W("config/lang_main/english.lang");
	CopyOrFallback(sStockCfg + _W("lang_main/english.lang"), sFcLangPath,
		"<LANGUAGE>\n\t<RESOURCES></RESOURCES>\n\t<CATEGORY Name=\"Inventory\"></CATEGORY>\n\t<CATEGORY Name=\"Journal\"></CATEGORY>\n\t<CATEGORY Name=\"Messages\"></CATEGORY>\n</LANGUAGE>\n");

	if(apUpgradeFromStory != NULL)
	{
		tWString sExtraLang = cString::AddSlashAtEndW(apUpgradeFromStory->msRootDir) + _W("extra_english.lang");
		if(cPlatform::FileExists(sExtraLang))
		{
			TiXmlDocument docBase, docExtra;
			if(docBase.LoadFile(cString::To8Char(sFcLangPath).c_str()) && docExtra.LoadFile(cString::To8Char(sExtraLang).c_str()))
			{
				TiXmlElement* pBR = docBase.FirstChildElement("LANGUAGE");
				TiXmlElement* pER = docExtra.FirstChildElement("LANGUAGE");
				if(pBR && pER)
				{
					for(TiXmlElement* pEC = pER->FirstChildElement("CATEGORY"); pEC; pEC = pEC->NextSiblingElement("CATEGORY"))
					{
						const char* szCN = pEC->Attribute("Name");
						if(!szCN || !szCN[0]) continue;
						TiXmlElement* pBC = NULL;
						for(TiXmlElement* pC = pBR->FirstChildElement("CATEGORY"); pC; pC = pC->NextSiblingElement("CATEGORY"))
							if(pC->Attribute("Name") && strcmp(pC->Attribute("Name"), szCN) == 0) { pBC = pC; break; }
						if(!pBC) { pBC = new TiXmlElement("CATEGORY"); pBC->SetAttribute("Name", szCN); pBR->LinkEndChild(pBC); }
						for(TiXmlElement* pEE = pEC->FirstChildElement("Entry"); pEE; pEE = pEE->NextSiblingElement("Entry"))
						{
							const char* szEN = pEE->Attribute("Name");
							if(!szEN || !szEN[0]) continue;
							const char* szTxt = pEE->GetText() ? pEE->GetText() : "";
							TiXmlElement* pBE = NULL;
							for(TiXmlElement* pE = pBC->FirstChildElement("Entry"); pE; pE = pE->NextSiblingElement("Entry"))
								if(pE->Attribute("Name") && strcmp(pE->Attribute("Name"), szEN) == 0) { pBE = pE; break; }
							if(!pBE) { pBE = new TiXmlElement("Entry"); pBE->SetAttribute("Name", szEN); pBC->LinkEndChild(pBE); }
							pBE->Clear();
							pBE->LinkEndChild(new TiXmlText(szTxt));
						}
					}
					docBase.SaveFile(cString::To8Char(sFcLangPath).c_str());
				}
			}
		}
	}

	// Build <fc>/resources.cfg (FC asset directories prepended ABOVE stock resources.cfg!)
	{
		TiXmlDocument docRes;
		TiXmlElement* pRoot = new TiXmlElement("Resources");
		docRes.LinkEndChild(pRoot);
		static const char* kFcResSubs[] = { "", "/maps", "/entities", "/static_objects", "/textures", "/sounds", "/music", "/particles", "/graphics", "/fonts", "/gui" };
		for(size_t i = 0; i < sizeof(kFcResSubs) / sizeof(kFcResSubs[0]); ++i)
		{
			TiXmlElement* pD = new TiXmlElement("Directory");
			tString sP = "/" + sFc8 + kFcResSubs[i];
			pD->SetAttribute("Path", sP.c_str());
			pD->SetAttribute("AddSubDirs", "true");
			pRoot->LinkEndChild(pD);
		}
		TiXmlDocument docStock;
		if(docStock.LoadFile(cString::To8Char(sGameDir + _W("resources.cfg")).c_str()))
		{
			if(TiXmlElement* pSR = docStock.FirstChildElement("Resources"))
			{
				for(TiXmlElement* pD = pSR->FirstChildElement("Directory"); pD; pD = pD->NextSiblingElement("Directory"))
				{
					if(const char* szP = pD->Attribute("Path"))
					{
						TiXmlElement* pCopy = new TiXmlElement("Directory");
						pCopy->SetAttribute("Path", szP);
						pCopy->SetAttribute("AddSubDirs", pD->Attribute("AddSubDirs") ? pD->Attribute("AddSubDirs") : "true");
						pRoot->LinkEndChild(pCopy);
					}
				}
			}
		}
		docRes.SaveFile(cString::To8Char(sFcRoot + _W("resources.cfg")).c_str());
	}

	// Build <fc>/config/main_init.cfg seeded from stock config/main_init.cfg so SDL2/SDL1 paths work cleanly!
	{
		TiXmlDocument docInit;
		docInit.LoadFile(cString::To8Char(sStockCfg + _W("main_init.cfg")).c_str());
		auto Ensure = [&](const char* asTag) -> TiXmlElement*
		{
			TiXmlElement* p = docInit.FirstChildElement(asTag);
			if(p == NULL) { p = new TiXmlElement(asTag); docInit.LinkEndChild(p); }
			return p;
		};

		TiXmlElement* pCfg = Ensure("ConfigFiles");
		pCfg->SetAttribute("Resources", (sFc8 + "/resources.cfg").c_str());
		pCfg->SetAttribute("Game",      (sFc8 + "/config/game.cfg").c_str());
		pCfg->SetAttribute("Menu",      (sFc8 + "/config/menu.cfg").c_str());
		if(cPlatform::FileExists(sFcRoot + _W("config/pre_menu.cfg")))
			pCfg->SetAttribute("PreMenu", (sFc8 + "/config/pre_menu.cfg").c_str());
		pCfg->SetAttribute("DefaultBaseLanguage", "base_english.lang");
		pCfg->SetAttribute("DefaultGameLanguage", "english.lang");

		TiXmlElement* pDirs = Ensure("Directories");
		pDirs->SetAttribute("MainSaveFolder", sFc8.c_str());
		pDirs->SetAttribute("BaseLanguageFolder", (sFc8 + "/config/").c_str());
		pDirs->SetAttribute("GameLanguageFolder", (sFc8 + "/config/lang_main/").c_str());

		TiXmlElement* pVars = Ensure("Variables");
		pVars->SetAttribute("GameName", cString::To8Char(asTitle).c_str());

		TiXmlElement* pStart = Ensure("StartMap");
		pStart->SetAttribute("File", sStartMapFile.c_str());
		pStart->SetAttribute("Folder", (sFc8 + "/maps/").c_str());
		pStart->SetAttribute("Pos", sStartPos.c_str());

		docInit.SaveFile(cString::To8Char(sFcRoot + _W("config/main_init.cfg")).c_str());
	}

	// Starter maps/inventory.hps & standalone .bat / .sh launchers
	cProjectStoryInfo fcInfo;
	fcInfo.mbIsFullConversion = true;
	fcInfo.msFolderName = asFolderName;
	fcInfo.msRootDir = sFcRoot;
	fcInfo.msMapsFolder = _W("maps/");
	tWString sInvOut;
	cProjectFullConversionPanel::EnsureInventoryHps(fcInfo, sInvOut);
	cProjectFullConversionPanel::GenerateLaunchersForFC(sGameDir, fcInfo);

	ScanCustomStories();
	SelectStoryByFolder(asFolderName);
	SwitchSubTab(1);
	return true;
}

bool cProjectOverviewWindow::UpgradeSelectedStoryToFullConversion()
{
	if(mlSelectedStory < 0 || mlSelectedStory >= (int)mvStories.size())
	{
		SetStatus(_W("Select a Custom Story first"), true);
		return false;
	}
	const cProjectStoryInfo srcCopy = mvStories[mlSelectedStory];
	if(srcCopy.mbIsFullConversion)
	{
		SwitchSubTab(1);
		return true;
	}

	tWString sFcFolder = srcCopy.msFolderName + _W("_fc");
	tWString sGameDir = cString::AddSlashAtEndW(cString::ReplaceCharToW(mpEditor->GetWorkingDir(), _W("\\"), _W("/")));
	for(int k = 2; k < 50 && cPlatform::FolderExists(sGameDir + sFcFolder); ++k)
		sFcFolder = srcCopy.msFolderName + _W("_fc") + cString::ToStringW(k);

	tString sFirstStem = srcCopy.msStartMap.empty() ? "01_start" : cString::To8Char(cString::SetFileExtW(srcCopy.msStartMap, _W("")));
	if(ScaffoldFullConversion(sFcFolder, srcCopy.msDisplayName, srcCopy.msAuthor, sFirstStem, &srcCopy))
	{
		SetStatus(_W("Upgraded '") + srcCopy.msDisplayName + _W("' -> Full Conversion '") + sFcFolder + _W("/' (original story kept intact!)"), false, true);
		return true;
	}
	return false;
}

bool cProjectOverviewWindow::LaunchAmnesiaWithInitCfg(const tString& asInitCfgRelPath, const tWString& asStatusLabel)
{
	tWString sGameDir = cString::AddSlashAtEndW(cString::ReplaceCharToW(mpEditor->GetWorkingDir(), _W("\\"), _W("/")));
	tWString sExePath;
#ifdef WIN32
	static const wchar_t* kExeCandidates[] = { L"Amnesia.exe", L"Amnesia_NoSteam.exe" };
	const int kExeCount = 2;
#else
	static const wchar_t* kExeCandidates[] = { L"Amnesia.bin.x86_64", L"Amnesia.bin64", L"Amnesia.bin", L"Amnesia.bin.x86" };
	const int kExeCount = 4;
#endif
	for(int i = 0; i < kExeCount; ++i)
	{
		tWString sCand = sGameDir + kExeCandidates[i];
		if(cPlatform::FileExists(sCand)) { sExePath = sCand; break; }
	}
	if(sExePath.empty())
	{
		SetStatus(_W("Could not find Amnesia executable in: ") + sGameDir, true);
		return false;
	}

#ifdef WIN32
	tWString sExeWin = cString::ReplaceCharToW(sExePath, _W("/"), _W("\\"));
	tWString sDirWin = cString::ReplaceCharToW(sGameDir, _W("/"), _W("\\"));
	tWString sCmdLine = _W("\"") + sExeWin + _W("\" ") + cString::To16Char(asInitCfgRelPath);

	STARTUPINFOW si; PROCESS_INFORMATION pi;
	ZeroMemory(&si, sizeof(si)); si.cb = sizeof(si); ZeroMemory(&pi, sizeof(pi));
	std::vector<wchar_t> vCmdBuf(sCmdLine.begin(), sCmdLine.end()); vCmdBuf.push_back(L'\0');
	if(!CreateProcessW(sExeWin.c_str(), &vCmdBuf[0], NULL, NULL, FALSE,
					   DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP, NULL, sDirWin.c_str(), &si, &pi))
	{
		SetStatus(_W("Failed to launch Amnesia.exe for Full Conversion"), true);
		return false;
	}
	CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
#else
	tString sGameDir8 = cString::To8Char(sGameDir);
	tString sExePath8 = cString::To8Char(sExePath);
	tString sNewLd;
	if(cPlatform::FolderExists(sGameDir + _W("libs64"))) sNewLd += sGameDir8 + "libs64:";
	if(cPlatform::FolderExists(sGameDir + _W("libs")))   sNewLd += sGameDir8 + "libs:";
	const char* pOldLd = getenv("LD_LIBRARY_PATH");
	if(pOldLd && pOldLd[0]) sNewLd += pOldLd;

	pid_t pid = fork();
	if(pid < 0) { SetStatus(_W("Failed to fork process for Full Conversion"), true); return false; }
	if(pid == 0)
	{
		pid_t pid2 = fork();
		if(pid2 == 0)
		{
			setsid();
			if(chdir(sGameDir8.c_str()) != 0) _exit(127);
			if(!sNewLd.empty()) setenv("LD_LIBRARY_PATH", sNewLd.c_str(), 1);
			execl(sExePath8.c_str(), sExePath8.c_str(), asInitCfgRelPath.c_str(), (char*)NULL);
			_exit(127);
		}
		_exit(0);
	}
	waitpid(pid, NULL, 0);
#endif
	SetStatus(asStatusLabel, false, true);
	return true;
}

bool cProjectOverviewWindow::LaunchActiveFullConversion(bool abDevSkipMenu)
{
	if(mlSelectedStory < 0 || mlSelectedStory >= (int)mvStories.size()) return false;
	const cProjectStoryInfo& st = mvStories[mlSelectedStory];
	if(!st.mbIsFullConversion) return false;

	if(abDevSkipMenu)
		return BtnPlayStoryDev_Pressed(NULL, cGuiMessageData());

	tString sInitRel = cString::To8Char(st.msFolderName) + "/config/main_init.cfg";
	return LaunchAmnesiaWithInitCfg(sInitRel, _W("Launched Full Conversion '") + st.msDisplayName + _W("' with Main Menu (") + cString::To16Char(sInitRel) + _W(")"));
}

bool cProjectOverviewWindow::NewStoryCreate_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpNewStoryWin == NULL) return true;

	tString sFolder = SanitizeFileStem(cString::To8Char(mpTxtNewStoryFolder->GetText()));
	tWString sTitle = mpTxtNewStoryTitle->GetText();
	tWString sAuthor = mpTxtNewStoryAuthor->GetText();
	tString sRawFirstMap = cString::To8Char(mpTxtNewStoryFirstMap->GetText());
	tString sFirstExt = ToLowerAscii(cString::GetFileExt(sRawFirstMap));
	if(sFirstExt == "map" || sFirstExt == "hps")
		sRawFirstMap = cString::SetFileExt(sRawFirstMap, "");
	tString sFirstMapStem = SanitizeFileStem(sRawFirstMap);

	if(sFolder.empty())
	{
		SetStatus(_W("Please enter a valid folder name"), true);
		return true;
	}
	if(sTitle.empty()) sTitle = cString::To16Char(sFolder);
	if(sFirstMapStem.empty()) sFirstMapStem = "01_start";

	tWString sFolderW = cString::To16Char(sFolder);

	if(mbNewProjectIsFC)
	{
		if(ScaffoldFullConversion(sFolderW, sTitle, sAuthor, sFirstMapStem, NULL))
		{
			mbPendingCloseNewStory = true;
			SetStatus(_W("Created Full Conversion '") + sTitle + _W("' with configs, starter map & launchers!"), false, true);
		}
		return true;
	}

	tWString sStoryRoot = msCustomStoriesRoot + sFolderW + _W("/");
	if(cPlatform::FolderExists(sStoryRoot))
	{
		SetStatus(_W("Custom story folder '") + sFolderW + _W("' already exists!"), true);
		return true;
	}

	if(!CreateFolderRecursive(sStoryRoot))
	{
		SetStatus(_W("Failed to create folder '") + sStoryRoot + _W("'"), true);
		return true;
	}
	cPlatform::CreateFolder(sStoryRoot + _W("maps"));
	cPlatform::CreateFolder(sStoryRoot + _W("entities"));
	cPlatform::CreateFolder(sStoryRoot + _W("static_objects"));
	cPlatform::CreateFolder(sStoryRoot + _W("textures"));
	cPlatform::CreateFolder(sStoryRoot + _W("sounds"));
	cPlatform::CreateFolder(sStoryRoot + _W("music"));
	cPlatform::CreateFolder(sStoryRoot + _W("particles"));

	tWString sFirstMapFile = cString::To16Char(sFirstMapStem + ".map");
	WriteStarterMapFile(sStoryRoot + _W("maps/") + sFirstMapFile, "PlayerStartArea_1");
	WriteStarterHpsFile(sStoryRoot + _W("maps/") + cString::To16Char(sFirstMapStem + ".hps"), sFirstMapStem + ".map");

	cProjectStoryInfo info;
	info.msFolderName = sFolderW;
	info.msRootDir = sStoryRoot;
	info.msDisplayName = sTitle;
	info.msAuthor = sAuthor;
	info.msMapsFolder = _W("maps/");
	info.msStartMap = sFirstMapFile;
	info.msStartPos = _W("PlayerStartArea_1");
	info.msImgFile = _W("");
	info.msDescription = _W("A custom story created with HPL2 Toolhub.");
	info.mbHasConfig = true;

	WriteStoryConfig(info);
	WriteExtraLangDescription(sStoryRoot, info.msDescription);

	mbPendingCloseNewStory = true;
	ScanCustomStories();
	SelectStoryByFolder(sFolderW);
	SetStatus(_W("Created Custom Story '") + sTitle + _W("' with ") + sFirstMapFile + _W(" + .hps!"), false, true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, NewStoryCreate_Pressed);

bool cProjectOverviewWindow::NewStoryCancel_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	mbPendingCloseNewStory = true;
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, NewStoryCancel_Pressed);

bool cProjectOverviewWindow::NewStoryWindow_Close(iWidget* apWidget, const cGuiMessageData& aData)
{
	mbPendingCloseNewStory = true;
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, NewStoryWindow_Close);

//--------------------------------------------------------------------
// Deep Story Health Validator & Release .zip Packager
//--------------------------------------------------------------------

void cProjectOverviewWindow::RunDeepStoryValidation()
{
	mvHealthIssues.clear();
	if(mpLstHealthIssues) mpLstHealthIssues->ClearItems();

	if(mlSelectedStory < 0 || mlSelectedStory >= (int)mvStories.size())
	{
		SetStatus(_W("Select a Custom Story first"), true);
		return;
	}

	const cProjectStoryInfo& st = mvStories[mlSelectedStory];
	tWString sLangPath = st.mbIsFullConversion
		? (cString::AddSlashAtEndW(st.msLangDir) + _W("english.lang"))
		: (cString::AddSlashAtEndW(st.msRootDir) + (st.msExtraLangPrefix.empty() ? _W("extra_") : st.msExtraLangPrefix) + _W("english.lang"));

	// 1. Collect all .lang entries
	std::set<tString> setLangEntries;
	if(!cPlatform::FileExists(sLangPath))
	{
		cProjectHealthIssue iss;
		iss.msSummary = _W("[WARN] Missing ") + cString::GetFileNameW(sLangPath);
		iss.msTargetFile = sLangPath;
		iss.mbIsError = false;
		mvHealthIssues.push_back(iss);
	}
	else
	{
		TiXmlDocument docLang;
		FILE* fp = cPlatform::OpenFile(sLangPath, _W("rb"));
		if(fp)
		{
			if(docLang.LoadFile(fp))
			{
				TiXmlElement* pRoot = docLang.FirstChildElement("LANGUAGE");
				if(pRoot)
				{
					for(TiXmlElement* pCat = pRoot->FirstChildElement("CATEGORY"); pCat; pCat = pCat->NextSiblingElement("CATEGORY"))
					{
						for(TiXmlElement* pEnt = pCat->FirstChildElement("Entry"); pEnt; pEnt = pEnt->NextSiblingElement("Entry"))
						{
							const char* szN = pEnt->Attribute("Name");
							if(szN && szN[0]) setLangEntries.insert(szN);
						}
					}
				}
			}
			fclose(fp);
		}
	}

	// 2. Audit every map & matching .hps in the story
	for(size_t m = 0; m < mvMaps.size(); ++m)
	{
		const cProjectMapEntry& mp = mvMaps[m];
		tWString sMapLabel = mp.msFileName;

		TiXmlDocument docMap;
		FILE* fp = cPlatform::OpenFile(mp.msFullPath, _W("rb"));
		if(!fp) continue;
		bool bOk = docMap.LoadFile(fp);
		fclose(fp);
		if(!bOk)
		{
			cProjectHealthIssue iss;
			iss.msSummary = _W("[ERR] ") + sMapLabel + _W(": Invalid XML");
			iss.msTargetFile = mp.msFullPath;
			iss.mbIsError = true;
			mvHealthIssues.push_back(iss);
			continue;
		}

		std::set<tString> setAllNames;
		std::set<tString> setLightNames;
		std::set<tString> setDupReported;
		std::vector<std::pair<tString, tString> > vLampLinks; // (lampName, connectedLight)
		std::vector<std::pair<tString, tString> > vLangRefs;  // (entName, expectedEntry)
		int lStartAreaCount = 0;

		TiXmlElement* pRoot = docMap.FirstChildElement("Level");
		TiXmlElement* pMapData = pRoot ? pRoot->FirstChildElement("MapData") : NULL;
		TiXmlElement* pMapContents = pMapData ? pMapData->FirstChildElement("MapContents") : NULL;

		auto RegisterName = [&](const char* szName)
		{
			if(!szName || !szName[0]) return;
			tString sN(szName);
			if(setAllNames.count(sN) > 0 && setDupReported.count(sN) == 0)
			{
				setDupReported.insert(sN);
				cProjectHealthIssue iss;
				iss.msSummary = _W("[ERR] ") + sMapLabel + _W(": Duplicate name '") + cString::To16Char(sN) + _W("'");
				iss.msTargetFile = mp.msFullPath;
				iss.msFocusEntity = sN;
				iss.mbIsError = true;
				mvHealthIssues.push_back(iss);
			}
			setAllNames.insert(sN);
		};

		if(pMapContents)
		{
			// HPL2 stores Entities, Areas, PointLights, SpotLights, BoxLights, Sounds, Billboards,
			// ParticleSystems, and FogAreas directly under <MapContents><Entities>!
			if(TiXmlElement* pEnts = pMapContents->FirstChildElement("Entities"))
			{
				for(TiXmlElement* pChild = pEnts->FirstChildElement(); pChild; pChild = pChild->NextSiblingElement())
				{
					tString sTag = pChild->Value() ? pChild->Value() : "";
					const char* szN = pChild->Attribute("Name");
					RegisterName(szN);
					tString sObjName = szN ? szN : "";

					if(sTag == "PointLight" || sTag == "SpotLight" || sTag == "BoxLight")
					{
						if(!sObjName.empty()) setLightNames.insert(sObjName);
					}
					else if(sTag == "Area")
					{
						const char* szAT = pChild->Attribute("AreaType");
						if(!szAT) szAT = pChild->Attribute("Type");
						if(szAT && strcmp(szAT, "PlayerStart") == 0)
							++lStartAreaCount;
					}
					else if(sTag == "Entity")
					{
						TiXmlElement* pVars = pChild->FirstChildElement("UserVariables");
						if(pVars)
						{
							for(TiXmlElement* pV = pVars->FirstChildElement("Var"); pV; pV = pV->NextSiblingElement("Var"))
							{
								const char* szVN = pV->Attribute("Name");
								const char* szVV = pV->Attribute("Value");
								if(!szVN || !szVV || !szVV[0]) continue;
								tString sVN(szVN), sVV(szVV);
								if(sVN == "ConnectedLight")
									vLampLinks.push_back(std::make_pair(sObjName, sVV));
								else if(sVN == "NoteText")
									vLangRefs.push_back(std::make_pair(sObjName, "Note_" + sVV + "_Name"));
								else if(sVN == "LockedTextEntry")
									vLangRefs.push_back(std::make_pair(sObjName, sVV));
							}
						}
					}
				}
			}

			// Also register StaticObjects and Primitives so script refs / duplicates are accurate
			if(TiXmlElement* pStatics = pMapContents->FirstChildElement("StaticObjects"))
			{
				for(TiXmlElement* pS = pStatics->FirstChildElement(); pS; pS = pS->NextSiblingElement())
					RegisterName(pS->Attribute("Name"));
			}
			if(TiXmlElement* pPrims = pMapContents->FirstChildElement("Primitives"))
			{
				for(TiXmlElement* pP = pPrims->FirstChildElement(); pP; pP = pP->NextSiblingElement())
					RegisterName(pP->Attribute("Name"));
			}
		}

		if(lStartAreaCount == 0)
		{
			cProjectHealthIssue iss;
			iss.msSummary = _W("[ERR] ") + sMapLabel + _W(": No PlayerStart area!");
			iss.msTargetFile = mp.msFullPath;
			iss.mbIsError = true;
			mvHealthIssues.push_back(iss);
		}

		// Verify lamp ConnectedLight targets
		for(size_t i = 0; i < vLampLinks.size(); ++i)
		{
			if(setLightNames.count(vLampLinks[i].second) == 0)
			{
				cProjectHealthIssue iss;
				iss.msSummary = _W("[WARN] ") + sMapLabel + _W(": Lamp '") + cString::To16Char(vLampLinks[i].first)
							  + _W("' missing light '") + cString::To16Char(vLampLinks[i].second) + _W("'");
				iss.msTargetFile = mp.msFullPath;
				iss.msFocusEntity = vLampLinks[i].first;
				iss.mbIsError = false;
				mvHealthIssues.push_back(iss);
			}
		}

		// Verify Note / LevelDoor .lang references
		if(cPlatform::FileExists(sLangPath))
		{
			for(size_t i = 0; i < vLangRefs.size(); ++i)
			{
				if(setLangEntries.count(vLangRefs[i].second) == 0)
				{
					cProjectHealthIssue iss;
					iss.msSummary = _W("[LANG] ") + sMapLabel + _W(": '") + cString::To16Char(vLangRefs[i].first)
								  + _W("' missing entry '") + cString::To16Char(vLangRefs[i].second) + _W("'");
					iss.msTargetFile = sLangPath;
					iss.mbIsError = false;
					mvHealthIssues.push_back(iss);
				}
			}
		}

		// Cross-check common .hps entity/area names against the map
		if(mp.mbHasHps)
		{
			FILE* fpHps = cPlatform::OpenFile(mp.msHpsPath, _W("rb"));
			if(fpHps)
			{
				fseek(fpHps, 0, SEEK_END);
				long lSz = ftell(fpHps);
				fseek(fpHps, 0, SEEK_SET);
				tString sCode;
				if(lSz > 0 && lSz < 2 * 1024 * 1024)
				{
					sCode.resize((size_t)lSz);
					size_t lRead = fread(&sCode[0], 1, (size_t)lSz, fpHps);
					sCode.resize(lRead);
				}
				fclose(fpHps);

				// Strip // line comments and /* ... */ block comments (including Toolhub node metadata)
				tString sClean;
				sClean.reserve(sCode.size());
				bool bInStr = false, bInLineCmt = false, bInBlkCmt = false;
				for(size_t ci = 0; ci < sCode.size(); ++ci)
				{
					char c = sCode[ci];
					char nxt = (ci + 1 < sCode.size()) ? sCode[ci + 1] : '\0';
					if(bInLineCmt)
					{
						if(c == '\n') { bInLineCmt = false; sClean.push_back(c); }
					}
					else if(bInBlkCmt)
					{
						if(c == '*' && nxt == '/') { bInBlkCmt = false; ++ci; }
					}
					else if(bInStr)
					{
						sClean.push_back(c);
						if(c == '\\' && ci + 1 < sCode.size()) { sClean.push_back(nxt); ++ci; }
						else if(c == '"') bInStr = false;
					}
					else
					{
						if(c == '/' && nxt == '/') { bInLineCmt = true; ++ci; }
						else if(c == '/' && nxt == '*') { bInBlkCmt = true; ++ci; }
						else
						{
							if(c == '"') bInStr = true;
							sClean.push_back(c);
						}
					}
				}
				sCode.swap(sClean);

				static const char* kFirstArgFuncs[] = {
					"SetEntityActive(", "SetSwingDoorLocked(", "SetLevelDoorLocked(",
					"SetLampLit(", "FadeLightTo(", "SetLightVisible(", "SetMoveObjectState(",
					"SetEntityPlayerInteractCallback(", "SetEntityCallbackFunc("
				};
				std::set<tString> setWarnedHps;
				for(int f = 0; f < 9; ++f)
				{
					tString sFn(kFirstArgFuncs[f]);
					size_t pos = 0;
					while((pos = sCode.find(sFn, pos)) != tString::npos)
					{
						pos += sFn.size();
						while(pos < sCode.size() && (sCode[pos] == ' ' || sCode[pos] == '\t')) ++pos;
						if(pos < sCode.size() && sCode[pos] == '"')
						{
							size_t endQ = sCode.find('"', pos + 1);
							if(endQ != tString::npos)
							{
								tString sRef = sCode.substr(pos + 1, endQ - pos - 1);
								if(!sRef.empty() && sRef != "Player" && sRef.find('*') == tString::npos &&
								   setAllNames.count(sRef) == 0 && setWarnedHps.count(sRef) == 0)
								{
									setWarnedHps.insert(sRef);
									cProjectHealthIssue iss;
									iss.msSummary = _W("[HPS] ") + sMapLabel + _W(": Script ref '") + cString::To16Char(sRef) + _W("' not in map");
									iss.msTargetFile = mp.msHpsPath;
									iss.mbIsError = false;
									mvHealthIssues.push_back(iss);
								}
							}
						}
					}
				}
			}
		}
	}

	// Check for any unbundled AMFP / External Pack assets referenced by maps in this story
	if(mpEditor && mpEditor->GetEngine())
	{
		int lUnbundled = cEditorAssetPacks::Get().CountUnbundledExternalAssetsInStory(mpEditor->GetEngine(), st.msRootDir);
		if(lUnbundled > 0)
		{
			cProjectHealthIssue iss;
			iss.msSummary = _W("[AMFP] ") + cString::ToStringW(lUnbundled)
						  + _W(" external asset ref(s) not bundled yet - click 'Bundle AMFP' before sharing!");
			iss.mbIsError = false;
			mvHealthIssues.push_back(iss);
		}
	}

	// Update UI
	if(mvHealthIssues.empty())
	{
		if(mpLstHealthIssues)
		{
			mpLstHealthIssues->SetVisible(false);
			mpLstHealthIssues->SetEnabled(false);
		}
		mpLblHealthBody->SetText(_W("ALL CLEAR! Scanned ") + cString::ToStringW((int)mvMaps.size())
								 + _W(" map(s), scripts, lamp lights & .lang entries - 0 issues found!"));
		SetStatus(_W("Deep Story Health Check passed with 0 issues!"), false, true);
	}
	else
	{
		int lErrs = 0;
		for(size_t i = 0; i < mvHealthIssues.size(); ++i)
		{
			if(mvHealthIssues[i].mbIsError) ++lErrs;
			if(mpLstHealthIssues) mpLstHealthIssues->AddItem(mvHealthIssues[i].msSummary);
		}
		if(mpLstHealthIssues)
		{
			mpLstHealthIssues->SetVisible(true);
			mpLstHealthIssues->SetEnabled(true);
		}
		mpLblHealthBody->SetText(_W("Found ") + cString::ToStringW((int)mvHealthIssues.size()) + _W(" issue(s) (")
								 + cString::ToStringW(lErrs) + _W(" error). Double-click below to jump:"));
		SetStatus(_W("Deep Scan found ") + cString::ToStringW((int)mvHealthIssues.size()) + _W(" issue(s) - double-click any item to inspect"), lErrs > 0);
	}

	UpdateLayout();
}

bool cProjectOverviewWindow::ExportStoryToZip(const cProjectStoryInfo& aStory, const tWString& asZipOutPath,
											  int& alOutFileCount, unsigned long long& alOutBytes)
{
	alOutFileCount = 0;
	alOutBytes = 0;

	std::vector<sZipFileItem> vFiles;
	tString sRootPrefix = cString::S16BitToUTF8(aStory.msFolderName) + "/";
	CollectStoryFilesForZip(aStory.msRootDir, sRootPrefix, vFiles, 0);
	if(aStory.mbIsFullConversion && mpEditor)
	{
		tWString sGameDir = cString::AddSlashAtEndW(cString::ReplaceCharToW(mpEditor->GetWorkingDir(), _W("\\"), _W("/")));
		tWString sBatName = _W("Launch_") + aStory.msFolderName + _W(".bat");
		tWString sShName  = _W("launch_") + aStory.msFolderName + _W(".sh");
		if(cPlatform::FileExists(sGameDir + sBatName))
		{
			sZipFileItem it;
			it.msDiskPath = sGameDir + sBatName;
			it.msZipPath  = cString::S16BitToUTF8(sBatName);
			vFiles.push_back(it);
		}
		if(cPlatform::FileExists(sGameDir + sShName))
		{
			sZipFileItem it;
			it.msDiskPath = sGameDir + sShName;
			it.msZipPath  = cString::S16BitToUTF8(sShName);
			vFiles.push_back(it);
		}
	}
	if(vFiles.empty() || vFiles.size() > 65535) return false;

	FILE* fpOut = cPlatform::OpenFile(asZipOutPath, _W("wb"));
	if(fpOut == NULL) return false;

	struct sCentralRec
	{
		tString msName;
		uint32_t mlCrc;
		uint32_t mlSize;
		uint32_t mlLocalOffset;
	};
	std::vector<sCentralRec> vCentral;
	vCentral.reserve(vFiles.size());

	for(size_t i = 0; i < vFiles.size(); ++i)
	{
		FILE* fpIn = cPlatform::OpenFile(vFiles[i].msDiskPath, _W("rb"));
		if(fpIn == NULL) continue;
		fseek(fpIn, 0, SEEK_END);
		long lLen = ftell(fpIn);
		fseek(fpIn, 0, SEEK_SET);
		if(lLen < 0) { fclose(fpIn); continue; }

		std::vector<unsigned char> vBuf((size_t)lLen);
		if(lLen > 0)
		{
			size_t lRead = fread(&vBuf[0], 1, (size_t)lLen, fpIn);
			vBuf.resize(lRead);
		}
		fclose(fpIn);

		uint32_t lCrc = ComputeCRC32(vBuf.empty() ? NULL : &vBuf[0], vBuf.size());
		uint32_t lSize = (uint32_t)vBuf.size();
		uint32_t lOff = (uint32_t)ftell(fpOut);
		uint16_t lNameLen = (uint16_t)vFiles[i].msZipPath.size();

		// Local File Header (STORE method = 0, UTF-8 filename flag 0x0800)
		WriteLE32(fpOut, 0x04034b50u);
		WriteLE16(fpOut, 20);      // Version needed
		WriteLE16(fpOut, 0x0800);  // General Purpose Bit 11: UTF-8 filenames
		WriteLE16(fpOut, 0);       // Compression: STORE
		WriteLE16(fpOut, 0);       // Mod time
		WriteLE16(fpOut, 0x5421);  // Mod date
		WriteLE32(fpOut, lCrc);
		WriteLE32(fpOut, lSize);
		WriteLE32(fpOut, lSize);
		WriteLE16(fpOut, lNameLen);
		WriteLE16(fpOut, 0);       // Extra len
		fwrite(vFiles[i].msZipPath.data(), 1, lNameLen, fpOut);
		if(lSize > 0)
			fwrite(&vBuf[0], 1, lSize, fpOut);

		sCentralRec rec;
		rec.msName = vFiles[i].msZipPath;
		rec.mlCrc = lCrc;
		rec.mlSize = lSize;
		rec.mlLocalOffset = lOff;
		vCentral.push_back(rec);
		++alOutFileCount;
	}

	// Central Directory
	uint32_t lCentralStart = (uint32_t)ftell(fpOut);
	for(size_t i = 0; i < vCentral.size(); ++i)
	{
		const sCentralRec& r = vCentral[i];
		uint16_t lNameLen = (uint16_t)r.msName.size();
		WriteLE32(fpOut, 0x02014b50u);
		WriteLE16(fpOut, 20);
		WriteLE16(fpOut, 20);
		WriteLE16(fpOut, 0x0800);  // UTF-8 filename flag
		WriteLE16(fpOut, 0);
		WriteLE16(fpOut, 0);
		WriteLE16(fpOut, 0x5421);
		WriteLE32(fpOut, r.mlCrc);
		WriteLE32(fpOut, r.mlSize);
		WriteLE32(fpOut, r.mlSize);
		WriteLE16(fpOut, lNameLen);
		WriteLE16(fpOut, 0);
		WriteLE16(fpOut, 0);
		WriteLE16(fpOut, 0);
		WriteLE16(fpOut, 0);
		WriteLE32(fpOut, 0);
		WriteLE32(fpOut, r.mlLocalOffset);
		fwrite(r.msName.data(), 1, lNameLen, fpOut);
	}
	uint32_t lCentralSize = (uint32_t)ftell(fpOut) - lCentralStart;

	// End of Central Directory
	WriteLE32(fpOut, 0x06054b50u);
	WriteLE16(fpOut, 0);
	WriteLE16(fpOut, 0);
	WriteLE16(fpOut, (uint16_t)vCentral.size());
	WriteLE16(fpOut, (uint16_t)vCentral.size());
	WriteLE32(fpOut, lCentralSize);
	WriteLE32(fpOut, lCentralStart);
	WriteLE16(fpOut, 0);

	bool bWriteOk = (ferror(fpOut) == 0);
	alOutBytes = (unsigned long long)ftell(fpOut);
	fclose(fpOut);
	if(!bWriteOk || alOutFileCount == 0)
	{
		cPlatform::RemoveFile(asZipOutPath);
		return false;
	}
	return true;
}

bool cProjectOverviewWindow::BtnExportZip_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mlSelectedStory < 0 || mlSelectedStory >= (int)mvStories.size())
	{
		SetStatus(_W("Select a Custom Story to export"), true);
		return true;
	}

	const cProjectStoryInfo& st = mvStories[mlSelectedStory];
	tWString sGameDir = cString::AddSlashAtEndW(cString::ReplaceCharToW(mpEditor->GetWorkingDir(), _W("\\"), _W("/")));
	tWString sZipPath = st.mbIsFullConversion
		? (sGameDir + st.msFolderName + _W("_FC_release.zip"))
		: (msCustomStoriesRoot + st.msFolderName + _W("_release.zip"));
	int lCount = 0;
	unsigned long long lBytes = 0;
	if(ExportStoryToZip(st, sZipPath, lCount, lBytes))
	{
		char szBuf[224];
		double dMB = (double)lBytes / (1024.0 * 1024.0);
		tString sRelDest = st.mbIsFullConversion
			? (cString::To8Char(st.msFolderName) + "_FC_release.zip")
			: ("custom_stories/" + cString::To8Char(st.msFolderName) + "_release.zip");
		if(dMB >= 1.0)
			snprintf(szBuf, sizeof(szBuf), "Exported %d files (%.2f MB) -> %s", lCount, dMB, sRelDest.c_str());
		else
			snprintf(szBuf, sizeof(szBuf), "Exported %d files (%llu KB) -> %s",
					 lCount, (unsigned long long)cMath::Max(1, (int)((lBytes + 1023) / 1024)), sRelDest.c_str());
		SetStatus(cString::To16Char(szBuf), false, true);
	}
	else
	{
		SetStatus(_W("Failed to export story .zip archive"), true);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, BtnExportZip_Pressed);

bool cProjectOverviewWindow::BtnBundlePacks_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mlSelectedStory < 0 || mlSelectedStory >= (int)mvStories.size())
	{
		SetStatus(_W("Select a Custom Story first"), true);
		return true;
	}
	if(!cEditorAssetPacks::Get().HasAnyActiveExternalPack())
	{
		SetStatus(_W("No AMFP or Extra Asset Pack enabled - configure in Settings -> Asset Packs"), true);
		return true;
	}

	const cProjectStoryInfo& st = mvStories[mlSelectedStory];
	sAssetBundleReport report;
	if(cEditorAssetPacks::Get().BundleExternalAssetsForStory(mpEditor->GetEngine(), st.msRootDir, report))
	{
		ScanStoryAssets();
		PopulateAssetList();
		UpdateStoryHealth();
		SetStatus(report.msSummary, false, true);
	}
	else
	{
		SetStatus(report.msSummary.empty() ? _W("Failed to bundle external assets") : report.msSummary, true);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, BtnBundlePacks_Pressed);

bool cProjectOverviewWindow::BtnDeepValidate_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	RunDeepStoryValidation();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, BtnDeepValidate_Pressed);

bool cProjectOverviewWindow::HealthIssueList_DoubleClick(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpLstHealthIssues == NULL || mpEditor->GetToolhubHost() == NULL) return true;
	int lSel = mpLstHealthIssues->GetSelectedItem();
	if(lSel < 0 || lSel >= (int)mvHealthIssues.size()) return true;

	const cProjectHealthIssue& iss = mvHealthIssues[lSel];
	if(!iss.msTargetFile.empty() && cPlatform::FileExists(iss.msTargetFile))
		mpEditor->GetToolhubHost()->OpenFileInToolhub(iss.msTargetFile);
	if(!iss.msFocusEntity.empty())
		mpEditor->GetToolhubHost()->FocusEntityInLevelEditor(iss.msFocusEntity);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cProjectOverviewWindow, HealthIssueList_DoubleClick);
