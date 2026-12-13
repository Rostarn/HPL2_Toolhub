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

#include "EntityWrapperBodyShape.h"

#include "EngineEntity.h"
#include "EditorBaseClasses.h"
#include "EditorWorld.h"

#include "EditorWindowEntityEditBoxBodyShape.h"
#include "EditorWindowEntityEditBoxGroupShapes.h"

#include "EntityWrapperBody.h"

#include "EditorActionsBodies.h"
#include "EditorActionSelection.h"

//---------------------------------------------------------------------------

cEntityWrapperTypeBodyShape::cEntityWrapperTypeBodyShape() : iEntityWrapperType(eEditorEntityType_BodyShape, _W("Shape"), "BodyShape")
{
	AddString(eShapeStr_ShapeType, "ShapeType", "Box", ePropCopyStep_PreEnt);
	AddInt(eShapeInt_ParentBodyID, "ParentBodyID", -1, ePropCopyStep_PostDeployAll, false);
}

cEntityWrapperTypeBodyShape::~cEntityWrapperTypeBodyShape()
{
	/*
	cMaterialManager* pMgr = mpWorld->GetEditor()->GetEngine()->GetResources()->GetMaterialManager();
	for(int i=0;i<2;++i)
		for(int j=0;j<2;++j)
			pMgr->Destroy(mvMaterials[i][j]);
			*/
}

cMaterial* cEntityWrapperTypeBodyShape::GetShapeMaterial(int alX, int alY)
{
	return mvMaterials[alX][alY];
}

const tString& cEntityWrapperTypeBodyShape::GetMaterialFile(int alX, int alY)
{
	return mvMaterialFiles[alX][alY];
}

void cEntityWrapperTypeBodyShape::OnSetWorld(iEditorWorld* apWorld)
{
	cMaterialManager* pMgr = apWorld->GetEditor()->GetEngine()->GetResources()->GetMaterialManager();
	/*mvMaterials[0][0] = pMgr->CreateMaterial("editor_bodyshape.mat");
	mvMaterials[0][1] = pMgr->CreateMaterial("editor_bodyshape_selected.mat");
	mvMaterials[1][0] = pMgr->CreateMaterial("editor_body.mat");
	mvMaterials[1][1] = pMgr->CreateMaterial("editor_body_selected.mat");*/

	mvMaterialFiles[0][0] = "editor_bodyshape.mat";
	mvMaterialFiles[0][1] = "editor_bodyshape.mat";
	mvMaterialFiles[1][0] = "editor_body.mat";
	mvMaterialFiles[1][1] = "editor_body.mat";
}

iEntityWrapperData* cEntityWrapperTypeBodyShape::CreateSpecificData()
{
	return hplNew(cEntityWrapperDataBodyShape,(this));
}

cEntityWrapperDataBodyShape::cEntityWrapperDataBodyShape(iEntityWrapperType* apType) : iEntityWrapperData(apType)
{
	SetName("Shape");
}

//---------------------------------------------------------------------------

void cEntityWrapperDataBodyShape::CopyFromEntity(iEntityWrapper* apEntity)
{
	iEntityWrapperData::CopyFromEntity(apEntity);
	mpShape = (cEntityWrapperBodyShape*)apEntity;
}

//---------------------------------------------------------------------------

bool cEntityWrapperDataBodyShape::SaveSpecific(cXmlElement* apElement)
{
	if(iEntityWrapperData::SaveSpecific(apElement)==false)
		return false;

	cMatrixf mtxRelativeTransform = cMatrixf::Identity;
	cMatrixf* pRelativeMtx = mpShape->GetRelativeMatrix();
	if(pRelativeMtx)
		mtxRelativeTransform = *pRelativeMtx;

	cMatrixf mtxInvMatrix = cMath::MatrixInverse(mtxRelativeTransform);
	cVector3f vScale = cVector3f(1.0f/mtxInvMatrix.GetRight().Length(),
									1.0f/mtxInvMatrix.GetUp().Length(),
									1.0f/mtxInvMatrix.GetForward().Length());
	cMatrixf mtxScale = cMath::MatrixScale(vScale);
	cMatrixf mtxRotate = cMath::MatrixMul(mtxRelativeTransform.GetRotation(), cMath::MatrixInverse(mtxScale));

	apElement->SetAttributeVector3f("RelativeTranslation", mtxRelativeTransform.GetTranslation());
	apElement->SetAttributeVector3f("RelativeRotation", cMath::MatrixToEulerAngles(mtxRotate, eEulerRotationOrder_XYZ));
	apElement->SetAttributeVector3f("RelativeScale", vScale);

	return true;
}

