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

#include "EditorWindowEntityEditBoxStaticObject.h"

#include "EntityWrapperStaticObject.h"
#include "EntityWrapperEntity.h"

#include "EditorEditModeSelect.h"
#include "EditorEditModeEntities.h"
#include "EditorAction.h"
#include "EditorActionEntity.h"
#include "EditorWorld.h"

#include "EditorInput.h"

#include <map>

//----------------------------------------------------------------------------
// DOORFRAME -> COMPATIBLE DOORS REGISTRY (from AmnesiaDoorList)
//----------------------------------------------------------------------------

namespace
{
	struct sDoorFramePreset
	{
		const char* mpMeshSuffix;
		const char* const* mvDoors;
		int mlDoorCount;
	};

	static const char* const gvCastleStandardDoors[] = {
		"castle_portcullis",
		"prison", "prison_silent",
		"prison_section", "prison_section_broken", "prison_section_plain",
		"prison_section_plain_static", "prison_section_silent", "prison_section_static",
		"prison_unhinged", "prison_unhinged_hinges",
		"metal", "metal_broken", "metal_silent",
		"castle", "castle_broken", "castle_no_grav", "castle_silent",
		"level_celler", "level_cistern", "level_dungeon",
		"level_engine", "level_hub", "level_wood"
	};

	static const char* const gvCastleArchedDoors[] = {
		"castle_arched01", "castle_arched_no_grav01", "castle_arched01_broken"
	};

	static const char* const gvLargeArchedDoors[] = {
		"castle_gate_arched01", "castle_gate_arched01_open", "level_orb_room_door"
	};

	static const char* const gvPrisonBarsDoors[] = {
		"prison", "prison_silent",
		"prison_section", "prison_section_broken", "prison_section_plain",
		"prison_section_plain_static", "prison_section_silent", "prison_section_static",
		"prison_unhinged", "prison_unhinged_hinges"
	};

	static const char* const gvCellarDoors[] = {
		"cellar_wood01", "cellar_wood01_broken", "cellar_wood01_slow", "cellar_wood01_unhinged",
		"level_celler", "level_cistern", "level_dungeon",
		"level_engine", "level_hub", "level_wood"
	};

	static const char* const gvDungeonStandardDoors[] = {
		"castle_portcullis",
		"prison", "prison_silent",
		"prison_section", "prison_section_broken", "prison_section_plain",
		"prison_section_plain_static", "prison_section_silent", "prison_section_static",
		"prison_unhinged", "prison_unhinged_hinges",
		"metal", "metal_broken", "metal_silent",
		"level_celler", "level_cistern", "level_dungeon",
		"level_engine", "level_hub", "level_wood"
	};

	static const char* const gvDungeonArchedDoors[] = {
		"sewer_arched"
	};

	static const char* const gvMansionDoors[] = {
		"mansion", "mansion_broken", "mansion_off_hinges",
		"level_celler", "level_cistern", "level_dungeon",
		"level_engine", "level_hub", "level_wood"
	};

	#define HPL_ARR_COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

	static const sDoorFramePreset gvDoorFramePresets[] = {
		{ "castlebase/wall/door_frame.dae",                    gvCastleStandardDoors,  HPL_ARR_COUNT(gvCastleStandardDoors) },
		{ "castlebase/wall/door_frame_arched.dae",             gvCastleArchedDoors,    HPL_ARR_COUNT(gvCastleArchedDoors) },
		{ "castlebase/wall/door_frame_large_arched.dae",       gvLargeArchedDoors,     HPL_ARR_COUNT(gvLargeArchedDoors) },
		{ "castlebase/wall/door_frame_large_ornate_arched.dae",gvLargeArchedDoors,     HPL_ARR_COUNT(gvLargeArchedDoors) },
		{ "castlebase/wall/door_frame_plain_worn.dae",         gvCastleStandardDoors,  HPL_ARR_COUNT(gvCastleStandardDoors) },
		{ "castlebase/wall/door_frame_worn.dae",               gvCastleStandardDoors,  HPL_ARR_COUNT(gvCastleStandardDoors) },
		{ "castlebase/wall/prisonbars_door_way.dae",           gvPrisonBarsDoors,      HPL_ARR_COUNT(gvPrisonBarsDoors) },
		{ "cellarbase/wall/door_frame.dae",                    gvCellarDoors,          HPL_ARR_COUNT(gvCellarDoors) },
		{ "dungeonbase/wall/door_frame.dae",                   gvDungeonStandardDoors, HPL_ARR_COUNT(gvDungeonStandardDoors) },
		{ "dungeonbase/wall/door_frame_arched.dae",            gvDungeonArchedDoors,   HPL_ARR_COUNT(gvDungeonArchedDoors) },
		{ "dungeonbase/wall/door_frame_large_entrance.dae",    gvLargeArchedDoors,     HPL_ARR_COUNT(gvLargeArchedDoors) },
		{ "mansionbase/wall/door_frame.dae",                   gvMansionDoors,         HPL_ARR_COUNT(gvMansionDoors) }
	};

