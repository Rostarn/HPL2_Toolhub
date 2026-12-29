/*
 * Copyright © 2009-2020 Frictional Games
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

#include "ToolhubApp.h"
#include "ToolhubTheme.h"
#include "../common/EditorWorld.h"
#include "../common/EditorSelection.h"
#include "../common/EditorWindowViewport.h"
#include "ToolhubSettingsWindow.h"
#include "ScriptEditor.h"
#include "ScriptEditorWindow.h"
#include "ProjectEditor.h"
#include "ProjectOverviewWindow.h"
#include "LangEditor.h"
#include "LangEditorWindow.h"

#include <algorithm>

#include "../leveleditor/LevelEditor.h"
#include "../modeleditor/ModelEditor.h"
#include "../materialeditor/MaterialEditor.h"
#include "../particleeditor/ParticleEditor.h"

#include "../common/DirectoryHandler.h"
#include "../common/EditorHelper.h"
#include "../common/EditorAssetPacks.h"
#include "../common/EditorKeybindings.h"
#include "../common/EditorWindowMaterialEditor.h"

#include "../../LuxBasePersonal.h"

#ifdef WIN32
#include <windows.h>
#include <direct.h>
#ifdef LoadBitmap
#undef LoadBitmap
#endif
#else
#include <unistd.h>
#include <limits.h>
#endif

#define HPL2_TOOLHUB_VERSION "1.5.2"
#define HPL2_TOOLHUB_BUILD_DATE __DATE__ " " __TIME__

static const float kfCompactTabWidth = 126.0f;

static const int glNumUiScales = 3;
static const float gfUiScales[glNumUiScales] = { 1.0f, 1.25f, 1.5f };
static const tWString gsUiScaleLabels[glNumUiScales] = { _W("1x"), _W("1.25x"), _W("1.5x") };

const float cToolhubApp::kfTabBarHeight = 34.0f;

static const tWString gsTabLabels[eToolhubTab_LastEnum] = {
	_W("Level Editor"),
	_W("Model Editor"),
	_W("Material Editor"),
	_W("Particle Editor"),
	_W("Script Editor"),
	_W("Lang Editor"),
	_W("Project")
};

static const tWString gsTabLabelsCompact[eToolhubTab_LastEnum] = {
	_W("Level"),
	_W("Model"),
	_W("Material"),
	_W("Particle"),
	_W("Script"),
	_W("Lang"),
	_W("Project")
};

static const char* gsTabNames[eToolhubTab_LastEnum] = {
	"LevelEditor",
	"ModelEditor",
	"MaterialEditor",
	"ParticleEditor",
	"ScriptEditor",
	"LangEditor",
	"ProjectOverview"
};

//--------------------------------------------------------------------

cToolhubApp::cToolhubApp() : iUpdateable("HPL2_Toolhub")
{
	mpEngine = NULL;
	mpConfig = NULL;

	mlScreenWidth = 1600;
	mlScreenHeight = 900;
	mbFullscreen = false;
	mlTexQuality = 0;
	mbCliSizeOverride = false;
	mfUiScale = 1.0f;
	mfPendingUiScale = -1.0f;
	mbCliScaleOverride = false;
	mbUpdatingScaleCombo = false;

	mInitialTab = eToolhubTab_Level;
	mActiveTab = eToolhubTab_LastEnum;
	mPendingTab = eToolhubTab_LastEnum;
	mpActiveEditor = NULL;
	mbExitDialogOpen = false;

	mlThemeIndex = (int)eToolhubTheme_ObsidianDark;
	mlPendingThemeIndex = -1;
	mbForceReapplyTheme = false;
	msScriptFontFile = "code_mono.fnt";
	mfScriptFontSize = 14.0f;
	mlScriptTabSize = 4;
	mbScriptShowLineNumbers = true;
	mbScriptAutoSyncMap = true;
	mlMaxFPS = 60;
	mbVsync = true;
	mlDevModeWidth = 1280;
	mlDevModeHeight = 720;
	mpSettingsWindow = NULL;
	mbPendingCloseSettings = false;
	mfTabGlowTime = 0.0f;

	for(int i=0; i<eToolhubTab_LastEnum; ++i)
	{
		mvEditors[i] = NULL;
		mvTabWasDirty[i] = false;
		mvTabSaveFlash[i] = 0.0f;
	}
}

//--------------------------------------------------------------------

cToolhubApp::~cToolhubApp()
{
	CloseSettingsWindowNow();
	SaveConfig();
	if(mpConfig)
	{
		hplDelete(mpConfig);
		mpConfig = NULL;
	}

	for(int i=0; i<eToolhubTab_LastEnum; ++i)
	{
		if(mvEditors[i])
		{
			cEditorHelper::mpEditor = mvEditors[i];
			hplDelete(mvEditors[i]);
			mvEditors[i] = NULL;
		}
	}

	cEditorHelper::mpEditor = NULL;

	if(mpEngine)
	{
		DestroyHPLEngine(mpEngine);
		mpEngine = NULL;
	}
}

//--------------------------------------------------------------------

void cToolhubApp::ParseCommandLine(const tString& asCommandLine)
{
	if(asCommandLine.empty())
		return;

	// Tokenize respecting double quotes
	tStringVec vArgs;
	tString sCur;
	bool bInQuotes = false;
	for(size_t i=0; i<asCommandLine.size(); ++i)
	{
		char c = asCommandLine[i];
		if(c == '"')
		{
			bInQuotes = !bInQuotes;
		}
		else if(c == ' ' && !bInQuotes)
		{
			if(!sCur.empty())
			{
				vArgs.push_back(sCur);
				sCur.clear();
			}
		}
		else
		{
			sCur.push_back(c);
		}
	}
	if(!sCur.empty())
		vArgs.push_back(sCur);

	for(size_t i=0; i<vArgs.size(); ++i)
	{
		const tString& sArg = vArgs[i];
		if(sArg.find("--gamedir=") == 0)
		{
			msGameDir = sArg.substr(10);
		}
		else if((sArg == "--gamedir" || sArg == "-gamedir") && i + 1 < vArgs.size())
		{
			msGameDir = vArgs[++i];
		}
		else if(sArg.find("--width=") == 0)
		{
			mlScreenWidth = cString::ToInt(sArg.substr(8).c_str(), mlScreenWidth);
			mbCliSizeOverride = true;
		}
		else if(sArg.find("--height=") == 0)
		{
			mlScreenHeight = cString::ToInt(sArg.substr(9).c_str(), mlScreenHeight);
			mbCliSizeOverride = true;
		}
		else if(sArg.find("--scale=") == 0)
		{
			float fParsed = cString::ToFloat(sArg.substr(8).c_str(), 1.0f);
			mfUiScale = gfUiScales[GetUiScaleIndex(fParsed)];
			mbCliScaleOverride = true;
		}
		else if(sArg == "--tab=level" || sArg == "--level")
		{
			mInitialTab = eToolhubTab_Level;
		}
		else if(sArg == "--tab=model" || sArg == "--model")
		{
			mInitialTab = eToolhubTab_Model;
		}
		else if(sArg == "--tab=material" || sArg == "--material")
		{
			mInitialTab = eToolhubTab_Material;
		}
		else if(sArg == "--tab=particle" || sArg == "--particle")
		{
			mInitialTab = eToolhubTab_Particle;
		}
		else if(sArg == "--tab=script" || sArg == "--script")
		{
			mInitialTab = eToolhubTab_Script;
		}
		else if(sArg == "--tab=project" || sArg == "--project")
		{
			mInitialTab = eToolhubTab_Project;
		}
		else if(sArg == "--tab=lang" || sArg == "--lang")
		{
			mInitialTab = eToolhubTab_Lang;
		}
		else if(!sArg.empty() && sArg[0] != '-')
		{
			msInitialFile = sArg;
			tString sExt = cString::ToLowerCase(cString::GetFileExt(sArg));
			if(sExt == "map") mInitialTab = eToolhubTab_Level;
			else if(sExt == "ent") mInitialTab = eToolhubTab_Model;
			else if(sExt == "mat") mInitialTab = eToolhubTab_Material;
			else if(sExt == "ps") mInitialTab = eToolhubTab_Particle;
			else if(sExt == "hps") mInitialTab = eToolhubTab_Script;
			else if(sExt == "lang") mInitialTab = eToolhubTab_Lang;
		}
	}
}

//--------------------------------------------------------------------

void cToolhubApp::LoadConfig()
{
	tWString sPersonalDir = cPlatform::GetSystemSpecialPath(eSystemPath_Personal);
	sPersonalDir = cString::AddSlashAtEndW(cString::ReplaceCharToW(sPersonalDir, _W("\\"), _W("/")));

	tWStringVec vDirs;
#ifdef USERDIR_RESOURCES
	SetupBaseDirs(vDirs, _W("HPL2"), _W(""), true);
#else
	SetupBaseDirs(vDirs);
#endif
	CreateBaseDirs(vDirs, sPersonalDir);

	msHomeDir = sPersonalDir + PERSONAL_RELATIVEROOT + _W("HPL2/");
	msThemesDir = msHomeDir + _W("ToolhubThemes/");
	cToolhubTheme::LoadUserThemesFromDir(msThemesDir);
#ifdef USERDIR_RESOURCES
	msUserResourceDir = sPersonalDir + PERSONAL_RELATIVEROOT + PERSONAL_RELATIVEGAME_PARENT + PERSONAL_RESOURCES;
	msUserResourceDir = cString::AddSlashAtEndW(msUserResourceDir);
#endif

	tWString sCfgPath = msHomeDir + _W("HPL2_Toolhub.cfg");
	mpConfig = hplNew(cConfigFile, (sCfgPath));
	mpConfig->Load();

	int lConfigVer = mpConfig->GetInt("UI", "ThemeVersion", 0);
	if(!mbCliSizeOverride)
	{
		mlScreenWidth = mpConfig->GetInt("Screen", "Width", 1600);
		mlScreenHeight = mpConfig->GetInt("Screen", "Height", 900);
		// Upgrade first-run 1280x800 default to spacious modern 1600x900 once
		if(lConfigVer < 2 && mlScreenWidth == 1280 && mlScreenHeight == 800)
		{
			mlScreenWidth = 1600;
			mlScreenHeight = 900;
		}
	}
	mbFullscreen = mpConfig->GetBool("Screen", "Fullscreen", false);
	mlTexQuality = mpConfig->GetInt("Screen", "TexQuality", 0);

	if(!mbCliScaleOverride)
	{
		float fSavedScale = mpConfig->GetFloat("UI", "Scale", 1.0f);
		mfUiScale = gfUiScales[GetUiScaleIndex(fSavedScale)];
	}

	mlThemeIndex = cToolhubTheme::FindThemeIndexById(mpConfig->GetString("UI", "Theme", "obsidian_dark"));
	for(int i = 0; i < eToolhubCustomSlot_LastEnum; ++i)
	{
		eToolhubCustomSlot slot = (eToolhubCustomSlot)i;
		cColor defCol = cToolhubTheme::GetCustomSlotColor(slot);
		cVector3f vSaved = mpConfig->GetVector3f("CustomTheme", cToolhubTheme::GetCustomSlotConfigKey(slot),
												 cVector3f(defCol.r, defCol.g, defCol.b));
		cToolhubTheme::SetCustomSlotColor(slot, cColor(vSaved.x, vSaved.y, vSaved.z, 1.0f));
	}
	msScriptFontFile = mpConfig->GetString("ScriptEditor", "Font", "code_mono.fnt");
	mfScriptFontSize = cMath::Clamp(mpConfig->GetFloat("ScriptEditor", "FontSize", 14.0f), 11.0f, 22.0f);
	mlScriptTabSize = (mpConfig->GetInt("ScriptEditor", "TabSize", 4) == 2) ? 2 : 4;
	mbScriptShowLineNumbers = mpConfig->GetBool("ScriptEditor", "ShowLineNumbers", true);
	mbScriptAutoSyncMap = mpConfig->GetBool("ScriptEditor", "AutoSyncMap", true);
	mlMaxFPS = mpConfig->GetInt("Performance", "MaxFPS", 60);
	if(mlMaxFPS < 0) mlMaxFPS = 0;
	mbVsync = mpConfig->GetBool("Performance", "VSync", true);
	mlDevModeWidth = cMath::Clamp(mpConfig->GetInt("DevMode", "Width", 1280), 640, 3840);
	mlDevModeHeight = cMath::Clamp(mpConfig->GetInt("DevMode", "Height", 720), 480, 2160);
	msLastCustomStory = mpConfig->GetStringW("Project", "LastCustomStory", _W(""));

	// Load Asset Packs (AMFP / Custom Pack) config
	cEditorAssetPacks& packs = cEditorAssetPacks::Get();
	tWString sSavedAmfp = mpConfig->GetStringW("AssetPacks", "AmfpPath", _W(""));
	bool bAmfpKeyPresent = (mpConfig->GetString("AssetPacks", "AmfpConfigured", "") == "true");
	bool bSavedAmfpEn = mpConfig->GetBool("AssetPacks", "AmfpEnabled", true);
	tWString sSavedCustomDir = mpConfig->GetStringW("AssetPacks", "CustomPackPath", _W(""));
	tWString sSavedCustomName = mpConfig->GetStringW("AssetPacks", "CustomPackName", _W("Pack"));
	bool bSavedCustomEn = mpConfig->GetBool("AssetPacks", "CustomPackEnabled", false);
	bool bHideIncompat = mpConfig->GetBool("AssetPacks", "HideIncompatibleEntities", true);

	packs.SetAmfpDir(sSavedAmfp);
	packs.SetAmfpEnabled(bSavedAmfpEn);
	packs.SetCustomPackDir(sSavedCustomDir);
	packs.SetCustomPackName(sSavedCustomName);
	packs.SetCustomPackEnabled(bSavedCustomEn);
	packs.SetHideIncompatibleEntities(bHideIncompat);

	// Auto-detect AMFP once on first run if not yet configured
	if(!bAmfpKeyPresent && sSavedAmfp.empty())
	{
		tWString sTddHint = msGameDir.empty() ? _W("") : cString::To16Char(msGameDir);
		tWString sAutoAmfp = cEditorAssetPacks::AutoDetectAmfpPath(sTddHint);
		if(!sAutoAmfp.empty())
		{
			packs.SetAmfpDir(sAutoAmfp);
			packs.SetAmfpEnabled(true);
		}
	}

	if(mlScreenWidth < 1024) mlScreenWidth = 1024;
	if(mlScreenHeight < 768) mlScreenHeight = 768;

	if(msGameDir.empty())
	{
		const char* pEnvDir = getenv("AMNESIA_GAMEDIR");
		if(pEnvDir && pEnvDir[0] != '\0')
			msGameDir = pEnvDir;
		else
			msGameDir = mpConfig->GetString("Directories", "GameDir", "");
	}

	cEditorKeybindings::Get().LoadFromConfig(mpConfig);

	SetLogFile(msHomeDir + _W("HPL2_Toolhub.log"));
}

//--------------------------------------------------------------------

void cToolhubApp::SaveConfig()
{
	if(mpConfig == NULL)
		return;

	mpConfig->SetInt("UI", "ThemeVersion", 2);
	mpConfig->SetFloat("UI", "Scale", mfUiScale);
	mpConfig->SetString("UI", "Theme", cToolhubTheme::GetThemePaletteByIndex(mlThemeIndex).msId);
	for(int i = 0; i < eToolhubCustomSlot_LastEnum; ++i)
	{
		eToolhubCustomSlot slot = (eToolhubCustomSlot)i;
		cColor c = cToolhubTheme::GetCustomSlotColor(slot);
		mpConfig->SetVector3f("CustomTheme", cToolhubTheme::GetCustomSlotConfigKey(slot), cVector3f(c.r, c.g, c.b));
	}
	mpConfig->SetString("ScriptEditor", "Font", msScriptFontFile);
	mpConfig->SetFloat("ScriptEditor", "FontSize", mfScriptFontSize);
	mpConfig->SetInt("ScriptEditor", "TabSize", mlScriptTabSize);
	mpConfig->SetBool("ScriptEditor", "ShowLineNumbers", mbScriptShowLineNumbers);
	mpConfig->SetBool("ScriptEditor", "AutoSyncMap", mbScriptAutoSyncMap);
	mpConfig->SetInt("Performance", "MaxFPS", mlMaxFPS);
	mpConfig->SetBool("Performance", "VSync", mbVsync);
	mpConfig->SetInt("DevMode", "Width", mlDevModeWidth);
	mpConfig->SetInt("DevMode", "Height", mlDevModeHeight);
	if(mvEditors[eToolhubTab_Project])
	{
		cProjectEditor* pProj = (cProjectEditor*)mvEditors[eToolhubTab_Project];
		if(pProj->GetProjectWindow())
			msLastCustomStory = pProj->GetProjectWindow()->GetActiveStoryFolder();
	}
	if(!msLastCustomStory.empty())
		mpConfig->SetString("Project", "LastCustomStory", cString::To8Char(msLastCustomStory));
	mpConfig->SetInt("Screen", "Width", mlScreenWidth);
	mpConfig->SetInt("Screen", "Height", mlScreenHeight);
	mpConfig->SetBool("Screen", "Fullscreen", mbFullscreen);
	mpConfig->SetInt("Screen", "TexQuality", mlTexQuality);
	if(!msGameDir.empty())
		mpConfig->SetString("Directories", "GameDir", msGameDir);

	// Save Asset Packs (AMFP / Custom Pack) config
	{
		cEditorAssetPacks& packs = cEditorAssetPacks::Get();
		mpConfig->SetString("AssetPacks", "AmfpConfigured", "true");
		mpConfig->SetString("AssetPacks", "AmfpPath", cString::To8Char(packs.GetAmfpDir()));
		mpConfig->SetBool("AssetPacks", "AmfpEnabled", packs.IsAmfpEnabled());
		mpConfig->SetString("AssetPacks", "CustomPackPath", cString::To8Char(packs.GetCustomPackDir()));
		mpConfig->SetString("AssetPacks", "CustomPackName", cString::To8Char(packs.GetCustomPackName()));
		mpConfig->SetBool("AssetPacks", "CustomPackEnabled", packs.IsCustomPackEnabled());
		mpConfig->SetBool("AssetPacks", "HideIncompatibleEntities", packs.GetHideIncompatibleEntities());
	}

	cEditorKeybindings::Get().SaveToConfig(mpConfig);

	mpConfig->Save();
}

//--------------------------------------------------------------------

void cToolhubApp::InitEngine()
{
	cEngineInitVars vars;
	vars.mGraphics.mvScreenSize.x = mlScreenWidth;
	vars.mGraphics.mvScreenSize.y = mlScreenHeight;
	vars.mGraphics.mbFullscreen = mbFullscreen;
	vars.mGraphics.mbResizable = true;
	vars.mGraphics.msWindowCaption = "HPL2 Toolhub v" HPL2_TOOLHUB_VERSION;

	iRenderer::SetShadowMapQuality(eShadowMapQuality_Medium);

	mpEngine = CreateHPLEngine(eHplAPI_OpenGL, eHplSetup_All, &vars);
	mpEngine->GetInput()->GetLowLevel()->LockInput(false);
	mpEngine->GetInput()->GetLowLevel()->RelativeMouse(false);

	mpEngine->GetResources()->GetMaterialManager()->SetTextureSizeDownScaleLevel(mlTexQuality);

#ifdef USERDIR_RESOURCES
	mpEngine->GetResources()->LoadResourceDirsFile("resources.cfg", msUserResourceDir);
#else
	mpEngine->GetResources()->LoadResourceDirsFile("resources.cfg");
#endif

	// Initialize TDD root + register any enabled external Asset Packs (AMFP / Custom) non-destructively!
	{
		tWString sTddWD = cPlatform::GetWorkingDir();
		cEditorAssetPacks& packs = cEditorAssetPacks::Get();
		packs.SetTddWorkingDir(sTddWD);
		if(packs.GetAmfpDir().empty() && packs.IsAmfpEnabled())
		{
			tWString sAuto = cEditorAssetPacks::AutoDetectAmfpPath(sTddWD);
			if(!sAuto.empty())
				packs.SetAmfpDir(sAuto);
		}
		packs.RegisterEnabledPackResources(mpEngine->GetResources());
	}

	// Register bundled HPL2_Toolhub assets (modern HiDPI Inter fonts & 64x64 studio icons)
	tString sBinDir;
#ifdef WIN32
	char sExePath[MAX_PATH];
	DWORD lLen = GetModuleFileNameA(NULL, sExePath, MAX_PATH);
	if(lLen > 0 && lLen < MAX_PATH)
	{
		sExePath[lLen] = '\0';
		tString sFull(sExePath);
		size_t lSep = sFull.find_last_of("/\\");
		if(lSep != tString::npos) sBinDir = sFull.substr(0, lSep + 1);
	}
#else
	char sExePath[PATH_MAX];
	ssize_t lLen = readlink("/proc/self/exe", sExePath, sizeof(sExePath) - 1);
	if(lLen > 0)
	{
		sExePath[lLen] = '\0';
		tString sFull(sExePath);
		size_t lSep = sFull.find_last_of("/\\");
		if(lSep != tString::npos) sBinDir = sFull.substr(0, lSep + 1);
	}
#endif
	if(!sBinDir.empty())
	{
		static const char* kAssetPrefixes[] = { "assets/", "../assets/", "../../assets/" };
		for(int i = 0; i < 3; ++i)
		{
			tWString sFontsDir = cString::To16Char(sBinDir + kAssetPrefixes[i] + "fonts");
			if(cPlatform::FolderExists(sFontsDir))
			{
				mpEngine->GetResources()->AddResourceDir(sFontsDir, false);
				Log("HPL2_Toolhub: Registered modern fonts dir '%ls'\n", sFontsDir.c_str());
				break;
			}
		}
		for(int i = 0; i < 3; ++i)
		{
			tWString sIconsDir = cString::To16Char(sBinDir + kAssetPrefixes[i] + "icons");
			if(cPlatform::FolderExists(sIconsDir))
			{
				mpEngine->GetResources()->AddResourceDir(sIconsDir, true);
				Log("HPL2_Toolhub: Registered HiDPI icons dir '%ls'\n", sIconsDir.c_str());
				break;
			}
		}
	}

	// Set official HPL2 Toolhub SDL2 window/taskbar icon (Linux & Windows)
	{
		tWString sIconFile = mpEngine->GetResources()->GetFileSearcher()->GetFilePath("hpl2_toolhub_64.png");
		if(sIconFile.empty())
			sIconFile = mpEngine->GetResources()->GetFileSearcher()->GetFilePath("hpl2_toolhub_icon.png");
		if(!sIconFile.empty())
		{
			cBitmap* pIconBmp = mpEngine->GetResources()->GetBitmapLoaderHandler()->LoadBitmap(sIconFile, 0);
			if(pIconBmp)
			{
				mpEngine->GetGraphics()->GetLowLevel()->SetWindowIcon(pIconBmp);
				hplDelete(pIconBmp);
			}
		}
	}

	mpEngine->SetLimitFPS(false);
	mpEngine->SetWaitIfAppOutOfFocus(true);
	ApplyPerformanceSettings();

	mpEngine->GetUpdater()->AddUpdate("Default", this);

	cInput* pInput = mpEngine->GetInput();
	pInput->CreateAction("ToolhubTab1")->AddKey(eKey_1);
	pInput->CreateAction("ToolhubTab2")->AddKey(eKey_2);
	pInput->CreateAction("ToolhubTab3")->AddKey(eKey_3);
	pInput->CreateAction("ToolhubTab4")->AddKey(eKey_4);
	pInput->CreateAction("ToolhubTab5")->AddKey(eKey_5);
	pInput->CreateAction("ToolhubTab6")->AddKey(eKey_6);
	pInput->CreateAction("ToolhubTab7")->AddKey(eKey_7);
}

//--------------------------------------------------------------------

bool cToolhubApp::Init(const tString& asCommandLine)
{
	ParseCommandLine(asCommandLine);
	LoadConfig();

	// If a game directory was provided (via --gamedir or config), switch to it
	if(!msGameDir.empty())
	{
#ifdef WIN32
		if(_chdir(msGameDir.c_str()) != 0)
#else
		if(chdir(msGameDir.c_str()) != 0)
#endif
		{
			Warning("HPL2_Toolhub: Failed to chdir to GameDir '%s'\n", msGameDir.c_str());
		}
	}
#ifdef WIN32
	else if(!cPlatform::FileExists(_W("resources.cfg")))
	{
		// When launched via a Desktop shortcut with a different working dir, switch to the exe's folder if resources.cfg lives there.
		char sExePath[MAX_PATH];
		DWORD lLen = GetModuleFileNameA(NULL, sExePath, MAX_PATH);
		if(lLen > 0 && lLen < MAX_PATH)
		{
			sExePath[lLen] = '\0';
			tString sDir(sExePath);
			size_t lSep = sDir.find_last_of("/\\");
			if(lSep != tString::npos)
			{
				sDir = sDir.substr(0, lSep);
				if(cPlatform::FileExists(cString::To16Char(sDir + "\\resources.cfg")))
					_chdir(sDir.c_str());
			}
		}
		if(!cPlatform::FileExists(_W("resources.cfg")))
		{
			MessageBoxW(NULL,
				L"Could not find 'resources.cfg' in this folder.\n\n"
				L"To install HPL2 Toolhub on Windows:\n"
				L"1. Copy HPL2_Toolhub.exe and the 'assets' folder directly into your\n"
				L"   Amnesia: The Dark Descent folder (next to Amnesia.exe and resources.cfg).\n"
				L"2. Double-click HPL2_Toolhub.exe to launch!\n\n"
				L"See HOW_TO_INSTALL.txt for details.",
				L"HPL2 Toolhub - Install Location",
				MB_OK | MB_ICONINFORMATION);
			return false;
		}
	}
#endif

	Log("=====================================================\n");
	Log("HPL2_Toolhub v%s (Build: %s)\n", HPL2_TOOLHUB_VERSION, HPL2_TOOLHUB_BUILD_DATE);
	Log("Working Dir: %ls\n", cPlatform::GetWorkingDir().c_str());
	Log("=====================================================\n");

	InitEngine();
	SwitchToTab(mInitialTab);

	if(!msInitialFile.empty() &&
	   (mInitialTab == eToolhubTab_Level || mInitialTab == eToolhubTab_Model || mInitialTab == eToolhubTab_Particle))
	{
		OpenFileInToolhub(cString::To16Char(msInitialFile));
	}

	return (mpEngine != NULL && mpActiveEditor != NULL);
}

//--------------------------------------------------------------------

void cToolhubApp::Run()
{
	if(mpEngine)
		mpEngine->Run();
}

//--------------------------------------------------------------------

iEditorBase* cToolhubApp::CreateAndInitEditor(eToolhubTab aTab)
{
	iEditorBase* pEditor = NULL;
	switch(aTab)
	{
	case eToolhubTab_Level:
		pEditor = hplNew(cLevelEditor, ());
		break;
	case eToolhubTab_Model:
		pEditor = hplNew(cModelEditor, ());
		break;
	case eToolhubTab_Material:
		pEditor = hplNew(cMaterialEditor, (mInitialTab == eToolhubTab_Material ? msInitialFile : ""));
		break;
	case eToolhubTab_Particle:
		pEditor = hplNew(cParticleEditor, ());
		break;
	case eToolhubTab_Script:
		pEditor = hplNew(cScriptEditor, (mInitialTab == eToolhubTab_Script ? msInitialFile : ""));
		break;
	case eToolhubTab_Project:
		pEditor = hplNew(cProjectEditor, ());
		break;
	case eToolhubTab_Lang:
		pEditor = hplNew(cLangEditor, (mInitialTab == eToolhubTab_Lang ? msInitialFile : ""));
		break;
	default:
		return NULL;
	}

	mvEditors[aTab] = pEditor;
	pEditor->SetToolhubHost(this, kfTabBarHeight, mfUiScale);
	pEditor->Init(mpEngine, gsTabNames[aTab], HPL2_TOOLHUB_BUILD_DATE, false);

	if(aTab == eToolhubTab_Script)
	{
		ApplyScriptPreferencesToEditor();
		if(mbScriptAutoSyncMap && !msLastLevelMapPath.empty())
		{
			((cScriptEditor*)pEditor)->SyncWithMapFile(msLastLevelMapPath);
		}
	}
	else if(aTab == eToolhubTab_Project && !msLastCustomStory.empty())
	{
		cProjectEditor* pProj = (cProjectEditor*)pEditor;
		if(pProj->GetProjectWindow())
			pProj->GetProjectWindow()->SelectStoryByFolder(msLastCustomStory);
	}
	else if(aTab == eToolhubTab_Lang && !msLastLevelMapPath.empty())
	{
		((cLangEditor*)pEditor)->SyncWithMapFile(msLastLevelMapPath);
	}

	return pEditor;
}

//--------------------------------------------------------------------

int cToolhubApp::GetEditorTabIndex(iEditorBase* apEditor) const
{
	for(int i=0; i<eToolhubTab_LastEnum; ++i)
	{
		if(mvEditors[i] == apEditor)
			return i;
	}
	return -1;
}

//--------------------------------------------------------------------

void cToolhubApp::OnEditorSkinCreated(cGuiSkin* apSkin)
{
	if(apSkin && !apSkin->IsModernDarkTheme())
	{
		cToolhubTheme::ApplyThemeByIndex(mpEngine, apSkin, mlThemeIndex);
	}
}

//--------------------------------------------------------------------

cGuiGfxElement* cToolhubApp::LoadEditorIcon(const tString& asLegacyTga, const cVector2f& avDisplaySize, const cVector3f& avOffset)
{
	return cToolhubTheme::LoadHiDpiIcon(mpEngine, asLegacyTga, avDisplaySize, avOffset);
}

//--------------------------------------------------------------------

void cToolhubApp::OnEditorPostInitLayout(iEditorBase* apEditor)
{
	int lTabIdx = GetEditorTabIndex(apEditor);
	if(lTabIdx < 0)
		return;

	cGuiSet* pSet = apEditor->GetSet();
	cVector2f vScreenSize = pSet->GetVirtualSize();

	cToolhubTabBarWidgets& bar = mvTabBars[lTabIdx];

	// Studio top header bar backdrop
	bar.mpBarFrame = pSet->CreateWidgetFrame(cVector3f(0, 0, 500), cVector2f(vScreenSize.x, kfTabBarHeight), false);
	bar.mpBarFrame->SetDrawBackground(true);
	bar.mpBarFrame->SetBackGroundColor(cToolhubTheme::kHeaderBar);

	// Crisp 1px bottom hairline divider
	bar.mpBottomBorder = pSet->CreateWidgetFrame(cVector3f(0, kfTabBarHeight - 1.0f, 1.5f), cVector2f(vScreenSize.x, 1.0f), false, bar.mpBarFrame);
	bar.mpBottomBorder->SetDrawBackground(true);
	bar.mpBottomBorder->SetBackGroundColor(cToolhubTheme::kBorderSubtle);

	// Brand accent pill + title
	bar.mpBrandAccent = pSet->CreateWidgetFrame(cVector3f(10.0f, 8.0f, 1.0f), cVector2f(3.0f, 18.0f), false, bar.mpBarFrame);
	bar.mpBrandAccent->SetDrawBackground(true);
	bar.mpBrandAccent->SetBackGroundColor(cToolhubTheme::kAccent);

	bar.mpBrandLabel = pSet->CreateWidgetLabel(cVector3f(18.0f, 9.0f, 1.0f), cVector2f(116.0f, 18.0f), _W("HPL2 TOOLHUB"), bar.mpBarFrame);
	bar.mpBrandLabel->SetDefaultFontColor(cToolhubTheme::kTextTitle);

	// Vertical separator between brand and tabs
	bar.mpBrandSep = pSet->CreateWidgetFrame(cVector3f(138.0f, 7.0f, 1.0f), cVector2f(1.0f, 20.0f), false, bar.mpBarFrame);
	bar.mpBrandSep->SetDrawBackground(true);
	bar.mpBrandSep->SetBackGroundColor(cToolhubTheme::kBorderSubtle);

	static const char* gsTabIconNames[eToolhubTab_LastEnum] = {
		"ui_tab_level",
		"ui_tab_model",
		"ui_tab_material",
		"ui_tab_particle",
		"ui_tab_script",
		"ui_tab_lang",
		"ui_tab_project"
	};

	float fBtnX = 148.0f;
	const float fBtnW = 144.0f;
	const float fBtnH = 24.0f;

	for(int i=0; i<eToolhubTab_LastEnum; ++i)
	{
		cWidgetButton* pBtn = pSet->CreateWidgetButton(
			cVector3f(fBtnX, 4.0f, 1.0f),
			cVector2f(fBtnW, fBtnH),
			gsTabLabels[i],
			bar.mpBarFrame,
			true);
		pBtn->SetUserValue(i);
		pBtn->SetPressed(i == lTabIdx, false);
		if(cGuiGfxElement* pTabIcon = cToolhubTheme::LoadHiDpiIcon(mpEngine, gsTabIconNames[i], cVector2f(14.0f, 14.0f)))
			pBtn->SetImage(pTabIcon, false);
		pBtn->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(TabButton_Pressed));
		bar.mvTabButtons[i] = pBtn;

		// Soft glow halo directly below the tab button (y=28..32, never blocks button hover/clicks!)
		cWidgetFrame* pGlow = pSet->CreateWidgetFrame(
			cVector3f(fBtnX + 1.0f, kfTabBarHeight - 4.0f, 1.8f),
			cVector2f(fBtnW - 2.0f, 4.0f),
			false,
			bar.mpBarFrame);
		pGlow->SetDrawBackground(true);
		pGlow->SetBackGroundColor(cColor(0.0f, 0.0f, 0.0f, 0.0f));
		pGlow->SetVisible(false);
		pGlow->SetEnabled(false);
		bar.mvTabGlows[i] = pGlow;

		// Crisp bottom status underline (Amber = Unsaved, Emerald = Saved, Accent = Active)
		cWidgetFrame* pInd = pSet->CreateWidgetFrame(
			cVector3f(fBtnX + 3.0f, kfTabBarHeight - 3.0f, 2.2f),
			cVector2f(fBtnW - 6.0f, 3.0f),
			false,
			bar.mpBarFrame);
		pInd->SetDrawBackground(true);
		pInd->SetBackGroundColor(cToolhubTheme::kAccentBright);
		pInd->SetVisible(i == lTabIdx);
		pInd->SetEnabled(false);
		bar.mvTabIndicators[i] = pInd;

		// Upper-right status pip dot parented to pBtn (passes IsConnectedTo so clicks pass seamlessly!)
		cWidgetFrame* pDot = pSet->CreateWidgetFrame(
			cVector3f(fBtnW - 9.0f, 3.0f, 0.6f),
			cVector2f(5.0f, 5.0f),
			false,
			pBtn);
		pDot->SetDrawBackground(true);
		pDot->SetBackGroundColor(cColor(0.20f, 0.85f, 0.48f, 1.0f));
		pDot->SetVisible(false);
		pDot->SetEnabled(false);
		bar.mvTabStatusDots[i] = pDot;

		fBtnX += fBtnW + 6.0f;
	}

	// Right-aligned utility controls
	bar.mpQuitButton = pSet->CreateWidgetButton(
		cVector3f(0, 5.0f, 1.0f),
		cVector2f(64.0f, fBtnH),
		_W("Quit"),
		bar.mpBarFrame,
		false);
	bar.mpQuitButton->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(QuitButton_Pressed));

	bar.mpReloadButton = pSet->CreateWidgetButton(
		cVector3f(0, 5.0f, 1.0f),
		cVector2f(124.0f, fBtnH),
		_W("Reload Assets"),
		bar.mpBarFrame,
		false);
	if(cGuiGfxElement* pReloadIcon = cToolhubTheme::LoadHiDpiIcon(mpEngine, "ui_reload", cVector2f(14.0f, 14.0f)))
		bar.mpReloadButton->SetImage(pReloadIcon, false);
	bar.mpReloadButton->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ReloadButton_Pressed));

	bar.mpSettingsButton = pSet->CreateWidgetButton(
		cVector3f(0, 5.0f, 1.0f),
		cVector2f(90.0f, fBtnH),
		_W("Settings"),
		bar.mpBarFrame,
		false);
	if(cGuiGfxElement* pSetIcon = cToolhubTheme::LoadHiDpiIcon(mpEngine, "ui_settings", cVector2f(14.0f, 14.0f)))
		bar.mpSettingsButton->SetImage(pSetIcon, false);
	bar.mpSettingsButton->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(SettingsButton_Pressed));

	bar.mpScaleCombo = pSet->CreateWidgetComboBox(
		cVector3f(0, 5.0f, 1.0f),
		cVector2f(66.0f, fBtnH),
		_W(""),
		bar.mpBarFrame);
	for(int i=0; i<glNumUiScales; ++i)
		bar.mpScaleCombo->AddItem(gsUiScaleLabels[i]);
	mbUpdatingScaleCombo = true;
	bar.mpScaleCombo->SetSelectedItem(GetUiScaleIndex(mfUiScale), false, false);
	mbUpdatingScaleCombo = false;
	bar.mpScaleCombo->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(ScaleCombo_Changed));

	bar.mpScaleLabel = pSet->CreateWidgetLabel(
		cVector3f(0, 10.0f, 1.0f),
		cVector2f(42.0f, 16.0f),
		_W("Scale:"),
		bar.mpBarFrame);
	bar.mpScaleLabel->SetDefaultFontColor(cToolhubTheme::kTextMuted);
	bar.mpScaleLabel->SetTextAlign(eFontAlign_Right);

	bar.mpHintLabel = pSet->CreateWidgetLabel(
		cVector3f(0, 10.0f, 1.0f),
		cVector2f(66.0f, 16.0f),
		_W("Ctrl+1-7"),
		bar.mpBarFrame);
	bar.mpHintLabel->SetDefaultFontColor(cToolhubTheme::kTextMuted);
	bar.mpHintLabel->SetTextAlign(eFontAlign_Right);

	ApplyThemeToTabBar(lTabIdx);
	LayoutTabBar(lTabIdx);
}

//--------------------------------------------------------------------

void cToolhubApp::OnEditorResized(iEditorBase* apEditor)
{
	int lTabIdx = GetEditorTabIndex(apEditor);
	if(lTabIdx >= 0)
	{
		ApplyThemeToTabBar(lTabIdx);
		LayoutTabBar(lTabIdx);
	}
}

//--------------------------------------------------------------------

void cToolhubApp::LayoutTabBar(int alTabIdx)
{
	if(alTabIdx < 0 || alTabIdx >= eToolhubTab_LastEnum)
		return;
	if(mvEditors[alTabIdx] == NULL || mvTabBars[alTabIdx].mpBarFrame == NULL)
		return;

	cGuiSet* pSet = mvEditors[alTabIdx]->GetSet();
	cVector2f vScreenSize = pSet->GetVirtualSize();
	cToolhubTabBarWidgets& bar = mvTabBars[alTabIdx];

	bar.mpBarFrame->SetSize(cVector2f(vScreenSize.x, kfTabBarHeight));
	if(bar.mpBottomBorder)
		bar.mpBottomBorder->SetSize(cVector2f(vScreenSize.x, 1.0f));

	// Responsive right-side utility layout
	float fRightX = vScreenSize.x - 8.0f;
	const float fQuitW = 54.0f;
	const float fReloadW = (vScreenSize.x >= 1140.0f) ? 124.0f : 82.0f;
	const float fSettingsW = 90.0f;
	const float fScaleW = 62.0f;
	const float fScaleLabelW = 42.0f;
	const float fHintW = 64.0f;

	fRightX -= fQuitW;
	if(bar.mpQuitButton)
	{
		bar.mpQuitButton->SetPosition(cVector3f(fRightX, 5.0f, 1.0f));
		bar.mpQuitButton->SetSize(cVector2f(fQuitW, 24.0f));
	}

	fRightX -= (fReloadW + 6.0f);
	if(bar.mpReloadButton)
	{
		bar.mpReloadButton->SetPosition(cVector3f(fRightX, 5.0f, 1.0f));
		bar.mpReloadButton->SetSize(cVector2f(fReloadW, 24.0f));
		bar.mpReloadButton->SetText(vScreenSize.x >= 1140.0f ? _W("Reload Assets") : _W("Reload"));
	}

	fRightX -= (fSettingsW + 6.0f);
	if(bar.mpSettingsButton)
	{
		bar.mpSettingsButton->SetPosition(cVector3f(fRightX, 5.0f, 1.0f));
		bar.mpSettingsButton->SetSize(cVector2f(fSettingsW, 24.0f));
	}

	fRightX -= (fScaleW + 8.0f);
	if(bar.mpScaleCombo)
	{
		bar.mpScaleCombo->SetPosition(cVector3f(fRightX, 5.0f, 1.0f));
		bar.mpScaleCombo->SetSize(cVector2f(fScaleW, 24.0f));
	}

	bool bShowScaleLabel = (vScreenSize.x >= 960.0f);
	if(bar.mpScaleLabel)
	{
		bar.mpScaleLabel->SetVisible(bShowScaleLabel);
		if(bShowScaleLabel)
		{
			fRightX -= (fScaleLabelW + 4.0f);
			bar.mpScaleLabel->SetPosition(cVector3f(fRightX, 10.0f, 1.0f));
		}
	}

	bool bShowHint = (vScreenSize.x >= 1220.0f);
	if(bar.mpHintLabel)
	{
		bar.mpHintLabel->SetVisible(bShowHint);
		if(bShowHint)
		{
			fRightX -= (fHintW + 10.0f);
			bar.mpHintLabel->SetPosition(cVector3f(fRightX, 10.0f, 1.0f));
		}
	}

	// Responsive left-side brand + tabs (never overlap right utility controls)
	const float fGap = 5.0f;
	const float fMinBrandTabsSpace = 148.0f + (float)eToolhubTab_LastEnum * 78.0f + fGap * (float)(eToolhubTab_LastEnum - 1) + 12.0f;
	bool bShowBrand = (fRightX >= fMinBrandTabsSpace);
	if(bar.mpBrandAccent) bar.mpBrandAccent->SetVisible(bShowBrand);
	if(bar.mpBrandLabel)  bar.mpBrandLabel->SetVisible(bShowBrand);
	if(bar.mpBrandSep)    bar.mpBrandSep->SetVisible(bShowBrand);

	float fTabStartX = bShowBrand ? 148.0f : 8.0f;
	float fAvailTabsW = cMath::Max(120.0f, (fRightX - 10.0f) - fTabStartX);
	float fBtnW = floorf((fAvailTabsW - fGap * (float)(eToolhubTab_LastEnum - 1)) / (float)eToolhubTab_LastEnum);
	if(fBtnW > 148.0f) fBtnW = 148.0f;
	if(fBtnW < 54.0f) fBtnW = 54.0f;

	bool bCompactTabs = (fBtnW < kfCompactTabWidth);

	float fBtnX = fTabStartX;
	for(int i=0; i<eToolhubTab_LastEnum; ++i)
	{
		if(bar.mvTabButtons[i])
		{
			bar.mvTabButtons[i]->SetPosition(cVector3f(fBtnX, 4.0f, 1.0f));
			bar.mvTabButtons[i]->SetSize(cVector2f(fBtnW, 24.0f));
			bar.mvTabButtons[i]->SetText(bCompactTabs ? gsTabLabelsCompact[i] : gsTabLabels[i]);
		}
		if(bar.mvTabGlows[i])
		{
			bar.mvTabGlows[i]->SetPosition(cVector3f(fBtnX + 1.0f, kfTabBarHeight - 4.0f, 1.8f));
			bar.mvTabGlows[i]->SetSize(cVector2f(fBtnW - 2.0f, 4.0f));
		}
		if(bar.mvTabIndicators[i])
		{
			bar.mvTabIndicators[i]->SetPosition(cVector3f(fBtnX + 3.0f, kfTabBarHeight - 3.0f, 2.2f));
			bar.mvTabIndicators[i]->SetSize(cVector2f(fBtnW - 6.0f, 3.0f));
		}
		if(bar.mvTabStatusDots[i])
		{
			bar.mvTabStatusDots[i]->SetPosition(cVector3f(fBtnW - 9.0f, 3.0f, 0.6f));
			bar.mvTabStatusDots[i]->SetSize(cVector2f(5.0f, 5.0f));
		}
		fBtnX += fBtnW + fGap;
	}
}

//--------------------------------------------------------------------

int cToolhubApp::GetUiScaleIndex(float afScale) const
{
	int lBestIdx = 0;
	float fBestDist = 999.0f;
	for(int i=0; i<glNumUiScales; ++i)
	{
		float fDist = cMath::Abs(gfUiScales[i] - afScale);
		if(fDist < fBestDist)
		{
			fBestDist = fDist;
			lBestIdx = i;
		}
	}
	return lBestIdx;
}

//--------------------------------------------------------------------

void cToolhubApp::ApplyScreenLayoutToAllEditors()
{
	if(mpEngine == NULL)
		return;

	cVector2f vPhys = mpEngine->GetGraphics()->GetLowLevel()->GetScreenSizeFloat();
	cVector2f vVirtual = vPhys / mfUiScale;

	int lScaleIdx = GetUiScaleIndex(mfUiScale);
	mbUpdatingScaleCombo = true;
	for(int i=0; i<eToolhubTab_LastEnum; ++i)
	{
		if(mvEditors[i])
		{
			cEditorHelper::mpEditor = mvEditors[i];
			mvEditors[i]->OnScreenResized(vVirtual, mfUiScale);
			if(mvTabBars[i].mpScaleCombo)
				mvTabBars[i].mpScaleCombo->SetSelectedItem(lScaleIdx, false, false);
		}
	}
	mbUpdatingScaleCombo = false;

	if(mpActiveEditor)
		cEditorHelper::mpEditor = mpActiveEditor;

	if(mpSettingsWindow)
		mpSettingsWindow->CenterOnScreen();

	UpdateTabBarState();
}

//--------------------------------------------------------------------

void cToolhubApp::ApplyThemeToTabBar(int alTabIdx)
{
	if(alTabIdx < 0 || alTabIdx >= eToolhubTab_LastEnum)
		return;
	cToolhubTabBarWidgets& bar = mvTabBars[alTabIdx];
	if(bar.mpBarFrame == NULL)
		return;

	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	bar.mpBarFrame->SetBackGroundColor(pal.mHeaderBar);
	if(bar.mpBottomBorder) bar.mpBottomBorder->SetBackGroundColor(pal.mBorderSubtle);
	if(bar.mpBrandAccent)  bar.mpBrandAccent->SetBackGroundColor(pal.mAccent);
	if(bar.mpBrandLabel)   bar.mpBrandLabel->SetDefaultFontColor(pal.mTextTitle);
	if(bar.mpBrandSep)     bar.mpBrandSep->SetBackGroundColor(pal.mBorderSubtle);
	if(bar.mpScaleLabel)   bar.mpScaleLabel->SetDefaultFontColor(pal.mTextMuted);
	if(bar.mpHintLabel)    bar.mpHintLabel->SetDefaultFontColor(pal.mTextMuted);
	for(int i = 0; i < eToolhubTab_LastEnum; ++i)
	{
		if(bar.mvTabIndicators[i])
			bar.mvTabIndicators[i]->SetBackGroundColor(pal.mAccentBright);
	}
}

void cToolhubApp::ApplyThemeToAllEditors()
{
	if(mpEngine == NULL) return;

	// Capture the previous skin theme colors ONCE before mutating the shared cGuiSkin
	cGuiSkinThemeColors oldColors;
	bool bHasOld = false;
	for(int i = 0; i < eToolhubTab_LastEnum; ++i)
	{
		if(mvEditors[i] && mvEditors[i]->GetSkin())
		{
			oldColors = mvEditors[i]->GetSkin()->GetThemeColors();
			bHasOld = true;
			break;
		}
	}

	// Apply new theme once per unique cGuiSkin instance
	std::vector<cGuiSkin*> vUpdatedSkins;
	for(int i = 0; i < eToolhubTab_LastEnum; ++i)
	{
		if(mvEditors[i] == NULL) continue;
		cGuiSkin* pSkin = mvEditors[i]->GetSkin();
		if(pSkin && std::find(vUpdatedSkins.begin(), vUpdatedSkins.end(), pSkin) == vUpdatedSkins.end())
		{
			cToolhubTheme::ApplyThemeByIndex(mpEngine, pSkin, mlThemeIndex);
			vUpdatedSkins.push_back(pSkin);
		}
	}

	// Reload every editor tab's GUI set using the captured oldColors
	for(int i = 0; i < eToolhubTab_LastEnum; ++i)
	{
		if(mvEditors[i] == NULL) continue;
		cGuiSet* pSet = mvEditors[i]->GetSet();
		if(pSet && bHasOld)
		{
			pSet->ReloadThemeGraphics(oldColors);
		}
		ApplyThemeToTabBar(i);
	}

	if(mvEditors[eToolhubTab_Script])
	{
		cScriptEditor* pScriptEd = (cScriptEditor*)mvEditors[eToolhubTab_Script];
		if(pScriptEd->GetScriptWindow())
			pScriptEd->GetScriptWindow()->ApplyTheme();
	}
	if(mvEditors[eToolhubTab_Project])
	{
		cProjectEditor* pProjEd = (cProjectEditor*)mvEditors[eToolhubTab_Project];
		if(pProjEd->GetProjectWindow())
			pProjEd->GetProjectWindow()->ApplyTheme();
	}
	if(mvEditors[eToolhubTab_Lang])
	{
		cLangEditor* pLangEd = (cLangEditor*)mvEditors[eToolhubTab_Lang];
		if(pLangEd->GetLangWindow())
			pLangEd->GetLangWindow()->ApplyTheme();
	}

	if(mpSettingsWindow)
		mpSettingsWindow->RefreshFromApp();
}

void cToolhubApp::ApplyScriptPreferencesToEditor()
{
	if(mvEditors[eToolhubTab_Script] == NULL) return;
	cScriptEditor* pScriptEd = (cScriptEditor*)mvEditors[eToolhubTab_Script];
	cScriptEditorWindow* pWin = pScriptEd->GetScriptWindow();
	if(pWin == NULL) return;

	pWin->SetCodeFont(msScriptFontFile);
	pWin->SetFontSize(mfScriptFontSize);
	pWin->SetTabSize(mlScriptTabSize);
	pWin->SetShowLineNumbers(mbScriptShowLineNumbers);
}

void cToolhubApp::OpenSettingsWindow()
{
	if(mpActiveEditor == NULL || mpActiveEditor->GetSet() == NULL)
		return;

	if(mpSettingsWindow)
	{
		if(mpSettingsWindow->GetSet() == mpActiveEditor->GetSet())
		{
			RequestCloseSettings();
			return;
		}
		CloseSettingsWindowNow();
	}

	mpSettingsWindow = hplNew(cToolhubSettingsWindow, (this, mpActiveEditor->GetSet()));
}

void cToolhubApp::RequestCloseSettings()
{
	mbPendingCloseSettings = true;
}

void cToolhubApp::CloseSettingsWindowNow()
{
	mbPendingCloseSettings = false;
	if(mpSettingsWindow)
	{
		hplDelete(mpSettingsWindow);
		mpSettingsWindow = NULL;
	}
}

void cToolhubApp::SetThemeIndex(int alIndex)
{
	if(alIndex < 0 || alIndex >= cToolhubTheme::GetTotalThemeCount()) return;
	if(mlThemeIndex == alIndex && mlPendingThemeIndex < 0 && !mbForceReapplyTheme) return;
	mlPendingThemeIndex = alIndex;
}

void cToolhubApp::SetCustomThemeSlotColor(eToolhubCustomSlot aSlot, const cColor& aColor)
{
	if(mlThemeIndex != (int)eToolhubTheme_Custom)
	{
		cToolhubTheme::CopyThemeIndexToCustom(mlThemeIndex);
	}
	cToolhubTheme::SetCustomSlotColor(aSlot, aColor);
	mlPendingThemeIndex = (int)eToolhubTheme_Custom;
	mbForceReapplyTheme = true;
}

bool cToolhubApp::SaveCurrentThemeAs(const tWString& asName)
{
	int lNewIdx = cToolhubTheme::SaveNamedThemeToDir(msThemesDir, asName, mlThemeIndex);
	if(lNewIdx < 0) return false;
	mlPendingThemeIndex = lNewIdx;
	mbForceReapplyTheme = true;
	return true;
}

bool cToolhubApp::ExportCurrentTheme(const tWString& asFilePath, const tWString& asName)
{
	return cToolhubTheme::ExportThemeToFile(asFilePath, asName, mlThemeIndex);
}

bool cToolhubApp::ImportThemeFile(const tWString& asFilePath, tWString* apOutName)
{
	int lNewIdx = cToolhubTheme::ImportThemeFromFile(asFilePath, msThemesDir, apOutName);
	if(lNewIdx < 0) return false;
	mlPendingThemeIndex = lNewIdx;
	mbForceReapplyTheme = true;
	return true;
}

void cToolhubApp::RequestUiScaleByIndex(int alIdx)
{
	if(alIdx >= 0 && alIdx < glNumUiScales)
	{
		float fNewScale = gfUiScales[alIdx];
		if(cMath::Abs(fNewScale - mfUiScale) > 0.001f)
			mfPendingUiScale = fNewScale;
	}
}

void cToolhubApp::SetScriptFontFile(const tString& asFontFile)
{
	msScriptFontFile = asFontFile;
	ApplyScriptPreferencesToEditor();
}

void cToolhubApp::SetScriptFontSize(float afSize)
{
	mfScriptFontSize = cMath::Clamp(afSize, 11.0f, 22.0f);
	ApplyScriptPreferencesToEditor();
}

void cToolhubApp::SetScriptTabSize(int alSpaces)
{
	mlScriptTabSize = (alSpaces == 2) ? 2 : 4;
	ApplyScriptPreferencesToEditor();
}

void cToolhubApp::SetScriptShowLineNumbers(bool abShow)
{
	mbScriptShowLineNumbers = abShow;
	ApplyScriptPreferencesToEditor();
}

void cToolhubApp::SetScriptAutoSyncMap(bool abAutoSync)
{
	mbScriptAutoSyncMap = abAutoSync;
}

void cToolhubApp::ApplyPerformanceSettings()
{
	if(mpEngine == NULL) return;
	mpEngine->SetMaxFPS(mlMaxFPS);
	if(mpEngine->GetGraphics() && mpEngine->GetGraphics()->GetLowLevel())
		mpEngine->GetGraphics()->GetLowLevel()->SetVsyncActive(mbVsync, false);
}

void cToolhubApp::SetMaxFPS(int alMaxFPS)
{
	mlMaxFPS = alMaxFPS > 0 ? alMaxFPS : 0;
	ApplyPerformanceSettings();
}

void cToolhubApp::SetVsync(bool abVsync)
{
	mbVsync = abVsync;
	ApplyPerformanceSettings();
}

void cToolhubApp::SetDevModeResolution(int alWidth, int alHeight)
{
	mlDevModeWidth = cMath::Clamp(alWidth, 640, 3840);
	mlDevModeHeight = cMath::Clamp(alHeight, 480, 2160);
}

void cToolhubApp::GetDevModeResolution(int& alWidth, int& alHeight) const
{
	alWidth = mlDevModeWidth;
	alHeight = mlDevModeHeight;
}

void cToolhubApp::ApplyAssetPacksLive()
{
	if(mpEngine && mpEngine->GetResources())
	{
		cEditorAssetPacks::Get().RegisterEnabledPackResources(mpEngine->GetResources());
	}
	for(int i = 0; i < eToolhubTab_LastEnum; ++i)
	{
		if(mvEditors[i])
			mvEditors[i]->OnAssetPacksChanged();
	}
}

void cToolhubApp::ResetPreferencesToDefaults()
{
	mlPendingThemeIndex = (int)eToolhubTheme_ObsidianDark;
	mbForceReapplyTheme = true;
	msScriptFontFile = "code_mono.fnt";
	mfScriptFontSize = 14.0f;
	mlScriptTabSize = 4;
	mbScriptShowLineNumbers = true;
	mbScriptAutoSyncMap = true;
	mlMaxFPS = 60;
	mbVsync = true;
	mlDevModeWidth = 1280;
	mlDevModeHeight = 720;
	if(cMath::Abs(mfUiScale - 1.0f) > 0.001f)
		mfPendingUiScale = 1.0f;

	ApplyScriptPreferencesToEditor();
	ApplyPerformanceSettings();
}

//--------------------------------------------------------------------

bool cToolhubApp::HasTabOpenFile(int alTabIdx) const
{
	if(alTabIdx < 0 || alTabIdx >= eToolhubTab_LastEnum || mvEditors[alTabIdx] == NULL)
		return false;
	if(alTabIdx == eToolhubTab_Project)
		return false;
	if(alTabIdx == eToolhubTab_Script)
	{
		cScriptEditor* pScr = static_cast<cScriptEditor*>(mvEditors[alTabIdx]);
		return pScr->GetScriptWindow() && !pScr->GetScriptWindow()->GetFilePath().empty();
	}
	if(alTabIdx == eToolhubTab_Lang)
	{
		cLangEditor* pLang = static_cast<cLangEditor*>(mvEditors[alTabIdx]);
		return pLang->GetLangWindow() && !pLang->GetLangWindow()->GetCurrentFilePath().empty();
	}
	return !mvEditors[alTabIdx]->GetSaveFilename().empty();
}

void cToolhubApp::UpdateTabBarState(float afTimeStep)
{
	if(afTimeStep > 0.0f)
		mfTabGlowTime += cMath::Min(afTimeStep, 0.1f);

	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	float fPulse = 0.5f + 0.5f * sinf(mfTabGlowTime * 4.2f); // Smooth 0..1 breathing glow

	// Detect dirty -> clean transitions to trigger a crisp green save-bloom glow!
	bool vDirty[eToolhubTab_LastEnum];
	bool vSaved[eToolhubTab_LastEnum];
	for(int i = 0; i < eToolhubTab_LastEnum; ++i)
	{
		vDirty[i] = (mvEditors[i] != NULL && mvEditors[i]->HasUnsavedChanges());
		vSaved[i] = (!vDirty[i] && HasTabOpenFile(i));

		if(mvTabWasDirty[i] && !vDirty[i] && vSaved[i])
			mvTabSaveFlash[i] = 1.5f; // 1.5s vivid emerald save flash!

		if(afTimeStep > 0.0f && mvTabSaveFlash[i] > 0.0f)
			mvTabSaveFlash[i] = cMath::Max(0.0f, mvTabSaveFlash[i] - afTimeStep);

		mvTabWasDirty[i] = vDirty[i];
	}

	// Vivid status colors tuned for both dark & light themes
	const cColor colUnsavedBar  = pal.mbLightMode ? cColor(0.92f, 0.48f, 0.04f, 1.0f) : cColor(1.00f, 0.68f, 0.12f, 1.0f);
	const cColor colUnsavedDot  = pal.mbLightMode ? cColor(0.94f, 0.36f, 0.06f, 1.0f) : cColor(1.00f, 0.76f, 0.18f, 1.0f);
	const cColor colSavedBar    = pal.mbLightMode ? cColor(0.08f, 0.66f, 0.34f, 1.0f) : cColor(0.18f, 0.88f, 0.50f, 1.0f);

	for(int t=0; t<eToolhubTab_LastEnum; ++t)
	{
		if(mvEditors[t] == NULL || mvTabBars[t].mpBarFrame == NULL)
			continue;

		bool bCompact = (mvTabBars[t].mvTabButtons[0] && mvTabBars[t].mvTabButtons[0]->GetSize().x < kfCompactTabWidth);
		for(int i=0; i<eToolhubTab_LastEnum; ++i)
		{
			cWidgetButton* pBtn = mvTabBars[t].mvTabButtons[i];
			if(pBtn == NULL)
				continue;

			bool bIsActive = (i == (int)mActiveTab);
			bool bDirty = vDirty[i];
			bool bSaved = vSaved[i];
			float fFlash = cMath::Clamp(mvTabSaveFlash[i] / 1.5f, 0.0f, 1.0f);

			pBtn->SetPressed(bIsActive, false);

			cWidgetFrame* pInd  = mvTabBars[t].mvTabIndicators[i];
			cWidgetFrame* pGlow = mvTabBars[t].mvTabGlows[i];
			cWidgetFrame* pDot  = mvTabBars[t].mvTabStatusDots[i];

			if(bDirty)
			{
				// Unsaved changes: bright pulsing amber/yellow-orange underline + glowing halo + corner pip
				cColor barCol(
					cMath::Clamp(colUnsavedBar.r + 0.06f * fPulse, 0.0f, 1.0f),
					cMath::Clamp(colUnsavedBar.g + 0.14f * fPulse, 0.0f, 1.0f),
					colUnsavedBar.b,
					1.0f);
				if(pInd)
				{
					pInd->SetVisible(true);
					pInd->SetBackGroundColor(barCol);
				}
				if(pGlow)
				{
					pGlow->SetVisible(true);
					pGlow->SetBackGroundColor(cColor(colUnsavedBar.r, colUnsavedBar.g, colUnsavedBar.b, 0.16f + 0.28f * fPulse));
				}
				if(pDot)
				{
					pDot->SetVisible(true);
					pDot->SetBackGroundColor(cColor(colUnsavedDot.r, colUnsavedDot.g, colUnsavedDot.b, 0.65f + 0.35f * fPulse));
				}
			}
			else if(bSaved)
			{
				// Saved & clean: emerald green underline + pip (+ bright green bloom right after saving!)
				float fAlpha = bIsActive ? 1.0f : 0.78f;
				if(pInd)
				{
					pInd->SetVisible(true);
					pInd->SetBackGroundColor(cColor(colSavedBar.r, colSavedBar.g, colSavedBar.b, fAlpha));
				}
				if(pGlow)
				{
					float fGlowA = (bIsActive ? 0.14f : 0.06f) + 0.42f * fFlash;
					pGlow->SetVisible(fGlowA > 0.05f);
					pGlow->SetBackGroundColor(cColor(colSavedBar.r, colSavedBar.g, colSavedBar.b, cMath::Min(0.65f, fGlowA)));
				}
				if(pDot)
				{
					pDot->SetVisible(true);
					pDot->SetBackGroundColor(cColor(colSavedBar.r, colSavedBar.g, colSavedBar.b, bIsActive ? 1.0f : 0.85f));
				}
			}
			else
			{
				// Empty/no open file (or Project tab): theme accent underline on active tab only
				if(pInd)
				{
					pInd->SetVisible(bIsActive);
					pInd->SetBackGroundColor(pal.mAccentBright);
				}
				if(pGlow)
				{
					pGlow->SetVisible(bIsActive);
					pGlow->SetBackGroundColor(cColor(pal.mAccentBright.r, pal.mAccentBright.g, pal.mAccentBright.b, 0.18f));
				}
				if(pDot)
				{
					pDot->SetVisible(false);
				}
			}

			tWString sLabel = bCompact ? gsTabLabelsCompact[i] : gsTabLabels[i];
			if(bDirty)
				sLabel += _W(" *");
			if(pBtn->GetText() != sLabel)
				pBtn->SetText(sLabel);
		}
	}
}

//--------------------------------------------------------------------

void cToolhubApp::RequestSwitchTab(eToolhubTab aTab)
{
	if(aTab < 0 || aTab >= eToolhubTab_LastEnum)
		return;

	if(mpActiveEditor && mpActiveEditor->GetSet() && mpActiveEditor->GetSet()->PopUpIsActive())
		return;

	mPendingTab = aTab;
}

//--------------------------------------------------------------------

void cToolhubApp::SwitchToTab(eToolhubTab aTab)
{
	if(aTab < 0 || aTab >= eToolhubTab_LastEnum)
		return;

	if(aTab == mActiveTab && mvEditors[aTab] != NULL)
	{
		UpdateTabBarState();
		return;
	}

	CloseSettingsWindowNow();

	if(mpActiveEditor)
	{
		mpActiveEditor->SetEditorActive(false);
	}

	bool bJustCreated = false;
	if(mvEditors[aTab] == NULL)
	{
		CreateAndInitEditor(aTab);
		bJustCreated = true;
	}

	mActiveTab = aTab;
	mpActiveEditor = mvEditors[aTab];

	if(mpActiveEditor)
	{
		if(bJustCreated)
		{
			// Newly initialized editor starts with mbEditorActive=true; ensure GUI focus & active helper pointer
			cEditorHelper::mpEditor = mpActiveEditor;
			mpEngine->GetGui()->SetFocus(mpActiveEditor->GetSet());
			mpActiveEditor->GetSet()->SetActive(true);
			mpActiveEditor->GetSet()->SetDrawMouse(true);
			mpActiveEditor->SetLayoutNeedsUpdate(true);
		}
		else
		{
			mpActiveEditor->SetEditorActive(true);
		}
	}

	UpdateTabBarState();
}

//--------------------------------------------------------------------

void cToolhubApp::ReloadSharedAssets()
{
	if(mpEngine == NULL)
		return;

	Log("HPL2_Toolhub: Reloading shared asset caches...\n");

	cResources* pRes = mpEngine->GetResources();
	pRes->GetTextureManager()->DestroyUnused(0);
	pRes->GetMaterialManager()->DestroyUnused(0);
	pRes->GetMeshManager()->DestroyUnused(0);

	for(int i=0; i<eToolhubTab_LastEnum; ++i)
	{
		if(mvEditors[i] && mvEditors[i]->GetDirHandler())
			mvEditors[i]->GetDirHandler()->RefreshLookupDirs();
	}

	if(mpActiveEditor)
	{
		mpActiveEditor->AppGotInputFocus();
		mpActiveEditor->SetLayoutNeedsUpdate(true);
	}
}

//--------------------------------------------------------------------

void cToolhubApp::Update(float afTimeStep)
{
	// Handle live OS window drag-to-resize / maximize events
	cVector2l vNewPhysSize;
	if(mpEngine->GetGraphics()->GetLowLevel()->ConsumeWindowResized(vNewPhysSize))
	{
		mlScreenWidth = vNewPhysSize.x;
		mlScreenHeight = vNewPhysSize.y;
		mpEngine->GetGraphics()->ReloadRendererData();
		ApplyScreenLayoutToAllEditors();
	}

	// Close settings dialog safely outside widget callbacks
	if(mbPendingCloseSettings)
	{
		CloseSettingsWindowNow();
	}

	// Apply deferred theme switch safely outside ComboBox/Button callbacks
	if(mlPendingThemeIndex >= 0 || mbForceReapplyTheme)
	{
		if(mlPendingThemeIndex >= 0)
			mlThemeIndex = mlPendingThemeIndex;
		mlPendingThemeIndex = -1;
		mbForceReapplyTheme = false;
		ApplyThemeToAllEditors();
	}

	// Handle deferred UI scale change (1x, 1.25x, 1.5x)
	if(mfPendingUiScale > 0.0f)
	{
		mfUiScale = mfPendingUiScale;
		mfPendingUiScale = -1.0f;
		ApplyScreenLayoutToAllEditors();
		if(mpSettingsWindow)
			mpSettingsWindow->RefreshFromApp();
	}

	// Apply any deferred tab switch safely before updating GUI/world
	if(mPendingTab != eToolhubTab_LastEnum)
	{
		eToolhubTab targetTab = mPendingTab;
		mPendingTab = eToolhubTab_LastEnum;
		SwitchToTab(targetTab);
	}

	// Process any deferred cross-tab file open (from Project Overview / EditBoxes)
	if(!msPendingOpenFile.empty())
	{
		ProcessPendingOpenFile();
	}

	// Process any deferred cross-tab "Locate in Level Editor" jump
	if(!msPendingFocusEntity.empty())
	{
		ProcessPendingFocusEntity();
	}

	// Global tab switching shortcuts: Ctrl+1..7 (when no modal popup is open)
	cInput* pInput = mpEngine->GetInput();
	iKeyboard* pKB = pInput->GetKeyboard();
	bool bCtrlDown = (pKB->GetModifier() & eKeyModifier_Ctrl) != 0;
	bool bPopupOpen = (mpActiveEditor && mpActiveEditor->GetSet() && mpActiveEditor->GetSet()->PopUpIsActive());
	bool bCapturingKey = (mpSettingsWindow && mpSettingsWindow->IsCapturingKey());

	if(bCtrlDown && !bPopupOpen && !bCapturingKey)
	{
		if(pInput->BecameTriggerd("ToolhubTab1")) RequestSwitchTab(eToolhubTab_Level);
		else if(pInput->BecameTriggerd("ToolhubTab2")) RequestSwitchTab(eToolhubTab_Model);
		else if(pInput->BecameTriggerd("ToolhubTab3")) RequestSwitchTab(eToolhubTab_Material);
		else if(pInput->BecameTriggerd("ToolhubTab4")) RequestSwitchTab(eToolhubTab_Particle);
		else if(pInput->BecameTriggerd("ToolhubTab5")) RequestSwitchTab(eToolhubTab_Script);
		else if(pInput->BecameTriggerd("ToolhubTab6")) RequestSwitchTab(eToolhubTab_Lang);
		else if(pInput->BecameTriggerd("ToolhubTab7")) RequestSwitchTab(eToolhubTab_Project);
	}

	if(mpActiveEditor)
	{
		mpActiveEditor->Update(afTimeStep);
	}

	UpdateTabBarState(afTimeStep);
}

//--------------------------------------------------------------------

void cToolhubApp::AppGotInputFocus()
{
	if(mpActiveEditor)
		mpActiveEditor->AppGotInputFocus();
}

void cToolhubApp::AppGotMouseFocus()
{
	if(mpActiveEditor)
		mpActiveEditor->AppGotMouseFocus();
}

void cToolhubApp::AppLostMouseFocus()
{
	if(mpActiveEditor)
		mpActiveEditor->AppLostMouseFocus();
}

//--------------------------------------------------------------------

void cToolhubApp::OnEditorFileChanged(iEditorBase* apEditor, const tWString& asFilename)
{
	if(apEditor == NULL || asFilename.empty())
		return;

	if(GetEditorTabIndex(apEditor) == eToolhubTab_Level)
	{
		msLastLevelMapPath = asFilename;
		if(mvEditors[eToolhubTab_Script] != NULL)
		{
			if(mbScriptAutoSyncMap)
				((cScriptEditor*)mvEditors[eToolhubTab_Script])->SyncWithMapFile(asFilename);
			else
				((cScriptEditor*)mvEditors[eToolhubTab_Script])->RefreshMapObjects();
		}
		if(mvEditors[eToolhubTab_Lang] != NULL)
		{
			((cLangEditor*)mvEditors[eToolhubTab_Lang])->SyncWithMapFile(asFilename);
		}
	}
}

//--------------------------------------------------------------------

iEditorBase* cToolhubApp::GetToolhubEditor(int alTabIdx)
{
	if(alTabIdx < 0 || alTabIdx >= eToolhubTab_LastEnum)
		return NULL;
	return mvEditors[alTabIdx];
}

//--------------------------------------------------------------------

tString cToolhubApp::GetToolhubVersion() const
{
	return HPL2_TOOLHUB_VERSION;
}

void cToolhubApp::OpenFileInToolhub(const tWString& asFilename)
{
	if(asFilename.empty()) return;
	msPendingOpenFile = asFilename;
}

void cToolhubApp::FocusEntityInLevelEditor(const tString& asEntityName)
{
	if(asEntityName.empty()) return;
	msPendingFocusEntity = asEntityName;
}

iEditorBase* cToolhubApp::EnsureBackgroundEditor(eToolhubTab aTab)
{
	if(aTab < 0 || aTab >= eToolhubTab_LastEnum) return NULL;
	if(mvEditors[aTab] != NULL) return mvEditors[aTab];

	iEditorBase* pNew = CreateAndInitEditor(aTab);
	if(pNew && aTab != mActiveTab)
	{
		pNew->SetEditorActive(false);
		if(mpActiveEditor)
		{
			cEditorHelper::mpEditor = mpActiveEditor;
			if(mpEngine && mpEngine->GetGui() && mpActiveEditor->GetSet())
				mpEngine->GetGui()->SetFocus(mpActiveEditor->GetSet());
		}
	}
	return pNew;
}

bool cToolhubApp::LaunchMapInDevMode(const tWString& asMapFullPath, tWString* apOutError)
{
	cProjectEditor* pProjEd = (cProjectEditor*)EnsureBackgroundEditor(eToolhubTab_Project);
	if(pProjEd == NULL || pProjEd->GetProjectWindow() == NULL)
	{
		if(apOutError) *apOutError = _W("Project launcher is not initialized.");
		return false;
	}
	return pProjEd->GetProjectWindow()->LaunchMapByFullPath(asMapFullPath, apOutError);
}

tString cToolhubApp::GetOpenScriptText()
{
	if(mvEditors[eToolhubTab_Script] != NULL)
	{
		cScriptEditor* pScrEd = static_cast<cScriptEditor*>(mvEditors[eToolhubTab_Script]);
		if(pScrEd && pScrEd->GetScriptWindow())
			return pScrEd->GetScriptWindow()->GetScriptText();
	}
	return "";
}

bool cToolhubApp::UpsertScriptManagedBlock(const tString& asTag, const tString& asCode,
										   const tString& asHookFunc, const tString& asHookCallLine)
{
	cScriptEditor* pScrEd = static_cast<cScriptEditor*>(EnsureBackgroundEditor(eToolhubTab_Script));
	if(pScrEd == NULL || pScrEd->GetScriptWindow() == NULL)
		return false;

	cScriptEditorWindow* pWin = pScrEd->GetScriptWindow();
	if(pWin->GetFilePath().empty() && !msLastLevelMapPath.empty())
		pWin->SyncWithMapFile(msLastLevelMapPath);

	return pWin->UpsertManagedCodeBlock(asTag, asCode, asHookFunc, asHookCallLine);
}

void cToolhubApp::ProcessPendingFocusEntity()
{
	tString sName = msPendingFocusEntity;
	msPendingFocusEntity.clear();
	if(sName.empty()) return;

	iEditorBase* pLevel = mvEditors[eToolhubTab_Level];
	if(pLevel == NULL || pLevel->GetEditorWorld() == NULL) return;

	iEntityWrapper* pEnt = pLevel->GetEditorWorld()->GetEntityByName(sName);
	if(pEnt == NULL) return;

	SwitchToTab(eToolhubTab_Level);

	if(iEditorEditMode* pSelMode = pLevel->GetEditMode("Select"))
		pLevel->SetCurrentEditMode(pSelMode);

	if(cEditorSelection* pSel = pLevel->GetSelection())
	{
		pSel->ClearEntities();
		pSel->AddEntity(pEnt);
		pSel->SetUpdated(true);
		pLevel->SetSelectionChanged();
		pLevel->SetLayoutNeedsUpdate(true);

		tEditorViewportVec& vVPs = pLevel->GetViewports();
		for(size_t i = 0; i < vVPs.size(); ++i)
		{
			if(vVPs[i])
				vVPs[i]->FocusOnSelection(pSel);
		}
	}
}

void cToolhubApp::ProcessPendingOpenFile()
{
	tWString sFile = msPendingOpenFile;
	msPendingOpenFile.clear();
	if(sFile.empty() || !cPlatform::FileExists(sFile))
	{
		msPendingFocusEntity.clear();
		return;
	}

	auto NormalizePathCmp = [](const tWString& asP) -> tWString
	{
		tWString s = cString::ReplaceCharToW(asP, _W("\\"), _W("/"));
#ifdef WIN32
		s = cString::ToLowerCaseW(s);
#endif
		return s;
	};
	tWString sNormTarget = NormalizePathCmp(sFile);

	tString sExt = cString::ToLowerCase(cString::To8Char(cString::GetFileExtW(sFile)));

	// Register the file's directory and walk up to register any enclosing Custom Story root
	if(sExt == "map" || sExt == "ent" || sExt == "ps" || sExt == "mat")
	{
		size_t lSep = sFile.find_last_of(L"/\\");
		if(lSep != tWString::npos)
		{
			tWString sDir = sFile.substr(0, lSep + 1);
			mpEngine->GetResources()->AddResourceDir(sDir, true);

			tWString sWalk = sFile.substr(0, lSep);
			for(int depth = 0; depth < 4 && !sWalk.empty(); ++depth)
			{
				tWString sCand = sWalk + _W("/custom_story_settings.cfg");
				if(cPlatform::FileExists(sCand))
				{
					mpEngine->GetResources()->AddResourceDir(sWalk + _W("/"), true);
					break;
				}
				size_t lUp = sWalk.find_last_of(L"/\\");
				if(lUp == tWString::npos) break;
				sWalk = sWalk.substr(0, lUp);
			}
		}
	}

	if(sExt == "map")
	{
		SwitchToTab(eToolhubTab_Level);
		if(mvEditors[eToolhubTab_Level])
		{
			tWString sOpen = NormalizePathCmp(mvEditors[eToolhubTab_Level]->GetSaveFilename());
			if(sOpen.empty() || sOpen != sNormTarget)
			{
				cEditorHelper::mpEditor = mvEditors[eToolhubTab_Level];
				mvEditors[eToolhubTab_Level]->LoadFile(sFile);
			}
		}
	}
	else if(sExt == "ent")
	{
		SwitchToTab(eToolhubTab_Model);
		if(mvEditors[eToolhubTab_Model])
		{
			tWString sOpen = NormalizePathCmp(mvEditors[eToolhubTab_Model]->GetSaveFilename());
			if(sOpen.empty() || sOpen != sNormTarget)
			{
				cEditorHelper::mpEditor = mvEditors[eToolhubTab_Model];
				mvEditors[eToolhubTab_Model]->LoadFile(sFile);
			}
		}
	}
	else if(sExt == "ps")
	{
		SwitchToTab(eToolhubTab_Particle);
		if(mvEditors[eToolhubTab_Particle])
		{
			tWString sOpen = NormalizePathCmp(mvEditors[eToolhubTab_Particle]->GetSaveFilename());
			if(sOpen.empty() || sOpen != sNormTarget)
			{
				cEditorHelper::mpEditor = mvEditors[eToolhubTab_Particle];
				mvEditors[eToolhubTab_Particle]->LoadFile(sFile);
			}
		}
	}
	else if(sExt == "mat")
	{
		SwitchToTab(eToolhubTab_Material);
		if(mvEditors[eToolhubTab_Material])
		{
			cMaterialEditor* pMatEd = (cMaterialEditor*)mvEditors[eToolhubTab_Material];
			if(pMatEd->GetMaterialEditorWindow())
				pMatEd->GetMaterialEditorWindow()->LoadMaterial(sFile);
		}
	}
	else if(sExt == "lang")
	{
		SwitchToTab(eToolhubTab_Lang);
		if(mvEditors[eToolhubTab_Lang])
		{
			cLangEditor* pLangEd = (cLangEditor*)mvEditors[eToolhubTab_Lang];
			pLangEd->OpenLangFile(sFile);
		}
	}
	else if(sExt == "hps" || sExt == "cfg" || sExt == "txt")
	{
		SwitchToTab(eToolhubTab_Script);
		if(mvEditors[eToolhubTab_Script])
		{
			cScriptEditor* pScrEd = (cScriptEditor*)mvEditors[eToolhubTab_Script];
			if(pScrEd->GetScriptWindow())
			{
				pScrEd->GetScriptWindow()->LoadFromFile(sFile);
				pScrEd->GetScriptWindow()->FocusCodeCanvas();
			}
		}
	}
}

//--------------------------------------------------------------------

void cToolhubApp::OnQuit()
{
	if(mpActiveEditor)
		OnEditorRequestExit(mpActiveEditor);
	else if(mpEngine)
		mpEngine->Exit();
}

//--------------------------------------------------------------------

void cToolhubApp::OnEditorRequestExit(iEditorBase* apEditor)
{
	if(mpActiveEditor == NULL)
		return;

	// If the user dismissed a prior exit confirmation with Escape, PopUpIsActive() is now false
	if(mbExitDialogOpen && mpActiveEditor->GetSet() && !mpActiveEditor->GetSet()->PopUpIsActive())
		mbExitDialogOpen = false;
	if(mbExitDialogOpen)
		return;

	tWString sUnsavedList;
	for(int i=0; i<eToolhubTab_LastEnum; ++i)
	{
		if(mvEditors[i] && mvEditors[i]->HasUnsavedChanges())
		{
			if(!sUnsavedList.empty())
				sUnsavedList += _W(", ");
			sUnsavedList += gsTabLabels[i];
		}
	}

	mbExitDialogOpen = true;
	if(!sUnsavedList.empty())
	{
		mpActiveEditor->ShowMessageBox(
			_W("Unsaved Changes"),
			_W("Unsaved changes in: ") + sUnsavedList + _W(".\nExit HPL2 Toolhub anyway?"),
			_W("Yes"), _W("No"),
			this, kGuiCallback(ExitConfirm_Callback));
	}
	else
	{
		mpActiveEditor->ShowMessageBox(
			_W("Exit HPL2 Toolhub"),
			_W("Are you sure you want to quit HPL2 Toolhub?"),
			_W("Yes"), _W("No"),
			this, kGuiCallback(ExitConfirm_Callback));
	}
}

//--------------------------------------------------------------------

bool cToolhubApp::TabButton_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	int lTab = apWidget->GetUserValue();
	if(lTab >= 0 && lTab < eToolhubTab_LastEnum)
	{
		RequestSwitchTab((eToolhubTab)lTab);
	}
	UpdateTabBarState();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubApp, TabButton_Pressed);

//--------------------------------------------------------------------

bool cToolhubApp::ScaleCombo_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbUpdatingScaleCombo)
		return true;

	RequestUiScaleByIndex(aData.mlVal);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubApp, ScaleCombo_Changed);

//--------------------------------------------------------------------

bool cToolhubApp::SettingsButton_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	OpenSettingsWindow();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubApp, SettingsButton_Pressed);

//--------------------------------------------------------------------

bool cToolhubApp::ReloadButton_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	ReloadSharedAssets();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubApp, ReloadButton_Pressed);

//--------------------------------------------------------------------

bool cToolhubApp::QuitButton_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	OnEditorRequestExit(mpActiveEditor);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubApp, QuitButton_Pressed);

//--------------------------------------------------------------------

bool cToolhubApp::ExitConfirm_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	mbExitDialogOpen = false;
	if(aData.mlVal == 0)
	{
		for(int i=0; i<eToolhubTab_LastEnum; ++i)
		{
			if(mvEditors[i])
			{
				cEditorHelper::mpEditor = mvEditors[i];
				mvEditors[i]->Reset();
			}
		}
		if(mpEngine)
			mpEngine->Exit();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubApp, ExitConfirm_Callback);
