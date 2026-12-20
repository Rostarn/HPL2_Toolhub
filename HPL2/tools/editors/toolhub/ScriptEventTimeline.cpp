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

#include "ScriptEventTimeline.h"
#include "impl/tinyXML/tinyxml.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace
{
	static const char* kRegionBegin = "// === TOOLHUB_EVENT_CREATOR_BEGIN ===";
	static const char* kRegionEnd   = "// === TOOLHUB_EVENT_CREATOR_END ===";
	static const char* kMetaBegin   = "/* TOOLHUB_EVENTS_DATA_BEGIN";
	static const char* kMetaEnd     = "TOOLHUB_EVENTS_DATA_END */";

	static const cEventClipTypeMeta kClipMetas[eEventClip_LastEnum] = {
		// Camera & Player
		{ eEventClip_LookAt,          eEventTrack_CameraPlayer, "look_at",       "Look At Entity",     true,  2.5f },
		{ eEventClip_CameraMove,      eEventTrack_CameraPlayer, "cam_move",      "Camera Move (Dolly)",true,  4.0f },
		{ eEventClip_CameraCut,       eEventTrack_CameraPlayer, "cam_cut",       "Camera Cut (Angle)", true,  2.5f },
		{ eEventClip_CameraRoll,      eEventTrack_CameraPlayer, "cam_roll",      "Camera Tilt / Roll", true,  2.5f },
		{ eEventClip_HeadMove,        eEventTrack_CameraPlayer, "head_move",     "Head Offset (Y/X)",  true,  2.5f },
		{ eEventClip_FreezePlayer,    eEventTrack_CameraPlayer, "freeze_player", "Freeze Player",      true,  3.0f },
		{ eEventClip_ScreenFade,      eEventTrack_CameraPlayer, "screen_fade",   "Screen Fade",        true,  2.0f },
		{ eEventClip_ScreenShake,     eEventTrack_CameraPlayer, "screen_shake",  "Screen Shake",       true,  1.5f },
		{ eEventClip_FlashbackFX,     eEventTrack_CameraPlayer, "flashback_fx",  "Flashback FX",       true,  6.0f },
		{ eEventClip_FadeFOV,         eEventTrack_CameraPlayer, "fade_fov",      "Fade FOV Zoom",      true,  2.5f },
		{ eEventClip_TeleportPlayer,  eEventTrack_CameraPlayer, "teleport",      "Teleport Player",    false, 0.5f },

		// Audio & Music (all resizable with waveform & automation envelope!)
		{ eEventClip_PlaySound,       eEventTrack_AudioMusic,   "play_sound",    "Play 3D Sound",     true,  2.5f },
		{ eEventClip_PlayGuiSound,    eEventTrack_AudioMusic,   "play_gui_snd",  "Play GUI Sound",    true,  2.0f },
		{ eEventClip_PlayMusic,       eEventTrack_AudioMusic,   "play_music",    "Play Music",        true,  6.0f },
		{ eEventClip_VoiceLine,       eEventTrack_AudioMusic,   "voice_line",    "Voice + Subtitle",  true,  3.5f },

		// Subtitles & Text
		{ eEventClip_Subtitle,        eEventTrack_Subtitles,    "subtitle",      "Subtitle / Text",   true,  3.5f },

		// World & Scares
		{ eEventClip_SetEntityActive, eEventTrack_WorldScares,  "set_active",    "Set Entity Active", false, 0.75f },
		{ eEventClip_DoorSlam,        eEventTrack_WorldScares,  "door_slam",     "Door Slam / Lock",  false, 0.75f },
		{ eEventClip_FadeLight,       eEventTrack_WorldScares,  "fade_light",    "Fade Light",        true,  1.5f },
		{ eEventClip_ToggleLamp,      eEventTrack_WorldScares,  "toggle_lamp",   "Toggle Lamp",       false, 0.75f },
		{ eEventClip_Particle,        eEventTrack_WorldScares,  "particle",      "Spawn Particle",    false, 1.0f },
		{ eEventClip_SanityHit,       eEventTrack_WorldScares,  "sanity_hit",    "Sanity Hit",        false, 0.75f },
		{ eEventClip_CustomHps,       eEventTrack_WorldScares,  "custom_hps",    "Custom HPS Line",   false, 1.0f }
	};

	static tString EscapeHpsStr(const tString& asRaw)
	{
		tString out;
		out.reserve(asRaw.size() + 4);
		for(size_t i = 0; i < asRaw.size(); ++i)
		{
			char c = asRaw[i];
			if(c == '\\') out += "\\\\";
			else if(c == '"') out += "\\\"";
			else if(c == '\n') out += "\\n";
			else if(c == '\r') {}
			else out.push_back(c);
		}
		return out;
	}

	static tString EscapeMetaField(const tString& asRaw)
	{
		tString out;
		out.reserve(asRaw.size() + 4);
		for(size_t i = 0; i < asRaw.size(); ++i)
		{
			char c = asRaw[i];
			if(c == '\\') out += "\\\\";
			else if(c == '|') out += "\\p";
			else if(c == '\n') out += "\\n";
			else if(c == '\r') {}
			else if(c == '*' && i + 1 < asRaw.size() && asRaw[i + 1] == '/') { out += "\\s"; ++i; }
			else out.push_back(c);
		}
		return out;
	}

	static tString UnescapeMetaField(const tString& asEsc)
	{
		tString out;
		out.reserve(asEsc.size());
		for(size_t i = 0; i < asEsc.size(); ++i)
		{
			if(asEsc[i] == '\\' && i + 1 < asEsc.size())
			{
				char nxt = asEsc[++i];
				if(nxt == 'p') out.push_back('|');
				else if(nxt == 'n') out.push_back('\n');
				else if(nxt == 's') out += "*/";
				else out.push_back(nxt);
			}
			else
			{
				out.push_back(asEsc[i]);
			}
		}
		return out;
	}

	static void SplitPipeFields(const tString& asLine, std::vector<tString>& avOut)
	{
		avOut.clear();
		size_t start = 0;
		for(size_t i = 0; i <= asLine.size(); ++i)
		{
			if(i == asLine.size() || asLine[i] == '|')
			{
				avOut.push_back(UnescapeMetaField(asLine.substr(start, i - start)));
				start = i + 1;
			}
		}
	}

	static tString FormatFloatCode(float afVal)
	{
		char buf[48];
		snprintf(buf, sizeof(buf), "%.2ff", afVal);
		return tString(buf);
	}

	static tString FormatFloatPlain(float afVal)
	{
		char buf[48];
		snprintf(buf, sizeof(buf), "%.3f", afVal);
		return tString(buf);
	}
}

//--------------------------------------------------------------------
// Clip & Sequence Defaults
//--------------------------------------------------------------------

cScriptEventClip::cScriptEventClip()
	: mlId(0)
	, mType(eEventClip_LookAt)
	, mTrack(eEventTrack_CameraPlayer)
	, mfStartTime(0.0f)
	, mfDuration(2.0f)
	, mlLane(0)
	, mfVal1(1.0f)
	, mfVal2(1.0f)
	, mfVal3(0.5f)
	, mbFlag1(true)
	, mbFlag2(true)
	, mColor(1.0f, 0.85f, 0.65f, 1.0f)
	, mFromPos(0.0f)
	, mToPos(0.0f)
{
}

bool cScriptEventClip::IsAudioClip() const
{
	return mType == eEventClip_PlaySound ||
		   mType == eEventClip_PlayGuiSound ||
		   mType == eEventClip_PlayMusic ||
		   mType == eEventClip_VoiceLine;
}

void cScriptEventClip::EnsureDefaultEnvelope()
{
	if(!IsAudioClip()) return;
	if(mvEnvPoints.size() >= 2) return;

	float fDur = cMath::Max(0.25f, mfDuration);
	float fVol = 0.85f;
	float fFadeIn = 0.0f;
	float fFadeOut = 0.0f;

	if(mType == eEventClip_PlayMusic)
	{
		fVol = cMath::Clamp(mfVal1, 0.05f, 1.0f);
		fFadeIn = cMath::Clamp(mfVal3, 0.0f, fDur * 0.45f);
		fFadeOut = mbFlag2 ? cMath::Clamp(mfVal3, 0.0f, fDur * 0.45f) : 0.0f;
	}
	else if(mType == eEventClip_PlayGuiSound)
	{
		fVol = cMath::Clamp(mfVal1, 0.05f, 1.0f);
	}
	else if(mType == eEventClip_PlaySound)
	{
		fVol = 0.90f;
		fFadeIn = cMath::Clamp(mfVal1, 0.0f, fDur * 0.45f);
	}
	else if(mType == eEventClip_VoiceLine)
	{
		fVol = 1.0f;
	}

	float fInNorm  = (fFadeIn > 0.02f)  ? cMath::Clamp(fFadeIn / fDur, 0.04f, 0.45f) : 0.08f;
	float fOutNorm = (fFadeOut > 0.02f) ? cMath::Clamp(1.0f - (fFadeOut / fDur), 0.55f, 0.96f) : 0.92f;
	if(fOutNorm <= fInNorm + 0.06f) { fInNorm = 0.15f; fOutNorm = 0.85f; }

	mvEnvPoints.clear();
	mvEnvPoints.push_back(cAudioEnvPoint(0.0f,     (fFadeIn  > 0.02f) ? 0.0f : fVol));
	mvEnvPoints.push_back(cAudioEnvPoint(fInNorm,  fVol));
	mvEnvPoints.push_back(cAudioEnvPoint(fOutNorm, fVol));
	mvEnvPoints.push_back(cAudioEnvPoint(1.0f,     (fFadeOut > 0.02f) ? 0.0f : fVol));
}

float cScriptEventClip::EvaluateEnvelope(float afNormTime) const
{
	if(mvEnvPoints.empty()) return 1.0f;
	float t = cMath::Clamp(afNormTime, 0.0f, 1.0f);
	if(mvEnvPoints.size() == 1 || t <= mvEnvPoints.front().mfNormTime)
		return cMath::Clamp(mvEnvPoints.front().mfValue, 0.0f, 1.0f);
	if(t >= mvEnvPoints.back().mfNormTime)
		return cMath::Clamp(mvEnvPoints.back().mfValue, 0.0f, 1.0f);

	for(size_t i = 0; i + 1 < mvEnvPoints.size(); ++i)
	{
		const cAudioEnvPoint& a = mvEnvPoints[i];
		const cAudioEnvPoint& b = mvEnvPoints[i + 1];
		if(t >= a.mfNormTime && t <= b.mfNormTime)
		{
			float fSpan = b.mfNormTime - a.mfNormTime;
			if(fSpan < 0.0001f) return cMath::Clamp(b.mfValue, 0.0f, 1.0f);
			float k = (t - a.mfNormTime) / fSpan;
			return cMath::Clamp(a.mfValue + (b.mfValue - a.mfValue) * k, 0.0f, 1.0f);
		}
	}
	return cMath::Clamp(mvEnvPoints.back().mfValue, 0.0f, 1.0f);
}

