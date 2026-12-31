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

#include "ToolhubMusicPlayer.h"
#include "ToolhubTheme.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

//--------------------------------------------------------------------

namespace
{
	static const float kDeckW         = 416.0f;
	static const float kDeckH         = 534.0f;
	static const float kDeckPad       = 14.0f;
	static const float kDeckInW       = kDeckW - kDeckPad * 2.0f; // 388.0f

	// Hero progress bar local coords inside mpHeroCanvas (388 x 114)
	static const float kScrubX        = 54.0f;
	static const float kScrubW        = kDeckInW - 108.0f; // 280.0f
	static const float kScrubY        = 89.0f;
	static const float kScrubH        = 6.0f;

	// Volume slider local coords inside mpTransportCanvas (388 x 56)
	static const float kVolSliderX    = 226.0f;
	static const float kVolSliderW    = 108.0f;
	static const float kVolSliderY    = 25.0f;
	static const float kVolSliderH    = 6.0f;

	// Track card geometry inside mpTrackListCanvas
	static const float kTrackCardH    = 30.0f;
	static const float kTrackCardGap  = 3.0f;
	static const float kTrackScrollW  = 10.0f;

	static cToolhubMusicPlayer::eTrackKind ClassifyTrack(const tString& asLowerFile, bool abIsProject)
	{
		if(abIsProject) return cToolhubMusicPlayer::eTrackKind_Project;
		if(asLowerFile.find("amb") != tString::npos) return cToolhubMusicPlayer::eTrackKind_Ambience;
		if(asLowerFile.find("menu") != tString::npos ||
		   asLowerFile.find("theme") != tString::npos ||
		   asLowerFile.find("ending") != tString::npos ||
		   asLowerFile.find("credits") != tString::npos ||
		   asLowerFile.find("piano") != tString::npos)
			return cToolhubMusicPlayer::eTrackKind_Theme;
		if(asLowerFile.find("att") != tString::npos ||
		   asLowerFile.find("search") != tString::npos ||
		   asLowerFile.find("chase") != tString::npos ||
		   asLowerFile.find("danger") != tString::npos ||
		   asLowerFile.find("suitor") != tString::npos ||
		   asLowerFile.find("brute") != tString::npos ||
		   asLowerFile.find("grunt") != tString::npos ||
		   asLowerFile.find("shadow") != tString::npos)
			return cToolhubMusicPlayer::eTrackKind_Tension;
		return cToolhubMusicPlayer::eTrackKind_Music;
	}

	static bool IsAmbientCategory(cToolhubMusicPlayer::eTrackKind aKind, const tString& asLowerFile)
	{
		if(aKind == cToolhubMusicPlayer::eTrackKind_Ambience ||
		   aKind == cToolhubMusicPlayer::eTrackKind_Theme ||
		   aKind == cToolhubMusicPlayer::eTrackKind_Project)
			return true;
		if(asLowerFile.find("search") != tString::npos || asLowerFile.find("att") != tString::npos)
			return true;
		return false;
	}

	static cColor GetTrackKindColor(cToolhubMusicPlayer::eTrackKind aKind)
	{
		switch(aKind)
		{
		case cToolhubMusicPlayer::eTrackKind_Ambience: return cColor(0.22f, 0.78f, 0.94f, 1.0f);
		case cToolhubMusicPlayer::eTrackKind_Theme:    return cColor(0.68f, 0.46f, 0.96f, 1.0f);
		case cToolhubMusicPlayer::eTrackKind_Tension:  return cColor(0.94f, 0.44f, 0.32f, 1.0f);
		case cToolhubMusicPlayer::eTrackKind_Project:  return cColor(0.20f, 0.86f, 0.56f, 1.0f);
		default:                                       return cColor(0.94f, 0.72f, 0.24f, 1.0f);
		}
	}

	static const wchar_t* GetTrackKindTag(cToolhubMusicPlayer::eTrackKind aKind)
	{
		switch(aKind)
		{
		case cToolhubMusicPlayer::eTrackKind_Ambience: return L"AMB";
		case cToolhubMusicPlayer::eTrackKind_Theme:    return L"THEME";
		case cToolhubMusicPlayer::eTrackKind_Tension:  return L"TENSION";
		case cToolhubMusicPlayer::eTrackKind_Project:  return L"PROJECT";
		default:                                       return L"MUSIC";
		}
	}

	static tWString FormatTimeMMSS(double afSeconds)
	{
		if(afSeconds < 0.0 || afSeconds > 86400.0) afSeconds = 0.0;
		int lTotal = (int)(afSeconds + 0.001);
		int lMin = lTotal / 60;
		int lSec = lTotal % 60;
		char buf[32];
		snprintf(buf, sizeof(buf), "%02d:%02d", lMin, lSec);
		return cString::To16Char(buf);
	}

	static tWString FitTextEllipsis(iFontData* apFont, const tWString& asText, const cVector2f& avFontSz, float afMaxW)
	{
		if(apFont == NULL || afMaxW <= 8.0f) return _W("");
		if(apFont->GetLength(avFontSz, asText.c_str()) <= afMaxW)
			return asText;
		const tWString sDots = _W("...");
		float fDotsW = apFont->GetLength(avFontSz, sDots.c_str());
		if(fDotsW >= afMaxW) return sDots;
		tWString sOut = asText;
		while(sOut.size() > 1 && apFont->GetLength(avFontSz, sOut.c_str()) + fDotsW > afMaxW)
			sOut.pop_back();
		return sOut + sDots;
	}

	static cColor BlendColor(const cColor& aA, const cColor& aB, float afT)
	{
		float t = cMath::Clamp(afT, 0.0f, 1.0f);
		return cColor(
			aA.r * (1.0f - t) + aB.r * t,
			aA.g * (1.0f - t) + aB.g * t,
			aA.b * (1.0f - t) + aB.b * t,
			aA.a * (1.0f - t) + aB.a * t);
	}

	static unsigned int ReadLE32(const unsigned char* apBuf)
	{
		return (unsigned int)apBuf[0]
			 | ((unsigned int)apBuf[1] << 8)
			 | ((unsigned int)apBuf[2] << 16)
			 | ((unsigned int)apBuf[3] << 24);
	}

	static tString TrimAsciiSpaces(const tString& asIn)
	{
		size_t lStart = 0;
		while(lStart < asIn.size() && (asIn[lStart] == ' ' || asIn[lStart] == '\t' || asIn[lStart] == '\r' || asIn[lStart] == '\n'))
			++lStart;
		size_t lEnd = asIn.size();
		while(lEnd > lStart && (asIn[lEnd - 1] == ' ' || asIn[lEnd - 1] == '\t' || asIn[lEnd - 1] == '\r' || asIn[lEnd - 1] == '\n'))
			--lEnd;
		return asIn.substr(lStart, lEnd - lStart);
	}

	// Lightweight, cross-platform Ogg Vorbis Comment header reader (RFC 3533 / Vorbis I)
	static void ReadOggVorbisMetadata(const tWString& asFilePath, tWString& asOutTitle, tWString& asOutArtist, tWString& asOutAlbum)
	{
		asOutTitle.clear();
		asOutArtist.clear();
		asOutAlbum.clear();

		FILE* pFile = cPlatform::OpenFile(asFilePath, _W("rb"));
		if(pFile == NULL) return;

		const size_t kMaxRead = 65536;
		std::vector<unsigned char> vBuf(kMaxRead);
		size_t lBytes = fread(&vBuf[0], 1, kMaxRead, pFile);
		fclose(pFile);
		if(lBytes < 64) return;

		std::vector<unsigned char> vPacket;
		vPacket.reserve(4096);

		size_t lPos = 0;
		int lPacketsSeen = 0;
		bool bFoundComments = false;

		auto ParseCommentPacket = [&](const std::vector<unsigned char>& avPkt) -> bool
		{
			size_t lOff = 0;
			if(avPkt.size() >= 15 && avPkt[0] == 0x03 && memcmp(&avPkt[1], "vorbis", 6) == 0)
				lOff = 7;
			else if(avPkt.size() >= 16 && memcmp(&avPkt[0], "OpusTags", 8) == 0)
				lOff = 8;
			else
				return false;

			if(lOff + 4 > avPkt.size()) return true;
			unsigned int lVendorLen = ReadLE32(&avPkt[lOff]);
			lOff += 4;
			if(lVendorLen > avPkt.size() - lOff) return true;
			lOff += lVendorLen;

			if(lOff + 4 > avPkt.size()) return true;
			unsigned int lCommentCount = ReadLE32(&avPkt[lOff]);
			lOff += 4;
			if(lCommentCount > 256) lCommentCount = 256;

			tString sTitle, sArtist, sComposer, sAlbumArtist, sPerformer, sAuthor, sAlbum;

			for(unsigned int c = 0; c < lCommentCount; ++c)
			{
				if(lOff + 4 > avPkt.size()) break;
				unsigned int lLen = ReadLE32(&avPkt[lOff]);
				lOff += 4;
				if(lLen > avPkt.size() - lOff) break;

				if(lLen > 0 && lLen <= 2048)
				{
					tString sEntry((const char*)&avPkt[lOff], lLen);
					size_t lEq = sEntry.find('=');
					if(lEq != tString::npos && lEq > 0)
					{
						tString sKey = cString::ToUpperCase(TrimAsciiSpaces(sEntry.substr(0, lEq)));
						tString sVal = TrimAsciiSpaces(sEntry.substr(lEq + 1));
						if(!sVal.empty())
						{
							if(sKey == "TITLE" && sTitle.empty()) sTitle = sVal;
							else if(sKey == "ARTIST" && sArtist.empty()) sArtist = sVal;
							else if(sKey == "COMPOSER" && sComposer.empty()) sComposer = sVal;
							else if(sKey == "ALBUMARTIST" && sAlbumArtist.empty()) sAlbumArtist = sVal;
							else if(sKey == "PERFORMER" && sPerformer.empty()) sPerformer = sVal;
							else if(sKey == "AUTHOR" && sAuthor.empty()) sAuthor = sVal;
							else if(sKey == "ALBUM" && sAlbum.empty()) sAlbum = sVal;
						}
					}
				}
				lOff += lLen;
			}

			tString sBestArtist = !sArtist.empty() ? sArtist
								: (!sComposer.empty() ? sComposer
								: (!sAlbumArtist.empty() ? sAlbumArtist
								: (!sPerformer.empty() ? sPerformer : sAuthor)));
			if(!sTitle.empty())      asOutTitle  = cString::UTF8ToWChar(sTitle);
			if(!sBestArtist.empty()) asOutArtist = cString::UTF8ToWChar(sBestArtist);
			if(!sAlbum.empty())      asOutAlbum  = cString::UTF8ToWChar(sAlbum);
			return true;
		};

		while(lPos + 27 <= lBytes && lPacketsSeen < 4 && !bFoundComments)
		{
			if(memcmp(&vBuf[lPos], "OggS", 4) != 0) break;
			unsigned char lNumSegs = vBuf[lPos + 26];
			size_t lSegTableOff = lPos + 27;
			if(lSegTableOff + lNumSegs > lBytes) break;

			size_t lDataOff = lSegTableOff + lNumSegs;
			size_t lPageBodySize = 0;
			for(unsigned int s = 0; s < lNumSegs; ++s)
				lPageBodySize += vBuf[lSegTableOff + s];

			size_t lCursor = lDataOff;
			for(unsigned int s = 0; s < lNumSegs; ++s)
			{
				unsigned char lLace = vBuf[lSegTableOff + s];
				size_t lAvail = (lCursor < lBytes) ? (lBytes - lCursor) : 0;
				size_t lCopy = ((size_t)lLace < lAvail) ? (size_t)lLace : lAvail;
				if(lCopy > 0 && vPacket.size() < 65536)
				{
					size_t lRoom = 65536 - vPacket.size();
					size_t lAdd = (lCopy < lRoom) ? lCopy : lRoom;
					vPacket.insert(vPacket.end(), &vBuf[lCursor], &vBuf[lCursor] + lAdd);
				}
				lCursor += lLace;

				if(lLace < 255)
				{
					++lPacketsSeen;
					if(ParseCommentPacket(vPacket))
					{
						bFoundComments = true;
						break;
					}
					vPacket.clear();
				}
			}

			lPos = lDataOff + lPageBodySize;
		}

		// Handle oversized comment packets (e.g. files with large embedded cover art) truncated at kMaxRead
		if(!bFoundComments && !vPacket.empty())
			ParseCommentPacket(vPacket);
	}
}

//--------------------------------------------------------------------

cToolhubMusicPlayer& cToolhubMusicPlayer::Get()
{
	static cToolhubMusicPlayer sInstance;
	return sInstance;
}

cToolhubMusicPlayer::cToolhubMusicPlayer()
{
	mpEngine = NULL;
	mlCurrentTrackAllIdx = -1;
	mbPlaying = false;
	mbPaused = false;
	mbMuted = false;
	mfVolume = 0.40f;
	mfPreMuteVolume = 0.40f;
	mlLoopMode = eLoopMode_LoopTrack;
	mbAmbienceOnly = true;
	mbSyncingUI = false;
	mbPendingClose = false;

	mfAnimTime = 0.0f;
	for(int i = 0; i < 7; ++i) mvEqPeak[i] = 0.12f;
	mbHoverScrub = false;
	mbDraggingScrub = false;
	mfDragScrubFrac = 0.0f;

	mlHoverTransportBtn = -1;
	mbDraggingVol = false;
	mlHoverSegmentBtn = -1;

	mlSelectedTrackIdx = 0;
	mlHoveredTrackIdx = -1;
	mbHoverPlayIcon = false;
	mfTrackScrollY = 0.0f;
	mbDraggingTrackScroll = false;
	mfScrollDragOffsetY = 0.0f;

	mpWhiteGfx = NULL;
	mpCircleGfx = NULL;
	mpRingGfx = NULL;
	mpIconAudio = NULL;
	mpIconFolder = NULL;
	mpIconReload = NULL;
	mpIconSearch = NULL;

	mpSet = NULL;
	mpWindow = NULL;
	mpHeroCanvas = NULL;
	mpTransportCanvas = NULL;
	mpSegmentCanvas = NULL;
	mpImgSearchIcon = NULL;
	mpTxtSearch = NULL;
	mpLblTrackCount = NULL;
	mpBtnRescan = NULL;
	mpImgFolderIcon = NULL;
	mpTxtMusicDir = NULL;
	mpBtnBrowseDir = NULL;
	mpBtnAutoDir = NULL;
	mpTrackListCanvas = NULL;
}