//---------------------------------------------------------------------------

iEntityWrapper* cEntityWrapperDataBodyShape::CreateSpecificEntity()
{
	return hplNew(cEntityWrapperBodyShape,(this));
}

//---------------------------------------------------------------------------

/////////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
/////////////////////////////////////////////////////////////////////////////

//---------------------------------------------------------------------------

cEntityWrapperBodyShape::cEntityWrapperBodyShape(iEntityWrapperData* apData) : iEntityWrapper(apData)
												
{
	mpParentBody = NULL;
	mpVBShape = NULL;

	mpRelativeMatrix = NULL;

	//mShapeType = aShapeType;

	//SetUpShape();

	//////////////////////////
	// Load textures (perhaps store elsewhere)?
	/*
	cTextureManager *pTexManager = GetEditorWorld()->GetEditor()->GetEngine()->GetResources()->GetTextureManager();
	mvTextures[0][0] = pTexManager->Create2D("editor_body_shape_default.tga", true);
	mvTextures[0][1] = pTexManager->Create2D("editor_body_shape_selected.tga", true);
	mvTextures[1][0] = pTexManager->Create2D("editor_body_shape_body.tga", true);
	mvTextures[1][1] = pTexManager->Create2D("editor_body_shape_body_selected.tga", true);
	*/
}

cEntityWrapperBodyShape::~cEntityWrapperBodyShape()
{
	if(mpParentBody)
		mpParentBody->RemoveComponent(this);
}

//---------------------------------------------------------------------------

/////////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
/////////////////////////////////////////////////////////////////////////////

//---------------------------------------------------------------------------

bool cEntityWrapperBodyShape::SetProperty(int alPropID, const tString& asX)
{
	switch(alPropID)
	{
	case eShapeStr_ShapeType:
		mShapeType = StringToEditorBodyShape(asX); break;
	default:
		return iEntityWrapper::SetProperty(alPropID, asX);
	}

	return true;
}

bool cEntityWrapperBodyShape::GetProperty(int alPropID, tString& asX)
{
	switch(alPropID)
	{
	case eShapeStr_ShapeType:
		asX = EditorBodyShapeToString(GetShapeType()); break;
	default:
		return iEntityWrapper::GetProperty(alPropID, asX);
	}

	return true;
}


//---------------------------------------------------------------------------

void cEntityWrapperBodyShape::Draw(	cEditorWindowViewport* apViewport, cRendererCallbackFunctions* apFunctions,
									iEditorEditMode* apEditMode,bool abIsSelected, const cColor& aHighlightCol, const cColor& aDisabledCol )
{
	apFunctions->SetProgram(NULL);
	apFunctions->SetTextureRange(NULL,0);

	apFunctions->SetDepthTest(true);
	apFunctions->SetDepthWrite(false);

	cEngineEntityGeneratedMesh* pMesh = (cEngineEntityGeneratedMesh*)mpEngineEntity;
	apFunctions->SetMatrix(pMesh->GetMeshEntity()->GetSubMeshEntity(0)->GetModelMatrix(NULL));

	cColor col = abIsSelected?cColor(1) : cColor(1,1,1,0.1f);
	apFunctions->SetBlendMode(eMaterialBlendMode_Alpha);
	apFunctions->DrawWireFrame(pMesh->GetVertexBuffer(), col);

	apFunctions->SetMatrix(NULL);
	apFunctions->SetBlendMode(eMaterialBlendMode_None);

//	apFunctions->SetMatrix(&mmtxTransform);

//	apFunctions->SetTexture(0, mvTextures[(mpParentBody!=NULL)][abIsSelected]);
//	apFunctions->GetLowLevelGfx()->SetColor(cColor(0,1,0,0.1f));
	
//	apFunctions->SetVertexBuffer(mpShapeVtxBuffer);
//	apFunctions->DrawCurrent();
	
//	apFunctions->GetLowLevelGfx()->SetBlendActive(false);
//	apFunctions->DrawCurrent(eVertexBufferDrawType_LineStrip);

//	apFunctions->SetTexture(0,NULL);

//	apFunctions->SetMatrix(NULL);
}

