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

#include "EditorAssetPacks.h"
#include "EditorBaseClasses.h"
#include "EditorUserClassDefinitionManager.h"
#include "impl/tinyXML/tinyxml.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <queue>
#include <algorithm>

//--------------------------------------------------------------------
// SINGLETON & HELPERS
//--------------------------------------------------------------------

cEditorAssetPacks& cEditorAssetPacks::Get()
{
	static cEditorAssetPacks sInstance;
	return sInstance;
}

cEditorAssetPacks::cEditorAssetPacks()
{
	mbAmfpEnabled = false;
	mbCustomPackEnabled = false;
	msCustomPackName = _W("Pack");
	mbHideIncompatibleEntities = true;
}

tWString cEditorAssetPacks::NormalizeFolder(const tWString& asDir)
{
	if(asDir.empty()) return _W("");
	tWString s = cString::ReplaceCharToW(asDir, _W("\\"), _W("/"));
	while(s.size() > 1 && s[s.size() - 1] == _W('/'))
		s.erase(s.size() - 1);
	return cString::AddSlashAtEndW(s);
}

bool cEditorAssetPacks::PathStartsWithFolder(const tWString& asFullPath, const tWString& asFolder)
{
	if(asFullPath.empty() || asFolder.empty()) return false;
	tWString sFull = cString::ToLowerCaseW(cString::ReplaceCharToW(asFullPath, _W("\\"), _W("/")));
	tWString sRoot = cString::ToLowerCaseW(NormalizeFolder(asFolder));
	if(sFull.size() < sRoot.size()) return false;
	return sFull.compare(0, sRoot.size(), sRoot) == 0;
}

void cEditorAssetPacks::EnsureParentFoldersExist(const tWString& asFilePath)
{
	tWString sNorm = cString::ReplaceCharToW(asFilePath, _W("\\"), _W("/"));
	size_t lSlash = sNorm.find_last_of(_W('/'));
	if(lSlash == tWString::npos || lSlash == 0) return;

	tWString sDir = sNorm.substr(0, lSlash);
	if(cPlatform::FolderExists(sDir)) return;

	// Create progressively from first separator
	size_t lStart = 1;
#ifdef WIN32
	if(sDir.size() >= 3 && sDir[1] == _W(':')) lStart = 3;
#endif
	for(size_t pos = sDir.find(_W('/'), lStart); ; pos = sDir.find(_W('/'), pos + 1))
	{
		tWString sPart = (pos == tWString::npos) ? sDir : sDir.substr(0, pos);
		if(!sPart.empty() && !cPlatform::FolderExists(sPart))
			cPlatform::CreateFolder(sPart);
		if(pos == tWString::npos) break;
	}
}

bool cEditorAssetPacks::CopyBinaryFile(const tWString& asSrc, const tWString& asDst)
{
	if(asSrc.empty() || asDst.empty()) return false;
	EnsureParentFoldersExist(asDst);

	FILE* pIn = cPlatform::OpenFile(asSrc, _W("rb"));
	if(pIn == NULL) return false;

	FILE* pOut = cPlatform::OpenFile(asDst, _W("wb"));
	if(pOut == NULL)
	{
		fclose(pIn);
		return false;
	}

	char buf[16384];
	size_t nRead = 0;
	bool bOk = true;
	while((nRead = fread(buf, 1, sizeof(buf), pIn)) > 0)
	{
		if(fwrite(buf, 1, nRead, pOut) != nRead)
		{
			bOk = false;
			break;
		}
	}

	fclose(pOut);
	fclose(pIn);
	return bOk;
}

//--------------------------------------------------------------------
// PACK CONFIGURATION & AUTO-DETECTION
//--------------------------------------------------------------------

void cEditorAssetPacks::SetTddWorkingDir(const tWString& asDir)
{
	msTddWorkingDir = NormalizeFolder(asDir);
}

void cEditorAssetPacks::SetAmfpDir(const tWString& asDir)
{
	tWString sNorm = NormalizeFolder(asDir);
	if(msAmfpDir != sNorm)
	{
		msAmfpDir = sNorm;
		ClearCompatibilityCache();
	}
}

bool cEditorAssetPacks::IsAmfpActive() const
{
	return mbAmfpEnabled && IsValidAssetPackRoot(msAmfpDir, msTddWorkingDir);
}

void cEditorAssetPacks::SetCustomPackDir(const tWString& asDir)
{
	tWString sNorm = NormalizeFolder(asDir);
	if(msCustomPackDir != sNorm)
	{
		msCustomPackDir = sNorm;
		ClearCompatibilityCache();
	}
}

void cEditorAssetPacks::SetCustomPackName(const tWString& asName)
{
	msCustomPackName = asName.empty() ? _W("Pack") : asName;
}

bool cEditorAssetPacks::IsCustomPackActive() const
{
	return mbCustomPackEnabled && IsValidAssetPackRoot(msCustomPackDir, msTddWorkingDir);
}

bool cEditorAssetPacks::IsValidAssetPackRoot(const tWString& asDir, const tWString& asExcludeDir)
{
	if(asDir.empty()) return false;
	tWString sNorm = NormalizeFolder(asDir);
	if(!cPlatform::FolderExists(sNorm)) return false;

	if(!asExcludeDir.empty())
	{
		tWString sExcl = NormalizeFolder(asExcludeDir);
		if(cString::ToLowerCaseW(sNorm) == cString::ToLowerCaseW(sExcl))
			return false;
	}

	return cPlatform::FolderExists(sNorm + _W("static_objects")) ||
		   cPlatform::FolderExists(sNorm + _W("entities")) ||
		   cPlatform::FolderExists(sNorm + _W("textures")) ||
		   cPlatform::FolderExists(sNorm + _W("sounds")) ||
		   cPlatform::FolderExists(sNorm + _W("particles"));
}

tWString cEditorAssetPacks::AutoDetectAmfpPath(const tWString& asTddDir)
{
	std::vector<tWString> vCandidates;

	// 1. Check sibling folders next to Amnesia: The Dark Descent (handles Heroic, GOG, Steam, custom drives!)
	if(!asTddDir.empty())
	{
		tWString sTdd = cString::ReplaceCharToW(asTddDir, _W("\\"), _W("/"));
		while(sTdd.size() > 1 && sTdd[sTdd.size() - 1] == _W('/'))
			sTdd.erase(sTdd.size() - 1);
		size_t lSlash = sTdd.find_last_of(_W('/'));
		if(lSlash != tWString::npos && lSlash > 0)
		{
			tWString sParent = sTdd.substr(0, lSlash + 1);
			vCandidates.push_back(sParent + _W("Amnesia - A Machine for Pigs"));
			vCandidates.push_back(sParent + _W("Amnesia A Machine for Pigs"));
			vCandidates.push_back(sParent + _W("Amnesia_A_Machine_for_Pigs"));
			vCandidates.push_back(sParent + _W("AmnesiaAMachineForPigs"));
			vCandidates.push_back(sParent + _W("Amnesia - A Machine for Pigs/game"));
			vCandidates.push_back(sParent + _W("Amnesia A Machine for Pigs/game"));
		}
	}

#ifdef WIN32
	vCandidates.push_back(_W("C:/Program Files (x86)/Steam/steamapps/common/Amnesia A Machine for Pigs"));
	vCandidates.push_back(_W("C:/Program Files/Steam/steamapps/common/Amnesia A Machine for Pigs"));
	vCandidates.push_back(_W("D:/SteamLibrary/steamapps/common/Amnesia A Machine for Pigs"));
	vCandidates.push_back(_W("C:/GOG Games/Amnesia - A Machine for Pigs"));
	vCandidates.push_back(_W("C:/GOG Games/Amnesia A Machine for Pigs"));
	vCandidates.push_back(_W("C:/Program Files/Epic Games/AmnesiaAMachineForPigs"));
	vCandidates.push_back(_W("C:/Program Files (x86)/Epic Games/AmnesiaAMachineForPigs"));
#else
	const char* pHome = getenv("HOME");
	if(pHome && pHome[0] != '\0')
	{
		tWString sHome = cString::AddSlashAtEndW(cString::To16Char(pHome));
		vCandidates.push_back(sHome + _W(".local/share/Steam/steamapps/common/Amnesia A Machine for Pigs"));
		vCandidates.push_back(sHome + _W(".steam/steam/steamapps/common/Amnesia A Machine for Pigs"));
		vCandidates.push_back(sHome + _W(".var/app/com.valvesoftware.Steam/.local/share/Steam/steamapps/common/Amnesia A Machine for Pigs"));
		vCandidates.push_back(sHome + _W("GOG Games/Amnesia A Machine for Pigs/game"));
		vCandidates.push_back(sHome + _W("GOG Games/Amnesia - A Machine for Pigs/game"));
		vCandidates.push_back(sHome + _W("GOG Games/Amnesia A Machine for Pigs"));
		vCandidates.push_back(sHome + _W("Games/Heroic/Amnesia - A Machine for Pigs"));
		vCandidates.push_back(sHome + _W("Games/Heroic/Amnesia A Machine for Pigs"));
	}
#endif

	for(size_t i = 0; i < vCandidates.size(); ++i)
	{
		// GOG Linux installs sometimes nest game assets under a "game/" subfolder
		tWString sCand = vCandidates[i];
		if(IsValidAssetPackRoot(sCand, asTddDir))
			return NormalizeFolder(sCand);
		tWString sNested = NormalizeFolder(sCand) + _W("game/");
		if(IsValidAssetPackRoot(sNested, asTddDir))
			return sNested;
	}

	return _W("");
}