void cToolhubMusicPlayer::EnsureGraphicsLoaded()
{
	if(mpEngine == NULL || mpEngine->GetGui() == NULL) return;
	if(mpWhiteGfx == NULL)
		mpWhiteGfx = mpEngine->GetGui()->CreateGfxFilledRect(cColor(1, 1, 1, 1), eGuiMaterial_Alpha);
	if(mpCircleGfx == NULL)
		mpCircleGfx = cToolhubTheme::LoadHiDpiIcon(mpEngine, "ui_shape_circle", cVector2f(32.0f, 32.0f));
	if(mpRingGfx == NULL)
		mpRingGfx = cToolhubTheme::LoadHiDpiIcon(mpEngine, "ui_shape_ring", cVector2f(32.0f, 32.0f));
	if(mpIconAudio == NULL)
		mpIconAudio = cToolhubTheme::LoadHiDpiIcon(mpEngine, "ui_node_audio", cVector2f(15.0f, 15.0f));
	if(mpIconFolder == NULL)
		mpIconFolder = cToolhubTheme::LoadHiDpiIcon(mpEngine, "ui_folder", cVector2f(14.0f, 14.0f));
	if(mpIconReload == NULL)
		mpIconReload = cToolhubTheme::LoadHiDpiIcon(mpEngine, "ui_reload", cVector2f(13.0f, 13.0f));
	if(mpIconSearch == NULL)
		mpIconSearch = cToolhubTheme::LoadHiDpiIcon(mpEngine, "ui_search", cVector2f(14.0f, 14.0f));
}

void cToolhubMusicPlayer::Init(cEngine* apEngine, const tWString& asGameDir)
{
	mpEngine = apEngine;
	tWString sRoot = asGameDir.empty() ? cPlatform::GetWorkingDir() : asGameDir;
	msGameDir = cString::ReplaceCharToW(sRoot, _W("\\"), _W("/"));
	if(!msGameDir.empty() && msGameDir[msGameDir.size() - 1] != L'/')
		msGameDir += _W("/");
	srand((unsigned int)time(NULL));
	EnsureGraphicsLoaded();
	ScanMusicFolders();
}

void cToolhubMusicPlayer::Shutdown()
{
	Stop();
	ClosePopup();
	mpWhiteGfx = NULL;
	mpCircleGfx = NULL;
	mpRingGfx = NULL;
	mpIconAudio = NULL;
	mpIconFolder = NULL;
	mpIconReload = NULL;
	mpIconSearch = NULL;
	mpEngine = NULL;
}

void cToolhubMusicPlayer::LoadFromConfig(cConfigFile* apCfg)
{
	if(apCfg == NULL) return;
	mfVolume = cMath::Clamp(apCfg->GetFloat("MusicPlayer", "Volume", 0.40f), 0.0f, 1.0f);
	mfPreMuteVolume = (mfVolume > 0.02f) ? mfVolume : 0.40f;
	mbMuted = (mfVolume <= 0.001f);
	int lMode = apCfg->GetInt("MusicPlayer", "LoopMode", (int)eLoopMode_LoopTrack);
	mlLoopMode = (lMode < 0) ? 0 : ((lMode > 2) ? 2 : lMode);
	mbAmbienceOnly = apCfg->GetBool("MusicPlayer", "AmbienceOnly", true);
	msCustomMusicDir = apCfg->GetStringW("MusicPlayer", "CustomMusicDir", _W(""));
}

void cToolhubMusicPlayer::SaveToConfig(cConfigFile* apCfg)
{
	if(apCfg == NULL) return;
	apCfg->SetFloat("MusicPlayer", "Volume", mfVolume);
	apCfg->SetInt("MusicPlayer", "LoopMode", mlLoopMode);
	apCfg->SetBool("MusicPlayer", "AmbienceOnly", mbAmbienceOnly);
	apCfg->SetString("MusicPlayer", "CustomMusicDir", cString::To8Char(msCustomMusicDir));
}

void cToolhubMusicPlayer::SetCustomMusicDir(const tWString& asDir)
{
	tWString sClean = cString::ReplaceCharToW(asDir, _W("\\"), _W("/"));
	if(!sClean.empty() && cPlatform::FolderExists(sClean))
	{
		tWString sSlash = cString::AddSlashAtEndW(sClean);
		// If user picked a game root folder (e.g. Amnesia / AMFP / Penumbra), auto-step into its music/ folder
		if(cPlatform::FolderExists(sSlash + _W("music/")))
			sClean = sSlash + _W("music/");
		else if(cPlatform::FolderExists(sSlash + _W("game/music/")))
			sClean = sSlash + _W("game/music/");
		else if(cPlatform::FolderExists(sSlash + _W("redist/music/")))
			sClean = sSlash + _W("redist/music/");
		else
			sClean = sSlash;
	}
	msCustomMusicDir = sClean;
	ScanMusicFolders();
}

void cToolhubMusicPlayer::ScanDirRecursive(const tWString& asDir, const tWString& asRelPrefix, int alDepth, bool abIsProject)
{
	if(alDepth > 5 || !cPlatform::FolderExists(asDir)) return;
	tWString sSlash = cString::AddSlashAtEndW(cString::ReplaceCharToW(asDir, _W("\\"), _W("/")));

	if(mpEngine && mpEngine->GetResources())
		mpEngine->GetResources()->AddResourceDir(sSlash, false);

	tWStringList lstFiles;
	cPlatform::FindFilesInDir(lstFiles, sSlash, _W("*.ogg"), false);
	for(tWStringListIt it = lstFiles.begin(); it != lstFiles.end(); ++it)
	{
		tString sName = cString::To8Char(*it);
		tString sLow = cString::ToLowerCase(sName);
		bool bDup = false;
		for(size_t k = 0; k < mvAllTracks.size(); ++k)
		{
			if(cString::ToLowerCase(mvAllTracks[k].msFileName) == sLow)
			{
				bDup = true;
				break;
			}
		}
		if(bDup) continue;

		sTrackEntry e;
		e.msFileName = sName;
		e.msDirPath = sSlash;
		tWString sStem = cString::SetFileExtW(*it, _W(""));
		e.msDisplayName = asRelPrefix.empty() ? sStem : (asRelPrefix + sStem);
		ReadOggVorbisMetadata(sSlash + *it, e.msMetaTitle, e.msMetaArtist, e.msMetaAlbum);
		e.mKind = ClassifyTrack(sLow, abIsProject);
		e.mbIsAmbience = IsAmbientCategory(e.mKind, sLow);
		mvAllTracks.push_back(e);
	}

	tWStringList lstDirs;
	cPlatform::FindFoldersInDir(lstDirs, sSlash, false, false);
	for(tWStringListIt it = lstDirs.begin(); it != lstDirs.end(); ++it)
	{
		if(*it == _W(".") || *it == _W("..")) continue;
		ScanDirRecursive(sSlash + *it + _W("/"), asRelPrefix + *it + _W("/"), alDepth + 1, abIsProject);
	}
}

void cToolhubMusicPlayer::ScanMusicFolders(const tWString& asExtraDir)
{
	if(!asExtraDir.empty())
		msExtraDir = asExtraDir;

	tString sPrevFile = (mlCurrentTrackAllIdx >= 0 && mlCurrentTrackAllIdx < (int)mvAllTracks.size())
		? mvAllTracks[mlCurrentTrackAllIdx].msFileName : "";

	mvAllTracks.clear();
	if(!msCustomMusicDir.empty() && cPlatform::FolderExists(msCustomMusicDir))
	{
		ScanDirRecursive(msCustomMusicDir, _W(""), 0, false);
	}
	else
	{
		tWString sWD = msGameDir.empty()
			? cString::AddSlashAtEndW(cString::ReplaceCharToW(cPlatform::GetWorkingDir(), _W("\\"), _W("/")))
			: msGameDir;
		if(cPlatform::FolderExists(sWD + _W("music/")))
			ScanDirRecursive(sWD + _W("music/"), _W(""), 0, false);
		else if(cPlatform::FolderExists(sWD + _W("game/music/")))
			ScanDirRecursive(sWD + _W("game/music/"), _W(""), 0, false);
		else if(cPlatform::FolderExists(sWD + _W("redist/music/")))
			ScanDirRecursive(sWD + _W("redist/music/"), _W(""), 0, false);
	}
	if(!msExtraDir.empty())
		ScanDirRecursive(cString::AddSlashAtEndW(msExtraDir) + _W("music/"), _W(""), 0, true);

	std::sort(mvAllTracks.begin(), mvAllTracks.end(), [](const sTrackEntry& a, const sTrackEntry& b) {
		return cString::ToLowerCaseW(a.msDisplayName) < cString::ToLowerCaseW(b.msDisplayName);
	});

	mlCurrentTrackAllIdx = -1;
	if(!sPrevFile.empty())
	{
		for(size_t i = 0; i < mvAllTracks.size(); ++i)
		{
			if(mvAllTracks[i].msFileName == sPrevFile)
			{
				mlCurrentTrackAllIdx = (int)i;
				break;
			}
		}
	}

	RebuildFilteredList();
	SyncPopupUI();
}

void cToolhubMusicPlayer::RebuildFilteredList()
{
	mvFilteredIndices.clear();
	tWString sQuery = cString::ToLowerCaseW(msSearchFilter);

	for(size_t i = 0; i < mvAllTracks.size(); ++i)
	{
		if(mbAmbienceOnly && !mvAllTracks[i].mbIsAmbience)
			continue;
		if(!sQuery.empty())
		{
			bool bMatch = (cString::ToLowerCaseW(mvAllTracks[i].msDisplayName).find(sQuery) != tWString::npos)
				|| (!mvAllTracks[i].msMetaTitle.empty()  && cString::ToLowerCaseW(mvAllTracks[i].msMetaTitle).find(sQuery)  != tWString::npos)
				|| (!mvAllTracks[i].msMetaArtist.empty() && cString::ToLowerCaseW(mvAllTracks[i].msMetaArtist).find(sQuery) != tWString::npos)
				|| (!mvAllTracks[i].msMetaAlbum.empty()  && cString::ToLowerCaseW(mvAllTracks[i].msMetaAlbum).find(sQuery)  != tWString::npos);
			if(!bMatch)
				continue;
		}
		mvFilteredIndices.push_back((int)i);
	}

	// If Ambience filter yielded nothing (no search active), fall back to showing all tracks
	if(mvFilteredIndices.empty() && sQuery.empty() && !mvAllTracks.empty())
	{
		for(size_t i = 0; i < mvAllTracks.size(); ++i)
			mvFilteredIndices.push_back((int)i);
	}

	// Keep selection synced to current playing track if present
	int lMatch = -1;
	for(size_t i = 0; i < mvFilteredIndices.size(); ++i)
	{
		if(mvFilteredIndices[i] == mlCurrentTrackAllIdx)
		{
			lMatch = (int)i;
			break;
		}
	}
	if(lMatch >= 0) mlSelectedTrackIdx = lMatch;
	else if(mlSelectedTrackIdx >= (int)mvFilteredIndices.size()) mlSelectedTrackIdx = mvFilteredIndices.empty() ? -1 : 0;
	else if(mlSelectedTrackIdx < 0 && !mvFilteredIndices.empty()) mlSelectedTrackIdx = 0;

	ClampTrackScroll();
}

void cToolhubMusicPlayer::ClampTrackScroll()
{
	if(mpTrackListCanvas == NULL)
	{
		mfTrackScrollY = 0.0f;
		return;
	}
	float fViewH = mpTrackListCanvas->GetSize().y;
	float fTotalH = 8.0f + (float)mvFilteredIndices.size() * (kTrackCardH + kTrackCardGap);
	float fMaxScroll = cMath::Max(0.0f, fTotalH - fViewH);
	mfTrackScrollY = cMath::Clamp(mfTrackScrollY, 0.0f, fMaxScroll);
}

void cToolhubMusicPlayer::EnsureSelectedVisible()
{
	if(mpTrackListCanvas == NULL || mlSelectedTrackIdx < 0) return;
	float fViewH = mpTrackListCanvas->GetSize().y;
	float fStep = kTrackCardH + kTrackCardGap;
	float fRowTop = 4.0f + (float)mlSelectedTrackIdx * fStep;
	float fRowBot = fRowTop + kTrackCardH;
	if(fRowTop < mfTrackScrollY)
		mfTrackScrollY = fRowTop - 4.0f;
	else if(fRowBot > mfTrackScrollY + fViewH - 4.0f)
		mfTrackScrollY = fRowBot - fViewH + 8.0f;
	ClampTrackScroll();
}

void cToolhubMusicPlayer::GetPlaybackTimes(double& afElapsed, double& afTotal) const
{
	afElapsed = 0.0;
	afTotal = 0.0;
	if(!mbPlaying || mpEngine == NULL || mpEngine->GetSound() == NULL) return;
	cMusicHandler* pMus = mpEngine->GetSound()->GetMusicHandler();
	if(pMus == NULL) return;
	cMusicEntry* pSong = pMus->GetCurrentSong();
	if(pSong == NULL || pSong->mpStream == NULL || pSong->msFileName != msActiveFileKey) return;
	afTotal = pSong->mpStream->GetTotalTime();
	afElapsed = pSong->mpStream->GetElapsedTime();
	if(afTotal > 0.0)
	{
		if(afElapsed < 0.0) afElapsed = 0.0;
		if(afElapsed > afTotal) afElapsed = afTotal;
	}
}

