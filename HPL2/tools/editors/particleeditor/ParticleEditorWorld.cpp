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

#include "ParticleEditorWorld.h"
#include "EntityWrapperParticleEmitter.h"

#include "../common/EditorBaseClasses.h"
#include "../common/EditorHelper.h"
#include <cmath>

namespace
{
	static const wchar_t* kParticlePresetNames[] = {
		L"Torch / Candle Fire (3-layer)",
		L"Floating Dust Motes",
		L"Steam / Mist Vent",
		L"Spark / Impact Burst (Bounce)",
		L"Water Drip / Rain",
		L"Eerie Shadow Wisps"
	};
	static const int kParticlePresetCount = (int)(sizeof(kParticlePresetNames) / sizeof(kParticlePresetNames[0]));
}


//-------------------------------------------------------------------------

cParticleEditorWorld::cParticleEditorWorld(iEditorBase* apEditor) : iEditorWorld(apEditor, "ParticleSystem")
{
	mpTestPS = NULL;
	mpTestData = mpEditor->GetEngine()->GetResources()->GetLowLevel()->CreateXmlDocument();

	mbPaused = false;
	mfSimSpeed = 1.0f;
	mbShowPreviewLight = true;
	mbOrbitMotion = false;
	mfOrbitAngle = 0.0f;
	mpPreviewLight = NULL;
	mpAmbientLight = NULL;
	mlSoloEmitterID = -1;

	mbShowFloor = false;
	mbShowWalls = false;
	mbEmittersUpdated = false;
	mbPSDataUpdated = false;

	cPhysics* pPhysics = mpEditor->GetEngine()->GetPhysics();
	cMeshManager* pManager = mpEditor->GetEngine()->GetResources()->GetMeshManager();
	pPhysics->LoadSurfaceData("materials.cfg");
    
	mpPhysicsWorld = pPhysics->CreateWorld(true);
	mpPhysicsWorld->SetAccuracyLevel(ePhysicsAccuracy_Medium);
	mpPhysicsWorld->SetWorldSize(-300,300);
	mpPhysicsWorld->SetMaxTimeStep(1.0f / 60.0f);

	mpWorld->SetPhysicsWorld(mpPhysicsWorld);

	////////////////////////////////
	// Create meshes
	cMesh *pMesh =NULL;
	cMeshEntity *pBox = NULL;
			
	/////////////////
	//Floor
	mvWalls.resize(4);
	
	pMesh = pManager->CreateMesh("editor_rect.dae");
	mvWalls[0] = mpWorld->CreateMeshEntity("Floor",pMesh,true);
	mvWalls[0]->SetMatrix(cMath::MatrixScale(6));
	mvWalls[0]->SetPosition(cVector3f(0,-0.2f,0));
	mvWalls[0]->SetVisible(mbShowFloor);

	cMatrixf mtxOffset = cMath::MatrixTranslate(cVector3f(0,-0.05f,0));
	iCollideShape *pShape = mpPhysicsWorld->CreateBoxShape(cVector3f(12,0.1f, 12),&mtxOffset);
	iPhysicsBody *pBody = mpPhysicsWorld->CreateBody("Floor", pShape);

	for(int i=0; i<3; ++i)
	{
		pMesh = pManager->CreateMesh("editor_rect.dae");
		cMeshEntity *pWall = mpWorld->CreateMeshEntity("Wall",pMesh,true);
		
		cVector3f vPos(0,6.0f-0.2f,0);
		cMatrixf mtxTrans = cMath::MatrixScale(6);
		mtxTrans = cMath::MatrixMul(cMath::MatrixRotateX(kPi2f),mtxTrans);
		
		if(i==0)
		{
			vPos.x -= 6;
			mtxTrans = cMath::MatrixMul(cMath::MatrixRotateY(kPi2f),mtxTrans);
		}
		if(i==1)
		{
			vPos.x += 6;
			mtxTrans = cMath::MatrixMul(cMath::MatrixRotateY(-kPi2f),mtxTrans);
		}
		if(i==2)
		{
			vPos.z -= 6;
		}
		
        
		mtxTrans.SetTranslation(vPos);
		pWall->SetMatrix(mtxTrans);
		pWall->SetVisible(mbShowWalls);
		mvWalls[i+1] = pWall;

		iCollideShape *pShape = mpPhysicsWorld->CreateBoxShape(cVector3f(12,0.1f, 12),&mtxOffset);
		iPhysicsBody *pBody = mpPhysicsWorld->CreateBody("Floor", pShape);

		pBody->SetMatrix(mtxTrans);
	}

	/////////////////////////////////
	// Studio Preview Lights (so non-additive smoke/dust/walls are clearly visible)
	mpPreviewLight = mpWorld->CreateLightPoint("PE_PreviewKeyLight");
	if(mpPreviewLight)
	{
		mpPreviewLight->SetPosition(cVector3f(2.4f, 3.2f, 2.8f));
		mpPreviewLight->SetRadius(18.0f);
		mpPreviewLight->SetDiffuseColor(cColor(0.96f, 0.92f, 0.86f, 1.0f));
		mpPreviewLight->SetVisible(mbShowPreviewLight);
	}
	mpAmbientLight = mpWorld->CreateLightBox("PE_PreviewAmbient");
	if(mpAmbientLight)
	{
		mpAmbientLight->SetPosition(cVector3f(0.0f, 2.0f, 0.0f));
		mpAmbientLight->SetSize(cVector3f(30.0f, 30.0f, 30.0f));
		mpAmbientLight->SetDiffuseColor(cColor(0.32f, 0.34f, 0.38f, 1.0f));
		mpAmbientLight->SetVisible(mbShowPreviewLight);
	}
	
	/////////////////////////////////
	// Compile world
	mpWorld->Compile(false);

	Reset();
}

