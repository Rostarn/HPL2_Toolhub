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

#include "ToolhubUiSounds.h"

//--------------------------------------------------------------------

cToolhubUiSounds& cToolhubUiSounds::Get()
{
	static cToolhubUiSounds sInstance;
	return sInstance;
}

cToolhubUiSounds::cToolhubUiSounds()
{
	mpEngine = NULL;
	mbEnabled = false;
	mfVolume = 1.0f;
	mpPreviewEntry = NULL;
	mlPreviewId = -1;
	mPreviewSound = eGuiUiSound_LastEnum;
	for(int i = 0; i < eGuiUiSound_LastEnum; ++i)
	{
		mvSoundFiles[i] = GetDefaultSoundFile((eGuiUiSound)i);
		mvSoundVolumes[i] = 0.45f;
		mvLastPlayTimeMs[i] = 0;
	}
}

void cToolhubUiSounds::Init(cEngine* apEngine)
{
	mpEngine = apEngine;
	cGui::SetUiSoundCallback(&cToolhubUiSounds::GuiSoundCallback);
}

void cToolhubUiSounds::Shutdown()
{
	StopPreview();
	cGui::SetUiSoundCallback(NULL);
	msetRegisteredDirs.clear();
	mpEngine = NULL;
}

const char* cToolhubUiSounds::GetDefaultSoundFile(eGuiUiSound aSound)
{
	switch(aSound)
	{
	case eGuiUiSound_Click:       return "Mouse_click.ogg";
	case eGuiUiSound_WheelTick:   return "Tick.ogg";
	case eGuiUiSound_PlaceObject: return "Placement_sound.ogg";
	case eGuiUiSound_Delete:      return "ui_delete.wav";
	case eGuiUiSound_RotateTick:  return "ui_rotate_slide.wav";
	case eGuiUiSound_Save:        return "ui_save_chime.wav";
	default:                      return "";
	}
}

const wchar_t* cToolhubUiSounds::GetSoundLabel(eGuiUiSound aSound)
{
	switch(aSound)
	{
	case eGuiUiSound_Click:       return L"Button / Click:";
	case eGuiUiSound_WheelTick:   return L"Scrub Wheel Tick:";
	case eGuiUiSound_PlaceObject: return L"Place Object:";
	case eGuiUiSound_Delete:      return L"Delete Object:";
	case eGuiUiSound_RotateTick:  return L"Rotate Object:";
	case eGuiUiSound_Save:        return L"Save / Autosave:";
	default:                      return L"Sound:";
	}
}

const char* cToolhubUiSounds::GetConfigKey(eGuiUiSound aSound)
{
	switch(aSound)
	{
	case eGuiUiSound_Click:       return "SoundClick";
	case eGuiUiSound_WheelTick:   return "SoundWheelTick";
	case eGuiUiSound_PlaceObject: return "SoundPlaceObject";
	case eGuiUiSound_Delete:      return "SoundDelete";
	case eGuiUiSound_RotateTick:  return "SoundRotateTick";
	case eGuiUiSound_Save:        return "SoundSave";
	default:                      return "SoundOther";
	}
}

const char* cToolhubUiSounds::GetVolumeConfigKey(eGuiUiSound aSound)
{
	switch(aSound)
	{
	case eGuiUiSound_Click:       return "VolClick";
	case eGuiUiSound_WheelTick:   return "VolWheelTick";
	case eGuiUiSound_PlaceObject: return "VolPlaceObject";
	case eGuiUiSound_Delete:      return "VolDelete";
	case eGuiUiSound_RotateTick:  return "VolRotateTick";
	case eGuiUiSound_Save:        return "VolSave";
	default:                      return "VolOther";
	}
}