//--------------------------------------------------------------------
// NON-DESTRUCTIVE RESOURCE REGISTRATION
//--------------------------------------------------------------------

void cEditorAssetPacks::RegisterEnabledPackResources(cResources* apResources)
{
	if(apResources == NULL) return;

	// ONLY register pure asset subdirectories (never pack root!) so TDD's materials.cfg,
	// EntityTypes.cfg, AreaTypes.cfg, resources.cfg, and core configs are NEVER shadowed.
	static const wchar_t* kAssetSubDirs[] = {
		L"static_objects",
		L"entities",
		L"textures",
		L"sounds",
		L"particles",
		L"billboards",
		L"lights",
		L"models"
	};

	auto RegisterPack = [&](const tWString& asRoot, const char* asLabel)
	{
		tWString sNorm = NormalizeFolder(asRoot);
		int lCount = 0;
		for(size_t i = 0; i < sizeof(kAssetSubDirs) / sizeof(kAssetSubDirs[0]); ++i)
		{
			tWString sSub = sNorm + kAssetSubDirs[i];
			if(cPlatform::FolderExists(sSub))
			{
				apResources->AddResourceDir(cString::AddSlashAtEndW(sSub), true);
				++lCount;
			}
		}
		Log("HPL2_Toolhub AssetPacks: Registered %d asset folders from %s (%ls)\n", lCount, asLabel, sNorm.c_str());
	};

	if(IsAmfpActive())
	{
		RegisterPack(msAmfpDir, "AMFP");

		tWString sConvEnts = GetConvertedEntitiesDir();
		if(!sConvEnts.empty() && cPlatform::FolderExists(sConvEnts))
		{
			apResources->AddResourceDir(sConvEnts, true);
			Log("HPL2_Toolhub AssetPacks: Registered converted AMFP entities dir (%ls)\n", sConvEnts.c_str());
		}
	}

	if(IsCustomPackActive())
		RegisterPack(msCustomPackDir, cString::To8Char(msCustomPackName).c_str());
}

//--------------------------------------------------------------------

void cEditorAssetPacks::GetPackSubDirs(int alDirCategory, std::vector<sAssetPackDirEntry>& avOut) const
{
	avOut.clear();

	tWString sSub;
	switch(alDirCategory)
	{
	case eDir_StaticObjects: sSub = _W("static_objects/"); break;
	case eDir_Entities:      sSub = _W("entities/"); break;
	case eDir_Sounds:        sSub = _W("sounds/"); break;
	case eDir_Particles:     sSub = _W("particles/"); break;
	case eDir_Decals:        sSub = _W("textures/decals/"); break;
	case eDir_Billboards:    sSub = _W("billboards/"); break;
	case eDir_Lights:        sSub = _W("lights/"); break;
	default:                 return;
	}

	if(IsAmfpActive())
	{
		tWString sFull = NormalizeFolder(msAmfpDir) + sSub;
		if(cPlatform::FolderExists(sFull))
		{
			sAssetPackDirEntry e;
			e.msDir = sFull;
			e.mSource = eAssetPackSource_AMFP;
			e.msTag = _W("[M] ");
			e.msCompactTag = _W("");
			e.mbAlwaysPrefix = false;
			avOut.push_back(e);
		}

		// Also surface converted AMFP entities (e.g. ManPig -> Enemy_Grunt, PhoneBox -> Object)
		if(alDirCategory == eDir_Entities && HasConvertedEntities())
		{
			sAssetPackDirEntry eConv;
			eConv.msDir = GetConvertedEntitiesDir();
			eConv.mSource = eAssetPackSource_AMFP;
			eConv.msTag = _W("[M*] ");
			eConv.msCompactTag = _W("* ");
			eConv.mbAlwaysPrefix = true;
			avOut.push_back(eConv);
		}
	}

	if(IsCustomPackActive())
	{
		tWString sFull = NormalizeFolder(msCustomPackDir) + sSub;
		if(cPlatform::FolderExists(sFull))
		{
			sAssetPackDirEntry e;
			e.msDir = sFull;
			e.mSource = eAssetPackSource_Extra;
			e.msTag = _W("[P] ");
			e.msCompactTag = _W("");
			e.mbAlwaysPrefix = false;
			avOut.push_back(e);
		}
	}
}

//--------------------------------------------------------------------

eAssetPackSource cEditorAssetPacks::ClassifyPath(const tWString& asFullPath) const
{
	if(IsAmfpActive())
	{
		if(PathStartsWithFolder(asFullPath, msAmfpDir))
			return eAssetPackSource_AMFP;
		tWString sConvRoot = GetConvertedRootDir();
		if(!sConvRoot.empty() && PathStartsWithFolder(asFullPath, sConvRoot))
			return eAssetPackSource_AMFP;
	}
	if(IsCustomPackActive() && PathStartsWithFolder(asFullPath, msCustomPackDir))
		return eAssetPackSource_Extra;
	return eAssetPackSource_TDD;
}

bool cEditorAssetPacks::IsPathInExternalPack(const tWString& asFullPath, eAssetPackSource* apOutSource, tWString* apOutPackRoot) const
{
	if(IsAmfpActive())
	{
		if(PathStartsWithFolder(asFullPath, msAmfpDir))
		{
			if(apOutSource) *apOutSource = eAssetPackSource_AMFP;
			if(apOutPackRoot) *apOutPackRoot = NormalizeFolder(msAmfpDir);
			return true;
		}
		tWString sConvRoot = GetConvertedRootDir();
		if(!sConvRoot.empty() && PathStartsWithFolder(asFullPath, sConvRoot))
		{
			if(apOutSource) *apOutSource = eAssetPackSource_AMFP;
			if(apOutPackRoot) *apOutPackRoot = sConvRoot;
			return true;
		}
	}
	if(IsCustomPackActive() && PathStartsWithFolder(asFullPath, msCustomPackDir))
	{
		if(apOutSource) *apOutSource = eAssetPackSource_Extra;
		if(apOutPackRoot) *apOutPackRoot = NormalizeFolder(msCustomPackDir);
		return true;
	}
	return false;
}

//--------------------------------------------------------------------
// SMART TDD ENTITY COMPATIBILITY CHECKER
//--------------------------------------------------------------------

void cEditorAssetPacks::ClearCompatibilityCache()
{
	mmapEntityCompatCache.clear();
}