//---------------------------------------------------------------------------

/*
void cEntityWrapperBodyShape::SaveToElement(cXmlElement* apElement)
{
	apElement->SetValue("BodyShape");

	iEntityWrapper::SaveToElement(apElement);

	apElement->SetAttributeInt("ShapeTypeID", mShapeType);
	tString sShapeType;
	switch(mShapeType)
	{
	case eEditorBodyShape_Box:
		sShapeType = "Box"; 
		break;
	case eEditorBodyShape_Sphere:	
		sShapeType = "Sphere"; 
		break;
	case eEditorBodyShape_Cylinder:	
		sShapeType = "Cylinder"; 
		break;
	case eEditorBodyShape_Capsule:	
		sShapeType = "Capsule"; 
		break;
	default:						
		break;
	}
	apElement->SetAttributeString("ShapeType", sShapeType);

	apElement->SetAttributeVector3f("RelativeTranslation", mvTranslationRelativeToBody);
	apElement->SetAttributeVector3f("RelativeRotation", mvRotationRelativeToBody);
	apElement->SetAttributeVector3f("RelativeScale", mvScaleRelativeToBody);
}*/

//---------------------------------------------------------------------------

cEditorWindowEntityEditBox* cEntityWrapperBodyShape::CreateEditBox(cEditorEditModeSelect* apEditMode)
{
	cEditorWindowEntityEditBox* pEditBox = (cEditorWindowEntityEditBox*)hplNew(cEditorWindowEntityEditBoxBodyShape, (apEditMode, this));

	return pEditBox;
}

//---------------------------------------------------------------------------

void cEntityWrapperBodyShape::SetParentBody(cEntityWrapperBody* apParentBody)
{
	if(mpParentBody==apParentBody)
		return;

	mpParentBody = apParentBody;

	if(mpEngineEntity)
	{
		((cEngineEntityGeneratedMesh*)mpEngineEntity)->ReCreate(CreateShape());
		UpdateEntity();
	}
}

//---------------------------------------------------------------------------

bool cEntityWrapperBodyShape::EntitySpecificFilterCheck(bool abPassAll, bool abPassType)
{
	if(HasParentBody())
		return abPassType && abPassAll==false;
	
	return iEntityWrapper::EntitySpecificFilterCheck(abPassAll, abPassType);
}

//---------------------------------------------------------------------------

cEditorWindowEntityEditBoxGroup* cEntityWrapperBodyShape::CreateGroupAllSameTypeEditBox(cEditorEditModeSelect* apEditMode, tEntityWrapperList& alstEntities)
{
    return hplNew(cEditorWindowEntityEditBoxGroupShapes,(apEditMode, alstEntities));
}

//---------------------------------------------------------------------------