	static bool EndsWithPathSegment(const tString& asNormalizedLower, const tString& asSuffixLower)
	{
		if(asNormalizedLower.size() < asSuffixLower.size())
			return false;
		size_t lStart = asNormalizedLower.size() - asSuffixLower.size();
		if(asNormalizedLower.compare(lStart, asSuffixLower.size(), asSuffixLower) != 0)
			return false;
		return (lStart == 0 || asNormalizedLower[lStart - 1] == '/');
	}

	static const sDoorFramePreset* FindDoorFramePreset(const tString& asMeshFilename)
	{
		tString sNorm = cString::ToLowerCase(cString::ReplaceCharTo(asMeshFilename, "\\", "/"));
		for(int i = 0; i < HPL_ARR_COUNT(gvDoorFramePresets); ++i)
		{
			if(EndsWithPathSegment(sNorm, gvDoorFramePresets[i].mpMeshSuffix))
				return &gvDoorFramePresets[i];
		}
		return NULL;
	}

	static bool IsLevelDoorName(const tString& asDoorName)
	{
		tString sLow = cString::ToLowerCase(asDoorName);
		return sLow.find("level_") == 0;
	}

	static bool IsLevelDoorEntityType(iEditorBase* apEditor, const tString& asEntFullPath, const tString& asDoorName)
	{
		if(apEditor && asEntFullPath.empty()==false)
		{
			cResources* pRes = apEditor->GetEngine()->GetResources();
			iXmlDocument* pDoc = pRes->LoadXmlDocument(asEntFullPath);
			if(pDoc)
			{
				cXmlElement* pUserVars = pDoc->GetFirstElement("UserDefinedVariables");
				bool bIsLevel = (pUserVars && pUserVars->GetAttributeString("EntityType") == "LevelDoor");
				pRes->DestroyXmlDocument(pDoc);
				return bIsLevel;
			}
		}
		return IsLevelDoorName(asDoorName);
	}

	static std::map<tString, int> gmapLastDoorChoice;
	static bool gbLastFlipDoor = false;
}

//----------------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////////

//----------------------------------------------------------------------------

cEditorWindowEntityEditBoxStaticObject::cEditorWindowEntityEditBoxStaticObject(cEditorEditModeSelect* apEditMode, cEntityWrapperStaticObject* apObject) : cEditorWindowEntityEditBox(apEditMode,apObject)
{
	mpEntity = apObject;
	mpGDoorPlacer = NULL;
	mpInpDoorChoice = NULL;
	mpInpFlipDoor = NULL;
	mpBPlaceDoor = NULL;
}

//----------------------------------------------------------------------------

cEditorWindowEntityEditBoxStaticObject::~cEditorWindowEntityEditBoxStaticObject()
{
}

//----------------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////////

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxStaticObject::Create()
{
	mpTabGeneral = mpTabs->AddTab(_W("General"));
	mpTabStaticObject = mpTabs->AddTab(_W("Static Object"));

	////////////////////////////////////////
	// Properties in Tab 'General'
	AddPropertyName(mpTabGeneral);
	AddPropertyPosition(mpTabGeneral);
	AddPropertyRotation(mpTabGeneral);
	AddPropertyScale(mpTabGeneral);
	
	cVector3f vPos = cVector3f(10,10,0.1f);
	mpInpName->SetPosition(vPos);
	vPos.y += mpInpName->GetSize().y+5;
	mpInpPosition->SetPosition(vPos);
	vPos.y += mpInpPosition->GetSize().y+5;
	mpInpRotation->SetPosition(vPos);
	vPos.y += mpInpRotation->GetSize().y+5;
	mpInpScale->SetPosition(vPos);
	vPos.y += mpInpScale->GetSize().y+5;

	mpInpMeshFile = CreateInputFile(vPos, _W("Mesh"), "", mpTabGeneral, 100);
	mpInpMeshFile->SetBrowserType(eEditorResourceType_Model);

	vPos.y += mpInpMeshFile->GetSize().y + 12;
	AddDoorPlacerControls(mpTabGeneral, vPos);

    ////////////////////////////////////////
	// Properties in Tab 'Specific'
	AddPropertySetStaticObject(mpTabStaticObject);

	vPos = cVector3f(10,10,0.1f);

	mpInpCastShadows->SetPosition(vPos);
	vPos.y += mpInpCastShadows->GetSize().y+5;
	mpInpCollides->SetPosition(vPos);
}