bool cEditorAssetPacks::IsEntityCompatibleWithTDD(iEditorBase* apEditor, const tWString& asEntFullPath, tString* apOutEntityType)
{
	if(asEntFullPath.empty()) return true;
	if(apEditor == NULL || apEditor->GetEngine() == NULL || apEditor->GetClassDefinitionManager() == NULL)
		return true; // Do not poison compatibility cache when editor class defs aren't loaded yet!

	std::map<tWString, sEntCompatInfo>::const_iterator it = mmapEntityCompatCache.find(asEntFullPath);
	if(it != mmapEntityCompatCache.end())
	{
		if(apOutEntityType) *apOutEntityType = it->second.msEntityType;
		return it->second.mbCompatible;
	}

	sEntCompatInfo info;
	info.mbCompatible = true;
	info.msEntityType = "";

	if(apEditor && apEditor->GetEngine())
	{
		iXmlDocument* pDoc = apEditor->GetEngine()->GetResources()->GetLowLevel()->CreateXmlDocument();
		if(pDoc)
		{
			if(pDoc->CreateFromFile(asEntFullPath))
			{
				cXmlElement* pUserVars = pDoc->GetFirstElement("UserDefinedVariables");
				if(pUserVars)
				{
					tString sType = pUserVars->GetAttributeString("EntityType", "");
					info.msEntityType = sType;

					if(!sType.empty() && apEditor->GetClassDefinitionManager())
					{
						cEditorUserClassDefinition* pDef = apEditor->GetClassDefinitionManager()->GetDefinition(eUserClassDefinition_Entity);
						if(pDef)
						{
							// Check if TDD's EntityTypes.cfg defines this EntityType!
							info.mbCompatible = (pDef->GetType(sType) != NULL);
						}
					}
				}
			}
			hplDelete(pDoc);
		}
	}

	mmapEntityCompatCache[asEntFullPath] = info;
	if(apOutEntityType) *apOutEntityType = info.msEntityType;
	return info.mbCompatible;
}

//--------------------------------------------------------------------
// NON-DESTRUCTIVE AMFP-TO-TDD ENTITY CONVERTER
//--------------------------------------------------------------------

namespace
{
	static void CollectFilesByMaskRecursive(const tWString& asDir, const tWString& asMask, std::vector<tWString>& avOut, int alDepth = 0)
	{
		if(alDepth > 8 || !cPlatform::FolderExists(asDir)) return;
		tWString sNorm = cString::AddSlashAtEndW(cString::ReplaceCharToW(asDir, _W("\\"), _W("/")));

		tWStringList lstFiles;
		cPlatform::FindFilesInDir(lstFiles, sNorm, asMask, false);
		for(tWStringListIt it = lstFiles.begin(); it != lstFiles.end(); ++it)
			avOut.push_back(sNorm + *it);

		tWStringList lstDirs;
		cPlatform::FindFoldersInDir(lstDirs, sNorm, false, false);
		for(tWStringListIt it = lstDirs.begin(); it != lstDirs.end(); ++it)
		{
			if(it->empty() || (*it)[0] == _W('.')) continue;
			CollectFilesByMaskRecursive(sNorm + *it, asMask, avOut, alDepth + 1);
		}
	}

	static void RemoveDirectoryRecursive(const tWString& asDir, int alDepth = 0)
	{
		if(alDepth > 8 || !cPlatform::FolderExists(asDir)) return;
		tWString sNorm = cString::AddSlashAtEndW(cString::ReplaceCharToW(asDir, _W("\\"), _W("/")));

		tWStringList lstFiles;
		cPlatform::FindFilesInDir(lstFiles, sNorm, _W("*"), false);
		for(tWStringListIt it = lstFiles.begin(); it != lstFiles.end(); ++it)
			cPlatform::RemoveFile(sNorm + *it);

		tWStringList lstDirs;
		cPlatform::FindFoldersInDir(lstDirs, sNorm, false, false);
		for(tWStringListIt it = lstDirs.begin(); it != lstDirs.end(); ++it)
		{
			if(it->empty() || *it == _W(".") || *it == _W("..")) continue;
			RemoveDirectoryRecursive(sNorm + *it, alDepth + 1);
		}
		cPlatform::RemoveFolder(sNorm, true, false);
	}

	static tWString TryMeshOrAnimFallback(const tWString& asCandidate)
	{
		if(cPlatform::FileExists(asCandidate)) return asCandidate;
		tWString sExt = cString::ToLowerCaseW(cString::GetFileExtW(asCandidate));
		if(sExt == _W("dae"))
		{
			tWString sMsh = cString::SetFileExtW(asCandidate, _W("msh"));
			if(cPlatform::FileExists(sMsh)) return sMsh;
		}
		else if(sExt == _W("dae_anim"))
		{
			tWString sAnm = cString::SetFileExtW(asCandidate, _W("anm"));
			if(cPlatform::FileExists(sAnm)) return sAnm;
		}
		return _W("");
	}

	static tString ResolveAmfpRelativePath(const tString& asRawRef, const tWString& asSrcDir, const tWString& asAmfpRoot)
	{
		if(asRawRef.empty()) return "";
		tString sNorm = cString::ReplaceCharTo(asRawRef, "\\", "/");
		tWString sW = cString::To16Char(sNorm);
		tWString sAmfpNorm = cString::AddSlashAtEndW(cString::ReplaceCharToW(asAmfpRoot, _W("\\"), _W("/")));
		tWString sSrcNorm = cString::AddSlashAtEndW(cString::ReplaceCharToW(asSrcDir, _W("\\"), _W("/")));

		tWString sFound;
		if((sFound = TryMeshOrAnimFallback(sAmfpNorm + sW)).empty())
		if((sFound = TryMeshOrAnimFallback(sSrcNorm + sW)).empty())
		if((sFound = TryMeshOrAnimFallback(sSrcNorm + cString::GetFileNameW(sW))).empty())
		if((sFound = TryMeshOrAnimFallback(sSrcNorm + _W("animations/") + cString::GetFileNameW(sW))).empty())
			sFound = TryMeshOrAnimFallback(sW);

		if(!sFound.empty())
		{
			tWString sFoundNorm = cString::ReplaceCharToW(sFound, _W("\\"), _W("/"));
			if(sFoundNorm.size() > sAmfpNorm.size() &&
			   cString::ToLowerCaseW(sFoundNorm.substr(0, sAmfpNorm.size())) == cString::ToLowerCaseW(sAmfpNorm))
			{
				return cString::To8Char(sFoundNorm.substr(sAmfpNorm.size()));
			}
		}
		return sNorm;
	}

	static void EnsureUserVarDefault(TiXmlElement* apUserVars, const char* asName, const char* asDefaultVal)
	{
		if(apUserVars == NULL || asName == NULL) return;
		for(TiXmlElement* pV = apUserVars->FirstChildElement("Var"); pV; pV = pV->NextSiblingElement("Var"))
		{
			const char* szN = pV->Attribute("Name");
			if(szN && strcmp(szN, asName) == 0)
				return; // Keep AMFP's existing value!
		}
		TiXmlElement* pNew = new TiXmlElement("Var");
		pNew->SetAttribute("Name", asName);
		pNew->SetAttribute("Value", asDefaultVal);
		apUserVars->LinkEndChild(pNew);
	}