//-------------------------------------------------------------------------

cParticleEditorWorld::~cParticleEditorWorld()
{
	mpEditor->GetEngine()->GetResources()->DestroyXmlDocument(mpTestData);

}

//-------------------------------------------------------------------------

//-------------------------------------------------------------------------

bool cParticleEditorWorld::Load(iXmlDocument* apDoc)
{
	if(iEditorWorld::Load(apDoc)==false)
		return false;

	cXmlNodeListIterator it = apDoc->GetChildIterator();
	while(it.HasNext())
	{
		iEntityWrapper* pEnt = NULL;
		cXmlElement* pXmlEntity = it.Next()->ToElement();
		if(pXmlEntity->GetValue()!="ParticleEmitter")
			continue;

		iEntityWrapperData* pData = mlstEntityTypes.back()->CreateData();
		pData->Load(pXmlEntity);
		pData->SetID(GetFreeID());

		pEnt = pData->CreateEntity();

		AddObject(pEnt);

		pEnt->OnPostDeployAll(true);

		//hplDelete(pData);
	}
	
	ClearMuteSolo();
	mbEmittersUpdated=true;

	UpdateParticleSystem();

	return true;

}

/*
void cParticleEditorWorld::LoadWorldObjects(cXmlElement* apWorldObjectsElement)
{
	//////////////////////////////////////////////
	// Load map contents
    if(apWorldObjectsElement->GetValue()!="ParticleSystem")
		return;

	cXmlNodeListIterator it = apWorldObjectsElement->GetChildIterator();
	while(it.HasNext())
	{
		iEntityWrapper* pEnt = NULL;
		cXmlElement* pXmlEntity = it.Next()->ToElement();
		if(pXmlEntity->GetValue()!="ParticleEmitter")
			continue;

		//iEntityWrapperData* pData = cEntityWrapperParticleEmitter::CreateData();
		//pData->Load(pXmlEntity);
		//pData->mlID = GetFreeID();

		//pEnt = pData->CreateEntity();

		//AddObject(pEnt);

		//hplDelete(pData);
	}
	
	mbEmittersUpdated=true;

	UpdateParticleSystem();
}
*/
//-------------------------------------------------------------------------

bool cParticleEditorWorld::Save(iXmlDocument* apXmlDoc)
{
	if(CheckDataIsValid()==false)
		return false;

	if(iEditorWorld::Save(apXmlDoc)==false)
		return false;

	tEntityWrapperMapIt it = mmapEntities.begin();
	for(;it!=mmapEntities.end();++it)
	{
		iEntityWrapper* pEnt = it->second;
		pEnt->Save(apXmlDoc);
	}

	mlLastSavedModification = mlNumModifications;

	return true;
}

//-------------------------------------------------------------------------

void cParticleEditorWorld::Reset()
{
	iEditorWorld::Reset();

	ClearMuteSolo();
	mbPaused = false;
	mfSimSpeed = 1.0f;
	mbOrbitMotion = false;
	mfOrbitAngle = 0.0f;

	SetBGColor(cColor(0.04f, 0.05f, 0.07f, 1.0f));
	SetShowFloor(false);
	SetShowWalls(false);
	SetShowPreviewLight(true);

	UpdateParticleSystem();
	mbEmittersUpdated = false;
}

//-------------------------------------------------------------------------

tString cParticleEditorWorld::FindBestParticleMaterial(const char* const* appKeywords, int alKeywordCount) const
{
	if(mpEditor == NULL || mpEditor->GetEngine() == NULL) return "";

	// Collect available .mat files inside particles/materials (and particles/)
	tWStringList lstFiles;
	tWString sPartDir = cString::AddSlashAtEndW(mpEditor->GetMainLookUpDir(eDir_Particles));
	tWString sMatDir = sPartDir + _W("materials");
	if(cPlatform::FolderExists(sMatDir))
		cPlatform::FindFilesInDir(lstFiles, sMatDir, _W("*.mat"), false);
	if(lstFiles.empty() && cPlatform::FolderExists(sPartDir))
		cPlatform::FindFilesInDir(lstFiles, sPartDir, _W("*.mat"), false);

	// 1. Try matching requested keywords in priority order
	for(int k = 0; k < alKeywordCount; ++k)
	{
		if(appKeywords == NULL || appKeywords[k] == NULL) continue;
		tString sKey = cString::ToLowerCase(appKeywords[k]);
		for(tWStringListIt it = lstFiles.begin(); it != lstFiles.end(); ++it)
		{
			tString sName = cString::To8Char(*it);
			if(cString::ToLowerCase(sName).find(sKey) != tString::npos)
				return sName;
		}
	}

	// 2. Fallback: pick first valid material in particles/materials
	if(!lstFiles.empty())
		return cString::To8Char(lstFiles.front());

	return "";
}

//-------------------------------------------------------------------------

