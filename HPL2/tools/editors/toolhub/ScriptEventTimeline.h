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

#ifndef HPL2_TOOLHUB_SCRIPT_EVENT_TIMELINE_H
#define HPL2_TOOLHUB_SCRIPT_EVENT_TIMELINE_H

#include "../common/StdAfx.h"
using namespace hpl;

#include <set>
#include <vector>

//--------------------------------------------------------------------

enum eEventTrack
{
	eEventTrack_CameraPlayer = 0,
	eEventTrack_AudioMusic,
	eEventTrack_Subtitles,
	eEventTrack_WorldScares,
	eEventTrack_Overlays,

	eEventTrack_LastEnum
};

enum eEventClipType
{
	// Camera & Player
	eEventClip_LookAt = 0,
	eEventClip_CameraMove,
	eEventClip_CameraCut,
	eEventClip_CameraRoll,
	eEventClip_HeadMove,
	eEventClip_FreezePlayer,
	eEventClip_ScreenFade,
	eEventClip_ScreenShake,
	eEventClip_FlashbackFX,
	eEventClip_FadeFOV,
	eEventClip_TeleportPlayer,
	eEventClip_PlayerMotion,
	eEventClip_PostFX,
	eEventClip_MapFog,
	eEventClip_LanternControl,

	// Audio & Music
	eEventClip_PlaySound,
	eEventClip_PlayGuiSound,
	eEventClip_PlayMusic,
	eEventClip_VoiceLine,
	eEventClip_AudioSlowMo,

	// Subtitles & Text
	eEventClip_Subtitle,

	// World & Scares
	eEventClip_SetEntityActive,
	eEventClip_DoorSlam,
	eEventClip_DoorMotion,
	eEventClip_PropImpulse,
	eEventClip_PropFade,
	eEventClip_PropAnim,
	eEventClip_PropRotate,
	eEventClip_MoveObject,
	eEventClip_EnemyPatrol,
	eEventClip_EnemyCue,
	eEventClip_FadeLight,
	eEventClip_ToggleLamp,
	eEventClip_Particle,
	eEventClip_SanityHit,
	eEventClip_MapFinale,
	eEventClip_CustomHps,

	// Screen Overlays (Hybrid: Vanilla-native & FC graphics!)
	eEventClip_OverlayBlackBars,
	eEventClip_OverlayMask,
	eEventClip_OverlayBlood,
	eEventClip_OverlayFlash,

	eEventClip_LastEnum
};

enum eEventTriggerMode
{
	eEventTrigger_Manual = 0,
	eEventTrigger_OnStart,
	eEventTrigger_CollideArea,
	eEventTrigger_PickupItem,
	eEventTrigger_InteractEntity,
	eEventTrigger_LookAtEntity,

	eEventTrigger_LastEnum
};

enum eEventTemplate
{
	eEventTemplate_ClassicFlashback = 0,
	eEventTemplate_MonsterReveal,
	eEventTemplate_DoorSlamScare,
	eEventTemplate_IntroWakeUp,
	eEventTemplate_CinematicCamera,

	eEventTemplate_LastEnum
};

//--------------------------------------------------------------------

struct cEventClipTypeMeta
{
	eEventClipType mType;
	eEventTrack mTrack;
	const char* mpId;
	const char* mpLabel;
	bool mbHasDuration;
	float mfDefaultDuration;
};

struct cAudioEnvPoint
{
	float mfNormTime; // 0.0 .. 1.0 along clip duration
	float mfValue;    // 0.0 .. 1.0 volume/gain multiplier

	cAudioEnvPoint() : mfNormTime(0.0f), mfValue(1.0f) {}
	cAudioEnvPoint(float afT, float afV) : mfNormTime(afT), mfValue(afV) {}
};

static const int kEventTimelineLaneCount = 50;
static const float kEventDefaultLaneH = 48.0f;
static const float kEventMinLaneH     = 28.0f;
static const float kEventMaxLaneH     = 148.0f;

struct cEventCueMarker
{
	int mlId;
	float mfTime;
	tString msLabel;
	cColor mColor;