void cEntityWrapperBodyShape::SetAbsScale(const cVector3f& avScale, int alAxis)
{
	if(mvScale==avScale)
		return;

	//Log("%s %s input scale = %s\n", EditorBodyShapeToString(mShapeType).c_str(), msName.c_str(), avScale.ToFileString().c_str());

	cVector3f vScale = avScale;
	switch(mShapeType)
	{
	case eEditorBodyShape_Cylinder:
	case eEditorBodyShape_Capsule:
		{
			if(alAxis==0 || alAxis==-1)
				vScale.z = vScale.x;
			else if(alAxis==2)
				vScale.x = vScale.z;
		}
		break;
	case eEditorBodyShape_Sphere:
		{
			if(alAxis==-1)
				alAxis=mlLastTransformedAxis;
			if(alAxis==-1)
				alAxis=0;

			for(int i=0;i<3;++i)
				vScale.v[i] = vScale.v[alAxis];
		}
	}

	//Log("Shape processed input scale = %s\n", vScale.ToFileString().c_str());
	
	iEntityWrapper::SetAbsScale(vScale, alAxis);
	if(mpEngineEntity)
		((cEngineEntityGeneratedMesh*)mpEngineEntity)->ReCreate(CreateShape());
}

//---------------------------------------------------------------------------

/////////////////////////////////////////////////////////////////////////////
// PROTECTED METHODS
/////////////////////////////////////////////////////////////////////////////

//---------------------------------------------------------------------------

cMesh* cEntityWrapperBodyShape::CreateShape()
{
	cEntityWrapperTypeBodyShape* pType = (cEntityWrapperTypeBodyShape*)mpType;
	tString sMat = pType->GetMaterialFile(HasParentBody(), mbSelected);

	int lMeshResolution = 18;
	cMesh* pMesh = NULL;
	cMeshCreator* pCreator = GetEditorWorld()->GetEditor()->GetEngine()->GetGraphics()->GetMeshCreator();
	switch(mShapeType)
	{
	case eEditorBodyShape_Box:		pMesh = pCreator->CreateBox("", mvScale, sMat);
									break;
	case eEditorBodyShape_Sphere:	pMesh = pCreator->CreateSphere("", mvScale.x, lMeshResolution, lMeshResolution, sMat); //mCustomBV.SetSize(cVector3f(2)); //diameter = radius*2 = 2
									break;
	case eEditorBodyShape_Cylinder:	pMesh = pCreator->CreateCylinder("", cVector2f(mvScale.x, mvScale.y), lMeshResolution, sMat); //mCustomBV.SetSize(cVector3f(2,1,2));  //diameter = radius*2 = 2
									break;
	case eEditorBodyShape_Capsule:	pMesh = pCreator->CreateCapsule("", cVector2f(mvScale.x, mvScale.y), lMeshResolution, 5, sMat); //mCustomBV.SetSize(cVector3f(2,1,2));  //diameter = radius*2 = 2//mCustomBV.SetSize(cVector3f(2,1,2));  //diameter = radius*2 = 2
									break;
	}

	return pMesh;
}

//---------------------------------------------------------------------------

iEngineEntity* cEntityWrapperBodyShape::CreateSpecificEngineEntity()
{
	cMesh* pShapeMesh = CreateShape();
	if(pShapeMesh==NULL)
		return NULL;

	cEntityWrapperTypeBodyShape* pType = (cEntityWrapperTypeBodyShape*)mpType;
	cEngineEntityGeneratedMesh* pEnt = hplNew( cEngineEntityGeneratedMesh,(this, pShapeMesh));

	//pEnt->SetCustomMaterial(pType->GetShapeMaterial(0,0));

	return pEnt;
}

//---------------------------------------------------------------------------


eEditorBodyShape cEntityWrapperBodyShape::StringToEditorBodyShape(const tString& asName)
{
	tString sLowName = cString::ToLowerCase(asName);

	if(sLowName == "box")		return eEditorBodyShape_Box;
	if(sLowName == "cylinder")	return eEditorBodyShape_Cylinder;
	if(sLowName == "sphere")	return eEditorBodyShape_Sphere;
	if(sLowName == "capsule")	return eEditorBodyShape_Capsule;

	return eEditorBodyShape_Box;
}

//----------------------------------------------------------------------------