	static void EnsureGruntAnimationMappings(TiXmlElement* apAnims)
	{
		if(apAnims == NULL) return;

		struct sAnimRec
		{
			tString msName;
			tString msLow;
			tString msFile;
			tString msSpeed;
			tString msEventTime;
			tString msEventAction;
		};
		std::vector<sAnimRec> vAnims;
		std::set<tString> setNamesLow;

		for(TiXmlElement* pA = apAnims->FirstChildElement("Animation"); pA; pA = pA->NextSiblingElement("Animation"))
		{
			sAnimRec r;
			r.msName = pA->Attribute("Name") ? pA->Attribute("Name") : "";
			r.msLow = cString::ToLowerCase(r.msName);
			r.msFile = pA->Attribute("File") ? pA->Attribute("File") : "";
			r.msSpeed = pA->Attribute("Speed") ? pA->Attribute("Speed") : "1";
			r.msEventTime = pA->Attribute("SpecialEventTime") ? pA->Attribute("SpecialEventTime") : "0";
			r.msEventAction = pA->Attribute("SpecialEventAction") ? pA->Attribute("SpecialEventAction") : "None";
			if(!r.msFile.empty())
			{
				vAnims.push_back(r);
				setNamesLow.insert(r.msLow);
			}
		}
		if(vAnims.empty()) return;

		auto FindBestAnim = [&](const char* asKey1, const char* asKey2 = NULL, const char* asKey3 = NULL) -> const sAnimRec*
		{
			const char* keys[3] = { asKey1, asKey2, asKey3 };
			for(int k = 0; k < 3; ++k)
			{
				if(keys[k] == NULL) continue;
				tString sK(keys[k]);
				// Prefer biped variants first when ManPig has both biped & quadruped
				for(size_t i = 0; i < vAnims.size(); ++i)
				{
					if(vAnims[i].msLow.find(sK) != tString::npos && vAnims[i].msLow.find("quad") == tString::npos)
						return &vAnims[i];
				}
				for(size_t i = 0; i < vAnims.size(); ++i)
				{
					if(vAnims[i].msLow.find(sK) != tString::npos)
						return &vAnims[i];
				}
			}
			return &vAnims[0];
		};

		auto AddAliasIfMissing = [&](const char* asTargetName, const sAnimRec* apSrc)
		{
			if(apSrc == NULL) return;
			tString sLow = cString::ToLowerCase(asTargetName);
			if(setNamesLow.count(sLow) > 0) return;

			TiXmlElement* pAlias = new TiXmlElement("Animation");
			pAlias->SetAttribute("Name", asTargetName);
			pAlias->SetAttribute("File", apSrc->msFile.c_str());
			pAlias->SetAttribute("Speed", apSrc->msSpeed.c_str());
			pAlias->SetAttribute("SpecialEventTime", apSrc->msEventTime.c_str());
			pAlias->SetAttribute("SpecialEventAction", apSrc->msEventAction.c_str());
			apAnims->LinkEndChild(pAlias);
			setNamesLow.insert(sLow);
		};

		const sAnimRec* pIdle   = FindBestAnim("idle", "stand");
		const sAnimRec* pWalk   = FindBestAnim("walk", "patrol", "idle");
		const sAnimRec* pRun    = FindBestAnim("run", "charge", "walk");
		const sAnimRec* pNotice = FindBestAnim("notice", "alert", "idle");
		const sAnimRec* pAtk1   = FindBestAnim("attack", "swing", "claw");
		const sAnimRec* pAtk2   = FindBestAnim("attack2", "swing2", "attack");
		const sAnimRec* pBreak  = FindBestAnim("break", "door", "attack");
		const sAnimRec* pFlinch = FindBestAnim("flinch", "hurt", "notice");
		const sAnimRec* pDead   = FindBestAnim("dead", "death", "idle");

		AddAliasIfMissing("Idle",         pIdle);
		AddAliasIfMissing("Walk",         pWalk);
		AddAliasIfMissing("Run",          pRun);
		AddAliasIfMissing("IdleExtra1",   FindBestAnim("idle_extra", "extra", "idle"));
		AddAliasIfMissing("IdleExtra2",   FindBestAnim("idle_extra2", "idle_extra", "idle"));
		AddAliasIfMissing("IdleExtra3",   FindBestAnim("idle_extra3", "idle_extra", "idle"));
		AddAliasIfMissing("Notice1",      pNotice);
		AddAliasIfMissing("Notice2",      pNotice);
		AddAliasIfMissing("SwingClaws01", pAtk1);
		AddAliasIfMissing("SwingClaws02", pAtk2);
		AddAliasIfMissing("SwingLaunch",  pAtk1);
		AddAliasIfMissing("BreakDoor",    pBreak);
		AddAliasIfMissing("Flinch",       pFlinch);
		AddAliasIfMissing("Dead",         pDead);
	}
}

tWString cEditorAssetPacks::GetConvertedRootDir() const
{
	if(msTddWorkingDir.empty()) return _W("");
	return NormalizeFolder(msTddWorkingDir) + _W("toolhub_amfp_converted/");
}

tWString cEditorAssetPacks::GetConvertedEntitiesDir() const
{
	tWString sRoot = GetConvertedRootDir();
	if(sRoot.empty()) return _W("");
	return sRoot + _W("entities/");
}

bool cEditorAssetPacks::HasConvertedEntities() const
{
	tWString sDir = GetConvertedEntitiesDir();
	if(sDir.empty() || !cPlatform::FolderExists(sDir)) return false;
	std::vector<tWString> vEnts;
	CollectFilesByMaskRecursive(sDir, _W("*.ent"), vEnts);
	return !vEnts.empty();
}

void cEditorAssetPacks::ScanAmfpStats(iEditorBase* apEditor, sAmfpScanStats& aOutStats)
{
	aOutStats = sAmfpScanStats();
	if(!IsAmfpActive()) return;

	tWString sAmfpNorm = NormalizeFolder(msAmfpDir);
	std::vector<tWString> vTmp;

	CollectFilesByMaskRecursive(sAmfpNorm + _W("static_objects/"), _W("*.dae"), vTmp);
	aOutStats.mlStaticObjects = (int)vTmp.size();

	vTmp.clear();
	CollectFilesByMaskRecursive(sAmfpNorm + _W("entities/"), _W("*.ent"), vTmp);
	for(size_t i = 0; i < vTmp.size(); ++i)
	{
		if(IsEntityCompatibleWithTDD(apEditor, vTmp[i]))
			aOutStats.mlCompatibleEntities++;
		else
			aOutStats.mlIncompatibleEntities++;
	}

	vTmp.clear();
	tWString sConvDir = GetConvertedEntitiesDir();
	if(!sConvDir.empty() && cPlatform::FolderExists(sConvDir))
		CollectFilesByMaskRecursive(sConvDir, _W("*.ent"), vTmp);
	aOutStats.mlConvertedEntities = (int)vTmp.size();

	vTmp.clear();
	CollectFilesByMaskRecursive(sAmfpNorm + _W("sounds/"), _W("*.snt"), vTmp);
	aOutStats.mlSounds = (int)vTmp.size();

	vTmp.clear();
	CollectFilesByMaskRecursive(sAmfpNorm + _W("particles/"), _W("*.ps"), vTmp);
	aOutStats.mlParticles = (int)vTmp.size();
}

