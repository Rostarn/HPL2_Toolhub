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

#include "EditorWorld.h"
#include "EditorBaseClasses.h"
#include "EditorWindowViewport.h"
#include "EditorVar.h"
#include "EntityWrapper.h"
#include "EntityWrapperEntity.h"
#include "EntityWrapperLight.h"
#include "EntityWrapperCompoundObject.h"
#include "EngineEntity.h"
#include "EntityPicker.h"
#include "SurfacePicker.h"
#include "EditorClipPlane.h"
#include "EditorHelper.h"

#include <algorithm>
#include <set>

static tString gsEmptyString = "";

//----------------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////////

//----------------------------------------------------------------------------

iEditorWorld::iEditorWorld(iEditorBase* apEditor, const tString& asElementName)
{
	mpEditor = apEditor;
	msElementName = asElementName;
	tString sWorldName = mpEditor->IsToolhubManaged() ? (mpEditor->GetInstanceName() + "_Level") : tString("Level");
	mpWorld = mpEditor->GetEngine()->GetScene()->CreateWorld(sWorldName);
	mpWorld->SetSkyBoxActive(true);

	mpPicker = hplNew(cEntityPicker,(this));
	mpSurfacePicker = hplNew(cSurfacePicker,(this));

	mbClipPlaneNumUpdated = true;

	mlDefaultCategory = -1;

	//////////////////////////////////////////////
	// Global light creation
	mpGlobalAmbientLight = mpWorld->CreateLightBox("GlobalAmbient");
	mpGlobalAmbientLight->SetPosition(0);
	mpGlobalAmbientLight->SetDiffuseColor(cColor(0.4f,1));
	mpGlobalAmbientLight->SetSize(500);
	mpGlobalAmbientLight->SetBlendFunc(eLightBoxBlendFunc_Add);
	mpGlobalAmbientLight->SetBoxLightPrio(1);

	mpGlobalPointLight = mpWorld->CreateLightPoint("GlobalPoint");
	mpGlobalPointLight->SetPosition(cVector3f(0,100,0));
	mpGlobalPointLight->SetRadius(500);
	mpGlobalPointLight->SetDiffuseColor(cColor(1,1));

	mbFullbrightMode = false;
	mbSavedAmbientBeforeFullbright = true;
	mSavedAmbientColBeforeFullbright = cColor(0.4f, 1.0f);

	mbVisibilityUpdated = true;

	mvMinPos = -10000;
	mvMaxPos = 10000;

	mbShowLoadErrorPopUp = false;
	mlNumModifications = 0;
	mlLastSavedModification = 0;
	mlEditCounter = 0;
}

//----------------------------------------------------------------------------

iEditorWorld::~iEditorWorld()
{
	ClearEntities();

	STLDeleteAll(mlstEntityTypes);

	hplDelete(mpPicker);
	hplDelete(mpSurfacePicker);

	mpEditor->GetEngine()->GetScene()->DestroyWorld(mpWorld);
}

//----------------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////////

//----------------------------------------------------------------------------

void iEditorWorld::OnEditorUpdate()
{
	if(mbFullbrightMode && mpGlobalAmbientLight && mpEditor)
	{
		cEditorWindowViewport* pVP = mpEditor->GetFocusedViewport();
		if(pVP && pVP->GetVCamera())
		{
			cVector3f vTrackPos = pVP->GetVCamera()->IsOrtho()
				? pVP->GetVCamera()->GetTargetPosition()
				: (pVP->GetCamera() ? pVP->GetCamera()->GetPosition() : cVector3f(0.0f));
			mpGlobalAmbientLight->SetPosition(vTrackPos);
		}
	}

	// Live preview of Amnesia Lamp -> ConnectedLight additive brightness (matches LuxProp_Lamp 1:1!)
	{
		std::map<tString, cColor> mapLampLightAdd;
		const tEntityWrapperMap& mapAll = GetEntities();
		for(tEntityWrapperMapConstIt it = mapAll.begin(); it != mapAll.end(); ++it)
		{
			iEntityWrapper* pEnt = it->second;
			if(pEnt == NULL || pEnt->GetTypeID() != eEditorEntityType_Entity) continue;
			cEntityWrapperEntity* pLamp = static_cast<cEntityWrapperEntity*>(pEnt);
			cEditorVarInstance* pConnVar = pLamp->GetVar(_W("ConnectedLight"));
			if(pConnVar == NULL || pConnVar->GetValue().empty()) continue;

			tString sTarget = cString::To8Char(pConnVar->GetValue());
			if(mapLampLightAdd.find(sTarget) == mapLampLightAdd.end())
				mapLampLightAdd[sTarget] = cColor(0.0f, 0.0f, 0.0f, 0.0f);

			bool bLit = pLamp->IsActive();
			cEditorVarInstance* pLitVar = pLamp->GetVar(_W("Lit"));
			if(pLitVar && cString::ToLowerCaseW(pLitVar->GetValue()) == _W("false"))
				bLit = false;
			if(!bLit) continue;

			float fAmt = 0.0f;
			if(cEditorVarInstance* pAmtVar = pLamp->GetVar(_W("ConnectionLightAmount")))
				fAmt = cString::ToFloat(cString::To8Char(pAmtVar->GetValue()).c_str(), 0.0f);
			if(fAmt <= 0.0001f) continue;

			bool bUseSpec = false;
			if(cEditorVarInstance* pSpecVar = pLamp->GetVar(_W("ConnectionLightUseSpec")))
				bUseSpec = (cString::ToLowerCaseW(pSpecVar->GetValue()) == _W("true"));

			cColor lampCol = pLamp->GetPrimaryLampLightColor();
			if(!bUseSpec) lampCol.a = 0.0f;
			cColor& acc = mapLampLightAdd[sTarget];
			acc.r += lampCol.r * fAmt;
			acc.g += lampCol.g * fAmt;
			acc.b += lampCol.b * fAmt;
			acc.a += lampCol.a * fAmt;
		}

		for(tEntityWrapperMapConstIt it = mapAll.begin(); it != mapAll.end(); ++it)
		{
			iEntityWrapper* pEnt = it->second;
			if(pEnt == NULL || pEnt->GetTypeID() != eEditorEntityType_Light) continue;
			iEntityWrapperLight* pLight = static_cast<iEntityWrapperLight*>(pEnt);
			if(pLight->GetEngineEntity() == NULL) continue;
			iLight* pEngLight = static_cast<iLight*>(pLight->GetEngineEntity()->GetEntity());
			if(pEngLight == NULL) continue;

			cColor desired = pLight->GetDiffuseColor();
			std::map<tString, cColor>::const_iterator itAdd = mapLampLightAdd.find(pLight->GetName());
			if(itAdd != mapLampLightAdd.end())
			{
				desired.r += itAdd->second.r;
				desired.g += itAdd->second.g;
				desired.b += itAdd->second.b;
				desired.a += itAdd->second.a;
			}
			const cColor& cur = pEngLight->GetDiffuseColor();
			if(cMath::Abs(cur.r - desired.r) > 0.001f || cMath::Abs(cur.g - desired.g) > 0.001f ||
			   cMath::Abs(cur.b - desired.b) > 0.001f || cMath::Abs(cur.a - desired.a) > 0.001f)
			{
				pEngLight->SetDiffuseColor(desired);
			}
		}
	}

	if(mbClipPlanesUpdated)
	{
		mbClipPlanesUpdated = false;
		const tEntityWrapperMap& mapEntities = GetEntities();
		tEntityWrapperMapConstIt itEntities = mapEntities.begin();
		tEditorClipPlaneVec& vPlanes = GetClipPlanes();
		for(;itEntities!=mapEntities.end();++itEntities)
		{
			iEntityWrapper* pEnt = itEntities->second;
			pEnt->CheckCulledByClipPlanes(vPlanes);
		}
	}
}