void cToolhubMusicPlayer::PlayFilteredIndex(int alIdx)
{
	if(mpEngine == NULL || mpEngine->GetSound() == NULL || mvFilteredIndices.empty())
		return;
	cMusicHandler* pMus = mpEngine->GetSound()->GetMusicHandler();
	if(pMus == NULL) return;

	if(alIdx < 0) alIdx = (int)mvFilteredIndices.size() - 1;
	if(alIdx >= (int)mvFilteredIndices.size()) alIdx = 0;

	int lAllIdx = mvFilteredIndices[alIdx];
	if(lAllIdx < 0 || lAllIdx >= (int)mvAllTracks.size()) return;

	const sTrackEntry& tr = mvAllTracks[lAllIdx];
	if(mpEngine->GetResources() && !tr.msDirPath.empty())
		mpEngine->GetResources()->AddResourceDir(tr.msDirPath, false);

	pMus->Resume();
	bool bLoop = (mlLoopMode == eLoopMode_LoopTrack);
	float fPlayVol = mbMuted ? 0.0f : mfVolume;
	if(pMus->Play(tr.msFileName, fPlayVol, 0.30f, bLoop, false))
	{
		mlCurrentTrackAllIdx = lAllIdx;
		msActiveFileKey = tr.msFileName;
		mbPlaying = true;
		mbPaused = false;
		mlSelectedTrackIdx = alIdx;
		EnsureSelectedVisible();
	}

	SyncPopupUI();
}

void cToolhubMusicPlayer::TogglePlayPause()
{
	if(mpEngine == NULL || mpEngine->GetSound() == NULL) return;
	cMusicHandler* pMus = mpEngine->GetSound()->GetMusicHandler();
	if(pMus == NULL) return;

	if(mbPlaying)
	{
		if(mbPaused)
		{
			pMus->Resume();
			mbPaused = false;
		}
		else
		{
			pMus->Pause();
			mbPaused = true;
		}
		SyncPopupUI();
		return;
	}

	int lSel = (mlSelectedTrackIdx >= 0 && mlSelectedTrackIdx < (int)mvFilteredIndices.size()) ? mlSelectedTrackIdx : 0;
	PlayFilteredIndex(lSel);
}

void cToolhubMusicPlayer::Stop()
{
	if(mpEngine && mpEngine->GetSound() && mpEngine->GetSound()->GetMusicHandler())
	{
		cMusicHandler* pMus = mpEngine->GetSound()->GetMusicHandler();
		if(mbPlaying)
		{
			if(mbPaused) pMus->Resume();
			pMus->Stop(0.25f);
		}
	}
	mbPlaying = false;
	mbPaused = false;
	msActiveFileKey.clear();
	SyncPopupUI();
}

void cToolhubMusicPlayer::NextTrack()
{
	if(mvFilteredIndices.empty()) return;
	int lCurFilt = -1;
	for(size_t i = 0; i < mvFilteredIndices.size(); ++i)
	{
		if(mvFilteredIndices[i] == mlCurrentTrackAllIdx)
		{
			lCurFilt = (int)i;
			break;
		}
	}

	if(mlLoopMode == eLoopMode_Shuffle && mvFilteredIndices.size() > 1)
	{
		int lNext = lCurFilt;
		for(int tries = 0; tries < 8 && lNext == lCurFilt; ++tries)
			lNext = rand() % (int)mvFilteredIndices.size();
		PlayFilteredIndex(lNext);
	}
	else
	{
		PlayFilteredIndex((lCurFilt + 1) % (int)mvFilteredIndices.size());
	}
}

void cToolhubMusicPlayer::PrevTrack()
{
	if(mvFilteredIndices.empty()) return;
	int lCurFilt = 0;
	for(size_t i = 0; i < mvFilteredIndices.size(); ++i)
	{
		if(mvFilteredIndices[i] == mlCurrentTrackAllIdx)
		{
			lCurFilt = (int)i;
			break;
		}
	}
	PlayFilteredIndex(lCurFilt - 1);
}

void cToolhubMusicPlayer::SeekFraction(float afFrac)
{
	if(!mbPlaying || mpEngine == NULL || mpEngine->GetSound() == NULL) return;
	cMusicHandler* pMus = mpEngine->GetSound()->GetMusicHandler();
	if(pMus == NULL) return;
	cMusicEntry* pSong = pMus->GetCurrentSong();
	if(pSong == NULL || pSong->mpStream == NULL || pSong->msFileName != msActiveFileKey) return;

	double fTotal = pSong->mpStream->GetTotalTime();
	if(fTotal <= 0.2) return;
	double fTarget = cMath::Clamp(afFrac, 0.0f, 0.992f) * fTotal;
	if(fTarget > fTotal - 0.15) fTarget = (fTotal - 0.15 > 0.0) ? (fTotal - 0.15) : 0.0;
	pSong->mpStream->SetElapsedTime(fTarget);
}

void cToolhubMusicPlayer::ToggleMute()
{
	if(mbMuted)
	{
		mbMuted = false;
		SetVolume(mfPreMuteVolume > 0.02f ? mfPreMuteVolume : 0.40f);
	}
	else
	{
		if(mfVolume > 0.02f) mfPreMuteVolume = mfVolume;
		mbMuted = true;
		SetVolume(0.0f);
	}
}

void cToolhubMusicPlayer::SetVolume(float afVol)
{
	mfVolume = cMath::Clamp(afVol, 0.0f, 1.0f);
	if(mfVolume > 0.005f)
	{
		mbMuted = false;
		mfPreMuteVolume = mfVolume;
	}
	else
	{
		mbMuted = true;
	}

	if(mbPlaying && mpEngine && mpEngine->GetSound() && mpEngine->GetSound()->GetMusicHandler())
	{
		cMusicEntry* pSong = mpEngine->GetSound()->GetMusicHandler()->GetCurrentSong();
		if(pSong && pSong->msFileName == msActiveFileKey)
		{
			pSong->mfMaxVolume = mfVolume;
			pSong->mfVolume = mfVolume;
			if(pSong->mpStream)
				pSong->mpStream->SetVolume(mfVolume);
		}
	}
}

void cToolhubMusicPlayer::SetLoopMode(int alMode)
{
	mlLoopMode = (alMode < 0) ? 0 : ((alMode > 2) ? 2 : alMode);
	if(mbPlaying && mpEngine && mpEngine->GetSound() && mpEngine->GetSound()->GetMusicHandler())
	{
		cMusicEntry* pSong = mpEngine->GetSound()->GetMusicHandler()->GetCurrentSong();
		if(pSong && pSong->msFileName == msActiveFileKey)
		{
			pSong->mbLoop = (mlLoopMode == eLoopMode_LoopTrack);
			if(pSong->mpStream)
				pSong->mpStream->SetLooping(pSong->mbLoop);
		}
	}
	SyncPopupUI();
}

void cToolhubMusicPlayer::SetAmbienceOnly(bool abX)
{
	if(mbAmbienceOnly == abX) return;
	mbAmbienceOnly = abX;
	RebuildFilteredList();
	SyncPopupUI();
}

void cToolhubMusicPlayer::Update(float afTimeStep)
{
	if(mbPendingClose)
	{
		ClosePopup();
		return;
	}

	// Release drag flags cleanly if mouse button was released outside our widgets
	if(mpEngine && mpEngine->GetInput() && mpEngine->GetInput()->GetMouse())
	{
		if(!mpEngine->GetInput()->GetMouse()->ButtonIsDown(eMouseButton_Left))
		{
			if(mbDraggingScrub)
			{
				SeekFraction(mfDragScrubFrac);
				mbDraggingScrub = false;
			}
			mbDraggingVol = false;
			mbDraggingTrackScroll = false;
		}
	}

	// Smoothly advance EQ visualizer clock + peak falloff
	if(mbPlaying && !mbPaused)
	{
		mfAnimTime += cMath::Clamp(afTimeStep, 0.0f, 0.05f);
		static const float kFreqs[7]  = { 3.1f, 4.7f, 6.2f, 5.1f, 7.3f, 4.1f, 2.9f };
		static const float kPhases[7] = { 0.0f, 1.3f, 2.7f, 0.8f, 3.5f, 2.1f, 4.4f };
		static const float kBias[7]   = { 0.62f, 0.85f, 1.0f, 0.92f, 0.96f, 0.78f, 0.56f };
		float fAmp = mbMuted ? 0.14f : (0.35f + 0.65f * sqrtf(mfVolume));
		for(int i = 0; i < 7; ++i)
		{
			float w = 0.5f + 0.30f * sinf(mfAnimTime * kFreqs[i] + kPhases[i])
					+ 0.20f * sinf(mfAnimTime * (kFreqs[i] * 1.73f) + kPhases[i] * 2.1f);
			float fBar = cMath::Clamp(w * kBias[i] * fAmp, 0.10f, 0.98f);
			if(fBar > mvEqPeak[i]) mvEqPeak[i] = fBar;
			else mvEqPeak[i] = cMath::Max(fBar, mvEqPeak[i] - afTimeStep * 0.55f);
		}
	}
	else
	{
		for(int i = 0; i < 7; ++i)
			mvEqPeak[i] = cMath::Max(0.12f, mvEqPeak[i] - afTimeStep * 0.9f);
	}

	if(!mbPlaying || mpEngine == NULL || mpEngine->GetSound() == NULL)
		return;

	cMusicHandler* pMus = mpEngine->GetSound()->GetMusicHandler();
	if(pMus == NULL) return;

	cMusicEntry* pCur = pMus->GetCurrentSong();
	if(pCur != NULL)
	{
		if(!msActiveFileKey.empty() && pCur->msFileName != msActiveFileKey)
		{
			mbPlaying = false;
			mbPaused = false;
			msActiveFileKey.clear();
			SyncPopupUI();
		}
	}
	else if(!mbPaused)
	{
		if(mlLoopMode == eLoopMode_AutoNext || mlLoopMode == eLoopMode_Shuffle)
		{
			NextTrack();
		}
		else
		{
			mbPlaying = false;
			mbPaused = false;
			msActiveFileKey.clear();
			SyncPopupUI();
		}
	}
}

//--------------------------------------------------------------------
// Vector Drawing Helpers
//--------------------------------------------------------------------

void cToolhubMusicPlayer::DrawRectBorder(const cVector3f& avPos, const cVector2f& avSize, const cColor& aCol)
{
	if(mpSet == NULL || mpWhiteGfx == NULL) return;
	mpSet->DrawGfx(mpWhiteGfx, avPos, cVector2f(avSize.x, 1.0f), aCol);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(avPos.x, avPos.y + avSize.y - 1.0f, avPos.z), cVector2f(avSize.x, 1.0f), aCol);
	mpSet->DrawGfx(mpWhiteGfx, avPos, cVector2f(1.0f, avSize.y), aCol);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(avPos.x + avSize.x - 1.0f, avPos.y, avPos.z), cVector2f(1.0f, avSize.y), aCol);
}

void cToolhubMusicPlayer::DrawRoundedBox(const cVector3f& avPos, const cVector2f& avSize, const cColor& aFill, const cColor& aBorder)
{
	if(mpSet == NULL || mpWhiteGfx == NULL) return;
	float fX = avPos.x, fY = avPos.y, fZ = avPos.z;
	float fW = avSize.x, fH = avSize.y;
	if(fW < 6.0f || fH < 6.0f)
	{
		mpSet->DrawGfx(mpWhiteGfx, avPos, avSize, aFill);
		return;
	}
	// Non-overlapping horizontal bands for crisp rounded corners with zero alpha overdraw
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fX + 2.0f, fY, fZ), cVector2f(fW - 4.0f, 1.0f), aFill);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fX + 1.0f, fY + 1.0f, fZ), cVector2f(fW - 2.0f, 1.0f), aFill);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fX, fY + 2.0f, fZ), cVector2f(fW, fH - 4.0f), aFill);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fX + 1.0f, fY + fH - 2.0f, fZ), cVector2f(fW - 2.0f, 1.0f), aFill);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fX + 2.0f, fY + fH - 1.0f, fZ), cVector2f(fW - 4.0f, 1.0f), aFill);

	if(aBorder.a > 0.01f)
	{
		float fBZ = fZ + 0.02f;
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fX + 2.0f, fY, fBZ), cVector2f(fW - 4.0f, 1.0f), aBorder);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fX + 2.0f, fY + fH - 1.0f, fBZ), cVector2f(fW - 4.0f, 1.0f), aBorder);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fX, fY + 2.0f, fBZ), cVector2f(1.0f, fH - 4.0f), aBorder);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fX + fW - 1.0f, fY + 2.0f, fBZ), cVector2f(1.0f, fH - 4.0f), aBorder);
		// Corner anti-alias dots
		cColor cDot(aBorder.r, aBorder.g, aBorder.b, aBorder.a * 0.72f);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fX + 1.0f, fY + 1.0f, fBZ), cVector2f(1.0f, 1.0f), cDot);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fX + fW - 2.0f, fY + 1.0f, fBZ), cVector2f(1.0f, 1.0f), cDot);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fX + 1.0f, fY + fH - 2.0f, fBZ), cVector2f(1.0f, 1.0f), cDot);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fX + fW - 2.0f, fY + fH - 2.0f, fBZ), cVector2f(1.0f, 1.0f), cDot);
	}
}

void cToolhubMusicPlayer::DrawTriangleRight(float afCx, float afCy, float afW, float afH, float afZ, const cColor& aCol)
{
	if(mpSet == NULL || mpWhiteGfx == NULL) return;
	float fHalfH = afH * 0.5f;
	float fLeft = floorf(afCx - afW * 0.45f);
	int lSteps = (int)ceilf(afH);
	for(int i = 0; i < lSteps; ++i)
	{
		float fy = -fHalfH + (float)i + 0.5f;
		float fFrac = 1.0f - fabsf(fy) / (fHalfH + 0.35f);
		float fw = cMath::Max(1.0f, afW * fFrac);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fLeft, afCy + fy - 0.5f, afZ), cVector2f(fw, 1.0f), aCol);
	}
}

void cToolhubMusicPlayer::DrawTriangleLeft(float afCx, float afCy, float afW, float afH, float afZ, const cColor& aCol)
{
	if(mpSet == NULL || mpWhiteGfx == NULL) return;
	float fHalfH = afH * 0.5f;
	float fRight = floorf(afCx + afW * 0.45f);
	int lSteps = (int)ceilf(afH);
	for(int i = 0; i < lSteps; ++i)
	{
		float fy = -fHalfH + (float)i + 0.5f;
		float fFrac = 1.0f - fabsf(fy) / (fHalfH + 0.35f);
		float fw = cMath::Max(1.0f, afW * fFrac);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fRight - fw, afCy + fy - 0.5f, afZ), cVector2f(fw, 1.0f), aCol);
	}
}

