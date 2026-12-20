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

#ifndef HPLEDITOR_EDITOR_ASSET_PACKS_H
#define HPLEDITOR_EDITOR_ASSET_PACKS_H

#include "StdAfx.h"
using namespace hpl;

#include <vector>
#include <map>

class iEditorBase;

//--------------------------------------------------------------------

enum eAssetPackSource
{
	eAssetPackSource_All = 0,
	eAssetPackSource_TDD,
	eAssetPackSource_AMFP,
	eAssetPackSource_Extra,

	eAssetPackSource_LastEnum
};

struct sAssetPackDirEntry
{
	tWString msDir;              // Full path with trailing slash
	eAssetPackSource mSource;
	tWString msTag;              // Prefix in All mode: _W("[M] "), _W("[M*] "), _W("[P] ")
	tWString msCompactTag;       // Prefix in single-source mode: _W("") or _W("* ")
	bool mbAlwaysPrefix;

	sAssetPackDirEntry() : mSource(eAssetPackSource_TDD), mbAlwaysPrefix(false) {}
};

struct sAmfpScanStats
{
	int mlStaticObjects;
	int mlCompatibleEntities;
	int mlIncompatibleEntities;
	int mlConvertedEntities;
	int mlSounds;
	int mlParticles;

	sAmfpScanStats()
		: mlStaticObjects(0), mlCompatibleEntities(0), mlIncompatibleEntities(0),
		  mlConvertedEntities(0), mlSounds(0), mlParticles(0) {}
};

struct sAmfpConvertReport
{
	int mlScanned;
	int mlEnemiesConverted;
	int mlPropsConverted;
	int mlSkippedAlreadyCompat;
	int mlFailed;
	tWString msSummary;

	sAmfpConvertReport()
		: mlScanned(0), mlEnemiesConverted(0), mlPropsConverted(0),
		  mlSkippedAlreadyCompat(0), mlFailed(0) {}
};

struct sAssetBundleReport
{
	int mlMapsScanned;
	int mlMapsUpdated;
	int mlRootAssetsFound;
	int mlFilesCopied;
	int mlFilesAlreadyPresent;
	int mlMissingDeps;
	tWString msSummary;

	sAssetBundleReport()
		: mlMapsScanned(0), mlMapsUpdated(0), mlRootAssetsFound(0),
		  mlFilesCopied(0), mlFilesAlreadyPresent(0), mlMissingDeps(0) {}
};

//--------------------------------------------------------------------

class cEditorAssetPacks
{
public:
	static cEditorAssetPacks& Get();

	// Base TDD dir (for collision checks & auto-detecting sibling AMFP installs)
	void SetTddWorkingDir(const tWString& asDir);
	const tWString& GetTddWorkingDir() const { return msTddWorkingDir; }

	// AMFP Pack
	void SetAmfpDir(const tWString& asDir);
	const tWString& GetAmfpDir() const { return msAmfpDir; }
	void SetAmfpEnabled(bool abX) { mbAmfpEnabled = abX; }
	bool IsAmfpEnabled() const { return mbAmfpEnabled; }
	bool IsAmfpActive() const;

	// Optional Custom Asset Pack (Justine, Penumbra, community packs, etc.)
	void SetCustomPackDir(const tWString& asDir);
	const tWString& GetCustomPackDir() const { return msCustomPackDir; }
	void SetCustomPackName(const tWString& asName);
	const tWString& GetCustomPackName() const { return msCustomPackName; }
	void SetCustomPackEnabled(bool abX) { mbCustomPackEnabled = abX; }
	bool IsCustomPackEnabled() const { return mbCustomPackEnabled; }
	bool IsCustomPackActive() const;

	// Compatibility filter for AMFP-exclusive entity classes
	void SetHideIncompatibleEntities(bool abX) { mbHideIncompatibleEntities = abX; }
	bool GetHideIncompatibleEntities() const { return mbHideIncompatibleEntities; }

	bool HasAnyActiveExternalPack() const { return IsAmfpActive() || IsCustomPackActive(); }

	// Detection & Validation
	static bool IsValidAssetPackRoot(const tWString& asDir, const tWString& asExcludeDir = _W(""));
	static tWString AutoDetectAmfpPath(const tWString& asTddDir);

	// Safe non-destructive HPL2 resource registration (skips root configs so TDD core files are never shadowed!)
	void RegisterEnabledPackResources(cResources* apResources);

	// Directory queries by eDir category (eDir_StaticObjects, eDir_Entities, eDir_Sounds, eDir_Particles, eDir_Decals, etc.)
	void GetPackSubDirs(int alDirCategory, std::vector<sAssetPackDirEntry>& avOut) const;

	// Classify any full path as TDD, AMFP, or Extra
	eAssetPackSource ClassifyPath(const tWString& asFullPath) const;
	bool IsPathInExternalPack(const tWString& asFullPath, eAssetPackSource* apOutSource = NULL, tWString* apOutPackRoot = NULL) const;

	// Smart TDD compatibility check for .ent files (checks EntityType against TDD's live EntityTypes.cfg)
	bool IsEntityCompatibleWithTDD(iEditorBase* apEditor, const tWString& asEntFullPath, tString* apOutEntityType = NULL);
	void ClearCompatibilityCache();

	// Non-destructive AMFP-to-TDD Entity Converter (Enemy_ManPig -> Enemy_Grunt, AMFP-only Props -> Object/StaticProp)
	tWString GetConvertedRootDir() const;
	tWString GetConvertedEntitiesDir() const;
	bool HasConvertedEntities() const;
	void ScanAmfpStats(iEditorBase* apEditor, sAmfpScanStats& aOutStats);
	bool ConvertIncompatibleAmfpEntities(iEditorBase* apEditor, sAmfpConvertReport& aOutReport);
	bool ClearConvertedAmfpEntities();

	// Auto-Bundle ONLY used AMFP / External Pack assets into a Custom Story and rewrite map paths cleanly
	bool BundleExternalAssetsForStory(cEngine* apEngine, const tWString& asStoryRootDir, sAssetBundleReport& aOutReport);
	int CountUnbundledExternalAssetsInStory(cEngine* apEngine, const tWString& asStoryRootDir);

protected:
	cEditorAssetPacks();

	static tWString NormalizeFolder(const tWString& asDir);
	static bool PathStartsWithFolder(const tWString& asFullPath, const tWString& asFolder);
	static bool CopyBinaryFile(const tWString& asSrc, const tWString& asDst);
	static void EnsureParentFoldersExist(const tWString& asFilePath);

	tWString msTddWorkingDir;

	tWString msAmfpDir;
	bool mbAmfpEnabled;

	tWString msCustomPackDir;
	tWString msCustomPackName;
	bool mbCustomPackEnabled;

	bool mbHideIncompatibleEntities;

	struct sEntCompatInfo
	{
		bool mbCompatible;
		tString msEntityType;
	};
	std::map<tWString, sEntCompatInfo> mmapEntityCompatCache;
};

//--------------------------------------------------------------------

#endif // HPLEDITOR_EDITOR_ASSET_PACKS_H