//----------------------------------------------------------------------------

void iEditorWorld::Reset()
{
	if(mpEditor->GetSkin() && mpEditor->GetSkin()->IsModernDarkTheme())
		SetBGDefaultColor(cColor(0.102f, 0.114f, 0.141f, 1.0f));
	else
		SetBGDefaultColor(cColor(0.2f,1));

	ClearEntities();

	mmapFileIndices.clear();

	mlIDCounter = 0;

	mlNumModifications = 0;
	mlLastSavedModification = 0;

	///////////////////////////////////////
	// Global Lighting
	SetFullbrightMode(false);
	SetGlobalAmbientLightEnabled(true);
	SetGlobalPointLightEnabled(true);
	
	for(int i=0;i<GetEntityTypeNum();++i)
	{
		iEntityWrapperType* pType = GetEntityType(i);
		pType->SetVisible(true);
		pType->SetActive(true);
	}
	UpdateVisibility();

	ClearClipPlanes();

	SetShowSkybox(true);
	SetSkyboxTexture("");
	SetSkyboxColor(cColor(1));
	SetSkyboxActive(false);

	SetShowFog(true);
	SetFogActive(false);
	SetFogCulling(true);
	SetFogStart(0);
	SetFogEnd(20);
	SetFogFalloffExp(1);
	SetFogColor(cColor(1));
}

//----------------------------------------------------------------------------

bool iEditorWorld::AddObject(iEntityWrapper* apObject)
{
	if(apObject==NULL)
		return false;

	mmapEntities.insert(pair<unsigned int, iEntityWrapper*>(apObject->GetID(), apObject));

	// Call on add stuff.
	apObject->OnAddToWorld();

	//Log("Added entity with key %d - map size:%d\n", apObject->GetID(), mmapEntities.size());

	if(mlIDCounter <= apObject->GetID())
		mlIDCounter = apObject->GetID()+1;

	return true;
}

//----------------------------------------------------------------------------

void iEditorWorld::RemoveObject(iEntityWrapper* apObject)
{
	if(apObject)
		mmapEntities.erase(apObject->GetID());
}

//----------------------------------------------------------------------------

bool iEditorWorld::IsIDInUse(int alID)
{
	if(alID<0)
		return true;
	if(alID>=mlIDCounter || mmapEntities.find(alID)==mmapEntities.end())
		return false;

	return true;
}

//----------------------------------------------------------------------------

//----------------------------------------------------------------------------

iEntityWrapper* iEditorWorld::GetEntity(int alID)
{
	std::map<int,int>::iterator itDupIDs = mmapIDRedirectors.find(alID);
	if(itDupIDs!=mmapIDRedirectors.end())
        alID = itDupIDs->second;

	tEntityWrapperMapIt it = mmapEntities.find(alID);
	if(it==mmapEntities.end())
		return NULL;

	return it->second;
}

//--------------------------------------------------------------------

iEntityWrapper* iEditorWorld::GetEntityByName(const tString& asName)
{
	if(asName!="")
	{
		tEntityWrapperMapIt it = mmapEntities.begin();
		for(;it!=mmapEntities.end();++it)
		{
			iEntityWrapper* pEnt = it->second;
			if(pEnt->GetName()==asName)
				return it->second;
		}
	}

	return NULL;
}

//--------------------------------------------------------------------

bool iEditorWorld::HasEntity(iEntityWrapper* apObject)
{
	if(apObject==NULL)
		return false;

	tEntityWrapperMapIt it = mmapEntities.begin();
	for(;it!=mmapEntities.end();++it)
	{
		iEntityWrapper* pEnt = it->second;
		if(pEnt==apObject)
			return true;
	}
	return false;
}

void iEditorWorld::ClearEntities()
{
	mbIsClearingEntities=true;

	tEntityWrapperMap mapEntitiesCopy = mmapEntities;
	tEntityWrapperMapIt it = mapEntitiesCopy.begin();
	for(;it!=mapEntitiesCopy.end();++it)
		DestroyEntityWrapper(it->second,false);

	mmapEntities.clear();

	mbIsClearingEntities=false;
}

//--------------------------------------------------------------------

void iEditorWorld::SetGlobalAmbientLightEnabled(bool abX)
{
	if(mbFullbrightMode && !abX)
		SetFullbrightMode(false);
	if(mpGlobalAmbientLight)
		mpGlobalAmbientLight->SetVisible(abX);
}

//--------------------------------------------------------------------

void iEditorWorld::SetFullbrightMode(bool abX)
{
	if(mbFullbrightMode == abX)
		return;

	mbFullbrightMode = abX;
	if(mbFullbrightMode)
	{
		mbSavedAmbientBeforeFullbright = mpGlobalAmbientLight ? mpGlobalAmbientLight->IsVisible() : true;
		mSavedAmbientColBeforeFullbright = mpGlobalAmbientLight ? mpGlobalAmbientLight->GetDiffuseColor() : cColor(0.4f, 1.0f);
		if(mpGlobalAmbientLight)
		{
			mpGlobalAmbientLight->SetDiffuseColor(cColor(0.92f, 0.94f, 0.96f, 1.0f));
			// Keep box size at 500 (max corner distance ~433 << 1000 far clip plane) and track camera in OnEditorUpdate()
			// so deferred backface rendering never clips against the far plane!
			mpGlobalAmbientLight->SetSize(500.0f);
			if(mpEditor && mpEditor->GetFocusedViewport() && mpEditor->GetFocusedViewport()->GetVCamera())
			{
				cEditorWindowViewport* pVP = mpEditor->GetFocusedViewport();
				cVector3f vTrackPos = pVP->GetVCamera()->IsOrtho()
					? pVP->GetVCamera()->GetTargetPosition()
					: (pVP->GetCamera() ? pVP->GetCamera()->GetPosition() : cVector3f(0.0f));
				mpGlobalAmbientLight->SetPosition(vTrackPos);
			}
			mpGlobalAmbientLight->SetVisible(true);
		}
		if(mpWorld)
			mpWorld->SetFogActive(false);
	}
	else
	{
		if(mpGlobalAmbientLight)
		{
			mpGlobalAmbientLight->SetDiffuseColor(mSavedAmbientColBeforeFullbright);
			mpGlobalAmbientLight->SetSize(500.0f);
			mpGlobalAmbientLight->SetPosition(0);
			mpGlobalAmbientLight->SetVisible(mbSavedAmbientBeforeFullbright);
		}
		if(mpWorld)
			mpWorld->SetFogActive(mbFogActive && mbShowFog);
	}
}

//--------------------------------------------------------------------

void iEditorWorld::SetGlobalPointLightEnabled(bool abX)
{
	if(mpGlobalPointLight)
		mpGlobalPointLight->SetVisible(abX);
}


//--------------------------------------------------------------------

bool iEditorWorld::GetGlobalAmbientLightEnabled()
{
	if(mpGlobalAmbientLight)
		return mpGlobalAmbientLight->IsVisible();
	
	return false;
}

//--------------------------------------------------------------------

bool iEditorWorld::GetGlobalPointLightEnabled()
{
	if(mpGlobalPointLight)
		return mpGlobalPointLight->IsVisible();
	
	return false;
}


//----------------------------------------------------------------------------

bool iEditorWorld::Load(iXmlDocument* apDoc)
{
	mlIDCounter = 0;
	if(apDoc->GetValue()!=msElementName)
		return false;

	cXmlElement* pXmlWorldData = GetWorldDataElement(apDoc);
	if(pXmlWorldData==NULL)
		return false;
	LoadWorldData(pXmlWorldData);

	cXmlElement* pXmlObjectsData = GetWorldObjectsElement(pXmlWorldData);
	if(pXmlObjectsData)
		LoadWorldObjects(pXmlObjectsData);

	//////////////////////////////////////////////////
	// We just loaded the file, set modified to false
	mlNumModifications = 0;
	mlLastSavedModification = 0;

	mpEditor->SetWorldModified();
	mpEditor->SetLayoutNeedsUpdate(true);

	return true;
}

