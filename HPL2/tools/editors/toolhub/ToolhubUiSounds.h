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

#ifndef HPL2_TOOLHUB_UI_SOUNDS_H
#define HPL2_TOOLHUB_UI_SOUNDS_H

#include "../common/StdAfx.h"
using namespace hpl;

//--------------------------------------------------------------------

class cToolhubUiSounds
{
public:
	static cToolhubUiSounds& Get();

	void Init(cEngine* apEngine);
	void Shutdown();

	void LoadFromConfig(cConfigFile* apCfg);
	void SaveToConfig(cConfigFile* apCfg);
	void ResetToDefaults();

	bool IsEnabled() const { return mbEnabled; }
	void SetEnabled(bool abX) { mbEnabled = abX; }

	float GetVolume() const { return mfVolume; }
	void SetVolume(float afVol);

	float GetSoundVolume(eGuiUiSound aSound) const;
	void SetSoundVolume(eGuiUiSound aSound, float afVol);

	const tString& GetSoundFile(eGuiUiSound aSound) const;
	void SetSoundFile(eGuiUiSound aSound, const tString& asFile);
	static const char* GetDefaultSoundFile(eGuiUiSound aSound);
	static const wchar_t* GetSoundLabel(eGuiUiSound aSound);
	static const char* GetConfigKey(eGuiUiSound aSound);
	static const char* GetVolumeConfigKey(eGuiUiSound aSound);

	void Play(eGuiUiSound aSound, bool abForceIgnoreEnabled = false);
	void StopPreview();
	bool IsPreviewPlaying(eGuiUiSound aSound) const;
	void UpdatePreviewState();

	// Shared callback registered on hpl::cGui
	static void GuiSoundCallback(eGuiUiSound aSound);

private:
	cToolhubUiSounds();

	cEngine* mpEngine;
	bool mbEnabled;
	float mfVolume;
	tString mvSoundFiles[eGuiUiSound_LastEnum];
	float mvSoundVolumes[eGuiUiSound_LastEnum];
	unsigned long mvLastPlayTimeMs[eGuiUiSound_LastEnum];

	cSoundEntry* mpPreviewEntry;
	int mlPreviewId;
	eGuiUiSound mPreviewSound;
	std::set<tWString> msetRegisteredDirs;
};

//--------------------------------------------------------------------

#endif // HPL2_TOOLHUB_UI_SOUNDS_H