tString cEntityWrapperBodyShape::EditorBodyShapeToString(eEditorBodyShape aX)
{
	switch(aX)
	{
	case eEditorBodyShape_Sphere:	return "Sphere";
									break;
	case eEditorBodyShape_Cylinder:	return "Cylinder";
									break;
	case eEditorBodyShape_Capsule:	return "Capsule";
									break;
	}

	return "Box";
}

//---------------------------------------------------------------------------

/*
void cEntityWrapperBodyShape::UpdateMatrix()
{
	if(mbEntityUpdated)
	{
		if(mbTranslationUpdated)
		{
			mbTranslationUpdated=false;
			mmtxTranslate = cMath::MatrixTranslate(mvPosition);
		}
		if(mbRotationUpdated)
		{
			mbRotationUpdated=false;
			mmtxRotate = cMath::MatrixRotate(mvRotation,eEulerRotationOrder_XYZ);
		}

		mmtxTransform = cMath::MatrixMul(mmtxTranslate, mmtxRotate);

		mbEntityUpdated = false;
	}
}
*/


void cEntityWrapperBodyShape::UpdateEntity()
{
	UpdateMatrix();

	CheckCulledByClipPlanes(GetEditorWorld()->GetClipPlanes());

	if(mpEngineEntity)
	{
		mpEngineEntity->Update();
		mpEngineEntity->SetMatrix(cMath::MatrixMul(mmtxTranslate, mmtxRotate));
		mpEngineEntity->UpdateVisibility();
	}
	//iEntityWrapper::UpdateEntity();

	//cEntityWrapperTypeBodyShape* pType = (cEntityWrapperTypeBodyShape*)mpType;
	//cEngineEntityGeneratedMesh* pEntity = (cEngineEntityGeneratedMesh*)mpEngineEntity;
	//pEntity->SetCustomMaterial(pType->GetShapeMaterial(GetParentBody()!=NULL, mbSelected), false);
}

//---------------------------------------------------------------------------

iEditorAction* cEntityWrapperBodyShape::CreateActionCreateBody()
{
	return CreateActionCreateBodyFromShapes(GetEditorWorld(), tIntList(1, mlID));
}

iEditorAction* cEntityWrapperBodyShape::CreateActionCreateBodyFromShapes(iEditorWorld* apWorld, const tIntList& alstShapeIDs)
{
	cEditorEditModeSelect* pEditMode = (cEditorEditModeSelect*)apWorld->GetEditor()->GetEditMode("Select");
	cEditorActionCompoundAction* pCompoundAction = hplNew(cEditorActionCompoundAction,("Create Body"));

	iEntityWrapperType* pType = apWorld->GetEntityTypeByID(eEditorEntityType_Body);
	iEntityWrapperData* pData = pType->CreateData();
	int lBodyID = apWorld->GetFreeID();

	pData->SetID(lBodyID);
	pData->SetName(apWorld->GenerateName(pData->GetName()));

	pCompoundAction->AddAction(hplNew(cEditorActionObjectCreate,(apWorld, pData)));
	pCompoundAction->AddAction(hplNew(cEditorActionBodyAddShapes,(apWorld, lBodyID, alstShapeIDs)));
	pCompoundAction->AddAction(pEditMode->CreateSelectEntityAction(tIntList(1,lBodyID), eSelectActionType_Select));

	return pCompoundAction;
}

//---------------------------------------------------------------------------

void cEntityWrapperBodyShape::GetAllSubMeshesInWorld(iEditorWorld* apWorld, tEntityWrapperList& alstOutSubMeshes)
{
	alstOutSubMeshes.clear();
	if(apWorld==NULL)
		return;

	tEntityWrapperMap& mapEnts = apWorld->GetEntities();
	for(tEntityWrapperMapIt it = mapEnts.begin(); it != mapEnts.end(); ++it)
	{
		iEntityWrapper* pEnt = it->second;
		if(pEnt && pEnt->GetTypeID() == eEditorEntityType_SubMesh)
			alstOutSubMeshes.push_back(pEnt);
	}
}