//--------------------------------------------------------------------
// Floating Studio Mini-Player Window Construction
//--------------------------------------------------------------------

void cToolhubMusicPlayer::TogglePopup(cGuiSet* apSet)
{
	if(apSet == NULL) return;
	if(mpWindow != NULL)
	{
		bool bSameSet = (mpSet == apSet);
		ClosePopup();
		if(bSameSet) return;
	}

	EnsureGraphicsLoaded();
	if(mvAllTracks.empty())
		ScanMusicFolders();

	mpSet = apSet;
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();

	mpWindow = mpSet->CreateWidgetWindow(eWidgetWindowButtonFlag_ButtonClose,
		cVector3f(0, 0, 16.0f), cVector2f(kDeckW, kDeckH), _W("Ambient Music Player"), NULL, "ToolhubMusicPlayer");
	mpWindow->AddCallback(eGuiMessage_WindowClose, this, kGuiCallback(Window_Close));

	float fY = 32.0f;

	// 1. Hero "Now Playing" Deck (Animated EQ + Title + Live Seek Bar)
	mpHeroCanvas = mpSet->CreateWidgetFrame(cVector3f(kDeckPad, fY, 0.5f), cVector2f(kDeckInW, 114.0f), false, mpWindow);
	mpHeroCanvas->SetDrawBackground(false);
	mpHeroCanvas->SetClipActive(true);
	mpHeroCanvas->AddCallback(eGuiMessage_OnDraw,     this, kGuiCallback(Hero_OnDraw));
	mpHeroCanvas->AddCallback(eGuiMessage_MouseDown,  this, kGuiCallback(Hero_MouseDown));
	mpHeroCanvas->AddCallback(eGuiMessage_MouseMove,  this, kGuiCallback(Hero_MouseMove));
	mpHeroCanvas->AddCallback(eGuiMessage_MouseUp,    this, kGuiCallback(Hero_MouseUp));
	mpHeroCanvas->AddCallback(eGuiMessage_MouseLeave, this, kGuiCallback(Hero_MouseLeave));
	fY += 122.0f;

	// 2. Modern Vector Transport + Volume Slider Console
	mpTransportCanvas = mpSet->CreateWidgetFrame(cVector3f(kDeckPad, fY, 0.5f), cVector2f(kDeckInW, 56.0f), false, mpWindow);
	mpTransportCanvas->SetDrawBackground(false);
	mpTransportCanvas->AddCallback(eGuiMessage_OnDraw,     this, kGuiCallback(Transport_OnDraw));
	mpTransportCanvas->AddCallback(eGuiMessage_MouseDown,  this, kGuiCallback(Transport_MouseDown));
	mpTransportCanvas->AddCallback(eGuiMessage_MouseMove,  this, kGuiCallback(Transport_MouseMove));
	mpTransportCanvas->AddCallback(eGuiMessage_MouseUp,    this, kGuiCallback(Transport_MouseUp));
	mpTransportCanvas->AddCallback(eGuiMessage_MouseLeave, this, kGuiCallback(Transport_MouseLeave));
	fY += 64.0f;

	// 3. Sleek Segmented Control Strip: [Ambience | All]   [Loop | Auto-Next | Shuffle]
	mpSegmentCanvas = mpSet->CreateWidgetFrame(cVector3f(kDeckPad, fY, 0.5f), cVector2f(kDeckInW, 28.0f), false, mpWindow);
	mpSegmentCanvas->SetDrawBackground(false);
	mpSegmentCanvas->AddCallback(eGuiMessage_OnDraw,     this, kGuiCallback(Segment_OnDraw));
	mpSegmentCanvas->AddCallback(eGuiMessage_MouseDown,  this, kGuiCallback(Segment_MouseDown));
	mpSegmentCanvas->AddCallback(eGuiMessage_MouseMove,  this, kGuiCallback(Segment_MouseMove));
	mpSegmentCanvas->AddCallback(eGuiMessage_MouseLeave, this, kGuiCallback(Segment_MouseLeave));
	fY += 36.0f;

	// 4. Quick Search + Track Count + Rescan Row
	mpImgSearchIcon = mpSet->CreateWidgetImage("", cVector3f(kDeckPad + 2.0f, fY + 5.0f, 0.5f), cVector2f(14.0f, 14.0f), eGuiMaterial_Alpha, false, mpWindow);
	if(mpIconSearch) mpImgSearchIcon->SetImage(mpIconSearch);

	mpTxtSearch = mpSet->CreateWidgetTextBox(cVector3f(kDeckPad + 20.0f, fY, 0.5f), cVector2f(208.0f, 24.0f), msSearchFilter, mpWindow);
	mpTxtSearch->SetToolTip(_W("Filter tracks by title, artist, album, or filename"));
	mpTxtSearch->SetToolTipEnabled(true);
	mpTxtSearch->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(SearchText_Changed));

	mpLblTrackCount = mpSet->CreateWidgetLabel(cVector3f(kDeckPad + 232.0f, fY + 5.0f, 0.5f), cVector2f(78.0f, 16.0f), _W("0 tracks"), mpWindow);
	mpLblTrackCount->SetDefaultFontSize(cVector2f(10.0f));
	mpLblTrackCount->SetTextAlign(eFontAlign_Right);
	mpLblTrackCount->SetDefaultFontColor(pal.mTextMuted);

	mpBtnRescan = mpSet->CreateWidgetButton(cVector3f(kDeckW - kDeckPad - 72.0f, fY, 0.5f), cVector2f(72.0f, 24.0f), _W("Rescan"), mpWindow);
	mpBtnRescan->SetDefaultFontSize(cVector2f(10.2f));
	if(mpIconReload) mpBtnRescan->SetImage(mpIconReload, false);
	mpBtnRescan->SetToolTip(_W("Rescan music folder for new .ogg tracks"));
	mpBtnRescan->SetToolTipEnabled(true);
	mpBtnRescan->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(RescanBtn_Pressed));
	fY += 30.0f;

	// 5. Music Source Folder Row
	mpImgFolderIcon = mpSet->CreateWidgetImage("", cVector3f(kDeckPad + 2.0f, fY + 5.0f, 0.5f), cVector2f(14.0f, 14.0f), eGuiMaterial_Alpha, false, mpWindow);
	if(mpIconFolder) mpImgFolderIcon->SetImage(mpIconFolder);

	mpTxtMusicDir = mpSet->CreateWidgetTextBox(cVector3f(kDeckPad + 20.0f, fY, 0.5f), cVector2f(248.0f, 24.0f), _W(""), mpWindow);
	mpTxtMusicDir->SetToolTip(_W("Music folder path (paste path + Enter, or click Browse)"));
	mpTxtMusicDir->SetToolTipEnabled(true);
	mpTxtMusicDir->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(FolderCommit_Action));

	mpBtnBrowseDir = mpSet->CreateWidgetButton(cVector3f(kDeckW - kDeckPad - 116.0f, fY, 0.5f), cVector2f(64.0f, 24.0f), _W("Browse"), mpWindow);
	mpBtnBrowseDir->SetDefaultFontSize(cVector2f(10.2f));
	mpBtnBrowseDir->SetToolTip(_W("Select a game or music/ folder (automatically scans all subfolders for .ogg tracks)"));
	mpBtnBrowseDir->SetToolTipEnabled(true);
	mpBtnBrowseDir->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(FolderBrowse_Pressed));

	mpBtnAutoDir = mpSet->CreateWidgetButton(cVector3f(kDeckW - kDeckPad - 48.0f, fY, 0.5f), cVector2f(48.0f, 24.0f), _W("Auto"), mpWindow);
	mpBtnAutoDir->SetDefaultFontSize(cVector2f(10.2f));
	mpBtnAutoDir->SetToolTip(_W("Reset to auto-detected Amnesia music/ folder"));
	mpBtnAutoDir->SetToolTipEnabled(true);
	mpBtnAutoDir->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(FolderAuto_Pressed));
	fY += 32.0f;

	// 6. Modern Custom-Drawn Scrollable Track Card Deck
	mpTrackListCanvas = mpSet->CreateWidgetFrame(cVector3f(kDeckPad, fY, 0.5f), cVector2f(kDeckInW, kDeckH - fY - 14.0f), false, mpWindow);
	mpTrackListCanvas->SetDrawBackground(true);
	mpTrackListCanvas->SetBackgroundZ(0.0f);
	mpTrackListCanvas->SetBackGroundColor(pal.mInputWell);
	mpTrackListCanvas->SetClipActive(true);
	mpTrackListCanvas->AddCallback(eGuiMessage_OnDraw,           this, kGuiCallback(TrackList_OnDraw));
	mpTrackListCanvas->AddCallback(eGuiMessage_MouseDown,        this, kGuiCallback(TrackList_MouseDown));
	mpTrackListCanvas->AddCallback(eGuiMessage_MouseDoubleClick, this, kGuiCallback(TrackList_MouseDoubleClick));
	mpTrackListCanvas->AddCallback(eGuiMessage_MouseMove,        this, kGuiCallback(TrackList_MouseMove));
	mpTrackListCanvas->AddCallback(eGuiMessage_MouseUp,          this, kGuiCallback(TrackList_MouseUp));
	mpTrackListCanvas->AddCallback(eGuiMessage_MouseLeave,       this, kGuiCallback(TrackList_MouseLeave));

	RepositionPopup();
	ClampTrackScroll();
	EnsureSelectedVisible();
	RefreshPopupTheme();
	SyncPopupUI();
}

void cToolhubMusicPlayer::ClosePopup()
{
	mbPendingClose = false;
	mbDraggingScrub = false;
	mbDraggingVol = false;
	mbDraggingTrackScroll = false;
	mbHoverScrub = false;
	mlHoverTransportBtn = -1;
	mlHoverSegmentBtn = -1;
	mlHoveredTrackIdx = -1;

	if(mpWindow && mpSet)
		mpSet->DestroyWidget(mpWindow, true);
	mpWindow = NULL;
	mpSet = NULL;
	mpHeroCanvas = NULL;
	mpTransportCanvas = NULL;
	mpSegmentCanvas = NULL;
	mpImgSearchIcon = NULL;
	mpTxtSearch = NULL;
	mpLblTrackCount = NULL;
	mpBtnRescan = NULL;
	mpImgFolderIcon = NULL;
	mpTxtMusicDir = NULL;
	mpBtnBrowseDir = NULL;
	mpBtnAutoDir = NULL;
	mpTrackListCanvas = NULL;
}

void cToolhubMusicPlayer::RepositionPopup()
{
	if(mpWindow == NULL || mpSet == NULL) return;
	cVector2f vSc = mpSet->GetVirtualSize();
	cVector2f vSz = mpWindow->GetSize();
	float fX = cMath::Max(8.0f, floorf(vSc.x - vSz.x - 12.0f));
	float fY = 38.0f;
	if(fY + vSz.y > vSc.y - 8.0f)
		fY = cMath::Max(8.0f, floorf(vSc.y - vSz.y - 8.0f));
	mpWindow->SetPosition(cVector3f(fX, fY, 16.0f));
}

void cToolhubMusicPlayer::RefreshPopupTheme()
{
	if(mpWindow == NULL) return;
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	if(mpLblTrackCount)    mpLblTrackCount->SetDefaultFontColor(pal.mTextMuted);
	if(mpTrackListCanvas)  mpTrackListCanvas->SetBackGroundColor(pal.mInputWell);
}

void cToolhubMusicPlayer::SyncPopupUI()
{
	if(mpWindow == NULL) return;
	mbSyncingUI = true;

	if(mpLblTrackCount)
	{
		tWString sCnt = cString::ToStringW((int)mvFilteredIndices.size())
			+ (mvFilteredIndices.size() == 1 ? _W(" track") : _W(" tracks"));
		mpLblTrackCount->SetText(sCnt);
	}
	if(mpTxtMusicDir && !mpTxtMusicDir->HasFocus())
	{
		tWString sShow = !msCustomMusicDir.empty() ? msCustomMusicDir
			: (msGameDir.empty() ? (cString::AddSlashAtEndW(cPlatform::GetWorkingDir()) + _W("music/")) : (msGameDir + _W("music/")));
		if(mpTxtMusicDir->GetText() != sShow)
			mpTxtMusicDir->SetText(sShow);
	}

	mbSyncingUI = false;
}

//--------------------------------------------------------------------
// 1. Hero "Now Playing" Deck Drawing & Scrubbing
//--------------------------------------------------------------------