iEntityWrapper* cParticleEditorWorld::AddEmitter(iEntityWrapperData* apData)
{
	iEntityWrapperData* pData = (cEntityWrapperDataParticleEmitter*)apData;
	bool bBrandNew = (pData == NULL);

	tString sName;

	if(pData==NULL)
	{
		pData = this->mlstEntityTypes.back()->CreateData();
		sName = GenerateName("Emitter");
	}
	else
		sName = "Copy of " + pData->GetName();

	pData->SetID(GetFreeID());
	pData->SetName(sName);

	iEntityWrapper* pEmitter = pData->CreateEntity();
	if(bBrandNew && pEmitter)
	{
		// Auto-assign a sensible visible default material so new emitters render immediately!
		cEntityWrapperParticleEmitter* pPE = (cEntityWrapperParticleEmitter*)pEmitter;
		if(pPE->GetMaterial().empty())
		{
			static const char* kDefaultKeys[] = { "fire", "spark", "dust", "smoke", "orb" };
			tString sMat = FindBestParticleMaterial(kDefaultKeys, 5);
			if(!sMat.empty())
				pPE->SetMaterial(sMat);
		}
	}

	if(AddObject(pEmitter))
		mbEmittersUpdated = true;

	pEmitter->OnPostDeployAll(true);
	IncModifications();

	UpdateParticleSystem();

	return pEmitter;
}

//-------------------------------------------------------------------------

void cParticleEditorWorld::RemoveEmitter(iEntityWrapper* apEmitter)
{
	if(apEmitter==NULL)
		return;

	int lID = apEmitter->GetID();
	msetMutedEmitterIDs.erase(lID);
	if(mlSoloEmitterID == lID)
		mlSoloEmitterID = -1;

	DestroyEntityWrapper(apEmitter);
	mbEmittersUpdated = true;
	IncModifications();

	UpdateParticleSystem();
}

//-------------------------------------------------------------------------

bool cParticleEditorWorld::SavePreviewToXml(iXmlDocument* apXmlDoc)
{
	if(apXmlDoc == NULL || mmapEntities.empty())
		return false;

	apXmlDoc->SetValue("ParticleSystem");
	int lSavedVisible = 0;
	for(tEntityWrapperMapIt it = mmapEntities.begin(); it != mmapEntities.end(); ++it)
	{
		cEntityWrapperParticleEmitter* pEmitter = (cEntityWrapperParticleEmitter*)it->second;
		if(pEmitter == NULL) continue;
		if(!IsEmitterPreviewVisible(pEmitter->GetID())) continue;
		if(cEditorHelper::LoadResourceFile(eEditorResourceType_Material, pEmitter->GetMaterial()) == false)
			continue;

		pEmitter->Save(apXmlDoc);
		++lSavedVisible;
	}
	return lSavedVisible > 0;
}

//-------------------------------------------------------------------------

void cParticleEditorWorld::UpdateParticleSystem()
{
	mpTestData->DestroyChildren();
	bool bHasVisible = SavePreviewToXml(mpTestData);

	if(mpTestPS && mpTestPS == mpWorld->GetParticleSystem("TestPS"))
		mpWorld->DestroyParticleSystem(mpTestPS);
	mpTestPS = NULL;
	mbPSDataUpdated = bHasVisible;
}

//-------------------------------------------------------------------------

void cParticleEditorWorld::RestartParticleSystem()
{
	mbPaused = false;
	mfOrbitAngle = 0.0f;
	UpdateParticleSystem();
}

//-------------------------------------------------------------------------

void cParticleEditorWorld::SetPaused(bool abX)
{
	mbPaused = abX;
	if(mpTestPS && mpTestPS == mpWorld->GetParticleSystem("TestPS"))
	{
		bool bEngineAutoStep = (!mbPaused && cMath::Abs(mfSimSpeed - 1.0f) < 0.001f);
		mpTestPS->SetActive(bEngineAutoStep);
	}
}

void cParticleEditorWorld::SetSimSpeed(float afSpeed)
{
	mfSimSpeed = cMath::Clamp(afSpeed, 0.1f, 4.0f);
	if(mpTestPS && mpTestPS == mpWorld->GetParticleSystem("TestPS"))
	{
		bool bEngineAutoStep = (!mbPaused && cMath::Abs(mfSimSpeed - 1.0f) < 0.001f);
		mpTestPS->SetActive(bEngineAutoStep);
	}
}

void cParticleEditorWorld::SetShowPreviewLight(bool abX)
{
	mbShowPreviewLight = abX;
	if(mpPreviewLight) mpPreviewLight->SetVisible(abX);
	if(mpAmbientLight) mpAmbientLight->SetVisible(abX);
}

void cParticleEditorWorld::SetOrbitMotion(bool abX)
{
	mbOrbitMotion = abX;
	if(!mbOrbitMotion)
	{
		mfOrbitAngle = 0.0f;
		if(mpTestPS && mpTestPS == mpWorld->GetParticleSystem("TestPS"))
			mpTestPS->SetPosition(cVector3f(0.0f, 0.0f, 0.0f));
	}
}

int cParticleEditorWorld::GetActiveParticleCount() const
{
	if(mpTestPS == NULL || mpWorld == NULL || mpTestPS != mpWorld->GetParticleSystem("TestPS"))
		return 0;

	int lTotal = 0;
	int lNum = mpTestPS->GetEmitterNum();
	for(int i = 0; i < lNum; ++i)
	{
		if(iParticleEmitter* pPE = mpTestPS->GetEmitter(i))
			lTotal += pPE->GetParticleNum();
	}
	return lTotal;
}

