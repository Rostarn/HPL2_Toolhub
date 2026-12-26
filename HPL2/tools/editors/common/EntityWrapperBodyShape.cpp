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
#include "EntityWrapperJoint.h"
#include "EntityWrapperJointHinge.h"
#include "EntityWrapperJointSlider.h"
#include "EntityWrapperLight.h"

#include "EditorActionsBodies.h"
#include "EditorActionSelection.h"
#include "EditorActionEntity.h"

#include <algorithm>
#include <map>
#include <set>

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

//---------------------------------------------------------------------------
// Amnesia Body & Entity Presets Catalog + Helpers
//---------------------------------------------------------------------------

static const cBodyPresetDef kBodyPresetDefs[eBodyPreset_LastEnum] =
{
	// Preset, Label, Summary, Shape, Material, FallbackMat, Mass, AngDamp, LinDamp, MaxAng, MaxLin, CollChar, BlkSnd, Grav, PushCharGrav, Extra, EntType, EntSubType
	{ eBodyPreset_Custom,        "Custom (Default)",       "Default neutral body settings",
	  eEditorBodyShape_Box,      "Default",    "Default", 0.0f,  0.0f, 0.0f, 0.0f, 0.0f, true,  true,  true, true,  eBodyPresetExtra_None,         "",          ""        },

	{ eBodyPreset_SwingDoor,     "Swing Door (Wood)",      "Mass 18 | Wood | + Edge Hinge (-95..0) | SwingDoor",
	  eEditorBodyShape_Box,      "Wood_Heavy", "Wood",    18.0f, 0.5f, 0.5f, 5.0f, 5.0f, true,  true,  true, false, eBodyPresetExtra_DoorHinge,    "SwingDoor", "Default" },

	{ eBodyPreset_MetalDoor,     "Heavy Metal Door",       "Mass 35 | Metal | + Edge Hinge (-95..0) | SwingDoor",
	  eEditorBodyShape_Box,      "Metal_Heavy","Metal",   35.0f, 0.8f, 0.6f, 4.0f, 4.0f, true,  true,  true, false, eBodyPresetExtra_DoorHinge,    "SwingDoor", "Default" },

	{ eBodyPreset_DrawerSlide,   "Drawer / Sliding Door",  "Mass 5 | Wood | + Slider Joint | Object:Slide",
	  eEditorBodyShape_Box,      "Wood",       "Default", 5.0f,  0.5f, 1.5f, 4.0f, 4.0f, true,  false, true, false, eBodyPresetExtra_DrawerSlider, "Object",    "Slide"   },

	{ eBodyPreset_DesktopProp,   "Desktop Prop (Light)",   "Mass 1.5 | Light grab (books, mugs, bottles)",
	  eEditorBodyShape_Box,      "Wood",       "Default", 1.5f,  0.4f, 0.2f, 8.0f, 8.0f, false, false, true, true,  eBodyPresetExtra_None,         "Object",    "Grab"    },

	{ eBodyPreset_HeavyBox,      "Heavy Box / Crate",      "Mass 16 | Solid grabbable crate or barrel",
	  eEditorBodyShape_Box,      "Wood_Heavy", "Wood",    16.0f, 0.6f, 0.4f, 5.0f, 5.0f, true,  true,  true, true,  eBodyPresetExtra_None,         "Object",    "Grab"    },

	{ eBodyPreset_PushFurniture, "Pushable Furniture",     "Mass 28 | Heavy pushable chair/cabinet",
	  eEditorBodyShape_Box,      "Wood_Heavy", "Wood",    28.0f, 0.8f, 0.6f, 4.0f, 4.0f, true,  true,  true, true,  eBodyPresetExtra_None,         "Object",    "Push"    },

	{ eBodyPreset_StaticProp,    "Static Solid Prop",      "Mass 0 | Immovable solid table/shelf/statue",
	  eEditorBodyShape_Box,      "Rock",       "Wood",    0.0f,  0.0f, 0.0f, 0.0f, 0.0f, true,  true,  true, false, eBodyPresetExtra_None,         "Object",    "Static"  },

	{ eBodyPreset_PickupItem,    "Pickup Item (Key/Tool)", "Mass 0.6 | Inventory item | No char collide",
	  eEditorBodyShape_Box,      "Metal",      "Default", 0.6f,  0.3f, 0.2f, 8.0f, 8.0f, false, false, true, true,  eBodyPresetExtra_None,         "Item",      "Puzzle"  },

	{ eBodyPreset_Lever,         "Lever / Switch",         "Mass 2.5 | Metal | + Base Hinge (-45..45) | Lever",
	  eEditorBodyShape_Box,      "Metal",      "Default", 2.5f,  0.6f, 0.4f, 6.0f, 6.0f, false, false, true, false, eBodyPresetExtra_LeverHinge,   "Lever",     "Default" },

	{ eBodyPreset_Wheel,         "Valve / Wheel",          "Mass 4 | Cylinder | + Center Hinge | Wheel",
	  eEditorBodyShape_Cylinder, "Metal",      "Default", 4.0f,  0.8f, 0.4f, 6.0f, 6.0f, false, false, true, false, eBodyPresetExtra_WheelHinge,   "Wheel",     "Default" },

	{ eBodyPreset_Lamp,          "Wall / Table Lamp",      "Mass 0 | + Warm PointLight (1.8m) | Lamp",
	  eEditorBodyShape_Box,      "Metal",      "Default", 0.0f,  0.0f, 0.0f, 0.0f, 0.0f, false, false, true, false, eBodyPresetExtra_LampLight,    "Lamp",      "Default" }
};

const cBodyPresetDef& cEntityWrapperBodyShape::GetBodyPresetDef(eBodyPreset aPreset)
{
	int lIdx = (int)aPreset;
	if(lIdx < 0 || lIdx >= (int)eBodyPreset_LastEnum) lIdx = 0;
	return kBodyPresetDefs[lIdx];
}

tString cEntityWrapperBodyShape::ResolveBestPhysicsMaterial(iEditorWorld* apWorld, const char* apPrimary, const char* apFallback)
{
	if(apWorld == NULL || apWorld->GetEditor() == NULL || apWorld->GetEditor()->GetEngine() == NULL ||
	   apWorld->GetEditor()->GetEngine()->GetPhysics() == NULL)
		return apPrimary ? tString(apPrimary) : tString("Default");

	tString sWant1 = apPrimary ? cString::ToLowerCase(tString(apPrimary)) : "";
	tString sWant2 = apFallback ? cString::ToLowerCase(tString(apFallback)) : "";
	tString sMatch2;
	tString sFirst = "Default";
	bool bGotFirst = false;

	cSurfaceDataIterator it = apWorld->GetEditor()->GetEngine()->GetPhysics()->GetSurfaceDataIterator();
	while(it.HasNext())
	{
		cSurfaceData* pSData = (cSurfaceData*)it.Next();
		if(pSData == NULL) continue;
		tString sName = pSData->GetName();
		if(!bGotFirst) { sFirst = sName; bGotFirst = true; }
		tString sLow = cString::ToLowerCase(sName);
		if(!sWant1.empty() && sLow == sWant1)
			return sName;
		if(!sWant2.empty() && sLow == sWant2 && sMatch2.empty())
			sMatch2 = sName;
	}
	if(!sMatch2.empty()) return sMatch2;
	return sFirst;
}

void cEntityWrapperBodyShape::ApplyPresetPropertiesToBodyData(iEditorWorld* apWorld, iEntityWrapperData* apBodyData, eBodyPreset aPreset)
{
	if(apBodyData == NULL || aPreset == eBodyPreset_Custom) return;
	const cBodyPresetDef& def = GetBodyPresetDef(aPreset);

	tString sMat = ResolveBestPhysicsMaterial(apWorld, def.mpMaterial, def.mpMaterialFallback);
	apBodyData->SetString(eBodyStr_Material, sMat);
	apBodyData->SetFloat(eBodyFloat_Mass, def.mfMass);
	apBodyData->SetFloat(eBodyFloat_AngularDamping, def.mfAngularDamping);
	apBodyData->SetFloat(eBodyFloat_LinearDamping, def.mfLinearDamping);
	apBodyData->SetFloat(eBodyFloat_MaxAngularSpeed, def.mfMaxAngularSpeed);
	apBodyData->SetFloat(eBodyFloat_MaxLinearSpeed, def.mfMaxLinearSpeed);
	apBodyData->SetBool(eBodyBool_CollideCharacter, def.mbCollideCharacter);
	apBodyData->SetBool(eBodyBool_BlockSound, def.mbBlocksSound);
	apBodyData->SetBool(eBodyBool_HasGravity, def.mbHasGravity);
	apBodyData->SetBool(eBodyBool_PushedByCharacterGravity, def.mbPushedByCharGravity);
}