bool cToolhubMusicPlayer::Hero_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpHeroCanvas == NULL || mpWhiteGfx == NULL || mpSet == NULL) return true;
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	iFontData* pFont = (mpSet->GetSkin() && mpSet->GetSkin()->GetFont(eGuiSkinFont_Default))
		? mpSet->GetSkin()->GetFont(eGuiSkinFont_Default)->mpFont : NULL;

	cVector3f vP = mpHeroCanvas->GetGlobalPosition();
	cVector2f vS = mpHeroCanvas->GetSize();
	float fZ = vP.z + 0.1f;

	const cColor colLive(0.16f, 0.86f, 0.54f, 1.0f);
	const cColor colCyan(0.22f, 0.80f, 0.96f, 1.0f);
	const cColor colPause(0.96f, 0.72f, 0.22f, 1.0f);
	cColor colState = (mbPlaying && !mbPaused) ? colLive : (mbPlaying ? colPause : pal.mAccent);

	// Card background with subtle ambient state tint
	cColor colBg = BlendColor(pal.mCardSurface, colState, (mbPlaying && !mbPaused) ? 0.10f : (mbPlaying ? 0.08f : 0.04f));
	cColor colRim = cColor(colState.r, colState.g, colState.b, (mbPlaying && !mbPaused) ? 0.55f : 0.28f);
	DrawRoundedBox(cVector3f(vP.x, vP.y, fZ), vS, colBg, colRim);

	// Top soft specular sheen
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vP.x + 5.0f, vP.y + 1.0f, fZ + 0.04f),
		cVector2f(vS.x - 10.0f, 1.0f), cColor(1.0f, 1.0f, 1.0f, 0.14f));

	// Vibrant 4px left state stripe
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vP.x + 1.0f, vP.y + 2.0f, fZ + 0.04f),
		cVector2f(4.0f, vS.y - 4.0f), colState);

	// Left Album / Live Spectrum Visualizer Chamber (54x54)
	float fEqX = vP.x + 14.0f;
	float fEqY = vP.y + 11.0f;
	float fEqSz = 54.0f;
	cColor colWell = BlendColor(pal.mInputWell, colState, 0.08f);
	DrawRoundedBox(cVector3f(fEqX, fEqY, fZ + 0.05f), cVector2f(fEqSz, fEqSz),
		colWell, cColor(colState.r, colState.g, colState.b, 0.36f));

	// 7 Animated Spectrum Equalizer Bars
	static const float kFreqs[7]  = { 3.1f, 4.7f, 6.2f, 5.1f, 7.3f, 4.1f, 2.9f };
	static const float kPhases[7] = { 0.0f, 1.3f, 2.7f, 0.8f, 3.5f, 2.1f, 4.4f };
	static const float kBias[7]   = { 0.62f, 0.85f, 1.0f, 0.92f, 0.96f, 0.78f, 0.56f };
	static const float kIdle[7]   = { 0.18f, 0.30f, 0.44f, 0.34f, 0.48f, 0.26f, 0.18f };

	float fBarW = 4.0f;
	float fBarGap = 2.5f;
	float fBarsTotalW = 7.0f * fBarW + 6.0f * fBarGap;
	float fBarsStartX = fEqX + floorf((fEqSz - fBarsTotalW) * 0.5f);
	float fBarsBaseY = fEqY + fEqSz - 7.0f;
	float fBarsMaxH = fEqSz - 16.0f;
	float fAmp = mbMuted ? 0.14f : (0.35f + 0.65f * sqrtf(mfVolume));

	for(int i = 0; i < 7; ++i)
	{
		float fFrac = kIdle[i];
		if(mbPlaying && !mbPaused)
		{
			float w = 0.5f + 0.30f * sinf(mfAnimTime * kFreqs[i] + kPhases[i])
					+ 0.20f * sinf(mfAnimTime * (kFreqs[i] * 1.73f) + kPhases[i] * 2.1f);
			fFrac = cMath::Clamp(w * kBias[i] * fAmp, 0.10f, 0.98f);
		}
		else if(mbPlaying && mbPaused)
		{
			fFrac = kIdle[i] * 0.75f;
		}
		else
		{
			fFrac = kIdle[i] * 0.55f;
		}

		float fBH = cMath::Max(3.0f, floorf(fFrac * fBarsMaxH));
		float fBX = fBarsStartX + (float)i * (fBarW + fBarGap);
		float fBY = fBarsBaseY - fBH;
		float fGradT = (float)i / 6.0f;
		cColor cBar = (mbPlaying && !mbPaused)
			? BlendColor(colLive, colCyan, fGradT)
			: (mbPlaying ? cColor(colPause.r, colPause.g, colPause.b, 0.85f)
						 : cColor(pal.mAccent.r, pal.mAccent.g, pal.mAccent.b, 0.45f));
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fBX, fBY, fZ + 0.08f), cVector2f(fBarW, fBH), cBar);

		// Floating bright peak cap while playing
		if(mbPlaying && !mbPaused)
		{
			float fPeakH = cMath::Max(fBH + 2.0f, floorf(mvEqPeak[i] * fBarsMaxH));
			float fPeakY = cMath::Max(fEqY + 5.0f, fBarsBaseY - fPeakH);
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fBX, fPeakY, fZ + 0.10f), cVector2f(fBarW, 2.0f),
				cColor(0.88f, 1.0f, 0.96f, 0.92f));
		}
	}

	// Right-side Metadata Block
	float fMetaX = vP.x + 78.0f;
	float fBadgeW = 62.0f;
	float fBadgeX = vP.x + vS.x - fBadgeW - 10.0f;
	float fBadgeY = vP.y + 11.0f;

	// Live / Paused / Ready Status Pill (Top-Right)
	cColor cBadgeBg(colState.r * 0.28f, colState.g * 0.28f, colState.b * 0.28f, 0.92f);
	cColor cBadgeRim(colState.r, colState.g, colState.b, 0.72f);
	DrawRoundedBox(cVector3f(fBadgeX, fBadgeY, fZ + 0.06f), cVector2f(fBadgeW, 18.0f), cBadgeBg, cBadgeRim);
	if(mpCircleGfx)
	{
		float fPulse = (mbPlaying && !mbPaused) ? (0.65f + 0.35f * sinf(mfAnimTime * 4.5f)) : 0.85f;
		mpSet->DrawGfx(mpCircleGfx, cVector3f(fBadgeX + 6.0f, fBadgeY + 5.5f, fZ + 0.10f),
			cVector2f(7.0f, 7.0f), cColor(colState.r, colState.g, colState.b, fPulse));
	}
	if(pFont)
	{
		const wchar_t* pStat = (mbPlaying && !mbPaused) ? L"LIVE" : (mbPlaying ? L"PAUSED" : L"READY");
		mpSet->DrawFont(pStat, pFont, cVector3f(fBadgeX + 17.0f, fBadgeY + 3.5f, fZ + 0.10f),
			cVector2f(9.2f, 9.2f), cColor(0.96f, 0.99f, 1.0f, 1.0f), eFontAlign_Left);
	}

	// Track Title + Category Pill + Artist / Composer Credits
	if(pFont)
	{
		bool bHasTrack = (mlCurrentTrackAllIdx >= 0 && mlCurrentTrackAllIdx < (int)mvAllTracks.size() && mbPlaying);
		const sTrackEntry* pCurTr = bHasTrack ? &mvAllTracks[mlCurrentTrackAllIdx] : NULL;
		tWString sTitle = bHasTrack
			? (!pCurTr->msMetaTitle.empty() ? pCurTr->msMetaTitle : pCurTr->msDisplayName)
			: _W("No Track Playing");
		float fTitleMaxW = fBadgeX - fMetaX - 8.0f;
		cVector2f vTitleSz(12.2f, 12.2f);
		mpSet->DrawFont(FitTextEllipsis(pFont, sTitle, vTitleSz, fTitleMaxW), pFont,
			cVector3f(fMetaX, vP.y + 12.0f, fZ + 0.08f), vTitleSz,
			bHasTrack ? pal.mTextTitle : pal.mTextMuted, eFontAlign_Left);

		float fSubY = vP.y + 32.0f;
		float fCurX = fMetaX;
		if(bHasTrack)
		{
			eTrackKind kind = pCurTr->mKind;
			cColor kCol = GetTrackKindColor(kind);
			tWString sTag = GetTrackKindTag(kind);
			cVector2f vTagSz(8.8f, 8.8f);
			float fTagW = pFont->GetLength(vTagSz, sTag.c_str()) + 12.0f;
			DrawRoundedBox(cVector3f(fCurX, fSubY, fZ + 0.06f), cVector2f(fTagW, 15.0f),
				cColor(kCol.r * 0.25f, kCol.g * 0.25f, kCol.b * 0.25f, 0.92f),
				cColor(kCol.r, kCol.g, kCol.b, 0.65f));
			mpSet->DrawFont(sTag, pFont, cVector3f(fCurX + fTagW * 0.5f, fSubY + 2.5f, fZ + 0.10f),
				vTagSz, cColor(cMath::Min(1.0f, kCol.r * 0.55f + 0.45f), cMath::Min(1.0f, kCol.g * 0.55f + 0.45f), cMath::Min(1.0f, kCol.b * 0.55f + 0.45f), 1.0f), eFontAlign_Center);
			fCurX += fTagW + 8.0f;

			float fSubMaxW = (vP.x + vS.x - 10.0f) - fCurX;
			if(!pCurTr->msMetaArtist.empty())
			{
				tWString sCredit = pCurTr->msMetaArtist;
				if(!pCurTr->msMetaAlbum.empty())
					sCredit += _W("  -  ") + pCurTr->msMetaAlbum;
				cColor cCredit = BlendColor(pal.mTextPrimary, colCyan, 0.30f);
				mpSet->DrawFont(FitTextEllipsis(pFont, sCredit, cVector2f(10.2f, 10.2f), fSubMaxW), pFont,
					cVector3f(fCurX, fSubY + 1.5f, fZ + 0.08f), cVector2f(10.2f, 10.2f), cCredit, eFontAlign_Left);
			}
			else
			{
				static const wchar_t* kModes[3] = { L"Loop Track", L"Auto-Next", L"Shuffle" };
				int lM = (mlLoopMode < 0) ? 0 : ((mlLoopMode > 2) ? 2 : mlLoopMode);
				mpSet->DrawFont(kModes[lM], pFont, cVector3f(fCurX, fSubY + 2.0f, fZ + 0.08f),
					cVector2f(10.0f, 10.0f), pal.mTextMuted, eFontAlign_Left);
			}
		}
		else
		{
			tWString sHint = mvAllTracks.empty()
				? _W("Click Browse below to select a music/ folder")
				: _W("Double-click any track below to play");
			mpSet->DrawFont(sHint, pFont, cVector3f(fCurX, fSubY + 1.5f, fZ + 0.08f),
				cVector2f(10.0f, 10.0f), pal.mTextMuted, eFontAlign_Left);
		}

		// Secondary info row (Album / Filename / Track index)
		tWString sInfo;
		if(bHasTrack)
		{
			int lPos = 0;
			for(size_t i = 0; i < mvFilteredIndices.size(); ++i)
				if(mvFilteredIndices[i] == mlCurrentTrackAllIdx) { lPos = (int)i + 1; break; }
			static const wchar_t* kModes[3] = { L"Loop", L"Auto-Next", L"Shuffle" };
			int lM = (mlLoopMode < 0) ? 0 : ((mlLoopMode > 2) ? 2 : mlLoopMode);
			if(lPos > 0)
				sInfo = _W("Track ") + cString::ToStringW(lPos) + _W("/") + cString::ToStringW((int)mvFilteredIndices.size()) + _W("  |  ") + kModes[lM];
			else
				sInfo = kModes[lM];
			if(!pCurTr->msMetaTitle.empty() && pCurTr->msMetaTitle != pCurTr->msDisplayName)
				sInfo += _W("  |  ") + pCurTr->msDisplayName;
			else if(pCurTr->msMetaArtist.empty() && !pCurTr->msMetaAlbum.empty())
				sInfo += _W("  |  ") + pCurTr->msMetaAlbum;
			else if(pCurTr->msMetaArtist.empty())
				sInfo += _W("  |  OGG Stream");
		}
		else
		{
			sInfo = cString::ToStringW((int)mvAllTracks.size()) + _W(" .ogg tracks indexed  |  Persists across tabs");
		}
		mpSet->DrawFont(FitTextEllipsis(pFont, sInfo, cVector2f(9.4f, 9.4f), vS.x - 90.0f), pFont,
			cVector3f(fMetaX, vP.y + 52.0f, fZ + 0.08f), cVector2f(9.4f, 9.4f),
			cColor(pal.mTextMuted.r, pal.mTextMuted.g, pal.mTextMuted.b, 0.82f), eFontAlign_Left);
	}

	// Subtle divider above progress bar
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vP.x + 12.0f, vP.y + 74.0f, fZ + 0.05f),
		cVector2f(vS.x - 24.0f, 1.0f), cColor(pal.mBorderSubtle.r, pal.mBorderSubtle.g, pal.mBorderSubtle.b, 0.55f));

	// Live Progress & Interactive Seek Bar
	double fElapsed = 0.0, fTotal = 0.0;
	GetPlaybackTimes(fElapsed, fTotal);
	float fFrac = (fTotal > 0.05) ? cMath::Clamp((float)(fElapsed / fTotal), 0.0f, 1.0f) : 0.0f;
	if(mbDraggingScrub)
	{
		fFrac = mfDragScrubFrac;
		fElapsed = fTotal * (double)fFrac;
	}

	float fBarX = vP.x + kScrubX;
	float fBarY = vP.y + kScrubY;

	// Recessed groove
	DrawRoundedBox(cVector3f(fBarX, fBarY, fZ + 0.06f), cVector2f(kScrubW, kScrubH),
		pal.mInputWell, cColor(pal.mBorderSubtle.r, pal.mBorderSubtle.g, pal.mBorderSubtle.b, 0.65f));

	// Glowing active progress fill (segmented smooth gradient)
	float fFillW = floorf(kScrubW * fFrac);
	if(fFillW >= 2.0f && mbPlaying)
	{
		const int kSegs = 12;
		float fSegW = fFillW / (float)kSegs;
		for(int s = 0; s < kSegs; ++s)
		{
			float fT = (float)s / (float)(kSegs - 1);
			cColor cSeg = mbPaused ? colPause : BlendColor(colState, colCyan, fT * 0.75f);
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fBarX + (float)s * fSegW, fBarY + 1.0f, fZ + 0.08f),
				cVector2f(fSegW + 0.5f, kScrubH - 2.0f), cSeg);
		}
	}

	// Interactive circular playhead knob
	if(mbPlaying && mpCircleGfx)
	{
		float fKnobSz = (mbDraggingScrub || mbHoverScrub) ? 14.0f : 11.0f;
		float fKx = fBarX + fFillW - fKnobSz * 0.5f;
		float fKy = fBarY + kScrubH * 0.5f - fKnobSz * 0.5f;
		if((mbDraggingScrub || mbHoverScrub) && mpRingGfx)
		{
			mpSet->DrawGfx(mpRingGfx, cVector3f(fKx - 3.0f, fKy - 3.0f, fZ + 0.09f),
				cVector2f(fKnobSz + 6.0f, fKnobSz + 6.0f), cColor(colState.r, colState.g, colState.b, 0.55f));
		}
		mpSet->DrawGfx(mpCircleGfx, cVector3f(fKx, fKy, fZ + 0.11f),
			cVector2f(fKnobSz, fKnobSz), cColor(0.96f, 0.99f, 1.0f, 1.0f));
	}

	// Timestamps (MM:SS)
	if(pFont)
	{
		cVector2f vTimeSz(9.6f, 9.6f);
		tWString sElap = mbPlaying ? FormatTimeMMSS(fElapsed) : _W("--:--");
		tWString sTot  = (mbPlaying && fTotal > 0.05) ? FormatTimeMMSS(fTotal) : _W("--:--");
		mpSet->DrawFont(sElap, pFont, cVector3f(vP.x + 12.0f, fBarY - 2.5f, fZ + 0.08f),
			vTimeSz, mbPlaying ? pal.mTextPrimary : pal.mTextMuted, eFontAlign_Left);
		mpSet->DrawFont(sTot, pFont, cVector3f(vP.x + vS.x - 12.0f, fBarY - 2.5f, fZ + 0.08f),
			vTimeSz, pal.mTextMuted, eFontAlign_Right);
	}

	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubMusicPlayer, Hero_OnDraw);