//----------------------------------------------------------------------------

void iEditorWorld::LoadWorldData(cXmlElement* apWorldDataElement)
{
	SetName(apWorldDataElement->GetAttributeString("Name", ""));
}

//----------------------------------------------------------------------------

void iEditorWorld::LoadWorldObjects(cXmlElement* apWorldObjectsElement)
{
	LoadFileIndices(apWorldObjectsElement);

	mbShowLoadErrorPopUp = false;
	msLoadErrorMsg = _W("");
		
	for(int i=0; i<(int)mvEntityCategories.size(); ++i)
	{
		//////////////////////////////////////////////////////////////////
		// Iterate through category strings and all entities in each
		cXmlElement* pCurrentXmlCategory = apWorldObjectsElement->GetFirstElement(mvEntityCategories[i]);

		if(pCurrentXmlCategory==NULL || 
			CustomCategoryLoader(apWorldObjectsElement, pCurrentXmlCategory)==true)
			continue;

		cXmlNodeListIterator it = pCurrentXmlCategory->GetChildIterator();
		while(it.HasNext())
		{
			iEntityWrapper* pEnt = NULL;
			cXmlElement* pXmlEntity = it.Next()->ToElement();

			pEnt = CreateEntityWrapperFromXMLElement(pXmlEntity);
			if(pEnt==NULL)
				mbShowLoadErrorPopUp = true;
		}
	}

	///////////////////////////////////////////////////////////////
	// Redirections have all been used now, so must clear this
	mmapIDRedirectors.clear();

	tEntityWrapperMap::const_iterator it = mmapEntities.begin();
	for(;it!=mmapEntities.end();++it)
	{
		iEntityWrapper* pEnt = it->second;
		pEnt->OnPostDeployAll(true);
	}

	if(mbShowLoadErrorPopUp)
	{
		mpEditor->ShowMessageBox(_W("Warning!"), _W("Found some errors while loading file. Check log for details. ") + msLoadErrorMsg , 
									_W("OK"), _W(""), NULL, NULL);

		mbShowLoadErrorPopUp = false;
	}
}

//----------------------------------------------------------------------------



//----------------------------------------------------------------------------

bool iEditorWorld::Save(iXmlDocument* apDoc)
{
	apDoc->SetValue(msElementName);
	cXmlElement* pXmlWorldData = CreateWorldDataElement(apDoc);
	if(pXmlWorldData==NULL) return true;

	SaveWorldData(pXmlWorldData);

	cXmlElement* pXmlWorldObjects = CreateWorldObjectsElement(pXmlWorldData);
	if(pXmlWorldObjects)
	{
		tEntityWrapperList lstEntities;
		tEntityWrapperMapIt it = mmapEntities.begin();
		for(;it!=mmapEntities.end();++it)
			lstEntities.push_back(it->second);

		SaveWorldObjects(pXmlWorldObjects, lstEntities);
	}

	return true;
}

//----------------------------------------------------------------------------

void iEditorWorld::SaveWorldData(cXmlElement* apWorldDataElement)
{
	apWorldDataElement->SetAttributeString("Name", msName);	
}

void iEditorWorld::SaveWorldObjects(cXmlElement* apWorldObjectsElement, tEntityWrapperList& alstEnts)
{
    SaveFileIndices(apWorldObjectsElement);

	std::vector<cXmlElement*> vParentElements;
	for(int i=0;i<(int)mvEntityCategories.size();++i)
		vParentElements.push_back(apWorldObjectsElement->CreateChildElement(mvEntityCategories[i]));

	///////////////////////////////////////////////////
	// Clear outliers before going through entities
	mlstOutliers.clear();

	CustomCategorySaver(apWorldObjectsElement);
	
	tEntityWrapperListIt it = alstEnts.begin();
	for(;it!=alstEnts.end();++it)
	{
		iEntityWrapper* pEnt = *it;
		pEnt->Save(GetParentElementForObject(vParentElements, pEnt));
	}

	///////////////////////////////////////
	// Show warning if outliers found!
	if(mlstOutliers.empty()==false)
	{
		mpEditor->ShowMessageBox(_W("Warning!"), _W("Found some outlier entities while saving. Check log for details"), 
									_W("OK"), _W(""), NULL, NULL);



		Log("Outlier entities found: \n");
		tEntityWrapperListIt it = mlstOutliers.begin();
		for(;it!=mlstOutliers.end();++it)
		{
			iEntityWrapper* pEnt = *it;

			Log("\t %s \n", pEnt->GetName().c_str());
		}
	}

}

//----------------------------------------------------------------------------

typedef std::map<int, int> tIDRedirector;
typedef std::map<tString, tIDRedirector> tMapIDRedirectors;

//----------------------------------------------------------------------------

void iEditorWorld::ImportObjects(const tString& asX, tIntList& alstImportedIDs)
{
	ImportObjectsAtPosition(asX, cVector3f(0), cVector3f(0), alstImportedIDs, false);
}

//----------------------------------------------------------------------------

static iXmlDocument* LoadXmlDocumentFromDisk(iEditorBase* apEditor, const tString& asFile)
{
	if(apEditor==NULL || asFile=="")
		return NULL;

	cResources* pRes = apEditor->GetEngine()->GetResources();
	tWString sPath = cString::To16Char(asFile);
	if(cPlatform::FileExists(sPath)==false)
	{
		tWString sSearchPath = pRes->GetFileSearcher()->GetFilePath(asFile);
		if(sSearchPath.empty()==false)
			sPath = sSearchPath;
	}
	if(cPlatform::FileExists(sPath)==false)
		return NULL;

	iXmlDocument* pDoc = pRes->GetLowLevel()->CreateXmlDocument();
	if(pDoc==NULL)
		return NULL;

	if(pDoc->CreateFromFile(sPath)==false)
	{
		hplDelete(pDoc);
		return NULL;
	}

	return pDoc;
}

static void ExpandEntityRecursive(iEntityWrapper* apEnt, std::set<int>& asetAddedIDs, tEntityWrapperList& alstOut)
{
	if(apEnt==NULL)
		return;
	if(asetAddedIDs.find(apEnt->GetID()) != asetAddedIDs.end())
		return;

	if(apEnt->GetTypeID() == eEditorEntityType_Compound)
	{
		cEntityWrapperCompoundObject* pComp = (cEntityWrapperCompoundObject*)apEnt;
		const tEntityWrapperList& lstComps = pComp->GetComponents();
		for(tEntityWrapperList::const_iterator itC = lstComps.begin(); itC != lstComps.end(); ++itC)
			ExpandEntityRecursive(*itC, asetAddedIDs, alstOut);
	}

	if(asetAddedIDs.insert(apEnt->GetID()).second)
		alstOut.push_back(apEnt);
}

static void ExpandExportListWithCompounds(const tEntityWrapperList& alstIn, tEntityWrapperList& alstOut)
{
	std::set<int> setAddedIDs;
	for(tEntityWrapperList::const_iterator it = alstIn.begin(); it != alstIn.end(); ++it)
		ExpandEntityRecursive(*it, setAddedIDs, alstOut);
}

//----------------------------------------------------------------------------

