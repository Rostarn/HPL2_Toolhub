/*
 * Copyright © 2009-2020 Frictional Games
 * 
 * This file is part of Amnesia: The Dark Descent.
 * 
 * Amnesia: The Dark Descent is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version. 

 * Amnesia: The Dark Descent is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 * 
 * You should have received a copy of the GNU General Public License
 * along with Amnesia: The Dark Descent.  If not, see <https://www.gnu.org/licenses/>.
 */

#ifndef HPLEDITOR_PARTICLE_EDITOR_WORLD_H
#define HPLEDITOR_PARTICLE_EDITOR_WORLD_H

#include "../common/EditorWorld.h"
#include <set>

class cEntityWrapperParticleEmitter;

//---------------------------------------------------------------

class cParticleEditorWorld : public iEditorWorld
{
public:
	cParticleEditorWorld(iEditorBase* apEditor);
	~cParticleEditorWorld();

	cXmlElement* CreateWorldDataElement(iXmlDocument* apXmlDoc) { return NULL; }
	cXmlElement* CreateWorldObjectsElement(cXmlElement* apWorldDataElement) { return NULL; }

	cXmlElement* GetWorldDataElement(iXmlDocument* apXmlDoc) { return apXmlDoc; }
	void LoadWorldData(cXmlElement* apWorldDataElement) {}
	cXmlElement* GetWorldObjectsElement(cXmlElement* apWorldDataElement) { return NULL; }
	void LoadWorldObjects(cXmlElement* apWorldObjectsElement) {}

	bool Load(iXmlDocument*);
	bool Save(iXmlDocument*);

	void Reset();

	iEntityWrapper* AddEmitter(iEntityWrapperData* apData=NULL);
	void RemoveEmitter(iEntityWrapper* apEmitter);
	bool GetEmittersUpdated() { return mbEmittersUpdated; }
	void SetEmittersUpdated(bool abX) { mbEmittersUpdated = abX; }

	void UpdateParticleSystem();
	void RestartParticleSystem();
	void StepSimulation(float afTimeStep);

	// Playback & Environment
	void SetPaused(bool abX);
	bool GetPaused() const { return mbPaused; }

	void SetSimSpeed(float afSpeed);
	float GetSimSpeed() const { return mfSimSpeed; }

	void SetShowPreviewLight(bool abX);
	bool GetShowPreviewLight() const { return mbShowPreviewLight; }

	void SetOrbitMotion(bool abX);
	bool GetOrbitMotion() const { return mbOrbitMotion; }

	int GetActiveParticleCount() const;

	// Emitter Mute / Solo (preview-only — real file Save always saves every emitter)
	void SetEmitterMuted(int alID, bool abMuted);
	bool IsEmitterMuted(int alID) const;
	void SetSoloEmitter(int alID);
	int GetSoloEmitterID() const { return mlSoloEmitterID; }
	bool IsEmitterPreviewVisible(int alID) const;
	void ClearMuteSolo();

	// Built-in Amnesia VFX Presets
	static int GetPresetCount();
	static const wchar_t* GetPresetName(int alIdx);
	void LoadPreset(int alPresetIdx);
	tString FindBestParticleMaterial(const char* const* appKeywords, int alKeywordCount) const;

	void SetShowWalls(bool abX);
	void SetShowFloor(bool abX);
	void SetBGColor(const cColor& aCol);

	bool GetShowFloor() { return mbShowFloor; }
	bool GetShowWalls() { return mbShowWalls; }
	cColor GetBGColor();
protected:
	bool CheckDataIsValid();
	bool SavePreviewToXml(iXmlDocument* apXmlDoc);

	void OnEditorUpdate();

	bool mbEmittersUpdated;
	bool mbPSDataUpdated;
	iPhysicsWorld* mpPhysicsWorld;
	iXmlDocument* mpTestData;
	cParticleSystem* mpTestPS;

	bool mbPaused;
	float mfSimSpeed;
	bool mbShowPreviewLight;
	bool mbOrbitMotion;
	float mfOrbitAngle;

	cLightPoint* mpPreviewLight;
	cLightBox* mpAmbientLight;

	std::set<int> msetMutedEmitterIDs;
	int mlSoloEmitterID;

	cColor mBGCol;

	bool mbShowFloor;
	bool mbShowWalls;

	
	std::vector<cMeshEntity*> mvWalls;
	std::vector<iPhysicsBody*> mvWallBodies;
};

//---------------------------------------------------------------

#endif // HPLEDITOR_PARTICLE_EDITOR_WORLD_H