//----------------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////////
// PROTECTED METHODS
//////////////////////////////////////////////////////////////////////////////

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxStaticObject::AddPropertySetStaticObject(cWidgetTab* apParentTab)
{
	mpInpCastShadows = CreateInputBool(0, _W("Cast shadows"), "", apParentTab);
	mpInpCollides = CreateInputBool(0, _W("Collides"), "", apParentTab);
}

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxStaticObject::AddDoorPlacerControls(cWidgetTab* apParentTab, const cVector3f& avPos)
{
	if(mpEntity == NULL || mpEditor->GetEditMode("Entities") == NULL)
		return;

	const sDoorFramePreset* pPreset = FindDoorFramePreset(mpEntity->GetFilename());
	if(pPreset == NULL || pPreset->mlDoorCount <= 0)
		return;

	msDoorFrameKey = pPreset->mpMeshSuffix;
	mvMatchingDoors.clear();

	mpGDoorPlacer = mpSet->CreateWidgetGroup(cVector3f(6, avPos.y, 0.1f), cVector2f(172, 118), _W("Auto-Place Door"), apParentTab);

	mpInpDoorChoice = CreateInputEnum(cVector3f(8, 12, 0.1f), _W("Door"), "", tWStringList(), mpGDoorPlacer, 156);
	mpInpDoorChoice->SetMaxShownItems(8);

	for(int i = 0; i < pPreset->mlDoorCount; ++i)
	{
		tString sDoor = pPreset->mvDoors[i];
		mvMatchingDoors.push_back(sDoor);

		tWString sDisplay = IsLevelDoorName(sDoor)
			? (_W("[Level] ") + cString::To16Char(sDoor))
			: cString::To16Char(sDoor);
		mpInpDoorChoice->AddValue(sDisplay);
	}

	int lInitialIdx = 0;
	std::map<tString, int>::const_iterator itLast = gmapLastDoorChoice.find(msDoorFrameKey);
	if(itLast != gmapLastDoorChoice.end() && itLast->second >= 0 && itLast->second < (int)mvMatchingDoors.size())
		lInitialIdx = itLast->second;
	mpInpDoorChoice->SetValue(lInitialIdx, false);

	mpInpFlipDoor = CreateInputBool(cVector3f(8, 52, 0.1f), _W("Flip 180 deg"), "", mpGDoorPlacer);
	mpInpFlipDoor->SetValue(gbLastFlipDoor, false);

	mpBPlaceDoor = mpSet->CreateWidgetButton(cVector3f(8, 76, 0.1f), cVector2f(156, 28), _W("Place Door"), mpGDoorPlacer);
	mpBPlaceDoor->SetDefaultFontSize(12.5f);
	mpBPlaceDoor->SetToolTipEnabled(true);
	mpBPlaceDoor->SetToolTip(_W("Place selected door into this doorframe (LevelDoors auto-offset +0.1 Y)"));
	mpBPlaceDoor->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(PlaceDoor_OnPressed));
}

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxStaticObject::PlaceDoor_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpEntity == NULL || mpInpDoorChoice == NULL)
		return true;

	int lChoiceIdx = mpInpDoorChoice->GetValue();
	if(lChoiceIdx < 0 || lChoiceIdx >= (int)mvMatchingDoors.size())
		return true;

	tString sDoorName = mvMatchingDoors[lChoiceIdx];
	gmapLastDoorChoice[msDoorFrameKey] = lChoiceIdx;
	bool bFlip = mpInpFlipDoor ? mpInpFlipDoor->GetValue() : false;
	gbLastFlipDoor = bFlip;

	cEditorEditModeEntities* pEntMode = (cEditorEditModeEntities*)mpEditor->GetEditMode("Entities");
	if(pEntMode == NULL)
		return true;

	cFileSearcher* pFS = mpEditor->GetEngine()->GetResources()->GetFileSearcher();
	tWString sEntFullW = pFS->GetFilePath(sDoorName + ".ent");
	if(sEntFullW.empty())
	{
		mpEditor->ShowMessageBox(_W("Door Not Found"),
								 _W("Could not find entity file: ") + cString::To16Char(sDoorName) + _W(".ent"),
								 _W("OK"), _W(""), NULL, NULL);
		return true;
	}

	tString sEntFullPath = cString::To8Char(sEntFullW);
	iEntityWrapperType* pType = pEntMode->GetTypeFromEntFile(sEntFullPath);
	if(pType == NULL)
		return true;

	iEditorWorld* pWorld = mpEditor->GetEditorWorld();
	iEntityWrapperData* pData = pType->CreateData();
	if(pData == NULL)
		return true;

	bool bIsLevelDoor = IsLevelDoorEntityType(mpEditor, sEntFullPath, sDoorName);

	cVector3f vFramePos = mpEntity->GetPosition();
	cVector3f vFrameRot = mpEntity->GetRotation();
	cMatrixf mtxFrameRot = cMath::MatrixRotate(vFrameRot, eEulerRotationOrder_XYZ);

	cVector3f vDoorPos = vFramePos;
	if(bIsLevelDoor)
		vDoorPos += cMath::MatrixMul(mtxFrameRot, cVector3f(0.0f, 0.1f, 0.0f));

	cVector3f vDoorRot = vFrameRot;
	if(bFlip)
	{
		cMatrixf mtxFlipped = cMath::MatrixMul(mtxFrameRot, cMath::MatrixRotateY(kPif));
		vDoorRot = cMath::MatrixToEulerAngles(mtxFlipped, eEulerRotationOrder_XYZ);
	}

	int lNewID = pWorld->GetFreeID();
	pData->SetID(lNewID);
	pData->SetName(pWorld->GenerateName(sDoorName));
	pData->SetString(eEntityStr_Filename, sEntFullPath);
	pData->SetInt(eEntityInt_FileIndex, pWorld->AddFilenameToIndex("Entities", sEntFullPath));
	pData->SetVec3f(eObjVec3f_Position, vDoorPos);
	pData->SetVec3f(eObjVec3f_Rotation, vDoorRot);
	pData->SetVec3f(eObjVec3f_Scale, cVector3f(1.0f, 1.0f, 1.0f));

	if(pData->PostCreateSetUp()==false)
	{
		hplDelete(pData);
		return true;
	}

	// Single undoable action: create door and select it so user can rotate/lock/configure immediately
	cEditorActionCompoundAction* pCompound = hplNew(cEditorActionCompoundAction, ("Auto-Place Door"));
	pCompound->AddAction(hplNew(cEditorActionObjectCreate, (pWorld, pData)));
	iEditorAction* pClearSel = mpEditMode->CreateSelectEntityAction(tIntList(), eSelectActionType_Clear);
	if(pClearSel) pCompound->AddAction(pClearSel);
	iEditorAction* pSelNew = mpEditMode->CreateSelectEntityAction(tIntList(1, lNewID), eSelectActionType_Select);
	if(pSelNew) pCompound->AddAction(pSelNew);

	// Note: AddAction destroys this EditBox when selection switches to the new door; return immediately
	mpEditor->AddAction(pCompound);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxStaticObject, PlaceDoor_OnPressed);

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxStaticObject::WindowSpecificInputCallback(iEditorInput* apInput)
{
	if(cEditorWindowEntityEditBox::WindowSpecificInputCallback(apInput))
		return true;

	if(apInput == mpInpDoorChoice)
	{
		if(msDoorFrameKey.empty()==false)
			gmapLastDoorChoice[msDoorFrameKey] = mpInpDoorChoice->GetValue();
		return true;
	}
	if(apInput == mpInpFlipDoor)
	{
		gbLastFlipDoor = mpInpFlipDoor->GetValue();
		return true;
	}

	iEditorWorld* pWorld = mpEditor->GetEditorWorld();
	int lID = mpEntity->GetID();
	iEditorAction* pAction = NULL;

	if(apInput==mpInpMeshFile)
	{
		pAction = mpEntity->CreateSetPropertyActionString(eStaticObjectStr_Filename, cString::To8Char(mpInpMeshFile->GetFullPath()));
	}
	else if(apInput==mpInpCastShadows)
	{
		pAction = mpEntity->CreateSetPropertyActionBool( eStaticObjectBool_CastShadows, mpInpCastShadows->GetValue());
	}
	else if(apInput==mpInpCollides)
	{
		pAction = mpEntity->CreateSetPropertyActionBool( eStaticObjectBool_Collides, mpInpCollides->GetValue());
	}

	mpEditor->AddAction(pAction);

	return true;
}

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxStaticObject::OnUpdate(float afTimeStep)
{
	cEditorWindowEntityEditBox::OnUpdate(afTimeStep);

	mpInpMeshFile->SetValue(cString::To16Char(mpEntity->GetFilename()), false);
	mpInpMeshFile->GetInputWidget()->SetToolTip(mpEditor->GetPathRelToWD(mpInpMeshFile->GetFullPath()));
	mpInpCastShadows->SetValue(mpEntity->GetCastShadows(), false);
	mpInpCollides->SetValue(mpEntity->GetCollides(), false);
}

//----------------------------------------------------------------------------
