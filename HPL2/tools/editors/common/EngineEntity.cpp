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

#include "EngineEntity.h"

#include "EntityIcon.h"
#include "EntityWrapper.h"
#include "EditorWorld.h"

#include "EditorWindowViewport.h"
#include "EditorHelper.h"

#include <map>
#include <set>

//-----------------------------------------------------------------------

void iEngineEntity::SetMatrix(const cMatrixf& amtxX)
{
	if(mpEntity)
		mpEntity->SetWorldMatrix(amtxX);
}

const cMatrixf& iEngineEntity::GetWorldMatrix()
{
	return mpEntity->GetWorldMatrix();
}

//-----------------------------------------------------------------------

bool iEngineEntity::IsCulledByFrustum(cCamera* apCamera)
{
	cBoundingVolume* pBV = GetRenderBV();
	cFrustum* pFrustum = apCamera->GetFrustum();
	if(pBV)
		return (pFrustum->CollideBoundingVolume(pBV)!=eCollision_Outside)==false;
	
	return pFrustum->CollidePoint(mpParent->GetPosition())==false;
}

//-----------------------------------------------------------------------

bool iEngineEntity::IsInsideBoundingVolume(cBoundingVolume* apBV, cEditorWindowViewport* apViewport)
{
	cBoundingVolume* pBV = GetPickBV(apViewport);

	return cMath::CheckAABBIntersection(apBV->GetMin(), apBV->GetMax(), pBV->GetMin(), pBV->GetMax());
}

//-----------------------------------------------------------------------

bool iEngineEntity::CheckRayBoundingVolumeIntersect(cEditorWindowViewport* apViewport, cVector3f* apPos, float* apT)
{
	cBoundingVolume* pBV = GetPickBV(apViewport);

	return cMath::CheckAABBLineIntersection(pBV->GetMin(), pBV->GetMax(), apViewport->GetUnprojectedStart(), apViewport->GetUnprojectedEnd(), apPos, apT);
}

//-----------------------------------------------------------------------

bool iEngineEntity::Check2DBoxIntersect(cEditorWindowViewport* apViewport, const cRect2l& aBox)
{
	cRect2l rect;
	cFrustum* pFrustum = apViewport->GetCamera()->GetFrustum();
	cBoundingVolume* pBV = GetPickBV(apViewport);
	cMath::GetClipRectFromBV(rect,*pBV,pFrustum,apViewport->GetGuiViewportSizeInt(), pFrustum->GetFOV()*0.5f);

	return cMath::CheckRectIntersection(aBox, rect);
}

bool iEngineEntity::CheckRayIntersect(cEditorWindowViewport* apViewport, cVector3f* apPos, tVector3fVec* apTriangle, float* apT)
{
	return IsInsideBoundingVolume(apViewport->GetRayBV(), apViewport) &&
			CheckRayBoundingVolumeIntersect(apViewport, apPos, apT);
}


cBoundingVolume* iEngineEntity::GetRenderBV()
{
	if(mpEntity)
		return mpEntity->GetBoundingVolume(); 
	
	return NULL;
}
//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////
// MESH ENTITY - CONSTRUCTORS
//////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

float iEngineEntityMesh::mfDisabledCoverage = 0.5f;

//-----------------------------------------------------------------------

iEngineEntityMesh::iEngineEntityMesh(iEntityWrapper* apParent) : iEngineEntity(apParent), mpMesh(NULL)
{
}

