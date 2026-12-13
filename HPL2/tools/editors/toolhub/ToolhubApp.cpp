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

#include "../leveleditor/LevelEditor.h"
#include "../modeleditor/ModelEditor.h"
#include "../materialeditor/MaterialEditor.h"
#include "../particleeditor/ParticleEditor.h"

#include "../common/DirectoryHandler.h"
#include "../common/EditorHelper.h"
#include "../common/EditorWindowMaterialEditor.h"

#include "../../LuxBasePersonal.h"

#ifdef WIN32
#include <windows.h>
#include <direct.h>
#else
#include <unistd.h>
#include <limits.h>
#endif

#define HPL2_TOOLHUB_VERSION "1.0"
#define HPL2_TOOLHUB_BUILD_DATE __DATE__ " " __TIME__

static const int glNumUiScales = 3;
static const float gfUiScales[glNumUiScales] = { 1.0f, 1.25f, 1.5f };
static const tWString gsUiScaleLabels[glNumUiScales] = { _W("1x"), _W("1.25x"), _W("1.5x") };

const float cToolhubApp::kfTabBarHeight = 34.0f;

static const tWString gsTabLabels[eToolhubTab_LastEnum] = {
	_W("Level Editor"),
	_W("Model Editor"),
	_W("Material Editor"),
	_W("Particle Editor")
};

static const char* gsTabNames[eToolhubTab_LastEnum] = {
	"LevelEditor",
	"ModelEditor",
	"MaterialEditor",
	"ParticleEditor"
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

	for(int i=0; i<eToolhubTab_LastEnum; ++i)
		mvEditors[i] = NULL;
}

//--------------------------------------------------------------------

cToolhubApp::~cToolhubApp()
{
	SaveConfig();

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
		else if(!sArg.empty() && sArg[0] != '-')
		{
			msInitialFile = sArg;
			tString sExt = cString::ToLowerCase(cString::GetFileExt(sArg));
			if(sExt == "map") mInitialTab = eToolhubTab_Level;
			else if(sExt == "ent") mInitialTab = eToolhubTab_Model;
			else if(sExt == "mat") mInitialTab = eToolhubTab_Material;
			else if(sExt == "ps") mInitialTab = eToolhubTab_Particle;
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

	SetLogFile(msHomeDir + _W("HPL2_Toolhub.log"));
}

//--------------------------------------------------------------------

void cToolhubApp::SaveConfig()
{
	if(mpConfig == NULL)
		return;

	mpConfig->SetInt("UI", "ThemeVersion", 2);
	mpConfig->SetFloat("UI", "Scale", mfUiScale);
	mpConfig->SetInt("Screen", "Width", mlScreenWidth);
	mpConfig->SetInt("Screen", "Height", mlScreenHeight);
	mpConfig->SetBool("Screen", "Fullscreen", mbFullscreen);
	mpConfig->SetInt("Screen", "TexQuality", mlTexQuality);
	if(!msGameDir.empty())
		mpConfig->SetString("Directories", "GameDir", msGameDir);

	mpConfig->Save();
	hplDelete(mpConfig);
	mpConfig = NULL;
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

	// Register bundled HPL2_Toolhub assets (modern HiDPI Inter fonts & 64x64 studio icons)
	tString sBinDir;
#ifdef WIN32
	char sExePath[MAX_PATH];
	DWORD lLen = GetModuleFileNameA(NULL, sExePath, MAX_PATH);
	if(lLen > 0 && lLen < MAX_PATH)
	{
		sExePath[lLen] = '\0';
		sBinDir = cString::GetFilePath(tString(sExePath));
	}
#else
	char sExePath[PATH_MAX];
	ssize_t lLen = readlink("/proc/self/exe", sExePath, sizeof(sExePath) - 1);
	if(lLen > 0)
	{
		sExePath[lLen] = '\0';
		sBinDir = cString::GetFilePath(tString(sExePath));
	}
#endif
	if(!sBinDir.empty())
	{
		tWString sFontsDir = cString::To16Char(sBinDir + "../assets/fonts");
		if(cPlatform::FolderExists(sFontsDir))
		{
			mpEngine->GetResources()->AddResourceDir(sFontsDir, false);
			Log("HPL2_Toolhub: Registered modern fonts dir '%ls'\n", sFontsDir.c_str());
		}
		else
		{
			tWString sLocalFonts = cString::To16Char(sBinDir + "assets/fonts");
			if(cPlatform::FolderExists(sLocalFonts))
				mpEngine->GetResources()->AddResourceDir(sLocalFonts, false);
		}

		tWString sIconsDir = cString::To16Char(sBinDir + "../assets/icons");
		if(cPlatform::FolderExists(sIconsDir))
		{
			mpEngine->GetResources()->AddResourceDir(sIconsDir, true);
			Log("HPL2_Toolhub: Registered HiDPI icons dir '%ls'\n", sIconsDir.c_str());
		}
		else
		{
			tWString sLocalIcons = cString::To16Char(sBinDir + "assets/icons");
			if(cPlatform::FolderExists(sLocalIcons))
				mpEngine->GetResources()->AddResourceDir(sLocalIcons, true);
		}
	}

	mpEngine->SetLimitFPS(false);
	mpEngine->SetWaitIfAppOutOfFocus(true);

	mpEngine->GetUpdater()->AddUpdate("Default", this);

	cInput* pInput = mpEngine->GetInput();
	pInput->CreateAction("ToolhubTab1")->AddKey(eKey_1);
	pInput->CreateAction("ToolhubTab2")->AddKey(eKey_2);
	pInput->CreateAction("ToolhubTab3")->AddKey(eKey_3);
	pInput->CreateAction("ToolhubTab4")->AddKey(eKey_4);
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

	Log("=====================================================\n");
	Log("HPL2_Toolhub v%s (Build: %s)\n", HPL2_TOOLHUB_VERSION, HPL2_TOOLHUB_BUILD_DATE);
	Log("Working Dir: %ls\n", cPlatform::GetWorkingDir().c_str());
	Log("=====================================================\n");

	InitEngine();
	SwitchToTab(mInitialTab);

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
	default:
		return NULL;
	}

	mvEditors[aTab] = pEditor;
	pEditor->SetToolhubHost(this, kfTabBarHeight, mfUiScale);
	pEditor->Init(mpEngine, gsTabNames[aTab], HPL2_TOOLHUB_BUILD_DATE, false);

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
		cToolhubTheme::ApplyDarkTheme(mpEngine, apSkin);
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

	float fBtnX = 148.0f;
	const float fBtnW = 140.0f;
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
		pBtn->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(TabButton_Pressed));
		bar.mvTabButtons[i] = pBtn;

		// Active tab vibrant cobalt underline bar
		cWidgetFrame* pInd = pSet->CreateWidgetFrame(
			cVector3f(fBtnX + 4.0f, kfTabBarHeight - 3.0f, 2.0f),
			cVector2f(fBtnW - 8.0f, 2.0f),
			false,
			bar.mpBarFrame);
		pInd->SetDrawBackground(true);
		pInd->SetBackGroundColor(cToolhubTheme::kAccentBright);
		pInd->SetVisible(i == lTabIdx);
		bar.mvTabIndicators[i] = pInd;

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
		cVector2f(108.0f, fBtnH),
		_W("Reload Assets"),
		bar.mpBarFrame,
		false);
	bar.mpReloadButton->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ReloadButton_Pressed));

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
		_W("Ctrl+1-4"),
		bar.mpBarFrame);
	bar.mpHintLabel->SetDefaultFontColor(cToolhubTheme::kTextMuted);
	bar.mpHintLabel->SetTextAlign(eFontAlign_Right);

	LayoutTabBar(lTabIdx);
}