//-------------------------------------------------------------------------

void cParticleEditorWorld::SetEmitterMuted(int alID, bool abMuted)
{
	if(abMuted) msetMutedEmitterIDs.insert(alID);
	else msetMutedEmitterIDs.erase(alID);
	mbEmittersUpdated = true;
	UpdateParticleSystem();
}

bool cParticleEditorWorld::IsEmitterMuted(int alID) const
{
	return msetMutedEmitterIDs.count(alID) > 0;
}

void cParticleEditorWorld::SetSoloEmitter(int alID)
{
	if(mlSoloEmitterID == alID)
		mlSoloEmitterID = -1; // Toggle off solo
	else
		mlSoloEmitterID = alID;
	mbEmittersUpdated = true;
	UpdateParticleSystem();
}

bool cParticleEditorWorld::IsEmitterPreviewVisible(int alID) const
{
	if(mlSoloEmitterID >= 0)
		return (alID == mlSoloEmitterID);
	return msetMutedEmitterIDs.count(alID) == 0;
}

void cParticleEditorWorld::ClearMuteSolo()
{
	msetMutedEmitterIDs.clear();
	mlSoloEmitterID = -1;
}

//-------------------------------------------------------------------------
// Built-In Amnesia VFX Presets
//-------------------------------------------------------------------------

int cParticleEditorWorld::GetPresetCount()
{
	return kParticlePresetCount;
}

const wchar_t* cParticleEditorWorld::GetPresetName(int alIdx)
{
	return (alIdx >= 0 && alIdx < kParticlePresetCount) ? kParticlePresetNames[alIdx] : L"";
}