bool cToolhubMusicPlayer::Hero_MouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if((aData.mlVal & eGuiMouseButton_Left) == 0 || mpHeroCanvas == NULL || !mbPlaying) return true;
	cVector2f vLocal = aData.mvPos - cVector2f(mpHeroCanvas->GetGlobalPosition().x, mpHeroCanvas->GetGlobalPosition().y);
	if(vLocal.y >= 74.0f && vLocal.x >= kScrubX - 8.0f && vLocal.x <= kScrubX + kScrubW + 8.0f)
	{
		mbDraggingScrub = true;
		mfDragScrubFrac = cMath::Clamp((vLocal.x - kScrubX) / kScrubW, 0.0f, 0.992f);
		SeekFraction(mfDragScrubFrac);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubMusicPlayer, Hero_MouseDown);

bool cToolhubMusicPlayer::Hero_MouseMove(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpHeroCanvas == NULL) return true;
	cVector2f vLocal = aData.mvPos - cVector2f(mpHeroCanvas->GetGlobalPosition().x, mpHeroCanvas->GetGlobalPosition().y);
	mbHoverScrub = (mbPlaying && vLocal.y >= 74.0f && vLocal.x >= kScrubX - 8.0f && vLocal.x <= kScrubX + kScrubW + 8.0f);
	if(mbDraggingScrub)
	{
		mfDragScrubFrac = cMath::Clamp((vLocal.x - kScrubX) / kScrubW, 0.0f, 0.992f);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubMusicPlayer, Hero_MouseMove);

bool cToolhubMusicPlayer::Hero_MouseUp(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbDraggingScrub)
	{
		SeekFraction(mfDragScrubFrac);
		mbDraggingScrub = false;
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubMusicPlayer, Hero_MouseUp);

bool cToolhubMusicPlayer::Hero_MouseLeave(iWidget* apWidget, const cGuiMessageData& aData)
{
	mbHoverScrub = false;
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubMusicPlayer, Hero_MouseLeave);

//--------------------------------------------------------------------
// 2. Modern Vector Transport + Volume Slider Console
//--------------------------------------------------------------------

int cToolhubMusicPlayer::HitTestTransportButton(const cVector2f& avLocalPos) const
{
	// 0: Prev (12, 12, 32x32)
	if(avLocalPos.x >= 12.0f && avLocalPos.x <= 44.0f && avLocalPos.y >= 10.0f && avLocalPos.y <= 46.0f) return 0;
	// 1: Play/Pause circle (52, 8, 40x40)
	if(avLocalPos.x >= 50.0f && avLocalPos.x <= 94.0f && avLocalPos.y >= 6.0f && avLocalPos.y <= 50.0f) return 1;
	// 2: Stop (100, 12, 32x32)
	if(avLocalPos.x >= 100.0f && avLocalPos.x <= 132.0f && avLocalPos.y >= 10.0f && avLocalPos.y <= 46.0f) return 2;
	// 3: Next (140, 12, 32x32)
	if(avLocalPos.x >= 140.0f && avLocalPos.x <= 172.0f && avLocalPos.y >= 10.0f && avLocalPos.y <= 46.0f) return 3;
	// 4: Mute icon (192, 14, 26x28)
	if(avLocalPos.x >= 190.0f && avLocalPos.x <= 218.0f && avLocalPos.y >= 12.0f && avLocalPos.y <= 44.0f) return 4;
	// 5: Volume slider (222..338, 12..44)
	if(avLocalPos.x >= kVolSliderX - 6.0f && avLocalPos.x <= kVolSliderX + kVolSliderW + 6.0f && avLocalPos.y >= 10.0f && avLocalPos.y <= 46.0f) return 5;
	return -1;
}

bool cToolhubMusicPlayer::Transport_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpTransportCanvas == NULL || mpWhiteGfx == NULL || mpSet == NULL) return true;
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	iFontData* pFont = (mpSet->GetSkin() && mpSet->GetSkin()->GetFont(eGuiSkinFont_Default))
		? mpSet->GetSkin()->GetFont(eGuiSkinFont_Default)->mpFont : NULL;

	cVector3f vP = mpTransportCanvas->GetGlobalPosition();
	cVector2f vS = mpTransportCanvas->GetSize();
	float fZ = vP.z + 0.1f;

	const cColor colLive(0.16f, 0.86f, 0.54f, 1.0f);
	const cColor colCyan(0.22f, 0.80f, 0.96f, 1.0f);
	const cColor colPause(0.96f, 0.72f, 0.22f, 1.0f);
	const cColor colStop(0.94f, 0.36f, 0.36f, 1.0f);

	// Console deck frame
	DrawRoundedBox(cVector3f(vP.x, vP.y, fZ), vS, pal.mCardSurface, pal.mBorderSubtle);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vP.x + 4.0f, vP.y + 1.0f, fZ + 0.03f),
		cVector2f(vS.x - 8.0f, 1.0f), cColor(1.0f, 1.0f, 1.0f, 0.09f));

	auto DrawSmallBtnBg = [&](float afX, float afY, float afSz, bool abHover, bool abEnabled, const cColor& aHovAccent)
	{
		cColor cFill = !abEnabled
			? cColor(pal.mInputWell.r, pal.mInputWell.g, pal.mInputWell.b, 0.55f)
			: (abHover ? BlendColor(pal.mButtonUpTop, aHovAccent, 0.28f) : pal.mButtonUpTop);
		cColor cRim = !abEnabled
			? cColor(pal.mBorderSubtle.r, pal.mBorderSubtle.g, pal.mBorderSubtle.b, 0.45f)
			: (abHover ? cColor(aHovAccent.r, aHovAccent.g, aHovAccent.b, 0.90f) : pal.mBorderStrong);
		DrawRoundedBox(cVector3f(afX, afY, fZ + 0.05f), cVector2f(afSz, afSz), cFill, cRim);
	};

	// Prev Button (|<)
	{
		float fBx = vP.x + 12.0f, fBy = vP.y + 12.0f, fSz = 32.0f;
		bool bHov = (mlHoverTransportBtn == 0);
		bool bEn = !mvFilteredIndices.empty();
		DrawSmallBtnBg(fBx, fBy, fSz, bHov, bEn, pal.mAccent);
		cColor cIcon = bEn ? (bHov ? cColor(1, 1, 1, 1) : pal.mTextPrimary) : pal.mTextMuted;
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fBx + 9.0f, fBy + 10.5f, fZ + 0.09f), cVector2f(2.5f, 11.0f), cIcon);
		DrawTriangleLeft(fBx + 17.5f, fBy + 16.0f, 9.0f, 11.0f, fZ + 0.09f, cIcon);
	}

	// Hero Circular Play / Pause Button (40x40)
	{
		float fBx = vP.x + 52.0f, fBy = vP.y + 8.0f, fSz = 40.0f;
		bool bHov = (mlHoverTransportBtn == 1);
		cColor cAccent = (mbPlaying && !mbPaused) ? colLive : (mbPlaying ? colPause : pal.mAccent);
		cColor cFill = bHov ? BlendColor(cAccent, cColor(1, 1, 1, 1), 0.16f) : cAccent;

		if(mpRingGfx)
		{
			mpSet->DrawGfx(mpRingGfx, cVector3f(fBx - 3.0f, fBy - 3.0f, fZ + 0.05f),
				cVector2f(fSz + 6.0f, fSz + 6.0f), cColor(cAccent.r, cAccent.g, cAccent.b, bHov ? 0.55f : 0.30f));
		}
		if(mpCircleGfx)
		{
			mpSet->DrawGfx(mpCircleGfx, cVector3f(fBx, fBy, fZ + 0.07f), cVector2f(fSz, fSz), cFill);
		}
		else
		{
			DrawRoundedBox(cVector3f(fBx, fBy, fZ + 0.07f), cVector2f(fSz, fSz), cFill, cColor(1, 1, 1, 0.35f));
		}

		cColor cGlyph(0.06f, 0.08f, 0.10f, 0.96f);
		if(mbPlaying && !mbPaused)
		{
			// Crisp dual Pause bars
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fBx + 14.0f, fBy + 13.0f, fZ + 0.10f), cVector2f(4.0f, 14.0f), cGlyph);
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fBx + 22.0f, fBy + 13.0f, fZ + 0.10f), cVector2f(4.0f, 14.0f), cGlyph);
		}
		else
		{
			// Crisp optical-centered Play triangle
			DrawTriangleRight(fBx + 21.5f, fBy + 20.0f, 12.0f, 14.0f, fZ + 0.10f, cGlyph);
		}
	}

	// Stop Button (Square)
	{
		float fBx = vP.x + 100.0f, fBy = vP.y + 12.0f, fSz = 32.0f;
		bool bHov = (mlHoverTransportBtn == 2);
		DrawSmallBtnBg(fBx, fBy, fSz, bHov && mbPlaying, mbPlaying, colStop);
		cColor cIcon = mbPlaying
			? (bHov ? colStop : cColor(0.95f, 0.56f, 0.56f, 1.0f))
			: cColor(pal.mTextMuted.r, pal.mTextMuted.g, pal.mTextMuted.b, 0.48f);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fBx + 11.0f, fBy + 11.0f, fZ + 0.09f), cVector2f(10.0f, 10.0f), cIcon);
	}

	// Next Button (>|)
	{
		float fBx = vP.x + 140.0f, fBy = vP.y + 12.0f, fSz = 32.0f;
		bool bHov = (mlHoverTransportBtn == 3);
		bool bEn = !mvFilteredIndices.empty();
		DrawSmallBtnBg(fBx, fBy, fSz, bHov, bEn, pal.mAccent);
		cColor cIcon = bEn ? (bHov ? cColor(1, 1, 1, 1) : pal.mTextPrimary) : pal.mTextMuted;
		DrawTriangleRight(fBx + 14.5f, fBy + 16.0f, 9.0f, 11.0f, fZ + 0.09f, cIcon);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fBx + 20.5f, fBy + 10.5f, fZ + 0.09f), cVector2f(2.5f, 11.0f), cIcon);
	}

	// Subtle Vertical Console Divider
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(vP.x + 182.0f, vP.y + 12.0f, fZ + 0.05f),
		cVector2f(1.0f, vS.y - 24.0f), cColor(pal.mBorderStrong.r, pal.mBorderStrong.g, pal.mBorderStrong.b, 0.75f));

	// Clickable Speaker / Mute Toggle Button
	{
		float fMx = vP.x + 192.0f, fMy = vP.y + 15.0f;
		bool bHov = (mlHoverTransportBtn == 4);
		if(bHov || mbMuted)
		{
			DrawRoundedBox(cVector3f(fMx, fMy, fZ + 0.05f), cVector2f(26.0f, 26.0f),
				mbMuted ? cColor(0.50f, 0.16f, 0.16f, 0.55f) : pal.mButtonUpTop,
				mbMuted ? cColor(colStop.r, colStop.g, colStop.b, 0.80f) : pal.mBorderStrong);
		}
		if(mpIconAudio)
		{
			cColor cSpk = mbMuted ? cColor(0.95f, 0.44f, 0.44f, 0.72f) : cColor(1, 1, 1, bHov ? 1.0f : 0.88f);
			mpSet->DrawGfx(mpIconAudio, cVector3f(fMx + 5.5f, fMy + 5.5f, fZ + 0.09f), cVector2f(15.0f, 15.0f), cSpk);
		}
		if(mbMuted)
		{
			// Crisp diagonal mute slash
			for(int k = 0; k < 14; ++k)
			{
				mpSet->DrawGfx(mpWhiteGfx, cVector3f(fMx + 6.0f + (float)k, fMy + 6.0f + (float)k, fZ + 0.11f),
					cVector2f(2.0f, 2.0f), colStop);
			}
		}
	}

	// Interactive Horizontal Volume Slider
	{
		float fVx = vP.x + kVolSliderX;
		float fVy = vP.y + kVolSliderY;
		bool bHov = (mlHoverTransportBtn == 5 || mbDraggingVol);
		float fVisVol = mbMuted ? 0.0f : mfVolume;

		DrawRoundedBox(cVector3f(fVx, fVy, fZ + 0.06f), cVector2f(kVolSliderW, kVolSliderH),
			pal.mInputWell, cColor(pal.mBorderSubtle.r, pal.mBorderSubtle.g, pal.mBorderSubtle.b, 0.75f));

		float fFillW = floorf(kVolSliderW * fVisVol);
		if(fFillW >= 2.0f)
		{
			const int kSegs = 8;
			float fSegW = fFillW / (float)kSegs;
			for(int s = 0; s < kSegs; ++s)
			{
				float fT = (float)s / (float)(kSegs - 1);
				cColor cCol = BlendColor(pal.mAccent, colCyan, fT * 0.65f);
				mpSet->DrawGfx(mpWhiteGfx, cVector3f(fVx + (float)s * fSegW, fVy + 1.0f, fZ + 0.08f),
					cVector2f(fSegW + 0.5f, kVolSliderH - 2.0f), cCol);
			}
		}

		if(mpCircleGfx)
		{
			float fKnobSz = bHov ? 14.0f : 11.0f;
			float fKx = fVx + fFillW - fKnobSz * 0.5f;
			float fKy = fVy + kVolSliderH * 0.5f - fKnobSz * 0.5f;
			if(bHov && mpRingGfx)
			{
				mpSet->DrawGfx(mpRingGfx, cVector3f(fKx - 2.5f, fKy - 2.5f, fZ + 0.09f),
					cVector2f(fKnobSz + 5.0f, fKnobSz + 5.0f), cColor(pal.mAccent.r, pal.mAccent.g, pal.mAccent.b, 0.55f));
			}
			mpSet->DrawGfx(mpCircleGfx, cVector3f(fKx, fKy, fZ + 0.11f),
				cVector2f(fKnobSz, fKnobSz), mbMuted ? pal.mTextMuted : cColor(0.96f, 0.99f, 1.0f, 1.0f));
		}

		if(pFont)
		{
			tWString sPct = mbMuted ? _W("Mute") : (cString::ToStringW((int)floorf(mfVolume * 100.0f + 0.5f)) + _W("%"));
			mpSet->DrawFont(sPct, pFont, cVector3f(vP.x + vS.x - 10.0f, fVy - 3.0f, fZ + 0.09f),
				cVector2f(10.0f, 10.0f), mbMuted ? colStop : pal.mTextPrimary, eFontAlign_Right);
		}
	}

	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubMusicPlayer, Transport_OnDraw);

