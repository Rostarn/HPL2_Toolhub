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
#include "EngineEntity.h"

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
// DOORFRAME & SECRET WALL -> COMPATIBLE ENTITIES REGISTRY (from AmnesiaDoorList)
//----------------------------------------------------------------------------

namespace
{
	struct sDoorOption
	{
		const char* mpEntName;
		float mfOffX;
		float mfOffY;
		float mfOffZ;
		float mfScaleX;
		float mfScaleY;
		float mfScaleZ;
	};

	struct sDoorFramePreset
	{
		const char* mpMeshSuffix;
		const sDoorOption* mvOptions;
		int mlOptionCount;
	};

	#define DOOR_OPT(name)                             { name, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f }
	#define DOOR_OPT_Y(name, offY)                     { name, 0.0f, offY, 0.0f, 1.0f, 1.0f, 1.0f }
	#define DOOR_OPT_FULL(name, ox, oy, oz, sx, sy, sz){ name, ox,   oy,   oz,   sx,   sy,   sz   }

	static const sDoorOption gvCastleStandardDoors[] = {
		DOOR_OPT("castle_portcullis"),
		DOOR_OPT("prison"),
		DOOR_OPT("prison_silent"),
		DOOR_OPT("prison_section"),
		DOOR_OPT("prison_section_broken"),
		DOOR_OPT("prison_section_plain"),
		DOOR_OPT("prison_section_plain_static"),
		DOOR_OPT("prison_section_silent"),
		DOOR_OPT("prison_section_static"),
		DOOR_OPT("prison_unhinged"),
		DOOR_OPT("prison_unhinged_hinges"),
		DOOR_OPT_Y("safety_normal_vert", 0.1f),
		DOOR_OPT("metal"),
		DOOR_OPT("metal_broken"),
		DOOR_OPT("metal_silent"),
		DOOR_OPT_Y("castle", 0.1f),
		DOOR_OPT_Y("castle_broken", 0.1f),
		DOOR_OPT_Y("castle_no_grav", 0.1f),
		DOOR_OPT_Y("castle_silent", 0.1f),
		DOOR_OPT_Y("level_celler", 0.1f),
		DOOR_OPT_Y("level_cistern", 0.1f),
		DOOR_OPT_Y("level_dungeon", 0.1f),
		DOOR_OPT_Y("level_engine", 0.1f),
		DOOR_OPT_Y("level_hub", 0.1f),
		DOOR_OPT_Y("level_wood", 0.1f)
	};

	static const sDoorOption gvCastleArchedDoors[] = {
		DOOR_OPT("castle_arched01"),
		DOOR_OPT("castle_arched_no_grav01"),
		DOOR_OPT("castle_arched01_broken")
	};

	static const sDoorOption gvLargeArchedDoors[] = {
		DOOR_OPT("castle_gate_arched01"),
		DOOR_OPT("castle_gate_arched01_open"),
		DOOR_OPT("level_orb_room_door")
	};

	static const sDoorOption gvPrisonBarsDoors[] = {
		DOOR_OPT("prison"),
		DOOR_OPT("prison_silent"),
		DOOR_OPT("prison_section"),
		DOOR_OPT("prison_section_broken"),
		DOOR_OPT("prison_section_plain"),
		DOOR_OPT("prison_section_plain_static"),
		DOOR_OPT("prison_section_silent"),
		DOOR_OPT("prison_section_static"),
		DOOR_OPT("prison_unhinged"),
		DOOR_OPT("prison_unhinged_hinges")
	};

	static const sDoorOption gvCastleElevatorDoors[] = {
		DOOR_OPT_Y("elevator_door", 0.5f)
	};

	static const sDoorOption gvCastleLargeDoors[] = {
		DOOR_OPT_Y("safety_large_vert", 0.1f),
		DOOR_OPT_FULL("level_wood_double", 0.0f, 0.1f, 0.0f, 1.15f, 1.0f, 1.0f)
	};