bool cEditorAssetPacks::ConvertIncompatibleAmfpEntities(iEditorBase* apEditor, sAmfpConvertReport& aOutReport)
{
	aOutReport = sAmfpConvertReport();
	if(!IsAmfpActive())
	{
		aOutReport.msSummary = _W("Enable & point to a valid AMFP folder first.");
		return false;
	}

	tWString sAmfpNorm = NormalizeFolder(msAmfpDir);
	tWString sAmfpEnts = sAmfpNorm + _W("entities/");
	tWString sConvEnts = GetConvertedEntitiesDir();
	if(sConvEnts.empty())
	{
		aOutReport.msSummary = _W("Working directory unavailable for converted cache.");
		return false;
	}

	std::vector<tWString> vEntFiles;
	CollectFilesByMaskRecursive(sAmfpEnts, _W("*.ent"), vEntFiles);
	aOutReport.mlScanned = (int)vEntFiles.size();

	for(size_t i = 0; i < vEntFiles.size(); ++i)
	{
		const tWString& sSrcEnt = vEntFiles[i];
		tString sEntType;
		if(IsEntityCompatibleWithTDD(apEditor, sSrcEnt, &sEntType))
		{
			aOutReport.mlSkippedAlreadyCompat++;
			continue;
		}

		TiXmlDocument doc;
		FILE* fpIn = cPlatform::OpenFile(sSrcEnt, _W("rb"));
		if(fpIn == NULL) { aOutReport.mlFailed++; continue; }
		bool bLoaded = doc.LoadFile(fpIn);
		fclose(fpIn);
		if(!bLoaded) { aOutReport.mlFailed++; continue; }

		TiXmlElement* pRoot = doc.FirstChildElement("Entity");
		if(pRoot == NULL) { aOutReport.mlFailed++; continue; }

		tWString sSrcDir = cString::GetFilePathW(sSrcEnt);
		TiXmlElement* pModelData = pRoot->FirstChildElement("ModelData");
		TiXmlElement* pUserVars = pRoot->FirstChildElement("UserDefinedVariables");
		if(pUserVars == NULL)
		{
			pUserVars = new TiXmlElement("UserDefinedVariables");
			pRoot->LinkEndChild(pUserVars);
		}

		// 1. Rewrite <Mesh Filename="..."> and <Animation File="..."> to unambiguous AMFP-relative paths
		if(pModelData)
		{
			if(TiXmlElement* pMesh = pModelData->FirstChildElement("Mesh"))
			{
				if(const char* szMesh = pMesh->Attribute("Filename"))
				{
					if(szMesh[0])
					{
						tString sFixed = ResolveAmfpRelativePath(szMesh, sSrcDir, sAmfpNorm);
						pMesh->SetAttribute("Filename", sFixed.c_str());
					}
				}
			}

			if(TiXmlElement* pAnims = pModelData->FirstChildElement("Animations"))
			{
				for(TiXmlElement* pA = pAnims->FirstChildElement("Animation"); pA; pA = pA->NextSiblingElement("Animation"))
				{
					if(const char* szAnim = pA->Attribute("File"))
					{
						if(szAnim[0])
						{
							tString sFixed = ResolveAmfpRelativePath(szAnim, sSrcDir, sAmfpNorm);
							pA->SetAttribute("File", sFixed.c_str());
						}
					}
				}
			}
		}

		// 2. Convert incompatible EntityType -> TDD equivalent
		tString sTypeLow = cString::ToLowerCase(sEntType);
		bool bIsEnemy = (sTypeLow.find("enemy") != tString::npos ||
						 sTypeLow.find("manpig") != tString::npos ||
						 sTypeLow.find("tesla") != tString::npos ||
						 sTypeLow.find("child") != tString::npos);

		if(bIsEnemy)
		{
			pUserVars->SetAttribute("EntityType", "Enemy_Grunt");
			pUserVars->SetAttribute("EntitySubType", "");

			// Ensure essential Enemy_Grunt vars exist without clobbering AMFP's tuned values
			EnsureUserVarDefault(pUserVars, "Health", "100");
			EnsureUserVarDefault(pUserVars, "Toughness", "0");
			EnsureUserVarDefault(pUserVars, "SightRange", "20");
			EnsureUserVarDefault(pUserVars, "DarknessSightRange", "5");
			EnsureUserVarDefault(pUserVars, "HearVolume", "0.55");
			EnsureUserVarDefault(pUserVars, "FOV", "120");
			EnsureUserVarDefault(pUserVars, "FOVXMul", "1");
			EnsureUserVarDefault(pUserVars, "ActivationDistance", "40");
			EnsureUserVarDefault(pUserVars, "AutoRemoveAtPathEnd", "true");
			EnsureUserVarDefault(pUserVars, "Walk_ForwardSpeed", "1.3");
			EnsureUserVarDefault(pUserVars, "Walk_BackwardSpeed", "0.4");
			EnsureUserVarDefault(pUserVars, "Walk_ForwardAcc", "2");
			EnsureUserVarDefault(pUserVars, "Walk_ForwardDeacc", "18");
			EnsureUserVarDefault(pUserVars, "Run_ForwardSpeed", "5.2");
			EnsureUserVarDefault(pUserVars, "Run_BackwardSpeed", "2");
			EnsureUserVarDefault(pUserVars, "Run_ForwardAcc", "4");
			EnsureUserVarDefault(pUserVars, "Run_ForwardDeacc", "8");
			EnsureUserVarDefault(pUserVars, "TurnSpeedMul", "6");
			EnsureUserVarDefault(pUserVars, "TurnMaxSpeed", "12");
			EnsureUserVarDefault(pUserVars, "TurnMinBreakAngle", "10");
			EnsureUserVarDefault(pUserVars, "TurnBreakMul", "2");
			EnsureUserVarDefault(pUserVars, "MoveSpeedAnimMul", "1.2");
			EnsureUserVarDefault(pUserVars, "StoppedToWalkSpeed", "0.15");
			EnsureUserVarDefault(pUserVars, "WalkToStoppedSpeed", "0.1");
			EnsureUserVarDefault(pUserVars, "WalkToRunSpeed", "3.2");
			EnsureUserVarDefault(pUserVars, "RunToWalkSpeed", "2.8");
			EnsureUserVarDefault(pUserVars, "Body_Mass", "50");
			EnsureUserVarDefault(pUserVars, "Body_Size", "0.9 1.8 0.9");
			EnsureUserVarDefault(pUserVars, "Body_MaxStepSize", "0.5");
			EnsureUserVarDefault(pUserVars, "Body_StepClimbSpeed", "6");
			EnsureUserVarDefault(pUserVars, "AttackNormalDamageRange", "1.9");
			EnsureUserVarDefault(pUserVars, "AttackNormalMinDamage", "20");
			EnsureUserVarDefault(pUserVars, "AttackNormalMaxDamage", "35");
			EnsureUserVarDefault(pUserVars, "AttackNormalForce", "30");
			EnsureUserVarDefault(pUserVars, "AttackNormalMaxImpulse", "5");
			EnsureUserVarDefault(pUserVars, "AttackNormalHitSpeed", "3");
			EnsureUserVarDefault(pUserVars, "AttackNormalHitHeight", "0.2");
			EnsureUserVarDefault(pUserVars, "AttackNormalBreakDoor", "true");
			EnsureUserVarDefault(pUserVars, "AlertToHuntDistance", "9");
			EnsureUserVarDefault(pUserVars, "AlertToInstantHuntDistance", "2.5");
			EnsureUserVarDefault(pUserVars, "HuntPauseMinTime", "2");
			EnsureUserVarDefault(pUserVars, "HuntPauseMaxTime", "4.5");
			EnsureUserVarDefault(pUserVars, "IdleExtraTimeMin", "2");
			EnsureUserVarDefault(pUserVars, "IdleExtraTimeMax", "6");
			EnsureUserVarDefault(pUserVars, "IdleExtraNum", "3");

			if(pModelData)
				EnsureGruntAnimationMappings(pModelData->FirstChildElement("Animations"));
		}
		else
		{
			bool bHasHinge = false;
			bool bHasBody = false;
			if(pModelData)
			{
				if(TiXmlElement* pJoints = pModelData->FirstChildElement("Joints"))
					bHasHinge = (pJoints->FirstChildElement("JointHinge") != NULL);
				if(TiXmlElement* pBodies = pModelData->FirstChildElement("Bodies"))
					bHasBody = (pBodies->FirstChildElement("Body") != NULL);
			}

			if(bHasHinge)
			{
				pUserVars->SetAttribute("EntityType", "SwingDoor");
				pUserVars->SetAttribute("EntitySubType", "");
			}
			else if(bHasBody)
			{
				pUserVars->SetAttribute("EntityType", "Object");
				pUserVars->SetAttribute("EntitySubType", "Static");
			}
			else
			{
				pUserVars->SetAttribute("EntityType", "StaticProp");
				pUserVars->SetAttribute("EntitySubType", "");
			}
		}

		// 3. Write into <TDD>/toolhub_amfp_converted/entities/<same_rel_path>
		tWString sRelPath = sSrcEnt.substr(sAmfpEnts.size());
		tWString sDstEnt = sConvEnts + sRelPath;
		EnsureParentFoldersExist(sDstEnt);

		FILE* fpOut = cPlatform::OpenFile(sDstEnt, _W("wb"));
		if(fpOut == NULL) { aOutReport.mlFailed++; continue; }
		bool bSaved = doc.SaveFile(fpOut);
		fclose(fpOut);
		if(!bSaved)
		{
			aOutReport.mlFailed++;
		}
		else
		{
			if(bIsEnemy) aOutReport.mlEnemiesConverted++;
			else aOutReport.mlPropsConverted++;
		}
	}

	ClearCompatibilityCache();

	// Delete any stale cached .enp files for converted AMFP folders so the browser re-indexes cleanly!
	if(apEditor)
	{
		tWString sTempDir = cString::AddSlashAtEndW(apEditor->GetTempDir());
		if(cPlatform::FolderExists(sTempDir))
		{
			tWStringList lstCaches;
			cPlatform::FindFilesInDir(lstCaches, sTempDir, _W("amfp_conv_*.enp"), false);
			for(tWStringListIt it = lstCaches.begin(); it != lstCaches.end(); ++it)
				cPlatform::RemoveFile(sTempDir + *it);
		}
	}

	char szBuf[256];
	int lTotal = aOutReport.mlEnemiesConverted + aOutReport.mlPropsConverted;
	if(lTotal == 0)
	{
		snprintf(szBuf, sizeof(szBuf), "Scanned %d AMFP entities - all are already TDD-compatible!", aOutReport.mlScanned);
	}
	else
	{
		snprintf(szBuf, sizeof(szBuf), "Converted %d AMFP entities (%d enemies -> Grunt, %d props -> Object/Static)!",
			lTotal, aOutReport.mlEnemiesConverted, aOutReport.mlPropsConverted);
	}
	aOutReport.msSummary = cString::To16Char(szBuf);
	return true;
}

