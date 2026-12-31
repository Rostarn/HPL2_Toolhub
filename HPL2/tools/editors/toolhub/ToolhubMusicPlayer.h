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

#ifndef HPL2_TOOLHUB_MUSIC_PLAYER_H
#define HPL2_TOOLHUB_MUSIC_PLAYER_H

#include "../common/StdAfx.h"
using namespace hpl;

#include <vector>

//--------------------------------------------------------------------

class cToolhubMusicPlayer
{
public:
	enum eTrackKind
	{
		eTrackKind_Ambience = 0,
		eTrackKind_Theme,
		eTrackKind_Tension,
		eTrackKind_Music,
		eTrackKind_Project
	};

	struct sTrackEntry
	{
		tString msFileName;       // Filename/relative key for cMusicHandler::Play
		tWString msDisplayName;   // Clean readable name (filename stem)
		tWString msMetaTitle;     // Embedded OGG Vorbis TITLE tag (if present)
		tWString msMetaArtist;    // Embedded OGG Vorbis ARTIST / COMPOSER tag (if present)
		tWString msMetaAlbum;     // Embedded OGG Vorbis ALBUM tag (if present)
		tWString msDirPath;       // Parent directory for resource registration
		bool mbIsAmbience;
		eTrackKind mKind;
	};

	enum eLoopMode
	{
		eLoopMode_LoopTrack = 0,
		eLoopMode_AutoNext,
		eLoopMode_Shuffle
	};

	static cToolhubMusicPlayer& Get();

	void Init(cEngine* apEngine, const tWString& asGameDir);
	void Shutdown();

	void LoadFromConfig(cConfigFile* apCfg);
	void SaveToConfig(cConfigFile* apCfg);

	void ScanMusicFolders(const tWString& asExtraDir = _W(""));
	void Update(float afTimeStep);

	// Playback controls
	void PlayFilteredIndex(int alIdx);
	void TogglePlayPause();
	void Stop();
	void NextTrack();
	void PrevTrack();
	void SeekFraction(float afFrac);
	void ToggleMute();

	void SetVolume(float afVol);
	float GetVolume() const { return mfVolume; }
	void SetLoopMode(int alMode);
	int GetLoopMode() const { return mlLoopMode; }
	void SetAmbienceOnly(bool abX);
	bool GetAmbienceOnly() const { return mbAmbienceOnly; }
	void SetCustomMusicDir(const tWString& asDir);
	const tWString& GetCustomMusicDir() const { return msCustomMusicDir; }

	bool IsPlaying() const { return mbPlaying && !mbPaused; }
	bool IsActive() const { return mbPlaying; }
	bool IsPopupOpen() const { return mpWindow != NULL; }
	cGuiSet* GetPopupSet() const { return mpSet; }

	// Floating studio mini-player popup attached to active tab's GuiSet
	void TogglePopup(cGuiSet* apSet);
	void ClosePopup();
	void RepositionPopup();
	void RefreshPopupTheme();

protected:
	cToolhubMusicPlayer();

	void EnsureGraphicsLoaded();
	void ScanDirRecursive(const tWString& asDir, const tWString& asRelPrefix, int alDepth, bool abIsProject);
	void RebuildFilteredList();
	void EnsureSelectedVisible();
	void SyncPopupUI();
	void GetPlaybackTimes(double& afElapsed, double& afTotal) const;
	void ClampTrackScroll();
	int HitTestTrackRow(const cVector2f& avLocalPos) const;
	int HitTestTransportButton(const cVector2f& avLocalPos) const;
	int HitTestSegmentButton(const cVector2f& avLocalPos) const;
	void DrawRectBorder(const cVector3f& avPos, const cVector2f& avSize, const cColor& aCol);
	void DrawRoundedBox(const cVector3f& avPos, const cVector2f& avSize, const cColor& aFill, const cColor& aBorder);
	void DrawTriangleRight(float afCx, float afCy, float afW, float afH, float afZ, const cColor& aCol);
	void DrawTriangleLeft(float afCx, float afCy, float afW, float afH, float afZ, const cColor& aCol);