	static const sDoorOption gvCellarDoors[] = {
		DOOR_OPT("cellar_wood01"),
		DOOR_OPT("cellar_wood01_broken"),
		DOOR_OPT("cellar_wood01_slow"),
		DOOR_OPT("cellar_wood01_unhinged"),
		DOOR_OPT_Y("level_celler", 0.05f),
		DOOR_OPT_Y("level_cistern", 0.05f),
		DOOR_OPT_Y("level_dungeon", 0.05f),
		DOOR_OPT_Y("level_engine", 0.05f),
		DOOR_OPT_Y("level_hub", 0.05f),
		DOOR_OPT_Y("level_wood", 0.05f)
	};

	static const sDoorOption gvDungeonStandardDoors[] = {
		DOOR_OPT("castle_portcullis"),
		DOOR_OPT("prison"),
		DOOR_OPT("prison_silent"),
		DOOR_OPT("prison_section"),
		DOOR_OPT("prison_section_broken"),
		DOOR_OPT("prison_section_plain"),
		DOOR_OPT("prison_section_plain_static"),
		DOOR_OPT("prison_section_silent"),
		DOOR_OPT("prison_section_static"),
		DOOR_OPT("prison_unhinged"),
		DOOR_OPT("prison_unhinged_hinges"),
		DOOR_OPT_Y("safety_normal_vert", 0.1f),
		DOOR_OPT("metal"),
		DOOR_OPT("metal_broken"),
		DOOR_OPT("metal_silent"),
		DOOR_OPT_Y("level_celler", 0.1f),
		DOOR_OPT_Y("level_cistern", 0.1f),
		DOOR_OPT_Y("level_dungeon", 0.1f),
		DOOR_OPT_Y("level_engine", 0.1f),
		DOOR_OPT_Y("level_hub", 0.1f),
		DOOR_OPT_Y("level_wood", 0.1f)
	};

	static const sDoorOption gvDungeonArchedDoors[] = {
		DOOR_OPT("sewer_arched")
	};

	static const sDoorOption gvMansionDoors[] = {
		DOOR_OPT("mansion"),
		DOOR_OPT("mansion_broken"),
		DOOR_OPT("mansion_off_hinges"),
		DOOR_OPT_Y("level_celler", 0.1f),
		DOOR_OPT_Y("level_cistern", 0.1f),
		DOOR_OPT_Y("level_dungeon", 0.1f),
		DOOR_OPT_Y("level_engine", 0.1f),
		DOOR_OPT_Y("level_hub", 0.1f),
		DOOR_OPT_Y("level_wood", 0.1f)
	};

	#define HPL_ARR_COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