void cParticleEditorWorld::LoadPreset(int alPresetIdx)
{
	if(alPresetIdx < 0 || alPresetIdx >= kParticlePresetCount) return;

	// Clear existing emitters
	ClearMuteSolo();
	std::vector<iEntityWrapper*> vOld;
	for(tEntityWrapperMapIt it = mmapEntities.begin(); it != mmapEntities.end(); ++it)
		vOld.push_back(it->second);
	for(size_t i = 0; i < vOld.size(); ++i)
		DestroyEntityWrapper(vOld[i]);

	auto MakeEmitter = [&](const char* asName, const char* const* appMatKeys, int alKeyCount) -> cEntityWrapperParticleEmitter*
	{
		iEntityWrapperData* pData = mlstEntityTypes.back()->CreateData();
		pData->SetID(GetFreeID());
		pData->SetName(asName);
		cEntityWrapperParticleEmitter* pPE = (cEntityWrapperParticleEmitter*)pData->CreateEntity();
		AddObject(pPE);
		pPE->OnPostDeployAll(true);
		tString sMat = FindBestParticleMaterial(appMatKeys, alKeyCount);
		if(!sMat.empty()) pPE->SetMaterial(sMat);
		return pPE;
	};

	switch(alPresetIdx)
	{
	case 0: // Torch / Candle Fire (3-layer: Core Flame + Rising Embers + Subtle Smoke)
	{
		static const char* kFireKeys[]  = { "fire", "flame", "torch", "glow" };
		static const char* kSparkKeys[] = { "spark", "ember", "fire", "orb" };
		static const char* kSmokeKeys[] = { "smoke", "dust", "mist", "fog" };

		// 1. Core Flame
		if(cEntityWrapperParticleEmitter* pFlame = MakeEmitter("Flame_Core", kFireKeys, 4))
		{
			pFlame->SetMaxParticleNum(28);
			pFlame->SetParticlesPerSecond(24.0f);
			pFlame->SetRespawn(true);
			pFlame->SetWarmUpTime(1.0f);
			pFlame->SetWarmUpStepsPerSec(30);
			pFlame->SetStartPosType(ePEStartPosType_Box);
			pFlame->SetMinStartPos(cVector3f(-0.04f, 0.0f, -0.04f));
			pFlame->SetMaxStartPos(cVector3f( 0.04f, 0.05f, 0.04f));
			pFlame->SetStartVelType(ePEStartPosType_Box);
			pFlame->SetMinStartVel(cVector3f(-0.08f, 0.45f, -0.08f));
			pFlame->SetMaxStartVel(cVector3f( 0.08f, 0.85f,  0.08f));
			pFlame->SetMinLifeSpan(0.45f);
			pFlame->SetMaxLifeSpan(0.80f);
			pFlame->SetMinStartSize(cVector2f(0.18f, 0.24f));
			pFlame->SetMaxStartSize(cVector2f(0.28f, 0.36f));
			pFlame->SetStartRelSize(0.65f);
			pFlame->SetMiddleRelSize(1.15f);
			pFlame->SetMiddleRelSizeTime(0.22f);
			pFlame->SetMiddleRelSizeLength(0.25f);
			pFlame->SetEndRelSize(0.15f);
			pFlame->SetMinStartColor(cColor(1.0f, 0.62f, 0.18f, 0.9f));
			pFlame->SetMaxStartColor(cColor(1.0f, 0.82f, 0.35f, 1.0f));
			pFlame->SetStartRelColor(cColor(1.0f, 0.95f, 0.75f, 0.0f));
			pFlame->SetMiddleRelColor(cColor(1.0f, 0.55f, 0.14f, 1.0f));
			pFlame->SetMiddleRelColorTime(0.15f);
			pFlame->SetMiddleRelColorLength(0.35f);
			pFlame->SetEndRelColor(cColor(0.65f, 0.12f, 0.02f, 0.0f));
			pFlame->SetMultiplyRGBWithAlpha(true);
			pFlame->SetUsePartSpin(true);
			pFlame->SetMinSpinRange(-1.8f);
			pFlame->SetMaxSpinRange(1.8f);
		}
		// 2. Rising Embers
		if(cEntityWrapperParticleEmitter* pEmb = MakeEmitter("Rising_Embers", kSparkKeys, 4))
		{
			pEmb->SetMaxParticleNum(22);
			pEmb->SetParticlesPerSecond(9.0f);
			pEmb->SetRespawn(true);
			pEmb->SetMinStartPos(cVector3f(-0.08f, 0.10f, -0.08f));
			pEmb->SetMaxStartPos(cVector3f( 0.08f, 0.22f,  0.08f));
			pEmb->SetMinStartVel(cVector3f(-0.22f, 0.70f, -0.22f));
			pEmb->SetMaxStartVel(cVector3f( 0.22f, 1.45f,  0.22f));
			pEmb->SetMinLifeSpan(0.9f);
			pEmb->SetMaxLifeSpan(1.9f);
			pEmb->SetMinStartSize(cVector2f(0.025f, 0.025f));
			pEmb->SetMaxStartSize(cVector2f(0.055f, 0.055f));
			pEmb->SetStartRelSize(1.0f);
			pEmb->SetMiddleRelSize(0.8f);
			pEmb->SetEndRelSize(0.1f);
			pEmb->SetMinStartColor(cColor(1.0f, 0.50f, 0.10f, 1.0f));
			pEmb->SetMaxStartColor(cColor(1.0f, 0.85f, 0.35f, 1.0f));
			pEmb->SetStartRelColor(cColor(1.0f, 1.0f, 0.8f, 1.0f));
			pEmb->SetMiddleRelColor(cColor(1.0f, 0.65f, 0.2f, 0.9f));
			pEmb->SetEndRelColor(cColor(0.5f, 0.1f, 0.0f, 0.0f));
			pEmb->SetMultiplyRGBWithAlpha(true);
		}
		// 3. Wispy Smoke
		if(cEntityWrapperParticleEmitter* pSmoke = MakeEmitter("Subtle_Smoke", kSmokeKeys, 4))
		{
			pSmoke->SetPosOffset(cVector3f(0.0f, 0.38f, 0.0f));
			pSmoke->SetMaxParticleNum(18);
			pSmoke->SetParticlesPerSecond(6.0f);
			pSmoke->SetRespawn(true);
			pSmoke->SetMinStartPos(cVector3f(-0.06f, 0.0f, -0.06f));
			pSmoke->SetMaxStartPos(cVector3f( 0.06f, 0.06f, 0.06f));
			pSmoke->SetMinStartVel(cVector3f(-0.12f, 0.45f, -0.12f));
			pSmoke->SetMaxStartVel(cVector3f( 0.12f, 0.78f,  0.12f));
			pSmoke->SetMinLifeSpan(1.6f);
			pSmoke->SetMaxLifeSpan(2.8f);
			pSmoke->SetMinStartSize(cVector2f(0.22f, 0.22f));
			pSmoke->SetMaxStartSize(cVector2f(0.36f, 0.36f));
			pSmoke->SetStartRelSize(0.5f);
			pSmoke->SetMiddleRelSize(1.5f);
			pSmoke->SetEndRelSize(2.6f);
			pSmoke->SetMinStartColor(cColor(0.25f, 0.24f, 0.24f, 0.28f));
			pSmoke->SetMaxStartColor(cColor(0.38f, 0.36f, 0.35f, 0.38f));
			pSmoke->SetStartRelColor(cColor(1, 1, 1, 0.0f));
			pSmoke->SetMiddleRelColor(cColor(1, 1, 1, 0.75f));
			pSmoke->SetMiddleRelColorTime(0.25f);
			pSmoke->SetMiddleRelColorLength(0.25f);
			pSmoke->SetEndRelColor(cColor(0.6f, 0.6f, 0.6f, 0.0f));
			pSmoke->SetUsePartSpin(true);
			pSmoke->SetMinSpinRange(-0.7f);
			pSmoke->SetMaxSpinRange(0.7f);
		}
		break;
	}
	case 1: // Floating Dust Motes
	{
		static const char* kDustKeys[] = { "dust", "mote", "orb", "smoke", "spark" };
		if(cEntityWrapperParticleEmitter* pDust = MakeEmitter("Dust_Motes", kDustKeys, 5))
		{
			pDust->SetMaxParticleNum(65);
			pDust->SetParticlesPerSecond(12.0f);
			pDust->SetRespawn(true);
			pDust->SetWarmUpTime(4.0f);
			pDust->SetWarmUpStepsPerSec(20);
			pDust->SetStartPosType(ePEStartPosType_Box);
			pDust->SetMinStartPos(cVector3f(-1.5f, 0.0f, -1.5f));
			pDust->SetMaxStartPos(cVector3f( 1.5f, 2.2f,  1.5f));
			pDust->SetMinStartVel(cVector3f(-0.07f, -0.04f, -0.07f));
			pDust->SetMaxStartVel(cVector3f( 0.07f,  0.05f,  0.07f));
			pDust->SetMinLifeSpan(3.5f);
			pDust->SetMaxLifeSpan(7.0f);
			pDust->SetMinStartSize(cVector2f(0.02f, 0.02f));
			pDust->SetMaxStartSize(cVector2f(0.055f, 0.055f));
			pDust->SetStartRelSize(0.5f);
			pDust->SetMiddleRelSize(1.0f);
			pDust->SetEndRelSize(0.4f);
			pDust->SetMinStartColor(cColor(0.82f, 0.85f, 0.92f, 0.35f));
			pDust->SetMaxStartColor(cColor(1.0f, 0.95f, 0.84f, 0.65f));
			pDust->SetStartRelColor(cColor(1, 1, 1, 0.0f));
			pDust->SetMiddleRelColor(cColor(1, 1, 1, 1.0f));
			pDust->SetMiddleRelColorTime(0.30f);
			pDust->SetMiddleRelColorLength(0.40f);
			pDust->SetEndRelColor(cColor(1, 1, 1, 0.0f));
			pDust->SetMultiplyRGBWithAlpha(true);
		}
		break;
	}
	case 2: // Steam / Mist Vent
	{
		static const char* kSteamKeys[] = { "steam", "smoke", "mist", "fog", "dust" };
		if(cEntityWrapperParticleEmitter* pSteam = MakeEmitter("Steam_Plume", kSteamKeys, 5))
		{
			pSteam->SetMaxParticleNum(45);
			pSteam->SetParticlesPerSecond(18.0f);
			pSteam->SetRespawn(true);
			pSteam->SetWarmUpTime(1.5f);
			pSteam->SetWarmUpStepsPerSec(25);
			pSteam->SetMinStartPos(cVector3f(-0.08f, 0.0f, -0.08f));
			pSteam->SetMaxStartPos(cVector3f( 0.08f, 0.08f, 0.08f));
			pSteam->SetMinStartVel(cVector3f(-0.22f, 1.15f, -0.22f));
			pSteam->SetMaxStartVel(cVector3f( 0.22f, 1.90f,  0.22f));
			pSteam->SetMinSpeedMultiply(0.97f);
			pSteam->SetMaxSpeedMultiply(0.99f);
			pSteam->SetMinLifeSpan(1.4f);
			pSteam->SetMaxLifeSpan(2.6f);
			pSteam->SetMinStartSize(cVector2f(0.24f, 0.24f));
			pSteam->SetMaxStartSize(cVector2f(0.42f, 0.42f));
			pSteam->SetStartRelSize(0.4f);
			pSteam->SetMiddleRelSize(1.8f);
			pSteam->SetMiddleRelSizeTime(0.35f);
			pSteam->SetMiddleRelSizeLength(0.25f);
			pSteam->SetEndRelSize(3.2f);
			pSteam->SetMinStartColor(cColor(0.75f, 0.80f, 0.84f, 0.35f));
			pSteam->SetMaxStartColor(cColor(0.92f, 0.95f, 0.98f, 0.55f));
			pSteam->SetStartRelColor(cColor(1, 1, 1, 0.0f));
			pSteam->SetMiddleRelColor(cColor(1, 1, 1, 0.9f));
			pSteam->SetMiddleRelColorTime(0.18f);
			pSteam->SetMiddleRelColorLength(0.28f);
			pSteam->SetEndRelColor(cColor(0.85f, 0.88f, 0.92f, 0.0f));
			pSteam->SetUsePartSpin(true);
			pSteam->SetMinSpinRange(-1.2f);
			pSteam->SetMaxSpinRange(1.2f);
		}
		break;
	}
	case 3: // Spark / Impact Burst (One-Shot with Gravity & Floor Bounce!)
	{
		static const char* kSparkKeys[] = { "spark", "fire", "orb", "dust" };
		SetShowFloor(true);
		if(cEntityWrapperParticleEmitter* pSparks = MakeEmitter("Spark_Burst", kSparkKeys, 4))
		{
			pSparks->SetPosOffset(cVector3f(0.0f, 1.1f, 0.0f));
			pSparks->SetMaxParticleNum(55);
			pSparks->SetParticlesPerSecond(600.0f);
			pSparks->SetRespawn(false);
			pSparks->SetDrawType(eEditorParticleEmitterType_Line);
			pSparks->SetUsesDirection(true);
			pSparks->SetStartVelType(ePEStartPosType_Sphere);
			pSparks->SetMinStartVelAngles(cVector2f(-70.0f, -180.0f));
			pSparks->SetMaxStartVelAngles(cVector2f( 70.0f,  180.0f));
			pSparks->SetMinStartVelSpeed(1.8f);
			pSparks->SetMaxStartVelSpeed(4.6f);
			pSparks->SetGravityType(ePEGravityType_Vector);
			pSparks->SetGravityAcc(cVector3f(0.0f, -7.8f, 0.0f));
			pSparks->SetCollides(true);
			pSparks->SetCollisionUpdateRate(30);
			pSparks->SetMinCollisionMax(2.0f);
			pSparks->SetMaxCollisionMax(4.0f);
			pSparks->SetMinBounceAmount(0.45f);
			pSparks->SetMaxBounceAmount(0.68f);
			pSparks->SetMinLifeSpan(0.7f);
			pSparks->SetMaxLifeSpan(1.6f);
			pSparks->SetMinStartSize(cVector2f(0.025f, 0.14f));
			pSparks->SetMaxStartSize(cVector2f(0.045f, 0.24f));
			pSparks->SetStartRelSize(1.0f);
			pSparks->SetMiddleRelSize(0.75f);
			pSparks->SetEndRelSize(0.10f);
			pSparks->SetMinStartColor(cColor(1.0f, 0.58f, 0.15f, 1.0f));
			pSparks->SetMaxStartColor(cColor(1.0f, 0.92f, 0.55f, 1.0f));
			pSparks->SetStartRelColor(cColor(1.0f, 1.0f, 0.9f, 1.0f));
			pSparks->SetMiddleRelColor(cColor(1.0f, 0.65f, 0.2f, 0.95f));
			pSparks->SetEndRelColor(cColor(0.8f, 0.18f, 0.02f, 0.0f));
			pSparks->SetMultiplyRGBWithAlpha(true);
		}
		break;
	}
	case 4: // Water Drip / Rain
	{
		static const char* kWaterKeys[] = { "water", "drop", "rain", "mist", "dust" };
		SetShowFloor(true);
		if(cEntityWrapperParticleEmitter* pRain = MakeEmitter("Water_Drops", kWaterKeys, 5))
		{
			pRain->SetPosOffset(cVector3f(0.0f, 2.8f, 0.0f));
			pRain->SetMaxParticleNum(70);
			pRain->SetParticlesPerSecond(48.0f);
			pRain->SetRespawn(true);
			pRain->SetDrawType(eEditorParticleEmitterType_Line);
			pRain->SetUsesDirection(true);
			pRain->SetMinStartPos(cVector3f(-1.4f, 0.0f, -1.4f));
			pRain->SetMaxStartPos(cVector3f( 1.4f, 0.2f,  1.4f));
			pRain->SetMinStartVel(cVector3f(-0.08f, -3.2f, -0.08f));
			pRain->SetMaxStartVel(cVector3f( 0.08f, -4.5f,  0.08f));
			pRain->SetGravityType(ePEGravityType_Vector);
			pRain->SetGravityAcc(cVector3f(0.0f, -5.5f, 0.0f));
			pRain->SetCollides(true);
			pRain->SetCollisionUpdateRate(20);
			pRain->SetMinCollisionMax(1.0f);
			pRain->SetMaxCollisionMax(1.0f);
			pRain->SetMinBounceAmount(0.15f);
			pRain->SetMaxBounceAmount(0.28f);
			pRain->SetMinLifeSpan(0.8f);
			pRain->SetMaxLifeSpan(1.3f);
			pRain->SetMinStartSize(cVector2f(0.015f, 0.18f));
			pRain->SetMaxStartSize(cVector2f(0.026f, 0.30f));
			pRain->SetMinStartColor(cColor(0.55f, 0.72f, 0.88f, 0.45f));
			pRain->SetMaxStartColor(cColor(0.82f, 0.90f, 0.98f, 0.70f));
			pRain->SetStartRelColor(cColor(1, 1, 1, 0.2f));
			pRain->SetMiddleRelColor(cColor(1, 1, 1, 0.9f));
			pRain->SetEndRelColor(cColor(0.7f, 0.85f, 1.0f, 0.0f));
			pRain->SetMultiplyRGBWithAlpha(true);
		}
		break;
	}
	case 5: // Eerie Shadow Wisps
	{
		static const char* kWispKeys[] = { "orb", "shadow", "smoke", "mist", "dust" };
		if(cEntityWrapperParticleEmitter* pWisp = MakeEmitter("Shadow_Wisps", kWispKeys, 5))
		{
			pWisp->SetMaxParticleNum(40);
			pWisp->SetParticlesPerSecond(16.0f);
			pWisp->SetRespawn(true);
			pWisp->SetWarmUpTime(2.0f);
			pWisp->SetWarmUpStepsPerSec(25);
			pWisp->SetStartPosType(ePEStartPosType_Sphere);
			pWisp->SetMinStartRadius(0.25f);
			pWisp->SetMaxStartRadius(0.65f);
			pWisp->SetMinStartVel(cVector3f(-0.15f, 0.25f, -0.15f));
			pWisp->SetMaxStartVel(cVector3f( 0.15f, 0.65f,  0.15f));
			pWisp->SetUseRevolution(true);
			pWisp->SetMinRevVel(cVector3f(0.0f, 1.6f, 0.0f));
			pWisp->SetMaxRevVel(cVector3f(0.0f, 2.8f, 0.0f));
			pWisp->SetUsePartSpin(true);
			pWisp->SetMinSpinRange(-1.5f);
			pWisp->SetMaxSpinRange(1.5f);
			pWisp->SetMinLifeSpan(1.6f);
			pWisp->SetMaxLifeSpan(2.8f);
			pWisp->SetMinStartSize(cVector2f(0.14f, 0.14f));
			pWisp->SetMaxStartSize(cVector2f(0.30f, 0.30f));
			pWisp->SetStartRelSize(0.35f);
			pWisp->SetMiddleRelSize(1.35f);
			pWisp->SetMiddleRelSizeTime(0.30f);
			pWisp->SetMiddleRelSizeLength(0.25f);
			pWisp->SetEndRelSize(0.10f);
			pWisp->SetMinStartColor(cColor(0.55f, 0.20f, 0.92f, 0.70f));
			pWisp->SetMaxStartColor(cColor(0.92f, 0.24f, 0.45f, 0.90f));
			pWisp->SetStartRelColor(cColor(1.0f, 0.8f, 1.0f, 0.0f));
			pWisp->SetMiddleRelColor(cColor(0.85f, 0.45f, 1.0f, 1.0f));
			pWisp->SetMiddleRelColorTime(0.22f);
			pWisp->SetMiddleRelColorLength(0.30f);
			pWisp->SetEndRelColor(cColor(0.25f, 0.05f, 0.35f, 0.0f));
			pWisp->SetMultiplyRGBWithAlpha(true);
		}
		break;
	}
	}

	mbEmittersUpdated = true;
	mbPaused = false;
	UpdateParticleSystem();
}