bool iEditorWorld::ReadCompoundMeta(iEditorBase* apEditor, const tString& asFile, cVector3f& avOutBVMin, cVector3f& avOutBVMax, int& alOutComponentCount)
{
	avOutBVMin = cVector3f(-0.5f);
	avOutBVMax = cVector3f(0.5f);
	alOutComponentCount = 0;

	iXmlDocument* pDoc = LoadXmlDocumentFromDisk(apEditor, asFile);
	if(pDoc==NULL)
		return false;

	bool bFound = false;
	cXmlElement* pWorldData = pDoc->GetFirstElement("MapData");
	if(pWorldData)
	{
		cXmlElement* pMeta = pWorldData->GetFirstElement("CompoundMeta");
		if(pMeta)
		{
			avOutBVMin = pMeta->GetAttributeVector3f("LocalBVMin", cVector3f(-0.5f));
			avOutBVMax = pMeta->GetAttributeVector3f("LocalBVMax", cVector3f(0.5f));
			alOutComponentCount = pMeta->GetAttributeInt("ComponentCount", 0);
			bFound = true;
		}
		else
		{
			cXmlElement* pContents = pWorldData->GetFirstElement("MapContents");
			if(pContents)
			{
				int lCount = 0;
				cXmlNodeListIterator itCat = pContents->GetChildIterator();
				while(itCat.HasNext())
				{
					cXmlElement* pCat = itCat.Next()->ToElement();
					if(pCat==NULL) continue;
					tString sVal = pCat->GetValue();
					if(sVal.find("FileIndex_") == 0 || sVal == "Misc" || sVal == "StaticObjectCombos")
						continue;
					cXmlNodeListIterator itObj = pCat->GetChildIterator();
					while(itObj.HasNext())
					{
						itObj.Next();
						++lCount;
					}
				}
				alOutComponentCount = lCount;
				bFound = (lCount > 0);
			}
		}
	}

	hplDelete(pDoc);
	return bFound;
}

//----------------------------------------------------------------------------

void iEditorWorld::ImportObjectsAtPosition(const tString& asX, const cVector3f& avTargetPos, const cVector3f& avTargetRot, tIntList& alstImportedIDs, bool abPlaceAtPos)
{
	iXmlDocument* pDoc = LoadXmlDocumentFromDisk(mpEditor, asX);
	if(pDoc==NULL)
		return;

	cXmlElement* pWorldData = pDoc->GetFirstElement("MapData");
	if(pWorldData==NULL)
	{
		hplDelete(pDoc);
		return;
	}

	cXmlElement* pXmlObjectsData = pWorldData->GetFirstElement("MapContents");
	if(pXmlObjectsData==NULL)
	{
		hplDelete(pDoc);
		return;
	}

	bool bHasMetaCenter = false;
	cVector3f vMetaCenter(0);
	cXmlElement* pMeta = pWorldData->GetFirstElement("CompoundMeta");
	if(pMeta)
	{
		vMetaCenter = pMeta->GetAttributeVector3f("Origin", cVector3f(0));
		bHasMetaCenter = true;
	}

	tStringVec vIndexStrings;
	vIndexStrings.push_back("StaticObjects");
	vIndexStrings.push_back("Entities");
	vIndexStrings.push_back("Decals");

	tStringVec vElementStrings;
	vElementStrings.push_back("StaticObject");
	vElementStrings.push_back("Entity");
	vElementStrings.push_back("Decal");

	tMapIDRedirectors mapFileIndexRedirectors;
	tIDRedirector mapIDRedirectors;

	for(int i=0;i<(int)vIndexStrings.size();++i)
	{
		tString& sIndex = vIndexStrings[i];
		cXmlElement* pIndex = pXmlObjectsData->GetFirstElement("FileIndex_" + sIndex);
		if(pIndex)
		{
			cXmlNodeListIterator it = pIndex->GetChildIterator();
			tIDRedirector& mapRedirector = mapFileIndexRedirectors[vElementStrings[i]];
			tStringVec& vFiles = mmapFileIndices[sIndex];

			while(it.HasNext())
			{
				cXmlElement* pFile = it.Next()->ToElement();
				if(pFile==NULL) continue;
				int lOldIdx = pFile->GetAttributeInt("Id", -1);
				tString sRawPath = pFile->GetAttributeString("Path", "");
				tString sFilename = GetFileRelativePath(sRawPath);
				if(sFilename=="")
					sFilename = sRawPath;
				int lNewIdx = AddFilenameToIndex(vFiles, sFilename);
				if(lOldIdx != -1 && lNewIdx != -1)
					mapRedirector[lOldIdx] = lNewIdx;
			}
		}
	}

	// Pass 0: Pre-assign fresh unique IDs for all elements so parent/child and compound references remap cleanly
	std::vector<cXmlElement*> vRegularElems;
	std::vector<cXmlElement*> vDeferredCompounds;

	for(int i=0; i<(int)mvEntityCategories.size(); ++i)
	{
		cXmlElement* pCurrentXmlCategory = pXmlObjectsData->GetFirstElement(mvEntityCategories[i]);
		if(pCurrentXmlCategory==NULL)
			continue;

		cXmlNodeListIterator it = pCurrentXmlCategory->GetChildIterator();
		while(it.HasNext())
		{
			cXmlElement* pXmlEntity = it.Next()->ToElement();
			if(pXmlEntity==NULL) continue;

			int lNewID = GetFreeID();
			int lOldID = pXmlEntity->GetAttributeInt("ID", lNewID);
			mapIDRedirectors[lOldID] = lNewID;
			pXmlEntity->SetAttributeInt("ID", lNewID);

			if(pXmlEntity->GetValue() == "Compound")
				vDeferredCompounds.push_back(pXmlEntity);
			else
				vRegularElems.push_back(pXmlEntity);
		}
	}

	tIntList lstAllCreatedIDs;

	// Pass 1: Create all non-Compound entities first so every component ID exists before Compounds load
	for(size_t i = 0; i < vRegularElems.size(); ++i)
	{
		cXmlElement* pXmlEntity = vRegularElems[i];
		tString sVal = pXmlEntity->GetValue();

		// Redirect FileIndex (StaticObject / Entity) and MaterialIndex (Decal)
		const char* pIdxAttr = (sVal == "Decal") ? "MaterialIndex" : "FileIndex";
		int lFileIndex = pXmlEntity->GetAttributeInt(pIdxAttr, -1);
		if(lFileIndex != -1)
		{
			tIDRedirector& mapRedir = mapFileIndexRedirectors[sVal];
			tIDRedirector::iterator itRedir = mapRedir.find(lFileIndex);
			if(itRedir != mapRedir.end())
				pXmlEntity->SetAttributeInt(pIdxAttr, itRedir->second);
		}

		// Remap <Children><Child ID="..."/></Children>
		cXmlElement* pChildren = pXmlEntity->GetFirstElement("Children");
		if(pChildren)
		{
			cXmlNodeListIterator itCh = pChildren->GetChildIterator();
			while(itCh.HasNext())
			{
				cXmlElement* pChild = itCh.Next()->ToElement();
				if(pChild && pChild->GetValue() == "Child")
				{
					int lOldChildID = pChild->GetAttributeInt("ID", -1);
					tIDRedirector::iterator itMap = mapIDRedirectors.find(lOldChildID);
					pChild->SetAttributeInt("ID", (itMap != mapIDRedirectors.end()) ? itMap->second : -1);
				}
			}
		}

		tString sName = pXmlEntity->GetAttributeString("Name", "");
		if(IsNameAvailable(sName)==false)
			pXmlEntity->SetAttributeString("Name", GenerateName(sName));

		iEntityWrapper* pEnt = CreateEntityWrapperFromXMLElement(pXmlEntity);
		if(pEnt)
			lstAllCreatedIDs.push_back(pEnt->GetID());
	}

	// Pass 2: Remap <Component ID="..."/> and <Child ID="..."/> references and create Compound objects
	for(size_t i = 0; i < vDeferredCompounds.size(); ++i)
	{
		cXmlElement* pXmlComp = vDeferredCompounds[i];

		cXmlNodeListIterator itComp = pXmlComp->GetChildIterator();
		while(itComp.HasNext())
		{
			cXmlElement* pChildElem = itComp.Next()->ToElement();
			if(pChildElem == NULL) continue;

			if(pChildElem->GetValue() == "Component")
			{
				int lOldCompID = pChildElem->GetAttributeInt("ID", -1);
				tIDRedirector::iterator itMap = mapIDRedirectors.find(lOldCompID);
				pChildElem->SetAttributeInt("ID", (itMap != mapIDRedirectors.end()) ? itMap->second : -1);
			}
			else if(pChildElem->GetValue() == "Children")
			{
				cXmlNodeListIterator itCh = pChildElem->GetChildIterator();
				while(itCh.HasNext())
				{
					cXmlElement* pCh = itCh.Next()->ToElement();
					if(pCh && pCh->GetValue() == "Child")
					{
						int lOldChildID = pCh->GetAttributeInt("ID", -1);
						tIDRedirector::iterator itMap = mapIDRedirectors.find(lOldChildID);
						pCh->SetAttributeInt("ID", (itMap != mapIDRedirectors.end()) ? itMap->second : -1);
					}
				}
			}
		}

		tString sName = pXmlComp->GetAttributeString("Name", "");
		if(IsNameAvailable(sName)==false)
			pXmlComp->SetAttributeString("Name", GenerateName(sName));

		iEntityWrapper* pCompEnt = CreateEntityWrapperFromXMLElement(pXmlComp);
		if(pCompEnt)
			lstAllCreatedIDs.push_back(pCompEnt->GetID());
	}

	// Finalize deployment so Compounds attach all their components and compute relative transforms
	for(tIntListIt it = lstAllCreatedIDs.begin(); it != lstAllCreatedIDs.end(); ++it)
	{
		iEntityWrapper* pEnt = GetEntity(*it);
		if(pEnt)
			pEnt->OnPostDeployAll(true);
	}

	// Return top-level imported entities (avoid selecting children inside an imported Compound)
	for(tIntListIt it = lstAllCreatedIDs.begin(); it != lstAllCreatedIDs.end(); ++it)
	{
		iEntityWrapper* pEnt = GetEntity(*it);
		if(pEnt && pEnt->BelongsToCompoundObject()==false)
			alstImportedIDs.push_back(pEnt->GetID());
	}

	// Reposition & rotate imported compound/objects to target placement position
	if(abPlaceAtPos && alstImportedIDs.empty()==false)
	{
		cVector3f vSourceOrigin(0);
		if(bHasMetaCenter)
		{
			vSourceOrigin = vMetaCenter;
		}
		else
		{
			int lCount = 0;
			for(tIntListIt it = alstImportedIDs.begin(); it != alstImportedIDs.end(); ++it)
			{
				iEntityWrapper* pEnt = GetEntity(*it);
				if(pEnt) { vSourceOrigin += pEnt->GetPosition(); ++lCount; }
			}
			if(lCount > 0) vSourceOrigin = vSourceOrigin / (float)lCount;
		}

		cMatrixf mtxRot = cMath::MatrixRotate(avTargetRot, eEulerRotationOrder_XYZ);
		for(tIntListIt it = alstImportedIDs.begin(); it != alstImportedIDs.end(); ++it)
		{
			iEntityWrapper* pEnt = GetEntity(*it);
			if(pEnt==NULL) continue;

			cVector3f vOffset = pEnt->GetPosition() - vSourceOrigin;
			cVector3f vRotatedOffset = cMath::MatrixMul(mtxRot, vOffset);
			pEnt->SetAbsPosition(avTargetPos + vRotatedOffset);

			if(avTargetRot != cVector3f(0) && (pEnt->CanRotate() || pEnt->GetTypeID() == eEditorEntityType_Compound))
			{
				cMatrixf mtxNewRot = cMath::MatrixMul(mtxRot, cMath::MatrixRotate(pEnt->GetRotation(), eEulerRotationOrder_XYZ));
				pEnt->SetAbsRotation(cMath::MatrixToEulerAngles(mtxNewRot, eEulerRotationOrder_XYZ));
			}

			pEnt->UpdateEntity();
		}
	}

	hplDelete(pDoc);
}