static void AppendPresetExtraActions(cEditorActionCompoundAction* apCompound,
									 iEditorWorld* apWorld,
									 int alBodyID,
									 const cVector3f& avBoundsMin,
									 const cVector3f& avBoundsMax,
									 eBodyPreset aPreset)
{
	if(apCompound == NULL || apWorld == NULL || aPreset == eBodyPreset_Custom) return;
	const cBodyPresetDef& def = cEntityWrapperBodyShape::GetBodyPresetDef(aPreset);
	if(def.mExtra == eBodyPresetExtra_None) return;

	cVector3f vCenter = (avBoundsMin + avBoundsMax) * 0.5f;
	cVector3f vSize   = avBoundsMax - avBoundsMin;

	if(def.mExtra == eBodyPresetExtra_DoorHinge)
	{
		iEntityWrapperType* pJointType = apWorld->GetEntityTypeByXmlName("JointHinge");
		if(pJointType)
		{
			iEntityWrapperData* pJD = pJointType->CreateData();
			pJD->SetID(apWorld->GetFreeID());
			pJD->SetName(apWorld->GenerateName("JointHinge_Door"));
			cVector3f vHingePos = vCenter;
			if(vSize.x >= vSize.z) vHingePos.x = avBoundsMin.x;
			else                   vHingePos.z = avBoundsMin.z;
			pJD->SetVec3f(eObjVec3f_Position, vHingePos);
			pJD->SetVec3f(eObjVec3f_Rotation, cVector3f(0.0f, 0.0f, 0.0f)); // +Y vertical pin
			pJD->SetInt(eJointInt_ParentID, -1);
			pJD->SetInt(eJointInt_ChildID, alBodyID);
			pJD->SetFloat(eJointHingeFloat_MinAngle, -95.0f);
			pJD->SetFloat(eJointHingeFloat_MaxAngle, 0.0f);
			pJD->SetBool(eJointBool_StickyMinLimit, true);
			pJD->SetBool(eJointBool_StickyMaxLimit, true);
			pJD->SetBool(eJointBool_CollideBodies, false);
			apCompound->AddAction(hplNew(cEditorActionObjectCreate, (apWorld, pJD)));
		}
	}
	else if(def.mExtra == eBodyPresetExtra_DrawerSlider)
	{
		iEntityWrapperType* pJointType = apWorld->GetEntityTypeByXmlName("JointSlider");
		if(pJointType)
		{
			iEntityWrapperData* pJD = pJointType->CreateData();
			pJD->SetID(apWorld->GetFreeID());
			pJD->SetName(apWorld->GenerateName("JointSlider_Drawer"));
			cVector3f vRot(kPi2f, 0.0f, 0.0f); // +Y rotated onto +Z
			float fDepth = vSize.z;
			if(vSize.z > vSize.x * 1.15f)
			{
				vRot = cVector3f(0.0f, 0.0f, -kPi2f); // +Y rotated onto +X
				fDepth = vSize.x;
			}
			float fMaxDist = cMath::Clamp(fDepth * 0.85f, 0.25f, 1.25f);
			pJD->SetVec3f(eObjVec3f_Position, vCenter);
			pJD->SetVec3f(eObjVec3f_Rotation, vRot);
			pJD->SetInt(eJointInt_ParentID, -1);
			pJD->SetInt(eJointInt_ChildID, alBodyID);
			pJD->SetFloat(eJointSliderFloat_MinDistance, 0.0f);
			pJD->SetFloat(eJointSliderFloat_MaxDistance, fMaxDist);
			pJD->SetBool(eJointBool_StickyMinLimit, true);
			pJD->SetBool(eJointBool_StickyMaxLimit, true);
			pJD->SetBool(eJointBool_CollideBodies, false);
			apCompound->AddAction(hplNew(cEditorActionObjectCreate, (apWorld, pJD)));
		}
	}
	else if(def.mExtra == eBodyPresetExtra_LeverHinge)
	{
		iEntityWrapperType* pJointType = apWorld->GetEntityTypeByXmlName("JointHinge");
		if(pJointType)
		{
			iEntityWrapperData* pJD = pJointType->CreateData();
			pJD->SetID(apWorld->GetFreeID());
			pJD->SetName(apWorld->GenerateName("JointHinge_Lever"));
			cVector3f vPivot(vCenter.x, avBoundsMin.y + cMath::Min(0.08f, vSize.y * 0.15f), vCenter.z);
			pJD->SetVec3f(eObjVec3f_Position, vPivot);
			pJD->SetVec3f(eObjVec3f_Rotation, cVector3f(0.0f, 0.0f, kPi2f)); // Horizontal X pivot pin
			pJD->SetInt(eJointInt_ParentID, -1);
			pJD->SetInt(eJointInt_ChildID, alBodyID);
			pJD->SetFloat(eJointHingeFloat_MinAngle, -45.0f);
			pJD->SetFloat(eJointHingeFloat_MaxAngle, 45.0f);
			pJD->SetBool(eJointBool_StickyMinLimit, true);
			pJD->SetBool(eJointBool_StickyMaxLimit, true);
			pJD->SetBool(eJointBool_CollideBodies, false);
			apCompound->AddAction(hplNew(cEditorActionObjectCreate, (apWorld, pJD)));
		}
	}
	else if(def.mExtra == eBodyPresetExtra_WheelHinge)
	{
		iEntityWrapperType* pJointType = apWorld->GetEntityTypeByXmlName("JointHinge");
		if(pJointType)
		{
			iEntityWrapperData* pJD = pJointType->CreateData();
			pJD->SetID(apWorld->GetFreeID());
			pJD->SetName(apWorld->GenerateName("JointHinge_Wheel"));
			cVector3f vRot(kPi2f, 0.0f, 0.0f); // Z axle default
			if(vSize.x <= vSize.y && vSize.x <= vSize.z)      vRot = cVector3f(0.0f, 0.0f, -kPi2f);
			else if(vSize.y <= vSize.x && vSize.y <= vSize.z) vRot = cVector3f(0.0f, 0.0f, 0.0f);
			pJD->SetVec3f(eObjVec3f_Position, vCenter);
			pJD->SetVec3f(eObjVec3f_Rotation, vRot);
			pJD->SetInt(eJointInt_ParentID, -1);
			pJD->SetInt(eJointInt_ChildID, alBodyID);
			pJD->SetFloat(eJointHingeFloat_MinAngle, -360.0f);
			pJD->SetFloat(eJointHingeFloat_MaxAngle, 360.0f);
			pJD->SetBool(eJointBool_CollideBodies, false);
			apCompound->AddAction(hplNew(cEditorActionObjectCreate, (apWorld, pJD)));
		}
	}
	else if(def.mExtra == eBodyPresetExtra_LampLight)
	{
		iEntityWrapperType* pLightType = apWorld->GetEntityTypeByXmlName("PointLight");
		if(pLightType)
		{
			iEntityWrapperData* pLD = pLightType->CreateData();
			pLD->SetID(apWorld->GetFreeID());
			pLD->SetName(apWorld->GenerateName("PointLight_Lamp"));
			cVector3f vLightPos(vCenter.x, avBoundsMin.y + vSize.y * 0.68f, vCenter.z);
			pLD->SetVec3f(eObjVec3f_Position, vLightPos);
			pLD->SetFloat(eLightFloat_Radius, 1.8f);
			pLD->SetColor(eLightCol_Diffuse, cColor(1.0f, 0.78f, 0.48f, 0.70f));
			apCompound->AddAction(hplNew(cEditorActionObjectCreate, (apWorld, pLD)));
		}
	}
}

iEditorAction* cEntityWrapperBodyShape::CreateActionApplyPresetToBody(iEditorWorld* apWorld, cEntityWrapperBody* apBody,
																	  eBodyPreset aPreset, bool abApplyEntityType)
{
	if(apWorld == NULL || apBody == NULL || aPreset == eBodyPreset_Custom)
		return NULL;

	const cBodyPresetDef& def = GetBodyPresetDef(aPreset);
	tString sMat = ResolveBestPhysicsMaterial(apWorld, def.mpMaterial, def.mpMaterialFallback);

	cEditorActionCompoundAction* pCompound = hplNew(cEditorActionCompoundAction, (tString("Apply Body Preset: ") + def.mpLabel));
	pCompound->AddAction(apBody->CreateSetPropertyActionString(eBodyStr_Material, sMat));
	pCompound->AddAction(apBody->CreateSetPropertyActionFloat(eBodyFloat_Mass, def.mfMass));
	pCompound->AddAction(apBody->CreateSetPropertyActionFloat(eBodyFloat_AngularDamping, def.mfAngularDamping));
	pCompound->AddAction(apBody->CreateSetPropertyActionFloat(eBodyFloat_LinearDamping, def.mfLinearDamping));
	pCompound->AddAction(apBody->CreateSetPropertyActionFloat(eBodyFloat_MaxAngularSpeed, def.mfMaxAngularSpeed));
	pCompound->AddAction(apBody->CreateSetPropertyActionFloat(eBodyFloat_MaxLinearSpeed, def.mfMaxLinearSpeed));
	pCompound->AddAction(apBody->CreateSetPropertyActionBool(eBodyBool_CollideCharacter, def.mbCollideCharacter));
	pCompound->AddAction(apBody->CreateSetPropertyActionBool(eBodyBool_BlockSound, def.mbBlocksSound));
	pCompound->AddAction(apBody->CreateSetPropertyActionBool(eBodyBool_HasGravity, def.mbHasGravity));
	pCompound->AddAction(apBody->CreateSetPropertyActionBool(eBodyBool_PushedByCharacterGravity, def.mbPushedByCharGravity));

	if(abApplyEntityType && def.mpEntityType && def.mpEntityType[0] != '\0')
		apWorld->ApplyEntityClassPreset(def.mpEntityType, def.mpEntitySubType ? def.mpEntitySubType : "");

	return pCompound;
}