//-------------------------------------------------------------------------

void cParticleEditorWorld::SetShowFloor(bool abX)
{
	mbShowFloor = abX;
	mvWalls[0]->SetVisible(abX);
}

//-------------------------------------------------------------------------

void cParticleEditorWorld::SetShowWalls(bool abX)
{
	mbShowWalls = abX;
	for(size_t i=1;i<mvWalls.size();++i)
	{
		mvWalls[i]->SetVisible(abX);
	}
}

//-------------------------------------------------------------------------

void cParticleEditorWorld::SetBGColor(const cColor& aCol)
{
	mpWorld->SetSkyBoxColor(aCol);
	mpWorld->SetSkyBoxActive(true);
}

//-------------------------------------------------------------------------

cColor cParticleEditorWorld::GetBGColor()
{
	return mpWorld->GetSkyBoxColor();
}

//-------------------------------------------------------------------------

bool cParticleEditorWorld::CheckDataIsValid()
{
	if(mmapEntities.empty())
		return false;

	bool bRet = true;
	tEntityWrapperMapIt it = mmapEntities.begin();
	for(;it!=mmapEntities.end();++it)
	{
		cEntityWrapperParticleEmitter* pEmitter = (cEntityWrapperParticleEmitter*)it->second;
		if(cEditorHelper::LoadResourceFile(eEditorResourceType_Material, pEmitter->GetMaterial())==false)
		{
			bRet = false;
			break;
		}
	}

	return bRet;
}