void cScriptEventClip::GetEnvelopeSummary(float& afOutPeakVol, float& afOutFadeInSec, float& afOutFadeOutSec) const
{
	float fDur = cMath::Max(0.1f, mfDuration);
	if(mvEnvPoints.size() < 2)
	{
		afOutPeakVol = (mType == eEventClip_PlayMusic || mType == eEventClip_PlayGuiSound) ? cMath::Clamp(mfVal1, 0.05f, 1.0f) : 1.0f;
		afOutFadeInSec = (mType == eEventClip_PlaySound) ? cMath::Max(0.0f, mfVal1) : ((mType == eEventClip_PlayMusic) ? cMath::Max(0.0f, mfVal3) : 0.0f);
		afOutFadeOutSec = (mType == eEventClip_PlayMusic && mbFlag2) ? cMath::Max(0.0f, mfVal3) : 0.0f;
		return;
	}

	float fPeak = 0.0f;
	for(size_t i = 0; i < mvEnvPoints.size(); ++i)
		if(mvEnvPoints[i].mfValue > fPeak) fPeak = mvEnvPoints[i].mfValue;
	afOutPeakVol = cMath::Clamp(fPeak, 0.0f, 1.0f);

	afOutFadeInSec = 0.0f;
	if(mvEnvPoints[0].mfValue + 0.05f < mvEnvPoints[1].mfValue)
		afOutFadeInSec = cMath::Max(0.0f, (mvEnvPoints[1].mfNormTime - mvEnvPoints[0].mfNormTime) * fDur);

	afOutFadeOutSec = 0.0f;
	size_t n = mvEnvPoints.size();
	if(mvEnvPoints[n - 1].mfValue + 0.05f < mvEnvPoints[n - 2].mfValue)
		afOutFadeOutSec = cMath::Max(0.0f, (mvEnvPoints[n - 1].mfNormTime - mvEnvPoints[n - 2].mfNormTime) * fDur);
}

cScriptEventSequence::cScriptEventSequence()
	: mlId(0)
	, msName("NewEvent")
	, mTriggerMode(eEventTrigger_Manual)
	, msTriggerArea("ScriptArea_1")
	, mbTriggerOnce(true)
	, mbReturnPlayerAtEnd(false)
	, mfLength(10.0f)
	, mlNextClipId(1)
{
}

cScriptEventClip* cScriptEventSequence::FindClip(int alClipId)
{
	for(size_t i = 0; i < mvClips.size(); ++i)
		if(mvClips[i].mlId == alClipId) return &mvClips[i];
	return NULL;
}

const cScriptEventClip* cScriptEventSequence::FindClip(int alClipId) const
{
	for(size_t i = 0; i < mvClips.size(); ++i)
		if(mvClips[i].mlId == alClipId) return &mvClips[i];
	return NULL;
}

void cScriptEventSequence::RecalcLength()
{
	float fMax = 8.0f;
	for(size_t i = 0; i < mvClips.size(); ++i)
	{
		float fEnd = mvClips[i].mfStartTime + cMath::Max(0.25f, mvClips[i].mfDuration);
		if(fEnd + 1.5f > fMax) fMax = fEnd + 1.5f;
	}
	mfLength = fMax;
}

float cScriptEventSequence::GetCollisionDuration(const cScriptEventClip& aClip)
{
	const cEventClipTypeMeta& meta = cScriptEventProject::GetClipMeta(aClip.mType);
	return meta.mbHasDuration ? cMath::Max(0.25f, aClip.mfDuration) : 0.65f;
}

bool cScriptEventSequence::HasOverlap(int alLane, float afStart, float afDur, int alIgnoreClipId) const
{
	float fA0 = cMath::Max(0.0f, afStart);
	float fA1 = fA0 + cMath::Max(0.25f, afDur);
	for(size_t i = 0; i < mvClips.size(); ++i)
	{
		const cScriptEventClip& ex = mvClips[i];
		if(ex.mlId == alIgnoreClipId || ex.mlLane != alLane) continue;
		float fB0 = ex.mfStartTime;
		float fB1 = fB0 + GetCollisionDuration(ex);
		if(fA0 < fB1 - 0.005f && fA1 > fB0 + 0.005f)
			return true;
	}
	return false;
}

int cScriptEventSequence::FindFreeLane(int alPreferredLane, float afStart, float afDur, int alIgnoreClipId) const
{
	int lPref = cMath::Clamp(alPreferredLane, 0, kEventTimelineLaneCount - 1);
	if(!HasOverlap(lPref, afStart, afDur, alIgnoreClipId))
		return lPref;

	for(int delta = 1; delta < kEventTimelineLaneCount; ++delta)
	{
		if(lPref + delta < kEventTimelineLaneCount && !HasOverlap(lPref + delta, afStart, afDur, alIgnoreClipId))
			return lPref + delta;
		if(lPref - delta >= 0 && !HasOverlap(lPref - delta, afStart, afDur, alIgnoreClipId))
			return lPref - delta;
	}
	return lPref;
}

float cScriptEventSequence::ClampDurationToAvoidOverlap(int alLane, float afStart, float afDesiredDur, int alIgnoreClipId) const
{
	float fBestMax = afDesiredDur;
	for(size_t i = 0; i < mvClips.size(); ++i)
	{
		const cScriptEventClip& ex = mvClips[i];
		if(ex.mlId == alIgnoreClipId || ex.mlLane != alLane) continue;
		if(ex.mfStartTime >= afStart - 0.005f)
		{
			float fGap = ex.mfStartTime - afStart;
			if(fGap < fBestMax)
				fBestMax = fGap;
		}
	}
	return cMath::Max(0.25f, fBestMax);
}

void cScriptEventSequence::ResolveAllOverlaps()
{
	for(size_t i = 0; i < mvClips.size(); ++i)
	{
		cScriptEventClip& cl = mvClips[i];
		cl.mlLane = cMath::Clamp(cl.mlLane, 0, kEventTimelineLaneCount - 1);
		float fA0 = cl.mfStartTime;
		float fA1 = fA0 + GetCollisionDuration(cl);

		// Check against all earlier clips so we deterministically resolve any conflict
		bool bConflict = false;
		for(size_t j = 0; j < i; ++j)
		{
			const cScriptEventClip& ex = mvClips[j];
			if(ex.mlLane != cl.mlLane) continue;
			float fB0 = ex.mfStartTime;
			float fB1 = fB0 + GetCollisionDuration(ex);
			if(fA0 < fB1 - 0.005f && fA1 > fB0 + 0.005f) { bConflict = true; break; }
		}
		if(!bConflict) continue;

		// Move to nearest earlier-free lane
		for(int lane = 0; lane < kEventTimelineLaneCount; ++lane)
		{
			bool bLaneBusy = false;
			for(size_t j = 0; j < i; ++j)
			{
				const cScriptEventClip& ex = mvClips[j];
				if(ex.mlLane != lane) continue;
				float fB0 = ex.mfStartTime;
				float fB1 = fB0 + GetCollisionDuration(ex);
				if(fA0 < fB1 - 0.005f && fA1 > fB0 + 0.005f) { bLaneBusy = true; break; }
			}
			if(!bLaneBusy) { cl.mlLane = lane; break; }
		}
	}
}

//--------------------------------------------------------------------
// Static Catalog Helpers
//--------------------------------------------------------------------

const cEventClipTypeMeta& cScriptEventProject::GetClipMeta(eEventClipType aType)
{
	int idx = (int)aType;
	if(idx < 0 || idx >= (int)eEventClip_LastEnum) idx = 0;
	return kClipMetas[idx];
}

eEventClipType cScriptEventProject::FindClipTypeById(const tString& asId)
{
	for(int i = 0; i < (int)eEventClip_LastEnum; ++i)
	{
		if(asId == kClipMetas[i].mpId) return (eEventClipType)i;
	}
	return eEventClip_CustomHps;
}

const char* cScriptEventProject::GetTrackName(eEventTrack aTrack)
{
	switch(aTrack)
	{
	case eEventTrack_CameraPlayer: return "Camera & Player";
	case eEventTrack_AudioMusic:   return "Audio & Voice";
	case eEventTrack_Subtitles:    return "Subtitles & Text";
	case eEventTrack_WorldScares:  return "World & Scares";
	default:                       return "Track";
	}
}

cColor cScriptEventProject::GetTrackColor(eEventTrack aTrack)
{
	switch(aTrack)
	{
	case eEventTrack_CameraPlayer: return cColor(0.22f, 0.68f, 0.92f, 1.0f); // Sky Cyan
	case eEventTrack_AudioMusic:   return cColor(0.92f, 0.64f, 0.18f, 1.0f); // Warm Amber
	case eEventTrack_Subtitles:    return cColor(0.22f, 0.78f, 0.52f, 1.0f); // Emerald
	case eEventTrack_WorldScares:  return cColor(0.88f, 0.36f, 0.44f, 1.0f); // Horror Coral
	default:                       return cColor(0.55f, 0.58f, 0.66f, 1.0f);
	}
}

const char* cScriptEventProject::GetTemplateName(eEventTemplate aTpl)
{
	switch(aTpl)
	{
	case eEventTemplate_ClassicFlashback: return "Classic Flashback";
	case eEventTemplate_MonsterReveal:    return "Monster Reveal Cutscene";
	case eEventTemplate_DoorSlamScare:    return "Door Slam Jumpscare";
	case eEventTemplate_IntroWakeUp:      return "Intro Wake-Up";
	case eEventTemplate_CinematicCamera:  return "Cinematic Camera Pan";
	default:                              return "Event Template";
	}
}