bool cToolhubMusicPlayer::Transport_MouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpTransportCanvas == NULL) return true;
	cVector2f vLocal = aData.mvPos - cVector2f(mpTransportCanvas->GetGlobalPosition().x, mpTransportCanvas->GetGlobalPosition().y);

	if(aData.mlVal & eGuiMouseButton_WheelUp)
	{
		SetVolume(mfVolume + 0.05f);
		return true;
	}
	if(aData.mlVal & eGuiMouseButton_WheelDown)
	{
		SetVolume(mfVolume - 0.05f);
		return true;
	}
	if((aData.mlVal & eGuiMouseButton_Left) == 0) return true;

	int lHit = HitTestTransportButton(vLocal);
	if(lHit == 0) PrevTrack();
	else if(lHit == 1) TogglePlayPause();
	else if(lHit == 2) Stop();
	else if(lHit == 3) NextTrack();
	else if(lHit == 4) ToggleMute();
	else if(lHit == 5)
	{
		mbDraggingVol = true;
		SetVolume((vLocal.x - kVolSliderX) / kVolSliderW);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubMusicPlayer, Transport_MouseDown);

bool cToolhubMusicPlayer::Transport_MouseMove(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpTransportCanvas == NULL) return true;
	cVector2f vLocal = aData.mvPos - cVector2f(mpTransportCanvas->GetGlobalPosition().x, mpTransportCanvas->GetGlobalPosition().y);
	mlHoverTransportBtn = HitTestTransportButton(vLocal);
	if(mbDraggingVol)
		SetVolume((vLocal.x - kVolSliderX) / kVolSliderW);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubMusicPlayer, Transport_MouseMove);

bool cToolhubMusicPlayer::Transport_MouseUp(iWidget* apWidget, const cGuiMessageData& aData)
{
	mbDraggingVol = false;
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubMusicPlayer, Transport_MouseUp);

bool cToolhubMusicPlayer::Transport_MouseLeave(iWidget* apWidget, const cGuiMessageData& aData)
{
	mlHoverTransportBtn = -1;
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubMusicPlayer, Transport_MouseLeave);

//--------------------------------------------------------------------
// 3. Sleek Segmented Filter & Playback Mode Strip
//--------------------------------------------------------------------

int cToolhubMusicPlayer::HitTestSegmentButton(const cVector2f& avLocalPos) const
{
	if(avLocalPos.y < 0.0f || avLocalPos.y > 28.0f) return -1;
	// Left pill dock (0..150): Ambience (0..84) | All (84..150)
	if(avLocalPos.x >= 0.0f && avLocalPos.x < 84.0f) return 0;
	if(avLocalPos.x >= 84.0f && avLocalPos.x <= 150.0f) return 1;
	// Right pill dock (162..388): Loop (162..226) | Auto-Next (226..312) | Shuffle (312..388)
	if(avLocalPos.x >= 162.0f && avLocalPos.x < 226.0f) return 2;
	if(avLocalPos.x >= 226.0f && avLocalPos.x < 312.0f) return 3;
	if(avLocalPos.x >= 312.0f && avLocalPos.x <= kDeckInW) return 4;
	return -1;
}

bool cToolhubMusicPlayer::Segment_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpSegmentCanvas == NULL || mpWhiteGfx == NULL || mpSet == NULL) return true;
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	iFontData* pFont = (mpSet->GetSkin() && mpSet->GetSkin()->GetFont(eGuiSkinFont_Default))
		? mpSet->GetSkin()->GetFont(eGuiSkinFont_Default)->mpFont : NULL;

	cVector3f vP = mpSegmentCanvas->GetGlobalPosition();
	float fZ = vP.z + 0.1f;

	const cColor colCyan(0.22f, 0.78f, 0.94f, 1.0f);
	const cColor colLive(0.18f, 0.84f, 0.54f, 1.0f);
	const cColor colViolet(0.68f, 0.48f, 0.96f, 1.0f);

	// Two sleek recessed pill docks
	DrawRoundedBox(cVector3f(vP.x, vP.y, fZ), cVector2f(150.0f, 28.0f), pal.mInputWell, pal.mBorderSubtle);
	DrawRoundedBox(cVector3f(vP.x + 162.0f, vP.y, fZ), cVector2f(kDeckInW - 162.0f, 28.0f), pal.mInputWell, pal.mBorderSubtle);

	struct sSegDef { float x, w; const wchar_t* label; bool active; cColor accent; };
	sSegDef segs[5] = {
		{   3.0f, 79.0f, L"Ambience",  mbAmbienceOnly,                   colCyan },
		{  84.0f, 63.0f, L"All",       !mbAmbienceOnly,                  pal.mAccent },
		{ 165.0f, 60.0f, L"Loop",      mlLoopMode == eLoopMode_LoopTrack, colLive },
		{ 227.0f, 83.0f, L"Auto-Next", mlLoopMode == eLoopMode_AutoNext,  colCyan },
		{ 312.0f, 73.0f, L"Shuffle",   mlLoopMode == eLoopMode_Shuffle,   colViolet }
	};

	for(int i = 0; i < 5; ++i)
	{
		bool bHov = (mlHoverSegmentBtn == i);
		if(segs[i].active)
		{
			cColor cBg = BlendColor(pal.mCardSurface, segs[i].accent, 0.34f);
			cColor cRim(segs[i].accent.r, segs[i].accent.g, segs[i].accent.b, 0.92f);
			DrawRoundedBox(cVector3f(vP.x + segs[i].x, vP.y + 3.0f, fZ + 0.05f),
				cVector2f(segs[i].w, 22.0f), cBg, cRim);
		}
		else if(bHov)
		{
			DrawRoundedBox(cVector3f(vP.x + segs[i].x, vP.y + 3.0f, fZ + 0.04f),
				cVector2f(segs[i].w, 22.0f), pal.mButtonUpTop, pal.mBorderSubtle);
		}

		if(pFont)
		{
			cColor cTxt = segs[i].active ? cColor(0.98f, 1.0f, 1.0f, 1.0f) : (bHov ? pal.mTextPrimary : pal.mTextMuted);
			mpSet->DrawFont(segs[i].label, pFont,
				cVector3f(vP.x + segs[i].x + segs[i].w * 0.5f, vP.y + 8.5f, fZ + 0.09f),
				cVector2f(10.0f, 10.0f), cTxt, eFontAlign_Center);
		}
	}

	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubMusicPlayer, Segment_OnDraw);

bool cToolhubMusicPlayer::Segment_MouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if((aData.mlVal & eGuiMouseButton_Left) == 0 || mpSegmentCanvas == NULL) return true;
	cVector2f vLocal = aData.mvPos - cVector2f(mpSegmentCanvas->GetGlobalPosition().x, mpSegmentCanvas->GetGlobalPosition().y);
	int lHit = HitTestSegmentButton(vLocal);
	if(lHit == 0) SetAmbienceOnly(true);
	else if(lHit == 1) SetAmbienceOnly(false);
	else if(lHit == 2) SetLoopMode(eLoopMode_LoopTrack);
	else if(lHit == 3) SetLoopMode(eLoopMode_AutoNext);
	else if(lHit == 4) SetLoopMode(eLoopMode_Shuffle);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubMusicPlayer, Segment_MouseDown);

bool cToolhubMusicPlayer::Segment_MouseMove(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpSegmentCanvas == NULL) return true;
	cVector2f vLocal = aData.mvPos - cVector2f(mpSegmentCanvas->GetGlobalPosition().x, mpSegmentCanvas->GetGlobalPosition().y);
	mlHoverSegmentBtn = HitTestSegmentButton(vLocal);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubMusicPlayer, Segment_MouseMove);

bool cToolhubMusicPlayer::Segment_MouseLeave(iWidget* apWidget, const cGuiMessageData& aData)
{
	mlHoverSegmentBtn = -1;
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubMusicPlayer, Segment_MouseLeave);

//--------------------------------------------------------------------
// 4. Modern Custom-Drawn Track Card Deck
//--------------------------------------------------------------------

int cToolhubMusicPlayer::HitTestTrackRow(const cVector2f& avLocalPos) const
{
	if(mpTrackListCanvas == NULL || mvFilteredIndices.empty()) return -1;
	cVector2f vS = mpTrackListCanvas->GetSize();
	if(avLocalPos.x < 0.0f || avLocalPos.x > vS.x - kTrackScrollW - 2.0f) return -1;
	if(avLocalPos.y < 0.0f || avLocalPos.y > vS.y) return -1;
	float fStep = kTrackCardH + kTrackCardGap;
	float fRelY = avLocalPos.y + mfTrackScrollY - 4.0f;
	if(fRelY < 0.0f) return -1;
	int lRow = (int)(fRelY / fStep);
	float fInRow = fRelY - (float)lRow * fStep;
	if(fInRow > kTrackCardH) return -1;
	if(lRow < 0 || lRow >= (int)mvFilteredIndices.size()) return -1;
	return lRow;
}