	static const sDoorFramePreset gvDoorFramePresets[] = {
		// Castlebase
		{ "castlebase/wall/door_frame.dae",                     gvCastleStandardDoors,     HPL_ARR_COUNT(gvCastleStandardDoors) },
		{ "castlebase/wall/door_frame_arched.dae",              gvCastleArchedDoors,       HPL_ARR_COUNT(gvCastleArchedDoors) },
		{ "castlebase/wall/door_frame_large_arched.dae",        gvLargeArchedDoors,        HPL_ARR_COUNT(gvLargeArchedDoors) },
		{ "castlebase/wall/door_frame_large_ornate_arched.dae", gvLargeArchedDoors,        HPL_ARR_COUNT(gvLargeArchedDoors) },
		{ "castlebase/wall/door_frame_plain_worn.dae",          gvCastleStandardDoors,     HPL_ARR_COUNT(gvCastleStandardDoors) },
		{ "castlebase/wall/door_frame_worn.dae",                gvCastleStandardDoors,     HPL_ARR_COUNT(gvCastleStandardDoors) },
		{ "castlebase/wall/prisonbars_door_way.dae",            gvPrisonBarsDoors,         HPL_ARR_COUNT(gvPrisonBarsDoors) },
		{ "castlebase/wall/door_frame_elevator.dae",            gvCastleElevatorDoors,     HPL_ARR_COUNT(gvCastleElevatorDoors) },
		{ "castlebase/wall/wall_door_frame_elevator.dae",       gvCastleElevatorDoors,     HPL_ARR_COUNT(gvCastleElevatorDoors) },
		{ "castlebase/wall/door_frame_large.dae",               gvCastleLargeDoors,        HPL_ARR_COUNT(gvCastleLargeDoors) },
		{ "castlebase/wall/wall_door_frame_large.dae",          gvCastleLargeDoors,        HPL_ARR_COUNT(gvCastleLargeDoors) },
		// Cellarbase
		{ "cellarbase/wall/door_frame.dae",                     gvCellarDoors,             HPL_ARR_COUNT(gvCellarDoors) },
		// Dungeonbase
		{ "dungeonbase/wall/door_frame.dae",                    gvDungeonStandardDoors,    HPL_ARR_COUNT(gvDungeonStandardDoors) },
		{ "dungeonbase/wall/door_frame_arched.dae",             gvDungeonArchedDoors,      HPL_ARR_COUNT(gvDungeonArchedDoors) },
		{ "dungeonbase/wall/door_frame_large_entrance.dae",     gvLargeArchedDoors,        HPL_ARR_COUNT(gvLargeArchedDoors) },
		// Mansionbase
		{ "mansionbase/wall/door_frame.dae",                    gvMansionDoors,            HPL_ARR_COUNT(gvMansionDoors) }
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

	static tString GetEntityFileStemLower(iEntityWrapper* apEnt)
	{
		if(apEnt == NULL || apEnt->GetTypeID() != eEditorEntityType_Entity)
			return "";
		tString sFile;
		if(apEnt->GetProperty(eEntityStr_Filename, sFile) == false || sFile.empty())
			return "";
		tString sBase = cString::GetFileName(cString::ReplaceCharTo(sFile, "\\", "/"));
		return cString::ToLowerCase(cString::SetFileExt(sBase, ""));
	}

	static cVector3f ComputeTargetWorldPos(cEntityWrapperStaticObject* apFrame, const sDoorOption& aOpt)
	{
		cVector3f vFramePos = apFrame->GetPosition();
		cVector3f vFrameScale = apFrame->GetScale();
		cMatrixf mtxFrameRot = cMath::MatrixRotate(apFrame->GetRotation(), eEulerRotationOrder_XYZ);
		cVector3f vLocalOff(aOpt.mfOffX * vFrameScale.x, aOpt.mfOffY * vFrameScale.y, aOpt.mfOffZ * vFrameScale.z);
		return vFramePos + cMath::MatrixMul(mtxFrameRot, vLocalOff);
	}

	static cVector3f ComputeTargetWorldRot(cEntityWrapperStaticObject* apFrame, bool abFlip)
	{
		cVector3f vFrameRot = apFrame->GetRotation();
		if(!abFlip)
			return vFrameRot;
		cMatrixf mtxFrameRot = cMath::MatrixRotate(vFrameRot, eEulerRotationOrder_XYZ);
		cMatrixf mtxFlipped = cMath::MatrixMul(mtxFrameRot, cMath::MatrixRotateY(kPif));
		return cMath::MatrixToEulerAngles(mtxFlipped, eEulerRotationOrder_XYZ);
	}

	static cVector3f ComputeTargetWorldScale(cEntityWrapperStaticObject* apFrame, const sDoorOption& aOpt)
	{
		cVector3f vFrameScale = apFrame->GetScale();
		return cVector3f(aOpt.mfScaleX * vFrameScale.x, aOpt.mfScaleY * vFrameScale.y, aOpt.mfScaleZ * vFrameScale.z);
	}

	static bool IsEntityFlippedRelativeToFrame(cEntityWrapperStaticObject* apFrame, iEntityWrapper* apPlaced)
	{
		if(apFrame == NULL || apPlaced == NULL)
			return false;
		cMatrixf mtxFrame = cMath::MatrixRotate(apFrame->GetRotation(), eEulerRotationOrder_XYZ);
		cMatrixf mtxPlaced = cMath::MatrixRotate(apPlaced->GetRotation(), eEulerRotationOrder_XYZ);
		cVector3f vFrameFwd = cMath::MatrixMul(mtxFrame, cVector3f(0, 0, 1));
		cVector3f vPlacedFwd = cMath::MatrixMul(mtxPlaced, cVector3f(0, 0, 1));
		return cMath::Vector3Dot(vFrameFwd, vPlacedFwd) < 0.0f;
	}

	static std::map<tString, int> gmapLastDoorChoice;
	static std::map<int, int> gmapFrameToPlacedEntity;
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
	mpBRotateDoor = NULL;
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

	mpBEditMaterial = NULL;
	if(mpEditor->GetToolhubHost())
	{
		vPos.y += mpInpCollides->GetSize().y + 14;
		mpBEditMaterial = mpSet->CreateWidgetButton(vPos, cVector2f(164, 24), _W("Edit Material (.mat)"), mpTabStaticObject);
		mpBEditMaterial->SetDefaultFontSize(cVector2f(11.5f, 11.5f));
		mpBEditMaterial->SetToolTip(_W("Open this static object's material in the Material Editor tab"));
		mpBEditMaterial->SetToolTipEnabled(true);
		mpBEditMaterial->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(EditMaterial_OnPressed));
	}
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
	if(pPreset == NULL || pPreset->mlOptionCount <= 0)
		return;