//--------------------------------------------------------------------

void cToolhubApp::OnEditorResized(iEditorBase* apEditor)
{
	int lTabIdx = GetEditorTabIndex(apEditor);
	if(lTabIdx >= 0)
		LayoutTabBar(lTabIdx);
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
	const float fQuitW = 60.0f;
	const float fReloadW = (vScreenSize.x >= 940.0f) ? 106.0f : 72.0f;
	const float fScaleW = 64.0f;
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
		bar.mpReloadButton->SetText(vScreenSize.x >= 940.0f ? _W("Reload Assets") : _W("Reload"));
	}

	fRightX -= (fScaleW + 8.0f);
	if(bar.mpScaleCombo)
	{
		bar.mpScaleCombo->SetPosition(cVector3f(fRightX, 5.0f, 1.0f));
		bar.mpScaleCombo->SetSize(cVector2f(fScaleW, 24.0f));
	}

	bool bShowScaleLabel = (vScreenSize.x >= 880.0f);
	if(bar.mpScaleLabel)
	{
		bar.mpScaleLabel->SetVisible(bShowScaleLabel);
		if(bShowScaleLabel)
		{
			fRightX -= (fScaleLabelW + 4.0f);
			bar.mpScaleLabel->SetPosition(cVector3f(fRightX, 10.0f, 1.0f));
		}
	}

	bool bShowHint = (vScreenSize.x >= 1120.0f);
	if(bar.mpHintLabel)
	{
		bar.mpHintLabel->SetVisible(bShowHint);
		if(bShowHint)
		{
			fRightX -= (fHintW + 10.0f);
			bar.mpHintLabel->SetPosition(cVector3f(fRightX, 10.0f, 1.0f));
		}
	}

	// Responsive left-side brand + tabs
	bool bShowBrand = (vScreenSize.x >= 980.0f);
	if(bar.mpBrandAccent) bar.mpBrandAccent->SetVisible(bShowBrand);
	if(bar.mpBrandLabel)  bar.mpBrandLabel->SetVisible(bShowBrand);
	if(bar.mpBrandSep)    bar.mpBrandSep->SetVisible(bShowBrand);

	float fTabStartX = bShowBrand ? 148.0f : 8.0f;
	float fAvailTabsW = (fRightX - 10.0f) - fTabStartX;
	float fGap = 6.0f;
	float fBtnW = (fAvailTabsW - fGap * (eToolhubTab_LastEnum - 1)) / (float)eToolhubTab_LastEnum;
	if(fBtnW > 140.0f) fBtnW = 140.0f;
	if(fBtnW < 88.0f) fBtnW = 88.0f;

	float fBtnX = fTabStartX;
	for(int i=0; i<eToolhubTab_LastEnum; ++i)
	{
		if(bar.mvTabButtons[i])
		{
			bar.mvTabButtons[i]->SetPosition(cVector3f(fBtnX, 4.0f, 1.0f));
			bar.mvTabButtons[i]->SetSize(cVector2f(fBtnW, 24.0f));
		}
		if(bar.mvTabIndicators[i])
		{
			bar.mvTabIndicators[i]->SetPosition(cVector3f(fBtnX + 4.0f, kfTabBarHeight - 3.0f, 2.0f));
			bar.mvTabIndicators[i]->SetSize(cVector2f(fBtnW - 8.0f, 2.0f));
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

	UpdateTabBarState();
}

//--------------------------------------------------------------------

void cToolhubApp::UpdateTabBarState()
{
	for(int t=0; t<eToolhubTab_LastEnum; ++t)
	{
		if(mvEditors[t] == NULL || mvTabBars[t].mpBarFrame == NULL)
			continue;

		for(int i=0; i<eToolhubTab_LastEnum; ++i)
		{
			cWidgetButton* pBtn = mvTabBars[t].mvTabButtons[i];
			if(pBtn == NULL)
				continue;

			bool bIsActive = (i == (int)mActiveTab);
			pBtn->SetPressed(bIsActive, false);

			if(mvTabBars[t].mvTabIndicators[i])
				mvTabBars[t].mvTabIndicators[i]->SetVisible(bIsActive);

			tWString sLabel = gsTabLabels[i];
			if(mvEditors[i] && mvEditors[i]->HasUnsavedChanges())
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

	// Handle deferred UI scale change (1x, 1.25x, 1.5x, 2x)
	if(mfPendingUiScale > 0.0f)
	{
		mfUiScale = mfPendingUiScale;
		mfPendingUiScale = -1.0f;
		ApplyScreenLayoutToAllEditors();
	}

	// Apply any deferred tab switch safely before updating GUI/world
	if(mPendingTab != eToolhubTab_LastEnum)
	{
		eToolhubTab targetTab = mPendingTab;
		mPendingTab = eToolhubTab_LastEnum;
		SwitchToTab(targetTab);
	}

	// Global tab switching shortcuts: Ctrl+1..4 (when no modal popup is open)
	cInput* pInput = mpEngine->GetInput();
	iKeyboard* pKB = pInput->GetKeyboard();
	bool bCtrlDown = (pKB->GetModifier() & eKeyModifier_Ctrl) != 0;
	bool bPopupOpen = (mpActiveEditor && mpActiveEditor->GetSet() && mpActiveEditor->GetSet()->PopUpIsActive());

	if(bCtrlDown && !bPopupOpen)
	{
		if(pInput->BecameTriggerd("ToolhubTab1")) RequestSwitchTab(eToolhubTab_Level);
		else if(pInput->BecameTriggerd("ToolhubTab2")) RequestSwitchTab(eToolhubTab_Model);
		else if(pInput->BecameTriggerd("ToolhubTab3")) RequestSwitchTab(eToolhubTab_Material);
		else if(pInput->BecameTriggerd("ToolhubTab4")) RequestSwitchTab(eToolhubTab_Particle);
	}

	if(mpActiveEditor)
	{
		mpActiveEditor->Update(afTimeStep);
	}

	UpdateTabBarState();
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

void cToolhubApp::OnEditorRequestExit(iEditorBase* apEditor)
{
	if(mbExitDialogOpen || mpActiveEditor == NULL)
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

	int lIdx = aData.mlVal;
	if(lIdx >= 0 && lIdx < glNumUiScales)
	{
		float fNewScale = gfUiScales[lIdx];
		if(cMath::Abs(fNewScale - mfUiScale) > 0.001f)
			mfPendingUiScale = fNewScale;
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubApp, ScaleCombo_Changed);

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