bool cEditorAssetPacks::ClearConvertedAmfpEntities()
{
	tWString sRoot = GetConvertedRootDir();
	if(sRoot.empty() || !cPlatform::FolderExists(sRoot))
		return true;

	RemoveDirectoryRecursive(sRoot);
	ClearCompatibilityCache();
	return !cPlatform::FolderExists(sRoot);
}

//--------------------------------------------------------------------
// AUTO-BUNDLER: TRACE & COPY USED EXTERNAL PACK ASSETS INTO STORY
//--------------------------------------------------------------------

namespace
{
	static void CollectMapFilesRecursive(const tWString& asDir, std::vector<tWString>& avOut)
	{
		if(!cPlatform::FolderExists(asDir)) return;
		tWString sNorm = cString::AddSlashAtEndW(cString::ReplaceCharToW(asDir, _W("\\"), _W("/")));

		tWStringList lstMaps;
		cPlatform::FindFilesInDir(lstMaps, sNorm, _W("*.map"), false);
		for(tWStringListIt it = lstMaps.begin(); it != lstMaps.end(); ++it)
			avOut.push_back(sNorm + *it);

		tWStringList lstDirs;
		cPlatform::FindFoldersInDir(lstDirs, sNorm, false, false);
		for(tWStringListIt it = lstDirs.begin(); it != lstDirs.end(); ++it)
		{
			if(it->empty() || (*it)[0] == _W('.')) continue;
			CollectMapFilesRecursive(sNorm + *it, avOut);
		}
	}

	static tWString TryFileWithOptionalAudioExt(const tWString& asBase)
	{
		if(cPlatform::FileExists(asBase)) return asBase;
		tWString sExt = cString::ToLowerCaseW(cString::GetFileExtW(asBase));
		if(sExt.empty())
		{
			if(cPlatform::FileExists(asBase + _W(".ogg"))) return asBase + _W(".ogg");
			if(cPlatform::FileExists(asBase + _W(".wav"))) return asBase + _W(".wav");
			if(cPlatform::FileExists(asBase + _W(".snt"))) return asBase + _W(".snt");
		}
		else if(sExt == _W("dae"))
		{
			tWString sMsh = cString::SetFileExtW(asBase, _W("msh"));
			if(cPlatform::FileExists(sMsh)) return sMsh;
		}
		else if(sExt == _W("dae_anim"))
		{
			tWString sAnm = cString::SetFileExtW(asBase, _W("anm"));
			if(cPlatform::FileExists(sAnm)) return sAnm;
		}
		return _W("");
	}

	static tWString ResolveAssetPath(cEngine* apEngine, const tString& asRawRef, const tWString& asContextDir, const tWString& asPackRoot, const tWString& asAltPackRoot = _W(""))
	{
		if(asRawRef.empty()) return _W("");
		tString sNorm = cString::ReplaceCharTo(asRawRef, "\\", "/");
		tWString sW = cString::To16Char(sNorm);
		tWString sHit;

		// 1. Direct existing path
		sHit = TryFileWithOptionalAudioExt(sW);
		if(!sHit.empty()) return sHit;

		// 2. Relative to context file's directory (e.g. .mat, .dds, or .ogg right beside .dae / .ent / .snt!)
		if(!asContextDir.empty())
		{
			tWString sCtx = cString::AddSlashAtEndW(asContextDir);
			sHit = TryFileWithOptionalAudioExt(sCtx + sW);
			if(!sHit.empty()) return sHit;
			sHit = TryFileWithOptionalAudioExt(sCtx + cString::GetFileNameW(sW));
			if(!sHit.empty()) return sHit;
		}

		// 3. Relative to pack root (and AMFP root when tracing converted .ent files!)
		if(!asPackRoot.empty())
		{
			sHit = TryFileWithOptionalAudioExt(cString::AddSlashAtEndW(asPackRoot) + sW);
			if(!sHit.empty()) return sHit;
		}
		if(!asAltPackRoot.empty())
		{
			sHit = TryFileWithOptionalAudioExt(cString::AddSlashAtEndW(asAltPackRoot) + sW);
			if(!sHit.empty()) return sHit;
		}

		// 4. HPL2 FileSearcher lookup (including extensionless .ogg/.wav/.snt audio stems)
		if(apEngine && apEngine->GetResources())
		{
			cFileSearcher* pFS = apEngine->GetResources()->GetFileSearcher();
			auto TryFS = [&](const tString& sQuery) -> tWString
			{
				tWString sFound = pFS->GetFilePath(sQuery);
				if(!sFound.empty() && cPlatform::FileExists(sFound)) return sFound;
				sFound = pFS->GetFilePath(cString::GetFileName(sQuery));
				if(!sFound.empty() && cPlatform::FileExists(sFound)) return sFound;
				return _W("");
			};

			sHit = TryFS(sNorm);
			if(!sHit.empty()) return sHit;

			if(cString::GetFileExt(sNorm).empty())
			{
				sHit = TryFS(sNorm + ".ogg"); if(!sHit.empty()) return sHit;
				sHit = TryFS(sNorm + ".wav"); if(!sHit.empty()) return sHit;
				sHit = TryFS(sNorm + ".snt"); if(!sHit.empty()) return sHit;
			}
			else
			{
				tString sExtLow = cString::ToLowerCase(cString::GetFileExt(sNorm));
				if(sExtLow == "dae")
				{
					sHit = TryFS(cString::SetFileExt(sNorm, "msh"));
					if(!sHit.empty()) return sHit;
				}
				else if(sExtLow == "dae_anim")
				{
					sHit = TryFS(cString::SetFileExt(sNorm, "anm"));
					if(!sHit.empty()) return sHit;
				}
			}
		}

		return _W("");
	}

	static void ExtractXmlAssetRefs(cXmlElement* apElem, std::vector<tString>& avOut)
	{
		if(apElem == NULL) return;

		// Common asset attributes across .ent, .mat, .snt, .ps, .dae
		static const char* kAttrs[] = {
			"Filename", "File", "Material", "MaterialFile", "SoundEntityFile",
			"Mesh", "Image", "ImageFile", "IconFile", "Gobo", "FalloffMap", "ParticleSystem"
		};
		for(size_t i = 0; i < sizeof(kAttrs) / sizeof(kAttrs[0]); ++i)
		{
			tString sVal = apElem->GetAttributeString(kAttrs[i], "");
			if(!sVal.empty())
				avOut.push_back(sVal);
		}

		// UserVariables inside .ent (Value="..." ending with asset extension OR Sound/ImageFile vars)
		if(apElem->GetValue() == "Var")
		{
			tString sName = cString::ToLowerCase(apElem->GetAttributeString("Name", ""));
			tString sVal = apElem->GetAttributeString("Value", "");
			if(!sVal.empty())
			{
				tString sExt = cString::ToLowerCase(cString::GetFileExt(sVal));
				if(sExt == "snt" || sExt == "ps" || sExt == "mat" || sExt == "dds" || sExt == "tga" || sExt == "png" ||
				   sExt == "jpg" || sExt == "ogg" || sExt == "wav" || sExt == "dae" || sExt == "dae_anim")
				{
					avOut.push_back(sVal);
				}
				else if(sName.find("sound") != tString::npos || sName.find("music") != tString::npos || sName == "imagefile")
				{
					avOut.push_back(sVal);
				}
			}
		}

		cXmlNodeListIterator it = apElem->GetChildIterator();
		while(it.HasNext())
		{
			if(cXmlElement* pChild = it.Next()->ToElement())
				ExtractXmlAssetRefs(pChild, avOut);
		}
	}