	// Window & control callbacks
	bool Window_Close(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Window_Close);
	bool RescanBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(RescanBtn_Pressed);
	bool SearchText_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(SearchText_Changed);
	bool FolderCommit_Action(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(FolderCommit_Action);
	bool FolderBrowse_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(FolderBrowse_Pressed);
	bool FolderBrowse_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(FolderBrowse_Callback);
	bool FolderAuto_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(FolderAuto_Pressed);

	// Custom-drawn studio deck callbacks
	bool Hero_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Hero_OnDraw);
	bool Hero_MouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Hero_MouseDown);
	bool Hero_MouseMove(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Hero_MouseMove);
	bool Hero_MouseUp(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Hero_MouseUp);
	bool Hero_MouseLeave(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Hero_MouseLeave);

	bool Transport_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Transport_OnDraw);
	bool Transport_MouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Transport_MouseDown);
	bool Transport_MouseMove(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Transport_MouseMove);
	bool Transport_MouseUp(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Transport_MouseUp);
	bool Transport_MouseLeave(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Transport_MouseLeave);

	bool Segment_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Segment_OnDraw);
	bool Segment_MouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Segment_MouseDown);
	bool Segment_MouseMove(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Segment_MouseMove);
	bool Segment_MouseLeave(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Segment_MouseLeave);

	bool TrackList_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(TrackList_OnDraw);
	bool TrackList_MouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(TrackList_MouseDown);
	bool TrackList_MouseDoubleClick(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(TrackList_MouseDoubleClick);
	bool TrackList_MouseMove(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(TrackList_MouseMove);
	bool TrackList_MouseUp(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(TrackList_MouseUp);
	bool TrackList_MouseLeave(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(TrackList_MouseLeave);

	cEngine* mpEngine;
	tWString msGameDir;
	tWString msExtraDir;
	tWString msCustomMusicDir;
	tWString msSearchFilter;
	tWStringVec mvPickerMusicFiles;

	std::vector<sTrackEntry> mvAllTracks;
	std::vector<int> mvFilteredIndices;
	int mlCurrentTrackAllIdx;
	tString msActiveFileKey;

	bool mbPlaying;
	bool mbPaused;
	bool mbMuted;
	float mfVolume;
	float mfPreMuteVolume;
	int mlLoopMode;
	bool mbAmbienceOnly;
	bool mbSyncingUI;
	bool mbPendingClose;

	// Live animation & interactive canvas state
	float mfAnimTime;
	float mvEqPeak[7];
	bool mbHoverScrub;
	bool mbDraggingScrub;
	float mfDragScrubFrac;

	int mlHoverTransportBtn; // -1 none, 0 prev, 1 play/pause, 2 stop, 3 next, 4 mute, 5 vol slider
	bool mbDraggingVol;

	int mlHoverSegmentBtn;   // -1 none, 0 Ambience, 1 All, 2 Loop, 3 Auto-Next, 4 Shuffle

	int mlSelectedTrackIdx;
	int mlHoveredTrackIdx;
	bool mbHoverPlayIcon;
	float mfTrackScrollY;
	bool mbDraggingTrackScroll;
	float mfScrollDragOffsetY;

	// Cached Gui graphics (owned by cGui, loaded once per engine lifetime)
	cGuiGfxElement* mpWhiteGfx;
	cGuiGfxElement* mpCircleGfx;
	cGuiGfxElement* mpRingGfx;
	cGuiGfxElement* mpIconAudio;
	cGuiGfxElement* mpIconFolder;
	cGuiGfxElement* mpIconReload;
	cGuiGfxElement* mpIconSearch;

	// Floating popup widgets (destroyed cleanly on tab switch / close)
	cGuiSet* mpSet;
	cWidgetWindow* mpWindow;
	cWidgetFrame* mpHeroCanvas;
	cWidgetFrame* mpTransportCanvas;
	cWidgetFrame* mpSegmentCanvas;
	cWidgetImage* mpImgSearchIcon;
	cWidgetTextBox* mpTxtSearch;
	cWidgetLabel* mpLblTrackCount;
	cWidgetButton* mpBtnRescan;
	cWidgetImage* mpImgFolderIcon;
	cWidgetTextBox* mpTxtMusicDir;
	cWidgetButton* mpBtnBrowseDir;
	cWidgetButton* mpBtnAutoDir;
	cWidgetFrame* mpTrackListCanvas;
};

//--------------------------------------------------------------------

#endif // HPL2_TOOLHUB_MUSIC_PLAYER_H
