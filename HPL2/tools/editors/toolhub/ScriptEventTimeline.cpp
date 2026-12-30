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
		{ eEventClip_PlayerMotion,    eEventTrack_CameraPlayer, "player_motion", "Player Speed/Crouch",true,  3.5f },
		{ eEventClip_PostFX,          eEventTrack_CameraPlayer, "post_fx",       "Radial Blur / Sepia",true,  3.0f },
		{ eEventClip_MapFog,          eEventTrack_CameraPlayer, "map_fog",       "Map Fog Shift",      true,  4.0f },
		{ eEventClip_LanternControl,  eEventTrack_CameraPlayer, "lantern_ctrl",  "Lantern On/Off/Lock",true,  3.0f },

		// Audio & Music (all resizable with waveform & automation envelope!)
		{ eEventClip_PlaySound,       eEventTrack_AudioMusic,   "play_sound",    "Play 3D Sound",     true,  2.5f },
		{ eEventClip_PlayGuiSound,    eEventTrack_AudioMusic,   "play_gui_snd",  "Play GUI Sound",    true,  2.0f },
		{ eEventClip_PlayMusic,       eEventTrack_AudioMusic,   "play_music",    "Play Music",        true,  6.0f },
		{ eEventClip_VoiceLine,       eEventTrack_AudioMusic,   "voice_line",    "Voice + Subtitle",  true,  3.5f },
		{ eEventClip_AudioSlowMo,     eEventTrack_AudioMusic,   "audio_slowmo",  "Audio Slow-Mo/Muffle",true, 3.5f },

		// Subtitles & Text
		{ eEventClip_Subtitle,        eEventTrack_Subtitles,    "subtitle",      "Subtitle / Text",   true,  3.5f },

		// World & Scares
		{ eEventClip_SetEntityActive, eEventTrack_WorldScares,  "set_active",    "Set Entity Active", false, 0.75f },
		{ eEventClip_DoorSlam,        eEventTrack_WorldScares,  "door_slam",     "Door Slam / Lock",  false, 0.75f },
		{ eEventClip_DoorMotion,      eEventTrack_WorldScares,  "door_motion",   "Door Open / Close", true,  3.5f },
		{ eEventClip_PropImpulse,     eEventTrack_WorldScares,  "prop_impulse",  "Fling Prop Impulse",false, 0.75f },
		{ eEventClip_PropFade,        eEventTrack_WorldScares,  "prop_fade",     "Prop Fade In / Out",true,  2.0f },
		{ eEventClip_PropAnim,        eEventTrack_WorldScares,  "prop_anim",     "Play Prop Animation",true, 2.0f },
		{ eEventClip_PropRotate,      eEventTrack_WorldScares,  "prop_rotate",   "Spin / Rotate Prop",true,  3.0f },
		{ eEventClip_MoveObject,      eEventTrack_WorldScares,  "move_object",   "Move Object / Gate",false, 1.0f },
		{ eEventClip_EnemyPatrol,     eEventTrack_WorldScares,  "enemy_patrol",  "Enemy Patrol Path", false, 1.0f },
		{ eEventClip_EnemyCue,        eEventTrack_WorldScares,  "enemy_cue",     "Enemy TP/Smoke/Hunt",false, 1.0f },
		{ eEventClip_FadeLight,       eEventTrack_WorldScares,  "fade_light",    "Fade Light",        true,  1.5f },
		{ eEventClip_ToggleLamp,      eEventTrack_WorldScares,  "toggle_lamp",   "Toggle Lamp",       false, 0.75f },
		{ eEventClip_Particle,        eEventTrack_WorldScares,  "particle",      "Spawn Particle",    false, 1.0f },
		{ eEventClip_SanityHit,       eEventTrack_WorldScares,  "sanity_hit",    "Sanity Hit",        false, 0.75f },
		{ eEventClip_MapFinale,       eEventTrack_WorldScares,  "map_finale",    "Change Map/Credits",false, 1.0f },
		{ eEventClip_CustomHps,       eEventTrack_WorldScares,  "custom_hps",    "Custom HPS Line",   false, 1.0f },

		// Screen Overlays
		{ eEventClip_OverlayBlackBars,eEventTrack_Overlays,     "ovl_blackbars", "Black Bars [FC/Asp]", true,  4.0f },
		{ eEventClip_OverlayMask,     eEventTrack_Overlays,     "ovl_mask",      "Screen Mask [FC]",     true,  4.0f },
		{ eEventClip_OverlayBlood,    eEventTrack_Overlays,     "ovl_blood",     "Blood / Claws [Van]",  true,  1.8f },
		{ eEventClip_OverlayFlash,    eEventTrack_Overlays,     "ovl_flash",     "Screen Flash [Van]",   true,  1.6f }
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
	, mlLinkGroupId(0)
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

bool cScriptEventClip::HasAutomationCurve() const
{
	return IsAudioClip() ||
		   mType == eEventClip_CameraMove ||
		   mType == eEventClip_LookAt ||
		   mType == eEventClip_CameraRoll ||
		   mType == eEventClip_HeadMove ||
		   mType == eEventClip_FadeFOV ||
		   mType == eEventClip_ScreenShake ||
		   mType == eEventClip_ScreenFade ||
		   mType == eEventClip_FlashbackFX ||
		   mType == eEventClip_PlayerMotion ||
		   mType == eEventClip_PostFX ||
		   mType == eEventClip_MapFog ||
		   mType == eEventClip_AudioSlowMo ||
		   mType == eEventClip_FadeLight ||
		   mType == eEventClip_DoorMotion ||
		   mType == eEventClip_OverlayBlackBars ||
		   mType == eEventClip_OverlayMask ||
		   mType == eEventClip_OverlayFlash;
}

const char* cScriptEventClip::GetAutomationParamLabel() const
{
	if(IsAudioClip()) return "Vol";
	if(mType == eEventClip_CameraMove) return "Pos";
	if(mType == eEventClip_LookAt) return "Look";
	if(mType == eEventClip_FadeFOV) return "Zoom";
	if(mType == eEventClip_CameraRoll) return "Tilt";
	if(mType == eEventClip_HeadMove) return "Head";
	if(mType == eEventClip_ScreenShake) return "Shake";
	if(mType == eEventClip_ScreenFade) return "Fade";
	if(mType == eEventClip_FlashbackFX) return "Sepia";
	if(mType == eEventClip_PlayerMotion) return "Speed";
	if(mType == eEventClip_PostFX) return "FX";
	if(mType == eEventClip_MapFog) return "Fog";
	if(mType == eEventClip_AudioSlowMo) return "Speed";
	if(mType == eEventClip_FadeLight) return "Light";
	if(mType == eEventClip_DoorMotion) return "Open";
	if(mType == eEventClip_OverlayBlackBars) return "Bars";
	if(mType == eEventClip_OverlayMask) return "Alpha";
	if(mType == eEventClip_OverlayFlash) return "Flash";
	return "Amt";
}