bool cToolhubMusicPlayer::TrackList_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpTrackListCanvas == NULL || mpWhiteGfx == NULL || mpSet == NULL) return true;
	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	iFontData* pFont = (mpSet->GetSkin() && mpSet->GetSkin()->GetFont(eGuiSkinFont_Default))
		? mpSet->GetSkin()->GetFont(eGuiSkinFont_Default)->mpFont : NULL;

	cVector3f vP = mpTrackListCanvas->GetGlobalPosition();
	cVector2f vS = mpTrackListCanvas->GetSize();
	float fZ = vP.z + 0.1f;

	// Outer subtle border on track well
	DrawRectBorder(cVector3f(vP.x, vP.y, fZ + 0.20f), vS, pal.mBorderSubtle);

	if(mvFilteredIndices.empty())
	{
		if(pFont)
		{
			tWString sMsg = !msSearchFilter.empty()
				? _W("No tracks match your filter.")
				: _W("No .ogg tracks found. Click Browse above to pick music/");
			mpSet->DrawFont(sMsg, pFont, cVector3f(vP.x + vS.x * 0.5f, vP.y + vS.y * 0.5f - 6.0f, fZ + 0.08f),
				cVector2f(10.5f, 10.5f), pal.mTextMuted, eFontAlign_Center);
		}
		return true;
	}

	const cColor colLive(0.16f, 0.86f, 0.54f, 1.0f);
	const cColor colPause(0.96f, 0.72f, 0.22f, 1.0f);

	int lCount = (int)mvFilteredIndices.size();
	float fStep = kTrackCardH + kTrackCardGap;
	float fTotalH = 8.0f + (float)lCount * fStep;
	bool bNeedScroll = (fTotalH > vS.y + 1.0f);
	float fCardW = vS.x - (bNeedScroll ? (kTrackScrollW + 10.0f) : 10.0f);

	int lFirst = cMath::Max(0, (int)((mfTrackScrollY - 6.0f) / fStep));
	int lLast  = cMath::Min(lCount - 1, (int)((mfTrackScrollY + vS.y + 8.0f) / fStep));

	for(int i = lFirst; i <= lLast; ++i)
	{
		float fY = vP.y + 4.0f + (float)i * fStep - mfTrackScrollY;
		if(fY + kTrackCardH < vP.y || fY > vP.y + vS.y) continue;

		int lAllIdx = mvFilteredIndices[i];
		const sTrackEntry& tr = mvAllTracks[lAllIdx];
		bool bActive = (mbPlaying && lAllIdx == mlCurrentTrackAllIdx);
		bool bSel = (i == mlSelectedTrackIdx);
		bool bHov = (i == mlHoveredTrackIdx);

		cColor colKind = GetTrackKindColor(tr.mKind);
		cColor colAccent = bActive ? (mbPaused ? colPause : colLive) : colKind;

		float fTint = bActive ? 0.22f : (bSel ? 0.16f : (bHov ? 0.11f : 0.05f));
		cColor colBg = BlendColor(pal.mCardSurface, colAccent, fTint);
		cColor colRim = bActive
			? cColor(colAccent.r, colAccent.g, colAccent.b, 0.85f)
			: (bSel ? cColor(pal.mAccent.r, pal.mAccent.g, pal.mAccent.b, 0.70f)
					: (bHov ? cColor(colAccent.r, colAccent.g, colAccent.b, 0.45f)
							: cColor(pal.mBorderSubtle.r, pal.mBorderSubtle.g, pal.mBorderSubtle.b, 0.42f)));

		float fX = vP.x + 5.0f;
		DrawRoundedBox(cVector3f(fX, fY, fZ + 0.03f), cVector2f(fCardW, kTrackCardH), colBg, colRim);

		// Left 3px category/state stripe
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fX + 1.0f, fY + 2.0f, fZ + 0.06f),
			cVector2f(3.0f, kTrackCardH - 4.0f), colAccent);

		// Left Indicator Column: Mini Animated EQ (Active) / Play Glyph (Hover) / Track Number
		float fIndCx = fX + 19.0f;
		float fIndCy = fY + kTrackCardH * 0.5f;
		if(bActive && !mbPaused)
		{
			for(int b = 0; b < 3; ++b)
			{
				float fH = 4.0f + 9.0f * (0.5f + 0.5f * sinf(mfAnimTime * (5.2f + (float)b * 1.9f) + (float)b * 1.4f));
				mpSet->DrawGfx(mpWhiteGfx, cVector3f(fIndCx - 6.0f + (float)b * 4.5f, fY + kTrackCardH - 7.0f - fH, fZ + 0.10f),
					cVector2f(3.0f, fH), colLive);
			}
		}
		else if(bActive && mbPaused)
		{
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fIndCx - 4.0f, fIndCy - 5.0f, fZ + 0.10f), cVector2f(3.0f, 10.0f), colPause);
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fIndCx + 1.5f, fIndCy - 5.0f, fZ + 0.10f), cVector2f(3.0f, 10.0f), colPause);
		}
		else if(bHov)
		{
			cColor cPlay = mbHoverPlayIcon ? colLive : cColor(0.95f, 0.98f, 1.0f, 0.95f);
			DrawTriangleRight(fIndCx, fIndCy, 8.0f, 10.0f, fZ + 0.10f, cPlay);
		}
		else if(pFont)
		{
			char numBuf[16];
			snprintf(numBuf, sizeof(numBuf), "%02d", i + 1);
			mpSet->DrawFont(cString::To16Char(numBuf), pFont, cVector3f(fIndCx, fY + 9.5f, fZ + 0.09f),
				cVector2f(9.2f, 9.2f), cColor(pal.mTextMuted.r, pal.mTextMuted.g, pal.mTextMuted.b, 0.72f), eFontAlign_Center);
		}

		// Right-side Category Pill Badge
		float fTagW = 48.0f;
		float fTagX = fX + fCardW - fTagW - 6.0f;
		float fTagY = fY + 7.0f;
		DrawRoundedBox(cVector3f(fTagX, fTagY, fZ + 0.06f), cVector2f(fTagW, 16.0f),
			cColor(colKind.r * 0.22f, colKind.g * 0.22f, colKind.b * 0.22f, 0.88f),
			cColor(colKind.r, colKind.g, colKind.b, 0.50f));

		if(pFont)
		{
			cColor cTagTxt(
				cMath::Min(1.0f, colKind.r * 0.55f + 0.45f),
				cMath::Min(1.0f, colKind.g * 0.55f + 0.45f),
				cMath::Min(1.0f, colKind.b * 0.55f + 0.45f),
				1.0f);
			mpSet->DrawFont(GetTrackKindTag(tr.mKind), pFont,
				cVector3f(fTagX + fTagW * 0.5f, fTagY + 3.0f, fZ + 0.10f),
				cVector2f(8.5f, 8.5f), cTagTxt, eFontAlign_Center);

			// Track Display Name + Embedded Artist/Composer Credit
			float fTitleX = fX + 34.0f;
			float fTitleMaxW = fTagX - fTitleX - 8.0f;
			cVector2f vNameSz(10.8f, 10.8f);
			cColor cName = bActive ? cColor(1.0f, 1.0f, 1.0f, 1.0f) : (bSel ? pal.mTextTitle : pal.mTextPrimary);
			tWString sRowTitle = !tr.msMetaTitle.empty() ? tr.msMetaTitle : tr.msDisplayName;
			if(!tr.msMetaArtist.empty())
			{
				cVector2f vArtSz(9.5f, 9.5f);
				tWString sArtistSuffix = _W("  - ") + tr.msMetaArtist;
				float fArtFullW = pFont->GetLength(vArtSz, sArtistSuffix.c_str());
				float fReservedArtW = cMath::Min(fArtFullW, fTitleMaxW * 0.42f);
				tWString sFitTitle = FitTextEllipsis(pFont, sRowTitle, vNameSz, fTitleMaxW - fReservedArtW);
				mpSet->DrawFont(sFitTitle, pFont, cVector3f(fTitleX, fY + 9.0f, fZ + 0.09f), vNameSz, cName, eFontAlign_Left);

				float fTitleDrawnW = pFont->GetLength(vNameSz, sFitTitle.c_str());
				float fRemW = fTitleMaxW - fTitleDrawnW;
				if(fRemW > 24.0f)
				{
					tWString sFitArt = FitTextEllipsis(pFont, sArtistSuffix, vArtSz, fRemW);
					cColor cArtCol = bActive
						? cColor(0.76f, 0.96f, 0.88f, 0.92f)
						: cColor(pal.mTextMuted.r, pal.mTextMuted.g, pal.mTextMuted.b, 0.88f);
					mpSet->DrawFont(sFitArt, pFont, cVector3f(fTitleX + fTitleDrawnW, fY + 9.8f, fZ + 0.09f),
						vArtSz, cArtCol, eFontAlign_Left);
				}
			}
			else
			{
				mpSet->DrawFont(FitTextEllipsis(pFont, sRowTitle, vNameSz, fTitleMaxW), pFont,
					cVector3f(fTitleX, fY + 9.0f, fZ + 0.09f), vNameSz, cName, eFontAlign_Left);
			}
		}
	}

	// Custom Sleek Scrollbar
	if(bNeedScroll)
	{
		float fTrackX = vP.x + vS.x - kTrackScrollW;
		float fTrackY = vP.y + 4.0f;
		float fTrackH = vS.y - 8.0f;
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fTrackX + 2.0f, fTrackY, fZ + 0.08f),
			cVector2f(6.0f, fTrackH), cColor(0.0f, 0.0f, 0.0f, 0.25f));

		float fThumbH = cMath::Max(24.0f, fTrackH * (vS.y / fTotalH));
		float fMaxScroll = cMath::Max(1.0f, fTotalH - vS.y);
		float fThumbY = fTrackY + (mfTrackScrollY / fMaxScroll) * (fTrackH - fThumbH);
		cColor cThumb = mbDraggingTrackScroll
			? pal.mAccent
			: cColor(pal.mBorderStrong.r, pal.mBorderStrong.g, pal.mBorderStrong.b, 0.90f);
		DrawRoundedBox(cVector3f(fTrackX + 1.5f, fThumbY, fZ + 0.12f), cVector2f(7.0f, fThumbH),
			cThumb, cColor(1.0f, 1.0f, 1.0f, 0.18f));
	}

	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubMusicPlayer, TrackList_OnDraw);

bool cToolhubMusicPlayer::TrackList_MouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpTrackListCanvas == NULL) return true;
	cVector2f vS = mpTrackListCanvas->GetSize();
	cVector2f vLocal = aData.mvPos - cVector2f(mpTrackListCanvas->GetGlobalPosition().x, mpTrackListCanvas->GetGlobalPosition().y);

	if(aData.mlVal & eGuiMouseButton_WheelUp)
	{
		mfTrackScrollY -= (kTrackCardH + kTrackCardGap) * 2.0f;
		ClampTrackScroll();
		return true;
	}
	if(aData.mlVal & eGuiMouseButton_WheelDown)
	{
		mfTrackScrollY += (kTrackCardH + kTrackCardGap) * 2.0f;
		ClampTrackScroll();
		return true;
	}
	if((aData.mlVal & eGuiMouseButton_Left) == 0) return true;

	// Check scrollbar drag hit
	float fTotalH = 8.0f + (float)mvFilteredIndices.size() * (kTrackCardH + kTrackCardGap);
	if(fTotalH > vS.y + 1.0f && vLocal.x >= vS.x - kTrackScrollW - 3.0f)
	{
		float fTrackH = vS.y - 8.0f;
		float fThumbH = cMath::Max(24.0f, fTrackH * (vS.y / fTotalH));
		float fMaxScroll = cMath::Max(1.0f, fTotalH - vS.y);
		float fThumbY = 4.0f + (mfTrackScrollY / fMaxScroll) * (fTrackH - fThumbH);
		mbDraggingTrackScroll = true;
		if(vLocal.y >= fThumbY && vLocal.y <= fThumbY + fThumbH)
			mfScrollDragOffsetY = vLocal.y - fThumbY;
		else
		{
			mfScrollDragOffsetY = fThumbH * 0.5f;
			float fFrac = cMath::Clamp((vLocal.y - 4.0f - mfScrollDragOffsetY) / cMath::Max(1.0f, fTrackH - fThumbH), 0.0f, 1.0f);
			mfTrackScrollY = fFrac * fMaxScroll;
			ClampTrackScroll();
		}
		return true;
	}

	int lRow = HitTestTrackRow(vLocal);
	if(lRow >= 0)
	{
		mlSelectedTrackIdx = lRow;
		// Clicking directly on the left play icon badge plays immediately!
		if(vLocal.x >= 5.0f && vLocal.x <= 34.0f)
		{
			if(mbPlaying && mvFilteredIndices[lRow] == mlCurrentTrackAllIdx)
				TogglePlayPause();
			else
				PlayFilteredIndex(lRow);
		}
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubMusicPlayer, TrackList_MouseDown);

bool cToolhubMusicPlayer::TrackList_MouseDoubleClick(iWidget* apWidget, const cGuiMessageData& aData)
{
	if((aData.mlVal & eGuiMouseButton_Left) == 0 || mpTrackListCanvas == NULL) return true;
	cVector2f vLocal = aData.mvPos - cVector2f(mpTrackListCanvas->GetGlobalPosition().x, mpTrackListCanvas->GetGlobalPosition().y);
	int lRow = HitTestTrackRow(vLocal);
	if(lRow >= 0)
		PlayFilteredIndex(lRow);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubMusicPlayer, TrackList_MouseDoubleClick);

bool cToolhubMusicPlayer::TrackList_MouseMove(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpTrackListCanvas == NULL) return true;
	cVector2f vS = mpTrackListCanvas->GetSize();
	cVector2f vLocal = aData.mvPos - cVector2f(mpTrackListCanvas->GetGlobalPosition().x, mpTrackListCanvas->GetGlobalPosition().y);

	if(mbDraggingTrackScroll)
	{
		float fTotalH = 8.0f + (float)mvFilteredIndices.size() * (kTrackCardH + kTrackCardGap);
		float fTrackH = vS.y - 8.0f;
		float fThumbH = cMath::Max(24.0f, fTrackH * (vS.y / fTotalH));
		float fMaxScroll = cMath::Max(1.0f, fTotalH - vS.y);
		float fFrac = cMath::Clamp((vLocal.y - 4.0f - mfScrollDragOffsetY) / cMath::Max(1.0f, fTrackH - fThumbH), 0.0f, 1.0f);
		mfTrackScrollY = fFrac * fMaxScroll;
		ClampTrackScroll();
		return true;
	}

	mlHoveredTrackIdx = HitTestTrackRow(vLocal);
	mbHoverPlayIcon = (mlHoveredTrackIdx >= 0 && vLocal.x >= 5.0f && vLocal.x <= 34.0f);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubMusicPlayer, TrackList_MouseMove);

bool cToolhubMusicPlayer::TrackList_MouseUp(iWidget* apWidget, const cGuiMessageData& aData)
{
	mbDraggingTrackScroll = false;
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubMusicPlayer, TrackList_MouseUp);

bool cToolhubMusicPlayer::TrackList_MouseLeave(iWidget* apWidget, const cGuiMessageData& aData)
{
	mlHoveredTrackIdx = -1;
	mbHoverPlayIcon = false;
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubMusicPlayer, TrackList_MouseLeave);

//--------------------------------------------------------------------
// Standard Control Callbacks
//--------------------------------------------------------------------

bool cToolhubMusicPlayer::Window_Close(iWidget* apWidget, const cGuiMessageData& aData)
{
	mbPendingClose = true;
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubMusicPlayer, Window_Close);

bool cToolhubMusicPlayer::RescanBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	ScanMusicFolders();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubMusicPlayer, RescanBtn_Pressed);

bool cToolhubMusicPlayer::SearchText_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncingUI || mpTxtSearch == NULL) return true;
	msSearchFilter = mpTxtSearch->GetText();
	RebuildFilteredList();
	SyncPopupUI();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubMusicPlayer, SearchText_Changed);

bool cToolhubMusicPlayer::FolderCommit_Action(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncingUI || mpTxtMusicDir == NULL) return true;
	tWString sPath = mpTxtMusicDir->GetText();
	if(!sPath.empty() && !cPlatform::FolderExists(sPath) && cPlatform::FileExists(sPath))
		sPath = cString::GetFilePathW(sPath);
	SetCustomMusicDir(sPath);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubMusicPlayer, FolderCommit_Action);

bool cToolhubMusicPlayer::FolderBrowse_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpSet == NULL) return true;
	mvPickerMusicFiles.clear();
	tWString sStart = !msCustomMusicDir.empty() ? msCustomMusicDir : (msGameDir.empty() ? cPlatform::GetWorkingDir() : msGameDir);
	cGuiPopUpFilePicker* pPick = mpSet->CreatePopUpLoadFilePicker(mvPickerMusicFiles, false, sStart, false, this, kGuiCallback(FolderBrowse_Callback));
	if(pPick)
	{
		pPick->AddCategory(_W("Music Folders & Tracks (*.ogg)"), _W("*.ogg"));
		pPick->AddCategory(_W("All Files"), _W("*.*"));
		pPick->SetFolderSelectMode(true, _W("Select Game or Music Folder"));
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubMusicPlayer, FolderBrowse_Pressed);

bool cToolhubMusicPlayer::FolderBrowse_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal == 1 && !mvPickerMusicFiles.empty())
	{
		tWString sPicked = mvPickerMusicFiles.front();
		tWString sDir = cPlatform::FolderExists(sPicked) ? sPicked : cString::GetFilePathW(sPicked);
		if(!sDir.empty())
			SetCustomMusicDir(sDir);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubMusicPlayer, FolderBrowse_Callback);

bool cToolhubMusicPlayer::FolderAuto_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	msCustomMusicDir.clear();
	ScanMusicFolders();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cToolhubMusicPlayer, FolderAuto_Pressed);