//----------------------------------------------------------------------------

void iEditorWorld::ExportObjects(const tString& asX, tEntityWrapperList& alstEntsToExport)
{
	tEntityWrapperList lstExpanded;
	ExpandExportListWithCompounds(alstEntsToExport, lstExpanded);

	iXmlDocument* pDoc = mpEditor->GetEngine()->GetResources()->GetLowLevel()->CreateXmlDocument();
	pDoc->SetValue("Level");

	cXmlElement* pXmlWorldData = CreateWorldDataElement(pDoc);
	SaveWorldData(pXmlWorldData);

	// Save bounding metadata so the Entities browser can preview & place the compound at cursor
	cVector3f vBVMin(1e30f), vBVMax(-1e30f);
	int lLeafCount = 0;
	for(tEntityWrapperListIt it = lstExpanded.begin(); it != lstExpanded.end(); ++it)
	{
		iEntityWrapper* pEnt = *it;
		if(pEnt==NULL || pEnt->GetTypeID() == eEditorEntityType_Compound)
			continue;

		++lLeafCount;
		cVector3f vPos = pEnt->GetPosition();
		cVector3f vMin = vPos - cVector3f(0.25f);
		cVector3f vMax = vPos + cVector3f(0.25f);
		if(pEnt->GetEngineEntity() && pEnt->GetEngineEntity()->GetRenderBV())
		{
			cBoundingVolume* pBV = pEnt->GetEngineEntity()->GetRenderBV();
			vMin = pBV->GetMin();
			vMax = pBV->GetMax();
		}
		else if(pEnt->GetTypeID() == eEditorEntityType_Area || pEnt->GetTypeID() == eEditorEntityType_FogArea)
		{
			cVector3f vHalf = pEnt->GetScale() * 0.5f;
			vMin = vPos - vHalf;
			vMax = vPos + vHalf;
		}
		cMath::ExpandAABB(vBVMin, vBVMax, vMin, vMax);
	}

	if(lLeafCount > 0)
	{
		// Place origin at bottom-center so compounds sit cleanly on floors/grids when placed
		cVector3f vOrigin((vBVMin.x + vBVMax.x) * 0.5f, vBVMin.y, (vBVMin.z + vBVMax.z) * 0.5f);
		cXmlElement* pMeta = pXmlWorldData->CreateChildElement("CompoundMeta");
		pMeta->SetAttributeVector3f("Origin", vOrigin);
		pMeta->SetAttributeVector3f("LocalBVMin", vBVMin - vOrigin);
		pMeta->SetAttributeVector3f("LocalBVMax", vBVMax - vOrigin);
		pMeta->SetAttributeInt("ComponentCount", lLeafCount);
	}

	cXmlElement* pXmlWorldObjects = CreateWorldObjectsElement(pXmlWorldData);
	if(pXmlWorldObjects)
		SaveWorldObjects(pXmlWorldObjects, lstExpanded);

	pDoc->SaveToFile(cString::To16Char(asX));
	hplDelete(pDoc);
}

//----------------------------------------------------------------------------

void iEditorWorld::SetName(const tString& asName)
{
	if(msName==asName)
		return;

	msName = asName;
	IncModifications();
}

//----------------------------------------------------------------------------

void iEditorWorld::IncModifications()
{
	++mlNumModifications;
	++mlEditCounter;
	mpEditor->SetWorldModified();
}

void iEditorWorld::DecModifications()
{
	--mlNumModifications;
	++mlEditCounter;
	mpEditor->SetWorldModified();
}

//----------------------------------------------------------------------------

//----------------------------------------------------------------------------

bool iEditorWorld::IsNameAvailable(const tString& asName)
{
	if(asName=="")
		return false;

	bool bAvailable = true;

	tEntityWrapperMapIt it = mmapEntities.begin();
	for(;it!=mmapEntities.end();++it)
	{
		iEntityWrapper* pEnt = it->second;
		if(pEnt==NULL)continue;
		if(asName == pEnt->GetName())
		{
			bAvailable = false;
			break;
		}
	}
	return bAvailable;
}