//---------------------------------------------------------------------------

iEditorAction* cEntityWrapperBodyShape::CreateActionCreateBody(eBodyPreset aPreset, bool abApplyJointAndType)
{
	return CreateActionCreateBodyFromShapes(GetEditorWorld(), tIntList(1, mlID), aPreset, abApplyJointAndType);
}

iEditorAction* cEntityWrapperBodyShape::CreateActionCreateBodyFromShapes(iEditorWorld* apWorld, const tIntList& alstShapeIDs,
																		 eBodyPreset aPreset, bool abApplyJointAndType)
{
	cEditorEditModeSelect* pEditMode = (cEditorEditModeSelect*)apWorld->GetEditor()->GetEditMode("Select");
	cEditorActionCompoundAction* pCompoundAction = hplNew(cEditorActionCompoundAction,("Create Body"));

	iEntityWrapperType* pType = apWorld->GetEntityTypeByID(eEditorEntityType_Body);
	iEntityWrapperData* pData = pType->CreateData();
	int lBodyID = apWorld->GetFreeID();

	pData->SetID(lBodyID);
	pData->SetName(apWorld->GenerateName(pData->GetName()));
	if(aPreset != eBodyPreset_Custom)
		ApplyPresetPropertiesToBodyData(apWorld, pData, aPreset);

	pCompoundAction->AddAction(hplNew(cEditorActionObjectCreate,(apWorld, pData)));
	pCompoundAction->AddAction(hplNew(cEditorActionBodyAddShapes,(apWorld, lBodyID, alstShapeIDs)));

	if(abApplyJointAndType && aPreset != eBodyPreset_Custom)
	{
		cVector3f vMin(1e9f), vMax(-1e9f);
		bool bHasBounds = false;
		for(tIntList::const_iterator it = alstShapeIDs.begin(); it != alstShapeIDs.end(); ++it)
		{
			if(iEntityWrapper* pSh = apWorld->GetEntity(*it))
			{
				cBoundingVolume* pBV = pSh->GetPickBV(NULL);
				cVector3f vLo, vHi;
				if(pBV)
				{
					vLo = pBV->GetMin();
					vHi = pBV->GetMax();
				}
				else
				{
					cVector3f vP = pSh->GetPosition();
					cVector3f vHalf = pSh->GetScale() * 0.5f;
					vHalf = cVector3f(cMath::Abs(vHalf.x), cMath::Abs(vHalf.y), cMath::Abs(vHalf.z));
					vLo = vP - vHalf;
					vHi = vP + vHalf;
				}
				if(!bHasBounds) { vMin = vLo; vMax = vHi; bHasBounds = true; }
				else
				{
					vMin.x = cMath::Min(vMin.x, vLo.x); vMin.y = cMath::Min(vMin.y, vLo.y); vMin.z = cMath::Min(vMin.z, vLo.z);
					vMax.x = cMath::Max(vMax.x, vHi.x); vMax.y = cMath::Max(vMax.y, vHi.y); vMax.z = cMath::Max(vMax.z, vHi.z);
				}
			}
		}
		if(bHasBounds)
			AppendPresetExtraActions(pCompoundAction, apWorld, lBodyID, vMin, vMax, aPreset);

		const cBodyPresetDef& def = GetBodyPresetDef(aPreset);
		if(def.mpEntityType && def.mpEntityType[0] != '\0')
			apWorld->ApplyEntityClassPreset(def.mpEntityType, def.mpEntitySubType ? def.mpEntitySubType : "");
	}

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

//---------------------------------------------------------------------------
// Smart Multi-Box Hybrid OBB + 3D Voxel Decomposition
//   - Stage 1: Detects tilted flat slabs (easels, ramps, roofs, drawing boards)
//              and tilted struts/legs (A-frames, angled legs) -> crisp Oriented Boxes!
//   - Stage 2: Axis-aligned 3D voxel decomposition on remaining geometry
//              (tables, chairs, gates, statues, shelves)!
//---------------------------------------------------------------------------

namespace
{
	struct sFitTri
	{
		cVector3f a, b, c;
		cVector3f n;
		cVector3f center;
		float fArea;
		bool bUsed;
	};

	static bool IsNearlyAxisAligned(const cVector3f& avDir)
	{
		float ax = fabsf(avDir.x), ay = fabsf(avDir.y), az = fabsf(avDir.z);
		return (cMath::Max(ax, cMath::Max(ay, az)) >= 0.965f); // within ~15 deg of world X/Y/Z
	}

	static cVector3f BasisToHplEuler(const cVector3f& avR, const cVector3f& avU, const cVector3f& avF)
	{
		cVector3f r = avR; r.Normalize();
		cVector3f u = avU; u.Normalize();
		cVector3f f = avF; f.Normalize();
		// Ensure exact right-handed orthonormal frame (det = +1)
		if(cMath::Vector3Dot(cMath::Vector3Cross(r, u), f) < 0.0f)
			f = f * -1.0f;
		u = cMath::Vector3Cross(f, r);
		u.Normalize();

		// HPL2 transforms column vectors: p_world = M * p_local where M = Rz(z)*Ry(y)*Rx(x),
		// so columns 0, 1, 2 of M are local axes (r, u, f).
		float m00 = r.x, m01 = u.x;
		float m10 = r.y, m11 = u.y;
		float m20 = r.z, m21 = u.z, m22 = f.z;

		cVector3f vAngles(0);
		if(m20 <= -0.99999f)
		{
			// Gimbal lock: y = +pi/2, set z = 0 -> m01 = sin(x), m11 = cos(x)
			vAngles.y = kPi2f;
			vAngles.x = atan2f(m01, m11);
			vAngles.z = 0.0f;
		}
		else if(m20 >= 0.99999f)
		{
			// Gimbal lock: y = -pi/2, set z = 0 -> m01 = -sin(x), m11 = cos(x)
			vAngles.y = -kPi2f;
			vAngles.x = atan2f(-m01, m11);
			vAngles.z = 0.0f;
		}
		else
		{
			vAngles.x = atan2f(m21, m22);
			vAngles.y = -asinf(cMath::Clamp(m20, -1.0f, 1.0f));
			vAngles.z = atan2f(m10, m00);
		}
		return vAngles;
	}

	// Exact 3x3 symmetric Jacobi eigensolver -> returns 3 unit eigenvectors sorted by descending eigenvalue
	static void SolveSymmetricEigen3x3(const float aMat[3][3], cVector3f avOutAxes[3], float afOutVals[3])
	{
		float A[3][3];
		float V[3][3] = { {1,0,0}, {0,1,0}, {0,0,1} };
		for(int i = 0; i < 3; ++i)
			for(int j = 0; j < 3; ++j)
				A[i][j] = aMat[i][j];

		for(int iter = 0; iter < 24; ++iter)
		{
			// Find largest off-diagonal element
			int p = 0, q = 1;
			float fMaxOff = fabsf(A[0][1]);
			if(fabsf(A[0][2]) > fMaxOff) { fMaxOff = fabsf(A[0][2]); p = 0; q = 2; }
			if(fabsf(A[1][2]) > fMaxOff) { fMaxOff = fabsf(A[1][2]); p = 1; q = 2; }
			if(fMaxOff < 1e-8f) break;

			float diff = A[q][q] - A[p][p];
			float t = 0.0f;
			if(fabsf(A[p][q]) < fabsf(diff) * 1e-12f)
				t = A[p][q] / diff;
			else
			{
				float phi = diff / (2.0f * A[p][q]);
				t = 1.0f / (fabsf(phi) + sqrtf(phi * phi + 1.0f));
				if(phi < 0.0f) t = -t;
			}
			float c = 1.0f / sqrtf(1.0f + t * t);
			float s = t * c;
			float tau = s / (1.0f + c);
			float h = t * A[p][q];

			A[p][p] -= h;
			A[q][q] += h;
			A[p][q] = A[q][p] = 0.0f;

			for(int r = 0; r < 3; ++r)
			{
				if(r != p && r != q)
				{
					float arp = A[r][p], arq = A[r][q];
					A[r][p] = A[p][r] = arp - s * (arq + tau * arp);
					A[r][q] = A[q][r] = arq + s * (arp - tau * arq);
				}
				float vrp = V[r][p], vrq = V[r][q];
				V[r][p] = vrp - s * (vrq + tau * vrp);
				V[r][q] = vrq + s * (vrp - tau * vrq);
			}
		}

		int ord[3] = { 0, 1, 2 };
		float d[3] = { A[0][0], A[1][1], A[2][2] };
		if(d[ord[1]] > d[ord[0]]) { int tmp = ord[0]; ord[0] = ord[1]; ord[1] = tmp; }
		if(d[ord[2]] > d[ord[1]]) { int tmp = ord[1]; ord[1] = ord[2]; ord[2] = tmp; }
		if(d[ord[1]] > d[ord[0]]) { int tmp = ord[0]; ord[0] = ord[1]; ord[1] = tmp; }

		for(int k = 0; k < 3; ++k)
		{
			int col = ord[k];
			avOutAxes[k] = cVector3f(V[0][col], V[1][col], V[2][col]);
			if(avOutAxes[k].Length() > 1e-6f) avOutAxes[k].Normalize();
			else avOutAxes[k] = cVector3f(k == 0 ? 1.0f : 0.0f, k == 1 ? 1.0f : 0.0f, k == 2 ? 1.0f : 0.0f);
			afOutVals[k] = d[col];
		}
	}

	static void ComputeOBBInFrame(const std::vector<sFitTri>& avTris,
								  const std::vector<int>& avIndices,
								  const cVector3f& avR, const cVector3f& avU, const cVector3f& avF,
								  cEntityWrapperBodyShape::sFittedBox& aOutBox,
								  float& afOutVol)
	{
		cVector3f lo(1e30f), hi(-1e30f);
		for(size_t i = 0; i < avIndices.size(); ++i)
		{
			const sFitTri& tr = avTris[avIndices[i]];
			const cVector3f pts[3] = { tr.a, tr.b, tr.c };
			for(int k = 0; k < 3; ++k)
			{
				float px = cMath::Vector3Dot(pts[k], avR);
				float py = cMath::Vector3Dot(pts[k], avU);
				float pz = cMath::Vector3Dot(pts[k], avF);
				if(px < lo.x) lo.x = px; if(py < lo.y) lo.y = py; if(pz < lo.z) lo.z = pz;
				if(px > hi.x) hi.x = px; if(py > hi.y) hi.y = py; if(pz > hi.z) hi.z = pz;
			}
		}
		cVector3f vC = (lo + hi) * 0.5f;
		cVector3f vS = hi - lo;
		vS.x = cMath::Max(0.02f, vS.x);
		vS.y = cMath::Max(0.02f, vS.y);
		vS.z = cMath::Max(0.02f, vS.z);

		aOutBox.mvPos   = avR * vC.x + avU * vC.y + avF * vC.z;
		aOutBox.mvRot   = BasisToHplEuler(avR, avU, avF);
		aOutBox.mvScale = vS;
		afOutVol = vS.x * vS.y * vS.z;
	}

	static float ComputeAABBVolume(const std::vector<sFitTri>& avTris, const std::vector<int>& avIndices)
	{
		cVector3f lo(1e30f), hi(-1e30f);
		for(size_t i = 0; i < avIndices.size(); ++i)
		{
			const sFitTri& tr = avTris[avIndices[i]];
			const cVector3f pts[3] = { tr.a, tr.b, tr.c };
			for(int k = 0; k < 3; ++k)
			{
				if(pts[k].x < lo.x) lo.x = pts[k].x; if(pts[k].y < lo.y) lo.y = pts[k].y; if(pts[k].z < lo.z) lo.z = pts[k].z;
				if(pts[k].x > hi.x) hi.x = pts[k].x; if(pts[k].y > hi.y) hi.y = pts[k].y; if(pts[k].z > hi.z) hi.z = pts[k].z;
			}
		}
		cVector3f s = hi - lo;
		return cMath::Max(0.02f, s.x) * cMath::Max(0.02f, s.y) * cMath::Max(0.02f, s.z);
	}
}

bool cEntityWrapperBodyShape::ComputeSmartMultiBoxes(const tEntityWrapperList& alstSubMeshes,
													 int alMaxBoxes,
													 std::vector<sFittedBox>& avOutBoxes)
{
	avOutBoxes.clear();
	if(alstSubMeshes.empty()) return false;
	alMaxBoxes = cMath::Clamp(alMaxBoxes, 2, 32);

	// 1. Gather all world-space triangles and exact overall bounds
	std::vector<sFitTri> vTris;
	cVector3f vMin(1e30f), vMax(-1e30f);
	float fTotalArea = 0.0f;

	for(tEntityWrapperList::const_iterator it = alstSubMeshes.begin(); it != alstSubMeshes.end(); ++it)
	{
		iEntityWrapper* pEnt = *it;
		if(pEnt == NULL || pEnt->GetTypeID() != eEditorEntityType_SubMesh) continue;
		iEngineEntity* pEngEnt = pEnt->GetEngineEntity();
		if(pEngEnt == NULL || pEngEnt->GetEntity() == NULL) continue;

		cSubMeshEntity* pSub = (cSubMeshEntity*)pEngEnt->GetEntity();
		iVertexBuffer* pVB = pSub->GetVertexBuffer();
		if(pVB == NULL || pVB->GetVertexNum() <= 0) continue;

		const float* pPos = pVB->GetFloatArray(eVertexBufferElement_Position);
		int lStride = pVB->GetElementNum(eVertexBufferElement_Position);
		int lVtxNum = pVB->GetVertexNum();
		const unsigned int* pIdx = pVB->GetIndices();
		int lIdxNum = pVB->GetIndexNum();
		if(pPos == NULL || lStride < 3) continue;

		const cMatrixf& mtxWorld = pSub->GetWorldMatrix();
		std::vector<cVector3f> vVerts(lVtxNum);
		for(int v = 0; v < lVtxNum; ++v)
		{
			const float* fp = pPos + v * lStride;
			cVector3f w = cMath::MatrixMul(mtxWorld, cVector3f(fp[0], fp[1], fp[2]));
			vVerts[v] = w;
			if(w.x < vMin.x) vMin.x = w.x;
			if(w.y < vMin.y) vMin.y = w.y;
			if(w.z < vMin.z) vMin.z = w.z;
			if(w.x > vMax.x) vMax.x = w.x;
			if(w.y > vMax.y) vMax.y = w.y;
			if(w.z > vMax.z) vMax.z = w.z;
		}

		auto AddTri = [&](const cVector3f& a, const cVector3f& b, const cVector3f& c)
		{
			cVector3f cr = cMath::Vector3Cross(b - a, c - a);
			float fLen = cr.Length();
			if(fLen < 1e-7f) return;
			sFitTri t;
			t.a = a; t.b = b; t.c = c;
			t.n = cr / fLen;
			t.center = (a + b + c) * (1.0f / 3.0f);
			t.fArea = fLen * 0.5f;
			t.bUsed = false;
			fTotalArea += t.fArea;
			vTris.push_back(t);
		};

		if(pIdx && lIdxNum >= 3)
		{
			vTris.reserve(vTris.size() + lIdxNum / 3);
			for(int i = 0; i + 2 < lIdxNum; i += 3)
			{
				unsigned int i0 = pIdx[i], i1 = pIdx[i + 1], i2 = pIdx[i + 2];
				if((int)i0 < lVtxNum && (int)i1 < lVtxNum && (int)i2 < lVtxNum)
					AddTri(vVerts[i0], vVerts[i1], vVerts[i2]);
			}
		}
		else
		{
			for(int i = 0; i + 2 < lVtxNum; i += 3)
				AddTri(vVerts[i], vVerts[i + 1], vVerts[i + 2]);
		}
	}

	if(vTris.empty())
	{
		cVector3f fbMin, fbMax;
		if(ComputeSubMeshesWorldBounds(alstSubMeshes, fbMin, fbMax))
		{
			sFittedBox fb;
			ComputeFittedShapeTransform(fbMin, fbMax, eEditorBodyShape_Box, eShapeFitAxis_Auto, fb.mvPos, fb.mvRot, fb.mvScale);
			avOutBoxes.push_back(fb);
			return true;
		}
		return false;
	}

	cVector3f vOverallSize = vMax - vMin;
	float fOverallMaxDim = cMath::Max(0.05f, cMath::Max(vOverallSize.x, cMath::Max(vOverallSize.y, vOverallSize.z)));

	// =========================================================================
	// STAGE 1A: Tilted Planar Slab Extractor (catches tilted easels, layout boards,
	//           slanted desks, ramps, angled roofs as ONE crisp tilted OBB!)
	// =========================================================================
	for(int lSlabPass = 0; lSlabPass < 3 && (int)avOutBoxes.size() < alMaxBoxes - 1; ++lSlabPass)
	{
		// Cluster unused non-axis-aligned triangle normals (sign-invariant so front & back faces merge!)
		struct sNormCluster { cVector3f sumN; float area; };
		std::vector<sNormCluster> vClusters;
		for(size_t i = 0; i < vTris.size(); ++i)
		{
			if(vTris[i].bUsed || IsNearlyAxisAligned(vTris[i].n)) continue;
			cVector3f cn = vTris[i].n;
			// Canonical hemisphere sign
			if(cn.z < -1e-4f || (fabsf(cn.z) <= 1e-4f && (cn.y < -1e-4f || (fabsf(cn.y) <= 1e-4f && cn.x < 0.0f))))
				cn = cn * -1.0f;

			bool bMerged = false;
			for(size_t c = 0; c < vClusters.size(); ++c)
			{
				cVector3f avg = vClusters[c].sumN;
				if(avg.Length() > 1e-6f) avg.Normalize();
				if(cMath::Vector3Dot(avg, cn) > 0.965f) // within ~15 deg
				{
					vClusters[c].sumN += cn * vTris[i].fArea;
					vClusters[c].area += vTris[i].fArea;
					bMerged = true;
					break;
				}
			}
			if(!bMerged && vClusters.size() < 32)
			{
				sNormCluster nc = { cn * vTris[i].fArea, vTris[i].fArea };
				vClusters.push_back(nc);
			}
		}

		// Pick dominant tilted plane cluster (must account for >= 10% of mesh surface area!)
		int lBestC = -1;
		float fBestArea = fTotalArea * 0.10f;
		for(size_t c = 0; c < vClusters.size(); ++c)
		{
			if(vClusters[c].area > fBestArea) { fBestArea = vClusters[c].area; lBestC = (int)c; }
		}
		if(lBestC < 0) break;

		cVector3f vN = vClusters[lBestC].sumN;
		if(vN.Length() < 1e-6f) break;
		vN.Normalize();
		if(IsNearlyAxisAligned(vN)) break;

		// Build clean right-handed basis (vU, vV, vN) with vU horizontal along the board's width
		cVector3f vRefUp = (fabsf(vN.y) < 0.92f) ? cVector3f(0, 1, 0) : cVector3f(1, 0, 0);
		cVector3f vU = cMath::Vector3Cross(vRefUp, vN);
		vU.Normalize();
		cVector3f vV = cMath::Vector3Cross(vN, vU);
		vV.Normalize();

		// Find all unused triangles aligned with this tilted plane (front & back faces of the board)
		std::vector<int> vPlaneTris;
		for(size_t i = 0; i < vTris.size(); ++i)
		{
			if(vTris[i].bUsed) continue;
			if(fabsf(cMath::Vector3Dot(vTris[i].n, vN)) > 0.94f)
				vPlaneTris.push_back((int)i);
		}
		if(vPlaneTris.empty()) break;

		// Find tightest dense slab band along vN (weighted median +/- slab thickness)
		// Group plane triangles by N-projection into 1D bins to isolate the main slab (ignores distant parallel faces)
		float fMinN = 1e30f, fMaxN = -1e30f;
		for(size_t i = 0; i < vPlaneTris.size(); ++i)
		{
			float d = cMath::Vector3Dot(vTris[vPlaneTris[i]].center, vN);
			if(d < fMinN) fMinN = d;
			if(d > fMaxN) fMaxN = d;
		}
		// Compute area-weighted center along vN around peak density in O(N log N) using a sliding window
		float fBandHalf = cMath::Max(0.06f, fOverallMaxDim * 0.10f);
		float fBestBandCenter = (fMinN + fMaxN) * 0.5f;
		float fBestBandArea = 0.0f;
		{
			struct sProjTri { float d; float area; };
			std::vector<sProjTri> vProj(vPlaneTris.size());
			for(size_t i = 0; i < vPlaneTris.size(); ++i)
			{
				vProj[i].d = cMath::Vector3Dot(vTris[vPlaneTris[i]].center, vN);
				vProj[i].area = vTris[vPlaneTris[i]].fArea;
			}
			std::sort(vProj.begin(), vProj.end(), [](const sProjTri& a, const sProjTri& b){ return a.d < b.d; });
			size_t lL = 0, lR = 0;
			float fWinArea = 0.0f;
			for(size_t i = 0; i < vProj.size(); ++i)
			{
				float cD = vProj[i].d;
				while(lR < vProj.size() && vProj[lR].d <= cD + fBandHalf)
					fWinArea += vProj[lR++].area;
				while(lL < lR && vProj[lL].d < cD - fBandHalf)
					fWinArea -= vProj[lL++].area;
				if(fWinArea > fBestBandArea) { fBestBandArea = fWinArea; fBestBandCenter = cD; }
			}
		}

		// Collect planar triangles inside this slab band + refine exact UV & N bounds
		std::vector<int> vSlabTris;
		std::vector<unsigned char> vInSlab(vTris.size(), 0);
		cVector3f sLo(1e30f), sHi(-1e30f);
		for(size_t i = 0; i < vPlaneTris.size(); ++i)
		{
			int ti = vPlaneTris[i];
			float d = cMath::Vector3Dot(vTris[ti].center, vN);
			if(fabsf(d - fBestBandCenter) <= fBandHalf)
			{
				vSlabTris.push_back(ti);
				vInSlab[ti] = 1;
				const cVector3f pts[3] = { vTris[ti].a, vTris[ti].b, vTris[ti].c };
				for(int k = 0; k < 3; ++k)
				{
					float pu = cMath::Vector3Dot(pts[k], vU);
					float pv = cMath::Vector3Dot(pts[k], vV);
					float pn = cMath::Vector3Dot(pts[k], vN);
					if(pu < sLo.x) sLo.x = pu; if(pv < sLo.y) sLo.y = pv; if(pn < sLo.z) sLo.z = pn;
					if(pu > sHi.x) sHi.x = pu; if(pv > sHi.y) sHi.y = pv; if(pn > sHi.z) sHi.z = pn;
				}
			}
		}
		if(vSlabTris.empty()) break;

		// Verify this is genuinely a flat tilted slab (thin along vN AND OBB saves >= 35% volume vs AABB!)
		float fSpanU = sHi.x - sLo.x;
		float fSpanV = sHi.y - sLo.y;
		float fSpanN = sHi.z - sLo.z;
		if(fSpanN > cMath::Max(fSpanU, fSpanV) * 0.35f) break;

		// Also absorb thin side-edge trim triangles lying strictly inside this slab's OBB
		float fPad = 0.015f;
		for(size_t i = 0; i < vTris.size(); ++i)
		{
			if(vTris[i].bUsed || vInSlab[i]) continue;
			float cu = cMath::Vector3Dot(vTris[i].center, vU);
			float cv = cMath::Vector3Dot(vTris[i].center, vV);
			float cn = cMath::Vector3Dot(vTris[i].center, vN);
			if(cu >= sLo.x - fPad && cu <= sHi.x + fPad &&
			   cv >= sLo.y - fPad && cv <= sHi.y + fPad &&
			   cn >= sLo.z - fPad && cn <= sHi.z + fPad)
			{
				// Only absorb if all 3 vertices stay within the slab thickness (+tiny margin)
				bool bAllInN = true;
				const cVector3f pts[3] = { vTris[i].a, vTris[i].b, vTris[i].c };
				for(int k = 0; k < 3; ++k)
				{
					float pn = cMath::Vector3Dot(pts[k], vN);
					if(pn < sLo.z - 0.025f || pn > sHi.z + 0.025f) { bAllInN = false; break; }
				}
				if(bAllInN) vSlabTris.push_back((int)i);
			}
		}

		// Refine optimal rotation angle inside the UV plane to minimize slab rectangle area
		sFittedBox bestSlabBox;
		float fBestSlabVol = 1e30f;
		for(int deg = 0; deg < 90; deg += 5)
		{
			float rad = (float)deg * (kPif / 180.0f);
			float ca = cosf(rad), sa = sinf(rad);
			cVector3f rU = vU * ca + vV * sa;
			cVector3f rV = vV * ca - vU * sa;
			sFittedBox cand;
			float fVol = 0.0f;
			ComputeOBBInFrame(vTris, vSlabTris, rU, rV, vN, cand, fVol);
			if(fVol < fBestSlabVol) { fBestSlabVol = fVol; bestSlabBox = cand; }
		}

		float fAabbVol = ComputeAABBVolume(vTris, vSlabTris);
		if(fBestSlabVol < fAabbVol * 0.65f)
		{
			avOutBoxes.push_back(bestSlabBox);
			for(size_t i = 0; i < vSlabTris.size(); ++i)
				vTris[vSlabTris[i]].bUsed = true;
		}
		else
		{
			break;
		}
	}

	// =========================================================================
	// STAGE 1B: Connected-Component PCA Tilted Beam / Leg Extractor
	//           (Catches angled A-frame legs, diagonal braces, tilted planks!)
	// =========================================================================
	if((int)avOutBoxes.size() < alMaxBoxes)
	{
		// Build spatial vertex weld buckets (5mm precision) to find connected triangle shells among remaining tris
		std::vector<int> vUnusedIdx;
		for(size_t i = 0; i < vTris.size(); ++i)
			if(!vTris[i].bUsed) vUnusedIdx.push_back((int)i);

		if(!vUnusedIdx.empty())
		{
			// Quantized key -> list of unused indices
			std::map<long long, std::vector<int> > mapVtxToTris;
			auto QuantKey = [](const cVector3f& p) -> long long
			{
				long long qx = (long long)floorf(p.x * 200.0f + 0.5f) + 500000LL;
				long long qy = (long long)floorf(p.y * 200.0f + 0.5f) + 500000LL;
				long long qz = (long long)floorf(p.z * 200.0f + 0.5f) + 500000LL;
				return ((qx & 0xFFFFFLL) << 40) | ((qy & 0xFFFFFLL) << 20) | (qz & 0xFFFFFLL);
			};

			for(size_t k = 0; k < vUnusedIdx.size(); ++k)
			{
				int ti = vUnusedIdx[k];
				mapVtxToTris[QuantKey(vTris[ti].a)].push_back(ti);
				mapVtxToTris[QuantKey(vTris[ti].b)].push_back(ti);
				mapVtxToTris[QuantKey(vTris[ti].c)].push_back(ti);
			}

			std::vector<unsigned char> vVisited(vTris.size(), 0);
			std::vector<std::vector<int> > vComps;
			for(size_t k = 0; k < vUnusedIdx.size(); ++k)
			{
				int startTi = vUnusedIdx[k];
				if(vVisited[startTi]) continue;

				std::vector<int> comp;
				std::vector<int> stack;
				stack.push_back(startTi);
				vVisited[startTi] = 1;
				while(!stack.empty())
				{
					int cur = stack.back();
					stack.pop_back();
					comp.push_back(cur);
					const cVector3f pts[3] = { vTris[cur].a, vTris[cur].b, vTris[cur].c };
					for(int p = 0; p < 3; ++p)
					{
						const std::vector<int>& adj = mapVtxToTris[QuantKey(pts[p])];
						for(size_t a = 0; a < adj.size(); ++a)
						{
							int nb = adj[a];
							if(!vVisited[nb] && !vTris[nb].bUsed)
							{
								vVisited[nb] = 1;
								stack.push_back(nb);
							}
						}
					}
				}
				vComps.push_back(comp);
			}

			// Sort components by total surface area descending so main legs/beams take priority
			std::sort(vComps.begin(), vComps.end(), [&vTris](const std::vector<int>& a, const std::vector<int>& b)
			{
				float sa = 0.0f, sb = 0.0f;
				for(size_t i = 0; i < a.size(); ++i) sa += vTris[a[i]].fArea;
				for(size_t i = 0; i < b.size(); ++i) sb += vTris[b[i]].fArea;
				return sa > sb;
			});

			for(size_t ci = 0; ci < vComps.size() && (int)avOutBoxes.size() < alMaxBoxes; ++ci)
			{
				const std::vector<int>& comp = vComps[ci];
				if(comp.size() < 2) continue;

				// Compute area-weighted mean and covariance matrix for 3D PCA
				cVector3f vMean(0);
				float fSumA = 0.0f;
				for(size_t i = 0; i < comp.size(); ++i)
				{
					vMean += vTris[comp[i]].center * vTris[comp[i]].fArea;
					fSumA += vTris[comp[i]].fArea;
				}
				if(fSumA < fTotalArea * 0.008f) continue;
				vMean = vMean / fSumA;

				float cov[3][3] = { {0,0,0}, {0,0,0}, {0,0,0} };
				for(size_t i = 0; i < comp.size(); ++i)
				{
					const sFitTri& tr = vTris[comp[i]];
					const cVector3f pts[3] = { tr.a, tr.b, tr.c };
					float w = tr.fArea / 3.0f;
					for(int k = 0; k < 3; ++k)
					{
						cVector3f d = pts[k] - vMean;
						cov[0][0] += w * d.x * d.x; cov[0][1] += w * d.x * d.y; cov[0][2] += w * d.x * d.z;
						cov[1][1] += w * d.y * d.y; cov[1][2] += w * d.y * d.z; cov[2][2] += w * d.z * d.z;
					}
				}
				cov[1][0] = cov[0][1]; cov[2][0] = cov[0][2]; cov[2][1] = cov[1][2];

				cVector3f vAxes[3];
				float fVals[3];
				SolveSymmetricEigen3x3(cov, vAxes, fVals);

				// Only convert to a tilted OBB if its principal axis is genuinely tilted off world axes!
				if(IsNearlyAxisAligned(vAxes[0]) && IsNearlyAxisAligned(vAxes[1]))
					continue;

				// Refine secondary axes around vAxes[0] (18 angles) to get razor-tight cross-section!
				cVector3f vMain = vAxes[0]; vMain.Normalize();
				cVector3f vTmp = (fabsf(vMain.y) < 0.9f) ? cVector3f(0,1,0) : cVector3f(1,0,0);
				cVector3f vB1 = cMath::Vector3Cross(vTmp, vMain); vB1.Normalize();
				cVector3f vB2 = cMath::Vector3Cross(vMain, vB1); vB2.Normalize();

				sFittedBox bestCompBox;
				float fBestVol = 1e30f;
				for(int deg = 0; deg < 90; deg += 5)
				{
					float rad = (float)deg * (kPif / 180.0f);
					float ca = cosf(rad), sa = sinf(rad);
					cVector3f r1 = vB1 * ca + vB2 * sa;
					cVector3f r2 = vB2 * ca - vB1 * sa;
					sFittedBox cand;
					float fVol = 0.0f;
					ComputeOBBInFrame(vTris, comp, vMain, r1, r2, cand, fVol);
					if(fVol < fBestVol) { fBestVol = fVol; bestCompBox = cand; }
				}

				float fAabbVol = ComputeAABBVolume(vTris, comp);
				// Accept tilted OBB only when it dramatically beats AABB (>38% tighter) AND is beam/plank-like!
				float fMinS = cMath::Min(bestCompBox.mvScale.x, cMath::Min(bestCompBox.mvScale.y, bestCompBox.mvScale.z));
				float fMaxS = cMath::Max(bestCompBox.mvScale.x, cMath::Max(bestCompBox.mvScale.y, bestCompBox.mvScale.z));
				if(fBestVol < fAabbVol * 0.62f && (fMinS / cMath::Max(0.01f, fMaxS)) < 0.45f)
				{
					avOutBoxes.push_back(bestCompBox);
					for(size_t i = 0; i < comp.size(); ++i)
						vTris[comp[i]].bUsed = true;
				}
			}
		}
	}

	// =========================================================================
	// STAGE 2: Axis-Aligned 3D Voxel Box Decomposition on Remaining Geometry
	//          (Tables, Chairs, Pianos, Gates, Statues, Ledges, Crossbars!)
	// =========================================================================
	int lRemBudget = alMaxBoxes - (int)avOutBoxes.size();
	std::vector<int> vRemTris;
	cVector3f rMin(1e30f), rMax(-1e30f);
	float fRemArea = 0.0f;
	for(size_t i = 0; i < vTris.size(); ++i)
	{
		if(vTris[i].bUsed) continue;
		vRemTris.push_back((int)i);
		fRemArea += vTris[i].fArea;
		const cVector3f pts[3] = { vTris[i].a, vTris[i].b, vTris[i].c };
		for(int k = 0; k < 3; ++k)
		{
			if(pts[k].x < rMin.x) rMin.x = pts[k].x; if(pts[k].y < rMin.y) rMin.y = pts[k].y; if(pts[k].z < rMin.z) rMin.z = pts[k].z;
			if(pts[k].x > rMax.x) rMax.x = pts[k].x; if(pts[k].y > rMax.y) rMax.y = pts[k].y; if(pts[k].z > rMax.z) rMax.z = pts[k].z;
		}
	}

	if(vRemTris.empty() || lRemBudget <= 0 || (!avOutBoxes.empty() && fRemArea < fTotalArea * 0.015f))
	{
		if(avOutBoxes.empty())
		{
			sFittedBox fb;
			ComputeFittedShapeTransform(vMin, vMax, eEditorBodyShape_Box, eShapeFitAxis_Auto, fb.mvPos, fb.mvRot, fb.mvScale);
			avOutBoxes.push_back(fb);
		}
		return true;
	}

	cVector3f vSize = rMax - rMin;
	float fMaxDim = cMath::Max(0.02f, cMath::Max(vSize.x, cMath::Max(vSize.y, vSize.z)));
	float fTargetRes = (alMaxBoxes >= 20) ? 24.0f : ((alMaxBoxes >= 10) ? 20.0f : 16.0f);
	float fBaseCell = fMaxDim / fTargetRes;

	int nx = cMath::Clamp((int)ceilf(vSize.x / fBaseCell), 1, 26);
	int ny = cMath::Clamp((int)ceilf(vSize.y / fBaseCell), 1, 26);
	int nz = cMath::Clamp((int)ceilf(vSize.z / fBaseCell), 1, 26);

	cVector3f vCellSize(
		cMath::Max(0.002f, vSize.x / (float)nx),
		cMath::Max(0.002f, vSize.y / (float)ny),
		cMath::Max(0.002f, vSize.z / (float)nz));

	const int lTotal = nx * ny * nz;
	auto Idx = [nx, ny](int x, int y, int z) -> int { return (z * ny + y) * nx + x; };

	std::vector<unsigned char> vOcc(lTotal, 0);
	std::vector<cVector3f> vCellMin(lTotal, cVector3f(1e30f));
	std::vector<cVector3f> vCellMax(lTotal, cVector3f(-1e30f));

	auto MarkSample = [&](const cVector3f& p)
	{
		int ix = cMath::Clamp((int)((p.x - rMin.x) / vCellSize.x), 0, nx - 1);
		int iy = cMath::Clamp((int)((p.y - rMin.y) / vCellSize.y), 0, ny - 1);
		int iz = cMath::Clamp((int)((p.z - rMin.z) / vCellSize.z), 0, nz - 1);
		int id = Idx(ix, iy, iz);
		vOcc[id] = 1;
		cVector3f& cLo = vCellMin[id];
		cVector3f& cHi = vCellMax[id];
		if(p.x < cLo.x) cLo.x = p.x; if(p.y < cLo.y) cLo.y = p.y; if(p.z < cLo.z) cLo.z = p.z;
		if(p.x > cHi.x) cHi.x = p.x; if(p.y > cHi.y) cHi.y = p.y; if(p.z > cHi.z) cHi.z = p.z;
	};

	// Rasterize remaining triangle surfaces densely onto the 3D grid using per-axis cell spans
	auto EdgeCellSpan = [&](const cVector3f& p0, const cVector3f& p1) -> float
	{
		float sx = fabsf(p1.x - p0.x) / vCellSize.x;
		float sy = fabsf(p1.y - p0.y) / vCellSize.y;
		float sz = fabsf(p1.z - p0.z) / vCellSize.z;
		return cMath::Max(sx, cMath::Max(sy, sz));
	};
	for(size_t ri = 0; ri < vRemTris.size(); ++ri)
	{
		const sFitTri& tr = vTris[vRemTris[ri]];
		float fSpan = cMath::Max(EdgeCellSpan(tr.a, tr.b),
					  cMath::Max(EdgeCellSpan(tr.b, tr.c), EdgeCellSpan(tr.c, tr.a)));
		int lSteps = cMath::Clamp((int)ceilf(fSpan * 2.2f), 1, 44);

		for(int s = 0; s <= lSteps; ++s)
		{
			float u = (float)s / (float)lSteps;
			int lRem = lSteps - s;
			if(lRem == 0) { MarkSample(tr.b); continue; }
			for(int t = 0; t <= lRem; ++t)
			{
				float v = (float)t / (float)lSteps;
				float w = 1.0f - u - v;
				MarkSample(tr.a * w + tr.b * u + tr.c * v);
			}
		}
	}

	// Fill enclosed hollow interiors (inside thick tabletops/legs/planks) WITHOUT filling open air under tables!
	std::vector<unsigned char> vFilled = vOcc;
	for(int z = 1; z < nz - 1; ++z)
	{
		for(int y = 1; y < ny - 1; ++y)
		{
			for(int x = 1; x < nx - 1; ++x)
			{
				if(vOcc[Idx(x, y, z)]) continue;
				int lx = -1, rx = -1, dy = -1, uy = -1, bz = -1, fz = -1;
				for(int k = x - 1; k >= 0; --k)  if(vOcc[Idx(k, y, z)]) { lx = x - k; break; }
				for(int k = x + 1; k < nx; ++k)  if(vOcc[Idx(k, y, z)]) { rx = k - x; break; }
				if(lx < 0 || rx < 0) continue;
				for(int k = y - 1; k >= 0; --k)  if(vOcc[Idx(x, k, z)]) { dy = y - k; break; }
				for(int k = y + 1; k < ny; ++k)  if(vOcc[Idx(x, k, z)]) { uy = k - y; break; }
				if(dy < 0 || uy < 0) continue;
				for(int k = z - 1; k >= 0; --k)  if(vOcc[Idx(x, y, k)]) { bz = z - k; break; }
				for(int k = z + 1; k < nz; ++k)  if(vOcc[Idx(x, y, k)]) { fz = k - z; break; }
				if(bz < 0 || fz < 0) continue;
				vFilled[Idx(x, y, z)] = 1;
			}
		}
	}
	vOcc.swap(vFilled);

	int lTotalOcc = 0;
	for(int i = 0; i < lTotal; ++i) if(vOcc[i]) ++lTotalOcc;
	if(lTotalOcc <= 0)
		return !avOutBoxes.empty();

	// Greedy Maximal Solid Cuboid Extraction
	struct sVoxBox
	{
		int x0, y0, z0, x1, y1, z1;
		int lCovered;
		sVoxBox() : x0(0), y0(0), z0(0), x1(-1), y1(-1), z1(-1), lCovered(0) {}
	};

	std::vector<unsigned char> vRem = vOcc;
	const float kFaceFillThreshold = 0.88f;

	auto TryExpandAxis = [&](sVoxBox& b, int alAxis, int alDir) -> bool
	{
		int nx0 = b.x0, nx1 = b.x1, ny0 = b.y0, ny1 = b.y1, nz0 = b.z0, nz1 = b.z1;
		if(alAxis == 0) { if(alDir < 0) { if(b.x0 <= 0) return false; nx0 = nx1 = b.x0 - 1; } else { if(b.x1 >= nx - 1) return false; nx0 = nx1 = b.x1 + 1; } }
		if(alAxis == 1) { if(alDir < 0) { if(b.y0 <= 0) return false; ny0 = ny1 = b.y0 - 1; } else { if(b.y1 >= ny - 1) return false; ny0 = ny1 = b.y1 + 1; } }
		if(alAxis == 2) { if(alDir < 0) { if(b.z0 <= 0) return false; nz0 = nz1 = b.z0 - 1; } else { if(b.z1 >= nz - 1) return false; nz0 = nz1 = b.z1 + 1; } }

		int lFaceTotal = 0, lFaceSolid = 0, lFaceRem = 0;
		for(int z = nz0; z <= nz1; ++z)
			for(int y = ny0; y <= ny1; ++y)
				for(int x = nx0; x <= nx1; ++x)
				{
					++lFaceTotal;
					int id = Idx(x, y, z);
					if(vOcc[id]) ++lFaceSolid;
					if(vRem[id]) ++lFaceRem;
				}
		if(lFaceTotal == 0 || lFaceRem == 0) return false;
		if((float)lFaceSolid / (float)lFaceTotal < kFaceFillThreshold) return false;

		if(alAxis == 0) { if(alDir < 0) b.x0--; else b.x1++; }
		if(alAxis == 1) { if(alDir < 0) b.y0--; else b.y1++; }
		if(alAxis == 2) { if(alDir < 0) b.z0--; else b.z1++; }
		b.lCovered += lFaceRem;
		return true;
	};

	auto GrowFromSeed = [&](int sx, int sy, int sz, const int aOrder[3]) -> sVoxBox
	{
		sVoxBox b;
		b.x0 = b.x1 = sx; b.y0 = b.y1 = sy; b.z0 = b.z1 = sz;
		b.lCovered = vRem[Idx(sx, sy, sz)] ? 1 : 0;
		for(int pass = 0; pass < 2; ++pass)
			for(int oi = 0; oi < 3; ++oi)
			{
				int ax = aOrder[oi];
				while(TryExpandAxis(b, ax,  1)) {}
				while(TryExpandAxis(b, ax, -1)) {}
			}
		return b;
	};

	static const int kOrders[3][3] = { { 0, 2, 1 }, { 1, 0, 2 }, { 2, 1, 0 } };

	std::vector<sVoxBox> vPicked;
	int lRemainingOcc = lTotalOcc;
	int lMinUsefulVoxels = cMath::Max(1, (int)(lTotalOcc * 0.005f));

	while(lRemainingOcc >= lMinUsefulVoxels && (int)vPicked.size() < lRemBudget)
	{
		sVoxBox best;
		for(int z = 0; z < nz; ++z)
			for(int y = 0; y < ny; ++y)
				for(int x = 0; x < nx; ++x)
				{
					if(!vRem[Idx(x, y, z)]) continue;
					for(int o = 0; o < 3; ++o)
					{
						sVoxBox cand = GrowFromSeed(x, y, z, kOrders[o]);
						if(cand.lCovered > best.lCovered) best = cand;
					}
				}

		if(best.lCovered < lMinUsefulVoxels && (!vPicked.empty() || !avOutBoxes.empty())) break;
		if(best.lCovered <= 0) break;

		vPicked.push_back(best);
		for(int z = best.z0; z <= best.z1; ++z)
			for(int y = best.y0; y <= best.y1; ++y)
				for(int x = best.x0; x <= best.x1; ++x)
				{
					int id = Idx(x, y, z);
					if(vRem[id]) { vRem[id] = 0; --lRemainingOcc; }
				}
	}

	for(size_t i = 0; i < vPicked.size(); ++i)
	{
		const sVoxBox& b = vPicked[i];
		cVector3f bMin(1e30f), bMax(-1e30f);
		bool bHasAny = false;
		for(int z = b.z0; z <= b.z1; ++z)
			for(int y = b.y0; y <= b.y1; ++y)
				for(int x = b.x0; x <= b.x1; ++x)
				{
					int id = Idx(x, y, z);
					if(vCellMin[id].x <= vCellMax[id].x)
					{
						if(vCellMin[id].x < bMin.x) bMin.x = vCellMin[id].x;
						if(vCellMin[id].y < bMin.y) bMin.y = vCellMin[id].y;
						if(vCellMin[id].z < bMin.z) bMin.z = vCellMin[id].z;
						if(vCellMax[id].x > bMax.x) bMax.x = vCellMax[id].x;
						if(vCellMax[id].y > bMax.y) bMax.y = vCellMax[id].y;
						if(vCellMax[id].z > bMax.z) bMax.z = vCellMax[id].z;
						bHasAny = true;
					}
					else if(vOcc[id])
					{
						cVector3f cLo(rMin.x + x * vCellSize.x, rMin.y + y * vCellSize.y, rMin.z + z * vCellSize.z);
						cVector3f cHi(rMin.x + (x + 1) * vCellSize.x, rMin.y + (y + 1) * vCellSize.y, rMin.z + (z + 1) * vCellSize.z);
						if(cLo.x < bMin.x) bMin.x = cLo.x;
						if(cLo.y < bMin.y) bMin.y = cLo.y;
						if(cLo.z < bMin.z) bMin.z = cLo.z;
						if(cHi.x > bMax.x) bMax.x = cHi.x;
						if(cHi.y > bMax.y) bMax.y = cHi.y;
						if(cHi.z > bMax.z) bMax.z = cHi.z;
						bHasAny = true;
					}
				}

		if(!bHasAny)
		{
			bMin = cVector3f(rMin.x + b.x0 * vCellSize.x, rMin.y + b.y0 * vCellSize.y, rMin.z + b.z0 * vCellSize.z);
			bMax = cVector3f(rMin.x + (b.x1 + 1) * vCellSize.x, rMin.y + (b.y1 + 1) * vCellSize.y, rMin.z + (b.z1 + 1) * vCellSize.z);
		}

		sFittedBox fb;
		ComputeFittedShapeTransform(bMin, bMax, eEditorBodyShape_Box, eShapeFitAxis_Auto, fb.mvPos, fb.mvRot, fb.mvScale);
		avOutBoxes.push_back(fb);
	}

	return !avOutBoxes.empty();
}

//---------------------------------------------------------------------------

iEditorAction* cEntityWrapperBodyShape::CreateActionFitShapeToSubMeshes(iEditorWorld* apWorld,
																		const tEntityWrapperList& alstSubMeshes,
																		eEditorBodyShape aShapeType,
																		eShapeFitAxis aAxis,
																		bool abCreateBodyAndAttach,
																		eBodyPreset aPreset,
																		bool abApplyJointAndType,
																		eShapeFitMode aFitMode,
																		int alMaxBoxes)
{
	if(apWorld==NULL || alstSubMeshes.empty())
		return NULL;

	cVector3f vMin, vMax;
	if(ComputeSubMeshesWorldBounds(alstSubMeshes, vMin, vMax)==false)
		return NULL;

	iEntityWrapperType* pShapeType = apWorld->GetEntityTypeByID(eEditorEntityType_BodyShape);
	if(pShapeType==NULL)
		return NULL;

	// Build list of shape transforms (Single, Smart Multi-Box OBB, or Per-SubMesh!)
	struct sShapeSpec
	{
		eEditorBodyShape mType;
		cVector3f mvPos, mvRot, mvScale;
		tString msName;
	};
	std::vector<sShapeSpec> vSpecs;
	tString sBaseShapeName = (alstSubMeshes.size() == 1) ? ("Shape_" + alstSubMeshes.front()->GetName()) : tString("Shape");

	if(aFitMode == eShapeFitMode_SmartMultiBox)
	{
		std::vector<sFittedBox> vBoxes;
		if(ComputeSmartMultiBoxes(alstSubMeshes, alMaxBoxes, vBoxes) && !vBoxes.empty())
		{
			for(size_t i = 0; i < vBoxes.size(); ++i)
			{
				sShapeSpec sp;
				sp.mType   = eEditorBodyShape_Box;
				sp.mvPos   = vBoxes[i].mvPos;
				sp.mvRot   = vBoxes[i].mvRot;
				sp.mvScale = vBoxes[i].mvScale;
				sp.msName  = sBaseShapeName + "_Part";
				vSpecs.push_back(sp);
			}
		}
	}
	else if(aFitMode == eShapeFitMode_PerSubMesh && alstSubMeshes.size() > 1)
	{
		for(tEntityWrapperList::const_iterator it = alstSubMeshes.begin(); it != alstSubMeshes.end(); ++it)
		{
			tEntityWrapperList lstOne(1, *it);
			cVector3f sMin, sMax;
			if(!ComputeSubMeshesWorldBounds(lstOne, sMin, sMax)) continue;
			sShapeSpec sp;
			sp.mType = aShapeType;
			ComputeFittedShapeTransform(sMin, sMax, aShapeType, aAxis, sp.mvPos, sp.mvRot, sp.mvScale);
			sp.msName = "Shape_" + (*it)->GetName();
			vSpecs.push_back(sp);
		}
	}

	// Fallback / Single mode
	if(vSpecs.empty())
	{
		sShapeSpec sp;
		sp.mType = aShapeType;
		ComputeFittedShapeTransform(vMin, vMax, aShapeType, aAxis, sp.mvPos, sp.mvRot, sp.mvScale);
		sp.msName = sBaseShapeName;
		vSpecs.push_back(sp);
	}

	std::vector<iEntityWrapperData*> vShapeDatas;
	tIntList lstShapeIDs;
	std::set<tString> setReservedNames;
	for(size_t i = 0; i < vSpecs.size(); ++i)
	{
		iEntityWrapperData* pSD = pShapeType->CreateData();
		int lID = apWorld->GetFreeID();
		pSD->SetID(lID);
		tString sCandName = apWorld->GenerateName(vSpecs[i].msName);
		int lSuffix = 2;
		while(setReservedNames.count(sCandName) > 0 || apWorld->IsNameAvailable(sCandName) == false)
		{
			sCandName = vSpecs[i].msName + "_" + cString::ToString(lSuffix++);
		}
		setReservedNames.insert(sCandName);
		pSD->SetName(sCandName);
		pSD->SetString(eShapeStr_ShapeType, EditorBodyShapeToString(vSpecs[i].mType));
		pSD->SetVec3f(eObjVec3f_Position, vSpecs[i].mvPos);
		pSD->SetVec3f(eObjVec3f_Rotation, vSpecs[i].mvRot);
		pSD->SetVec3f(eObjVec3f_Scale, vSpecs[i].mvScale);
		vShapeDatas.push_back(pSD);
		lstShapeIDs.push_back(lID);
	}

	cEditorEditModeSelect* pSelectMode = (cEditorEditModeSelect*)apWorld->GetEditor()->GetEditMode("Select");
	bool bInSelectMode = (pSelectMode != NULL && apWorld->GetEditor()->GetCurrentEditMode() == pSelectMode);

	if(abCreateBodyAndAttach == false)
	{
		cEditorActionCompoundAction* pCompound = hplNew(cEditorActionCompoundAction, ("Fit Shape(s) to SubMesh"));
		for(size_t i = 0; i < vShapeDatas.size(); ++i)
			pCompound->AddAction(hplNew(cEditorActionObjectCreate, (apWorld, vShapeDatas[i])));
		if(bInSelectMode)
			pCompound->AddAction(pSelectMode->CreateSelectEntityAction(lstShapeIDs, eSelectActionType_Select));
		return pCompound;
	}

	// Create ONE compound Body containing ALL generated shapes + Preset physics + SubMeshes + Joint/Light!
	iEntityWrapperType* pBodyType = apWorld->GetEntityTypeByID(eEditorEntityType_Body);
	if(pBodyType==NULL)
	{
		for(size_t i = 0; i < vShapeDatas.size(); ++i) hplDelete(vShapeDatas[i]);
		return NULL;
	}

	iEntityWrapperData* pBodyData = pBodyType->CreateData();
	int lBodyID = apWorld->GetFreeID();
	pBodyData->SetID(lBodyID);

	tString sBaseBodyName = (alstSubMeshes.size() == 1) ? ("Body_" + alstSubMeshes.front()->GetName()) : tString("Body");
	pBodyData->SetName(apWorld->GenerateName(sBaseBodyName));
	if(aPreset != eBodyPreset_Custom)
		ApplyPresetPropertiesToBodyData(apWorld, pBodyData, aPreset);

	tIntList lstSubMeshIDs;
	for(tEntityWrapperList::const_iterator it = alstSubMeshes.begin(); it != alstSubMeshes.end(); ++it)
	{
		if(*it) lstSubMeshIDs.push_back((*it)->GetID());
	}

	cEditorActionCompoundAction* pCompound = hplNew(cEditorActionCompoundAction, ("Create Body from SubMesh"));
	for(size_t i = 0; i < vShapeDatas.size(); ++i)
		pCompound->AddAction(hplNew(cEditorActionObjectCreate, (apWorld, vShapeDatas[i])));
	pCompound->AddAction(hplNew(cEditorActionObjectCreate, (apWorld, pBodyData)));
	pCompound->AddAction(hplNew(cEditorActionBodyAddShapes, (apWorld, lBodyID, lstShapeIDs)));
	pCompound->AddAction(hplNew(cEditorActionEntityAttachChildren, (apWorld, lBodyID, lstSubMeshIDs)));

	if(abApplyJointAndType && aPreset != eBodyPreset_Custom)
	{
		AppendPresetExtraActions(pCompound, apWorld, lBodyID, vMin, vMax, aPreset);
		const cBodyPresetDef& def = GetBodyPresetDef(aPreset);
		if(def.mpEntityType && def.mpEntityType[0] != '\0')
			apWorld->ApplyEntityClassPreset(def.mpEntityType, def.mpEntitySubType ? def.mpEntitySubType : "");
	}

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