	msDoorFrameKey = pPreset->mpMeshSuffix;
	mvMatchingDoors.clear();

	mpGDoorPlacer = mpSet->CreateWidgetGroup(cVector3f(6, avPos.y, 0.1f), cVector2f(172, 144), _W("Auto-Place Door"), apParentTab);

	mpInpDoorChoice = CreateInputEnum(cVector3f(8, 12, 0.1f), _W("Door"), "", tWStringList(), mpGDoorPlacer, 156);
	mpInpDoorChoice->SetMaxShownItems(8);

	for(int i = 0; i < pPreset->mlOptionCount; ++i)
	{
		tString sEntName = pPreset->mvOptions[i].mpEntName;
		mvMatchingDoors.push_back(sEntName);

		tWString sDisplay = IsLevelDoorName(sEntName)
			? (_W("[Level] ") + cString::To16Char(sEntName))
			: cString::To16Char(sEntName);
		mpInpDoorChoice->AddValue(sDisplay);
	}

	int lInitialIdx = 0;
	std::map<tString, int>::const_iterator itLast = gmapLastDoorChoice.find(msDoorFrameKey);
	if(itLast != gmapLastDoorChoice.end() && itLast->second >= 0 && itLast->second < (int)mvMatchingDoors.size())
		lInitialIdx = itLast->second;
	mpInpDoorChoice->SetValue(lInitialIdx, false);

	mpInpFlipDoor = CreateInputBool(cVector3f(8, 52, 0.1f), _W("Flip 180 deg"), "", mpGDoorPlacer);
	mpInpFlipDoor->SetValue(gbLastFlipDoor, false);

	mpBPlaceDoor = mpSet->CreateWidgetButton(cVector3f(8, 76, 0.1f), cVector2f(156, 26), _W("Place Door"), mpGDoorPlacer);
	mpBPlaceDoor->SetDefaultFontSize(12.5f);
	mpBPlaceDoor->SetToolTipEnabled(true);
	mpBPlaceDoor->SetToolTip(_W("Place or replace selected door inside this frame (keeps frame selected)"));
	mpBPlaceDoor->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(PlaceDoor_OnPressed));

	mpBRotateDoor = mpSet->CreateWidgetButton(cVector3f(8, 108, 0.1f), cVector2f(156, 26), _W("Rotate Door 180"), mpGDoorPlacer);
	mpBRotateDoor->SetDefaultFontSize(12.0f);
	mpBRotateDoor->SetToolTipEnabled(true);
	mpBRotateDoor->SetToolTip(_W("Rotate the door currently placed inside this frame by 180 degrees"));
	mpBRotateDoor->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(RotateDoor_OnPressed));

	UpdateDoorPlacerState(true);
}

//----------------------------------------------------------------------------