void cToolhubUiSounds::LoadFromConfig(cConfigFile* apCfg)
{
	if(apCfg == NULL) return;
	mbEnabled = apCfg->GetBool("UISounds", "Enabled", false);
	mfVolume = 1.0f;
	for(int i = 0; i < eGuiUiSound_LastEnum; ++i)
	{
		eGuiUiSound s = (eGuiUiSound)i;
		tString sLoaded = apCfg->GetString("UISounds", GetConfigKey(s), GetDefaultSoundFile(s));
		// Upgrade old pre-release wav placeholders to the official v1.6 custom OGG defaults
		if(s == eGuiUiSound_Click && sLoaded == "ui_click.wav") sLoaded = GetDefaultSoundFile(s);
		if(s == eGuiUiSound_WheelTick && sLoaded == "ui_wheel_tick.wav") sLoaded = GetDefaultSoundFile(s);
		if(s == eGuiUiSound_PlaceObject && sLoaded == "ui_place_object.wav") sLoaded = GetDefaultSoundFile(s);
		mvSoundFiles[i] = sLoaded;
		mvSoundVolumes[i] = cMath::Clamp(apCfg->GetFloat("UISounds", GetVolumeConfigKey(s), 0.45f), 0.0f, 1.0f);
	}
}

void cToolhubUiSounds::SaveToConfig(cConfigFile* apCfg)
{
	if(apCfg == NULL) return;
	apCfg->SetBool("UISounds", "Enabled", mbEnabled);
	for(int i = 0; i < eGuiUiSound_LastEnum; ++i)
	{
		eGuiUiSound s = (eGuiUiSound)i;
		apCfg->SetString("UISounds", GetConfigKey(s), mvSoundFiles[i]);
		apCfg->SetFloat("UISounds", GetVolumeConfigKey(s), mvSoundVolumes[i]);
	}
}

void cToolhubUiSounds::ResetToDefaults()
{
	StopPreview();
	mbEnabled = false;
	mfVolume = 1.0f;
	for(int i = 0; i < eGuiUiSound_LastEnum; ++i)
	{
		mvSoundFiles[i] = GetDefaultSoundFile((eGuiUiSound)i);
		mvSoundVolumes[i] = 0.45f;
	}
}

void cToolhubUiSounds::SetVolume(float afVol)
{
	mfVolume = cMath::Clamp(afVol, 0.0f, 1.0f);
}

float cToolhubUiSounds::GetSoundVolume(eGuiUiSound aSound) const
{
	if(aSound < 0 || aSound >= eGuiUiSound_LastEnum) return 1.0f;
	return mvSoundVolumes[aSound];
}

void cToolhubUiSounds::SetSoundVolume(eGuiUiSound aSound, float afVol)
{
	if(aSound < 0 || aSound >= eGuiUiSound_LastEnum) return;
	mvSoundVolumes[aSound] = cMath::Clamp(afVol, 0.0f, 1.0f);
}

const tString& cToolhubUiSounds::GetSoundFile(eGuiUiSound aSound) const
{
	static tString sEmpty;
	if(aSound < 0 || aSound >= eGuiUiSound_LastEnum) return sEmpty;
	return mvSoundFiles[aSound];
}

void cToolhubUiSounds::SetSoundFile(eGuiUiSound aSound, const tString& asFile)
{
	if(aSound < 0 || aSound >= eGuiUiSound_LastEnum) return;
	mvSoundFiles[aSound] = asFile;
}

void cToolhubUiSounds::StopPreview()
{
	if(mpEngine && mpEngine->GetSound() && mpEngine->GetSound()->GetSoundHandler())
	{
		cSoundHandler* pSH = mpEngine->GetSound()->GetSoundHandler();
		if(mpPreviewEntry && pSH->IsValid(mpPreviewEntry, mlPreviewId))
			mpPreviewEntry->Stop();
	}
	mpPreviewEntry = NULL;
	mlPreviewId = -1;
	mPreviewSound = eGuiUiSound_LastEnum;
}

bool cToolhubUiSounds::IsPreviewPlaying(eGuiUiSound aSound) const
{
	if(mPreviewSound != aSound || mpPreviewEntry == NULL || mpEngine == NULL)
		return false;
	cSoundHandler* pSH = mpEngine->GetSound() ? mpEngine->GetSound()->GetSoundHandler() : NULL;
	return (pSH != NULL && pSH->IsValid(mpPreviewEntry, mlPreviewId));
}