tString cScriptEventProject::SanitizeIdentifier(const tString& asRaw)
{
	tString out;
	for(size_t i = 0; i < asRaw.size(); ++i)
	{
		unsigned char c = (unsigned char)asRaw[i];
		if(std::isalnum(c) || c == '_')
			out.push_back((char)c);
		else if(c == ' ' || c == '-')
			out.push_back('_');
	}
	if(out.empty()) out = "Event1";
	if(std::isdigit((unsigned char)out[0]))
		out = "Ev_" + out;
	return out;
}

//--------------------------------------------------------------------
// Project CRUD
//--------------------------------------------------------------------

cScriptEventProject::cScriptEventProject()
	: mlNextSeqId(1)
{
}

void cScriptEventProject::Clear()
{
	mvSequences.clear();
	mlNextSeqId = 1;
}

cScriptEventSequence* cScriptEventProject::GetSequence(int alIdx)
{
	if(alIdx < 0 || alIdx >= (int)mvSequences.size()) return NULL;
	return &mvSequences[alIdx];
}

const cScriptEventSequence* cScriptEventProject::GetSequence(int alIdx) const
{
	if(alIdx < 0 || alIdx >= (int)mvSequences.size()) return NULL;
	return &mvSequences[alIdx];
}

int cScriptEventProject::AddSequence(const tString& asName)
{
	tString sBase = SanitizeIdentifier(asName.empty() ? "NewEvent" : asName);
	tString sUnique = sBase;
	int lSuffix = 2;
	while(true)
	{
		bool bExists = false;
		for(size_t i = 0; i < mvSequences.size(); ++i)
		{
			if(mvSequences[i].msName == sUnique) { bExists = true; break; }
		}
		if(!bExists) break;
		sUnique = sBase + "_" + cString::ToString(lSuffix++);
	}

	cScriptEventSequence seq;
	seq.mlId = mlNextSeqId++;
	seq.msName = sUnique;
	mvSequences.push_back(seq);
	return (int)mvSequences.size() - 1;
}

bool cScriptEventProject::RemoveSequence(int alIdx)
{
	if(alIdx < 0 || alIdx >= (int)mvSequences.size()) return false;
	mvSequences.erase(mvSequences.begin() + alIdx);
	return true;
}

static void InitDefaultClipParams(cScriptEventClip& aClip)
{
	const cEventClipTypeMeta& meta = cScriptEventProject::GetClipMeta(aClip.mType);
	aClip.mTrack = meta.mTrack;
	aClip.mfDuration = meta.mfDefaultDuration;
	aClip.msLabel = meta.mpLabel;

	switch(aClip.mType)
	{
	case eEventClip_LookAt:
		aClip.msTarget = "servant_grunt_1";
		aClip.mfVal1 = 2.5f;   // SpeedMul
		aClip.mfVal2 = 5.0f;   // MaxSpeed
		aClip.mbFlag1 = true;  // Auto StopPlayerLookAt at clip end
		break;
	case eEventClip_CameraMove:
		aClip.msFile = "PlayerStartArea_1";   // From PlayerStart (empty = current player pos)
		aClip.msTarget = "PlayerStartArea_2"; // To PlayerStart
		aClip.msTextEntry = "";               // Optional LookAt target
		aClip.mfVal1 = 2.5f;                  // LookAt turn speed
		aClip.mbFlag1 = true;                 // Smooth Ease In/Out
		aClip.mbFlag2 = true;                 // Teleport to From Area first (inherits yaw)
		break;
	case eEventClip_CameraCut:
		aClip.msTarget = "PlayerStartArea_1"; // PlayerStart angle
		aClip.msTextEntry = "";               // Optional LookAt target
		aClip.mfVal1 = 4.0f;                  // LookAt speed
		aClip.mbFlag1 = true;                 // Auto StopLookAt at clip end
		break;
	case eEventClip_CameraRoll:
		aClip.mfVal1 = 18.0f;                 // Target roll degrees
		aClip.mfVal2 = 2.0f;                  // SpeedMul
		aClip.mfVal3 = 10.0f;                 // MaxSpeed
		aClip.mbFlag1 = true;                 // Auto straighten to 0 deg at end
		break;
	case eEventClip_HeadMove:
		aClip.mfVal1 = -0.9f;                 // Offset Y (height)
		aClip.mfVal2 = 0.0f;                  // Offset X (side lean)
		aClip.mfVal3 = 1.2f;                  // Speed
		aClip.mbFlag1 = true;                 // Auto return head to 0 at end
		break;
	case eEventClip_FreezePlayer:
		aClip.mbFlag1 = true;  // Auto unfreeze at clip end
		break;
	case eEventClip_ScreenFade:
		aClip.mfVal1 = 0.6f;   // FadeOut time
		aClip.mfVal2 = 1.0f;   // FadeIn time at end
		aClip.mbFlag1 = true;  // Auto FadeIn at clip end
		break;
	case eEventClip_ScreenShake:
		aClip.mfVal1 = 0.08f;  // Amount
		aClip.mfVal2 = 0.2f;   // FadeIn
		aClip.mfVal3 = 0.4f;   // FadeOut
		break;
	case eEventClip_FlashbackFX:
		aClip.mfVal1 = 0.85f;  // Sepia amount
		aClip.mfVal2 = 0.07f;  // Radial blur amount
		aClip.mfVal3 = 0.55f;  // Move speed multiplier
		aClip.mbFlag1 = true;  // Auto revert at clip end
		break;
	case eEventClip_FadeFOV:
		aClip.mfVal1 = 0.72f;  // FOV multiplier
		aClip.mfVal2 = 1.2f;   // Fade speed
		aClip.mbFlag1 = true;  // Auto revert to 1.0 at clip end
		break;
	case eEventClip_TeleportPlayer:
		aClip.msTarget = "PlayerStartArea_1";
		break;
	case eEventClip_PlaySound:
		aClip.msFile = "scare_slam_door.snt";
		aClip.msTarget = "Player";
		aClip.mfVal1 = 0.0f;   // FadeTime
		aClip.mbFlag2 = true;  // Stop at clip end
		break;
	case eEventClip_PlayGuiSound:
		aClip.msFile = "react_scare.snt";
		aClip.mfVal1 = 0.9f;   // Volume
		break;
	case eEventClip_PlayMusic:
		aClip.msFile = "04_amb.ogg";
		aClip.mfVal1 = 0.8f;   // Volume
		aClip.mfVal2 = 2.0f;   // Priority
		aClip.mfVal3 = 1.5f;   // FadeTime
		aClip.mbFlag1 = true;  // Loop
		aClip.mbFlag2 = true;  // Auto StopMusic at clip end
		break;
	case eEventClip_VoiceLine:
		aClip.msFile = "CH01L01_DanielsMind01_01.ogg";
		aClip.msTextCat = "Flashbacks";
		aClip.msTextEntry = "EventVoice_01";
		aClip.msTextBody = "What happened in this room...?";
		aClip.msTarget = "Player";
		aClip.mbFlag1 = false; // Use 3D position
		break;
	case eEventClip_Subtitle:
		aClip.msTextCat = "Messages";
		aClip.msTextEntry = "EventMsg_01";
		aClip.msTextBody = "Something moved in the dark...";
		break;
	case eEventClip_SetEntityActive:
		aClip.msTarget = "servant_grunt_1";
		aClip.mbFlag1 = true;  // Active
		break;
	case eEventClip_DoorSlam:
		aClip.msTarget = "mansion_door_1";
		aClip.mbFlag1 = true;  // Lock door too
		aClip.mfVal1 = 0.0f;   // Optional impulse X
		aClip.mfVal2 = 0.0f;   // Optional impulse Z
		break;
	case eEventClip_FadeLight:
		aClip.msTarget = "PointLight_1";
		aClip.mColor = cColor(0.85f, 0.25f, 0.20f, 1.0f);
		aClip.mfVal1 = -1.0f;  // Radius (-1 keeps current)
		break;
	case eEventClip_ToggleLamp:
		aClip.msTarget = "candle_floor_1";
		aClip.mbFlag1 = false; // Lit
		aClip.mbFlag2 = true;  // Effects
		break;
	case eEventClip_Particle:
		aClip.msFile = "ps_dust_falling_door.ps";
		aClip.msTarget = "ScriptArea_1";
		break;
	case eEventClip_SanityHit:
		aClip.mfVal1 = 15.0f;  // Amount
		aClip.mbFlag1 = true;  // Show effect
		break;
	case eEventClip_CustomHps:
		aClip.msFile = "AddDebugMessage(\"Event cue fired!\", false);";
		break;
	default:
		break;
	}
}

cScriptEventClip* cScriptEventProject::AddClip(int alSeqIdx, eEventClipType aType, float afStartTime, int alPreferredLane)
{
	cScriptEventSequence* pSeq = GetSequence(alSeqIdx);
	if(pSeq == NULL) return NULL;

	cScriptEventClip clip;
	clip.mlId = pSeq->mlNextClipId++;
	clip.mType = aType;
	clip.mfStartTime = cMath::Max(0.0f, afStartTime);
	InitDefaultClipParams(clip);
	clip.EnsureDefaultEnvelope();

	float fEffDur = cScriptEventSequence::GetCollisionDuration(clip);
	int lPref = (alPreferredLane >= 0) ? alPreferredLane : 0;
	clip.mlLane = pSeq->FindFreeLane(lPref, clip.mfStartTime, fEffDur, -1);

	pSeq->mvClips.push_back(clip);
	pSeq->RecalcLength();
	return &pSeq->mvClips.back();
}

bool cScriptEventProject::RemoveClip(int alSeqIdx, int alClipId)
{
	cScriptEventSequence* pSeq = GetSequence(alSeqIdx);
	if(pSeq == NULL) return false;
	for(size_t i = 0; i < pSeq->mvClips.size(); ++i)
	{
		if(pSeq->mvClips[i].mlId == alClipId)
		{
			pSeq->mvClips.erase(pSeq->mvClips.begin() + i);
			pSeq->RecalcLength();
			return true;
		}
	}
	return false;
}

cScriptEventClip* cScriptEventProject::DuplicateClip(int alSeqIdx, int alClipId)
{
	cScriptEventSequence* pSeq = GetSequence(alSeqIdx);
	if(pSeq == NULL) return NULL;
	const cScriptEventClip* pSrc = pSeq->FindClip(alClipId);
	if(pSrc == NULL) return NULL;

	cScriptEventClip copy = *pSrc;
	copy.mlId = pSeq->mlNextClipId++;
	copy.mfStartTime += 0.5f;
	copy.mlLane = pSeq->FindFreeLane(copy.mlLane, copy.mfStartTime, cScriptEventSequence::GetCollisionDuration(copy), -1);
	pSeq->mvClips.push_back(copy);
	pSeq->RecalcLength();
	return &pSeq->mvClips.back();
}