iEntityWrapper* cEditorWindowEntityEditBoxStaticObject::FindPlacedEntityInFrame(int* apOutOptionIdx, bool* apOutFlipped)
{
	if(apOutOptionIdx) *apOutOptionIdx = -1;
	if(apOutFlipped)   *apOutFlipped = false;

	if(mpEntity == NULL)
		return NULL;

	const sDoorFramePreset* pPreset = FindDoorFramePreset(mpEntity->GetFilename());
	if(pPreset == NULL || pPreset->mlOptionCount <= 0)
		return NULL;

	iEditorWorld* pWorld = mpEditor->GetEditorWorld();
	if(pWorld == NULL)
		return NULL;

	auto MatchOptionIndex = [pPreset](iEntityWrapper* apEnt) -> int
	{
		tString sStem = GetEntityFileStemLower(apEnt);
		if(sStem.empty()) return -1;
		for(int i = 0; i < pPreset->mlOptionCount; ++i)
		{
			if(sStem == cString::ToLowerCase(pPreset->mvOptions[i].mpEntName))
				return i;
		}
		return -1;
	};

	// 1. Check cached link for this doorframe first (verify it still exists and sits near this frame)
	int lFrameID = mpEntity->GetID();
	std::map<int, int>::iterator itLink = gmapFrameToPlacedEntity.find(lFrameID);
	if(itLink != gmapFrameToPlacedEntity.end())
	{
		iEntityWrapper* pCached = pWorld->GetEntity(itLink->second);
		int lOptIdx = MatchOptionIndex(pCached);
		if(pCached && lOptIdx >= 0)
		{
			cVector3f vExpected = ComputeTargetWorldPos(mpEntity, pPreset->mvOptions[lOptIdx]);
			if(cMath::Vector3Dist(pCached->GetPosition(), vExpected) <= 1.25f)
			{
				if(apOutOptionIdx) *apOutOptionIdx = lOptIdx;
				if(apOutFlipped)   *apOutFlipped = IsEntityFlippedRelativeToFrame(mpEntity, pCached);
				return pCached;
			}
		}
		gmapFrameToPlacedEntity.erase(itLink);
	}

	// 2. Spatial scan across world entities (works even after saving & reopening a map!)
	iEntityWrapper* pBestEnt = NULL;
	int lBestOptIdx = -1;
	float fBestDist = 0.45f;

	tEntityWrapperMap& mapEnts = pWorld->GetEntities();
	for(tEntityWrapperMapIt it = mapEnts.begin(); it != mapEnts.end(); ++it)
	{
		iEntityWrapper* pEnt = it->second;
		if(pEnt == NULL || pEnt->GetTypeID() != eEditorEntityType_Entity)
			continue;

		int lOptIdx = MatchOptionIndex(pEnt);
		if(lOptIdx < 0)
			continue;

		cVector3f vExpected = ComputeTargetWorldPos(mpEntity, pPreset->mvOptions[lOptIdx]);
		float fDist = cMath::Vector3Dist(pEnt->GetPosition(), vExpected);
		if(fDist < fBestDist)
		{
			fBestDist = fDist;
			pBestEnt = pEnt;
			lBestOptIdx = lOptIdx;
		}
	}

	if(pBestEnt)
	{
		gmapFrameToPlacedEntity[lFrameID] = pBestEnt->GetID();
		if(apOutOptionIdx) *apOutOptionIdx = lBestOptIdx;
		if(apOutFlipped)   *apOutFlipped = IsEntityFlippedRelativeToFrame(mpEntity, pBestEnt);
	}
	return pBestEnt;
}

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxStaticObject::UpdateDoorPlacerState(bool abSyncChoiceFromPlaced)
{
	if(mpGDoorPlacer == NULL || mpBPlaceDoor == NULL || mpBRotateDoor == NULL)
		return;

	int lMatchedOpt = -1;
	bool bPlacedFlipped = false;
	iEntityWrapper* pPlaced = FindPlacedEntityInFrame(&lMatchedOpt, &bPlacedFlipped);

	mpBRotateDoor->SetEnabled(pPlaced != NULL);

	if(pPlaced != NULL)
	{
		mpBPlaceDoor->SetText(_W("Replace Door"));
		if(abSyncChoiceFromPlaced)
		{
			if(lMatchedOpt >= 0 && mpInpDoorChoice)
				mpInpDoorChoice->SetValue(lMatchedOpt, false);
			if(mpInpFlipDoor)
				mpInpFlipDoor->SetValue(bPlacedFlipped, false);
		}
	}
	else
	{
		mpBPlaceDoor->SetText(_W("Place Door"));
	}
}

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxStaticObject::PlaceOrReplaceDoor(int alChoiceIdx, bool abFlip)
{
	if(mpEntity == NULL || mpInpDoorChoice == NULL)
		return;

	const sDoorFramePreset* pPreset = FindDoorFramePreset(mpEntity->GetFilename());
	if(pPreset == NULL || alChoiceIdx < 0 || alChoiceIdx >= pPreset->mlOptionCount)
		return;

	const sDoorOption& opt = pPreset->mvOptions[alChoiceIdx];
	tString sDoorName = opt.mpEntName;
	gmapLastDoorChoice[msDoorFrameKey] = alChoiceIdx;
	gbLastFlipDoor = abFlip;

	cEditorEditModeEntities* pEntMode = (cEditorEditModeEntities*)mpEditor->GetEditMode("Entities");
	if(pEntMode == NULL)
		return;

	cFileSearcher* pFS = mpEditor->GetEngine()->GetResources()->GetFileSearcher();
	tWString sEntFullW = pFS->GetFilePath(sDoorName + ".ent");
	if(sEntFullW.empty())
	{
		mpEditor->ShowMessageBox(
			_W("Door Not Found"),
			_W("Could not find entity file: ") + cString::To16Char(sDoorName) + _W(".ent"),
			_W("OK"), _W(""), NULL, NULL);
		return;
	}

	tString sEntFullPath = cString::To8Char(sEntFullW);
	iEntityWrapperType* pType = pEntMode->GetTypeFromEntFile(sEntFullPath);
	if(pType == NULL)
		return;

	iEditorWorld* pWorld = mpEditor->GetEditorWorld();
	iEntityWrapperData* pData = pType->CreateData();
	if(pData == NULL)
		return;

	cVector3f vTargetPos   = ComputeTargetWorldPos(mpEntity, opt);
	cVector3f vTargetRot   = ComputeTargetWorldRot(mpEntity, abFlip);
	cVector3f vTargetScale = ComputeTargetWorldScale(mpEntity, opt);

	int lNewID = pWorld->GetFreeID();
	pData->SetID(lNewID);
	pData->SetName(pWorld->GenerateName(sDoorName));
	pData->SetString(eEntityStr_Filename, sEntFullPath);
	pData->SetInt(eEntityInt_FileIndex, pWorld->AddFilenameToIndex("Entities", sEntFullPath));
	pData->SetVec3f(eObjVec3f_Position, vTargetPos);
	pData->SetVec3f(eObjVec3f_Rotation, vTargetRot);
	pData->SetVec3f(eObjVec3f_Scale, vTargetScale);

	if(pData->PostCreateSetUp() == false)
	{
		hplDelete(pData);
		return;
	}

	// Check if a door/painting already sits in this frame; if so, replace it cleanly in one undoable action
	iEntityWrapper* pExisting = FindPlacedEntityInFrame();

	if(pExisting != NULL)
	{
		cEditorActionCompoundAction* pCompound = hplNew(cEditorActionCompoundAction, ("Replace Door"));
		pCompound->AddAction(hplNew(cEditorActionEntityDelete, (pWorld, mpEditor->GetSelection(), tIntList(1, pExisting->GetID()))));
		pCompound->AddAction(hplNew(cEditorActionObjectCreate, (pWorld, pData)));
		mpEditor->AddAction(pCompound);
	}
	else
	{
		mpEditor->AddAction(hplNew(cEditorActionObjectCreate, (pWorld, pData)));
	}

	// Link new entity to this frame and keep the doorframe selected!
	gmapFrameToPlacedEntity[mpEntity->GetID()] = lNewID;
	UpdateDoorPlacerState(false);
}

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxStaticObject::RotatePlacedDoor(bool abFlip)
{
	if(mpEntity == NULL)
		return;

	iEntityWrapper* pPlaced = FindPlacedEntityInFrame();
	if(pPlaced == NULL)
		return;

	gbLastFlipDoor = abFlip;
	if(mpInpFlipDoor)
		mpInpFlipDoor->SetValue(abFlip, false);

	cVector3f vNewRot = ComputeTargetWorldRot(mpEntity, abFlip);
	iEditorAction* pAction = pPlaced->CreateSetPropertyActionVector3f(eObjVec3f_Rotation, vNewRot);
	if(pAction)
		mpEditor->AddAction(pAction);
}

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxStaticObject::PlaceDoor_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpEntity == NULL || mpInpDoorChoice == NULL)
		return true;

	int lChoiceIdx = mpInpDoorChoice->GetValue();
	bool bFlip = mpInpFlipDoor ? mpInpFlipDoor->GetValue() : false;
	PlaceOrReplaceDoor(lChoiceIdx, bFlip);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxStaticObject, PlaceDoor_OnPressed);

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxStaticObject::RotateDoor_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpEntity == NULL)
		return true;

	bool bCurFlipped = false;
	iEntityWrapper* pPlaced = FindPlacedEntityInFrame(NULL, &bCurFlipped);
	if(pPlaced == NULL)
		return true;

	RotatePlacedDoor(!bCurFlipped);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxStaticObject, RotateDoor_OnPressed);

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxStaticObject::WindowSpecificInputCallback(iEditorInput* apInput)
{
	if(cEditorWindowEntityEditBox::WindowSpecificInputCallback(apInput))
		return true;

	if(apInput == mpInpDoorChoice)
	{
		int lChoiceIdx = mpInpDoorChoice->GetValue();
		if(msDoorFrameKey.empty() == false)
			gmapLastDoorChoice[msDoorFrameKey] = lChoiceIdx;

		// If a door/painting is already placed inside this frame, immediately swap it for the newly chosen one!
		int lCurOpt = -1;
		bool bCurFlipped = false;
		iEntityWrapper* pPlaced = FindPlacedEntityInFrame(&lCurOpt, &bCurFlipped);
		if(pPlaced != NULL && lChoiceIdx != lCurOpt)
		{
			PlaceOrReplaceDoor(lChoiceIdx, bCurFlipped);
		}
		return true;
	}
	if(apInput == mpInpFlipDoor)
	{
		bool bFlip = mpInpFlipDoor->GetValue();
		gbLastFlipDoor = bFlip;

		// If a door/painting is already placed in this frame, rotate it immediately!
		if(FindPlacedEntityInFrame() != NULL)
		{
			RotatePlacedDoor(bFlip);
		}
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

	if(mpEntity)
	{
		mpInpMeshFile->SetValue(cString::To16Char(mpEntity->GetFilename()), false);
		mpInpCastShadows->SetValue(mpEntity->GetCastShadows(), false);
		mpInpCollides->SetValue(mpEntity->GetCollides(), false);
		UpdateDoorPlacerState(false);
	}
}

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxStaticObject::EditMaterial_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpEntity == NULL || mpEditor == NULL || mpEditor->GetToolhubHost() == NULL)
		return true;

	tWString sMatPath;
	if(iEngineEntity* pEngEnt = mpEntity->GetEngineEntity())
	{
		if(cMeshEntity* pMeshEnt = dynamic_cast<cMeshEntity*>(pEngEnt->GetEntity()))
		{
			cMesh* pMesh = pMeshEnt->GetMesh();
			if(pMesh)
			{
				for(int i = 0; i < pMesh->GetSubMeshNum(); ++i)
				{
					cMaterial* pMat = pMesh->GetSubMesh(i) ? pMesh->GetSubMesh(i)->GetMaterial() : NULL;
					if(pMat && !pMat->GetFullPath().empty() && cPlatform::FileExists(pMat->GetFullPath()))
					{
						sMatPath = pMat->GetFullPath();
						break;
					}
				}
			}
		}
	}

	if(sMatPath.empty())
	{
		tString sMeshFile = cString::ReplaceCharTo(mpEntity->GetFilename(), "\\", "/");
		if(!sMeshFile.empty())
		{
			tString sCand = cString::SetFileExt(sMeshFile, "mat");
			tWString sFull = cString::To16Char(sCand);
			if(!cPlatform::FileExists(sFull))
			{
				tWString sWD = cString::AddSlashAtEndW(mpEditor->GetWorkingDir()) + sFull;
				if(cPlatform::FileExists(sWD)) sFull = sWD;
			}
			if(!cPlatform::FileExists(sFull))
				sFull = mpEditor->GetEngine()->GetResources()->GetFileSearcher()->GetFilePath(sCand);
			if(!cPlatform::FileExists(sFull))
				sFull = mpEditor->GetEngine()->GetResources()->GetFileSearcher()->GetFilePath(cString::GetFileName(sCand));
			if(!sFull.empty() && cPlatform::FileExists(sFull))
				sMatPath = sFull;
		}
	}

	if(!sMatPath.empty())
		mpEditor->GetToolhubHost()->OpenFileInToolhub(sMatPath);

	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxStaticObject, EditMaterial_OnPressed);

//----------------------------------------------------------------------------