iEngineEntityMesh::~iEngineEntityMesh()
{
	if(mpEntity)
	{
		cWorld* pWorld = mpParent->GetEditorWorld()->GetWorld();
		pWorld->DestroyMeshEntity((cMeshEntity*)mpEntity);
	}	
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////
// MESH ENTITY - PUBLIC METHODS
//////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void iEngineEntityMesh::SetUpMesh()
{
	cMeshEntity* pMeshEntity = GetMeshEntity();
	if(pMeshEntity==NULL){
		Error("Engine entity had a NULL MeshEntity during SetUpMesh\n");
		return;
	}

	for(int i=0;i<pMeshEntity->GetSubMeshEntityNum();++i)
	{
		cSubMeshEntity* pSubMeshEntity = pMeshEntity->GetSubMeshEntity(i);
        pSubMeshEntity->SetUserData(mpParent);
	}
}

bool iEngineEntityMesh::Create(const tString& asName)
{
	if(mpMesh==NULL) return false;

	cWorld* pWorld = mpParent->GetEditorWorld()->GetWorld();
	mpEntity = pWorld->CreateMeshEntity(asName, mpMesh);
	SetUpMesh();

	return IsCreated();
}

//-----------------------------------------------------------------------

bool iEngineEntityMesh::CheckRayIntersect(cEditorWindowViewport* apViewport, cVector3f* apPos, tVector3fVec* apTriangle, float* apT)
{
	if(iEngineEntity::CheckRayIntersect(apViewport, apPos, apTriangle, apT)==false)
		return false;

	return cEditorHelper::CheckRayMeshEntityIntersect(apViewport->GetUnprojectedStart(), apViewport->GetUnprojectedEnd(), 
														(cMeshEntity*)mpEntity, apPos, apTriangle, apT);
}

//-----------------------------------------------------------------------

void iEngineEntityMesh::Update()
{
	float fCoverage = mpParent->IsActive()? 1.0f : mfDisabledCoverage ;
	SetCoverage(fCoverage);
}

//-----------------------------------------------------------------------

void iEngineEntityMesh::UpdateVisibility()
{
	Update();
	((cMeshEntity*)mpEntity)->SetVisible(mpParent->IsVisible() && mpParent->IsCulledByClipPlanes()==false);
}

//-----------------------------------------------------------------------

void iEngineEntityMesh::Draw(cEditorWindowViewport* apViewport, cRendererCallbackFunctions* apFunctions, bool abIsSelected,	bool abIsActive, const cColor& aHighlightCol)
{
	if(abIsSelected==false)
		return;

	apFunctions->SetBlendMode(eMaterialBlendMode_Alpha);
	apFunctions->SetDepthTest(true);
	apFunctions->SetDepthWrite(false);

	cMeshEntity* pMeshEntity = GetMeshEntity();
	for(int i=0;i<pMeshEntity->GetSubMeshEntityNum();++i)
	{
		cSubMeshEntity* pSubMeshEntity = pMeshEntity->GetSubMeshEntity(i);
		apFunctions->SetMatrix(pSubMeshEntity->GetModelMatrix(NULL));
		apFunctions->DrawWireFrame(pSubMeshEntity->GetVertexBuffer(), aHighlightCol);
	}
	apFunctions->SetMatrix(NULL);
	apFunctions->SetBlendMode(eMaterialBlendMode_None);
	apFunctions->SetDepthTest(false);
}

//-----------------------------------------------------------------------

void iEngineEntityMesh::DrawProgram(cEditorWindowViewport* apViewport, cRendererCallbackFunctions* apFunctions, iGpuProgram* apProg, const cColor& aCol)
{
	apFunctions->SetBlendMode(eMaterialBlendMode_Alpha);
	apFunctions->SetDepthTest(true);
	apFunctions->SetDepthWrite(false);
	apFunctions->SetProgram(apProg);
	apFunctions->SetTextureRange(NULL, 0);

	cMeshEntity* pMeshEntity = GetMeshEntity();
	for(int i=0;i<pMeshEntity->GetSubMeshEntityNum();++i)
	{
		cSubMeshEntity* pSubMeshEntity = pMeshEntity->GetSubMeshEntity(i);
		apFunctions->SetMatrix(pSubMeshEntity->GetModelMatrix(NULL));
		apFunctions->SetVertexBuffer(pSubMeshEntity->GetVertexBuffer());
		apFunctions->GetLowLevelGfx()->SetColor(aCol);
		
		apFunctions->DrawCurrent();
	}
	apFunctions->SetMatrix(NULL);
	apFunctions->SetBlendMode(eMaterialBlendMode_None);
	apFunctions->SetDepthTest(false);
}

//-----------------------------------------------------------------------

void iEngineEntityMesh::SetCastShadows(bool abX)
{
	((cMeshEntity*)mpEntity)->SetRenderFlagBit(eRenderableFlag_ShadowCaster,abX);
}

//-----------------------------------------------------------------------

void iEngineEntityMesh::SetCoverage(float afX)
{
	((cMeshEntity*)mpEntity)->SetCoverageAmount(afX);
}

//-----------------------------------------------------------------------

bool iEngineEntityMesh::SetMaterial(const tString& asX)
{
	cMaterial* pMat = NULL;
	if(cEditorHelper::LoadResourceFile(eEditorResourceType_Material, asX,(void**) &pMat))
	{
		cMesh* pMesh = ((cMeshEntity*)mpEntity)->GetMesh();
		if(pMesh)
		{
			for(int i=0;i<pMesh->GetSubMeshNum();++i)
			{
				cSubMesh* pSubMesh = pMesh->GetSubMesh(i);
				pSubMesh->SetMaterial(pMat);
			}
		}

		return true;
	}

	return false;
}

//-----------------------------------------------------------------------

bool iEngineEntityMesh::SetCustomMaterial(const tString& asX, bool abDelete)
{
	cMaterial* pMat = NULL;
	if(cEditorHelper::LoadResourceFile(eEditorResourceType_Material, asX,(void**) &pMat))
	{
		cMeshEntity* pMeshEnt = ((cMeshEntity*)mpEntity);
		if(pMeshEnt)
		{
			for(int i=0;i<pMeshEnt->GetSubMeshEntityNum();++i)
			{
				cSubMeshEntity* pSubMeshEnt = pMeshEnt->GetSubMeshEntity(i);
				pSubMeshEnt->SetCustomMaterial(pMat, abDelete);
			}
		}

		return true;
	}

	return false;
}

//-----------------------------------------------------------------------

bool iEngineEntityMesh::SetCustomMaterial(cMaterial* apMat, bool abDelete)
{
	cMeshEntity* pMeshEnt = GetMeshEntity();
	if(pMeshEnt==NULL)
		return false;

	{
		cSubMeshEntity* pSubMeshEntity = pMeshEnt->GetSubMeshEntity(0);
		if(pSubMeshEntity->GetCustomMaterial()==apMat)
			return false;
	}
	for(int i=0;i<pMeshEnt->GetSubMeshEntityNum();++i)
	{
		cSubMeshEntity* pSubMeshEnt = pMeshEnt->GetSubMeshEntity(i);
		pSubMeshEnt->SetCustomMaterial(apMat, abDelete);
	}
	return true;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////
// LOADED MESH ENTITY - CONSTRUCTORS
//////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cEngineEntityLoadedMesh::cEngineEntityLoadedMesh(iEntityWrapper* apParent, const tString& asFilename) : iEngineEntityMesh(apParent)
{
	iEditorWorld* pWorld = mpParent->GetEditorWorld();

	cMesh *pMesh = pWorld->GetEditor()->GetEngine()->GetResources()->GetMeshManager()->CreateMesh(asFilename);
	SetMesh(pMesh);
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////
// LOADED MESH AGGREGATE ENTITY - CONSTRUCTORS
//////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cEngineEntityLoadedMeshAggregate::cEngineEntityLoadedMeshAggregate(iEntityWrapper* apParent, const tString& asFilename) : iEngineEntityMesh(apParent)
{
	msFilename = asFilename;
	mbLightsActive = true;
	mbParticleSystemsActive = true;
	mbBillboardsActive = true;
	mbSwingDoorDataLoaded = false;
	mfSwingDoorOpenAmount = 0.0f;
}

cEngineEntityLoadedMeshAggregate::~cEngineEntityLoadedMeshAggregate()
{
	cWorld* pWorld = mpParent->GetEditorWorld()->GetWorld();
	for(int i=0;i<(int)mvLights.size();++i)
		pWorld->DestroyLight(mvLights[i]);
	for(int i=0;i<(int)mvBillboards.size();++i)
		pWorld->DestroyBillboard(mvBillboards[i]);
	for(int i=0;i<(int)mvParticleSystems.size();++i)
		pWorld->DestroyParticleSystem(mvParticleSystems[i]);
	for(int i=0;i<(int)mvSounds.size();++i)
		pWorld->DestroySoundEntity(mvSounds[i]);	
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////
// MESH AGGREGATE ENTITY - PUBLIC METHODS
//////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

bool cEngineEntityLoadedMeshAggregate::Create(const tString& asName)
{
	iEditorWorld* pWorld = mpParent->GetEditorWorld();
	cEditorEntityLoader* pLoader = pWorld->GetEditor()->GetEngineEntityLoader();

	mpEntity = pLoader->LoadEntFile(mpParent->GetID(), asName, msFilename, pWorld->GetWorld(), false, true, true, false, true);
	mvLights = pLoader->GetLights();
	mvBillboards = pLoader->GetBillboards();
	mvParticleSystems = pLoader->GetParticleSystems();
	mvSounds = pLoader->GetSounds();

	for(int i=0;i<(int)mvLights.size();++i)
		mpEntity->AddChild(mvLights[i]);
	for(int i=0;i<(int)mvBillboards.size();++i)
		mpEntity->AddChild(mvBillboards[i]);
	for(int i=0;i<(int)mvParticleSystems.size();++i)
		mpEntity->AddChild(mvParticleSystems[i]);
	for(int i=0;i<(int)mvSounds.size();++i)
		mpEntity->AddChild(mvSounds[i]);

	SetUpMesh();

	// Capture closed-state base local matrices of every submesh for live SwingDoor OpenAmount preview
	mvBaseSubMeshMatrices.clear();
	mvSwingDoorHinges.clear();
	mbSwingDoorDataLoaded = false;
	cMeshEntity* pMeshEnt = GetMeshEntity();
	if(pMeshEnt)
	{
		int lSubNum = pMeshEnt->GetSubMeshEntityNum();
		mvBaseSubMeshMatrices.reserve(lSubNum);
		for(int i = 0; i < lSubNum; ++i)
			mvBaseSubMeshMatrices.push_back(pMeshEnt->GetSubMeshEntity(i)->GetLocalMatrix());
	}

	if(mfSwingDoorOpenAmount > 0.0f)
		ApplySwingDoorOpenAmount();

	return IsCreated();
}

//-----------------------------------------------------------------------

static void CollectEntChildSubMeshIDsRec(int alID,
										 const std::map<int, std::vector<int> >& amapChildren,
										 const std::map<int, tString>& amapSubMeshNames,
										 std::set<int>& asetVisited,
										 std::vector<tString>& avOutNames)
{
	if(asetVisited.count(alID))
		return;
	asetVisited.insert(alID);

	std::map<int, tString>::const_iterator itSub = amapSubMeshNames.find(alID);
	if(itSub != amapSubMeshNames.end())
		avOutNames.push_back(itSub->second);

	std::map<int, std::vector<int> >::const_iterator itCh = amapChildren.find(alID);
	if(itCh == amapChildren.end())
		return;

	for(size_t i = 0; i < itCh->second.size(); ++i)
		CollectEntChildSubMeshIDsRec(itCh->second[i], amapChildren, amapSubMeshNames, asetVisited, avOutNames);
}

void cEngineEntityLoadedMeshAggregate::LoadSwingDoorHingePreviewData()
{
	if(mbSwingDoorDataLoaded)
		return;
	mbSwingDoorDataLoaded = true;
	mvSwingDoorHinges.clear();

	cMeshEntity* pMeshEnt = GetMeshEntity();
	if(pMeshEnt == NULL || msFilename.empty() || mpParent == NULL)
		return;

	cResources* pRes = mpParent->GetEditorWorld()->GetEditor()->GetEngine()->GetResources();
	if(pRes == NULL)
		return;

	iXmlDocument* pDoc = pRes->LoadXmlDocument(msFilename);
	if(pDoc == NULL)
		return;

	cXmlElement* pModelData = pDoc->GetFirstElement("ModelData");
	if(pModelData)
	{
		// Map SubMesh unique ID -> SubMesh Name, and Body/SubMesh ID -> Child IDs
		std::map<int, tString> mapSubMeshIdToName;
		std::map<int, std::vector<int> > mapChildren;

		cXmlElement* pMeshElem = pModelData->GetFirstElement("Mesh");
		if(pMeshElem)
		{
			cXmlNodeListIterator itSub = pMeshElem->GetChildIterator();
			while(itSub.HasNext())
			{
				cXmlElement* pSubEl = itSub.Next()->ToElement();
				if(pSubEl == NULL) continue;
				int lID = pSubEl->GetAttributeInt("ID", -1);
				if(lID < 0) lID = pSubEl->GetAttributeInt("SubMeshID", -1);
				tString sName = pSubEl->GetAttributeString("Name", "");
				if(lID >= 0 && sName.empty() == false)
					mapSubMeshIdToName[lID] = sName;

				cXmlElement* pChEl = pSubEl->GetFirstElement("Children");
				if(pChEl && lID >= 0)
				{
					cXmlNodeListIterator itC = pChEl->GetChildIterator();
					while(itC.HasNext())
					{
						cXmlElement* pChild = itC.Next()->ToElement();
						if(pChild && pChild->GetValue() == "Child")
							mapChildren[lID].push_back(pChild->GetAttributeInt("ID", -1));
					}
				}
			}
		}

		cXmlElement* pBodiesElem = pModelData->GetFirstElement("Bodies");
		if(pBodiesElem)
		{
			cXmlNodeListIterator itBody = pBodiesElem->GetChildIterator();
			while(itBody.HasNext())
			{
				cXmlElement* pBodyEl = itBody.Next()->ToElement();
				if(pBodyEl == NULL) continue;
				int lBodyID = pBodyEl->GetAttributeInt("ID", -1);
				cXmlElement* pChEl = pBodyEl->GetFirstElement("Children");
				if(pChEl && lBodyID >= 0)
				{
					cXmlNodeListIterator itC = pChEl->GetChildIterator();
					while(itC.HasNext())
					{
						cXmlElement* pChild = itC.Next()->ToElement();
						if(pChild && pChild->GetValue() == "Child")
							mapChildren[lBodyID].push_back(pChild->GetAttributeInt("ID", -1));
					}
				}
			}
		}

		// Parse all JointHinge elements (matches LuxProp_SwingDoor::OnSetupAfterLoad + SetupDoorPhysics)
		cXmlElement* pJointsElem = pModelData->GetFirstElement("Joints");
		if(pJointsElem)
		{
			cXmlNodeListIterator itJoint = pJointsElem->GetChildIterator();
			while(itJoint.HasNext())
			{
				cXmlElement* pJEl = itJoint.Next()->ToElement();
				if(pJEl == NULL || pJEl->GetValue() != "JointHinge")
					continue;

				int lChildBodyID = pJEl->GetAttributeInt("ConnectedChildBodyID", -1);
				float fMaxAngleDeg = pJEl->GetAttributeFloat("MaxAngle", 0.0f);
				cVector3f vPivot = pJEl->GetAttributeVector3f("WorldPos", cVector3f(0.0f));
				cVector3f vPinDir = pJEl->GetAttributeVector3f("PinDir", cVector3f(0.0f));
				if(vPinDir.SqrLength() < 0.0001f)
				{
					cVector3f vRot = pJEl->GetAttributeVector3f("Rotation", cVector3f(0.0f));
					cMatrixf mtxOrient = cMath::MatrixRotate(vRot, eEulerRotationOrder_XYZ).GetTranspose();
					vPinDir = mtxOrient.GetUp();
				}
				if(vPinDir.SqrLength() < 0.0001f)
					vPinDir = cVector3f(0.0f, 1.0f, 0.0f);
				else
					vPinDir.Normalize();

				std::set<int> setVisited;
				std::vector<tString> vSubNames;
				if(lChildBodyID >= 0)
					CollectEntChildSubMeshIDsRec(lChildBodyID, mapChildren, mapSubMeshIdToName, setVisited, vSubNames);

				sSwingDoorHingePreview hinge;
				hinge.mvPivot = vPivot;
				hinge.mvPinDir = vPinDir;
				hinge.mfMaxAngleRad = cMath::ToRad(fMaxAngleDeg);

				for(size_t s = 0; s < vSubNames.size(); ++s)
				{
					for(int idx = 0; idx < pMeshEnt->GetSubMeshEntityNum(); ++idx)
					{
						if(pMeshEnt->GetSubMeshEntity(idx)->GetSubMesh()->GetName() == vSubNames[s])
						{
							hinge.mvSubMeshIndices.push_back(idx);
							break;
						}
					}
				}

				if(hinge.mvSubMeshIndices.empty() == false)
					mvSwingDoorHinges.push_back(hinge);
			}
		}
	}

	pRes->DestroyXmlDocument(pDoc);
}

//-----------------------------------------------------------------------

void cEngineEntityLoadedMeshAggregate::SetSwingDoorOpenAmount(float afOpenAmount)
{
	mfSwingDoorOpenAmount = afOpenAmount;
	ApplySwingDoorOpenAmount();
}

//-----------------------------------------------------------------------

void cEngineEntityLoadedMeshAggregate::ApplySwingDoorOpenAmount()
{
	cMeshEntity* pMeshEnt = GetMeshEntity();
	if(pMeshEnt == NULL || mvBaseSubMeshMatrices.empty())
		return;

	int lSubNum = pMeshEnt->GetSubMeshEntityNum();
	if(lSubNum != (int)mvBaseSubMeshMatrices.size())
		return;

	// Restore closed-state local transforms first
	for(int i = 0; i < lSubNum; ++i)
		pMeshEnt->GetSubMeshEntity(i)->SetMatrix(mvBaseSubMeshMatrices[i]);

	float fOpen = cMath::Clamp(mfSwingDoorOpenAmount, 0.0f, 1.0f);
	if(fOpen > 0.0001f)
	{
		LoadSwingDoorHingePreviewData();

		for(size_t h = 0; h < mvSwingDoorHinges.size(); ++h)
		{
			const sSwingDoorHingePreview& hinge = mvSwingDoorHinges[h];
			float fWantedAngle = hinge.mfMaxAngleRad * fOpen;
			if(cMath::Abs(fWantedAngle) < 0.00001f)
				continue;

			// Exact same rotation formula as Amnesia's cLuxProp_SwingDoor::SetupDoorPhysics
			cQuaternion qRotation;
			qRotation.FromAngleAxis(-fWantedAngle, hinge.mvPinDir);
			cMatrixf mtxRotation = cMath::MatrixQuaternion(qRotation);

			for(size_t k = 0; k < hinge.mvSubMeshIndices.size(); ++k)
			{
				int idx = hinge.mvSubMeshIndices[k];
				if(idx < 0 || idx >= lSubNum) continue;

				const cMatrixf& mtxBase = mvBaseSubMeshMatrices[idx];
				cMatrixf mtxLocal = mtxBase;
				mtxLocal.SetTranslation(mtxBase.GetTranslation() - hinge.mvPivot);
				mtxLocal = cMath::MatrixMul(mtxRotation, mtxLocal);
				mtxLocal.SetTranslation(mtxLocal.GetTranslation() + hinge.mvPivot);
				pMeshEnt->GetSubMeshEntity(idx)->SetMatrix(mtxLocal);
			}
		}
	}

	pMeshEnt->SetTransformUpdated(true);
}

//-----------------------------------------------------------------------

void cEngineEntityLoadedMeshAggregate::Update()
{
	iEngineEntityMesh::Update();

	bool bActive = mpParent->IsActive();
	bool bVisible = mpParent->IsVisible();
	iEditorWorld* pWorld = mpParent->GetEditorWorld();
	bool bLightsVisible = pWorld->GetTypeVisibility(eEditorEntityType_Light);
	bool bPSVisible = pWorld->GetTypeVisibility(eEditorEntityType_ParticleSystem);

	for(int i=0;i<(int)mvLights.size();++i)
		mvLights[i]->SetVisible(mbLightsActive && bLightsVisible && bActive && bVisible);
	for(int i=0;i<(int)mvParticleSystems.size();++i)
		mvParticleSystems[i]->SetVisible(mbParticleSystemsActive && bPSVisible && bActive && bVisible);
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////
// GENERATED MESH ENTITY - CONSTRUCTORS
//////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cEngineEntityGeneratedMesh::cEngineEntityGeneratedMesh(iEntityWrapper* apParent, cMesh* apMesh) : iEngineEntityMesh(apParent)
{
	SetMesh(apMesh);
}

bool cEngineEntityGeneratedMesh::ReCreate(cMesh* apMesh)
{
	cWorld* pWorld = mpParent->GetEditorWorld()->GetWorld();
	tString sName; 
	if(mpEntity)
	{
		sName = mpEntity->GetName();
		pWorld->DestroyMeshEntity((cMeshEntity*)mpEntity);
		mpEntity = NULL;
	}

	SetMesh(apMesh);

	return Create(sName);
}

iVertexBuffer* cEngineEntityGeneratedMesh::GetVertexBuffer()
{
	return mpMesh->GetSubMesh(0)->GetVertexBuffer();
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////
// ICON ENTITY BASE - CONSTRUCTORS
//////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------


iIconEntity::iIconEntity(iEntityWrapper* apParent, const tString& asIconFile) : iEngineEntity(apParent)
{
	mpIcon = hplNew(cEntityIcon,(apParent, asIconFile));
}

iIconEntity::~iIconEntity()
{
	if(mpIcon)
		hplDelete(mpIcon);
}

bool iIconEntity::Create(const tString& asName)
{
	return true;
}

cBoundingVolume* iIconEntity::GetPickBV(cEditorWindowViewport* apViewport)
{
	if(mpIcon)
		return mpIcon->GetPickBV(apViewport);
	
	return NULL;
}

bool iIconEntity::Check2DBoxIntersect(cEditorWindowViewport* apViewport, const cRect2l& aBox)
{
	return mpIcon && mpIcon->Check2DBoxIntersect(apViewport, aBox);
}

bool iIconEntity::CheckRayIntersect(cEditorWindowViewport* apViewport, cVector3f* apPos, tVector3fVec* apTriangle, float* apT)
{
	return mpIcon && mpIcon->CheckRayIntersect(apViewport, apPos, apTriangle, apT);
}

void iIconEntity::Draw(cEditorWindowViewport* apViewport, 
					  cRendererCallbackFunctions* apFunctions, 
					  bool abIsSelected,
					  bool abIsActive,
					  const cColor& aHighlightCol)
{
	if(mpIcon) mpIcon->DrawIcon(apViewport, apFunctions, NULL, abIsSelected, mpParent->GetPosition(), mpParent->IsActive());
}