int cScriptEventProject::AddSequenceFromTemplate(eEventTemplate aTemplate, const tString& asName)
{
	tString sSeqName = asName;
	if(sSeqName.empty())
	{
		switch(aTemplate)
		{
		case eEventTemplate_ClassicFlashback: sSeqName = "HallwayFlashback"; break;
		case eEventTemplate_MonsterReveal:    sSeqName = "MonsterReveal"; break;
		case eEventTemplate_DoorSlamScare:    sSeqName = "DoorSlamScare"; break;
		case eEventTemplate_IntroWakeUp:      sSeqName = "IntroWakeUp"; break;
		case eEventTemplate_CinematicCamera:  sSeqName = "CinematicCutscene"; break;
		default:                              sSeqName = "NewEvent"; break;
		}
	}

	int lIdx = AddSequence(sSeqName);
	cScriptEventSequence* pSeq = GetSequence(lIdx);
	if(pSeq == NULL) return lIdx;

	if(aTemplate == eEventTemplate_ClassicFlashback)
	{
		pSeq->mTriggerMode = eEventTrigger_CollideArea;
		pSeq->msTriggerArea = "ScriptArea_Flashback_1";

		if(cScriptEventClip* c = AddClip(lIdx, eEventClip_FlashbackFX, 0.0f))
		{
			c->mfDuration = 7.5f;
			c->msLabel = "Sepia & Blur";
		}
		if(cScriptEventClip* c = AddClip(lIdx, eEventClip_PlayGuiSound, 0.0f))
		{
			c->msFile = "fb_sfx_01_start.snt";
			c->msLabel = "Flashback Start SFX";
		}
		if(cScriptEventClip* c = AddClip(lIdx, eEventClip_Subtitle, 0.75f))
		{
			c->mfDuration = 3.0f;
			c->msTextCat = "Flashbacks";
			c->msTextEntry = sSeqName + "_Line1";
			c->msTextBody = "I remember standing right here... the air was freezing.";
			c->msLabel = "Flashback Line 1";
		}
		if(cScriptEventClip* c = AddClip(lIdx, eEventClip_Subtitle, 4.0f))
		{
			c->mfDuration = 3.0f;
			c->msTextCat = "Flashbacks";
			c->msTextEntry = sSeqName + "_Line2";
			c->msTextBody = "We shouldn't have opened the vault.";
			c->msLabel = "Flashback Line 2";
		}
		if(cScriptEventClip* c = AddClip(lIdx, eEventClip_PlayGuiSound, 7.25f))
		{
			c->msFile = "fb_sfx_01_end.snt";
			c->msLabel = "Flashback End SFX";
		}
	}
	else if(aTemplate == eEventTemplate_MonsterReveal)
	{
		pSeq->mTriggerMode = eEventTrigger_CollideArea;
		pSeq->msTriggerArea = "ScriptArea_Reveal_1";

		if(cScriptEventClip* c = AddClip(lIdx, eEventClip_FreezePlayer, 0.0f))
		{
			c->mfDuration = 4.25f;
			c->msLabel = "Hold Player";
		}
		if(cScriptEventClip* c = AddClip(lIdx, eEventClip_SetEntityActive, 0.25f))
		{
			c->msTarget = "servant_grunt_1";
			c->mbFlag1 = true;
			c->msLabel = "Spawn Monster";
		}
		if(cScriptEventClip* c = AddClip(lIdx, eEventClip_LookAt, 0.25f))
		{
			c->mfDuration = 3.75f;
			c->msTarget = "servant_grunt_1";
			c->mfVal1 = 3.0f;
			c->mfVal2 = 6.0f;
			c->msLabel = "Look At Monster";
		}
		if(cScriptEventClip* c = AddClip(lIdx, eEventClip_FadeFOV, 0.5f))
		{
			c->mfDuration = 3.25f;
			c->mfVal1 = 0.72f;
			c->msLabel = "Tense Zoom";
		}
		if(cScriptEventClip* c = AddClip(lIdx, eEventClip_PlayGuiSound, 0.4f))
		{
			c->msFile = "react_scare.snt";
			c->msLabel = "Scare Stinger";
		}
		if(cScriptEventClip* c = AddClip(lIdx, eEventClip_ScreenShake, 0.5f))
		{
			c->mfDuration = 1.5f;
			c->mfVal1 = 0.07f;
			c->msLabel = "Impact Shake";
		}
		if(cScriptEventClip* c = AddClip(lIdx, eEventClip_SanityHit, 0.75f))
		{
			c->mfVal1 = 15.0f;
			c->msLabel = "Sanity Drop";
		}
	}
	else if(aTemplate == eEventTemplate_DoorSlamScare)
	{
		pSeq->mTriggerMode = eEventTrigger_CollideArea;
		pSeq->msTriggerArea = "ScriptArea_Scare_1";

		if(cScriptEventClip* c = AddClip(lIdx, eEventClip_DoorSlam, 0.0f))
		{
			c->msTarget = "mansion_door_1";
			c->mbFlag1 = true;
			c->msLabel = "Slam & Lock Door";
		}
		if(cScriptEventClip* c = AddClip(lIdx, eEventClip_PlaySound, 0.0f))
		{
			c->msFile = "scare_slam_door.snt";
			c->msTarget = "mansion_door_1";
			c->msLabel = "Door Bang SFX";
		}
		if(cScriptEventClip* c = AddClip(lIdx, eEventClip_ScreenShake, 0.05f))
		{
			c->mfDuration = 0.9f;
			c->mfVal1 = 0.10f;
			c->msLabel = "Slam Shake";
		}
		if(cScriptEventClip* c = AddClip(lIdx, eEventClip_ToggleLamp, 0.25f))
		{
			c->msTarget = "candle_floor_1";
			c->mbFlag1 = false;
			c->msLabel = "Snuff Candle";
		}
		if(cScriptEventClip* c = AddClip(lIdx, eEventClip_PlayGuiSound, 0.35f))
		{
			c->msFile = "react_pant.snt";
			c->msLabel = "Player Gasp";
		}
	}
	else if(aTemplate == eEventTemplate_IntroWakeUp)
	{
		pSeq->mTriggerMode = eEventTrigger_OnStart;

		if(cScriptEventClip* c = AddClip(lIdx, eEventClip_FreezePlayer, 0.0f))
		{
			c->mfDuration = 4.0f;
			c->msLabel = "Wake-Up Lock";
		}
		if(cScriptEventClip* c = AddClip(lIdx, eEventClip_ScreenFade, 0.0f))
		{
			c->mfDuration = 1.5f;
			c->mfVal1 = 0.0f; // Instant black
			c->mfVal2 = 3.0f; // Slow fade in
			c->mbFlag1 = true;
			c->msLabel = "Fade In From Black";
		}
		if(cScriptEventClip* c = AddClip(lIdx, eEventClip_PlayMusic, 0.5f))
		{
			c->mfDuration = 6.0f;
			c->msFile = "04_amb.ogg";
			c->mbFlag2 = false; // Keep playing after intro
			c->msLabel = "Intro Ambience";
		}
		if(cScriptEventClip* c = AddClip(lIdx, eEventClip_Subtitle, 2.0f))
		{
			c->mfDuration = 3.5f;
			c->msTextCat = "Messages";
			c->msTextEntry = sSeqName + "_Wake";
			c->msTextBody = "My head... how long have I been down here?";
			c->msLabel = "Opening Line";
		}
	}
	else if(aTemplate == eEventTemplate_CinematicCamera)
	{
		pSeq->mTriggerMode = eEventTrigger_CollideArea;
		pSeq->msTriggerArea = "ScriptArea_Cutscene_1";
		pSeq->mbReturnPlayerAtEnd = true;

		if(cScriptEventClip* c = AddClip(lIdx, eEventClip_FreezePlayer, 0.0f))
		{
			c->mfDuration = 5.0f;
			c->msLabel = "Lock Controls";
		}
		if(cScriptEventClip* c = AddClip(lIdx, eEventClip_CameraMove, 0.0f))
		{
			c->mfDuration = 4.5f;
			c->msFile = "PlayerStartArea_1";
			c->msTarget = "PlayerStartArea_2";
			c->msTextEntry = "ScriptArea_Look_1";
			c->mbFlag1 = true;
			c->mbFlag2 = true;
			c->msLabel = "Hallway Dolly Pan";
		}
		if(cScriptEventClip* c = AddClip(lIdx, eEventClip_FadeFOV, 0.25f))
		{
			c->mfDuration = 4.25f;
			c->mfVal1 = 0.78f;
			c->mfVal2 = 0.7f;
			c->msLabel = "Cinematic Zoom";
		}
		if(cScriptEventClip* c = AddClip(lIdx, eEventClip_CameraRoll, 1.25f))
		{
			c->mfDuration = 3.0f;
			c->mfVal1 = 10.0f;
			c->msLabel = "Subtle Dutch Tilt";
		}
		if(cScriptEventClip* c = AddClip(lIdx, eEventClip_Subtitle, 1.0f))
		{
			c->mfDuration = 3.5f;
			c->msTextCat = "Messages";
			c->msTextEntry = sSeqName + "_Line1";
			c->msTextBody = "Something waits at the end of the corridor...";
			c->msLabel = "Cutscene Caption";
		}
	}

	pSeq->ResolveAllOverlaps();
	pSeq->RecalcLength();
	return lIdx;
}

//--------------------------------------------------------------------
// HPS Code Generation
//--------------------------------------------------------------------