void cToolhubUiSounds::UpdatePreviewState()
{
	if(mpPreviewEntry == NULL || mpEngine == NULL) return;
	cSoundHandler* pSH = mpEngine->GetSound() ? mpEngine->GetSound()->GetSoundHandler() : NULL;
	if(pSH == NULL || !pSH->IsValid(mpPreviewEntry, mlPreviewId))
	{
		mpPreviewEntry = NULL;
		mlPreviewId = -1;
		mPreviewSound = eGuiUiSound_LastEnum;
	}
}

void cToolhubUiSounds::Play(eGuiUiSound aSound, bool abForceIgnoreEnabled)
{
	if(mpEngine == NULL || aSound < 0 || aSound >= eGuiUiSound_LastEnum)
		return;
	float fItemVol = mvSoundVolumes[aSound];
	if(!abForceIgnoreEnabled && (!mbEnabled || (mfVolume * fItemVol) <= 0.005f))
		return;

	const tString& sFile = mvSoundFiles[aSound];
	if(sFile.empty())
		return;

	// Rate-limit rapid wheel ticks / rotate scrapes so scrubbing & rotating sound silky
	unsigned long lNow = cPlatform::GetApplicationTime();
	unsigned long lMinGap = (aSound == eGuiUiSound_RotateTick) ? 58u :
							((aSound == eGuiUiSound_WheelTick) ? 34u :
							((aSound == eGuiUiSound_Click) ? 30u : 20u));
	if(!abForceIgnoreEnabled && mvLastPlayTimeMs[aSound] > 0 && (lNow - mvLastPlayTimeMs[aSound]) < lMinGap)
		return;
	mvLastPlayTimeMs[aSound] = lNow;

	cSoundHandler* pSH = mpEngine->GetSound() ? mpEngine->GetSound()->GetSoundHandler() : NULL;
	cResources* pRes = mpEngine->GetResources();
	if(pSH == NULL || pRes == NULL) return;

	if(abForceIgnoreEnabled)
		StopPreview();

	// If user selected an absolute/external file, register its folder ONCE (avoid disk re-scan on every tick!)
	tString sPlayName = sFile;
	tWString sFileW = cString::To16Char(sFile);
	if(cPlatform::FileExists(sFileW))
	{
		tWString sDir = cString::GetFilePathW(sFileW);
		if(!sDir.empty() && msetRegisteredDirs.count(sDir) == 0)
		{
			pRes->AddResourceDir(sDir, false);
			msetRegisteredDirs.insert(sDir);
		}
		// Keep last parent dir hint if available so basename collisions with bundled wavs still resolve cleanly
		tWString sParent = cString::GetFileNameW(cString::ReplaceCharToW(sDir, _W("\\"), _W("/")));
		if(!sParent.empty())
			sPlayName = cString::To8Char(sParent) + "/" + cString::To8Char(cString::GetFileNameW(sFileW));
		else
			sPlayName = cString::To8Char(cString::GetFileNameW(sFileW));
	}

	float fBaseVol = fItemVol;
	float fVol = abForceIgnoreEnabled ? cMath::Max(0.15f, fBaseVol) : fBaseVol;
	tString sExt = cString::ToLowerCase(cString::GetFileExt(sPlayName));
	cSoundEntry* pEntry = NULL;
	if(sExt == "snt")
	{
		pEntry = pSH->PlaySoundEntityGui(sPlayName, false, fVol, eSoundEntryType_Gui);
	}
	else
	{
		pEntry = pSH->PlayGui(sPlayName, false, fVol, cVector3f(0, 0, 1), eSoundEntryType_Gui);
	}

	if(abForceIgnoreEnabled && pEntry)
	{
		mpPreviewEntry = pEntry;
		mlPreviewId = pEntry->GetId();
		mPreviewSound = aSound;
	}
}

void cToolhubUiSounds::GuiSoundCallback(eGuiUiSound aSound)
{
	cToolhubUiSounds::Get().Play(aSound, false);
}