//-------------------------------------------------------------------------

void cParticleEditorWorld::StepSimulation(float afTimeStep)
{
	if(mpTestPS == NULL || mpWorld == NULL || mpTestPS != mpWorld->GetParticleSystem("TestPS"))
		return;

	if(mbPaused)
	{
		mpTestPS->SetActive(false);
		return;
	}

	// Orbit motion preview (tests World vs Local particle trails on moving emitters!)
	if(mbOrbitMotion)
	{
		mfOrbitAngle += afTimeStep * mfSimSpeed * 1.65f;
		if(mfOrbitAngle > k2Pif) mfOrbitAngle -= k2Pif;
		cVector3f vOrbit(cosf(mfOrbitAngle) * 1.35f, 0.25f + sinf(mfOrbitAngle * 2.0f) * 0.22f, sinf(mfOrbitAngle) * 1.35f);
		mpTestPS->SetPosition(vOrbit);
	}

	if(cMath::Abs(mfSimSpeed - 1.0f) < 0.001f)
	{
		mpTestPS->SetActive(true);
	}
	else
	{
		// Custom slow-motion or fast-forward stepping (substepped for stability at 2x)
		float fScaled = afTimeStep * mfSimSpeed;
		int lSubSteps = (mfSimSpeed > 1.25f) ? 2 : 1;
		float fSubDt = fScaled / (float)lSubSteps;
		mpTestPS->SetActive(true);
		for(int s = 0; s < lSubSteps; ++s)
			mpTestPS->UpdateLogic(fSubDt);
		mpTestPS->SetActive(false);
	}
}