static void EmitClipStartAndEndLines(const cScriptEventClip& aClip, const tString& asSeqFn,
									 std::vector<tString>& avStartLines, std::vector<tString>& avEndLines,
									 float& afOutEndTime)
{
	afOutEndTime = aClip.mfStartTime + cMath::Max(0.05f, aClip.mfDuration);

	switch(aClip.mType)
	{
	case eEventClip_LookAt:
		avStartLines.push_back("StartPlayerLookAt(\"" + EscapeHpsStr(aClip.msTarget) + "\", " +
			FormatFloatCode(aClip.mfVal1) + ", " + FormatFloatCode(aClip.mfVal2) + ", \"\");");
		if(aClip.mbFlag1)
			avEndLines.push_back("StopPlayerLookAt();");
		break;

	case eEventClip_CameraMove:
	{
		bool bHasFromArea = !aClip.msFile.empty() && aClip.msFile != "<Current Player Pos>";
		if(bHasFromArea && aClip.mbFlag2)
			avStartLines.push_back("TeleportPlayer(\"" + EscapeHpsStr(aClip.msFile) + "\");");

		tString sFromArgs = bHasFromArea
			? (FormatFloatCode(aClip.mFromPos.x) + ", " + FormatFloatCode(aClip.mFromPos.y) + ", " + FormatFloatCode(aClip.mFromPos.z))
			: "GetPlayerPosX(), GetPlayerPosY(), GetPlayerPosZ()";
		tString sToArgs = FormatFloatCode(aClip.mToPos.x) + ", " + FormatFloatCode(aClip.mToPos.y) + ", " + FormatFloatCode(aClip.mToPos.z);

		avStartLines.push_back("_ToolhubCamStart(" + sFromArgs + ", " + sToArgs + ", " +
			FormatFloatCode(cMath::Max(0.1f, aClip.mfDuration)) + ", " + (aClip.mbFlag1 ? "1" : "0") + ");");

		if(!aClip.msTextEntry.empty())
		{
			float fSpd = cMath::Max(0.25f, aClip.mfVal1);
			avStartLines.push_back("StartPlayerLookAt(\"" + EscapeHpsStr(aClip.msTextEntry) + "\", " +
				FormatFloatCode(fSpd) + ", " + FormatFloatCode(fSpd * 2.0f) + ", \"\");");
			avEndLines.push_back("StopPlayerLookAt();");
		}
		break;
	}

	case eEventClip_CameraCut:
		if(!aClip.msTarget.empty())
			avStartLines.push_back("TeleportPlayer(\"" + EscapeHpsStr(aClip.msTarget) + "\");");
		if(!aClip.msTextEntry.empty())
		{
			float fSpd = cMath::Max(0.5f, aClip.mfVal1);
			avStartLines.push_back("StartPlayerLookAt(\"" + EscapeHpsStr(aClip.msTextEntry) + "\", " +
				FormatFloatCode(fSpd) + ", " + FormatFloatCode(fSpd * 2.5f) + ", \"\");");
			if(aClip.mbFlag1)
				avEndLines.push_back("StopPlayerLookAt();");
		}
		break;

	case eEventClip_CameraRoll:
		avStartLines.push_back("FadePlayerRollTo(" + FormatFloatCode(aClip.mfVal1) + ", " +
			FormatFloatCode(cMath::Max(0.1f, aClip.mfVal2)) + ", " +
			FormatFloatCode(cMath::Max(0.5f, aClip.mfVal3)) + ");");
		if(aClip.mbFlag1)
			avEndLines.push_back("FadePlayerRollTo(0.00f, " +
				FormatFloatCode(cMath::Max(0.1f, aClip.mfVal2)) + ", " +
				FormatFloatCode(cMath::Max(0.5f, aClip.mfVal3)) + ");");
		break;

	case eEventClip_HeadMove:
		avStartLines.push_back("MovePlayerHeadPos(" + FormatFloatCode(aClip.mfVal2) + ", " +
			FormatFloatCode(aClip.mfVal1) + ", 0.00f, " +
			FormatFloatCode(cMath::Max(0.1f, aClip.mfVal3)) + ", 0.50f);");
		if(aClip.mbFlag1)
			avEndLines.push_back("MovePlayerHeadPos(0.00f, 0.00f, 0.00f, " +
				FormatFloatCode(cMath::Max(0.1f, aClip.mfVal3)) + ", 0.50f);");
		break;

	case eEventClip_FreezePlayer:
		avStartLines.push_back("SetPlayerActive(false);");
		if(aClip.mbFlag1)
			avEndLines.push_back("SetPlayerActive(true);");
		break;

	case eEventClip_ScreenFade:
		avStartLines.push_back("FadeOut(" + FormatFloatCode(aClip.mfVal1) + ");");
		if(aClip.mbFlag1)
			avEndLines.push_back("FadeIn(" + FormatFloatCode(aClip.mfVal2) + ");");
		break;

	case eEventClip_ScreenShake:
		avStartLines.push_back("StartScreenShake(" + FormatFloatCode(aClip.mfVal1) + ", " +
			FormatFloatCode(cMath::Max(0.1f, aClip.mfDuration)) + ", " +
			FormatFloatCode(aClip.mfVal2) + ", " + FormatFloatCode(aClip.mfVal3) + ");");
		break;

	case eEventClip_FlashbackFX:
		avStartLines.push_back("FadeSepiaColorTo(" + FormatFloatCode(aClip.mfVal1) + ", 1.00f);");
		avStartLines.push_back("FadeRadialBlurTo(" + FormatFloatCode(aClip.mfVal2) + ", 0.50f);");
		avStartLines.push_back("SetPlayerMoveSpeedMul(" + FormatFloatCode(aClip.mfVal3) + ");");
		if(aClip.mbFlag1)
		{
			avEndLines.push_back("FadeSepiaColorTo(0.00f, 1.00f);");
			avEndLines.push_back("FadeRadialBlurTo(0.00f, 0.50f);");
			avEndLines.push_back("SetPlayerMoveSpeedMul(1.00f);");
		}
		break;

	case eEventClip_FadeFOV:
		avStartLines.push_back("FadePlayerFOVMulTo(" + FormatFloatCode(aClip.mfVal1) + ", " +
			FormatFloatCode(cMath::Max(0.1f, aClip.mfVal2)) + ");");
		if(aClip.mbFlag1)
			avEndLines.push_back("FadePlayerFOVMulTo(1.00f, " + FormatFloatCode(cMath::Max(0.1f, aClip.mfVal2)) + ");");
		break;

	case eEventClip_TeleportPlayer:
		avStartLines.push_back("TeleportPlayer(\"" + EscapeHpsStr(aClip.msTarget) + "\");");
		break;

	case eEventClip_PlaySound:
	{
		float fPeakVol = 1.0f, fFadeIn = 0.0f, fFadeOut = 0.0f;
		aClip.GetEnvelopeSummary(fPeakVol, fFadeIn, fFadeOut);
		tString sTarget = aClip.msTarget.empty() ? "Player" : aClip.msTarget;
		tString sSndId = "ev_" + asSeqFn + "_s" + cString::ToString(aClip.mlId);
		avStartLines.push_back("PlaySoundAtEntity(\"" + sSndId + "\", \"" + EscapeHpsStr(aClip.msFile) + "\", \"" +
			EscapeHpsStr(sTarget) + "\", " + FormatFloatCode(fFadeIn) + ", false);");
		if(fFadeOut > 0.02f || aClip.mbFlag2)
		{
			avEndLines.push_back("StopSound(\"" + sSndId + "\", " + FormatFloatCode(fFadeOut) + ");");
			afOutEndTime = cMath::Max(aClip.mfStartTime + 0.05f, aClip.mfStartTime + aClip.mfDuration - fFadeOut);
		}
		break;
	}

	case eEventClip_PlayGuiSound:
	{
		float fPeakVol = 1.0f, fFadeIn = 0.0f, fFadeOut = 0.0f;
		aClip.GetEnvelopeSummary(fPeakVol, fFadeIn, fFadeOut);
		avStartLines.push_back("PlayGuiSound(\"" + EscapeHpsStr(aClip.msFile) + "\", " +
			FormatFloatCode(fPeakVol) + ");");
		break;
	}

	case eEventClip_PlayMusic:
	{
		float fPeakVol = 0.8f, fFadeIn = 0.0f, fFadeOut = 0.0f;
		aClip.GetEnvelopeSummary(fPeakVol, fFadeIn, fFadeOut);
		avStartLines.push_back("PlayMusic(\"" + EscapeHpsStr(aClip.msFile) + "\", " +
			(aClip.mbFlag1 ? "true" : "false") + ", " +
			FormatFloatCode(fPeakVol) + ", " + FormatFloatCode(fFadeIn) + ", " +
			cString::ToString((int)aClip.mfVal2) + ", true);");
		if(aClip.mbFlag2 || fFadeOut > 0.02f)
		{
			avEndLines.push_back("StopMusic(" + FormatFloatCode(fFadeOut) + ", " +
				cString::ToString((int)aClip.mfVal2) + ");");
			afOutEndTime = cMath::Max(aClip.mfStartTime + 0.05f, aClip.mfStartTime + aClip.mfDuration - fFadeOut);
		}
		break;
	}

	case eEventClip_VoiceLine:
		avStartLines.push_back("AddEffectVoice(\"" + EscapeHpsStr(aClip.msFile) + "\", \"\", \"" +
			EscapeHpsStr(aClip.msTextCat) + "\", \"" + EscapeHpsStr(aClip.msTextEntry) + "\", " +
			(aClip.mbFlag1 ? "true" : "false") + ", \"" + EscapeHpsStr(aClip.msTarget) + "\", 1.00f, 15.00f);");
		break;

	case eEventClip_Subtitle:
		avStartLines.push_back("SetMessage(\"" + EscapeHpsStr(aClip.msTextCat) + "\", \"" +
			EscapeHpsStr(aClip.msTextEntry) + "\", " + FormatFloatCode(cMath::Max(0.5f, aClip.mfDuration)) + ");");
		break;

	case eEventClip_SetEntityActive:
		avStartLines.push_back("SetEntityActive(\"" + EscapeHpsStr(aClip.msTarget) + "\", " +
			(aClip.mbFlag1 ? "true" : "false") + ");");
		break;

	case eEventClip_DoorSlam:
		avStartLines.push_back("SetSwingDoorClosed(\"" + EscapeHpsStr(aClip.msTarget) + "\", true, true);");
		if(aClip.mbFlag1)
			avStartLines.push_back("SetSwingDoorLocked(\"" + EscapeHpsStr(aClip.msTarget) + "\", true, true);");
		if(cMath::Abs(aClip.mfVal1) > 0.01f || cMath::Abs(aClip.mfVal2) > 0.01f)
			avStartLines.push_back("AddPropImpulse(\"" + EscapeHpsStr(aClip.msTarget) + "\", " +
				FormatFloatCode(aClip.mfVal1) + ", 0.00f, " + FormatFloatCode(aClip.mfVal2) + ", \"world\");");
		break;

	case eEventClip_FadeLight:
		avStartLines.push_back("FadeLightTo(\"" + EscapeHpsStr(aClip.msTarget) + "\", " +
			FormatFloatCode(aClip.mColor.r) + ", " + FormatFloatCode(aClip.mColor.g) + ", " +
			FormatFloatCode(aClip.mColor.b) + ", " + FormatFloatCode(aClip.mColor.a) + ", " +
			FormatFloatCode(aClip.mfVal1) + ", " + FormatFloatCode(cMath::Max(0.05f, aClip.mfDuration)) + ");");
		break;

	case eEventClip_ToggleLamp:
		avStartLines.push_back("SetLampLit(\"" + EscapeHpsStr(aClip.msTarget) + "\", " +
			(aClip.mbFlag1 ? "true" : "false") + ", " + (aClip.mbFlag2 ? "true" : "false") + ");");
		break;

	case eEventClip_Particle:
		avStartLines.push_back("CreateParticleSystemAtEntity(\"\", \"" + EscapeHpsStr(aClip.msFile) + "\", \"" +
			EscapeHpsStr(aClip.msTarget) + "\", false);");
		break;

	case eEventClip_SanityHit:
		avStartLines.push_back("GiveSanityDamage(" + FormatFloatCode(aClip.mfVal1) + ", " +
			(aClip.mbFlag1 ? "true" : "false") + ");");
		break;

	case eEventClip_CustomHps:
		if(!aClip.msFile.empty())
			avStartLines.push_back(aClip.msFile);
		break;

	default:
		break;
	}
}