//----------------------------------------------------------------------------

void iEditorWorld::AddEntityType(iEntityWrapperType* apType)
{
	if(apType==NULL)
		return;

	apType->SetWorld(this);
	//mmapEntityTypes.insert(pair<tString, iEntityWrapperType*>(apType->GetXmlElementName(), apType));
	mlstEntityTypes.push_back(apType);

	Log("Added object type: %s\n", apType->ToString().c_str());
}

//----------------------------------------------------------------------------

iEntityWrapperType* iEditorWorld::GetEntityTypeByName(const tString& asX)
{
	tWString sName = cString::To16Char(asX);
	tEntityTypeListIt it = mlstEntityTypes.begin();
	for(;it!=mlstEntityTypes.end();++it)
	{
		iEntityWrapperType* pType = *it;
		if(pType->GetName()==sName)
			return pType;
	}
	
	Log("Type %s not created.\n", asX.c_str());

	return NULL;
}

//----------------------------------------------------------------------------

iEntityWrapperType* iEditorWorld::GetEntityTypeByXmlName(const tString& asXmlName)
{
	tEntityTypeListIt it = mlstEntityTypes.begin();
	for(;it!=mlstEntityTypes.end();++it)
	{
		iEntityWrapperType* pType = *it;
		if(pType && pType->GetXmlElementName() == asXmlName)
			return pType;
	}
	return NULL;
}

//----------------------------------------------------------------------------

iEntityWrapperType* iEditorWorld::GetEntityTypeByID(int alID)
{
	tEntityTypeListIt it = mlstEntityTypes.begin();
	for(;it!=mlstEntityTypes.end();++it)
	{
		iEntityWrapperType* pType = *it;
		if(pType->GetID()==alID)
			return pType;
	}

	Error("Type with ID %d not created.\n", alID);

	return NULL;

}

//----------------------------------------------------------------------------

iEntityWrapperType* iEditorWorld::GetEntityTypeByElement(cXmlElement* apElement)
{
	iEntityWrapperType* pDefaultType = NULL;
	tEntityTypeListIt it = mlstEntityTypes.begin();
	for(;it!=mlstEntityTypes.end();++it)
	{
		iEntityWrapperType* pType = *it;
		if(pType->IsAppropriateType(apElement))
			return pType;

		if(pDefaultType==NULL && pType->IsAppropriateDefaultType(apElement))
			pDefaultType = pType;
	}

	SetShowLoadErrorPopUp();
	Error("No appropriate type found for %s \"%s\" with ID %d\n", apElement->GetValue().c_str(), apElement->GetAttributeString("Name").c_str(),
																apElement->GetAttributeInt("ID"));
	if(pDefaultType)
	{
		Log("Trying default...%s\n", pDefaultType->ToString().c_str());
		return pDefaultType;
	}
	else
		Log("No default type found\n");


	return NULL;
}

//----------------------------------------------------------------------------

int iEditorWorld::GetEntityTypeNum()
{
	return (int)mlstEntityTypes.size();
}

//----------------------------------------------------------------------------

iEntityWrapperType* iEditorWorld::GetEntityType(int alX)
{
	int i=0;
	tEntityTypeListIt it = mlstEntityTypes.begin();
	for(;it!=mlstEntityTypes.end();++it, ++i)
	{
		if(i==alX)
			return *it;
	}

	return NULL;
}

//----------------------------------------------------------------------------

void iEditorWorld::SetTypeVisibility(int alTypeID, bool abX)
{
	iEntityWrapperType* pType = GetEntityTypeByID(alTypeID);
	if(pType) pType->SetVisible(abX);

	UpdateVisibility();
}

//----------------------------------------------------------------------------

bool iEditorWorld::GetTypeVisibility(int alTypeID)
{
	iEntityWrapperType* pType = GetEntityTypeByID(alTypeID);
	if(pType) return pType->IsVisible();

	return false;
}

//----------------------------------------------------------------------------

void iEditorWorld::UpdateVisibility()
{
	if(mbVisibilityUpdated==false)
		return;

	mbVisibilityUpdated = false;
	tEntityWrapperMapIt it = mmapEntities.begin();
	for(;it!=mmapEntities.end();++it)
	{
		iEntityWrapper* pEnt = it->second;
		pEnt->UpdateVisibility();
	}
}

//----------------------------------------------------------------------------

void iEditorWorld::SetTypeActive(int alTypeID, bool abX)
{
	iEntityWrapperType* pType = GetEntityTypeByID(alTypeID);
	if(pType) pType->SetActive(abX);

	UpdateVisibility();
}

//----------------------------------------------------------------------------

bool iEditorWorld::GetTypeActive(int alTypeID)
{
	iEntityWrapperType* pType = GetEntityTypeByID(alTypeID);
	if(pType) return pType->IsActive();

	return false;
}

//----------------------------------------------------------------------------

cEditorClipPlane* iEditorWorld::AddClipPlane()
{
	cEditorClipPlane* pPlane = hplNew(cEditorClipPlane,(this));
	mvClipPlanes.push_back(pPlane);

	SetClipPlanesUpdated();
	mbClipPlaneNumUpdated = true;

	return pPlane;
}

void iEditorWorld::RemoveClipPlane(cEditorClipPlane* apPlane, bool abDestroy)
{
	tEditorClipPlaneVecIt it = mvClipPlanes.begin();
	for(;it!=mvClipPlanes.end();++it)
	{
		cEditorClipPlane* pPlane = *it;
		if(apPlane==pPlane)
		{
			mvClipPlanes.erase(it);
			if(abDestroy)
				hplDelete(*it);

			break;
		}
	}

	SetClipPlanesUpdated();
	mbClipPlaneNumUpdated = true;
}

void iEditorWorld::RemoveClipPlane(int alIdx, bool abDestroy)
{
	RemoveClipPlane(mvClipPlanes[alIdx], abDestroy);
}

void iEditorWorld::ClearClipPlanes(bool abDestroyPlanes)
{
    if(abDestroyPlanes)
		STLDeleteAll(mvClipPlanes);
	mvClipPlanes.clear();

	SetClipPlanesUpdated();
	mbClipPlaneNumUpdated = true;
}

//----------------------------------------------------------------------------

void iEditorWorld::SetClipPlanes(const tEditorClipPlaneVec& avX)
{
	if(mvClipPlanes==avX)
		return;
	
	mvClipPlanes = avX;

	SetClipPlanesUpdated();
	mbClipPlaneNumUpdated = true;
}

//----------------------------------------------------------------------------

int iEditorWorld::AddEntityCategory(const tString& asX, int alType)
{
	if(find(mvEntityCategories.begin(), mvEntityCategories.end(), asX)==mvEntityCategories.end())
	{
		mvEntityCategories.push_back(asX);
		int lIndex = (int)mvEntityCategories.size()-1;
		mvEntityCategoryTypes.resize(lIndex+1);

		if(alType!=-1)
		{
			AddTypeToCategory(lIndex, alType);
		}
		else
		{
			if(mlDefaultCategory==-1) 
				mlDefaultCategory = lIndex;
		}

		return lIndex;
	}

	return -1;
}

//----------------------------------------------------------------------------

void iEditorWorld::AddTypeToCategory(int alCatID, int alType)
{
	mvEntityCategoryTypes[alCatID].push_back(alType);
}

//----------------------------------------------------------------------------

cXmlElement* iEditorWorld::GetParentElementForObject(std::vector<cXmlElement*>& avParentElements, iEntityWrapper* apEnt)
{
	int type = apEnt->GetTypeID();
	for(int i=0;i<(int)mvEntityCategoryTypes.size();++i)
	{
		tIntList& lstTypes = mvEntityCategoryTypes[i];
		if(find(lstTypes.begin(), lstTypes.end(), type)!=lstTypes.end())
			return avParentElements[i];
	}

	return avParentElements[mlDefaultCategory];
}