//---------------------------------------------------------------------------

bool cEntityWrapperBodyShape::ComputeSubMeshesWorldBounds(const tEntityWrapperList& alstSubMeshes, cVector3f& avOutMin, cVector3f& avOutMax)
{
	avOutMin = cVector3f(1e30f);
	avOutMax = cVector3f(-1e30f);
	bool bFoundAny = false;

	for(tEntityWrapperList::const_iterator it = alstSubMeshes.begin(); it != alstSubMeshes.end(); ++it)
	{
		iEntityWrapper* pEnt = *it;
		if(pEnt==NULL || pEnt->GetTypeID() != eEditorEntityType_SubMesh)
			continue;

		iEngineEntity* pEngEnt = pEnt->GetEngineEntity();
		if(pEngEnt==NULL || pEngEnt->GetEntity()==NULL)
			continue;

		cSubMeshEntity* pSub = (cSubMeshEntity*)pEngEnt->GetEntity();
		iVertexBuffer* pVB = pSub->GetVertexBuffer();
		bool bSubVerts = false;

		if(pVB && pVB->GetVertexNum() > 0)
		{
			float* pPos = pVB->GetFloatArray(eVertexBufferElement_Position);
			int lStride = pVB->GetElementNum(eVertexBufferElement_Position);
			const cMatrixf& mtxWorld = pSub->GetWorldMatrix();

			if(pPos && lStride >= 3)
			{
				for(int v = 0; v < pVB->GetVertexNum(); ++v)
				{
					cVector3f vW = cMath::MatrixMul(mtxWorld, cVector3f(pPos[0], pPos[1], pPos[2]));
					if(vW.x < avOutMin.x) avOutMin.x = vW.x;
					if(vW.y < avOutMin.y) avOutMin.y = vW.y;
					if(vW.z < avOutMin.z) avOutMin.z = vW.z;
					if(vW.x > avOutMax.x) avOutMax.x = vW.x;
					if(vW.y > avOutMax.y) avOutMax.y = vW.y;
					if(vW.z > avOutMax.z) avOutMax.z = vW.z;
					pPos += lStride;
				}
				bSubVerts = true;
				bFoundAny = true;
			}
		}

		if(bSubVerts==false && pSub->GetBoundingVolume())
		{
			cBoundingVolume* pBV = pSub->GetBoundingVolume();
			const cVector3f& vMin = pBV->GetMin();
			const cVector3f& vMax = pBV->GetMax();
			if(vMin.x < avOutMin.x) avOutMin.x = vMin.x;
			if(vMin.y < avOutMin.y) avOutMin.y = vMin.y;
			if(vMin.z < avOutMin.z) avOutMin.z = vMin.z;
			if(vMax.x > avOutMax.x) avOutMax.x = vMax.x;
			if(vMax.y > avOutMax.y) avOutMax.y = vMax.y;
			if(vMax.z > avOutMax.z) avOutMax.z = vMax.z;
			bFoundAny = true;
		}
	}

	return bFoundAny;
}

//---------------------------------------------------------------------------