tString cScriptEventProject::BuildClipPreviewHps(const cScriptEventClip& aClip) const
{
	std::vector<tString> vStart, vEnd;
	float fEndT = aClip.mfStartTime + aClip.mfDuration;
	EmitClipStartAndEndLines(aClip, "Event", vStart, vEnd, fEndT);
	tString sOut;
	for(size_t i = 0; i < vStart.size(); ++i)
		sOut += vStart[i] + "\n";
	if(!vEnd.empty())
	{
		char buf[64];
		snprintf(buf, sizeof(buf), "// At +%.2fs:\n", cMath::Max(0.0f, fEndT - aClip.mfStartTime));
		sOut += buf;
		for(size_t i = 0; i < vEnd.size(); ++i)
			sOut += vEnd[i] + "\n";
	}
	return sOut;
}

tString cScriptEventProject::SerializeMetadataBlock() const
{
	tString s;
	s += kMetaBegin;
	s += "\nV1\n";
	for(size_t i = 0; i < mvSequences.size(); ++i)
	{
		const cScriptEventSequence& seq = mvSequences[i];
		s += "SEQ|" + cString::ToString(seq.mlId) + "|" + EscapeMetaField(seq.msName) + "|" +
			 cString::ToString((int)seq.mTriggerMode) + "|" + EscapeMetaField(seq.msTriggerArea) + "|" +
			 (seq.mbTriggerOnce ? "1" : "0") + "|" + FormatFloatPlain(seq.mfLength) + "|" +
			 (seq.mbReturnPlayerAtEnd ? "1" : "0") + "\n";

		for(size_t c = 0; c < seq.mvClips.size(); ++c)
		{
			const cScriptEventClip& cl = seq.mvClips[c];
			const cEventClipTypeMeta& meta = GetClipMeta(cl.mType);
			tString sEnv;
			for(size_t p = 0; p < cl.mvEnvPoints.size(); ++p)
			{
				if(p > 0) sEnv += ",";
				sEnv += FormatFloatPlain(cl.mvEnvPoints[p].mfNormTime) + ":" + FormatFloatPlain(cl.mvEnvPoints[p].mfValue);
			}
			tString sCamPos;
			if(cl.mType == eEventClip_CameraMove)
			{
				sCamPos = FormatFloatPlain(cl.mFromPos.x) + "," + FormatFloatPlain(cl.mFromPos.y) + "," + FormatFloatPlain(cl.mFromPos.z) + ";" +
						  FormatFloatPlain(cl.mToPos.x) + "," + FormatFloatPlain(cl.mToPos.y) + "," + FormatFloatPlain(cl.mToPos.z);
			}
			s += "CLIP|" + cString::ToString(cl.mlId) + "|" + meta.mpId + "|" +
				 FormatFloatPlain(cl.mfStartTime) + "|" + FormatFloatPlain(cl.mfDuration) + "|" +
				 EscapeMetaField(cl.msLabel) + "|" + EscapeMetaField(cl.msTarget) + "|" +
				 EscapeMetaField(cl.msFile) + "|" + EscapeMetaField(cl.msTextCat) + "|" +
				 EscapeMetaField(cl.msTextEntry) + "|" + EscapeMetaField(cl.msTextBody) + "|" +
				 FormatFloatPlain(cl.mfVal1) + "|" + FormatFloatPlain(cl.mfVal2) + "|" +
				 FormatFloatPlain(cl.mfVal3) + "|" + (cl.mbFlag1 ? "1" : "0") + "|" +
				 (cl.mbFlag2 ? "1" : "0") + "|" +
				 FormatFloatPlain(cl.mColor.r) + "|" + FormatFloatPlain(cl.mColor.g) + "|" +
				 FormatFloatPlain(cl.mColor.b) + "|" + FormatFloatPlain(cl.mColor.a) + "|" +
				 cString::ToString(cl.mlLane) + "|" + sEnv + "|" + sCamPos + "\n";
		}
	}
	s += kMetaEnd;
	return s;
}

bool cScriptEventProject::HasEmbeddedEvents(const tString& asHpsText)
{
	return asHpsText.find(kMetaBegin) != tString::npos && asHpsText.find(kMetaEnd) != tString::npos;
}

bool cScriptEventProject::DeserializeFromHpsText(const tString& asHpsText)
{
	size_t lStart = asHpsText.find(kMetaBegin);
	if(lStart == tString::npos) return false;
	lStart += strlen(kMetaBegin);
	size_t lEnd = asHpsText.find(kMetaEnd, lStart);
	if(lEnd == tString::npos) return false;

	Clear();
	tString sBody = asHpsText.substr(lStart, lEnd - lStart);

	size_t pos = 0;
	cScriptEventSequence* pCurSeq = NULL;
	std::vector<tString> vFields;

	while(pos < sBody.size())
	{
		size_t nl = sBody.find('\n', pos);
		tString sLine = (nl == tString::npos) ? sBody.substr(pos) : sBody.substr(pos, nl - pos);
		pos = (nl == tString::npos) ? sBody.size() : (nl + 1);

		while(!sLine.empty() && (sLine[sLine.size() - 1] == '\r' || sLine[sLine.size() - 1] == ' '))
			sLine.erase(sLine.size() - 1);
		if(sLine.empty() || sLine == "V1") continue;

		SplitPipeFields(sLine, vFields);
		if(vFields.empty()) continue;

		if(vFields[0] == "SEQ" && vFields.size() >= 7)
		{
			cScriptEventSequence seq;
			seq.mlId = cString::ToInt(vFields[1].c_str(), mlNextSeqId);
			if(seq.mlId >= mlNextSeqId) mlNextSeqId = seq.mlId + 1;
			seq.msName = SanitizeIdentifier(vFields[2]);
			int lTrig = cString::ToInt(vFields[3].c_str(), 0);
			if(lTrig < 0 || lTrig >= (int)eEventTrigger_LastEnum) lTrig = 0;
			seq.mTriggerMode = (eEventTriggerMode)lTrig;
			seq.msTriggerArea = vFields[4];
			seq.mbTriggerOnce = (vFields[5] != "0");
			seq.mfLength = cMath::Max(4.0f, cString::ToFloat(vFields[6].c_str(), 10.0f));
			if(vFields.size() >= 8)
				seq.mbReturnPlayerAtEnd = (vFields[7] != "0");
			mvSequences.push_back(seq);
			pCurSeq = &mvSequences.back();
		}
		else if(vFields[0] == "CLIP" && pCurSeq != NULL && vFields.size() >= 16)
		{
			cScriptEventClip cl;
			cl.mlId = cString::ToInt(vFields[1].c_str(), pCurSeq->mlNextClipId);
			if(cl.mlId >= pCurSeq->mlNextClipId) pCurSeq->mlNextClipId = cl.mlId + 1;
			cl.mType = FindClipTypeById(vFields[2]);
			cl.mTrack = GetClipMeta(cl.mType).mTrack;
			cl.mfStartTime = cMath::Max(0.0f, cString::ToFloat(vFields[3].c_str(), 0.0f));
			cl.mfDuration  = cMath::Max(0.1f, cString::ToFloat(vFields[4].c_str(), 1.0f));
			cl.msLabel     = vFields[5];
			cl.msTarget    = vFields[6];
			cl.msFile      = vFields[7];
			cl.msTextCat   = vFields[8];
			cl.msTextEntry = vFields[9];
			cl.msTextBody  = vFields[10];
			cl.mfVal1      = cString::ToFloat(vFields[11].c_str(), 1.0f);
			cl.mfVal2      = cString::ToFloat(vFields[12].c_str(), 1.0f);
			cl.mfVal3      = cString::ToFloat(vFields[13].c_str(), 0.5f);
			cl.mbFlag1     = (vFields[14] != "0");
			cl.mbFlag2     = (vFields[15] != "0");
			if(vFields.size() >= 20)
			{
				cl.mColor.r = cString::ToFloat(vFields[16].c_str(), 1.0f);
				cl.mColor.g = cString::ToFloat(vFields[17].c_str(), 0.85f);
				cl.mColor.b = cString::ToFloat(vFields[18].c_str(), 0.65f);
				cl.mColor.a = cString::ToFloat(vFields[19].c_str(), 1.0f);
			}
			if(vFields.size() >= 21)
				cl.mlLane = cMath::Clamp(cString::ToInt(vFields[20].c_str(), 0), 0, kEventTimelineLaneCount - 1);
			if(vFields.size() >= 22 && !vFields[21].empty())
			{
				const tString& sEnv = vFields[21];
				size_t ep = 0;
				while(ep < sEnv.size())
				{
					size_t comma = sEnv.find(',', ep);
					tString sPair = (comma == tString::npos) ? sEnv.substr(ep) : sEnv.substr(ep, comma - ep);
					ep = (comma == tString::npos) ? sEnv.size() : (comma + 1);
					size_t colon = sPair.find(':');
					if(colon != tString::npos)
					{
						float ft = cMath::Clamp(cString::ToFloat(sPair.substr(0, colon).c_str(), 0.0f), 0.0f, 1.0f);
						float fv = cMath::Clamp(cString::ToFloat(sPair.substr(colon + 1).c_str(), 1.0f), 0.0f, 1.0f);
						cl.mvEnvPoints.push_back(cAudioEnvPoint(ft, fv));
					}
				}
			}
			if(vFields.size() >= 23 && !vFields[22].empty())
			{
				const tString& sPos = vFields[22];
				size_t semi = sPos.find(';');
				if(semi != tString::npos)
				{
					tString sA = sPos.substr(0, semi);
					tString sB = sPos.substr(semi + 1);
					float ax = 0, ay = 0, az = 0, bx = 0, by = 0, bz = 0;
					if(sscanf(sA.c_str(), "%f,%f,%f", &ax, &ay, &az) == 3) cl.mFromPos = cVector3f(ax, ay, az);
					if(sscanf(sB.c_str(), "%f,%f,%f", &bx, &by, &bz) == 3) cl.mToPos = cVector3f(bx, by, bz);
				}
			}
			cl.EnsureDefaultEnvelope();
			pCurSeq->mvClips.push_back(cl);
		}
	}

	for(size_t i = 0; i < mvSequences.size(); ++i)
	{
		mvSequences[i].ResolveAllOverlaps();
		mvSequences[i].RecalcLength();
	}

	return true;
}