//----------------------------------------------------------------------------

void iEditorWorld::AddFileIndex(const tString& asName, int alTypeID)
{
	mvFileIndexNames.push_back(asName);
	mvFileIndexTypeIDs.push_back(alTypeID);
}

int iEditorWorld::AddFilenameToIndex(const tString& asIndexName, const tString& asFilename)
{
	// Debug
	//Log("Called AddFilenameToIndex %s\n", asFilename.c_str());

	tStringVec& vFileVec = mmapFileIndices[asIndexName];

	// Debug
	//Log("Filename vec before (size %d):\n", vFileVec.size());
	//for(int i=0;i<(int)vFileVec.size();++i)
	//{
	//	Log("   %d %s\n", i, vFileVec[i].c_str());
	//}

	return AddFilenameToIndex(vFileVec, asFilename);

	// Debug
	//int lIndex = AddFilenameToIndex(vFileVec, asFilename);
	//Log("Filename vec after (size %d):\n", vFileVec.size());
	//for(int i=0;i<(int)vFileVec.size();++i)
	//{
	//	Log("   %d %s\n", i, vFileVec[i].c_str());
	//}
	//Log("Returning %d\n", lIndex);

	//return lIndex;
}

int iEditorWorld::AddFilenameToIndex(tStringVec& avIndex, const tString& asFilename)
{
	if(asFilename=="")
		return -1;

	tString sFilename = GetFileRelativePath(asFilename);
	if(sFilename=="")
		sFilename = asFilename;
	for(int i=0;i<(int)avIndex.size();++i)
	{
        if(sFilename==avIndex[i])
			return i;
	}
	avIndex.push_back(sFilename);

	return (int)avIndex.size()-1;
}

//----------------------------------------------------------------------------

const tString& iEditorWorld::GetFilenameFromIndex(const tString& asIndexName, int alIndex)
{
	std::map<tString,tStringVec>::iterator it = mmapFileIndices.find(asIndexName);
	if(it!=mmapFileIndices.end())
	{
		tStringVec& vFiles = it->second;
		if(alIndex>=0 && alIndex<(int)vFiles.size())
            return vFiles[alIndex];
	}

	return gsEmptyString;
}

//----------------------------------------------------------------------------

tString iEditorWorld::GetFileRelativePath(const tString& asX)
{
	cFileSearcher* pFS = mpEditor->GetEngine()->GetResources()->GetFileSearcher();
	tWString sFilenameFullPath = pFS->GetFilePath(asX);
	return cString::To8Char(mpEditor->GetPathRelToWD(sFilenameFullPath));
}

//----------------------------------------------------------------------------

void iEditorWorld::LoadFileIndices(cXmlElement* apWorldObjectsElement)
{
	for(int i=0;i<(int)mvFileIndexNames.size();++i)
	{
		const tString& sIndex = mvFileIndexNames[i];
		cXmlElement* pIndex = apWorldObjectsElement->GetFirstElement("FileIndex_" + sIndex);
		if(pIndex)
		{
			tStringVec& vFiles = mmapFileIndices[sIndex];
			vFiles.resize(pIndex->GetAttributeInt("NumOfFiles"));

			cXmlNodeListIterator it = pIndex->GetChildIterator();
			while(it.HasNext())
			{
				cXmlElement* pFile = it.Next()->ToElement();
				int lIdx = pFile->GetAttributeInt("Id");
				vFiles[lIdx] = GetFileRelativePath(pFile->GetAttributeString("Path"));
			}
		}
	}
}

void iEditorWorld::SaveFileIndices(cXmlElement* apWorldObjectsElement)
{
	cFileSearcher* pFS = mpEditor->GetEngine()->GetResources()->GetFileSearcher();
	for(int i=0;i<(int)mvFileIndexNames.size();++i)
	{
		const tString& sIndex = mvFileIndexNames[i];
		tStringVec& vFiles = mmapFileIndices[sIndex];

		SanitizeFileIndex(vFiles, mvFileIndexTypeIDs[i]);

		cXmlElement* pIndex = apWorldObjectsElement->CreateChildElement("FileIndex_"+sIndex);

		int lSize = (int)vFiles.size();
		pIndex->SetAttributeInt("NumOfFiles", (lSize));
		for(int i=0;i<lSize;++i)
		{
			cXmlElement* pFile = pIndex->CreateChildElement("File");
			pFile->SetAttributeInt("Id", i);
			pFile->SetAttributeString("Path", vFiles[i]);
		}
	}
}

void iEditorWorld::SanitizeFileIndex(tStringVec& avFileIndices, int alTypeID)
{
	if(avFileIndices.empty())
		return;

	// Set usage vector initially to '0'
	tIntVec vFileUsage;
	vFileUsage.resize(avFileIndices.size(), 0);

	// Populate file usage by entity
	tEntityWrapperMapIt itEntities = mmapEntities.begin();
	for(;itEntities!=mmapEntities.end();++itEntities)
	{
        iEntityWrapper* pEnt = itEntities->second;

		int lIndex = pEnt->GetFileIndexForType(alTypeID);

		if(lIndex==-1 || lIndex>=(int)vFileUsage.size())
			continue;

		++vFileUsage[lIndex];
	}

	// DEBUG
	/*
	Log("File index before sorting:\n");
	for(int i=0;i<(int)avFileIndices.size();++i)
		Log(" %s - used %d times\n", avFileIndices[i].c_str(), vFileUsage[i]);
	*/

	// Wherever there is 0 file usage, swap with a nonzero entry
	int lNewIndex = 0;
	int lOldIndex = (int)vFileUsage.size()-1;

	int lNumZeros = 0;

	while(lNewIndex < lOldIndex)
	{
		//Pick rightmost nonzero entry (if zero found, move "pointer" to left and count a zero)
		if(vFileUsage[lOldIndex]==0)
		{
			--lOldIndex;
			++lNumZeros;

			continue;
		}

		//Pick leftmost zero entry (if nonzeros found, move "pointer" to right)
		if(vFileUsage[lNewIndex]!=0)
		{
			++lNewIndex;
			continue;
		}

		// We found another zero, so swap it with the rightmost nonzero! Then relocate all entities to new index
		++lNumZeros;

		vFileUsage[lNewIndex] = vFileUsage[lOldIndex];
		vFileUsage[lOldIndex] = 0;

		tString sTemp = avFileIndices[lNewIndex];
		avFileIndices[lNewIndex] = avFileIndices[lOldIndex];
		avFileIndices[lOldIndex] = sTemp;

		RelocateFileIndex(alTypeID, lOldIndex, lNewIndex);

		++lNewIndex;
		--lOldIndex;
	}


	// Compute new size
	int lNewSize;
	for(lNewSize = 0; lNewSize<(int)vFileUsage.size() && vFileUsage[lNewSize]!=0; ++lNewSize);

	// DEBUG
	//Log("New size: %d (removed %d entries , counted %d zeros)\n", lNewSize, avFileIndices.size()-lNewSize, lNumZeros);

	avFileIndices.resize(lNewSize);

	// DEBUG
	
	Log("File index after removing empty entries:\n");
	for(int i=0;i<(int)avFileIndices.size();++i)
		Log(" %s - used %d times\n", avFileIndices[i].c_str(), vFileUsage[i]);
}

//----------------------------------------------------------------------------

void iEditorWorld::RelocateFileIndex(int alTypeID, int alOldIndex, int alNewIndex)
{
	tEntityWrapperMapIt itEntities = mmapEntities.begin();
	for(;itEntities!=mmapEntities.end();++itEntities)
	{
        iEntityWrapper* pEnt = itEntities->second;

		if(pEnt->GetFileIndexForType(alTypeID)==alOldIndex)
			pEnt->SetFileIndex(alNewIndex);
	}
}