//-------------------------------------------------------------------------

void cParticleEditorWorld::OnEditorUpdate()
{
	if(mbPSDataUpdated || (mpTestPS != NULL && mpWorld->GetParticleSystem("TestPS") == NULL))
	{
		mbPSDataUpdated = false;
		if(mpTestData->GetFirstElement("ParticleEmitter") != NULL)
		{
			mpTestPS = mpWorld->CreateParticleSystem("TestPS", "TestPSData", mpTestData, 1);
			if(mpTestPS)
			{
				bool bEngineAutoStep = (!mbPaused && cMath::Abs(mfSimSpeed - 1.0f) < 0.001f);
				mpTestPS->SetActive(bEngineAutoStep);
				if(mbOrbitMotion)
				{
					cVector3f vOrbit(cosf(mfOrbitAngle) * 1.35f, 0.25f + sinf(mfOrbitAngle * 2.0f) * 0.22f, sinf(mfOrbitAngle) * 1.35f);
					mpTestPS->SetPosition(vOrbit);
				}
			}
		}
		else
		{
			mpTestPS = NULL;
		}
	}
}

//-------------------------------------------------------------------------

//-------------------------------------------------------------------------
//-------------------------------------------------------------------------
//-------------------------------------------------------------------------
//-------------------------------------------------------------------------
//-------------------------------------------------------------------------