tString cScriptEventProject::MakeUniqueSequenceName(const tString& asRaw, int alIgnoreSeqIdx) const
{
	tString sBase = SanitizeIdentifier(asRaw);
	tString sCand = sBase;
	int lSuffix = 2;
	while(true)
	{
		bool bTaken = false;
		for(size_t i = 0; i < mvSequences.size(); ++i)
		{
			if((int)i == alIgnoreSeqIdx) continue;
			if(mvSequences[i].msName == sCand) { bTaken = true; break; }
		}
		if(!bTaken) return sCand;
		sCand = sBase + "_" + cString::ToString(lSuffix++);
	}
}

tString cScriptEventProject::CompileRegionToHps(int alTabSpaces) const
{
	tString sInd(alTabSpaces == 2 ? "  " : "\t");
	tString s;
	s += kRegionBegin;
	s += "\n// Auto-generated by HPL2 Toolhub Event Creator\n\n";

	// 1. RegisterToolhubEvents() helper for any OnStart / CollideArea triggers
	s += "void RegisterToolhubEvents()\n{\n";
	bool bHasAutoTriggers = false;
	for(size_t i = 0; i < mvSequences.size(); ++i)
	{
		const cScriptEventSequence& seq = mvSequences[i];
		tString sFn = SanitizeIdentifier(seq.msName);
		if(seq.mTriggerMode == eEventTrigger_OnStart)
		{
			s += sInd + "StartEvent_" + sFn + "();\n";
			bHasAutoTriggers = true;
		}
		else if(seq.mTriggerMode == eEventTrigger_CollideArea && !seq.msTriggerArea.empty())
		{
			s += sInd + "AddEntityCollideCallback(\"Player\", \"" + EscapeHpsStr(seq.msTriggerArea) +
				 "\", \"OnTrigEv_" + sFn + "\", " + (seq.mbTriggerOnce ? "true" : "false") + ", 1);\n";
			bHasAutoTriggers = true;
		}
		else if(seq.mTriggerMode == eEventTrigger_PickupItem && !seq.msTriggerArea.empty())
		{
			s += sInd + "SetEntityCallbackFunc(\"" + EscapeHpsStr(seq.msTriggerArea) +
				 "\", \"OnTrigEv_" + sFn + "\");\n";
			bHasAutoTriggers = true;
		}
		else if(seq.mTriggerMode == eEventTrigger_InteractEntity && !seq.msTriggerArea.empty())
		{
			s += sInd + "SetEntityPlayerInteractCallback(\"" + EscapeHpsStr(seq.msTriggerArea) +
				 "\", \"OnTrigEv_" + sFn + "\", " + (seq.mbTriggerOnce ? "true" : "false") + ");\n";
			bHasAutoTriggers = true;
		}
		else if(seq.mTriggerMode == eEventTrigger_LookAtEntity && !seq.msTriggerArea.empty())
		{
			s += sInd + "SetEntityPlayerLookAtCallback(\"" + EscapeHpsStr(seq.msTriggerArea) +
				 "\", \"OnTrigEv_" + sFn + "\", " + (seq.mbTriggerOnce ? "true" : "false") + ");\n";
			bHasAutoTriggers = true;
		}
	}
	if(!bHasAutoTriggers)
		s += sInd + "// Call StartEvent_<Name>() from any callback or set a Trigger in Event Creator\n";
	s += "}\n\n";

	// 1b. Emit shared ~60fps smooth camera dolly helper if any sequence uses Camera Move!
	bool bNeedsCamHelper = false;
	for(size_t i = 0; i < mvSequences.size() && !bNeedsCamHelper; ++i)
		for(size_t c = 0; c < mvSequences[i].mvClips.size(); ++c)
			if(mvSequences[i].mvClips[c].mType == eEventClip_CameraMove) { bNeedsCamHelper = true; break; }

	if(bNeedsCamHelper)
	{
		s += "void _ToolhubCamStart(float ax0, float ay0, float az0, float ax1, float ay1, float az1, float afDur, int alEase)\n{\n";
		s += sInd + "RemoveTimer(\"_th_cam_move\");\n";
		s += sInd + "SetLocalVarFloat(\"_th_cx0\", ax0); SetLocalVarFloat(\"_th_cy0\", ay0); SetLocalVarFloat(\"_th_cz0\", az0);\n";
		s += sInd + "SetLocalVarFloat(\"_th_cx1\", ax1); SetLocalVarFloat(\"_th_cy1\", ay1); SetLocalVarFloat(\"_th_cz1\", az1);\n";
		s += sInd + "SetLocalVarFloat(\"_th_cdur\", afDur > 0.05f ? afDur : 0.05f);\n";
		s += sInd + "SetLocalVarFloat(\"_th_ct\", 0.0f);\n";
		s += sInd + "SetLocalVarInt(\"_th_cease\", alEase);\n";
		s += sInd + "SetPlayerPos(ax0, ay0, az0);\n";
		s += sInd + "AddTimer(\"_th_cam_move\", 0.016f, \"_ToolhubCamStep\");\n";
		s += "}\n\n";
		s += "void _ToolhubCamStep(string &in asTimer)\n{\n";
		s += sInd + "float fDur = GetLocalVarFloat(\"_th_cdur\");\n";
		s += sInd + "float fT = GetLocalVarFloat(\"_th_ct\") + 0.016f;\n";
		s += sInd + "float u = fT / fDur;\n";
		s += sInd + "if(u > 1.0f) u = 1.0f;\n";
		s += sInd + "float k = (GetLocalVarInt(\"_th_cease\") == 1) ? (u * u * (3.0f - 2.0f * u)) : u;\n";
		s += sInd + "float x = GetLocalVarFloat(\"_th_cx0\") + (GetLocalVarFloat(\"_th_cx1\") - GetLocalVarFloat(\"_th_cx0\")) * k;\n";
		s += sInd + "float y = GetLocalVarFloat(\"_th_cy0\") + (GetLocalVarFloat(\"_th_cy1\") - GetLocalVarFloat(\"_th_cy0\")) * k;\n";
		s += sInd + "float z = GetLocalVarFloat(\"_th_cz0\") + (GetLocalVarFloat(\"_th_cz1\") - GetLocalVarFloat(\"_th_cz0\")) * k;\n";
		s += sInd + "SetPlayerPos(x, y, z);\n";
		s += sInd + "if(u < 1.0f)\n";
		s += sInd + "{\n";
		s += sInd + sInd + "SetLocalVarFloat(\"_th_ct\", fT);\n";
		s += sInd + sInd + "AddTimer(\"_th_cam_move\", 0.016f, \"_ToolhubCamStep\");\n";
		s += sInd + "}\n";
		s += "}\n\n";
	}

	// 2. Emit each sequence's trigger callback, StartEvent_<Name>(), and chronological timer steps
	struct sTimeCue
	{
		float mfTime;
		int mlOrder;
		std::vector<tString> mvLines;
	};

	for(size_t i = 0; i < mvSequences.size(); ++i)
	{
		const cScriptEventSequence& seq = mvSequences[i];
		tString sFn = SanitizeIdentifier(seq.msName);

		if(seq.mTriggerMode == eEventTrigger_CollideArea && !seq.msTriggerArea.empty())
		{
			s += "void OnTrigEv_" + sFn + "(string &in asParent, string &in asChild, int alState)\n{\n";
			s += sInd + "StartEvent_" + sFn + "();\n";
			s += "}\n\n";
		}
		else if(seq.mTriggerMode == eEventTrigger_PickupItem && !seq.msTriggerArea.empty())
		{
			s += "void OnTrigEv_" + sFn + "(string &in asEntity, string &in asType)\n{\n";
			s += sInd + "if(asType == \"OnPickup\")\n";
			s += sInd + "{\n";
			s += sInd + sInd + "StartEvent_" + sFn + "();\n";
			s += sInd + "}\n";
			s += "}\n\n";
		}
		else if(seq.mTriggerMode == eEventTrigger_InteractEntity && !seq.msTriggerArea.empty())
		{
			s += "void OnTrigEv_" + sFn + "(string &in asEntity)\n{\n";
			s += sInd + "StartEvent_" + sFn + "();\n";
			s += "}\n\n";
		}
		else if(seq.mTriggerMode == eEventTrigger_LookAtEntity && !seq.msTriggerArea.empty())
		{
			s += "void OnTrigEv_" + sFn + "(string &in asEntity, int alState)\n{\n";
			s += sInd + "if(alState == 1)\n";
			s += sInd + "{\n";
			s += sInd + sInd + "StartEvent_" + sFn + "();\n";
			s += sInd + "}\n";
			s += "}\n\n";
		}

		// Gather all start & end cues
		std::vector<sTimeCue> vRawCues;
		int lOrd = 0;
		for(size_t c = 0; c < seq.mvClips.size(); ++c)
		{
			const cScriptEventClip& cl = seq.mvClips[c];
			std::vector<tString> vStart, vEnd;
			float fEndTime = cl.mfStartTime + cMath::Max(0.1f, cl.mfDuration);
			EmitClipStartAndEndLines(cl, sFn, vStart, vEnd, fEndTime);
			if(!vStart.empty())
			{
				sTimeCue cue;
				cue.mfTime = cMath::Max(0.0f, cl.mfStartTime);
				cue.mlOrder = lOrd++;
				cue.mvLines = vStart;
				vRawCues.push_back(cue);
			}
			if(!vEnd.empty())
			{
				sTimeCue cue;
				cue.mfTime = cMath::Max(0.0f, fEndTime);
				cue.mlOrder = lOrd++;
				cue.mvLines = vEnd;
				vRawCues.push_back(cue);
			}
		}

		// Optional automatic Return Player to Original Spot at End of Cutscene
		if(seq.mbReturnPlayerAtEnd)
		{
			float fLastEnd = 0.25f;
			for(size_t c = 0; c < seq.mvClips.size(); ++c)
			{
				float fCEnd = seq.mvClips[c].mfStartTime + cMath::Max(0.1f, seq.mvClips[c].mfDuration);
				if(fCEnd > fLastEnd) fLastEnd = fCEnd;
			}
			sTimeCue retCue;
			retCue.mfTime = fLastEnd + 0.02f;
			retCue.mlOrder = lOrd++;
			retCue.mvLines.push_back("RemoveTimer(\"_th_cam_move\");");
			retCue.mvLines.push_back("SetPlayerPos(GetLocalVarFloat(\"_th_ret_x\"), GetLocalVarFloat(\"_th_ret_y\"), GetLocalVarFloat(\"_th_ret_z\"));");
			vRawCues.push_back(retCue);
		}

		std::sort(vRawCues.begin(), vRawCues.end(), [](const sTimeCue& a, const sTimeCue& b)
		{
			if(a.mfTime != b.mfTime)
				return a.mfTime < b.mfTime;
			return a.mlOrder < b.mlOrder;
		});

		// Merge cues within 5ms into a single timer step
		std::vector<sTimeCue> vSteps;
		for(size_t k = 0; k < vRawCues.size(); ++k)
		{
			if(!vSteps.empty() && cMath::Abs(vSteps.back().mfTime - vRawCues[k].mfTime) <= 0.005f)
			{
				for(size_t ln = 0; ln < vRawCues[k].mvLines.size(); ++ln)
					vSteps.back().mvLines.push_back(vRawCues[k].mvLines[ln]);
			}
			else
			{
				vSteps.push_back(vRawCues[k]);
			}
		}

		// StartEvent_<Name>()
		s += "void StartEvent_" + sFn + "()\n{\n";
		if(seq.mbReturnPlayerAtEnd)
		{
			s += sInd + "SetLocalVarFloat(\"_th_ret_x\", GetPlayerPosX());\n";
			s += sInd + "SetLocalVarFloat(\"_th_ret_y\", GetPlayerPosY());\n";
			s += sInd + "SetLocalVarFloat(\"_th_ret_z\", GetPlayerPosZ());\n";
		}
		for(size_t k = 0; k < vSteps.size(); ++k)
		{
			if(vSteps[k].mfTime <= 0.005f)
			{
				for(size_t ln = 0; ln < vSteps[k].mvLines.size(); ++ln)
					s += sInd + vSteps[k].mvLines[ln] + "\n";
			}
			else
			{
				s += sInd + "AddTimer(\"ev_" + sFn + "_" + cString::ToString((int)k) + "\", " +
					 FormatFloatCode(vSteps[k].mfTime) + ", \"OnEv_" + sFn + "_" + cString::ToString((int)k) + "\");\n";
			}
		}
		s += "}\n\n";

		// Individual step callbacks for t > 0
		for(size_t k = 0; k < vSteps.size(); ++k)
		{
			if(vSteps[k].mfTime <= 0.005f) continue;
			s += "void OnEv_" + sFn + "_" + cString::ToString((int)k) + "(string &in asTimer)\n{\n";
			for(size_t ln = 0; ln < vSteps[k].mvLines.size(); ++ln)
				s += sInd + vSteps[k].mvLines[ln] + "\n";
			s += "}\n\n";
		}
	}

	s += SerializeMetadataBlock();
	s += "\n";
	s += kRegionEnd;
	s += "\n";
	return s;
}