	cEventCueMarker()
		: mlId(0), mfTime(0.0f), msLabel("Cue"), mColor(0.98f, 0.76f, 0.22f, 1.0f) {}
};

struct cEventTrackInfo
{
	tString msName;        // Custom track name (empty -> "Track N")
	float mfHeight;        // Height in px (default 48.0f, draggable 28..148)
	bool mbHasColor;       // Custom track tint color enabled
	cColor mColor;         // Custom RGB color
	int mlParentLane;      // -1 = top-level track, >= 0 = group leader lane index
	bool mbCollapsed;      // On group leaders: hides child sub-tracks when true
	bool mbLocked;         // Prevents accidental edits/moves/ripple on this track

	cEventTrackInfo()
		: mfHeight(kEventDefaultLaneH)
		, mbHasColor(false)
		, mColor(0.30f, 0.62f, 0.92f, 1.0f)
		, mlParentLane(-1)
		, mbCollapsed(false)
		, mbLocked(false)
	{}

	bool IsDefault() const
	{
		return msName.empty() &&
			   cMath::Abs(mfHeight - kEventDefaultLaneH) < 0.25f &&
			   !mbHasColor &&
			   mlParentLane < 0 &&
			   !mbCollapsed &&
			   !mbLocked;
	}
};

struct cScriptEventClip
{
	int mlId;
	eEventClipType mType;
	eEventTrack mTrack;
	float mfStartTime;
	float mfDuration;
	int mlLane;           // Unified playlist lane (0 .. kEventTimelineLaneCount - 1)
	int mlLinkGroupId;    // 0 = unlinked, > 0 = linked bundle moved together
	tString msLabel;

	// Unified flexible fields (interpreted per mType)
	tString msTarget;     // Entity / Light / Door / Area / StartPos
	tString msFile;       // .snt / .ogg / .ps / Custom HPS line
	tString msTextCat;    // Lang category (e.g. "Messages", "Flashbacks")
	tString msTextEntry;  // Lang entry name
	tString msTextBody;   // Preview subtitle text (also synced to .lang!)

	float mfVal1;         // Speed / FadeTime / Amount / Volume / Radius / FOVMul
	float mfVal2;         // MaxSpeed / FadeInTime / BlurAmount / Priority / Force
	float mfVal3;         // MoveSpeedMul / FadeOutTime / Extra
	bool mbFlag1;         // Active / AutoRevert / Lock / Loop / ShowEffect / Effects
	bool mbFlag2;         // AutoEnd / FadeInAtEnd / PlayEffects
	cColor mColor;        // Light color (FadeLight)

	// Baked 3D world positions for Camera Move (synced automatically from Level Editor PlayerStart areas!)
	cVector3f mFromPos;
	cVector3f mToPos;

	// FL Studio-style automation curve points (used by Audio clips)
	std::vector<cAudioEnvPoint> mvEnvPoints;

	cScriptEventClip();

	bool IsAudioClip() const;
	bool HasAutomationCurve() const;
	bool UsesSmoothEnvelope() const;
	const char* GetAutomationParamLabel() const;
	void EnsureDefaultEnvelope();
	float EvaluateEnvelope(float afNormTime, bool abSmoothSegments = false) const;
	void GetEnvelopeSummary(float& afOutPeakVol, float& afOutFadeInSec, float& afOutFadeOutSec) const;
};

struct cEventSnippet
{
	tString msName;
	std::vector<cScriptEventClip> mvClips; // Relative start times (>=0) & relative lanes (>=0)
	bool mbBuiltIn;

	cEventSnippet() : mbBuiltIn(false) {}
};

struct cScriptEventSequence
{
	int mlId;
	tString msName;
	eEventTriggerMode mTriggerMode;
	tString msTriggerArea;
	bool mbTriggerOnce;
	bool mbReturnPlayerAtEnd;
	float mfLength;
	int mlNextClipId;
	int mlNextMarkerId;
	int mlNextLinkGroupId;
	bool mbLoopRegionEnabled;
	float mfLoopInTime;
	float mfLoopOutTime;
	std::vector<cScriptEventClip> mvClips;
	std::vector<cEventCueMarker> mvMarkers;
	cEventTrackInfo mvTracks[kEventTimelineLaneCount];