//----------------------------------------------------------------------------

void iEditorWorld::SetBGDefaultColor(const cColor& aX)
{
	mBGDefaultColor = aX;
	mpEditor->SetViewportBGColor(aX);

	UpdateSkybox();
}

//----------------------------------------------------------------------------

void iEditorWorld::SetShowSkybox(bool abX)
{
	mbShowSkybox = abX;

	UpdateSkybox();
}

//----------------------------------------------------------------------------

void iEditorWorld::SetSkyboxActive(bool abX)
{
	mbSkyboxActive = abX;
	
	UpdateSkybox();
}

//----------------------------------------------------------------------------

void iEditorWorld::SetSkyboxTexture(const tString& asX)
{
	if(cEditorHelper::LoadTextureResource( eEditorTextureResourceType_CubeMap, asX, NULL))
		msSkyboxTexture = asX;
	else
		msSkyboxTexture = "";

	UpdateSkybox();
}

//----------------------------------------------------------------------------

void iEditorWorld::SetSkyboxColor(const cColor& aX)
{
	mSkyboxColor = aX;

	UpdateSkybox();
}

//----------------------------------------------------------------------------

void iEditorWorld::UpdateSkybox()
{
	if(GetSkyboxActive() && GetShowSkybox())
	{
		iTexture* pTex = NULL;
		cEditorHelper::LoadTextureResource(eEditorTextureResourceType_CubeMap, msSkyboxTexture, &pTex);
		mpWorld->SetSkyBox(pTex, true);
		mpWorld->SetSkyBoxColor(mSkyboxColor);	
	}
	else
	{
		mpWorld->SetSkyBox(NULL,true);
		mpWorld->SetSkyBoxColor(mBGDefaultColor);
	}
}

//----------------------------------------------------------------------------

void iEditorWorld::SetShowFog(bool abX)
{
	mbShowFog = abX;
	SetFogActive(GetFogActive());
}

//----------------------------------------------------------------------------

void iEditorWorld::SetFogActive(bool abX)
{
	mbFogActive = abX;
	mpWorld->SetFogActive(abX && mbShowFog && !mbFullbrightMode);
}

//----------------------------------------------------------------------------

void iEditorWorld::SetFogCulling(bool abX)
{
	mpWorld->SetFogCulling(abX);
}

//----------------------------------------------------------------------------

void iEditorWorld::SetFogStart(float afX)
{
	mpWorld->SetFogStart(afX);
}

//----------------------------------------------------------------------------

void iEditorWorld::SetFogEnd(float afX)
{
	mpWorld->SetFogEnd(afX);
}

//----------------------------------------------------------------------------

void iEditorWorld::SetFogFalloffExp(float afX)
{
	mpWorld->SetFogFalloffExp(afX);
}

//----------------------------------------------------------------------------

void iEditorWorld::SetFogColor(const cColor& aX)
{
	mpWorld->SetFogColor(aX);
}

//----------------------------------------------------------------------------

bool iEditorWorld::GetFogCulling()
{
	return mpWorld->GetFogCulling();
}

//----------------------------------------------------------------------------

float iEditorWorld::GetFogStart()
{
	return mpWorld->GetFogStart();
}

//----------------------------------------------------------------------------

float iEditorWorld::GetFogEnd()
{
	return mpWorld->GetFogEnd();
}

//----------------------------------------------------------------------------

float iEditorWorld::GetFogFalloffExp()
{
	return mpWorld->GetFogFalloffExp();
}

//----------------------------------------------------------------------------

const cColor& iEditorWorld::GetFogColor()
{
	return mpWorld->GetFogColor();
}

//----------------------------------------------------------------------------
//----------------------------------------------------------------------------

tString iEditorWorld::GenerateName(const tString& asName)
{
	tString sBaseName;
	tString sGeneratedName="";

	int lNum;
	int lIndex;

	lNum = cString::ToInt(cString::GetNumericSuffix(asName, &lIndex).c_str(),-1);
	if(lIndex<=0)
	{
		lNum = 0;
		sBaseName = asName;
	}
	else
	{
		if(asName.at(lIndex-1)!='_')
		{
			lNum = 0;
			sBaseName = asName;
		}
		else
		{
			sBaseName = cString::Sub(asName, 0, lIndex-1);
		}
	}

	do
	{
		sGeneratedName = sBaseName + "_" + cString::ToString(++lNum);
	}
	while(IsNameAvailable(sGeneratedName)==false);
	
	return sGeneratedName;
}

//----------------------------------------------------------------------------

iEntityWrapper* iEditorWorld::CreateEntityWrapperFromData(iEntityWrapperData* apData)
{
	if(apData==NULL)
		return NULL;

	int lCurrentID = apData->GetID();
	if(IsIDInUse(lCurrentID))
	{
		int lNewID = GetFreeID();
		if(lCurrentID!=-1)
			mmapIDRedirectors.insert(std::pair<int,int>(lCurrentID, lNewID));

		apData->SetID(lNewID);
	}

	iEntityWrapper* pEnt = apData->CreateEntity();
	if(AddObject(pEnt)==false)
	{
		DestroyEntityWrapper(pEnt, false);
		pEnt = NULL;
	}

	return pEnt;
}

//----------------------------------------------------------------------------

iEntityWrapper* iEditorWorld::CreateEntityWrapperFromXMLElement(cXmlElement* apElement)
{
	if(apElement==NULL)
		return NULL;

	iEntityWrapperType* pType = GetEntityTypeByElement(apElement);

	iEntityWrapper* pEnt = NULL;
	if(pType)
	{
		iEntityWrapperData* pData = pType->CreateData();

		if(pData && pData->Load(apElement))
			pEnt = CreateEntityWrapperFromData(pData);
	}

	if(pEnt==NULL)
		Log("Failed loading entity of type %s named %s with ID %d\n", apElement->GetValue().c_str(), 
																	  apElement->GetAttributeString("Name").c_str(), 
																	  apElement->GetAttributeInt("ID"));

	return pEnt;
}

//----------------------------------------------------------------------------

void iEditorWorld::SetUpEntityWrapper(iEntityWrapper* apEntity,
									  const cVector3f& avPosition,
									  const cVector3f& avRotation,
									  const cVector3f& avScale)
{
	if(apEntity==NULL)
		return;

	apEntity->SetAbsPosition(avPosition);
	apEntity->SetAbsRotation(avRotation);
	apEntity->SetAbsScale(avScale);

	apEntity->UpdateEntity();
}

//----------------------------------------------------------------------------

void iEditorWorld::DestroyEntityWrapper(iEntityWrapper* apEntity, bool abRemoveFromWorld)
{
	if(apEntity==NULL)
		return;

	if(abRemoveFromWorld) RemoveObject(apEntity);

    apEntity->OnDestroy();	
	hplDelete(apEntity);
}

//----------------------------------------------------------------------------

void iEditorWorld::AddOutlierEntity(iEntityWrapper* apEnt)
{
	if(apEnt==NULL)
		return;

	mlstOutliers.remove(apEnt);
	mlstOutliers.push_back(apEnt);
}

//----------------------------------------------------------------------------

static eEditorBodyShape StringToEditorBodyShape(const tString& asName)
{
	tString sLowName = cString::ToLowerCase(asName);

	if(sLowName == "box")		return eEditorBodyShape_Box;
	if(sLowName == "cylinder")	return eEditorBodyShape_Cylinder;
	if(sLowName == "sphere")	return eEditorBodyShape_Sphere;
	if(sLowName == "capsule")	return eEditorBodyShape_Capsule;

	return eEditorBodyShape_Box;
}

//----------------------------------------------------------------------------