tString cScriptEventProject::MergeIntoHpsDocument(const tString& asExistingHps, int alTabSpaces) const
{
	tString sDoc = asExistingHps;

	// 1. Remove any existing Event Creator region
	size_t lBeg = sDoc.find(kRegionBegin);
	if(lBeg != tString::npos)
	{
		size_t lEnd = sDoc.find(kRegionEnd, lBeg);
		if(lEnd != tString::npos)
		{
			lEnd += strlen(kRegionEnd);
			while(lEnd < sDoc.size() && (sDoc[lEnd] == '\r' || sDoc[lEnd] == '\n')) ++lEnd;
			while(lBeg > 0 && (sDoc[lBeg - 1] == '\r' || sDoc[lBeg - 1] == '\n')) --lBeg;
			sDoc.erase(lBeg, lEnd - lBeg);
		}
	}

	if(mvSequences.empty())
	{
		// Remove any previously injected RegisterToolhubEvents(); line so OnStart() compiles cleanly!
		size_t lHook = sDoc.find("RegisterToolhubEvents();");
		while(lHook != tString::npos)
		{
			size_t lLineStart = lHook;
			while(lLineStart > 0 && (sDoc[lLineStart - 1] == ' ' || sDoc[lLineStart - 1] == '\t')) --lLineStart;
			if(lLineStart > 0 && sDoc[lLineStart - 1] == '\n') --lLineStart;
			size_t lLineEnd = lHook + strlen("RegisterToolhubEvents();");
			if(lLineEnd < sDoc.size() && sDoc[lLineEnd] == '\r') ++lLineEnd;
			sDoc.erase(lLineStart, lLineEnd - lLineStart);
			lHook = sDoc.find("RegisterToolhubEvents();");
		}
		return sDoc;
	}

	// 2. If any sequence uses OnStart or CollideArea triggers, ensure OnStart() calls RegisterToolhubEvents();
	bool bNeedsHook = false;
	for(size_t i = 0; i < mvSequences.size(); ++i)
	{
		if(mvSequences[i].mTriggerMode != eEventTrigger_Manual)
		{
			bNeedsHook = true;
			break;
		}
	}

	if(bNeedsHook && sDoc.find("RegisterToolhubEvents();") == tString::npos)
	{
		size_t lOnStart = sDoc.find("void OnStart()");
		if(lOnStart != tString::npos)
		{
			size_t lBrace = sDoc.find('{', lOnStart);
			if(lBrace != tString::npos)
			{
				tString sInd(alTabSpaces == 2 ? "  " : "\t");
				sDoc.insert(lBrace + 1, "\n" + sInd + "RegisterToolhubEvents();");
			}
		}
	}

	// 3. Append fresh Event Creator region cleanly at bottom of file
	while(!sDoc.empty() && (sDoc[sDoc.size() - 1] == '\n' || sDoc[sDoc.size() - 1] == '\r'))
		sDoc.erase(sDoc.size() - 1);

	if(!sDoc.empty())
		sDoc += "\n\n";
	sDoc += CompileRegionToHps(alTabSpaces);
	return sDoc;
}

//--------------------------------------------------------------------
// Sync Event Subtitles & Voice Entries into extra_english.lang
//--------------------------------------------------------------------

bool cScriptEventProject::SyncSubtitlesToLangFile(const tWString& asLangPath, int& alOutAddedOrUpdated) const
{
	alOutAddedOrUpdated = 0;
	if(asLangPath.empty()) return false;

	TiXmlDocument doc;
	if(cPlatform::FileExists(asLangPath))
	{
		FILE* fp = cPlatform::OpenFile(asLangPath, _W("rb"));
		if(fp)
		{
			doc.LoadFile(fp);
			fclose(fp);
		}
	}

	TiXmlElement* pRoot = doc.FirstChildElement("LANGUAGE");
	if(pRoot == NULL)
	{
		pRoot = new TiXmlElement("LANGUAGE");
		doc.LinkEndChild(pRoot);
		pRoot->LinkEndChild(new TiXmlElement("RESOURCES"));
	}

	for(size_t s = 0; s < mvSequences.size(); ++s)
	{
		const cScriptEventSequence& seq = mvSequences[s];
		for(size_t c = 0; c < seq.mvClips.size(); ++c)
		{
			const cScriptEventClip& cl = seq.mvClips[c];
			if(cl.mType != eEventClip_Subtitle && cl.mType != eEventClip_VoiceLine)
				continue;
			if(cl.msTextCat.empty() || cl.msTextEntry.empty() || cl.msTextBody.empty())
				continue;

			TiXmlElement* pCat = NULL;
			for(TiXmlElement* pC = pRoot->FirstChildElement("CATEGORY"); pC; pC = pC->NextSiblingElement("CATEGORY"))
			{
				const char* szN = pC->Attribute("Name");
				if(szN && cl.msTextCat == szN) { pCat = pC; break; }
			}
			if(pCat == NULL)
			{
				pCat = new TiXmlElement("CATEGORY");
				pCat->SetAttribute("Name", cl.msTextCat.c_str());
				pRoot->LinkEndChild(pCat);
			}

			TiXmlElement* pEnt = NULL;
			for(TiXmlElement* pE = pCat->FirstChildElement("Entry"); pE; pE = pE->NextSiblingElement("Entry"))
			{
				const char* szN = pE->Attribute("Name");
				if(szN && cl.msTextEntry == szN) { pEnt = pE; break; }
			}
			if(pEnt == NULL)
			{
				pEnt = new TiXmlElement("Entry");
				pEnt->SetAttribute("Name", cl.msTextEntry.c_str());
				pCat->LinkEndChild(pEnt);
			}
			pEnt->Clear();
			pEnt->LinkEndChild(new TiXmlText(cl.msTextBody.c_str()));
			++alOutAddedOrUpdated;
		}
	}

	if(alOutAddedOrUpdated == 0)
		return true;

	FILE* fpOut = cPlatform::OpenFile(asLangPath, _W("wb"));
	if(fpOut == NULL) return false;
	bool bOk = doc.SaveFile(fpOut);
	fclose(fpOut);
	return bOk;
}