	static tWString BuildBundledDestPath(const tWString& asStoryRoot, const tWString& asPackRoot, const tWString& asPackSlug, const tWString& asSrcFull)
	{
		tWString sSrcNorm = cString::ReplaceCharToW(asSrcFull, _W("\\"), _W("/"));
		tWString sPackNorm = cString::AddSlashAtEndW(cString::ReplaceCharToW(asPackRoot, _W("\\"), _W("/")));

		tWString sRel = sSrcNorm;
		if(sSrcNorm.size() > sPackNorm.size() &&
		   cString::ToLowerCaseW(sSrcNorm.substr(0, sPackNorm.size())) == cString::ToLowerCaseW(sPackNorm))
		{
			sRel = sSrcNorm.substr(sPackNorm.size());
		}
		else
		{
			sRel = cString::GetFileNameW(sSrcNorm);
		}

		// Place under <StoryRoot>/<firstCategory>/<packSlug>/<rest> so TDD's standard subfolders stay neat!
		// e.g. static_objects/factory/pipe.dae -> <StoryRoot>/static_objects/amfp/factory/pipe.dae
		size_t lFirstSlash = sRel.find(_W('/'));
		if(lFirstSlash != tWString::npos)
		{
			tWString sCat = sRel.substr(0, lFirstSlash);
			tWString sRest = sRel.substr(lFirstSlash + 1);
			return cString::AddSlashAtEndW(asStoryRoot) + sCat + _W("/") + asPackSlug + _W("/") + sRest;
		}
		return cString::AddSlashAtEndW(asStoryRoot) + asPackSlug + _W("/") + sRel;
	}
}

bool cEditorAssetPacks::BundleExternalAssetsForStory(cEngine* apEngine, const tWString& asStoryRootDir, sAssetBundleReport& aOutReport)
{
	aOutReport = sAssetBundleReport();
	if(apEngine == NULL || asStoryRootDir.empty() || !HasAnyActiveExternalPack())
	{
		aOutReport.msSummary = _W("No active external Asset Packs (AMFP) configured.");
		return false;
	}

	tWString sStoryRoot = NormalizeFolder(asStoryRootDir);
	tWString sTddRoot = msTddWorkingDir;

	// Scan all maps inside the story
	std::vector<tWString> vMapFiles;
	CollectMapFilesRecursive(sStoryRoot + _W("maps/"), vMapFiles);
	if(vMapFiles.empty())
		CollectMapFilesRecursive(sStoryRoot, vMapFiles);

	aOutReport.mlMapsScanned = (int)vMapFiles.size();
	if(vMapFiles.empty())
	{
		aOutReport.msSummary = _W("No .map files found in this Custom Story.");
		return true;
	}

	// Queue of external files to trace and copy: { srcFullPath, packRoot, packSlug }
	struct sDepJob { tWString msSrc; tWString msPackRoot; tWString msSlug; };
	std::queue<sDepJob> qJobs;
	std::set<tWString> setQueuedLow;
	std::map<tWString, tWString> mapSrcToDest; // lower(srcFull) -> dstFull

	auto EnqueueExternalFile = [&](const tWString& asFullPath) -> tWString
	{
		eAssetPackSource src = eAssetPackSource_TDD;
		tWString sPackRoot;
		if(!IsPathInExternalPack(asFullPath, &src, &sPackRoot))
			return _W("");

		tWString sKey = cString::ToLowerCaseW(cString::ReplaceCharToW(asFullPath, _W("\\"), _W("/")));
		tWString sSlug = (src == eAssetPackSource_AMFP) ? _W("amfp") : _W("pack");
		tWString sDst = BuildBundledDestPath(sStoryRoot, sPackRoot, sSlug, asFullPath);

		if(setQueuedLow.find(sKey) == setQueuedLow.end())
		{
			setQueuedLow.insert(sKey);
			mapSrcToDest[sKey] = sDst;
			sDepJob job;
			job.msSrc = asFullPath;
			job.msPackRoot = sPackRoot;
			job.msSlug = sSlug;
			qJobs.push(job);
		}
		return sDst;
	};

	auto MakeTddRelativePath = [&](const tWString& asFullPath) -> tString
	{
		tWString sNorm = cString::ReplaceCharToW(asFullPath, _W("\\"), _W("/"));
		if(!sTddRoot.empty() && PathStartsWithFolder(sNorm, sTddRoot))
			return cString::To8Char(sNorm.substr(sTddRoot.size()));
		return cString::To8Char(sNorm);
	};

	// Pass 1: Scan and rewrite map files
	for(size_t m = 0; m < vMapFiles.size(); ++m)
	{
		iXmlDocument* pDoc = apEngine->GetResources()->GetLowLevel()->CreateXmlDocument();
		if(pDoc == NULL) continue;
		if(!pDoc->CreateFromFile(vMapFiles[m]))
		{
			hplDelete(pDoc);
			continue;
		}

		bool bMapModified = false;

		auto ProcessFileIndexList = [&](cXmlElement* apIndexParent)
		{
			if(apIndexParent == NULL) return;
			cXmlNodeListIterator it = apIndexParent->GetChildIterator();
			while(it.HasNext())
			{
				cXmlElement* pFileElem = it.Next()->ToElement();
				if(pFileElem == NULL) continue;
				tString sPath = pFileElem->GetAttributeString("Path", "");
				if(sPath.empty()) continue;

				tWString sResolved = ResolveAssetPath(apEngine, sPath, _W(""), _W(""));
				if(!sResolved.empty() && IsPathInExternalPack(sResolved))
				{
					tWString sDst = EnqueueExternalFile(sResolved);
					if(!sDst.empty())
					{
						pFileElem->SetAttributeString("Path", MakeTddRelativePath(sDst));
						bMapModified = true;
						aOutReport.mlRootAssetsFound++;
					}
				}
			}
		};

		cXmlElement* pMapData = pDoc->GetFirstElement("MapData");
		cXmlElement* pContents = pMapData ? pMapData->GetFirstElement("MapContents") : NULL;
		if(pContents)
		{
			ProcessFileIndexList(pContents->GetFirstElement("FileIndex_StaticObjects"));
			ProcessFileIndexList(pContents->GetFirstElement("FileIndex_Entities"));
			ProcessFileIndexList(pContents->GetFirstElement("FileIndex_Decals"));

			// Also inspect Entities children (HPL2 stores Sound, ParticleSystem, Billboard, PointLight, SpotLight, BoxLight under <Entities>!)
			auto RewriteObjAttr = [&](cXmlElement* apObj, const char* asAttrName, bool abUseLeafOnly)
			{
				if(apObj == NULL) return;
				tString sVal = apObj->GetAttributeString(asAttrName, "");
				if(sVal.empty()) return;

				tWString sResolved = ResolveAssetPath(apEngine, sVal, _W(""), _W(""));
				if(!sResolved.empty() && IsPathInExternalPack(sResolved))
				{
					tWString sDst = EnqueueExternalFile(sResolved);
					if(!sDst.empty())
					{
						apObj->SetAttributeString(asAttrName, abUseLeafOnly ? cString::To8Char(cString::GetFileNameW(sDst)) : MakeTddRelativePath(sDst));
						bMapModified = true;
						aOutReport.mlRootAssetsFound++;
					}
				}
			};

			if(cXmlElement* pEnts = pContents->GetFirstElement("Entities"))
			{
				cXmlNodeListIterator itE = pEnts->GetChildIterator();
				while(itE.HasNext())
				{
					cXmlElement* pObj = itE.Next()->ToElement();
					if(pObj == NULL) continue;
					const tString& sTag = pObj->GetValue();
					if(sTag == "Sound")
						RewriteObjAttr(pObj, "SoundEntityFile", true);
					else if(sTag == "ParticleSystem")
						RewriteObjAttr(pObj, "File", true);
					else if(sTag == "Billboard")
						RewriteObjAttr(pObj, "MaterialFile", false);
					else if(sTag == "PointLight" || sTag == "SpotLight" || sTag == "BoxLight")
					{
						RewriteObjAttr(pObj, "Gobo", false);
						RewriteObjAttr(pObj, "FalloffMap", false);
					}
				}
			}

			if(cXmlElement* pPrims = pContents->GetFirstElement("Primitives"))
			{
				cXmlNodeListIterator itP = pPrims->GetChildIterator();
				while(itP.HasNext())
				{
					if(cXmlElement* pPrim = itP.Next()->ToElement())
						RewriteObjAttr(pPrim, "Material", false);
				}
			}
		}

		if(bMapModified)
		{
			if(pDoc->SaveToFile(vMapFiles[m]))
				aOutReport.mlMapsUpdated++;
		}
		hplDelete(pDoc);
	}

	// Pass 2: Recursively trace dependencies & copy every needed file
	while(!qJobs.empty())
	{
		sDepJob job = qJobs.front();
		qJobs.pop();

		tWString sKey = cString::ToLowerCaseW(cString::ReplaceCharToW(job.msSrc, _W("\\"), _W("/")));
		tWString sDst = mapSrcToDest[sKey];

		if(cPlatform::FileExists(sDst))
		{
			aOutReport.mlFilesAlreadyPresent++;
		}
		else
		{
			if(CopyBinaryFile(job.msSrc, sDst))
				aOutReport.mlFilesCopied++;
			else
				aOutReport.mlMissingDeps++;
		}

		// Parse XML-based assets for sub-dependencies (.ent, .dae, .mat, .snt, .ps)
		tWString sExt = cString::ToLowerCaseW(cString::GetFileExtW(job.msSrc));
		tWString sSrcDir = cString::GetFilePathW(job.msSrc);

		if(sExt == _W("dae") || sExt == _W("msh"))
		{
			// Enqueue sibling .mat files in the same folder
			tWString sSameMat = cString::SetFileExtW(job.msSrc, _W("mat"));
			if(cPlatform::FileExists(sSameMat))
				EnqueueExternalFile(sSameMat);

			if(!sSrcDir.empty())
			{
				tWStringList lstMats;
				cPlatform::FindFilesInDir(lstMats, sSrcDir, _W("*.mat"), false);
				for(tWStringListIt it = lstMats.begin(); it != lstMats.end(); ++it)
					EnqueueExternalFile(cString::AddSlashAtEndW(sSrcDir) + *it);
			}
		}

		if(sExt == _W("dae"))
		{

			// Fast raw-text scan for COLLADA <init_from>texture.dds</init_from> references (avoids parsing huge vertex arrays!)
			FILE* fpDae = cPlatform::OpenFile(job.msSrc, _W("rb"));
			if(fpDae)
			{
				fseek(fpDae, 0, SEEK_END);
				long lSz = ftell(fpDae);
				fseek(fpDae, 0, SEEK_SET);
				if(lSz > 0 && lSz < 32 * 1024 * 1024)
				{
					tString sRaw;
					sRaw.resize((size_t)lSz);
					size_t nRead = fread(&sRaw[0], 1, (size_t)lSz, fpDae);
					sRaw.resize(nRead);
					size_t pos = 0;
					while((pos = sRaw.find("<init_from>", pos)) != tString::npos)
					{
						pos += 11;
						size_t endPos = sRaw.find("</init_from>", pos);
						if(endPos == tString::npos) break;
						tString sImgRef = sRaw.substr(pos, endPos - pos);
						// Strip optional file:// prefix
						if(sImgRef.find("file://") == 0)
							sImgRef = sImgRef.substr(7);
						tWString sDep = ResolveAssetPath(apEngine, sImgRef, sSrcDir, job.msPackRoot);
						if(!sDep.empty() && IsPathInExternalPack(sDep))
						{
							EnqueueExternalFile(sDep);
							tWString sTexMat = cString::SetFileExtW(sDep, _W("mat"));
							if(cPlatform::FileExists(sTexMat) && IsPathInExternalPack(sTexMat))
								EnqueueExternalFile(sTexMat);
						}
						pos = endPos + 12;
					}
				}
				fclose(fpDae);
			}
		}

		if(sExt == _W("ent") || sExt == _W("mat") || sExt == _W("snt") || sExt == _W("ps"))
		{
			iXmlDocument* pSubDoc = apEngine->GetResources()->GetLowLevel()->CreateXmlDocument();
			if(pSubDoc)
			{
				if(pSubDoc->CreateFromFile(job.msSrc))
				{
					std::vector<tString> vRefs;
					ExtractXmlAssetRefs(pSubDoc, vRefs);
					for(size_t r = 0; r < vRefs.size(); ++r)
					{
						tWString sDep = ResolveAssetPath(apEngine, vRefs[r], sSrcDir, job.msPackRoot, msAmfpDir);
						if(!sDep.empty() && IsPathInExternalPack(sDep))
							EnqueueExternalFile(sDep);
					}
				}
				hplDelete(pSubDoc);
			}
		}
	}

	// Register newly copied story asset folders so Toolhub sees them immediately
	if(aOutReport.mlFilesCopied > 0)
	{
		apEngine->GetResources()->AddResourceDir(sStoryRoot, true);
	}

	char szBuf[256];
	if(aOutReport.mlRootAssetsFound == 0)
	{
		snprintf(szBuf, sizeof(szBuf), "Scanned %d map(s): no unbundled AMFP / External Pack assets found.", aOutReport.mlMapsScanned);
	}
	else
	{
		snprintf(szBuf, sizeof(szBuf), "Bundled %d external asset(s) (%d files copied, %d already bundled) across %d map(s)!",
			aOutReport.mlRootAssetsFound, aOutReport.mlFilesCopied, aOutReport.mlFilesAlreadyPresent, aOutReport.mlMapsUpdated);
	}
	aOutReport.msSummary = cString::To16Char(szBuf);
	return true;
}