void cEntityWrapperBodyShape::ComputeFittedShapeTransform(const cVector3f& avMin, const cVector3f& avMax,
														  eEditorBodyShape aShapeType, eShapeFitAxis aAxis,
														  cVector3f& avOutPos, cVector3f& avOutRot, cVector3f& avOutScale)
{
	avOutPos = (avMin + avMax) * 0.5f;
	avOutRot = cVector3f(0);

	cVector3f vSize = avMax - avMin;
	vSize.x = cMath::Max(0.02f, vSize.x);
	vSize.y = cMath::Max(0.02f, vSize.y);
	vSize.z = cMath::Max(0.02f, vSize.z);

	switch(aShapeType)
	{
	case eEditorBodyShape_Box:
		avOutScale = vSize;
		break;

	case eEditorBodyShape_Sphere:
		{
			float fRadius = cMath::Max(0.01f, cMath::Max(vSize.x, cMath::Max(vSize.y, vSize.z)) * 0.5f);
			avOutScale = cVector3f(fRadius);
		}
		break;

	case eEditorBodyShape_Cylinder:
	case eEditorBodyShape_Capsule:
		{
			int lAxis = 1; // Default upright Y
			if(aAxis == eShapeFitAxis_X)      lAxis = 0;
			else if(aAxis == eShapeFitAxis_Y) lAxis = 1;
			else if(aAxis == eShapeFitAxis_Z) lAxis = 2;
			else
			{
				// Auto: pick longest bounding-box axis (tie-break favors Y, then X, then Z)
				lAxis = 1;
				if(vSize.x > vSize.v[lAxis]) lAxis = 0;
				if(vSize.z > vSize.v[lAxis]) lAxis = 2;
			}

			int lU = (lAxis + 1) % 3;
			int lV = (lAxis + 2) % 3;

			float fRadius = cMath::Max(0.01f, cMath::Max(vSize.v[lU], vSize.v[lV]) * 0.5f);
			float fHeight = vSize.v[lAxis];
			if(aShapeType == eEditorBodyShape_Capsule)
				fHeight = cMath::Max(fHeight, fRadius * 2.0f);

			avOutScale = cVector3f(fRadius, fHeight, fRadius);

			if(lAxis == 0)      avOutRot = cVector3f(0, 0, kPi2f);
			else if(lAxis == 2) avOutRot = cVector3f(kPi2f, 0, 0);
			else                avOutRot = cVector3f(0);
		}
		break;

	default:
		avOutScale = vSize;
		break;
	}
}

//---------------------------------------------------------------------------

iEditorAction* cEntityWrapperBodyShape::CreateActionFitShapeToSubMeshes(iEditorWorld* apWorld,
																		const tEntityWrapperList& alstSubMeshes,
																		eEditorBodyShape aShapeType,
																		eShapeFitAxis aAxis,
																		bool abCreateBodyAndAttach)
{
	if(apWorld==NULL || alstSubMeshes.empty())
		return NULL;

	cVector3f vMin, vMax;
	if(ComputeSubMeshesWorldBounds(alstSubMeshes, vMin, vMax)==false)
		return NULL;

	cVector3f vPos, vRot, vScale;
	ComputeFittedShapeTransform(vMin, vMax, aShapeType, aAxis, vPos, vRot, vScale);

	iEntityWrapperType* pShapeType = apWorld->GetEntityTypeByID(eEditorEntityType_BodyShape);
	if(pShapeType==NULL)
		return NULL;

	iEntityWrapperData* pShapeData = pShapeType->CreateData();
	int lShapeID = apWorld->GetFreeID();
	pShapeData->SetID(lShapeID);

	tString sBaseShapeName = (alstSubMeshes.size() == 1) ? ("Shape_" + alstSubMeshes.front()->GetName()) : tString("Shape");
	pShapeData->SetName(apWorld->GenerateName(sBaseShapeName));
	pShapeData->SetString(eShapeStr_ShapeType, EditorBodyShapeToString(aShapeType));
	pShapeData->SetVec3f(eObjVec3f_Position, vPos);
	pShapeData->SetVec3f(eObjVec3f_Rotation, vRot);
	pShapeData->SetVec3f(eObjVec3f_Scale, vScale);

	cEditorEditModeSelect* pSelectMode = (cEditorEditModeSelect*)apWorld->GetEditor()->GetEditMode("Select");
	bool bInSelectMode = (pSelectMode != NULL && apWorld->GetEditor()->GetCurrentEditMode() == pSelectMode);

	if(abCreateBodyAndAttach == false)
	{
		cEditorActionCompoundAction* pCompound = hplNew(cEditorActionCompoundAction, ("Fit Shape to SubMesh"));
		pCompound->AddAction(hplNew(cEditorActionObjectCreate, (apWorld, pShapeData)));
		if(bInSelectMode)
			pCompound->AddAction(pSelectMode->CreateSelectEntityAction(tIntList(1, lShapeID), eSelectActionType_Select));
		return pCompound;
	}

	// Create Body + attach submesh(es) in one atomic step
	iEntityWrapperType* pBodyType = apWorld->GetEntityTypeByID(eEditorEntityType_Body);
	if(pBodyType==NULL)
	{
		hplDelete(pShapeData);
		return NULL;
	}

	iEntityWrapperData* pBodyData = pBodyType->CreateData();
	int lBodyID = apWorld->GetFreeID();
	pBodyData->SetID(lBodyID);

	tString sBaseBodyName = (alstSubMeshes.size() == 1) ? ("Body_" + alstSubMeshes.front()->GetName()) : tString("Body");
	pBodyData->SetName(apWorld->GenerateName(sBaseBodyName));

	tIntList lstSubMeshIDs;
	for(tEntityWrapperList::const_iterator it = alstSubMeshes.begin(); it != alstSubMeshes.end(); ++it)
	{
		if(*it) lstSubMeshIDs.push_back((*it)->GetID());
	}

	cEditorActionCompoundAction* pCompound = hplNew(cEditorActionCompoundAction, ("Create Body from SubMesh"));
	pCompound->AddAction(hplNew(cEditorActionObjectCreate, (apWorld, pShapeData)));
	pCompound->AddAction(hplNew(cEditorActionObjectCreate, (apWorld, pBodyData)));
	pCompound->AddAction(hplNew(cEditorActionBodyAddShapes, (apWorld, lBodyID, tIntList(1, lShapeID))));
	pCompound->AddAction(hplNew(cEditorActionEntityAttachChildren, (apWorld, lBodyID, lstSubMeshIDs)));
	if(bInSelectMode)
		pCompound->AddAction(pSelectMode->CreateSelectEntityAction(tIntList(1, lBodyID), eSelectActionType_Select));

	return pCompound;
}

