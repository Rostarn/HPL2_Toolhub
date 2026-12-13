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

#include "EditorWindowEntityEditBoxArea.h"

#include "EntityWrapperArea.h"

#include "EditorEditModeSelect.h"
#include "EditorEditModeAreas.h"

#include "EditorAction.h"
#include "EditorActionEntity.h"
#include "EditorActionArea.h"
#include "EditorWorld.h"

#include <cmath>
#include <random>
#include <set>

//----------------------------------------------------------------------------

namespace
{
	static int glLastPathNodeCount = 8;
	static bool gbLastPlaceOnFloor = true;

	static std::mt19937& GetPathNodeRng()
	{
		static std::random_device sRd;
		static std::mt19937 sGen(sRd());
		return sGen;
	}

	static float RandUnitSigned()
	{
		static std::uniform_real_distribution<float> sDist(-1.0f, 1.0f);
		return sDist(GetPathNodeRng());
	}

	static tString NextUniquePathNodeName(iEditorWorld* apWorld, std::set<tString>& asetReserved, int& alNextHint)
	{
		while(true)
		{
			tString sCand = "PathNodeArea_" + cString::ToString(alNextHint++);
			if(asetReserved.find(sCand) == asetReserved.end() && apWorld->IsNameAvailable(sCand))
			{
				asetReserved.insert(sCand);
				return sCand;
			}
		}
	}
}

//----------------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////////

//----------------------------------------------------------------------------

cEditorWindowEntityEditBoxArea::cEditorWindowEntityEditBoxArea(cEditorEditModeSelect* apEditMode, cEntityWrapperArea* apArea) : cEditorWindowEntityEditBoxUserDefinedEntity(apEditMode, apArea)
{
	mpEntity = apArea;
	mpGPathNodeGen = NULL;
	mpLPathNodeCount = NULL;
	mpInpNodeCount = NULL;
	mpInpPlaceOnFloor = NULL;
	mpBPlaceNodes = NULL;
	mpBRandomizeNodes = NULL;
	mpBClearNodes = NULL;
}

//----------------------------------------------------------------------------

cEditorWindowEntityEditBoxArea::~cEditorWindowEntityEditBoxArea()
{
}

//----------------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////////

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxArea::Create()
{
	mpTabGeneral = mpTabs->AddTab(_W("General"));
	mpTabArea = mpTabs->AddTab(_W("Area"));

	////////////////////////////////////////
	// Properties in Tab 'General'
	AddPropertyName(mpTabGeneral);
	AddPropertyActive(mpTabGeneral);
	AddPropertyPosition(mpTabGeneral);
	AddPropertyRotation(mpTabGeneral);
	AddPropertyScale(mpTabGeneral);

	mpInpScale->SetLabel(_W("Size"));

	cVector3f vPos = cVector3f(10,10,0.1f);
	////////////////////////////////////////
	//
	mpInpType = CreateInputEnum(vPos, _W("Type"), "", tWStringList(), mpTabGeneral);
	cEditorEditModeAreas* pEditMode = (cEditorEditModeAreas*)mpEditor->GetEditMode("Areas");
	for(int i=0;i<pEditMode->GetTypeNum();++i)
	{
		cEntityWrapperTypeArea* pType = (cEntityWrapperTypeArea*)pEditMode->GetType(i);
		tWString sTypeName = cString::To16Char(pType->GetAreaType());
		mpInpType->AddValue(sTypeName);
	}
	vPos.y += mpInpType->GetSize().y + 5;

	mpInpName->SetPosition(vPos);
	vPos.y += mpInpName->GetSize().y+5;
	mpInpActive->SetPosition(vPos);
	vPos.y += mpInpActive->GetSize().y+5;
	mpInpPosition->SetPosition(vPos);
	vPos.y += mpInpPosition->GetSize().y+5;
	mpInpRotation->SetPosition(vPos);
	vPos.y += mpInpRotation->GetSize().y+5;
	mpInpScale->SetPosition(vPos);
	vPos.y += mpInpScale->GetSize().y+5;


	mpInpMesh = CreateInputFile(vPos, _W("Mesh"), "", mpTabGeneral);
	mpInpMesh->SetBrowserType(eEditorResourceType_Model);

	if(mpEntity && mpEntity->GetAreaType() == "PathNode_Area")
	{
		vPos.y += mpInpMesh->GetSize().y + 12;
		AddPathNodeGeneratorControls(mpTabGeneral, vPos);
	}

    ////////////////////////////////////////
	// Properties in Tab 'Specific'
	AddInputs(mpTabArea, cVector3f(15,30,0.1f));
}