	cScriptEventSequence();

	cScriptEventClip* FindClip(int alClipId);
	const cScriptEventClip* FindClip(int alClipId) const;
	cEventCueMarker* FindMarker(int alMarkerId);
	cEventCueMarker* AddMarker(float afTime, const tString& asLabel = "");
	bool RemoveMarker(int alMarkerId);
	void CollectLinkedClipIds(const std::set<int>& asetSeedIds, std::set<int>& asetOut) const;
	int ToggleLinkClips(const std::set<int>& asetClipIds);
	void RecalcLength();

	bool IsLaneLeader(int alLane) const;
	int GetLaneSubtrackCount(int alLane) const;
	bool IsLaneHiddenByCollapse(int alLane) const;
	bool IsLaneEffectivelyMuted(int alLane, const std::set<int>& asetMuted) const;
	int GroupLanes(const std::set<int>& asetLanes);
	void UngroupLanes(const std::set<int>& asetLanes);

	static float GetCollisionDuration(const cScriptEventClip& aClip);
	bool HasOverlap(int alLane, float afStart, float afDur, int alIgnoreClipId = -1) const;
	int FindFreeLane(int alPreferredLane, float afStart, float afDur, int alIgnoreClipId = -1) const;
	float ClampDurationToAvoidOverlap(int alLane, float afStart, float afDesiredDur, int alIgnoreClipId = -1) const;
	void ResolveAllOverlaps();
};

//--------------------------------------------------------------------

class cScriptEventProject
{
public:
	cScriptEventProject();

	void Clear();
	bool IsEmpty() const { return mvSequences.empty(); }

	int GetSequenceCount() const { return (int)mvSequences.size(); }
	cScriptEventSequence* GetSequence(int alIdx);
	const cScriptEventSequence* GetSequence(int alIdx) const;
	std::vector<cScriptEventSequence>& GetSequences() { return mvSequences; }
	const std::vector<cScriptEventSequence>& GetSequences() const { return mvSequences; }

	int AddSequence(const tString& asName);
	bool RemoveSequence(int alIdx);
	int AddSequenceFromTemplate(eEventTemplate aTemplate, const tString& asName = "");

	cScriptEventClip* AddClip(int alSeqIdx, eEventClipType aType, float afStartTime, int alPreferredLane = -1);
	bool RemoveClip(int alSeqIdx, int alClipId);
	cScriptEventClip* DuplicateClip(int alSeqIdx, int alClipId);

	// HPS Code Generation & Lossless Round-Trip Merging
	static bool HasEmbeddedEvents(const tString& asHpsText);
	tString SerializeMetadataBlock() const;
	bool DeserializeFromHpsText(const tString& asHpsText);
	tString CompileRegionToHps(int alTabSpaces = 4) const;
	tString MergeIntoHpsDocument(const tString& asExistingHps, int alTabSpaces = 4) const;
	tString BuildClipPreviewHps(const cScriptEventClip& aClip) const;

	// Sync all Subtitle & VoiceLine text entries into a story's extra_english.lang
	bool SyncSubtitlesToLangFile(const tWString& asLangPath, int& alOutAddedOrUpdated) const;

	// Static metadata catalog
	static const cEventClipTypeMeta& GetClipMeta(eEventClipType aType);
	static eEventClipType FindClipTypeById(const tString& asId);
	static const char* GetTrackName(eEventTrack aTrack);
	static cColor GetTrackColor(eEventTrack aTrack);
	static const char* GetTemplateName(eEventTemplate aTpl);
	static tString SanitizeIdentifier(const tString& asRaw);
	tString MakeUniqueSequenceName(const tString& asRaw, int alIgnoreSeqIdx = -1) const;

protected:
	std::vector<cScriptEventSequence> mvSequences;
	int mlNextSeqId;
};

//--------------------------------------------------------------------

#endif // HPL2_TOOLHUB_SCRIPT_EVENT_TIMELINE_H