//---------------------------------------------------------------------------

iEditorAction* cEntityWrapperBodyShape::CreateActionCenterShapesOnSubMeshes(iEditorWorld* apWorld,
																			const tIntList& alstShapeIDs,
																			const tEntityWrapperList& alstSubMeshes)
{
	if(apWorld==NULL || alstShapeIDs.empty() || alstSubMeshes.empty())
		return NULL;

	cVector3f vMin, vMax;
	if(ComputeSubMeshesWorldBounds(alstSubMeshes, vMin, vMax)==false)
		return NULL;

	cVector3f vTargetCenter = (vMin + vMax) * 0.5f;

	cVector3f vCurrentCenter(0);
	int lCount = 0;
	for(tIntList::const_iterator it = alstShapeIDs.begin(); it != alstShapeIDs.end(); ++it)
	{
		iEntityWrapper* pEnt = apWorld->GetEntity(*it);
		if(pEnt)
		{
			vCurrentCenter += pEnt->GetPosition();
			++lCount;
		}
	}
	if(lCount == 0)
		return NULL;

	vCurrentCenter = vCurrentCenter / (float)lCount;
	cVector3f vDelta = vTargetCenter - vCurrentCenter;
	if(vDelta == cVector3f(0))
		return NULL;

	cEditorEditModeSelect* pSelectMode = (cEditorEditModeSelect*)apWorld->GetEditor()->GetEditMode("Select");
	if(pSelectMode==NULL)
		return NULL;

	return hplNew(cEditorActionSelectionTranslate, (pSelectMode, vDelta, false));
}

//---------------------------------------------------------------------------

void cEntityWrapperBodyShape::OnSetSelected(bool abX)
{
	cEntityWrapperTypeBodyShape* pType = (cEntityWrapperTypeBodyShape*)mpType;

	//((cEngineEntityGeneratedMesh*)mpEngineEntity)->SetCustomMaterial(pType->GetShapeMaterial(GetParentBody()!=NULL, abX), false);
}

//---------------------------------------------------------------------------