void cScriptEventClip::EnsureDefaultEnvelope()
{
	if(!HasAutomationCurve()) return;
	if(mvEnvPoints.size() >= 2) return;

	if(mType == eEventClip_CameraMove || mType == eEventClip_DoorMotion)
	{
		// Smooth cinematic progress curve (0% Closed/Start -> 100% Open/End)
		mvEnvPoints.clear();
		if(mbFlag1)
		{
			mvEnvPoints.push_back(cAudioEnvPoint(0.00f, 0.00f));
			mvEnvPoints.push_back(cAudioEnvPoint(0.25f, 0.16f));
			mvEnvPoints.push_back(cAudioEnvPoint(0.75f, 0.84f));
			mvEnvPoints.push_back(cAudioEnvPoint(1.00f, 1.00f));
		}
		else
		{
			mvEnvPoints.push_back(cAudioEnvPoint(0.00f, 0.00f));
			mvEnvPoints.push_back(cAudioEnvPoint(1.00f, 1.00f));
		}
		return;
	}

	if(!IsAudioClip())
	{
		// Camera FX / Fade / Flashback / Overlay / Light automation curve (0%..100% strength over clip duration)
		mvEnvPoints.clear();
		if(mType == eEventClip_FadeLight)
		{
			mvEnvPoints.push_back(cAudioEnvPoint(0.00f, 0.00f));
			mvEnvPoints.push_back(cAudioEnvPoint(1.00f, 1.00f));
		}
		else if(mType == eEventClip_LookAt)
		{
			mvEnvPoints.push_back(cAudioEnvPoint(0.00f, 0.00f));
			mvEnvPoints.push_back(cAudioEnvPoint(0.28f, 1.00f));
			mvEnvPoints.push_back(cAudioEnvPoint(0.85f, 1.00f));
			mvEnvPoints.push_back(cAudioEnvPoint(1.00f, 1.00f));
		}
		else if(mType == eEventClip_ScreenFade)
		{
			mvEnvPoints.push_back(cAudioEnvPoint(0.00f, 0.00f));
			mvEnvPoints.push_back(cAudioEnvPoint(0.25f, 1.00f));
			mvEnvPoints.push_back(cAudioEnvPoint(0.75f, 1.00f));
			mvEnvPoints.push_back(cAudioEnvPoint(1.00f, mbFlag1 ? 0.00f : 1.00f));
		}
		else if(mType == eEventClip_FlashbackFX)
		{
			mvEnvPoints.push_back(cAudioEnvPoint(0.00f, 0.00f));
			mvEnvPoints.push_back(cAudioEnvPoint(0.15f, 1.00f));
			mvEnvPoints.push_back(cAudioEnvPoint(0.85f, 1.00f));
			mvEnvPoints.push_back(cAudioEnvPoint(1.00f, 0.00f));
		}
		else if(mType == eEventClip_OverlayFlash)
		{
			float fIn = cMath::Max(0.02f, mfVal1);
			float fHold = cMath::Max(0.02f, mfVal2);
			float fOut = cMath::Max(0.05f, mfVal3);
			float fTot = cMath::Max(0.1f, fIn + fHold + fOut);
			float t1 = cMath::Clamp(fIn / fTot, 0.05f, 0.45f);
			float t2 = cMath::Clamp((fIn + fHold) / fTot, t1 + 0.05f, 0.90f);
			mvEnvPoints.push_back(cAudioEnvPoint(0.00f, 0.00f));
			mvEnvPoints.push_back(cAudioEnvPoint(t1,    1.00f));
			mvEnvPoints.push_back(cAudioEnvPoint(t2,    1.00f));
			mvEnvPoints.push_back(cAudioEnvPoint(1.00f, 0.00f));
		}
		else if(mType == eEventClip_OverlayBlackBars)
		{
			float fDur = cMath::Max(0.25f, mfDuration);
			float t1 = cMath::Clamp(mfVal2 / fDur, 0.08f, 0.40f);
			float t2 = cMath::Clamp(1.0f - (mfVal3 / fDur), t1 + 0.10f, 0.92f);
			mvEnvPoints.push_back(cAudioEnvPoint(0.00f, 0.00f));
			mvEnvPoints.push_back(cAudioEnvPoint(t1,    1.00f));
			mvEnvPoints.push_back(cAudioEnvPoint(t2,    1.00f));
			mvEnvPoints.push_back(cAudioEnvPoint(1.00f, 0.00f));
		}
		else if(mType == eEventClip_OverlayMask)
		{
			float fDur = cMath::Max(0.25f, mfDuration);
			float t1 = cMath::Clamp(mfVal2 / fDur, 0.08f, 0.40f);
			float t2 = cMath::Clamp(1.0f - (mfVal3 / fDur), t1 + 0.10f, 0.92f);
			mvEnvPoints.push_back(cAudioEnvPoint(0.00f, 0.00f));
			mvEnvPoints.push_back(cAudioEnvPoint(t1,    1.00f));
			mvEnvPoints.push_back(cAudioEnvPoint(t2,    1.00f));
			mvEnvPoints.push_back(cAudioEnvPoint(1.00f, mbFlag2 ? 0.00f : 1.00f));
		}
		else if(mType == eEventClip_PlayerMotion || mType == eEventClip_MapFog)
		{
			mvEnvPoints.push_back(cAudioEnvPoint(0.00f, 0.00f));
			mvEnvPoints.push_back(cAudioEnvPoint(0.18f, 1.00f));
			mvEnvPoints.push_back(cAudioEnvPoint(0.82f, 1.00f));
			mvEnvPoints.push_back(cAudioEnvPoint(1.00f, mbFlag2 ? 0.00f : 1.00f));
		}
		else
		{
			mvEnvPoints.push_back(cAudioEnvPoint(0.00f, 0.00f));
			mvEnvPoints.push_back(cAudioEnvPoint(0.18f, 1.00f));
			mvEnvPoints.push_back(cAudioEnvPoint(0.82f, 1.00f));
			mvEnvPoints.push_back(cAudioEnvPoint(1.00f, mbFlag1 ? 0.00f : 1.00f));
		}
		return;
	}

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
		fVol = 0.75f;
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

bool cScriptEventClip::UsesSmoothEnvelope() const
{
	if(IsAudioClip()) return false;
	if(mType == eEventClip_CameraMove || mType == eEventClip_DoorMotion)
		return mbFlag1;
	return true;
}

float cScriptEventClip::EvaluateEnvelope(float afNormTime, bool abSmoothSegments) const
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
			if(abSmoothSegments) k = k * k * (3.0f - 2.0f * k);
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

	// Scan backwards past flat trailing plateau points (e.g., after extending a clip!) to find the true fade-out ramp
	afOutFadeOutSec = 0.0f;
	size_t n = mvEnvPoints.size();
	size_t lEndIdx = n - 1;
	while(lEndIdx >= 2 && cMath::Abs(mvEnvPoints[lEndIdx].mfValue - mvEnvPoints[lEndIdx - 1].mfValue) < 0.005f)
		--lEndIdx;
	if(lEndIdx >= 1 && mvEnvPoints[lEndIdx].mfValue + 0.05f < mvEnvPoints[lEndIdx - 1].mfValue)
		afOutFadeOutSec = cMath::Max(0.0f, (mvEnvPoints[lEndIdx].mfNormTime - mvEnvPoints[lEndIdx - 1].mfNormTime) * fDur);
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
	, mlNextMarkerId(1)
	, mlNextLinkGroupId(1)
	, mbLoopRegionEnabled(false)
	, mfLoopInTime(0.0f)
	, mfLoopOutTime(4.0f)
{
}

cEventCueMarker* cScriptEventSequence::FindMarker(int alMarkerId)
{
	for(size_t i = 0; i < mvMarkers.size(); ++i)
		if(mvMarkers[i].mlId == alMarkerId) return &mvMarkers[i];
	return NULL;
}

cEventCueMarker* cScriptEventSequence::AddMarker(float afTime, const tString& asLabel)
{
	static const cColor kMarkerPalette[5] = {
		cColor(0.98f, 0.76f, 0.22f, 1.0f), // Gold
		cColor(0.24f, 0.86f, 0.96f, 1.0f), // Cyan
		cColor(0.94f, 0.38f, 0.44f, 1.0f), // Coral
		cColor(0.32f, 0.88f, 0.54f, 1.0f), // Emerald
		cColor(0.82f, 0.48f, 0.96f, 1.0f)  // Violet
	};
	cEventCueMarker m;
	m.mlId = mlNextMarkerId++;
	m.mfTime = cMath::Max(0.0f, afTime);
	m.msLabel = asLabel.empty() ? ("Cue " + cString::ToString(m.mlId)) : asLabel;
	m.mColor = kMarkerPalette[(m.mlId - 1) % 5];
	mvMarkers.push_back(m);
	return &mvMarkers.back();
}

bool cScriptEventSequence::RemoveMarker(int alMarkerId)
{
	for(size_t i = 0; i < mvMarkers.size(); ++i)
	{
		if(mvMarkers[i].mlId == alMarkerId)
		{
			mvMarkers.erase(mvMarkers.begin() + i);
			return true;
		}
	}
	return false;
}

void cScriptEventSequence::CollectLinkedClipIds(const std::set<int>& asetSeedIds, std::set<int>& asetOut) const
{
	asetOut = asetSeedIds;
	std::set<int> setGroups;
	for(std::set<int>::const_iterator it = asetSeedIds.begin(); it != asetSeedIds.end(); ++it)
	{
		const cScriptEventClip* pC = FindClip(*it);
		if(pC && pC->mlLinkGroupId > 0)
			setGroups.insert(pC->mlLinkGroupId);
	}
	if(setGroups.empty()) return;
	for(size_t i = 0; i < mvClips.size(); ++i)
	{
		if(mvClips[i].mlLinkGroupId > 0 && setGroups.count(mvClips[i].mlLinkGroupId) > 0)
			asetOut.insert(mvClips[i].mlId);
	}
}

int cScriptEventSequence::ToggleLinkClips(const std::set<int>& asetClipIds)
{
	if(asetClipIds.size() < 2)
	{
		// Single linked clip selected -> unlink it
		if(asetClipIds.size() == 1)
		{
			cScriptEventClip* pC = FindClip(*asetClipIds.begin());
			if(pC && pC->mlLinkGroupId > 0) { pC->mlLinkGroupId = 0; return 0; }
		}
		return -1;
	}

	// If all selected clips already share one non-zero link group -> unlink all!
	int lCommonGroup = -1;
	bool bAllSameGroup = true;
	for(std::set<int>::const_iterator it = asetClipIds.begin(); it != asetClipIds.end(); ++it)
	{
		cScriptEventClip* pC = FindClip(*it);
		if(!pC) continue;
		if(pC->mlLinkGroupId <= 0) { bAllSameGroup = false; break; }
		if(lCommonGroup < 0) lCommonGroup = pC->mlLinkGroupId;
		else if(pC->mlLinkGroupId != lCommonGroup) { bAllSameGroup = false; break; }
	}

	if(bAllSameGroup && lCommonGroup > 0)
	{
		for(std::set<int>::const_iterator it = asetClipIds.begin(); it != asetClipIds.end(); ++it)
			if(cScriptEventClip* pC = FindClip(*it)) pC->mlLinkGroupId = 0;
		return 0;
	}

	int lNewGroup = mlNextLinkGroupId++;
	for(std::set<int>::const_iterator it = asetClipIds.begin(); it != asetClipIds.end(); ++it)
		if(cScriptEventClip* pC = FindClip(*it)) pC->mlLinkGroupId = lNewGroup;
	return lNewGroup;
}

bool cScriptEventSequence::IsLaneLeader(int alLane) const
{
	if(alLane < 0 || alLane >= kEventTimelineLaneCount) return false;
	for(int i = 0; i < kEventTimelineLaneCount; ++i)
		if(i != alLane && mvTracks[i].mlParentLane == alLane)
			return true;
	return false;
}

int cScriptEventSequence::GetLaneSubtrackCount(int alLane) const
{
	if(alLane < 0 || alLane >= kEventTimelineLaneCount) return 0;
	int lCnt = 0;
	for(int i = 0; i < kEventTimelineLaneCount; ++i)
		if(i != alLane && mvTracks[i].mlParentLane == alLane)
			++lCnt;
	return lCnt;
}

bool cScriptEventSequence::IsLaneHiddenByCollapse(int alLane) const
{
	if(alLane < 0 || alLane >= kEventTimelineLaneCount) return false;
	int lPar = mvTracks[alLane].mlParentLane;
	if(lPar < 0 || lPar >= kEventTimelineLaneCount || lPar == alLane) return false;
	return mvTracks[lPar].mbCollapsed;
}

bool cScriptEventSequence::IsLaneEffectivelyMuted(int alLane, const std::set<int>& asetMuted) const
{
	if(alLane < 0 || alLane >= kEventTimelineLaneCount) return false;
	if(asetMuted.count(alLane) > 0) return true;
	int lPar = mvTracks[alLane].mlParentLane;
	if(lPar >= 0 && lPar < kEventTimelineLaneCount && lPar != alLane && asetMuted.count(lPar) > 0)
		return true;
	return false;
}

int cScriptEventSequence::GroupLanes(const std::set<int>& asetLanes)
{
	if(asetLanes.size() < 2) return -1;
	int lLeader = -1;
	for(std::set<int>::const_iterator it = asetLanes.begin(); it != asetLanes.end(); ++it)
	{
		if(*it >= 0 && *it < kEventTimelineLaneCount)
		{
			lLeader = *it;
			break;
		}
	}
	if(lLeader < 0) return -1;

	// Leader becomes top-level expanded group header
	mvTracks[lLeader].mlParentLane = -1;
	mvTracks[lLeader].mbCollapsed = false;

	// If leader has no custom color yet, assign a crisp distinct group color so the group stands out!
	if(!mvTracks[lLeader].mbHasColor)
	{
		static const cColor kGroupPalette[6] = {
			cColor(0.24f, 0.72f, 0.96f, 1.0f), // Cyan
			cColor(0.95f, 0.66f, 0.22f, 1.0f), // Amber
			cColor(0.32f, 0.84f, 0.56f, 1.0f), // Emerald
			cColor(0.86f, 0.44f, 0.92f, 1.0f), // Violet
			cColor(0.94f, 0.42f, 0.46f, 1.0f), // Coral
			cColor(0.94f, 0.84f, 0.30f, 1.0f)  // Gold
		};
		mvTracks[lLeader].mbHasColor = true;
		mvTracks[lLeader].mColor = kGroupPalette[lLeader % 6];
	}

	// All other selected tracks become sub-tracks under the leader!
	for(std::set<int>::const_iterator it = asetLanes.begin(); it != asetLanes.end(); ++it)
	{
		int l = *it;
		if(l < 0 || l >= kEventTimelineLaneCount || l == lLeader) continue;
		// If this track used to lead another group, detach its old children first to prevent 2-level cycles
		for(int k = 0; k < kEventTimelineLaneCount; ++k)
			if(mvTracks[k].mlParentLane == l)
				mvTracks[k].mlParentLane = -1;
		mvTracks[l].mlParentLane = lLeader;
		mvTracks[l].mbCollapsed = false;
	}
	return lLeader;
}

void cScriptEventSequence::UngroupLanes(const std::set<int>& asetLanes)
{
	for(std::set<int>::const_iterator it = asetLanes.begin(); it != asetLanes.end(); ++it)
	{
		int l = *it;
		if(l < 0 || l >= kEventTimelineLaneCount) continue;
		// Detach from parent if sub-track
		mvTracks[l].mlParentLane = -1;
		mvTracks[l].mbCollapsed = false;
		// Also release any sub-tracks if this lane was a leader
		for(int k = 0; k < kEventTimelineLaneCount; ++k)
			if(mvTracks[k].mlParentLane == l)
				mvTracks[k].mlParentLane = -1;
	}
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
	auto IsTrackEffectivelyLocked = [this](int l) -> bool
	{
		if(l < 0 || l >= kEventTimelineLaneCount) return true;
		if(mvTracks[l].mbLocked) return true;
		int par = mvTracks[l].mlParentLane;
		return (par >= 0 && par < kEventTimelineLaneCount && par != l && mvTracks[par].mbLocked);
	};

	int lPref = cMath::Clamp(alPreferredLane, 0, kEventTimelineLaneCount - 1);
	if(!IsTrackEffectivelyLocked(lPref) && !HasOverlap(lPref, afStart, afDur, alIgnoreClipId))
		return lPref;

	for(int delta = 1; delta < kEventTimelineLaneCount; ++delta)
	{
		if(lPref + delta < kEventTimelineLaneCount && !IsTrackEffectivelyLocked(lPref + delta) && !HasOverlap(lPref + delta, afStart, afDur, alIgnoreClipId))
			return lPref + delta;
		if(lPref - delta >= 0 && !IsTrackEffectivelyLocked(lPref - delta) && !HasOverlap(lPref - delta, afStart, afDur, alIgnoreClipId))
			return lPref - delta;
	}
	// Fallback if every non-overlapping lane is locked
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
	auto IsTrackEffectivelyLocked = [this](int l) -> bool
	{
		if(l < 0 || l >= kEventTimelineLaneCount) return true;
		if(mvTracks[l].mbLocked) return true;
		int par = mvTracks[l].mlParentLane;
		return (par >= 0 && par < kEventTimelineLaneCount && par != l && mvTracks[par].mbLocked);
	};

	for(size_t i = 0; i < mvClips.size(); ++i)
	{
		cScriptEventClip& cl = mvClips[i];
		cl.mlLane = cMath::Clamp(cl.mlLane, 0, kEventTimelineLaneCount - 1);
		if(IsTrackEffectivelyLocked(cl.mlLane)) continue;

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

		// Move to nearest earlier-free unlocked lane
		for(int pass = 0; pass < 2; ++pass)
		{
			bool bMoved = false;
			for(int lane = 0; lane < kEventTimelineLaneCount; ++lane)
			{
				if(pass == 0 && IsTrackEffectivelyLocked(lane)) continue;
				bool bLaneBusy = false;
				for(size_t j = 0; j < i; ++j)
				{
					const cScriptEventClip& ex = mvClips[j];
					if(ex.mlLane != lane) continue;
					float fB0 = ex.mfStartTime;
					float fB1 = fB0 + GetCollisionDuration(ex);
					if(fA0 < fB1 - 0.005f && fA1 > fB0 + 0.005f) { bLaneBusy = true; break; }
				}
				if(!bLaneBusy) { cl.mlLane = lane; bMoved = true; break; }
			}
			if(bMoved) break;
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
	case eEventTrack_Overlays:     return "Screen Overlays";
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
	case eEventTrack_Overlays:     return cColor(0.92f, 0.30f, 0.62f, 1.0f); // Cinema Magenta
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
	case eEventClip_PlayerMotion:
		aClip.mfVal1 = 0.45f;  // Walk Speed Mul
		aClip.mfVal2 = 0.50f;  // Run Speed Mul
		aClip.mbFlag1 = false; // Force Crouching
		aClip.mbFlag2 = true;  // Auto-revert to 1.0 & stand at end
		break;
	case eEventClip_PostFX:
		aClip.mfVal1 = 0.75f;  // Sepia Color (0..1)
		aClip.mfVal2 = 0.08f;  // Radial Blur (0..0.3)
		aClip.mfVal3 = 0.60f;  // Image Trail (0..2)
		aClip.mbFlag1 = true;  // Auto-clear FX at clip end
		break;
	case eEventClip_MapFog:
		aClip.mColor  = cColor(0.24f, 0.05f, 0.06f, 1.0f);
		aClip.mfVal1  = 1.5f;  // Fog Start Dist
		aClip.mfVal2  = 16.0f; // Fog End Dist
		aClip.mfVal3  = 1.0f;  // Falloff Exp
		aClip.mbFlag1 = true;  // Enable Fog
		aClip.mbFlag2 = true;  // Auto-disable fog at clip end
		break;
	case eEventClip_LanternControl:
		aClip.mbFlag1 = false; // Lantern On/Off (false = snuff out!)
		aClip.mbFlag2 = true;  // Lock lantern disabled during clip
		break;
	case eEventClip_AudioSlowMo:
		aClip.mfVal1  = 0.55f; // Target Global Sound Speed (0.2..2.0)
		aClip.mfVal2  = 0.45f; // Target Global Sound Volume (0..1)
		aClip.mfVal3  = 1.0f;  // Fade Time (sec)
		aClip.mbFlag1 = true;  // Auto-restore speed/volume to 1.0 at clip end
		break;
	case eEventClip_PlaySound:
		aClip.msFile = "scare_slam_door.snt";
		aClip.msTarget = "Player";
		aClip.mfVal1 = 0.0f;   // FadeTime
		aClip.mbFlag2 = true;  // Stop at clip end
		break;
	case eEventClip_PlayGuiSound:
		aClip.msFile = "react_scare.snt";
		aClip.mfVal1 = 0.55f;  // Volume (comfortable default; adjust up to 1.0 if desired)
		break;
	case eEventClip_PlayMusic:
		aClip.msFile = "04_amb.ogg";
		aClip.mfVal1 = 0.65f;  // Volume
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
	case eEventClip_DoorMotion:
		aClip.msTarget = "mansion_door_1";
		aClip.mfVal1 = 85.0f;  // Max Open Angle (deg, for Live 3D preview)
		aClip.mfVal2 = 380.0f; // Push Force Strength (in-game physics)
		aClip.mfVal3 = 1.0f;   // Swing Direction (+1 or -1)
		aClip.mbFlag1 = true;  // Smooth Ease In/Out curve
		aClip.mbFlag2 = true;  // Auto-latch closed if curve ends at 0%
		break;
	case eEventClip_PropImpulse:
		aClip.msTarget = "chair_nice01_1";
		aClip.mfVal1 = 0.0f;   // Impulse X
		aClip.mfVal2 = 3.5f;   // Impulse Y (upward kick)
		aClip.mfVal3 = 8.0f;   // Impulse Z
		break;
	case eEventClip_PropFade:
		aClip.msTarget = "chair_nice01_1";
		aClip.mbFlag1  = true;  // Fade In (true) / Fade Out (false)
		aClip.mbFlag2  = false; // Reverse fade at clip end
		break;
	case eEventClip_PropAnim:
		aClip.msTarget = "prop_1";
		aClip.msFile   = "Idle";
		aClip.mfVal1   = 0.25f; // Blend Fade Time
		aClip.mbFlag1  = false; // Loop
		break;
	case eEventClip_PropRotate:
		aClip.msTarget    = "gear_1";
		aClip.msTextEntry = "Y";    // Axis: X | Y | Z
		aClip.mfVal1      = 2.0f;   // Acceleration
		aClip.mfVal2      = 3.5f;   // Goal Speed
		aClip.mbFlag1     = true;   // Auto StopPropMovement at clip end
		break;
	case eEventClip_MoveObject:
		aClip.msTarget = "safety_normal_vert_1";
		aClip.mfVal1 = 1.0f;   // Target State (0=Closed, 1=Open)
		break;
	case eEventClip_EnemyPatrol:
		aClip.msTarget = "servant_grunt_1";
		aClip.msFile = "PathNodeArea_1,PathNodeArea_2,PathNodeArea_3";
		aClip.mfVal1 = 0.0f;   // Wait sec per node
		aClip.mbFlag1 = true;  // Clear existing patrol nodes first
		aClip.mbFlag2 = false; // ShowEnemyPlayerPosition
		break;
	case eEventClip_EnemyCue:
		aClip.msTarget    = "servant_grunt_1";
		aClip.msTextEntry = "TeleportToNode";
		aClip.msFile      = "PathNodeArea_1";
		aClip.mbFlag1     = true;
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
	case eEventClip_MapFinale:
		aClip.msTextEntry = "ChangeMap";
		aClip.msFile      = "next_level.map";
		aClip.msTarget    = "PlayerStartArea_1";
		aClip.msTextCat   = "Ending";
		aClip.msTextBody  = "MainCredits";
		aClip.mbFlag1     = false;
		break;
	case eEventClip_CustomHps:
		aClip.msFile = "AddDebugMessage(\"Event cue fired!\", false);";
		break;
	case eEventClip_OverlayBlackBars:
		aClip.mfVal1 = 14.0f; // Bar height % (each top & bottom)
		aClip.mfVal2 = 0.55f; // Slide/Fade In sec
		aClip.mfVal3 = 0.55f; // Slide/Fade Out sec
		aClip.mbFlag1 = true; // Hide Crosshair during cutscene
		aClip.mbFlag2 = true; // Vanilla Aspect Ratio fallback (1.18x)
		aClip.mColor = cColor(0.0f, 0.0f, 0.0f, 1.0f);
		break;
	case eEventClip_OverlayMask:
		aClip.msTextEntry = "DarkVignette"; // DarkVignette | Keyhole | GasMask | Binoculars | CustomImage
		aClip.msFile = "";                  // Custom .png/.tga path when CustomImage
		aClip.mfVal1 = 0.95f;               // Opacity (0..1)
		aClip.mfVal2 = 0.45f;               // Fade In sec
		aClip.mfVal3 = 0.45f;               // Fade Out sec
		aClip.mbFlag1 = false;              // Vanilla RadialBlur boost
		aClip.mbFlag2 = true;               // Auto-stop at clip end
		aClip.mColor = cColor(1.0f, 1.0f, 1.0f, 1.0f);
		break;
	case eEventClip_OverlayBlood:
		aClip.msTextEntry = "BloodSplat";   // BloodSplat | Claws | Slash
		aClip.mfVal1 = 0.0f;                // Damage (0 = pure visual overlay!)
		aClip.mfVal2 = 0.85f;               // Preview intensity
		aClip.mbFlag1 = false;              // Spin Player Head
		aClip.mbFlag2 = false;              // Lethal
		aClip.mColor = cColor(0.75f, 0.04f, 0.05f, 1.0f);
		break;
	case eEventClip_OverlayFlash:
		aClip.mfVal1 = 0.15f;               // Fade In sec
		aClip.mfVal2 = 0.35f;               // Hold Peak sec
		aClip.mfVal3 = 1.10f;               // Fade Out sec
		aClip.mbFlag1 = false;              // Emotion Flash (.lang text + sound)
		aClip.msTextCat = "Messages";
		aClip.msTextEntry = "MemoryFlash_01";
		aClip.msFile = "scare_tingeling.snt";
		aClip.mColor = cColor(1.0f, 1.0f, 1.0f, 1.0f);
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
	copy.mlLinkGroupId = 0;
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

		if(aClip.mvEnvPoints.size() >= 2)
		{
			size_t nPts = aClip.mvEnvPoints.size();
			avStartLines.push_back("SetLocalVarInt(\"_th_ccnt\", " + cString::ToString((int)nPts) + ");");
			for(size_t p = 0; p < nPts; ++p)
			{
				tString sIdx = cString::ToString((int)p);
				avStartLines.push_back(
					"SetLocalVarFloat(\"_th_ct" + sIdx + "\", " + FormatFloatCode(aClip.mvEnvPoints[p].mfNormTime) + "); " +
					"SetLocalVarFloat(\"_th_cv" + sIdx + "\", " + FormatFloatCode(aClip.mvEnvPoints[p].mfValue) + ");");
			}
		}
		else
		{
			avStartLines.push_back("SetLocalVarInt(\"_th_ccnt\", 0);");
		}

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

	case eEventClip_PlayerMotion:
		avStartLines.push_back("SetPlayerMoveSpeedMul(" + FormatFloatCode(aClip.mfVal1) + ");");
		avStartLines.push_back("SetPlayerRunSpeedMul(" + FormatFloatCode(aClip.mfVal2) + ");");
		if(aClip.mbFlag1)
			avStartLines.push_back("SetPlayerCrouching(true);");
		if(aClip.mbFlag2)
		{
			avEndLines.push_back("SetPlayerMoveSpeedMul(1.00f);");
			avEndLines.push_back("SetPlayerRunSpeedMul(1.00f);");
			if(aClip.mbFlag1)
				avEndLines.push_back("SetPlayerCrouching(false);");
		}
		break;

	case eEventClip_PostFX:
		if(aClip.mfVal1 > 0.001f)
			avStartLines.push_back("FadeSepiaColorTo(" + FormatFloatCode(aClip.mfVal1) + ", 0.80f);");
		if(aClip.mfVal2 > 0.001f)
			avStartLines.push_back("FadeRadialBlurTo(" + FormatFloatCode(aClip.mfVal2) + ", 0.50f);");
		if(aClip.mfVal3 > 0.001f)
			avStartLines.push_back("FadeImageTrailTo(" + FormatFloatCode(aClip.mfVal3) + ", 1.00f);");
		if(aClip.mbFlag1)
		{
			if(aClip.mfVal1 > 0.001f) avEndLines.push_back("FadeSepiaColorTo(0.00f, 0.80f);");
			if(aClip.mfVal2 > 0.001f) avEndLines.push_back("FadeRadialBlurTo(0.00f, 0.50f);");
			if(aClip.mfVal3 > 0.001f) avEndLines.push_back("FadeImageTrailTo(0.00f, 1.00f);");
		}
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

	case eEventClip_DoorMotion:
	{
		tString sId = "_th_door_" + asSeqFn + "_" + cString::ToString(aClip.mlId);
		tString sDoor = EscapeHpsStr(aClip.msTarget);
		float fDur = cMath::Max(0.15f, aClip.mfDuration);
		float fForce = cMath::Max(20.0f, aClip.mfVal2);
		float fDir = (aClip.mfVal3 < 0.0f) ? -1.0f : 1.0f;
		if(aClip.mvEnvPoints.size() >= 2)
		{
			avStartLines.push_back("SetLocalVarInt(\"" + sId + "_cnt\", " + cString::ToString((int)aClip.mvEnvPoints.size()) + ");");
			for(size_t pi = 0; pi < aClip.mvEnvPoints.size(); ++pi)
			{
				avStartLines.push_back("SetLocalVarFloat(\"" + sId + "_t" + cString::ToString((int)pi) + "\", " +
					FormatFloatCode(aClip.mvEnvPoints[pi].mfNormTime) + "); SetLocalVarFloat(\"" + sId + "_v" +
					cString::ToString((int)pi) + "\", " + FormatFloatCode(aClip.mvEnvPoints[pi].mfValue) + ");");
			}
		}
		else
		{
			avStartLines.push_back("SetLocalVarInt(\"" + sId + "_cnt\", 0);");
		}
		avStartLines.push_back("_ToolhubDoorStart(\"" + sId + "\", \"" + sDoor + "\", " +
			FormatFloatCode(fDur) + ", " + FormatFloatCode(fForce) + ", " +
			FormatFloatCode(fDir) + ", " + (aClip.mbFlag1 ? "1" : "0") + ", " + (aClip.mbFlag2 ? "1" : "0") + ");");
		break;
	}

	case eEventClip_PropImpulse:
		avStartLines.push_back("AddPropImpulse(\"" + EscapeHpsStr(aClip.msTarget) + "\", " +
			FormatFloatCode(aClip.mfVal1) + ", " + FormatFloatCode(aClip.mfVal2) + ", " +
			FormatFloatCode(aClip.mfVal3) + ", \"world\");");
		break;

	case eEventClip_MapFog:
		avStartLines.push_back("SetFogActive(" + tString(aClip.mbFlag1 ? "true" : "false") + ");");
		avStartLines.push_back("SetFogColor(" +
			FormatFloatCode(aClip.mColor.r) + ", " + FormatFloatCode(aClip.mColor.g) + ", " +
			FormatFloatCode(aClip.mColor.b) + ", " + FormatFloatCode(aClip.mColor.a) + ");");
		avStartLines.push_back("SetFogProperties(" +
			FormatFloatCode(aClip.mfVal1) + ", " + FormatFloatCode(cMath::Max(aClip.mfVal1 + 0.5f, aClip.mfVal2)) + ", " +
			FormatFloatCode(cMath::Max(0.1f, aClip.mfVal3)) + ", true);");
		if(aClip.mbFlag2)
			avEndLines.push_back("SetFogActive(false);");
		break;

	case eEventClip_LanternControl:
		avStartLines.push_back("SetLanternActive(" + tString(aClip.mbFlag1 ? "true" : "false") + ", true);");
		if(aClip.mbFlag2)
		{
			avStartLines.push_back("SetLanternDisabled(true);");
			avEndLines.push_back("SetLanternDisabled(false);");
		}
		break;

	case eEventClip_AudioSlowMo:
	{
		float fFade = cMath::Max(0.05f, aClip.mfVal3);
		avStartLines.push_back("FadeGlobalSoundSpeed(" + FormatFloatCode(cMath::Clamp(aClip.mfVal1, 0.1f, 3.0f)) + ", " + FormatFloatCode(fFade) + ");");
		avStartLines.push_back("FadeGlobalSoundVolume(" + FormatFloatCode(cMath::Clamp(aClip.mfVal2, 0.0f, 1.5f)) + ", " + FormatFloatCode(fFade) + ");");
		if(aClip.mbFlag1)
		{
			avEndLines.push_back("FadeGlobalSoundSpeed(1.00f, " + FormatFloatCode(fFade) + ");");
			avEndLines.push_back("FadeGlobalSoundVolume(1.00f, " + FormatFloatCode(fFade) + ");");
		}
		break;
	}

	case eEventClip_PropFade:
	{
		float fDur = cMath::Max(0.05f, aClip.mfDuration);
		avStartLines.push_back("SetPropActiveAndFade(\"" + EscapeHpsStr(aClip.msTarget) + "\", " +
			(aClip.mbFlag1 ? "true" : "false") + ", " + FormatFloatCode(fDur) + ");");
		if(aClip.mbFlag2)
		{
			avEndLines.push_back("SetPropActiveAndFade(\"" + EscapeHpsStr(aClip.msTarget) + "\", " +
				(aClip.mbFlag1 ? "false" : "true") + ", " + FormatFloatCode(fDur) + ");");
		}
		break;
	}

	case eEventClip_PropAnim:
		avStartLines.push_back("PlayPropAnimation(\"" + EscapeHpsStr(aClip.msTarget) + "\", \"" +
			EscapeHpsStr(aClip.msFile) + "\", " + FormatFloatCode(cMath::Max(0.0f, aClip.mfVal1)) + ", " +
			(aClip.mbFlag1 ? "true" : "false") + ", \"\");");
		break;

	case eEventClip_PropRotate:
	{
		float ax = (aClip.msTextEntry == "X") ? 1.0f : 0.0f;
		float ay = (aClip.msTextEntry == "X" || aClip.msTextEntry == "Z") ? 0.0f : 1.0f;
		float az = (aClip.msTextEntry == "Z") ? 1.0f : 0.0f;
		avStartLines.push_back("RotatePropToSpeed(\"" + EscapeHpsStr(aClip.msTarget) + "\", " +
			FormatFloatCode(aClip.mfVal1) + ", " + FormatFloatCode(aClip.mfVal2) + ", " +
			FormatFloatCode(ax) + ", " + FormatFloatCode(ay) + ", " + FormatFloatCode(az) + ", false, \"\");");
		if(aClip.mbFlag1)
			avEndLines.push_back("StopPropMovement(\"" + EscapeHpsStr(aClip.msTarget) + "\");");
		break;
	}

	case eEventClip_EnemyCue:
	{
		tString sEnemy = EscapeHpsStr(aClip.msTarget);
		tString sMode  = aClip.msTextEntry.empty() ? "TeleportToNode" : aClip.msTextEntry;
		if(sMode == "FadeToSmoke")
			avStartLines.push_back("FadeEnemyToSmoke(\"" + sEnemy + "\", " + (aClip.mbFlag1 ? "true" : "false") + ");");
		else if(sMode == "HuntPlayer")
		{
			avStartLines.push_back("SetEntityActive(\"" + sEnemy + "\", true);");
			avStartLines.push_back("ShowEnemyPlayerPosition(\"" + sEnemy + "\");");
		}
		else if(sMode == "AlertInvestigate")
		{
			avStartLines.push_back("SetEntityActive(\"" + sEnemy + "\", true);");
			avStartLines.push_back("AlertEnemyOfPlayerPresence(\"" + sEnemy + "\");");
		}
		else if(sMode == "DisableTriggers")
			avStartLines.push_back("SetEnemyDisableTriggers(\"" + sEnemy + "\", " + (aClip.mbFlag1 ? "true" : "false") + ");");
		else
		{
			if(aClip.mbFlag1) avStartLines.push_back("SetEntityActive(\"" + sEnemy + "\", true);");
			avStartLines.push_back("TeleportEnemyToNode(\"" + sEnemy + "\", \"" + EscapeHpsStr(aClip.msFile) + "\", true);");
		}
		break;
	}

	case eEventClip_MapFinale:
	{
		tString sMode = aClip.msTextEntry.empty() ? "ChangeMap" : aClip.msTextEntry;
		if(sMode == "AutoSave")
			avStartLines.push_back("AutoSave();");
		else if(sMode == "StartCredits")
		{
			avStartLines.push_back("StartCredits(\"" + EscapeHpsStr(aClip.msFile) + "\", " +
				(aClip.mbFlag1 ? "true" : "false") + ", \"" + EscapeHpsStr(aClip.msTextCat) + "\", \"" +
				EscapeHpsStr(aClip.msTextBody) + "\", 0);");
		}
		else
		{
			avStartLines.push_back("ChangeMap(\"" + EscapeHpsStr(aClip.msFile) + "\", \"" +
				EscapeHpsStr(aClip.msTarget) + "\", \"\", \"\");");
		}
		break;
	}

	case eEventClip_MoveObject:
		avStartLines.push_back("SetMoveObjectState(\"" + EscapeHpsStr(aClip.msTarget) + "\", " +
			FormatFloatCode(aClip.mfVal1) + ");");
		break;

	case eEventClip_EnemyPatrol:
	{
		tString sEnemy = EscapeHpsStr(aClip.msTarget);
		avStartLines.push_back("SetEntityActive(\"" + sEnemy + "\", true);");
		if(aClip.mbFlag1)
			avStartLines.push_back("ClearEnemyPatrolNodes(\"" + sEnemy + "\");");
		// Split comma-separated PathNode names
		size_t pos = 0;
		while(pos < aClip.msFile.size())
		{
			size_t comma = aClip.msFile.find(',', pos);
			tString sTok = (comma == tString::npos) ? aClip.msFile.substr(pos) : aClip.msFile.substr(pos, comma - pos);
			pos = (comma == tString::npos) ? aClip.msFile.size() : (comma + 1);
			// Trim spaces
			size_t a = 0; while(a < sTok.size() && sTok[a] == ' ') ++a;
			size_t b = sTok.size(); while(b > a && sTok[b - 1] == ' ') --b;
			sTok = sTok.substr(a, b - a);
			if(!sTok.empty())
			{
				avStartLines.push_back("AddEnemyPatrolNode(\"" + sEnemy + "\", \"" +
					EscapeHpsStr(sTok) + "\", " + FormatFloatCode(aClip.mfVal1) + ", \"\");");
			}
		}
		if(aClip.mbFlag2)
			avStartLines.push_back("ShowEnemyPlayerPosition(\"" + sEnemy + "\");");
		break;
	}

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

	case eEventClip_OverlayBlackBars:
		if(aClip.mbFlag1)
			avStartLines.push_back("ShowPlayerCrossHairIcons(false);");
		if(aClip.mbFlag2)
			avStartLines.push_back("FadePlayerAspectMulTo(1.18f, 1.50f);");
		avStartLines.push_back("StartInsanityEvent(\"Toolhub_BlackBars\");");
		avEndLines.push_back("StopCurrentInsanityEvent();");
		if(aClip.mbFlag2)
			avEndLines.push_back("FadePlayerAspectMulTo(1.00f, 1.50f);");
		if(aClip.mbFlag1)
			avEndLines.push_back("ShowPlayerCrossHairIcons(true);");
		break;

	case eEventClip_OverlayMask:
	{
		tString sStyle = aClip.msTextEntry.empty() ? "DarkVignette" : aClip.msTextEntry;
		tString sEvName = "Toolhub_" + cScriptEventProject::SanitizeIdentifier(sStyle);
		if(sStyle == "CustomImage" && !aClip.msFile.empty())
		{
			tString sBase = cString::SetFileExt(cString::GetFileName(aClip.msFile), "");
			sEvName = "Toolhub_Custom_" + cScriptEventProject::SanitizeIdentifier(sBase);
		}
		avStartLines.push_back("StartInsanityEvent(\"" + EscapeHpsStr(sEvName) + "\");");
		if(aClip.mbFlag1)
		{
			avStartLines.push_back("SetRadialBlurStartDist(0.32f);");
			avStartLines.push_back("FadeRadialBlurTo(0.08f, 2.00f);");
		}
		if(aClip.mbFlag2)
		{
			avEndLines.push_back("StopCurrentInsanityEvent();");
			if(aClip.mbFlag1)
				avEndLines.push_back("FadeRadialBlurTo(0.00f, 2.00f);");
		}
		break;
	}

	case eEventClip_OverlayBlood:
	{
		tString sStyle = aClip.msTextEntry;
		if(sStyle != "BloodSplat" && sStyle != "Claws" && sStyle != "Slash")
			sStyle = "BloodSplat";
		avStartLines.push_back("GivePlayerDamage(" + FormatFloatCode(cMath::Max(0.0f, aClip.mfVal1)) + ", \"" +
			sStyle + "\", " + (aClip.mbFlag1 ? "true" : "false") + ", " +
			(aClip.mbFlag2 ? "true" : "false") + ");");
		break;
	}

	case eEventClip_OverlayFlash:
		if(aClip.mbFlag1)
		{
			avStartLines.push_back("StartEffectEmotionFlash(\"" + EscapeHpsStr(aClip.msTextCat) + "\", \"" +
				EscapeHpsStr(aClip.msTextEntry) + "\", \"" + EscapeHpsStr(aClip.msFile) + "\");");
		}
		else
		{
			avStartLines.push_back("StartEffectFlash(" +
				FormatFloatCode(cMath::Max(0.02f, aClip.mfVal1)) + ", " +
				FormatFloatCode(cMath::Max(0.0f, aClip.mfVal2)) + ", " +
				FormatFloatCode(cMath::Max(0.05f, aClip.mfVal3)) + ");");
		}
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
		for(int ln = 0; ln < kEventTimelineLaneCount; ++ln)
		{
			const cEventTrackInfo& tr = seq.mvTracks[ln];
			if(tr.IsDefault()) continue;
			s += "TRK|" + cString::ToString(ln) + "|" + EscapeMetaField(tr.msName) + "|" +
				 FormatFloatPlain(tr.mfHeight) + "|" + (tr.mbHasColor ? "1" : "0") + "|" +
				 FormatFloatPlain(tr.mColor.r) + "|" + FormatFloatPlain(tr.mColor.g) + "|" +
				 FormatFloatPlain(tr.mColor.b) + "|" + cString::ToString(tr.mlParentLane) + "|" +
				 (tr.mbCollapsed ? "1" : "0") + "|" + (tr.mbLocked ? "1" : "0") + "\n";
		}
		if(seq.mbLoopRegionEnabled || seq.mfLoopInTime > 0.001f || cMath::Abs(seq.mfLoopOutTime - 4.0f) > 0.001f)
		{
			s += "LOOP|" + tString(seq.mbLoopRegionEnabled ? "1" : "0") + "|" +
				 FormatFloatPlain(seq.mfLoopInTime) + "|" + FormatFloatPlain(seq.mfLoopOutTime) + "\n";
		}
		for(size_t m = 0; m < seq.mvMarkers.size(); ++m)
		{
			const cEventCueMarker& mk = seq.mvMarkers[m];
			s += "MRK|" + cString::ToString(mk.mlId) + "|" + FormatFloatPlain(mk.mfTime) + "|" +
				 FormatFloatPlain(mk.mColor.r) + "|" + FormatFloatPlain(mk.mColor.g) + "|" +
				 FormatFloatPlain(mk.mColor.b) + "|" + EscapeMetaField(mk.msLabel) + "\n";
		}
		for(size_t c = 0; c < seq.mvClips.size(); ++c)
		{
			if(seq.mvClips[c].mlLinkGroupId > 0)
				s += "LNK|" + cString::ToString(seq.mvClips[c].mlId) + "|" + cString::ToString(seq.mvClips[c].mlLinkGroupId) + "\n";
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
		else if(vFields[0] == "TRK" && pCurSeq != NULL && vFields.size() >= 10)
		{
			int ln = cString::ToInt(vFields[1].c_str(), -1);
			if(ln >= 0 && ln < kEventTimelineLaneCount)
			{
				cEventTrackInfo& tr = pCurSeq->mvTracks[ln];
				tr.msName = vFields[2];
				tr.mfHeight = cMath::Clamp(cString::ToFloat(vFields[3].c_str(), kEventDefaultLaneH), kEventMinLaneH, kEventMaxLaneH);
				tr.mbHasColor = (vFields[4] != "0");
				tr.mColor.r = cMath::Clamp(cString::ToFloat(vFields[5].c_str(), 0.30f), 0.0f, 1.0f);
				tr.mColor.g = cMath::Clamp(cString::ToFloat(vFields[6].c_str(), 0.62f), 0.0f, 1.0f);
				tr.mColor.b = cMath::Clamp(cString::ToFloat(vFields[7].c_str(), 0.92f), 0.0f, 1.0f);
				tr.mColor.a = 1.0f;
				int lPar = cString::ToInt(vFields[8].c_str(), -1);
				tr.mlParentLane = (lPar >= 0 && lPar < kEventTimelineLaneCount && lPar != ln) ? lPar : -1;
				tr.mbCollapsed = (vFields[9] != "0");
				if(vFields.size() >= 11)
					tr.mbLocked = (vFields[10] != "0");
			}
		}
		else if(vFields[0] == "LOOP" && pCurSeq != NULL && vFields.size() >= 4)
		{
			pCurSeq->mbLoopRegionEnabled = (vFields[1] != "0");
			pCurSeq->mfLoopInTime = cMath::Max(0.0f, cString::ToFloat(vFields[2].c_str(), 0.0f));
			pCurSeq->mfLoopOutTime = cMath::Max(pCurSeq->mfLoopInTime + 0.25f, cString::ToFloat(vFields[3].c_str(), 4.0f));
		}
		else if(vFields[0] == "MRK" && pCurSeq != NULL && vFields.size() >= 7)
		{
			cEventCueMarker mk;
			mk.mlId = cString::ToInt(vFields[1].c_str(), pCurSeq->mlNextMarkerId);
			if(mk.mlId >= pCurSeq->mlNextMarkerId) pCurSeq->mlNextMarkerId = mk.mlId + 1;
			mk.mfTime = cMath::Max(0.0f, cString::ToFloat(vFields[2].c_str(), 0.0f));
			mk.mColor.r = cMath::Clamp(cString::ToFloat(vFields[3].c_str(), 0.98f), 0.0f, 1.0f);
			mk.mColor.g = cMath::Clamp(cString::ToFloat(vFields[4].c_str(), 0.76f), 0.0f, 1.0f);
			mk.mColor.b = cMath::Clamp(cString::ToFloat(vFields[5].c_str(), 0.22f), 0.0f, 1.0f);
			mk.mColor.a = 1.0f;
			mk.msLabel = vFields[6];
			pCurSeq->mvMarkers.push_back(mk);
		}
		else if(vFields[0] == "LNK" && pCurSeq != NULL && vFields.size() >= 3)
		{
			int lCid = cString::ToInt(vFields[1].c_str(), -1);
			int lGid = cString::ToInt(vFields[2].c_str(), 0);
			if(lGid >= pCurSeq->mlNextLinkGroupId) pCurSeq->mlNextLinkGroupId = lGid + 1;
			if(cScriptEventClip* pCl = pCurSeq->FindClip(lCid))
				pCl->mlLinkGroupId = lGid;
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
		s += "float _ToolhubEvalCamCurve(float u, int alEase)\n{\n";
		s += sInd + "int n = GetLocalVarInt(\"_th_ccnt\");\n";
		s += sInd + "if(n < 2) return (alEase == 1) ? (u * u * (3.0f - 2.0f * u)) : u;\n";
		s += sInd + "if(u <= GetLocalVarFloat(\"_th_ct0\")) return GetLocalVarFloat(\"_th_cv0\");\n";
		s += sInd + "for(int i = 0; i < n - 1; ++i)\n" + sInd + "{\n";
		s += sInd + sInd + "float t0 = GetLocalVarFloat(\"_th_ct\" + i); float t1 = GetLocalVarFloat(\"_th_ct\" + (i + 1));\n";
		s += sInd + sInd + "if(u <= t1 || i == n - 2)\n" + sInd + sInd + "{\n";
		s += sInd + sInd + sInd + "float v0 = GetLocalVarFloat(\"_th_cv\" + i); float v1 = GetLocalVarFloat(\"_th_cv\" + (i + 1));\n";
		s += sInd + sInd + sInd + "float span = t1 - t0; float f = (span > 0.0001f) ? ((u - t0) / span) : 1.0f;\n";
		s += sInd + sInd + sInd + "if(f < 0.0f) f = 0.0f; if(f > 1.0f) f = 1.0f;\n";
		s += sInd + sInd + sInd + "if(alEase == 1) f = f * f * (3.0f - 2.0f * f);\n";
		s += sInd + sInd + sInd + "return v0 + (v1 - v0) * f;\n";
		s += sInd + sInd + "}\n" + sInd + "}\n";
		s += sInd + "return GetLocalVarFloat(\"_th_cv\" + (n - 1));\n";
		s += "}\n\n";
		s += "void _ToolhubCamStep(string &in asTimer)\n{\n";
		s += sInd + "float fDur = GetLocalVarFloat(\"_th_cdur\");\n";
		s += sInd + "float fT = GetLocalVarFloat(\"_th_ct\") + 0.016f;\n";
		s += sInd + "float u = fT / fDur;\n";
		s += sInd + "if(u > 1.0f) u = 1.0f;\n";
		s += sInd + "float k = _ToolhubEvalCamCurve(u, GetLocalVarInt(\"_th_cease\"));\n";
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

	// 1c. Emit shared 25Hz automation-curve SwingDoor open/close helper if any sequence uses Door Open / Close!
	bool bNeedsDoorHelper = false;
	for(size_t i = 0; i < mvSequences.size() && !bNeedsDoorHelper; ++i)
		for(size_t c = 0; c < mvSequences[i].mvClips.size(); ++c)
			if(mvSequences[i].mvClips[c].mType == eEventClip_DoorMotion) { bNeedsDoorHelper = true; break; }

	if(bNeedsDoorHelper)
	{
		s += "void _ToolhubDoorStart(string &in asId, string &in asDoor, float afDur, float afForce, float afDir, int alEase, int alLatch)\n{\n";
		s += sInd + "RemoveTimer(asId);\n";
		s += sInd + "SetLocalVarString(asId + \"_d\", asDoor);\n";
		s += sInd + "SetLocalVarFloat(asId + \"_dur\", afDur > 0.1f ? afDur : 0.1f);\n";
		s += sInd + "SetLocalVarFloat(asId + \"_t\", 0.0f);\n";
		s += sInd + "SetLocalVarFloat(asId + \"_f\", afForce);\n";
		s += sInd + "SetLocalVarFloat(asId + \"_dir\", afDir);\n";
		s += sInd + "SetLocalVarInt(asId + \"_ease\", alEase);\n";
		s += sInd + "SetLocalVarInt(asId + \"_latch\", alLatch);\n";
		s += sInd + "SetSwingDoorDisableAutoClose(asDoor, true);\n";
		s += sInd + "SetSwingDoorClosed(asDoor, false, false);\n";
		s += sInd + "AddTimer(asId, 0.04f, \"_ToolhubDoorStep\");\n";
		s += "}\n\n";
		s += "float _ToolhubEvalDoorCurve(string &in asId, float u, int alEase)\n{\n";
		s += sInd + "int n = GetLocalVarInt(asId + \"_cnt\");\n";
		s += sInd + "if(n < 2) return (alEase == 1) ? (u * u * (3.0f - 2.0f * u)) : u;\n";
		s += sInd + "if(u <= GetLocalVarFloat(asId + \"_t0\")) return GetLocalVarFloat(asId + \"_v0\");\n";
		s += sInd + "for(int i = 0; i < n - 1; ++i)\n" + sInd + "{\n";
		s += sInd + sInd + "float t0 = GetLocalVarFloat(asId + \"_t\" + i); float t1 = GetLocalVarFloat(asId + \"_t\" + (i + 1));\n";
		s += sInd + sInd + "if(u <= t1 || i == n - 2)\n" + sInd + sInd + "{\n";
		s += sInd + sInd + sInd + "float v0 = GetLocalVarFloat(asId + \"_v\" + i); float v1 = GetLocalVarFloat(asId + \"_v\" + (i + 1));\n";
		s += sInd + sInd + sInd + "float span = t1 - t0; float f = (span > 0.0001f) ? ((u - t0) / span) : 1.0f;\n";
		s += sInd + sInd + sInd + "if(f < 0.0f) f = 0.0f; if(f > 1.0f) f = 1.0f;\n";
		s += sInd + sInd + sInd + "if(alEase == 1) f = f * f * (3.0f - 2.0f * f);\n";
		s += sInd + sInd + sInd + "return v0 + (v1 - v0) * f;\n";
		s += sInd + sInd + "}\n" + sInd + "}\n";
		s += sInd + "return GetLocalVarFloat(asId + \"_v\" + (n - 1));\n";
		s += "}\n\n";
		s += "void _ToolhubDoorStep(string &in asTimer)\n{\n";
		s += sInd + "string sDoor = GetLocalVarString(asTimer + \"_d\");\n";
		s += sInd + "float fDur = GetLocalVarFloat(asTimer + \"_dur\");\n";
		s += sInd + "float fPrevT = GetLocalVarFloat(asTimer + \"_t\");\n";
		s += sInd + "float fT = fPrevT + 0.04f;\n";
		s += sInd + "float u0 = fPrevT / fDur; if(u0 > 1.0f) u0 = 1.0f;\n";
		s += sInd + "float u1 = fT / fDur; if(u1 > 1.0f) u1 = 1.0f;\n";
		s += sInd + "int lEase = GetLocalVarInt(asTimer + \"_ease\");\n";
		s += sInd + "float v0 = _ToolhubEvalDoorCurve(asTimer, u0, lEase);\n";
		s += sInd + "float v1 = _ToolhubEvalDoorCurve(asTimer, u1, lEase);\n";
		s += sInd + "float fVel = (v1 - v0) / 0.04f;\n";
		s += sInd + "float fForce = GetLocalVarFloat(asTimer + \"_f\") * GetLocalVarFloat(asTimer + \"_dir\");\n";
		s += sInd + "if(fVel > 0.001f || fVel < -0.001f)\n";
		s += sInd + sInd + "AddPropForce(sDoor, 0.0f, 0.0f, fVel * fForce, \"local\");\n";
		s += sInd + "if(u1 < 1.0f)\n" + sInd + "{\n";
		s += sInd + sInd + "SetLocalVarFloat(asTimer + \"_t\", fT);\n";
		s += sInd + sInd + "AddTimer(asTimer, 0.04f, \"_ToolhubDoorStep\");\n";
		s += sInd + "}\n" + sInd + "else if(GetLocalVarInt(asTimer + \"_latch\") == 1 && v1 <= 0.04f)\n" + sInd + "{\n";
		s += sInd + sInd + "SetSwingDoorClosed(sDoor, true, true);\n";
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

	// 1. Remove any existing Event Creator region (preserving blank line separator if text exists on both sides)
	size_t lBeg = sDoc.find(kRegionBegin);
	if(lBeg != tString::npos)
	{
		size_t lEnd = sDoc.find(kRegionEnd, lBeg);
		if(lEnd != tString::npos)
		{
			lEnd += strlen(kRegionEnd);
			while(lEnd < sDoc.size() && (sDoc[lEnd] == '\r' || sDoc[lEnd] == '\n')) ++lEnd;
			while(lBeg > 0 && (sDoc[lBeg - 1] == '\r' || sDoc[lBeg - 1] == '\n')) --lBeg;
			bool bHasBefore = (lBeg > 0);
			bool bHasAfter = (lEnd < sDoc.size());
			sDoc.erase(lBeg, lEnd - lBeg);
			if(bHasBefore && bHasAfter)
				sDoc.insert(lBeg, "\n\n");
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

	if(!bNeedsHook)
	{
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
	}
	else if(sDoc.find("RegisterToolhubEvents();") == tString::npos)
	{
		tString sInd(alTabSpaces == 2 ? "  " : "    ");
		size_t lOnStart = sDoc.find("void OnStart()");
		if(lOnStart != tString::npos)
		{
			size_t lBrace = sDoc.find('{', lOnStart);
			if(lBrace != tString::npos)
			{
				bool bNeedsNl = (lBrace + 1 >= sDoc.size() || (sDoc[lBrace + 1] != '\n' && sDoc[lBrace + 1] != '\r'));
				sDoc.insert(lBrace + 1, "\n" + sInd + "RegisterToolhubEvents();" + (bNeedsNl ? "\n" : ""));
			}
		}
		else
		{
			while(!sDoc.empty() && (sDoc[sDoc.size() - 1] == '\n' || sDoc[sDoc.size() - 1] == '\r'))
				sDoc.erase(sDoc.size() - 1);
			if(!sDoc.empty()) sDoc += "\n\n";
			sDoc += "void OnStart()\n{\n" + sInd + "RegisterToolhubEvents();\n}\n";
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
			bool bIsLangClip = (cl.mType == eEventClip_Subtitle || cl.mType == eEventClip_VoiceLine ||
								(cl.mType == eEventClip_OverlayFlash && cl.mbFlag1));
			if(!bIsLangClip)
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