//----------------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////////
// PROTECTED METHODS
//////////////////////////////////////////////////////////////////////////////

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxArea::AddPathNodeGeneratorControls(cWidgetTab* apParentTab, const cVector3f& avPos)
{
	mpGPathNodeGen = mpSet->CreateWidgetGroup(cVector3f(6, avPos.y, 0.1f), cVector2f(172, 158), _W("PathNode Generator"), apParentTab);

	mpLPathNodeCount = mpSet->CreateWidgetLabel(cVector3f(8, 12, 0.1f), cVector2f(156, 16), _W("Nodes inside: 0"), mpGPathNodeGen);
	mpLPathNodeCount->SetDefaultFontSize(11.5f);
	mpLPathNodeCount->SetDefaultFontColor(cColor(0.30f, 0.88f, 0.80f, 1.0f));

	mpInpNodeCount = CreateInputNumber(cVector3f(8, 30, 0.1f), _W("Node Count (1-25)"), "", mpGPathNodeGen, 68, 1.0f);
	mpInpNodeCount->SetLowerBound(true, 1.0f);
	mpInpNodeCount->SetUpperBound(true, 25.0f);
	mpInpNodeCount->SetDecimals(0);
	mpInpNodeCount->SetValue((float)glLastPathNodeCount, false);

	mpInpPlaceOnFloor = CreateInputBool(cVector3f(8, 68, 0.1f), _W("Place on Floor"), "", mpGPathNodeGen);
	mpInpPlaceOnFloor->SetValue(gbLastPlaceOnFloor, false);

	mpBPlaceNodes = mpSet->CreateWidgetButton(cVector3f(8, 90, 0.1f), cVector2f(156, 26), _W("Place PathNodes"), mpGPathNodeGen);
	mpBPlaceNodes->SetDefaultFontSize(12.5f);
	mpBPlaceNodes->SetToolTipEnabled(true);
	mpBPlaceNodes->SetToolTip(_W("Scatter the chosen number of PathNodes inside this area"));
	mpBPlaceNodes->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(PathNodeGen_OnPressed));

	mpBRandomizeNodes = mpSet->CreateWidgetButton(cVector3f(8, 120, 0.1f), cVector2f(102, 26), _W("Randomize"), mpGPathNodeGen);
	mpBRandomizeNodes->SetDefaultFontSize(12.0f);
	mpBRandomizeNodes->SetToolTipEnabled(true);
	mpBRandomizeNodes->SetToolTip(_W("Randomize positions of all PathNodes inside this area"));
	mpBRandomizeNodes->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(PathNodeGen_OnPressed));

	mpBClearNodes = mpSet->CreateWidgetButton(cVector3f(114, 120, 0.1f), cVector2f(50, 26), _W("Clear"), mpGPathNodeGen);
	mpBClearNodes->SetDefaultFontSize(12.0f);
	mpBClearNodes->SetToolTipEnabled(true);
	mpBClearNodes->SetToolTip(_W("Remove all PathNodes inside this area"));
	mpBClearNodes->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(PathNodeGen_OnPressed));

	UpdatePathNodeGeneratorUI();
}

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxArea::UpdatePathNodeGeneratorUI()
{
	if(mpEntity == NULL)
		return;

	bool bIsPathNodeArea = (mpEntity->GetAreaType() == "PathNode_Area");
	if(bIsPathNodeArea && mpGPathNodeGen == NULL && mpTabGeneral && mpInpMesh)
	{
		cVector3f vPos = mpInpMesh->GetPosition();
		vPos.y += mpInpMesh->GetSize().y + 12;
		AddPathNodeGeneratorControls(mpTabGeneral, vPos);
		return;
	}
	if(mpGPathNodeGen == NULL)
		return;

	mpGPathNodeGen->SetVisible(bIsPathNodeArea);
	mpGPathNodeGen->SetEnabled(bIsPathNodeArea);

	if(bIsPathNodeArea && mpLPathNodeCount)
	{
		std::vector<iEntityWrapper*> vNodes;
		CollectContainedPathNodes(vNodes);
		mpLPathNodeCount->SetText(_W("Nodes inside: ") + cString::ToStringW((int)vNodes.size()));
		if(mpBClearNodes)
			mpBClearNodes->SetEnabled(vNodes.empty() == false);
	}
}

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxArea::CollectContainedPathNodes(std::vector<iEntityWrapper*>& avOutNodes)
{
	avOutNodes.clear();
	if(mpEntity == NULL)
		return;

	iEditorWorld* pWorld = mpEditor->GetEditorWorld();
	if(pWorld == NULL)
		return;

	cVector3f vAreaPos = mpEntity->GetPosition();
	cMatrixf mtxRot = cMath::MatrixRotate(mpEntity->GetRotation(), eEulerRotationOrder_XYZ);
	cMatrixf mtxInvRot = cMath::MatrixInverse(mtxRot);
	cVector3f vScale = mpEntity->GetScale();
	cVector3f vHalf(fabsf(vScale.x) * 0.5f, fabsf(vScale.y) * 0.5f, fabsf(vScale.z) * 0.5f);
	const float fEps = 0.06f;

	tEntityWrapperMap& mapEnts = pWorld->GetEntities();
	for(tEntityWrapperMapIt it = mapEnts.begin(); it != mapEnts.end(); ++it)
	{
		iEntityWrapper* pEnt = it->second;
		if(pEnt == NULL || pEnt == mpEntity || pEnt->GetTypeID() != eEditorEntityType_Area)
			continue;

		cEntityWrapperArea* pArea = (cEntityWrapperArea*)pEnt;
		if(pArea->GetAreaType() != "PathNode")
			continue;

		cVector3f vLocal = cMath::MatrixMul(mtxInvRot, pEnt->GetPosition() - vAreaPos);
		if(fabsf(vLocal.x) <= vHalf.x + fEps &&
		   fabsf(vLocal.y) <= vHalf.y + fEps &&
		   fabsf(vLocal.z) <= vHalf.z + fEps)
		{
			avOutNodes.push_back(pEnt);
		}
	}
}

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxArea::GenerateScatteredPositions(int alCount, bool abOnFloor, std::vector<cVector3f>& avOutPositions)
{
	avOutPositions.clear();
	if(mpEntity == NULL || alCount <= 0)
		return;

	cVector3f vAreaPos = mpEntity->GetPosition();
	cMatrixf mtxRot = cMath::MatrixRotate(mpEntity->GetRotation(), eEulerRotationOrder_XYZ);
	cVector3f vScale = mpEntity->GetScale();
	cVector3f vHalf(fabsf(vScale.x) * 0.5f, fabsf(vScale.y) * 0.5f, fabsf(vScale.z) * 0.5f);

	// Keep a slight margin from the area boundary so enemies don't hug/clip walls
	float fMarginX = cMath::Min(0.35f, vHalf.x * 0.22f);
	float fMarginZ = cMath::Min(0.35f, vHalf.z * 0.22f);
	float fRangeX = cMath::Max(0.0f, vHalf.x - fMarginX);
	float fRangeZ = cMath::Max(0.0f, vHalf.z - fMarginZ);

	float fLocalY = abOnFloor ? (-vHalf.y + cMath::Min(0.25f, vHalf.y)) : 0.0f;

	// Mitchell's best-candidate sampling: truly random yet well-distributed without clumping
	std::vector<cVector3f> vLocalPoints;
	vLocalPoints.reserve(alCount);

	const int lCandidatesPerNode = 18;
	for(int i = 0; i < alCount; ++i)
	{
		cVector3f vBest(RandUnitSigned() * fRangeX, fLocalY, RandUnitSigned() * fRangeZ);
		if(vLocalPoints.empty() == false)
		{
			float fBestMinDistSqr = -1.0f;
			for(int c = 0; c < lCandidatesPerNode; ++c)
			{
				cVector3f vCand(RandUnitSigned() * fRangeX, fLocalY, RandUnitSigned() * fRangeZ);
				float fNearestSqr = 1e30f;
				for(size_t j = 0; j < vLocalPoints.size(); ++j)
				{
					float dx = vCand.x - vLocalPoints[j].x;
					float dz = vCand.z - vLocalPoints[j].z;
					float d2 = dx * dx + dz * dz;
					if(d2 < fNearestSqr) fNearestSqr = d2;
				}
				if(fNearestSqr > fBestMinDistSqr)
				{
					fBestMinDistSqr = fNearestSqr;
					vBest = vCand;
				}
			}
		}
		vLocalPoints.push_back(vBest);
	}

	avOutPositions.reserve(alCount);
	for(int i = 0; i < alCount; ++i)
		avOutPositions.push_back(vAreaPos + cMath::MatrixMul(mtxRot, vLocalPoints[i]));
}

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxArea::PlaceNewPathNodes()
{
	if(mpEntity == NULL)
		return;

	cEditorEditModeAreas* pAreaMode = (cEditorEditModeAreas*)mpEditor->GetEditMode("Areas");
	if(pAreaMode == NULL)
		return;

	cEntityWrapperTypeArea* pPathNodeType = NULL;
	for(int i = 0; i < pAreaMode->GetTypeNum(); ++i)
	{
		cEntityWrapperTypeArea* pType = (cEntityWrapperTypeArea*)pAreaMode->GetType(i);
		if(pType && pType->GetAreaType() == "PathNode")
		{
			pPathNodeType = pType;
			break;
		}
	}
	if(pPathNodeType == NULL)
		return;

	int lCount = mpInpNodeCount ? (int)floorf(mpInpNodeCount->GetValue() + 0.5f) : glLastPathNodeCount;
	if(lCount < 1) lCount = 1;
	if(lCount > 25) lCount = 25;
	glLastPathNodeCount = lCount;

	bool bOnFloor = mpInpPlaceOnFloor ? mpInpPlaceOnFloor->GetValue() : gbLastPlaceOnFloor;
	gbLastPlaceOnFloor = bOnFloor;

	iEditorWorld* pWorld = mpEditor->GetEditorWorld();
	cEditorActionCompoundAction* pCompound = hplNew(cEditorActionCompoundAction, ("Place PathNodes"));

	// Replace any existing PathNodes inside this area cleanly
	std::vector<iEntityWrapper*> vExisting;
	CollectContainedPathNodes(vExisting);
	std::set<tString> setReservedNames;
	if(vExisting.empty() == false)
	{
		tIntList lstExistingIDs;
		for(size_t i = 0; i < vExisting.size(); ++i)
			lstExistingIDs.push_back(vExisting[i]->GetID());
		pCompound->AddAction(hplNew(cEditorActionEntityDelete, (pWorld, mpEditor->GetSelection(), lstExistingIDs)));
	}

	std::vector<cVector3f> vPositions;
	GenerateScatteredPositions(lCount, bOnFloor, vPositions);

	int lNameHint = 1;
	cVector3f vDefaultSize = pPathNodeType->GetDefaultSize();
	for(int i = 0; i < (int)vPositions.size(); ++i)
	{
		iEntityWrapperData* pData = pPathNodeType->CreateData();
		if(pData == NULL) continue;

		pData->SetID(pWorld->GetFreeID());
		pData->SetName(NextUniquePathNodeName(pWorld, setReservedNames, lNameHint));
		pData->SetVec3f(eObjVec3f_Position, vPositions[i]);
		pData->SetVec3f(eObjVec3f_Rotation, cVector3f(0));
		pData->SetVec3f(eObjVec3f_Scale, vDefaultSize);

		if(pData->PostCreateSetUp())
			pCompound->AddAction(hplNew(cEditorActionObjectCreate, (pWorld, pData)));
		else
			hplDelete(pData);
	}

	mpEditor->AddAction(pCompound);
	UpdatePathNodeGeneratorUI();
}

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxArea::PathNodeGen_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpEntity == NULL)
		return true;

	if(apWidget == mpBPlaceNodes)
	{
		PlaceNewPathNodes();
	}
	else if(apWidget == mpBRandomizeNodes)
	{
		std::vector<iEntityWrapper*> vNodes;
		CollectContainedPathNodes(vNodes);
		if(vNodes.empty())
		{
			PlaceNewPathNodes();
			return true;
		}

		bool bOnFloor = mpInpPlaceOnFloor ? mpInpPlaceOnFloor->GetValue() : gbLastPlaceOnFloor;
		gbLastPlaceOnFloor = bOnFloor;

		std::vector<cVector3f> vPositions;
		GenerateScatteredPositions((int)vNodes.size(), bOnFloor, vPositions);

		cEditorActionCompoundAction* pCompound = hplNew(cEditorActionCompoundAction, ("Randomize PathNodes"));
		for(size_t i = 0; i < vNodes.size() && i < vPositions.size(); ++i)
		{
			iEditorAction* pMove = vNodes[i]->CreateSetPropertyActionVector3f(eObjVec3f_Position, vPositions[i]);
			if(pMove) pCompound->AddAction(pMove);
		}
		mpEditor->AddAction(pCompound);
		UpdatePathNodeGeneratorUI();
	}
	else if(apWidget == mpBClearNodes)
	{
		std::vector<iEntityWrapper*> vNodes;
		CollectContainedPathNodes(vNodes);
		if(vNodes.empty() == false)
		{
			tIntList lstIDs;
			for(size_t i = 0; i < vNodes.size(); ++i)
				lstIDs.push_back(vNodes[i]->GetID());
			mpEditor->AddAction(hplNew(cEditorActionEntityDelete, (mpEditor->GetEditorWorld(), mpEditor->GetSelection(), lstIDs)));
			UpdatePathNodeGeneratorUI();
		}
	}

	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxArea, PathNodeGen_OnPressed);

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxArea::OnUpdate(float afTimeStep)
{
	if(mpEntity->GetTypeChanged())
	{
		SetRefreshInputs();
		mpEntity->SetTypeChanged(false);
	}

	cEditorWindowEntityEditBoxUserDefinedEntity::OnUpdate(afTimeStep);

	cEntityWrapperTypeArea* pType = (cEntityWrapperTypeArea*)mpEntity->GetType();
	((iEditorInput*)mpInpType)->SetValue(cString::To16Char(pType->GetAreaType()), false);
	mpInpMesh->SetValue(cString::To16Char(mpEntity->GetMeshFile()), false);

	UpdatePathNodeGeneratorUI();
}

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxArea::WindowSpecificInputCallback(iEditorInput* apInput)
{
	if(cEditorWindowEntityEditBoxUserDefinedEntity::WindowSpecificInputCallback(apInput))
		return true;

	if(apInput == mpInpNodeCount)
	{
		int lCount = (int)floorf(mpInpNodeCount->GetValue() + 0.5f);
		if(lCount < 1) lCount = 1;
		if(lCount > 25) lCount = 25;
		glLastPathNodeCount = lCount;
		return true;
	}
	if(apInput == mpInpPlaceOnFloor)
	{
		gbLastPlaceOnFloor = mpInpPlaceOnFloor->GetValue();
		return true;
	}

	iEditorAction* pAction = NULL;
	iEditorWorld* pWorld = mpEditor->GetEditorWorld();
	int lID = mpEntity->GetID();
	if(apInput==mpInpType)
	{
		pAction = hplNew(cEditorActionAreaSetType,(pWorld, lID, cString::To8Char(mpInpType->GetEnumValue(mpInpType->GetValue()))));
	}
	else if(apInput==mpInpMesh)
	{
		pAction = mpEntity->CreateSetPropertyActionString(eAreaStr_Mesh, cString::To8Char(mpInpMesh->GetValue()));
	}

	mpEditor->AddAction(pAction);

	return true;
}

//----------------------------------------------------------------------------