//--------------------------------------------------------------------

int cEditorAssetPacks::CountUnbundledExternalAssetsInStory(cEngine* apEngine, const tWString& asStoryRootDir)
{
	if(apEngine == NULL || asStoryRootDir.empty() || !HasAnyActiveExternalPack())
		return 0;

	tWString sStoryRoot = NormalizeFolder(asStoryRootDir);
	std::vector<tWString> vMapFiles;
	CollectMapFilesRecursive(sStoryRoot + _W("maps/"), vMapFiles);

	int lExternalCount = 0;
	for(size_t m = 0; m < vMapFiles.size(); ++m)
	{
		iXmlDocument* pDoc = apEngine->GetResources()->GetLowLevel()->CreateXmlDocument();
		if(pDoc == NULL) continue;
		if(!pDoc->CreateFromFile(vMapFiles[m]))
		{
			hplDelete(pDoc);
			continue;
		}

		cXmlElement* pMapData = pDoc->GetFirstElement("MapData");
		cXmlElement* pContents = pMapData ? pMapData->GetFirstElement("MapContents") : NULL;
		if(pContents)
		{
			const char* kIdxNames[] = { "FileIndex_StaticObjects", "FileIndex_Entities", "FileIndex_Decals" };
			for(int k = 0; k < 3; ++k)
			{
				cXmlElement* pIdx = pContents->GetFirstElement(kIdxNames[k]);
				if(pIdx == NULL) continue;
				cXmlNodeListIterator it = pIdx->GetChildIterator();
				while(it.HasNext())
				{
					cXmlElement* pFileElem = it.Next()->ToElement();
					if(pFileElem == NULL) continue;
					tString sPath = pFileElem->GetAttributeString("Path", "");
					if(sPath.empty()) continue;
					tWString sResolved = ResolveAssetPath(apEngine, sPath, _W(""), _W(""));
					if(!sResolved.empty() && IsPathInExternalPack(sResolved))
						++lExternalCount;
				}
			}
		}
		hplDelete(pDoc);
	}
	return lExternalCount;
}

//--------------------------------------------------------------------
